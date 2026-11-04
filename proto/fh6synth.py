"""P1 prototype: our own FH6-style engine synth, offline (see ..\\OWN-SYNTH-PLAN.md).

One voice per channel set (the merged Engine+Exhaust set, the Intake set). Per sample:
  - an engine-cycle clock: phase advances at RPM / 120 / 48000 cycles per sample, shared by every source, so loops and
    grains stay coherent;
  - loops: the two loops either side of the RPM, each read at (cycle index mod its cycles + phase) * its cycle length,
    crossfaded with a law made for partly-alike recordings (rho) and capped by MaxXFadeRPMRange;
  - granular: whole-cycle grains from the sweep, the one at the RPM pitched to it; with the RPM steady, it walks around
    the target grain (GranularHoldWalkHalfLength / ExitThreshold) instead of repeating one grain; consecutive grains overlap
    by GranuleXFade of a cycle;
  - balance loop<->granular from the smoothed RPM rate between LoopRPMRate and GranularRPMRate, limited by
    GranularBalanceMin/MaxCurve, then eased so it can't pump;
  - acc/dec: both emitters render; throttle sets their blend, eased, equal-power;
  - gain: MasterVolume x Throttle curve (x NormEngineRPM curve where the set has one and it wasn't baked in by the
    converter).
Audio is the converter's float32 at 16-bit scale (as FH2 wanted it); output is scaled to +-1.

Usage: python -I fh6synth.py <EngineSynth dir> <fh6-grains dir> <trace: capture blocks .csv | ramp | cruise> <out.wav>
"""
import math
import os
import sys
import wave
import xml.etree.ElementTree as ET

import numpy as np

SR = 48000
CYCLE_SAMPLES = 60 * 2 * SR  # samples * rpm / CYCLE_SAMPLES = engine cycles


# ---- tuning (P1 knobs) -------------------------------------------------------------------------------------
class Tune:
    rho = 0.3              # how alike neighbouring loops are taken to be (crossfade law)
    balance_tau = 0.25     # s, easing of the loop<->granular balance
    rate_tau = 0.10        # s, easing of the RPM rate (FH6 RPMSmoothing 10 -> 0.1 s)
    accdec_tau = 0.08      # s, easing of the acc/dec blend
    accdec_lo, accdec_hi = 0.05, 0.35  # throttle range over which dec -> acc
    walk_seed = 1


def curve(points, x):
    if not points:
        return np.ones_like(np.asarray(x, dtype=np.float64))
    k = [p[0] for p in points]
    v = [p[1] for p in points]
    return np.interp(x, k, v)


class GrainSet:
    def __init__(self, es_dir, set_folder, txt, xml_path, baked_rpm_curve):
        """es_dir: the EngineSynth folder (the converted files' paths are relative to it)."""
        root = ET.parse(xml_path).getroot()
        ch = root.find("Channel")
        self.s = {k: float(v) for k, v in ch.attrib.items() if k != "ControlParameter"}
        self.curves = {}
        for vc in root.iter("VolumeCurve"):
            self.curves[vc.get("InputType")] = sorted((float(p.get("Key")), float(p.get("Value"))) for p in vc.iter("Point"))
        if baked_rpm_curve:
            self.curves.pop("NormEngineRPM", None)
        self.bal_min = sorted((float(p.get("Key")), float(p.get("Value"))) for p in root.find("GranularBalanceMinCurve").iter("Point"))
        self.bal_max = sorted((float(p.get("Key")), float(p.get("Value"))) for p in root.find("GranularBalanceMaxCurve").iter("Point"))
        self.emitters = {}
        for name in txt:
            lines = [l.strip().split(",") for l in open(os.path.join(es_dir, set_folder, name)) if l.strip()]
            kind = [t[1] for t in lines if t[0] == "throttlelevel"][0]
            loops = []
            for t in lines:
                if t[0] == "loop":
                    x = np.fromfile(os.path.join(es_dir, *t[2].split("\\")), dtype="<f4").astype(np.float64) / 32768
                    rpm = float(t[1])
                    cyc = int(round(len(x) * rpm / CYCLE_SAMPLES))
                    loops.append((rpm, x, cyc))
            loops.sort(key=lambda l: l[0])
            g = [t for t in lines if t[0] == "granular"][0]
            sweep = np.fromfile(os.path.join(es_dir, *g[2].split("\\")), dtype="<f4").astype(np.float64) / 32768
            marks = np.array([float(v) for v in open(os.path.join(es_dir, *g[1].split("\\"))).read().split()])
            silent = np.abs(sweep).max() == 0 and all(np.abs(l[1]).max() == 0 for l in loops)
            self.emitters[kind] = dict(loops=loops, sweep=sweep, marks=marks, grain_rpm=CYCLE_SAMPLES / np.diff(marks), silent=silent)


def read_cubic(x, pos):
    """Cubic (Catmull-Rom) read of x at fractional positions pos (wrapping)."""
    n = len(x)
    i = np.floor(pos).astype(np.int64)
    f = pos - i
    xm1, x0, x1, x2 = x[(i - 1) % n], x[i % n], x[(i + 1) % n], x[(i + 2) % n]
    return x0 + 0.5 * f * (x1 - xm1 + f * (2 * xm1 - 5 * x0 + 4 * x1 - x2 + f * (3 * (x0 - x1) + x2 - xm1)))


def render_emitter(em, gs, rpm, phase, cyc_idx, share, tune, rng):
    """One emitter's loop and granular layers for the whole trace (vectorised per sample)."""
    n = len(rpm)
    out_loops = np.zeros(n)
    loops = em["loops"]
    lr = np.array([l[0] for l in loops])
    # neighbouring loops and crossfade position
    k = np.clip(np.searchsorted(lr, rpm) - 1, 0, len(loops) - 2)
    lo, hi = lr[k], lr[k + 1]
    t = np.clip((rpm - lo) / (hi - lo), 0, 1)
    width = gs.s.get("MaxXFadeRPMRange", 1e9)
    if width < (hi - lo).max():  # only crossfade within width/2 of the midpoint
        mid = (lo + hi) / 2
        t = np.clip((rpm - (mid - width / 2)) / width, 0, 1)
    below, above = rpm <= lr[0], rpm >= lr[-1]
    t[below], t[above] = 0.0, 1.0
    u = 1 - t
    g = 1 / np.sqrt(u * u + t * t + 2 * tune.rho * t * u)
    wl, wh = u * g, t * g
    frac = phase - np.floor(phase)
    for j, (lrpm, x, cyc) in enumerate(loops):
        w = np.where(k == j, wl, 0) + np.where(k + 1 == j, wh, 0)
        if not w.any():
            continue
        clen = len(x) / cyc
        pos = ((cyc_idx % cyc) + frac) * clen
        out_loops += w * read_cubic(x, pos)
    # granular: one grain per engine cycle, walk when RPM holds still
    sweep, marks, grpm = em["sweep"], em["marks"], em["grain_rpm"]
    out_gran = np.zeros(n)
    if share.max() > 0:
        half = int(gs.s.get("GranularHoldWalkHalfLength", 2))
        exit_thr = int(gs.s.get("GranularHoldExitThreshold", 4))
        xf = gs.s.get("GranuleXFade", 0.05)
        cycles = np.unique(cyc_idx)
        cur = None
        starts = {}
        for c in cycles:
            idx = np.searchsorted(cyc_idx, c)
            target = int(np.argmin(np.abs(grpm - rpm[idx])))
            if cur is None or abs(target - cur) > exit_thr:
                cur = target
            else:
                cur = int(np.clip(cur + rng.integers(-1, 2), max(0, target - half), min(len(grpm) - 1, target + half)))
            starts[c] = cur
        sel = np.array([starts[c] for c in cyc_idx])
        gstart, glen = marks[sel], marks[np.minimum(sel + 1, len(marks) - 1)] - marks[sel]
        main = read_cubic(sweep, gstart + frac * glen)
        # overlap: the previous grain carried on into this cycle, fading out over xf of a cycle
        prev = np.array([starts.get(c - 1, starts[c]) for c in cyc_idx])
        pstart, plen = marks[prev], marks[np.minimum(prev + 1, len(marks) - 1)] - marks[prev]
        tail = read_cubic(sweep, pstart + (1 + frac) * plen)
        fade = np.clip(frac / max(xf, 1e-3), 0, 1)
        out_gran = main * np.sqrt(fade) + tail * np.sqrt(1 - fade)
    return out_loops * (1 - share) + out_gran * share


def ease(x, tau, dt):
    a = 1 - math.exp(-dt / tau)
    y = np.empty_like(x)
    acc = x[0]
    for i, v in enumerate(x):
        acc += (v - acc) * a
        y[i] = acc
    return y


def render(gs, rpm_blocks, thr_blocks, block=512, tune=Tune):
    rng = np.random.default_rng(tune.walk_seed)
    n = len(rpm_blocks) * block
    tb = np.arange(len(rpm_blocks)) * block + block / 2
    ts = np.arange(n)
    rpm = np.interp(ts, tb, rpm_blocks)
    thr = np.interp(ts, tb, thr_blocks)
    rpm = np.clip(rpm, gs.s.get("MinRPM", 0), gs.s.get("MaxRPM", 1e9))
    # engine-cycle clock
    phase = np.cumsum(rpm / CYCLE_SAMPLES)
    cyc_idx = np.floor(phase).astype(np.int64)
    # loop<->granular balance (per block, then per sample)
    dt = block / SR
    rate = np.abs(np.gradient(rpm_blocks, dt))
    rate = ease(rate, tune.rate_tau, dt)
    lo_r, hi_r = gs.s["LoopRPMRate"], gs.s["GranularRPMRate"]
    share_b = np.clip((rate - lo_r) / max(hi_r - lo_r, 1e-6), 0, 1)
    share_b = np.minimum(share_b, curve(gs.bal_max, rpm_blocks))
    share_b = np.maximum(share_b, curve(gs.bal_min, rpm_blocks))
    share_b = ease(share_b, tune.balance_tau, dt)
    share = np.interp(ts, tb, share_b)
    # acc/dec
    acc_b = ease(np.clip((np.asarray(thr_blocks) - tune.accdec_lo) / (tune.accdec_hi - tune.accdec_lo), 0, 1), tune.accdec_tau, dt)
    acc = np.interp(ts, tb, acc_b)
    out = np.zeros(n)
    for kind, w in (("acc", np.sqrt(acc)), ("dec", np.sqrt(1 - acc))):
        em = gs.emitters.get(kind)
        if em is None or em["silent"]:
            continue
        out += w * render_emitter(em, gs, rpm, phase, cyc_idx, share, tune, rng)
    gain = gs.s.get("MasterVolume", 1) * curve(gs.curves.get("Throttle"), thr)
    if "NormEngineRPM" in gs.curves:
        gain = gain * curve(gs.curves["NormEngineRPM"], np.clip(rpm / 7500, 0, 1))
    return out * gain, dict(rpm=rpm_blocks, share=share_b, acc=acc_b)


def load_sets(es_dir, grains_dir):
    eng = GrainSet(es_dir, "G_V8SCM_American_Muscle_12_Eng__G_V8SCM_American_Muscle_12_Exh",
                   ["Eng_Acc_G_V8SCM_American_Muscle_12.txt", "Eng_Dec_G_V8SCM_American_Muscle_12.txt"],
                   os.path.join(grains_dir, "G_V8SCM_American_Muscle_12_Eng.xml"), baked_rpm_curve=True)
    intake = GrainSet(es_dir, "G_V8NM_American_Muscle_1_Int",
                      ["Int_Acc_G_V8NM_American_Muscle_1.txt", "Int_Dec_G_V8NM_American_Muscle_1.txt"],
                      os.path.join(grains_dir, "G_V8NM_American_Muscle_1_Int.xml"), baked_rpm_curve=False)
    return eng, intake


def trace(spec):
    if spec == "ramp":   # idle, a pull 1500 -> 6800 in 3 s, hold, lift to 1500
        t = np.arange(0, 12, 512 / SR)
        rpm = np.interp(t, [0, 2, 2.2, 5.2, 6.5, 8.5, 12], [800, 800, 1500, 6800, 6800, 1500, 1500])
        thr = np.interp(t, [0, 2, 2.1, 6.5, 6.6, 12], [0, 0, 1, 1, 0, 0])
        return rpm, thr
    if spec == "cruise":  # steady RPMs, half throttle
        t = np.arange(0, 12, 512 / SR)
        rpm = np.interp(t, [0, 4, 4.5, 8, 8.5, 12], [2500, 2500, 4000, 4000, 5500, 5500])
        return rpm, np.full_like(t, 0.5)
    import csv
    rows = list(csv.DictReader(open(spec)))
    return np.array([float(r["rpm"]) for r in rows]), np.array([float(r["throttle"]) for r in rows])


def write_wav(path, x):
    x = np.clip(x, -1, 1)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes((x * 32767).astype("<i2").tobytes())


if __name__ == "__main__":
    es_dir, grains_dir, spec, out = sys.argv[1:5]
    eng, intake = load_sets(es_dir, grains_dir)
    rpm_b, thr_b = trace(spec)
    e, info = render(eng, rpm_b, thr_b)
    i, _ = render(intake, rpm_b, thr_b)
    mix = e + 0.5 * i
    np.save(out.replace(".wav", "-engine.npy"), e)
    np.save(out.replace(".wav", "-info.npy"), np.stack([info["rpm"], info["share"], info["acc"]]))
    write_wav(out, mix / max(1e-9, np.abs(mix).max()) * 0.8)
    print(f"{out}: {len(mix) / SR:.1f} s, engine peak {np.abs(e).max():.3f}, granular share mean {info['share'].mean():.2f}")
