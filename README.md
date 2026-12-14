# SynthWrapper

An FH2 Mod Platform mod that plays Forza Horizon 6 engine sounds in Forza Horizon 2, through a granular engine synth of
its own. FH6's sound is granular: per car, fixed-RPM loops plus a sweep cut into one-engine-cycle grains, picked and
blended by RPM, throttle and how fast the revs move. FH2's is per-car banks of fixed loops. SynthWrapper puts its own
FMOD DSP at the input end of each of a car's engine sound groups, replacing the stock loops while keeping the event's
distance filter, reverb sends, fader and panning, and feeds it the group's RPM, throttle, gear, clutch, torque and boost
every update.

What it plays, from the FH6 data:

- the engine, exhaust and intake grain sets (FH6's settings and curves: loop/granular balance by RPM rate, granular
  hold/walk, acc/dec blend, MasterVolume and volume curves, RPMScalar). From 0.9.0 the recorded cycles are chosen, joined
  and mixed with the loops as FH3's synth does it, so cycles that follow each other in the recording play exactly as
  recorded (`GrainRules`, "Cycles in recorded order" on the Mods page; off gives the rules before 0.9.0). FH3's way of
  swapping the on-throttle and off-throttle sound was tried and not kept (quicker than ours but silent between 10 and
  20 percent throttle; `ThrottleChangeover=1` in the ini still gives it);
- clean shifts (fast RPM easing after a gear change) and FH6's gear crack. The throttle is held through a clutch-in,
  except on an upshift, where from 0.9.0 the game's lift for the shift reaches the sound, so the engine dips for it as
  in FH6 (`ShiftLift`, "Engine eases off for upshifts" on the Mods page; off keeps the throttle). From
  0.9.0 the crack's envelope turns the engine down under the crack, as FH3's synth uses it, where before it shaped
  the crack (`GearRules`, "Engine dips on gear change" on the Mods page; off gives the earlier way);
- the rev limiter: from 0.9.0 the engine's own sound through the game's fuel cuts (each cut shuts the synth's
  throttle, the revs follow the bounce), with FH6's compressor on the exhaust keyed by its limiter recordings and by
  backfires; the recordings played over a steady engine, as before, are a choice (`LimiterMode`);
- the supercharger whine (its own grain set, by RPM and boost; positive-displacement and centrifugal ones), backfire
  pops on a lift, the throttle body on a stab;
- 0.8.0: the turbo whistle (FH6's turbo sets, driven by the game's turbo speed or a spool model) and the blow-off
  valve (FH6's small, medium and large sounds, by how much boost had built up);
- 0.8.0: gearbox whine (the sets FH6 drives by the gearbox's output shaft, by level), the gear lever (an inside and an
  outside sound), electric cars' cabin sets (in the cockpit view) and their reverse tone;
- FH6's own control data for every set: ControlParameter, the volume curves by revs, throttle, boost and gearbox
  speed, and the lift in volume after a gear change;
- upgrade levels: each group's part level (FH2 Level 0-3 = FH6 Stock, Street, Sport, Race) picks its set;
- 0.9.0: FH6's own mix, read from the car event FH6 ships (`media\audio\fmodbanks\GS_ModularCar.bank`): the turbo
  by its upgrade and the throttle, a supercharger by its upgrade, the camera and boost, the blow-off valve and the
  gearbox's whine by upgrade and camera, the exhaust louder at idle and on engine braking, backfires by the exhaust's
  upgrade, the whole car a little louder low down, the gear lever in the cockpit only (`docs/CHANGES.md` has the
  numbers); two sounds FH6 makes of the car's backfire sounds: the bang on an upshift at high revs with the
  throttle down, and the pops on the overrun, soft on a stock car, a crackle with a race exhaust and turbo; and
  FH6's cam lope: with a race camshaft the exhaust dips for a moment about twice a second at idle (off the throttle,
  under 1,500 rpm; a car whose exhaust is part of its engine sound has none); and a car idles at its own revs, a
  sound slowed to them where the car idles lower than the sound's rev range starts, as FH6 plays it (`IdleRevs`);
- 0.9.0: a steadier level on a light throttle: where the on-throttle and off-throttle recordings play together
  (5 to 35 percent pedal) their sum is kept at the level of the two apart, engine cycle by engine cycle, so it
  doesn't sag or swell as the two drift in and out of step (`ChangeoverLevel`; SynthWrapper's own, not FH6's;
  the rev limiter's bounce is left as it comes);
- 0.9.0: quick revs with the clutch in: the game's revs are eased to hide the driveline's shuffle, and with the
  clutch in or in neutral there is none, so there the note follows the rev counter straight away: a blip at a
  standstill, a rev-matched downshift, a launch (`FreeRevs`);
- 0.9.0: the revs catch up in gear: the easing stays for the shuffle, which is small, but once the note is more
  than a semitone from the rev counter (wheelspin, a hard lift, the revs dropping after a gear change) it is
  eased quicker the further off it is, so it isn't left behind (`RevCatchUp`; SynthWrapper's own, not FH6's);
- 0.9.0: an even level between recordings: where two recordings of the engine play together (between the revs
  two loops were made at, and while the sound changes from steady to accelerating) their sum is kept at the level
  of the recordings, engine cycle by engine cycle, instead of 1 to 3 dB over it (`CrossfadeLevel`; SynthWrapper's
  own, not FH6's);
- 0.9.0, a switch to try, off by default: a steady choice of recording. In gear the choice between the steady
  recordings and the accelerating ones then goes by the trend of the revs, not by each moment's change, so the
  driveline's shuffle doesn't flick the sound between the two in a steady pull; the accelerating sound comes in
  a little later for it (`RateTrend`; SynthWrapper's own, not FH6's);
- 0.9.0: the gearbox's own upgrade level. The gearbox whine's set, its level in FH6's mix and the upshift bang go
  by the gearbox fitted, read from the car where the game fills the sound's level record (the record has no gearbox
  in it); till now they went by the Engine group's level, which is the camshaft's (`TransmissionLevel=-1`; -2 gives
  the earlier way);
- 0.9.0: FH6's mix for cars that aren't yours. FH6 has a second set of events for another driver's car, with its
  own level for each part, and the game tells each sound whether its car is the player's (the event parameter
  `Focus`). A Drivatar's car, or another player's, with an FH6 sound plays at those levels: the turbo 15 dB up and
  its blow-off up with it, backfires 7 dB up, the gearbox whine at one level whatever the gearbox and the camera,
  the gear crack on an upshift far down with no bang, no lift at idle or on engine braking, no cam lope, no
  compressor on the exhaust, and the gear lever's outside sound (`OtherCarsMix`; off: mixed like your own car from
  the chase camera, as before). How FH6 places such a car by distance, speed and direction is left to FH2's own
  event;
- 0.9.0: FH6's low cut. FH6's master mixer takes the bottom off everything the game plays (a 48 dB an octave
  high-pass); in a recording of FH6 that is 29 dB down at 26 Hz (the firing rate of a four-cylinder idling at
  800 rpm), 3 dB at 53 Hz and nothing from 80 Hz up. FH2's mixer has a gentler filter of its own on a car's engine
  (6 dB an octave from 80 Hz, as its master bank has it), so through FH2 the rumble under an idling engine was some
  20 dB over FH6's and the bass from 50 to 110 Hz 2 to 3 dB under it. Each FH6 sound now goes through FH6's cut with
  FH2's filter taken back out of it, so that what leaves FH2's mixer has FH6's low end (`LowCut=1`; `LowCut=2` is
  FH6's cut alone, `LowCut=0` neither). On by default. Measured in game, FH2's mixer already gives about FH6's low
  end (within 2 dB from 25 Hz up), so `LowCut=1` takes the bottom off twice and makes the bass 1 to 2 dB fuller,
  but heard in game both ways it sounded better on.
- 0.9.0: FH6's equalisers. FH6's master mixer has two small tone steps (120 Hz 1.5 dB down, the top up to 2 dB from
  8 kHz) and FH6's car event an equaliser on the player's exhaust (1 kHz half a dB up, the top up to 1.5 dB from
  4.5 kHz). Set against a recording of FH6 they take 1 dB off the gap from 500 Hz to 4 kHz and 2.3 dB above 5 kHz,
  by which FH6 sounds were duller (`Fh6Eq=1`; `Fh6Eq=0` neither). The rest of that gap, a step from about 350 Hz
  up, is made up by a shelf of +3.5 dB measured against recordings of FH6 and FH2 (`Fh6Tone=1`, "FH6's brightness" on
  the Mods page; 0 leaves the tone as the synth makes it);
- a tunnel boom: the car's own reverb (FH6's `12_PGTunnel` preset, loud) driven by the game's own tunnel send;
- 0.9.0, off by default: cinematic mode. Every car boomy and loud, the way a film would mix it: the lows lifted,
  the quiet parts brought up, the loud ones driven into a soft ceiling, a bigger tunnel echo with a little of it
  everywhere, louder bangs and pops (`Cinematic`, `CinematicAmount`; SynthWrapper's own, not FH6's).

FH6's audio isn't in this repository: it's made from your own FH6 install (see below).

## Settings

`fh2-mods\SynthWrapper\SynthWrapper.ini`, with a note on every key. A car's audio is loaded the first time the car
is heard (a fraction of a second, in which it plays its FH2 sound) and freed a minute after it was last heard. From 0.8.0 the sound settings are also rows on the
game's Mods page: a switch for the whole mod (needs a restart), switches for FH6's own mix, its upshift bang, its overrun pops, its cam lope, the recorded cycles' order, the engine's dip on a gear change, its easing off for upshifts, its full rise from idle, the idle at the car's own revs, the steady part-throttle level, the quick revs with the clutch in, the revs catching up in gear, the even level between recordings, the steady choice of recording (off by default), FH6's mix for other drivers' cars, FH6's low cut, its brightness and cinematic mode (off by default) (0.9.0, heard at once), 22 sliders (overall volume; engine, exhaust, intake,
turbo, blow-off valve, supercharger, gearbox whine, gear lever, gear crack, limiter, backfires and their follow-ups,
throttle body, tunnel echo, cabin, reverse tone, the original FH2 sound underneath; engine pitch, turbo pitch, rev
smoothing; cinematic mode's strength) and three choices (which gearbox whine plays: by the gearbox fitted, one you pick, or by the engine's upgrade as before 0.9; when backfires play; how the rev limiter sounds). With FH6's
mix on, a part's slider at 100 is FH6's level for it. A slider is heard as it moves and is
saved to the ini a second later.

## Layout

| Path | What |
|---|---|
| `src/synth_wrapper.cpp` | the mod: hooks, FMOD DSPs, group tracking, the car list, captures |
| `src/synth_core.h` | the synth (no FMOD or game code): manifest loader, Shaper, Control, Voice, one-shots, TunnelVerb, Cinema |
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

0.9.0 (not released; 0.8.2 is the release), for the car packs; needs platform 2.9.0. GPL-3.0 (`LICENSE`). What has and hasn't been heard in game is in
`docs/CHANGES.md`. It checks 25 code signatures of the game exe at start and stays off on
another build (five more are for the upgrade levels' probe and the gearbox's level, which are left out where they
don't match). The scripts in `proto/` point at local data folders (converted sets, recorded drives) outside the
repository.
