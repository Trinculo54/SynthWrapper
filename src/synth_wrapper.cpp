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
float g_gain   = 1.0f;          // the whole synth
float g_channel_gain[3] = {1.0f, 1.0f, 1.0f}; // Engine, Exhaust, Intake
float g_dry    = 0.0f;          // how much of the stock loops to keep under the synth
int g_capture_seconds = 0;      // seconds of each channel's synth output to record (0 = off, the default since 0.5.0)
// How fast the synth follows the game's RPM and throttle (one-pole easing, seconds). The game's RPM shuffles at about
// 2.4 Hz (drivetrain oscillation, +-25 cents); stock FMOD events ease it with their parameters' seek speed.
float g_rpm_tau = 0.15f, g_thr_tau = 0.06f;
fh6::Tune g_tune;
// 0.3.0 (P3): shifts and the limiter
fh6::Shaping g_shaping;  // rpm_tau/thr_tau from the two above; rpm_scalar per car
bool g_use_rpm_scalar = true;
float g_crack_gain = 1.0f, g_limiter_gain = 1.0f, g_limiter_duck = 0.0f;
// 0.4.0 (P4)
float g_super_gain = 1.0f, g_backfire_gain = 1.0f, g_tbody_gain = 1.0f, g_backfire_more = 0.6f;
// 0.6.0 tunnel reverb
bool g_tunnel_on = true;
int g_tunnel_return = 19;  // FH2's engine events' send to /ANTHEM/19_REVERB_TUNNEL (Reverb_Types.xml)
fh6::TunnelParams g_tunnel;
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
    std::unique_ptr<fh6::Car> car;
    std::wstring dir;       // the folder its .synth and audio are in
    std::string base_audio; // 0.5.0: a pack car's base car sound name ("PG_FOR_MustangGT500_13"), or ""
    std::string from;       // where it's listed (for the log)
    std::unique_ptr<GameString> swap; // base_audio as the game's std::string, given to the path builder
    std::string swap_text;
    std::string car_media;  // 0.7.0: a pack car's media name (platform 2.9.0's 6th column), or ""
    bool renamed = false;   // 0.7.0: its engine's sound name was set to audio_name by add_sql in fh2mod_init
};
std::vector<CarMap> g_cars;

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

void load_settings() {
    std::wstring ini = g_dir + L"\\SynthWrapper.ini";
    g_enabled        = GetPrivateProfileIntW(L"SynthWrapper", L"Enabled", 1, ini.c_str()) != 0;
    g_gain           = ini_float(L"SynthWrapper", L"Gain", L"1.0", ini);
    g_channel_gain[0] = ini_float(L"SynthWrapper", L"EngineGain", L"1.0", ini);
    g_channel_gain[1] = ini_float(L"SynthWrapper", L"ExhaustGain", L"1.0", ini);
    g_channel_gain[2] = ini_float(L"SynthWrapper", L"IntakeGain", L"1.0", ini);
    g_dry            = ini_float(L"SynthWrapper", L"StockMix", L"0.0", ini);
    g_capture_seconds = GetPrivateProfileIntW(L"SynthWrapper", L"CaptureSeconds", 0, ini.c_str());
    g_rpm_tau = static_cast<float>(GetPrivateProfileIntW(L"SynthWrapper", L"RpmSmoothingMs", 150, ini.c_str())) / 1000.0f;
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
    if (g_rpm_tau < 0.001f) g_rpm_tau = 0.001f;
    if (g_thr_tau < 0.001f) g_thr_tau = 0.001f;
    g_shaping.rpm_tau       = g_rpm_tau;
    g_shaping.thr_tau       = g_thr_tau;
    g_shaping.shift_rpm_tau = ini_float(L"Synth", L"ShiftRpmMs", L"30", ini) / 1000.0;
    g_shaping.shift_window  = ini_float(L"Synth", L"ShiftWindowMs", L"300", ini) / 1000.0;
    if (g_shaping.shift_rpm_tau < 0.001) g_shaping.shift_rpm_tau = 0.001;
    if (g_shaping.shift_window < 0) g_shaping.shift_window = 0;
    g_use_rpm_scalar = GetPrivateProfileIntW(L"Synth", L"UseRpmScalar", 1, ini.c_str()) != 0;
    g_crack_gain     = ini_float(L"Synth", L"GearCrackGain", L"1.0", ini);
    g_limiter_gain   = ini_float(L"Synth", L"LimiterGain", L"1.0", ini);
    g_limiter_duck   = ini_float(L"Synth", L"LimiterDuck", L"0.0", ini);
    if (g_limiter_duck < 0) g_limiter_duck = 0;
    if (g_limiter_duck > 1) g_limiter_duck = 1;
    g_super_gain    = ini_float(L"Synth", L"SuperchargerGain", L"1.0", ini);
    g_backfire_gain = ini_float(L"Synth", L"BackfireGain", L"1.0", ini);
    g_tbody_gain    = ini_float(L"Synth", L"ThrottleBodyGain", L"1.0", ini);
    g_backfire_more = ini_float(L"Synth", L"BackfireFollowUpChance", L"0.6", ini);
    g_shaping.backfire_min_rpm = ini_float(L"Synth", L"BackfireMinRpm", L"4000", ini);
    g_shaping.tbody_min_rpm    = ini_float(L"Synth", L"ThrottleBodyMinRpm", L"3000", ini);
    g_tunnel_on       = GetPrivateProfileIntW(L"Synth", L"TunnelReverb", 1, ini.c_str()) != 0;
    g_tunnel.gain     = ini_float(L"Synth", L"TunnelReverbGain", L"1.0", ini);
    g_tunnel.decay_s  = ini_float(L"Synth", L"TunnelDecayMs", L"2800", ini) / 1000.0;
    g_tunnel.bass_db  = ini_float(L"Synth", L"TunnelBassDb", L"6", ini);
    g_tunnel_return   = GetPrivateProfileIntW(L"Synth", L"TunnelSendReturnId", 19, ini.c_str());
    if (g_tunnel.decay_s < 0.2) g_tunnel.decay_s = 0.2;
    if (g_tunnel.decay_s > 10) g_tunnel.decay_s = 10;
    if (g_tunnel.gain < 0) g_tunnel.gain = 0;
    if (g_backfire_more < 0) g_backfire_more = 0;
    if (g_backfire_more > 1) g_backfire_more = 1;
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
            c.swap      = std::make_unique<GameString>();
            std::memset(c.swap.get(), 0, sizeof(GameString));
            c.swap->size = c.swap_text.size();
            if (c.swap_text.size() < 16) {
                std::memcpy(c.swap->buf, c.swap_text.c_str(), c.swap_text.size() + 1);
                c.swap->capacity = 15;
            } else {
                c.swap->ptr      = c.swap_text.c_str();
                c.swap->capacity = c.swap_text.size();
            }
        }
}

// Worker thread, before any group can ask: loads each listed car's manifest and audio.
void load_cars() {
    for (auto& c : g_cars) {
        ULONGLONG t0 = GetTickCount64();
        auto car     = std::make_unique<fh6::Car>();
        std::string err;
        if (!fh6::load_car(c.dir, c.synth_name, *car, err)) {
            logf("%s (%s): %s.synth didn't load (%s), so that car keeps its %s sound", c.audio_name.c_str(), c.from.c_str(),
                 c.synth_name.c_str(), err.c_str(), c.base_audio.empty() ? "own" : "base car's");
            continue;
        }
        std::string chans;
        for (auto& s : car->sets) {
            size_t loops = 0;
            for (auto& e : s.emitters) loops += e.loops.size();
            chans += " " + s.channel + " (" + std::to_string(s.emitters.size()) + " emitter(s), " + std::to_string(loops) + " loops)";
        }
        if (!c.base_audio.empty())
            logf("%s (%s) is a car pack's own engine sound: its events are %s's", c.audio_name.c_str(), c.from.c_str(),
                 c.base_audio.c_str());
        logf("%s plays %s.synth: %.1f MB loaded in %llu ms;%s; %zu gear crack(s), %zu limiter bounce(s), "
             "%zu backfire(s), %zu throttle body sound(s), RPM scalar %.2f", c.audio_name.c_str(), c.synth_name.c_str(),
             car->bytes / 1048576.0, static_cast<unsigned long long>(GetTickCount64() - t0), chans.c_str(), car->cracks.size(),
             car->limiters.size(), car->backfires.size(), car->tbodies.size(), car->rpm_scalar);
        c.car = std::move(car);
    }
}

// 0.5.0: any listed car (synth loaded or not), for the name swap
const CarMap* listed(const char* audio_name) {
    for (const auto& c : g_cars)
        if (c.audio_name == audio_name) return &c;
    return nullptr;
}

const CarMap* car_for(const char* audio_name) {
    for (const auto& c : g_cars)
        if (c.car && c.audio_name == audio_name) return &c;
    return nullptr;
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

// ---- one synth DSP ----------------------------------------------------------------------------------------
// Allocated per DSP and never freed: the mixer may still call a DSP whose group has moved on (a rebuilt event keeps
// its old DSP), and then it just plays silence.

struct SynthInst {
    char name[64];
    int channel;
    const char* channel_name;
    const fh6::Set* set; // null: muted (the channel's sound plays in another channel's synth)
    double redline;
    std::atomic<float> target_rpm{0}, target_thr{0};
    std::atomic<float> clutch{0}, pos_torque{0}, neg_torque{0};  // 0.3.0: the group's +0x6C, +0x5C, +0x60
    std::atomic<int> gear{0};                                     // and +0x84
    std::atomic<float> boost{0};                                  // 0.4.0: +0x64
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
    // 0.4.0: a second set in the same group (the Intake group plays the supercharger's too)
    const fh6::Set* set2 = nullptr;
    fh6::Control control2;
    fh6::Ctl prev2;
    fh6::Voice voice2;
    std::vector<float> buf2;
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
};

thread_local SynthInst* t_pending = nullptr;  // the instance createDSP's create callback attaches
double g_qpc_us = 0, g_qpc_ms = 0;

int synth_create(void* state) {
    *reinterpret_cast<SynthInst**>(reinterpret_cast<uintptr_t>(state) + OFF_STATE_PLUGINDATA) = t_pending;
    return 0;
}

void capture_block(SynthInst* s, const float* mono, unsigned n, const fh6::Ctl& c, float us); // below

// FMOD's mixer thread. Renders the synth (mono) into every channel of the block; the input (the event's stock loops)
// is dropped, or kept at StockMix.
int synth_read(void* state, float* in, float* out, unsigned length, int inchannels, int*) {
    SynthInst* s = nullptr;
    read(reinterpret_cast<uintptr_t>(state) + OFF_STATE_PLUGINDATA, s);
    if (!out) return 0;
    int ch = inchannels < 1 ? 1 : inchannels > 32 ? 32 : inchannels;
    if (!s || !s->set || s->orphan.load(std::memory_order_relaxed) || length > 16384) {
        std::memset(out, 0, static_cast<size_t>(length) * inchannels * sizeof(float));
        return 0;
    }
    s->reads.fetch_add(1, std::memory_order_relaxed);
    s->channels.store(inchannels, std::memory_order_relaxed);
    LARGE_INTEGER q0, q1;
    QueryPerformanceCounter(&q0);

    constexpr auto rx = std::memory_order_relaxed;
    fh6::GameIn gin{s->target_rpm.load(rx), s->target_thr.load(rx), s->clutch.load(rx), s->pos_torque.load(rx),
                   s->neg_torque.load(rx), s->gear.load(rx), s->boost.load(rx)};
    double dt = static_cast<double>(length) / fh6::kRate;
    double rpm = 0, thr = 0;
    fh6::Events ev;
    s->shaper.step(gin, dt, s->shaping, s->set->get("LimiterBlendDuration", 200) / 1000.0, rpm, thr, ev);
    fh6::Ctl cur = s->control.step(*s->set, s->voice.tune, rpm, thr, dt, s->shaper.boost());
    fh6::Ctl cur2;
    if (s->set2) cur2 = s->control2.step(*s->set2, s->voice2.tune, rpm, thr, dt, s->shaper.boost());
    if (!s->started) {
        s->prev    = cur;
        s->prev2   = cur2;
        s->started = true;
    }
    s->voice.on_block(ev, rpm);
    s->last_in = gin;
    s->last_ev = ev;
    if (s->buf.size() < length) s->buf.resize(length);  // reserved at 16384 when made, so this never allocates
    s->voice.render(s->buf.data(), static_cast<int>(length), s->prev, cur);
    s->prev = cur;
    if (s->set2 && s->buf2.size() >= length) {
        s->voice2.on_block(ev, rpm);
        s->voice2.render(s->buf2.data(), static_cast<int>(length), s->prev2, cur2);
        s->prev2 = cur2;
        for (unsigned f = 0; f < length; ++f) s->buf[f] += s->buf2[f];
    }
    if (s->tv_on) s->tv.process(s->buf.data(), static_cast<int>(length), s->tunnel.load(std::memory_order_relaxed));

    const float* m = s->buf.data();
    float peak     = 0;
    for (unsigned f = 0; f < length; ++f) {
        float v      = m[f];
        float* frame = out + static_cast<size_t>(f) * ch;
        if (in && g_dry > 0) {
            const float* src = in + static_cast<size_t>(f) * ch;
            for (int c = 0; c < ch; ++c) frame[c] = v + g_dry * src[c];
        } else {
            for (int c = 0; c < ch; ++c) frame[c] = v;
        }
        float a = v < 0 ? -v : v;
        if (a > peak || v != v) peak = v != v ? 1e30f : a;
    }
    QueryPerformanceCounter(&q1);
    float us = static_cast<float>((q1.QuadPart - q0.QuadPart) * g_qpc_us);

    uint32_t bits;
    std::memcpy(&bits, &peak, 4);
    uint32_t cp = s->peak_bits.load(std::memory_order_relaxed);
    while (bits > cp && !s->peak_bits.compare_exchange_weak(cp, bits)) {
    }
    uint32_t u10 = static_cast<uint32_t>(us * 10.0f);
    s->us_sum_x10.fetch_add(u10, std::memory_order_relaxed);
    s->reads_since.fetch_add(1, std::memory_order_relaxed);
    uint32_t um = s->us_max_x10.load(std::memory_order_relaxed);
    while (u10 > um && !s->us_max_x10.compare_exchange_weak(um, u10)) {
    }
    s->share.store(static_cast<float>(cur.share), std::memory_order_relaxed);
    s->acc.store(static_cast<float>(cur.acc), std::memory_order_relaxed);
    s->limiter.store(static_cast<float>(ev.limiter), std::memory_order_relaxed);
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
};
std::atomic<uint64_t> g_group_seq{0};
constexpr int kGroups = 128;
Group g_groups[kGroups];
CRITICAL_SECTION g_groups_lock;
std::atomic<void*> g_system{nullptr};
std::atomic<int> g_attached{0};

Group* find_group(uintptr_t obj) {
    for (auto& g : g_groups)
        if (g.obj.load(std::memory_order_relaxed) == obj) return &g;
    return nullptr;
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
        if (g->state.load() == kAttached) {
            logf("%s %s rebuilt its event; its old synth goes quiet", g->name, g->channel_name);
            if (g->inst->set) g_attached.fetch_sub(1);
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
            std::memcpy(g->name, name, sizeof name);
            g->car      = car;
            g->channel  = channel_of(obj, &g->channel_name);
            g->tries    = 0;
            g->next_try = 0;
            g->car_key  = static_cast<uintptr_t>(ctx->rdi);
            g->seq      = ++g_group_seq;
            g->tunnel_send  = nullptr;
            g->tunnel_next  = 0;
            g->tunnel_scans = 0;
            g->cg       = nullptr;
            g->dsp      = nullptr;
            g->state.store(g->channel >= 0 ? kNeedGroup : kFailed);
            g->obj.store(obj);
        } else {
            g->state.store(kIdle); // this group now plays another car
            g->obj.store(0);
        }
    }
    LeaveCriticalSection(&g_groups_lock);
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
        } else if (r != 0x66 && ++g->tries >= 40) {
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
            if (!g->inst->set) {
                logf("%s %s: muted at the input end of its channel group (setActive %d, setWetDryMix %d)", g->name,
                     g->channel_name, g->r_active, g->r_wetdry);
                return;
            }
            int total = g_attached.fetch_add(1) + 1;
            logf("%s %s: synth on, at the input end of its channel group (DSP %d of %d); %d synth(s) playing "
                 "(setActive %d, setWetDryMix %d)", g->name, g->channel_name, n, n + 1, total, g->r_active, g->r_wetdry);
            if (g->channel == 0) start_tap(g);
        } else {
            logf("%s %s: addDSP failed (%d); this group keeps its own sound", g->name, g->channel_name, r);
            g->state.store(kFailed);
        }
    }
    if (g->state.load() == kAttached && g->inst) {
        float rpm = 0, thr = 0;
        read(obj + OFF_RPM, rpm);
        read(obj + OFF_THROTTLE, thr);
        if (rpm != rpm) rpm = 0;
        if (thr != thr) thr = 0;
        // The DSP eases these once per audio block.
        g->inst->target_rpm.store(rpm < 0 ? 0 : rpm > 20000 ? 20000 : rpm, std::memory_order_relaxed);
        g->inst->target_thr.store(thr < 0 ? 0 : thr > 1 ? 1 : thr, std::memory_order_relaxed);
        // 0.3.0: what the Shaper reads shifts and the rev limiter from (found with the 0.2.1 probe)
        float clutch = 0, pt = 0, nt = 0;
        int gear = 0;
        read(obj + OFF_CLUTCH, clutch);
        read(obj + OFF_POS_TORQUE, pt);
        read(obj + OFF_NEG_TORQUE, nt);
        read(obj + OFF_GEAR, gear);
        float boost = 0;
        read(obj + OFF_BOOST, boost);
        auto fin = [](float v) { return v == v && v > -1e6f && v < 1e6f ? v : 0.0f; };
        g->inst->clutch.store(fin(clutch), std::memory_order_relaxed);
        g->inst->pos_torque.store(fin(pt), std::memory_order_relaxed);
        g->inst->neg_torque.store(fin(nt), std::memory_order_relaxed);
        g->inst->gear.store(gear < -2 || gear > 20 ? 0 : gear, std::memory_order_relaxed);
        g->inst->boost.store(fin(boost) < 0 ? 0.0f : fin(boost) > 2 ? 2.0f : fin(boost), std::memory_order_relaxed);
        if (g->inst->tv_on) poll_tunnel(g);
        log_fields(g, obj);
    }
}

// 0.6.0: the group's tunnel send level, every 100 ms. The Send DSP is found once (after attaching): the one whose
// return Id (parameter 0) is the tunnel bus's; its level is parameter 1. Called from the group's own update.
void poll_tunnel(Group* g) {
    ULONGLONG now = GetTickCount64();
    if (now < g->tunnel_next || !g->cg) return;
    g->tunnel_next = now + 100;
    if (!g->tunnel_send) {
        if (g->tunnel_scans >= 5) return;
        ++g->tunnel_scans;
        int n = 0;
        at<NumDspsFn>(RVA_CC_GETNUMDSPS)(g->cg, &n);
        for (int i = 0; i < n && i < 32; ++i) {
            void* dsp = nullptr;
            char name[33] = {};
            unsigned ver = 0;
            int a = 0, b = 0, c = 0;
            if (at<CcGetDspFn>(RVA_CC_GETDSP)(g->cg, i, &dsp) || !dsp) continue;
            if (at<DspInfoFn>(RVA_DSP_GETINFO)(dsp, name, &ver, &a, &b, &c) || std::strncmp(name, "FMOD Send", 9) != 0) continue;
            float ret = -1;
            if (at<GetFloatFn>(RVA_DSP_GETFLOAT)(dsp, 0, &ret, nullptr, 0) == 0 && static_cast<int>(ret + 0.5f) == g_tunnel_return) {
                g->tunnel_send = dsp;
                logf("%s %s: its event's tunnel send (return %d) is DSP %d of %d", g->name, g->channel_name, g_tunnel_return, i, n);
                break;
            }
        }
        if (!g->tunnel_send && g->tunnel_scans == 5)
            logf("%s %s: no send to return %d in its event, so no tunnel reverb for it", g->name, g->channel_name, g_tunnel_return);
        g->tunnel_next = now + (g->tunnel_send ? 100 : 2000);
        if (!g->tunnel_send) return;
    }
    float lvl = 0;
    if (at<GetFloatFn>(RVA_DSP_GETFLOAT)(g->tunnel_send, 1, &lvl, nullptr, 0) != 0 || lvl != lvl) lvl = 0;
    g->inst->tunnel.store(lvl < 0 ? 0.0f : lvl > 1 ? 1.0f : lvl, std::memory_order_relaxed);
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
                          "share,acc,limiter,upshift,cut,us\n";
        char line[512];
        for (size_t i = 0; i < nb; ++i) {
            const BlockRec& b = c.blocks[i];
            std::snprintf(line, sizeof line, "%zu,%u,%u,%.3f,%.9g,%.9g,%.9g,%d,%.9g,%.9g,%.9g,%.3f,%.4f,%.4f,%.4f,%.4f,%d,%d,%.1f\n",
                          i, b.first_sample, b.samples, b.t_ms, b.in.rpm, b.in.thr, b.in.clutch, b.in.gear, b.in.pos_torque,
                          b.in.neg_torque, b.in.boost, b.rpm, b.throttle, b.share, b.acc, b.limiter, b.up ? 1 : 0, b.cut ? 1 : 0,
                          b.us);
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
        if (o.state.load() == kAttached && &o != g && o.channel == 2 && o.inst && o.inst->set && o.obj.load() &&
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
void report() {
    for (auto& g : g_groups) {
        SynthInst* s = g.inst;
        if (g.state.load() != kAttached || !s || !s->set || g_report_lines.load() > 200) continue;
        g_report_lines.fetch_add(1);
        uint32_t bits = s->peak_bits.exchange(0);
        float peak;
        std::memcpy(&peak, &bits, 4);
        uint32_t nr = s->reads_since.exchange(0);
        double sum = s->us_sum_x10.exchange(0) / 10.0, mx = s->us_max_x10.exchange(0) / 10.0;
        logf("%s %s: FMOD reads %llu, peak %.4g, %d channel(s); rpm %.0f, throttle %.2f, gear %d, granular share %.2f, "
             "acc %.2f, limiter %.2f, boost %.2f, tunnel %.2f, gear cracks %llu, backfires %llu, throttle stabs %llu%s; render %.1f us per "
             "block on average, worst %.1f us", g.name, g.channel_name, static_cast<unsigned long long>(s->reads.load()), peak,
             s->channels.load(), s->target_rpm.load(), s->target_thr.load(), s->gear.load(), s->share.load(), s->acc.load(),
             s->limiter.load(), s->boost.load(), s->tunnel.load(), static_cast<unsigned long long>(s->voice.cracks_played),
             static_cast<unsigned long long>(s->voice.backfires_played), static_cast<unsigned long long>(s->voice.stabs_played),
             s->set2 ? (", with " + s->set2->folder).c_str() : "", nr ? sum / nr : 0.0, mx);
    }
}

// Makes one group's synth DSP (worker thread). The car's audio was loaded at startup.
void make_dsp(Group* g) {
    void* sys = g_system.load();
    auto* s   = new SynthInst();
    std::memcpy(s->name, g->name, sizeof s->name);
    s->channel      = g->channel;
    s->channel_name = g->channel_name;
    // A channel with no set in the manifest has its sound in another channel's synth (Engine and Exhaust were recorded
    // together, and the converter mixed them so they can't drift apart): it plays silence, which replaces its stock loops.
    // 0.5.0: the set for this group's upgrade level, and its car's other groups' levels
    int level = 0;
    if (!read(g->obj.load() + kOffLevel, level) || level < 0 || level > 3) level = 0;
    // 0.5.1: the newest group of that channel for this car (0.5.0 took the first it found, which in the upgrade
    // screen could be one already replaced: its level matched no set and the Engine went quiet for a moment)
    auto sibling = [&](const std::string& ch) {
        const Group* best = nullptr;
        for (auto& o : g_groups)
            if (&o != g && o.obj.load() && o.car_key == g->car_key && o.channel_name && ch == o.channel_name &&
                o.state.load() != kIdle && (!best || o.seq > best->seq))
                best = &o;
        int v = 0;
        if (best && !read(best->obj.load() + kOffLevel, v)) v = 0;
        return v < 0 || v > 3 ? 0 : v;
    };
    // 0.5.2: the Exhaust group plays nothing (its stock event doesn't carry a sound we put in it: 0.5.0's race exhaust
    // rendered there but wasn't heard); a car's Exhaust sets play in its Engine group, as a second voice
    s->set     = g->channel == 1 ? nullptr : g->car->car->pick(g->channel_name, level, sibling);
    s->redline = g->car->car->redline;
    s->voice.tune = g_tune;
    s->voice.gain = static_cast<double>(g_gain) * g_channel_gain[g->channel];
    s->voice.bind(s->set, s->redline);
    // 0.3.0: the gear crack and limiter one-shots play in the Engine channel only; every channel fades under the limiter
    if (g->channel == 0) s->voice.bind_oneshots(g->car->car.get());
    s->voice.crack_gain   = g_crack_gain;
    s->voice.limiter_gain = g_limiter_gain;
    s->voice.limiter_duck = g_limiter_duck;
    s->voice.backfire_gain = g_backfire_gain;
    s->voice.tbody_gain    = g_tbody_gain;
    s->voice.backfire_more = g_backfire_more;
    // 0.4.0: the Intake group also plays the car's supercharger set, if it has one
    if (g->channel == 0 && s->set) {
        int ex  = sibling("Exhaust");
        s->set2 = g->car->car->pick("Exhaust", ex, sibling);
        if (s->set2) {
            s->voice2.tune = g_tune;
            s->voice2.gain = static_cast<double>(g_gain) * g_channel_gain[1];
            s->voice2.bind(s->set2, s->redline);
            s->voice2.limiter_duck = g_limiter_duck;
            s->buf2.resize(16384);
        }
    }
    if (g->channel == 2 && s->set) {
        int dsc = -1;  // the supercharger's level (-1: no supercharger part, e.g. the GTD pack: FH6's stock set)
        read(g->obj.load() + kOffSuperLevel, dsc);
        s->set2 = g->car->car->pick("Super", dsc < 0 ? 0 : dsc, sibling);
        if (s->set2) {
            s->voice2.tune = g_tune;
            s->voice2.gain = static_cast<double>(g_gain) * g_channel_gain[2] * g_super_gain;
            s->voice2.bind(s->set2, s->redline);
            s->voice2.limiter_duck = g_limiter_duck;
            s->buf2.resize(16384);
        }
    }
    if (g_tunnel_on && s->set && g_tunnel.gain > 0) {
        s->tv.setup(g_tunnel);
        s->tv_on = true;
    }
    s->shaping            = g_shaping;
    s->shaping.rpm_scalar = g_use_rpm_scalar ? g->car->car->rpm_scalar : 1.0;
    s->buf.resize(16384);
    void* dsp = nullptr;
    t_pending = s;
    int r     = sys ? at<CreateDspFn>(RVA_SYS_CREATEDSP)(sys, &g_synth_desc, &dsp) : -5;
    t_pending = nullptr;
    if (r != 0 || !dsp) {
        logf("%s %s: createDSP failed (%d); this group keeps its own sound", g->name, g->channel_name, r);
        g->state.store(kFailed);
        return;  // s is leaked on purpose (tiny, and FMOD may hold it)
    }
    if (s->set)
        logf("%s %s: synth DSP made for %s's %s set at upgrade level %d (%zu emitter(s))%s", g->name, g->channel_name,
             g->car->synth_name.c_str(), s->set->folder.c_str(), level, s->set->emitters.size(),
             s->set2 ? (" + " + s->set2->folder).c_str() : "");
    else
        logf("%s %s: no set in %s.synth at upgrade level %d, so it's muted (its sound plays in another channel's synth)",
             g->name, g->channel_name, g->car->synth_name.c_str(), level);
    g->inst = s;
    g->dsp  = dsp;
    g->state.store(kReady); // the group's own update attaches it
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
// silent; for each listed pack car whose .synth and audio are all there, this gives its engine its own sound name
// (engine_sound: the platform links the base bank under it), which is what the synth and the name swap key on.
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
    for (auto& c : g_cars) {
        if (c.car_media.empty() || c.base_audio.empty() || c.audio_name.size() <= 3) continue;
        fh6::Car probe;
        std::string err;
        if (!fh6::load_car(c.dir, c.synth_name, probe, err, true)) {
            logf("%s (%s): %s.synth isn't complete (%s), so the car keeps its stock engine sound %s", c.car_media.c_str(),
                 c.from.c_str(), c.synth_name.c_str(), err.c_str(), c.base_audio.c_str());
            continue;
        }
        // the names are plain (the platform takes letters, digits and _ only), so no quoting beyond the quotes
        const std::string own = c.audio_name.substr(3); // without "PG_"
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
        logf("%s (%s): its engine sound is %s (the synth's), with %s's events", c.car_media.c_str(), c.from.c_str(),
             own.c_str(), c.base_audio.c_str());
    }
}

bool bytes_match(const Check& c) {
    __try {
        return std::memcmp(reinterpret_cast<const void*>(g_base + c.rva), c.bytes, sizeof c.bytes) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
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
    for (auto& c : g_cars) any |= c.car != nullptr || c.renamed;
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
        g_api->hook_function(g_mod, "engine group update", at<void*>(RVA_GROUP_UPDATE), reinterpret_cast<void*>(update_detour),
                             reinterpret_cast<void**>(&g_update_orig)),
    };
    for (FH2Hook* h : hooks)
        if (!h) {
            logf("a hook couldn't be made (the line above says why), so the wrapper stays off");
            return 0;
        }
    if (!g_api->enable_hooks(g_mod, nullptr)) {
        logf("the hooks couldn't be switched on, so the wrapper stays off");
        g_api->disable_hooks(g_mod, nullptr);
        return 0;
    }
    logf("ready: gain %.2f (Engine %.2f, Exhaust %.2f, Intake %.2f), stock mix %.2f, RPM easing %.0f ms, throttle easing "
         "%.0f ms, capture %d s; synth: loop rho %.2f, balance %.0f ms, rate %.0f ms, acc/dec %.0f ms over throttle %.2f-%.2f",
         g_gain, g_channel_gain[0], g_channel_gain[1], g_channel_gain[2], g_dry, g_rpm_tau * 1000.0f, g_thr_tau * 1000.0f,
         g_capture_seconds, g_tune.rho, g_tune.balance_tau * 1000, g_tune.rate_tau * 1000, g_tune.accdec_tau * 1000,
         g_tune.accdec_lo, g_tune.accdec_hi);
    logf("shifts and limiter: RPM easing %.0f ms for %.0f ms after a gear change, RPM scalar %s, gear crack gain %.2f, "
         "limiter gain %.2f, synth under the limiter %.0f%%", g_shaping.shift_rpm_tau * 1000, g_shaping.shift_window * 1000,
         g_use_rpm_scalar ? "on" : "off", g_crack_gain, g_limiter_gain, (1 - g_limiter_duck) * 100);
    logf("tunnel reverb %s: gain %.2f, decay %.0f ms, bass %+.0f dB, from the send to return %d", g_tunnel_on ? "on" : "off",
         g_tunnel.gain, g_tunnel.decay_s * 1000, g_tunnel.bass_db, g_tunnel_return);
    logf("supercharger gain %.2f; backfires above %.0f rpm, gain %.2f, follow-up chance %.2f; throttle body gain %.2f",
         g_super_gain, g_shaping.backfire_min_rpm, g_backfire_gain, g_backfire_more, g_tbody_gain);

    for (int tick = 0;; ++tick) {
        Sleep(50);
        for (auto& g : g_groups)
            if (g.state.load() == kLoading) make_dsp(&g);
        if (tick % 60 == 59) report(); // every 3 s
        bool snap = tick % 100 == 99; // 0.3.2: every 5 s, what's recorded so far
        write_captures(snap);
        write_tap(snap);
    }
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
    info.version          = "0.7.4";
    info.github_repo      = nullptr;
    info.platform_version = "2.8.0";
    info.check_updates    = 0;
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

    load_settings();
    if (!g_enabled) {
        logf("Enabled=0 in SynthWrapper.ini, so nothing changes");
        return 0;
    }
    if (g_cars.empty()) {
        logf("no cars in SynthWrapper.ini, so nothing changes");
        return 0;
    }
    rename_engines(); // here: add_sql from fh2mod_init is applied with the database the game reads
    if (HANDLE t = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr)) CloseHandle(t);
    return 0;
}
