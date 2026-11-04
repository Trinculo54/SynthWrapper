"""Render the P1 prototype with several tunings on the 0.1.13 capture's drive and measure each (engine channel)."""
import csv
import os
import sys

import numpy as np
from scipy import signal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fh6synth as fs

SR = 48000
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "wob.py")).read()
exec(src.split("for label,p,a,b in")[0])

TRACE = r"J:\FH2_DEV\_test-drops\SynthWrapper-0.1.13\logs\capture-Engine-loops-blocks.csv"
B = list(csv.DictReader(open(TRACE)))
rpm = np.array([float(b["rpm"]) for b in B])
thr = np.array([float(b["throttle"]) for b in B])
LOOPS = np.array([813.3, 1362.5, 2043.6, 2565.6, 3144.1, 3745.9, 4328, 4858, 5355.6, 5802.3, 6242.8, 6681.2])


def above(x, t=2500):
    nb = min(len(rpm), len(x) // 512)
    ok = rpm[:nb] > t
    out, i = [], 0
    while i < nb:
        if not ok[i]:
            i += 1
            continue
        j = i
        while j < nb and ok[j]:
            j += 1
        if j - i >= 150:
            out.append(x[i * 512:j * 512])
        i = j
    return np.concatenate(out)


def am(x):
    b, a = signal.butter(4, [60, 2000], "bandpass", fs=SR)
    y = signal.filtfilt(b, a, x)
    env = np.convolve(np.abs(signal.hilbert(y)), np.ones(480) / 480, "same")[::480]
    tr = np.convolve(env, np.ones(100) / 100, "same")
    e = (env / np.maximum(tr, 1e-9) - 1)[50:-50]
    bb, aa = signal.butter(2, [1, 20], "bandpass", fs=100)
    return np.std(signal.filtfilt(bb, aa, e)) * 100


def pw(x):
    t, e, c = track(x)
    cc = 1200 * np.log2(e)
    ok = ~np.isnan(cc)
    res, i = [], 0
    while i < len(cc):
        if not ok[i]:
            i += 1
            continue
        j = i
        while j < len(cc) and ok[j]:
            j += 1
        if j - i >= 100:
            sg = cc[i:j]
            res.append((sg - np.convolve(sg, np.ones(25) / 25, "same"))[12:-12])
        i = j
    return np.std(np.concatenate(res)) if res else float("nan")


def dip(x):
    nb = min(len(rpm), len(x) // 512)
    lv = np.sqrt((x[:nb * 512].reshape(nb, 512) ** 2).mean(1))
    db = 20 * np.log10(lv + 1e-9)
    dev = db - np.convolve(db, np.ones(28) / 28, "same")
    pos = np.full(nb, np.nan)
    for i in range(nb):
        if rpm[i] <= 2500:
            continue
        k = np.searchsorted(LOOPS, rpm[i])
        if 0 < k < len(LOOPS):
            p = (rpm[i] - LOOPS[k - 1]) / (LOOPS[k] - LOOPS[k - 1])
            pos[i] = min(p, 1 - p) * 2
    sel = ~np.isnan(pos) & (thr[:nb] > 0.5)
    return np.mean(dev[sel & (pos < 0.3)]) - np.mean(dev[sel & (pos > 0.7)])


eng, _ = fs.load_sets(r"J:\FH2_DEV\_scratch\engine-synth\out-aligned\EngineSynth", r"J:\FH2_DEV\_scratch\engine-synth\fh6-grains")


def variant(label, **kw):
    class T(fs.Tune):
        pass
    for k, v in kw.items():
        setattr(T, k, v)
    if kw.get("loops_only"):
        saved = (eng.s["LoopRPMRate"], eng.s["GranularRPMRate"])
        eng.s["LoopRPMRate"], eng.s["GranularRPMRate"] = 1e9, 2e9
    x, info = fs.render(eng, rpm, thr, tune=T)
    if kw.get("loops_only"):
        eng.s["LoopRPMRate"], eng.s["GranularRPMRate"] = saved
    a = above(x)
    print(f"{label:46s} pitch {pw(a):5.1f} c | swing {am(a):5.1f}% | loop dip {dip(x):+.2f} dB | granular mean {info['share'].mean():.2f}")
    return x


variant("P1 default (rho .3, balance .25 s)")
variant("P1 loops only, rho .3", loops_only=True)
variant("P1 loops only, rho .5", loops_only=True, rho=0.5)
variant("P1 loops only, rho .15", loops_only=True, rho=0.15)
variant("P1 balance eased .6 s", balance_tau=0.6)
variant("P1 balance .6 s, rate eased .25 s", balance_tau=0.6, rate_tau=0.25)

if __name__ == "__main__" and len(sys.argv) > 1 and sys.argv[1] == "nothrottlecurve":
    pass
