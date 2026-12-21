#!/usr/bin/env python3
"""Fail when the Flatpak runtime cannot decode what the Video tab must play.

QtMultimedia plays video with the RUNTIME's libavcodec (not with the ffmpeg
executable the manifest builds), so the runtime version in the manifest
decides which clips play. The KDE 6.8 runtime had no HEVC decoder: every
H.265 clip (GoPro GX*.MP4) stayed black with "No SW decoder found".

Run it INSIDE the sandbox, where the library path is the app's:
    flatpak-builder --run build-dir org.unabara.unabara.yml \
        python3 packaging/flatpak/check_playback_decoders.py
"""
import ctypes
import glob
import os
import sys

# What cameras record (H.264, HEVC) and what the app itself exports and may
# be given back (ProRes, VP9).
REQUIRED = ("h264", "hevc", "prores", "vp9")


def main():
    # The soname QtMultimedia's FFmpeg plugin links against is the runtime's;
    # loading it BY SONAME resolves as the plugin's own load does (the codec
    # extension's directory comes first on the sandbox's library path).
    sonames = sorted({os.path.basename(p) for p in glob.glob("/usr/lib/*/libavcodec.so.*")
                      if os.path.basename(p).count(".") == 2})
    if not sonames:
        print("no libavcodec in the runtime: is this run inside the sandbox?")
        return 2
    missing = []
    for soname in sonames:
        lib = ctypes.CDLL(soname)
        lib.avcodec_find_decoder_by_name.restype = ctypes.c_void_p
        lib.avcodec_find_decoder_by_name.argtypes = [ctypes.c_char_p]
        lib.avcodec_version.restype = ctypes.c_uint
        v = lib.avcodec_version()
        print("%s (libavcodec %d.%d.%d)" % (soname, v >> 16, (v >> 8) & 0xFF, v & 0xFF))
        for name in REQUIRED:
            found = bool(lib.avcodec_find_decoder_by_name(name.encode()))
            print("  %-7s decoder: %s" % (name, "yes" if found else "MISSING"))
            if not found:
                missing.append("%s in %s" % (name, soname))
    if missing:
        print("The runtime cannot decode: " + ", ".join(missing))
        return 1
    print("Playback decoders OK (%s)" % ", ".join(REQUIRED))
    return 0


if __name__ == "__main__":
    sys.exit(main())
