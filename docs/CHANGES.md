# Changes

| Version | What |
|---|---|
| 0.1.0-0.1.13 | FH2's own dormant "PG Engine Synth" DSP fed FH6's grains (converter, CRLF .eng, whole-cycle loops, 16-bit scale); Engine+Exhaust merged; RPM/throttle easing; loops-only A/B; aligned loops and a compensated crossfade |
| 0.2.0 | P2: our own synth (the C++ port of prototype B) as our own FMOD DSP; matches B offline at 152 dB |
| 0.2.1 | probe: recording on the first full-throttle pull; the engine group's fields logged (gear, clutch, torques, boost) |
| 0.3.0-0.3.2 | P3: clean shifts, FH6's gear crack, the rev limiter (bounces on top of the engine); recordings saved as they go |
| 0.4.0 | P4: supercharger grain set (RPM x3, boost), backfire pops, throttle body |
| 0.4.1-0.4.2 | probes for P5; the 0.1.9 chain logger removed (it polled a channel group the upgrade screen freed: a crash) |
| 0.5.0-0.5.2 | P5: car packs declare their engine sound (platform list, name swap at the event path builder); upgrade levels; a separately recorded exhaust plays in the Engine group; recording off by default |
| 0.6.0 | the tunnel boom: the car's own reverb, from the game's tunnel send |
| 0.7.0-0.7.3 | a car pack's car is never silent (a stock sound name in its SQL, renamed to its own); a sweep's top grains; electric cars (Data_Motor renamed; equal loop and grain rates as a switch) |
| 0.7.4 | the throttle body only on a stab at or above ThrottleBodyMinRpm (3,000), as loud as the revs against the redline (it clicked on every blip) |
| 0.8.0 | the rest of FH6's engine sound: turbo sets (the game's turbo speed, else a spool model), blow-off valves (turbo and centrifugal; small, medium, large by boost), gearbox whine (TransmissionRPM sets, by level), centrifugal superchargers as their own channel, cabin sets (inside view), the gear lever (inside and outside), the reverse tone; FH6's ControlParameter, NormTransmissionRPM curves and GearShiftCompleteVolumeCurve; 21 sliders and 3 other rows on the Mods page, saved to the ini; a merged set's MasterVolume no longer counted twice; engine and turbo pitch. See below |
| 0.8.1 | cars that share a stock engine sound: a pack car's engine now gets its base car's sound name in another letter case instead of a name of its own linked to the base's bank (two names for one bank were two files with the same FMOD events: the second of two such cars driven in a session had no engine sound); one bank, shared by every car on it; a group whose event hasn't loaded after 10 s says so in the log; the car's settings file (media/Audio/Cars/<sound>.xml: the base bank's camshaft rpm scalar and boost clamp) is still looked up under the pack's own name, so it finds none, as before. Written 2026-11-11; built 2026-11-12. In game (2026-11-14 log): the GTD test pack and the same car on the Giulietta base, both on FOR_GT_05, each got its synth in one session, and all ten pack cars driven had sound |
| 0.8.2 | a car's audio loads when the car is first heard and is freed a minute after nothing plays it (0.8.1 held every listed car's from the start: 975 MB for 11 test packs; at the start each car's files are now only checked); the supercharger kind: both positive-displacement cars seen in game read 1 at the Intake group's +0x40, which 0.8.0 took for centrifugal, so `CentrifugalSelector` is replaced by `PositiveDisplacementSelector=1` (another value, with a supercharger fitted: centrifugal); the mod's info names platform 2.9.0 (car packs); a probe logs, with each Intake group's levels, the record the game copies every group's upgrade levels from (game+0x100BCE0: +0x5C engine, exhaust, intake, +0x68 supercharger, +0x6C turbo, +0x80 selector; +0x70 to +0x7C unused by the sound, one of them perhaps the gearbox's), to find the gearbox's level: the whine still follows the engine's; a synth is given to a group only if the game hasn't rebuilt the group while it was made (a load is long enough for a car change), and after a load the group's own next update asks again; a synth that couldn't be added, or went quiet, gives up its buffers and its hold on the car's audio; the manifest loader refuses numbers that aren't (nan, inf), a ControlValueFactor of 0 or less and keeps the grain walk inside the sweep (a pack's manifest is someone else's file); `make_manifest.py` writes the 0.8 format unless `--for=0.7`, and leaves out a loop at a speed another loop of its emitter has (FH6's Turbo_Turbine_SportsCar set has two at its top speed: the loader refused the whole car, so an S15 built with its turbo set played its FH2 sound); a gearbox whine is silent with the car standing still (it played at idle: the 0.8.0 safety net held NormTransmissionRPM curves at their top until the game's gearbox speed had moved, again after every rebuild of the car's sound; it now holds only the sets driven by revs, the Ami's); the settings folder is made if it isn't there; update notices from the GitHub releases (`Trinculo54/SynthWrapper`); GPL-3.0, `scripts/build.sh`, the release zip's README and the CI workflow. First release |

## 0.8.0 in detail

**A pack made for 0.8.0 needs 0.8.0.** 0.7.4 refuses a manifest with a line it doesn't know, so `make_manifest.py`
writes what is new (the `control` and `shiftcurve` lines, emitters with one loop, the new channels and one-shots, the
corrected MasterVolume) only with `--for=0.8.0`. Without it the file is what the 0.7.4 tool wrote (checked: the same,
line for line), so packs can still be built for an install that has 0.7.4.

What changes for a car that already has a sound (before its pack is rebuilt with `--for=0.8.0`, only the first three
apply):

- **NormTransmissionRPM curves are applied.** 0.7.4 ignored them. Of the six packs only the Citroen Ami has them: it
  now fades out as it comes to a stop, as in FH6. Until the game's TransmissionRPM has been seen to move, the curves
  stay at their top (the 0.7.4 sound), so a game that never drives the value can't silence a car.
- **The volumes are separate.** The one-shots (gear crack, limiter, backfires, throttle body) follow `Gain` and their
  own volume, no longer `EngineGain`; the supercharger follows `Gain` and `SuperchargerGain`, no longer `IntakeGain`.
  With every volume at 1.0 nothing moves.
- **The Exhaust group** passes `StockMix` like the other two (it kept its stock loops silent whatever the value).
- **A merged set's MasterVolume** was baked into its audio by the converter and applied again by the synth.
  `make_manifest.py --for=0.8.0` writes 1 for a `:baked` set. The GTD's merged set is 0.5 dB quieter once rebuilt; the
  one-shots keep their level (their reference was taken with the old measure, on purpose).
- **GearShiftCompleteVolumeCurve**: 84 of FH6's sets change volume after a gear change: 65 are 4 dB louder for a
  second, easing back over the next, 8 are 2 dB louder, 11 have a shape of their own. A rebuilt car whose sets have
  one plays it (`ShiftVolume=0` turns it off).
- **An emitter with one loop is kept** (a turbo's off-throttle emitter); 0.7.4's tool dropped emitters with fewer
  than two.
- The Intake group's Shaper sees gear changes too (blow-off valves need them); the tunnel reverb follows its slider
  live; per-synth log lines carry on once a minute after the first 200; a capture's CSV has four more columns
  (`trans_rpm,gear_ratio,turbo,view`); the mod writes `SynthWrapper.ini` when a Mods page row changes;
  `make_manifest.py` stops on an option or channel it doesn't know.

Checked offline (`synth_test`): the GTD, RX-7, WTA Silvia and Silvia Spec-R render bit for bit as 0.7.4 from a
recorded drive, and so does the Ami with the gearbox at speed. A test car made of FH6's turbo, gearbox, centrifugal
supercharger and cabin sets loads and renders every part (`synth_test parts`).

Not checked in game yet, none of it. In particular:

- the game's values the new parts read: TurboRPM (Intake group +0x80, 0..1, taken as that share of the set's top
  speed; few stock FH2 banks use it, so most cars get the spool model), TransmissionRPM (+0x8C), the gear ratio's sign
  for reverse (+0x88), the view (+0x70; 1 taken as the cockpit), the supercharger selector (+0x40) and the Backfire
  flag (Exhaust group +0x91: off by default). Seen since (2026-11-10 to 11-20 logs): the turbo speed (0 to 0.97 on
  the S15), the gearbox speed and the gear ratio's sign, the turbo and supercharger levels (the part's level in the
  database: 1 on the S15's own turbo, 2 on the GTD's supercharger), the selector (1 on both positive-displacement
  cars; a centrifugal one not seen yet). No turbo, blow-off, centrifugal supercharger, cabin set or reverse tone
  has played in game yet, and 0.8.2's loading of a car's audio when first heard hasn't run in game;
- the calls that aren't in FH6's data: the blow-off sizes' boost thresholds (0.55 and 0.8), the gearbox whine's
  level (the engine's upgrade level) and what its volume curve is normalised by (the redline), the gear lever's and
  reverse tone's default volumes (0.4 and 0.5);
- the Mods page rows themselves;
- FH6's final mix: any level its sound engine applies to a part outside the set's own XML isn't known, which is what
  the per-part sliders are for.
