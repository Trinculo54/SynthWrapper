// SynthWrapper 0.9.0: FH6's own mix. FH6's car event (media/audio/fmodbanks/GS_ModularCar.bank, a plain FMOD Studio
// bank) sets every part's level on top of its set: the turbo by its upgrade and the throttle, a supercharger by its
// upgrade, the camera and boost, the blow-off valve and the gearbox's whine by upgrade and camera, the exhaust louder
// at idle and on engine braking, backfires by the exhaust's upgrade, the whole car a little louder low down
// (fh6::Mix in synth_core.h has the numbers). The mixer applies them every block (Fh6Mix, also a row on the Mods
// page). FH6's compressor on the exhaust, keyed by the limiter's sounds and by backfires. FH6 doesn't play the
// limiter's sounds themselves on the player's car, only on others', and its sets have no limiter loop for the synth
// to blend to, so the rev limiter is the engine's own sound: each of the game's fuel cuts reaches the synth as the
// throttle shut, and the revs follow the bounce (LimiterMode 0; 1 to 3 keep the throttle held and are the earlier
// ways, with the limiter's recordings over the engine). The gear lever plays in the cockpit only, as in
// FH6 (GearLeverOutside=1: everywhere). The cockpit is camera view 2, not 1: the game's own events send their inside
// sounds at View 2 (their View parameter runs 0 to 2), and the group's update (0x141016B74) plays view 3 as view 0.
// The key is now CockpitView (InteriorView=1 is no longer read). The log says the camera view each time it changes.
// Two more sounds of FH6's event, both made of the car's backfire sounds and played with FH6's mix only: the bang on
// an upshift (ShiftBang) and the pops on the overrun (OverrunPops), each a row on the Mods page.
// 0.8.2: a car's audio loads when a group of it first needs a synth, not at the start (0.8.1 held every
// listed car's: 975 MB for 11 test packs), and is freed a minute after the last synth that played it went quiet. At
// the start each car's files are only checked. The supercharger kind: both positive-displacement cars seen in game
// (the GTD, the Camaro) read 1 at the Intake group's +0x40, which 0.8.0 took to mean a centrifugal one; now 1 means
// positive displacement (PositiveDisplacementSelector) and any other value with a supercharger fitted a centrifugal
// one. The mod's info names platform 2.9.0 (car packs).
// 0.8.1: cars that share a stock engine sound. A pack car's engine was renamed to a sound name of its
// own, served as a link to its base car's bank. Two such names for one bank are two files with the same FMOD events:
// the game's bank manager (0x1410121E0: one bank per lower-cased path) loaded the second in vain, and the second of
// two such cars driven in a session had no engine sound, the synth waiting for its event for ever without a word
// (the GTD test pack, then the same car on another base: both on FOR_GT_05). The game finds a file whatever its case
// (the KTM X-Bow's and the Evora S's sound names differ from their banks' in case), so the engine now gets its base
// car's sound name in another letter case (fh6::case_variant): the same file, the same bank shared by every car that
// uses it, a stock car's or a drivatar's too, and still a name of its own to tell the car by. The platform's link
// goes unused. A group whose event hasn't loaded after 10 s now says so.
// 0.8.0: the rest of FH6's engine sound, and sliders. A car's manifest can now have a turbo set (driven
// by the turbo's speed: the game's own TurboRPM when it moves, else a spool model from boost and revs), a transmission
// set (driven by the gearbox's output shaft, the Engine group's +0x8C), a centrifugal supercharger set, the two cabin
// sets of FH6's electric cars (left and right, cockpit view only), blow-off valve sounds on a lift under boost, the
// gear lever on a gear change (inside or outside the car by the camera) and the reverse tone. Each set follows FH6's
// own ControlParameter and GearShiftCompleteVolumeCurve. Every volume has a slider on the Mods page (saved to the
// ini a second after the last change) and is read live by the mixer. A car's groups share a table of live values
// (g_live), since the gear is on the Engine group, the turbo on the Intake group and backfires on the Exhaust group.
//
// SynthWrapper 0.7.4: the throttle body plays on a quick stab only at or above ThrottleBodyMinRpm (3,000), as loud
// as the revs are against the redline; it clicked on every blip from idle, whatever the revs.
// 0.7.3: a set whose LoopRPMRate equals its GranularRPMRate (FH6's electric sets: 3000 and 3000) is a
// switch from loops to grains at that rate of rpm change; 0.7.2 refused it, and the car kept its stock sound.
// 0.7.2: an electric car pack's car (FH6's motor, as FH2's Tesla has its own) is renamed too: its sound name
// is its Data_Motor's, which the game's bank query reads beside Data_Engine's.
// 0.7.1: the synth plays a sweep's grains up to the last with a whole cycle recorded after it (the one
// below the last: FH6's sweeps end less than a grain after their last marker). The top grain's crossfade read on past
// the end of the recording, into its first grains.
// 0.7.0: a car pack's car is never silent. Its SQL gives its engine a stock sound name (pack.ini's
// engine_sound_base), whose bank and events the game has; the game can't find events for any other name (FMOD Studio
// looks paths up in the master strings bank, which holds only the stock PG_ names). In fh2mod_init, for each pack car
// the platform lists with its media name (2.9.0) whose .synth and audio are all there, and with the game's exe as
// kChecks expect, add_sql gives the engine its own sound name (engine_sound), the name the synth and the swap below
// key on. Without SynthWrapper, with it off, or with anything missing, nothing is renamed: the stock sound plays.
// 0.6.0: the synth cars' own tunnel boom (fh6::TunnelVerb: FH6's 12_PGTunnel, loud). The game already
// sends engine events to its tunnel reverb bus (a Send DSP to return 19, level 0 -> 1 in a tunnel or under a bridge);
// that level, read from the car's own update, drives a reverb on the synth's sound.
// 0.5.2 (P5; 0.5.1: a group's siblings are the newest of their channel, levels kept to 0-3; 0.5.2: a
// separately recorded exhaust plays in the Engine group, the Exhaust group stays muted): car packs declare their engine sound (the platform's platform-engine-synths.txt): the car's
// engine gets a sound name of its own, served as a link to its base car's bank, and at the event path builder that name
// is swapped for the base car's, so the stock events still exist under the synth; a real base car keeps its own sound.
// Each group plays the set for its upgrade level (+0x34, FH2 part Level 0-3 = FH6 Stock, Street, Sport, Race) and its
// car's other groups' levels; a separately recorded exhaust plays in the Exhaust group. Recording is off by default,
// and the 0.1.9 chain logger is gone (it polled channel groups the upgrade screen frees: 0.4.1's crash).
// 0.4.0 (P4): FH6's supercharger whine (its own grain set, played in the Intake group, driven by RPM and
// boost), backfire pops on a throttle lift and the throttle body on a throttle stab, on top of 0.3.2.
// 0.3.x (P3): gear crack, rev limiter, clean shifts; 0.3.1: the limiter also with the clutch in; 0.3.2: LimiterDuck 0
// by default, recordings saved as they go.: gear crack, rev limiter and clean shifts on top of 0.2.0's synth (see synth_core.h). Keeps
// 0.2.1's probe parts: recording starts on a full-throttle pull, and the Engine group's fields are logged meanwhile.
// 0.2.0: plays FH6 engine sounds in FH2 through a synth of our own (synth_core.h, the port of the P1
// prototype), run as our own FMOD DSP. For each car whose audio name is listed in SynthWrapper.ini, it puts one synth
// DSP at the input end of each of the car's engine sound groups (Engine, Exhaust, Intake). There it replaces the stock
// loops and keeps the group's distance filter, reverb sends, fader and panning. It feeds the synth the group's RPM and
// throttle every update.
// FH2's own "PG Engine Synth" (used up to 0.1.13) is no longer touched.
//
// Files: fh2-mods\SynthWrapper\SynthWrapper.ini, and fh2-mods\SynthWrapper\EngineSynth\ (a <car>.synth manifest per
// car, from tools\make_manifest.py, plus the converted audio it names), read straight from there.
// Log: fh2-mods\platform.log, "[SynthWrapper] ...".
//
// Build (llvm-mingw):
//   x86_64-w64-mingw32-clang++ -std=c++20 -O2 -shared -static -fms-extensions -Wall
//       -I<platform>/include synth_wrapper.cpp -o SynthWrapper.dll -s
#include "fh2mod.h"

#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "synth_core.h"

namespace {

// ---- game addresses (forza_durango_release_final.exe, 24 Nov 2015), RVAs from its base -------------

// Inside the engine group's event path builder (0x1410103A0), after its prolog: r15 = the group, rbx = the car's
// audio name (std::string*), dl = traffic flag.
constexpr uintptr_t RVA_PATH_BUILDER_BODY = 0x10103D0;
// 0.8.1: where a car's audio object builds the path of its sound's settings file (0x14101B1C0:
// Game:\Media\Audio\Cars\<sound name without PG_>.xml, a PhysicsModulation: the bank's camshaft rpm scalar and boost
// clamp), right after `lea rdx, [rsi+0x30]`: rdx = the sound name, about to be copied. A renamed pack car's name is
// its base car's in another letter case, which would find the base car's file and bend its revs and boost for loops
// it doesn't play; it's given the pack's own name there, which has no file, as till 0.8.0.
constexpr uintptr_t RVA_SETTINGS_NAME = 0x101B258;
// 0.8.2 probe: in the function that sets a group's upgrade levels (game+0x100BCE0), after its own level is stored:
// rsi is the car's level record (+0x5C + 4 * channel: the group's level, +0x68 the supercharger's, +0x6C the turbo's,
// +0x80 the selector), rdi the group. +0x70 to +0x7C aren't used for sound.
// 0.9.0: the record is filled at game+0xF77FB0 from the car's own table of part levels (car + 0x4B28 + 4 * (part -
// 12), by the database's UpgradeTypes.PartEnum): +0x5C intake (part 19), +0x60 camshaft (12: the Engine group's
// level), +0x64 exhaust (18), +0x68 the higher of the superchargers (27, 28), +0x6C the highest turbo (24 to 26),
// +0x70 camshaft again, +0x78 weight reduction (40). The gearbox (part 31, car + 0x4B74) isn't in the record.
constexpr uintptr_t RVA_LEVEL_COPY = 0x100BF06;
// 0.9.0: the gearbox's own level. Inside the function that fills the level record (game+0xF77FB0), once the part
// levels are in it (0x140F782E0, mov byte ptr [rbp + 0x99], 0): r13 = the car, rbp = the record. The gearbox is part
// 31 (UpgradeTypes.PartEnum; List_UpgradeDrivetrainTransmission.Level 0 to 4), so its level is at car + 0x4B28 + 4 *
// (31 - 12). It is kept by the car's audio object (both callers hand the record to what the car has at + 0x4DE0, slot
// +0x10, which ends in game+0x100ADA0: the audio object copies it to itself at +0x1F0, and that copy is the one its
// groups are given) and by what the record says (the car's sound name at +0x8 and the ten numbers from +0x5C). This
// only knows a car whose record was filled with the hook in; the twenty-second build's way below needs no such luck.
constexpr uintptr_t RVA_LEVEL_FILLED  = 0xF782E0;
constexpr uintptr_t RVA_LEVEL_FILL    = 0xF7820D;   // mov eax, [r13 + 0x4B44], the first part level read (the intake's,
                                                    // part 19): the check of where the car's table is
constexpr uintptr_t RVA_AUDIO_OF_CAR  = 0xF67099;   // mov rcx, [rdi + 0x4DE0], after the fill: the offset's check
constexpr uintptr_t RVA_RECORD_KEPT   = 0x100ADFC;  // lea rcx, [rdi + 0x1F0], before the copy: the offset's check
constexpr uintptr_t OFF_CAR_GEARBOX   = 0x4B74;
constexpr uintptr_t OFF_CAR_AUDIO     = 0x4DE0;
constexpr uintptr_t OFF_AUDIO_RECORD  = 0x1F0;
// 0.9.0, twenty-second build: from a group to its car. What a car keeps at +0x4DE0 isn't the audio object the groups
// belong to but a go-between (vtable game+0x2E732F8) that queues every call for the audio thread; the audio object
// itself (vtable game+0x2E73278, whose slot +0x10 is the game+0x100ADA0 above) is at the go-between's +0x18
// (0x141026B33, mov r8, [rdi + 0x18]: the target handed to the queue). The audio object makes its three groups in
// game+0x141012670 and keeps them at +0x50, +0x60 and +0x70 (0x14101269C, lea rdi, [rcx + 0x50]; Engine, Exhaust,
// Intake), giving each its own copy of the level record (+0x1F0). So car + 0x4DE0 -> + 0x18 -> + 0x50 + 0x10 * n is
// the group, and a car that leads to a group is that group's car, whenever its level record was filled.
// The cars are seen where each drives its audio, every frame: game+0xF7CC00(car, dt), once it knows the car has an
// audio object (0x140F7CC30, vxorps xmm2, xmm2, xmm2; vcomiss xmm2, [rcx + 0x4DDC]): rcx = the car.
constexpr uintptr_t RVA_CAR_AUDIO_UPDATE = 0xF7CC30;
constexpr uintptr_t RVA_PROXY_TARGET     = 0x1026B33;
constexpr uintptr_t RVA_AUDIO_GROUPS     = 0x101269C;
constexpr uintptr_t OFF_PROXY_TARGET     = 0x18;
constexpr uintptr_t OFF_AUDIO_GROUPS     = 0x50;
// The engine group's update (rcx = group + 0x1A8).
constexpr uintptr_t RVA_GROUP_UPDATE  = 0x1016A50;
constexpr uintptr_t kUpdateThisOffset = 0x1A8;

constexpr uintptr_t OFF_EVENT    = 0xC8;
constexpr uintptr_t OFF_RPM      = 0x50;
constexpr uintptr_t OFF_THROTTLE = 0x54;
// 0.3.0, found with the 0.2.1 probe drive: positive and negative torque (the limiter's fuel cut shows as 0 and -1,
// with throttle exactly 0.5), clutch (1 during a shift), current gear (int, 1..6 for the GTD).
constexpr uintptr_t OFF_POS_TORQUE = 0x5C;
constexpr uintptr_t OFF_NEG_TORQUE = 0x60;
constexpr uintptr_t OFF_CLUTCH     = 0x6C;
constexpr uintptr_t OFF_GEAR       = 0x84;
// 0.4.0: boost, 0..1 (on the GTD it follows the throttle, as a positive-displacement supercharger's does)
constexpr uintptr_t OFF_BOOST      = 0x64;
// 0.5.0: the group's part level (FH2 List_Upgrade*.Level 0-3; 0x14100bf40 and its siblings set it as the
// Engine/Exhaust/IntakeUpgradeLevel FMOD parameter), and the Intake group's supercharger level (-1 = none)
constexpr uintptr_t kOffLevel      = 0x34;
constexpr uintptr_t kOffSuperLevel = 0x3C;
// 0.8.0: more of the group object. The base class has the camera view; each derived group has its own fields after
// +0x7C (the game's FMOD parameter names: Gear, GearRatio, TransmissionRPM, MissedShift, Backfire, TurboUpgradeLevel,
// SuperchargerRPM, TurboRPM).
constexpr uintptr_t OFF_VIEW        = 0x70;  // int, 0 to 3: 2 the cockpit; the game plays 3 as 0 (0.9.0; chase, taken)
// Twenty-third build: whose car it is. A car's update (game+0xF7CF90) looks the car up among the players' cameras
// (game+0xF9E970 on what the car has at +0x11D0) and writes whether one was found to the record's +0x16B
// (0x140F7CFFD: test rax, rax; setne cl; mov [r15 + 0x16B], cl); the same entry gives the camera view, so a car
// without one always has view 0. Each group's update copies the flag to its +0x74 as an int (0x141026C45) and sends
// it to its event as the parameter the game calls Focus (named at 0x14100C681, sent at 0x141016BA1). So 1 is the
// player's car and 0 any other: a Drivatar's, or another player's online.
constexpr uintptr_t OFF_FOCUS       = 0x74;
constexpr uintptr_t RVA_FOCUS_FOUND = 0xF7CFFD;
constexpr uintptr_t RVA_FOCUS_COPY  = 0x1026C45;
constexpr uintptr_t RVA_FOCUS_SENT  = 0x1016BA1;
constexpr uintptr_t OFF_GEAR_RATIO  = 0x88;  // float, Engine group: negative in reverse
constexpr uintptr_t OFF_TRANS_RPM   = 0x8C;  // float, Engine group: the gearbox's output shaft
constexpr uintptr_t OFF_MISSED      = 0x90;  // byte, Engine group
constexpr uintptr_t OFF_BACKFIRE    = 0x91;  // byte, Exhaust group
constexpr uintptr_t OFF_TURBO_LEVEL = 0x38;  // int, Intake group
constexpr uintptr_t OFF_SUPER_KIND  = 0x40;  // int, Intake group: which kind of supercharger (meaning not settled)
constexpr uintptr_t OFF_SUPER_RPM   = 0x7C;  // float, Intake group
constexpr uintptr_t OFF_TURBO_RPM   = 0x80;  // float, Intake group: 0..1

constexpr uintptr_t RVA_VT_ENGINE  = 0x2E75328;
constexpr uintptr_t RVA_VT_INTAKE  = 0x2E75280;
constexpr uintptr_t RVA_VT_EXHAUST = 0x2E753D0;

// FMOD Studio internals: EventInstance::getChannelGroup, rebuilt (see SynthProbe 0.2).
constexpr uintptr_t RVA_STUDIO_GET_SYSTEM      = 0x1AE90D0;
constexpr uintptr_t RVA_STUDIO_LOCK            = 0x1AE9240;
constexpr uintptr_t RVA_STUDIO_UNLOCK          = 0x1AE9290;
constexpr uintptr_t RVA_STUDIO_INLINE_CMD      = 0x1AEAF90;
constexpr uintptr_t RVA_STUDIO_ALLOC_CMD       = 0x1AE9A70;
constexpr uintptr_t RVA_STUDIO_EXEC_CMD        = 0x1AEA6E0;
constexpr uintptr_t RVA_CMD_GETCHANNELGROUP_VT = 0x2346990;

// FMOD exports.
constexpr uintptr_t RVA_SYS_CREATEDSP  = 0x19970D0; // System::createDSP(desc, DSP**)
constexpr uintptr_t RVA_CC_GETSYSTEM   = 0x19A3720; // ChannelControl::getSystemObject(System**)
constexpr uintptr_t RVA_CC_ADDDSP      = 0x19A16E0; // ChannelControl::addDSP(int, DSP*, DSPConnection**)
constexpr uintptr_t RVA_CC_GETNUMDSPS  = 0x19A3230; // ChannelControl::getNumDSPs(int*)
constexpr uintptr_t RVA_DSP_SETACTIVE  = 0x19A9BE0; // DSP::setActive(bool)
constexpr uintptr_t RVA_DSP_SETWETDRY  = 0x19AA6C0; // DSP::setWetDryMix(float wet, float dry)
constexpr uintptr_t RVA_CC_GETVOLUME   = 0x19A3920; // ChannelControl::getVolume(float*)
constexpr uintptr_t RVA_CC_GETPITCH    = 0x19A3490; // ChannelControl::getPitch(float*)
constexpr uintptr_t RVA_CC_GETAUDIBLE  = 0x19A2740; // ChannelControl::getAudibility(float*)
constexpr uintptr_t RVA_CC_GETLOWPASS  = 0x19A2E70; // ChannelControl::getLowPassGain(float*)
constexpr uintptr_t RVA_CC_GETDSP      = 0x19A2860; // ChannelControl::getDSP(int, DSP**)
constexpr uintptr_t RVA_DSP_GETNPARAMS = 0x19A8C90; // DSP::getNumParameters(int*)
constexpr uintptr_t RVA_DSP_GETFLOAT   = 0x19A9290; // DSP::getParameterFloat(int, float*, char*, int)
constexpr uintptr_t RVA_DSP_GETINFO    = 0x19A84C0; // DSP::getInfo(char*, unsigned*, int*, int*, int*)
constexpr uintptr_t RVA_SYS_GETMASTER  = 0x1998C90; // System::getMasterChannelGroup(ChannelGroup**)

struct Check {
    const char* name;
    uintptr_t rva;
    uint8_t bytes[8];
};
constexpr Check kChecks[] = {
    {"path builder body", RVA_PATH_BUILDER_BODY, {0x45, 0x33, 0xE4, 0x41, 0x8B, 0xFC, 0x44, 0x89}},
    {"settings file name", RVA_SETTINGS_NAME, {0x49, 0x83, 0xC9, 0xFF, 0x45, 0x33, 0xC0, 0x48}},
    {"engine group update", RVA_GROUP_UPDATE, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C}},
    {"Studio get system", RVA_STUDIO_GET_SYSTEM, {0x85, 0xC9, 0x74, 0x2D, 0xC1, 0xE9, 0x05, 0x83}},
    {"Studio lock", RVA_STUDIO_LOCK, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83}},
    {"Studio unlock", RVA_STUDIO_UNLOCK, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B}},
    {"Studio inline command", RVA_STUDIO_INLINE_CMD, {0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x83, 0xB9}},
    {"Studio alloc command", RVA_STUDIO_ALLOC_CMD, {0x48, 0x89, 0x5C, 0x24, 0x10, 0x55, 0x56, 0x41}},
    {"Studio exec command", RVA_STUDIO_EXEC_CMD, {0x48, 0x8B, 0x02, 0x4C, 0x8B, 0xC2, 0x48, 0x8B}},
    {"getChannelGroup command vtable", RVA_CMD_GETCHANNELGROUP_VT, {0x70, 0x77, 0xA9, 0x41, 0x01, 0x00, 0x00, 0x00}},
    {"System::createDSP", RVA_SYS_CREATEDSP, {0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x56, 0x48}},
    {"ChannelControl::addDSP", RVA_CC_ADDDSP, {0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x56, 0x41}},
    {"ChannelControl::getNumDSPs", RVA_CC_GETNUMDSPS, {0x48, 0x8B, 0xC4, 0x57, 0x48, 0x81, 0xEC, 0x60}},
    {"DSP::setActive", RVA_DSP_SETACTIVE, {0x48, 0x8B, 0xC4, 0x57, 0x48, 0x81, 0xEC, 0x60}},
    {"DSP::setWetDryMix", RVA_DSP_SETWETDRY, {0x48, 0x8B, 0xC4, 0x55, 0x56, 0x57, 0x48, 0x81}},
    {"ChannelControl::getSystemObject", RVA_CC_GETSYSTEM, {0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74}},
    {"ChannelControl::getVolume", RVA_CC_GETVOLUME, {0x40, 0x55, 0x56, 0x57, 0x48, 0x81, 0xEC, 0x60}},
    {"ChannelControl::getPitch", RVA_CC_GETPITCH, {0x40, 0x55, 0x56, 0x57, 0x48, 0x81, 0xEC, 0x60}},
    {"ChannelControl::getAudibility", RVA_CC_GETAUDIBLE, {0x48, 0x8B, 0xC4, 0x57, 0x48, 0x81, 0xEC, 0x60}},
    {"ChannelControl::getLowPassGain", RVA_CC_GETLOWPASS, {0x40, 0x55, 0x56, 0x57, 0x48, 0x81, 0xEC, 0x60}},
    {"ChannelControl::getDSP", RVA_CC_GETDSP, {0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x56, 0x48}},
    {"DSP::getNumParameters", RVA_DSP_GETNPARAMS, {0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74}},
    {"DSP::getParameterFloat", RVA_DSP_GETFLOAT, {0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x56, 0x41}},
    {"DSP::getInfo", RVA_DSP_GETINFO, {0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41}},
    {"System::getMasterChannelGroup", RVA_SYS_GETMASTER, {0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74}},
};

const FH2ModApi* g_api = nullptr;
FH2Mod* g_mod          = nullptr;
uintptr_t g_base       = 0;
CRITICAL_SECTION g_log_lock;

void logf(const char* fmt, ...) {
    char line[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    EnterCriticalSection(&g_log_lock);
    g_api->log(g_mod, line);
    LeaveCriticalSection(&g_log_lock);
}

template <class T> T at(uintptr_t rva) { return reinterpret_cast<T>(g_base + rva); }

template <class T> bool read(uintptr_t a, T& out) {
    // A null pointer plus an offset is refused up front: in 0.1.7 the __except below didn't catch a read of 0x38, so
    // don't rely on it for that.
    if (a < 0x10000) return false;
    __try {
        out = *reinterpret_cast<const T*>(a);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// 0.9.0, twenty-second build: a read of memory that may be gone (a car that was freed). read() above is only for
// memory known to be there: this compiler takes a plain read for one that can't fail and leaves the __except out
// (seen in the code it makes, and in 0.1.7's crash), so a bad address there is a crash. This one asks Windows to
// copy, which fails cleanly. It costs a system call: not for anything done every frame.
template <class T> bool peek(uintptr_t a, T& out) {
    if (a < 0x10000) return false;
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(a), &out, sizeof out, &got) && got == sizeof out;
}

void read_std_string(uintptr_t s, char* out, size_t cap) {
    out[0] = 0;
    if (s < 0x10000) return;
    __try {
        uint64_t size = *reinterpret_cast<const uint64_t*>(s + 0x10);
        uint64_t res  = *reinterpret_cast<const uint64_t*>(s + 0x18);
        const char* p = res >= 16 ? *reinterpret_cast<const char* const*>(s) : reinterpret_cast<const char*>(s);
        size_t n      = size < cap - 1 ? static_cast<size_t>(size) : cap - 1;
        for (size_t i = 0; i < n; ++i) out[i] = (p[i] >= 0x20 && p[i] < 0x7F) ? p[i] : '?';
        out[n] = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out[0] = 0;
    }
}

// The group's channel (0 Engine, 1 Exhaust, 2 Intake), or -1.
int channel_of(uintptr_t group, const char** name) {
    uintptr_t vt = 0;
    if (!read(group, vt)) return -1;
    if (vt == g_base + RVA_VT_ENGINE) return *name = "Engine", 0;
    if (vt == g_base + RVA_VT_EXHAUST) return *name = "Exhaust", 1;
    if (vt == g_base + RVA_VT_INTAKE) return *name = "Intake", 2;
    return -1;
}

// ---- settings ----------------------------------------------------------------------------------------

std::wstring g_dir; // fh2-mods\SynthWrapper
bool g_enabled = true;
int g_capture_seconds = 0;      // seconds of each channel's synth output to record (0 = off, the default since 0.5.0)
// How fast the synth follows the game's throttle (one-pole easing, seconds). The RPM's easing is a knob (below): the
// game's RPM shuffles at about 2.4 Hz (drivetrain oscillation, +-25 cents); stock FMOD events ease it with their
// parameters' seek speed.
float g_thr_tau = 0.06f;
fh6::Tune g_tune;
// 0.3.0 (P3): shifts and the limiter
fh6::Shaping g_shaping;  // rpm_scalar per car; rpm_tau and backfire_source are set per block from the knobs
bool g_use_rpm_scalar = true;
float g_limiter_duck = 0.0f;
// 0.6.0 tunnel reverb
bool g_tunnel_on = true;
int g_tunnel_return = 19;  // FH2's engine events' send to /ANTHEM/19_REVERB_TUNNEL (Reverb_Types.xml)
fh6::TunnelParams g_tunnel;
// 0.8.0
float g_trans_scale = 1.0f;          // the game's TransmissionRPM times this drives a transmission set
float g_trans_norm  = 0.0f;          // the speed at which NormTransmissionRPM is 1 (0 = the car's redline)
int g_interior_view = 2;             // the camera view the cabin sets and the inside gear lever play in (-1 = every view).
                                     // 0.9.0: 2, the cockpit (the game's own events send their inside sounds at View 2,
                                     // and its update plays view 3 as view 0); 0.8 took 1, the bonnet or bumper
std::atomic<int> g_backfire_source{0};  // 0 = the synth's own lift timing, 1 = the game's Backfire flag
std::atomic<int> g_trans_level{-1};  // which level's transmission set (-1 = the gearbox's own upgrade level, the
                                     // engine's where that isn't known; -2 = the engine's, as before 0.9.0)
bool g_gear_hooked = false;          // 0.9.0: the gearbox's own level is read (the hook at RVA_LEVEL_FILL is in)
bool g_car_hooked  = false;          // ... and cars are followed to their groups (the hook at RVA_CAR_AUDIO_UPDATE)
bool g_shift_volume = true;          // FH6's GearShiftCompleteVolumeCurve
int g_dsc_selector = 1;              // 0.8.2: the Intake group's +0x40 value that means a positive-displacement
                                     // supercharger (the GTD and the Camaro read 1); another, with one fitted: centrifugal
float g_bov_medium = 0.55f;          // built-up boost from which FH6's medium blow-off sounds play (below: small)
float g_bov_large  = 0.80f;          // ... and its large ones
// 0.9.0: FH6's own mix (fh6::Mix), read from its car event's bank
std::atomic<int> g_fh6_mix{1};       // each part at the level FH6's event gives it (0: as its set has it, 0.8's mix)
std::atomic<int> g_limiter_mode{0};  // the rev limiter: 0 the engine's own sound through the game's fuel cuts, the
                                     // limiter's recordings only keying FH6's compressor on the exhaust (as FH6 routes
                                     // them on the player's car); the others hold the throttle through a cut: 1 the
                                     // recordings over the engine (0.8's), 2 the compressor only, 3 both
bool g_lever_outside = false;        // the gear lever heard in every view (0.8), not in the cockpit only (FH6)
std::atomic<int> g_other_mix{1};     // a car that isn't the player's gets FH6's levels for such a car (fh6::Mix::
                                     // of_other; with FH6's mix on only). 0 = mixed like the player's car, as before
bool g_focus_known = false;          // the game's code is as expected where a group gets its Focus flag
std::atomic<int> g_low_cut{1};       // fh6::LowCut on each group's finished sound: FH6's master takes the rumble
                                     // under about 40 Hz off everything it plays. 1 = that, allowing for the 80 Hz
                                     // high-pass FH2's bank has on a car's engine (the default); 2 = that alone;
                                     // 0 = neither. The twenty-seventh and twenty-eighth builds had 0 by default
                                     // (measured in game, FH2's mixer already gives about FH6's low end), but heard
                                     // in game both ways the user preferred it on (2026-12-09), so 1 again from the
                                     // thirtieth build
std::atomic<int> g_fh6_eq{1};        // fh6::Fh6Eq: FH6's master equaliser steps where the low cut is, and the
                                     // exhaust's own in the player's car event (that one with FH6's mix on only)
// ... and two sounds of FH6's event that are made of the car's backfire sounds (with FH6's mix on only)
std::atomic<int> g_fh6_tone{1};      // fh6::Fh6Eq::kTone (the thirty-third build): 1 = FH6's brightness, a shelf of
                                     // +3.5 dB from 350 Hz on every group, where the low cut is; 0 = as before
std::atomic<int> g_shift_bang{1};    // the bang with an upshift at high revs on the throttle
std::atomic<int> g_overrun{1};       // the pops on the overrun, from 2,000 rpm with the throttle shut
std::atomic<int> g_cam_lope{1};      // FH6's cam lope: with a race camshaft the exhaust's level dips about twice a
                                     // second under 1,500 rpm (with FH6's mix on only). 1 = off the throttle only
                                     // (it leaves as the throttle opens), 2 = by the revs alone, as FH6's bank has it
std::atomic<int> g_grain_rules{1};   // fh6::Tune::rules: 1 = the engine's cycles and blends by the rules FH3's synth has
                                     // (the default), 0 = SynthWrapper's rules before 0.9.0
std::atomic<int> g_shift_lift{1};    // fh6::Shaping::lift_upshift: 1 = an upshift's lift reaches the synth (the
                                     // thirty-first build), so the engine dips for the shift as in FH6; 0 = held
std::atomic<int> g_rise_trim{1};     // the thirty-second build: 1 = the engine's sound goes into FH2's mixer 2.5 dB
                                     // lower (kRiseTrim), so the compressor on FH2's cars' bus (-27 dB, 4:1) squeezes
                                     // less of the rise from idle away and it comes out as FH6's; 0 = as before
constexpr float kRiseTrim = 0.75f;   // -2.5 dB: fitted to a recording of FH2 (the Integra's pull, 2026-12-08)
std::atomic<int> g_gear_rules{1};    // fh6::Tune::gear: 1 = FH3's gear change: the gear crack's envelope turns the set
                                     // down while the crack plays, and the volume after a gear change runs after
                                     // upshifts only (the default); 0 = as before 0.9.0
std::atomic<int> g_idle_revs{1};     // fh6::Tune::idle: 1 = under a set's MinRPM its sound follows the revs down, as
                                     // FH6 was recorded doing (the default); 0 = it stays at MinRPM
std::atomic<int> g_free_revs{1};     // fh6::Shaping::free_rpm_tau: 1 = with the clutch in or in neutral the revs are
                                     // followed quickly (the default); 0 = eased like in gear, as before 0.9.0
double g_free_rev_tau = 0.03;        // ... and how quickly (FreeRevMs)
std::atomic<int> g_rev_catch{1};     // fh6::Shaping::far_cents: 1 = in gear the rev easing quickens once the note is
                                     // more than g_rev_catch_cents behind (the default); 0 = as before 0.9.0
double g_rev_catch_cents = 100;      // ... (RevCatchUpCents)
std::atomic<int> g_blend_level{1};   // fh6::Tune::blend: 1 = while the on-throttle and off-throttle sound play together
                                     // their level is kept at what the two add up to apart (the default); 0 = left
std::atomic<int> g_even_level{1};    // fh6::Tune::even: 1 = where an emitter's own recordings play together (two rev
                                     // loops, the loops and the sweep) their level is kept at what they add up to
                                     // apart (the default); 0 = left as it comes
std::atomic<int> g_rate_trend{0};    // fh6::Drive::trend_tau: 1 = in gear the choice between loops and granular goes by
                                     // the revs' trend, eased over the Rev smoothing time, so the driveline's shuffle
                                     // doesn't flick it back and forth; 0 = by each block's change, as FH3's synth
                                     // takes it (the default: the trend brings the granular in later on a real move)
std::atomic<int> g_cinematic{0};     // fh6::Cinema: 1 = cinematic mode, every car boomy and loud as a film would mix it
                                     // (the lows lifted, the quiet parts brought up, driven into a soft ceiling, a
                                     // bigger tunnel, louder bangs and pops); 0 = off (the default), nothing touched
std::atomic<int> g_changeover{0};    // fh6::Tune::accdec: 1 = FH3's acc/dec changeover by the throttle. Tried and not
                                     // kept (ours judged the better by ear, 2026-12-05): an ini key only

// 0.8.0: the knobs. Each is a float in the ini and a slider on the Mods page; the mixer reads them every block, so a
// slider is heard at once. `key` is both the ini key and the setting's key.
enum Knob { K_GAIN, K_ENGINE, K_EXHAUST, K_INTAKE, K_TURBO, K_BOV, K_SUPER, K_TRANS, K_SHIFTER, K_CRACK, K_LIMITER,
            K_BACKFIRE, K_BACKFIRE_MORE, K_TBODY, K_TUNNEL, K_CABIN, K_REVERSE, K_STOCK, K_PITCH, K_TURBO_PITCH,
            K_RPM_SMOOTH, K_CINEMA, K_COUNT };
struct KnobDef {
    const char* key;
    const wchar_t* section;
    const char* label;
    const char* description;
    float def, min, max, step, scale;  // the slider: its range, and scale 100 shows 1.0 as 100
    int decimals;
    float hmin, hmax;                  // what the ini may hold (wider than the slider)
};
const KnobDef kKnobs[K_COUNT] = {
    {"Gain", L"SynthWrapper", "Engine sound volume", "How loud the whole engine sound is. 100 is FH6's level.",
     1.0f, 0.0f, 2.0f, 0.05f, 100.0f, 0, 0.0f, 8.0f},
    {"EngineGain", L"SynthWrapper", "Engine", "The engine itself. On most cars the exhaust is part of it.",
     1.0f, 0.0f, 2.0f, 0.05f, 100.0f, 0, 0.0f, 8.0f},
    {"ExhaustGain", L"SynthWrapper", "Exhaust",
     "Only for cars whose exhaust is a separate sound; on the others it is part of Engine.",
     1.0f, 0.0f, 2.0f, 0.05f, 100.0f, 0, 0.0f, 8.0f},
    {"IntakeGain", L"SynthWrapper", "Intake", "The intake's own sound.",
     1.0f, 0.0f, 2.0f, 0.05f, 100.0f, 0, 0.0f, 8.0f},
    {"TurboGain", L"Synth", "Turbo whistle", "The turbo's whistle, on cars whose sound has one.",
     1.0f, 0.0f, 2.0f, 0.05f, 100.0f, 0, 0.0f, 8.0f},
    {"BlowOffGain", L"Synth", "Blow-off valve", "The whoosh when you lift off under boost.",
     1.0f, 0.0f, 2.0f, 0.05f, 100.0f, 0, 0.0f, 8.0f},
    {"SuperchargerGain", L"Synth", "Supercharger whine", "The supercharger's whine, on cars that have one.",
     1.0f, 0.0f, 2.0f, 0.05f, 100.0f, 0, 0.0f, 8.0f},
    {"TransmissionGain", L"Synth", "Gearbox whine", "Straight-cut gear whine, on cars whose sound has it.",
     1.0f, 0.0f, 2.0f, 0.05f, 100.0f, 0, 0.0f, 8.0f},
    {"ShifterGain", L"Synth", "Gear lever", "The click of the gear lever or paddle on a gear change.",
     0.4f, 0.0f, 2.0f, 0.05f, 100.0f, 0, 0.0f, 8.0f},
    {"GearCrackGain", L"Synth", "Gear change crack", "The crack from the exhaust on a fast gear change.",
     1.0f, 0.0f, 2.0f, 0.05f, 100.0f, 0, 0.0f, 8.0f},
    {"LimiterGain", L"Synth", "Rev limiter", "How strongly the rev limiter is heard.",
     1.0f, 0.0f, 2.0f, 0.05f, 100.0f, 0, 0.0f, 8.0f},
    {"BackfireGain", L"Synth", "Backfires", "Pops from the exhaust when you lift off.",
     1.0f, 0.0f, 2.0f, 0.05f, 100.0f, 0, 0.0f, 8.0f},
    {"BackfireFollowUpChance", L"Synth", "Backfire follow-up pops", "How often a backfire is followed by more pops.",
     0.6f, 0.0f, 1.0f, 0.05f, 100.0f, 0, 0.0f, 1.0f},
    {"ThrottleBodyGain", L"Synth", "Throttle body", "The intake's snap on a quick stab of the throttle.",
     1.0f, 0.0f, 2.0f, 0.05f, 100.0f, 0, 0.0f, 8.0f},
    {"TunnelReverbGain", L"Synth", "Tunnel echo", "The car's echo in tunnels.",
     1.0f, 0.0f, 2.0f, 0.05f, 100.0f, 0, 0.0f, 8.0f},
    {"CabinGain", L"Synth", "Cabin sound", "The hum inside electric cars, in the cockpit view.",
     1.0f, 0.0f, 2.0f, 0.05f, 100.0f, 0, 0.0f, 8.0f},
    {"ReverseToneGain", L"Synth", "Reverse tone", "The warning tone some electric cars play in reverse.",
     0.5f, 0.0f, 2.0f, 0.05f, 100.0f, 0, 0.0f, 8.0f},
    {"StockMix", L"SynthWrapper", "Original FH2 sound",
     "How much of the car's FH2 engine sound plays under the FH6 one.",
     0.0f, 0.0f, 1.0f, 0.05f, 100.0f, 0, 0.0f, 4.0f},
    {"Pitch", L"Synth", "Engine pitch", "Plays the engine higher or lower. 100 is the car's own pitch.",
     1.0f, 0.8f, 1.25f, 0.01f, 100.0f, 0, 0.25f, 4.0f},
    {"TurboPitch", L"Synth", "Turbo pitch", "Plays the turbo whistle higher or lower.",
     1.0f, 0.5f, 2.0f, 0.05f, 100.0f, 0, 0.25f, 4.0f},
    {"RpmSmoothingMs", L"SynthWrapper", "Rev smoothing (ms)",
     "How quickly the sound follows the revs. Lower is sharper, higher is smoother.",
     150.0f, 50.0f, 400.0f, 10.0f, 1.0f, 0, 1.0f, 2000.0f},
    {"CinematicAmount", L"Synth", "Cinematic strength",
     "How far Cinematic mode goes: 100 is the full film sound, lower is milder. Does nothing with Cinematic mode off.",
     1.0f, 0.25f, 1.5f, 0.05f, 100.0f, 0, 0.0f, 2.0f},
};
std::atomic<float> g_knob[K_COUNT];
std::atomic<bool> g_knob_dirty[K_COUNT];     // changed on the Mods page and not yet in the ini
std::atomic<ULONGLONG> g_knob_changed{0};    // when a slider last moved
inline float knob(int k) { return g_knob[k].load(std::memory_order_relaxed); }
// An MSVC std::string as the game lays it out (x64): text inline when shorter than 16, else a pointer; size; capacity.
struct GameString {
    union {
        char buf[16];
        const char* ptr;
    };
    uint64_t size, capacity;
};
static_assert(sizeof(GameString) == 32, "std::string layout");

struct CarMap {
    std::string audio_name; // "PG_FOR_MustangGT500_13", or a pack car's own sound name "PG_FOR_MustangGTD25_FH6"
    std::string synth_name; // "FOR_MustangGTD_25"
    // 0.8.2: its audio, loaded when a group of it first needs a synth and freed a minute after nothing plays it
    // (worker thread only); ok: its .synth and files were all there at the start
    mutable std::shared_ptr<fh6::Car> car;
    mutable ULONGLONG unused_since = 0;
    mutable bool load_failed = false;
    bool ok = false;
    std::wstring dir;       // the folder its .synth and audio are in
    std::string base_audio; // 0.5.0: a pack car's base car sound name ("PG_FOR_MustangGT500_13"), or ""
    std::string from;       // where it's listed (for the log)
    std::unique_ptr<GameString> swap; // base_audio as the game's std::string, given to the path builder
    std::string swap_text;
    std::string car_media;  // 0.7.0: a pack car's media name (platform 2.9.0's 6th column), or ""
    bool renamed = false;   // 0.7.0: its engine's sound name was set by add_sql in fh2mod_init
    std::string game_name;  // 0.8.1: that name with "PG_": its base car's in another letter case; "" = audio_name
    std::unique_ptr<GameString> own; // 0.8.1: audio_name as the game's std::string, for its settings file's name
};
std::vector<CarMap> g_cars;

// `text` as a std::string of the game's (MSVC's layout); from 16 characters on it points into `text`, which has to
// stay where it is (a std::string's own buffer does when the string is moved)
std::unique_ptr<GameString> game_string(const std::string& text) {
    auto s = std::make_unique<GameString>();
    std::memset(s.get(), 0, sizeof(GameString));
    s->size = text.size();
    if (text.size() < 16) {
        std::memcpy(s->buf, text.c_str(), text.size() + 1);
        s->capacity = 15;
    } else {
        s->ptr      = text.c_str();
        s->capacity = text.size();
    }
    return s;
}

std::string narrow(const std::wstring& w) {
    std::string s;
    for (wchar_t c : w) s += static_cast<char>(c < 0x80 ? c : '?');
    return s;
}

float ini_float(const wchar_t* section, const wchar_t* key, const wchar_t* def, const std::wstring& ini) {
    wchar_t buf[64];
    GetPrivateProfileStringW(section, key, def, buf, 64, ini.c_str());
    return static_cast<float>(_wtof(buf));
}

void widen_key(const char* s, wchar_t* out, size_t cap) {
    size_t i = 0;
    for (; s[i] && i + 1 < cap; ++i) out[i] = static_cast<wchar_t>(static_cast<unsigned char>(s[i]));
    out[i] = 0;
}

// A knob's value from the ini: its default when the key is missing or isn't a number, kept inside its hard limits.
float ini_knob(const KnobDef& d, const std::wstring& ini) {
    wchar_t key[64], buf[64];
    widen_key(d.key, key, 64);
    GetPrivateProfileStringW(d.section, key, L"", buf, 64, ini.c_str());
    wchar_t* end = nullptr;
    double v     = wcstod(buf, &end);
    if (end == buf || v != v) v = d.def;
    return v < d.hmin ? d.hmin : v > d.hmax ? d.hmax : static_cast<float>(v);
}

void load_settings() {
    std::wstring ini = g_dir + L"\\SynthWrapper.ini";
    g_enabled        = GetPrivateProfileIntW(L"SynthWrapper", L"Enabled", 1, ini.c_str()) != 0;
    for (int k = 0; k < K_COUNT; ++k) g_knob[k].store(ini_knob(kKnobs[k], ini));
    g_capture_seconds = GetPrivateProfileIntW(L"SynthWrapper", L"CaptureSeconds", 0, ini.c_str());
    g_thr_tau = static_cast<float>(GetPrivateProfileIntW(L"SynthWrapper", L"ThrottleSmoothingMs", 60, ini.c_str())) / 1000.0f;
    // the synth's own knobs ([Synth]; the defaults are prototype B's)
    g_tune.rho         = ini_float(L"Synth", L"LoopRho", L"0.3", ini);
    g_tune.balance_tau = ini_float(L"Synth", L"BalanceMs", L"250", ini) / 1000.0;
    g_tune.rate_tau    = ini_float(L"Synth", L"RateMs", L"100", ini) / 1000.0;
    g_tune.accdec_tau  = ini_float(L"Synth", L"AccDecMs", L"80", ini) / 1000.0;
    g_tune.accdec_lo   = ini_float(L"Synth", L"AccDecThrottleLow", L"0.05", ini);
    g_tune.accdec_hi   = ini_float(L"Synth", L"AccDecThrottleHigh", L"0.35", ini);
    if (g_tune.rho < 0) g_tune.rho = 0;
    if (g_tune.rho > 1) g_tune.rho = 1;
    if (g_tune.balance_tau < 0.001) g_tune.balance_tau = 0.001;
    if (g_tune.rate_tau < 0.001) g_tune.rate_tau = 0.001;
    if (g_tune.accdec_tau < 0.001) g_tune.accdec_tau = 0.001;
    if (g_tune.accdec_hi <= g_tune.accdec_lo + 0.01) g_tune.accdec_hi = g_tune.accdec_lo + 0.01;
    if (g_thr_tau < 0.001f) g_thr_tau = 0.001f;
    g_shaping.rpm_tau       = knob(K_RPM_SMOOTH) / 1000.0;
    g_shaping.thr_tau       = g_thr_tau;
    g_shaping.shift_rpm_tau = ini_float(L"Synth", L"ShiftRpmMs", L"30", ini) / 1000.0;
    g_shaping.shift_window  = ini_float(L"Synth", L"ShiftWindowMs", L"300", ini) / 1000.0;
    if (g_shaping.shift_rpm_tau < 0.001) g_shaping.shift_rpm_tau = 0.001;
    if (g_shaping.shift_window < 0) g_shaping.shift_window = 0;
    g_use_rpm_scalar = GetPrivateProfileIntW(L"Synth", L"UseRpmScalar", 1, ini.c_str()) != 0;
    g_limiter_duck   = ini_float(L"Synth", L"LimiterDuck", L"0.0", ini);
    if (g_limiter_duck < 0) g_limiter_duck = 0;
    if (g_limiter_duck > 1) g_limiter_duck = 1;
    g_shaping.backfire_min_rpm = ini_float(L"Synth", L"BackfireMinRpm", L"4000", ini);
    g_shaping.tbody_min_rpm    = ini_float(L"Synth", L"ThrottleBodyMinRpm", L"3000", ini);
    g_tunnel_on       = GetPrivateProfileIntW(L"Synth", L"TunnelReverb", 1, ini.c_str()) != 0;
    g_tunnel.gain     = knob(K_TUNNEL);
    g_tunnel.decay_s  = ini_float(L"Synth", L"TunnelDecayMs", L"2800", ini) / 1000.0;
    g_tunnel.bass_db  = ini_float(L"Synth", L"TunnelBassDb", L"6", ini);
    g_tunnel_return   = GetPrivateProfileIntW(L"Synth", L"TunnelSendReturnId", 19, ini.c_str());
    if (g_tunnel.decay_s < 0.2) g_tunnel.decay_s = 0.2;
    if (g_tunnel.decay_s > 10) g_tunnel.decay_s = 10;
    // 0.8.0
    g_trans_scale = ini_float(L"Synth", L"TransmissionRpmScale", L"1.0", ini);
    if (!(g_trans_scale > 0.01f)) g_trans_scale = 1.0f;
    g_trans_norm = ini_float(L"Synth", L"TransmissionNormRpm", L"0", ini);
    if (!(g_trans_norm >= 0)) g_trans_norm = 0;
    g_interior_view = static_cast<int>(ini_float(L"Synth", L"CockpitView", L"2", ini));  // 0.8: InteriorView, 1
    g_fh6_mix.store(GetPrivateProfileIntW(L"Synth", L"Fh6Mix", 1, ini.c_str()) != 0 ? 1 : 0);
    int lm = GetPrivateProfileIntW(L"Synth", L"LimiterMode", 0, ini.c_str());
    g_limiter_mode.store(lm < 0 || lm > 3 ? 0 : lm);
    g_lever_outside = GetPrivateProfileIntW(L"Synth", L"GearLeverOutside", 0, ini.c_str()) != 0;
    g_other_mix.store(GetPrivateProfileIntW(L"Synth", L"OtherCarsMix", 1, ini.c_str()) != 0 ? 1 : 0);
    int low_cut = (int)GetPrivateProfileIntW(L"Synth", L"LowCut", 1, ini.c_str());
    g_low_cut.store(low_cut == 2 ? 2 : low_cut != 0 ? 1 : 0);
    g_fh6_eq.store(GetPrivateProfileIntW(L"Synth", L"Fh6Eq", 1, ini.c_str()) != 0 ? 1 : 0);
    g_fh6_tone.store(GetPrivateProfileIntW(L"Synth", L"Fh6Tone", 1, ini.c_str()) != 0 ? 1 : 0);
    g_shift_bang.store(GetPrivateProfileIntW(L"Synth", L"ShiftBang", 1, ini.c_str()) != 0 ? 1 : 0);
    g_overrun.store(GetPrivateProfileIntW(L"Synth", L"OverrunPops", 1, ini.c_str()) != 0 ? 1 : 0);
    int cam_lope = (int)GetPrivateProfileIntW(L"Synth", L"CamLope", 1, ini.c_str());
    g_cam_lope.store(cam_lope == 2 ? 2 : cam_lope != 0 ? 1 : 0);
    g_grain_rules.store(GetPrivateProfileIntW(L"Synth", L"GrainRules", 1, ini.c_str()) != 0 ? 1 : 0);
    g_changeover.store(GetPrivateProfileIntW(L"Synth", L"ThrottleChangeover", 0, ini.c_str()) == 1 ? 1 : 0);
    g_gear_rules.store(GetPrivateProfileIntW(L"Synth", L"GearRules", 1, ini.c_str()) == 0 ? 0 : 1);
    g_shift_lift.store(GetPrivateProfileIntW(L"Synth", L"ShiftLift", 1, ini.c_str()) == 0 ? 0 : 1);
    g_rise_trim.store(GetPrivateProfileIntW(L"Synth", L"RiseFromIdle", 1, ini.c_str()) == 0 ? 0 : 1);
    g_idle_revs.store(GetPrivateProfileIntW(L"Synth", L"IdleRevs", 1, ini.c_str()) == 0 ? 0 : 1);
    g_blend_level.store(GetPrivateProfileIntW(L"Synth", L"ChangeoverLevel", 1, ini.c_str()) == 0 ? 0 : 1);
    g_even_level.store(GetPrivateProfileIntW(L"Synth", L"CrossfadeLevel", 1, ini.c_str()) == 0 ? 0 : 1);
    g_rate_trend.store(GetPrivateProfileIntW(L"Synth", L"RateTrend", 0, ini.c_str()) == 0 ? 0 : 1);
    g_cinematic.store(GetPrivateProfileIntW(L"Synth", L"Cinematic", 0, ini.c_str()) == 0 ? 0 : 1);
    g_free_revs.store(GetPrivateProfileIntW(L"Synth", L"FreeRevs", 1, ini.c_str()) == 0 ? 0 : 1);
    g_free_rev_tau = ini_float(L"Synth", L"FreeRevMs", L"30", ini) / 1000.0;
    if (g_free_rev_tau < 0.001) g_free_rev_tau = 0.001;
    g_rev_catch.store(GetPrivateProfileIntW(L"Synth", L"RevCatchUp", 1, ini.c_str()) == 0 ? 0 : 1);
    g_rev_catch_cents = ini_float(L"Synth", L"RevCatchUpCents", L"100", ini);
    if (g_rev_catch_cents < 20) g_rev_catch_cents = 20;
    g_backfire_source.store(GetPrivateProfileIntW(L"Synth", L"BackfireSource", 0, ini.c_str()) != 0 ? 1 : 0);
    int tl = static_cast<int>(ini_float(L"Synth", L"TransmissionLevel", L"-1", ini));
    g_trans_level.store(tl < -2 || tl > 3 ? -1 : tl);
    g_shift_volume = GetPrivateProfileIntW(L"Synth", L"ShiftVolume", 1, ini.c_str()) != 0;
    g_dsc_selector = static_cast<int>(ini_float(L"Synth", L"PositiveDisplacementSelector", L"1", ini));
    g_shaping.bov_min_boost = ini_float(L"Synth", L"BlowOffMinBoost", L"0.35", ini);
    if (!(g_shaping.bov_min_boost >= 0)) g_shaping.bov_min_boost = 0;
    g_bov_medium = ini_float(L"Synth", L"BlowOffMediumBoost", L"0.55", ini);
    g_bov_large  = ini_float(L"Synth", L"BlowOffLargeBoost", L"0.8", ini);
    if (g_capture_seconds < 0) g_capture_seconds = 0;
    if (g_capture_seconds > 120) g_capture_seconds = 120;

    std::vector<wchar_t> sec(32768);
    DWORD n = GetPrivateProfileSectionW(L"Cars", sec.data(), static_cast<DWORD>(sec.size()), ini.c_str());
    for (const wchar_t* p = sec.data(); p < sec.data() + n && *p; p += wcslen(p) + 1) {
        std::wstring line(p);
        size_t eq = line.find(L'=');
        if (line[0] == L';' || eq == std::wstring::npos) continue;
        CarMap c;
        c.audio_name = narrow(line.substr(0, eq));
        c.synth_name = narrow(line.substr(eq + 1));
        c.dir        = g_dir + L"\\EngineSynth";
        c.from       = "SynthWrapper.ini";
        g_cars.push_back(std::move(c));
    }
    // 0.5.0: car packs' engine sounds, as the platform lists them in fh2-mods\platform-engine-synths.txt:
    //   <sound name> TAB <base car's sound name> TAB <folder> TAB <.synth name without extension> TAB <pack>
    //   [TAB <car's media name>: platform 2.9.0, for 0.7.0's rename]
    std::wstring list = g_dir.substr(0, g_dir.find_last_of(L"\\/")) + L"\\platform-engine-synths.txt";
    std::string text;
    HANDLE h = CreateFileW(list.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        LARGE_INTEGER size{};
        GetFileSizeEx(h, &size);
        text.resize(static_cast<size_t>(size.QuadPart));
        DWORD got = 0;
        if (!text.empty() && !ReadFile(h, text.data(), static_cast<DWORD>(text.size()), &got, nullptr)) text.clear();
        CloseHandle(h);
    }
    size_t pos = 0;
    while (pos < text.size()) {
        size_t nl = text.find('\n', pos);
        std::string l = text.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
        pos = nl == std::string::npos ? text.size() : nl + 1;
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        std::vector<std::string> f;
        for (size_t a = 0;;) {
            size_t t = l.find('\t', a);
            f.push_back(l.substr(a, t == std::string::npos ? std::string::npos : t - a));
            if (t == std::string::npos) break;
            a = t + 1;
        }
        if (f.size() < 4 || f[0].empty() || f[3].empty()) continue;
        CarMap c;
        c.audio_name = f[0];
        c.base_audio = f[1];
        std::wstring dir;
        for (unsigned char ch : f[2]) dir += static_cast<wchar_t>(ch); // the platform writes it as ANSI-safe text
        c.dir        = dir;
        c.synth_name = f[3];
        c.from       = "car pack " + (f.size() > 4 ? f[4] : std::string("?"));
        c.car_media  = f.size() > 5 ? f[5] : std::string();
        bool dupe    = false;
        for (auto& o : g_cars) dupe |= o.audio_name == c.audio_name;
        if (dupe) {
            continue; // SynthWrapper.ini's line wins
        }
        g_cars.push_back(std::move(c));
    }
    for (auto& c : g_cars)
        if (!c.base_audio.empty()) {
            c.swap_text = c.base_audio;
            c.swap      = game_string(c.swap_text);
        }
}

// Worker thread, before any group can ask: checks each listed car's manifest and audio files (0.8.2: the audio
// itself loads when the car is first heard).
void load_cars() {
    for (auto& c : g_cars) {
        fh6::Car probe;
        std::string err;
        if (!fh6::load_car(c.dir, c.synth_name, probe, err, true)) {
            logf("%s (%s): %s.synth didn't load (%s), so that car keeps its %s sound", c.audio_name.c_str(), c.from.c_str(),
                 c.synth_name.c_str(), err.c_str(), c.base_audio.empty() ? "own" : "base car's");
            continue;
        }
        if (!c.base_audio.empty())
            logf("%s (%s) is a car pack's own engine sound: its events are %s's", c.audio_name.c_str(), c.from.c_str(),
                 c.base_audio.c_str());
        logf("%s plays %s.synth (%zu set(s)); its audio loads when the car is first heard", c.audio_name.c_str(),
             c.synth_name.c_str(), probe.sets.size());
        c.ok = true;
    }
}

// 0.8.2: a car's audio, when a group of it first needs a synth (worker thread). A car whose audio fails keeps its
// stock sound for the rest of the session.
bool load_audio(const CarMap& c) {
    if (c.load_failed) return false;
    ULONGLONG t0 = GetTickCount64();
    auto car     = std::make_shared<fh6::Car>();
    std::string err;
    if (!fh6::load_car(c.dir, c.synth_name, *car, err)) {
        c.load_failed = true;
        logf("%s (%s): %s.synth's audio didn't load (%s), so that car keeps its %s sound", c.audio_name.c_str(),
             c.from.c_str(), c.synth_name.c_str(), err.c_str(), c.base_audio.empty() ? "own" : "base car's");
        return false;
    }
    {
        std::string chans;
        for (auto& s : car->sets) {
            size_t loops = 0;
            for (auto& e : s.emitters) loops += e.loops.size();
            chans += " " + s.channel + " (" + std::to_string(s.emitters.size()) + " emitter(s), " + std::to_string(loops) + " loops)";
        }
        logf("%s plays %s.synth: %.1f MB loaded in %llu ms;%s; %zu gear crack(s), %zu limiter bounce(s), "
             "%zu backfire(s), %zu throttle body sound(s), RPM scalar %.2f", c.audio_name.c_str(), c.synth_name.c_str(),
             car->bytes / 1048576.0, static_cast<unsigned long long>(GetTickCount64() - t0), chans.c_str(), car->cracks.size(),
             car->limiters.size(), car->backfires.size(), car->tbodies.size(), car->rpm_scalar);
        size_t bov_shots = 0;
        for (auto& b : car->bovs) bov_shots += b.shots.size();
        if (!car->bovs.empty() || !car->gears_in.empty() || !car->gears_out.empty() || !car->avas.empty())
            logf("%s also has %zu blow-off bank(s) (%zu sound(s)), %zu gear lever sound(s) for inside and %zu for outside, "
                 "%s", c.audio_name.c_str(), car->bovs.size(), bov_shots, car->gears_in.size(), car->gears_out.size(),
                 car->avas.empty() ? "no reverse tone" : "a reverse tone");
    }
    c.car          = std::move(car);
    c.unused_since = 0;
    return true;
}

// 0.5.0: any listed car (synth loaded or not), for the name swap; by the name the game has for its sound
const CarMap* listed(const char* game_name) {
    for (const auto& c : g_cars)
        if ((c.game_name.empty() ? c.audio_name : c.game_name) == game_name) return &c;
    return nullptr;
}

const CarMap* car_for(const char* game_name) {
    const CarMap* c = listed(game_name);
    return c && c->ok ? c : nullptr;
}

// ---- FMOD Studio EventInstance::getChannelGroup, rebuilt ------------------------------------------------

using GetSystemFn = int (*)(uint32_t handle, void** sys);
using LockFn      = int (*)(void** scope, void* sys);
using UnlockFn    = int (*)(void** scope);
using InlineFn    = bool (*)(void* async);
using AllocFn     = int (*)(void* allocator, void** out, uint32_t size);
using ExecFn      = int (*)(void* async, void* cmd);

int studio_get_channel_group(uint64_t event, void** out_group) {
    *out_group      = nullptr;
    uint32_t handle = static_cast<uint32_t>(event);
    void* sys       = nullptr;
    int r           = at<GetSystemFn>(RVA_STUDIO_GET_SYSTEM)(handle, &sys);
    if (r != 0) return r;
    uint8_t initialised = 0;
    if (!read(reinterpret_cast<uintptr_t>(sys) + 0xFD, initialised)) return -2;
    if (!initialised) return 0x65;
    void* scope = nullptr;
    r           = at<LockFn>(RVA_STUDIO_LOCK)(&scope, sys);
    if (r == 0) {
        void* async = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(sys) + 0x78);
        void* cmd   = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(async) + 0x200);
        if (!at<InlineFn>(RVA_STUDIO_INLINE_CMD)(async))
            r = at<AllocFn>(RVA_STUDIO_ALLOC_CMD)(*reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(async) + 0x1E8), &cmd, 0x20);
        if (r == 0 && cmd) {
            uintptr_t c                            = reinterpret_cast<uintptr_t>(cmd);
            *reinterpret_cast<uint64_t*>(c + 8)    = 0;
            *reinterpret_cast<uintptr_t*>(c)       = g_base + RVA_CMD_GETCHANNELGROUP_VT;
            *reinterpret_cast<uint32_t*>(c + 8)    = 0x20;
            *reinterpret_cast<uint32_t*>(c + 0x10) = handle;
            *reinterpret_cast<void**>(c + 0x18)    = nullptr;
            r = at<ExecFn>(RVA_STUDIO_EXEC_CMD)(async, cmd);
            if (r == 0) *out_group = *reinterpret_cast<void**>(c + 0x18);
        } else if (r == 0) {
            r = -3;
        }
        at<UnlockFn>(RVA_STUDIO_UNLOCK)(&scope);
    }
    return r;
}

int get_channel_group(uint64_t event, void** out_group) {
    __try {
        return studio_get_channel_group(event, out_group);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *out_group = nullptr;
        return -1;
    }
}

// ---- FMOD calls ------------------------------------------------------------------------------------------

using CreateDspFn = int (*)(void* system, const void* desc, void** dsp);
using CcSysFn     = int (*)(void* cc, void** system);
using AddDspFn    = int (*)(void* cc, int index, void* dsp, void** connection);
using NumDspsFn   = int (*)(void* cc, int* n);
using SetActiveFn = int (*)(void* dsp, bool active);
using WetDryFn    = int (*)(void* dsp, float wet, float dry);
using CcFloatFn   = int (*)(void* cc, float* value);
using CcGetDspFn  = int (*)(void* cc, int index, void** dsp);
using NParamsFn   = int (*)(void* dsp, int* n);
using GetFloatFn  = int (*)(void* dsp, int index, float* value, char* valuestr, int valuestrlen);
using DspInfoFn   = int (*)(void* dsp, char* name, unsigned* version, int* channels, int* cw, int* ch);
using MasterGroupFn = int (*)(void* system, void** group);

// FMOD_DSP_DESCRIPTION for plugin SDK 105, the layout of the exe's own PG Engine Synth description (0x142E711E0).
struct FmodDspDesc {
    unsigned sdk;
    char name[32];
    unsigned version;
    int inputs, outputs;
    void *create, *release, *reset, *read, *process, *setposition;
    int numparameters;
    void** paramdesc;
    void *setfloat, *setint, *setbool, *setdata, *getfloat, *getint, *getbool, *getdata;
    void *shouldiprocess, *userdata, *sys_register, *sys_deregister, *sys_mix;
};
static_assert(offsetof(FmodDspDesc, create) == 48 && offsetof(FmodDspDesc, paramdesc) == 104, "FMOD_DSP_DESCRIPTION layout");
// FMOD_DSP_STATE: +0 the DSP instance, +8 plugindata (ours: the SynthInst).
constexpr uintptr_t OFF_STATE_PLUGINDATA = 8;

// ---- a car's live values (0.8.0) ----------------------------------------------------------------------------
// The game keeps a car's sound values on three objects: the gear, its ratio and the gearbox's speed on the Engine
// group, the turbo and supercharger on the Intake group, the backfire flag on the Exhaust group. Each group's update
// writes what it has here, and every synth of the car reads it (the mixer thread, so all atomics). A slot belongs to
// a car (the key the path builder gives); the least recently fed one is taken when all are in use.
struct CarLive {
    std::atomic<uintptr_t> key{0};
    std::atomic<ULONGLONG> used{0};
    std::atomic<bool> have_gear{false}, have_intake{false}, have_exhaust{false};
    std::atomic<int> gear{0};
    std::atomic<float> gear_ratio{0}, trans_rpm{0};
    std::atomic<float> turbo{-1}, super_rpm{0};  // turbo: 0..1, or -1 when the game's value isn't usable
    std::atomic<int> turbo_level{0}, super_level{-1}, super_kind{0};
    std::atomic<int> backfires{0}, missed{0};    // counts of the game's Backfire and MissedShift flags going up
    // for the log
    std::atomic<float> turbo_min{1e9f}, turbo_max{-1e9f}, trans_min{1e9f}, trans_max{-1e9f}, ratio_min{1e9f},
        ratio_max{-1e9f};
    std::atomic<int> views{0};      // bit n: camera view n was seen
    std::atomic<int> view_now{-1}, view_said{-1}, view_lines{0};  // 0.9.0: the view now, and the last one logged
    std::atomic<int> focus_now{-1}, focus_said{-1}, focus_lines{0};  // the same for the game's Focus (OFF_FOCUS)
    std::atomic<int> turbo_src{0};  // what drives the turbo set: 1 the game's TurboRPM, 2 the spool model
    std::atomic<float> spool_now{0};
    std::atomic<int> bovs{0}, levers{0};
    std::atomic<uint64_t> sig{0};   // the worker's: what its last log line said
    std::atomic<int> lines{0};
};
constexpr int kLives = 32;
CarLive g_live[kLives];

void reset_live(CarLive& l, bool keep_counts) {
    l.have_gear.store(false);
    l.have_intake.store(false);
    l.have_exhaust.store(false);
    l.gear.store(0);
    l.gear_ratio.store(0);
    l.trans_rpm.store(0);
    l.turbo.store(-1);
    l.super_rpm.store(0);
    l.turbo_level.store(0);
    l.super_level.store(-1);
    l.super_kind.store(0);
    if (!keep_counts) {  // a synth takes the first count it sees without popping, so the same car keeps its counts
        l.backfires.store(0);
        l.missed.store(0);
        l.lines.store(0);
    }
    l.turbo_min.store(1e9f);
    l.turbo_max.store(-1e9f);
    l.trans_min.store(1e9f);
    l.trans_max.store(-1e9f);
    l.ratio_min.store(1e9f);
    l.ratio_max.store(-1e9f);
    l.views.store(0);
    l.turbo_src.store(0);
    l.spool_now.store(0);
    l.bovs.store(0);
    l.levers.store(0);
    l.sig.store(0);
}

// ---- one synth DSP ----------------------------------------------------------------------------------------
// Allocated per DSP and never freed: the mixer may still call a DSP whose group has moved on (a rebuilt event keeps
// its old DSP), and then it just plays silence.

// 0.8.0: a set played beside the group's main one: the exhaust, the transmission, the supercharger, the turbo, the
// cabin sets.
constexpr int kExtras = 4;
enum Part { P_NONE, P_EXHAUST, P_TRANS, P_TURBO, P_DSC, P_CSC };
struct Extra {
    const fh6::Set* set = nullptr;
    int src = 0;         // what drives it: 0 the engine's revs, 1 the gearbox's output shaft, 2 the turbo's speed
    int knob = K_ENGINE; // its volume slider
    int route = 0;       // 0 every speaker, 1 the left one only, 2 the right one only
    bool cabin = false;  // heard in the cockpit view only
    int part = P_NONE;   // 0.9.0: which of FH6's parts it is, for the mix
    double scale = 1;    // src 2: the turbo's 0..1 times this is the set's control value
    fh6::Control control;
    fh6::Ctl prev;
    fh6::Voice voice;
    fh6::Spool spool;
    double fade = 0;
    bool started = false;
    std::vector<float> buf;
    fh6::Fh6Eq eq{fh6::Fh6Eq::kExhaust};  // the exhaust's equaliser in FH6's event (P_EXHAUST only)
};

struct SynthInst {
    char name[64];
    int channel;
    const char* channel_name;
    const fh6::Set* set; // null: no main set here (the Exhaust group: its sound plays in the Engine group's synth)
    const fh6::Car* car = nullptr;
    std::shared_ptr<const fh6::Car> hold;  // 0.8.2: keeps car loaded; dropped 2 s after the synth goes quiet (worker)
    double redline;
    std::atomic<float> target_rpm{0}, target_thr{0};
    std::atomic<float> clutch{0}, pos_torque{0}, neg_torque{0};  // 0.3.0: the group's +0x6C, +0x5C, +0x60
    std::atomic<int> gear{0};                                     // and +0x84 (the Engine group's only)
    std::atomic<float> boost{0};                                  // 0.4.0: +0x64
    std::atomic<int> view{-1};                                    // 0.8.0: +0x70
    std::atomic<int> focus{-1};                                   // +0x74: 1 the player's car, 0 another, -1 not known
    std::atomic<CarLive*> live{nullptr};                          // 0.8.0: the car's shared values
    std::atomic<bool> orphan{false};
    // mixer thread
    bool started = false;
    fh6::Shaping shaping;
    fh6::Shaper shaper;
    fh6::GameIn last_in;
    fh6::Events last_ev;
    fh6::Control control;
    fh6::Ctl prev;
    fh6::Voice voice;
    int src = 0;         // 0.8.0: what drives the main set (as Extra::src)
    double scale = 1;
    fh6::Spool spool;
    int main_knob = K_ENGINE;
    // 0.4.0: a second set in the same group; 0.8.0: up to four
    Extra extra[kExtras];
    int n_extra = 0;
    bool routed = false;            // an extra plays on one side only
    std::vector<float> bufL, bufR;
    double trans = 0;               // the gearbox's speed, eased
    bool trans_started = false;
    // 0.8.0: sounds outside the grain sets
    const fh6::Car::Bank* bov_bank = nullptr;  // the medium one (or the nearest the car has)
    const fh6::Car::Bank* bov_sized[3] = {nullptr, nullptr, nullptr};  // FH6's small, medium and large
    fh6::Shots bov, shifter;
    fh6::LoopTone avas;
    uint32_t rng = 0x2545F491u;
    double lever_gap = 1e9;         // seconds since the last gear lever sound
    // 0.9.0: FH6's mix. The levels are the car's parts' as the synth was made.
    fh6::MixFollow follow;
    int exhaust_level = 0, turbo_level = 1, super_level = 0, trans_level = 0;
    int cam_level = 0;              // the Engine group's own level, which is the camshaft's (the game's level record
                                    // is filled at game+0xF77FB0: the Engine group's from the car's part 12)
    bool bov_centrifugal = false;
    double other = 0;               // how far the mix is FH6's for a car that isn't the player's (0 to 1, eased)
    bool other_started = false;
    bool own_exhaust = false;       // the exhaust is a set of its own here
    int main_part = 0;              // the main set: 0 the engine or the intake, 1 the engine with the exhaust recorded
                                    // into it, 2 an exhaust set (FH6's electric cars)
    double lowest = 0;              // the lowest revs the main set was recorded at
    std::vector<float> key;         // the main voice's key for the exhaust's compressor
    std::vector<float> buf;
    bool armed = false;  // 0.2.1: has pulled at full throttle (recording trigger)
    double full_ms = 0;
    // diagnostics
    std::atomic<uint64_t> reads{0}, us_sum_x10{0};
    std::atomic<uint32_t> peak_bits{0}, us_max_x10{0}, reads_since{0};
    std::atomic<int> channels{0};
    std::atomic<float> share{0}, acc{0}, limiter{0};
    // 0.6.0: the game's tunnel send level for this group (0..1, written from its update) and our reverb
    std::atomic<float> tunnel{0};
    fh6::TunnelVerb tv;
    bool tv_on = false;
    fh6::Cinema cine;  // 0.9.0: cinematic mode, on this group's finished sound
    fh6::LowCut lc, lc_l, lc_r;  // FH6's low cut: the group's sound before cinematic mode, the cabin's two sides
    fh6::LowCut lc_lev;          // ... and the gear lever, which joins after cinematic mode
    fh6::Fh6Eq eq, eq_l, eq_r, eq_lev;  // FH6's master equaliser steps, where the low cut is
    // FH6's brightness (Fh6Tone), after them
    fh6::Fh6Eq tone{fh6::Fh6Eq::kTone}, tone_l{fh6::Fh6Eq::kTone}, tone_r{fh6::Fh6Eq::kTone}, tone_lev{fh6::Fh6Eq::kTone};
    std::vector<float> lev;      // the gear lever's sound on its way through the cut
};

// Does this synth make any sound of its own? (The Exhaust group's doesn't: it only mutes the stock loops.)
inline bool sounds(const SynthInst* s) { return s->set || s->n_extra > 0 || s->bov_bank; }

// What drives a set and how (the core's, so the offline test runs the same code).
using fh6::Drive;
using fh6::drive_set;
using fh6::src_of;
using fh6::top_of;

thread_local SynthInst* t_pending = nullptr;  // the instance createDSP's create callback attaches
double g_qpc_us = 0, g_qpc_ms = 0;

int synth_create(void* state) {
    *reinterpret_cast<SynthInst**>(reinterpret_cast<uintptr_t>(state) + OFF_STATE_PLUGINDATA) = t_pending;
    return 0;
}

void capture_block(SynthInst* s, const float* mono, unsigned n, const fh6::Ctl& c, float us); // below

// FMOD's mixer thread. Renders the synth (mono) into every channel of the block; the input (the event's stock loops)
// is dropped, or kept at StockMix. 0.8.0: every set of the group (the main one and its extras) is driven from one
// Drive, by its own source; the knobs are read here, so a slider is heard in the next block.
int synth_read(void* state, float* in, float* out, unsigned length, int inchannels, int*) {
    SynthInst* s = nullptr;
    read(reinterpret_cast<uintptr_t>(state) + OFF_STATE_PLUGINDATA, s);
    if (!out) return 0;
    constexpr auto rx = std::memory_order_relaxed;
    int ch    = inchannels < 1 ? 1 : inchannels > 32 ? 32 : inchannels;
    float dry = knob(K_STOCK);
    if (!s || s->orphan.load(rx) || length > 16384 || !sounds(s)) {
        if (inchannels < 1) return 0;
        size_t total = static_cast<size_t>(length) * inchannels;
        // a live synth with no sound of its own (the Exhaust group's) lets the stock loops through at StockMix
        if (s && !s->orphan.load(rx) && length <= 16384 && in && dry > 0) {
            for (size_t i = 0; i < total; ++i) out[i] = dry * in[i];
        } else {
            std::memset(out, 0, total * sizeof(float));
        }
        return 0;
    }
    s->reads.fetch_add(1, rx);
    s->channels.store(inchannels, rx);
    LARGE_INTEGER q0, q1;
    QueryPerformanceCounter(&q0);

    const int n = static_cast<int>(length);
    fh6::GameIn gin{s->target_rpm.load(rx), s->target_thr.load(rx), s->clutch.load(rx), s->pos_torque.load(rx),
                   s->neg_torque.load(rx), s->gear.load(rx), s->boost.load(rx)};
    gin.view   = s->view.load(rx);
    CarLive* l = s->live.load(rx);
    if (l) {  // the gear is the Engine group's, the turbo the Intake group's, backfires the Exhaust group's
        if (l->have_gear.load(rx)) {
            gin.gear       = l->gear.load(rx);
            gin.gear_ratio = l->gear_ratio.load(rx);
            gin.trans_rpm  = l->trans_rpm.load(rx);
        }
        if (l->have_intake.load(rx)) gin.turbo = l->turbo.load(rx);
        if (l->have_exhaust.load(rx)) gin.backfires = l->backfires.load(rx);
    }
    double dt = static_cast<double>(length) / fh6::kRate;
    s->shaping.rpm_tau         = knob(K_RPM_SMOOTH) / 1000.0;
    s->shaping.free_rpm_tau    = g_free_revs.load(rx) ? g_free_rev_tau : 0;
    s->shaping.far_cents       = g_rev_catch.load(rx) ? g_rev_catch_cents : 0;
    s->shaping.backfire_source = g_backfire_source.load(rx);
    // the rev limiter from the engine's own sound: the Rev limiter slider is how far each fuel cut shuts the throttle
    const int lmode        = g_limiter_mode.load(rx);
    s->shaping.cut_through = lmode == 0;
    s->shaping.thr_direct  = g_changeover.load(rx) == 1;
    s->shaping.lift_upshift = g_shift_lift.load(rx) != 0;
    s->shaping.cut_depth   = knob(K_LIMITER);
    double rpm = 0, thr = 0;
    fh6::Events ev;
    s->shaper.step(gin, dt, s->shaping, (s->set ? s->set->get("LimiterBlendDuration", 200) : 200.0) / 1000.0, rpm, thr,
                   ev);

    Drive d;
    d.rpm   = rpm;
    d.thr   = thr;
    d.dt    = dt;
    d.boost = s->shaper.boost();
    d.nrpm  = fh6::clamp01(rpm / s->redline);
    double tr = std::fabs(gin.trans_rpm) * g_trans_scale;  // negative in reverse
    if (!(tr < 1e6)) tr = 0;
    if (!s->trans_started) {
        s->trans         = tr;
        s->trans_started = true;
    } else {
        s->trans += (tr - s->trans) * (1 - std::exp(-dt / s->shaping.rpm_tau));
    }
    d.trans  = s->trans;
    d.ntrans = fh6::clamp01(d.trans / (g_trans_norm > 0 ? g_trans_norm : s->redline));
    d.ntrans_shaft = d.ntrans;  // 0.8.2: the whine's own, always the game's (it moves on every car seen once driven)
    // Until the game's TransmissionRPM has been seen to move, NormTransmissionRPM curves stay at their top, as before
    // 0.8.0 (which ignored them): a car that hasn't moved yet, or a game that never drives the value, keeps its sound.
    // 0.8.2: not for a gearbox whine (ntrans_shaft): held at the top, it played at idle until the car moved off.
    if (!l || !(l->trans_max.load(rx) - l->trans_min.load(rx) > 1.0f)) d.ntrans = 1;
    // the game's TurboRPM counts once it has been seen to move (most FH2 cars' banks don't use it)
    if (l && gin.turbo >= 0 && l->turbo_max.load(rx) - l->turbo_min.load(rx) > 0.02f) d.game_turbo = gin.turbo;
    d.shift_ms    = g_gear_rules.load(rx) == 1 ? s->shaper.since_upshift_ms() : s->shaper.since_shift_done_ms();
    d.pitch       = knob(K_PITCH);
    d.turbo_pitch = knob(K_TURBO_PITCH);
    d.shift_volume = g_shift_volume;
    d.accdec_tau   = ev.accdec_tau;
    d.trend_tau    = g_rate_trend.load(rx) && ev.in_gear ? s->shaping.rpm_tau : 0;

    // 0.9.0: FH6's own mix: each part's level as FH6's car event sets it (fh6::Mix), every block. The view is FH6's:
    // the cockpit is 2, the other close one (bonnet, bumper) 1, and the rest count as the chase cameras (the game
    // itself plays its view 3 as view 0). Off: every gain is 1, which is 0.8's mix.
    // Twenty-third build: a car that isn't the player's (the game's Focus is 0 for it) gets the levels FH6's event
    // for such a car gives each part (OtherCarsMix), eased over a fifth of a second where a car changes hands. It
    // has no cockpit. Where the game's FH2 event places it and how loud it is for its distance stay the game's.
    const bool other_car = g_fh6_mix.load(rx) && g_other_mix.load(rx) && s->focus.load(rx) == 0;
    {
        const double want = other_car ? 1.0 : 0.0, step = dt / 0.2;
        if (!s->other_started) s->other = want, s->other_started = true;
        else s->other += want > s->other ? std::fmin(step, want - s->other) : -std::fmin(step, s->other - want);
    }
    const bool cockpit = !other_car && (g_interior_view < 0 || gin.view == g_interior_view);
    fh6::Mix mx;
    if (g_fh6_mix.load(rx)) {
        s->follow.step(rpm, gin.neg_torque, ev.cut || ev.limiter > 0, s->redline, s->lowest, dt);
        fh6::MixIn mi;
        mi.view = g_interior_view < 0 ? fh6::mix::view03(gin.view) : cockpit ? 2 : gin.view == 1 || gin.view == 2 ? 1 : 3;
        mi.rpm           = rpm;
        mi.thr           = thr;
        mi.boost         = d.boost;
        mi.nrpm          = d.nrpm;
        mi.idle_nrpm     = s->follow.idle_nrpm(rpm, s->redline);
        mi.neg_torque    = s->follow.neg;
        mi.exhaust_level = s->exhaust_level;
        mi.turbo_level   = s->turbo_level;
        mi.super_level   = s->super_level;
        mi.trans_level   = s->trans_level;
        mi.shift_thr     = ev.thr_recent;
        mi.overrun_turbo = l ? l->turbo_level.load(rx) : 0;
        int cam_lope     = g_cam_lope.load(rx);
        mi.cam_level     = cam_lope ? s->cam_level : 0;
        mi.lope_rule     = cam_lope == 2 ? 2 : 1;
        mx               = fh6::Mix::of(mi);
        if (s->other > 0) {
            mi.other = true;
            if (s->other >= 1) mx = fh6::Mix::of(mi);
            else mx.toward(fh6::Mix::of(mi), s->other);
        }
    }
    // 0.9.0: cinematic mode. Its strength follows the switch's fade, so nothing jumps when it is switched
    const bool cinematic = g_cinematic.load(rx) != 0;
    const double cine    = knob(K_CINEMA) * s->cine.mix();
    if (cine > 0) mx.cinema(cine);
    const double gain = knob(K_GAIN) * mx.master;
    // FH6's compressor on the exhaust: the limiter's sounds and the backfires push it down (the Rev limiter slider
    // is also how far); where the exhaust is recorded into the Engine set, that set, less far
    // (FH6's event for a car that isn't the player's has no compressor)
    const double duck = (lmode == 1 ? 0.0 : std::fmin(static_cast<double>(knob(K_LIMITER)), 2.0)) * (1 - s->other);

    if (s->buf.size() < length) s->buf.resize(length);  // reserved at 16384 when made, so this never allocates
    if (s->lev.size() < length) s->lev.resize(length);  // the same
    fh6::Ctl cur;
    if (s->set) {
        s->voice.tune.rules = g_grain_rules.load(rx);
        s->voice.tune.accdec = g_changeover.load(rx);
        s->voice.tune.gear = g_gear_rules.load(rx);
        s->voice.tune.idle = g_idle_revs.load(rx);
        s->voice.tune.blend = g_blend_level.load(rx);
        s->voice.tune.even = g_even_level.load(rx);
        cur = drive_set(*s->set, s->src, s->scale, s->control, s->spool, s->voice.tune, d);
        if (!s->started) {
            s->prev    = cur;
            s->started = true;
        }
        s->voice.gain          = gain * knob(s->main_knob) *
                                 (s->main_part == 1 ? mx.merged : s->main_part == 2 ? mx.exhaust : mx.engine);
        s->voice.shot_gain     = gain;  // the one-shots have their own sliders, so they don't follow the group's
        s->voice.crack_gain    = knob(K_CRACK);
        s->voice.limiter_gain  = knob(K_LIMITER);
        s->voice.backfire_gain = knob(K_BACKFIRE) * mx.backfire;
        s->voice.limiter_heard = lmode == 1 || lmode == 3 ? 1.0 : 0.0;
        s->voice.key_out       = s->own_exhaust && duck > 0 ? s->key.data() : nullptr;
        s->voice.duck_depth    = s->own_exhaust || s->channel != 0 ? 0.0 : s->main_part == 1 ? 0.4 * duck : s->main_part == 2 ? duck : 0.0;
        s->voice.tbody_gain    = knob(K_TBODY);
        s->voice.backfire_more = knob(K_BACKFIRE_MORE);
        // FH6's upshift and overrun: with FH6's mix only, and by the two switches; they follow the Backfire slider
        s->voice.crack_mix      = mx.crack;
        s->voice.bang_gain      = g_shift_bang.load(rx) ? knob(K_BACKFIRE) * mx.bang : 0.0;
        s->voice.bang_pitch     = mx.bang_pitch;
        s->voice.overrun_gain   = g_overrun.load(rx) ? knob(K_BACKFIRE) * mx.overrun : 0.0;
        s->voice.overrun_pitch  = mx.overrun_pitch;
        s->voice.overrun_bright = mx.overrun_bright;
        s->voice.overrun_chance = mx.overrun_chance;
        // FH6's cam lope is on the Exhaust set's track: an exhaust set played as the engine has it. An engine with
        // the exhaust recorded into it has none, as in FH6, where such a car plays no Exhaust set
        s->voice.lope = fh6::mix::Lope{};
        if (s->channel == 0 && s->main_part == 2) s->voice.lope = mx.lope;
        s->voice.on_block(ev, rpm);
        s->voice.render(s->buf.data(), n, s->prev, cur);
        s->prev = cur;
        if (s->src == 2 && l) {
            l->turbo_src.store(d.game_turbo >= 0 ? 1 : 2, rx);
            l->spool_now.store(static_cast<float>(s->spool.cur), rx);
        }
    } else {
        std::memset(s->buf.data(), 0, length * sizeof(float));
    }
    s->last_in = gin;
    s->last_ev = ev;

    // the extras. The cabin sets play in the cockpit view only (faded over 150 ms) and on one side each.
    if (s->routed) {
        std::memset(s->bufL.data(), 0, length * sizeof(float));
        std::memset(s->bufR.data(), 0, length * sizeof(float));
    }
    for (int i = 0; i < s->n_extra; ++i) {
        Extra& x  = s->extra[i];
        x.voice.tune.rules = g_grain_rules.load(rx);
        x.voice.tune.accdec = g_changeover.load(rx);
        x.voice.tune.gear = g_gear_rules.load(rx);
        x.voice.tune.idle = g_idle_revs.load(rx);
        x.voice.tune.blend = g_blend_level.load(rx);
        x.voice.tune.even = g_even_level.load(rx);
        x.voice.duck_len = s->voice.duck_len;
        fh6::Ctl c = drive_set(*x.set, x.src, x.scale, x.control, x.spool, x.voice.tune, d);
        double target = !x.cabin || cockpit ? 1.0 : 0.0;
        if (!x.started) x.fade = target;
        else if (target > x.fade) x.fade += std::fmin(dt / 0.15, target - x.fade);
        else x.fade -= std::fmin(dt / 0.15, x.fade - target);
        c.vol *= x.fade;
        if (!x.started) {
            x.prev    = c;
            x.started = true;
        }
        x.voice.gain = gain * knob(x.knob) *
                       (x.part == P_EXHAUST ? mx.exhaust : x.part == P_TRANS ? mx.trans : x.part == P_TURBO ? mx.turbo
                        : x.part == P_DSC ? mx.dsc : x.part == P_CSC ? mx.csc : 1.0);
        if (x.part == P_EXHAUST) {  // FH6's compressor is on the exhaust
            x.voice.duck_key   = s->set && duck > 0 ? s->key.data() : nullptr;
            x.voice.duck_depth = x.voice.duck_key ? duck : 0.0;
            x.voice.lope       = mx.lope;  // and so is its cam lope
        }
        x.voice.on_block(ev, rpm);
        if (!(x.cabin && x.fade <= 0 && x.prev.vol <= 0)) {
            x.voice.render(x.buf.data(), n, x.prev, c);
            // FH6's equaliser on the exhaust (after its compressor, as there): the player's car's event has it, the
            // one for other cars hasn't. FH6's backfires, pops and bangs share it there; here they are the engine
            // voice's and go without (a 1.5 dB shelf on a pop)
            if (x.part == P_EXHAUST)
                x.eq.process(x.buf.data(), n, g_fh6_eq.load(rx) && g_fh6_mix.load(rx) && !other_car);
            float* dst = x.route == 1 ? s->bufL.data() : x.route == 2 ? s->bufR.data() : s->buf.data();
            for (int f = 0; f < n; ++f) dst[f] += x.buf[f];
        }
        x.prev = c;
        if (x.src == 2 && l) {
            l->turbo_src.store(d.game_turbo >= 0 ? 1 : 2, rx);
            l->spool_now.store(static_cast<float>(x.spool.cur), rx);
        }
    }

    // the blow-off valve, on a lift under boost (the Intake group's synth has the bank)
    if (s->bov_bank) {
        // which of FH6's three sizes plays: by how much boost had built up
        int size          = ev.bov_boost >= g_bov_large ? 2 : ev.bov_boost >= g_bov_medium ? 1 : 0;
        const auto* bank  = s->bov_sized[size] ? s->bov_sized[size] : s->bov_bank;
        const auto& shots = bank->shots;
        if (ev.bov > 0 && !shots.empty()) {
            s->rng = s->rng * 1664525u + 1013904223u;
            s->bov.play(&shots[(s->rng >> 16) % shots.size()], ev.bov);
            if (l) l->bovs.fetch_add(1, rx);
        }
        s->bov.add(s->buf.data(), n, gain * knob(K_BOV) * (s->bov_centrifugal ? mx.cbov : mx.bov));
    }
    const bool engine = s->channel == 0 && s->car;
    if (engine && !s->car->avas.empty())
        s->avas.add(s->buf.data(), n, s->car->avas[0], ev.reverse, gain * knob(K_REVERSE));

    // cinematic mode: a bigger tunnel with a little of it everywhere, then the group's sound and its echo made boomy
    // and loud together. Off, neither changes anything.
    if (s->tv_on) {
        const fh6::CinemaTunnel ct = fh6::CinemaTunnel::of(knob(K_CINEMA) * s->cine.mix());
        s->tv.shape(g_tunnel.decay_s * ct.decay, g_tunnel.bass_db);
        s->tv.set_gain(knob(K_TUNNEL) * ct.gain);
        s->tv.process(s->buf.data(), n, std::fmax(static_cast<double>(s->tunnel.load(rx)), ct.floor));
    }

    // FH6's low cut, as FH6's master has it. What leaves the game is then as FH6 has it: the firing rate of an
    // idling four-cylinder (26 Hz) 29 dB down, 53 Hz 3 dB, nothing from 80 Hz up. Mode 1 gets there through the
    // 80 Hz high-pass FH2's own mixer has on a car's engine group (so here it is 18.5 dB down at 26 Hz and 2 to 3 dB
    // up from 50 to 110 Hz); mode 2 is FH6's cut alone. The FH2 sound kept underneath (the dry mix) is not touched.
    // It comes before cinematic mode, not after: a filter turns a waveform's peaks about, and after cinematic mode's
    // ceiling it let them out up to 5 dB over it (twenty-fourth build, a 787B in a tunnel: 1.41 against 0.8). The
    // gear lever and the cabin's two sides, which join after that, get the cut on their own.
    // FH6's master equaliser steps go with it (twenty-sixth build: 120 Hz -1.5 dB, two 8 kHz shelves of +1 dB; Fh6Eq).
    const int cut = g_low_cut.load(rx);
    const bool eq = g_fh6_eq.load(rx) != 0;
    s->lc.process(s->buf.data(), n, cut);
    s->eq.process(s->buf.data(), n, eq);
    const bool tone = g_fh6_tone.load(rx) != 0;
    s->tone.process(s->buf.data(), n, tone);
    if (s->routed) {
        s->lc_l.process(s->bufL.data(), n, cut);
        s->lc_r.process(s->bufR.data(), n, cut);
        s->eq_l.process(s->bufL.data(), n, eq);
        s->eq_r.process(s->bufR.data(), n, eq);
        s->tone_l.process(s->bufL.data(), n, tone);
        s->tone_r.process(s->bufR.data(), n, tone);
    }

    s->cine.process(s->buf.data(), n, cinematic, knob(K_CINEMA), knob(K_GAIN));

    // the gear lever, after the reverb (it's inside the car, or right at it): FH6's inside bank in the cockpit view,
    // its outside one in the others. A second change within 150 ms (through neutral) doesn't play another.
    if (engine && (!s->car->gears_in.empty() || !s->car->gears_out.empty())) {
        s->lever_gap += dt;
        // 0.9.0: FH6 plays the lever in the cockpit only (GearLeverOutside=1: in every view, as 0.8 did); there its
        // outside sound is far down under the inside one
        bool inside = !other_car && gin.view == (g_interior_view < 0 ? 2 : g_interior_view);
        // ... and on a car that isn't the player's, its outside sound at the level FH6's event for such a car has
        const bool others = other_car && !s->car->gears_out.empty();
        if (ev.gear_change && s->lever_gap >= 0.15 && (inside || g_lever_outside || others)) {
            bool in_bank     = (inside && !s->car->gears_in.empty()) || s->car->gears_out.empty();
            const auto& bank = in_bank ? s->car->gears_in : s->car->gears_out;
            s->rng = s->rng * 1664525u + 1013904223u;
            s->shifter.play(&bank[(s->rng >> 16) % bank.size()],
                            in_bank || (g_lever_outside && !other_car) ? 1.0 : mx.lever_out);
            s->lever_gap = 0;
            if (l) l->levers.fetch_add(1, rx);
        }
        // through the low cut on its own (see above), then into the group's sound
        std::memset(s->lev.data(), 0, n * sizeof(float));
        s->shifter.add(s->lev.data(), n, gain * knob(K_SHIFTER));
        s->lc_lev.process(s->lev.data(), n, cut);
        s->eq_lev.process(s->lev.data(), n, eq);
        s->tone_lev.process(s->lev.data(), n, tone);
        for (int j = 0; j < n; j++) s->buf[j] += s->lev[j];
    }

    const float* m  = s->buf.data();
    const float* ml = s->routed ? s->bufL.data() : nullptr;
    const float* mr = s->routed ? s->bufR.data() : nullptr;
    const bool keep = in && dry > 0;
    // the thirty-second build: the engine's own sound (not FH2's, kept underneath) goes into FH2's mixer 2.5 dB lower,
    // so the compressor on the cars' bus leaves FH6's rise from idle (RiseFromIdle)
    const float trim = g_rise_trim.load(rx) ? kRiseTrim : 1.0f;
    float peak       = 0;
    for (unsigned f = 0; f < length; ++f) {
        float v      = m[f] * trim;
        float* frame = out + static_cast<size_t>(f) * ch;
        if (keep) {
            const float* src = in + static_cast<size_t>(f) * ch;
            for (int c = 0; c < ch; ++c) frame[c] = v + dry * src[c];
        } else {
            for (int c = 0; c < ch; ++c) frame[c] = v;
        }
        if (ml) {
            const float lf = ml[f] * trim, rf = mr[f] * trim;
            if (ch >= 2) {
                frame[0] += lf;
                frame[1] += rf;
            } else {
                frame[0] += 0.7071f * (lf + rf);
            }
            v += 0.7071f * (lf + rf);
        }
        float a = v < 0 ? -v : v;
        if (a > peak || v != v) peak = v != v ? 1e30f : a;
    }
    QueryPerformanceCounter(&q1);
    float us = static_cast<float>((q1.QuadPart - q0.QuadPart) * g_qpc_us);

    uint32_t bits;
    std::memcpy(&bits, &peak, 4);
    uint32_t cp = s->peak_bits.load(rx);
    while (bits > cp && !s->peak_bits.compare_exchange_weak(cp, bits)) {
    }
    uint32_t u10 = static_cast<uint32_t>(us * 10.0f);
    s->us_sum_x10.fetch_add(u10, rx);
    s->reads_since.fetch_add(1, rx);
    uint32_t um = s->us_max_x10.load(rx);
    while (u10 > um && !s->us_max_x10.compare_exchange_weak(um, u10)) {
    }
    s->share.store(static_cast<float>(cur.share), rx);
    s->acc.store(static_cast<float>(cur.acc), rx);
    s->limiter.store(static_cast<float>(ev.limiter), rx);
    capture_block(s, m, length, cur, us);
    return 0;
}

FmodDspDesc g_synth_desc = {105, "SynthWrapper FH6 synth", 0x00020000, 1, 1, reinterpret_cast<void*>(synth_create), nullptr,
                            nullptr, reinterpret_cast<void*>(synth_read)};

// ---- per-group state -------------------------------------------------------------------------------------

enum State { kIdle, kNeedGroup, kLoading, kReady, kAttached, kFailed };
struct Group {
    std::atomic<uintptr_t> obj{0};
    std::atomic<int> state{kIdle};
    char name[64];
    const CarMap* car;
    int channel;
    const char* channel_name;
    int tries;
    int waits;         // 0.8.1: tries on which its event wasn't loaded yet (0x66)
    ULONGLONG next_try;
    void* cg;
    void* dsp;
    SynthInst* inst;
    int r_active, r_wetdry;
    uintptr_t car_key; // 0.5.0: the object rdi points at in the path builder, the same for all of a car's groups
    uint64_t seq;      // 0.5.1: when its event was built (the newest of a car's groups of a channel is the live one)
    void* tunnel_send; // 0.6.0: its event's Send DSP to the tunnel bus, found once attached
    ULONGLONG tunnel_next;
    int tunnel_scans;
    bool tunnel_in;    // 0.9.0: the send's level was last seen over a half (for the log's "in a tunnel" lines)
    int tunnel_logs;   // ... and how many of those lines this event has had
    CarLive* live;     // 0.8.0: its car's shared values
    uint8_t last_bf, last_missed;  // the game's Backfire and MissedShift flags at the last update
};
std::atomic<uint64_t> g_group_seq{0};
constexpr int kGroups = 128;
Group g_groups[kGroups];
CRITICAL_SECTION g_groups_lock;
std::atomic<void*> g_system{nullptr};
std::atomic<int> g_attached{0};
// 0.8.2: synths gone quiet, and when (g_groups_lock): the worker drops their holds on their cars' audio 2 s later, by
// when FMOD's mixer has long finished any block it was in
std::vector<std::pair<SynthInst*, ULONGLONG>> g_retired;
struct SynthInst;
void retire(SynthInst* s);  // below SynthInst

Group* find_group(uintptr_t obj) {
    for (auto& g : g_groups)
        if (g.obj.load(std::memory_order_relaxed) == obj) return &g;
    return nullptr;
}

// 0.8.0: the live slot of a car (g_groups_lock held): its own, else a free one, else the one fed longest ago. A new
// car's slot starts clean; so does a car's own when its Engine group is rebuilt (`fresh`), but for the counts.
CarLive* claim_live(uintptr_t key, bool fresh) {
    if (!key) return nullptr;
    CarLive* l = nullptr;
    for (auto& o : g_live)
        if (o.key.load() == key) {
            l = &o;
            break;
        }
    bool same = l != nullptr;
    if (!l)
        for (auto& o : g_live)
            if (o.key.load() == 0) {
                l = &o;
                break;
            }
    if (!l) {
        l = &g_live[0];
        for (auto& o : g_live)
            if (o.used.load() < l->used.load()) l = &o;
        for (auto& o : g_groups)  // the car that had it goes without
            if (o.live == l) {
                o.live = nullptr;
                if (o.inst) o.inst->live.store(nullptr);
            }
    }
    if (!same || fresh) reset_live(*l, same);
    l->key.store(key);
    l->used.store(GetTickCount64());
    return l;
}

void path_builder_at(FH2Context* ctx, void*) {
    uintptr_t obj = ctx->r15;
    char name[64];
    read_std_string(ctx->rbx, name, sizeof name);
    bool traffic = (ctx->rdx & 0xFF) != 0;
    // 0.5.0: a car pack's own sound name -> its base car's, for the events (traffic too, so it keeps a sound)
    if (const CarMap* l = listed(name); l && l->swap) ctx->rbx = reinterpret_cast<uint64_t>(l->swap.get());
    const CarMap* car = traffic ? nullptr : car_for(name);

    EnterCriticalSection(&g_groups_lock);
    Group* g = find_group(obj);
    if (g && g->inst) {
        // its event is being rebuilt: the old DSP goes quiet (it stays with the old event)
        g->inst->orphan.store(true);
        g_retired.emplace_back(g->inst, GetTickCount64());  // (retire(), with the lock already held)
        if (g->state.load() == kAttached) {
            logf("%s %s rebuilt its event; its old synth goes quiet", g->name, g->channel_name);
            if (sounds(g->inst)) g_attached.fetch_sub(1);
        }
    }
    if (!g && car)
        for (auto& s : g_groups)
            if (s.obj.load() == 0) {
                g = &s;
                break;
            }
    if (g) {
        g->inst = nullptr;
        if (car) {
            std::snprintf(g->name, sizeof g->name, "%s", car->audio_name.c_str()); // the pack's name for it, for the log
            g->car      = car;
            g->channel  = channel_of(obj, &g->channel_name);
            g->tries    = 0;
            g->waits    = 0;
            g->next_try = 0;
            g->car_key  = static_cast<uintptr_t>(ctx->rdi);
            g->live     = claim_live(g->car_key, g->channel == 0);
            g->last_bf  = 0;
            g->last_missed = 0;
            g->seq      = ++g_group_seq;
            g->tunnel_send  = nullptr;
            g->tunnel_next  = 0;
            g->tunnel_scans = 0;
            g->tunnel_in    = false;
            g->tunnel_logs  = 0;
            g->cg       = nullptr;
            g->dsp      = nullptr;
            g->state.store(g->channel >= 0 ? kNeedGroup : kFailed);
            g->obj.store(obj);
        } else {
            g->live = nullptr;
            g->state.store(kIdle); // this group now plays another car
            g->obj.store(0);
        }
    }
    LeaveCriticalSection(&g_groups_lock);
}

// 0.8.2 probe: the level record each group was given, by the group (game thread; read in make_dsp, for the log)
struct LevelRec {
    uintptr_t obj;
    int32_t v[10];  // +0x5C to +0x80
    int32_t gear;   // 0.9.0: the gearbox's own level as the car has it (-99 = not known)
    int32_t how;    // found by: 2 the car's audio object's copy of the record, 3 what the record says, 0 not found
                    // (1, the car itself, is gearbox_level's own)
};
LevelRec g_level_recs[256];
unsigned g_level_next = 0;

// 0.9.0, twenty-second build: the cars that drive their audio, and when each last did. A car is noted every frame
// (car_audio_at) and where its level record is filled, so one that was there before the hooks went in is known from
// its next frame. Nothing is ever taken out: the car seen longest ago gives its place up, and a car that is gone
// leads to no group that is still asked about (car_of_group takes the newest that does).
struct CarSeen {
    std::atomic<uintptr_t> car{0};
    std::atomic<uint64_t> tick{0};
};
CarSeen g_cars_seen[128];

bool plausible(uintptr_t p) { return p >= 0x10000 && p < 0x7FFFFFFF0000ull && (p & 7) == 0; }

void note_car(uintptr_t car) {
    if (!plausible(car)) return;
    const uint64_t now = GetTickCount64();
    for (auto& c : g_cars_seen)
        if (c.car.load(std::memory_order_relaxed) == car) {
            c.tick.store(now, std::memory_order_relaxed);
            return;
        }
    // new: a free place, else the one seen longest ago. Two threads taking the same place at once lose one car till
    // its next frame, no more.
    CarSeen* slot = &g_cars_seen[0];
    for (auto& c : g_cars_seen)
        if (c.tick.load(std::memory_order_relaxed) < slot->tick.load(std::memory_order_relaxed)) slot = &c;
    slot->car.store(car, std::memory_order_relaxed);
    slot->tick.store(now, std::memory_order_relaxed);
}

void car_audio_at(FH2Context* ctx, void*) { note_car(ctx->rcx); }

// The audio object of a car (the one its groups belong to: through the go-between the car keeps), or 0
uintptr_t audio_of_car(uintptr_t car) {
    uintptr_t between = 0, audio = 0;
    if (!peek(car + OFF_CAR_AUDIO, between) || !plausible(between)) return 0;
    if (!peek(between + OFF_PROXY_TARGET, audio) || !plausible(audio)) return 0;
    return audio;
}

// The car a group belongs to: the one, of those seen, whose audio object keeps this group (the newest seen of them,
// should the memory of a car that is gone still say so), or 0. cars: how many are known, for the log
uintptr_t car_of_group(uintptr_t obj, int& cars) {
    uintptr_t best     = 0;
    uint64_t best_tick = 0;
    cars               = 0;
    for (auto& c : g_cars_seen) {
        const uintptr_t car = c.car.load();
        const uint64_t tick = c.tick.load();
        if (!car) continue;
        ++cars;
        if (tick < best_tick) continue;
        const uintptr_t audio = audio_of_car(car);
        if (!audio) continue;
        for (int i = 0; i < 3; ++i) {
            uintptr_t grp = 0;
            if (peek(audio + OFF_AUDIO_GROUPS + 0x10 * i, grp) && grp == obj) {
                best      = car;
                best_tick = tick;
                break;
            }
        }
    }
    return best;
}

// 0.9.0: the gearbox's level of each car whose record was filled, by the car's audio object and by what the record
// says: what's left to go by should a car not lead to its group
struct GearRec {
    uintptr_t record, audio;
    int32_t level;
    uint32_t seq;
    int32_t v[10];  // the record's +0x5C to +0x80 as filled
    char name[48];  // and its sound name (+0x8)
};
GearRec g_gear_recs[64];
uint32_t g_gear_seq = 0;

void level_fill_at(FH2Context* ctx, void*) {
    GearRec r{};
    r.record = ctx->rbp;
    if (!r.record || !read(ctx->r13 + OFF_CAR_GEARBOX, r.level)) return;
    note_car(ctx->r13);
    r.audio = audio_of_car(ctx->r13);  // (till the twenty-first build the go-between: never a group's)
    for (int i = 0; i < 10; ++i)
        if (!read(r.record + 0x5C + 4 * i, r.v[i])) r.v[i] = -99;
    read_std_string(r.record + 0x8, r.name, sizeof r.name);
    EnterCriticalSection(&g_groups_lock);
    r.seq = ++g_gear_seq;
    GearRec* slot = &g_gear_recs[0];
    for (auto& o : g_gear_recs) {
        if (o.record == r.record || (r.audio && o.audio == r.audio)) {
            slot = &o;  // the same record or the same car again: its newer level
            break;
        }
        if (o.seq < slot->seq) slot = &o;  // else the oldest
    }
    *slot = r;
    LeaveCriticalSection(&g_groups_lock);
}

void level_copy_at(FH2Context* ctx, void*) {
    LevelRec r{ctx->rdi, {}, -99, 0};
    for (int i = 0; i < 10; ++i)
        if (!read(ctx->rsi + 0x5C + 4 * i, r.v[i])) r.v[i] = -99;
    char name[48] = "";
    read_std_string(ctx->rsi + 0x8, name, sizeof name);
    EnterCriticalSection(&g_groups_lock);
    // the newest car this record is: the one whose audio object's copy it is, else by what it says (the record a
    // group is given is never the one that was filled: the audio object hands out its own copy)
    uint32_t newest = 0;
    for (auto& o : g_gear_recs)
        if (o.seq > newest && o.audio && o.audio + OFF_AUDIO_RECORD == ctx->rsi) {
            newest = o.seq;
            r.gear = o.level;
            r.how  = 2;
        }
    if (!r.how && name[0])
        for (auto& o : g_gear_recs)
            if (o.seq > newest && std::strcmp(o.name, name) == 0 && std::memcmp(o.v, r.v, sizeof r.v) == 0) {
                newest = o.seq;
                r.gear = o.level;
                r.how  = 3;
            }
    LevelRec* slot = nullptr;
    for (auto& o : g_level_recs)
        if (o.obj == r.obj) slot = &o;
    if (!slot) slot = &g_level_recs[g_level_next++ % 256];
    *slot = r;
    LeaveCriticalSection(&g_groups_lock);
}

bool level_record(uintptr_t obj, int32_t (&v)[10]) {
    bool found = false;
    EnterCriticalSection(&g_groups_lock);
    for (auto& o : g_level_recs)
        if (o.obj == obj) {
            std::memcpy(v, o.v, sizeof v);
            found = true;
        }
    LeaveCriticalSection(&g_groups_lock);
    return found;
}

// 0.9.0: the gearbox's own level for the car of this group (0 to 3; FH2's fifth level, a race gearbox with more
// gears, counts as race), or -1 when it wasn't found; how: 1 read from the group's car now, else as LevelRec has it;
// cars: how many cars are known, for the log
int gearbox_level(uintptr_t obj, int& how, int& cars) {
    int lv = -99;
    how    = 0;
    if (uintptr_t car = car_of_group(obj, cars)) {
        int32_t v = -99;
        if (peek(car + OFF_CAR_GEARBOX, v) && v >= 0 && v <= 4) {
            lv  = v;
            how = 1;
        }
    }
    if (!how) {
        EnterCriticalSection(&g_groups_lock);
        for (auto& o : g_level_recs)
            if (o.obj == obj) {
                lv  = o.gear;
                how = o.how;
            }
        LeaveCriticalSection(&g_groups_lock);
    }
    return lv < 0 || lv > 4 ? -1 : lv > 3 ? 3 : lv;
}

// 0.8.1: a renamed pack car's settings file is looked up under the pack's own sound name (RVA_SETTINGS_NAME)
void settings_name_at(FH2Context* ctx, void*) {
    char name[64];
    read_std_string(ctx->rdx, name, sizeof name);
    if (const CarMap* l = listed(name); l && l->own) ctx->rdx = reinterpret_cast<uint64_t>(l->own.get());
}

using UpdateFn = void (*)(void* self);
UpdateFn g_update_orig = nullptr;

void start_tap(Group* g); // below

// 0.2.1 probe: while the Engine synth records, its group's first 0x200 bytes at every update (looking for a gear,
// shift or limiter field), written to capture-Engine-fields.bin.
constexpr int kFieldWords = 128;
struct FieldRec {
    double t_ms;
    uint32_t v[kFieldWords];
};
std::vector<FieldRec> g_fields;
std::atomic<size_t> g_nfields{0};
std::atomic<int> g_fields_state{0}; // 0 waiting, 1 recording, 2 full, 3 written
std::atomic<SynthInst*> g_fields_inst{nullptr}; // the Engine synth whose group is logged (set by capture_block)
bool engine_recording(); // below
void log_fields(Group* g, uintptr_t obj) {
    if (g_fields.empty() || !g->inst || g->inst != g_fields_inst.load() || g_fields_state.load() >= 2) return;
    if (!engine_recording()) {
        if (g_fields_state.load() == 1) g_fields_state.store(2);
        return;
    }
    g_fields_state.store(1);
    size_t n = g_nfields.load();
    if (n >= g_fields.size()) {
        g_fields_state.store(2);
        return;
    }
    FieldRec& r = g_fields[n];
    LARGE_INTEGER q;
    QueryPerformanceCounter(&q);
    r.t_ms = static_cast<double>(q.QuadPart) * g_qpc_ms;
    for (int i = 0; i < kFieldWords; ++i)
        if (!read(obj + 4 * i, r.v[i])) r.v[i] = 0;
    g_nfields.store(n + 1);
}

void poll_tunnel(Group* g); // 0.6.0, below

// The group's values: to its own synth and (0.8.0) to its car's shared table. Each kind of group has its own fields:
// the Engine group the gear, its ratio, the gearbox's speed and the missed-shift flag; the Exhaust group the backfire
// flag; the Intake group the turbo and the supercharger.
void feed(Group* g, uintptr_t obj) {
    constexpr auto rx = std::memory_order_relaxed;
    SynthInst* s = g->inst;
    float rpm = 0, thr = 0;
    read(obj + OFF_RPM, rpm);
    read(obj + OFF_THROTTLE, thr);
    if (rpm != rpm) rpm = 0;
    if (thr != thr) thr = 0;
    // The DSP eases these once per audio block.
    s->target_rpm.store(rpm < 0 ? 0 : rpm > 20000 ? 20000 : rpm, rx);
    s->target_thr.store(thr < 0 ? 0 : thr > 1 ? 1 : thr, rx);
    // 0.3.0: what the Shaper reads shifts and the rev limiter from (found with the 0.2.1 probe)
    float clutch = 0, pt = 0, nt = 0, boost = 0;
    read(obj + OFF_CLUTCH, clutch);
    read(obj + OFF_POS_TORQUE, pt);
    read(obj + OFF_NEG_TORQUE, nt);
    read(obj + OFF_BOOST, boost);
    auto fin = [](float v) { return v == v && v > -1e6f && v < 1e6f ? v : 0.0f; };
    s->clutch.store(fin(clutch), rx);
    s->pos_torque.store(fin(pt), rx);
    s->neg_torque.store(fin(nt), rx);
    s->boost.store(fin(boost) < 0 ? 0.0f : fin(boost) > 2 ? 2.0f : fin(boost), rx);
    int view = -1;
    if (!read(obj + OFF_VIEW, view) || view < 0 || view > 15) view = -1;
    s->view.store(view, rx);
    int focus = -1;
    if (g_focus_known && (!read(obj + OFF_FOCUS, focus) || (focus != 0 && focus != 1))) focus = -1;
    s->focus.store(focus, rx);

    CarLive* l = g->live;
    auto lo = [](std::atomic<float>& a, float v) {
        if (v < a.load(std::memory_order_relaxed)) a.store(v, std::memory_order_relaxed);
    };
    auto hi = [](std::atomic<float>& a, float v) {
        if (v > a.load(std::memory_order_relaxed)) a.store(v, std::memory_order_relaxed);
    };
    if (g->channel == 0) {
        int gear = 0;
        read(obj + OFF_GEAR, gear);
        if (gear < -2 || gear > 20) gear = 0;
        s->gear.store(gear, rx);
        if (l) {
            float ratio = 0, trans = 0;
            uint8_t missed = 0;
            read(obj + OFF_GEAR_RATIO, ratio);
            read(obj + OFF_TRANS_RPM, trans);
            read(obj + OFF_MISSED, missed);
            ratio = fin(ratio);
            trans = fin(trans);
            l->gear.store(gear, rx);
            l->gear_ratio.store(ratio, rx);
            l->trans_rpm.store(trans, rx);
            if (missed && !g->last_missed) l->missed.fetch_add(1, rx);
            g->last_missed = missed;
            lo(l->trans_min, trans);
            hi(l->trans_max, trans);
            lo(l->ratio_min, ratio);
            hi(l->ratio_max, ratio);
            if (view >= 0) l->views.fetch_or(1 << view, rx);
            l->view_now.store(view, rx);
            l->focus_now.store(focus, rx);
            l->have_gear.store(true, rx);
        }
    } else if (g->channel == 1) {
        if (l) {
            uint8_t bf = 0;
            read(obj + OFF_BACKFIRE, bf);
            if (bf && !g->last_bf) l->backfires.fetch_add(1, rx);
            g->last_bf = bf;
            l->have_exhaust.store(true, rx);
        }
    } else if (g->channel == 2) {
        if (l) {
            int tl = 0, sl = -1, kind = 0;
            float srpm = 0, turbo = -1;
            read(obj + OFF_TURBO_LEVEL, tl);
            read(obj + kOffSuperLevel, sl);
            read(obj + OFF_SUPER_KIND, kind);
            read(obj + OFF_SUPER_RPM, srpm);
            bool ok = read(obj + OFF_TURBO_RPM, turbo) && turbo == turbo && turbo >= -0.5f && turbo <= 2.0f;
            if (ok) {
                if (turbo < 0) turbo = 0;
                lo(l->turbo_min, turbo);
                hi(l->turbo_max, turbo);
            }
            l->turbo.store(ok ? turbo : -1.0f, rx);
            l->super_rpm.store(fin(srpm), rx);
            l->turbo_level.store(tl, rx);
            l->super_level.store(sl, rx);
            l->super_kind.store(kind, rx);
            l->have_intake.store(true, rx);
        }
    }
    if (l) l->used.store(GetTickCount64(), rx);
}

void on_update(uintptr_t obj) {
    Group* g = find_group(obj);
    if (!g) return;
    int st = g->state.load();
    if (st == kNeedGroup) {
        ULONGLONG now = GetTickCount64();
        if (now < g->next_try) return;
        g->next_try    = now + 250;
        uint64_t event = 0;
        read(obj + OFF_EVENT, event);
        void* cg = nullptr;
        int r    = event ? get_channel_group(event, &cg) : -4;
        if (r == 0 && cg) {
            void* sys = nullptr;
            if (!g_system.load() && at<CcSysFn>(RVA_CC_GETSYSTEM)(cg, &sys) == 0) g_system.store(sys);
            g->cg = cg;
            g->state.store(kLoading); // the worker thread makes the DSP
        } else if (r == 0x66) {
            // not loaded yet. For ever, when the game couldn't load the car's bank (0.8.0: a second name for a bank
            // already loaded): say so once
            if (++g->waits == 40)
                logf("%s %s: its event still isn't loaded after 10 s, so no synth yet (did the game load its bank?); "
                     "still waiting", g->name, g->channel_name);
        } else if (++g->tries >= 40) {
            logf("%s %s: no channel group (error %d); this group keeps its own sound", g->name, g->channel_name, r);
            g->state.store(kFailed);
        }
    } else if (st == kReady) {
        int n = 0;
        at<NumDspsFn>(RVA_CC_GETNUMDSPS)(g->cg, &n);
        int r = at<AddDspFn>(RVA_CC_ADDDSP)(g->cg, n, g->dsp, nullptr);
        if (r == 0) {
            g->r_active = at<SetActiveFn>(RVA_DSP_SETACTIVE)(g->dsp, true);
            g->r_wetdry = at<WetDryFn>(RVA_DSP_SETWETDRY)(g->dsp, 1.0f, 0.0f);
            g->state.store(kAttached);
            if (!sounds(g->inst)) {
                logf("%s %s: muted at the input end of its channel group (setActive %d, setWetDryMix %d)", g->name,
                     g->channel_name, g->r_active, g->r_wetdry);
            } else {
                int total = g_attached.fetch_add(1) + 1;
                logf("%s %s: synth on, at the input end of its channel group (DSP %d of %d); %d synth(s) playing "
                     "(setActive %d, setWetDryMix %d)", g->name, g->channel_name, n, n + 1, total, g->r_active,
                     g->r_wetdry);
                if (g->channel == 0) start_tap(g);
            }
        } else {
            logf("%s %s: addDSP failed (%d); this group keeps its own sound", g->name, g->channel_name, r);
            g->state.store(kFailed);
            retire(g->inst);  // it plays nothing: its hold on the car's audio goes
            g->inst = nullptr;
        }
    }
    if (g->state.load() == kAttached && g->inst) {
        feed(g, obj);
        if (g->inst->tv_on) poll_tunnel(g);
        log_fields(g, obj);
    }
}

// 0.6.0: the group's tunnel send level, every 100 ms. The Send DSP is found once (after attaching): the one whose
// return Id (parameter 0) is the tunnel bus's; its level is parameter 1. Called from the group's own update.
// 0.9.0: FMOD numbers its returns as they are made, so the tunnel's is 19 only where the game's buses were made in
// the usual order (an install was seen where no event had a send to 19). An engine event has three sends, to
// returns that follow each other (18, 19 and 20 as shipped), and the tunnel's is the middle one: where 19 isn't
// there but three such sends are, the middle one is taken, and the log says so. What was looked through is logged
// when nothing is found, and the first few times a car goes into and out of a tunnel.
void poll_tunnel(Group* g) {
    ULONGLONG now = GetTickCount64();
    if (now < g->tunnel_next || !g->cg) return;
    g->tunnel_next = now + 100;
    if (!g->tunnel_send) {
        if (g->tunnel_scans >= 5) return;
        ++g->tunnel_scans;
        int n = 0;
        at<NumDspsFn>(RVA_CC_GETNUMDSPS)(g->cg, &n);
        void* sends[8] = {};
        int ids[8] = {}, where[8] = {}, ns = 0, found = -1;
        char list[400] = {};
        size_t used = 0;
        for (int i = 0; i < n && i < 32; ++i) {
            void* dsp = nullptr;
            char name[33] = {};
            unsigned ver = 0;
            int a = 0, b = 0, c = 0;
            if (at<CcGetDspFn>(RVA_CC_GETDSP)(g->cg, i, &dsp) || !dsp) continue;
            if (at<DspInfoFn>(RVA_DSP_GETINFO)(dsp, name, &ver, &a, &b, &c)) continue;
            name[32] = 0;
            float ret = -1, lvl = 0;
            bool send = std::strncmp(name, "FMOD Send", 9) == 0 && at<GetFloatFn>(RVA_DSP_GETFLOAT)(dsp, 0, &ret, nullptr, 0) == 0;
            if (send && at<GetFloatFn>(RVA_DSP_GETFLOAT)(dsp, 1, &lvl, nullptr, 0) != 0) lvl = 0;
            if (used < sizeof list - 1) {
                int w = send ? std::snprintf(list + used, sizeof list - used, "%s%d %s to return %d at level %.2f", used ? ", " : "", i,
                                             name, static_cast<int>(ret + 0.5f), lvl)
                             : std::snprintf(list + used, sizeof list - used, "%s%d %s", used ? ", " : "", i, name);
                if (w > 0) used = std::min(sizeof list - 1, used + static_cast<size_t>(w));
            }
            if (!send || ns >= 8) continue;
            sends[ns]  = dsp;
            ids[ns]    = static_cast<int>(ret + 0.5f);
            where[ns]  = i;
            if (ids[ns] == g_tunnel_return && found < 0) found = ns;
            ++ns;
        }
        if (found >= 0) {
            logf("%s %s: its event's tunnel send (return %d) is DSP %d of %d", g->name, g->channel_name, g_tunnel_return, where[found], n);
        } else if (ns == 3) {  // the middle of three returns that follow each other
            int lo = std::min(ids[0], std::min(ids[1], ids[2])), hi = std::max(ids[0], std::max(ids[1], ids[2]));
            for (int k = 0; k < 3 && hi - lo == 2; ++k)
                if (ids[k] == lo + 1) found = k;
            if (found >= 0)
                logf("%s %s: no send to return %d in its event, but three sends to returns %d, %d and %d: the middle one "
                     "(%d, DSP %d of %d) is taken for the tunnel's (TunnelSendReturnId sets another). Its event: %s",
                     g->name, g->channel_name, g_tunnel_return, lo, lo + 1, hi, lo + 1, where[found], n, list);
        }
        if (found >= 0) g->tunnel_send = sends[found];
        if (!g->tunnel_send && g->tunnel_scans == 5)
            logf("%s %s: no send to return %d in its event, so no tunnel reverb for it. Its event has %d DSP(s): %s",
                 g->name, g->channel_name, g_tunnel_return, n, list[0] ? list : "none that could be read");
        g->tunnel_next = now + (g->tunnel_send ? 100 : 2000);
        if (!g->tunnel_send) return;
    }
    float lvl = 0;
    if (at<GetFloatFn>(RVA_DSP_GETFLOAT)(g->tunnel_send, 1, &lvl, nullptr, 0) != 0 || lvl != lvl) lvl = 0;
    lvl = lvl < 0 ? 0.0f : lvl > 1 ? 1.0f : lvl;
    g->inst->tunnel.store(lvl, std::memory_order_relaxed);
    bool in = g->tunnel_in ? lvl > 0.3f : lvl > 0.6f;
    if (in != g->tunnel_in) {
        g->tunnel_in = in;
        if (g->channel == 0 && g->tunnel_logs < 12) {
            ++g->tunnel_logs;
            logf("%s: %s (its tunnel send is at %.2f)", g->name, in ? "in a tunnel" : "out of the tunnel", lvl);
        }
    }
}

void update_detour(void* self) {
    g_update_orig(self);
    if (!g_enabled) return;
    __try {
        on_update(reinterpret_cast<uintptr_t>(self) - kUpdateThisOffset);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

// ---- capture: the first synth of each channel records its output and its per-block control values ----------

struct BlockRec {
    uint32_t first_sample, samples;
    float rpm, throttle, share, acc, us;  // what the synth played with
    double t_ms;
    fh6::GameIn in;                       // 0.3.0: the game's raw values (synth_test p3 replays these)
    float limiter;
    bool up, cut;
};
struct Capture {
    const char* channel_name;
    std::vector<float> samples;
    std::vector<BlockRec> blocks;
    std::atomic<SynthInst*> who{nullptr};
    std::atomic<size_t> n{0}, nblocks{0};
    std::atomic<int> state{0}; // 0 waiting, 1 recording, 2 full, 3 written
};
Capture g_captures[3] = {{"Engine"}, {"Exhaust"}, {"Intake"}};

// 0.2.1: recording waits for a full-throttle pull (half a second at 90%+), so it catches driving, not the car loading.
// Each channel records the first synth that pulls; the Engine one's group also has its fields logged.
void capture_block(SynthInst* s, const float* mono, unsigned samples, const fh6::Ctl& ctl, float us) {
    if (s->channel < 0 || s->channel > 2) return;
    Capture& c = g_captures[s->channel];
    if (c.samples.empty()) return;
    if (!s->armed) {
        s->full_ms = ctl.thr >= 0.9 ? s->full_ms + samples / 48.0 : 0.0;
        if (s->full_ms < 500) return;
        s->armed = true;
    }
    if (s->channel == 0) {
        SynthInst* e = nullptr;
        g_fields_inst.compare_exchange_strong(e, s);
    }
    SynthInst* expected = nullptr;
    if (c.who.load() != s && !(c.state.load() == 0 && c.who.compare_exchange_strong(expected, s))) return;
    if (c.state.load() == 0) c.state.store(1);
    if (c.state.load() != 1) return;
    size_t at_ = c.n.load(std::memory_order_relaxed), nb = c.nblocks.load(std::memory_order_relaxed);
    if (at_ + samples > c.samples.size() || nb >= c.blocks.size()) {
        c.state.store(2);
        return;
    }
    std::memcpy(c.samples.data() + at_, mono, static_cast<size_t>(samples) * sizeof(float));
    LARGE_INTEGER q;
    QueryPerformanceCounter(&q);
    c.blocks[nb] = {static_cast<uint32_t>(at_), samples, static_cast<float>(ctl.rpm), static_cast<float>(ctl.thr),
                    static_cast<float>(ctl.share), static_cast<float>(ctl.acc), us, static_cast<double>(q.QuadPart) * g_qpc_ms,
                    s->last_in, static_cast<float>(s->last_ev.limiter), s->last_ev.upshift, s->last_ev.cut};
    c.nblocks.store(nb + 1, std::memory_order_relaxed);
    c.n.store(at_ + samples, std::memory_order_relaxed);
}

bool engine_recording() { return g_captures[0].state.load() == 1 && g_captures[0].who.load() == g_fields_inst.load(); }

void write_file(const std::wstring& path, const void* data, size_t size) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD w = 0;
    WriteFile(h, data, static_cast<DWORD>(size), &w, nullptr);
    CloseHandle(h);
}

// snapshot: also write what's recorded so far while still recording (0.3.2), so a session that ends before the
// recording fills still leaves files. Only full recordings are logged.
void write_captures(bool snapshot) {
    for (auto& c : g_captures) {
        int st = c.state.load();
        if (!(st == 2 || (snapshot && st == 1))) continue;
        bool full = st == 2;
        if (full) c.state.store(3);
        std::wstring base = g_dir + L"\\capture-";
        for (const char* p = c.channel_name; *p; ++p) base += static_cast<wchar_t>(*p);
        size_t n = c.n.load(), nb = c.nblocks.load();
        write_file(base + L".f32", c.samples.data(), n * sizeof(float));
        // rpm..neg_torque: the game's raw values (synth_test p3 replays them); synth_*: what the synth played with
        std::string csv = "block,first_sample,samples,t_ms,rpm,thr,clutch,gear,pos_torque,neg_torque,boost,synth_rpm,synth_thr,"
                          "share,acc,limiter,upshift,cut,us,trans_rpm,gear_ratio,turbo,view\n";
        char line[512];
        for (size_t i = 0; i < nb; ++i) {
            const BlockRec& b = c.blocks[i];
            std::snprintf(line, sizeof line,
                          "%zu,%u,%u,%.3f,%.9g,%.9g,%.9g,%d,%.9g,%.9g,%.9g,%.3f,%.4f,%.4f,%.4f,%.4f,%d,%d,%.1f,%.9g,%.9g,%.9g,%d\n",
                          i, b.first_sample, b.samples, b.t_ms, b.in.rpm, b.in.thr, b.in.clutch, b.in.gear, b.in.pos_torque,
                          b.in.neg_torque, b.in.boost, b.rpm, b.throttle, b.share, b.acc, b.limiter, b.up ? 1 : 0, b.cut ? 1 : 0,
                          b.us, b.in.trans_rpm, b.in.gear_ratio, b.in.turbo, b.in.view);
            csv += line;
        }
        write_file(base + L"-blocks.csv", csv.data(), csv.size());
        if (full)
            logf("captured %.1f s of the %s synth (%zu blocks) to SynthWrapper\\capture-%s.f32 and -blocks.csv", n / 48000.0,
             c.channel_name, nb, c.channel_name);
    }
    int fs = g_fields_state.load();
    if (fs == 2 || (snapshot && fs == 1)) {
        if (fs == 2) g_fields_state.store(3);
        size_t n = g_nfields.load();
        write_file(g_dir + L"\\capture-Engine-fields.bin", g_fields.data(), n * sizeof(FieldRec));
        if (fs == 2)
            logf("logged the Engine group's fields at %zu updates to SynthWrapper\\capture-Engine-fields.bin (%zu bytes each)", n,
             sizeof(FieldRec));
    }
}

// ---- what the event's own chain does to the synth's sound (from 0.1.9/0.1.10) -----------------------------
// Pass-through DSPs of the wrapper's own record the Engine event's output, the Intake event's output and FMOD's master
// output, all from the same mixer passes, and the worker logs the Engine chain's parameters every 50 ms meanwhile.

struct TapBlock {
    uint32_t first_frame, frames;
    int channels;
    double t_ms;
};
struct Tap {
    const char* file;                  // capture-<file>.f32
    std::vector<float> buf;            // interleaved stereo: channel 0 and channel 1 (or channel 0 twice)
    std::vector<TapBlock> blocks;
    std::atomic<size_t> frames{0}, nblocks{0};
    std::atomic<int> state{0};         // 0 waiting, 1 recording, 2 full, 3 written
};
enum { kTapEngine, kTapIntake, kTapMaster, kTaps };
Tap g_taps[kTaps] = {{"Engine-out"}, {"Intake-out"}, {"Master"}};
Group* g_tap_group = nullptr;

template <int K> int tap_read(void*, float* in, float* out, unsigned length, int inchannels, int*) {
    if (in && out && in != out) std::memcpy(out, in, static_cast<size_t>(length) * inchannels * sizeof(float));
    Tap& t = g_taps[K];
    if (t.state.load(std::memory_order_relaxed) != 1 || !in || inchannels < 1) return 0;
    if (g_captures[0].state.load(std::memory_order_relaxed) == 0) return 0; // 0.2.1: not before the Engine synth's trigger
    size_t at_ = t.frames.load(std::memory_order_relaxed), nb = t.nblocks.load(std::memory_order_relaxed);
    if ((at_ + length) * 2 > t.buf.size() || nb >= t.blocks.size()) {
        t.state.store(2);
        return 0;
    }
    for (unsigned f = 0; f < length; ++f) {
        const float* frame     = in + static_cast<size_t>(f) * inchannels;
        t.buf[(at_ + f) * 2]     = frame[0];
        t.buf[(at_ + f) * 2 + 1] = inchannels > 1 ? frame[1] : frame[0];
    }
    LARGE_INTEGER q;
    QueryPerformanceCounter(&q);
    t.blocks[nb] = {static_cast<uint32_t>(at_), length, inchannels, static_cast<double>(q.QuadPart) * g_qpc_ms};
    t.nblocks.store(nb + 1, std::memory_order_relaxed);
    t.frames.store(at_ + length, std::memory_order_relaxed);
    return 0;
}

FmodDspDesc g_tap_desc[kTaps] = {
    {105, "SynthWrapper tap", 0x10000, 1, 1, nullptr, nullptr, nullptr, reinterpret_cast<void*>(tap_read<kTapEngine>)},
    {105, "SynthWrapper tap", 0x10000, 1, 1, nullptr, nullptr, nullptr, reinterpret_cast<void*>(tap_read<kTapIntake>)},
    {105, "SynthWrapper tap", 0x10000, 1, 1, nullptr, nullptr, nullptr, reinterpret_cast<void*>(tap_read<kTapMaster>)},
};

bool add_tap(int k, void* cg, const char* what) {
    if (g_taps[k].buf.empty() || g_taps[k].state.load() != 0 || !cg) return false;
    void* tap = nullptr;
    int r1    = at<CreateDspFn>(RVA_SYS_CREATEDSP)(g_system.load(), &g_tap_desc[k], &tap);
    int r2    = tap ? at<AddDspFn>(RVA_CC_ADDDSP)(cg, 0, tap, nullptr) : -1;
    if (r1 || r2) {
        logf("the %s tap couldn't be added (createDSP %d, addDSP %d)", what, r1, r2);
        return false;
    }
    at<SetActiveFn>(RVA_DSP_SETACTIVE)(tap, true);
    g_taps[k].state.store(1);
    return true;
}

// Called on the group's update thread when the Engine synth attaches: all three start together.
void start_tap(Group* g) {
    if (g_capture_seconds <= 0 || g_tap_group) return;
    if (!add_tap(kTapEngine, g->cg, "Engine")) return;
    g_tap_group = g;
    for (auto& o : g_groups)
        if (o.state.load() == kAttached && &o != g && o.channel == 2 && o.inst && sounds(o.inst) && o.obj.load() &&
            std::strcmp(o.name, g->name) == 0)
            add_tap(kTapIntake, o.cg, "Intake");
    void* master = nullptr;
    int rm       = at<MasterGroupFn>(RVA_SYS_GETMASTER)(g_system.load(), &master);
    if (rm == 0 && master) add_tap(kTapMaster, master, "master");
    logf("%s: recording the Engine event's output%s%s, ", g->name,
         g_taps[kTapIntake].state.load() == 1 ? ", the Intake event's output" : " (the Intake event's isn't playing yet)",
         g_taps[kTapMaster].state.load() == 1 ? " and FMOD's master output" : " (no master output)");
}


void write_tap(bool snapshot) {
    for (auto& t : g_taps) {
        int st = t.state.load();
        if (!(st == 2 || (snapshot && st == 1))) continue;
        bool full = st == 2;
        if (full) t.state.store(3);
        std::wstring base = g_dir + L"\\capture-";
        for (const char* p = t.file; *p; ++p) base += static_cast<wchar_t>(*p);
        size_t frames = t.frames.load(), nb = t.nblocks.load();
        write_file(base + L".f32", t.buf.data(), frames * 2 * sizeof(float));
        std::string csv = "block,first_frame,frames,channels,t_ms\n";
        char line[128];
        for (size_t i = 0; i < nb; ++i) {
            const TapBlock& b = t.blocks[i];
            std::snprintf(line, sizeof line, "%zu,%u,%u,%d,%.3f\n", i, b.first_frame, b.frames, b.channels, b.t_ms);
            csv += line;
        }
        write_file(base + L"-blocks.csv", csv.data(), csv.size());
        if (full)
            logf("recorded %.1f s (%zu blocks, %d channel(s)) to SynthWrapper\\capture-%s.f32 and -blocks.csv", frames / 48000.0,
             nb, nb ? t.blocks[0].channels : 0, t.file);
    }
}

// ---- worker ------------------------------------------------------------------------------------------------

std::atomic<int> g_report_lines{0};
int g_report_ticks = 0;  // the worker's

// The sets a synth plays beside its main one, for the log.
std::string extras_text(const SynthInst* s) {
    std::string t;
    for (int i = 0; i < s->n_extra; ++i) {
        if (i) t += ", ";
        t += s->extra[i].set->folder;
    }
    return t;
}

// 0.8.0: a car's shared values, logged when they change enough to matter: a range grows, a level changes, a count
// doubles. At most 300 lines a car.
void report_live(const Group& g) {
    CarLive* l = g.live;
    if (!l) return;
    // 0.9.0: the camera, each time it changes (40 lines a car at most): which number is the cockpit is what the
    // cabin sounds, the gear lever and FH6's mix go by
    int vn = l->view_now.load();
    if (vn >= 0 && vn != l->view_said.load() && l->view_lines.load() < 40) {
        l->view_said.store(vn);
        l->view_lines.fetch_add(1);
        logf("%s: camera view %d%s", g.name, vn,
             g_interior_view < 0 ? "" : vn == g_interior_view ? " (taken as the cockpit: CockpitView)" : " (not the cockpit)");
    }
    // ... and whose car it is, each time that changes (20 lines a car at most)
    int fn = l->focus_now.load();
    if (fn >= 0 && fn != l->focus_said.load() && l->focus_lines.load() < 20) {
        l->focus_said.store(fn);
        l->focus_lines.fetch_add(1);
        if (fn)
            logf("%s: the player's car (the game's Focus is 1)", g.name);
        else
            logf("%s: not the player's car (the game's Focus is 0)%s", g.name,
                 !g_fh6_mix.load()     ? ""
                 : g_other_mix.load() ? ": its parts play at the levels FH6 gives such a car (OtherCarsMix)"
                                      : ": mixed like the player's car, since OtherCarsMix is off");
    }
    if (l->lines.load() >= 300) return;
    auto bucket = [](int n) {
        int b = 0;
        for (; n > 0; n >>= 1) ++b;
        return b;
    };
    auto q = [](float v, float step) {
        return v > 1e8f || v < -1e8f ? 0x7fffffff : static_cast<int>(std::lround(v / step));
    };
    int have = (l->have_gear.load() ? 1 : 0) | (l->have_intake.load() ? 2 : 0) | (l->have_exhaust.load() ? 4 : 0);
    int parts[] = {q(l->turbo_min.load(), 0.05f), q(l->turbo_max.load(), 0.05f), q(l->trans_min.load(), 500.0f),
                   q(l->trans_max.load(), 500.0f), q(l->ratio_min.load(), 0.25f), q(l->ratio_max.load(), 0.25f),
                   l->views.load(), l->turbo_level.load(), l->super_level.load(), l->super_kind.load(),
                   l->turbo_src.load(), bucket(l->missed.load()), bucket(l->backfires.load()), bucket(l->bovs.load()),
                   bucket(l->levers.load()), have};
    uint64_t sig = 1469598103934665603ull;
    for (int v : parts) sig = (sig ^ static_cast<uint32_t>(v)) * 1099511628211ull;
    if (sig == l->sig.load()) return;
    l->sig.store(sig);
    l->lines.fetch_add(1);
    auto range = [](float lo, float hi, int dec) {
        if (lo > hi) return std::string("not seen");
        char b[64];
        std::snprintf(b, sizeof b, "%.*f to %.*f", dec, lo, dec, hi);
        return std::string(b);
    };
    int src = l->turbo_src.load();
    logf("%s, the game's values: turbo speed %s (now %.2f; the turbo set follows %s, now at %.2f), gearbox speed %s rpm, "
         "gear ratio %s, camera views seen 0x%X, turbo upgrade level %d, supercharger level %d (selector %d), missed "
         "shifts %d, backfire flags %d; blow-offs played %d, gear lever sounds played %d", g.name,
         range(l->turbo_min.load(), l->turbo_max.load(), 2).c_str(), l->turbo.load(),
         src == 1 ? "the game's value" : src == 2 ? "the spool model" : "nothing (no turbo set playing)",
         l->spool_now.load(), range(l->trans_min.load(), l->trans_max.load(), 0).c_str(),
         range(l->ratio_min.load(), l->ratio_max.load(), 2).c_str(), static_cast<unsigned>(l->views.load()),
         l->turbo_level.load(), l->super_level.load(), l->super_kind.load(), l->missed.load(), l->backfires.load(),
         l->bovs.load(), l->levers.load());
}

// Every 3 s. A line per playing synth for the first 200 lines, then once a minute (their numbers then cover the
// minute), 5000 at most.
void report() {
    int tick    = g_report_ticks++;
    int lines   = g_report_lines.load();
    bool groups = lines < 200 || (lines < 5000 && tick % 20 == 0);
    for (auto& g : g_groups) {
        SynthInst* s = g.inst;
        if (g.state.load() != kAttached || !s || !sounds(s)) continue;
        if (g.channel == 0) report_live(g);
        if (!groups) continue;
        g_report_lines.fetch_add(1);
        uint32_t bits = s->peak_bits.exchange(0);
        float peak;
        std::memcpy(&peak, &bits, 4);
        uint32_t nr = s->reads_since.exchange(0);
        double sum = s->us_sum_x10.exchange(0) / 10.0, mx = s->us_max_x10.exchange(0) / 10.0;
        std::string ex = extras_text(s);
        logf("%s %s: FMOD reads %llu, peak %.4g, %d channel(s); rpm %.0f, throttle %.2f, gear %d, granular share %.2f, "
             "acc %.2f, limiter %.2f, boost %.2f, tunnel %.2f, gear cracks %llu, backfires %llu, throttle stabs %llu%s%s; "
             "render %.1f us per block on average, worst %.1f us", g.name, g.channel_name,
             static_cast<unsigned long long>(s->reads.load()), peak, s->channels.load(), s->target_rpm.load(),
             s->target_thr.load(), s->gear.load(), s->share.load(), s->acc.load(), s->limiter.load(), s->boost.load(),
             s->tunnel.load(), static_cast<unsigned long long>(s->voice.cracks_played),
             static_cast<unsigned long long>(s->voice.backfires_played),
             static_cast<unsigned long long>(s->voice.stabs_played), ex.empty() ? "" : ", with ", ex.c_str(),
             nr ? sum / nr : 0.0, mx);
    }
}

// 0.8.0: one more set in a group's synth (nothing when the car has none, or the synth is full).
void add_extra(SynthInst* s, const fh6::Set* set, int knob_id, int route, bool cabin, int part = P_NONE) {
    if (!set || s->n_extra == kExtras) return;
    Extra& x = s->extra[s->n_extra++];
    x.set    = set;
    x.src    = src_of(set);
    x.scale  = x.src == 2 ? top_of(set) : 1;
    x.knob   = knob_id;
    x.route  = route;
    x.cabin  = cabin;
    x.part   = part;
    x.voice.tune = g_tune;
    x.voice.gain = static_cast<double>(knob(K_GAIN)) * knob(knob_id);
    x.voice.bind(set, s->redline);
    x.voice.limiter_duck = g_limiter_duck;
    x.buf.resize(16384);
    if (route) {
        s->routed = true;
        s->bufL.resize(16384);
        s->bufR.resize(16384);
    }
}

// Makes one group's synth DSP (worker thread). 0.8.2: the car's audio is loaded here if it isn't yet. A load takes
// long enough for the game to rebuild the group for another car, or to let it go, so the group is told by its seq:
// after a load the group goes back to waiting, and its own next update (the game's thread: it's still there) asks
// again, with the audio in; and a synth is given to the group only if it is still the one it was made for.
void make_dsp(Group* g) {
    void* sys = g_system.load();
    EnterCriticalSection(&g_groups_lock);
    const CarMap* cm   = g->car;
    const uint64_t seq = g->seq;
    const bool asked   = g->state.load() == kLoading && cm;
    LeaveCriticalSection(&g_groups_lock);
    if (!asked) return;
    // the group's next state, unless the game has rebuilt it meanwhile (then its new state stands)
    auto settle = [&](int state, SynthInst* inst, void* dsp) {
        EnterCriticalSection(&g_groups_lock);
        bool same = g->seq == seq && g->state.load() == kLoading;
        if (same) {
            if (inst) {
                g->inst = inst;
                g->dsp  = dsp;
            }
            g->state.store(state);
        }
        LeaveCriticalSection(&g_groups_lock);
        return same;
    };
    if (!cm->car) {
        settle(load_audio(*cm) ? kNeedGroup : kFailed, nullptr, nullptr);
        return;
    }
    auto* s   = new SynthInst();
    std::memcpy(s->name, g->name, sizeof s->name);
    s->channel          = g->channel;
    s->channel_name     = g->channel_name;
    const fh6::Car* car = cm->car.get();
    s->car              = car;
    s->hold             = cm->car;
    s->redline          = car->redline;
    s->live.store(g->live);
    const uintptr_t obj = g->obj.load();
    // 0.5.0: the set for this group's upgrade level, and its car's other groups' levels
    int level = 0;
    if (!read(obj + kOffLevel, level) || level < 0 || level > 3) level = 0;
    // 0.5.1: the newest group of that channel for this car (0.5.0 took the first it found, which in the upgrade
    // screen could be one already replaced: its level matched no set and the Engine went quiet for a moment).
    // 0.8.0: the turbo's and the supercharger's levels are fields of the Intake group; and a group may ask for its own.
    auto sibling = [&](const std::string& ch) {
        bool turbo = ch == "Turbo", super = ch == "Super" || ch == "CSC";
        const char* want  = turbo || super ? "Intake" : ch.c_str();
        const Group* best = nullptr;
        for (auto& o : g_groups)
            if (o.obj.load() && o.car_key == g->car_key && o.channel_name && std::strcmp(want, o.channel_name) == 0 &&
                o.state.load() != kIdle && (!best || o.seq > best->seq))
                best = &o;
        int v = 0;
        if (best && !read(best->obj.load() + (turbo ? OFF_TURBO_LEVEL : super ? kOffSuperLevel : kOffLevel), v)) v = 0;
        return v < 0 || v > 3 ? 0 : v;
    };
    int tl = 0, sl = -1, kind = 0;  // the Intake group's: turbo level, supercharger level (-1: none), its selector
    if (g->channel == 0) {
        // The Engine group plays the engine, and everything FH2's own event for it would not carry: the exhaust
        // (0.5.2: the Exhaust group's event isn't heard), the transmission and the two cabin sets.
        s->set       = car->pick(g->channel_name, level, sibling);
        s->main_knob = K_ENGINE;
        s->exhaust_level = sibling("Exhaust");
        s->cam_level     = level;
        if (level == 3 && g_cam_lope.load() && g_fh6_mix.load())
            logf("%s: a race camshaft (the Engine group's level 3): FH6's cam lope plays under 1,500 rpm, on a car "
                 "with an exhaust sound of its own",
                 g->name);
        const fh6::Set* exh = car->pick("Exhaust", s->exhaust_level, sibling);
        add_extra(s, exh, K_EXHAUST, 0, false, P_EXHAUST);
        s->own_exhaust = exh != nullptr;
        // 0.9.0, for FH6's mix: what the main set is, by its folder (the converter names an engine with the exhaust
        // recorded into it <engine>__<exhaust>; FH6's electric cars play an _Exh set as their engine)
        if (s->set) {
            const std::string& f = s->set->folder;
            s->main_part = f.find("__") != std::string::npos ? 1 : f.size() > 4 && f.compare(f.size() - 4, 4, "_Exh") == 0 ? 2 : 0;
        }
        // 0.9.0: the gearbox's whine and FH6's mix go by the gearbox's own upgrade (till now the engine's, which is
        // the camshaft's); where it can't be found, or with TransmissionLevel=-2, by the engine's as before
        int tlv = g_trans_level.load(), how = 0, cars = 0;
        int own = gearbox_level(obj, how, cars);
        s->trans_level = tlv >= 0 ? tlv : tlv == -1 && own >= 0 ? own : level;
        if (g_gear_hooked || g_car_hooked) {
            if (own >= 0)
                logf("%s: the gearbox's upgrade level is %d (the engine's is %d; %s)%s", g->name, own, level,
                     how == 1   ? "read from the car this sound belongs to"
                     : how == 2 ? "kept from when the car's level record was filled, by its audio object"
                                : "kept from when a level record that says the same was filled",
                     tlv >= 0   ? "; the gearbox whine goes by your choice on the Mods page"
                     : tlv == -2 ? "; the gearbox whine goes by the engine's, as you chose"
                                 : "; the gearbox whine and the upshift bang go by it");
            else
                logf("%s: the gearbox's upgrade level wasn't found for this car (none of the %d car(s) seen driving "
                     "their audio leads to this sound, and no level record like its was seen being filled), so the "
                     "gearbox whine goes by the engine's (%d), as before",
                     g->name, cars, level);
        }
        add_extra(s, car->pick("Transmission", s->trans_level, sibling), K_TRANS, 0, false, P_TRANS);
        s->key.resize(16384);
        add_extra(s, car->pick("InternalL", level, sibling), K_CABIN, 1, true);
        add_extra(s, car->pick("InternalR", level, sibling), K_CABIN, 2, true);
    } else if (g->channel == 2) {
        // The Intake group plays the intake, the supercharger (0.4.0), the turbo and its blow-off valve.
        s->set       = car->pick(g->channel_name, level, sibling);
        s->main_knob = K_INTAKE;
        read(obj + OFF_TURBO_LEVEL, tl);
        read(obj + kOffSuperLevel, sl);
        read(obj + OFF_SUPER_KIND, kind);
        int tlev = tl < 0 ? 0 : tl > 3 ? 3 : tl;
        int slev = sl < 0 || sl > 3 ? 0 : sl;  // -1: no supercharger part (the GTD pack: FH6's stock set)
        const fh6::Set* csc = car->pick("CSC", slev, sibling);
        const fh6::Set* sup = car->pick("Super", slev, sibling);
        bool use_csc        = csc && (!sup || (sl >= 0 && kind != g_dsc_selector));
        add_extra(s, use_csc ? csc : sup, K_SUPER, 0, false, use_csc ? P_CSC : P_DSC);
        const fh6::Set* turbo = car->pick("Turbo", tlev, sibling);
        add_extra(s, turbo, K_TURBO, 0, false, P_TURBO);
        s->turbo_level = tlev;
        s->super_level = slev;
        // a car with turbo sets but none at this level has no turbo fitted, so no blow-off valve either
        bool fitted = turbo || !car->find("Turbo");
        int bkind = -1, blev = 0;
        if (fitted && car->bov_bank(0, tlev)) {
            bkind = 0;
            blev  = tlev;
        } else if (use_csc && car->bov_bank(1, slev)) {
            bkind = 1;
            blev  = slev;
        }
        if (bkind >= 0) {
            s->bov_centrifugal = bkind == 1;
            s->bov_bank = car->bov_bank(bkind, blev, 1);
            for (int i = 0; i < 3; ++i) s->bov_sized[i] = car->bov_bank(bkind, blev, i);
        }
    }
    // (the Exhaust group has no set: it only takes its stock loops out)
    s->src        = src_of(s->set);
    s->scale      = s->src == 2 ? top_of(s->set) : 1;
    if (s->set && s->src == 0) {  // 0.9.0: the lowest revs the set was recorded at, the mix's first guess at the idle
        double f = s->set->get("ControlValueFactor", 1), low = 1e18;
        for (auto& e : s->set->emitters)
            if (!e.loops.empty() && e.loops.front().rpm < low) low = e.loops.front().rpm;
        s->lowest = low < 1e17 && f > 0 ? low / f : 0;
    }
    s->voice.tune = g_tune;
    s->voice.gain = static_cast<double>(knob(K_GAIN)) * knob(s->main_knob);
    s->voice.bind(s->set, s->redline);
    // 0.3.0: the gear crack and limiter one-shots play in the Engine channel only; every set fades under the limiter
    if (g->channel == 0) s->voice.bind_oneshots(car);
    if (!car->cracks.empty()) {  // 0.9.0: how long the car's gear cracks last, for the sets that don't play them
        double n = 0;
        for (auto& c : car->cracks) n += static_cast<double>(c.size());
        s->voice.duck_len = n / static_cast<double>(car->cracks.size());
    }
    s->voice.limiter_duck = g_limiter_duck;
    if (g_tunnel_on && sounds(s)) {
        s->tv.setup(g_tunnel);
        s->tv_on = true;
    }
    s->shaping            = g_shaping;
    s->shaping.rpm_scalar = g_use_rpm_scalar ? car->rpm_scalar : 1.0;
    s->buf.resize(16384);
    s->lev.resize(16384);
    void* dsp = nullptr;
    t_pending = s;
    int r     = sys ? at<CreateDspFn>(RVA_SYS_CREATEDSP)(sys, &g_synth_desc, &dsp) : -5;
    t_pending = nullptr;
    if (r != 0 || !dsp) {
        logf("%s %s: createDSP failed (%d); this group keeps its own sound", g->name, g->channel_name, r);
        settle(kFailed, nullptr, nullptr);
        s->hold.reset();
        return;  // s is leaked on purpose (FMOD may hold it)
    }
    std::string ex = extras_text(s);
    if (s->set)
        logf("%s %s: synth DSP made for %s's %s set at upgrade level %d (%zu emitter(s))%s%s", g->name, g->channel_name,
             cm->synth_name.c_str(), s->set->folder.c_str(), level, s->set->emitters.size(),
             ex.empty() ? "" : ", with ", ex.c_str());
    else if (sounds(s))
        logf("%s %s: synth DSP made for %s: no %s set at upgrade level %d, but it plays %s", g->name, g->channel_name,
             cm->synth_name.c_str(), g->channel_name, level, ex.empty() ? "the blow-off valve" : ex.c_str());
    else
        logf("%s %s: no set in %s.synth at upgrade level %d, so it's muted (its sound plays in another channel's synth)",
             g->name, g->channel_name, cm->synth_name.c_str(), level);
    if (g->channel == 2)
    {
        logf("%s Intake: turbo upgrade level %d, supercharger level %d (selector %d); blow-off sounds: %s", g->name, tl,
             sl, kind, s->bov_bank ? s->bov_bank->dir.c_str() : "none");
        int32_t v[10];
        if (level_record(obj, v))
            logf("%s: the game's level record (+0x5C to +0x80: intake, camshaft (the Engine group's), exhaust, "
                 "supercharger, turbo, camshaft again, ?, weight reduction, ?, selector): %d %d %d %d %d %d %d %d %d %d",
                 g->name, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9]);
    }
    if (!settle(kReady, s, dsp)) {  // kReady: the group's own update attaches it
        retire(s);
        logf("%s %s: the game rebuilt this group while its synth was being made; the next one is made for it", g->name,
             g->channel_name);
    }
}

// 0.7.0: kChecks against the game's exe on disk (fh2mod_init runs before the game's code is there to read). The
// worker checks the running code again before it hooks anything.
bool exe_matches(std::string& why) {
    std::wstring exe = std::wstring(g_api->game_dir ? g_api->game_dir : L"") + L"\\forza_durango_release_final.exe";
    HANDLE h = CreateFileW(exe.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) { why = "the game's exe can't be read"; return false; }
    auto at = [&](uint64_t off, void* out, DWORD n) {
        LARGE_INTEGER li;
        li.QuadPart = static_cast<LONGLONG>(off);
        DWORD got = 0;
        return SetFilePointerEx(h, li, nullptr, FILE_BEGIN) && ReadFile(h, out, n, &got, nullptr) && got == n;
    };
    bool ok = true;
    uint32_t pe = 0;
    uint16_t nsec = 0, optsz = 0;
    ok = at(0x3C, &pe, 4) && at(pe + 6, &nsec, 2) && at(pe + 20, &optsz, 2) && nsec > 0 && nsec < 64;
    struct Sec { uint32_t vsize, va, rsize, rptr; };
    std::vector<Sec> secs;
    for (uint16_t i = 0; ok && i < nsec; i++) {
        uint32_t v[4];
        ok = at(pe + 24 + optsz + 40ull * i + 8, v, sizeof v);
        secs.push_back({v[0], v[1], v[2], v[3]});
    }
    for (const auto& c : kChecks) {
        if (!ok) break;
        const Sec* s = nullptr;
        for (const auto& x : secs)
            if (c.rva >= x.va && c.rva + sizeof c.bytes <= x.va + std::max(x.vsize, x.rsize)) s = &x;
        uint8_t b[sizeof c.bytes];
        if (!s || !at(s->rptr + (c.rva - s->va), b, sizeof b) || std::memcmp(b, c.bytes, sizeof b) != 0) {
            why = std::string(c.name) + " doesn't match this build";
            ok = false;
        }
    }
    CloseHandle(h);
    if (!ok && why.empty()) why = "the game's exe isn't laid out as expected";
    return ok;
}

// 0.7.0: a car pack's engine sound is a stock one in its SQL (the pack.ini's engine_sound_base), so the car is never
// silent; for each listed pack car whose .synth and audio are all there, this gives its engine a sound name of its
// own, which is what the synth and the name swap key on: till 0.8.0 the pack's engine_sound (the platform links the
// base bank under it), from 0.8.1 the base car's own name in another letter case (see the top of the file).
void rename_engines() {
    std::string why;
    bool any = false;
    for (const auto& c : g_cars) any |= !c.car_media.empty();
    if (!any) {
        for (const auto& c : g_cars)
            if (!c.base_audio.empty() && c.car_media.empty())
                logf("%s (%s): the platform doesn't name its car (2.9.0 does), so its pack's own engine sound name stays "
                     "as its SQL has it", c.audio_name.c_str(), c.from.c_str());
        return;
    }
    if (!exe_matches(why)) {
        logf("%s, so car packs keep their stock engine sounds", why.c_str());
        return;
    }
    std::vector<std::pair<std::string, unsigned>> shared; // a base sound name in lower case: how many cars have it
    for (auto& c : g_cars) {
        if (c.car_media.empty() || c.base_audio.compare(0, 3, "PG_") != 0 || c.base_audio.size() <= 3) continue;
        fh6::Car probe;
        std::string err;
        if (!fh6::load_car(c.dir, c.synth_name, probe, err, true)) {
            logf("%s (%s): %s.synth isn't complete (%s), so the car keeps its stock engine sound %s", c.car_media.c_str(),
                 c.from.c_str(), c.synth_name.c_str(), err.c_str(), c.base_audio.c_str());
            continue;
        }
        // 0.8.1: its base car's sound name in a letter case of its own (the first such car's first letter flipped,
        // the next one's second, ...): one bank file and one loaded bank for all of them, a name each
        const std::string base = c.base_audio.substr(3); // without "PG_"
        std::string low        = base;
        for (char& ch : low)
            if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch + 32);
        unsigned nth = 0;
        for (auto& s : shared)
            if (s.first == low) nth = ++s.second;
        if (!nth) {
            shared.emplace_back(low, 1u);
            nth = 1;
        }
        // the names are plain (the platform takes letters, digits and _ only), so no quoting beyond the quotes
        const std::string own = fh6::case_variant(base, nth);
        if (own.empty()) {
            logf("%s (%s): %u car packs' cars share %s, more than its name has spellings, so this one keeps that stock "
                 "engine sound", c.car_media.c_str(), c.from.c_str(), nth, c.base_audio.c_str());
            continue;
        }
        c.game_name = "PG_" + own;
        c.own       = game_string(c.audio_name);
        const std::string sql = "UPDATE Data_Engine SET MediaName = '" + own + "' WHERE EngineID IN (SELECT EngineID FROM "
                                "List_UpgradeEngine WHERE IsStock = 1 AND Ordinal IN (SELECT Id FROM Data_Car WHERE MediaName = '" +
                                c.car_media + "' COLLATE NOCASE));";
        g_api->add_sql(g_mod, sql.c_str());
        // 0.7.2: an electric car's sound name is its motor's (the game's bank query is Data_Engine's UNION Data_Motor's)
        const std::string motor = "UPDATE Data_Motor SET MediaName = '" + own + "' WHERE MotorID IN (SELECT MotorID FROM "
                                  "List_UpgradeMotor WHERE IsStock = 1 AND Ordinal IN (SELECT Id FROM Data_Car WHERE "
                                  "MediaName = '" + c.car_media + "' COLLATE NOCASE));";
        g_api->add_sql(g_mod, motor.c_str());
        c.renamed = true;
        logf("%s (%s): the game has its engine sound as %s: %s's bank and events, shared with every car on them, and "
             "the synth's by its spelling", c.car_media.c_str(), c.from.c_str(), own.c_str(), c.base_audio.c_str());
    }
}

bool bytes_match(const Check& c) {
    __try {
        return std::memcmp(reinterpret_cast<const void*>(g_base + c.rva), c.bytes, sizeof c.bytes) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// 0.8.2: a synth that plays no more: quiet from the mixer's next block, its hold on its car's audio dropped 2 s later
void retire(SynthInst* s) {
    s->orphan.store(true);
    EnterCriticalSection(&g_groups_lock);
    g_retired.emplace_back(s, GetTickCount64());
    LeaveCriticalSection(&g_groups_lock);
}

// 0.8.2: drops the holds of synths that went quiet 2 s ago or more, and frees a car's audio a minute after nothing
// holds it (worker thread). shortcut: a synth whose group is never rebuilt (its car's audio object just goes) keeps its
// hold, so that car's audio stays loaded till the game closes, as every car's did till 0.8.1; if the logs show cars
// that stay loaded, notice a group the game no longer updates.
void free_unused() {
    ULONGLONG now = GetTickCount64();
    EnterCriticalSection(&g_groups_lock);
    for (size_t i = 0; i < g_retired.size();)
        if (now - g_retired[i].second >= 2000) {
            SynthInst* s = g_retired[i].first;
            s->hold.reset();  // the cache still has the car, so that isn't freed under the lock
            // its buffers too (the mixer leaves an orphan at the top of its block; the SynthInst itself stays, as
            // FMOD's DSP still points at it)
            std::vector<float>().swap(s->buf);
            std::vector<float>().swap(s->bufL);
            std::vector<float>().swap(s->bufR);
            for (auto& x : s->extra) std::vector<float>().swap(x.buf);
            g_retired[i] = g_retired.back();
            g_retired.pop_back();
        } else {
            ++i;
        }
    LeaveCriticalSection(&g_groups_lock);
    for (auto& c : g_cars) {
        if (!c.car) continue;
        if (c.car.use_count() > 1) {
            c.unused_since = 0;
        } else if (!c.unused_since) {
            c.unused_since = now;
        } else if (now - c.unused_since >= 60000) {
            logf("%s: no synth has played %s.synth for a minute, so its audio is freed (%.1f MB)", c.audio_name.c_str(),
                 c.synth_name.c_str(), c.car->bytes / 1048576.0);
            c.car.reset();
            c.unused_since = 0;
        }
    }
}

DWORD WINAPI worker(LPVOID) {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    g_qpc_ms = 1000.0 / static_cast<double>(f.QuadPart);
    g_qpc_us = 1e6 / static_cast<double>(f.QuadPart);
    load_cars();
    bool any = false;
    // a renamed car needs the name swap even if its synth didn't load: else its own sound name finds no events
    for (auto& c : g_cars) any |= c.ok || c.renamed;
    if (!any) {
        logf("no car's synth loaded, so nothing changes");
        return 0;
    }

    void* base = g_api->wait_for_code(0xFFFFFFFFu);
    if (!base) return 0;
    g_base = reinterpret_cast<uintptr_t>(base);
    for (const auto& c : kChecks)
        if (!bytes_match(c)) {
            logf("%s (game+0x%llX) doesn't match this build, so the wrapper stays off", c.name, static_cast<unsigned long long>(c.rva));
            return 0;
        }

    if (g_capture_seconds > 0) {
        for (auto& c : g_captures) {
            c.samples.resize(static_cast<size_t>(g_capture_seconds) * 48000);
            c.blocks.resize(static_cast<size_t>(g_capture_seconds) * 400);
        }
        for (auto& t : g_taps) {
            t.buf.resize(static_cast<size_t>(g_capture_seconds) * 48000 * 2);
            t.blocks.resize(static_cast<size_t>(g_capture_seconds) * 400);
        }
        g_fields.resize(static_cast<size_t>(g_capture_seconds) * 250);
    }

    FH2Hook* hooks[] = {
        g_api->hook_instruction(g_mod, "engine group event path", at<void*>(RVA_PATH_BUILDER_BODY), path_builder_at, nullptr),
        g_api->hook_instruction(g_mod, "engine sound settings file name", at<void*>(RVA_SETTINGS_NAME), settings_name_at, nullptr),
        g_api->hook_function(g_mod, "engine group update", at<void*>(RVA_GROUP_UPDATE), reinterpret_cast<void*>(update_detour),
                             reinterpret_cast<void**>(&g_update_orig)),
    };
    for (FH2Hook* h : hooks)
        if (!h) {
            logf("a hook couldn't be made (the line above says why), so the wrapper stays off");
            return 0;
        }
    // 0.8.2 probe, optional: the rest works without it
    if (!bytes_match({"group levels copy", RVA_LEVEL_COPY, {0x8B, 0x46, 0x6C, 0x89, 0x47, 0x38, 0x8B, 0x46}}) ||
        !g_api->hook_instruction(g_mod, "group levels (probe)", at<void*>(RVA_LEVEL_COPY), level_copy_at, nullptr))
        logf("the level record probe isn't hooked (this build differs there); nothing else changes");
    // 0.9.0, optional too: the gearbox's own upgrade level, read where the game fills the level record
    if (bytes_match({"level record filled", RVA_LEVEL_FILLED, {0xC6, 0x85, 0x99, 0x00, 0x00, 0x00, 0x00, 0x41}}) &&
        bytes_match({"level record fill", RVA_LEVEL_FILL, {0x41, 0x8B, 0x85, 0x44, 0x4B, 0x00, 0x00, 0x89}}) &&
        bytes_match({"car's audio object", RVA_AUDIO_OF_CAR, {0x48, 0x8B, 0x8F, 0xE0, 0x4D, 0x00, 0x00, 0x48}}) &&
        bytes_match({"audio object's level record", RVA_RECORD_KEPT, {0x48, 0x8D, 0x8F, 0xF0, 0x01, 0x00, 0x00, 0x49}}) &&
        g_api->hook_instruction(g_mod, "gearbox upgrade level", at<void*>(RVA_LEVEL_FILLED), level_fill_at, nullptr))
        g_gear_hooked = true;
    else
        logf("the gearbox's upgrade level can't be read where the game fills a car's level record (this build differs "
             "there)");
    // twenty-second build, optional as well: each car, where it drives its audio, so a group leads back to its car
    if (bytes_match({"car's audio update", RVA_CAR_AUDIO_UPDATE, {0xC5, 0xE8, 0x57, 0xD2, 0xC5, 0xF8, 0x2F, 0x91}}) &&
        bytes_match({"car's audio object", RVA_AUDIO_OF_CAR, {0x48, 0x8B, 0x8F, 0xE0, 0x4D, 0x00, 0x00, 0x48}}) &&
        bytes_match({"audio go-between's target", RVA_PROXY_TARGET, {0x4C, 0x8B, 0x47, 0x18, 0xC6, 0x44, 0x24, 0x28}}) &&
        bytes_match({"audio object's groups", RVA_AUDIO_GROUPS, {0x48, 0x8D, 0x79, 0x50, 0x80, 0xBD, 0x98, 0x00}}) &&
        g_api->hook_instruction(g_mod, "car's audio update", at<void*>(RVA_CAR_AUDIO_UPDATE), car_audio_at, nullptr))
        g_car_hooked = true;
    else
        logf("cars can't be followed to their sounds (this build differs there, or the line above says why)%s",
             g_gear_hooked ? ", so a car that was there before the wrapper started keeps the engine's upgrade for its "
                             "gearbox whine; nothing else changes"
                           : "");
    if (!g_gear_hooked && !g_car_hooked)
        logf("the gearbox's upgrade level can't be read at all, so the gearbox whine goes by the engine's upgrade, as "
             "before; nothing else changes");
    // twenty-third build: whose car a group belongs to (nothing is hooked for it: the group has the flag)
    g_focus_known =
        bytes_match({"player's car found", RVA_FOCUS_FOUND, {0x48, 0x85, 0xC0, 0x0F, 0x95, 0xC1, 0x41, 0x88}}) &&
        bytes_match({"group's Focus flag", RVA_FOCUS_COPY, {0x0F, 0xB6, 0x86, 0x6B, 0x01, 0x00, 0x00, 0x89}}) &&
        bytes_match({"group's Focus sent", RVA_FOCUS_SENT, {0xC5, 0xF9, 0x6E, 0x8B, 0xCC, 0xFE, 0xFF, 0xFF}});
    if (!g_focus_known)
        logf("the player's car can't be told from the others (this build differs there), so every car is mixed like "
             "the player's, as before; nothing else changes");
    if (!g_api->enable_hooks(g_mod, nullptr)) {
        logf("the hooks couldn't be switched on, so the wrapper stays off");
        g_api->disable_hooks(g_mod, nullptr);
        return 0;
    }
    logf("ready: volume %.2f (Engine %.2f, Exhaust %.2f, Intake %.2f), stock mix %.2f, RPM easing %.0f ms, throttle easing "
         "%.0f ms, capture %d s; synth: loop rho %.2f, balance %.0f ms, rate %.0f ms, acc/dec %.0f ms over throttle %.2f-%.2f",
         knob(K_GAIN), knob(K_ENGINE), knob(K_EXHAUST), knob(K_INTAKE), knob(K_STOCK), knob(K_RPM_SMOOTH),
         g_thr_tau * 1000.0f, g_capture_seconds, g_tune.rho, g_tune.balance_tau * 1000, g_tune.rate_tau * 1000,
         g_tune.accdec_tau * 1000, g_tune.accdec_lo, g_tune.accdec_hi);
    logf("shifts and limiter: RPM easing %.0f ms for %.0f ms after a gear change, RPM scalar %s, gear crack gain %.2f, "
         "limiter gain %.2f, synth under the limiter %.0f%%", g_shaping.shift_rpm_tau * 1000, g_shaping.shift_window * 1000,
         g_use_rpm_scalar ? "on" : "off", knob(K_CRACK), knob(K_LIMITER), (1 - g_limiter_duck) * 100);
    logf("tunnel reverb %s: gain %.2f, decay %.0f ms, bass %+.0f dB, from the send to return %d", g_tunnel_on ? "on" : "off",
         knob(K_TUNNEL), g_tunnel.decay_s * 1000, g_tunnel.bass_db, g_tunnel_return);
    logf("supercharger gain %.2f; backfires above %.0f rpm, gain %.2f, follow-up chance %.2f, from %s; throttle body gain "
         "%.2f", knob(K_SUPER), g_shaping.backfire_min_rpm, knob(K_BACKFIRE), knob(K_BACKFIRE_MORE),
         g_backfire_source.load() ? "the game's flag" : "the throttle", knob(K_TBODY));
    logf("FH6's own mix %s (Fh6Mix); the rev limiter: %s (LimiterMode %d); the gear lever is heard %s; the cockpit is "
         "camera view %d (CockpitView)",
         g_fh6_mix.load() ? "on: each part plays at the level FH6's car event gives it" : "off: each part plays as its set has it",
         g_limiter_mode.load() == 0   ? "the engine's own sound through the game's fuel cuts; the limiter's recordings aren't heard"
         : g_limiter_mode.load() == 1 ? "the limiter's recordings play on top of the engine"
         : g_limiter_mode.load() == 2 ? "the limiter's recordings only push the exhaust down and aren't heard themselves"
                                      : "the limiter's recordings play on top of the engine and, with backfires, push the exhaust down",
         g_limiter_mode.load(), g_lever_outside ? "in every view" : "in the cockpit only", g_interior_view);
    logf("FH6's mix for cars that aren't the player's %s (OtherCarsMix)%s", g_other_mix.load() ? "on" : "off",
         !g_fh6_mix.load()     ? ": it does nothing with FH6's own mix off"
         : g_other_mix.load() ? ": their parts play at the levels FH6's event for such a car gives them"
                              : ": they are mixed like the player's car");
    logf("FH6's low cut %s (LowCut=%d): %s", g_low_cut.load() ? "on" : "off", g_low_cut.load(),
         g_low_cut.load() == 1   ? "FH6 sounds leave the game with the low end FH6's own mixer gives them (the rumble "
                                   "under about 40 Hz gone), allowing for the 80 Hz high-pass FH2's mixer already has "
                                   "on a car's engine: here 18.5 dB down at 26 Hz and 2 to 3 dB up from 50 to 110 Hz"
         : g_low_cut.load() == 2 ? "FH6's cut alone, as if FH2's mixer had no filter of its own: 29 dB down at 26 Hz, "
                                   "3 dB at 53 Hz, nothing from 80 Hz up"
                                 : "the low end is left as FH2's mixer has it, which measured in game is within "
                                   "about 2 dB of FH6's own");
    logf("FH6's brightness %s (Fh6Tone): %s", g_fh6_tone.load() ? "on" : "off",
         g_fh6_tone.load() ? "every FH6 sound 3.5 dB stronger from about 350 Hz up, as recordings of FH6 have it"
                           : "the sound's tone as the synth makes it");
    logf("FH6's equalisers %s (Fh6Eq): %s", g_fh6_eq.load() ? "on" : "off",
         g_fh6_eq.load() ? (g_fh6_mix.load() ? "FH6's master steps on every car (120 Hz 1.5 dB down, the top up to 2 dB "
                                               "from 8 kHz) and the exhaust's own on the player's car (1 kHz half a dB "
                                               "up, the top up to 1.5 dB from 4.5 kHz)"
                                             : "FH6's master steps on every car (120 Hz 1.5 dB down, the top up to 2 dB "
                                               "from 8 kHz); the exhaust's own needs FH6's mix on")
                         : "the tone is left as before the twenty-sixth build");
    logf("FH6's upshift bang %s (ShiftBang) and overrun pops %s (OverrunPops)%s", g_shift_bang.load() ? "on" : "off",
         g_overrun.load() ? "on" : "off", g_fh6_mix.load() ? "" : ": neither plays with FH6's own mix off");
    logf("FH6's cam lope %s (CamLope=%d): with a race camshaft the exhaust's level dips about twice a second under "
         "1,500 rpm%s%s",
         g_cam_lope.load() ? "on" : "off", g_cam_lope.load(),
         g_cam_lope.load() == 2 ? ", whatever the throttle, as FH6's own event has it"
         : g_cam_lope.load() ? ", off the throttle only: it leaves as the throttle opens" : "",
         g_fh6_mix.load() ? "" : "; it doesn't play with FH6's own mix off");
    logf("the engine's recorded cycles are put together %s (GrainRules=%d)",
         g_grain_rules.load() ? "by the rules FH3's synth has: each carries on into the one recorded after it"
                              : "by SynthWrapper's earlier rules",
         g_grain_rules.load());
    logf("gear changes: %s (GearRules=%d)",
         g_gear_rules.load() ? "as in FH3's synth: the gear crack's envelope turns the engine down while the crack "
                               "plays, and the volume after a gear change runs after upshifts only"
                             : "the gear crack's envelope shapes the crack itself, and the volume after a gear "
                               "change runs after every gear change",
         g_gear_rules.load());
    logf("upshifts: %s (ShiftLift=%d)",
         g_shift_lift.load() ? "the game's lift for the shift reaches the engine sound, which dips for it"
                             : "the engine sound keeps the throttle through the shift",
         g_shift_lift.load());
    logf("rise from idle: %s (RiseFromIdle=%d)",
         g_rise_trim.load() ? "the engine sound goes into FH2's mixer 2.5 dB lower, so its compressor leaves the rise "
                              "from idle to full throttle as FH6 has it"
                            : "the engine sound goes into FH2's mixer at full level, and its compressor takes about "
                              "1.5 dB off the rise from idle",
         g_rise_trim.load());
    logf("under the bottom of a sound's rev range (its MinRPM) %s (IdleRevs=%d)",
         g_idle_revs.load() ? "the sound follows the engine's revs down, as FH6 plays it: a car that idles lower "
                              "than that idles at its own revs"
                            : "the sound stays there, as before: a car that idles lower than that plays the sound "
                              "too high at idle",
         g_idle_revs.load());
    logf("on a part throttle, while the on-throttle and off-throttle sound play together, their level %s "
         "(ChangeoverLevel=%d)",
         g_blend_level.load() ? "is kept at what the two add up to apart, so it doesn't sag or swell where the two "
                                "recordings are out of step"
                              : "is left as it comes, as before: it sags and swells where the two recordings are "
                                "out of step",
         g_blend_level.load());
    logf("where two recordings of the engine play together (neighbouring rev loops, the loops and the sweep) their "
         "level %s (CrossfadeLevel=%d)",
         g_even_level.load() ? "is kept at what they add up to apart, so it doesn't rise where they overlap"
                             : "is left as it comes, as before: up to 3 dB louder where they overlap",
         g_even_level.load());
    logf("in gear the choice between the steady recordings and the accelerating ones goes by %s (RateTrend=%d)",
         g_rate_trend.load() ? "the trend of the revs, so the driveline's shuffle doesn't flick it back and forth"
                             : "every move of the revs, as FH3's synth takes it",
         g_rate_trend.load());
    logf("cinematic mode is %s (Cinematic=%d, CinematicAmount=%.2f)",
         g_cinematic.load() ? "on: every car boomy and loud, with a bigger tunnel and louder bangs and pops"
                            : "off",
         g_cinematic.load(), knob(K_CINEMA));
    logf("in gear the revs are eased over the Rev smoothing time%s (RevCatchUp=%d)",
         g_rev_catch.load() ? ", and quicker once the note is more than about a semitone behind the rev counter "
                              "(RevCatchUpCents), so a big move is not left behind"
                            : " however far behind the note is, as before",
         g_rev_catch.load());
    logf("with the clutch in or in neutral the revs are %s (FreeRevs=%d)",
         g_free_revs.load() ? "followed quickly, so a blip, a rev-matched downshift or a launch sounds as the rev "
                              "counter shows it (FreeRevMs)"
                            : "eased as in gear, as before: a blip peaks lower and later than the rev counter",
         g_free_revs.load());
    logf("the on-throttle and off-throttle sound change over %s (ThrottleChangeover=%d)",
         g_changeover.load() ? "as in FH3's synth: off-throttle out by throttle 0.10, on-throttle in from 0.20"
                             : "in one crossfade from throttle 0.05 to 0.35",
         g_changeover.load());
    logf("0.8.0 parts: turbo gain %.2f (pitch %.2f), blow-off gain %.2f above boost %.2f, gearbox whine gain %.2f (level "
         "%d, -1 = the gearbox's own upgrade, -2 = the engine's; speed x%.2f; full at %.0f rpm, 0 = the redline), gear lever gain %.2f, cabin gain %.2f "
         "(view %d), reverse tone gain %.2f, engine pitch %.2f, volume after a gear change %s, positive-displacement "
         "selector %d",
         knob(K_TURBO), knob(K_TURBO_PITCH), knob(K_BOV), g_shaping.bov_min_boost, knob(K_TRANS), g_trans_level.load(),
         g_trans_scale, g_trans_norm, knob(K_SHIFTER), knob(K_CABIN), g_interior_view, knob(K_REVERSE), knob(K_PITCH),
         g_shift_volume ? "on" : "off", g_dsc_selector);

    for (int tick = 0;; ++tick) {
        Sleep(50);
        for (auto& g : g_groups)
            if (g.state.load() == kLoading) make_dsp(&g);
        if (tick % 20 == 19) free_unused(); // every second
        if (tick % 60 == 59) report(); // every 3 s
        bool snap = tick % 100 == 99; // 0.3.2: every 5 s, what's recorded so far
        write_captures(snap);
        write_tap(snap);
    }
}

// ---- the Mods page (0.8.0) -------------------------------------------------------------------------------------
// The callbacks run on the game's UI thread: they take the value (the mixer reads it in its next block) and leave
// the ini to the saver thread, which writes a second after the last change, so a held stick is one write.

std::atomic<int> g_enabled_next{1};
std::atomic<int> g_page_dirty{0};  // bit 0 Enabled, bit 1 TransmissionLevel, bit 2 BackfireSource, 3 Fh6Mix, 4 LimiterMode, 5 ShiftBang, 6 OverrunPops, 7 GrainRules, 8 GearRules, 9 CamLope, 10 IdleRevs, 11 ChangeoverLevel, 12 FreeRevs, 13 RevCatchUp, 14 CrossfadeLevel, 15 RateTrend, 16 Cinematic, 17 OtherCarsMix, 18 LowCut, 19 Fh6Eq, 20 ShiftLift, 21 RiseFromIdle, 22 Fh6Tone

void on_knob(void* user, const char*, float value) {
    int k = static_cast<int>(reinterpret_cast<intptr_t>(user));
    if (k < 0 || k >= K_COUNT || value != value) return;
    const KnobDef& d = kKnobs[k];
    g_knob[k].store(value < d.hmin ? d.hmin : value > d.hmax ? d.hmax : value);
    g_knob_dirty[k].store(true);
    g_knob_changed.store(GetTickCount64());
}

void on_enabled(void*, const char*, int value) {
    g_enabled_next.store(value ? 1 : 0);  // the synth itself only changes at the next start
    g_page_dirty.fetch_or(1);
    g_knob_changed.store(GetTickCount64());
}

void on_trans_level(void*, const char*, int value) {
    // the first choice follows the gearbox's own upgrade, the last the engine's (as before 0.9.0)
    g_trans_level.store(value == 5 ? -2 : value < 1 || value > 4 ? -1 : value - 1);
    g_page_dirty.fetch_or(2);
    g_knob_changed.store(GetTickCount64());
}

void on_backfire_source(void*, const char*, int value) {
    g_backfire_source.store(value == 1 ? 1 : 0);
    g_page_dirty.fetch_or(4);
    g_knob_changed.store(GetTickCount64());
}

void on_fh6_mix(void*, const char*, int value) {
    g_fh6_mix.store(value ? 1 : 0);
    g_page_dirty.fetch_or(8);
    g_knob_changed.store(GetTickCount64());
}

void on_other_mix(void*, const char*, int value) {
    g_other_mix.store(value ? 1 : 0);
    g_page_dirty.fetch_or(131072);
    g_knob_changed.store(GetTickCount64());
}

void on_low_cut(void*, const char*, int value) {
    static int was = 1;  // on again after off: the way it was on (2 comes from the ini only)
    if (int now = g_low_cut.load()) was = now;
    g_low_cut.store(value ? was : 0);
    g_page_dirty.fetch_or(262144);
    g_knob_changed.store(GetTickCount64());
}

void on_fh6_tone(void*, const char*, int value) {
    g_fh6_tone.store(value ? 1 : 0);
    g_page_dirty.fetch_or(4194304);
    g_knob_changed.store(GetTickCount64());
}

void on_fh6_eq(void*, const char*, int value) {
    g_fh6_eq.store(value ? 1 : 0);
    g_page_dirty.fetch_or(524288);
    g_knob_changed.store(GetTickCount64());
}

void on_shift_bang(void*, const char*, int value) {
    g_shift_bang.store(value ? 1 : 0);
    g_page_dirty.fetch_or(32);
    g_knob_changed.store(GetTickCount64());
}

void on_overrun(void*, const char*, int value) {
    g_overrun.store(value ? 1 : 0);
    g_page_dirty.fetch_or(64);
    g_knob_changed.store(GetTickCount64());
}

void on_cam_lope(void*, const char*, int value) {
    g_cam_lope.store(value ? (g_cam_lope.load() == 2 ? 2 : 1) : 0);  // 2 (the ini's) stays 2 while it is on
    g_page_dirty.fetch_or(512);
    g_knob_changed.store(GetTickCount64());
}

void on_even_level(void*, const char*, int value) {
    g_even_level.store(value ? 1 : 0);
    g_page_dirty.fetch_or(16384);
    g_knob_changed.store(GetTickCount64());
}

void on_rate_trend(void*, const char*, int value) {
    g_rate_trend.store(value ? 1 : 0);
    g_page_dirty.fetch_or(32768);
    g_knob_changed.store(GetTickCount64());
}

void on_cinematic(void*, const char*, int value) {
    g_cinematic.store(value ? 1 : 0);
    g_page_dirty.fetch_or(65536);
    g_knob_changed.store(GetTickCount64());
}

void on_rev_catch(void*, const char*, int value) {
    g_rev_catch.store(value ? 1 : 0);
    g_page_dirty.fetch_or(8192);
    g_knob_changed.store(GetTickCount64());
}

void on_free_revs(void*, const char*, int value) {
    g_free_revs.store(value ? 1 : 0);
    g_page_dirty.fetch_or(4096);
    g_knob_changed.store(GetTickCount64());
}

void on_blend_level(void*, const char*, int value) {
    g_blend_level.store(value ? 1 : 0);
    g_page_dirty.fetch_or(2048);
    g_knob_changed.store(GetTickCount64());
}

void on_idle_revs(void*, const char*, int value) {
    g_idle_revs.store(value ? 1 : 0);
    g_page_dirty.fetch_or(1024);
    g_knob_changed.store(GetTickCount64());
}

void on_shift_lift(void*, const char*, int value) {
    g_shift_lift.store(value ? 1 : 0);
    g_page_dirty.fetch_or(1048576);
    g_knob_changed.store(GetTickCount64());
}

void on_rise_trim(void*, const char*, int value) {
    g_rise_trim.store(value ? 1 : 0);
    g_page_dirty.fetch_or(2097152);
    g_knob_changed.store(GetTickCount64());
}

void on_gear_rules(void*, const char*, int value) {
    g_gear_rules.store(value ? 1 : 0);
    g_page_dirty.fetch_or(256);
    g_knob_changed.store(GetTickCount64());
}

void on_grain_rules(void*, const char*, int value) {
    g_grain_rules.store(value ? 1 : 0);
    g_page_dirty.fetch_or(128);
    g_knob_changed.store(GetTickCount64());
}

void on_limiter_mode(void*, const char*, int value) {
    g_limiter_mode.store(value < 0 || value > 3 ? 0 : value);
    g_page_dirty.fetch_or(16);
    g_knob_changed.store(GetTickCount64());
}

DWORD WINAPI saver(LPVOID) {
    const std::wstring ini = g_dir + L"\\SynthWrapper.ini";
    bool failed = false;
    auto put = [&](const wchar_t* section, const char* key, const char* value) {
        wchar_t k[64], v[64];
        widen_key(key, k, 64);
        widen_key(value, v, 64);
        if (!WritePrivateProfileStringW(section, k, v, ini.c_str()) && !failed) {
            failed = true;
            logf("couldn't save %s to SynthWrapper.ini (error %lu); the change holds until the game closes", key,
                 GetLastError());
        }
    };
    for (;;) {
        Sleep(250);
        ULONGLONG at = g_knob_changed.load();
        if (!at || GetTickCount64() - at < 1000) continue;
        char text[32];
        int saved = 0;
        for (int k = 0; k < K_COUNT; ++k) {
            if (!g_knob_dirty[k].exchange(false)) continue;
            const KnobDef& d = kKnobs[k];
            std::snprintf(text, sizeof text, "%.*f", d.scale >= 100 ? 2 : d.decimals, static_cast<double>(knob(k)));
            put(d.section, d.key, text);
            ++saved;
        }
        int bits = g_page_dirty.exchange(0);
        if (bits & 1) put(L"SynthWrapper", "Enabled", g_enabled_next.load() ? "1" : "0");
        if (bits & 2) {
            std::snprintf(text, sizeof text, "%d", g_trans_level.load());
            put(L"Synth", "TransmissionLevel", text);
        }
        if (bits & 4) put(L"Synth", "BackfireSource", g_backfire_source.load() ? "1" : "0");
        if (bits & 8) put(L"Synth", "Fh6Mix", g_fh6_mix.load() ? "1" : "0");
        if (bits & 16) {
            std::snprintf(text, sizeof text, "%d", g_limiter_mode.load());
            put(L"Synth", "LimiterMode", text);
        }
        if (bits & 32) put(L"Synth", "ShiftBang", g_shift_bang.load() ? "1" : "0");
        if (bits & 64) put(L"Synth", "OverrunPops", g_overrun.load() ? "1" : "0");
        if (bits & 128) put(L"Synth", "GrainRules", g_grain_rules.load() ? "1" : "0");
        if (bits & 256) put(L"Synth", "GearRules", g_gear_rules.load() ? "1" : "0");
        if (bits & 512) put(L"Synth", "CamLope", g_cam_lope.load() == 2 ? "2" : g_cam_lope.load() ? "1" : "0");
        if (bits & 1024) put(L"Synth", "IdleRevs", g_idle_revs.load() ? "1" : "0");
        if (bits & 2048) put(L"Synth", "ChangeoverLevel", g_blend_level.load() ? "1" : "0");
        if (bits & 4096) put(L"Synth", "FreeRevs", g_free_revs.load() ? "1" : "0");
        if (bits & 8192) put(L"Synth", "RevCatchUp", g_rev_catch.load() ? "1" : "0");
        if (bits & 16384) put(L"Synth", "CrossfadeLevel", g_even_level.load() ? "1" : "0");
        if (bits & 32768) put(L"Synth", "RateTrend", g_rate_trend.load() ? "1" : "0");
        if (bits & 65536) put(L"Synth", "Cinematic", g_cinematic.load() ? "1" : "0");
        if (bits & 131072) put(L"Synth", "OtherCarsMix", g_other_mix.load() ? "1" : "0");
        if (bits & 262144) put(L"Synth", "LowCut", g_low_cut.load() == 2 ? "2" : g_low_cut.load() ? "1" : "0");
        if (bits & 524288) put(L"Synth", "Fh6Eq", g_fh6_eq.load() ? "1" : "0");
        if (bits & 1048576) put(L"Synth", "ShiftLift", g_shift_lift.load() ? "1" : "0");
        if (bits & 2097152) put(L"Synth", "RiseFromIdle", g_rise_trim.load() ? "1" : "0");
        if (bits & 4194304) put(L"Synth", "Fh6Tone", g_fh6_tone.load() ? "1" : "0");
        for (int b = 0; b < 23; ++b) saved += (bits >> b) & 1;
        if (saved && !failed) logf("saved %d setting(s) from the Mods page to SynthWrapper.ini", saved);
        g_knob_changed.compare_exchange_strong(at, 0);  // a change since then keeps its stamp, and is saved next
    }
}

// The rows. The switch is always there; the sliders only when the synth runs.
bool add_enabled_row() {
    FH2Setting r{};
    r.size          = sizeof r;
    r.key           = "Enabled";
    r.label         = "FH6 engine sounds";
    r.description   = "Plays FH6's engine sounds on the cars that have them. Off: every car keeps its FH2 sound.";
    r.value         = g_enabled ? 1 : 0;
    r.needs_restart = 1;
    r.on_change     = on_enabled;
    g_enabled_next.store(r.value);
    return g_api->add_setting(g_mod, &r) != 0;
}

int add_sound_rows() {
    int added = 0;
    {  // 0.9.0: FH6's own mix, heard at once
        FH2Setting r{};
        r.size        = sizeof r;
        r.key         = "Fh6Mix";
        r.label       = "FH6's own mix";
        r.description = "Each part of the sound (turbo, supercharger, blow-off, gearbox, exhaust) at the level FH6 "
                        "plays it, by upgrade, camera and throttle. Off: each part as recorded. The sliders below "
                        "work on top either way.";
        r.value       = g_fh6_mix.load() ? 1 : 0;
        r.on_change   = on_fh6_mix;
        if (g_api->add_setting(g_mod, &r)) ++added;
    }
    {  // twenty-third build: FH6's mix for cars that aren't the player's, heard at once
        FH2Setting r{};
        r.size        = sizeof r;
        r.key         = "OtherCarsMix";
        r.label       = "FH6's mix for other cars";
        r.description = "Other drivers' cars with FH6 sounds play each part at the level FH6 gives a car that isn't "
                        "yours: a louder turbo and backfires, a steady gearbox whine, no lift at idle. Off: mixed "
                        "like your own car. Needs FH6's own mix on.";
        r.value       = g_other_mix.load() ? 1 : 0;
        r.on_change   = on_other_mix;
        if (g_api->add_setting(g_mod, &r)) ++added;
    }
    {  // twenty-fourth build: FH6's low cut, heard at once
        FH2Setting r{};
        r.size        = sizeof r;
        r.key         = "LowCut";
        r.label       = "FH6's low cut";
        r.description = "Gives FH6 engine sounds the low end FH6's own mixer gives them: the deep throb under an "
                        "idling engine (under about 40 Hz) goes, and the bass just above it is a touch fuller, "
                        "as FH2's own filter was read to take more of that than FH6's. On by default. Off: FH2's "
                        "mixer as it is, which in game already gives about FH6's low end.";
        r.value       = g_low_cut.load() ? 1 : 0;
        r.on_change   = on_low_cut;
        if (g_api->add_setting(g_mod, &r)) ++added;
    }
    {  // twenty-sixth build: FH6's equalisers, heard at once
        FH2Setting r{};
        r.size        = sizeof r;
        r.key         = "Fh6Eq";
        r.label       = "FH6's equalisers";
        r.description = "Gives FH6 engine sounds the tone FH6's own mixer gives them: a little brighter at the top, "
                        "a touch less boom at 120 Hz, and on your own car the exhaust a little crisper. "
                        "Off: as before.";
        r.value       = g_fh6_eq.load() ? 1 : 0;
        r.on_change   = on_fh6_eq;
        if (g_api->add_setting(g_mod, &r)) ++added;
    }
    {  // the thirty-third build: FH6's brightness, heard at once
        FH2Setting r{};
        r.size        = sizeof r;
        r.key         = "Fh6Tone";
        r.label       = "FH6's brightness";
        r.description = "Gives FH6 engine sounds the brighter tone FH6 itself has: everything from about 350 Hz up "
                        "3.5 dB stronger, measured against recordings of FH6. Off: as before.";
        r.value       = g_fh6_tone.load() ? 1 : 0;
        r.on_change   = on_fh6_tone;
        if (g_api->add_setting(g_mod, &r)) ++added;
    }
    {  // 0.9.0: cinematic mode, heard at once
        FH2Setting r{};
        r.size        = sizeof r;
        r.key         = "Cinematic";
        r.label       = "Cinematic mode";
        r.description = "Every car boomy and loud, the way a film would mix it: more bass, the quiet parts brought "
                        "up, a bigger echo in tunnels and a little of it everywhere, louder bangs and pops. "
                        "\"Cinematic strength\" below sets how far it goes.";
        r.value       = g_cinematic.load() ? 1 : 0;
        r.on_change   = on_cinematic;
        if (g_api->add_setting(g_mod, &r)) ++added;
    }
    {  // ... and the two sounds FH6 makes of the car's backfire sounds, heard at once
        FH2Setting r{};
        r.size        = sizeof r;
        r.key         = "ShiftBang";
        r.label       = "Upshift bang";
        r.description = "FH6's bang from the exhaust on an upshift at high revs with your foot down: none below "
                        "3,000 rpm, full from 5,000. Needs FH6's own mix on. The Backfires slider sets how loud.";
        r.value       = g_shift_bang.load() ? 1 : 0;
        r.on_change   = on_shift_bang;
        if (g_api->add_setting(g_mod, &r)) ++added;
        FH2Setting o{};
        o.size        = sizeof o;
        o.key         = "OverrunPops";
        o.label       = "Overrun pops";
        o.description = "FH6's pops from the exhaust when you lift off above 2,000 rpm: soft and few on a stock "
                        "car, louder with a better exhaust, more with a sport or race turbo. Needs FH6's own mix on. "
                        "The Backfires slider sets how loud.";
        o.value       = g_overrun.load() ? 1 : 0;
        o.on_change   = on_overrun;
        if (g_api->add_setting(g_mod, &o)) ++added;
        FH2Setting cl{};  // FH6's cam lope, heard at once
        cl.size        = sizeof cl;
        cl.key         = "CamLope";
        cl.label       = "Cam lope";
        cl.description = "FH6's lumpy idle with a race camshaft: off the throttle under 1,500 rpm the exhaust dips "
                         "for a moment about twice a second. Needs FH6's own mix on.";
        cl.value       = g_cam_lope.load() ? 1 : 0;
        cl.on_change   = on_cam_lope;
        if (g_api->add_setting(g_mod, &cl)) ++added;
        FH2Setting g{};  // how the recorded engine cycles are put together, heard at once
        g.size        = sizeof g;
        g.key         = "GrainRules";
        g.label       = "Cycles in recorded order";
        g.description = "On: each engine cycle carries on into the one recorded after it, as FH3's synth does, "
                        "for a cleaner engine note. Off: the cycles put together as before 0.9.0.";
        g.value       = g_grain_rules.load() ? 1 : 0;
        g.on_change   = on_grain_rules;
        if (g_api->add_setting(g_mod, &g)) ++added;
        FH2Setting c{};  // on trial: FH3's gear change, heard from the next gear change
        c.size        = sizeof c;
        c.key         = "GearRules";
        c.label       = "Engine dips on gear change";
        c.description = "On: on cars whose FH6 sound has it, the engine dips for a moment under the gear crack on "
                        "an upshift, and the lift in volume after a gear change comes after upshifts only, as "
                        "FH3's synth does both. Off: as before 0.9.0.";
        c.value       = g_gear_rules.load() ? 1 : 0;
        c.on_change   = on_gear_rules;
        if (g_api->add_setting(g_mod, &c)) ++added;
        FH2Setting sl{};  // the thirty-first build, heard from the next upshift
        sl.size        = sizeof sl;
        sl.key         = "ShiftLift";
        sl.label       = "Engine eases off for upshifts";
        sl.description = "On: the engine sound eases off for the moment of each upshift, as the game shuts the "
                         "throttle for it, so it dips as it does in FH6. Off: the sound keeps the throttle "
                         "through the shift, as before.";
        sl.value       = g_shift_lift.load() ? 1 : 0;
        sl.on_change   = on_shift_lift;
        if (g_api->add_setting(g_mod, &sl)) ++added;
        FH2Setting rf{};  // the thirty-second build, heard at once
        rf.size        = sizeof rf;
        rf.key         = "RiseFromIdle";
        rf.label       = "Full rise from idle";
        rf.description = "On: the engine sound goes into the game's mixer a little lower, so the game's compressor "
                         "leaves its rise from idle to full throttle as FH6 has it (idle quieter, full throttle "
                         "about the same). Off: at full level, as before.";
        rf.value       = g_rise_trim.load() ? 1 : 0;
        rf.on_change   = on_rise_trim;
        if (g_api->add_setting(g_mod, &rf)) ++added;
        FH2Setting ir{};  // under a set's lowest recorded revs, heard at once
        ir.size        = sizeof ir;
        ir.key         = "IdleRevs";
        ir.label       = "Idle at the car's own revs";
        ir.description = "On: a car that idles lower than the bottom of its FH6 sound's rev range idles at its own "
                         "revs, the sound slowed to them, as FH6 plays it. Off: the sound stays at the bottom of "
                         "its range, as before 0.9.0, which can make the idle too high and its parts out of tune.";
        ir.value       = g_idle_revs.load() ? 1 : 0;
        ir.on_change   = on_idle_revs;
        if (g_api->add_setting(g_mod, &ir)) ++added;
        FH2Setting bl{};  // the level on a part throttle, heard at once
        bl.size        = sizeof bl;
        bl.key         = "ChangeoverLevel";
        bl.label       = "Steady part-throttle level";
        bl.description = "On: on a light, steady throttle the engine keeps an even level. Off: as before 0.9.0, the "
                         "on-throttle and off-throttle recordings are simply added, and the level sags and swells "
                         "where the two are out of step.";
        bl.value       = g_blend_level.load() ? 1 : 0;
        bl.on_change   = on_blend_level;
        if (g_api->add_setting(g_mod, &bl)) ++added;
        FH2Setting fr{};  // the revs with the clutch in, heard at once
        fr.size        = sizeof fr;
        fr.key         = "FreeRevs";
        fr.label       = "Quick revs with the clutch in";
        fr.description = "On: with the clutch in or in neutral the engine's note follows the rev counter straight "
                         "away: a blip, a rev-matched downshift, revving at a standstill. Off: as before 0.9.0, eased "
                         "as in gear, so a blip peaks lower and later than the rev counter.";
        fr.value       = g_free_revs.load() ? 1 : 0;
        fr.on_change   = on_free_revs;
        if (g_api->add_setting(g_mod, &fr)) ++added;
        FH2Setting rc{};  // the revs in gear when far behind, heard at once
        rc.size        = sizeof rc;
        rc.key         = "RevCatchUp";
        rc.label       = "Revs catch up in gear";
        rc.description = "On: in gear the engine's note is not left more than about a semitone behind the rev "
                         "counter: wheelspin, a hard lift, the revs dropping after a gear change. Off: as before "
                         "0.9.0, eased by Rev smoothing however far behind it is.";
        rc.value       = g_rev_catch.load() ? 1 : 0;
        rc.on_change   = on_rev_catch;
        if (g_api->add_setting(g_mod, &rc)) ++added;
        FH2Setting ev{};  // the level where an emitter's recordings overlap, heard at once
        ev.size        = sizeof ev;
        ev.key         = "CrossfadeLevel";
        ev.label       = "Even level between recordings";
        ev.description = "On: where two recordings of the engine play together (between the revs they were made "
                         "at, and while it changes from steady to accelerating) the level stays that of the "
                         "recordings. Off: as before 0.9.0, up to 3 dB louder there.";
        ev.value       = g_even_level.load() ? 1 : 0;
        ev.on_change   = on_even_level;
        if (g_api->add_setting(g_mod, &ev)) ++added;
        FH2Setting rt{};  // loops or granular by the revs' trend, heard at once
        rt.size        = sizeof rt;
        rt.key         = "RateTrend";
        rt.label       = "Steady choice of recording";
        rt.description = "On: in gear the engine changes between its steady recordings and its accelerating ones by "
                         "where the revs are heading, so the driveline's shuffle doesn't flick it back and forth; "
                         "the accelerating sound then comes in a little later. Off (the default): by every move "
                         "of the revs.";
        rt.value       = g_rate_trend.load() ? 1 : 0;
        rt.on_change   = on_rate_trend;
        if (g_api->add_setting(g_mod, &rt)) ++added;
    }
    for (int k = 0; k < K_COUNT; ++k) {
        const KnobDef& d = kKnobs[k];
        FH2Setting r{};
        r.size          = sizeof r;
        r.key           = d.key;
        r.label         = d.label;
        r.description   = d.description;
        r.kind          = FH2_SETTING_SLIDER;
        r.min           = d.min;
        r.max           = d.max;
        r.step          = d.step;
        float v         = knob(k);  // the ini may hold more than the slider reaches: it's kept until the slider moves
        r.slider_value  = v < d.min ? d.min : v > d.max ? d.max : v;
        r.display_scale = d.scale;
        r.decimals      = d.decimals;
        r.on_slide      = on_knob;
        r.user          = reinterpret_cast<void*>(static_cast<intptr_t>(k));
        if (g_api->add_setting(g_mod, &r)) ++added;
    }
    if (g_api->api_version >= 9) {  // rows that pick one of a list
        static const char* const kTrans[] = {"By gearbox upgrade", "Stock", "Street", "Sport", "Race", "By engine upgrade"};
        FH2Setting r{};
        r.size         = sizeof r;
        r.key          = "TransmissionLevel";
        r.label        = "Gearbox whine type";
        r.description  = "Which of the car's gearbox sounds plays, on cars whose sound has more than one: by the "
                         "gearbox fitted, one you pick, or by the engine's upgrade as before 0.9. "
                         "Applies the next time the car loads.";
        r.kind         = FH2_SETTING_CHOICE;
        int lv         = g_trans_level.load();
        r.value        = lv == -2 ? 5 : lv < 0 || lv > 3 ? 0 : lv + 1;
        r.on_change    = on_trans_level;
        r.choices      = kTrans;
        r.choice_count = 6;
        if (g_api->add_setting(g_mod, &r)) ++added;

        static const char* const kLimiter[] = {"Engine's own", "Recorded bounces", "Exhaust ducked only",
                                               "Bounces, exhaust ducked"};
        FH2Setting m{};
        m.size         = sizeof m;
        m.key          = "LimiterMode";
        m.label        = "Rev limiter sound";
        m.description  = "Engine's own: the engine itself stutters with each fuel cut, as in FH6. Bounces: the "
                         "limiter's recordings over a steady engine. The Rev limiter slider sets how strong.";
        m.kind         = FH2_SETTING_CHOICE;
        m.value        = g_limiter_mode.load();
        m.on_change    = on_limiter_mode;
        m.choices      = kLimiter;
        m.choice_count = 4;
        if (g_api->add_setting(g_mod, &m)) ++added;

        static const char* const kPops[] = {"When you lift off", "When FH2 says so"};
        FH2Setting b{};
        b.size         = sizeof b;
        b.key          = "BackfireSource";
        b.label        = "Backfires play";
        b.description  = "When you lift off: at high revs, as FH6 does. When FH2 says so: on the game's own backfire "
                         "signal (experimental).";
        b.kind         = FH2_SETTING_CHOICE;
        b.value        = g_backfire_source.load() ? 1 : 0;
        b.on_change    = on_backfire_source;
        b.choices      = kPops;
        b.choice_count = 2;
        if (g_api->add_setting(g_mod, &b)) ++added;
    }
    return added;
}

} // namespace

FH2MOD_EXPORT int fh2mod_init(const FH2ModApi* api) {
    if (api->api_version < 7) return 1; // needs hook_instruction
    g_api = api;
    InitializeCriticalSection(&g_log_lock);
    InitializeCriticalSection(&g_groups_lock);

    FH2ModInfo info{};
    info.size             = sizeof info;
    info.name             = "SynthWrapper";
    info.version          = "0.9.0";
    info.github_repo      = "Trinculo54/SynthWrapper";
    info.platform_version = "2.9.0";  // car packs (and their media name, for the rename)
    info.check_updates    = 1;
    info.description      = "Plays FH6 engine sounds through a synth of its own, for car packs' cars and the cars listed in SynthWrapper.ini.";
    g_mod                 = api->register_mod(&info);
    if (!g_mod) return 1;

    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&fh2mod_init), &self);
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(self, path, MAX_PATH);
    g_dir = path;
    g_dir = g_dir.substr(0, g_dir.find_last_of(L"\\/")) + L"\\SynthWrapper";

    CreateDirectoryW(g_dir.c_str(), nullptr);  // for the saver, when the ini wasn't installed (fails if there: fine)
    load_settings();
    // 0.8.0: the Mods page (rows are API 4 and sliders API 5; this mod needs 7 anyway)
    if (add_enabled_row())
        if (HANDLE t = CreateThread(nullptr, 0, saver, nullptr, 0, nullptr)) CloseHandle(t);
    if (!g_enabled) {
        logf("Enabled=0 in SynthWrapper.ini, so nothing changes");
        return 0;
    }
    if (g_cars.empty()) {
        logf("no cars in SynthWrapper.ini, so nothing changes");
        return 0;
    }
    logf("%d sound setting(s) on the Mods page", add_sound_rows());
    rename_engines(); // here: add_sql from fh2mod_init is applied with the database the game reads
    if (HANDLE t = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr)) CloseHandle(t);
    return 0;
}
