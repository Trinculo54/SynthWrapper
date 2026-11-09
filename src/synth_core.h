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
};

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

struct Set {
    std::string channel, folder;
    std::map<std::string, double> s;
    std::map<std::string, Curve> curves;
    Curve balmin, balmax;
    GearCrack crack;
    int lvl_lo = -100, lvl_hi = 100;           // P5: the group's levels this set plays at
    std::string when;                          // P5: ... while this channel's group
    int when_lo = -100, when_hi = 100;         //     is at these levels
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
            if (sscanf(p, "%lf %lf%n", &k, &v, &used) != 2) return false;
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
        if (key == "redline") { if (sscanf(rest.c_str(), "%lf", &car.redline) != 1 || car.redline < 1000) return bad("bad redline"); continue; }
        if (key == "rpmscalar") {
            if (sscanf(rest.c_str(), "%lf", &car.rpm_scalar) != 1 || car.rpm_scalar < 0.25 || car.rpm_scalar > 4) return bad("bad rpmscalar");
            continue;
        }
        if (key == "crack" || key == "limiter" || key == "backfire" || key == "throttlebody") {
            std::vector<float> x;
            if (check_only) {
                if (f32_count(es_dir + L"\\" + widen(rest)) < 16) return bad("can't read one-shot audio");
                continue;
            }
            if (!read_f32(es_dir + L"\\" + widen(rest), x) || x.size() < 16) return bad("can't read one-shot audio");
            car.bytes += x.size() * 4;
            (key == "crack" ? car.cracks : key == "limiter" ? car.limiters : key == "backfire" ? car.backfires : car.tbodies)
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
        if (key == "s") { if (sscanf(rest.c_str(), "%1023s %lf", a, &d) != 2) return bad("bad setting"); set->s[a] = d; continue; }
        if (key == "curve") {
            if (sscanf(rest.c_str(), "%1023s", a) != 1) return bad("bad curve");
            Curve c;
            if (!points(rest.c_str() + strlen(a), c)) return bad("bad curve points");
            set->curves[a] = c;
            continue;
        }
        if (key == "balmin") { if (!points(rest.c_str(), set->balmin)) return bad("bad balmin"); continue; }
        if (key == "balmax") { if (!points(rest.c_str(), set->balmax)) return bad("bad balmax"); continue; }
        if (key == "gearcrack") {
            GearCrack& g = set->crack;
            int down = 0;
            if (sscanf(rest.c_str(), "%lf %lf %d %lf %lf %lf %lf %lf %lf", &g.min_rpm, &g.volume, &down, &g.attack, &g.attack_amp,
                       &g.hold, &g.decay, &g.sustain_amp, &g.release) != 9)
                return bad("bad gearcrack");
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
            if (sscanf(rest.c_str(), "%lf %d %1023s", &d, &ci, a) != 3 || d <= 0 || ci < 1) return bad("bad loop");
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
            if (e.loops.size() < 2 || e.sweep.empty()) { err = s.channel + ": emitter needs 2+ loops and a sweep"; return false; }
        // equal rates are a switch from loops to grains at that rate (FH6's electric sets: 3000 and 3000)
        if (s.get("GranularRPMRate", 0) < s.get("LoopRPMRate", 0)) { err = s.channel + ": bad LoopRPMRate/GranularRPMRate"; return false; }
    }
    if (car.sets.empty()) { err = "no channels"; return false; }
    return true;
}

// ---- control (per audio block, streaming) -------------------------------------------------------------------

struct Ctl {
    double rpm = 0, thr = 0, share = 0, acc = 0, boost = 0;  // rpm: engine rpm (the Voice applies ControlValueFactor)
};

inline double clamp01(double x) { return x < 0 ? 0 : x > 1 ? 1 : x; }

struct Control {
    bool started = false;
    double prev_rpm = 0, rate = 0, share = 0, acc = 0;
    // rpm, thr: this block's values; dt: block length in seconds.
    Ctl step(const Set& s, const Tune& t, double rpm_in, double thr, double dt, double boost = 0) {
        // the set's own units: rpm * ControlValueFactor (rates and balance curves are in those)
        double rpm = rpm_in * s.get("ControlValueFactor", 1);
        double r = started ? std::fabs(rpm - prev_rpm) / dt : 0.0;
        double lo = s.get("LoopRPMRate", 800), hi = s.get("GranularRPMRate", 1100);
        double a = clamp01((thr - t.accdec_lo) / (t.accdec_hi - t.accdec_lo));
        if (!started) {
            rate = r;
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
            share += (sh - share) * (1 - std::exp(-dt / t.balance_tau));
            acc += (a - acc) * (1 - std::exp(-dt / t.accdec_tau));
        }
        prev_rpm = rpm;
        return Ctl{rpm_in, thr, share, acc, boost};
    }
};

// ---- shaper (per audio block, before Control): the game's inputs -> the synth's RPM, throttle and events -----

// The engine group's inputs, as the game last wrote them (SynthWrapper reads them every update).
struct GameIn {
    double rpm = 0, thr = 0, clutch = 0, pos_torque = 0, neg_torque = 0;
    int gear = 0;
    double boost = 0;  // P4: +0x64, 0..1 (follows throttle on the GTD's supercharger)
};

struct Shaping {
    double rpm_tau = 0.15;        // s, RPM easing (hides the game's ~2.4 Hz drivetrain shuffle)
    double thr_tau = 0.06;        // s, throttle easing
    double shift_rpm_tau = 0.03;  // s, RPM easing just after a gear change, so the drop is quick and clean
    double shift_window = 0.30;   // s after a gear change that counts as the shift
    double hold_max = 0.30;       // s, longest the throttle is held through a clutch-in or fuel cut
    double cut_window = 0.35;     // s since the last limiter fuel cut that still counts as on the limiter
    double rpm_scalar = 1;        // FH6's RPMScalar
    // P4 one-shot triggers (synth rpm, after rpm_scalar)
    double backfire_min_rpm = 4000;  // a lift at or above this can backfire
    double lift_from = 0.6, lift_to = 0.1;  // throttle from >= lift_from to <= lift_to ...
    double stab_from = 0.2, stab_to = 0.8;  // ... or from <= stab_from to >= stab_to ...
    double edge_window = 0.15;               // ... within this many seconds
    double backfire_gap = 0.6, stab_gap = 0.5;  // s, shortest time between two triggers
    double tbody_min_rpm = 3000;  // 0.7.4: a stab at or above this plays the throttle body (it clicked on every blip)
};

struct Events {
    bool upshift = false, downshift = false;  // this block
    bool shifting = false;                    // clutch in, or just after a gear change
    bool cut = false;                         // a limiter fuel cut this block
    double limiter = 0;                       // 0..1, faded in/out over LimiterBlendDuration
    bool backfire = false;                    // P4: a throttle lift at high RPM, clutch out, not on the limiter
    bool throttle_stab = false;               // P4: a quick throttle stab open
    bool off_throttle = false;                // P4: throttle (raw) below lift_to (follow-up pops stop when it rises)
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
        if (in.gear != gear_) {
            ev.upshift   = gear_ > 0 && in.gear > gear_;
            ev.downshift = in.gear > 0 && in.gear < gear_;
            since_shift_ = 0;
            gear_        = in.gear;
        } else {
            since_shift_ += dt;
        }
        since_cut_ = cut ? 0 : since_cut_ + dt;
        ev.cut     = cut;
        bool clutch_in = in.clutch > 0.05;
        ev.shifting    = clutch_in || since_shift_ < p.shift_window;
        // Throttle: through a clutch-in (a shift) or a fuel cut the game's throttle drops for a moment though the
        // driver's foot doesn't; keep the value from before, for at most hold_max.
        if ((clutch_in || cut) && held_ > 0.5 && hold_t_ < p.hold_max) {
            hold_t_ += dt;
        } else {
            hold_t_ = (clutch_in || cut) ? hold_t_ + dt : 0.0;
            held_   = in.thr;
        }
        double thr_target = hold_t_ > 0 && hold_t_ <= p.hold_max ? held_ : in.thr;
        double tau = since_shift_ < p.shift_window ? p.shift_rpm_tau : p.rpm_tau;
        cur_rpm_ += (in.rpm - cur_rpm_) * (1 - std::exp(-dt / tau));
        cur_thr_ += (thr_target - cur_thr_) * (1 - std::exp(-dt / p.thr_tau));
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
        if (t <= p.lift_to && mx >= p.lift_from && in.clutch < 0.5 && limiter_ == 0 && rpm >= p.backfire_min_rpm &&
            since_bf_ >= p.backfire_gap) {
            ev.backfire = true;
            since_bf_   = 0;
        }
        // not the throttle coming back after a shift (it goes 0 -> 1 within a tenth of a second every upshift)
        if (t >= p.stab_to && mn <= p.stab_from && since_stab_ >= p.stab_gap && !ev.shifting && rpm >= p.tbody_min_rpm) {
            ev.throttle_stab = true;
            since_stab_      = 0;
        }
    }
    double boost() const { return boost_; }

private:
    bool started_ = false;
    double cur_rpm_ = 0, cur_thr_ = 0, held_ = 0, hold_t_ = 0, limiter_ = 0;
    double since_shift_ = 1e9, since_cut_ = 1e9;
    int gear_ = 0;
    // P4
    static constexpr int kHist = 64;
    double hist_[kHist] = {};
    int hn_ = 0;
    double held_boost_ = 0, cur_boost_ = 0, boost_ = 0, since_bf_ = 1e9, since_stab_ = 1e9;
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
    double crack_gain = 1.0, limiter_gain = 1.0;  // the one-shots' levels (on top of gain)
    double backfire_gain = 1.0, tbody_gain = 1.0;  // P4
    double backfire_more = 0.6;  // P4: chance of each follow-up pop after a backfire (up to 2 more, while off throttle)
    double limiter_duck = 0.0;  // how far the synth fades out under the limiter bounces (0 = not at all, the default; 1 = fully)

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
            ++cracks_played;
        }
        if (crack_idx_ >= 0 && !ev.shifting && crack_off_ < 0) crack_off_ = crack_pos_ / kRate * 1000.0;
        // P4: backfire pops and the throttle body
        if (shots_ && !shots_->backfires.empty()) {
            if (ev.backfire) {
                start_pop();
                pops_left_ = 2;
                pop_wait_  = next_gap();
                ++backfires_played;
            }
            if (!ev.off_throttle) pops_left_ = 0;
        }
        if (shots_ && !shots_->tbodies.empty() && ev.throttle_stab) {
            tb_idx_ = pick((int)shots_->tbodies.size(), -1);
            tb_pos_ = 0;
            tb_level_ = clamp01(rpm / redline_);  // 0.7.4: louder the higher the revs
            ++stabs_played;
        }
    }
    uint64_t cracks_played = 0, backfires_played = 0, stabs_played = 0;

    void bind(const Set* s, double redline) {
        set_ = s;
        redline_ = redline;
        phase_ = 0;
        cycle_ = INT64_MIN;
        ems_.assign(s ? s->emitters.size() : 0, EmState());
        for (size_t i = 0; i < ems_.size(); i++) ems_[i].walk.x = s->emitters[i].acc ? 1 : 2;
        if (s) {
            min_rpm_ = s->get("MinRPM", 0);
            max_rpm_ = s->get("MaxRPM", 1e9);
            master_ = s->get("MasterVolume", 1);
            xfwidth_ = s->get("MaxXFadeRPMRange", 1e9);
            half_ = (int)s->get("GranularHoldWalkHalfLength", 2);
            exit_ = (int)s->get("GranularHoldExitThreshold", 4);
            gxf_ = std::fmax(s->get("GranuleXFade", 0.05), 1e-3);
            auto t = s->curves.find("Throttle");
            thr_curve_ = t == s->curves.end() ? nullptr : &t->second;
            auto r = s->curves.find("NormEngineRPM");
            rpm_curve_ = r == s->curves.end() ? nullptr : &r->second;
            auto b = s->curves.find("NormInductionPressure");
            boost_curve_ = b == s->curves.end() ? nullptr : &b->second;
            factor_ = s->get("ControlValueFactor", 1);
        }
    }

    // Renders n samples into out (overwrites). Control values ramp from a (at sample 0) towards b (reached at sample n).
    void render(float* out, int n, const Ctl& a, const Ctl& b) {
        if (!set_) { for (int j = 0; j < n; j++) out[j] = 0; return; }
        bool loops_on = a.share < 1 || b.share < 1, gran_on = a.share > 0 || b.share > 0;
        for (int j = 0; j < n; j++) {
            double f = (double)j / n;
            double erpm = a.rpm + (b.rpm - a.rpm) * f;  // engine rpm
            double rpm  = erpm * factor_;              // the set's control value (P4)
            rpm = rpm < min_rpm_ ? min_rpm_ : rpm > max_rpm_ ? max_rpm_ : rpm;
            double thr = a.thr + (b.thr - a.thr) * f;
            double share = a.share + (b.share - a.share) * f;
            double acc = a.acc + (b.acc - a.acc) * f;
            phase_ += rpm / kCycleSamples;
            double fl = std::floor(phase_);
            long long cyc = (long long)fl;
            double frac = phase_ - fl;
            if (cyc != cycle_) {
                for (size_t e = 0; e < ems_.size(); e++) new_cycle(set_->emitters[e], ems_[e], rpm);
                cycle_ = cyc;
            }
            double y = 0;
            for (size_t e = 0; e < ems_.size(); e++) {
                const Emitter& em = set_->emitters[e];
                double w = em.acc ? std::sqrt(acc) : std::sqrt(1 - acc);
                if (w == 0) continue;
                double v = 0;
                if (loops_on) v += loops(em, rpm, cyc, frac) * (1 - share);
                if (gran_on) v += grains(em, ems_[e], frac) * share;
                y += w * v;
            }
            double g = master_ * (thr_curve_ ? thr_curve_->at(thr) : 1.0);
            if (rpm_curve_) g *= rpm_curve_->at(clamp01(rpm / factor_ / redline_));
            if (boost_curve_) g *= boost_curve_->at(clamp01(a.boost + (b.boost - a.boost) * f));
            double lim = lim_a_ + (lim_b_ - lim_a_) * f;
            double v   = y * g * (1 - limiter_duck * lim) + oneshots(lim);
            out[j] = (float)(v * gain / 32768.0);
        }
    }

private:
    struct EmState {
        int cur = -1, prev = -1;
        Walk walk{1};
    };
    const Set* set_ = nullptr;
    double redline_ = 7500, phase_ = 0, min_rpm_ = 0, max_rpm_ = 1e9, master_ = 1, xfwidth_ = 1e9, gxf_ = 0.05;
    int half_ = 2, exit_ = 4;
    long long cycle_ = INT64_MIN;
    const Curve *thr_curve_ = nullptr, *rpm_curve_ = nullptr, *boost_curve_ = nullptr;
    double factor_ = 1;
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
        if (!shots_) return 0;
        double y = 0;
        if (crack_idx_ >= 0) {
            const auto& x = shots_->cracks[(size_t)crack_idx_];
            if (crack_pos_ >= x.size()) {
                crack_idx_ = -1;
            } else {
                double e = crack_env(crack_pos_ / kRate * 1000.0);
                y += x[crack_pos_++] * e * crack_gain;
                if (e <= 0 && crack_off_ >= 0) crack_idx_ = -1;
            }
        }
        if (pop_idx_ >= 0) {
            const auto& x = shots_->backfires[(size_t)pop_idx_];
            if (pop_pos_ < x.size()) y += x[pop_pos_++] * backfire_gain;
            else pop_idx_ = -1;
        }
        if (pops_left_ > 0 && --pop_wait_ <= 0) {
            --pops_left_;
            if (chance(backfire_more)) start_pop();
            else pops_left_ = 0;
            pop_wait_ = next_gap();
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
            y += shots_->limiters[(size_t)lim_idx_][lim_pos_++] * lim * limiter_gain;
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
        st.prev = st.cur < 0 ? cur : st.cur;
        st.cur = cur;
    }

    double loops(const Emitter& em, double rpm, long long cyc, double frac) const {
        const auto& L = em.loops;
        int nl = (int)L.size();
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
        double y = 0;
        if (u > 0) { const Loop& l = L[k]; y += u * g * read_cubic(l.x, ((double)(cyc % l.cycles) + frac) * l.clen); }
        if (t > 0) { const Loop& l = L[k + 1]; y += t * g * read_cubic(l.x, ((double)(cyc % l.cycles) + frac) * l.clen); }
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
        // low shelf (RBJ), 150 Hz, S = 1
        double A = std::pow(10.0, p.bass_db / 40), w = 2 * 3.14159265358979 * 150 / kRate, cw = std::cos(w), sw = std::sin(w);
        double al = sw / 2 * std::sqrt(2.0), sA = 2 * std::sqrt(A) * al;
        double a0 = (A + 1) + (A - 1) * cw + sA;
        b0_ = A * ((A + 1) - (A - 1) * cw + sA) / a0;
        b1_ = 2 * A * ((A - 1) - (A + 1) * cw) / a0;
        b2_ = A * ((A + 1) - (A - 1) * cw - sA) / a0;
        a1_ = -2 * ((A - 1) + (A + 1) * cw) / a0;
        a2_ = ((A + 1) + (A - 1) * cw - sA) / a0;
        x1_ = x2_ = y1_ = y2_ = 0;
        amt_ = 0;
    }

    // Adds the wet sound to buf (n samples); target = the game's tunnel send level (0..1) for this block.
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
    TunnelParams p_;
    std::vector<float> line_[kLines], pre_;
    size_t pos_[kLines] = {};
    double fb_[kLines] = {}, lp_[kLines] = {};
    double damp_ = 0, b0_ = 1, b1_ = 0, b2_ = 0, a1_ = 0, a2_ = 0, x1_ = 0, x2_ = 0, y1_ = 0, y2_ = 0, amt_ = 0;
    int ppos_ = 0;
    double quiet_ = 1e9;
};

}  // namespace fh6
