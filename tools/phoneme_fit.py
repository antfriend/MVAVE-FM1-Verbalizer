#!/usr/bin/env python3
"""
Fit a Verbalizer vowel to a recording: analysis by synthesis.

    python tools/phoneme_fit.py voice.wav --at 0.50-0.65   # fit the vowel sung there
    python tools/phoneme_fit.py --stage1                   # the round-trip test
    python tools/phoneme_fit.py --held-out                 # the same on random vowels

The tool reads the harmonics of a sung vowel and finds the f1-f4 (in the
tract's 19.53 Hz units) for which the Verbalizer's own tract makes the most
similar spectrum at the same pitch:

  1. The pitch, from the recording, gives gp; the tract renders reference
     vowels at that gp, and so measures its glottal source, harmonic by
     harmonic.
  2. A model of the tract's filter searches every pair of formants
     exhaustively, from several starting vowels. Each formant is a complex
     one-pole resonator (engine/vocal_tract.c): pole radius 0.59765625 times
     the cordic's gain, 0.9842, so about 101 Hz wide; the four are in series
     and the output is the real part.
  3. The best candidates are rendered through the real, bit-exact tract and
     refined by its own spectrum.

Spectra are compared as the level of each harmonic in dB, up to 5.5 kHz, with
the overall level removed and valleys floored: at the recording's noise
between its harmonics, plus 10 dB, and never more than 70 dB below its
strongest harmonic. The prediction is floored as deep. Floats are fine here: this runs on a computer, never on the FM-1.

The real tract is the desktop tool vt_script: build/vt_script from CMake, or a
WASI build run with node (no host compiler needed), which the tool finds at
out/vt_script.wasm:

    <wasi-sdk>/bin/clang -std=c99 -O2 -Iengine -Ihost host/vt_script.c \\
        host/hostlib.c engine/*.c -o out/vt_script.wasm -lm

--stage1 is the first test that docs/ttdb-and-learning.md set before the tool
was built (option 3): the tool must recover f1-f4 of the Verbalizer's own
vowel phonemes, rendered through the tract, within 2 units for at least 90%
of the formants. Its details were fixed before the run: phonemes 3-19 from
engine/phonemes.ttdb.md, each phoneme's own breath, no vibrato, at A2 and A3
(gp 100 and 148), 136 formants; A4 (gp 196) is reported but not judged. The
fitter is given only the sound. The glottal amplitude is the instrument's
for the key (ga_wrapper in voice.c: 30 less half the key above 12). The
first run used 30 at every key, as first written here; R wrapped round at
all three pitches there (the instrument never plays it so loud), and the
run still passed, 133 of 136.

Needs numpy.
"""
import argparse
import math
import os
import subprocess
import sys
import tempfile
import wave

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

FS = 20000                     # the tract's sample rate
UNIT_HZ = FS / 1024.0          # 19.53 Hz: one unit of f1-f4
CORDIC_GAIN = math.prod(math.sqrt(1.0 + 4.0 ** -i) for i in range(14))
POLE = 0.59765625 * CORDIC_GAIN

SETTLE = 600                   # samples rendered before the analysis window
WINDOW = 4096                  # analysis window, tract samples (205 ms)
FMAX = 5500.0                  # harmonics compared up to here
MAX_DEPTH_DB = 70.0            # valleys floored at most this far below the peak
NOISE_MARGIN_DB = 10.0         # and at least this far above the noise between harmonics
FULL_SCALE = 32000 / 32768     # a render or recording this loud may have wrapped or clipped

# Inclusive ranges searched, in units, and the vowels the search starts from.
RANGES = [(5, 70), (10, 170), (40, 230), (80, 255)]
STARTS = [(26, 77, 128, 179),  # neutral: 500, 1500, 2500, 3500 Hz
          (14, 110, 150, 185), # close front
          (16, 42, 125, 180),  # close back
          (40, 62, 128, 179)]  # open
# Vowels rendered to measure the glottal source. Not the test's vowels.
REFERENCES = [(20, 60, 120, 170), (30, 90, 140, 190), (40, 70, 110, 160),
              (16, 100, 150, 200), (24, 50, 130, 180), (34, 80, 125, 215)]


# ---- the real tract ---------------------------------------------------------

NODE_RUNNER = """import {WASI} from 'node:wasi';import {readFileSync} from 'node:fs';
const [f,dir,...a]=process.argv.slice(2);
const w=new WASI({version:'preview1',args:['vt_script',...a],preopens:{w:dir},returnOnExit:true});
process.exitCode=w.start(new WebAssembly.Instance(new WebAssembly.Module(readFileSync(f)),w.getImportObject()));
"""


def find_vt_script():
    for rel in ("build/vt_script", "build/vt_script.exe", "build/Release/vt_script.exe",
                "build/Debug/vt_script.exe", "out/vt_script.wasm"):
        path = os.path.join(ROOT, rel)
        if os.path.exists(path):
            return path
    sys.exit("no vt_script: build it with CMake, or out/vt_script.wasm with the WASI SDK "
             "(see python tools/phoneme_fit.py --help)")


class Tract:
    """Frames rendered through vt_script, one after another in one script."""

    def __init__(self, path):
        self.path = path
        self.renders = 0

    def render(self, frames, samples=SETTLE + WINDOW):
        with tempfile.TemporaryDirectory() as d:
            lines = []
            for fr in frames:
                lines.append("set " + " ".join("%s=%d" % kv for kv in sorted(fr.items())))
                lines += ["go 2", "run %d" % samples]
            with open(os.path.join(d, "fit.vts"), "w") as f:
                f.write("\n".join(lines) + "\n")
            if self.path.endswith(".wasm"):
                with open(os.path.join(d, "run.mjs"), "w") as f:
                    f.write(NODE_RUNNER)
                cmd = ["node", "--no-warnings", os.path.join(d, "run.mjs"), self.path, d,
                       "w/fit.vts", "w/fit.wav"]
            else:
                cmd = [self.path, os.path.join(d, "fit.vts"), os.path.join(d, "fit.wav")]
            subprocess.run(cmd, check=True, capture_output=True)
            x, _ = read_wav(os.path.join(d, "fit.wav"))
        self.renders += len(frames)
        return x[:, 0].reshape(len(frames), samples)


def instrument_ga(gp, value=30):
    """The glottal amplitude the instrument gives a vowel at gp (ga_wrapper)."""
    return max(0, value - max(0, (gp // 4 - 12) // 2))


def fit_ga(gp):
    """The fitter's own renders: half the instrument's, for headroom."""
    return max(4, instrument_ga(gp) // 2)


def clipped(x):
    return np.abs(x).max() >= FULL_SCALE


def frame(gp, units, aa=0, ga=None):
    ga = fit_ga(gp) if ga is None else ga
    f1, f2, f3, f4 = (int(u) for u in units)
    return dict(aa=aa, ga=ga, gp=gp, vp=0, vr=0, f1=f1, f2=f2, f3=f3, f4=f4,
                na=0, nf=0, fa=0, ff=0)


def read_wav(path):
    with wave.open(path) as w:
        n, ch, width, fs = w.getnframes(), w.getnchannels(), w.getsampwidth(), w.getframerate()
        raw = w.readframes(n)
    if width == 2:
        x = np.frombuffer(raw, "<i2").astype(float)
    elif width == 3:
        b = np.frombuffer(raw, np.uint8).reshape(-1, 3).astype(np.int32)
        x = ((b[:, 0] | (b[:, 1] << 8) | (b[:, 2] << 16)) << 8 >> 8).astype(float)
    elif width == 4:
        x = np.frombuffer(raw, "<i4").astype(float)
    else:
        sys.exit("%s: %d-bit samples are not read" % (path, 8 * width))
    return x.reshape(-1, ch) / float(1 << (8 * width - 1)), fs    # every channel; full scale is 1.0


# ---- analysis ---------------------------------------------------------------

def spectrum(x, fs):
    """Amplitude spectrum (Blackman window, zero-padded four times) and its bin width."""
    w = np.blackman(len(x))
    nfft = 1 << int(math.ceil(math.log2(4 * len(x))))
    mag = np.abs(np.fft.rfft((x - x.mean()) * w, nfft)) * 2.0 / w.sum()
    return mag, fs / nfft


def peak(mag, df, f, half):
    """The interpolated peak of `mag` within `half` Hz of `f`: (frequency, dB)."""
    lo, hi = max(1, int((f - half) / df)), min(len(mag) - 2, int((f + half) / df) + 1)
    i = lo + int(np.argmax(mag[lo:hi + 1]))
    a, b, c = (20 * np.log10(mag[j] + 1e-12) for j in (i - 1, i, i + 1))
    den = a - 2 * b + c
    p = 0.5 * (a - c) / den if den < 0 else 0.0
    return (i + p) * df, b - 0.25 * (a - c) * p


def estimate_f0(x, fs, fmin=50.0, fmax=1000.0):
    """Pitch by autocorrelation, then refined on the strong harmonics."""
    x = x - x.mean()
    n = len(x)
    nfft = 1 << int(math.ceil(math.log2(2 * n)))
    # The correlation between whole samples misses a period that is not a
    # whole number of samples (45.45 at 440 Hz), enough to prefer twice the
    # period; interpolated to an eighth of a sample, it does not.
    up = 8
    r = np.fft.irfft(np.abs(np.fft.rfft(x, nfft)) ** 2, up * nfft) * up
    lags = np.arange(int(up * fs / fmax), min(int(up * fs / fmin), up * n // 2))
    acf = r[lags] / r[0] * n / (n - lags / up)
    best = acf.max()
    # the shortest period that correlates nearly as well: not an octave too low
    cand = [i for i in range(1, len(acf) - 1)
            if acf[i] >= 0.95 * best and acf[i] >= acf[i - 1] and acf[i] >= acf[i + 1]]
    i = cand[0] if cand else int(np.argmax(acf))
    a, b, c = acf[i - 1], acf[i], acf[i + 1]
    den = a - 2 * b + c
    f0 = fs * up / (lags[i] + (0.5 * (a - c) / den if den < 0 else 0.0))
    mag, df = spectrum(x, fs)
    ks = range(1, int(min(FMAX, 0.45 * fs) / f0) + 1)
    peaks = [(k, *peak(mag, df, k * f0, 0.25 * f0)) for k in ks]
    strong = sorted(peaks, key=lambda p: -p[2])[:max(3, len(peaks) // 3)]
    return float(np.median([f / k for k, f, _ in strong]))


def harmonics_db(x, fs, f0, count):
    mag, df = spectrum(x, fs)
    return np.array([peak(mag, df, k * f0, 0.25 * f0)[1] for k in range(1, count + 1)])


def depth_db(x, fs, f0, count, levels):
    """How far below its strongest harmonic a recording's valleys are trusted."""
    mag, df = spectrum(x, fs)
    between = [20 * np.log10(mag[int(round((k + 0.5) * f0 / df))] + 1e-12) for k in range(1, count)]
    floor = max(levels.max() - MAX_DEPTH_DB, float(np.median(between)) + NOISE_MARGIN_DB)
    return max(0.0, levels.max() - floor)


def gp_of(f0):
    return int(round(100 + 48 * math.log2(f0 / 110.0)))


def distance(target, pred, depth):
    """Mean squared dB difference over the harmonics, valleys floored, level removed."""
    t = np.maximum(target, target.max() - depth)
    p = np.maximum(pred, pred.max(axis=-1, keepdims=True) - depth)
    d = t - p
    d = d - d.mean(axis=-1, keepdims=True)
    return (d * d).mean(axis=-1)


# ---- the model of the tract's filter ---------------------------------------

class Model:
    """Each unit's resonator response at the harmonics; a vowel's is their product."""

    def __init__(self, freqs, source_db):
        omega = 2 * np.pi * np.asarray(freqs) / FS
        c = POLE * np.exp(2j * np.pi * np.arange(256) / 1024)[:, None]
        self.pos = c / (1 - c * np.exp(-1j * omega)[None, :])
        self.neg = c / (1 - c * np.exp(1j * omega)[None, :])
        self.source = np.asarray(source_db)

    def db(self, hp, hn):
        # the tract's output is the real part of the resonators' complex output
        return self.source + 20 * np.log10(np.abs(0.5 * (hp + np.conj(hn))) + 1e-30)

    def predict(self, units):
        u = list(units)
        return self.db(np.prod(self.pos[u], axis=0), np.prod(self.neg[u], axis=0))

    def best_pair(self, target, depth, cur, a, b):
        """Every value of formants a and b with the other two held: the best."""
        others = [cur[i] for i in range(4) if i not in (a, b)]
        fp, fn = np.prod(self.pos[others], axis=0), np.prod(self.neg[others], axis=0)
        ra, rb = np.arange(RANGES[a][0], RANGES[a][1] + 1), np.arange(RANGES[b][0], RANGES[b][1] + 1)
        d = self.db(self.pos[ra][:, None, :] * self.pos[rb][None, :, :] * fp,
                    self.neg[ra][:, None, :] * self.neg[rb][None, :, :] * fn)
        d = distance(target, d, depth)
        units = np.empty(d.shape + (4,), int)
        units[...] = cur
        units[..., a] = ra[:, None]
        units[..., b] = rb[None, :]
        d[~np.all(np.diff(units, axis=-1) > 0, axis=-1)] = np.inf
        i, j = np.unravel_index(int(np.argmin(d)), d.shape)
        return tuple(int(v) for v in units[i, j]), float(d[i, j])

    def search(self, target, depth):
        best = None
        for start in STARTS:
            cur, cost = tuple(start), float(distance(target, self.predict(start), depth))
            for _ in range(12):
                before = cur
                for a, b in ((0, 1), (2, 3), (1, 2), (0, 2), (1, 3), (0, 3)):
                    cur, cost = self.best_pair(target, depth, cur, a, b)
                if cur == before:
                    break
            if best is None or cost < best[1]:
                best = (cur, cost)
        return best


# ---- fitting ----------------------------------------------------------------

class Fitter:
    def __init__(self, tract):
        self.tract = tract
        self.sources = {}

    def source(self, gp):
        """The glottal source at gp, harmonic by harmonic, from reference renders."""
        if gp not in self.sources:
            refs = self.tract.render([frame(gp, u) for u in REFERENCES])
            refs = [(r[SETTLE:], u) for r, u in zip(refs, REFERENCES) if not clipped(r)]
            f0 = float(np.median([estimate_f0(r, FS) for r, _ in refs]))
            count = int(FMAX / f0)
            model = Model(np.arange(1, count + 1) * f0, np.zeros(count))
            src = [harmonics_db(r, FS, f0, count) - model.predict(u) for r, u in refs]
            src = np.array(src)
            self.sources[gp] = (f0, np.median(src, axis=0), src.max(axis=0) - src.min(axis=0))
        return self.sources[gp]

    def measure(self, gp, units_list, count):
        f0 = self.source(gp)[0]
        renders = self.tract.render([frame(gp, u) for u in units_list])
        return [None if clipped(r) else harmonics_db(r[SETTLE:], FS, f0, count) for r in renders]

    def fit(self, x, fs):
        f0 = estimate_f0(x, fs)
        gp = gp_of(f0)
        tract_f0, source, _ = self.source(gp)
        count = min(len(source), int(min(FMAX, 0.45 * fs) / f0))
        target = harmonics_db(x, fs, f0, count)
        depth = depth_db(x, fs, f0, count, target)
        model = Model(np.arange(1, count + 1) * f0, source[:count])
        model_units, model_cost = model.search(target, depth)

        # Through the real tract: move one formant at a time while it helps.
        cur = model_units
        h = self.measure(gp, [cur], count)[0]
        cost = math.inf if h is None else float(distance(target, h, depth))
        for _ in range(8):
            cands = []
            for i in range(4):
                for step in (-2, -1, 1, 2):
                    u = list(cur)
                    u[i] += step
                    if RANGES[i][0] <= u[i] <= RANGES[i][1] and all(np.diff(u) > 0):
                        cands.append(tuple(u))
            costs = [math.inf if h is None else float(distance(target, h, depth))
                     for h in self.measure(gp, cands, count)]
            i = int(np.argmin(costs))
            if costs[i] >= cost:
                break
            cur, cost = cands[i], costs[i]
        return dict(f0=f0, gp=gp, tract_f0=tract_f0, units=cur, cost=cost, depth=depth,
                    harmonics=count, model_units=model_units, model_cost=model_cost)


# ---- the tests ----------------------------------------------------------------

def ttdb_vowels():
    """Phonemes 3-19 from the TTDB: (number, name, f1-f4 units, breath)."""
    sys.path.insert(0, HERE)
    import phonemes
    _, blocks, records = phonemes.read_ttdb(phonemes.TTDB)
    _, m = phonemes.build(records, blocks)
    if phonemes.errors:
        sys.exit("engine/phonemes.ttdb.md has errors: run python tools/phonemes.py")
    vowels = []
    for n in range(3, 20):
        p = m["phonemes"][n]
        hz = phonemes.formants_of(m, p["id"])
        aa = m["vowels"][p["id"]][4] if p["id"] in m["vowels"] else 0
        vowels.append((n, p["screen"], tuple(phonemes.units(h, 1953) for h in hz), aa))
    return vowels


def held_out_vowels(count=40, seed=1):
    rng = np.random.default_rng(seed)
    out = []
    for i in range(count):
        f1 = int(rng.integers(12, 46))
        f2 = int(rng.integers(f1 + 8, 126))
        f3 = int(rng.integers(max(f2 + 8, 100), 166))
        f4 = int(rng.integers(f3 + 8, 201))
        out.append((i + 1, "R%02d" % (i + 1), (f1, f2, f3, f4), 0))
    return out


def round_trip(fitter, vowels, judged, shown, title):
    print(title)
    within = {gp: [0, 0] for gp in judged + shown}
    for gp in judged + shown:
        print("\n  gp %d (%.0f Hz)%s" % (gp, 110 * 2 ** ((gp - 100) / 48), "" if gp in judged else ", not judged"))
        print("  %-3s %-8s %-20s %-20s %-16s %s" % ("no", "phoneme", "set (units)", "fitted", "error", "within 2"))
        targets = fitter.tract.render([frame(gp, u, aa, instrument_ga(gp)) for _, _, u, aa in vowels])[:, SETTLE:]
        for (n, name, want, _), x in zip(vowels, targets):
            r = fitter.fit(x, FS)
            err = tuple(a - b for a, b in zip(r["units"], want))
            ok = sum(abs(e) <= 2 for e in err)
            within[gp][0] += ok
            within[gp][1] += 4
            print("  %-3s %-8s %-20s %-20s %-16s %d/4%s%s" % (
                n, name, want, r["units"], err, ok,
                "" if r["gp"] == gp else "   (pitch read as gp %d)" % r["gp"],
                "   (the target reached full scale)" if clipped(x) else ""))
    hit = sum(within[gp][0] for gp in judged)
    total = sum(within[gp][1] for gp in judged)
    print()
    for gp in judged + shown:
        print("  gp %d: %d of %d formants within 2 units" % (gp, within[gp][0], within[gp][1]))
    share = hit / total if total else 0.0
    print("  judged (gp %s): %d of %d, %.1f%%: %s (needs at least 90%%)" % (
        " and ".join(str(g) for g in judged), hit, total, 100 * share,
        "PASS" if share >= 0.9 else "FALSIFIED for the vowels it misses"))
    print("  %d renders through the tract" % fitter.tract.renders)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog=__doc__.split("\n\n", 1)[1])
    ap.add_argument("wav", nargs="?", help="a recording of a sung vowel")
    ap.add_argument("--at", help="the part to fit, in seconds: START-END (default: all of it)")
    ap.add_argument("--stage1", action="store_true", help="the round trip of the TTDB's vowels")
    ap.add_argument("--held-out", action="store_true", help="the round trip of 40 random vowels")
    ap.add_argument("--vt-script", help="vt_script to render with (default: build/ or out/vt_script.wasm)")
    args = ap.parse_args()
    fitter = Fitter(Tract(args.vt_script or find_vt_script()))

    if args.stage1:
        round_trip(fitter, ttdb_vowels(), [100, 148], [196],
                   "Stage 1: the Verbalizer's vowel phonemes, rendered through the tract and fitted blind")
    elif args.held_out:
        round_trip(fitter, held_out_vowels(), [100, 148], [196],
                   "Held out: 40 random vowels (seed 1), rendered through the tract and fitted blind")
    elif args.wav:
        x, fs = read_wav(args.wav)
        if args.at:
            a, b = (float(v) for v in args.at.split("-"))
            x = x[int(a * fs):int(b * fs)]
        if clipped(x):
            print("warning: the recording reaches full scale; a clipped vowel fits badly")
        r = fitter.fit(x.mean(axis=1), fs)
        u = r["units"]
        print("pitch %.1f Hz: gp %d (the tract plays %.1f Hz)" % (r["f0"], r["gp"], r["tract_f0"]))
        print("f1-f4: %d %d %d %d units = %s Hz" % (u + (", ".join("%.0f" % (v * UNIT_HZ) for v in u),)))
        rms = math.sqrt(r["cost"])
        print("match: %.1f dB RMS over %d harmonics, valleys floored %.0f dB down" % (rms, r["harmonics"], r["depth"]))
        if rms > 1.0:
            print("  (the tract's own vowels match within 0.1 dB: a larger difference means an overdriven or"
                  " noisy recording, or a sound the tract cannot make)")
        # Hz that the engine's HZ()/setformants() turn back into these units
        print("for the TTDB: f1_hz:%d f2_hz:%d f3_hz:%d f4_hz:%d" % tuple(
            int(math.ceil(v * 19.53)) for v in u))
    else:
        ap.print_help()


if __name__ == "__main__":
    main()
