#!/usr/bin/env python3
"""
Chip Gracey's singing demos, read straight from the Spin sources and run as
the Spin interpreter would: the hymn on vowels (reference/monks/SingingDemo.spin)
and the same hymn sung on the word "seven" (reference/seven/SingingDemoSeven.spin).

    python tools/monks_ref.py            # writes both files below
    python tools/monks_ref.py --check    # fails if either file is out of date

Writes:
  engine/demo_monks_score.c    the four parts' note bytes and both demos'
                               settings, for engine/demo_monks.c, and where
                               each note started on the Propeller, for the
                               arranger's ORIGINAL stagger (engine/arrange.c)
  tests/golden/monks.txt       every frame each part queues with go(), in
  tests/golden/seven.txt       order, for each demo: the golden lists
                               test_engine checks the C scheduler against
  tests/golden/onsets.txt      where each note's first frame started, which
                               test_engine checks against the C demo playing

The C scheduler and this model are written separately: this one follows the
Spin code (advance(), set(), go(), ?rnd), and runs Seven's seven() routine by
reading its statements out of the Spin file, so it shares nothing with the C
but the score and the tables.
"""
import argparse
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SPIN = os.path.join(ROOT, "reference", "monks", "SingingDemo.spin")
SEVEN_SPIN = os.path.join(ROOT, "reference", "seven", "SingingDemoSeven.spin")
SCORE_C = os.path.join(ROOT, "engine", "demo_monks_score.c")
GOLDEN = os.path.join(ROOT, "tests", "golden", "monks.txt")
SEVEN_GOLDEN = os.path.join(ROOT, "tests", "golden", "seven.txt")
ONSETS_GOLDEN = os.path.join(ROOT, "tests", "golden", "onsets.txt")

# The arranger's grid: ticks to the beat, and each piece's beat in 700 us
# steps, the length of a plain note (the hymn's 200 + 800; one "seven" at
# pace 100, which main() checks against the Spin).
TICKS_PER_BEAT = 24
BEAT_STEPS = {"hymn": 1000, "seven": 1375}
# The Spin's go() waited while its tract held this many frames.
QUEUE_LIMIT = 8
MAX_NOTES = 0  # the longest part, its closing 0 too: set by main()

PARAMS = ["aa", "ga", "gp", "vp", "vr", "f1", "f2", "f3", "f4", "na", "nf", "fa", "ff"]


def read_spin(path=SPIN):
    with open(path, encoding="utf-8") as f:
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


def dat_table(src, name):
    """A `name byte|word a, b, ...` table from the DAT section."""
    m = re.search(r"^%s\s+(?:byte|word)\s+(.+)$" % name, src, re.M)
    return [spin_int(v) for v in m.group(1).split("'")[0].split(",")]


def parse_seven(src, hymn):
    """Seven's settings, and its seven() routine as a list of statements."""
    seven_parts = parse_score_only(src)
    assert seven_parts == hymn["parts"], "Seven's score differs from the hymn's"
    pub = src[src.index("PUB start") : src.index("PRI set_formants")]
    vr = re.search(r"set\(vr,\s*(\d+)\s*\+\s*tract\s*<<\s*(\d+)\)", pub)
    body = src[src.index("PRI seven(pace)") : src.index("\nDAT")]
    statements = []
    for line in body.splitlines()[1:]:
        code = line.split("'")[0].strip()
        if code:
            statements.append(code)
    pace = re.search(r"if note & 1.*?seven\((\d+)\)\s*go\((\d+)\).*?elseif note & 2.*?seven\((\d+)\).*?else\s*seven\((\d+)\)",
                     src, re.S)
    return {
        "vp": spin_int(re.search(r"set\(vp,\s*(\d+)\)", pub).group(1)),
        "vr_base": int(vr.group(1)), "vr_shift": int(vr.group(2)),
        "hivol": dat_table(src, "hivol"), "lowvol": dat_table(src, "lowvol"),
        "angles": dat_table(src, "angles"),
        "shift": spin_int(re.search(r"^\s*shift\s*=\s*(-?\d+)", con_block(src), re.M).group(1)),
        "pause_pace": int(pace.group(1)), "pause_go": int(pace.group(2)),
        "half_pace": int(pace.group(3)), "normal_pace": int(pace.group(4)),
        "statements": statements,
    }


def parse_score_only(src):
    notes = note_values(src)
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
        if label not in ("soprano", "alto", "tenor", "basso"):
            continue
        value = 0
        for term in m.group(2).split("+"):
            term = term.strip()
            value += notes[term] if term in notes else spin_int(term)
        parts[label].append(value & 0xFF)
    order = re.search(r"parts\s+word\s+(.+)", dat).group(1)
    return [parts[w.strip().lstrip("@")] for w in order.split(",")]


def spin_expr(expr, env):
    """A Spin expression from seven(): numbers, $hex, + - / >> << and the
    tables indexed by tract. In Spin << and >> bind tighter than + and -."""
    e = re.sub(r"\$([0-9A-Fa-f]+)", lambda m: str(int(m.group(1), 16)), expr)
    e = re.sub(r"(\w+)\[tract\]", lambda m: str(env[m.group(1)][env["tract"]]), e)
    e = e.replace("tract", str(env["tract"]))
    e = re.sub(r"(\w+)\s*(<<|>>)\s*(\w+)", r"(\1\2\3)", e)
    e = e.replace("/", "//")
    assert re.fullmatch(r"[0-9+\-*/()<> ]+", e), expr
    return eval(e, {})


def run_seven(d, s7):
    """Seven: start sets vibrato; each note is the seven() routine at a pace
    (pausenote adds a long go). Frames as (steps after pace, 13 bytes)."""
    vt = [[0] * 13 for _ in range(4)]
    frames = [[] for _ in range(4)]
    pace = [100] * 4
    for t in range(4):
        vt[t][PARAMS.index("vp")] = s7["vp"]
        vt[t][PARAMS.index("vr")] = s7["vr_base"] + (t << s7["vr_shift"])

    order, firsts = [], [[] for _ in range(4)]

    def go(t, time):
        frames[t].append((max(time * 100 // pace[t], 2), list(vt[t])))
        order.append(t)

    def seven(t, p):
        env = {"tract": t, "hivol": s7["hivol"], "lowvol": s7["lowvol"]}
        for st in s7["statements"]:
            m = re.fullmatch(r"v\[tract\]\.set_pace\(pace\)", st)
            if m:
                pace[t] = p
                continue
            m = re.fullmatch(r"set_formants\((.+)\)", st)
            if m:
                for i, v in enumerate(m.group(1).split(",")):
                    vt[t][PARAMS.index("f1") + i] = (int(v) // (19 - t)) & 0xFF
                continue
            m = re.fullmatch(r"set\((\w+),\s*(.+)\)", st)
            if m:
                vt[t][PARAMS.index(m.group(1))] = spin_expr(m.group(2), env) & 0xFF
                continue
            m = re.fullmatch(r"go\((.+)\)", st)
            if m:
                go(t, spin_expr(m.group(1), env))
                continue
            raise ValueError("seven(): " + st)

    state = [0] * 4
    gp = PARAMS.index("gp")
    while any(st != -1 for st in state):
        for t in range(4):
            if state[t] == -1:
                continue
            note = d["parts"][t][state[t]]
            state[t] += 1
            firsts[t].append(len(frames[t]))
            if note:
                vt[t][gp] = ((note & 0xFC) + s7["shift"]) & 0xFF
                if note & 1:
                    seven(t, s7["pause_pace"])
                    go(t, s7["pause_go"])
                elif note & 2:
                    seven(t, s7["half_pace"])
                else:
                    seven(t, s7["normal_pace"])
            else:
                state[t] = -1
    return frames, order, firsts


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

    order, firsts = [], [[] for _ in range(4)]

    def go(t, time):
        frames[t].append((time, list(vt[t])))
        order.append(t)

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
            firsts[t].append(len(frames[t]))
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
    return frames, order, firsts


def onsets(frames, order, firsts):
    """When each note started on the Propeller, in 700 us steps from the
    start: the Spin loop queues frames in `order`, waiting in go() while the
    tract holds QUEUE_LIMIT frames; each tract plays its frames one after
    another and waits, silent, when it runs dry. A note starts with its
    first frame; a note with none (Seven's end) where the part's last frame
    ends. Returns [part][note] -> (first frame index, start in steps)."""
    now = 0
    ends = [[] for _ in range(4)]     # end times of the frames each tract holds
    last = [0] * 4
    start = [[] for _ in range(4)]
    taken = [0] * 4
    for t in order:
        ends[t] = [e for e in ends[t] if e > now]
        while len(ends[t]) >= QUEUE_LIMIT:
            now = ends[t][0]
            ends[t] = [e for e in ends[t] if e > now]
        time = frames[t][taken[t]][0]
        taken[t] += 1
        begin = max(now, last[t])
        last[t] = begin + time
        ends[t].append(last[t])
        start[t].append(begin)
    out = []
    for t in range(4):
        notes = []
        for i in firsts[t]:
            notes.append((i, start[t][i] if i < len(start[t]) else last[t]))
        out.append(notes)
    return out


def ticks(steps, piece):
    return (steps * TICKS_PER_BEAT * 2 + BEAT_STEPS[piece]) // (2 * BEAT_STEPS[piece])


def score_c(d, s7, starts):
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
    w("")
    w("/* Singing Demo (Seven) v1.0, same author, year and terms: the same score,")
    w(" * each note sung as the word \"seven\". */")
    w("const uint8_t seven_hivol[MONKS_PARTS] VB_DATA = { %s };" % ", ".join(str(v) for v in s7["hivol"]))
    w("const uint8_t seven_lowvol[MONKS_PARTS] VB_DATA = { %s };" % ", ".join(str(v) for v in s7["lowvol"]))
    w("const uint16_t seven_angle[MONKS_PARTS] VB_DATA = { %s };" % ", ".join("0x%04X" % v for v in s7["angles"]))
    w("")
    w("/* Where each note (each score byte, the closing 0 too) started when the")
    w(" * Propeller played the piece: in ticks, %d to the beat, at the piece's own" % TICKS_PER_BEAT)
    w(" * tempo, from a model of the Spin loop waiting on full tracts. The")
    w(" * arranger's ORIGINAL stagger plays the notes here. */")
    w("const uint16_t monks_onset[2][MONKS_PARTS][MONKS_MAX_NOTES] VB_DATA = {")
    for piece in ("hymn", "seven"):
        w("    {")
        for t in range(4):
            row = [ticks(s, piece) for _, s in starts[piece][t]]
            row += [row[-1]] * (MAX_NOTES - len(row))
            w("        {")
            for i in range(0, len(row), 12):
                w("            " + ", ".join("%4d" % v for v in row[i : i + 12]) + ",")
            w("        },")
        w("    },")
    w("};")
    return "\n".join(out) + "\n"


def onsets_golden(starts):
    out = ["# GENERATED by tools/monks_ref.py from the two Spin files.",
           "# Where each note's first frame started when the Propeller played it,",
           "# from a model of the Spin loop (see onsets()): the piece (0 hymn,",
           "# 1 seven), part, note (score byte), first frame index, start in",
           "# 700 us steps, and the same in the arranger's ticks.",
           "# piece part note frame steps ticks"]
    for n, piece in enumerate(("hymn", "seven")):
        for t in range(4):
            for k, (i, s) in enumerate(starts[piece][t]):
                out.append("%d %d %d %d %d %d" % (n, t, k, i, s, ticks(s, piece)))
    return "\n".join(out) + "\n"


def golden(source, frames):
    out = ["# GENERATED by tools/monks_ref.py from %s." % source,
           "# Every frame the demo queues, per part, in order, with its length in",
           "# 700 us steps after the pace:",
           "# part steps " + " ".join(PARAMS)]
    for t in range(4):
        for time, par in frames[t]:
            out.append("%d %d %s" % (t, time, " ".join(str(p) for p in par)))
    return "\n".join(out) + "\n"


def header_constants(d, s7):
    return {"MONKS_MAX_NOTES": MAX_NOTES, "MONKS_BEAT_STEPS": BEAT_STEPS["hymn"],
            "SEVEN_BEAT_STEPS": BEAT_STEPS["seven"], "MONKS_TICKS_PER_BEAT": TICKS_PER_BEAT,
            "MONKS_SHIFT": d["shift"], "MONKS_VIBRATO_DEPTH": d["vp"],
            "MONKS_ATTENUATION": d["attenuation"], "MONKS_KNOBS": d["knobs"],
            "MONKS_ANGLE_STEP": d["angle_step"], "MONKS_BUFFER": d["buffer_size"],
            "SEVEN_SHIFT": s7["shift"], "SEVEN_VIBRATO_DEPTH": s7["vp"],
            "SEVEN_VIBRATO_RATE": s7["vr_base"], "SEVEN_VIBRATO_STEP": 1 << s7["vr_shift"],
            "SEVEN_PAUSE_PACE": s7["pause_pace"], "SEVEN_PAUSE_TIME": s7["pause_go"],
            "SEVEN_HALF_PACE": s7["half_pace"], "SEVEN_NORMAL_PACE": s7["normal_pace"]}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--check", action="store_true", help="fail if the outputs are out of date")
    args = ap.parse_args()
    d = parse(read_spin())
    s7 = parse_seven(read_spin(SEVEN_SPIN), d)
    global MAX_NOTES
    MAX_NOTES = max(len(p) for p in d["parts"])
    frames, order, firsts = run(d)
    frames7, order7, firsts7 = run_seven(d, s7)
    # A plain note of Seven, at pace 100, is its beat.
    plain = d["parts"][0].index(next(b for b in d["parts"][0] if b and not b & 3))
    i = firsts7[0][plain]
    if sum(t for t, _ in frames7[0][i : firsts7[0][plain + 1]]) != BEAT_STEPS["seven"]:
        sys.exit("BEAT_STEPS['seven'] does not match one 'seven' at pace 100")
    starts = {"hymn": onsets(frames, order, firsts), "seven": onsets(frames7, order7, firsts7)}
    files = {SCORE_C: score_c(d, s7, starts),
             GOLDEN: golden("reference/monks/SingingDemo.spin", frames),
             SEVEN_GOLDEN: golden("reference/seven/SingingDemoSeven.spin", frames7),
             ONSETS_GOLDEN: onsets_golden(starts)}

    # The header's constants are hand-written; make sure they match the Spin.
    with open(os.path.join(ROOT, "engine", "demo_monks.h"), encoding="utf-8") as f:
        header = f.read()
    for name, value in header_constants(d, s7).items():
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
    for title, fs in (("hymn", frames), ("seven", frames7)):
        for name, fr in zip(d["names"], fs):
            s = sum(t for t, _ in fr)
            print("%-5s %-8s %4d frames, %6d steps = %.1f s" % (title, name, len(fr), s, s * 0.0007))
    for path in stale:
        if not args.check:
            print("wrote", os.path.relpath(path, ROOT))


if __name__ == "__main__":
    main()
