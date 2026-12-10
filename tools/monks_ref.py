#!/usr/bin/env python3
"""
Chip Gracey's singing demo (reference/monks/SingingDemo.spin), read straight
from the Spin source and run as the Spin interpreter would.

    python tools/monks_ref.py            # writes both files below
    python tools/monks_ref.py --check    # fails if either file is out of date

Writes:
  engine/demo_monks_score.c    the four parts' note bytes and settings, for
                               engine/demo_monks.c
  tests/golden/monks.txt       every frame each part queues with go(), in
                               order: the golden list test_engine checks
                               the C scheduler against

The C scheduler and this model are written separately: this one follows the
Spin code line by line (advance(), set(), go(), ?rnd) and shares nothing with
the C but the score.
"""
import argparse
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SPIN = os.path.join(ROOT, "reference", "monks", "SingingDemo.spin")
SCORE_C = os.path.join(ROOT, "engine", "demo_monks_score.c")
GOLDEN = os.path.join(ROOT, "tests", "golden", "monks.txt")

PARAMS = ["aa", "ga", "gp", "vp", "vr", "f1", "f2", "f3", "f4", "na", "nf", "fa", "ff"]


def read_spin():
    with open(SPIN, encoding="utf-8") as f:
        return f.read()


def con_block(src):
    return src[src.index("\nCON") : src.index("\nOBJ")]


def note_values(src):
    """The CON enumeration of notes: `#0` then name[size] entries in order."""
    con = con_block(src)
    start = con.index("#0")
    end = con.index("#1")
    values, n = {}, 0
    for line in con[start + 2 : end].splitlines():
        line = line.split("'")[0]
        for m in re.finditer(r"(o\d\w+?)(?:\[(\d+)\])?\s*(?:,|$)", line.strip()):
            values[m.group(1)] = n
            n += int(m.group(2)) if m.group(2) is not None else 1
    flags = re.search(r"#1,\s*(\w+),\s*(\w+)", con)
    values[flags.group(1)] = 1
    values[flags.group(2)] = 2
    return values


def spin_int(text):
    text = text.strip().replace("_", "")
    if text.startswith("$"):
        return int(text[1:], 16)
    if text.startswith("%"):
        return int(text[1:], 2)
    return int(text)


def parse(src):
    notes = note_values(src)
    con = con_block(src)
    shift = spin_int(re.search(r"^\s*shift\s*=\s*(-?\d+)", con, re.M).group(1))

    dat = src[src.index("\nDAT") :]
    parts, label = {}, None
    for line in dat.splitlines():
        code = line.split("'")[0].rstrip()
        m = re.match(r"^(\w+)?\s+byte\s+(.+)$", code)
        if not m:
            continue
        if m.group(1):
            label = m.group(1)
            parts.setdefault(label, [])
        if label == "volume":
            continue
        value = 0
        for term in m.group(2).split("+"):
            term = term.strip()
            value += notes[term] if term in notes else spin_int(term)
        parts[label].append(value & 0xFF)
    order = re.search(r"parts\s+word\s+(.+)", dat).group(1)
    order = [w.strip().lstrip("@") for w in order.split(",")]
    volume_text = re.search(r"volume\s+byte\s+(.+)", dat).group(1)
    volumes = [eval(v, {}) for v in volume_text.split(",")]  # "50-10" etc.

    pub = src[src.index("PUB start") : src.index("PRI set_formants")]
    formants = {}
    for m in re.finditer(r"set_formants\((\d),\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+)\)", pub):
        formants[int(m.group(1))] = [int(m.group(k)) // 19 for k in range(2, 6)]
    vp = spin_int(re.search(r"set\(i,\s*vp,\s*(\d+)\)", pub).group(1))
    vr = [int(x) for x in re.search(r"lookupz\(i:\s*([\d,\s]+)\)", pub).group(1).split(",")]
    attenuation = spin_int(re.search(r"set_attenuation\((\d+)\)", pub).group(1))
    knobs = spin_int(re.search(r"knobs\s*:=\s*(%[01_]+)", pub).group(1))
    angle_step = spin_int(re.search(r"angle\[i\]\s*:=\s*i\s*\*\s*(\$\w+)", pub).group(1))
    buffer_size = spin_int(re.search(r"buffer_size\s*=\s*(\$\w+)", con).group(1))

    for name in order:
        assert parts[name][-1] == 0, name
    return {
        "parts": [parts[name] for name in order],
        "names": order,
        "shift": shift,
        "volumes": volumes,
        "formants": [formants[i] for i in range(4)],
        "vp": vp,
        "vr": vr,
        "attenuation": attenuation,
        "knobs": knobs,
        "angle_step": angle_step,
        "buffer_size": buffer_size,
    }


def rnd_forward(x):
    """Spin's ?var, from the interpreter's :rnd routine (Propeller_1_Design,
    interpreter.src): min x,#1, then 32 times shift right, feeding the parity
    of x & %10111 in at the top."""
    x = max(x & 0xFFFFFFFF, 1)
    for _ in range(32):
        c = bin(x & 0b10111).count("1") & 1
        x = (x >> 1) | (c << 31)
    return x


def sar(x, n):
    x &= 0xFFFFFFFF
    if x & 0x80000000:
        x -= 1 << 32
    return x >> n


def run(d):
    """The demo's start and main loop. Returns each part's frames, in order,
    as (time, 13 parameter bytes)."""
    vt = [[0] * 13 for _ in range(4)]
    frames = [[] for _ in range(4)]
    rnd = 0

    def rand():
        nonlocal rnd
        rnd = rnd_forward(rnd)
        return rnd

    def go(t, time):
        frames[t].append((time, list(vt[t])))

    for i in range(4):
        f1, f2, f3, f4 = d["formants"][i]
        vt[i][5:9] = [f1, f2, f3, f4]
    for i in range(4):
        vt[i][PARAMS.index("vp")] = d["vp"]
        vt[i][PARAMS.index("vr")] = d["vr"][i]
        go(i, 1000 + sar(rand(), 24))

    state = [0] * 4
    ga, gp = PARAMS.index("ga"), PARAMS.index("gp")
    while any(s != -1 for s in state):
        for t in range(4):
            if state[t] == -1:
                continue
            vol = d["volumes"][t]
            note = d["parts"][t][state[t]]
            state[t] += 1
            if note:
                vt[t][gp] = ((note & 0xFC) + d["shift"]) & 0xFF
                if note & 1:
                    vt[t][ga] = vol
                    go(t, 200); go(t, 1000)
                    vt[t][ga] = 0
                    go(t, 500); go(t, 750)
                elif note & 2:
                    vt[t][ga] = vol
                    go(t, 200); go(t, 50); go(t, 200); go(t, 50)
                else:
                    time = 200
                    if not vt[t][ga]:
                        go(t, 2)
                        time = 500
                    vt[t][ga] = vol
                    go(t, time)
                    go(t, 1000 - time + sar(rand(), 27))
            else:
                vt[t][ga] = 0
                go(t, 200); go(t, 2000)
                state[t] = -1
    return frames


def score_c(d):
    out = []
    w = out.append
    w("/*")
    w(" * GENERATED by tools/monks_ref.py from reference/monks/SingingDemo.spin.")
    w(" * Do not edit; run the tool again.")
    w(" *")
    w(" * Singing Demo v1.0, by Chip Gracey, Copyright (c) 2006 Parallax, Inc.,")
    w(" * MIT License (full notice in engine/demo_monks.c and the Spin file).")
    w(" *")
    w(" * Each part is the Spin DAT bytes: pitch in 1/48 octave in the top six")
    w(" * bits, +1 for a note followed by a pause, +2 for a half note, 0 ends.")
    w(" */")
    w('#include "demo_monks.h"')
    w("")
    for name, part in zip(d["names"], d["parts"]):
        w("static const uint8_t %s[] VB_DATA = {" % name)
        for i in range(0, len(part), 12):
            w("    " + ", ".join("%3d" % b for b in part[i : i + 12]) + ",")
        w("};")
    w("")
    w("const uint8_t *const monks_part[MONKS_PARTS] VB_DATA = { %s };" % ", ".join(d["names"]))
    w("const uint8_t monks_volume[MONKS_PARTS] VB_DATA = { %s };" % ", ".join(str(v) for v in d["volumes"]))
    w("const uint8_t monks_vibrato_rate[MONKS_PARTS] VB_DATA = { %s };" % ", ".join(str(v) for v in d["vr"]))
    w("const uint8_t monks_formants[MONKS_PARTS][4] VB_DATA = {")
    for f in d["formants"]:
        w("    { %s }," % ", ".join(str(x) for x in f))
    w("};")
    return "\n".join(out) + "\n"


def golden(d, frames):
    out = ["# GENERATED by tools/monks_ref.py from reference/monks/SingingDemo.spin.",
           "# Every frame the singing demo queues, per part, in order:",
           "# part time " + " ".join(PARAMS)]
    for t in range(4):
        for time, par in frames[t]:
            out.append("%d %d %s" % (t, time, " ".join(str(p) for p in par)))
    return "\n".join(out) + "\n"


def header_constants(d):
    return {"MONKS_SHIFT": d["shift"], "MONKS_VIBRATO_DEPTH": d["vp"],
            "MONKS_ATTENUATION": d["attenuation"], "MONKS_KNOBS": d["knobs"],
            "MONKS_ANGLE_STEP": d["angle_step"], "MONKS_BUFFER": d["buffer_size"]}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--check", action="store_true", help="fail if the outputs are out of date")
    args = ap.parse_args()
    d = parse(read_spin())
    frames = run(d)
    files = {SCORE_C: score_c(d), GOLDEN: golden(d, frames)}

    # The header's constants are hand-written; make sure they match the Spin.
    with open(os.path.join(ROOT, "engine", "demo_monks.h"), encoding="utf-8") as f:
        header = f.read()
    for name, value in header_constants(d).items():
        m = re.search(r"#define %s\s+\(?(-?0x[0-9A-Fa-f]+|-?\d+)\)?" % name, header)
        if not m or int(m.group(1), 0) != value:
            sys.exit("engine/demo_monks.h: %s should be %d" % (name, value))

    stale = []
    for path, text in files.items():
        old = None
        if os.path.exists(path):
            with open(path, encoding="utf-8", newline="") as f:
                old = f.read().replace("\r\n", "\n")
        if old != text:
            stale.append(path)
            if not args.check:
                with open(path, "w", encoding="utf-8", newline="\n") as f:
                    f.write(text)
    if args.check and stale:
        sys.exit("out of date: " + ", ".join(os.path.relpath(p, ROOT) for p in stale))
    steps = [sum(t for t, _ in fr) for fr in frames]
    for name, fr, s in zip(d["names"], frames, steps):
        print("%-8s %3d frames, %6d steps = %.1f s" % (name, len(fr), s, s * 0.0007))
    for path in stale:
        if not args.check:
            print("wrote", os.path.relpath(path, ROOT))


if __name__ == "__main__":
    main()
