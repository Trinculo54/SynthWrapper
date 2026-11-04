r"""P3 offline preview: replays the game's raw inputs from the SynthWrapper 0.2.1 probe drive (capture-Engine-fields.bin,
the Engine group's fields at every update) through the C++ P3 chain, and compares with what 0.2.1 played in game.

Writes proto\renders\:
  F-0.2.1-ingame.wav        what the synth played in game (Engine + 0.5 Intake, from the captures)
  G-P3-preview.wav          the same drive through P3 (shift handling, gear crack, limiter), with FH6's RPMScalar 0.95
  G-P3-preview-noscalar.wav the same without RPMScalar (pitch as before)
"""
import csv
import os
import subprocess
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fh6synth as fs

L = r"J:\FH2_DEV\_test-drops\SynthWrapper-0.2.1\logs"
ES = r"J:\FH2_DEV\_scratch\engine-synth\out-aligned\EngineSynth"
EXE = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "build", "synth_test.exe")
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "renders")
WORK = os.path.join(os.path.dirname(os.path.abspath(__file__)), "p3")
os.makedirs(WORK, exist_ok=True)

rec = np.dtype([("t", "<f8"), ("v", "<u4", 128)])
d = np.fromfile(os.path.join(L, "capture-Engine-fields.bin"), dtype=rec)
f = d["v"].view("<f4")
u = d["v"]
B = list(csv.DictReader(open(os.path.join(L, "capture-Engine-blocks.csv"))))
bt = np.array([float(b["t_ms"]) for b in B])
# the game's values as the DSP would have seen them at each block: the latest update before it
idx = np.clip(np.searchsorted(d["t"], bt, side="right") - 1, 0, len(d) - 1)
inputs = os.path.join(WORK, "inputs.csv")
with open(inputs, "w") as fo:
    fo.write("rpm,thr,clutch,gear,pos_torque,neg_torque\n")
    for i in idx:
        v = lambda o: repr(float(f[i, o // 4]))  # plain numbers (numpy's repr isn't)
        fo.write(f"{v(0x50)},{v(0x54)},{v(0x6C)},{int(u[i, 0x84 // 4])},{v(0x5C)},{v(0x60)}\n")
print(f"inputs: {len(idx)} blocks from {len(d)} game updates")


def wav(name, mix):
    fs.write_wav(os.path.join(OUT, name), mix / max(1e-9, np.abs(mix).max()) * 0.8)


ing = np.fromfile(os.path.join(L, "capture-Engine.f32"), dtype="<f4").astype(float)
ini = np.fromfile(os.path.join(L, "capture-Intake.f32"), dtype="<f4").astype(float)
n = min(len(ing), len(ini))
ref = ing[:n] + 0.5 * ini[:n]
wav("F-0.2.1-ingame.wav", ref)
for scalar, name in ((1, "G-P3-preview.wav"), (0, "G-P3-preview-noscalar.wav")):
    e, i = os.path.join(WORK, f"e{scalar}.f32"), os.path.join(WORK, f"i{scalar}.f32")
    r = subprocess.run([EXE, "p3", ES, "FOR_MustangGTD_25", inputs, e, i, str(scalar)], capture_output=True, text=True)
    print(r.stdout.strip(), r.stderr.strip())
    if r.returncode:
        raise SystemExit("synth_test failed")
    x = np.fromfile(e, dtype="<f4").astype(float)
    y = np.fromfile(i, dtype="<f4").astype(float)
    mix = x[:n] + 0.5 * y[:n]
    # the same normalisation as the in-game file, so levels compare
    fs.write_wav(os.path.join(OUT, name), mix / max(1e-9, np.abs(ref).max()) * 0.8)
    if scalar == 0:
        # level through upshifts, in game (0.2.1) vs P3, dB per 20 ms from 0.3 s before the gear change
        gear = u[idx, 0x84 // 4].astype(int)
        ups = [k for k in range(1, len(gear)) if gear[k] > gear[k - 1]]
        for label, sig in (("0.2.1", ing[:n]), ("P3   ", x[:n])):
            prof = []
            for k in ups:
                s0 = (k - 28) * 512
                if s0 < 0 or s0 + 48000 > n:
                    continue
                seg = sig[s0:s0 + 48000]
                env = np.sqrt((seg.reshape(50, 960) ** 2).mean(1))
                prof.append(20 * np.log10(env / env[:10].mean()))
            print(f"{label} level through {len(prof)} upshifts (dB, 20 ms steps from -0.3 s):",
                  " ".join(f"{v:.0f}" for v in np.median(prof, 0)[:30]))
print("wrote renders: F-0.2.1-ingame.wav, G-P3-preview.wav, G-P3-preview-noscalar.wav")
