r"""Write the manifest our own synth (SynthWrapper 0.2+) loads: one plain-text file per car beside the converted audio.

  car <name>
  redline <rpm>                        NormEngineRPM curves take rpm / redline (the converter's --redline, default 7500)
  rpmscalar <x>                        FH6's per-car RPMScalar (the synth plays game rpm * x); from --car-xml
  crack <audio>                        a gear crack one-shot (FH6's GearCrack bank); one line each
  limiter <audio>                      a rev limiter bounce one-shot (FH6's Limiter bank); one line each
  backfire <audio>                     a backfire pop one-shot (FH6's Backfire bank); one line each
  throttlebody <audio>                 a throttle body one-shot (FH6's ThrottleBody bank); one line each
  channel <Engine|Exhaust|Intake|Super>   (Super: the supercharger's set; SynthWrapper plays it in the Intake group)
  levels <lo> <hi>                     the group's upgrade levels this set plays at (FH2 part Level 0-3 = FH6 Stock, Street,
                                       Sport, Race); every level if absent
  when <channel> <lo> <hi>             ... and only while another of the car's groups is at these levels (the Engine group
                                       plays the merged engine+exhaust set unless a separately recorded exhaust is fitted)
  set <folder>
  s <setting> <number>                 every numeric attribute of FH6's <Channel> (MasterVolume, LoopRPMRate, ...)
  curve <Throttle|NormEngineRPM|...> <n> <key value> x n
  balmin <n> <key value> x n           GranularBalanceMinCurve
  balmax <n> <key value> x n           GranularBalanceMaxCurve
  gearcrack <MinRPM> <Volume> <OnGearDownToo 0|1> <Attack ms> <AttackAmp> <Hold ms> <Decay ms> <SustainAmp> <Release ms>
  emitter <acc|dec>
  sweep <audio> <markers>
  loop <rpm> <cycles> <audio>
Paths are relative to the EngineSynth folder (backslashes). Audio is float32 mono, 48 kHz, at 16-bit scale. Emitters
whose audio is all silent (FH6's Intake has no off-throttle sound) are left out. A NormEngineRPM curve the converter
already baked into a merged set's audio is left out.

Emitters with fewer than 2 loops are left out too (the synth needs a pair to crossfade; FH6's supercharger Dec emitter
is a sweep only, and its set plays loops only). A set left with no emitter is left out whole (the synth refuses a car
with one).

One-shots: --crack=, --limiter=, --backfire= and --throttlebody= <glob of WAVs> (decoded from FH6's banks with vgmstream) are
converted to float32 at 16-bit scale into <EngineSynth>\OneShots\<name>\.

One-shot levels: FH6's banks hold every set at about the same level (its 10 backfire sets within 1.5 dB of each other),
and FH6 mixes them against the engine in its events, which aren't read. So they're set against the car's own engine:
scaled by the car's stock engine level (its stock Engine set's on-throttle sweep, RMS over its loud part, times
MasterVolume) over the Mustang GTD's (3447, whose pops and cracks were heard and kept), never above FH6's level. The
'92 RX-7's engine is 4.8 dB quieter, and its rotary pops played 19.6 dB over it (the GTD's 13.7). Backfires are also
smoothed a little (taps 1/4 1/2 1/4: -3 dB at 12 kHz): FH6's rotary pops jump 12,688 in one sample, a click.

Usage: python -I make_manifest.py [--redline=7500] [--car-xml=<FH6 modularcars xml>] [--crack=<glob>] [--limiter=<glob>]
           <EngineSynth dir> <fh6-grains dir> <car> <channel>=<set folder>:<FH6 xml name>[:baked][:levels=0-3]
           [:when=<Channel>/<lo>-<hi>] ...
"""
import glob
import os
import sys
import wave
import xml.etree.ElementTree as ET

import numpy as np

CYCLE_SAMPLES = 60 * 2 * 48000
REF_ENGINE_LEVEL = 3447.0  # the Mustang GTD's stock engine level (engine_level()): one-shots play as FH6 has them on it


def points(el):
    pts = sorted((float(p.get("Key")), float(p.get("Value"))) for p in el.iter("Point"))
    return f"{len(pts)} " + " ".join(f"{k!r} {v!r}" for k, v in pts)


def loud_rms(path):
    """A float32 recording's RMS over its loud part (samples over a tenth of its peak)."""
    x = np.fromfile(path, dtype="<f4").astype(np.float64)
    a = np.abs(x)
    on = a > 0.1 * a.max() if a.size and a.max() > 0 else a > 0
    return float(np.sqrt(np.mean(x[on] ** 2))) if on.any() else 0.0


def oneshots(es, pattern, kind, gain=1.0):
    """Converts the WAVs matching pattern into EngineSynth\\OneShots\\<bank name>\\, times gain (backfires smoothed a
    little: see One-shot levels); returns manifest lines."""
    files = sorted(glob.glob(pattern), key=lambda p: (len(p), p))
    if not files:
        raise SystemExit(f"no WAVs match {pattern}")
    name = os.path.basename(files[0]).rsplit("_", 1)[0]
    rel = os.path.join("OneShots", name)
    os.makedirs(os.path.join(es, rel), exist_ok=True)
    out = []
    for i, f in enumerate(files, 1):
        w = wave.open(f)
        if w.getframerate() != 48000 or w.getsampwidth() != 2:
            raise SystemExit(f"{f}: want 48 kHz 16-bit")
        x = np.frombuffer(w.readframes(w.getnframes()), dtype="<i2").reshape(-1, w.getnchannels()).mean(1)
        if kind == "backfire":
            x = np.convolve(x, [0.25, 0.5, 0.25], mode="same")
        x = x * gain
        dst = os.path.join(rel, f"{i:02d}.f32")
        x.astype("<f4").tofile(os.path.join(es, dst))
        out.append(f"{kind} {dst}")
    print(f"  {kind}: {len(files)} one-shots from {name}" + (f", x{gain:.2f}" if gain != 1 else ""))
    return out


def main(argv):
    redline, car_xml, crack, limiter, backfire, tbody = 7500.0, None, None, None, None, None
    args = []
    for a in argv[1:]:
        if a.startswith("--redline="):
            redline = float(a.split("=", 1)[1])
        elif a.startswith("--car-xml="):
            car_xml = a.split("=", 1)[1]
        elif a.startswith("--crack="):
            crack = a.split("=", 1)[1]
        elif a.startswith("--limiter="):
            limiter = a.split("=", 1)[1]
        elif a.startswith("--backfire="):
            backfire = a.split("=", 1)[1]
        elif a.startswith("--throttlebody="):
            tbody = a.split("=", 1)[1]
        else:
            args.append(a)
    es, grains, car = args[0], args[1], args[2]
    out = [f"car {car}", f"redline {redline:g}"]
    if car_xml:
        root = ET.parse(car_xml).getroot()
        for p in root.iter("Parameter"):
            if p.get("Name") == "RPMScalar":
                out.append(f"rpmscalar {float(p.get('Stock'))!r}")
    # the channels first (the one-shots' level is set against the engine's), then the one-shots go before them
    head, out = out, []
    engine_levels = []  # the stock Engine sets' on-throttle levels (loud_rms x MasterVolume)
    for spec in args[3:]:
        channel, rest = spec.split("=", 1)
        parts = rest.split(":")
        folder, xml_name = parts[0], parts[1]
        baked = "baked" in parts[2:]
        opts = dict(p.split("=", 1) for p in parts[2:] if "=" in p)
        root = ET.parse(os.path.join(grains, xml_name)).getroot()
        start, emitters = len(out), 0
        out += [f"channel {channel}"]
        if "levels" in opts:
            lo, hi = opts["levels"].split("-")
            out.append(f"levels {int(lo)} {int(hi)}")
        if "when" in opts:
            ch, rng = opts["when"].split("/")
            lo, hi = rng.split("-")
            out.append(f"when {ch} {int(lo)} {int(hi)}")
        out.append(f"set {folder}")
        for k, v in root.find("Channel").attrib.items():
            try:
                out.append(f"s {k} {float(v)!r}")
            except ValueError:
                pass
        for vc in root.iter("VolumeCurve"):
            if baked and vc.get("InputType") == "NormEngineRPM":
                continue
            out.append(f"curve {vc.get('InputType')} {points(vc)}")
        out.append(f"balmin {points(root.find('GranularBalanceMinCurve'))}")
        out.append(f"balmax {points(root.find('GranularBalanceMaxCurve'))}")
        gc = root.find("GearCrack")
        if gc is not None:
            g = lambda k: float(gc.get(k))
            out.append(f"gearcrack {g('MinRPM')!r} {g('Volume')!r} {int(gc.get('OnGearDownToo') == 'True')} {g('AttackLength')!r} "
                       f"{g('AttackAmplitude')!r} {g('HoldLength')!r} {g('DecayLength')!r} {g('SustainAmplitude')!r} "
                       f"{g('ReleaseLength')!r}")
        for txt in sorted(f for f in os.listdir(os.path.join(es, folder)) if f.endswith(".txt")):
            lines = [l.strip().split(",") for l in open(os.path.join(es, folder, txt)) if l.strip()]
            kind = [t[1] for t in lines if t[0] == "throttlelevel"][0]
            gran = [t for t in lines if t[0] == "granular"][0]
            loops = sorted((float(t[1]), t[2]) for t in lines if t[0] == "loop")
            audio = [gran[2]] + [f for _, f in loops]
            if all(np.abs(np.fromfile(os.path.join(es, *a.split("\\")), dtype="<f4")).max() == 0 for a in audio):
                print(f"  {channel} {kind}: silent, left out")
                continue
            if len(loops) < 2:
                print(f"  {channel} {kind}: {len(loops)} loop(s), left out")
                continue
            out += [f"emitter {kind}", f"sweep {gran[2]} {gran[1]}"]
            if channel == "Engine" and kind == "acc" and int(opts.get("levels", "0-3").split("-")[0]) == 0:
                engine_levels.append(loud_rms(os.path.join(es, *gran[2].split("\\"))) *
                                     float(root.find("Channel").get("MasterVolume", 1)))
            for rpm, f in loops:
                n = os.path.getsize(os.path.join(es, *f.split("\\"))) // 4
                out.append(f"loop {rpm:.4f} {int(round(n * rpm / CYCLE_SAMPLES))} {f}")
            emitters += 1
            print(f"  {channel} {kind}: {len(loops)} loops + sweep")
        if not emitters:
            # the synth refuses a set with no emitters ("no emitters"), and so the whole car: leave the set out (an
            # all-silent FH6 Intake set: the group is silent at those levels, as in FH6)
            del out[start:]
            print(f"  {channel} {folder}: no emitter left, set left out")
    level = max(engine_levels, default=0.0)
    gain = min(1.0, level / REF_ENGINE_LEVEL) if level > 0 else 1.0
    print(f"  one-shots: the stock engine's level {level:.0f} (the GTD's {REF_ENGINE_LEVEL:.0f}): x{gain:.2f}"
          + (f" ({20 * np.log10(gain):+.1f} dB)" if gain < 1 else ""))
    shots = []
    for pattern, kind in ((crack, "crack"), (limiter, "limiter"), (backfire, "backfire"), (tbody, "throttlebody")):
        if pattern:
            shots += oneshots(es, pattern, kind, gain)
    out = head + shots + out
    path = os.path.join(es, car + ".synth")
    with open(path, "w", newline="\n") as f:
        f.write("\n".join(out) + "\n")
    print(f"wrote {path} ({len(out)} lines)")


if __name__ == "__main__":
    sys.exit(main(sys.argv))
