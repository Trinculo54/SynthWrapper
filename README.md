# SynthWrapper

Forza Horizon 6 engine sounds in Forza Horizon 2 on PC (Azimuth). A mod for the
[FH2 Mod Platform](https://github.com/Trinculo54/fh2-mod-platform).

Car packs made from FH6 cars can bring FH6's engine sound with them. SynthWrapper is what plays it: the engine,
exhaust and intake by revs and throttle, the supercharger, the turbo and its blow-off valve, gearbox whine, the gear
lever, the rev limiter, backfires and the tunnel echo, mixed the way FH6 mixes them. Cars without such a sound keep
their FH2 sound, and the game's files are never touched.

**No game audio is in this repository or in the mod's zip.** A car's sound is made from your own FH6 install (see
[Making a car's sound from FH6](#making-a-cars-sound-from-fh6)).

Status: 0.9.0, the first release. Download the zip from
[Releases](https://github.com/Trinculo54/SynthWrapper/releases), or build it from source (see [Build](#build)).
GPL-3.0.

## How it works

FH2's engine sound is a bank of loops recorded at fixed revs, crossfaded as the revs move. FH6's is granular: for each
car, loops at fixed revs plus recorded sweeps cut into grains of one engine cycle each, picked and blended by revs,
throttle and how fast the revs are moving. FH2 can't play that, so SynthWrapper has a granular synth of its own.

It puts its own FMOD DSP at the input end of each of a car's engine sound groups. That replaces FH2's loops and keeps
everything the game does after them: the distance filter, the reverb sends, the fader and the panning. Every update the
game hands the DSP the group's revs, throttle, gear, clutch, torque and boost, and the synth plays FH6's recordings
from them with FH6's own settings and curves.

## What you hear

- **Engine, exhaust and intake** from FH6's grain sets, with FH6's balance between loops and grains, its blend of the
  on-throttle and off-throttle recordings and its volume curves. Recorded engine cycles that follow each other play
  exactly as recorded.
- **Gear changes:** the revs ease quickly after a change, the engine eases off for an upshift as it does in FH6, and
  FH6's gear crack plays with the engine turned down under it.
- **The rev limiter:** the engine's own sound through the game's fuel cuts, with FH6's compressor on the exhaust.
- **Forced induction:** supercharger whine (positive-displacement and centrifugal), turbo whistle and the blow-off
  valve in FH6's small, medium and large sizes.
- **Backfires and pops** on a lift, the bang on an upshift at high revs, the throttle body on a stab, and the lumpy
  idle of a race camshaft.
- **Gearbox whine** by the gearbox fitted, **the gear lever** (cockpit only, as in FH6), and electric cars' cabin
  sounds and reverse tone.
- **Upgrades:** each part's upgrade level picks its FH6 set (FH2's levels 0 to 3 are FH6's Stock, Street, Sport and
  Race).
- **FH6's own mix,** read from the car event FH6 ships: each part at the level FH6 plays it, by upgrade, throttle,
  boost and camera, with a separate mix for cars that aren't yours.
- **FH6's tone through FH2's mixer:** FH6's low cut, its equalisers, its brightness and its full rise from idle to
  full throttle, each measured against recordings of FH6 and of FH2 with the mod.
- **A tunnel boom:** the car's own reverb, driven by the game's tunnel send.
- **Cinematic mode** (off by default, and not FH6's sound): every car boomy and loud, the way a film would mix it.

Most of these have a switch, so each can be compared with how it was. `docs/CHANGES.md` has the measurements behind
each one and says what has and hasn't been heard in game.

## What you need

- Forza Horizon 2 running on Azimuth: the build of 24 November 2015. SynthWrapper checks the game's code at every
  place it hooks or calls, and stays off on another build with a line in `fh2-mods\platform.log`.
- [FH2 Mod Platform](https://github.com/Trinculo54/fh2-mod-platform) 2.9.0 or later (the version with car packs).
- A car pack with an engine sound of its own (an `engine-synth` folder). SynthWrapper brings no car and no audio.

## Install

Copy `SynthWrapper.dll` into `fh2-mods` and `SynthWrapper.ini` into `fh2-mods\SynthWrapper`, in your Azimuth folder
(the one with `azimuth.exe`):

```
fh2-mods\SynthWrapper.dll
fh2-mods\SynthWrapper\SynthWrapper.ini
```

When updating, copy the DLL only and keep your ini, or your settings go back to the defaults. To uninstall, delete
the DLL and the `fh2-mods\SynthWrapper` folder.

The zip's `tools` folder isn't for the game: it holds the two scripts that make a car's sound (see
[Making a car's sound from FH6](#making-a-cars-sound-from-fh6)).

A car's sound is loaded the first time the car is heard (a fraction of a second, in which it plays its FH2 sound) and
freed a minute after it was last heard.

### With the FH2 Car Converter

The [FH2 Car Converter](https://github.com/Trinculo54/FH2-Car-Converter) gives FH6 cars their own engine sound with
SynthWrapper. Unpack the zip into a folder of its own and set the converter's **SynthWrapper.dll** setting to the
`fh2-mods\SynthWrapper.dll` in it. The converter copies the DLL into your Azimuth folder itself, and runs the scripts
in the `tools` folder one level above the DLL's. The scripts need Python 3 with numpy, as the converter does.

## Settings

In the game: MODS, then SynthWrapper. Everything there is heard at once, and a slider is saved a second after it
stops moving.

- **Switches:** the whole mod (needs a restart), FH6's own mix, its upshift bang, its overrun pops, its cam lope, the
  recorded cycles' order, the engine's dip on a gear change, its easing off for upshifts, its full rise from idle,
  the idle at the car's own revs, the steady part-throttle level, quick revs with the clutch in, revs catching up in
  gear, the even level between recordings, the steady choice of recording (off by default), FH6's mix for other
  drivers' cars, FH6's low cut, its equalisers, its brightness and cinematic mode (off by default).
- **Sliders:** overall volume, a volume for each part of the sound (engine, exhaust, intake, turbo, blow-off valve,
  supercharger, gearbox whine, gear lever, gear crack, limiter, backfires, throttle body, tunnel echo, cabin, reverse
  tone, and the original FH2 sound underneath), engine pitch, turbo pitch, rev smoothing and cinematic mode's
  strength. With FH6's mix on, a part's slider at 100 is FH6's level for it.
- **Choices:** which gearbox whine plays, when backfires play, and how the rev limiter sounds.

Every setting, and a few more, is in `fh2-mods\SynthWrapper\SynthWrapper.ini` with a note on what it does.
[`ini/SynthWrapper.ini`](ini/SynthWrapper.ini) is the default file.

## How a car gets its sound

In either of two ways:

- **A car pack** (the platform's car packs). Its `pack.ini` `[car]` has `engine_sound` (its engine's own sound name),
  `engine_sound_base` (the stock car whose bank its events use) and `engine_synth` (its `.synth` manifest, in the
  pack). The platform lists the car in `fh2-mods\platform-engine-synths.txt`. A car whose files aren't all there
  keeps its base car's sound.
- **The ini's `[Cars]`:** `<FH2 audio name> = <manifest in SynthWrapper\EngineSynth>`. Every car with that audio name
  gets it.

## Making a car's sound from FH6

You need your own copy of FH6. Nothing made this way belongs in a repository or a shared pack.

1. Decrypt the car's grain sets (`media\audio\enginesynth\*.zip`) with ForzaCryptoTool. Which sets a car uses per
   level is in `media\audio\modularcars\<car>-Engine.xml` and `media\audio\cars\ModularCarConfig.xml`. The turbo,
   gearbox, supercharger and blow-off rows are in `ModularCarConfig.xml`'s tables `EngineSynthTurbo`,
   `EngineSynthTransmission`, `EngineSynthSuperCSC` / `EngineSynthSuperDSC` and `TurboBOV_<Size>` /
   `CentrifugalBOV_<Size>`, by the profile the car's XML names (the blow-off's by its `TurboBOV` / `CentrifugalBOV`
   property). The gear lever's banks are in the tables `GearsInternal` and `GearsExternal`, by the properties of
   those names in the car's `-Model.xml`.
2. Decode the one-shot banks (`GearCrack_*`, `Limiter_*`, `Backfire_*`, `ThrottleBody_*`, `BOV_*`, `Gears_*` and
   `AVAS_ReverseTone` in `fmodbanks`) with vgmstream (`-S 0`).
3. Run `tools\fh6_grains_to_fh2.py` for each set (sets recorded together, like Eng + Exh, are merged), then
   `tools\make_manifest.py` with the sets, their levels (`:levels=lo-hi`, `:when=<Channel>/lo-hi`) and the one-shots.
   Channels: `Engine`, `Exhaust`, `Intake`, `Super` (a positive-displacement supercharger), `CSC` (a centrifugal
   one), `Turbo`, `Transmission`, `InternalL`, `InternalR`. One-shot options: `--crack=`, `--limiter=`,
   `--backfire=`, `--throttlebody=`, `--bov=<lo>-<hi>:<small|medium|large>:<glob>`, `--cbov=`, `--gears-in=`,
   `--gears-out=`, `--avas=`.

## Build

With [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (20260922 is what CI uses), `x86_64-w64-mingw32-clang++`
on PATH or its folder in `LLVM_MINGW`:

```
./scripts/build.sh
powershell -File build.ps1 [-LlvmMingw <llvm-mingw folder>]
```

Both write `build\SynthWrapper.dll` and `build\synth_test.exe`. `build.sh` also lays out `dist\`, which is the
release zip's content. CI builds every push and keeps `dist\` as an artifact; a `v<version>` tag attaches
`SynthWrapper-v<version>.zip` to its release (the tag has to match `info.version` in `src/synth_wrapper.cpp`).

`synth_test.exe mix` and `synth_test.exe cinema` check the mix, the filters and cinematic mode against FH6's numbers
without the game. Its other modes render a recorded drive through the same synth the mod uses; they need a car's
converted sound.

## Layout

| Path | What |
|---|---|
| `src/synth_wrapper.cpp` | the mod: hooks, FMOD DSPs, group tracking, the car list, settings, captures |
| `src/synth_core.h` | the synth, with no FMOD or game code: manifest loader, voices, one-shots, FH6's mix, the filters, the tunnel reverb, cinematic mode |
| `test/synth_test.cpp` | the offline checks and renders, through the same core |
| `tools/fh6_grains_to_fh2.py` | decrypted FH6 grain sets to float32 loops, sweeps and markers |
| `tools/make_manifest.py` | the `<car>.synth` manifest: sets, levels, curves, one-shots |
| `proto/` | the Python prototype of the synth and its comparisons. These scripts point at local data folders outside the repository. |
| `ini/SynthWrapper.ini` | the default settings, with notes |
| `include/fh2mod.h` | the platform's mod API header |
| `docs/` | `CHANGES.md` (every change, with its measurements) and the two plans the synth was built from |
| `scripts/` | `build.sh` (the build and the zip's layout, as CI runs it) and the zip's README |

## Good to know

- The matching against FH6 was done by ear and by measurement on a handful of cars, most of it on one (an Integra
  Type R). What is left is smaller than FH6's own recordings differ from each other.
- The measured parts that aren't FH6's own data (the brightness shelf, the level into FH2's mixer) each have a switch.
- How FH6 places another driver's car by distance, speed and direction is left to FH2's own sound event.
- If something goes wrong, `fh2-mods\platform.log` says what SynthWrapper did and why.

## Licence

GPL-3.0, see [LICENSE](LICENSE). FH6's audio is not part of this mod.

SynthWrapper is a fan project. It isn't affiliated with or endorsed by Microsoft, Playground Games or Turn 10
Studios. Forza Horizon is a trademark of Microsoft.
