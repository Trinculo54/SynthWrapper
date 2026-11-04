# FH6 engine sounds in FH2: wrapper plan

Written 2026-11-03. Every address is for forza_durango_release_final.exe (24 Nov 2015), mapped at 0x140000000.
Test install: `D:\Games\FH6-PROBES`, the car-packs platform with the Mustang GTD pack.

## The idea in one paragraph

FH2's exe already contains a complete granular engine synth: the "PG Engine Synth" FMOD DSP, an early version of
FH6's. The game never creates one (SynthProbe 0.1.0 confirmed this in game). The wrapper is a platform mod that:
- creates that DSP itself, one per engine channel (Engine, Exhaust, Intake), for each car that has a converted FH6
  sound;
- points the DSP at converted FH6 grain files;
- feeds it RPM and throttle from the game's own engine-audio object every frame.

We write the glue, not a synth.

## What's known (from the exe)

**Car engine audio today**
- Each car has three `AudioObjectEngineGroup{Engine,Exhaust,Intake}Fmod` objects. Each plays an FMOD Studio event from
  `PG_<car>.bank`.
- The group's update function (0x141016A50) copies float fields of the object into the event's parameters:

  | Object field | Parameter |
  |---|---|
  | +0x50 | EngineRPM |
  | +0x54 | Throttle |
  | +0x58 | ThrottleDelta |
  | +0x5C | PosTorque |
  | +0x60 | NegTorque |
  | +0x64 | Boost |
  | +0x68 | Doppler |
  | +0x6C | ClutchPosition |
  | +0x70 | View |
  | +0x74 | Focus |
  | +0x78 | MaxAudibleOverride |

  The parameter handles are at +0x148..+0x198, and the Studio EventInstance is at +0xC8.
- Its interface pointer is the object + 0x1C8; the update is reached through a thunk from that interface's slot 1
  (0x141016960).
- The event path is built by 0x1410103A0, which takes the object, a traffic flag, the car's audio name (a
  std::string) and one more argument. That's where the wrapper learns which car a group belongs to.

**The synth**
- `FMOD_PGEngineSynth_GetDSPDescription` is an export at 0x14102D000.
- The DSP takes 5 parameters:

  | # | Name | Value |
  |---|---|---|
  | 0 | Channel Type | int: 0 Engine, 1 Exhaust, 2 Intake, 3 Internal |
  | 1 | rpm | 0 to 10000 |
  | 2 | throttle | 0 to 1 |
  | 3 | Info File | data; sets the base folder `GAME:\Media\Audio\EngineSynth\` and arms the load |
  | 4 | Eng File | data; the text of a `.eng` file, parsed immediately |

- The read callback renders real audio and ignores its input. Put first in a channel group's chain, it replaces what
  the group was playing.
- **`.eng`:** lines `<Engine|Exhaust|Intake|Internal>,<channel .txt file>`. Only the line matching the DSP's channel
  type is loaded.
- **Channel `.txt`:** comma-separated lines:
  - `emitter,<type>`;
  - `LoopRPMRate`, `GranularRPMRate`, `RPMBufferZone`, `RPMSmoothing`, `GranuleXFade`, `MinRPM`, `MaxRPM`, each with
    a number;
  - `throttlelevel,acc|mid|dec`;
  - `loop,<rpm>,<wav>`;
  - `granular,<markers.dat>,<wav>`, where the .dat holds one number per line.
- FH6's grain zips hold files in that same family: `Eng_Acc_*.txt`, `*_GS.dat`, `Acc_NN_Acc_<rpm>_ADPCM.wav`, plus
  `Idle` and `Dec` files.

**FMOD**
- The exe exports the low-level calls the wrapper needs: `System::createDSP`, `System::update`,
  `ChannelControl::addDSP`/`removeDSP`/`getDSP`/`getNumDSPs`, `DSP::setParameterFloat`/`Int`/`Data`/`release`/`setBypass`.
- FMOD Studio isn't exported.

**Unused design**
- 0x1410103A0 builds `/Master/Cars/MER_C63AMG_12/MER_C63AMG_12_<channel>_Synth` for the C63 when a game option byte
  is 0.
- Playground meant the synth to live inside FMOD Studio events. No shipped bank has them, and building FMOD Studio
  1.x banks with a plugin instrument isn't practical, so the wrapper adds the DSP at runtime instead.

## Architecture

```
SynthWrapper.dll (platform mod)
 ├─ hook System::update (export)     -> capture FMOD::System*
 ├─ hook 0x1410103A0 (event path)    -> remember group object -> car audio name, channel
 ├─ hook 0x141016A50 (group update)  -> per group: if its car has a synth pack:
 │       first time: createDSP(PG Engine Synth); setInt(0, channel); setData(3, ""); setData(4, eng text);
 │                   addDSP(index = head of the event's input side) on the event's channel group
 │       every call: setFloat(1, obj+0x50 rpm); setFloat(2, obj+0x54 throttle)
 ├─ group destroyed (hook its destructor) -> removeDSP + release
 └─ data: <Azimuth>\fh2-cars\<pack>\enginesynth\*.eng, *.txt, *.dat, *.wav
          served to GAME:\Media\Audio\EngineSynth\ through set_file / the pack's media layer
```

## Phases

**1. Convert one FH6 grain set: converted 2026-11-03, not yet heard through FH2's code.**
- The user decrypted the GTD's three stock sets with ForzaCryptoTool. They're in `fh6-grains\*.extracted`.
- **Converter:** `tools\fh6_grains_to_fh2.py`. Its output is in `out\EngineSynth\`: `FOR_MustangGTD_25.eng` plus one
  folder per set, about 59 MB.
- **What FH2 actually needs**, found while writing it:
  - Audio files are **raw float32 mono at 48 kHz with no header**. 0x140FF5920 reads size/4 samples; the renderer's
    pitch is `rpm / 60 * 0.5 / 48000`.
  - FH6's WAVs are MS ADPCM (format 2), mono, 48 kHz, 128 samples per block, and are decoded by the converter.
  - `.txt` keys are compared with `_stricmp`, so FH6's `ThrottleLevel,Acc`, `Granular` and `Loop` lines parse as they
    are. FH6's extra 4th `Loop` field is ignored.
  - Each `.txt` is one emitter. 0x141012DC0 starts one, resetting the counts and setting mode acc and
    MinRPM/MaxRPM from the data; 0x141012BF0 sorts the loops and moves on. So Acc and Dec are two lines per channel in
    the `.eng`.
  - The settings come from FH6's `<set>.xml` `<Channel>` attributes and are written into each `.txt`. FH6-only
    settings (volume curves, gear crack, granular hold) have no FH2 equivalent.
  - Paths in `.txt` and `.eng` files are relative to the EngineSynth folder. The `.eng` needs LF line ends: the "Eng
    File" parser stops at `\n` and would keep a `\r` in the name.
- **Decode checked:** each loop's pitch matches its RPM's V8 firing rate (812 rpm loop: 53.6 Hz against 54.1 Hz
  expected; 703 rpm idle: 46.2 Hz against 46.9 Hz). The sweep's markers fit inside it. Listening copies are in
  `out\previews\`.
- **Still open:** hearing it through FH2's own loader and renderer, either in an offline harness or straight in game
  with the wrapper.
- **Serving the files in game:** `GAME:\Media\Audio\EngineSynth\` can be served through the FH6-PROBES layer
  (`data\titles\1A96545B\tmp\fh2-platform\media\Audio\EngineSynth\`, the T:\ drive read ahead of mediaoverride), or
  through `set_file`. 59 MB is a lot for `set_file`.

Original notes for this phase:
- Run ForzaCryptoTool on `G_V8SCM_American_Muscle_12_{Eng,Exh}.zip` and `G_V8NM_American_Muscle_1_Int.zip` (the GTD's
  stock channels). The user runs it.
- Compare FH6's `.txt` with FH2's parser. Write `fh6_grains_to_fh2.py`, which:
  - renames keys;
  - takes the parameters from FH6's `<set>.xml` (`LoopRPMRate`, `GranularRPMRate`, `RPMBufferZone`, `RPMSmoothing`,
    `GranuleXFade`, `MinRPM`, `MaxRPM`);
  - transcodes the ADPCM WAVs to PCM16 if FH2's WAV reader (0x14100F9D0) doesn't take ADPCM;
  - writes the `.eng`.
- Done when: an offline harness loads the converted files through the exe's own parser and renderer, and writes a WAV
  of an RPM sweep. Copy the WreckingBall harness pattern: map the real exe and call 0x141012840, then 0x1410062B0.
  Hearing the sweep proves the data before any in-game test.

**2. The event's channel group: confirmed in game 2026-11-03 (SynthProbe 0.2.0, FH6-PROBES).**
- **The rebuilt getChannelGroup worked 84 times out of 84.** Each first try after a car loads returns 0x66 because the
  event isn't playing yet; it works half a second later. Nothing crashed, nothing else failed, and no byte check
  failed.
- **Every engine group's channel group is the event's own "Master Bus", with 8 DSPs.** Index 0 is the output end:
  `[0] Pan, [1] Pan, [2] Fader, [3] Send, [4] Pan, [5] Send, [6] Send, [7] Lowpass Simple`.
  - The synth goes at the input end (`addDSP(FMOD_CHANNELCONTROL_DSP_TAIL)`, after `[7]`). There it replaces the
    loops' mix and keeps the distance lowpass, the reverb sends, the fader and the panning.
- **The values look right.** RPM ranged from about 80 to 7800, and the values are the same in all three of a car's
  groups. Throttle runs 0 to 1, ThrottleDelta spikes on a stab, and PosTorque/NegTorque are signed loads. Clutch is 1
  when engaged and 0 when declutched.
- **Traffic is told apart reliably (the traffic flag).** Drivatars and the player both show as non-traffic. The "extra
  flag" (r9b) was always 1. The player's car still has to be identified: see the open questions.

Details of the static work:
- **The public wrapper isn't in the exe.** The game never calls `EventInstance::getChannelGroup`, so the linker
  dropped it.
- **What survives:**
  - FMOD's capture-replay command for it: vtable 0x142346990, with its name getter 0x141A97770 returning the API-trace
    string "EventInstance::getChannelGroup";
  - its execute method, slot 3 (0x141AEECD0).
- **What the execute method does:**
  - it reads the 32-bit handle at cmd+0x10 and resolves it with 0x141AE9070(handle, &p); then impl = p - 8;
  - it needs impl+0xB8 >= 2, or it returns 0x21;
  - playback = impl+0x30; if that's null it returns 0x66 (the event isn't playing yet);
  - it writes ChannelGroup* = playback->+0x2B8->+0x120 to cmd+0x18.
- **Rebuild the wrapper in the mod**, copying a surviving wrapper's implementation (getParameter, 0x141A95290):
  1. `0x141AE90D0(handle, &sys)`: the Studio system, from table 0x143728520 indexed by `(handle >> 5) & 7`. Return
     0x65 if the byte at `sys+0xFD` is 0.
  2. `scope = 0; 0x141AE9240(&scope, sys)`: take the API lock.
  3. `async = *(sys+0x78)`; command buffer = `async+0x200` if `0x141AEAF90(async)` returns true, otherwise
     `0x141AE9A70(*(async+0x1E8), &cmd, 0x20)`.
  4. Fill the command: `*(u64*)(cmd+8) = 0; *(void**)cmd = 0x142346990; *(u32*)(cmd+8) = 0x20;
     *(u32*)(cmd+0x10) = handle`.
  5. `r = 0x141AEA6E0(async, cmd)`: this calls `cmd->vtbl[3](cmd, *(async+0x168))` synchronously. If r is 0, the
     channel group is `*(void**)(cmd+0x18)`.
  6. `0x141AE9290(&scope)`: release the lock.
- **The handle:** the engine group's `+0xC8` is the EventInstance handle. The game passes it as rcx to the
  getParameter wrapper, which uses its low 32 bits.
- **When to call it:** from the game thread that drives the group (the update hook), the same place the game makes
  its own Studio calls. It returns 0x66 until the event is playing, so retry on each update.
- **Next:** probe 0.2 tries it in game. It logs the result code, the group pointer, its name (`ChannelGroup::getName`
  0x1419A6DE0) and its DSP chain (`getNumDSPs` 0x1419A3230, `getDSP` 0x1419A2860, `DSP::getInfo` 0x1419A84C0).
- Fallback, if it misbehaves: create our own channel group per car under the SFX bus, give it 3D attributes from the
  car's position, and mute the stock event with Studio `setVolume(0)` (0x141A9AF20 is a candidate; it's called with
  0.0 during the group's setup).

**3. The wrapper, version 0.1, player car only.**
- Use the hooks above. Attach only to the local player's groups (the traffic flag is false; also check against
  CCBR's PLAYER_LOCAL kind if needed).
- Add an ini switch and a Mods-page On/Off row; Off removes the DSPs, so the stock sound comes back.
- Done when: the GTD sounds like FH6 from idle to redline, through gear changes, with no crackle. The log shows one
  DSP per channel, and nothing leaks across car swaps.

**4. Feel and coverage.**
- Map more inputs:
  - `ThrottleDelta` for the Acc/Dec blend, if the DSP doesn't do it;
  - the limiter;
  - gear-shift dips (FH6's `GearShiftCompleteVolumeCurve`);
  - the volume curves.
  Some live in FH6's XML and may need wrapper-side gain on the channel.
- Keep FH2's own bank one-shots (backfire, BOV, shifts) by replacing only the loop layer, if the event structure
  allows it. Otherwise accept the loss for v0.1.
- AI and traffic cars, if the CPU cost is fine. The renderer's cost per DSP is unmeasured.

**5. Packaging.**
- Car packs gain an `engine_synth` entry (the FH6 grain set names per channel and upgrade level, from FH6's
  `modularcars\<car>-Engine.xml`). The pack tool runs the converter.
- This needs a platform change, which only goes ahead with the user's OK, or it starts as wrapper-side config.

## Open questions and risks

- **Which group is the player's.** The path builder only tells traffic apart. Look for a link from the engine group
  (or its AudioObjectCar owner) to the ForzaCar, then use ForzaCar kind +0x4D08 == 0 (PLAYER_LOCAL), which CCBR
  found.
  - Simpler for a first test: attach the synth to every non-traffic car with the matching audio name. The GTD is the
    only GT500-sound car unless a Drivatar picks a GT500.

- **The FH6 `.txt` format.** It may have moved on from FH2's parser. Unknown until a zip is decrypted.
- **The WAV codec FH2's reader accepts.** PCM16 is the safe assumption; the converter can always produce it.
- **Identifying the car.** 0x1410103A0 gets the *audio* name. The GTD pack borrows the GT500's sound, so the GTD's
  groups would say "GT500". Options:
  - give packs their own audio name pointing at a copied bank; FMOD bans duplicate bank GUIDs, so that needs a
    GUID-patched copy;
  - or find the owning car from the group (`AudioObjectCar`). Phase 2 RE.
- **Threads.** The group update runs on the game's audio thread, while FMOD calls are fine from the FMOD Studio
  update thread. Do DSP creation from the same thread the game uses for FMOD, which is the update hook's thread.
- **Where the DSP sits in the chain.** Placing the DSP at the input end keeps the event's fader, panner and sends.
  Test both ends.
- **Licensing.** The grain audio is FH6's. Packs that redistribute it are the same question as the GTD model itself.
