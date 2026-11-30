r"""Write the manifest our own synth (SynthWrapper 0.2+) loads: one plain-text file per car beside the converted audio.

  car <name>
  redline <rpm>                        NormEngineRPM curves take rpm / redline (the converter's --redline, default 7500)
  rpmscalar <x>                        FH6's per-car RPMScalar (the synth plays game rpm * x); from --car-xml
  crack <audio>                        a gear crack one-shot (FH6's GearCrack bank); one line each
  limiter <audio>                      a rev limiter bounce one-shot (FH6's Limiter bank); one line each
  backfire <audio>                     a backfire pop one-shot (FH6's Backfire bank); one line each
  throttlebody <audio>                 a throttle body one-shot (FH6's ThrottleBody bank); one line each
  bov <lo> <hi> [small|medium|large] <audio>   0.8.0: a blow-off valve sound (FH6's TurboBOV banks) for turbo upgrade
                                       levels lo..hi; FH6 has three sizes of each (medium if the word is left out)
  cbov <lo> <hi> [size] <audio>        ... a centrifugal supercharger's (FH6's CentrifugalBOV banks), by its level
  gearin <audio>, gearout <audio>      0.8.0: the gear lever, heard inside and outside the car (FH6's Gears banks)
  avas <audio>                         0.8.0: the tone an electric car makes in reverse (looped)
  channel <Engine|Exhaust|Intake|Super|CSC|Turbo|Transmission|InternalL|InternalR>
                                       Super: a positive-displacement supercharger's set, CSC: a centrifugal one's
                                       (SynthWrapper plays them, and Turbo, in the Intake group; Transmission and the
                                       cabin sets InternalL / InternalR in the Engine group)
  levels <lo> <hi>                     the group's upgrade levels this set plays at (FH2 part Level 0-3 = FH6 Stock, Street,
                                       Sport, Race); every level if absent
  when <channel> <lo> <hi>             ... and only while another of the car's groups is at these levels (the Engine group
                                       plays the merged engine+exhaust set unless a separately recorded exhaust is fitted)
  set <folder>
  s <setting> <number>                 every numeric attribute of FH6's <Channel> (MasterVolume, LoopRPMRate, ...)
  control <name>                       0.8.0: FH6's ControlParameter when it isn't EngineRPM (TransmissionRPM, TurboRPM,
                                       ElectricMotorRPM): what drives the set
  shiftcurve <n> <key value> x n       0.8.0: GearShiftCompleteVolumeCurve (ms since a gear change -> volume), when it
                                       isn't flat at 1
  curve <Throttle|NormEngineRPM|...> <n> <key value> x n
  balmin <n> <key value> x n           GranularBalanceMinCurve
  balmax <n> <key value> x n           GranularBalanceMaxCurve
  gearcrack <MinRPM> <Volume> <OnGearDownToo 0|1> <Attack ms> <AttackAmp> <Hold ms> <Decay ms> <SustainAmp> <Release ms>
  emitter <acc|dec>
  sweep <audio> <markers>
  loop <rpm> <cycles> <audio>
Paths are relative to the EngineSynth folder (backslashes). Audio is float32 mono, 48 kHz, at 16-bit scale. Emitters
whose audio is all silent (FH6's Intake has no off-throttle sound) are left out. A NormEngineRPM curve the converter
already baked into a merged set's audio is left out, and its MasterVolume is written as 1 (0.8.0: the converter
baked that too, so the GTD's merged set played it twice, +0.5 dB).

Emitters with no loop are left out too (FH6's supercharger Dec emitter is a sweep only, and its set plays loops
only); 0.8.0 keeps those with one (a turbo's Dec emitter). A set left with no emitter is left out whole (the synth
refuses a car with one).

--for=<SynthWrapper version>: which SynthWrapper the file is for; 0.8 unless given (the first released version is
0.8.2). SynthWrapper 0.7.4 and older, which were never released, refuse a manifest with a line they don't know:
--for=0.7 writes exactly what the 0.7.4 tool wrote (no control / shiftcurve lines, emitters with fewer than 2 loops
left out, a merged set's MasterVolume as it was) and refuses the 0.8.0 channels and one-shot options.

One-shots: --crack=, --limiter=, --backfire= and --throttlebody= <glob of WAVs> (decoded from FH6's banks with vgmstream) are
converted to float32 at 16-bit scale into <EngineSynth>\OneShots\<name>\. 0.8.0: so are --bov= and --cbov= (each may be
given several times; "<lo>-<hi>:<small|medium|large>:<glob>", or just a glob for every level, medium), --gears-in=,
--gears-out= and --avas=.

One-shot levels: FH6's banks hold every set at about the same level (its 10 backfire sets within 1.5 dB of each other),
and FH6 mixes them against the engine in its events, which aren't read. So they're set against the car's own engine:
scaled by the car's stock engine level (its stock Engine set's on-throttle sweep, RMS over its loud part, times
MasterVolume) over the Mustang GTD's (3447, whose pops and cracks were heard and kept), never above FH6's level. The
'92 RX-7's engine is 4.8 dB quieter, and its rotary pops played 19.6 dB over it (the GTD's 13.7). Backfires are also
smoothed a little (taps 1/4 1/2 1/4: -3 dB at 12 kHz): FH6's rotary pops jump 12,688 in one sample, a click.

Usage: python -I make_manifest.py [--redline=7500] [--car-xml=<FH6 modularcars xml>] [--crack=<glob>] [--limiter=<glob>]
           [--backfire=<glob>] [--throttlebody=<glob>] [--bov=[<lo>-<hi>:<size>:]<glob>] [--cbov=...] [--gears-in=<glob>]
           [--gears-out=<glob>] [--avas=<glob>] [--for=0.7]
           <EngineSynth dir> <fh6-grains dir> <car> <channel>=<set folder>:<FH6 xml name>[:baked][:levels=0-3]
           [:when=<Channel>/<lo>-<hi>] ...
"""
import glob
import os
import re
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


CHANNELS = ("Engine", "Exhaust", "Intake", "Super", "CSC", "Turbo", "Transmission", "InternalL", "InternalR")


def oneshots(es, pattern, kind, gain=1.0, key=None):
    """Converts the WAVs matching pattern into EngineSynth\\OneShots\\<bank name>\\, times gain (backfires smoothed a
    little: see One-shot levels); returns manifest lines, each "<key or kind> <path>"."""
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
        out.append(f"{key or kind} {dst}")
    print(f"  {key or kind}: {len(files)} one-shots from {name}" + (f", x{gain:.2f}" if gain != 1 else ""))
    return out


def main(argv):
    redline, car_xml, crack, limiter, backfire, tbody = 7500.0, None, None, None, None, None
    bovs, gears_in, gears_out, avas = [], None, None, None  # 0.8.0; bovs: (key, lo, hi, size, glob)
    target = (0, 8)  # --for=: the SynthWrapper version the manifest is for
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
        elif a.startswith("--bov=") or a.startswith("--cbov="):
            key, v = a[2:].split("=", 1)
            m = re.match(r"(-?\d+)-(-?\d+):(small|medium|large):(.+)$", v)
            bovs.append((key, int(m.group(1)), int(m.group(2)), m.group(3), m.group(4)) if m else
                        (key, -100, 100, "medium", v))
        elif a.startswith("--gears-in="):
            gears_in = a.split("=", 1)[1]
        elif a.startswith("--gears-out="):
            gears_out = a.split("=", 1)[1]
        elif a.startswith("--avas="):
            avas = a.split("=", 1)[1]
        elif a.startswith("--for="):
            target = tuple(int(x) for x in a.split("=", 1)[1].split(".")[:2])
        elif a.startswith("--"):
            raise SystemExit(f"unknown option {a}")
        else:
            args.append(a)
    v8 = target >= (0, 8)
    if not v8 and (bovs or gears_in or gears_out or avas):
        raise SystemExit("--bov=, --cbov=, --gears-in=, --gears-out= and --avas= can't go with --for=0.7 (SynthWrapper 0.7.4 "
                         "refuses a manifest with them)")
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
        if channel not in CHANNELS:
            raise SystemExit(f"unknown channel {channel}")
        if not v8 and channel not in CHANNELS[:4]:
            raise SystemExit(f"channel {channel} can't go with --for=0.7 (SynthWrapper 0.7.4 doesn't play it)")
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
            if v8 and baked and k == "MasterVolume":
                v = "1"  # the converter baked each merged set's own into the audio
            try:
                out.append(f"s {k} {float(v)!r}")
            except ValueError:
                pass
        control = root.find("Channel").get("ControlParameter")
        if v8 and control and control != "EngineRPM":
            out.append(f"control {control}")
        shift = root.find("GearShiftCompleteVolumeCurve")
        if shift is None:
            shift = next(root.iter("GearShiftCompleteVolumeCurve"), None)
        if v8 and shift is not None and any(float(pt.get("Value")) != 1 for pt in shift.iter("Point")):
            out.append(f"shiftcurve {points(shift)}")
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
            # FH6 has sets with two loops at one speed (Turbo_Turbine_SportsCar's top two): the synth blends between
            # speeds and refuses a manifest whose loops don't rise, so the first of such a pair is kept
            same = [f for (r0, _), (r1, f) in zip(loops, loops[1:]) if f"{r1:.4f}" == f"{r0:.4f}"]
            if same:
                print(f"  {channel}: {len(same)} loop(s) at a speed another loop has, left out ({', '.join(same)})")
                loops = [l for l in loops if l[1] not in same]
            audio = [gran[2]] + [f for _, f in loops]
            if all(np.abs(np.fromfile(os.path.join(es, *a.split("\\")), dtype="<f4")).max() == 0 for a in audio):
                print(f"  {channel} {kind}: silent, left out")
                continue
            if len(loops) < (1 if v8 else 2):
                print(f"  {channel} {kind}: {len(loops)} loop(s), left out")
                continue
            out += [f"emitter {kind}", f"sweep {gran[2]} {gran[1]}"]
            # (a merged set's MasterVolume counts twice here, as it did when the reference level was taken)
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
    for pattern, kind in ((crack, "crack"), (limiter, "limiter"), (backfire, "backfire"), (tbody, "throttlebody"),
                          (gears_in, "gearin"), (gears_out, "gearout"), (avas, "avas")):
        if pattern:
            shots += oneshots(es, pattern, kind, gain)
    for key, lo, hi, size, pattern in bovs:
        shots += oneshots(es, pattern, key, gain, key=f"{key} {lo} {hi} {size}")
    out = head + shots + out
    path = os.path.join(es, car + ".synth")
    with open(path, "w", newline="\n") as f:
        f.write("\n".join(out) + "\n")
    print(f"wrote {path} ({len(out)} lines)")


if __name__ == "__main__":
    sys.exit(main(sys.argv))
