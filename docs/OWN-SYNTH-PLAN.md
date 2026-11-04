# Our own FH6-style engine synth for FH2: plan

Written 2026-11-03. It replaces FH2's built-in "PG Engine Synth" (the 2014 ancestor of FH6's) with a synth of our own,
run as our own FMOD DSP inside SynthWrapper. FH2's synth does the job, but its design limits keep showing up:
- a linear loop crossfade;
- a jumpy loop↔granular blend;
- no granular hold;
- no volume curves, limiter or gear crack.

Baseline to beat: **SynthWrapper 0.1.13**, which plays loops only, with aligned loops and a compensated crossfade. The user
judged it the best take so far.

## What carries over unchanged

| Piece | Where it is now |
|---|---|
| Finding each car's engine groups, the traffic flag, audio name | path-builder hook 0x1410103D0 |
| Engine group inputs every update | group update hook 0x141016A50: +0x50 RPM, +0x54 throttle, +0x58 throttle delta, +0x5C/+0x60 pos/neg torque, +0x64 boost, +0x6C clutch |
| The event's channel group | rebuilt Studio getChannelGroup (replay command 0x142346990) |
| Our own FMOD DSP | FmodDspDesc (SDK 105) already used for the taps in 0.1.9/0.1.10 |
| Placement | at the input end of the group's chain, so the event's lowpass, reverb sends, fader and 3D panning stay |
| Muting the stock loops, merging channels recorded together | 0.1.7 |
| RPM/throttle easing per audio block | 0.1.5/0.1.11 |
| Serving files through the platform's layer | set_file |
| Measuring | captures, master/event taps, chain log; scratchpad `cmp\wob.py` metrics |
| FH6 data | decrypted grain sets, decoded loops/sweeps, markers, settings; converter |

What goes: FH2's PG Engine Synth DSP, its loader quirks (CRLF, whole-cycle assert, float at 16-bit scale) and the hooks
that patch it (0x140FFFF40 weights, ForceMode emitter patch).

## FH6's data, the whole vocabulary (surveyed from all 1,094 grain sets and 711 cars)

**Per grain set (`enginesynth\<set>.xml` + zip):**
- **Channel settings:**
  - `MasterVolume`;
  - `ControlParameter`: EngineRPM for 1,045 sets, plus ElectricMotorRPM, TransmissionRPM and TurboRPM;
  - `LoopRPMRate` / `GranularRPMRate` (median 797 / 1121);
  - `MaxXFadeRPMRange`;
  - `RPMBufferZone`, `RPMSmoothing`, `GranuleXFade`;
  - `ControlValueMin`, `ControlValueFactor`, `MinRPM`, `MaxRPM`;
  - `LimiterBlendDuration`;
  - `GranularHoldPercent`, `GranularHoldWalkHalfLength`, `GranularHoldExitThreshold`.
- **Curves:**
  - `VolumeCurve` by input: Throttle (1,062 sets), NormEngineRPM (377), NormTransmissionRPM (66), NormInductionPressure (14);
  - `GearShiftCompleteVolumeCurve`;
  - `GranularBalanceMinCurve` / `GranularBalanceMaxCurve`, over RPM.
- **`GearCrack`:** MinRPM, Volume, OnGearDownToo, and an attack/hold/decay/sustain/release envelope.
- **Files:** Acc and Dec `.txt` files. Each has a `Granular` sweep with cycle markers (`.dat`) and `Loop,<rpm>,<wav>,<cycles>`
  lines. The loops are cut on cycle starts, aligned with the sweep (checked).

**Per car (`modularcars\<car>-Engine.xml`):**
- Engine, Exhaust and Intake grain sets per upgrade level (Stock, Street, Sport, Race).
- Turbo, SuperCSC, SuperDSC and Transmission by profile; InternalL and InternalR (cabin).
- `RPMScalar`.
- Properties: Burbles, Backfire, AntiLag, Limiter, ThrottleBody, TurboBOV, CentrifugalBOV, GearCrack (Manual, DCT,
  Sequential…), IdleRPM.
- The one-shots and profile layers live in FH6's FMOD banks (format 0x92). Those aren't decoded yet.

## The synth design

One voice per channel (Engine, Intake, …), rendering mono at the mixer rate. Per block:

1. **Control:** RPM (× RPMScalar, × ControlValueFactor, clamped to MinRPM..MaxRPM), throttle and RPM rate are eased per
   block. Rate smoothing follows `RPMSmoothing`, and the time constants are tuned against FH6.
2. **Engine-cycle clock:** one phase accumulator advancing at RPM / 120 cycles per second, shared by every source in the
   channel, so loops and grains stay coherent. This is FH2's good idea, kept.
3. **Loop layer:**
   - Two neighbouring loops, pitched to the current RPM, read at (cycle index + phase) × cycle length with cubic
     interpolation.
   - The crossfade law is chosen for partly-alike recordings, and `MaxXFadeRPMRange` caps how wide a crossfade can be.
4. **Granular layer:**
   - Grains are whole engine cycles from the sweep (markers). The grain at the current RPM is pitched to it, and
     successive grains overlap by `GranuleXFade`.
   - `GranularHold*`: when RPM barely moves, hold or walk around the current grain instead of hopping. Halflength and
     exit threshold set the walk; HoldPercent is a hypothesis to calibrate.
5. **Loop↔granular balance:**
   - From the RPM rate between `LoopRPMRate` and `GranularRPMRate`, smoothed, then limited by
     `GranularBalanceMin/MaxCurve` over RPM. In the GTD, MaxCurve allows granular only above about 1,220–1,455 rpm.
   - This is where FH2 pumped, so the blend is eased and both layers stay phase-locked.
6. **Acc/dec:** both emitters run, blended by throttle (and torque sign) with a smooth crossfade, instead of FH2's
   per-emitter switching.
7. **Gains:** MasterVolume × the Throttle curve × the NormEngineRPM curve × the NormTransmissionRPM and
   NormInductionPressure curves (where present) × Gain.
8. **Limiter and gear crack:**
   - At the rev limiter, blend to the limiter behaviour over `LimiterBlendDuration`.
   - On an upshift (and on a downshift if OnGearDownToo) at or above MinRPM, apply the GearCrack envelope and
     `GearShiftCompleteVolumeCurve`.
   - Gear changes are detected from the inputs (clutch +0x6C, RPM drop), or from a gear field if RE finds one.

Where FH6's meaning isn't certain, the parameter's name gives the design, and the FH6 reference clip settles the
numbers. The reference is a screen recording of the FH6 GTD (a local file, not in the repository).

## Stages

**P1, offline prototype (no game runs).**
- Python, numpy. It reads the converted FH6 data and renders a channel from an RPM/throttle trace.
- Traces: the per-block RPM/throttle from our captures, plus synthetic ramps (steady cruise, pulls through gears, lifts,
  limiter).
- Done when, on comparable traces, it beats 0.1.13 on the measures that matched the ear, and sits at or near FH6:
  - pitch wobble around a 250 ms trend: FH6 2.5–7.6 cents;
  - loudness swing between loops;
  - steady-RPM harmonic cleanness.

  The user listens to renders before anything goes in game.
- It also renders FH2's own synth on the same trace, through the old converted data, for an A/B listen.

**P2, in-game DSP.**
- A C++ port of the proven P1 design inside SynthWrapper, as its own FMOD DSP (read callback), one per channel per car.
- It replaces the PG Engine Synth path, with the same placement, muting and inputs.
- The data loader reads a manifest written by the converter (plain text: sets, settings, curves, loops, markers) plus
  float32 audio.
- Grains and loops are loaded off the game's threads.
- CPU budget: at most 2 loop voices + 2 grain voices per channel, cubic interpolation. Measure the cost (block time)
  in the log.
- Done when it runs crash-free, the captures match the P1 renders sample for sample on the same input, and the user
  prefers it to 0.1.13.

**P3, gear and limiter behaviour.**
- Detect shifts and the limiter from the inputs. Add GearCrack, the GearShiftComplete curve and the limiter blend.
- Possibly RE the gear and limiter state from the car for exact timing.

**P4, one-shots and extra layers.**
- Either keep FH2's stock burbles, backfires, BOV and shifts (from the GT500 bank) playing alongside: this needs
  separating them from the loop event, which 0.1.7's muting currently silences.
- Or decode FH6's own (FMOD 2.x banks and FSB5 inside): Burbles ModernV8Muscle, Backfire V8, Limiter_Modern,
  ThrottleBody_Modern, TurboBOV Muscle, GearCrack Race for the GTD.
- Supercharger whine: FH6 profiles Turbo, SuperCSC and SuperDSC.

**P5, packaging.**
- Player's car only (or every non-traffic car of that model).
- Upgrade levels (Stock, Street, Sport, Race) from the car's parts.
- A car-pack `engine_synth` entry (platform change, needs the user's OK).
- Turn the captures off by default.

## Open questions / risks

- **FH6's exact semantics:** granular hold, balance curves, acc/dec blending and the limiter are designed from the
  names and calibrated by ear and measurement, not copied.
- **CPU:** FH2's PG synth costs are unknown too. Measure ours per block; one car at a time first.
- **Inputs:** gear, limiter, boost and transmission RPM. Boost is at +0x64. Gear and limiter state may need RE.
- **One-shots:** FH6's banks are FMOD 2.x and need their own decoding work.
- **Licensing:** the audio is FH6's, which is the same question as for the GTD model.
