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
| 0.8.2 | a car's audio loads when the car is first heard and is freed a minute after nothing plays it (0.8.1 held every listed car's from the start: 975 MB for 11 test packs; at the start each car's files are now only checked); the supercharger kind: both positive-displacement cars seen in game read 1 at the Intake group's +0x40, which 0.8.0 took for centrifugal, so `CentrifugalSelector` is replaced by `PositiveDisplacementSelector=1` (another value, with a supercharger fitted: centrifugal); the mod's info names platform 2.9.0 (car packs); a probe logs, with each Intake group's levels, the record the game copies every group's upgrade levels from (game+0x100BCE0: +0x5C engine, exhaust, intake, +0x68 supercharger, +0x6C turbo, +0x80 selector; +0x70 to +0x7C unused by the sound, one of them perhaps the gearbox's), to find the gearbox's level: the whine still follows the engine's; a synth is given to a group only if the game hasn't rebuilt the group while it was made (a load is long enough for a car change), and after a load the group's own next update asks again; a synth that couldn't be added, or went quiet, gives up its buffers and its hold on the car's audio; the manifest loader refuses numbers that aren't (nan, inf), a ControlValueFactor of 0 or less and keeps the grain walk inside the sweep (a pack's manifest is someone else's file); `make_manifest.py` writes the 0.8 format unless `--for=0.7`, and leaves out a loop at a speed another loop of its emitter has (FH6's Turbo_Turbine_SportsCar set has two at its top speed: the loader refused the whole car, so an S15 built with its turbo set played its FH2 sound); a gearbox whine is silent with the car standing still (it played at idle: the 0.8.0 safety net held NormTransmissionRPM curves at their top until the game's gearbox speed had moved, again after every rebuild of the car's sound; it now holds only the sets driven by revs, the Ami's); the settings folder is made if it isn't there; update notices from the GitHub releases (`Trinculo54/SynthWrapper`); GPL-3.0, `scripts/build.sh`, the release zip's README and the CI workflow. Not released |
| 0.9.0 | FH6's own mix, read from the car event FH6 ships: each part at the level FH6 plays it, by upgrade, camera, throttle, revs, boost and engine braking (`Fh6Mix`, and a row on the Mods page); the rev limiter as the engine's own sound through the game's fuel cuts, FH6's limiter recordings no longer heard and only keying FH6's compressor on the exhaust, with backfires (`LimiterMode`); the gear lever in the cockpit only, as FH6 has it (`GearLeverOutside`); the cockpit is camera view 2, not 1 (`CockpitView` replaces `InteriorView`); the log says the camera view when it changes; FH6's bang on an upshift and its pops on the overrun, both made of the car's backfire sounds (`ShiftBang`, `OverrunPops`, rows on the Mods page); the engine's recorded cycles put together as FH3's synth does it (`GrainRules`, on); gear changes as FH3's synth does them: the gear crack's envelope turns the engine down under the crack, and the lift in volume after a gear change comes after upshifts only (`GearRules`, on); FH6's cam lope, a lumpy idle with a race camshaft (`CamLope`, a row on the Mods page); cinematic mode, SynthWrapper's own and off by default: every car boomy and loud as a film would mix it (`Cinematic`, `CinematicAmount`, a row and a slider on the Mods page); FH6's mix for a car that isn't the player's, told by the game's Focus flag (`OtherCarsMix`, a row on the Mods page); FH6's low cut, the high-pass FH6's master mixer has on everything, fitted to a recording of FH6 and allowing for the gentler one FH2's mixer has on a car's engine (`LowCut`, a row on the Mods page); the release zip brings `tools\` (the two scripts that make a car's sound) one folder above the DLL's, where the FH2 Car Converter looks for them. The first release. See below |

## 0.9.0 in detail

**Where the numbers come from.** FH6's `media\audio\fmodbanks\GS_ModularCar.bank` is a plain FMOD Studio bank: the
event every modular car plays. It holds the mixer around the synth's instruments: a volume for each part's track, what
moves it (the part's upgrade level, the camera, the throttle, the revs, boost, engine braking) and the effects on it.
0.8 played every part as its set has it and left this mix to the sliders. The player's car's event, in dB:

| Part | Fixed | By its upgrade level (0 to 3) | By camera (other, bonnet or bumper, cockpit, chase) | Also |
|---|---|---|---|---|
| Engine and Intake sets | 0 | | | throttle: -2 closed to +1 open (the whole engine side: turbo, superchargers and blow-off valves too) |
| Exhaust set | 0 | | | +3 on full engine braking; +6 at idle, gone a tenth of the way up the rev range |
| Turbo set | 0 | 1: -18, 2: -15, 3: -12 | | throttle: -42 closed to 0 open |
| Positive-displacement supercharger | -1 | -3, -2, -1, 0 | -6, -6, -12, -12 | |
| Centrifugal supercharger | 0 | -3, -2, -1, 0 | -6, -6, -12, -6 | boost: 0 up to 0.7, -15 at 1 |
| Turbo blow-off valve | -12 | -9, -9, 0, +3 | 0, 0, -10, 0 | |
| Centrifugal blow-off valve | -12 | -9, -9, 0, +3 | -3, -3, -9, -3 | |
| Gearbox whine | 0 | -14, -14, -10, -3 | +2, +6, +8, +2 | |
| Backfires | | exhaust level: -1, 0, +1, +2 | +3 in the cockpit | they key the exhaust's compressor, 10 dB up |
| Gear lever | | | cockpit only | the outside sound -21 at idle to -29 at the redline |
| The whole car | | | | revs: +3 up to 1,500 rpm, 0 at 8,000 |

`Fh6Mix=1` (the default) applies all of it, every audio block. The sliders work on top: at 100 a part is at FH6's
level. **If you turned parts up or down by ear on 0.8, put them back first** (100; the gear lever 40, the reverse tone
50), or they count twice.

What that changes against 0.8.2, with every slider as it was: a turbo's whistle is 17 dB quieter on a street turbo
(11 on a race one) and fades as the throttle closes; a supercharger's whine is 5 to 15 dB quieter (by its level and the camera); blow-off valves are
21 dB quieter on a street turbo, 9 on a race one; gearbox whine is 12 dB quieter on a stock gearbox in the chase
camera and 1 dB quieter on a race one, and 6 dB louder from the cockpit than from behind; the exhaust is 6 dB louder at
idle and 3 dB louder on the overrun; the car is 3 dB louder at low revs.

**The rev limiter.** FH6 doesn't play the limiter's bounce recordings on the player's car at all (it does on other
cars): their track is silent and feeds the side chain of a compressor on the exhaust (-15.5 dB, 4:1, 0.1 ms attack,
10 ms release); backfires feed it too. Measured on the M5 (offline), that compressor takes half a dB off the exhaust
on average, in dips of up to 3 dB over a millisecond: a roughness, not the limiter's sound. Where the exhaust is
recorded into the Engine set, that set is pushed down, 0.4 as far.

So what FH6 hears on the limiter comes from its synth. FH6's own code can't be read, but FH3's can (its Xbox build
isn't protected) and its synth is the same kind, with the same settings in each set. There the limiter flag does one
thing: when a set has an emitter with `ThrottleLevel,Lim` (a recorded limiter loop; one FH3 engine has one), the
synth fades to it over `LimiterBlendDuration` and fades the others out. Without one the flag is ignored and the
synth only follows the revs and the throttle it is given. None of FH6's 1,110 sets has a `Lim` emitter. That is a
pointer, not proof of FH6.

Here, then, the limiter is the engine's own sound (`LimiterMode=0`, the default). FH2 cuts the fuel on the limiter
for about 47 ms every 138 ms, and the revs fall about 320 rpm (at 7,500) in each cut (a capture of the game, 0.3.1's
test drop). The Shaper used to hold the throttle through each cut and ease the revs over 150 ms, which left a steady
engine for the recordings to play over. Now each cut reaches the synth as the throttle shut (`LimiterGain`, the Rev
limiter slider, is how far: 0 holds it as before), and while the cuts keep coming the throttle eases over 12 ms, the
revs over 30 ms and the acc/dec blend over 15 ms, so the car's on-throttle and off-throttle sound alternate with the
cuts and the pitch dips with the revs. The recordings only key the compressor. The lift and stab tests still see the
foot down through a cut, so no backfire, overrun pop, blow-off or throttle body plays for one. The earlier ways are
kept: 1 = the recordings over a held engine (0.8's), 2 = a held engine and the compressor only, 3 = the recordings
and the compressor (what 0.9.0's first two test builds did as 0).

**How the recorded cycles are put together (`GrainRules`, on by default; a row on the Mods page, "Cycles in recorded
order").** A sweep is a recording of the engine running through its revs, cut into engine cycles (grains), and the
granular part plays one grain per cycle. SynthWrapper's rules for which grain, and for the blends around it, were
designed from the settings' names. FH3's synth has now been read for them (its granular voice 0x141976EB0, the
loop/granular share 0x1419A3200, the table from revs to grain 0x141973370, the loops' gains 0x14196E840). As with the
limiter that is a pointer, not proof of FH6, so the rules are a switch. Both were rendered offline for five cars and
the new ones judged the better by ear (2026-12-05), so `GrainRules=1` is the default and 0 gives the earlier ones.
With the switch on:

- *Which grain.* The grain whose revs, in whole rpm, are nearest. If that is the grain just played, the synth doesn't
  repeat it: it "holds", stepping one grain at a time through the recording, forwards or backwards, turning round
  when the next grain would be more than `GranularHoldWalkHalfLength` from the wanted one, and leaving the hold when
  the wanted grain is more than `GranularHoldExitThreshold` away. Nothing is random. (FH3 reads those two settings
  and then uses 3 and 6 whatever they say; FH6's sets vary them, 2 and 4 mostly, 20 and 40 on the Ami, so the set's
  own are used here.) Before: a random step of one grain back, none or one on every cycle, kept within the walk half
  length of the wanted grain.
- *The join between grains.* A new grain fades in over the first `GranuleXFade` of the cycle, linearly, from the
  grain recorded after the last one. So a cycle that follows the one before in the recording plays exactly as
  recorded. Before: an equal-power fade from the last grain carrying on, which lifts the level by up to 3 dB in the
  middle of the fade when the two are the same sound.
- *Loops against the granular part.* The share follows how fast the revs change, eased once by the set's
  `RPMSmoothing` (a time constant of 1/RPMSmoothing s: a tenth of a second on most sets), and the two are mixed at
  equal power. An on-throttle emitter's granular part fades out over the last `RPMBufferZone` rpm (500 on most sets)
  below its sweep's fastest grain, which leaves the loops at the top of the revs. Before: the rate eased over 0.1 s
  and the share again over 0.25 s, a straight mix, and neither setting used.
- *Loop to loop.* Two neighbouring loops crossfade at equal power. Before: by the `LoopCorrelation` law.

Left as they are: FH6's balance curves (`balmin`, `balmax`), which FH3 doesn't have and which still apply.

**The acc/dec changeover (`ThrottleChangeover`: FH3's was tried and not kept; an ini key only, off by default).** SynthWrapper swaps a set's on-throttle and off-throttle emitters in one equal-power crossfade from
throttle 0.05 to 0.35, eased over `AccDecMs`, on a throttle the Shaper has already eased over 60 ms. FH3's synth
(its emitter gain, 0x14196E790) works from the throttle as it is given: a Dec emitter's gain is 1 up to 0.03 and
falls straight to 0 at 0.10, an Acc emitter's rises from 0 at 0.20 to 1 at 0.27, and between them only an emitter
marked `ThrottleLevel,Mid` plays. None of FH3's 90 sets has one, nor any FH6 set in the test packs (180 Acc, 180 Dec):
between 0.10 and 0.20 the synth is silent. The gains are worked out at each end of an audio block and run straight
between, and FH3's throttle is the game's own samples run straight from one to the next (0x1419790D0), so a pedal
that jumps swaps the two sounds inside a block or two with no gap. What can't be seen is where the game takes that
throttle from, so whether FH3 (let alone FH6) really falls silent at a light pedal isn't known. With
`ThrottleChangeover=1` the synth uses FH3's gains and the Shaper passes the throttle on uneased
(`Shaping::thr_direct`; it is still held through a gear change). Both were rendered offline over a drive of pedal
work for five cars, and SynthWrapper's own changeover was judged the better by ear (2026-12-05), so it stays; the
Mods page has no row for the other.

**Gear changes (`GearRules`, on by default; a row on the Mods page, "Engine dips on gear change").** Each
FH6 set has a `<GearCrack>` block (the manifest's `gearcrack` line: lowest revs, volume, whether on downshifts too, and
an attack, hold, decay, sustain and release) and some a `GearShiftCompleteVolumeCurve` (`shiftcurve`). From 0.3 the
envelope shaped the gear crack's sample, and from 0.8 the curve ran from the end of any gear change. FH3's synth has
both settings under the same names (`GearCrackAHDSR`, `GearShiftCompleteVolume`) and its code does neither that way:

- *The envelope is the engine's, not the crack's.* It (0x141977F20) starts at 1, goes to the attack amplitude over
  the attack time, holds, goes to the sustain amplitude over the decay, and over the last release time of the crack's
  sample goes back to 1. The mix (0x14199D051 on) reads it at the crack sample's play position at each end of a
  block, 1 when no crack plays, and multiplies every emitter's gain by it, loops and granular alike. The crack sample
  itself plays whole. So it is the set's dip (or cut) under the crack: an M4 CS exhaust set's numbers (to 0.13 in
  200 ms, held 165 ms, to 0.44) are an ignition cut, not a crack an eighth as loud.
- *The crack* (0x1419A1DB0) plays when the gear goes up from a gear that isn't neutral, no crack is still playing
  and the revs are at or above `MinRPMForGearSample`. No crack, no envelope.
- *The volume after a gear change* (0x1419792C0) is armed when the gear goes up from a gear that isn't neutral, and
  its clock starts when the throttle is above nothing again; it then follows the curve to its last point. Downshifts
  don't arm it.

With `GearRules=1` SynthWrapper does the same: the crack plays at its set's volume without the envelope, each set's
own sound follows its own envelope for the length of the crack that plays (when the revs are at or above that set's
lowest and, as FH6's block allows, on a downshift too if the set says so), and `shiftcurve` runs after upshifts only,
from when the throttle is back. Most sets' envelope is all ones (attack and sustain amplitude 1), so most cars sound
the same either way. Not taken over: FH3 multiplies its granular path by `ThrottleVolume` twice and its loops once,
which looks like a slip there. Both ways were rendered offline over a drive of gear changes for three cars and FH3's
was judged the closer to FH6 by ear (2026-12-06), so `GearRules=1` is the default and 0 gives the earlier way.

**The cam lope (`CamLope`, on by default; a row on the Mods page, "Cam lope"; with FH6's mix on only).** FH6's event
has an FMOD tremolo on the Exhaust set's track, after the synth and before the compressor. Its wet level is 0 with a
stock, street or sport camshaft and 0.3 with a race one (CamshaftUpgradeLevel 3). By the revs: its rate is 1.93 Hz
up to 1,200 rpm and rises to 4 at 1,500; its depth is full up to 1,300 rpm and nothing from 1,500; its input gain
is +2 dB up to 1,300 rpm and 0 from 1,500. Its other numbers: shape 0.52, skew -0.4, duty 0.84, flatness 0.24 (on
for 84% of the cycle, with soft edges), and a random modulator of 20 on its rate (see the recording, below). So a
race camshaft gives a lumpy idle: the exhaust sits 0.65 dB up and drops to 0.7 of itself (3.7 dB down) for a moment
about twice a second, quicker and shallower as the revs rise, gone by 1,500 rpm. Here it is on the voice that plays an Exhaust
set. A car whose exhaust is recorded into its Engine set has none, as in FH6, where such a car plays no Exhaust set
(the tenth build gave it half, a guess).

*Off the throttle only (`CamLope=1`, the default; 2 = by the revs alone, FH6's rule; 0 = none).* FH6's tremolo goes by
the revs alone, so on a slow rise from idle on a light throttle it carries on to 1,500 rpm, quickening: seven dips in
three seconds over the idling drive's rise. Heard from offline renders (2026-12-06) that was a wobble, as if the car
jumped between idle and the revs it was going to; it was heard only with the lope and only in the slow rise. From the
eleventh build the lope's wet level is also scaled by the throttle: all of it up to throttle 0.03, nothing from 0.10
(the range over which FH3's synth fades its off-throttle sound out; the game's throttle is 0 at idle). This is
SynthWrapper's own rule, not in FH6's bank; `CamLope=2` plays FH6's.

*The rate FH6 was recorded at (twelfth build).* A recording of FH6 itself (2026-12-06, an Integra Type R with a race
camshaft: idling, blipped and revved to 2,000 rpm, 46 seconds) has the lope beating 2.19 to 2.20 times a second in
all three of its idles and all the way down each fall from about 1,130 rpm, not the 1.93 the bank's curve gives. The
dip itself measured as this model's: 2.7 to 3.9 dB down in the whole sound (the model's render of the same car 2.9),
more than 1 dB down for 17 to 19% of the cycle (17%) and more than 2 dB for 10 to 12% (10%). So the dip's depth and
shape, which were a reading of FMOD's settings, stand, and the rate is now the recorded one: the curve's times 2.195 /
1.9333 (`kLopeRate`), 2.195 Hz up to 1,200 rpm. The likely reason for the difference is the random modulator on the
rate, which rolls once when the event starts: one recording is one roll, and it is used here for every start. The
recording has no slow rise on a light throttle, so it says nothing on the throttle rule above.

Read again in the bank for this: the random modulator of 20 is on the tremolo's rate (property 1000, the effect's
first parameter) and is the kind that rolls once when the event starts, so it gives each start a rate of its own,
not an uneven beat. Properties 37 and 40 are used on other effects of the bank the same way (37 from
0 to 1, crossfading an EQ in by the camera; 40 in dB, down to -42 on sends and EQs), which supports reading them as
the wet mix and a gain. Nothing else in the bank goes by CamshaftUpgradeLevel.

Which FH2 upgrade is the camshaft's was read from the game: the record each sound group takes its level from is
filled at game+0xF77FB0 from the car's own table of part levels (car + 0x4B28 + 4 x (part - 12), the part numbers
being the database's `UpgradeTypes.PartEnum`). The Engine group's level is part 12, the camshaft (a rotary's
porting has the same number); the Exhaust group's is part 18 and the Intake group's part 19; the supercharger's is
the higher of parts 27 and 28 and the turbo's the highest of 24 to 26. So the Engine group's level 3 is a race
camshaft, and nothing new is hooked. (The record's other numbers: the camshaft's again at +0x70 and weight
reduction, part 40, at +0x78. The gearbox, part 31, is at car + 0x4B74 and not in the record. The 0.8.2 probe's log
line named the first three the wrong way round: they are intake, engine, exhaust.)

**Idle at the car's own revs (`IdleRevs`, on by default; a row on the Mods page, "Idle at the car's own revs").**
Every set has a `MinRPM`, the bottom of its sweeps, and SynthWrapper has held each set's revs at it since 0.2. A car
can idle lower than that: the stock Integra Type R idles at about 800 rpm, its engine set's `MinRPM` is 800 and its
stock exhaust set's 1,011, so the exhaust played at 1,011 rpm over an engine at 807, about four semitones too high
and out of tune with it. Some sets have loops recorded under their `MinRPM` as well (the Silvia's engine: `MinRPM`
1,300, idle loop at 1,055; the car idles at about 770), and those never played on their own: the revs stopped
falling at 1,300. The recording of FH6 (above) has that very set:
its idle's harmonics match the set's idle loop number for number, and FH6 plays it at 791 to 808 rpm, the loop slowed
to the car's revs. FH3's synth agrees: it reads `MinRPM` in one place only, the fade of the granular share
(0x1419A3292), never to hold the revs. The floor FH6's sets do have is `ControlValueMin` (0 on most; 410 on the
Silvia's engine, far under its `MinRPM`), which is kept. So with `IdleRevs=1` a set under its `MinRPM` follows the
revs down, by its loops, the lowest one slowed. Two things are SynthWrapper's own: it goes no lower than a quarter of
the `MinRPM` (revs near nothing would bring the sound to a stop), and a set's level curve by the revs, where the set
has no mix of FH6's, still sees the held revs. It holds for every set, as it is one synth: a gearbox whine's set
(`MinRPM` 1,000 on its own scale) goes on down with the road speed too, where it stayed on one note. `IdleRevs=0` holds the revs as before.

**A steady level on a part throttle (`ChangeoverLevel`, on by default; a row on the Mods page, "Steady part-throttle
level").** With the pedal between 5 and 35% SynthWrapper plays a set's on-throttle and off-throttle recordings
together (its own changeover; FH3's never overlaps the two, and was tried and not kept). The two are recordings of
the same engine, partly alike, read by one cycle clock, and how far they are in step changes from one engine cycle
to the next. In step they add to more than the two apart, out of step to less: on a steady light throttle the level
wavers by a few dB, and some sets sit low or high throughout (an RX-7 exhaust set 5 dB down). Over 49 engine and
exhaust sets at steady revs the level swings by 1 to 5.6 dB within four seconds (a set's median; 12 at worst), the
deepest tenth of a second 1 to 10.5 dB down. With `ChangeoverLevel=1`, at the start of each engine cycle the voice
measures the cycle it is about to play (256 points through it: the on-throttle part, the off-throttle part and
their sum) and brings the sum to the level of the two parts' powers added, the level an equal-power crossfade is
meant to have; the gain moves in over the first fifth of the cycle and is kept between -6 and +6 dB. It measures
the cycle ahead because the one behind says too little: a first version that corrected each cycle by the one before
left the swing where it was (3.7 to 3.8 dB). With one of the two silent, or FH3's changeover, the gain is 1 and
nothing changes; `ChangeoverLevel=0` is the sum as it comes. It stands off on the rev limiter, while the fuel
cuts move the changeover: a cut swaps the two recordings inside one engine cycle, so the cycle measured is not the
one that plays, and the first build with the hold made the bounce shallower there (the Integra's from 10.1 dB to
8.1, the Silvia's sets by 2 dB, the quiet end lifted), a sound judged right as it was. The cost is those 256 points per engine cycle for a
voice inside the changeover: about an eighth more work for it at 3,000 rpm, a third at 8,000.

This takes away SynthWrapper's own share of the wavering, not all of it. A single recorded loop already swings by
0.2 to 3 dB at steady revs, and a set's two neighbouring loops, crossfaded at equal power inside one emitter as
FH3's synth does it, by 0.8 to 6.8 dB; that part is left as it is. Whether FH6 itself wavers like that at steady
revs isn't known (a recording of FH6 holding its revs would say).

**Quick revs with the clutch in (`FreeRevs`, on by default; a row on the Mods page, "Quick revs with the clutch
in").** The game's revs are eased over `RpmSmoothingMs` (150 ms) because in gear they shuffle a couple of times a
second and played straight that is a wobble in the note. The easing costs every quick move: a blip at a standstill
tops out lower and later than the rev counter. A drive captured by the mod (60 s of the game's own revs, pedal,
clutch and gear, 3 November) shows the shuffle is the driveline's: 24 to 25 cents rms against a half-second trend in
4th and 5th at full throttle, 5.6 coasting with the clutch in. A free engine has no driveline on it, and that is
when its revs move fastest (the capture: up to 20,000 rpm a second revving in neutral). So with the clutch in (over
0.05, the test the throttle hold already uses) or in neutral the revs are followed in `FreeRevMs` (30 ms, the easing
a gear change has had since 0.3), and in gear nothing changes. A standing car reads as clutch in (the capture: 1.0
at the stop and coasting to it). `FreeRevs=0` eases them as in gear, as before.

**The revs catch up in gear (`RevCatchUp`, on by default; a row on the Mods page, "Revs catch up in gear").** In gear
the easing has to stay, for the shuffle. But the same capture has the eased revs over a semitone from the game's for
5.4 s of its 53.5 s in gear, and over two for 1.8 s: wheelspin in 1st (4,600 to 7,600 rpm in 0.6 s), hard lifts, the
revs dropping after a gear change once its own quick easing has run out. The shuffle is mostly small (within about 50 cents of its trend 95 parts in 100 of the
time), and those moves are large, so size tells them apart: once the eased revs are more than `RevCatchUpCents` (100, a semitone) from the game's, the easing
quickens by the fourth power of how far (`RpmSmoothingMs` x (100 / distance)^4, no quicker than 30 ms): 150 ms at a
semitone, 72 ms at 120 cents, 30 ms from 150 on. Inside a semitone nothing changes, so the steady note and all but
the shuffle's largest strokes are eased exactly as before. SynthWrapper's own rule, not FH6's or FH3's (FH3's synth eases the revs it is
given with one time constant; what FH6's game code hands its synth isn't known). `RevCatchUp=0` eases the revs by
`RpmSmoothingMs` however far behind they are, as before.

**An even level between recordings (`CrossfadeLevel`, on by default; a row on the Mods page, "Even level between
recordings").** A set's sound is made of loops recorded at steady revs and of sweeps recorded while the engine
speeds up and slows down (the granular). Between two loops' revs both loops play, and at a middling rate of
acceleration (a set's `LoopRPMRate` to `GranularRPMRate`, about 700 to 1,200 rpm a second: an ordinary pull in 2nd
or 3rd) the loops and the granular play together. `GrainRules=1` mixes each pair at equal power, as FH3's synth
does, which keeps the level only if the two are unrelated. SynthWrapper reads every source from one engine-cycle
clock, and the importer turns the loops to the sweep's cycle start, so they are mostly in step and their sum comes
out louder than either. Measured through the synth at steady revs over the 85 sets of the test packs: the loops and
the granular at half share play 1.5 dB (engine and intake sets) to 2.3 dB (exhaust sets) over what two unrelated
sounds of their levels would give, 2.7 at most; and exhaust loops between their recorded revs play about 1 dB over
the granular at the same revs (up to 3 in places), though as recorded a loop and the sweep's cycles at its revs are
within a dB of each other (1,429 loops: median 0.15 dB apart, nine in ten within -0.6 to +1.2). So the level stepped
wherever the sound moved between loops and granular, and on the road it moves all the time: the captured drive's
revs cross from one to the other about 80 times in its 60 seconds, the driveline's shuffle pushing the rate over
the line even in a steady pull in 5th. With `CrossfadeLevel=1` each emitter's sum is brought to the level of its
sources apart, engine cycle by engine cycle: the measure and the ramp `ChangeoverLevel` uses for the on-throttle
and off-throttle sound, one level further in. Like that one it stands off at the rev limiter, whose bounce was
judged right as it comes (held, it came out 0.4 to 0.7 dB shallower on three of five cars). SynthWrapper's own: whether FH6's player keeps its loops and sweeps in step isn't known,
so this is the neutral choice: the level the recordings have. Needs
`GrainRules=1`; `CrossfadeLevel=0` leaves the level as it comes, as before.

**A steady choice of recording (`RateTrend`, off by default, a switch to try; a row on the Mods page, "Steady choice
of recording").**
What picks the loops or the granular is how fast the revs are moving (`LoopRPMRate` to `GranularRPMRate`), taken
from one block to the next, whichever way they move. In gear the game's revs carry the driveline's shuffle, and
though the eased revs keep only about ten cents of it, ten cents at 2 to 3 Hz at 6,000 rpm is a rate of some five
hundred rpm a second, near the size of the line itself. So in a steady pull, where the revs' own rise is under the line,
the shuffle's strokes carry the rate over it and back: by the Control's formula on the captured drive the share
crosses half nine times in ten seconds of a pull in 5th and three to five times a second in 3rd, each crossing a
change of recording and back. With `RateTrend=1`, in gear with the clutch out and off the limiter, the rate is the
revs' trend: each block's change keeps its sign and is eased over `RpmSmoothingMs` before its size is taken, so the
shuffle's strokes, up and down in turn, mostly cancel, and a real rise or fall comes through. The price is that the
granular comes in later on a real move, by about 50 ms (median 53, 141 at the ninth decile on the capture). With the
clutch in, in neutral and on the limiter nothing changes: there is no shuffle there, and the limiter's bounce is
meant to be followed. SynthWrapper's own rule, not FH6's or FH3's (FH3's synth takes the size of each block's change
and eases that with the set's `RPMSmoothing`, which is still done after). It is off by default because, once
`CrossfadeLevel` holds the level, the renders show little for it and a price (the checks below): `RateTrend=0`
takes each block's change, as FH3's synth does and as every build before.

**The gearbox's own upgrade level (`TransmissionLevel=-1`, the default; "Gearbox whine type" on the Mods page: "By
gearbox upgrade").** Which of a car's gearbox whines plays, how loud FH6's mix plays it and how its upshift bang
sounds (a race gearbox: 10 dB up and at pitch, the others 6 dB up and four semitones down) all go by the gearbox's
level. Till now that was the Engine group's level, which is the camshaft's: a car on a race gearbox and a stock
camshaft played the stock whine (in FH6 usually silent), and one with a race camshaft and a stock gearbox the race
one. The game's level record, which the
sound groups read, has no gearbox in it (it has the intake, the camshaft, the exhaust, the supercharger and the
turbo), but the function that fills it (game+0xF77FB0) has the car, and the car's table of part levels has the
gearbox: part 31 of `UpgradeTypes` (the transmission; `List_UpgradeDrivetrainTransmission` has levels 0 to 4), at
car + 0x4B28 + 4 x (31 - 12) = car + 0x4B74. So a hook where the record has just been filled (game+0xF782E0, r13 the
car, rbp the record) reads it there and keeps it by the car's audio object, which copies the record to itself at
+0x1F0, and by what the record says (the car's sound name and its ten numbers). When a group is given its levels
(the 0.8.2 probe's hook) the record it is given is looked up in that order. From the twenty-second build that is
only what's left to go by: the level is read from the group's own car when its synth is made (below, "The
gearbox's level for a car that was there first"). Levels 3 and 4 both count as race. Where nothing is found, or the game's code
doesn't match at any of the four places checked, the whine goes by the engine's level as before, and the log says
so. `TransmissionLevel=-2` ("By engine upgrade", now the last choice on the Mods page) is the earlier way; 0 to 3
pick a whine as before.

**Cinematic mode (`Cinematic`, off by default; "Cinematic mode" on the Mods page, heard at once; `CinematicAmount`,
"Cinematic strength", how far it goes).** Not FH6's: every car the way a film would mix it, boomy and loud. It works
on each group's finished sound (`fh6::Cinema` in the core), after the tunnel's echo has been added, so the echo is
treated with the rest: a high-pass at 28 Hz (nothing under the lowest firing order, it would only eat the headroom),
a low shelf of 9 dB under 130 Hz (the boom), a peak of 3 dB at 2.6 kHz (the bite), a compressor (2 to 1 above
-26 dB of the peaks, 8 ms attack, 180 ms release) with 12 dB of make-up, which brings the quiet parts up, and a
soft ceiling (a tanh at 0.8 of full scale) the loud parts are driven into, which adds growl and holds the peaks a
little over where the loudest car's already are (0.72). All of it is measured against the overall volume, so the
volume slider turns the whole sound up and down as before. The tunnel's echo is 2.5 times as loud and rings half as
long again (`TunnelVerb::shape`, which changes the tail's length while it rings, nothing allocated), and its send
never falls under 0.08, so a little of it is there in the open too. In the mix (`Mix::cinema`) backfires are 5 dB
up, the upshift's bang and the overrun's pops 4 dB (and half as many pops again), the gear crack, the turbo, a
supercharger and the blow-off valve 3 dB. The strength scales every one of those numbers (0.5: half of each in dB;
the slider runs 25 to 150). Switching fades over 80 ms. Off, none of it runs: the sound is not touched. The cabin
sets and the gear lever are left out of it.

**The cockpit is view 2.** 0.8 took the game's camera number 1 for the cockpit. The game's own car events send their
inside sounds (the gear lever, the clutch pedal) when their View parameter is 2, the parameter runs 0 to 2, and the
group's update (0x141016B74) sets view 3 as 0. FH6's event plays its cabin sets at View 2 as well. So the cabin sets
and the gear lever played on the bonnet and bumper cameras in 0.8, not in the cockpit. `CockpitView=2` replaces
`InteriorView` (an ini that still has `InteriorView=1` is not followed). The log now has a line each time the camera
changes ("camera view 2 (taken as the cockpit)").

**Taken as read, not known:**

- the bend of a curve between two points (FMOD's "shape" number has no published formula; a power curve here, which
  makes FMOD's usual crossfade shape come out near equal power);
- NormEngineRPM in FH6's event as (revs - idle) / (redline - idle): the exhaust's +6 dB sits below 0.1, which revs
  over redline never reaches at idle. The idle is the lowest revs seen with the engine running;
- which of FH6's views the chase cameras are (3 here; 0 is taken as cameras that aren't the car's own). Only the
  positive-displacement supercharger differs between the two (6 dB);
- that the number the car keeps for its gearbox (below) runs like the other parts' levels, 0 stock to 3 race, with
  FH2's fifth level (4) a race gearbox too; and that a group is given the level record the car filled, the car's
  audio object's copy of it or a copy that says the same (seen in game: always the last; from the twenty-second
  build the group's own car is asked). The log says the level and how it was found for each car, or that it wasn't;
- for the cam lope: FMOD doesn't publish the tremolo's formulas, so the cycle is a rise, the level held, a fall and
  silence held, with the slopes by the flatness and the skew and the cycle's mean equal to the duty; the wet level
  as a straight crossfade with the dry sound; the input gain on the wet side only; the depth's fall between 1,300
  and 1,500 rpm as an S curve; which way the skew leans (here: a quicker rise than fall). The dip that comes out of
  all that measures as FH6's recorded one in depth and width (above); the rate of other starts than the recorded one
  isn't known (FH6 rolls it at each start);
- FH6's event for other drivers' cars differs (turbo -3 to +3 dB, the limiter heard): every car here gets the player's
  mix;
- that FH6's synth treats the limiter as FH3's does, and that FH6 gives its synth the fuel cut as the throttle shut
  (FH2 reports 0.5 for a cut; what FH6's physics reports isn't known). The easing times on the limiter are by
  reasoning (short against a 47 ms cut), not from FH6;
- with `ThrottleChangeover=1`, that FH6's synth swaps acc and dec as FH3's does, and that the game hands it the
  pedal as it is (not known for either game);
- with `GrainRules=1`, that FH6's synth chooses and joins grains as FH3's does, and uses the two hold settings FH3
  ignores;
- with `GearRules=1`, that FH6's synth uses the gear crack's envelope and the volume after a gear change as FH3's
  does. FH6's crack samples come from the car's own bank and not the set's, so "while the crack plays" is taken as
  the length of the car's crack sample; a car with no crack samples has no dip.

**The upshift's bang and the overrun's pops** (`ShiftBang`, `OverrunPops`, two rows on the Mods page; with FH6's
mix on only; both follow the Backfires slider). Both are made of the car's backfire sounds, as in FH6.

- *The bang.* FH6's gear change event is a timeline with a stretch for each gear arrived in by an upshift, and each
  of those plays the car's gear crack and one of its backfire sounds together (the stretches for downshifts play
  nothing on the player's car). Their track is 9 dB down, and fades by the revs (-42 dB at 3,000 rpm, 0 from 5,000)
  and the throttle (-42 dB at none, 0 at full), 3 dB up in the cockpit. The backfire is 6 dB up and four semitones
  down, or 10 dB up at its own pitch with a race gearbox. Here: on every upshift, at the level the revs and the most
  throttle of the last 0.4 s give as the shift happens (the game lifts the throttle for the shift itself). The gear
  crack, which 0.8 played at its set's volume, now has the event's level too.
- *The pops.* FH6's overrun event plays from 2,000 rpm with the throttle at 0.15 or less and no backfire going. It
  lines six pops up every fifth of a second (at 0, 30, 62, 93, 124 and 162 ms) and plays each by chance: one in ten
  with no turbo or a stock or street one, 55 in 100 with a sport turbo, every one with a race turbo. So about three
  pops a second on most cars and thirty with a race turbo. Level: -15 dB at 1,500 rpm to -1 at 6,000, and by the
  exhaust -11, -7.3, -3.7 or 0 dB; each run of pops is at a level of its own, anywhere down to 30 dB below; pitch
  seven semitones down at 1,500 rpm to none at 6,000. FH6's three-band EQ turns everything above 400 Hz down by 27,
  20, 13 or 6 dB by the exhaust: a stock exhaust gives soft thuds, a race one a crackle. Here the EQ is two bands
  (below 400 Hz kept, the rest turned down), and a run fades in over a tenth of a second.

Taken as read for these two: each pop's random pitch as a semitone either way (FH6's number is 2); the number that
goes from 0.1 to 1 with the turbo's level as the chance a pop plays; the timeline's short stretches as starting
sounds that play to their end. FH6 also starts another event with each upshift, 1.25 s long and driven by the
throttle, which isn't in this bank (most likely a mix snapshot): not done.

**Not done from the bank:** the cooling ticks at idle, engine damage on the gearbox whine, the anti-lag backfire (FH6's turbo levels 4 and 5, which
FH2 doesn't have).

Checked offline (`synth_test`): `mix` checks every number above at the points the bank gives, the idle follower and
the compressor (silent key, full-scale key 11.6 dB, back within 0.1 dB 50 ms after). With the new parts untouched, six
cars (GTD, M5 CS, 911 GT3 RS, Integra Type R, Ami, Silvia Spec-R) render bit for bit as 0.8.2's build over a made-up
drive with gear changes, the limiter and a backfire (`p3` and `parts`). `car` renders a car's two groups whole, mix on
and off: each part moves by the table (the Silvia's turbo -16.9 dB, its blow-off -21.6, its gearbox -11.5 and +6 in the
cockpit; the GTD's supercharger -12.8; the M5's exhaust +9.1 at idle with the car's +3, +2.4 on the overrun).

The bang and the pops: `mix` checks their numbers, and on a voice with one made-up backfire sound that an upshift
makes one bang at its level which ends, a second of overrun at every chance makes 30 pops and none after, a minute at
one in ten makes about 180, and a pop through a stock exhaust keeps 27 dB less of an 8 kHz sound. With both switched
off the six cars render bit for bit as 0.8.2's build still. In `car` renders (stock parts, chase camera) an upshift
at 7,160 rpm peaks 4 dB over the engine's level on the GTD, an upshift at 2,000 rpm adds nothing, a stock car's
overrun pops sit about 19 dB under the engine, and the Silvia with a race turbo and exhaust has 157 pops in five
seconds of overrun, 2 dB over the engine.

The limiter: `mix` drives the Shaper with the game's cut pattern: held, the throttle stays above 0.95 and the revs
move less than 80 rpm; passed on, the throttle goes below 0.05 in every cut and back above 0.9, the revs follow more
than 150 rpm of the drop, it still counts as the limiter and nothing reads as a lift; at depth 0 the throttle is held
again. `car` renders of five cars on a drive with those cuts: modes 1, 2 and 3 are bit for bit the previous build's
1, 2 and 0, and the drive before the limiter is bit for bit the same in mode 0. On the limiter the level now swings
with the cuts at 7.4 Hz (6 dB on the M5 and the GTD, 9 on the Silvia, 15 on the Integra, whose off-throttle sound at
8,400 rpm is far quieter), and the stretch's spectrum is nearer the engine's own just before it than with the
recordings (third-octave bands against the end of the pull, mean difference: Integra 6.2 to 3.6 dB, M5 3.3 to 1.6,
Silvia 3.8 to 2.2, GTD 2.7 to 1.8). The six cars still render bit for bit as 0.8.2's build in `p3` and `parts`.

`GrainRules`: `synth_test replay <EngineSynth> <car>` plays each sweep of a car's Engine set back through the
granular part alone at the revs each grain was recorded at, which should give the recording back, and at half and
twice that pace and at one grain's revs held. At the recording's pace, with `GrainRules=1` the next recorded grain
follows on 99 to 100% of cycles on the M5, the Ami, the Integra's acc sweep and the GTD's dec sweep (92% on the
GTD's acc sweep, 74% on the Integra's dec, 59 to 69% on the Silvia, whose recording's revs wander from cycle to
cycle), no grain plays twice running, and what the joins add to the output is 36 to 120 dB under it on those
sweeps (33 on the GTD's acc sweep, 28 on the Integra's dec, 19 to 21 on the Silvia). With the earlier rules the next grain follows on 37 to 79%, the same grain plays again
on 10 to 35%, and the joins are 11 to 25 dB under; on the Ami (walk half length 20) they play about 20 grains behind
the wanted one all through a pull. Held at one grain's revs, the new rules walk to and fro over seven grains
(the Ami over about forty) and the earlier ones repeat a grain on three or four cycles in ten. `car` renders of five cars
(`rules=0` and `rules=1`, FH6's mix, no bang or pops): with `rules=0` 27 of 27 files are bit for bit the build
before's, and the cars still render bit for bit as 0.8.2's build in `p3` and `parts` (43 of 43 files); with
`rules=1` the level of every stretch of the drive is within +1.5 and -0.2 dB of `rules=0`, and third-octave bands
within +2.7 and -1.3 dB. So the change is in the texture, which numbers don't judge: both were rendered for
listening, and `rules=1` was judged the better.

`ThrottleChangeover`: `mix` checks FH3's gains at nine throttle values and that ours are untouched without it. `car`
renders of five cars: with it off, 27 of 27 files are bit for bit the build before's, and `p3` and `parts` still bit
for bit 0.8.2's (43 of 43). With it on, over a drive of pedal work at about 3,500 rpm (`accdec=1`): a lift and a stab
have no dip more than 6 dB under the level either side for longer than 25 ms (the first try, with the throttle still
eased over 60 ms, left 70 to 90 ms of silence in every lift, which is why the throttle is passed on uneased); the
level with the pedal held at 0.15 falls 24 to 29 dB (the engine is silent; ours plays both sounds there); held at
0.25 it is within 3 dB and at 0.05 3 to 4 dB lower. Over the usual drive every stretch is within 1 dB, bar the M5's
part throttle (-1.7), and the limiter's swing grows by 1 to 3 dB. Both were rendered for listening, and ours kept.

`GearRules`: `mix` checks the envelope with the M5 CS engine set's numbers (1 at the start, 0.779 halfway up the
attack, 0.558 held, back to 1 at the crack's end, the sustain on a long crack, 1 throughout with plain numbers) and
the upshift clock (not started before the throttle is back, 0 when it is, not restarted by a downshift). With it off,
`car` renders are bit for bit the build before's (27 of 27 files) and `p3` and `parts` bit for bit 0.8.2's (43 of
43). With it on (`gear=1`), over a drive with three upshifts and two downshifts, no bang or pops, seven cars: the
Integra and the GTD don't change at all; the M4 CS's exhaust and intake sets fall by up to 17 dB for about 0.45 s on
each upshift (the two groups together by about 6 dB) and its engine set doesn't; the M5 CS's engine set falls by 3
to 4 dB for 0.4 s (the car by 1.5 to 2 dB; its stock exhaust set has plain numbers); the Silvia's engine set no
longer has its 4 dB lift after a downshift (the car 0.4 to 1.2 dB quieter there) and the Ami's cabin sets likewise
(0.4 to 1.0 dB); nothing changes after a downshift on the BMWs or after an upshift on the Silvia and the Ami. The
Camaro 1LE and the Silvia have no crack samples in their packs, so no dip, whatever their sets' envelopes. Both were
rendered for listening for three cars, and `gear=1` was judged the closer to FH6. With it the default: `gear=0`
is still bit for bit the build before's (27 of 27), the gear drive's renders are bit for bit the trial build's
`gear=1` (40 of 40), `p3` and `parts` still 0.8.2's (43 of 43), and of the five cars' usual drive only the M5 CS's
engine set changes (its one upshift).

`CamLope`: `mix` checks the tremolo's numbers at 800, 1,350 and 1,500 rpm and with a sport camshaft, its cycle (mean
0.84, at nothing for 3.8% of it, starting up) and the gain it gives (0.65 dB up, 0.7 in the dip, 1 just under 1,500
rpm). `car` renders (`cam=` is the camshaft's level, the Engine sets' level if not given; `lope=0` leaves it out):
with a stock camshaft, and with a race one and `lope=0`, the renders are bit for bit the build before's (39 of 39
files), the gear drive's too (40 of 40), and `p3` and `parts` still 0.8.2's (43 of 43). Over an idling drive with a
race camshaft (idle, the revs eased up to 2,000, idle, two blips, idle; five cars): at idle the exhaust set is 0.65
dB up and 3.10 dB down in the dips, 1.8 to 1.9 dips a second, down for 15 to 18% of the time (the Integra, the GTD
and the Camaro 1LE, whose exhaust is a set of its own; the whole Engine group 0.7 up and 3.1 to 3.3 down); the M5 CS
and the Silvia, whose exhaust is recorded into the engine, +0.33 and -1.41 dB; and once the synth's revs have been
above 1,500 for a moment the output is bit for bit the render without it. Rendered for listening for four cars.

`CamLope`, eleventh build (`lope=1` off the throttle only, the default; `lope=2` FH6's rule; `lope=0` none): `mix`
also checks the throttle's scale (1 at throttle 0 and 0.03, 0.5 at 0.065, 0 from 0.10) and the mix's wet level at
idle, on a light throttle, and on a light throttle with FH6's rule. Bit for bit the build before's: a stock camshaft
over the listening drive (27 of 27 files) and the gear drive (40 of 40); a race camshaft with `lope=0` (12 of 12
race-parts files and 29 of 29 over the idling drive); `lope=2` on the cars with an Exhaust set (the GTD's race parts,
6 of 6, and 19 of 19 over the idling drive). The Silvia and the M5 CS, whose exhaust is recorded into the engine,
render the same with `lope=1`, `lope=2` and without (32 comparisons). `p3` and `parts` are still 0.8.2's (43 of 43).
Over the idling drive with `lope=1` (the Integra, the GTD and the Camaro 1LE): the first idle is `lope=2`'s sample for
sample; the slow rise has no dip (seven with `lope=2`, the last 2.9 s in) and from 0.12 s into it is the render
without the lope sample for sample; back at idle the dips return (six in three seconds, 3.1 dB down, 0.65 dB up
between them). Rendered for listening three ways for those three cars.

`CamLope`, twelfth build (the recorded rate): `mix` expects 2.195 Hz at 800 rpm and the curve's rate times 2.195 /
1.9333 at 1,350. Bit for bit the build before's: a stock camshaft over the listening drive (27 of 27) and the gear
drive (40 of 40), `p3` and `parts` (43 of 43, still 0.8.2's), a race camshaft with `lope=0` (12 of 12 and 29 of 29),
and the Silvia and the M5 CS with and without the lope (32 comparisons). With the lope only the files with an Exhaust
set in them differ (2 of the GTD's 6 race-parts files, 6 of 19 over the idling drive). Over the idling drive with
`lope=1`: the first idle is `lope=2`'s sample for sample, the rise is the render without the lope from 0.12 s in, and
back at idle there are seven dips in three seconds, 3.1 dB down. Against the recording, the Integra's idle folded at
the lope's period: 2.192 Hz here, 2.194 and 2.198 in FH6; the dip 2.9 dB here, 2.7 and 3.9 in FH6. Heard from the
idling renders at that rate (2026-12-06): the lope was judged good.

`IdleRevs`, thirteenth build (`car ... idle=1`, the default; `idle=0` holds the revs; the older modes hold them). With
`idle=0` every render is bit for bit the twelfth build's: the listening drive (27 of 27 files), the gear drive (40 of
40), the race parts with each lope rule (36 of 36) and the idling drive with each lope rule (87 of 87); `p3` and
`parts` are still 0.8.2's (43 of 43). With `idle=1` the gear drive, which never goes under a set's `MinRPM`, is still
bit for bit (40 of 40), and the others differ in the files of the sets that go under theirs (22 of 27, 12 of 36, 51
of 87). Against the recording: the recorded car (the Integra with its stock exhaust and intake and a race camshaft)
idling at 832 rpm of the game's revs, which is 790 of the synth's. Held, the exhaust set plays at 999 rpm by its
firing rate; following, at 782 (FH6: 791 to 808; the loop's own pitch is 1.2% under its label), and the level of each
harmonic of the firing rate from the 2nd to the 14th is then within 2 dB of the recording's, bar the 8th (7 dB over).
The 1st is 31 dB over: FH6's output has almost nothing at 26 Hz, a high-pass after the car event or the capture, not
followed here. The engine set under it is 30 dB down in both, as the recording has it (its strong 8th harmonic 24 to
33 dB under the exhaust's 6th). The lope on that render: 2.189 Hz, 3.0 dB.

Over the idling drive on ordinary parts (the Integra as recorded; the Silvia, the Camaro 1LE, the M5 CS and the GTD
at level 1), the first idle by each set's firing rate, held and following: the Integra's exhaust 997 and 811 rpm; the
Silvia's engine set 1,292 and 754; the Camaro's engine set 1,279 and 755 and its exhaust 904 and 758; the GTD's main
set 763 either way (only its intake is under its `MinRPM`). Levels at idle move by 0.2 dB or less, bar the Silvia's
engine set (2.3 dB down: its idle loop alone now, where it was a blend held at 1,300). A different pitch at idle
leaves the cycle clock at another phase for the rest of a drive, so the listening drive's files differ by sample all
the way through; by level they are the same above the sets' `MinRPM` to within about 1.5 dB in a few quarter-seconds
(loops and grains meeting at another phase). The electric Ami stands silent as before. Rendered for listening both
ways for the five cars, and the main clips again. Heard from those renders (2026-12-06): following the revs was
judged right, so `IdleRevs=1` stays the default.

`ChangeoverLevel`, offline: with it off every render is the build before's to the last bit (the listening drive 27
files, the gear drive 40, race parts 12, the idle drive 29; `p3` and `parts` against 0.8.2, 43). A part-throttle
drive (20% pedal held for three seconds at 1,500, 2,000, 2,500, 3,000 and 4,000 rpm; a slow rise; the pedal swept
from nothing to half and back at 3,000) for the Integra, the M5 CS, the Silvia, the Mustang GTD and the Camaro 1LE
on stock and on race parts, levels over tenths of a second, off against on. Each set on its own: the exhaust sets'
swing within a hold falls from a median of 3.7 dB to 1.7 (the biggest from 8.4 to 3.9; steadier in 24 holds of 25),
the engine sets' from 3.6 to 2.9 (7.2 to 5.5; steadier in 25 of 30, a little less steady in 5, by 0.7 dB at most).
The engine group as it is heard, engine and exhaust sets mixed: 3.7 to 3.2 (6.5 to 4.7; steadier in 26 of 30),
less than either alone because the two sets also beat against each other, which nothing here touches. A hold's
mean level moves by -2.2 to +2.9 dB (down where the two recordings were in step, up where they were not). In the
slow rise the Camaro's race exhaust no longer drops (lowest point against its own trend -1.9 to -0.8 dB), the
Integra's and the M5's dips halve (-3.2 to -1.8, -3.0 to -1.5); the GTD's and the Silvia's stay, and the stock
Camaro's is half a dB deeper (-1.5 to -2.0). Off the changeover
(the idle, the lifts) the files are the same to the bit. Measuring each cycle at 2,048 points instead of 256 gives
the same numbers to 0.1 dB. Rendered for listening both ways. Heard from those renders (2026-12-06): the held
level was judged the better one, so `ChangeoverLevel=1` stays the default. After the limiter exception (above):
off, the same five sets are still the build before's to the last bit; on, the listening drive's limiter stretch is
bit for bit what it is with the hold off (all five cars), and the part-throttle drive is bit for bit the first
build with the hold's (76 files), so the measurements above stand. In the listening drive the hold now changes
only the part-throttle stretch (a tenth of a second's level by -1.3 to +2.6 dB) and a moment either side of it.
The main clips, the cam lope's and the idle's were rendered again with it.

`FreeRevs`, offline: with it off every render is the build before's to the last bit (the same five sets, and the
part-throttle drive's 76 files). A standing-blip drive (clutch in; rises at 9,000 rpm a second, falls at 1,800; six
blips to between 3,000 rpm and four fifths of the rev range, three of them 0.7 s apart) for five cars, through the
Shaper's easing: the eased revs turned 253 to 478 rpm short of the blip's top and 139 to 256 ms late, now 80 to 96
rpm and 43 to 53 ms (the self-check has one such blip: 2,597 rpm of 3,000 before, 2,915 now, and in gear with the
clutch out the same as before). The captured drive, by the same formula: at its 16 turning points with the clutch in
or in neutral (downshift dips and their blips; a turning point stands out by 300 rpm) the eased revs turn a median
227 rpm short (603 at worst), now 141 (243); the dips gain most, the blips' tops were already inside the gear
change's own quick easing. Clutch in or neutral is 6.5 s of that drive: the eased revs are over a semitone from
the game's for 2.9 s of it, now 1.4. In gear (53.5 s) nothing moves: 73 cents rms either way, over a semitone off
for 5.4 s (wheelspin, hard lifts, the moment after a gear change's quick easing ends), and the wobble left in the
steady stretches is the same (11.2 and 10.0 cents in 5th and 4th). The formula stands for the built code here (the
self-check's blip comes out the same by both); against the eased revs the mod itself wrote during the capture it
is 18 cents rms off, that build being older than the limiter's rules. The existing drives change only from their
gear changes on (the listening drive has the clutch in for 0.09 s, the gear drive for 0.43 s): after it the cycle
clock is at another phase, as with `IdleRevs`, and a tenth of a second's level moves by up to 2.3 dB. Rendered for
listening both ways: the blip drive for five cars, and the captured drive itself with the Integra's and the GTD's
sound (the gearbox's shaft left still, so no whine). Heard from those renders (2026-12-06): the quick revs were
judged the better, so `FreeRevs=1` stays the default.

`RevCatchUp`, offline: with it off every render is the build before's to the last bit (the same five sets and the
part-throttle drive with `FreeRevs` off as well, 76 files; the standing blips' 30 and the captured drive's 10 with
`FreeRevs` on). With the clutch in it does nothing (the standing blips are the same to the last bit with it on and
off: the easing is already at its 30 ms floor). The self-check has the rule three ways: the 3,000 rpm blip in gear
with the clutch out tops out at 2,850 rpm instead of 2,597; a shuffle of 40 cents at 2.4 Hz and one of 70 come out
the same sample for sample with the rule on. The captured drive, by the Shaper's formula (53.5 s in gear): the eased
revs are over a semitone from the game's for 2.7 s instead of 5.4, over two for 0.2 s instead of 1.8, 52 cents rms
instead of 73; at the 88 turning points in gear they turn short by 222 rpm at the ninth decile and 341 at worst
instead of 309 and 582 (the median is as it was: 88, 86). The rule is at work for 3.9 s of the 60, in 30 stretches:
the rise in 1st at 24.4 s (260 cents behind, now 129), lifts at 10.2 s (305, now 136) and 48.7 s (319, now 149),
dives at 55.4 s (426, now 170) and 56.9 s (527, now 170). Its price is in the steady pulls, where the shuffle's
largest strokes now reach it: against a half-second trend the wobble left is 12.7 cents instead of 11.2 in 5th and
10.7 instead of 10.0 in 4th (the game's own: 24.4 and 25.1). The knee and the power were picked on that drive from
a grid (knees of 50 to 170 cents, powers 1 to 50): a lower knee lets more of the shuffle through (knee 50, power
2: 5th at 9.9 cents against a third-of-a-second trend, where this has 7.6 and no rule 6.5), a gentler power catches
up less (power 2 at the same knee: still over a semitone for 4.4 s), a sharper one holds the note closer (power 8:
1.3 s) for more of the shuffle (8.1 cents) and a note whose rate changes more from block to block (rms 348 cents/s
against 329, and 278 without the rule; the game's own revs: 1,009). In the made-up drives the revs move faster than a
car's in gear do for long, so the rule works more (the listening drive's Integra: over a semitone behind for 1.2 s
instead of 5.3) and the renders differ from the first fast rise on, the cycle clock at another phase from there as
with `FreeRevs`. What was judged by ear before is not disturbed: on the limiter the level by tenths of a second is
within 0.5 dB of the render without the rule on all five cars and the bounce is as deep (the Integra 9.7 dB against
9.2 between the 5th and 95th percentile of 20 ms steps, the Silvia 5.8 against 6.0), and the part-throttle holds
keep their level (within 0.1 dB) and their swing (within 0.3 dB). Rendered for listening both ways: the captured
drive with the Integra's and the GTD's sound, whole and as its three busiest stretches cut together. Heard from those renders (2026-12-06): the catch-up was
judged the better, so `RevCatchUp=1` stays the default.

`CrossfadeLevel`, offline: with it off (and `RateTrend` off) every render is the build before's to the last bit
(the regression set, and all six drives for five or six sets: 132 files). The self-check has the gain's rule (two
sources in step come down 3 dB, two half cancelling come up 3, a source alone and unrelated ones are left, never
more than 6 dB either way). Through the synth at steady revs with it on, over 38 sets of six cars: the loops
against the granular at the same revs, and the two at half share against their powers added, both 0.0 dB by each
set's median (within 0.3), where exhaust sets' loops were 1.0 over and the half share 1.5 to 2.3 over. Rev step
by rev step (3,039 of them) the half share is within 0.05 dB of the two apart. What the hold doesn't touch is how
far the loops and the granular are apart themselves between the loops' recorded revs: nine steps in ten within
-3.0 to +2.6 dB on engine sets and -1.6 to +1.7 on exhaust sets, so a set whose sweep is louder than its loops at
some revs still steps up there as the granular comes in (the M5 CS's engine set: 2.3 dB at 4,000 rpm). That is the
recordings' own. The captured drive: the whole is 0.4 to 1.1 dB lower (the level is now
that of the recordings, not their sum in step), by tenths of a second at most 3.2 to 3.9 dB lower; in its steady
pulls the level moves less (sd of 50 ms steps about a half-second trend, exhaust sets: 5th 0.38 to 0.56 dB, now
0.25 to 0.35; the 3rd-gear pulls 0.19 to 0.87, now 0.17 to 0.52). The rev limiter is as it was to a tenth of a dB
on all five cars, level and bounce (the rule stands off there). The part-throttle holds: the Integra's swing at
1,500 rpm 2.9 dB, now 1.5, at 3,000 6.7, now 6.3; the M5 CS 2.8, now 2.3, and 4.3, now 5.0 (one of four a little
worse). Rendered for listening both ways on the captured drive (three sets). Heard from those renders (2026-12-06):
the even level was judged the better, so `CrossfadeLevel=1` stays the default.

The gearbox's level, offline: the four places the read depends on are byte-checked at start, and all 30 of the
mod's byte checks match the game's exe on disk. The part number is the database's (`UpgradeTypes.PartEnum` 31, the
transmission), the table's place is the function's own (it reads the camshaft, part 12, at car + 0x4B28 and the
intake, part 19, at car + 0x4B44), and `AudioObjectCar`'s slot +0x10 is the function both callers hand the record to
(its vtable, by the exe's type names). The synth itself is untouched, so every render is the build before's. That a
group's record is found, and that the number is the gearbox fitted, only the game can say.

The way from a group to its car (twenty-second build), offline: the hook's own bytes and the three places the way
depends on are checked at start (34 checks now, all matching the exe on disk). By the platform's own rules and its
own decoder, run on the exe, the hook's place is taken (past the function's prolog, two whole instructions, nothing
jumps into them), as are the four older instruction hooks that are known to work in game, and one place inside the
prolog is refused as it should be. The wrapper's own code, built whole into a test with made-up cars, finds the
right car for an Engine and an Intake group, passes over cars whose memory is gone or whose audio object is
missing or broken without crashing, takes the car seen last where two lead to one group, refuses a level that
can't be one, lets the cars seen longest ago give way past 128 and finds one again when it drives its audio again,
and falls back to what the older hooks kept. That the way holds in the game, and what the hook costs there, only
the game can say.

`RateTrend`, offline: with the clutch in it does nothing (the standing blips are the same to the last bit with it
on and off), nor on the limiter (level and bounce the same) or in the part-throttle holds. The self-check has the
rule: through ten seconds in gear with a 70-cent shuffle at 2.4 Hz, the granular is in (over half) for 17 parts in
100 of the time at steady revs and 61 in a pull of 300 rpm a second by each block's change, never by the trend;
in a pull of 2,000 rpm a second the trend has it in all but the start (96 in 100). By the Control's formula on the
captured drive the crossings in the steady pulls fall from 9 to 2 (ten seconds in 5th), 5 to 1 (4th) and 6 to 0
(3rd). But in the renders, with the level held, that shows little: the whole level is within 0.04 dB, the level's
movement in the steady pulls is a little less in 4th and 5th (exhaust sets in 4th: 0.28 to 0.51 dB, now 0.16 to
0.30) and mixed in 2nd and 3rd (the Integra's exhaust in 2nd: 0.34, now 0.63), and how much the sound's colour
moves there (third-octave bands in 50 ms steps about their trend, 0.9 to 2.3 dB) changes by under a quarter of a
dB either way: a little less in 4th and 5th on most sets, more in 2nd on three (the Integra's exhaust 1.46, now
1.90). The price shows where a pull starts from steady revs: in the gear drive the foot goes down at
14.8 s and the accelerating sound, louder than the loops on the M5 CS's engine set there (2.3 dB at steady revs), comes in
0.12 s later, the M4 CS's level 3 dB under the steady level for that long where it was 4 over. So the rule is in as a
switch, off by default, rendered both ways for listening (the captured drive for three sets, the gear drive for
two). Heard from those renders (2026-12-06): the sound without it was judged good, so `RateTrend` stays off by
default, a switch to try.

Cinematic mode, offline: with it off every render is the build before's to the last bit (27 files, five cars). With
it on at strength 1, on the listening drive with a tunnel from 8 s to 17 s (the Integra Type R, the M5 CS, the
Mustang GTD and the Silvia on race parts; Engine and Intake groups summed): the idle is 10 to 16 dB louder, a
full-throttle pull 7 to 9 dB, a lift in the tunnel 8 to 10 dB; under 150 Hz the pull is 10 to 13 dB up and the
other bands 6 to 8 dB, the band above 5 kHz no more than the rest (the ceiling adds no fizz); a group's peaks stay
under 0.8 (0.75 to 0.79 against 0.53 to 0.67 without it) and the sum keeps 8 dB or more between its level and its
peaks. The test program's own check (`synth_test cinema`): off, a buffer is not touched; a steady note comes out
14 dB up and a quiet one 18 dB; an overdriven one stays under the ceiling at volumes 0.5, 1 and 2; switching
makes no click and off is the plain sound again; the tunnel's tail a second after the car has gone is 14 dB
louder. Rendered both ways for listening (four cars, the tunnel drive). Heard from those renders (2026-12-06): the
cinematic one was judged to sound right, so the numbers stay as they are. Not heard in the game.

Found while looking for the wobble, both there with and without the lope: at a light throttle (5 to 35%) the
on-throttle and off-throttle loops play together, and where the two recordings are out of step the level sags (the
Camaro 1LE's race exhaust: up to 7 dB down for 0.4 s around 1,450 rpm of the synth's revs in the slow rise), which
`ChangeoverLevel` (above) now evens out; and the 150 ms easing of the revs makes a standing blip from idle to
3,000 rpm peak about 560 rpm short and 0.2 s late, which `FreeRevs` (above) takes care of where the clutch is in
and `RevCatchUp` in gear.

Not checked in game, none of it: the levels by ear against FH6, the camera numbers (the new log line says them), the
Mods page's new rows, `GrainRules` in the game itself (judged by ear from offline renders only), `GearRules` in the game itself (judged by ear from offline renders only), the cam lope (judged good by ear from offline renders at FH6's recorded rate, not heard in the game), the idle at the car's own revs (`IdleRevs`: proven against the recording and judged right by ear from offline renders, not heard in the game), the steady part-throttle level (`ChangeoverLevel`: measured offline and judged better by ear from offline renders, not heard in the game), the quick revs with the clutch in (`FreeRevs`: measured offline and judged better by ear from offline renders, not heard in the game; that a standing car reads as clutch in is from one capture), the revs catching up in gear (`RevCatchUp`: measured offline on one captured drive and judged better by ear from offline renders, not heard in the game), the even level between recordings (`CrossfadeLevel`: measured offline and judged better by ear from offline renders, not heard in the game), the steady choice of recording (`RateTrend`, off by default: measured offline, the sound without it judged good by ear from offline renders, not heard in the game), whether the number read for the gearbox is the gearbox fitted (the read itself was seen in game on 2026-12-06, below), cinematic mode by ear in the game (`Cinematic`, off by default: measured offline and judged right by ear from offline renders; seen running in game on 2026-12-06, below, with no word yet on how it sounded there or whether the game's own mix takes the extra level without distorting), the tunnel's echo in that install (no send to the tunnel's return was found in any of the three cars' events, below), how the throttle reads through a real gear change (the bang's level depends on it), the
new limiter in the game itself (the offline renders were judged right by ear on 2026-12-05), and with the clutch in,
where the game's cuts may come at another rate.

Seen in game, 2026-12-06 (the twentieth build in a test install, platform 2.9.2, ten minutes, three pack cars: a
Furai, a Cayman WTAC and a Mustang GTC; no crash, nothing refused):

- the gearbox's level: the hook went in and every car's level was found, each time by the third way (what the level
  record says); the record's address and the audio object's copy never matched, so a group is handed another copy.
  The Furai read 2 (the engine's 3), the Cayman 3 (3), the Mustang 2 (3). That those are the gearboxes fitted has
  not been confirmed;
- cinematic mode: both rows are on the Mods page, the switch was heard at once and saved to the ini. Before it the
  Cayman's Engine group peaked at 0.09 at idle and 0.36 to 0.42 flat out; with it on, 0.78, and the Mustang's 0.79
  (0.51 at idle): the ceiling of 0.8 holds. The Engine group's render took about 290 microseconds a block against
  230 before. How it sounded there has not been said;
- the tunnel's echo: for all three cars, Engine and Intake, "no send to return 19 in its event, so no tunnel
  reverb for it". So neither the plain echo nor the cinematic one followed tunnels in that run (cinematic mode's
  little echo everywhere still plays). The code that looks for the send is 0.6.0's, unchanged; whether it found the
  send in this install before is not in any log kept.

**The tunnel's send, found another way (twenty-first build, 2026-12-06).** The search took the event's Send DSP
whose return Id is 19, the number the tunnel's reverb bus had in the install it was written in. FMOD gives returns
their numbers as they are made, so the number is the install's, not the game's: taken as the reason for the run
above, not proven. An engine event's master bus has three sends, to returns that follow each other (18, 19, 20 as
found in 0.6.0), the tunnel's in the middle. Now: a send to `TunnelSendReturnId` (19) if there is one; else, with
exactly three sends to three returns that follow each other, the middle one, and the log says so with the whole
list; else nothing, and the log lists every DSP of the event with each send's return and level. The Engine group
also logs the first dozen times its car goes into or out of a tunnel ("in a tunnel (its tunnel send is at 1.00)"),
which is how the rule shows right or wrong in a run.

Seen in game the same day (the twenty-first build in the same install, a Mazda 787B, cinematic mode on, no crash):
the event's sends there go to returns 15, 16 and 17 (DSPs 6, 5 and 3 of 9), so the number is the install's, as
taken; the middle one (16) was picked, read 0.97 to 1.00 for the 14 seconds the car was in a tunnel and 0.16, then
0, after it, so the middle one is the tunnel's. In the tunnel the Engine group peaked at 0.75 to 0.78 and the
Intake group at 0.68 to 0.71: the ceiling holds there too. Asked whether the tunnel sounded right in that run, the
answer was yes, so cinematic mode's tunnel stays as it is (the plain echo, with the mode off, was not tried). The
same run showed
a gap in the gearbox's level: for the first car after the game's start it "wasn't found" (the hook went in at
18:30:38, the car's sound was made at 18:30:53 and its record, 3 3 3 -1 -1 3 -1 3 1 0, was read by the probe),
most likely because the game had filled that car's record before the hook was there; the whine then goes by the
engine's level as before. Answered in the twenty-second build, below.

**Cinematic mode's tunnel against a recording (twenty-first build).** A 28 second recording of FH2 on PC, a car
through a mainland tunnel with the game's own reverb at full effect, given as what cinematic mode should sound
like. Measured (mid and side of its stereo sound): in the open the side is 30 dB under the mid, in the tunnel
0.2 to 1.7 dB under it up to 2.5 kHz, so nearly all of what is heard there is reverb, spread wide, the car itself
8 to 11 dB under it; the level rises 6 dB going in, over about 0.8 s; the side falls 60 dB in 4 to 5 s after the
exit; the reverb has little above 5 kHz. Cinematic mode's tail was 4.2 s already and its damping 4.5 kHz. Its echo
is now 2.5 times the plain one (was 1.6), about 10 dB over the car before the compressor. The rise going in comes
out at 2 to 4 dB on a group (3 to 5 on the car's sum): a lift after the compressor was tried (+3 dB in the tunnel
gave 5 to 6 dB) and not kept, since the echo was then pressed against the ceiling (the level only 5.4 dB under the
peaks, 7.2 without it; the recording has 10.4). What it can't have from where it plays is the width: the group's
sound is one channel there. Renders redone for listening; with it off they are still the same to the last bit.

**The gearbox's level for a car that was there first (twenty-second build, 2026-12-06).** In the run where the
first car's level wasn't found, the game had been going for 86 seconds before the platform could put hooks in
(18:29:11 to 18:30:37); in the run before it, where the first car's was found, 24 (17:29:21 to 17:29:45). So the
first car's level record was filled with no hook there to see it: still a reading, but with the two start times
behind it. The fix is a way that doesn't depend on when the record is filled.

Looking for one showed why the first two of the three ways never matched. What a car keeps at +0x4DE0 isn't the
audio object its sound groups belong to but a go-between, which queues every call for the audio thread
(game+0x14100B7E0 and its neighbours; vtable game+0x2E732F8). The audio object itself (vtable game+0x2E73278) is at
the go-between's +0x18. It copies the level record to itself at +0x1F0, makes its three groups when its sound bank
is in (game+0x141012670), keeps them at +0x50, +0x60 and +0x70 and gives each that copy. So a group is never
handed the record that was filled, and the second way compared against the go-between: neither could match. The
second now compares against the audio object itself; the first is gone.

The new way: a hook where each car drives its audio, every frame (game+0xF7CC30, inside game+0xF7CC00(car, dt),
once the car is known to have an audio object; rcx is the car), keeps the cars it sees: 128 places, the one seen
longest ago giving way. When an Engine group's synth is made, the car whose go-between's audio object keeps that
group is its car, and the gearbox's level is read from it there and then. The log says "read from the car this
sound belongs to". A car that was there before the wrapper is seen from its next frame. Where two cars lead to one
group (the memory of a car that is gone can still say so) the one seen last is taken. What the older hooks kept is
what's left to go by, and the log says which was used; where nothing is found it says how many cars were known.
Per car and frame the hook does no more than find the car in that list and note the time. If the game's code
doesn't match at the hook or at any of the three places, the hook is left out and the older way stands alone, with
a line in the log.

**Guarded reads that weren't.** The wrapper's `read()` wraps a read of game memory in `__try` and `__except`.
This compiler takes a plain read for something that can't fail and leaves the handler out: seen in the code it
makes for the same function with the same flags, and a test program built the same way dies on an unreadable
address, optimised or not. That is what 0.1.7's crash on a read of 0x38 was. So `read()` guards nothing; it has
only ever been used on memory that was there, and it is left as it is. The list of cars can hold cars that are
gone, so its reads go through a new `peek()`, which has Windows copy the memory (`ReadProcessMemory` on the game
itself) and fails cleanly on an address that isn't there. It costs a system call, so it is used where a synth is
made and where a level record is filled, never every frame.

The twenty-second build was put in the test install on 2026-12-06 at 19:28.

Seen in game the same evening (that install, platform 2.9.2, nine sessions from 20:51 to 22:45, five of them with
pack cars; no crash report, nothing refused):

- the hook went in every time ("hooked instruction game+0xF7CC30 (car's audio update)", "enabled 6 hooks");
- 117 Engine synths were made, for eleven pack cars' sounds. 115 logged "read from the car this sound belongs to"
  and 2 "kept from when the car's level record was filled, by its audio object"; none "wasn't found". So the
  pointers lead where the game's code says, and the second of the older ways, which never matched before it was
  pointed at the audio object itself, matches now;
- the first car of each of the five sessions was answered from the car, 9 to 20 seconds after the hooks went in.
  The game took 12 to 37 seconds to be ready for hooks, never the 86 of the run that missed, so that the older
  way alone would have missed again was not shown; the new way doesn't wait on it either way;
- the two answers from the older way came in a burst: one car in the garage, its sound rebuilt up to several times
  a second while parts were changed (98 synths in fourteen minutes, 63 of them in one minute). Most likely the new
  car had not driven its audio once when its synth was made. The level was the same as the rebuilds around it;
- in that burst the same car read 0 with the engine at 1, then 0 with the engine at 3, then 2, then 3: the number
  moves the way a gearbox being fitted would. Elsewhere: the 787B 3 (engine 3), the Cayman 3 (3), the Furai 2 (3),
  the M4 GT3 3 (3), the Silvia WTAC 3 (3), the '92 RX-7 0 (0), the Integra 0 (1), the 750iL 0 (1), the Camaro
  0 (1) and the Mustang GTC 0 (2), which read 2 (3) in the earlier run, so that car was not set up the same;
- render cost, Engine and Intake reports together: 110 to 190 microseconds a block on average over a session, the
  worst block 1.3 ms. As before. What the new hook costs each frame is not in any log; asked whether the game ran
  as smoothly as before, the answer was "Yes, same as before".

Logs: the drop's `logs\TGTT-20261206-224508` (the last session's `platform.log`, and all nine in `platform-logs`).

**A car that isn't the player's (twenty-third build, 2026-12-06; `OtherCarsMix`, on).** Till now every car with an
FH6 sound was mixed like the player's car seen from the chase camera: the wrapper had no way to tell them apart.
The game has one. Where a car's sound record is filled (game+0xF7CF90(car, record)) the car is looked up among the
players' cameras (game+0xF9E970). Byte +0x16B of the record is 1 if it was found (game+0xF7CFFD: `test rax,rax;
setne cl; mov [r15+0x16B],cl`), and the camera's view goes to +0x178, 0 for a car nobody drives from. Each group's
update copies the byte to the group's +0x74 as an int (game+0x1026C45) and sends it to its event as the parameter
`Focus` (game+0x1016BA1; the names of the base group's parameters are in order at game+0x100C360: EngineRPM,
Throttle, ThrottleDelta, PosTorque, NegTorque, Boost, Doppler, ClutchPosition, View, Focus, MaxAudibleOverride). So
+0x74 is 1 on the player's car and 0 on a Drivatar's or another player's, and the wrapper reads it with the group's
other fields: no new hook, three byte checks (the three places above). If one doesn't match, every car is mixed
like the player's as before and the log says so.

What such a car gets is FH6's own: `GS_ModularCar.bank` has a second set of events for a car that isn't the
player's (the wrapper `04506297`, its engine `9cbab2ad` and exhaust `13a529b4`; nested in them the turbo's blow-off
`16d4e8f8`, the centrifugal one `912ed8fc`, the gear change `5b5b5740`, the overrun `a84004c6`, the gear lever
`7247ed08` and the cooling `8b8de791`). Read the same way as the player's, in dB:

| Part | A car that isn't the player's | The player's, chase camera |
|---|---|---|
| Engine, intake, exhaust sets | 0: no throttle or camera curve, no cam lope, no compressor | engine side -2 (throttle shut) to +1; exhaust +6 at idle, +3 on engine braking; the whole car +3 up to 1,500 rpm |
| Turbo set | -3, -1, +1, +3 by level; -42 to 0 by throttle; 0 to -15 as boost goes from 0.7 to 1 | -18, -18, -15, -12; -42 to 0 by throttle |
| Turbo blow-off | -12, then -3, -1, +1, +3 by level | -12, then -9, -9, 0, +3 |
| Positive-displacement supercharger | -1, -3 to 0 by level, -12 | the same |
| Centrifugal supercharger | -3 to 0 by level, -6; its blow-off the same on -12 | -3 to 0, -6, and 0 to -15 by boost |
| Gearbox whine | -6 | -14, -14, -10, -3 by level, +2 |
| Backfire | +7, then -1 to +2 by exhaust level | -1 to +2 |
| Upshift | the gear crack alone: -42 at 3,000 rpm to -27 from 5,000, and by throttle | the crack -9 from 5,000 rpm, and a backfire with it |
| Overrun pops | as the player's (the event is the same but for its id) | |
| Gear lever | its outside sound at -9 | not played outside the cockpit |

`fh6::Mix::of_other` gives those, `Mix::toward` eases from one mix to the other over a fifth of a second when a car
changes hands (a replay or a change of car), and the exhaust's compressor fades with it. Not taken over:

- the events' master bus: quieter by how fast the car passes (-14 dB at 10 to -10 at 50), by distance (+3 at 10 m,
  -2 from 15 m), an equaliser by distance and direction. That is FH6 placing the car, and FH2's own event places a
  car already (it is what `Focus` is sent to); both would be twice. Whether FH2's event turns another's car down
  enough beside the player's is for the ear;
- the limiter's recordings, which FH6 lets be heard on other cars: they stay unheard on every car, with the rev
  limiter as the engine's own sound (`LimiterMode`);
- the anti-lag sound and the cooling ticks, which aren't done for the player's car either.

Offline: the unit checks for every level in the table, the mix as a whole and the half-way mix (`synth_test mix`);
the three byte checks against the exe (37 checks, none off); six cars in seven set-ups over three drives (20
renders, 121 files) with `other=0` are the build before's to the last bit; with `other=1`, each part against the
same render as the player's car:

- the turbo 15 dB up at stock and race level and 17 at street, less at full boost (the fade); 14.5 to 16.5 on a
  light throttle;
- its blow-off 5 to 10 up at stock and street level, within 2 at race;
- the gearbox whine 5 to 6 up on a street gearbox, 5 down on a race one;
- the exhaust 8 to 9 down at idle and 2 to 3 down on the overrun, the same on the throttle; the engine 1 down on
  the throttle and 5 to 6 up off it; the intake 1 down;
- no upshift bang (0 against 2 to 12 a drive), the same backfires and gear cracks counted.

Not checked in game: that `Focus` reads 1 for the player's car in every camera and 0 for a Drivatar's (the log has
a line each time a car changes hands, 20 a car at most), and how a field of such cars sounds. The build's first
run (the test install, 2026-12-07, nine minutes, one start) showed only that it starts cleanly: six hooks in, the
three checks matched, the row on the Mods page, no crash report. No car with an FH6 sound was heard in it, so no
synth was made and no Focus line written (the drop's `logs\TGTT-20261207-091611`).

**FH6's low cut (twenty-fourth build, 2026-12-07; `LowCut`, 1 by default; "FH6's low cut" on the Mods page).** The
wrapper plays the loops FH6 plays, but FH6 doesn't let them out as they are: everything goes through its master
mixer first, and that takes the bottom off. FH2's mixer does something else to the bottom. So the low end of an
FH6 sound in FH2 was neither game's.

FH6's side, measured. In a recording of FH6 (2026-12-06, an Integra with its stock exhaust idling at 791 to
808 rpm) each harmonic of the firing rate was set against the same harmonic of the loop FH6 plays there:

| | 26.5 Hz (the firing rate) | 53 Hz | 80 Hz |
|---|---|---|---|
| Recording against the loop, three idle stretches | -30, -34, -27 dB | -3, -4, -1 | -1 |

It isn't the capture: the same tool's recordings of FH2 keep a 40 Hz tone as their strongest. And it is in FH6's
`MasterBank.bank`: the player's car's group `ff20c7a3` runs through `32d81cc1` (a multiband equaliser with a 12 dB
high-pass at 20 Hz, Q 0.707) and the master group `cb988ff4` (a 48 dB high-pass at 20 Hz, Q 0.34) to the master
bus. Those filters as written would take 30 dB at 26.5 Hz, which fits, but 12 at 53 Hz and 6 at 80, which doesn't,
so the recording is followed and the bank only gives the slope: four equal 12 dB sections, corner 38.75 Hz, Q 0.74,
which is -28.6 dB at 26.5 Hz, -3.1 at 53, -0.2 at 80 and never more than +0.13 above that (near 130 Hz).

FH2's side, read. A car's engine bank in FH2 names the group `ead1b420` of FH2's `MasterBank.bank`, and that
group's parent `a8942b15` holds an "FMOD Highpass Simple" at 80 Hz, named nowhere but on its bus and in its own
definition (no snapshot or controller moves it). By FMOD's description that is one 6 dB an octave section: 10 dB
down at 26.5 Hz, 5.2 at 53, 3 at 80, 1 at 160. The wrapper's sound goes out through it like the FH2 sound it
replaces. So until now, against FH6: the rumble at the firing rate of an idling four-cylinder some 20 dB over, and
the bass from 50 to 110 Hz 2 to 3 dB under.

What the wrapper does (`fh6::LowCut`, on each group's sound after the tunnel's reverb and, from the twenty-fifth
build, before cinematic mode (below); on the gear lever and the cabin's two channels too; the FH2 sound underneath
isn't touched):

| `LowCut` | As the wrapper makes it | After FH2's filter |
|---|---|---|
| 1 (the default) | FH6's cut with FH2's section taken back out: -18.5 dB at 26.5 Hz, +2.1 at 53, +2.9 at its most (68 Hz), +2.8 at 80, +1.1 at 160, 0 from 1 kHz | FH6's cut: -28.6, -3.1, -0.2 |
| 2 | FH6's cut alone: -28.6, -3.1, -0.2 | -38.6 at 26.5 Hz, -8.3 at 53, -3.2 at 80: thinner than FH6 |
| 0 | nothing, as before | -10, -5.2, -3: FH2's filter alone |

Taking FH2's section out costs nothing extra: one of the four sections has its second zero at 80 Hz instead of at
nothing (`(s^2 + c s)` over the same poles), so mode 1 followed by a 6 dB high-pass at 80 Hz is mode 2 exactly. The
row on the Mods page switches between 0 and whichever of 1 and 2 the ini has; the change fades over 80 ms.

Offline: the unit checks (`synth_test mix`: the formula's numbers; tones at 20, 26.5, 40, 53, 80, 160 and 1,000 Hz
through each mode come out at the formula's level within 0.05 dB; mode 1 and then a filter like FH2's is mode 2
within 0.05 dB; off changes not a sample; switched off, the sound is whole again within 85 ms; a silence after
sound settles to nothing); the byte checks against the exe (37 checks, none off); and renders:

- six cars in seven set-ups over three drives (20 renders, 121 files) with `lowcut=0` are the build before's to the
  last bit;
- with the cut on, either way, each part's own sound is the same to the last bit (168 files): only the two groups'
  finished sounds are filtered;
- the recorded car idling as in FH6's recording (stock, 782 rpm against FH6's 791 to 808), each harmonic of the
  firing rate against the third (80 Hz), in dB:

  | | 26 Hz | 53 Hz |
  |---|---|---|
  | FH6's recording, three idle stretches | -36, -40, -35 | -8, -8, -6 |
  | The wrapper's sound through a filter like FH2's, the cut off (till now) | -15 | -7 |
  | `LowCut=1` through it | -37 | -8 |
  | `LowCut=2` through it | -44 | -10 |

- whole drives, as they would leave FH2's filter: with `LowCut=1` the engine group is 0.4 to 0.75 dB up overall and
  the intake group 0.3 to 0.8 (the fuller bass), with `LowCut=2` both within 0.1; the share of the engine group's
  power under 45 Hz falls by 2 to 9 dB with 1 (least on the V8s, whose firing rate at idle is above the cut) and by
  6 to 16 with 2;
- peaks: a filter turns a waveform's peaks about, FH2's own included. As they would leave FH2's filter the engine
  group's peaks are 0.1 to 2.6 dB over the cut-off's with `LowCut=1` (0.9 on average; the highest of these drives
  -0.7 dBFS, a race Silvia on the real drive, against -2.5). As the wrapper makes it the highest is -0.7 dBFS
  too (-2.1 with the cut off). With cinematic mode at full strength, which is loud by design and holds its own
  peaks, the cut after it lets one through: +2.2 dBFS as the wrapper makes it (-2.8 with the cut off), -0.6 as it
  would leave FH2's filter (-1.7).

Taken as read, not known: that FH2's "Highpass Simple" is one 6 dB section and sits in the path of the sound the
wrapper plays. If it is steeper, or not in the path, `LowCut=1` leaves the bass from 50 to 110 Hz 2 to 3 dB over
FH6's, and `LowCut=2` is the one to use. A capture of the Integra (stock exhaust) idling in FH2 would measure
FH2's side the way FH6's was measured. Not taken over from FH6's master mixer: its two saturators, its compressor
(-21 dB, 2.3:1) and its small equaliser steps (120 Hz -1.5 in all, 8 kHz +2 in all).

In game (2026-12-07, 13:02 to 13:26, the twenty-fourth build; a 787B with race parts for ten minutes in the chase
cameras, five tunnels): a clean start (six hooks, "FH6's low cut on (LowCut=1)"), no crash, a block rendered in
0.9 ms at worst. Cinematic mode was on throughout and no switch was changed, so the cut was not heard on its own
and FH2's filter was not captured: both still open. The twenty-third build's question was answered for the
player's car: Focus read 1 in the two chase cameras; no other car with an FH6 sound came by.

**The low cut before cinematic mode (twenty-fifth build, 2026-12-07).** That run showed what the offline peak
above had hinted at: with cinematic mode on, the engine group left the wrapper with peaks up to 1.41 (ten status
lines of 105 over 1.0, most of them in tunnels), where the same car with cinematic mode on peaked at 0.78 before
the cut (run of 2026-12-06). Cinematic mode ends in a ceiling at 0.8, and the cut came after it: a filter turns a
waveform's peaks about, and one pressed flat against a ceiling most of all. So the cut now comes before cinematic
mode (after the tunnel's reverb), and the gear lever, which joins after cinematic mode, goes through a cut of its
own (`SynthInst::lc_lev`) before it is added. With cinematic mode off the order of the two makes no difference.

Offline (`synth_test car` with `lcorder=1` renders the twenty-fourth build's order): without cinematic mode, seven
set-ups of five cars on the real drive are the twenty-fourth build's to the last bit (43 files). With cinematic
mode at full strength and a tunnel from 5 s to 15 s, five cars, the engine group's highest peak:

| | As the wrapper makes it | After a filter like FH2's |
|---|---|---|
| The cut off | 0.79 to 0.80 | 0.94 to 1.23 |
| `LowCut=1`, before cinematic mode (this build) | 0.79 to 0.80 | 1.01 to 1.15 |
| `LowCut=1`, after it (the twenty-fourth build) | 1.45 to 2.02 (the 787B 1.45; 1.41 in game) | 1.29 to 1.56 |
| `LowCut=2`, before | 0.79 to 0.80 | 0.91 to 1.18 |
| `LowCut=2`, after | 1.29 to 1.56 | 1.25 to 1.54 |

The intake group the same way: 0.70 to 0.76 before, up to 1.21 after. Levels move by 0.5 dB at most. The unit
checks and the byte checks pass. Not rendered offline: the gear lever through its own cut (the test's sums have no
lever). Installed in the test install on 2026-12-07 13:49; not run yet.

**The rest of FH6's mixer: looked at, not built (2026-12-07).** After the low cut, FH6's mixer still has a
distortion (0.25) on the cars' bus, two `Turn10Saturator`s, two small equaliser steps and a compressor on the way
out. None of it goes into the wrapper, for these reasons:

- FH2's exe has the same effects, so how they work is read, not guessed: FMOD's distortion is
  `(1 + k) x / (1 + k |x|)`, `k = 2 level / (1 - level)` (game+0x19F55F0: at 0.25, quiet sound 4.4 dB up and
  full-scale peaks as they are), and the saturator is a soft clip above its "Saturation" number after an "Input
  Gain" (game+0x20FE30). Together with the compressor they squeeze loud against quiet;
- FH2's own mixer already does that to every car, harder: the effect after the 80 Hz high-pass on the cars' bus
  is a compressor at -27 dB, 4:1, 20 and 200 ms, with 7.5 dB of make-up. The wrapper's sound goes through it.
  (It is also what the twenty-fourth build's peaks over full scale ran into in game.) Two squeezes would be one
  too many, and how loud a car reaches FH6's bus isn't known;
- the equaliser steps (120 Hz -1.5 dB, 8 kHz +2 dB in all) are small, and the same band list has a low-pass
  whose reading would undo the top one. The recording can't tell: its points under 220 Hz scatter by several dB.

Measured on the way, and open: at idle FH6's recording is about 5 dB stronger from 500 Hz up than the wrapper's
render of the same idle (against 100 to 250 Hz; three stretches agree within 1 dB above 800 Hz), and it is the
car, not the world around it (left and right are coherent in every band). FH6's chain at idle level changes
nothing in the spectrum; the equaliser steps would give 1 to 3 dB of it; the rest fits the engine-bay recording
some 8 dB louder against the exhaust than the event's levels give it, and nothing in the event says so (no curve
on the Engine instrument's track; the idle's +6 dB is on the Exhaust instrument's). The recording stops at
1,425 rpm, so FH6's level against revs can't be read from it either. Scripts: `_scratch\sound-nail\fh6mix`.

**A second FH6 recording: level and tone against revs (2026-12-08).** The same Integra, stock, standing in the
chase camera: idle, revs held at about 2,100, 3,900, 5,900 and 7,700 rpm, the limiter (8,600 to 8,660), then down
through 4,100 and 2,200 to idle (55 s, AAC from the capture tool). The revs come from the firing frequency (four
cylinders: rpm = 30 x Hz), checked against the rev counter read off every video frame (median 9 rpm apart). The
wrapper rendered the same revs block for block, standing as FH2 reports it (clutch in), with the held throttle at
0 to 1, since the throttle the player held isn't known: the rises were gentle (about 1,000 rpm a second, where a
floored free engine in FH2's capture rises up to 20,000), so it was light throughout.

- **Off the throttle the level follows FH6.** On the falls (throttle certainly shut), against each one's own idle,
  FH6 minus the wrapper: -0.9, -1.1, -1.6, +0.1, +1.5, +0.7 and -1.3 dB from 1,300 to 7,600 rpm. Nothing to change.
- **Just above idle FH6 drops further:** -2.8 and -2.2 dB at 800 to 1,300 rpm (the first recording: -0.4 to -2
  at 900 to 1,400). FH6's idle stands out a little more. The idle's +6 dB fades by the bank's curve shape -0.562,
  and the wrapper's reading of shapes is a guess (a power curve); a steeper fade would fit, but this is the only
  measure of it, so it stays as it is.
- **On the throttle the level can't be judged:** it moves with the throttle by as much as the differences. The tone
  fits best with the held throttle about 0.2 up to 5,900 rpm and 0.5 at 7,700; there the wrapper is within 2 to
  3 dB of FH6, except at about 2,100 (5 dB louder against idle; at throttle 0 it would be 1 dB away).
- **The brightness is in both recordings and at every speed:** against the strongest harmonics FH6 is 2 to 4 dB
  stronger from 500 Hz up (idle about 3 to 5). Two equalisers the wrapper doesn't copy account for most of it: one
  in the player's car event itself, on the exhaust group (`061717bd`: 1 kHz +0.5 dB, Q 0.6; high shelf 4.5 kHz
  +1.5 dB; its two low-passes are at about 22 kHz unless the exhaust is occluded or under water), and the master
  bank's two steps (120 Hz -1.5, 8 kHz +2 in all). Applied to the render, the gap averaged over eight stretches goes
  from +2.4 to +1.4 dB (500 Hz to 4 kHz) and from +2.8 to +0.5 dB (5 kHz up). Not built: the master bank's band
  list also has a 22 kHz low-pass at Q 0.1 which, read by the usual formula, would take about 2 dB at 8 kHz back.
- At the limiter FH6 is 8 to 12 dB brighter above 1.25 kHz, but its throttle there isn't known either.

Scripts and results: `_scratch\sound-nail\fh6rec` (`trace2.py`, `holds.py`, `needle.py`, renders in `r2`) and
`_scratch\sound-nail\fh6mix` (`hold2.py`, `hold2b.py`, `fall2.py`, `tilt2.py`, each with its `.out`).

**FH6's equalisers (twenty-sixth build, 2026-12-08; `Fh6Eq`, on by default, a row on the Mods page).** The two
above, built in (`fh6::Fh6Eq`, the usual RBJ biquads, faded over 80 ms when switched):

- FH6's master steps (120 Hz -0.5 and -1 dB at Q 1, two high shelves at 8 kHz of +1 dB each: 1 dB up at 8 kHz,
  nearly 2 at the top) where the low cut is: on each group's sound after the tunnel and before cinematic mode, and
  on the cabin's two sides and the gear lever on their own. Every car, as FH6's master is everything's. The 22 kHz
  low-pass at Q 0.1 in the same band list is left out (above);
- the exhaust's (1 kHz +0.5 dB at Q 0.6, a high shelf at 4.5 kHz of +1.5 dB) on the Exhaust set, after its
  compressor as in FH6, on the player's car with FH6's mix on. FH6's event for other cars has none. FH6's backfires,
  pops, bang and limiter sounds sit under the same equaliser there; here they come from the engine's voice and go
  without it.

Checked offline (`synth_test`, `_scratch\sound-nail\run26.sh`, `fh6mix\eq26.py`): `mix: ok` with new checks of both
responses and of a tone through each; `cinema: ok`; byte checks 37, 0 mismatches. With `eq=0` the real drive's seven
set-ups are the twenty-fifth build's to the last bit (43 files). With it on only the six exhaust parts change among
the parts, and on another car's (`other=1`) the exhaust is untouched. Cinematic mode at full with a tunnel, five
cars: the highest peaks 0.789 to 0.799 (0.790 to 0.799 before), levels 0.1 to 0.4 dB lower. Against the second FH6
recording, the build's own render of its drive (the groups as the mod makes them, low cut on): FH6's extra strength
over eight stretches from +3.4 to +2.4 dB at 500 Hz to 4 kHz and from +3.8 to +1.5 dB from 5 kHz up (the low cut's
lift in the bands the stretches are matched on makes these read about 1 dB higher than the parts alone above).
Installed in the test install on 2026-12-08 19:55; not heard yet.

**A third FH6 recording: full throttle through the gears (2026-12-08 19:47).** The Integra from idle, full throttle
through 1st to 5th (an automatic's upshifts at about 8,010 rpm), 5th to about 7,100 rpm at 136 mph, the chase
camera, at night on a motorway. Revs from the firing frequency, guided by the rev counter (which reads as the second
clip's: about 39 rpm a degree); gears counted from the falls in revs. The drive given the wrapper is as FH2 reports
one (its own capture): full throttle in gear with load 0.9, each upshift 150 ms with the throttle shut, the clutch in
and engine braking.

- **Full throttle against idle: FH6 +9.5 dB, the wrapper +10.0** (stock sound, as the car is taken to be: rendering
  the upgraded sound levels gives +1 to +3 or +12.4). This settles what the second recording couldn't.
- **But FH6's level is flat with revs at full throttle** (+8.8 to +9.5 dB from 5,000 to 8,000 rpm), the wrapper's
  isn't: 3 to 5 dB under FH6 at 5,000 to 6,000 rpm (after the launch and the shifts into 2nd and 3rd), 1 to 2 dB
  over from 6,400 up. Not the after-shift volume rule (`gear=0` changes nothing). And at a steady full throttle the
  wrapper's level wavers twice as much: 0.2 s levels vary by 0.6 to 0.8 dB (range 3 to 4) against FH6's 0.3 to 0.4
  (range 1.6 to 1.8). FH6's mixer squeezes loud against quiet and so does FH2's own compressor on the cars' bus,
  which these renders leave out; how much of either difference is left in game only a recording of FH2 can say.
- **Upshifts:** FH6 dips 4 to 6 dB for about 0.3 s at each; the wrapper, on the drive above, hardly at all. FH6's
  automatic may take longer over a shift than FH2's 150 ms, so this is open too.
- **Brightness:** at full throttle FH6 is 6 to 8 dB stronger from 500 Hz up (with the equalisers: +7.2 dB at 500 Hz
  to 4 kHz, +5.4 from 5 kHz, mean of the five gears), and its idle here is about 3 dB brighter than in the second
  recording (+5.9 and +5.3 against the wrapper). The same car and build on both sides, so something in FH6 differs
  between the two clips (the camera, the tune, or the place): not settled.

Scripts: `_scratch\sound-nail\fh6rec` (`trace3.py`, `cal3.py`, `drive3.csv`, renders in `r3`), `fh6mix\pull3.py`
(`pull3.out`).

**The same run recorded in FH2 (2026-12-08 20:24, the test install, the twenty-sixth build, Cinematic off).** The
Integra from idle through 1st to 5th at full throttle, the chase camera, the radio off. Logs in the test drop
(`logs\TGTT-20261208-202546`): the equalisers and the low cut on, no faults, the loudest block 0.75, the slowest
1.8 ms. Revs from the firing frequency (a smoothest-path search), which runs at 0.95 of the revs SynthWrapper logs
(the car's RPM scalar; the log is 2.5 s behind the recording's clock). FH2's Integra shifts at about 9,050 rpm
(8,600 by the sound), FH6's at 8,010.

- **The level is flat with revs in game, as in FH6:** +7.2 to +8.2 dB over idle from 5,600 to 8,700 rpm (FH6 +9.1
  to +9.5). The 5 dB swing in the renders isn't heard: FH2's own compressor on the cars' bus takes it out. The
  rise from idle is about 1.5 dB short of FH6's (+7.7 against +9.1 over the run).
- **As steady as FH6:** 0.2 s levels on a long stretch in one gear vary by 0.27 dB around their trend (FH6 0.33;
  the render 0.81). Nothing to fix there.
- **Upshifts dip half as much:** 2.6 to 2.9 dB for about 0.2 s, where FH6 dips 5.3 to 5.7 for about 0.5 s, from
  the moment the revs fall.
- **Duller than this FH6 clip:** 4 to 6 dB from 500 Hz to 4 kHz at full throttle, 3 to 4 from 5 kHz, 4 at idle.
  This FH6 clip's idle was 3 dB brighter than the second clip's, so against that one the gap would be 1 to 3 dB.
- **The same tune in both games.** Both cars were stock. The game's level record for the car says intake 0,
  camshaft 1, exhaust 1, and so does FH6's own database for the stock Integra (engine 122: camshaft and exhaust
  stock at level 1, intake at 0; a stock part above level 0 is common in both games, about two in three FH6
  camshafts). A render with those levels (`synth_test car ... level=1 intake=0 trans=0`, the options `exh=` and
  `intake=` new in the test tool) comes out within 0.1 dB of the earlier stock render in every figure above: the
  Integra's sets are the same at levels 0 and 1 for these parts. So the tone gap is real, not the tune. (A render
  with the intake at level 1 as well rises 2 dB more from idle: that one was the wrong tune.)

Scripts: `fh6rec\trace_fh2.py` (`trace_fh2.npy`), `fh6mix\pull_fh2.py` (`pull_fh2.out`), renders `fh6rec\r3\d3-game`.

**What the tone gap is (2026-12-08).**
- **Not the road or the wind.** Over 65 half-second windows at full throttle, FH6's third clip is 7 to 9 dB over the
  render from 500 Hz to 8 kHz at every speed from 53 to 134 mph. At the same revs in 2nd to 5th it changes by under
  1 dB. Nor does it follow the revs (`fh6mix\tone_speed.py`).
- **FH6's clips differ in their bass, not their treble.** At idle, in absolute terms, the second and third clips are
  within 1 dB of each other from 500 Hz to 16 kHz. The third has 2 to 5 dB less from 80 to 200 Hz. Every tone figure
  so far matched levels on the engine's strongest harmonics (the bass at idle), so less bass read as more treble.
- **FH2 against FH6 in absolute terms** (both recorded the same way; the bass sits within about 2 dB, so the volumes
  look comparable): FH2 is about 3.5 dB lower from 500 Hz to 8 kHz, both at idle and at full throttle. From idle to
  full throttle each band rises by the same amount in both games, within about 2 dB.
- So the gap is one fixed balance: against the rest, FH2's sound below about 300 Hz is about 5 dB stronger than in
  the third FH6 clip, and about 2.5 dB stronger than in the second. Why FH6's own bass moved between its clips isn't
  known. One candidate is the camera: FH6's mix turns the exhaust and engine groups down by 9 dB at View 3 but leaves
  the intake as it is, so which camera FH6 counts as View 3 moves the balance by several dB. Which camera each clip
  used hasn't been confirmed. (Later the same day: all three used the same chase camera, so that isn't it.)

**The low cut off by default (twenty-seventh build, 2026-12-08; `LowCut=0`).** The mod's own render of the FH2 run
(`fh6rec\drive_fh2.csv`, from the recording's revs at 1/0.95, the gears and the shifts; its firing frequency equals
the recording's, 265.1 Hz in 4th) set against the recording gives FH2's own mixer per band, at idle where every band
has the engine's harmonics in it. FH2's mixer is flat within 1 dB from 100 Hz to 8 kHz, and below that cuts 1 dB at
80 Hz, 4 at 50, 8 at 40, 17 at 31.5 and 32 at 25. That is within about 2 dB of FH6's own cut (the fitted 48 dB an
octave at 38.75 Hz) from 25 Hz up, and far steeper than the one 6 dB an octave section at 80 Hz read from FH2's
bank, which `LowCut=1` was built to undo. So `LowCut=1` took the bottom off twice (22 dB too little at 25 Hz) and
lifted the bass 1 to 2 dB over FH6's from 80 to 125 Hz. Taking the low cut's own response back out of the recording
(`fh6mix\lowcut_fh2.py`): the bass (63 to 250 Hz) over the rest (500 Hz to 4 kHz) against FH6 goes from +2.2 to +0.5
dB with the second FH6 clip and from +3.7 to +2.0 with the third. The default is now 0 (in the code, the ini and the
readmes); 1 and 2 are kept, and the Mods row still switches. Only the default and the words change: mix and cinema
checks pass, 37 byte checks match, no warnings. Not heard.

**Cinematic mode kept under full scale (twenty-eighth build, 2026-12-09).** Heard in game: cinematic mode "blows out
the sound a lot making it peak out". Its soft ceiling is each group's sound's, at 0.8 of the volume, and a car's
Engine and Intake groups play together: in game (2026-12-06) they peaked at 0.78 and 0.71 at once, so the pair
reached about 1.5 before FH2's mixer, which then pressed it down. Its 12 dB of make-up also made a full throttle
pull 7.5 dB louder (the quietest fifth 9 to 10 dB). `fh6::Cinema` now has a ceiling of 0.45 a group (the pair can't
pass 0.9 even pressed flat) and 9 dB of make-up; the shelf, the bite, the compressor, the tunnel and the one-shots'
lifts are unchanged. Chosen from twelve trials (ceiling 0.8, 0.5, 0.45, 0.4 against make-up 12, 9, 6 dB; new
`synth_test car` options `cceil=` and `cmake=`) on the Integra's pull through the gears (`fh6rec\drive3.csv`) and a
787B on the same pull: the pair peaks at 0.67 and 0.62 (was 1.06, 21 samples over full scale, and 0.94), under the
0.72 of the loudest cars without it; the loudest tenth of the pull is 4.2 and 4.6 dB over cinematic mode off, the
quietest fifth 6.1 and 6.5; a group is within a quarter of its ceiling 0.5 % of the time on the Integra, never on
the 787B. 0.5 and 9 dB was as good on these two cars but lets a pressed-flat pair reach 1.0. With cinematic mode off
the renders are the same to the last bit; with the new defaults they equal the 0.45 and 9 dB trial's. Mix and cinema
checks pass (a steady note 10.9 dB up, a quiet one 14.8, peaks under the ceiling at volumes 0.5, 1 and 2), 37 byte
checks match, no warnings. Not heard in game.

**Cinematic mode's ceiling a limiter (twenty-ninth build, 2026-12-09).** The twenty-eighth build in game (an Aventador SVJ and a Carrera GT, cinematic mode and the low cut on): "still seem to be clipping on some cars". No group passed its ceiling in the logs (0.449 at most), so nothing over full scale left the mod. But the ceiling was a tanh, which bends the whole wave (half way to the ceiling 8 % under a straight line), so every car had a layer of grit, most of all a loud one. Measured as what is left of the difference from the same sound with no ceiling once a level per 2 ms is taken out: 24 to 26 dB under the sound on an Integra, a 787B and a Carrera GT, 19 dB on an SVJ whose sound is over the ceiling 5 % of the time. `fh6::Cinema` now ends in a limiter: the wave goes through straight and only its level is turned down, at once when a peak would pass the ceiling, held 50 ms (an idling engine's firing pulses are 20 to 40 ms apart) and let go over 150 ms; nothing can pass the ceiling. The same measure: 40 to 41 dB under on all four. Without the tanh rounding them the pair's peaks rose (0.80 to 0.89 at 0.45), so the ceiling is now 0.4 a group (the pair can't pass 0.8): on the pulls the pair peaks at 0.72 to 0.80, the loudness within 0.4 dB of the twenty-eighth build's except the SVJ's (2 dB less, its own sound being over the ceiling). `synth_test car` has `csoft=1` for the tanh (its renders equal the twenty-eighth build's). With cinematic mode off the renders are the same to the last bit. Mix and cinema checks pass (an overdriven note stops at the ceiling exactly), 37 byte checks match, no warnings. In game (2026-12-09 23:14 to 23:49, an SVJ, an F12tdf, a 787B and a Silvia, cinematic mode and the low cut on): "Clipping is gone, sounds clean now". Every group stopped at 0.400 but two Engine groups with a gear lever, which joins after the limiter (the 787B's 0.561, the Silvia's 0.423); no fault.

**The low cut on by default again (thirtieth build, 2026-12-10; `LowCut=1`).** Heard in game both ways (off from 15:46 to 21:05 on 2026-12-09 with the twenty-seventh and twenty-eighth builds, on since 21:10 by the Mods row), the user preferred it on. The measurement behind the twenty-seventh build (FH2's mixer already within about 2 dB of FH6's low end, so mode 1 takes the bottom off twice and the bass comes out 1 to 2 dB fuller) stands, but the default goes back to 1 in the code, the ini, both readmes and the Mods row's text. Mix and cinema checks pass, 37 byte checks match, no warnings.

**Upshifts dip as in FH6 (thirty-first build, 2026-12-10; `ShiftLift`, on by default; a row on the Mods page, "Engine eases off for upshifts").** Recorded on the same Integra pull, FH6 dips 5.3 to 5.7 dB at each upshift for about 0.5 s, FH2 with the wrapper 2.6 to 2.9 for about 0.2 s. FH2 shuts the throttle for the 150 ms of an upshift (its capture), but the Shaper held the synth's throttle through every clutch-in (up to `hold_max`, 0.3 s), so the engine never heard the lift; the Integra's sets have no dip of their own (their gear-crack envelope is 1 throughout and it has no crack samples), so the lift is FH6's dip. `Shaping::lift_upshift`: from the block the gear goes up until the clutch is back out, the game's throttle reaches the synth unheld; other clutch-ins (a downshift's blip, a launch) and fuel cuts are held as before, and boost is held as before. Rendered over FH2's drive (each upshift 150 ms shut), against the moment before each upshift in 0.1 s steps, it adds -1.2, -5.7, -3.4 and -0.8 dB, which on the FH2 recording gives about -1.2, -5.6, -4.3, -3.4, -1.3 (FH6 -5.3, -3.8, -3.4, -3.0, -1.8): FH6's depth, about 0.1 s later (the throttle's 60 ms easing). An SVJ and a 787B keep their gear crack over it; a Carrera GT dips 4.3 dB. No peak rises, the largest sample step is unchanged, and `synth_test car slift=0` renders the thirtieth build's output to the bit. Mix and cinema checks pass, 37 byte checks match, no warnings. In game (2026-12-10 00:28 to 00:46, the Integra and an SVJ, cinematic mode and the low cut on): "Upshifts sound much better now". No fault.

**The rise from idle as FH6's (thirty-second build, 2026-12-10; `RiseFromIdle`, on by default; a row on the Mods page, "Full rise from idle").** Recorded on the same Integra pull, FH2 rises 7.7 dB from idle to full throttle (median 0.1 s levels), FH6 9.2. The wrapper's own render of FH2's drive rises 11.9, so the shortfall is made after it: FH2's compressor on the cars' bus (-27 dB, 4:1, 20 and 200 ms, 7.5 dB of make-up, after its 80 Hz high-pass), which is harder than FH6's (-21 dB, 2.3:1). Fitted to the recording (`_scratch\idle-rise\fit.py`: the render through a model of that compressor at a range of input levels, the 0.1 s levels set against the recording's), the model explains the recording with the wrapper's sound reaching the compressor about 9.5 dB (peak detector) or 6.5 dB (RMS) under its own level: the spread of the levels around the recording's goes from 2.45 dB to 1.04 and 1.18, and the model's rise is 7.1 and 7.8. Idle then sits under the compressor's threshold and full throttle over it, so a lift from 500 Hz up (the duller tone) doesn't widen the rise (+3.5 dB from 450 Hz: rise 6.9 and 8.0, the lift squeezed to +1.8 to +2.3 at full throttle), while feeding the compressor less does (`trim.py`): -2 dB gives 8.6 and 9.3, -2.5 gives 9.0 and 9.7, -3 gives 9.4 and 10.1. -2.5 dB (0.75) is taken: the engine's whole sound (every group, the cabin's two sides; FH2's own sound kept underneath is not touched) is scaled once on its way to FMOD. In game that is idle about 2.5 dB quieter and full throttle about half a dB, the steadiness at full throttle (0.28 and 0.19 dB around the trend) and the upshift dip unchanged. Measured on one car and one drive, in the volume settings that recording had; the game's own volume sliders may sit before the compressor, so a player's other settings would move how much is squeezed. Also found: in absolute terms the two recordings' idles are equally loud (FH2 +0.5 dB), and FH2 is 3.3 to 3.5 dB under FH6 from 500 Hz to 4 kHz at idle and at full throttle alike (`absl.py`); the tone gap stays open. Mix and cinema checks pass, 37 byte checks match, no warnings. In game (2026-12-11 14:27 to 14:39, platform 2.9.4's test build, a GMA T.50 and a Panda among others): "Rise from idle sounds better". The loudest block 0.40, no fault.

**FH6's brightness (thirty-third build, 2026-12-11; `Fh6Tone`, on by default; a row on the Mods page, "FH6's brightness").** After FH6's equalisers (`Fh6Eq`) FH6 was still brighter than the synth's sound, and not by the balance of its parts: against FH6's third recording of the Integra, the render of the same drive (thirty-first build) is short by a step from about 350 Hz up, 4 to 6 dB at idle from 400 Hz (level below 315 Hz; level-matched 100 to 400 Hz) and 4 to 8 dB at full throttle from 500 Hz. Fitting the Engine, Exhaust and Intake parts' levels to FH6's shape leaves 1.9 dB of error at idle and 5.1 at full throttle (`_scratch\tone\parts.py`), where a high shelf of +6 dB at 300 Hz takes the idle one to 0.8 (`shelf.py`). That clip's bass is the weakest of FH6's two (2 to 5 dB under the second's), so against the second the step is about 2 dB; and in absolute terms, where both FH6 clips agree from 500 Hz up, FH2 recorded with the wrapper is 3.3 to 3.5 dB under FH6 from 500 Hz to 4 kHz at idle and at full throttle alike (`_scratch\idle-rise\absl.py`). FH2's own mixer is flat from 100 Hz to 8 kHz (twenty-seventh build), and FH6's distortion and saturators change nothing in the spectrum, so the step is in the synth's sound against FH6's. Where it comes from in FH6 isn't known. `Fh6Eq::kTone`: a high shelf of +3.5 dB from 350 Hz (Q 0.707) on every group, after FH6's master steps, the gear lever and the cabin's two sides included. Rendered (`prove.py`): FH6's recording minus the render from 400 Hz to 4 kHz goes from +4.8 to +2.2 dB at idle and from +5.7 to +3.1 at full throttle (the third clip; about level with the second). Through the fitted FH2 compressor at the thirty-second build's level: in game the middle (500 Hz to 4 kHz) 2.6 dB stronger at idle and 1.8 to 2.2 at full throttle, the top 2.1 to 3.5, the bass 0.4 to 0.8 weaker at full throttle (the compressor's answer to the lift), the rise from idle as it was (8.8 and 9.8 against 9.0 and 9.7); the louder group's peak 0.32 to 0.41 in game. `synth_test car tone=0` renders the thirty-second build's output to the bit. Mix checks (the shelf's response and tones through it) and cinema checks pass, 37 byte checks match, no warnings. Measured on one car. In game (installed 2026-12-11; the newest run 2026-12-13 20:42 to 21:04, an M3 GTR and a Unimog among the cars): "Sounds right, keep it". No fault.

**The matching against FH6 ends here (2026-12-13).** Every part FH6 plays is played as FH6 has it, and what is left is smaller than FH6's own recordings differ from each other (2 to 5 dB in the bass) and measured on one car. Faults are still fixed; levels and tone are not fitted further.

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
