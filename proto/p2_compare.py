r"""P2 offline check: synth_core.h (via synth_test.exe) against the P1 prototype B on the 0.1.13 capture's drive.

1. exact: the prototype renders each channel with the C++ walk generator; its per-block control values go to the C++
   voice, which should then match it sample for sample (proves the port).
2. stream: the C++ synth runs as it will in game (control per block, values ramped from the last block). Its measures
   are compared with B's (proves the streaming changes don't cost anything audible) and its render time is printed.
Writes proto\renders\E-P2-cpp-stream.wav for listening.
"""
import os
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fh6synth as fs

ES = r"J:\FH2_DEV\_scratch\engine-synth\out-aligned\EngineSynth"
GR = r"J:\FH2_DEV\_scratch\engine-synth\fh6-grains"
EXE = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "build", "synth_test.exe")
TRACE = r"J:\FH2_DEV\_test-drops\SynthWrapper-0.1.13\logs\capture-Engine-loops-blocks.csv"
WORK = os.path.join(HERE, "p2")
os.makedirs(WORK, exist_ok=True)

# the measures from sweep.py (without running its variants)
src = open(os.path.join(HERE, "sweep.py")).read()
exec(src.split("eng, _ = fs.load_sets")[0])


class Walk:  # = fh6::Walk
    def __init__(self, seed):
        self.x = seed

    def integers(self, lo, hi):
        self.x = (self.x * 6364136223846793005 + 1442695040888963407) & 0xFFFFFFFFFFFFFFFF
        return lo + (self.x >> 33) % (hi - lo)


orig = fs.render_emitter


def patched(em, gs, rpm_, phase, cyc_idx, share, tune, rng):
    kind = [k for k, e in gs.emitters.items() if e is em][0]
    return orig(em, gs, rpm_, phase, cyc_idx, share, tune, Walk(1 if kind == "acc" else 2))


fs.render_emitter = patched
eng, intake = fs.load_sets(ES, GR)
rpm_b, thr_b = fs.trace(TRACE)


def run(*args):
    r = subprocess.run([EXE, *args], capture_output=True, text=True)
    print("   ", r.stdout.strip().replace("\n", "\n    "), r.stderr.strip())
    if r.returncode:
        raise SystemExit(f"synth_test failed ({r.returncode})")


outs = {}
for channel, gs in (("Engine", eng), ("Intake", intake)):
    ref, info = fs.render(gs, rpm_b, thr_b)
    ref = ref / 1.0
    ctl = os.path.join(WORK, f"ctl-{channel}.csv")
    with open(ctl, "w") as f:
        f.write("rpm,thr,share,acc\n")
        for r, t, s, a in zip(rpm_b, thr_b, info["share"], info["acc"]):
            f.write(f"{float(r)!r},{float(t)!r},{float(s)!r},{float(a)!r}\n")
    print(f"{channel}:")
    run("exact", ES, "FOR_MustangGTD_25", channel, ctl, os.path.join(WORK, f"exact-{channel}.f32"))
    cpp = np.fromfile(os.path.join(WORK, f"exact-{channel}.f32"), dtype="<f4").astype(np.float64)
    err = cpp - ref
    snr = 10 * np.log10(np.sum(ref ** 2) / max(np.sum(err ** 2), 1e-30))
    print(f"    exact: max error {np.abs(err).max():.2e} (peak {np.abs(ref).max():.3f}), match {snr:.1f} dB")
    run("stream", ES, "FOR_MustangGTD_25", channel, TRACE, os.path.join(WORK, f"stream-{channel}.f32"))
    outs[channel] = (ref, np.fromfile(os.path.join(WORK, f"stream-{channel}.f32"), dtype="<f4").astype(np.float64))

for label, x in (("P1 prototype B", outs["Engine"][0]), ("P2 C++, streaming", outs["Engine"][1])):
    a = above(x)
    print(f"{label:22s} pitch {pw(a):5.1f} c | swing {am(a):5.1f}% | loop dip {dip(x):+.2f} dB")

mix = outs["Engine"][1] + 0.5 * outs["Intake"][1]
fs.write_wav(os.path.join(HERE, "renders", "E-P2-cpp-stream.wav"), mix / max(1e-9, np.abs(mix).max()) * 0.8)
print("wrote renders\\E-P2-cpp-stream.wav")
