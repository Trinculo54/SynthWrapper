// Our own FH6-style engine synth (P2): the C++ port of the P1 prototype (proto\fh6synth.py, "B").
// No FMOD or game code in here: SynthWrapper.dll and the offline test tool (synth_test.cpp) both use it.
//
//   Car      one manifest (<EngineSynth>\<car>.synth, written by tools\make_manifest.py): one Set per channel
//   Set      one FH6 grain set: settings, curves, the acc/dec emitters (loops + sweep with cycle markers)
//   Control  per audio block: RPM rate, loop<->granular share and the acc/dec blend, eased (streaming)
//   Voice    per sample: the engine-cycle clock, loops, granular, gains. Values ramp linearly from a to b over a call.
// P3 (SynthWrapper 0.3):
//   Shaper   per audio block, before Control: eases the game's RPM and throttle, and reads shifts and the rev
//            limiter from its gear, clutch and torque values. Holds the throttle through a shift's clutch-in and the
//            limiter's fuel cuts, follows RPM fast just after a gear change, and fades the limiter in and out.
//   Voice    also plays FH6's one-shots: a gear crack on upshifts (FH6's GearCrack envelope) and a back-to-back chain
//            of limiter bounces while on the limiter, with the synth faded out under it.
// P4 (SynthWrapper 0.4):
//   - ControlValueFactor: a set plays at rpm * factor (FH6's supercharger set runs at 3x engine RPM; its loops, MinRPM,
//     MaxRPM, rate thresholds and balance curves are all in those units).
//   - Boost (the game's +0x64, 0..1) drives FH6's NormInductionPressure volume curves.
//   - More one-shots in the Engine voice: a backfire on a throttle lift at high RPM (with a random follow-up pop or two),
//     and FH6's throttle body sound on a quick throttle stab.
// P5 (SynthWrapper 0.5):
//   - A channel's set can be for some upgrade levels only ("levels lo hi": the group's part level, FH2 0-3 = FH6 Stock,
//     Street, Sport, Race) and only while another of the car's groups is at some levels ("when <channel> lo hi").
//     Car::pick() chooses the set for a group from those.
// 0.8.0, the rest of FH6's engine sound:
//   - A set says what drives it (FH6's ControlParameter): engine RPM, or the gearbox's output speed (the gearbox whine
//     sets), or the turbo's speed (the turbo sets). The caller works that value out and passes it as Ctl::rpm, with the
//     engine's own rpm / redline in Ctl::nrpm for the NormEngineRPM curve. ControlValueMin is a floor on it.
//   - NormTransmissionRPM volume curves (Ctl::ntrans) and GearShiftCompleteVolumeCurve (Ctl::vol: the caller reads
//     Set::shift at the time since the last shift finished, from the Shaper).
//   - An emitter may have a single loop (FH6's turbo sets off throttle): it plays at the control value's pitch.
//   - Spool: a turbo's speed from the game's own value, or from boost and revs when the game has none.
//   - Shaper: a gear change event (the gear lever), reverse, a blow-off event (a lift with boost built up), and
//     backfires from the game's own events instead of the lift test (Shaping::backfire_source).
//   - Shots and LoopTone: sounds played outside a Voice: blow-off valves per upgrade level, the gear lever (inside and
//     outside the car), electric cars' reverse tone.
//   - A Voice's gain is ramped inside a block when it changes (the settings page's sliders move it while it plays).
// 0.9.0, FH6's own mix:
//   - mix, Mix: the level FH6's car event gives each part on top of its set, by upgrade, camera, throttle, revs, boost
//     and engine braking. MixFollow: the idle and the eased engine braking it needs.
//   - Ducker: the compressor FH6 has on the exhaust, keyed by the limiter's sounds and the backfires. The Voice with
//     the one-shots writes the key (Voice::key_out); the voice with the exhaust is pushed down by it (duck_key,
//     duck_depth). Voice::limiter_heard 0 plays the limiter's sounds into the key only.
//   - The rev limiter from the engine's own sound (Shaping::cut_through): each fuel cut reaches the synth as the
//     throttle shut, and throttle, revs and the acc/dec blend follow the bounce quickly. FH6 doesn't play the
//     limiter's recordings on the player's car, and its sets have no limiter loop for the synth to blend to (FH3's
//     synth, which can be read, only has a limiter sound of its own when a set ships one).
//   - Two more of the event's sounds, made of the car's backfire sounds: the bang with an upshift (Voice::bang_gain;
//     the gear crack gets the event's level too, crack_mix) and the pops on the overrun (overrun_gain; Events::overrun).
//
// Audio is float32 mono at 48 kHz on a 16-bit scale (the converter's output); Voice output is scaled to +-1.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace fh6 {

constexpr double kRate = 48000.0;
constexpr double kCycleSamples = 60.0 * 2.0 * kRate;  // samples * rpm / kCycleSamples = engine cycles (4-stroke)

struct Tune {
    double rho = 0.3;            // how alike neighbouring loops are taken to be (crossfade law)
    double balance_tau = 0.25;   // s, easing of the loop<->granular share
    double rate_tau = 0.10;      // s, easing of the RPM rate
    double accdec_tau = 0.08;    // s, easing of the acc/dec blend
    double accdec_lo = 0.05, accdec_hi = 0.35;  // throttle range over which dec -> acc
    // 0.9.0: 0 = the blend and granular rules as SynthWrapper has had them (worked out from FH6's setting names and
    // by ear); 1 = as FH3's synth does them (read from its code; FH6's own can't be read):
    //   - the RPM rate is eased by the set's RPMSmoothing (a step of dt x RPMSmoothing each update) and the
    //     loop<->granular share follows it at once (no balance_tau), mixed at equal power;
    //   - an acc emitter's granular fades out over the last RPMBufferZone below its sweep's fastest grain;
    //   - neighbouring loops crossfade at equal power;
    //   - a grain is the one recorded nearest the revs, each cycle. When that is the grain just played, the synth
    //     holds: it steps one grain a cycle, up then down, turning when more than GranularHoldWalkHalfLength from
    //     the target, and leaves the hold when the target is more than GranularHoldExitThreshold away;
    //   - a new grain fades in over GranuleXFade of the cycle, linearly, from the grain recorded after the last one.
    // The mod plays 1 unless GrainRules=0 (judged the better by ear, 2026-12-05); 0 stays the default here so
    // the test program's older modes still compare with earlier builds.
    int rules = 0;
    // 0.9.0: the acc/dec changeover. 0 = SynthWrapper's: one equal-power crossfade over accdec_lo..accdec_hi, eased
    // by accdec_tau. 1 = FH3's (its emitter gain, 0x14196E790): by the throttle as it is, with no easing of its own:
    // the dec emitters fade out from throttle 0.03 to 0.10, the acc ones in from 0.20 to 0.27, straight (not equal
    // power), and between 0.10 and 0.20 only a "Mid" emitter would play, which no FH3 or FH6 set has: nothing does.
    // Goes with Shaping::thr_direct: a pedal that jumps then swaps the two inside one block, with no gap.
    int accdec = 0;
    // 0.9.0: the gear crack's envelope. 0 = SynthWrapper's reading: it shapes the crack's own sound. 1 = FH3's (its
    // mix, 0x14199CC30, and envelope, 0x141977F20): the crack plays whole, and while it plays the envelope turns the
    // set's own sound down, loops and granular: from 1 to AttackAmplitude over the attack, held, to SustainAmplitude
    // over the decay, and back to 1 over the release, which ends with the crack. Most FH6 sets have both amplitudes
    // at 1 (nothing to hear); some cut the engine for the shift (the M4 CS's exhaust to 0.13).
    int gear = 0;
    // 0.9.0: under a set's MinRPM (the bottom of its sweeps; its idle loop is recorded there or lower). 0 = the set
    // stays at MinRPM, as SynthWrapper has had it: a car that idles below a set's MinRPM plays that set sharp, and
    // loops recorded under MinRPM (the Silvia's engine: MinRPM 1,300, idle loop 1,055) never play on their own.
    // 1 = the set follows the revs down, by its loops, the lowest one slowed: FH6 itself, recorded (2026-12-06, a
    // stock Integra Type R's exhaust set, MinRPM 1,011, its idle loop recorded at about 1,000 rpm), plays that loop
    // at the 790 to 810 rpm the car idles at, harmonic for harmonic. FH3's synth reads MinRPM in one place only,
    // the fade of the granular share (0x1419A3292), never to hold the revs; the floor FH6's sets have is
    // ControlValueMin (Control::step). kIdleFloor is SynthWrapper's own guard: no lower than that share of MinRPM,
    // so revs near nothing (a stall) don't bring the sound to a stop.
    int idle = 0;
    // 0.9.0: the level while the acc and dec emitters play together (the changeover of accdec 0, throttle 0.05 to
    // 0.35). The two are recordings of one engine, partly alike, read from one cycle clock at a phase to each other
    // that wanders (a loop's cycles aren't all one length), so their sum swells and sags against the two apart: at
    // equal weight and steady revs by 1 to 6 dB within a few seconds on every one of 49 sets tried, 12 at worst, and
    // some sit 2 to 5 dB down throughout. 0 = left so. 1 = the sum is brought to the level of the two apart (the
    // sum of their powers): at each new engine cycle the cycle about to play is measured at kBlendPoints points
    // with the revs, share and weights of that moment, and its gain (mix::blend_gain) comes in over the first
    // kBlendRamp of the cycle. (Measuring the cycle before instead was tried first and only half worked: the two
    // recordings' phase to each other moves faster than a cycle.) This is SynthWrapper's own, for its own
    // changeover: FH3's synth never plays the two together (accdec 1). Left alone: two neighbouring loops of one
    // emitter waver against each other the same way at steady revs, which is FH3's own crossfade. It stands off
    // while the limiter's fuel cuts move the changeover (Ctl::quick): the bounce plays as it comes.
    int blend = 0;
    // 0.9.0, rules 1 only: the level while one emitter's own sources play together: two neighbouring loops, and the
    // loops and the granular. Rules 1 mix them at equal power (FH3's way), which keeps the level only if the sources
    // are unrelated. Here they are recordings of one engine read from one cycle clock, mostly in step, so their sum
    // comes out louder than either: at steady revs the loops and the granular at half share by 1.5 dB (engine and
    // intake sets) to 2.3 dB (exhaust sets) over 85 sets, 2.7 at most, and exhaust loops between their recorded revs
    // about 1 dB over the granular at the same revs (up to 3), though loop and sweep are recorded within a dB of
    // each other. So a pull at the rate where the two share the sound, and every move from one to the other, has a
    // step in level the recordings don't have. 0 = left so. 1 = each emitter's sum is brought to the level of its
    // sources apart, cycle by cycle, the way Tune::blend does it for acc and dec (the same measure, the same ramp),
    // and like blend it stands off on the limiter (Ctl::quick), whose bounce was judged right as it comes: held, it
    // came out 0.4 to 0.7 dB shallower on three of five cars. SynthWrapper's own: whether FH6's player has its loops
    // and sweeps in step isn't known.
    int even = 0;
};
constexpr int kBlendPoints = 256;
constexpr double kBlendRamp = 0.2;
constexpr double kIdleFloor = 0.25;

struct Curve {
    std::vector<double> k, v;
    bool empty() const { return k.empty(); }
    double at(double x) const {  // numpy.interp: linear, held flat past the ends; empty = 1
        if (k.empty()) return 1.0;
        if (x <= k.front()) return v.front();
        if (x >= k.back()) return v.back();
        size_t j = 1;
        while (k[j] < x) ++j;
        double s = (v[j] - v[j - 1]) / (k[j] - k[j - 1]);
        return s * (x - k[j - 1]) + v[j - 1];
    }
};

struct Loop {
    double rpm = 0;
    int cycles = 0;
    double clen = 0;  // samples per engine cycle
    std::vector<float> x;
};

struct Emitter {
    bool acc = true;
    std::vector<Loop> loops;  // ascending rpm
    std::vector<float> sweep;
    std::vector<double> marks, grain_rpm;
    int top = 0;  // 0.7.1: the highest grain played: the last with a whole cycle recorded after it
};

struct GearCrack {  // FH6's <GearCrack>: times in ms, amplitudes linear
    bool on = false, down_too = false;
    double min_rpm = 4000, volume = 1, attack = 200, attack_amp = 1, hold = 100, decay = 33.8, sustain_amp = 1, release = 200;
};

// FH3's use of the gear crack's envelope (Tune::gear 1): the set's volume t ms into a crack T ms long
inline double crack_duck(const GearCrack& c, double t, double T) {
    double v;
    if (t < c.attack) v = 1 + t / c.attack * (c.attack_amp - 1);
    else if (t < c.attack + c.hold) v = c.attack_amp;
    else if (t < c.attack + c.hold + c.decay) v = c.attack_amp + (t - c.attack - c.hold) / c.decay * (c.sustain_amp - c.attack_amp);
    else v = c.sustain_amp;
    if (t > T - c.release) v = 1 + (T - t) / c.release * (v - 1);
    return v;
}

struct Set {
    std::string channel, folder;
    std::map<std::string, double> s;
    std::map<std::string, Curve> curves;
    Curve balmin, balmax;
    GearCrack crack;
    int lvl_lo = -100, lvl_hi = 100;           // P5: the group's levels this set plays at
    std::string when;                          // P5: ... while this channel's group
    int when_lo = -100, when_hi = 100;         //     is at these levels
    std::string control = "EngineRPM";         // 0.8.0: FH6's ControlParameter: what drives the set
    Curve shift;                               // 0.8.0: FH6's GearShiftCompleteVolumeCurve (ms since a shift -> volume)
    std::vector<Emitter> emitters;  // the non-silent ones, acc first
    double get(const char* name, double def) const {
        auto it = s.find(name);
        return it == s.end() ? def : it->second;
    }
};

struct Car {
    std::string name;
    double redline = 7500;  // NormEngineRPM curves take rpm / redline
    double rpm_scalar = 1;  // FH6's RPMScalar: the synth plays game rpm * this
    std::vector<std::vector<float>> cracks, limiters, backfires, tbodies;  // one-shots
    // 0.8.0: blow-off valve sounds (a bank per range of turbo upgrade levels), the gear lever heard inside and outside
    // the car, the reverse tone
    struct Bank {
        int kind = 0;  // 0 = a turbo's, 1 = a centrifugal supercharger's
        int lo = -100, hi = 100;
        int size = 1;  // FH6 has three of each: 0 small, 1 medium, 2 large (how much boost is let go)
        std::string dir;
        std::vector<std::vector<float>> shots;
    };
    std::vector<Bank> bovs;
    std::vector<std::vector<float>> gears_in, gears_out, avas;
    // The bank of this kind for this level and size: its level's when there is one (else the first level range
    // listed), and of those the nearest size.
    const Bank* bov_bank(int kind, int level, int size = 1) const {
        auto off = [&](const Bank& b) { return b.size > size ? b.size - size : size - b.size; };
        const Bank* best = nullptr;
        bool best_in     = false;
        for (auto& b : bovs) {
            if (b.kind != kind) continue;
            bool in = level >= b.lo && level <= b.hi;
            if (!best) {
                best    = &b;
                best_in = in;
            } else if (in != best_in) {
                if (in) {
                    best    = &b;
                    best_in = true;
                }
            } else if ((in || (b.lo == best->lo && b.hi == best->hi)) && off(b) < off(*best)) {
                best = &b;
            }
        }
        return best;
    }
    std::vector<Set> sets;
    size_t bytes = 0;
    const Set* find(const std::string& channel) const {
        for (auto& s : sets)
            if (s.channel == channel) return &s;
        return nullptr;
    }
    // P5: the set for a channel's group at `level`; `sibling(channel)` gives another of the car's groups' level.
    template <class F> const Set* pick(const std::string& channel, int level, F sibling) const {
        for (auto& s : sets) {
            if (s.channel != channel || level < s.lvl_lo || level > s.lvl_hi) continue;
            if (!s.when.empty()) {
                int w = sibling(s.when);
                if (w < s.when_lo || w > s.when_hi) continue;
            }
            return &s;
        }
        return nullptr;
    }
};

// ---- loading ------------------------------------------------------------------------------------------------

inline bool read_f32(const std::wstring& path, std::vector<float>& out) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    _fseeki64(f, 0, SEEK_END);
    long long n = _ftelli64(f) / 4;
    _fseeki64(f, 0, SEEK_SET);
    out.resize((size_t)n);
    bool ok = n > 0 && fread(out.data(), 4, (size_t)n, f) == (size_t)n;
    fclose(f);
    return ok;
}

// 0.7.0: the number of float32 samples a raw audio file holds, without reading it; -1 if it can't be opened
inline long long f32_count(const std::wstring& path) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return -1;
    _fseeki64(f, 0, SEEK_END);
    long long n = _ftelli64(f) / 4;
    fclose(f);
    return n;
}

inline std::wstring widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }

// 0.8.1: the k-th other spelling of a sound name (k >= 1): its letters' case flipped by k's bits, the first letter by
// bit 0. "" when the name has too few letters for k. The game keeps one bank per lower-cased path and finds a file
// whatever its case, so every spelling is the same bank, and each is a different name to tell cars apart by.
inline std::string case_variant(const std::string& name, unsigned k) {
    std::string out = name;
    unsigned bit = 0;
    for (char& ch : out) {
        bool lower = ch >= 'a' && ch <= 'z', upper = ch >= 'A' && ch <= 'Z';
        if ((!lower && !upper) || bit >= 31) continue;
        if (k >> bit & 1) ch = static_cast<char>(lower ? ch - 32 : ch + 32);
        ++bit;
    }
    return k != 0 && (k >> bit) == 0 ? out : std::string();
}

// Loads <es_dir>\<car>.synth and its audio. On failure returns false with a reason in err.
// check_only (0.7.0): the same parse and checks, but each audio file is only looked at (there, and long enough), not
// read: fast enough for fh2mod_init, which decides from it whether the car's engine takes its own sound name.
inline bool load_car(const std::wstring& es_dir, const std::string& car_name, Car& car, std::string& err,
                     bool check_only = false) {
    std::wstring mpath = es_dir + L"\\" + widen(car_name) + L".synth";
    FILE* f = _wfopen(mpath.c_str(), L"rb");
    if (!f) { err = "no manifest " + car_name + ".synth"; return false; }
    std::vector<std::string> lines;
    char buf[4096];
    while (fgets(buf, sizeof buf, f)) {
        std::string l(buf);
        while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
        if (!l.empty()) lines.push_back(l);
    }
    fclose(f);
    car = Car();
    car.name = car_name;
    Set* set = nullptr;
    Emitter* em = nullptr;
    auto points = [&](const char* p, Curve& c) {
        int n = 0, used = 0;
        if (sscanf(p, "%d%n", &n, &used) != 1 || n < 1 || n > 256) return false;
        p += used;
        for (int i = 0; i < n; i++) {
            double k, v;
            if (sscanf(p, "%lf %lf%n", &k, &v, &used) != 2 || !std::isfinite(k) || !std::isfinite(v)) return false;
            p += used;
            if (!c.k.empty() && k < c.k.back()) return false;
            c.k.push_back(k);
            c.v.push_back(v);
        }
        return true;
    };
    for (size_t li = 0; li < lines.size(); li++) {
        const std::string& l = lines[li];
        size_t sp = l.find(' ');
        std::string key = l.substr(0, sp), rest = sp == std::string::npos ? "" : l.substr(sp + 1);
        char a[1024], b[1024];
        double d;
        int ci;
        auto bad = [&](const char* why) { err = std::string(why) + " at line " + std::to_string(li + 1); return false; };
        if (key == "car") continue;
        if (key == "redline") { if (sscanf(rest.c_str(), "%lf", &car.redline) != 1 || !(car.redline >= 1000 && car.redline < 1e6)) return bad("bad redline"); continue; }
        if (key == "rpmscalar") {
            if (sscanf(rest.c_str(), "%lf", &car.rpm_scalar) != 1 || !(car.rpm_scalar >= 0.25 && car.rpm_scalar <= 4)) return bad("bad rpmscalar");
            continue;
        }
        if (key == "bov" || key == "cbov") {  // 0.8.0: <level lo> <level hi> <path>
            int lo = 0, hi = 0, used = 0;
            if (sscanf(rest.c_str(), "%d %d %n", &lo, &hi, &used) != 2 || used <= 0 || (size_t)used >= rest.size())
                return bad("bad blow-off line");
            std::string path = rest.substr((size_t)used);
            int size = 1;  // an optional size word before the path
            static const char* const kSizes[] = {"small ", "medium ", "large "};
            for (int i = 0; i < 3; ++i)
                if (path.rfind(kSizes[i], 0) == 0) {
                    size = i;
                    path = path.substr(std::strlen(kSizes[i]));
                    break;
                }
            if (path.find_first_not_of(' ') == std::string::npos) return bad("bad blow-off line");
            path.erase(0, path.find_first_not_of(' '));
            if (check_only) {
                if (f32_count(es_dir + L"\\" + widen(path)) < 16) return bad("can't read one-shot audio");
                continue;
            }
            std::vector<float> x;
            if (!read_f32(es_dir + L"\\" + widen(path), x) || x.size() < 16) return bad("can't read one-shot audio");
            car.bytes += x.size() * 4;
            std::string dir = path.substr(0, path.find_last_of("\\/"));
            int kind = key == "cbov" ? 1 : 0;
            if (car.bovs.empty() || car.bovs.back().kind != kind || car.bovs.back().lo != lo || car.bovs.back().hi != hi ||
                car.bovs.back().size != size || car.bovs.back().dir != dir) {
                car.bovs.emplace_back();
                car.bovs.back().kind = kind;
                car.bovs.back().lo   = lo;
                car.bovs.back().hi   = hi;
                car.bovs.back().size = size;
                car.bovs.back().dir  = dir;
            }
            car.bovs.back().shots.push_back(std::move(x));
            continue;
        }
        if (key == "crack" || key == "limiter" || key == "backfire" || key == "throttlebody" || key == "gearin" ||
            key == "gearout" || key == "avas") {
            std::vector<float> x;
            if (check_only) {
                if (f32_count(es_dir + L"\\" + widen(rest)) < 16) return bad("can't read one-shot audio");
                continue;
            }
            if (!read_f32(es_dir + L"\\" + widen(rest), x) || x.size() < 16) return bad("can't read one-shot audio");
            car.bytes += x.size() * 4;
            (key == "crack" ? car.cracks : key == "limiter" ? car.limiters : key == "backfire" ? car.backfires :
             key == "throttlebody" ? car.tbodies : key == "gearin" ? car.gears_in : key == "gearout" ? car.gears_out : car.avas)
                .push_back(std::move(x));
            continue;
        }
        if (key == "channel") { car.sets.emplace_back(); set = &car.sets.back(); set->channel = rest; em = nullptr; continue; }
        if (!set) return bad("no channel before");
        if (key == "set") { set->folder = rest; continue; }
        if (key == "levels") {
            if (sscanf(rest.c_str(), "%d %d", &set->lvl_lo, &set->lvl_hi) != 2) return bad("bad levels");
            continue;
        }
        if (key == "when") {
            if (sscanf(rest.c_str(), "%1023s %d %d", a, &set->when_lo, &set->when_hi) != 3) return bad("bad when");
            set->when = a;
            continue;
        }
        if (key == "s") {
            // a number that isn't one (nan, inf) would reach the mixer; a set plays at rpm * ControlValueFactor
            if (sscanf(rest.c_str(), "%1023s %lf", a, &d) != 2 || !std::isfinite(d) ||
                (std::strcmp(a, "ControlValueFactor") == 0 && d <= 0))
                return bad("bad setting");
            set->s[a] = d;
            continue;
        }
        if (key == "curve") {
            if (sscanf(rest.c_str(), "%1023s", a) != 1) return bad("bad curve");
            Curve c;
            if (!points(rest.c_str() + strlen(a), c)) return bad("bad curve points");
            set->curves[a] = c;
            continue;
        }
        if (key == "balmin") { if (!points(rest.c_str(), set->balmin)) return bad("bad balmin"); continue; }
        if (key == "balmax") { if (!points(rest.c_str(), set->balmax)) return bad("bad balmax"); continue; }
        if (key == "control") { if (rest.empty()) return bad("bad control"); set->control = rest; continue; }  // 0.8.0
        if (key == "shiftcurve") { if (!points(rest.c_str(), set->shift)) return bad("bad shiftcurve"); continue; }
        if (key == "gearcrack") {
            GearCrack& g = set->crack;
            int down = 0;
            if (sscanf(rest.c_str(), "%lf %lf %d %lf %lf %lf %lf %lf %lf", &g.min_rpm, &g.volume, &down, &g.attack, &g.attack_amp,
                       &g.hold, &g.decay, &g.sustain_amp, &g.release) != 9)
                return bad("bad gearcrack");
            for (double v : {g.min_rpm, g.volume, g.attack, g.attack_amp, g.hold, g.decay, g.sustain_amp, g.release})
                if (!std::isfinite(v)) return bad("bad gearcrack");
            g.on = true;
            g.down_too = down != 0;
            continue;
        }
        if (key == "emitter") { set->emitters.emplace_back(); em = &set->emitters.back(); em->acc = rest == "acc"; continue; }
        if (!em) return bad("no emitter before");
        if (key == "sweep") {
            if (sscanf(rest.c_str(), "%1023s %1023s", a, b) != 2) return bad("bad sweep");
            if (check_only ? f32_count(es_dir + L"\\" + widen(a)) <= 0 : !read_f32(es_dir + L"\\" + widen(a), em->sweep))
                return bad("can't read sweep audio");
            if (check_only) em->sweep.assign(1, 0.0f);  // there (the emitter check below wants a sweep)
            FILE* mf = _wfopen((es_dir + L"\\" + widen(b)).c_str(), L"rb");
            if (!mf) return bad("can't read markers");
            while (fscanf(mf, "%lf", &d) == 1) em->marks.push_back(d);
            fclose(mf);
            if (em->marks.size() < 2) return bad("too few markers");
            for (size_t i = 1; i < em->marks.size(); i++) {
                double g = em->marks[i] - em->marks[i - 1];
                if (g <= 0) return bad("markers not increasing");
                em->grain_rpm.push_back(kCycleSamples / g);
            }
            // a grain's crossfade carries on into the cycle after it, so the synth plays up to the last grain with
            // one recorded after it: FH6's sweeps keep 0-105 samples after their last marker, less than a grain, so
            // that's the one below the last, a few rpm lower (0.7.0 read on past the end, into the first grains)
            em->top = 0;
            for (size_t i = 0; i + 1 < em->marks.size(); i++)
                if (2 * em->marks[i + 1] - em->marks[i] + 2 <= (double)em->sweep.size()) em->top = (int)i;
            car.bytes += em->sweep.size() * 4;
            continue;
        }
        if (key == "loop") {
            if (sscanf(rest.c_str(), "%lf %d %1023s", &d, &ci, a) != 3 || !(d > 0 && d < 1e9) || ci < 1) return bad("bad loop");
            Loop lp;
            lp.rpm = d;
            lp.cycles = ci;
            if (check_only ? f32_count(es_dir + L"\\" + widen(a)) <= 0 : !read_f32(es_dir + L"\\" + widen(a), lp.x))
                return bad("can't read loop audio");
            lp.clen = (double)lp.x.size() / ci;
            car.bytes += lp.x.size() * 4;
            if (!em->loops.empty() && lp.rpm <= em->loops.back().rpm) return bad("loops not ascending");
            em->loops.push_back(std::move(lp));
            continue;
        }
        return bad(("unknown key " + key).c_str());
    }
    for (auto& s : car.sets) {
        if (s.emitters.empty()) { err = s.channel + ": no emitters"; return false; }
        for (auto& e : s.emitters)
            if (e.loops.empty() || e.sweep.empty()) { err = s.channel + ": emitter needs a loop and a sweep"; return false; }
        // equal rates are a switch from loops to grains at that rate (FH6's electric sets: 3000 and 3000)
        if (s.get("GranularRPMRate", 0) < s.get("LoopRPMRate", 0)) { err = s.channel + ": bad LoopRPMRate/GranularRPMRate"; return false; }
    }
    if (car.sets.empty()) { err = "no channels"; return false; }
    return true;
}

// ---- control (per audio block, streaming) -------------------------------------------------------------------

struct Ctl {
    double rpm = 0, thr = 0, share = 0, acc = 0, boost = 0;  // rpm: engine rpm (the Voice applies ControlValueFactor)
    // 0.8.0
    double nrpm = -1;   // rpm / redline for the NormEngineRPM curve; < 0 = work it out from rpm (a set driven by the engine)
    double ntrans = 0;  // gearbox output speed / redline, for the NormTransmissionRPM curve
    double vol = 1;     // extra volume: FH6's GearShiftCompleteVolumeCurve
    double dec = -1;    // 0.9.0, Tune::accdec 1: the dec emitters' weight, and acc is the acc emitters' (both straight
                        // gains); < 0: one crossfade, acc and 1 - acc at equal power
    bool quick = false; // 0.9.0: on the limiter, the fuel cuts moving acc on its quick easing: Tune::blend stands off
};

inline double clamp01(double x) { return x < 0 ? 0 : x > 1 ? 1 : x; }

struct Control {
    bool started = false;
    double prev_rpm = 0, rate = 0, share = 0, acc = 0;
    double slope = 0;  // 0.9.0: the revs' change a second, signed, eased over trend_tau
    // rpm, thr: this block's values; dt: block length in seconds.
    // trend_tau (0.9.0, Drive::trend_tau): > 0: s. The rate that picks loops or granular is how fast the revs move,
    // whichever way, and the game's revs in gear shuffle a couple of times a second: going up and down at 500 to
    // 1,500 rpm a second while getting nowhere, which reads as a rate of its own and throws the sound from loops to
    // granular and back (the captured drive: about 80 times in 60 s, nine of them in ten seconds of a steady pull
    // in 5th). With trend_tau the change is eased with its sign first, so a shuffle cancels itself and a move that
    // goes somewhere stays. 0 = each block's change counts whichever way it goes, as before.
    Ctl step(const Set& s, const Tune& t, double rpm_in, double thr, double dt, double boost = 0, double trend_tau = 0) {
        // 0.8.0: FH6's ControlValueMin, a floor on the value that drives the set (0 in nearly every set)
        rpm_in = std::fmax(rpm_in, s.get("ControlValueMin", 0));
        // the set's own units: rpm * ControlValueFactor (rates and balance curves are in those)
        double rpm = rpm_in * s.get("ControlValueFactor", 1);
        const double sl = started ? (rpm - prev_rpm) / dt : 0.0;
        if (trend_tau > 0) slope += (sl - slope) * (1 - std::exp(-dt / trend_tau));
        else slope = sl;
        double r = std::fabs(slope);
        double lo = s.get("LoopRPMRate", 800), hi = s.get("GranularRPMRate", 1100);
        double a = clamp01((thr - t.accdec_lo) / (t.accdec_hi - t.accdec_lo));
        if (!started) {
            rate = r;
        } else if (t.rules == 1) {
            double sm = s.get("RPMSmoothing", 10);
            rate += (r - rate) * (sm > 0 ? std::fmin(dt * sm, 1.0) : 1.0);
        } else {
            rate += (r - rate) * (1 - std::exp(-dt / t.rate_tau));
        }
        double sh = hi > lo ? clamp01((rate - lo) / (hi - lo)) : (rate >= lo ? 1.0 : 0.0);  // 0.7.3: equal: a switch
        sh = std::fmin(sh, s.balmax.empty() ? 1.0 : s.balmax.at(rpm));
        sh = std::fmax(sh, s.balmin.empty() ? 0.0 : s.balmin.at(rpm));
        if (!started) {
            share = sh;
            acc = a;
            started = true;
        } else {
            if (t.rules == 1) share = sh;
            else share += (sh - share) * (1 - std::exp(-dt / t.balance_tau));
            acc += (a - acc) * (1 - std::exp(-dt / t.accdec_tau));
        }
        prev_rpm = rpm;
        if (t.accdec == 1) {
            Ctl c{rpm_in, thr, share, clamp01((thr - 0.20) / 0.07), boost};
            c.dec = clamp01((0.10 - thr) / 0.07);
            return c;
        }
        return Ctl{rpm_in, thr, share, acc, boost};
    }
};

// ---- shaper (per audio block, before Control): the game's inputs -> the synth's RPM, throttle and events -----

// The engine group's inputs, as the game last wrote them (SynthWrapper reads them every update).
struct GameIn {
    double rpm = 0, thr = 0, clutch = 0, pos_torque = 0, neg_torque = 0;
    int gear = 0;
    double boost = 0;  // P4: +0x64, 0..1 (follows throttle on the GTD's supercharger)
    // 0.8.0 (kept at the end: this is brace-initialised from the first seven)
    double gear_ratio = 0;  // the Engine group's +0x88: negative in reverse; 0 = not known
    double trans_rpm = 0;   // the Engine group's +0x8C: the gearbox's output shaft, negative in reverse
    double turbo = -1;      // the Intake group's +0x80, 0..1; < 0 = the game isn't driving it
    int view = -1;          // +0x70: the camera, 0 to 3 (2 the cockpit; the game plays 3 as 0); -1 = not known
    int backfires = -1;     // how many backfires the game has flagged for this car (the Exhaust group's +0x91); -1 = not known
};

// 0.8.0: a turbo's speed, 0..1: the game's own value when it drives one, else a model: boost spins it up (quicker
// than it spins down) and the revs give the top speed it reaches.
struct Spool {
    double cur = 0;
    bool started = false;
    double step(double game, double boost, double nrpm, double dt) {
        double target = game >= 0 ? clamp01(game) : (0.12 + 0.88 * std::sqrt(clamp01(boost))) * (0.5 + 0.5 * clamp01(nrpm));
        if (!started) {
            cur     = target;
            started = true;
            return cur;
        }
        double tau = game >= 0 ? 0.05 : target > cur ? 0.25 : 0.8;
        cur += (target - cur) * (1 - std::exp(-dt / tau));
        return cur;
    }
};

// 0.8.0: what drives a set, from FH6's ControlParameter: 0 the engine's revs (ElectricMotorRPM too), 1 the gearbox's
// output shaft, 2 the turbo's speed.
inline int src_of(const Set* set) {
    if (!set) return 0;
    return set->control == "TransmissionRPM" ? 1 : set->control == "TurboRPM" ? 2 : 0;
}

// The top of a set's range in the game's units (its highest loop, or MaxRPM when that is lower, over its factor):
// what a turbo's speed of 1 plays.
inline double top_of(const Set* set) {
    double top = 0;
    for (auto& e : set->emitters)
        for (auto& l : e.loops) top = l.rpm > top ? l.rpm : top;
    double mx = set->get("MaxRPM", 1e9), f = set->get("ControlValueFactor", 1);
    if (top <= 0 || mx < top) top = mx;
    return f > 0 ? top / f : top;
}

// One block's values for every set of a synth.
struct Drive {
    double rpm = 0, thr = 0, dt = 0, boost = 0;
    double nrpm = 0;           // the engine's revs / redline
    double trans = 0;          // the gearbox's output shaft, rpm
    double ntrans = 0;
    double ntrans_shaft = -1;  // 0.8.2: ntrans as the shaft turns, for the sets it drives (-1: ntrans)
    double game_turbo = -1;    // the game's TurboRPM (0..1), or -1: use the spool model
    double shift_ms = 1e12;    // since the last gear change finished
    double pitch = 1, turbo_pitch = 1;
    bool shift_volume = true;  // apply FH6's GearShiftCompleteVolumeCurve
    double accdec_tau = 0;     // 0.9.0: > 0: the acc/dec blend's easing for this block (Events::accdec_tau), else the Tune's
    double trend_tau = 0;      // 0.9.0: > 0: s, this block the loop<->granular rate goes by the revs' trend (Control::step)
};

inline Ctl drive_set(const Set& set, int src, double scale, Control& control, Spool& spool, const Tune& tune,
                     const Drive& d) {
    double v = src == 1   ? d.trans
               : src == 2 ? spool.step(d.game_turbo, d.boost, d.nrpm, d.dt) * scale * d.turbo_pitch
                          : d.rpm * d.pitch;
    Ctl c;
    if (d.accdec_tau > 0) {
        Tune quick       = tune;
        quick.accdec_tau = std::fmin(tune.accdec_tau, d.accdec_tau);
        c                = control.step(set, quick, v, d.thr, d.dt, d.boost, d.trend_tau);
        c.quick          = true;
    } else {
        c = control.step(set, tune, v, d.thr, d.dt, d.boost, d.trend_tau);
    }
    if (src != 0 || d.pitch != 1.0) c.nrpm = d.nrpm;  // else it stays -1: the Voice works it out, as before 0.8.0
    // a gearbox whine is silent with the shaft still (FH6's NormTransmissionRPM curves are 0 at 0), whatever holds
    // ntrans up for the other sets
    c.ntrans = src == 1 && d.ntrans_shaft >= 0 ? d.ntrans_shaft : d.ntrans;
    if (d.shift_volume) c.vol = set.shift.at(d.shift_ms);  // an empty curve is 1
    return c;
}

struct Shaping {
    double rpm_tau = 0.15;        // s, RPM easing (hides the game's ~2.4 Hz drivetrain shuffle)
    double thr_tau = 0.06;        // s, throttle easing
    double shift_rpm_tau = 0.03;  // s, RPM easing just after a gear change, so the drop is quick and clean
    double shift_window = 0.30;   // s after a gear change that counts as the shift
    double hold_max = 0.30;       // s, longest the throttle is held through a clutch-in or fuel cut
    // The thirty-first build: an upshift's lift reaches the synth (FH2 shuts the throttle for the 150 ms of the
    // shift), so the engine dips as it does in FH6, where the same Integra pull dips 5.3 to 5.7 dB at each upshift
    // against 2.6 to 2.9 in FH2 with the throttle held. Other clutch-ins (a downshift's blip, a launch) are held as
    // before. false = held through an upshift too, as before.
    bool lift_upshift = true;
    double cut_window = 0.35;     // s since the last limiter fuel cut that still counts as on the limiter
    double rpm_scalar = 1;        // FH6's RPMScalar
    // P4 one-shot triggers (synth rpm, after rpm_scalar)
    double backfire_min_rpm = 4000;  // a lift at or above this can backfire
    double lift_from = 0.6, lift_to = 0.1;  // throttle from >= lift_from to <= lift_to ...
    double stab_from = 0.2, stab_to = 0.8;  // ... or from <= stab_from to >= stab_to ...
    double edge_window = 0.15;               // ... within this many seconds
    double backfire_gap = 0.6, stab_gap = 0.5;  // s, shortest time between two triggers
    double tbody_min_rpm = 3000;  // 0.7.4: a stab at or above this plays the throttle body (it clicked on every blip)
    // 0.8.0
    int backfire_source = 0;      // 0 = the lift test above; 1 = the game's own backfire events (GameIn::backfires)
    double bov_min_boost = 0.35;  // a lift with at least this much boost built up opens the blow-off valve
    double bov_boost_tau = 0.5;   // s, how long built-up boost still counts once it drops
    double bov_gap = 0.4;         // s, shortest time between two
    double settle = 0.25;         // s after a car appears in which a gear change isn't a shift (its gear settling)
    // 0.9.0: the rev limiter from the engine's own sound. Each fuel cut reaches the synth as the throttle shut
    // (cut_depth 1: fully; 0: held as before), and while the cuts keep coming the throttle and the revs follow the
    // game quickly, so the bounce is heard in the engine itself. Off: the throttle is held through a cut.
    bool cut_through = false;
    bool thr_direct = false;  // 0.9.0, with Tune::accdec 1: the throttle as the game gives it, not eased here (FH3's
                              // synth takes its throttle as it comes and only runs it straight between updates)
    double cut_depth = 1.0;
    double cut_thr_tau = 0.012;     // s, throttle easing on the limiter
    double cut_rpm_tau = 0.03;      // s, RPM easing on the limiter (the game's revs drop about 300 rpm in each cut)
    double cut_accdec_tau = 0.015;  // s, easing of the acc/dec blend on the limiter
    // 0.9.0: > 0: s, RPM easing with the clutch in or in neutral. rpm_tau is there to hide the driveline's shuffle,
    // and a free engine has no driveline on it (a captured drive: 24 cents rms of wobble in gear, none coasting
    // with the clutch in), while its revs move fastest then: a blip, a rev-matched downshift, a launch. 0 = eased
    // by rpm_tau there too, as before.
    double free_rpm_tau = 0;
    // 0.9.0: > 0: cents. Once the eased revs are further than this from the game's, the easing quickens by the
    // fourth power of how far (rpm_tau x (far_cents / distance)^4, no quicker than far_floor), so the note is not
    // left much more than this behind a big move (wheelspin, a hard lift, the drop after a gear change), while the
    // driveline's shuffle, which stays well inside it once eased, is hidden as before. 0 = eased by rpm_tau
    // however far behind, as before.
    double far_cents = 0;
    double far_floor = 0.03;  // s
};

struct Events {
    bool upshift = false, downshift = false;  // this block
    bool shifting = false;                    // clutch in, or just after a gear change
    bool cut = false;                         // a limiter fuel cut this block
    double limiter = 0;                       // 0..1, faded in/out over LimiterBlendDuration
    bool backfire = false;                    // P4: a throttle lift at high RPM, clutch out, not on the limiter
    bool throttle_stab = false;               // P4: a quick throttle stab open
    bool off_throttle = false;                // P4: throttle (raw) below lift_to (follow-up pops stop when it rises)
    // 0.8.0
    bool gear_change = false;                 // the gear number changed this block (the gear lever)
    bool reverse = false;                     // in reverse (the game's gear ratio is negative)
    double bov = 0;                           // > 0: a blow-off valve opens this block, this loud (0..1)
    double bov_boost = 0;                     // ... and the boost that had built up (which of FH6's three sizes plays)
    bool pop_only = false;                    // this backfire is one of the game's own: one pop, no follow-ups
    // 0.9.0
    bool overrun = false;                     // off the throttle above 2,000 rpm, not in a gear change (FH6's overrun)
    double thr_recent = 0;                    // the most throttle of the last 0.4 s (a gear change lifts it for a moment)
    bool in_gear = false;                     // in a gear with the clutch out and off the limiter: the driveline is on
                                              // the engine, and its shuffle in the revs (Drive::trend_tau)
    // 0.9.0
    double accdec_tau = 0;                    // > 0: on the limiter with the cuts passed on: the acc/dec blend's easing (s)
};

class Shaper {
public:
    // The rev limiter's fuel cut, as FH2 reports it (SynthWrapper 0.2.1 probe): throttle reads exactly 0.5, positive
    // torque 0 and negative torque -1, for one or two updates about 5 times a second. In gear or revving with the
    // clutch in (0.3.0's drive: clutch 1 the whole time), so the clutch isn't part of the test.
    static bool is_cut(const GameIn& in) {
        return in.neg_torque < -0.9 && in.pos_torque < 0.01 && std::fabs(in.thr - 0.5) < 0.02 && in.rpm > 3000;
    }

    // dt: block length (s); blend: LimiterBlendDuration (s). Writes the synth's rpm and throttle for this block.
    void step(const GameIn& in, double dt, const Shaping& p, double blend, double& rpm, double& thr, Events& ev) {
        ev = Events();
        bool cut = is_cut(in);
        if (!started_) {
            cur_rpm_ = in.rpm;
            cur_thr_ = cut ? 1.0 : in.thr;
            held_    = cur_thr_;
            gear_    = in.gear;
            started_ = true;
        }
        life_ += dt;
        if (in.gear != gear_) {
            ev.upshift   = gear_ > 0 && in.gear > gear_;
            ev.downshift = in.gear > 0 && in.gear < gear_;
            ev.gear_change = life_ > p.settle;  // 0.8.0
            shift_pending_ = true;
            since_shift_ = 0;
            gear_        = in.gear;
        } else {
            since_shift_ += dt;
        }
        // 0.9.0: FH3's clock for the volume after a gear change: armed by an upshift, started once the throttle is
        // above nothing again (its 0x1419792C0)
        if (ev.upshift) up_armed_ = true;
        if (up_armed_ && in.thr > 0) {
            up_armed_ = false;
            since_up_ = 0;
        } else {
            since_up_ += dt;
        }
        ev.reverse = in.gear_ratio < 0;
        since_cut_ = cut ? 0 : since_cut_ + dt;
        ev.cut     = cut;
        bool clutch_in = in.clutch > 0.05;
        ev.shifting    = clutch_in || since_shift_ < p.shift_window;
        if (ev.upshift && p.lift_upshift) up_lift_ = true;  // until the clutch is back out
        if (!clutch_in) up_lift_ = false;
        // 0.8.0: a shift is finished once the gear has changed and the clutch is back out
        if (shift_pending_ && !clutch_in) {
            shift_pending_ = false;
            since_done_    = 0;
        } else {
            since_done_ += dt;
        }
        // Throttle: through a clutch-in (a shift) or a fuel cut the game's throttle drops for a moment though the
        // driver's foot doesn't; keep the value from before, for at most hold_max.
        if (((clutch_in && !up_lift_) || cut) && held_ > 0.5 && hold_t_ < p.hold_max) {
            hold_t_ += dt;
        } else {
            hold_t_ = (clutch_in || cut) ? hold_t_ + dt : 0.0;
            held_   = in.thr;
        }
        double thr_target = hold_t_ > 0 && hold_t_ <= p.hold_max && !up_lift_ ? held_ : in.thr;
        double tau = since_shift_ < p.shift_window ? p.shift_rpm_tau : p.rpm_tau;
        if (p.free_rpm_tau > 0 && (clutch_in || in.gear == 0)) tau = std::fmin(tau, p.free_rpm_tau);
        if (p.far_cents > 0 && tau > p.far_floor && in.rpm > 1 && cur_rpm_ > 1) {
            double away = std::fabs(1200 * std::log2(in.rpm / cur_rpm_));
            if (away > p.far_cents) {
                double q = p.far_cents / away;
                q *= q;
                tau = std::fmax(p.far_floor, tau * q * q);
            }
        }
        double thr_tau = p.thr_tau;
        // 0.9.0: the fuel cut passed on: the engine is on full engine braking for the cut, so the synth's throttle
        // shuts for it (FH2's 0.5 is only its mark), and throttle and revs keep up with the bounce
        if (p.cut_through && since_cut_ < p.cut_window) {
            if (cut) thr_target *= 1 - clamp01(p.cut_depth);
            thr_tau       = std::fmin(thr_tau, p.cut_thr_tau);
            tau           = std::fmin(tau, p.cut_rpm_tau);
            ev.accdec_tau = p.cut_accdec_tau;
        }
        ev.in_gear = !clutch_in && in.gear != 0 && !(since_cut_ < p.cut_window);
        cur_rpm_ += (in.rpm - cur_rpm_) * (1 - std::exp(-dt / tau));
        if (p.thr_direct) cur_thr_ = thr_target;
        else cur_thr_ += (thr_target - cur_thr_) * (1 - std::exp(-dt / thr_tau));
        // Limiter: fade in while fuel cuts keep coming, out once they stop.
        double target = since_cut_ < p.cut_window ? 1.0 : 0.0;
        double stepv  = blend > 1e-3 ? dt / blend : 1.0;
        limiter_ += target > limiter_ ? std::fmin(stepv, target - limiter_) : -std::fmin(stepv, limiter_ - target);
        ev.limiter = limiter_;
        rpm = cur_rpm_ * p.rpm_scalar;
        thr = cur_thr_;
        // P4: boost eases like the throttle and is held with it through a shift or a fuel cut
        if (!(hold_t_ > 0 && hold_t_ <= p.hold_max)) held_boost_ = in.boost;
        double boost_target = hold_t_ > 0 && hold_t_ <= p.hold_max ? held_boost_ : in.boost;
        cur_boost_ += (boost_target - cur_boost_) * (1 - std::exp(-dt / p.thr_tau));
        boost_ = cur_boost_;
        // P4: throttle edges over the last edge_window (raw throttle; a fuel cut's 0.5 counts as the foot staying down)
        double t = cut ? 1.0 : in.thr;
        int keep = (int)std::ceil(p.edge_window / dt) + 1;
        hist_[hn_ % kHist] = t;
        ++hn_;
        double mx = t, mn = t;
        for (int k = 1; k < keep && k < kHist && k < hn_; k++) {
            double v = hist_[(hn_ - 1 - k) % kHist];
            mx = std::fmax(mx, v);
            mn = std::fmin(mn, v);
        }
        since_bf_ += dt;
        since_stab_ += dt;
        ev.off_throttle = t <= p.lift_to;
        // 0.9.0: FH6's overrun event plays from 2,000 rpm with the throttle at 0.15 or less
        ev.overrun    = t <= 0.15 && cur_rpm_ >= 2000 && !ev.shifting;
        ev.thr_recent = t;
        for (int k = 1, m = (int)std::ceil(0.4 / dt) + 1; k < m && k < kHist && k < hn_; k++)
            ev.thr_recent = std::fmax(ev.thr_recent, hist_[(hn_ - 1 - k) % kHist]);
        // 0.8.0: the game's own backfire events (a count that goes up), when asked for
        bool game_bf = in.backfires >= 0 && game_bf_ >= 0 && in.backfires != game_bf_;
        if (in.backfires >= 0) game_bf_ = in.backfires;
        if (p.backfire_source == 1) {
            if (game_bf && since_bf_ >= 0.06) {
                ev.backfire = true;
                ev.pop_only = true;
                since_bf_   = 0;
            }
        } else if (t <= p.lift_to && mx >= p.lift_from && in.clutch < 0.5 && limiter_ == 0 && rpm >= p.backfire_min_rpm &&
                   since_bf_ >= p.backfire_gap) {
            ev.backfire = true;
            since_bf_   = 0;
        }
        // 0.8.0: the blow-off valve: the throttle closing with boost built up (a shift's lift too). Boost drops with
        // the throttle, so what counts is its peak over the last moments.
        boost_peak_ = std::fmax(in.boost, boost_peak_ * std::exp(-dt / p.bov_boost_tau));
        since_bov_ += dt;
        if (t <= p.stab_from && mx >= p.lift_from && boost_peak_ >= p.bov_min_boost && since_bov_ >= p.bov_gap) {
            ev.bov      = clamp01(0.4 + 0.6 * boost_peak_);
            ev.bov_boost = boost_peak_;
            since_bov_  = 0;
            boost_peak_ = 0;
        }
        // not the throttle coming back after a shift (it goes 0 -> 1 within a tenth of a second every upshift)
        if (t >= p.stab_to && mn <= p.stab_from && since_stab_ >= p.stab_gap && !ev.shifting && rpm >= p.tbody_min_rpm) {
            ev.throttle_stab = true;
            since_stab_      = 0;
        }
    }
    double boost() const { return boost_; }
    // 0.8.0: ms since the last shift finished (very large before the first)
    double since_shift_done_ms() const { return since_done_ * 1000.0; }
    double since_upshift_ms() const { return since_up_ * 1000.0; }  // since the throttle came back after an upshift

private:
    bool started_ = false;
    bool up_lift_ = false;  // in an upshift's clutch-in, with Shaping::lift_upshift
    double cur_rpm_ = 0, cur_thr_ = 0, held_ = 0, hold_t_ = 0, limiter_ = 0;
    double since_shift_ = 1e9, since_cut_ = 1e9;
    int gear_ = 0;
    // P4
    static constexpr int kHist = 64;
    double hist_[kHist] = {};
    int hn_ = 0;
    double held_boost_ = 0, cur_boost_ = 0, boost_ = 0, since_bf_ = 1e9, since_stab_ = 1e9;
    // 0.8.0
    double life_ = 0, since_done_ = 1e9, boost_peak_ = 0, since_bov_ = 1e9;
    bool shift_pending_ = false, up_armed_ = false;
    double since_up_ = 1e9;
    int game_bf_ = -1;
};

// ---- FH6's own mix (SynthWrapper 0.9) -----------------------------------------------------------------------
// What FH6's car event does to each part's volume, on top of the part's own set. Read from the event bank FH6 ships
// (media\audio\fmodbanks\GS_ModularCar.bank, the player's car's events): each part's fixed level, its level by the
// part's upgrade, by the camera, and by the throttle, the revs, boost and engine braking. Values in dB.
//
// Taken as read, not known: a curve between two points is bent by a "shape" number whose formula isn't published.
// Here it is a power curve, 1 + 3 * |shape|: FMOD's usual crossfade shape (0.255) comes out near equal power, as it
// should. Negative: most of the change comes early; positive: late. Volumes are eased in dB.
namespace mix {

inline double lin(double db) { return std::pow(10.0, db / 20.0); }

inline double bend(double t, double shape) {
    t = clamp01(t);
    double p = 1 + 3 * std::fabs(shape);
    return shape < 0 ? 1 - std::pow(1 - t, p) : shape > 0 ? std::pow(t, p) : t;
}

// y0 at x0 to y1 at x1, held outside
inline double ramp(double x, double x0, double y0, double x1, double y1, double shape = 0) {
    return y0 + (y1 - y0) * bend((x - x0) / (x1 - x0), shape);
}

inline int level03(int level) { return level < 0 ? 0 : level > 3 ? 3 : level; }
// FH6's View: 0 another camera, 1 the bonnet or bumper, 2 the cockpit, 3 the chase cameras. Not known: chase.
inline int view03(int view) { return view < 0 || view > 3 ? 3 : view; }

// The engine's side of the car (the Engine and Intake sets, the turbo, the superchargers, the blow-off valves):
// a little quieter off the throttle.
inline double engine_db(double thr) { return ramp(thr, 0, -2, 1, 1, 0.682); }

// The Exhaust set: louder on engine braking and at idle. idle_nrpm: (revs - idle) / (redline - idle).
inline double exhaust_db(double neg_torque, double idle_nrpm) {
    return ramp(neg_torque, -0.9995, 3, 0, 0) + ramp(idle_nrpm, 0, 6, 0.0996, 0, -0.562);
}

// The whole car: a little louder low down.
inline double master_db(double rpm) { return ramp(rpm, 1500, 3, 8000, 0, -1.0); }

// The turbo's whistle: by the turbo's level (1 to 3; FH6 has no 0), and all but gone off the throttle.
inline double turbo_db(int level, double thr) {
    static const double by_level[4] = {-18, -18, -15, -12};
    return by_level[level03(level)] + ramp(thr, 0, -42, 1, 0, -1.0);
}

// A positive-displacement supercharger.
inline double dsc_db(int level, int view) {
    static const double by_view[4] = {-6, -6, -12, -12};
    return -1 + (level03(level) - 3) + by_view[view03(view)];
}

// A centrifugal one: it fades as the boost tops out.
inline double csc_db(int level, int view, double boost) {
    static const double by_view[4] = {-6, -6, -12, -6};
    return (level03(level) - 3) + by_view[view03(view)] + ramp(boost, 0.6991, 0, 1, -15, 0.387);
}

// A blow-off valve (the turbo's, or a centrifugal supercharger's).
inline double bov_db(bool centrifugal, int level, int view) {
    static const double by_level[4] = {-9, -9, 0, 3};
    static const double turbo_view[4] = {0, 0, -10, 0}, csc_view[4] = {-3, -3, -9, -3};
    return -12 + by_level[level03(level)] + (centrifugal ? csc_view : turbo_view)[view03(view)];
}

// The gearbox's whine: by the gearbox's level, and louder from inside.
inline double trans_db(int level, int view) {
    static const double by_level[4] = {-14, -14, -9.992, -3};
    static const double by_view[4]  = {2, 6, 8, 2};
    return by_level[level03(level)] + by_view[view03(view)];
}

// A backfire: by the exhaust's level, and louder in the cockpit.
inline double backfire_db(int exhaust_level, int view) { return level03(exhaust_level) - 1 + (view == 2 ? 3 : 0); }

// The gear lever's outside sound (FH6 plays the lever in the cockpit only; this one is all but lost under the engine).
inline double lever_out_db(double nrpm) { return -9 + ramp(nrpm, 0, -12, 1, -20); }

// An upshift (FH6's gear change event, on arriving in a gear by an upshift): the car's gear crack and one of its
// backfire sounds together, lost below 3,000 rpm and off the throttle, a little louder in the cockpit.
inline double shift_db(double rpm, double thr, int view) {
    return -9 + ramp(rpm, 3000, -42, 5000, 0, -0.338) + ramp(thr, 0, -42, 1, 0) + (view == 2 ? 3 : 0);
}
// ... the backfire of the two: louder, and lower by four semitones unless the gearbox is a race one.
inline double shift_backfire_db(int trans_level) { return trans_level >= 3 ? 10 : 6; }
inline double shift_backfire_semitones(int trans_level) { return trans_level >= 3 ? 0 : -4; }

// The overrun (FH6's event for it, from 2,000 rpm with the throttle shut and no backfire going): the car's backfire
// sounds as a run of pops, louder and higher the higher the revs, and by the exhaust's level louder and less
// muffled. FH6 lines six pops up every fifth of a second and plays each by chance: one in ten, more with a sport
// turbo, all of them with a race one.
inline double overrun_db(double rpm, int exhaust_level) {
    static const double by_level[4] = {-11, -7.3361, -3.668, 0};  // the event's own (-1 to 0) and its track's (-10 to 0)
    return ramp(rpm, 1500, -15, 6000, -1, -0.342) + by_level[level03(exhaust_level)];
}
inline double overrun_semitones(double rpm) { return ramp(rpm, 1500, -7, 6000, 0); }
inline double overrun_bright_db(int exhaust_level) {  // what is left of a pop above 400 Hz
    static const double by_level[4] = {-27, -20, -13, -6};
    return by_level[level03(exhaust_level)];
}
inline double overrun_chance(int turbo_level) {
    static const double by_level[4] = {0.1, 0.1, 0.55, 1.0};
    return by_level[level03(turbo_level)];
}
inline double semitones(double st) { return std::pow(2.0, st / 12.0); }

// ---- a car that isn't the player's ----
// FH6 has a second set of events for it in the same bank (wrapper 04506297, engine 9cbab2ad, exhaust 13a529b4), and
// its parts sit at other levels: no lift at idle, on engine braking, low down or off the throttle; the turbo by its
// level far louder than on the player's car, fading as the boost tops out; a supercharger and the gearbox's whine at
// one camera's level; backfires 7 dB up; on an upshift the gear crack alone, all but lost; the gear lever's outside
// sound at -9 dB. No cam lope and no compressor on the exhaust. Its master bus also turns the whole car down by how
// fast and how far off it is and filters it by direction: that is FH6's way of placing the car, which FH2's own
// event does for itself, so none of it is here.
inline double other_turbo_db(int level, double thr, double boost) {
    static const double by_level[4] = {-3, -1, 1, 3};
    return by_level[level03(level)] + ramp(thr, 0, -42, 1, 0, -1.0) + ramp(boost, 0.6991, 0, 1, -15, 0.387);
}
inline double other_dsc_db(int level) { return -1 + (level03(level) - 3) - 12; }
inline double other_csc_db(int level) { return (level03(level) - 3) - 6; }
inline double other_bov_db(bool centrifugal, int level) {
    static const double by_level[4] = {-3, -1, 1, 3};
    return -12 + (centrifugal ? (level03(level) - 3) - 6 : by_level[level03(level)]);
}
inline double other_trans_db() { return -6; }
inline double other_backfire_db(int exhaust_level) { return 7 + level03(exhaust_level) - 1; }
inline double other_lever_db() { return -9; }
// its gear change event (5b5b5740): the gear crack alone, -27 dB at its loudest
inline double other_shift_db(double rpm, double thr) {
    return ramp(rpm, 3000, -42, 5000, -27, -0.338) + ramp(thr, 0, -42, 1, 0);
}

// The cam lope: FH6's tremolo on the Exhaust set, with a race camshaft (CamshaftUpgradeLevel 3) under 1,500 rpm. An
// FMOD tremolo at 30 % wet: by the bank's curve 1.93 cycles a second up to 1,200 rpm, rising to 4 at 1,500 (played
// here at the rate FH6 was recorded at, kLopeRate below); full depth up to 1,300 rpm and none from 1,500; the
// effect's input 2 dB up to 1,300 rpm and as it is from 1,500. So at idle the exhaust sits 0.65 dB up and drops to
// 0.7 of itself for a moment about twice a second.
// Taken as read, not known: the wet level as a straight crossfade with the dry sound, the input gain on the wet
// side only, and the depth's fall between 1,300 and 1,500 rpm as an S curve.
struct Lope {
    double wet = 0;       // how much of the sound goes through the tremolo (0: no lope)
    double hz = 1.9333;   // the tremolo's rate
    double depth = 0;     // how far it turns its input down
    double in = 1;        // the gain into it
};
// FH6 itself, recorded (2026-12-06, an Integra Type R with a race camshaft): the lope beats 2.19 to 2.20 times a
// second at idle and all the way down a fall from 1,130 rpm, not the 1.93 the bank's curve gives. The tremolo's rate
// has a random modulator of 20 on it, of the kind that rolls once when the event starts, which is the likely reason.
// One roll is taken here for every start: the recording's. (The dip measured the same as this model's in depth, 3 to
// 4 dB in the whole sound, and in width once the rate is right.)
const double kLopeRate = 2.195 / 1.9333;
inline Lope lope(int cam_level, double rpm) {
    Lope l;
    if (cam_level < 3 || rpm >= 1500) return l;
    double t = clamp01((rpm - 1300) / 200.0);
    l.wet   = 0.3;
    l.hz    = kLopeRate * ramp(rpm, 1200, 1.9333, 1500, 4.0);
    l.depth = 1 - t * t * (3 - 2 * t);
    l.in    = lin(ramp(rpm, 1300, 2, 1500, 0));
    return l;
}
// The tremolo's level (0 to 1) at phase p (0 to 1) of its cycle, with FH6's numbers: shape 0.52 (between a triangle
// and a sine), skew -0.4, duty 0.84 (the part of the cycle it is on), flatness 0.24. FMOD doesn't publish the
// formulas. Here: a rise, the level held, a fall, silence held; the two slopes together take (1 - flatness) of
// twice the shorter of the on and off times, the rise (1 + skew) / 2 of that; the cycle's mean is the duty.
const double kLopeUp = (1 - 0.24) * 2 * (1 - 0.84) * (1 - 0.4) / 2;  // the rise's share of the cycle
inline double tremolo_level(double p) {
    const double shape = 0.52, duty = 0.84, slopes = (1 - 0.24) * 2 * (1 - duty);
    const double up = kLopeUp, dn = slopes - up, on = duty - slopes / 2;
    double x;
    if (p < up) x = p / up;
    else if (p < up + on) return 1;
    else if (p < up + on + dn) x = 1 - (p - up - on) / dn;
    else return 0;
    return x + shape * ((1 - std::cos(3.14159265358979323846 * x)) / 2 - x);
}
// The gain on the exhaust with the tremolo at this level.
inline double lope_gain(double wet, double in, double depth, double level) {
    return 1 - wet + wet * in * (1 - depth * (1 - level));
}
// SynthWrapper's own, not in FH6's bank: how much of the lope is left with the throttle open this far. All of it up
// to throttle 0.03, none from 0.10 (where FH3's synth has its off-throttle sound out). FH6's tremolo goes by the
// revs alone, so on a slow rise from idle on a light throttle it carries on to 1,500 rpm, quickening: seven dips in
// three seconds, heard as a wobble (2026-12-06). The game's throttle is 0 at idle.
inline double lope_throttle(double thr) { return 1 - clamp01((thr - 0.03) / 0.07); }
// SynthWrapper's own (Tune::blend): the gain that brings the sum of the acc and dec emitters to the level of the two
// apart, from one engine cycle's energies (each emitter group's and their sum's). No more than 6 dB either way, and
// nothing when one of the two is 60 dB under the other (then it plays alone, to the bit).
inline double blend_gain(double acc, double dec, double sum) {
    if (!(sum > 0) || !(acc > 1e-6 * dec) || !(dec > 1e-6 * acc)) return 1;
    double g = std::sqrt((acc + dec) / sum);
    return g < 0.5 ? 0.5 : g > 2 ? 2 : g;
}
// SynthWrapper's own (Tune::even): the same for one emitter's own sources, from one engine cycle's energies: its two
// loops', its granular's and their sum's. No more than 6 dB either way, and nothing when one source plays alone
// (the others 60 dB under it): then it plays to the bit.
inline double even_gain(double loop0, double loop1, double gran, double sum) {
    double parts = loop0 + loop1 + gran, top = std::fmax(loop0, std::fmax(loop1, gran));
    if (!(sum > 0) || !(parts - top > 1e-6 * top)) return 1;
    double g = std::sqrt(parts / sum);
    return g < 0.5 ? 0.5 : g > 2 ? 2 : g;
}

}  // namespace mix

// One block's inputs for the mix.
struct MixIn {
    int view = 3;          // FH6's View (mix::view03)
    double rpm = 0, thr = 0, boost = 0;
    double nrpm = 0;       // revs / redline
    double idle_nrpm = 1;  // (revs - idle) / (redline - idle)
    double neg_torque = 0; // the game's NegTorque, eased (-1 = full engine braking)
    int exhaust_level = 0, turbo_level = 1, super_level = 0, trans_level = 0;
    double shift_thr = -1; // the throttle an upshift counts with (Events::thr_recent); < 0: thr
    int overrun_turbo = 0; // the turbo's level for the overrun's pops: 0 none or stock
    int cam_level = 0;     // the camshaft's level, for the cam lope (FH2: the Engine group's own level)
    int lope_rule = 1;     // the cam lope: 1 = it leaves as the throttle opens (mix::lope_throttle); 2 = by the revs
                           // alone, as FH6's bank has it
    bool other = false;    // a car that isn't the player's: FH6's events for one (mix::other_*)
};

// One block's gains (linear), every part's: 1 everywhere is SynthWrapper 0.8's mix.
struct Mix {
    double master = 1;                  // everything
    double engine = 1, exhaust = 1;     // the Engine and Intake sets; the Exhaust set
    double merged = 1;                  // an Engine set with the exhaust recorded into it: half of each, in dB
    double turbo = 1, dsc = 1, csc = 1, trans = 1, bov = 1, cbov = 1;
    double backfire = 1, lever_out = 1;
    // an upshift: the gear crack's level, and the backfire that goes with it (0: none, as before 0.9) and its pitch
    double crack = 1, bang = 0, bang_pitch = 1;
    // the overrun's pops: their level (0: none), pitch, what is left above 400 Hz, and each one's chance
    double overrun = 0, overrun_pitch = 1, overrun_bright = 1, overrun_chance = 0;
    mix::Lope lope;                     // the cam lope on the Exhaust set (wet 0: none)
    // A car that isn't the player's. The engine, the exhaust and the whole car stay as their sets have them; the
    // overrun's pops are the player's car's (FH6's two events for them are the same).
    static Mix of_other(const MixIn& in) {
        using namespace mix;
        Mix m;
        m.turbo     = lin(other_turbo_db(in.turbo_level, in.thr, in.boost));
        m.dsc       = lin(other_dsc_db(in.super_level));
        m.csc       = lin(other_csc_db(in.super_level));
        m.bov       = lin(other_bov_db(false, in.turbo_level));
        m.cbov      = lin(other_bov_db(true, in.super_level));
        m.trans     = lin(other_trans_db());
        m.backfire  = lin(other_backfire_db(in.exhaust_level));
        m.lever_out = lin(other_lever_db());
        m.crack     = lin(other_shift_db(in.rpm, in.shift_thr < 0 ? in.thr : in.shift_thr));
        m.overrun        = lin(overrun_db(in.rpm, in.exhaust_level));
        m.overrun_pitch  = semitones(overrun_semitones(in.rpm));
        m.overrun_bright = lin(overrun_bright_db(in.exhaust_level));
        m.overrun_chance = mix::overrun_chance(in.overrun_turbo);
        return m;
    }
    // Part of the way (t, 0 to 1) from this mix to another, for the moment a car changes hands: every gain goes
    // straight across; the cam lope fades out or in at its own rate and depth.
    void toward(const Mix& o, double t) {
        auto go = [t](double& a, double b) { a += (b - a) * t; };
        go(master, o.master), go(engine, o.engine), go(exhaust, o.exhaust), go(merged, o.merged);
        go(turbo, o.turbo), go(dsc, o.dsc), go(csc, o.csc), go(trans, o.trans), go(bov, o.bov), go(cbov, o.cbov);
        go(backfire, o.backfire), go(lever_out, o.lever_out);
        go(crack, o.crack), go(bang, o.bang), go(bang_pitch, o.bang_pitch);
        go(overrun, o.overrun), go(overrun_pitch, o.overrun_pitch), go(overrun_bright, o.overrun_bright);
        go(overrun_chance, o.overrun_chance);
        if (lope.wet > 0 && !(o.lope.wet > 0)) lope.wet *= 1 - t;
        else if (o.lope.wet > 0 && !(lope.wet > 0)) lope = o.lope, lope.wet *= t;
        else go(lope.wet, o.lope.wet);
    }
    static Mix of(const MixIn& in) {
        using namespace mix;
        if (in.other) return of_other(in);
        Mix m;
        double e = engine_db(in.thr), x = exhaust_db(in.neg_torque, in.idle_nrpm);
        m.master    = lin(master_db(in.rpm));
        m.engine    = lin(e);
        m.exhaust   = lin(x);
        m.merged    = lin(0.5 * (e + x));
        m.turbo     = lin(e + turbo_db(in.turbo_level, in.thr));
        m.dsc       = lin(e + dsc_db(in.super_level, in.view));
        m.csc       = lin(e + csc_db(in.super_level, in.view, in.boost));
        m.bov       = lin(e + bov_db(false, in.turbo_level, in.view));
        m.cbov      = lin(e + bov_db(true, in.super_level, in.view));
        m.trans     = lin(trans_db(in.trans_level, in.view));
        m.backfire  = lin(backfire_db(in.exhaust_level, in.view));
        m.lever_out = lin(lever_out_db(in.nrpm));
        double sh   = shift_db(in.rpm, in.shift_thr < 0 ? in.thr : in.shift_thr, in.view);
        m.crack     = lin(sh);
        m.bang      = lin(sh + shift_backfire_db(in.trans_level));
        m.bang_pitch = semitones(shift_backfire_semitones(in.trans_level));
        m.overrun        = lin(overrun_db(in.rpm, in.exhaust_level));
        m.overrun_pitch  = semitones(overrun_semitones(in.rpm));
        m.overrun_bright = lin(overrun_bright_db(in.exhaust_level));
        m.overrun_chance = mix::overrun_chance(in.overrun_turbo);
        m.lope           = mix::lope(in.cam_level, in.rpm);
        if (in.lope_rule != 2) m.lope.wet *= mix::lope_throttle(in.thr);
        return m;
    }
    // Cinematic mode (SynthWrapper's own, not FH6's): what a film turns up next to the engine. a = the strength
    // (1 = as designed): backfires +5 dB, the upshift's bang and the overrun's pops +4 dB (and half as many pops
    // again), the gear crack, the turbo, a supercharger and the blow-off valve +3 dB.
    void cinema(double a) {
        using namespace mix;
        if (a <= 0) return;
        backfire *= lin(5 * a);
        bang *= lin(4 * a);
        overrun *= lin(4 * a);
        overrun_chance = std::fmin(1.0, overrun_chance * (1 + 0.5 * a));
        crack *= lin(3 * a);
        turbo *= lin(3 * a), dsc *= lin(3 * a), csc *= lin(3 * a);
        bov *= lin(3 * a), cbov *= lin(3 * a);
    }
};

// What the mix needs that the game doesn't give as it is: the engine's idle (the lowest revs seen with the engine
// running, starting from the lowest the car's sound was recorded at) and engine braking, eased, and not counted
// while the rev limiter cuts the fuel (FH2 reports full engine braking for each cut).
struct MixFollow {
    double idle = 0, neg = 0;
    bool started = false;
    void step(double rpm, double neg_torque, bool limiter, double redline, double lowest, double dt) {
        if (!started) {
            idle    = std::fmin(lowest > 0 ? lowest : 0.15 * redline, 0.3 * redline);
            first_  = idle;
            neg     = limiter ? 0 : neg_torque;
            started = true;
        }
        if (rpm > 300 && rpm < idle) idle = rpm;
        else if (rpm > idle) idle += (std::fmin(rpm, first_) - idle) * (1 - std::exp(-dt / 20.0));  // forget a stray low one
        if (!limiter) neg += (neg_torque - neg) * (1 - std::exp(-dt / 0.1));
    }
    double idle_nrpm(double rpm, double redline) const {
        return redline > idle + 1 ? clamp01((rpm - idle) / (redline - idle)) : 1;
    }

private:
    double first_ = 0;
};

// FH6's compressor on the exhaust (-15.5 dB, 4:1, 0.1 ms attack, 10 ms release). Its key is the rev limiter's sounds
// (which FH6 doesn't play themselves on the player's car) and the backfires, 10 dB up: a pop pushes the exhaust
// down for its length. With times that short it rides the key's own waveform: on the limiter the exhaust loses
// about half a dB on average, in dips of a few dB.
struct Ducker {
    double threshold_db = -15.5, ratio = 4, attack_s = 0.0001, release_s = 0.010;
    double red = 0;  // the reduction now, dB
    // key: the side chain's sample (+-1 scale); depth: 1 = FH6's. Returns the gain for this sample.
    double step(double key, double depth) {
        double a = std::fabs(key), want = 0;
        if (a > 0.16788) want = (20 * std::log10(a) - threshold_db) * (1 - 1 / ratio);  // 0.16788: -15.5 dB
        if (want == 0 && red < 1e-3) {
            red = 0;
            return 1;
        }
        red += (want - red) * (want > red ? ka_ : kr_);
        return std::pow(10.0, -red * depth / 20.0);
    }

private:
    double ka_ = 1 - std::exp(-1 / (0.0001 * kRate)), kr_ = 1 - std::exp(-1 / (0.010 * kRate));
};

// ---- voice (per sample) -------------------------------------------------------------------------------------

// Catmull-Rom. A loop wraps round; a sweep doesn't (its ends hold the lowest and highest grains, not each other)
inline double read_cubic(const std::vector<float>& x, double pos, bool wrap = true) {
    long long n = (long long)x.size();
    double fi = std::floor(pos);
    double f = pos - fi;
    long long i = (long long)fi;
    auto at = [&](long long j) {
        if (wrap) { j %= n; if (j < 0) j += n; } else j = j < 0 ? 0 : j >= n ? n - 1 : j;
        return (double)x[(size_t)j];
    };
    double xm1 = at(i - 1), x0 = at(i), x1 = at(i + 1), x2 = at(i + 2);
    return x0 + 0.5 * f * (x1 - xm1 + f * (2 * xm1 - 5 * x0 + 4 * x1 - x2 + f * (3 * (x0 - x1) + x2 - xm1)));
}

struct Walk {  // the granular hold walk's random steps (same generator as the offline check in proto\p2_compare.py)
    uint64_t x;
    int step() {  // -1, 0 or +1
        x = x * 6364136223846793005ULL + 1442695040888963407ULL;
        return (int)((x >> 33) % 3) - 1;
    }
};

class Voice {
public:
    Tune tune;
    double gain = 1.0;  // extra gain on top of the set's own (the ini's)
    double shot_gain = -1;  // 0.8.0: the one-shots' own gain, apart from the set's; < 0 = they follow `gain`
    double crack_gain = 1.0, limiter_gain = 1.0;  // the one-shots' levels (on top of gain)
    double duck_len = 0;  // 0.9.0, Tune::gear 1: how long a gear crack lasts (samples), for a voice that doesn't play it
    double backfire_gain = 1.0, tbody_gain = 1.0;  // P4
    double backfire_more = 0.6;  // P4: chance of each follow-up pop after a backfire (up to 2 more, while off throttle)
    double limiter_duck = 0.0;  // how far the synth fades out under the limiter bounces (0 = not at all, the default; 1 = fully)
    // 0.9.0: FH6's rev limiter (Ducker). The voice with the one-shots makes the key (the limiter's sounds and the
    // backfires); the voice that holds the exhaust is pushed down by it.
    double limiter_heard = 1.0;      // the limiter's own sounds: 1 heard, 0 only the key (FH6's player's car)
    double duck_depth = 0.0;         // how far the key pushes this voice's set down: 0 not at all, 1 FH6's
    const float* duck_key = nullptr; // the key, a sample each (+-1 scale), when another voice makes it; null: this one's
    float* key_out = nullptr;        // where this voice writes its key (the block's length), or null
    // 0.9.0: two more sounds of FH6's car event, both made of the car's backfire sounds (Mix has their numbers): the
    // bang that goes with an upshift, and the pops on the overrun. A gain of 0 plays none, as before 0.9.
    double crack_mix = 1.0;       // FH6's level for an upshift's gear crack, taken as the shift happens
    mix::Lope lope;               // FH6's cam lope on this voice's set (an Exhaust set); wet 0: none
    double bang_gain = 0.0, bang_pitch = 1.0;
    double overrun_gain = 0.0, overrun_pitch = 1.0;
    double overrun_bright = 1.0;  // what is left of a pop above 400 Hz (a quiet exhaust muffles them)
    double overrun_chance = 0.1;  // of each of the six pops FH6 lines up every fifth of a second

    // P3: this voice plays the car's one-shots (the Engine channel's does). null = none.
    void bind_oneshots(const Car* car) { shots_ = car; }

    // P3, once per block before render: shift and limiter events from the Shaper; rpm = the synth's rpm.
    void on_block(const Events& ev, double rpm) {
        lim_a_ = lim_b_;
        lim_b_ = ev.limiter;
        if (!set_) return;
        const GearCrack& gc = set_->crack;
        if (shots_ && !shots_->cracks.empty() && gc.on && rpm >= gc.min_rpm && (ev.upshift || (ev.downshift && gc.down_too))) {
            crack_idx_ = pick((int)shots_->cracks.size(), crack_idx_);
            crack_pos_ = 0;
            crack_off_ = -1;
            crack_lvl_ = crack_mix;
            ++cracks_played;
        }
        if (tune.gear == 1 && gc.on && rpm >= gc.min_rpm && (ev.upshift || (ev.downshift && gc.down_too))) {
            double len = shots_ && crack_idx_ >= 0 ? (double)shots_->cracks[(size_t)crack_idx_].size() : duck_len;
            if (len > 0) {
                duck_pos_ = 0;
                duck_ms_  = len / kRate * 1000.0;
            }
        }
        if (crack_idx_ >= 0 && !ev.shifting && crack_off_ < 0) crack_off_ = crack_pos_ / kRate * 1000.0;
        // P4: backfire pops and the throttle body
        if (shots_ && !shots_->backfires.empty()) {
            if (ev.backfire) {
                start_pop();
                pops_left_ = ev.pop_only ? 0 : 2;
                pop_wait_  = next_gap();
                ++backfires_played;
            }
            if (!ev.off_throttle) pops_left_ = 0;
            // 0.9.0: FH6's bang on an upshift, and its overrun: each run of pops at a level of its own, anywhere
            // down to 30 dB below (FH6's random volume on the event)
            if (bang_gain > 0 && ev.upshift) {
                start_extra(bang_pitch, bang_gain, 1.0);
                ++bangs_played;
            }
            bool on = overrun_gain > 0 && ev.overrun;
            if (on && !ovr_on_) {
                ovr_t_     = 0;
                ovr_i_     = 0;
                ovr_age_   = 0;
                ovr_level_ = mix::lin(-30.0 * rnd());
            }
            ovr_on_ = on;
        } else {
            ovr_on_ = false;
        }
        if (shots_ && !shots_->tbodies.empty() && ev.throttle_stab) {
            tb_idx_ = pick((int)shots_->tbodies.size(), -1);
            tb_pos_ = 0;
            tb_level_ = clamp01(rpm / redline_);  // 0.7.4: louder the higher the revs
            ++stabs_played;
        }
    }
    uint64_t cracks_played = 0, backfires_played = 0, stabs_played = 0;
    int grain_now(size_t emitter) const { return emitter < ems_.size() ? ems_[emitter].cur : -1; }  // for the offline check
    uint64_t bangs_played = 0, overrun_pops = 0;  // 0.9.0

    void bind(const Set* s, double redline) {
        set_ = s;
        redline_ = redline;
        phase_ = 0;
        cycle_ = INT64_MIN;
        bl_g0_ = bl_g1_ = 1;
        ems_.assign(s ? s->emitters.size() : 0, EmState());
        for (size_t i = 0; i < ems_.size(); i++) {
            ems_[i].walk.x = s->emitters[i].acc ? 1 : 2;
            for (double g : s->emitters[i].grain_rpm) ems_[i].fastest = std::fmax(ems_[i].fastest, g);
        }
        if (s) {
            buffer_ = s->get("RPMBufferZone", 0);
            min_rpm_ = s->get("MinRPM", 0);
            max_rpm_ = s->get("MaxRPM", 1e9);
            master_ = s->get("MasterVolume", 1);
            xfwidth_ = s->get("MaxXFadeRPMRange", 1e9);
            half_ = (int)std::fmin(std::fmax(s->get("GranularHoldWalkHalfLength", 2), 0), 1e6);
            exit_ = (int)std::fmin(std::fmax(s->get("GranularHoldExitThreshold", 4), 0), 1e6);
            gxf_ = std::fmax(s->get("GranuleXFade", 0.05), 1e-3);
            auto t = s->curves.find("Throttle");
            thr_curve_ = t == s->curves.end() ? nullptr : &t->second;
            auto r = s->curves.find("NormEngineRPM");
            rpm_curve_ = r == s->curves.end() ? nullptr : &r->second;
            auto b = s->curves.find("NormInductionPressure");
            boost_curve_ = b == s->curves.end() ? nullptr : &b->second;
            auto tr = s->curves.find("NormTransmissionRPM");
            trans_curve_ = tr == s->curves.end() ? nullptr : &tr->second;
            factor_ = s->get("ControlValueFactor", 1);
        }
    }

    // Renders n samples into out (overwrites). Control values ramp from a (at sample 0) towards b (reached at sample n).
    void render(float* out, int n, const Ctl& a, const Ctl& b) {
        if (!set_) { for (int j = 0; j < n; j++) out[j] = 0; return; }
        bool loops_on = a.share < 1 || b.share < 1, gran_on = a.share > 0 || b.share > 0;
        const bool game = tune.rules == 1;
        // 0.8.0: the gain may have moved since the last block (a slider): ramp to it
        double gain0 = last_gain_ < 0 ? gain : last_gain_;
        last_gain_   = gain;
        double sg1 = shot_gain < 0 ? gain : shot_gain, sg0 = last_shot_ < 0 ? sg1 : last_shot_;
        last_shot_ = sg1;
        bool own_nrpm = a.nrpm >= 0 && b.nrpm >= 0;
        for (int j = 0; j < n; j++) {
            double f = (double)j / n;
            double erpm = a.rpm + (b.rpm - a.rpm) * f;  // engine rpm
            double rpm  = erpm * factor_;              // the set's control value (P4)
            const double held = rpm < min_rpm_ ? min_rpm_ : rpm > max_rpm_ ? max_rpm_ : rpm;
            if (tune.idle == 1 && rpm < min_rpm_) rpm = std::fmax(rpm, min_rpm_ * kIdleFloor);  // the pitch follows
            else rpm = held;
            double thr = a.thr + (b.thr - a.thr) * f;
            double share = a.share + (b.share - a.share) * f;
            double acc = a.acc + (b.acc - a.acc) * f;
            double dec = a.dec < 0 || b.dec < 0 ? -1 : a.dec + (b.dec - a.dec) * f;
            phase_ += rpm / kCycleSamples;
            double fl = std::floor(phase_);
            long long cyc = (long long)fl;
            double frac = phase_ - fl;
            if (cyc != cycle_) {
                for (size_t e = 0; e < ems_.size(); e++) {
                    if (game) new_cycle_game(set_->emitters[e], ems_[e], rpm);
                    else new_cycle(set_->emitters[e], ems_[e], rpm);
                }
                cycle_ = cyc;
                bl_g0_ = bl_g1_;  // Tune::blend: the gain of the cycle about to play
                bl_g1_ = 1;
                const double wa = dec >= 0 ? acc : std::sqrt(acc), wd = dec >= 0 ? dec : std::sqrt(1 - acc);
                for (size_t e = 0; e < ems_.size(); e++) {  // Tune::even: each emitter's gain for this cycle
                    EmState& st = ems_[e];
                    st.g0 = st.g1;
                    st.g1 = 1;
                    // not on the limiter, like Tune::blend: its bounce plays as it comes
                    if (!game || tune.even != 1 || a.quick || b.quick || (set_->emitters[e].acc ? wa : wd) == 0) continue;
                    const Emitter& em = set_->emitters[e];
                    double se = share;
                    if (em.acc && buffer_ > 0 && !em.loops.empty() && gran_on)
                        se = std::fmin(se, clamp01((st.fastest - rpm) / buffer_));
                    const double cl = se < 1 && (loops_on || se < share) ? std::sqrt(1 - se) : 0, cg = se > 0 ? std::sqrt(se) : 0;
                    double p0 = 0, p1 = 0, pg = 0, ps = 0;
                    for (int k = 0; k < kBlendPoints; k++) {
                        double fr = (k + 0.5) / kBlendPoints, v[2] = {0, 0};
                        if (cl > 0) loop_pair(em, rpm, cyc, fr, v);
                        double l0 = v[0] * cl, l1 = v[1] * cl, g = cg > 0 ? grains_game(em, st, fr) * cg : 0;
                        p0 += l0 * l0, p1 += l1 * l1, pg += g * g, ps += (l0 + l1 + g) * (l0 + l1 + g);
                    }
                    st.g1 = mix::even_gain(p0, p1, pg, ps);
                }
                // not on the limiter: a fuel cut swaps the two inside one cycle, so the cycle measured is not the
                // one that plays, and the bounce is meant to be heard as it comes
                if (tune.blend == 1 && !a.quick && !b.quick && wa > 0 && wd > 0) {
                    double ea = 0, ed = 0, es = 0;
                    for (int k = 0; k < kBlendPoints; k++) {
                        double fr = (k + 0.5) / kBlendPoints, va = 0, vd = 0;
                        for (size_t e = 0; e < ems_.size(); e++) {
                            double v = emitter_value(e, rpm, share, cyc, fr, game, loops_on, gran_on);
                            if (tune.even == 1) v *= ems_[e].g1;
                            if (set_->emitters[e].acc) va += wa * v;
                            else vd += wd * v;
                        }
                        ea += va * va, ed += vd * vd, es += (va + vd) * (va + vd);
                    }
                    bl_g1_ = mix::blend_gain(ea, ed, es);
                }
            }
            double y = 0;
            for (size_t e = 0; e < ems_.size(); e++) {
                const Emitter& em = set_->emitters[e];
                double w = dec >= 0 ? (em.acc ? acc : dec) : em.acc ? std::sqrt(acc) : std::sqrt(1 - acc);
                if (w == 0) continue;
                double v = 0;
                if (game) {
                    double se = share;
                    if (em.acc && buffer_ > 0 && !em.loops.empty() && gran_on)
                        se = std::fmin(se, clamp01((ems_[e].fastest - rpm) / buffer_));
                    if (se < 1 && (loops_on || se < share)) v += loops(em, rpm, cyc, frac) * std::sqrt(1 - se);
                    if (se > 0) v += grains_game(em, ems_[e], frac) * std::sqrt(se);
                } else {
                    if (loops_on) v += loops(em, rpm, cyc, frac) * (1 - share);
                    if (gran_on) v += grains(em, ems_[e], frac) * share;
                }
                if (game && tune.even == 1) v *= ems_[e].g0 + (ems_[e].g1 - ems_[e].g0) * clamp01(frac / kBlendRamp);
                y += w * v;
            }
            if (tune.blend == 1) y *= bl_g0_ + (bl_g1_ - bl_g0_) * clamp01(frac / kBlendRamp);
            double g = master_ * (thr_curve_ ? thr_curve_->at(thr) : 1.0);
            if (rpm_curve_) g *= rpm_curve_->at(own_nrpm ? a.nrpm + (b.nrpm - a.nrpm) * f : clamp01(held / factor_ / redline_));
            if (boost_curve_) g *= boost_curve_->at(clamp01(a.boost + (b.boost - a.boost) * f));
            if (trans_curve_) g *= trans_curve_->at(clamp01(a.ntrans + (b.ntrans - a.ntrans) * f));
            g *= a.vol + (b.vol - a.vol) * f;
            if (duck_pos_ >= 0) {  // Tune::gear 1: the gear crack's envelope on the set
                double t = duck_pos_ / kRate * 1000.0;
                if (t >= duck_ms_ || tune.gear != 1) duck_pos_ = -1;
                else g *= crack_duck(set_->crack, t, duck_ms_), duck_pos_ += 1;
            }
            if (lope.wet > 0 || lw_ > 1e-4) {  // the cam lope: its numbers eased over 5 ms, its cycle run on
                lw_ += (lope.wet - lw_) * kLopeEase;
                ld_ += (lope.depth - ld_) * kLopeEase;
                li_ += (lope.in - li_) * kLopeEase;
                lope_ph_ += lope.hz / kRate;
                if (lope_ph_ >= 1) lope_ph_ -= 1;
                g *= mix::lope_gain(lw_, li_, ld_, mix::tremolo_level(lope_ph_));
            } else {
                lw_ = 0, lope_ph_ = mix::kLopeUp;  // the next one starts with the sound up
            }
            double lim = lim_a_ + (lim_b_ - lim_a_) * f;
            double gn  = gain0 + (gain - gain0) * f;
            double shots = oneshots(lim);  // and this sample's key
            if (key_out) key_out[j] = (float)(key_ / 32768.0);
            double sv = y * g * (1 - limiter_duck * lim);
            if (duck_depth > 0) sv *= duck_.step(duck_key ? duck_key[j] : key_ / 32768.0, duck_depth);
            if (shot_gain < 0) {
                double v = sv + shots;
                out[j]   = (float)(v * gn / 32768.0);
            } else {
                double v = sv * gn + shots * (sg0 + (sg1 - sg0) * f);
                out[j]   = (float)(v / 32768.0);
            }
        }
    }

private:
    struct EmState {
        int cur = -1, prev = -1;
        Walk walk{1};
        // rules 1
        int tail = 0, dir = 1;  // the grain a new one fades in from; the hold walk's direction
        bool hold = false;
        double fastest = 0;     // the revs of the sweep's fastest grain
        double g0 = 1, g1 = 1;  // Tune::even: the last cycle's gain and this one's
    };
    const Set* set_ = nullptr;
    double redline_ = 7500, phase_ = 0, min_rpm_ = 0, max_rpm_ = 1e9, master_ = 1, xfwidth_ = 1e9, gxf_ = 0.05;
    int half_ = 2, exit_ = 4;
    double buffer_ = 0;
    long long cycle_ = INT64_MIN;
    double bl_g0_ = 1, bl_g1_ = 1;  // Tune::blend: the last cycle's gain and this one's
    const Curve *thr_curve_ = nullptr, *rpm_curve_ = nullptr, *boost_curve_ = nullptr, *trans_curve_ = nullptr;
    double factor_ = 1;
    double last_gain_ = -1;  // 0.8.0
    double last_shot_ = -1;
    double key_ = 0;         // 0.9.0: this sample's key for the exhaust's compressor (16-bit scale)
    Ducker duck_;
    std::vector<EmState> ems_;
    // P4 one-shots
    int pop_idx_ = -1, tb_idx_ = -1, pops_left_ = 0;
    double tb_level_ = 1;  // 0.7.4: the playing throttle body's level (rpm / redline at its stab)
    size_t pop_pos_ = 0, tb_pos_ = 0;
    double pop_wait_ = 0;  // samples until the next follow-up pop

    void start_pop() {
        pop_idx_ = pick((int)shots_->backfires.size(), pop_idx_);
        pop_pos_ = 0;
    }
    // 0.9.0: the upshift's bang and the overrun's pops: backfire sounds at a pitch and level of their own
    struct Pop {
        const std::vector<float>* x = nullptr;
        double pos = 0, inc = 1, gain = 0, bright = 1, lp1 = 0, lp2 = 0;
    };
    static constexpr int kPops = 24;  // a race turbo's overrun is thirty pops a second, each half a second long
    Pop extra_[kPops];
    int extra_idx_ = -1;
    bool ovr_on_ = false;
    int ovr_t_ = 0, ovr_i_ = 0;  // where the overrun's fifth of a second has got to, and which pop comes next
    double ovr_age_ = 0, ovr_level_ = 1, crack_lvl_ = 1;
    uint64_t extra_rng_ = 6789;  // their own numbers: the other one-shots draw the same ones with or without them
    double rnd() {  // 0..1
        extra_rng_ = extra_rng_ * 6364136223846793005ULL + 1442695040888963407ULL;
        return (extra_rng_ >> 40) / 16777216.0;
    }
    void start_extra(double pitch, double gain, double bright) {
        Pop* p = &extra_[0];
        for (Pop& q : extra_) {  // a free one, else the one nearest its end
            if (!q.x) { p = &q; break; }
            if (q.pos / (double)q.x->size() > p->pos / (double)p->x->size()) p = &q;
        }
        int n = (int)shots_->backfires.size(), i = (int)(rnd() * n) % n;  // not the last one played
        extra_idx_ = n > 1 && i == extra_idx_ ? (i + 1) % n : i;
        *p         = Pop();
        p->x       = &shots_->backfires[(size_t)extra_idx_];
        p->inc     = pitch * mix::semitones(2.0 * rnd() - 1.0);  // FH6's random pitch on each: taken as a semitone either way
        p->gain    = gain;
        p->bright  = bright;
    }
    double next_gap() {  // 70-200 ms, random
        pick_rng_ = pick_rng_ * 6364136223846793005ULL + 1442695040888963407ULL;
        return (0.07 + 0.13 * ((pick_rng_ >> 40) / 16777216.0)) * kRate;
    }
    bool chance(double p) {
        pick_rng_ = pick_rng_ * 6364136223846793005ULL + 1442695040888963407ULL;
        return (pick_rng_ >> 40) / 16777216.0 < p;
    }
    // P3 one-shots
    const Car* shots_ = nullptr;
    double lim_a_ = 0, lim_b_ = 0;
    int crack_idx_ = -1, lim_idx_ = -1;
    size_t crack_pos_ = 0, lim_pos_ = 0;
    double crack_off_ = -1;  // ms into the crack when the shift ended (its release), -1 = not yet
    double duck_pos_ = -1, duck_ms_ = 0;  // Tune::gear 1: samples into the envelope on the set (-1: none), its length
    double lope_ph_ = mix::kLopeUp, lw_ = 0, ld_ = 0, li_ = 1;  // the cam lope: its phase, and its numbers eased
    const double kLopeEase = 1 - std::exp(-1 / (0.005 * kRate));
    uint64_t pick_rng_ = 12345;

    int pick(int n, int avoid) {  // a random one of n, not the last one played
        pick_rng_ = pick_rng_ * 6364136223846793005ULL + 1442695040888963407ULL;
        int i = (int)((pick_rng_ >> 33) % (uint64_t)n);
        if (n > 1 && i == avoid) i = (i + 1) % n;
        return i;
    }

    // FH6's GearCrack envelope, as read here: AttackAmplitude through attack + hold, then down to SustainAmplitude
    // over the decay, held while the shift lasts, then released to 0 (the release starts no earlier than the decay's
    // end). Times in ms. With the GTD's values (all amplitudes 1) the crack plays whole at Volume.
    double crack_env(double t) const {
        const GearCrack& g = set_->crack;
        if (tune.gear == 1) return g.volume;  // the crack whole: the envelope is the set's (crack_duck)
        double a = g.attack + g.hold, amp;
        if (t < a) amp = g.attack_amp;
        else if (t < a + g.decay) amp = g.attack_amp + (g.sustain_amp - g.attack_amp) * (t - a) / std::fmax(g.decay, 1e-3);
        else amp = g.sustain_amp;
        if (crack_off_ >= 0) {
            double rs = std::fmax(crack_off_, a + g.decay);
            if (t > rs) amp *= std::fmax(0.0, 1 - (t - rs) / std::fmax(g.release, 1e-3));
        }
        return amp * g.volume;
    }

    double oneshots(double lim) {
        key_ = 0;
        if (!shots_) return 0;
        double y = 0;
        if (crack_idx_ >= 0) {
            const auto& x = shots_->cracks[(size_t)crack_idx_];
            if (crack_pos_ >= x.size()) {
                crack_idx_ = -1;
            } else {
                double e = crack_env(crack_pos_ / kRate * 1000.0);
                y += x[crack_pos_++] * e * crack_gain * crack_lvl_;
                if (e <= 0 && crack_off_ >= 0) crack_idx_ = -1;
            }
        }
        if (pop_idx_ >= 0) {
            const auto& x = shots_->backfires[(size_t)pop_idx_];
            if (pop_pos_ < x.size()) {
                key_ += x[pop_pos_] * 3.1623;  // FH6's send to the exhaust's compressor, +10 dB
                y += x[pop_pos_++] * backfire_gain;
            } else {
                pop_idx_ = -1;
            }
        }
        if (pops_left_ > 0 && --pop_wait_ <= 0) {
            --pops_left_;
            if (chance(backfire_more)) start_pop();
            else pops_left_ = 0;
            pop_wait_ = next_gap();
        }
        if (ovr_on_) {
            // FH6's overrun event: six pops in a fifth of a second, round and round, each by chance, none while a
            // backfire plays; the event fades in over a tenth of a second
            static const int at[6] = {0, 1440, 2971, 4482, 5952, 7795};
            if (ovr_t_ == at[ovr_i_]) {
                ovr_i_ = (ovr_i_ + 1) % 6;
                if (pop_idx_ < 0 && rnd() < overrun_chance) {
                    start_extra(overrun_pitch, overrun_gain * ovr_level_ * std::fmin(1.0, ovr_age_ / 4800.0), overrun_bright);
                    ++overrun_pops;
                }
            }
            if (++ovr_t_ >= 9600) ovr_t_ = 0;
            ++ovr_age_;
        }
        for (Pop& p : extra_) {
            if (!p.x) continue;
            if (p.pos >= (double)p.x->size() - 1) {
                p.x = nullptr;
                continue;
            }
            double v = read_cubic(*p.x, p.pos, false);
            p.pos += p.inc;
            if (p.bright < 1) {  // FH6's three-band EQ on the overrun, as two bands: below 400 Hz kept, the rest turned down
                p.lp1 += 0.05102 * (v - p.lp1);
                p.lp2 += 0.05102 * (p.lp1 - p.lp2);
                v = p.lp2 + p.bright * (v - p.lp2);
            }
            y += v * p.gain;
        }
        if (tb_idx_ >= 0) {
            const auto& x = shots_->tbodies[(size_t)tb_idx_];
            if (tb_pos_ < x.size()) y += x[tb_pos_++] * tbody_gain * tb_level_;
            else tb_idx_ = -1;
        }
        if (lim > 0 && !shots_->limiters.empty()) {
            if (lim_idx_ < 0 || lim_pos_ >= shots_->limiters[(size_t)lim_idx_].size()) {
                lim_idx_ = pick((int)shots_->limiters.size(), lim_idx_);
                lim_pos_ = 0;
            }
            double v = shots_->limiters[(size_t)lim_idx_][lim_pos_++] * lim;
            key_ += v;
            y += v * limiter_gain * limiter_heard;
        } else {
            lim_idx_ = -1;
        }
        return y;
    }

    void new_cycle(const Emitter& em, EmState& st, double rpm) {
        const auto& g = em.grain_rpm;
        int top = em.top, target = 0;
        double best = std::fabs(g[0] - rpm);
        for (int i = 1; i <= top; i++) {
            double d = std::fabs(g[i] - rpm);
            if (d < best) { best = d; target = i; }
        }
        int cur;
        if (st.cur < 0 || std::abs(target - st.cur) > exit_) {
            cur = target;
        } else {
            cur = st.cur + st.walk.step();
            int lo = target - half_ < 0 ? 0 : target - half_;
            int hi = target + half_ > top ? top : target + half_;
            cur = cur < lo ? lo : cur > hi ? hi : cur;
        }
        cur = cur < 0 ? 0 : cur > top ? top : cur;  // whatever the manifest's numbers: a grain the sweep has
        st.prev = st.cur < 0 ? cur : st.cur;
        st.cur = cur;
    }

    // rules 1: FH3's choice of grain for a new cycle (its granular voice, 0x141976EB0 in FH3's exe)
    void new_cycle_game(const Emitter& em, EmState& st, double rpm) {
        const auto& g = em.grain_rpm;
        int cnt = (int)em.marks.size();  // FH3 keeps the target between grain 1 and the last but one
        int hi = std::min(em.top, cnt - 3), lo = hi >= 1 ? 1 : 0;
        if (hi < lo) hi = lo = std::max(0, em.top);
        // the grain whose revs, in whole rpm, are nearest; between two as near the slower, and of grains with the same
        // revs the one recorded last (FH3's table from revs to grain, 0x141973370)
        int target = lo, want = (int)rpm, brpm = (int)g[(size_t)lo], best = std::abs(brpm - want);
        for (int i = lo + 1; i <= hi; i++) {
            int r = (int)g[(size_t)i], d = std::abs(r - want);
            if (d < best || (d == best && r <= brpm)) { best = d; brpm = r; target = i; }
        }
        if (st.cur < 0) {
            st.cur = st.prev = st.tail = target;
            st.hold = false;
            return;
        }
        int old = st.cur, next = old + 1, cur = target;
        if (!st.hold) {
            if (target == old) {  // the same grain again: hold, and walk instead of repeating it
                st.dir  = next < cnt / 2 ? 1 : -1;
                st.hold = true;
                cur     = old + st.dir;
            }
        } else {
            int d = target - next;
            if (std::abs(d) > exit_) {
                st.hold = false;
            } else if (half_ > 0) {
                if (d > half_ || next < 2) st.dir = 1;
                else if (d < -half_ || next > cnt - 3) st.dir = -1;
                cur = old + st.dir;
            }
        }
        st.tail = next > em.top + 1 ? em.top + 1 : next;
        st.prev = old;
        st.cur  = cur < 0 ? 0 : cur > em.top ? em.top : cur;
    }

    // One emitter's sound at a point of the current cycle, before its acc/dec weight: what render() adds up, for
    // Tune::blend's look ahead.
    double emitter_value(size_t e, double rpm, double share, long long cyc, double frac, bool game, bool loops_on,
                         bool gran_on) const {
        const Emitter& em = set_->emitters[e];
        double v = 0;
        if (game) {
            double se = share;
            if (em.acc && buffer_ > 0 && !em.loops.empty() && gran_on)
                se = std::fmin(se, clamp01((ems_[e].fastest - rpm) / buffer_));
            if (se < 1 && (loops_on || se < share)) v += loops(em, rpm, cyc, frac) * std::sqrt(1 - se);
            if (se > 0) v += grains_game(em, ems_[e], frac) * std::sqrt(se);
        } else {
            if (loops_on) v += loops(em, rpm, cyc, frac) * (1 - share);
            if (gran_on) v += grains(em, ems_[e], frac) * share;
        }
        return v;
    }

    // The loops playing at these revs, each with its crossfade weight: the one recorded below the revs and the one
    // above (v[0] and v[1], 0 where there is none). loops() is their sum.
    void loop_pair(const Emitter& em, double rpm, long long cyc, double frac, double v[2]) const {
        const auto& L = em.loops;
        int nl = (int)L.size();
        if (nl == 1) {  // 0.8.0: one loop, played at the control value's pitch (it's read by engine-cycle phase)
            const Loop& l = L[0];
            v[0] = read_cubic(l.x, ((double)(cyc % l.cycles) + frac) * l.clen);
            return;
        }
        int i = 0;
        while (i < nl && L[i].rpm < rpm) ++i;  // numpy searchsorted (left)
        int k = i - 1;
        k = k < 0 ? 0 : k > nl - 2 ? nl - 2 : k;
        double lo = L[k].rpm, hi = L[k + 1].rpm;
        double t = clamp01((rpm - lo) / (hi - lo));
        if (xfwidth_ < hi - lo) t = clamp01((rpm - ((lo + hi) / 2 - xfwidth_ / 2)) / xfwidth_);
        if (rpm <= L[0].rpm) t = 0;
        if (rpm >= L[nl - 1].rpm) t = 1;
        double u = 1 - t;
        double g = 1 / std::sqrt(u * u + t * t + 2 * tune.rho * t * u);
        if (tune.rules == 1) {  // equal power
            u = std::sqrt(u), t = std::sqrt(t);
            g = 1;
        }
        if (u > 0) { const Loop& l = L[k]; v[0] = u * g * read_cubic(l.x, ((double)(cyc % l.cycles) + frac) * l.clen); }
        if (t > 0) { const Loop& l = L[k + 1]; v[1] = t * g * read_cubic(l.x, ((double)(cyc % l.cycles) + frac) * l.clen); }
    }

    double loops(const Emitter& em, double rpm, long long cyc, double frac) const {
        double v[2] = {0, 0}, y = 0;
        loop_pair(em, rpm, cyc, frac, v);
        y += v[0];
        y += v[1];
        return y;
    }

    double grains(const Emitter& em, const EmState& st, double frac) const {
        const auto& m = em.marks;
        size_t last = m.size() - 1;
        double gs = m[st.cur], gl = m[(size_t)st.cur + 1 > last ? last : st.cur + 1] - gs;
        double ps = m[st.prev], pl = m[(size_t)st.prev + 1 > last ? last : st.prev + 1] - ps;
        double main = read_cubic(em.sweep, gs + frac * gl, false);
        // the previous grain carries on past its end while the new one fades in: into the cycle recorded after it,
        // which every grain played has (Emitter::top)
        double tail = read_cubic(em.sweep, ps + (1 + frac) * pl, false);
        double fade = clamp01(frac / gxf_);
        return main * std::sqrt(fade) + tail * std::sqrt(1 - fade);
    }

    // rules 1: the new grain fades in linearly from the grain recorded after the last one, both at the cycle's phase
    double grains_game(const Emitter& em, const EmState& st, double frac) const {
        const auto& m = em.marks;
        size_t last = m.size() - 1;
        double gs = m[(size_t)st.cur], gl = m[(size_t)st.cur + 1 > last ? last : (size_t)st.cur + 1] - gs;
        double main = read_cubic(em.sweep, gs + frac * gl, false);
        double fade = clamp01(frac / gxf_);
        if (fade >= 1 || st.tail == st.cur) return main;
        size_t t = (size_t)st.tail > last ? last : (size_t)st.tail;
        double ts = m[t], tl = m[t + 1 > last ? last : t + 1] - ts;
        return main * fade + read_cubic(em.sweep, ts + frac * tl, false) * (1 - fade);
    }
};

// ---- sounds outside the grain sets (SynthWrapper 0.8) -------------------------------------------------------

// One-shots that don't belong to a Voice: blow-off valves, the gear lever. One starting while the last still plays
// fades that one out over 10 ms.
class Shots {
public:
    void play(const std::vector<float>* x, double amp) {
        if (!x || x->empty()) return;
        if (cur_.x) {
            old_      = cur_;
            old_fade_ = kFade;
        }
        cur_.x   = x;
        cur_.pos = 0;
        cur_.amp = amp;
        ++played;
    }
    // Adds what's playing to buf (n samples, +-1 scale). The gain is ramped from the last call's.
    void add(float* buf, int n, double gain) {
        double g0  = last_gain_ < 0 ? gain : last_gain_;
        last_gain_ = gain;
        if (!cur_.x && !old_.x) return;
        for (int j = 0; j < n; j++) {
            double y = 0;
            if (cur_.x) {
                if (cur_.pos < cur_.x->size()) y += (*cur_.x)[cur_.pos++] * cur_.amp;
                else cur_.x = nullptr;
            }
            if (old_.x) {
                if (old_.pos < old_.x->size() && old_fade_ > 0) y += (*old_.x)[old_.pos++] * old_.amp * ((double)old_fade_-- / kFade);
                else old_.x = nullptr;
            }
            buf[j] += (float)(y * (g0 + (gain - g0) * j / n) / 32768.0);
        }
    }
    uint64_t played = 0;

private:
    struct One {
        const std::vector<float>* x = nullptr;
        size_t pos = 0;
        double amp = 1;
    };
    static constexpr int kFade = 480;
    One cur_, old_;
    int old_fade_ = 0;
    double last_gain_ = -1;
};

// A looped tone that fades in and out over 50 ms: FH6's reverse tone (electric cars). The loop's end is crossfaded
// into its start over 20 ms.
class LoopTone {
public:
    void add(float* buf, int n, const std::vector<float>& x, bool on, double gain) {
        const size_t xf = 960, len = x.size();
        if (len < 4 * xf) return;
        if (!on && level_ <= 0) {
            pos_ = 0;
            return;
        }
        const double step = 1.0 / (0.05 * kRate);
        for (int j = 0; j < n; j++) {
            level_ += on ? std::fmin(step, 1 - level_) : -std::fmin(step, level_);
            double y = x[pos_];
            if (pos_ >= len - xf) {
                double t = (double)(pos_ - (len - xf)) / xf;
                y = y * (1 - t) + x[pos_ - (len - xf)] * t;
            }
            if (++pos_ >= len) pos_ = xf;
            buf[j] += (float)(y * level_ * gain / 32768.0);
        }
    }
    bool sounding() const { return level_ > 0; }

private:
    size_t pos_ = 0;
    double level_ = 0;
};

// ---- tunnel reverb (SynthWrapper 0.6) -----------------------------------------------------------------------
// FH2 and FH6 share their reverb templates (Reverb_Templates.xml is the same file in both games): a tunnel is
// 12_PGTunnel, 2.8 s decay, room -100 mB, reverb +1000 mB, wet up to 1.0. FH2's engine events already send to its
// tunnel bus (send return 19, level 0 -> 1 in a tunnel), but that bus comes back quietly. This is the synth car's own
// tunnel sound on top: early reflections off the walls, an 8-line feedback delay network for the tail (high
// frequencies dying faster), and a low shelf for the boom. The tunnel amount scales what goes IN, so the tail rings on
// after the car leaves.
struct TunnelParams {
    double decay_s   = 2.8;   // T60 of the tail (12_PGTunnel's DecayTimeSec)
    double gain      = 1.0;   // wet level (1 = about as loud as the dry engine at full tunnel)
    double bass_db   = 6.0;   // low shelf on the wet sound, below ~150 Hz
    double damp_hz   = 4500;  // high frequencies in the tail die away above about this
    double attack_s  = 0.25;  // how fast the tunnel amount follows the game going in ...
    double release_s = 0.6;   // ... and out
};

class TunnelVerb {
public:
    void setup(const TunnelParams& p) {
        p_ = p;
        static const int lens[kLines] = {1433, 1601, 1867, 2053, 2251, 2399, 2617, 2797};  // 30-58 ms, primes
        for (int i = 0; i < kLines; i++) {
            line_[i].assign((size_t)lens[i], 0.0f);
            pos_[i] = 0;
            fb_[i]  = std::pow(10.0, -3.0 * lens[i] / (p.decay_s * kRate));
            lp_[i]  = 0;
        }
        damp_ = std::exp(-2 * 3.14159265358979 * p.damp_hz / kRate);
        pre_.assign(kPre, 0.0f);
        ppos_ = 0;
        shelf(p.bass_db);
        x1_ = x2_ = y1_ = y2_ = 0;
        amt_ = 0;
    }

    // Adds the wet sound to buf (n samples); target = the game's tunnel send level (0..1) for this block.
    void set_gain(double g) { p_.gain = g; }  // 0.8.0: the wet level, while it runs
    // 0.9.0 (cinematic mode): the tail's length and the boom while it runs. Nothing is allocated and what is
    // ringing keeps ringing, so it may be called from the audio thread; it does nothing where nothing changed.
    void shape(double decay_s, double bass_db) {
        if (line_[0].empty() || (decay_s == p_.decay_s && bass_db == p_.bass_db)) return;
        if (decay_s != p_.decay_s)
            for (int i = 0; i < kLines; i++) fb_[i] = std::pow(10.0, -3.0 * (double)line_[i].size() / (decay_s * kRate));
        if (bass_db != p_.bass_db) shelf(bass_db);
        p_.decay_s = decay_s;
        p_.bass_db = bass_db;
    }
    void process(float* buf, int n, double target) {
        double ta = 1 - std::exp(-(double)n / kRate / (target > amt_ ? p_.attack_s : p_.release_s));
        double a0 = amt_;
        amt_ += (target - amt_) * ta;
        if (a0 == 0 && amt_ < 1e-6 && quiet_ > kRate * 6) {  // nothing in, the tail long gone: skip
            amt_ = 0;
            return;
        }
        quiet_ = amt_ < 1e-6 ? quiet_ + n : 0;
        for (int j = 0; j < n; j++) {
            double amt = a0 + (amt_ - a0) * j / n;
            double in  = buf[j] * amt;
            // predelay line, early reflections read from it (walls: 11, 19, 29, 41, 53, 67 ms)
            pre_[ppos_] = (float)in;
            double er = 0;
            static const int taps[6]   = {528, 912, 1392, 1968, 2544, 3216};
            static const double tg[6]  = {0.50, 0.42, 0.36, 0.30, 0.25, 0.20};
            for (int k = 0; k < 6; k++) er += tg[k] * pre_[(ppos_ + kPre - taps[k]) % kPre];
            double fdn_in = pre_[(ppos_ + kPre - 480) % kPre];  // the tail starts 10 ms in
            ppos_ = (ppos_ + 1) % kPre;
            // FDN: read, damp, Householder mix, write back
            double o[kLines], sum = 0;
            for (int i = 0; i < kLines; i++) {
                double v = line_[i][pos_[i]];
                lp_[i]  = v * (1 - damp_) + lp_[i] * damp_;
                o[i]    = lp_[i] * fb_[i];
                sum += o[i];
            }
            double h = 2.0 / kLines * sum, tail = 0;
            for (int i = 0; i < kLines; i++) {
                double w = o[i] - h + fdn_in * 0.35;
                line_[i][pos_[i]] = (float)w;
                pos_[i] = (pos_[i] + 1) % line_[i].size();
                tail += (i & 1 ? -1 : 1) * o[i];
            }
            double wet = er + tail * 0.35;
            double y = b0_ * wet + b1_ * x1_ + b2_ * x2_ - a1_ * y1_ - a2_ * y2_;
            x2_ = x1_, x1_ = wet, y2_ = y1_, y1_ = y;
            buf[j] = (float)(buf[j] + y * p_.gain);
        }
    }
    double amount() const { return amt_; }

private:
    static constexpr int kLines = 8, kPre = 4096;
    void shelf(double bass_db) {  // low shelf (RBJ), 150 Hz, S = 1
        double A = std::pow(10.0, bass_db / 40), w = 2 * 3.14159265358979 * 150 / kRate, cw = std::cos(w), sw = std::sin(w);
        double al = sw / 2 * std::sqrt(2.0), sA = 2 * std::sqrt(A) * al;
        double a0 = (A + 1) + (A - 1) * cw + sA;
        b0_ = A * ((A + 1) - (A - 1) * cw + sA) / a0;
        b1_ = 2 * A * ((A - 1) - (A + 1) * cw) / a0;
        b2_ = A * ((A + 1) - (A - 1) * cw - sA) / a0;
        a1_ = -2 * ((A - 1) + (A + 1) * cw) / a0;
        a2_ = ((A + 1) + (A - 1) * cw - sA) / a0;
    }
    TunnelParams p_;
    std::vector<float> line_[kLines], pre_;
    size_t pos_[kLines] = {};
    double fb_[kLines] = {}, lp_[kLines] = {};
    double damp_ = 0, b0_ = 1, b1_ = 0, b2_ = 0, a1_ = 0, a2_ = 0, x1_ = 0, x2_ = 0, y1_ = 0, y2_ = 0, amt_ = 0;
    int ppos_ = 0;
    double quiet_ = 1e9;
};

// ---- cinematic mode (SynthWrapper 0.9.0) --------------------------------------------------------------------
// SynthWrapper's own, not FH6's: the car as a film would mix it, boomy and loud. On one group's finished sound:
// the lows lifted (a shelf under about 130 Hz, where the firing's low orders are), a little more bite around
// 2.6 kHz, a compressor that brings the quiet parts up (the idle, the overrun, a light throttle), make-up gain, and a
// ceiling that holds the peaks. The tunnel's echo is added before it (the mod's
// order), so the echo is brought up and held with the rest, as a film's mix would. Everything is measured against
// `ref`, the overall volume, so the volume slider still turns the whole sound up and down. Off, the sound isn't
// touched; switching fades over 80 ms.
//
// The ceiling is each group's, and a car's two groups (Engine and Intake) play together: the twentieth build's 0.8
// apiece let the pair reach 1.5 (in game, 2026-12-06: 0.78 and 0.71 at once), and FH2's mixer then pressed it down
// hard ("blows out the sound", 2026-12-09). From the twenty-eighth build each group's is 0.45, so the pair can't pass
// 0.9 even pressed flat, and the make-up is 9 dB, not 12, so the loud parts are hardly driven into it: on a full
// throttle pull through the gears (an Integra, a 787B) the pair peaks at 0.62 to 0.67, under the loudest cars' 0.72
// without it; the loudest tenth of the pull is 4 to 5 dB up, the quietest fifth 6 to 7 dB (12 dB gave 7.5 and 9).
//
// The ceiling was a tanh until the twenty-ninth build, and a tanh bends the whole wave, not only its peaks: half way
// to the ceiling it is already 8 % under a straight line. So every car had a layer of grit on it (the difference
// from the same sound with no ceiling 16 to 19 dB under the sound on an Integra, a 787B and a Carrera GT, 12 dB on
// an SVJ with a louder recording, which is over the ceiling 5 % of the time), heard in game as clipping on some
// cars (2026-12-09). Now it is a limiter: the wave goes through straight, and only its level is turned down, at once
// when a peak would pass the ceiling, then held 50 ms and let back up over 150 ms (the hold keeps the level from
// following the firing pulses of an idling engine, 20 to 40 ms apart). Nothing can pass the ceiling. What is left
// once a level per 2 ms is taken out (the wave's shape changed) went from 19 to 26 dB under the sound to 40 to 44.
// Without the tanh rounding them, the pair's peaks rose (0.80 to 0.89 at 0.45), so the ceiling is now 0.4 a group:
// the pair can't pass 0.8, and on the same pulls peaks at 0.72 to 0.80, 0.3 to 0.8 dB quieter than at 0.45.
class Cinema {
public:
    static constexpr double kCeiling = 0.4;   // of ref, each group's: two together under 0.8
    static constexpr double kMakeupDb = 9;    // at strength 1
    static constexpr double kHoldS = 0.05, kReleaseS = 0.15;  // the limiter's
    double ceiling = kCeiling, makeup_db = kMakeupDb;  // set before the first process(): synth_test's trials
    bool soft = false;  // synth_test's trials: the tanh the twenty-eighth build had in place of the limiter

    void process(float* buf, int n, bool on, double amount, double ref) {
        if (!on && mix_ <= 0) return;
        if (amount < 0) amount = 0;
        if (amount != amount_) tune(amount);
        if (ref < 0.05) ref = 0.05;
        const double m0 = mix_, step = n / (0.08 * kRate);
        mix_ = on ? std::fmin(1.0, mix_ + step) : std::fmax(0.0, mix_ - step);
        for (int j = 0; j < n; j++) {
            const double dry = buf[j];
            double x = hp_.step(dry / ref);
            x = pres_.step(low_.step(x));
            const double a = std::fabs(x);
            env_ += (a - env_) * (a > env_ ? att_ : rel_);
            if (env_ > thr_) x *= std::pow(env_ / thr_, slope_);
            x *= makeup_;
            if (soft) {
                x = ceiling * std::tanh(x / ceiling);
            } else {  // the limiter: its level follows the peaks at once, holds, then lets go
                const double ax = std::fabs(x);
                if (ax >= lim_) lim_ = ax, hold_ = hold_n_;
                else if (hold_ > 0) --hold_;
                else lim_ += (ax - lim_) * lim_rel_;
                if (lim_ > ceiling) x *= ceiling / lim_;
            }
            const double m = m0 + (mix_ - m0) * j / n;
            buf[j] = static_cast<float>(dry + (x * ref - dry) * m);
        }
        if (mix_ <= 0) hp_.clear(), low_.clear(), pres_.clear(), env_ = 0, lim_ = 0, hold_ = 0;  // faded out: start clean
    }
    double mix() const { return mix_; }  // 0 off .. 1 on, as it fades

private:
    struct Biquad {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        double step(double x) {
            double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1, x1 = x, y2 = y1, y1 = y;
            return y;
        }
        void clear() { x1 = x2 = y1 = y2 = 0; }
        void set(double c0, double c1, double c2, double d0, double d1, double d2) {
            b0 = c0 / d0, b1 = c1 / d0, b2 = c2 / d0, a1 = d1 / d0, a2 = d2 / d0;
        }
        void low_shelf(double hz, double db) {  // RBJ, S = 1
            double A = std::pow(10.0, db / 40), w = 2 * 3.14159265358979 * hz / kRate, cw = std::cos(w);
            double sA = 2 * std::sqrt(A) * std::sin(w) / 2 * std::sqrt(2.0);
            set(A * ((A + 1) - (A - 1) * cw + sA), 2 * A * ((A - 1) - (A + 1) * cw), A * ((A + 1) - (A - 1) * cw - sA),
                (A + 1) + (A - 1) * cw + sA, -2 * ((A - 1) + (A + 1) * cw), (A + 1) + (A - 1) * cw - sA);
        }
        void peak(double hz, double db, double q) {
            double A = std::pow(10.0, db / 40), w = 2 * 3.14159265358979 * hz / kRate, cw = std::cos(w), al = std::sin(w) / (2 * q);
            set(1 + al * A, -2 * cw, 1 - al * A, 1 + al / A, -2 * cw, 1 - al / A);
        }
        void high_pass(double hz, double q) {
            double w = 2 * 3.14159265358979 * hz / kRate, cw = std::cos(w), al = std::sin(w) / (2 * q);
            set((1 + cw) / 2, -(1 + cw), (1 + cw) / 2, 1 + al, -2 * cw, 1 - al);
        }
    };
    void tune(double a) {
        amount_ = a;
        hp_.high_pass(28, 0.707);            // nothing under the lowest firing order: it would only eat the headroom
        low_.low_shelf(130, 9 * a);          // the boom
        pres_.peak(2600, 3 * a, 0.8);        // the bite
        thr_    = mix::lin(-26);             // the compressor works above this (of ref, on the peaks' follower)
        slope_  = 1 / (1 + a) - 1;           // 2 : 1 at strength 1
        makeup_ = mix::lin(makeup_db * a);
        att_    = 1 - std::exp(-1 / (0.008 * kRate));
        hold_n_  = static_cast<int>(kHoldS * kRate);
        lim_rel_ = 1 - std::exp(-1 / (kReleaseS * kRate));
        rel_    = 1 - std::exp(-1 / (0.18 * kRate));
    }
    Biquad hp_, low_, pres_;
    double amount_ = -1, mix_ = 0, env_ = 0;
    double thr_ = 1, slope_ = 0, makeup_ = 1, att_ = 1, rel_ = 1;
    double lim_ = 0, lim_rel_ = 1;  // the limiter's level, and how fast it lets go
    int hold_ = 0, hold_n_ = 0;     // samples it still holds, and how many it holds
};

// Cinematic mode's tunnel: what it does to the tunnel's echo at strength a. The echo is louder and rings longer (its
// boom comes from the processor, which it goes through), and a little of it is always there (the floor), so the
// car has some space around it everywhere. The numbers are set against a recording of FH2 in a tunnel with the
// game's own reverb at full effect (2026-12-06): there the echo is 8 to 11 dB over the car itself and the tail
// falls 60 dB in 4 to 5 seconds. Its 6 dB rise going in is not copied in full (3 to 4 dB here): after the
// compressor more would have to be pressed against the ceiling, which roughens the echo.
struct CinemaTunnel {
    double gain = 1, decay = 1, floor = 0;
    static CinemaTunnel of(double a) {
        CinemaTunnel t;
        if (a <= 0) return t;
        t.gain  = 1 + 1.5 * a;  // the echo about 10 dB over the car, with the longer tail
        t.decay = 1 + 0.5 * a;  // 4.2 s for the preset's 2.8
        t.floor = std::fmin(0.25, 0.08 * a);
        return t;
    }
};

// FH6's low cut. Everything FH6 plays leaves through its master mixer (MasterBank.bank), which has a 48 dB an
// octave high-pass on the whole game and a 12 dB one on the player's car's group, both written at 20 Hz. In a
// recording of FH6 (2026-12-06, an Integra idling at 795 rpm) the firing rate itself, 26.5 Hz, is 30 dB under what
// the loop FH6 plays there holds, twice that (53 Hz) is 3 dB under and three times (80 Hz) 1 dB. The corner and Q
// here are fitted to that, with the slope the bank gives: four equal 12 dB sections, -28.6 dB at 26.5 Hz, -3.1 at
// 53, -0.2 at 80.
//
// FH2's mixer has a filter of its own where a car's engine bank plays: an "FMOD Highpass Simple" at 80 Hz on the
// group above the engine's (its MasterBank.bank; nothing in the bank moves it). By FMOD's description that is one
// 6 dB an octave section: 10 dB down at 26.5 Hz, 5 at 53, 3 at 80, 1 at 160. So through FH2 the rumble under an
// idling engine is some 20 dB over FH6's, and the bass from 50 to 110 Hz 2 to 3 dB under it. Mode 1 aims at FH6's
// result through FH2's filter: the cut above with FH2's 80 Hz section taken back out of it (one of the four
// sections has its second zero at 80 Hz instead of at nothing), which is 18.5 dB down at 26.5 Hz, 2 dB up at 53,
// 2.8 up at 80 and 1 up at 160. Mode 2 is the cut alone, as if FH2's mixer had no filter. FH2's side is read from
// its bank. Measured later (2026-12-08: a recording of FH2 against the mod's own render of the same run), FH2's
// mixer takes far more under 40 Hz than that one section (32 dB at 25 Hz, 17 at 31.5, 8 at 40, 4 at 50, 1 at 80),
// within about 2 dB of FH6's own cut from 25 Hz up, so the wrapper left this off by default for two builds; heard in
// game both ways, mode 1 was preferred (2026-12-09), so it is on by default again. Faded in and out over 80 ms.
class LowCut {
public:
    static constexpr double kHz = 38.75, kQ = 0.74;  // the cut, fitted to FH6's recording
    static constexpr double kFh2BusHz = 80.0;        // FH2's own high-pass on the car's engine group
    static constexpr int kSections = 4;

    // mode: 0 off, 1 the cut allowing for FH2's own filter, 2 the cut alone
    void process(float* buf, int n, int mode) {
        const bool on = mode != 0;
        if (!on && mix_ <= 0) return;
        if (on && mode != mode_) tune(mode);
        const double m0 = mix_, step = n / (0.08 * kRate);
        mix_ = on ? std::fmin(1.0, mix_ + step) : std::fmax(0.0, mix_ - step);
        for (int j = 0; j < n; j++) {
            const double dry = buf[j];
            double x = dry;
            for (int k = 0; k < kSections; k++) {
                Section& s = st_[k];
                const double* b = k == 0 ? first_ : rest_;
                const double y = b[0] * x + b[1] * s.x1 + b[2] * s.x2 - a1_ * s.y1 - a2_ * s.y2;
                s.x2 = s.x1, s.x1 = x, s.y2 = s.y1, s.y1 = y;
                x = y;
            }
            const double m = m0 + (mix_ - m0) * j / n;
            buf[j] = static_cast<float>(dry + (x - dry) * m);
        }
        // faded out, or run down to nothing in a silence: start clean (and keep the sums out of the denormals)
        if (mix_ <= 0 || std::fabs(st_[kSections - 1].y1) + std::fabs(st_[0].y1) + std::fabs(st_[0].x1) < 1e-25)
            for (auto& s : st_) s = Section{};
    }
    double mix() const { return mix_; }

    // the filter's gain at a frequency, in dB (for the checks and the docs)
    static double db_at(double hz, int mode = 2) {
        const double r2 = (hz / kHz) * (hz / kHz);
        double db = kSections * 10 * std::log10(r2 * r2 / ((1 - r2) * (1 - r2) + r2 / (kQ * kQ)));
        if (mode == 1) db -= fh2_bus_db(hz);
        return db;
    }
    // FH2's own filter on the car's engine group, as FMOD describes it: one 6 dB an octave high-pass section
    static double fh2_bus_db(double hz) {
        const double r2 = (hz / kFh2BusHz) * (hz / kFh2BusHz);
        return 10 * std::log10(r2 / (1 + r2));
    }

private:
    struct Section {
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    };
    // Each section is (s^2 + c s) / (s^2 + (w0 / Q) s + w0^2) through the bilinear transform, warped to be exact
    // at the corner: c = 0 is a 12 dB high-pass; c = 2 pi 80 in the first section undoes FH2's 6 dB one.
    void tune(int mode) {
        const double pi = 3.14159265358979, w0 = 2 * pi * kHz, K = w0 / std::tan(w0 / (2 * kRate));
        const double d0 = K * K + w0 / kQ * K + w0 * w0;
        a1_ = (2 * w0 * w0 - 2 * K * K) / d0, a2_ = (K * K - w0 / kQ * K + w0 * w0) / d0;
        const double c = mode == 1 ? 2 * pi * kFh2BusHz : 0.0;
        first_[0] = (K * K + c * K) / d0, first_[1] = -2 * K * K / d0, first_[2] = (K * K - c * K) / d0;
        rest_[0] = K * K / d0, rest_[1] = -2 * K * K / d0, rest_[2] = K * K / d0;
        mode_ = mode;
    }
    Section st_[kSections];
    double first_[3] = {1, 0, 0}, rest_[3] = {1, 0, 0}, a1_ = 0, a2_ = 0, mix_ = 0;
    int mode_ = 0;
};

// FH6's equalisers, the two the wrapper copies (twenty-sixth build). Both are FMOD multiband EQs, taken here as the
// usual (RBJ) biquads:
//   - kExhaust: the player's car event (GS_ModularCar.bank) has one on the group that holds the exhaust's sub-event
//     (061717bd): 1 kHz +0.5 dB (Q 0.6) and a high shelf at 4.5 kHz +1.5 dB. Its two low-passes are left out: with
//     nothing occluding the exhaust and out of water they sit at about 22 kHz. The event for other cars has none.
//   - kMaster: FH6's master bank on the player's car's way out, two steps: 120 Hz -0.5 dB (Q 1) with an 8 kHz high
//     shelf +1 dB (32d81cc1), then 120 Hz -1 dB and 8 kHz +1 dB again (4ba25127). The same band list has a 12 dB
//     low-pass at 22 kHz with Q 0.1, which by these formulas would take about 2 dB at 8 kHz back; it is left out,
//     as two FH6 recordings of the Integra (2026-12-06 and 12-08) fit better without it.
// Measured against the second recording, both on the render take FH6's extra brightness from +2.4 to +1.4 dB
// (500 Hz to 4 kHz) and from +2.8 to +0.5 dB (5 kHz up), over eight stretches from idle to 7,700 rpm.
// Faded in and out over 80 ms, as the low cut is.
//   - kTone (the thirty-third build, SynthWrapper's own): a high shelf of +3.5 dB from 350 Hz (Q 0.707). FH6 is
//     brighter than this synth's sound by a step from about 350 Hz up that none of the above accounts for. Against
//     FH6's third recording of the Integra, at idle, its render is 4 to 6 dB short from 400 Hz up and level below
//     315 Hz (a shelf of +6 dB at 300 Hz fits that to 0.8 dB); against the second recording, whose bass is 2 to 5 dB
//     stronger, about 2 dB short; and FH2 recorded with this synth is 3.3 to 3.5 dB under FH6 from 500 Hz to 4 kHz
//     at idle and at full throttle in absolute terms, where both FH6 recordings agree. +3.5 dB is taken.
class Fh6Eq {
public:
    enum Kind { kExhaust, kMaster, kTone };
    explicit Fh6Eq(Kind kind = kMaster) {
        if (kind == kTone) {
            add(high_shelf(350, 0.707, 3.5));
        } else if (kind == kExhaust) {
            add(peak(1000, 0.6, 0.5));
            add(high_shelf(4500, 0.707, 1.5));
        } else {
            add(peak(120, 1.0, -0.5));
            add(high_shelf(8000, 0.707, 1.0));
            add(peak(120, 1.0, -1.0));
            add(high_shelf(8000, 0.707, 1.0));
        }
    }

    void process(float* buf, int n, bool on) {
        if (!on && mix_ <= 0) return;
        const double m0 = mix_, step = n / (0.08 * kRate);
        mix_ = on ? std::fmin(1.0, mix_ + step) : std::fmax(0.0, mix_ - step);
        for (int j = 0; j < n; j++) {
            const double dry = buf[j];
            double x = dry;
            for (int k = 0; k < n_; k++) {
                Biquad& q = bq_[k];
                const double y = q.b0 * x + q.b1 * q.x1 + q.b2 * q.x2 - q.a1 * q.y1 - q.a2 * q.y2;
                q.x2 = q.x1, q.x1 = x, q.y2 = q.y1, q.y1 = y;
                x = y;
            }
            const double m = m0 + (mix_ - m0) * j / n;
            buf[j] = static_cast<float>(dry + (x - dry) * m);
        }
        // faded out, or run down to nothing in a silence: start clean (and keep the sums out of the denormals)
        if (mix_ <= 0 || std::fabs(bq_[n_ - 1].y1) + std::fabs(bq_[0].x1) < 1e-25)
            for (int k = 0; k < n_; k++) bq_[k].x1 = bq_[k].x2 = bq_[k].y1 = bq_[k].y2 = 0;
    }
    double mix() const { return mix_; }

    // the chain's gain at a frequency, in dB (for the checks and the docs)
    double db_at(double hz) const {
        const double pi = 3.14159265358979, w = 2 * pi * hz / kRate;
        double db = 0;
        for (int k = 0; k < n_; k++) {
            const Biquad& q = bq_[k];
            // |H(e^jw)|^2 from the coefficients
            const double c1 = std::cos(w), c2 = std::cos(2 * w), s1 = std::sin(w), s2 = std::sin(2 * w);
            const double nr = q.b0 + q.b1 * c1 + q.b2 * c2, ni = -(q.b1 * s1 + q.b2 * s2);
            const double dr = 1 + q.a1 * c1 + q.a2 * c2, di = -(q.a1 * s1 + q.a2 * s2);
            db += 10 * std::log10((nr * nr + ni * ni) / (dr * dr + di * di));
        }
        return db;
    }

private:
    struct Biquad {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    };
    static Biquad norm(double b0, double b1, double b2, double a0, double a1, double a2) {
        Biquad q;
        q.b0 = b0 / a0, q.b1 = b1 / a0, q.b2 = b2 / a0, q.a1 = a1 / a0, q.a2 = a2 / a0;
        return q;
    }
    static Biquad peak(double hz, double Q, double db) {
        const double A = std::pow(10.0, db / 40), w = 2 * 3.14159265358979 * hz / kRate;
        const double al = std::sin(w) / (2 * Q), c = std::cos(w);
        return norm(1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    static Biquad high_shelf(double hz, double Q, double db) {
        const double A = std::pow(10.0, db / 40), w = 2 * 3.14159265358979 * hz / kRate;
        const double c = std::cos(w), s = 2 * std::sqrt(A) * std::sin(w) / (2 * Q);
        return norm(A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s),
                    (A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s);
    }
    void add(const Biquad& q) { bq_[n_++] = q; }
    Biquad bq_[4];
    int n_ = 0;
    double mix_ = 0;
};

}  // namespace fh6
