#!/usr/bin/env python3
"""
The Verbalizer's phonemes and words, from their TTDB.

    python tools/phonemes.py            # checks the TTDB, writes the header
    python tools/phonemes.py --check    # fails if the header is out of date

engine/phonemes.ttdb.md is the source of every value the voice gives its
tract: the original's vowels, the added consonants and the words. This tool
reads it as the TTDB RFCs define the format (RFCs/TTDB-RFC-0001 to 0005),
checks it against itself and against engine/voice.h, and writes
engine/voice_tables.h, which voice.c includes. Edit the TTDB, never the
header.

A record's values are on machine lines, a bold kind and then key:value
fields; everything else in a record is prose for people:

  **PHONEME** number:<n>[,<n>] enum:<VB_PH_ name> screen:<FM-1 name> [values:code]
  **VOWEL** f1_hz: f2_hz: f3_hz: f4_hz: aa:              the original's phonemes 3-8
  **TABLE_VOWEL** index: f1_hz: f2_hz: f3_hz: f4_hz:     its vowel table, phonemes 9-19
  **SOUND** id: slot: (f1_hz: f2_hz: f3_hz: f4_hz: | formants:keep)
            voice: aa: fa: ff_hz: na: nf_hz:              an added sound
  **WORD** number: screen: [values:code]                 a word of Words mode
  **STEP** sound:<id> time:<n>|len<n> pitch:<semitones>  one step of a word, in order

values:code marks a sound that voice.c's code makes (silence, FORMANT, noise,
blah, the sustained ah): the TTDB describes it and the code holds its numbers.

firmware/install.py copies the TTDB and this tool into the firmware's
app/verbalizer/ with the engine, so that the firmware's source carries them.
There the tool finds its files beside itself.
"""
import argparse
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
if os.path.exists(os.path.join(HERE, "phonemes.ttdb.md")):
    ENGINE = HERE                                  # the firmware's app/verbalizer/
    ROOT = os.path.dirname(os.path.dirname(HERE))
else:
    ROOT = os.path.dirname(HERE)                   # this repository: tools/ and engine/
    ENGINE = os.path.join(ROOT, "engine")
TTDB = os.path.join(ENGINE, "phonemes.ttdb.md")
VOICE_H = os.path.join(ENGINE, "voice.h")
HEADER = os.path.join(ENGINE, "voice_tables.h")


def show(path):
    """A path as the messages give it: from the top of the repository."""
    return os.path.relpath(path, ROOT).replace(os.sep, "/")

MMPDB_KEYS = ["db_id", "db_name", "coord_increment", "collision_policy", "timestamp_kind", "umwelt",
              "umwelt_id", "role", "perspective", "scope", "globe", "frame", "origin", "mapping",
              "cursor_policy", "max_preview_chars", "max_nodes", "typed_edges", "enabled", "syntax"]
EW_RANGE = {"conf": 255, "rev": 65535, "sal": 255, "touched": 0xFFFFFFFF}
FIELDS = {
    "PHONEME": ({"number", "enum", "screen"}, {"values"}),
    "VOWEL": ({"f1_hz", "f2_hz", "f3_hz", "f4_hz", "aa"}, set()),
    "TABLE_VOWEL": ({"index", "f1_hz", "f2_hz", "f3_hz", "f4_hz"}, set()),
    "SOUND": ({"id", "slot", "voice", "aa", "fa", "ff_hz", "na", "nf_hz"},
              {"f1_hz", "f2_hz", "f3_hz", "f4_hz", "formants"}),
    "WORD": ({"number", "screen"}, {"values"}),
    "STEP": ({"sound", "time", "pitch"}, set()),
}
FORMANTS = ("f1_hz", "f2_hz", "f3_hz", "f4_hz")
HEADER_RE = re.compile(r"^@LAT(-?\d+)LON(-?\d+) \| created:(\d+) \| updated:(\d+) \| relates:(\S*)$")
EDGE_RE = re.compile(r"^([a-z_]+)>(@LAT-?\d+LON-?\d+)$")
LINE_RE = re.compile(r"^\*\*([A-Z_]+)\*\*((?: [a-z0-9_]+:\S+)+)\s*$")

errors = []


def fail(where, message):
    errors.append("%s: %s" % (where, message))


def units(hz, step):
    """What HZ()/HZ2() and setformants() make of a frequency: the tract's units, truncated."""
    return hz * 100 // step


# ---- reading ---------------------------------------------------------------

def read_ttdb(path):
    with open(path, encoding="utf-8") as f:
        text = f.read().replace("\r\n", "\n")
    lines = text.split("\n")
    if not lines or not lines[0].startswith("# "):
        fail("file", "the first line must be the title, '# ...' (TTDB-RFC-0001 §1)")
    blocks = {}
    for name in ("mmpdb", "cursor"):
        m = re.search(r"^```%s\n(.*?)^```$" % name, text, re.S | re.M)
        if not m:
            fail("file", "no ```%s block (TTDB-RFC-0001 §1)" % name)
            continue
        blocks[name] = (m.group(1), m.end())
    if "mmpdb" in blocks:
        for key in MMPDB_KEYS:
            if not re.search(r"^\s*%s:" % key, blocks["mmpdb"][0], re.M):
                fail("mmpdb", "no '%s' (TTDB-RFC-0001 §2)" % key)
        if not re.search(r'^\s*syntax: "type>@TARGET_ID"\s*$', blocks["mmpdb"][0], re.M):
            fail("mmpdb", "typed_edges.syntax must be \"type>@TARGET_ID\"")
    if "cursor" in blocks and "mmpdb" in blocks and blocks["cursor"][1] < blocks["mmpdb"][1]:
        fail("file", "the cursor block must follow the mmpdb block (TTDB-RFC-0001 §1)")
    rest = text[blocks["cursor"][1]:] if "cursor" in blocks else ""
    chunks = re.split(r"^---$", rest, flags=re.M)
    if chunks and chunks[0].strip():
        fail("file", "text between the cursor block and the first record")
    records = [parse_record(c) for c in chunks[1:]]
    return text, blocks, [r for r in records if r]


def parse_record(chunk):
    lines = chunk.strip("\n").split("\n")
    m = HEADER_RE.match(lines[0]) if lines else None
    if not m:
        fail("record", "bad header line %r (TTDB-RFC-0001 §3)" % (lines[0] if lines else ""))
        return None
    rid = "@LAT%sLON%s" % (m.group(1), m.group(2))
    r = {"id": rid, "created": int(m.group(3)), "updated": int(m.group(4)),
         "edges": [], "ew": {}, "lines": [], "title": None}
    if m.group(5):
        for e in m.group(5).split(","):
            em = EDGE_RE.match(e)
            if not em:
                fail(rid, "bad edge %r (type>@TARGET_ID)" % e)
            else:
                r["edges"].append((em.group(1), em.group(2)))
    body = lines[1:]
    if body and body[0] == "[ew]":
        try:
            end = body.index("[/ew]")
        except ValueError:
            fail(rid, "an [ew] block with no [/ew] (TTDB-RFC-0005 §4.1)")
            end = 0
        for line in body[1:end]:
            km = re.fullmatch(r"([a-z]{1,16}):(\d+)", line)
            if km and km.group(1) in EW_RANGE:
                if int(km.group(2)) > EW_RANGE[km.group(1)]:
                    fail(rid, "[ew] %s out of range" % km.group(1))
                r["ew"][km.group(1)] = int(km.group(2))
        body = body[end + 1:]
    for line in body:
        if line.startswith("## ") and r["title"] is None:
            r["title"] = line[3:].strip()
        lm = LINE_RE.match(line)
        if lm and lm.group(1) in FIELDS:
            kind = lm.group(1)
            fields = dict(f.split(":", 1) for f in lm.group(2).split())
            need, may = FIELDS[kind]
            missing, unknown = need - set(fields), set(fields) - need - may
            if missing or unknown:
                fail(rid, "**%s** line: %s" % (kind, ", ".join(
                    ["no " + k for k in sorted(missing)] + ["unknown " + k for k in sorted(unknown)])))
                continue
            r["lines"].append((kind, fields))
        elif line.startswith("**") and re.match(r"^\*\*[A-Z_]+\*\*", line):
            fail(rid, "unknown machine line %r" % line)
    if not r["title"]:
        fail(rid, "no '## ' title")
    return r


def integer(rid, fields, key, low, high):
    try:
        v = int(fields[key])
    except ValueError:
        fail(rid, "%s:%s is not a number" % (key, fields[key]))
        return low
    if not low <= v <= high:
        fail(rid, "%s:%d is outside %d..%d" % (key, v, low, high))
    return v


def frequency(rid, fields, key, step):
    """A frequency the engine converts to a byte: refuse one that would wrap,
    which is the bug Voice.spin's vowel table had."""
    v = integer(rid, fields, key, 0, 65535)
    if units(v, step) > 255:
        fail(rid, "%s:%d is %d units, more than a byte holds (largest %d Hz)" %
             (key, v, units(v, step), (256 * step - 1) // 100))
    return v


# ---- the model ---------------------------------------------------------------

def build(records, blocks):
    by_id = {}
    for r in records:
        if r["id"] in by_id:
            fail(r["id"], "two records have this id (TTDB-RFC-0004)")
        by_id[r["id"]] = r
    for r in records:
        for kind, target in r["edges"]:
            if target not in by_id:
                fail(r["id"], "%s>%s: no such record" % (kind, target))
    if "cursor" in blocks:
        sel = re.findall(r"^\s*-\s*(@LAT-?\d+LON-?\d+)\s*$", blocks["cursor"][0], re.M)
        prev = re.findall(r"^\s*(@LAT-?\d+LON-?\d+):", blocks["cursor"][0], re.M)
        for s in sel:
            if s not in by_id:
                fail("cursor", "selected %s: no such record" % s)
            if s not in prev:
                fail("cursor", "selected %s has no preview (TTDB-RFC-0002 §3)" % s)

    m = {"phonemes": {}, "vowels": {}, "table": {}, "sounds": {}, "words": {}}
    for r in records:
        rid, kinds = r["id"], [k for k, _ in r["lines"]]
        for kind in set(kinds):
            if kinds.count(kind) > 1 and kind != "STEP":
                fail(rid, "more than one **%s** line" % kind)
        f = dict(r["lines"])
        code = False
        if "PHONEME" in f:
            p = f["PHONEME"]
            code = p.get("values") == "code"
            if "values" in p and not code:
                fail(rid, "values:%s (only values:code)" % p["values"])
            try:
                numbers = [int(n) for n in p["number"].split(",")]
            except ValueError:
                fail(rid, "number:%s" % p["number"])
                numbers = []
            for n in numbers:
                if n in m["phonemes"]:
                    fail(rid, "phoneme %d is also %s" % (n, m["phonemes"][n]["id"]))
                m["phonemes"][n] = {"id": rid, "enum": p["enum"], "screen": p["screen"],
                                    "numbers": numbers, "code": code, "record": r}
        if "VOWEL" in f:
            v = f["VOWEL"]
            m["vowels"][rid] = [frequency(rid, v, k, 1953) for k in FORMANTS] + [integer(rid, v, "aa", 0, 255)]
        if "TABLE_VOWEL" in f:
            v = f["TABLE_VOWEL"]
            i = integer(rid, v, "index", 0, 255)
            if i in m["table"]:
                fail(rid, "table index %d twice" % i)
            m["table"][i] = {"id": rid, "hz": [frequency(rid, v, k, 1953) for k in FORMANTS]}
        if "SOUND" in f:
            s = f["SOUND"]
            keep = s.get("formants") == "keep"
            if "formants" in s and not keep:
                fail(rid, "formants:%s (only formants:keep)" % s["formants"])
            if keep and any(k in s for k in FORMANTS):
                fail(rid, "formants:keep and formant values too")
            if not keep and not all(k in s for k in FORMANTS):
                fail(rid, "needs f1_hz..f4_hz or formants:keep")
            hz = None if keep or not all(k in s for k in FORMANTS) else \
                [frequency(rid, s, k, 1953) for k in FORMANTS]
            if hz and units(hz[0], 1953) == 0:
                fail(rid, "f1_hz:%d is 0 units, which the engine reads as 'keep the formants'" % hz[0])
            slot = integer(rid, s, "slot", 0, 254)
            if slot in m["sounds"]:
                fail(rid, "slot %d is also %s" % (slot, m["sounds"][slot]["id"]))
            if not re.fullmatch(r"[A-Z][A-Z0-9]*", s["id"]):
                fail(rid, "id:%s must be capitals and digits (it is the C name without S_)" % s["id"])
            m["sounds"][slot] = {"id": rid, "name": s["id"], "hz": hz,
                                 "voice": integer(rid, s, "voice", 0, 255),
                                 "aa": integer(rid, s, "aa", 0, 255), "fa": integer(rid, s, "fa", 0, 255),
                                 "ff": frequency(rid, s, "ff_hz", 3906), "na": integer(rid, s, "na", 0, 255),
                                 "nf": frequency(rid, s, "nf_hz", 1953),
                                 "phoneme": int(f["PHONEME"]["number"]) if "PHONEME" in f else None,
                                 "record": r}
        if "WORD" in f:
            w = f["WORD"]
            n = integer(rid, w, "number", 0, 255)
            wcode = w.get("values") == "code"
            if n in m["words"]:
                fail(rid, "word %d is also %s" % (n, m["words"][n]["id"]))
            steps = []
            for kind, st in r["lines"]:
                if kind != "STEP":
                    continue
                tm = re.fullmatch(r"(len)?(\d+)", st["time"])
                if not tm or int(tm.group(2)) > 127:
                    fail(rid, "time:%s must be 0..127, or len0..len127" % st["time"])
                    continue
                steps.append((st["sound"], bool(tm.group(1)), int(tm.group(2)),
                              integer(rid, st, "pitch", -128, 127)))
            if wcode and steps:
                fail(rid, "values:code and **STEP** lines too")
            if not wcode and not steps:
                fail(rid, "a word needs **STEP** lines, or values:code")
            m["words"][n] = {"id": rid, "screen": w["screen"], "code": wcode, "steps": steps, "record": r}
        elif "STEP" in f:
            fail(rid, "**STEP** lines outside a word")
        if "PHONEME" in f and not code and not ({"VOWEL", "TABLE_VOWEL", "SOUND"} & set(f)):
            fail(rid, "a phoneme needs values (**VOWEL**, **TABLE_VOWEL** or **SOUND**), or values:code")
        if code and ({"VOWEL", "TABLE_VOWEL", "SOUND"} & set(f)):
            fail(rid, "values:code and value lines too")
    return by_id, m


def check(by_id, m):
    with open(VOICE_H, encoding="utf-8") as f:
        voice_h = f.read()
    ph = {k: int(v) for k, v in re.findall(r"\bVB_PH_(\w+)\s*=\s*(\d+)", voice_h)}
    words_extras = int(re.search(r"#ifndef VB_NO_EXTRAS\s*#define VB_WORDS (\d+)", voice_h).group(1))
    seven = int(re.search(r"#define VB_WORD_SEVEN (\d+)", voice_h).group(1))

    # every phoneme number 0..last, each named as voice.h names it
    last = max(ph.values())
    for n in range(last + 1):
        if n not in m["phonemes"]:
            fail("phonemes", "no record for phoneme %d" % n)
    for n, p in m["phonemes"].items():
        if p["enum"] not in ph:
            fail(p["id"], "enum:%s is not a VB_PH_ name in voice.h" % p["enum"])
        elif ph[p["enum"]] != p["numbers"][0]:
            fail(p["id"], "enum:%s is %d in voice.h, not %d" % (p["enum"], ph[p["enum"]], p["numbers"][0]))
    for name, n in ph.items():
        if n in m["phonemes"] and m["phonemes"][n]["enum"] != name and m["phonemes"][n]["numbers"][0] == n:
            fail(m["phonemes"][n]["id"], "voice.h names phoneme %d VB_PH_%s" % (n, name))

    # the original's vowels 3..8 and its table, 9..19, as voice.c plays them
    for rid in m["vowels"]:
        if not any(p["id"] == rid for p in m["phonemes"].values()):
            fail(rid, "a **VOWEL** that is no phoneme")
    for i in range(len(m["table"])):
        if i not in m["table"]:
            fail("table", "no table vowel %d" % i)
            continue
        t = m["table"][i]
        nums = [n for n, p in m["phonemes"].items() if p["id"] == t["id"]]
        if nums != [ph.get("EE", 0) + i]:
            fail(t["id"], "table vowel %d must be phoneme %d (table_vowel() uses number - VB_PH_EE)" %
                 (i, ph.get("EE", 0) + i))

    # the added sounds: those on the knob first, in knob order, as phoneme() maps them
    slots = sorted(m["sounds"])
    if slots != list(range(len(slots))):
        fail("sounds", "slots must run 0..%d without gaps" % (len(slots) - 1))
    for slot, s in m["sounds"].items():
        n = s["phoneme"]
        if n is None:
            continue
        if ph.get("M", 0) <= n <= ph.get("D", -1) and slot != n - ph["M"]:
            fail(s["id"], "phoneme %d must be in slot %d (phoneme() uses number - VB_PH_M)" % (n, n - ph["M"]))
        if n == ph.get("G") and s["name"] != "G":
            fail(s["id"], "phoneme %d must be the sound G (phoneme() uses S_G)" % n)
        if not (ph.get("M", 0) <= n <= ph.get("D", -1) or n == ph.get("G")):
            fail(s["id"], "phoneme %d cannot be an added sound" % n)
    knob_sounds = [s for s in m["sounds"].values() if s["phoneme"] is not None]
    if sorted(s["phoneme"] for s in knob_sounds) != [n for n in range(ph.get("M", 0), ph.get("D", -1) + 1)] + [ph.get("G")]:
        fail("sounds", "the added phonemes must be VB_PH_M..VB_PH_D and VB_PH_G, each a **SOUND**")
    knob_slots = [sl for sl, s in m["sounds"].items() if s["phoneme"] is not None]
    word_slots = [sl for sl, s in m["sounds"].items() if s["phoneme"] is None]
    if knob_slots and word_slots and max(knob_slots) > min(word_slots):
        fail("sounds", "the knob's sounds come first, then the words' own")
    names = [s["name"] for s in m["sounds"].values()]
    for name in set(names):
        if names.count(name) > 1:
            fail("sounds", "id:%s twice" % name)
    sound_by_name = {s["name"]: s for s in m["sounds"].values()}

    # the words: 0 is the code's "blah", 1.. are the table
    numbers = sorted(m["words"])
    if numbers != list(range(len(numbers))):
        fail("words", "words must be numbered 0..%d without gaps" % (len(numbers) - 1))
    if len(numbers) != words_extras:
        fail("words", "%d words, but voice.h has VB_WORDS %d" % (len(numbers), words_extras))
    for n, w in m["words"].items():
        if w["code"] != (n == 0):
            fail(w["id"], "word 0 is made by the code (values:code) and every other word by its steps")
        used = []
        for name, _, _, _ in w["steps"]:
            if name not in sound_by_name:
                fail(w["id"], "sound:%s: no **SOUND** with that id" % name)
            elif sound_by_name[name]["id"] not in used:
                used.append(sound_by_name[name]["id"])
        edges = [t for k, t in w["record"]["edges"] if k == "uses"]
        if sorted(set(edges)) != sorted(used) or len(edges) != len(set(edges)):
            fail(w["id"], "uses> edges must be the word's sounds, each once")
        if len(w["screen"]) > 7:
            fail(w["id"], "screen:%s is longer than the screen's 7 characters" % w["screen"])
    if seven in m["words"] and m["words"][seven]["screen"] != "SEVEN":
        fail(m["words"][seven]["id"], "voice.h's VB_WORD_SEVEN is %d, which is not SEVEN" % seven)

    # an edge says what it means
    for r in by_id.values():
        for kind, target in r["edges"]:
            if kind == "uses" and not any(w["id"] == r["id"] for w in m["words"].values()):
                fail(r["id"], "uses> from a record that is not a word")
            if kind == "derived_from" and target in by_id:
                mine = formants_of(m, r["id"])
                theirs = formants_of(m, target)
                if mine is None or mine != theirs:
                    fail(r["id"], "derived_from>%s, but the formants differ (%s, %s)" % (target, mine, theirs))
    return {"ph": ph}


def formants_of(m, rid):
    for s in m["sounds"].values():
        if s["id"] == rid:
            return s["hz"]
    for t in m["table"].values():
        if t["id"] == rid:
            return t["hz"]
    if rid in m["vowels"]:
        return m["vowels"][rid][:4]
    return None


# ---- writing -----------------------------------------------------------------

def header(m, title_of):
    o = []
    o.append("""/*
 * GENERATED by tools/phonemes.py from engine/phonemes.ttdb.md.
 * Do not edit: change the TTDB and run the tool again.
 *
 * The values of the Verbalizer's phonemes and words, included once, by
 * voice.c, which has the code that plays them. Each value's record, with
 * where it came from and how settled it is, is in the TTDB.
 */
""")
    table = [m["table"][i] for i in sorted(m["table"])]
    names = [title_of[t["id"]] for t in table]
    o.append("/* The original's vowel table, phonemes %d-%d, in Hz; setformants() converts them. */\n"
             % (min(p for p, q in m["phonemes"].items() if q["id"] == table[0]["id"]),
                min(p for p, q in m["phonemes"].items() if q["id"] == table[-1]["id"])))
    lead = len("static const uint16_t f1s[%d] VB_DATA = { " % len(table)) - 2
    o.append("/*" + " " * lead + "".join("%4s  " % n for n in names).rstrip() + " */\n")
    for k in range(4):
        o.append("static const uint16_t f%ds[%d] VB_DATA = { %s };\n" %
                 (k + 1, len(table), ", ".join("%4d" % t["hz"][k] for t in table)))
    o.append("\n/* The original's other vowels: f1-f4 in Hz and the breath, for vowel(). */\n")
    for rid, v in sorted(m["vowels"].items(), key=lambda kv: min(
            n for n, p in m["phonemes"].items() if p["id"] == kv[0])):
        enum = next(p["enum"] for p in m["phonemes"].values() if p["id"] == rid)
        o.append("#define %-18s %4d, %4d, %4d, %4d, %d\n" % ("VB_VOWEL_" + enum, *v))

    sounds = [m["sounds"][i] for i in sorted(m["sounds"])]
    o.append("""
#ifndef VB_NO_EXTRAS

#define HZ(x)  ((uint8_t)((x) * 100 / 1953)) /* formants and the nasal */
#define HZ2(x) ((uint8_t)((x) * 100 / 3906)) /* frication */

/* A target for the tract. `voice`, `aa` and `fa` are for a volume of 30 and
 * scale with the volume. f1 = 0 leaves the formants where they are. */
typedef struct {
    uint8_t f1, f2, f3, f4;
    uint8_t voice, aa, fa, ff, na, nf;
} vb_sound;

enum {
""")
    knob = [s for s in sounds if s["phoneme"] is not None]
    rest = [s for s in sounds if s["phoneme"] is None]
    o.append("    /* the %s phonemes, in knob order */\n" % ("fourteen" if len(knob) == 14 else len(knob)))
    o.append("    %s,\n" % ", ".join("S_" + s["name"] for s in knob))
    o.append("    /* only used by words and speech (vb_voice_step) */\n")
    o.append("    %s\n};\n\n" % ", ".join("S_" + s["name"] for s in rest))
    o.append("static const vb_sound sounds[] VB_DATA = {\n")
    o.append("    /*             f1        f2        f3        f4        voice aa  fa  ff          na   nf */\n")

    def hz(v, macro):
        return "0" if v == 0 else "%s(%d)" % (macro, v)
    for i, s in enumerate(sounds):
        f = ["0"] * 4 if s["hz"] is None else ["HZ(%d)" % v for v in s["hz"]]
        cells = "%-9s %-9s %-9s %-9s %3d, %3d, %3d, %-11s %3d, %s" % (
            f[0] + ",", f[1] + ",", f[2] + ",", f[3] + ",", s["voice"], s["aa"], s["fa"],
            hz(s["ff"], "HZ2") + ",", s["na"], hz(s["nf"], "HZ"))
        o.append("    %-10s= { %s }%s\n" % ("[S_%s]" % s["name"], cells, "," if i < len(sounds) - 1 else ""))
    o.append("};\n")

    o.append("""
/* The words, from word 1 (word 0, "blah", is go_blah()). Each step is a sound,
 * a time and a pitch, as go_word() plays them: LEN marks a time the LENGTH
 * knob stretches, and the pitch is semitones from the key. */
#define LEN 0x80
#define END 0xff

static const uint8_t words[] VB_DATA = {
""")
    order = sorted(n for n in m["words"] if n > 0)
    for j, n in enumerate(order):
        w = m["words"][n]
        steps = []
        for name, stretch, time, pitch in w["steps"]:
            steps.append("S_%s, %s, %s" % (name, ("LEN | %d" % time) if stretch else str(time),
                                            str(pitch) if pitch >= 0 else "(uint8_t)%d" % pitch))
        rows = [",  ".join(steps[k:k + 5]) for k in range(0, len(steps), 5)]
        end = "END" + ("," if j < len(order) - 1 else "")
        label = "/* %-7s*/ " % title_of[w["id"]]
        if len(label) > 13:
            o.append("    /* %s */\n" % title_of[w["id"]])
            label = " " * 13
        for k, row in enumerate(rows):
            o.append("    %s%s,%s\n" % (label if k == 0 else " " * 13, row,
                                        ("  " + end) if k == len(rows) - 1 else ""))
    o.append("};\n\n#endif /* VB_NO_EXTRAS */\n")
    return "".join(o)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--check", action="store_true", help="fail if the header is out of date")
    args = ap.parse_args()
    _, blocks, records = read_ttdb(TTDB)
    by_id, m = build(records, blocks)
    if not errors:
        check(by_id, m)
    if errors:
        sys.exit(show(TTDB) + ":\n  " + "\n  ".join(errors))
    title_of = {r["id"]: r["title"] for r in records}
    text = header(m, title_of)
    old = None
    if os.path.exists(HEADER):
        with open(HEADER, encoding="utf-8", newline="") as f:
            old = f.read().replace("\r\n", "\n")
    print("%d records: %d phonemes, %d table vowels, %d other vowels, %d sounds, %d words" % (
        len(records), len(m["phonemes"]), len(m["table"]), len(m["vowels"]), len(m["sounds"]), len(m["words"])))
    if old == text:
        print(show(HEADER) + " is up to date")
    elif args.check:
        sys.exit("%s is out of date: run python %s" % (show(HEADER), show(os.path.abspath(__file__))))
    else:
        with open(HEADER, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        print("wrote " + show(HEADER))


if __name__ == "__main__":
    main()
