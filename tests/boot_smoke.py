#!/usr/bin/env python3
"""App-boot smoke test: launch the real unabara binary headlessly and fail on
QML errors.

Unit tests cover core only — a missing property, a broken component creation
or a bad binding in the QML layer surfaces only at runtime, as stderr lines
referencing a .qml file. This test boots the app offscreen with an isolated
config, lets it settle for a few seconds, terminates it, and fails if the QML
engine reported problems or the process died on its own.

Two boots:
  1. empty config — the fresh-run path (no What's New popup, default template
     load), default appearance;
  2. a config holding only non-default appearance settings — the returning-
     user path, and the proof that Config's look / colour scheme reach the
     theme (the Bindings in main.qml).
Each boot must also print the "UI style: ..." line main.cpp emits after load:
it is the only place the real binary's style wiring is checked.

Usage: boot_smoke.py <path-to-unabara-binary>
Linux-only (config isolation relies on XDG_CONFIG_HOME).

Package mode — the release workflow, on the package it has just built:
    boot_smoke.py --packaged [--style-line-optional] <command> [args...]
A package ships one platform plugin (no "offscreen") and, on Windows and
macOS, keeps its settings where no environment variable reaches. So this
mode starts the app ONCE, as a first run, with the platform plugin the
caller's environment selects, waits for the "UI style: ..." line (a cold
runner is slow) and then lets it settle. The same failures count: an exit
during start-up, a QML error line, a missing "UI style" line. What it is
for: a QML module, a plugin, a font or a style file missing from the
package. --style-line-optional reports a missing "UI style" line without
failing (a Windows GUI program's stderr may not reach a file).
"""

import argparse
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time

SETTLE_SECONDS = 5.0
SHUTDOWN_GRACE_SECONDS = 10.0
# Package mode: how long the "UI style" line may take to appear.
BOOT_LINE_TIMEOUT_SECONDS = 60.0

# Anything the QML engine complains about carries a "<file>.qml:<line>"
# reference (ReferenceError, TypeError, missing types, unresolved properties,
# binding loops, failed component creation...). The engine's own load failure
# doesn't always name a file, so match it explicitly too.
FAIL_PATTERNS = (
    re.compile(r"\.qml:\d+"),
    re.compile(r"QQmlApplicationEngine failed"),
)

# (label, config file content or None, the appearance line the app must print)
BOOTS = (
    ("fresh run", None,
     "UI style: UnabaraStyle look: unabara scheme: system"),
    ("stored appearance", "[ui]\nlook=neutral\ncolorScheme=light\n",
     "UI style: UnabaraStyle look: neutral scheme: light"),
)


def read_lines(path):
    with open(path, "r", errors="replace") as f:
        return f.read().splitlines()


def boot(command, label, config_text, expected_line, packaged=False,
         style_line_optional=False):
    """Boot once in its own isolated state. Returns True when clean."""
    with tempfile.TemporaryDirectory(prefix="unabara-boot-smoke-") as tmp:
        env = dict(os.environ)
        if not packaged:
            env["QT_QPA_PLATFORM"] = "offscreen"
        # Qt builds with journald support (Fedora's system Qt, among others)
        # send messages to the journal, not stderr, when stderr is not a
        # terminal — which made this test blind there: QML errors never
        # reached the captured stderr. Force them onto stderr.
        env["QT_FORCE_STDERR_LOGGING"] = "1"
        # Fully isolated app state: settings, caches, runtime dir. The app
        # must never read or write the developer's real config from a test.
        for var, sub in (("XDG_CONFIG_HOME", "config"), ("XDG_DATA_HOME", "data"),
                         ("XDG_CACHE_HOME", "cache"), ("XDG_RUNTIME_DIR", "runtime")):
            path = os.path.join(tmp, sub)
            os.makedirs(path, mode=0o700, exist_ok=True)
            env[var] = path
        # Desktop-specific theming (e.g. kvantum) is noise for a smoke test.
        env.pop("QT_STYLE_OVERRIDE", None)

        if config_text is not None:
            conf_dir = os.path.join(tmp, "config", "UnabaraProject")
            os.makedirs(conf_dir, exist_ok=True)
            with open(os.path.join(conf_dir, "Unabara.conf"), "w") as conf:
                conf.write(config_text)

        stderr_path = os.path.join(tmp, "stderr.log")
        with open(stderr_path, "wb") as stderr_file:
            proc = subprocess.Popen(command, env=env,
                                    stdout=subprocess.DEVNULL, stderr=stderr_file)
            early_exit = None
            if packaged:
                # The settle time starts when the UI is up, not before.
                deadline = time.monotonic() + BOOT_LINE_TIMEOUT_SECONDS
                while time.monotonic() < deadline:
                    early_exit = proc.poll()
                    if early_exit is not None:
                        break
                    if any("UI style:" in line for line in read_lines(stderr_path)):
                        break
                    time.sleep(0.5)
            # Let the QML engine load and the UI settle; an early exit is a
            # failed boot no matter what stderr says.
            deadline = time.monotonic() + SETTLE_SECONDS
            while early_exit is None and time.monotonic() < deadline:
                early_exit = proc.poll()
                if early_exit is not None:
                    break
                time.sleep(0.2)

            if early_exit is None:
                proc.send_signal(signal.SIGTERM)
                try:
                    proc.wait(timeout=SHUTDOWN_GRACE_SECONDS)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait()

        stderr_lines = read_lines(stderr_path)

    problems = [line for line in stderr_lines
                if any(p.search(line) for p in FAIL_PATTERNS)]

    ok = True
    if early_exit is not None:
        print(f"FAIL [{label}]: app exited on its own during startup (code {early_exit})")
        ok = False
    elif os.name == "nt":
        pass  # no SIGTERM on Windows: the process was ended, its code says nothing
    elif proc.returncode not in (0, -signal.SIGTERM):
        print(f"FAIL [{label}]: app did not shut down cleanly on SIGTERM (code {proc.returncode})")
        ok = False
    if problems:
        print(f"FAIL [{label}]: {len(problems)} QML error line(s) on stderr:")
        for line in problems:
            print(f"  {line}")
        ok = False
    style_checked = any(expected_line in line for line in stderr_lines)
    if not style_checked:
        seen = [line for line in stderr_lines if "UI style:" in line]
        if style_line_optional and not seen:
            print(f"NOTE [{label}]: no 'UI style' line was captured ({len(stderr_lines)} "
                  f"stderr line(s) in all) - the style wiring is NOT checked by this run")
        else:
            print(f"FAIL [{label}]: expected the line '{expected_line}', got {seen or 'no UI style line'}")
            ok = False

    if packaged or not ok:
        print(f"--- full stderr [{label}] (exit code {proc.returncode}) ---")
        print("\n".join(stderr_lines))
    if not ok:
        return False

    print(f"OK [{label}]: app booted, ran {SETTLE_SECONDS:.0f}s and terminated with no QML errors "
          f"({len(stderr_lines)} benign stderr line(s)); "
          + (expected_line if style_checked else "style line NOT captured"))
    return True


def main():
    parser = argparse.ArgumentParser(
        usage="%(prog)s [--packaged [--style-line-optional]] <binary> [args...]")
    parser.add_argument("--packaged", action="store_true")
    parser.add_argument("--style-line-optional", action="store_true")
    parser.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    if not args.command or (len(args.command) != 1 and not args.packaged):
        parser.error("one binary (package mode: a command and its arguments)")
    if args.style_line_optional and not args.packaged:
        parser.error("--style-line-optional is for --packaged")
    binary = args.command[0]
    if not (os.access(binary, os.X_OK) or (args.packaged and shutil.which(binary))):
        sys.exit(f"ERROR: not an executable: {binary}")

    if args.packaged:
        # A relative path with "/" is not a program name to Windows.
        if os.path.exists(binary):
            args.command[0] = os.path.abspath(binary)
        # One boot, the first run: the stored-appearance boot needs a
        # settings file, and only Linux reads one from XDG_CONFIG_HOME.
        label, config_text, expected = BOOTS[0]
        return 0 if boot(args.command, "package, " + label, config_text, expected,
                         packaged=True,
                         style_line_optional=args.style_line_optional) else 1

    results = [boot(args.command, label, config_text, expected)
               for label, config_text, expected in BOOTS]
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
