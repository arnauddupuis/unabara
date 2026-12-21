#!/usr/bin/env python3
"""Put the Visual C++ runtime next to unabara.exe, and prove it is there.

unabara.exe and Qt's DLLs load the compiler's runtime (msvcp140.dll,
vcruntime140.dll, ...). windeployqt does not copy it on a CI runner
("VCINSTALLDIR is not set"), so the ZIP started only on a machine that
already had the runtime installed, in a version at least as new as the
compiler that built the app.

    vc_runtime.py bundle <package-dir> [--vs-root DIR ...]
        Copies every DLL of the newest "Microsoft.VC*.CRT" folder of the
        installed Visual Studio(s) into the package. A newer runtime serves
        binaries of an older toolset, never the reverse: the newest is
        always right. --vs-root replaces the vswhere lookup (tests).

    vc_runtime.py check <package-dir>
        Reads the import tables of every .exe / .dll of the package and
        fails when one names a runtime, Qt or FFmpeg DLL that is not in the
        package's top folder. It reads files, it runs nothing: it works on
        any system.

The Universal CRT (ucrtbase.dll, api-ms-win-crt-*.dll) is part of Windows 10
and later: it is left out on purpose.
"""

import argparse
import glob
import os
import re
import shutil
import struct
import subprocess
import sys

VSWHERE = os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"),
                       "Microsoft Visual Studio", "Installer", "vswhere.exe")

# What must travel with the app. Everything else an import table names is
# Windows' own.
MUST_BE_BUNDLED = re.compile(
    r"^(msvcp\d+\w*|vcruntime\d+\w*|concrt\d+|vccorlib\d+|vcomp\d+|vcamp\d+"
    r"|qt6\w+"
    r"|(avcodec|avformat|avutil|swresample|swscale)-\d+)\.dll$",
    re.IGNORECASE)


# --- reading a PE file's imports -------------------------------------------

def _imported_dlls(path):
    """Names of the DLLs `path` imports (normal and delay-loaded).

    Returns None when the file is not a PE image.
    """
    with open(path, "rb") as f:
        data = f.read()
    if len(data) < 0x40 or data[:2] != b"MZ":
        return None
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        return None
    section_count = struct.unpack_from("<H", data, pe + 6)[0]
    optional_size = struct.unpack_from("<H", data, pe + 20)[0]
    optional = pe + 24
    magic = struct.unpack_from("<H", data, optional)[0]
    if magic == 0x20B:      # PE32+
        directories = optional + 112
    elif magic == 0x10B:    # PE32
        directories = optional + 96
    else:
        return None
    directory_count = struct.unpack_from("<I", data, directories - 4)[0]

    sections = []
    table = optional + optional_size
    for i in range(section_count):
        virtual_size, virtual_address, raw_size, raw_pointer = struct.unpack_from(
            "<IIII", data, table + 40 * i + 8)
        sections.append((virtual_address, max(virtual_size, raw_size), raw_pointer))

    def offset_of(rva):
        for virtual_address, size, raw_pointer in sections:
            if virtual_address <= rva < virtual_address + size:
                return rva - virtual_address + raw_pointer
        return None

    def name_at(rva):
        offset = offset_of(rva)
        if offset is None:
            return None
        end = data.find(b"\0", offset)
        return data[offset:end].decode("ascii", "replace")

    def directory(index):
        if index >= directory_count:
            return None
        rva = struct.unpack_from("<I", data, directories + 8 * index)[0]
        return offset_of(rva) if rva else None

    names = []
    # Import directory: 20-byte entries, the name's RVA at +12, zeros end it.
    entry = directory(1)
    while entry is not None and entry + 20 <= len(data):
        if data[entry:entry + 20] == b"\0" * 20:
            break
        name = name_at(struct.unpack_from("<I", data, entry + 12)[0])
        if name:
            names.append(name)
        entry += 20
    # Delay-load directory: 32-byte entries, the name's RVA at +4.
    entry = directory(13)
    while entry is not None and entry + 32 <= len(data):
        name_rva = struct.unpack_from("<I", data, entry + 4)[0]
        if not name_rva:
            break
        name = name_at(name_rva)
        if name:
            names.append(name)
        entry += 32
    return names


def _pe_files(package):
    for root, _dirs, files in os.walk(package):
        for name in sorted(files):
            if name.lower().endswith((".exe", ".dll")):
                yield os.path.join(root, name)


def check(package):
    present = {name.lower() for name in os.listdir(package)}
    missing = {}    # dll name (lower case) -> files that import it
    scanned = 0
    for path in _pe_files(package):
        imports = _imported_dlls(path)
        if imports is None:
            continue
        scanned += 1
        for dll in imports:
            if MUST_BE_BUNDLED.match(dll) and dll.lower() not in present:
                missing.setdefault(dll.lower(), []).append(os.path.relpath(path, package))
    if not scanned:
        print(f"FAIL: no .exe or .dll found in {package}")
        return 1
    if missing:
        print(f"FAIL: {len(missing)} DLL(s) are imported but not in the package:")
        for dll in sorted(missing):
            users = missing[dll]
            shown = ", ".join(users[:3]) + (f" and {len(users) - 3} more" if len(users) > 3 else "")
            print(f"  {dll}  (needed by {shown})")
        return 1
    print(f"OK: {scanned} files read, every runtime, Qt and FFmpeg DLL they import is in the package")
    return 0


# --- copying the runtime ----------------------------------------------------

def _visual_studio_roots():
    out = subprocess.run([VSWHERE, "-all", "-products", "*", "-property", "installationPath"],
                         check=True, capture_output=True, text=True).stdout
    return [line.strip() for line in out.splitlines() if line.strip()]


def _version_key(crt_dir):
    # <vs>/VC/Redist/MSVC/<version>/x64/Microsoft.VC<nnn>.CRT
    version = os.path.basename(os.path.dirname(os.path.dirname(crt_dir)))
    return tuple(int(part) if part.isdigit() else -1 for part in version.split("."))


def bundle(package, vs_roots):
    if not os.path.isdir(package):
        print(f"FAIL: not a directory: {package}")
        return 1
    roots = vs_roots or _visual_studio_roots()
    candidates = []
    for root in roots:
        candidates += glob.glob(os.path.join(root, "VC", "Redist", "MSVC", "*", "x64",
                                             "Microsoft.VC*.CRT"))
    candidates = [c for c in candidates if glob.glob(os.path.join(c, "*.dll"))]
    if not candidates:
        print("FAIL: no Microsoft.VC*.CRT folder found under:")
        for root in roots:
            print(f"  {root}")
        return 1
    candidates.sort(key=_version_key)
    for candidate in candidates:
        print(f"found: {candidate}")
    chosen = candidates[-1]
    print(f"using: {chosen}")
    for dll in sorted(glob.glob(os.path.join(chosen, "*.dll"))):
        shutil.copy2(dll, package)
        print(f"  copied {os.path.basename(dll)}")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)
    bundle_cmd = commands.add_parser("bundle")
    bundle_cmd.add_argument("package")
    bundle_cmd.add_argument("--vs-root", action="append", default=[])
    check_cmd = commands.add_parser("check")
    check_cmd.add_argument("package")
    args = parser.parse_args()
    if args.command == "bundle":
        return bundle(args.package, args.vs_root)
    return check(args.package)


if __name__ == "__main__":
    sys.exit(main())
