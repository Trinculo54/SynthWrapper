# SynthWrapper

An FH2 Mod Platform mod that plays Forza Horizon 6 engine sounds in Forza Horizon 2, through a granular engine synth of
its own. FH6's sound is granular: per car, fixed-RPM loops plus a sweep cut into one-engine-cycle grains, picked and
blended by RPM, throttle and how fast the revs move. FH2's is per-car banks of fixed loops. SynthWrapper puts its own
FMOD DSP at the input end of each of a car's engine sound groups, replacing the stock loops while keeping the event's
distance filter, reverb sends, fader and panning, and feeds it the group's RPM, throttle, gear, clutch, torque and boost
every update.

What it plays, from the FH6 data:

- the engine, exhaust and intake grain sets (FH6's settings and curves: loop/granular balance by RPM rate, granular
  hold/walk, acc/dec blend, MasterVolume and volume curves, RPMScalar);
- clean shifts (throttle held through the clutch-in, fast RPM easing after a gear change) and FH6's gear crack;
- the rev limiter: FH6's limiter bounces on top of the engine;
- the supercharger whine (its own grain set, by RPM and boost; positive-displacement and centrifugal ones), backfire
  pops on a lift, the throttle body on a stab;
- 0.8.0: the turbo whistle (FH6's turbo sets, driven by the game's turbo speed or a spool model) and the blow-off
  valve (FH6's small, medium and large sounds, by how much boost had built up);
- 0.8.0: gearbox whine (the sets FH6 drives by the gearbox's output shaft, by level), the gear lever (an inside and an
  outside sound), electric cars' cabin sets (in the cockpit view) and their reverse tone;
- FH6's own control data for every set: ControlParameter, the volume curves by revs, throttle, boost and gearbox
  speed, and the lift in volume after a gear change;
- upgrade levels: each group's part level (FH2 Level 0-3 = FH6 Stock, Street, Sport, Race) picks its set;
- a tunnel boom: the car's own reverb (FH6's `12_PGTunnel` preset, loud) driven by the game's own tunnel send.

FH6's audio isn't in this repository: it's made from your own FH6 install (see below).

## Settings

`fh2-mods\SynthWrapper\SynthWrapper.ini`, with a note on every key. A car's audio is loaded the first time the car
is heard (a fraction of a second, in which it plays its FH2 sound) and freed a minute after it was last heard. From 0.8.0 the sound settings are also rows on the
game's Mods page: a switch for the whole mod (needs a restart), 21 sliders (overall volume; engine, exhaust, intake,
turbo, blow-off valve, supercharger, gearbox whine, gear lever, gear crack, limiter, backfires and their follow-ups,
throttle body, tunnel echo, cabin, reverse tone, the original FH2 sound underneath; engine pitch, turbo pitch, rev
smoothing) and two choices (which gearbox whine plays, when backfires play). A slider is heard as it moves and is
saved to the ini a second later.

## Layout

| Path | What |
|---|---|
| `src/synth_wrapper.cpp` | the mod: hooks, FMOD DSPs, group tracking, the car list, captures |
| `src/synth_core.h` | the synth (no FMOD or game code): manifest loader, Shaper, Control, Voice, one-shots, TunnelVerb |
| `test/synth_test.cpp` | offline renders of recorded drives through the same core (`p3`: a car's Engine and Intake groups; `parts`: every set and one-shot bank on its own) |
| `tools/fh6_grains_to_fh2.py` | decrypted FH6 grain sets -> float32 loops, sweeps and markers |
| `tools/make_manifest.py` | the `<car>.synth` manifest (sets, levels, curves, one-shots) |
| `proto/` | the Python prototype (B) and the offline checks and previews |
| `ini/SynthWrapper.ini` | the default settings, with notes |
| `include/fh2mod.h` | the platform's mod API header (API 9) |
| `docs/` | the changes by version, the synth plan (P1-P5) and the earlier PG Engine Synth plan |
| `scripts/` | `build.sh` (the build and the release zip's layout, as CI runs it) and the zip's README |

## Build

llvm-mingw (the CI toolchain), with `x86_64-w64-mingw32-clang++` on PATH or its folder in `LLVM_MINGW`:

```
./scripts/build.sh
powershell -File build.ps1 [-LlvmMingw <llvm-mingw folder>]
```

Both write `build\SynthWrapper.dll` and `build\synth_test.exe`; `build.sh` also lays out `dist\`, the release zip.
CI builds every push, and a `v<version>` tag attaches `SynthWrapper-v<version>.zip` to its release (the tag has to
match `info.version` in `src/synth_wrapper.cpp`).

## Install

`SynthWrapper.dll` in `fh2-mods`, `SynthWrapper.ini` in `fh2-mods\SynthWrapper`. A car gets its sound in either of two
ways:

- **A car pack** (platform 2.9.0's car packs): its `pack.ini` `[car]` has `engine_sound` (its engine's own sound name),
  `engine_sound_base` (the stock car whose bank its events use) and `engine_synth` (its `.synth` manifest, in the pack).
  The platform lists it in `fh2-mods\platform-engine-synths.txt`. From 0.8.1 SynthWrapper gives the car's engine its
  base car's sound name in another letter case: the game loads the base car's bank once for every car on it, and the
  synth still tells the cars apart. A car whose files aren't all there keeps its base car's sound.
- **The ini's `[Cars]`**: `<FH2 audio name> = <manifest in SynthWrapper\EngineSynth>`. Every car with that audio
  name gets it.

## Making a car's sound from FH6

1. Decrypt the car's grain sets (`media\audio\enginesynth\*.zip`) with ForzaCryptoTool; which sets a car uses per
   level is in `media\audio\modularcars\<car>-Engine.xml` and `media\audio\cars\ModularCarConfig.xml`.
   0.8.0: the turbo, gearbox, supercharger and blow-off rows are in `ModularCarConfig.xml`'s tables
   `EngineSynthTurbo`, `EngineSynthTransmission`, `EngineSynthSuperCSC` / `EngineSynthSuperDSC` and
   `TurboBOV_<Size>` / `CentrifugalBOV_<Size>`, by the profile the car's XML names (the blow-off's by its
   `TurboBOV` / `CentrifugalBOV` property). The gear lever's banks are in the tables `GearsInternal` and
   `GearsExternal`, by the properties of those names in the car's `-Model.xml`.
2. Decode the one-shot banks (`GearCrack_*`, `Limiter_*`, `Backfire_*`, `ThrottleBody_*`, and for 0.8.0 `BOV_*`,
   `Gears_*` and `AVAS_ReverseTone` in `fmodbanks`) with vgmstream (`-S 0`).
3. `tools\fh6_grains_to_fh2.py` per set (sets recorded together, like Eng + Exh, are merged), then
   `tools\make_manifest.py` with the sets, their levels (`:levels=lo-hi`, `:when=<Channel>/lo-hi`) and the one-shots.
   Channels: `Engine`, `Exhaust`, `Intake`, `Super` (a positive-displacement supercharger), `CSC` (a centrifugal
   one), `Turbo`, `Transmission`, `InternalL`, `InternalR`. One-shot options: `--crack=`, `--limiter=`, `--backfire=`,
   `--throttlebody=`, `--bov=<lo>-<hi>:<small|medium|large>:<glob>`, `--cbov=`, `--gears-in=`, `--gears-out=`,
   `--avas=`. (`--for=0.7` writes the manifest the unreleased 0.7.4 read, without what 0.8.0 added.)

## Status

0.8.2, for the car packs; needs platform 2.9.0. GPL-3.0 (`LICENSE`). What has and hasn't been heard in game is in
`docs/CHANGES.md`. It checks 25 code signatures of the game exe at start and stays off on
another build. The scripts in `proto/` point at local data folders (converted sets, recorded drives) outside the
repository.
