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
- the supercharger whine (its own grain set, by RPM and boost), backfire pops on a lift, the throttle body on a stab;
- upgrade levels: each group's part level (FH2 Level 0-3 = FH6 Stock, Street, Sport, Race) picks its set;
- a tunnel boom: the car's own reverb (FH6's `12_PGTunnel` preset, loud) driven by the game's own tunnel send.

FH6's audio isn't in this repository: it's made from your own FH6 install (see below).

## Layout

| Path | What |
|---|---|
| `src/synth_wrapper.cpp` | the mod: hooks, FMOD DSPs, group tracking, the car list, captures |
| `src/synth_core.h` | the synth (no FMOD or game code): manifest loader, Shaper, Control, Voice, one-shots, TunnelVerb |
| `test/synth_test.cpp` | offline renders of recorded drives through the same core |
| `tools/fh6_grains_to_fh2.py` | decrypted FH6 grain sets -> float32 loops, sweeps and markers |
| `tools/make_manifest.py` | the `<car>.synth` manifest (sets, levels, curves, one-shots) |
| `proto/` | the Python prototype (B) and the offline checks and previews |
| `ini/SynthWrapper.ini` | the default settings, with notes |
| `include/fh2mod.h` | the platform's mod API header (API 9) |
| `docs/` | the synth plan (P1-P5) and the earlier PG Engine Synth plan |

## Build

llvm-mingw (the CI toolchain):

```
powershell -File build.ps1 [-LlvmMingw <llvm-mingw folder>]
```

writes `build\SynthWrapper.dll` and `build\synth_test.exe`.

## Install

`SynthWrapper.dll` in `fh2-mods`, `SynthWrapper.ini` in `fh2-mods\SynthWrapper`. A car gets its sound in either of two
ways:

- **A car pack** (platform 2.9.0's car packs): its `pack.ini` `[car]` has `engine_sound` (its engine's own sound name),
  `engine_sound_base` (the stock car whose bank its events use) and `engine_synth` (its `.synth` manifest, in the pack).
  The platform serves the base car's bank under the car's name and lists it in `fh2-mods\platform-engine-synths.txt`;
  SynthWrapper gives the game the base car's name for the events, so a real base car keeps its own sound.
- **The ini's `[Cars]`**: `<FH2 audio name> = <manifest in SynthWrapper\EngineSynth>`. Every car with that audio
  name gets it.

## Making a car's sound from FH6

1. Decrypt the car's grain sets (`media\audio\enginesynth\*.zip`) with ForzaCryptoTool; which sets a car uses per
   level is in `media\audio\modularcars\<car>-Engine.xml` and `media\audio\cars\ModularCarConfig.xml`.
2. Decode the one-shot banks (`GearCrack_*`, `Limiter_*`, `Backfire_*`, `ThrottleBody_*` in `fmodbanks`) with
   vgmstream (`-S 0`).
3. `tools\fh6_grains_to_fh2.py` per set (sets recorded together, like Eng + Exh, are merged), then
   `tools\make_manifest.py` with the sets, their levels (`:levels=lo-hi`, `:when=<Channel>/lo-hi`) and the one-shots.

## Status

0.6.0, private, for the Mustang GTD car pack. It checks 24 code signatures of the game exe at start and stays off on
another build. The scripts in `proto/` point at local data folders (converted sets, recorded drives) outside the
repository.
