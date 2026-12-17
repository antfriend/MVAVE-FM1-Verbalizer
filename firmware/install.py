#!/usr/bin/env python3
"""Put the Verbalizer into a checkout of M-VAVE's open FM-1 firmware.

    python firmware/install.py [path to fm1_open checkout]   (default: ../fm1_open_only)

The Verbalizer becomes the whole instrument:

  1. copies the engine (engine/*.c, *.h) and the glue (firmware/fm1_verbalizer.*)
     into app/verbalizer/, where the SDK's build compiles every .c file, and
     with them the source of engine/voice_tables.h: the phonemes' TTDB and
     tools/phonemes.py, which makes the header from it;
  2. deletes the stock project, sample, DX7, MIDI, transfer and screen sources
     and puts the small files of firmware/only/ in their place;
  3. applies firmware/fm1_open_only.patch, which makes the audio interrupt and
     the browser simulator render the Verbalizer alone, names its two
     flash sectors and sets its update identity (FM-1_8410001).

`--only` is still accepted, for older instructions; it changes nothing.

Running it again refreshes the copied files and leaves the rest alone. Then
build with the SDK:

    powershell -ExecutionPolicy Bypass -File sdk\\Build.ps1 -FirmwareOnly -Toolchain C:\\JL\\pi32

The patch was made against fm1_open commit 4c7496d (V14).
"""
import glob
import os
import shutil
import subprocess
import sys

EXPECTED_COMMIT = "4c7496d"
# Stock sources the Verbalizer-only build has no use for. Four of them are
# replaced by the files of the same name in firmware/only/app.
ONLY_REMOVED = ["project.c", "presets.c", "samples.c", "transfer.c", "fm_library.c",
                "fm_factory.c", "fm_factory.inc", "midi_router.c", "screen.c"]
ONLY_MARKER = "The screen of the Verbalizer-only firmware"

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)


def git(sdk, *args, check=True):
    return subprocess.run(["git", "-C", sdk] + list(args), check=check,
                          capture_output=True, text=True)


def copy_sources(sdk):
    target = os.path.join(sdk, "app", "verbalizer")
    os.makedirs(target, exist_ok=True)
    files = (glob.glob(os.path.join(REPO, "engine", "*.[ch]")) +
             glob.glob(os.path.join(HERE, "fm1_verbalizer*.[ch]")) +
             [os.path.join(REPO, "engine", "phonemes.ttdb.md"),
              os.path.join(REPO, "tools", "phonemes.py")])
    for path in files:
        shutil.copy2(path, target)
    print("copied %d source files to %s" % (len(files), target))


def apply_patch(sdk, name):
    patch = os.path.join(HERE, name)
    if git(sdk, "apply", "--reverse", "--check", patch, check=False).returncode == 0:
        print("patch already applied")
        return
    result = git(sdk, "apply", "--check", patch, check=False)
    if result.returncode != 0:
        sys.exit("%s does not apply to this checkout:\n%s" % (name, result.stderr))
    git(sdk, "apply", patch)
    print("applied " + name)


def is_only(sdk):
    """True if this checkout already holds the Verbalizer-only build."""
    screen = os.path.join(sdk, "app", "screen.c")
    return os.path.isfile(screen) and ONLY_MARKER in open(screen, encoding="utf-8").read()


def replace_stock_sources(sdk):
    app = os.path.join(sdk, "app")
    if not is_only(sdk):
        if os.path.isdir(os.path.join(app, "verbalizer")) and \
                "verbalizer" in open(os.path.join(app, "screen.c"), encoding="utf-8").read():
            sys.exit("%s holds the old combined build, which is no longer supported. "
                     "Use a fresh checkout at commit %s." % (sdk, EXPECTED_COMMIT))
        for name in ONLY_REMOVED:
            path = os.path.join(app, name)
            if os.path.exists(path):
                os.remove(path)
        print("removed %d stock source files" % len(ONLY_REMOVED))
    copied = 0
    for folder, _, names in os.walk(os.path.join(HERE, "only")):
        target = os.path.join(sdk, os.path.relpath(folder, os.path.join(HERE, "only")))
        for name in names:
            shutil.copy2(os.path.join(folder, name), target)
            copied += 1
    print("copied %d replacement files from firmware/only" % copied)


def main():
    args = [a for a in sys.argv[1:] if a != "--only"]
    default = os.path.join(REPO, "..", "fm1_open_only")
    sdk = os.path.abspath(args[0] if args else default)
    if not os.path.isfile(os.path.join(sdk, "sdk", "Build.ps1")):
        sys.exit("%s is not an fm1_open checkout" % sdk)
    base = git(sdk, "merge-base", "HEAD", EXPECTED_COMMIT, check=False).stdout.strip()
    if not base.startswith(EXPECTED_COMMIT):
        print("warning: this checkout does not contain commit %s; the patch may not fit" % EXPECTED_COMMIT)
    copy_sources(sdk)
    replace_stock_sources(sdk)
    apply_patch(sdk, "fm1_open_only.patch")
    print("done. Build with sdk\\Build.ps1 -FirmwareOnly (see firmware/README.md).")


if __name__ == "__main__":
    main()
