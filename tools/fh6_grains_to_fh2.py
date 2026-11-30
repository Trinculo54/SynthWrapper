"""Convert decrypted FH6 engine grain sets into the files FH2's built-in "PG Engine Synth" reads.

FH2's synth (forza_durango_release_final.exe) loads, from GAME:\\Media\\Audio\\EngineSynth\\:
  <car>.eng          lines "<Engine|Exhaust|Intake|Internal>,<channel .txt>", CRLF line ends: the DSP's "Eng File"
                     parser drops the character before each '\n', taking it for the '\r'
  <channel>.txt      one emitter per file: setting lines (LoopRPMRate, GranularRPMRate, RPMBufferZone,
                     RPMSmoothing, GranuleXFade, MinRPM, MaxRPM), throttlelevel,acc|dec, loop,<rpm>,<file>,
                     granular,<markers.dat>,<file>. Keys are compared with _stricmp.
  audio files        raw little-endian float32 mono at 48 kHz, no header (the loader reads size/4 samples), at
                     16-bit scale (+-32768, not +-1.0): the DSP's read callback multiplies the output by 1/32768.
                     Each loop must hold a whole number of engine cycles at its RPM (see "loop" below).
  markers .dat       one sample position per line (strtod).
Every path in a .txt or .eng is relative to the EngineSynth folder, not to the file naming it.

FH6 ships each grain set as a (Method 22) zip with Acc/Dec .txt files in nearly the same format, MS ADPCM WAVs and
the same .dat markers, plus <set>.xml holding the settings. This decodes the WAVs, rewrites the .txt files with the
settings and the new paths, copies the markers, and writes a .eng for the car.

Usage:
  python -I fh6_grains_to_fh2.py <out EngineSynth dir> <car name> [--redline=7500]
         Engine=<set dir>[+<set dir>] [Exhaust=<set dir>] [Intake=<set dir>] [Super=<set dir>] [CSC=<set dir>]
         [Turbo=<set dir>] [Transmission=<set dir>] [InternalL=<set dir>] [InternalR=<set dir>]
where <set dir> is a decrypted grain set folder (…\\G_V8SCM_American_Muscle_12_Eng.extracted) with its
<set>.xml beside it. "Engine=<eng dir>+<exh dir>" mixes sets recorded together (same loops and markers) into one
channel: give FH2 one synth for them, because two synths drift apart and the mics comb-filter. A channel left out of
the .eng is muted by SynthWrapper. Each set's MasterVolume, and its NormEngineRPM volume curve (RPM / redline), are
baked into the mixed audio.

A channel may be given more than once (a set per upgrade level). Super is a positive-displacement supercharger's set,
CSC a centrifugal one's; Turbo, Transmission and the cabin sets InternalL / InternalR are FH6's other sets (0.8.0).
FH2's own synth knows only the first three; the rest are for SynthWrapper, which reads make_manifest.py's file and
not the .eng.
"""
import os
import re
import struct
import sys
import xml.etree.ElementTree as ET

SETTINGS = ["LoopRPMRate", "GranularRPMRate", "RPMBufferZone", "RPMSmoothing", "GranuleXFade", "MinRPM", "MaxRPM"]
CHANNEL_PREFIX = {"Engine": "Eng", "Exhaust": "Exh", "Intake": "Int", "Super": "DSC",  # Super: supercharger (P4)
                  "CSC": "CSC", "Turbo": "Tbo", "Transmission": "Trn", "InternalL": "InL", "InternalR": "InR"}  # 0.8.0
EMITTER_TYPE = dict(CHANNEL_PREFIX)
CYCLE_SAMPLES = 60 * 2 * 48000  # samples * rpm / CYCLE_SAMPLES = engine cycles (one per two revolutions, 48 kHz)


def read_wav(path):
    d = open(path, "rb").read()
    if d[:4] != b"RIFF" or d[8:12] != b"WAVE":
        raise ValueError(f"{path}: not a WAV")
    fmt = data = None
    i = 12
    while i + 8 <= len(d):
        cid, size = d[i:i + 4], struct.unpack_from("<I", d, i + 4)[0]
        body = d[i + 8:i + 8 + size]
        if cid == b"fmt ":
            fmt = body
        elif cid == b"data":
            data = body
        i += 8 + size + (size & 1)
    if fmt is None or data is None:
        raise ValueError(f"{path}: no fmt or data chunk")
    return fmt, data


def decode_ms_adpcm(fmt, data):
    tag, channels, rate, _, block_align, bits = struct.unpack_from("<HHIIHH", fmt, 0)
    if tag != 2 or channels != 1 or bits != 4:
        raise ValueError(f"expected mono 4-bit MS ADPCM, got tag {tag}, {channels} ch, {bits} bits")
    _, samples_per_block, ncoef = struct.unpack_from("<HHH", fmt, 16)
    coefs = [struct.unpack_from("<hh", fmt, 22 + 4 * k) for k in range(ncoef)]
    adapt = [230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230]
    out = []
    for b in range(0, len(data) - 6, block_align):
        block = data[b:b + block_align]
        if len(block) < 7:
            break
        pred, delta, s1, s2 = struct.unpack_from("<Bhhh", block, 0)
        c1, c2 = coefs[pred]
        out.append(s2)
        out.append(s1)
        n = 2
        for byte in block[7:]:
            for nib in (byte >> 4, byte & 0x0F):
                if n >= samples_per_block:
                    break
                signed = nib - 16 if nib & 8 else nib
                p = ((s1 * c1) + (s2 * c2)) // 256 + signed * delta
                p = max(-32768, min(32767, p))
                out.append(p)
                s2, s1 = s1, p
                delta = max(16, (adapt[nib] * delta) // 256)
                n += 1
    return rate, out


def write_f32(path, samples):
    # At 16-bit scale (-32768..32767): the synth's read callback (0x141019260) scales its output by 1/32768.
    with open(path, "wb") as f:
        f.write(struct.pack(f"<{len(samples)}f", *[float(s) for s in samples]))


def settings_from_xml(path):
    ch = ET.parse(path).getroot().find("Channel")
    return {k: ch.get(k) for k in SETTINGS if ch.get(k) is not None}


class GrainSet:
    """One decrypted FH6 grain set folder and its <set>.xml."""

    def __init__(self, set_dir):
        self.dir = set_dir
        self.name = re.sub(r"\.extracted$", "", os.path.basename(os.path.normpath(set_dir)))
        root = ET.parse(os.path.join(os.path.dirname(os.path.normpath(set_dir)), self.name + ".xml")).getroot()
        ch = root.find("Channel")
        self.settings = {k: ch.get(k) for k in SETTINGS if ch.get(k) is not None}
        self.master = float(ch.get("MasterVolume", "1"))
        # FH6's volume curve over normalised engine RPM, if the set has one (FH2's synth has no curves, so it's baked
        # into the audio: per loop at the loop's RPM, per grain at the grain's RPM).
        self.rpm_curve = None
        for vc in root.iter("VolumeCurve"):
            if vc.get("InputType") == "NormEngineRPM":
                pts = sorted((float(p.get("Key")), float(p.get("Value"))) for p in vc.iter("Point"))
                self.rpm_curve = ([k for k, _ in pts], [v for _, v in pts])
        txts = sorted(f for f in os.listdir(set_dir) if f.lower().endswith(".txt"))
        self.prefix = txts[0].split("_", 1)[0] if txts else ""

    def gain(self, rpm, redline):
        import numpy as np
        g = np.full(np.shape(rpm), self.master, dtype=np.float64)
        if self.rpm_curve:
            g = g * np.interp(np.clip(np.asarray(rpm) / redline, 0, 1), *self.rpm_curve)
        return g

    def file(self, primary_prefix, name):
        """This set's counterpart of the primary set's file `name` (sweep files carry the set's prefix)."""
        if primary_prefix and name.startswith(primary_prefix + "_"):
            return self.prefix + name[len(primary_prefix):]
        return name

    def decode(self, name):
        import numpy as np
        fmt, data = read_wav(os.path.join(self.dir, name))
        rate, samples = decode_ms_adpcm(fmt, data)
        if rate != 48000:
            raise ValueError(f"{self.name}\\{name}: {rate} Hz, FH2's synth assumes 48000")
        return np.asarray(samples, dtype=np.float64)


def convert_set(channel, set_dirs, out_root, redline):
    """Writes <out_root>/<set>/… and returns the channel .txt paths (relative to out_root). With several sets (Engine
    and Exhaust recorded together, with the same loops and grain markers), their audio is mixed sample for sample,
    so one synth plays them in lockstep: two FH2 synths drift apart and the two mics comb-filter into a wobble."""
    import numpy as np
    sets = [GrainSet(d) for d in set_dirs]
    primary = sets[0]
    settings = primary.settings
    set_name = primary.name if len(sets) == 1 else "__".join(s.name for s in sets)
    out_dir = os.path.join(out_root, set_name)
    os.makedirs(out_dir, exist_ok=True)

    converted = {}
    sweep_ref = {}  # the current .txt's granular sweep and markers, for aligning its loops

    def align_to_sweep(loop, rpm, name):
        """FH2 plays every loop from the same engine-cycle phase (sample = (cycle index + phase) * cycle length), so a
        loop whose sample 0 isn't at the sweep's cycle start plays out of step with its neighbours and the sweep, and
        their crossfade interferes. Loops are whole cycles, so rotating one keeps it seamless."""
        if "sweep" not in sweep_ref:
            return loop
        sweep, marks = sweep_ref["sweep"], sweep_ref["marks"]
        n = 2048
        cycles = int(round(len(loop) * rpm / CYCLE_SAMPLES))
        clen = len(loop) / cycles

        def resample(seg):
            return np.interp(np.linspace(0, len(seg) - 1, n), np.arange(len(seg)), seg)

        lc = np.mean([resample(loop[int(round(k * clen)):int(round((k + 1) * clen))]) for k in range(cycles)], axis=0)
        grain_rpm = CYCLE_SAMPLES / np.diff(marks)
        near = np.argsort(np.abs(grain_rpm - rpm))[:6]
        if abs(grain_rpm[near[0]] - rpm) > 150:  # the idle loop sits ~100 rpm below the sweep's first grain
            return loop
        gc = np.mean([resample(sweep[int(marks[i]):int(marks[i + 1])]) for i in near], axis=0)
        a, b = gc - gc.mean(), lc - lc.mean()
        corr = np.fft.irfft(np.fft.rfft(a) * np.conj(np.fft.rfft(b)), n)
        k = int(np.argmax(corr))
        likeness = corr[k] / np.sqrt((a * a).sum() * (b * b).sum() + 1e-30)
        frac = k / n
        if likeness < 0.5 or min(frac, 1 - frac) < 0.05:
            return loop
        shift = int(round(frac * clen))
        print(f"    {name}: rotated {frac:.2f} of a cycle ({shift} samples) to line up with the sweep (likeness {likeness:.2f})")
        return np.roll(loop, shift)

    def write(name, mixed):
        new = re.sub(r"(_ADPCM)?\.wav$", "", name) + ".f32"
        write_f32(os.path.join(out_dir, new), [float(v) for v in mixed])
        converted[name] = (new, len(mixed))
        return set_name + "\\" + new

    def decode_all(name):
        parts = [s.decode(s.file(primary.prefix, name)) for s in sets]
        if len({len(p) for p in parts}) != 1:
            raise ValueError(f"{name}: the sets' versions differ in length {[len(p) for p in parts]}, so they can't be mixed")
        return parts

    def mix_loop(name, rpm):
        parts = decode_all(name)
        mixed = parts[0] if len(sets) == 1 else sum(p * float(s.gain(rpm, redline)) for p, s in zip(parts, sets))
        return write(name, align_to_sweep(mixed, rpm, name))

    def mix_sweep(name, marks):
        parts = decode_all(name)
        if len(sets) == 1:
            mixed = parts[0]
        else:
            m = np.asarray(marks)
            centres, grain_rpm = (m[1:] + m[:-1]) / 2, CYCLE_SAMPLES / np.diff(m)
            rpm = np.interp(np.arange(len(parts[0])), centres, grain_rpm)
            mixed = sum(p * s.gain(rpm, redline) for p, s in zip(parts, sets))
        sweep_ref["sweep"], sweep_ref["marks"] = mixed, np.asarray(marks)
        return write(name, mixed)

    def samples_of(name):
        fmt, data = read_wav(os.path.join(primary.dir, name))
        blocks, rem = divmod(len(data), struct.unpack_from("<H", fmt, 12)[0])
        spb = struct.unpack_from("<H", fmt, 18)[0]
        return blocks * spb + (0 if rem < 7 else 2 + (rem - 7) * 2)

    txts = []
    for txt in sorted(f for f in os.listdir(primary.dir) if f.lower().endswith(".txt")):
        lines = [l.strip() for l in open(os.path.join(primary.dir, txt), encoding="utf-8-sig") if l.strip()]
        sweep_ref.clear()  # FH6's files list the granular sweep before the loops
        for s in sets[1:]:
            other = [l.strip() for l in open(os.path.join(s.dir, s.file(primary.prefix, txt)), encoding="utf-8-sig") if l.strip()]
            if sorted(l for l in other if l.lower().startswith("loop")) != sorted(l for l in lines if l.lower().startswith("loop")):
                raise ValueError(f"{s.name}: its loops differ from {primary.name}'s, so they can't be mixed")
        out = [f"emitter,{EMITTER_TYPE[channel]}"]
        out += [f"{k},{v}" for k, v in settings.items()]
        loops = granulars = 0
        for l in lines:
            t = l.split(",")
            key = t[0].lower()
            if key == "throttlelevel":
                out.append(f"throttlelevel,{t[1].lower()}")
            elif key == "loop":
                # FH2's loop loader (0x14100F9D0) asserts that the loop holds a whole number of engine cycles
                # (samples * rpm / 60 * 0.5 / 48000 within 0.05 of an integer) and crashes otherwise. FH6's labels
                # are rounded RPMs; its 4th field is the cycle count, so give FH2 the exact RPM for it.
                samples = samples_of(t[2])
                cycles = int(t[3]) if len(t) > 3 and t[3].strip() else round(samples * float(t[1]) / CYCLE_SAMPLES)
                rpm = cycles * CYCLE_SAMPLES / samples
                check = samples * float(f"{rpm:.4f}") / CYCLE_SAMPLES
                if abs(check - round(check)) > 0.01 or abs(rpm - float(t[1])) > max(50.0, 0.01 * float(t[1])):
                    raise ValueError(f"{t[2]}: {cycles} cycles in {samples} samples is {rpm:.1f} rpm, labelled {t[1]}")
                path = mix_loop(t[2], rpm)
                out.append(f"loop,{rpm:.4f},{path}")
                loops += 1
            elif key == "granular":
                dat = t[1]
                raw = open(os.path.join(primary.dir, dat), "rb").read()
                for s in sets[1:]:
                    if open(os.path.join(s.dir, s.file(primary.prefix, dat)), "rb").read() != raw:
                        raise ValueError(f"{s.name}: its grain markers differ from {primary.name}'s, so they can't be mixed")
                with open(os.path.join(out_dir, dat), "wb") as dst:
                    dst.write(raw)
                marks = [float(x) for x in raw.decode().split()]
                wav = mix_sweep(t[2], marks)
                length = converted[t[2]][1]
                # markers are grain boundaries: the last one is where the last grain ends, which may be the
                # recording's last sample (12 of FH6's 1,084 sets), never past it
                if marks[-1] > length or any(b <= a for a, b in zip(marks, marks[1:])):
                    raise ValueError(f"{dat}: markers don't fit {t[2]} ({len(marks)} marks, last {marks[-1]}, {length} samples)")
                out.append(f"granular,{set_name}\\{dat},{wav}")
                granulars += 1
            else:
                print(f"  {txt}: line not carried over: {l}")
        if loops > 64 or granulars > 4:
            raise ValueError(f"{txt}: {loops} loops / {granulars} granulars is more than FH2's emitter holds (64 / 4)")
        with open(os.path.join(out_dir, txt), "w", newline="\r\n") as f:
            f.write("\n".join(out) + "\n")
        txts.append(set_name + "\\" + txt)
        gains = ", ".join(f"{s.name} x{s.master:g}{' with its RPM curve' if s.rpm_curve else ''}" for s in sets)
        print(f"  {channel}: {txt}: {loops} loops, {granulars} granular ({gains})")
    return txts


def main(argv):
    args = [a for a in argv[1:] if not a.startswith("--")]
    opts = dict(a[2:].split("=", 1) for a in argv[1:] if a.startswith("--") and "=" in a)
    if len(args) < 3:
        print(__doc__)
        return 2
    out_root, car = args[0], args[1]
    redline = float(opts.get("redline", "7500"))
    os.makedirs(out_root, exist_ok=True)
    eng_lines = []
    for spec in args[2:]:
        channel, set_dirs = spec.split("=", 1)
        if channel not in CHANNEL_PREFIX:
            raise SystemExit(f"unknown channel {channel}")
        for txt in convert_set(channel, set_dirs.split("+"), out_root, redline):
            eng_lines.append(f"{channel},{txt}")
    with open(os.path.join(out_root, car + ".eng"), "w", newline="\r\n") as f:
        f.write("\n".join(eng_lines) + "\n")
    print(f"wrote {car}.eng with {len(eng_lines)} channel files")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
