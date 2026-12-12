#!/usr/bin/env python3
"""Finish the Verbalizer's install page after `sdk\\Build.ps1 -Package`.

    python firmware/finish_install_page.py <path to the built .html>

M-VAVE's page checks the stock sample bank after an update and, when the
device does not answer (the Verbalizer has no sampler), says "Firmware
updated, but sample initialization is incomplete. Write the built-in bank
from the sampler page." That sends players to write a sample bank, which the
Verbalizer does not use and which can reach the sector where it keeps its
SAVE. This replaces that step, in the built page only, with a short
Verbalizer quick start.

The page's source, sdk/Update.html.in, is one of the SDK files Build.ps1
checks by hash, so the change is made here, after the build, and not in the
patch. The script refuses to write anything unless the code it replaces is
found exactly once, so a new SDK cannot be changed by accident. Running it
twice is harmless.

The page is M-VAVE's (GPL-3.0); so is the page this writes. This script is
MIT, like the rest of firmware/ outside the patch.
"""
import sys

SAMPLES_STEP = (
    "try {status('固件已更新，正在检查采样区…');await FM1EnsureSamples({\n"
    "        sampleInfo:()=>deviceProject(l=>l.query(11),false,true),\n"
    "        samplesWrite:(data,progress)=>writeDeviceSamples(data,progress,undefined,true)\n"
    "      });updateResult='ready';status('固件与采样区均已就绪。',100);}"
)

QUICK_START = (
    "Verbalizer installed. Quick start: SEQ opens PARTS and SONG; PLAY plays "
    "the song chosen there (ARR 2-6 start as examples). SEL makes the keys sing "
    "the part shown on PARTS. REC on PARTS records that part a phrase from the "
    "keys (stagger OFF or CANON). SAVE keeps it all. The Verbalizer has no "
    "sampler: it needs no sample bank, and writing one can erase its SAVE."
)

VERBALIZER_STEP = (
    "try {/* Verbalizer: no sample bank to check (firmware/finish_install_page.py) */"
    "updateResult='ready';status('" + QUICK_START + "',100);}"
)


def main(argv):
    if len(argv) != 2:
        print(__doc__.strip().splitlines()[2].strip(), file=sys.stderr)
        return 2
    path = argv[1]
    with open(path, encoding="utf-8", newline="") as f:
        page = f.read()
    if VERBALIZER_STEP in page and SAMPLES_STEP not in page:
        print("already finished:", path)
        return 0
    # the built page may use CRLF; match either
    found = [s for s in (SAMPLES_STEP, SAMPLES_STEP.replace("\n", "\r\n")) if page.count(s) == 1]
    if len(found) != 1:
        print("the sample-bank step was not found exactly once; nothing written", file=sys.stderr)
        return 1
    page = page.replace(found[0], VERBALIZER_STEP)
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(page)
    print("finished:", path)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
