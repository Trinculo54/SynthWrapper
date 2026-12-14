// Offline check of synth_core.h against the P1 prototype (proto\p2_compare.py drives it).
//
//   synth_test exact  <EngineSynth> <car> <channel> <ctl.csv> <out.f32>
//       ctl.csv: one row per 512-sample block, "rpm,thr,share,acc", the prototype's own control values. Values are
//       interpolated between block centres exactly as the prototype does, so the output should match it sample for sample.
//   synth_test stream <EngineSynth> <car> <channel> <trace.csv> <out.f32>
//       trace.csv: a SynthWrapper capture's blocks (columns rpm, throttle). Runs as in game: Control per block, values
//       ramped from the previous block's. Prints the render time per block.
//   synth_test p3 ...    the Engine and Intake groups' whole chain (see run_p3)
//   synth_test parts ... 0.8.0: every set of a car on its own, and its blow-off, gear lever and reverse sounds (see
//       run_parts)
//   synth_test mix       0.9.0: FH6's mix, the idle follower and the limiter's compressor against FH6's numbers
//   synth_test car ...   0.9.0: a car's Engine and Intake groups whole, with FH6's mix or without (see run_car)
//   synth_test loopgrain <EngineSynth> <car> [even=0]   0.9.0: every set's loops against its granular at steady revs
//       (see run_loopgrain)
//   synth_test replay <EngineSynth> <car> [level=1]   0.9.0: each sweep of the car's Engine set played back through the
//       granular at the revs it was recorded at, under both sets of rules (see run_replay)
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <memory>
#include <sstream>

#include "../src/synth_core.h"

static std::vector<std::vector<double>> read_csv(const char* path, std::vector<std::string>& header) {
    std::vector<std::vector<double>> rows;
    FILE* f = fopen(path, "rb");
    if (!f) return rows;
    char buf[8192];
    bool first = true;
    while (fgets(buf, sizeof buf, f)) {
        std::stringstream ss(buf);
        std::string cell;
        std::vector<double> row;
        std::vector<std::string> names;
        while (std::getline(ss, cell, ',')) {
            while (!cell.empty() && (cell.back() == '\n' || cell.back() == '\r')) cell.pop_back();
            if (first) names.push_back(cell);
            else row.push_back(atof(cell.c_str()));
        }
        if (first) { header = names; first = false; }
        else rows.push_back(row);
    }
    fclose(f);
    return rows;
}

// synth_test replay <EngineSynth> <car> [level=1]
//   0.9.0. A sweep is a recording of the engine running through its revs, cut into engine cycles (grains). Played
//   back at the revs each grain was recorded at, a granular synth should give the recording back. For each sweep of
//   the car's Engine set and each of Tune::rules 0 and 1, the granular alone (no loops, curves or range limits) is
//   driven cycle by cycle through the sweep's own revs, at the recording's pace, at half of it (each grain's revs for
//   two cycles) and at twice (every other grain), and then held at one grain's revs. Prints how often a cycle plays
//   the grain recorded after the last one (nothing to hear at the join), how often the same grain again, how far
//   the grain played is from the one whose revs are asked for, and how much of the output isn't the recorded cycle
//   it is playing (what the joins between cycles add, as a part of the power in dB).
static int run_replay(int argc, char** argv) {
    fh6::Car car;
    std::string err;
    if (!fh6::load_car(fh6::widen(argv[2]), argv[3], car, err)) { fprintf(stderr, "load: %s\n", err.c_str()); return 1; }
    int level = argc > 4 && !strncmp(argv[4], "level=", 6) ? atoi(argv[4] + 6) : 1;
    auto sibling = [&](const std::string&) { return level; };
    const fh6::Set* set = car.pick("Engine", level, sibling);
    if (!set) { fprintf(stderr, "no Engine set\n"); return 1; }
    fh6::Set s2 = *set;
    s2.curves.clear();
    s2.s["RPMBufferZone"] = 0, s2.s["MinRPM"] = 0, s2.s["MaxRPM"] = 1e9, s2.s["ControlValueFactor"] = 1, s2.s["MasterVolume"] = 1;
    printf("%s, set %s: GranuleXFade %.3f, hold walk %g, hold exit %g\n", car.name.c_str(), set->folder.c_str(),
           s2.get("GranuleXFade", 0.05), s2.get("GranularHoldWalkHalfLength", 2), s2.get("GranularHoldExitThreshold", 4));
    for (size_t e = 0; e < s2.emitters.size(); e++) {
        const fh6::Emitter& em = s2.emitters[e];
        if (em.marks.size() < 40) continue;
        int top = em.top;
        printf(" %s sweep: %d grains, %.0f to %.0f rpm\n", em.acc ? "acc" : "dec", top + 1, em.grain_rpm[1], em.grain_rpm[(size_t)top - 1]);
        for (int mode = 0; mode < 4; mode++) {      // the recording's pace, half, twice, held
            for (int rules = 0; rules < 2; rules++) {
                fh6::Voice v;
                v.tune.rules = rules;
                v.bind(&s2, car.redline);
                std::vector<int> ask, got;  // per cycle: the grain whose revs are asked for, the grain played
                int mid = top / 2, cycles = mode == 3 ? 400 : mode == 1 ? 2 * (top - 2) : mode == 2 ? (top - 2) / 2 : top - 2;
                auto grain_of = [&](int k) { return mode == 3 ? mid : mode == 1 ? 1 + k / 2 : mode == 2 ? 1 + 2 * k : 1 + k; };
                double ph = 0, sxy = 0, sxx = 0, syy = 0;
                int k = -1, gi = grain_of(0);
                double rpm = em.grain_rpm[(size_t)gi];
                fh6::Ctl c;
                c.thr = 1, c.share = 1, c.acc = em.acc ? 1 : 0;
                for (;;) {
                    double nx = ph + rpm / fh6::kCycleSamples;
                    if (k < 0 || std::floor(nx) > std::floor(ph)) {  // this sample starts a cycle: its grain's revs
                        if (++k >= cycles) break;
                        gi  = grain_of(k);
                        rpm = em.grain_rpm[(size_t)gi];
                        nx  = ph + rpm / fh6::kCycleSamples;
                        ask.push_back(gi);
                        got.push_back(-2);
                    }
                    ph    = nx;
                    c.rpm = rpm;
                    float o;
                    v.render(&o, 1, c, c);
                    if (got.back() == -2) got.back() = v.grain_now(e);
                    {
                        double frac = ph - std::floor(ph);
                        size_t gp = (size_t)got.back();
                        double want = fh6::read_cubic(em.sweep, em.marks[gp] + frac * (em.marks[gp + 1] - em.marks[gp]), false);
                        sxy += o * want, sxx += (double)o * o, syy += want * want;
                    }
                }
                int n = (int)got.size(), next = 0, same = 0, lo = 1 << 30, hi = -1;
                double off = 0;
                for (int i = 1; i < n; i++) {
                    next += got[(size_t)i] == got[(size_t)i - 1] + 1;
                    same += got[(size_t)i] == got[(size_t)i - 1];
                    off += std::abs(got[(size_t)i] - ask[(size_t)i]);
                    lo = std::min(lo, got[(size_t)i] - ask[(size_t)i]), hi = std::max(hi, got[(size_t)i] - ask[(size_t)i]);
                }
                static const char* const kMode[] = {"the recording's pace", "half the pace", "twice the pace", "held at one grain's revs"};
                printf("   %-24s rules %d: next grain %5.1f%%, same grain %5.1f%%, off the asked grain by %.2f on average (%+d to %+d)",
                       kMode[mode], rules, 100.0 * next / (n - 1), 100.0 * same / (n - 1), off / (n - 1), lo, hi);
                printf(", joins %.1f dB", 10 * std::log10(std::fmax(1 - sxy * sxy / (sxx * syy + 1e-30), 1e-12)));
                if (mode == 3) {
                    printf("; steps:");
                    for (int i = 0; i < 24 && i < n; i++) printf(" %+d", got[(size_t)i] - mid);
                }
                printf("\n");
            }
        }
    }
    return 0;
}

// synth_test p3 <EngineSynth> <car> <inputs.csv> <out-engine.f32> <out-intake.f32> [scalar=0|1] [ntrans=0]
//   inputs.csv: one row per 512-sample block with the game's raw inputs: rpm,thr,clutch,gear,pos_torque,neg_torque
//   [,boost]. Runs the whole in-game chain (Shaper, Control, Voice with one-shots) for the Engine group and the Intake
//   group (Intake set + the Super set, as SynthWrapper 0.4 plays them). Without a boost column, boost = throttle
//   (what the GTD's probe drive showed). ntrans (0.8.0): the gearbox's speed / redline that NormTransmissionRPM
//   curves see, held at this value (0.7.4 ignored those curves, which is what 1 gives where a curve ends at 1).
static int run_p3(int argc, char** argv) {
    fh6::Car car;
    std::string err;
    if (!fh6::load_car(fh6::widen(argv[2]), argv[3], car, err)) { fprintf(stderr, "load: %s\n", err.c_str()); return 1; }
    std::vector<std::string> hdr;
    auto rows = read_csv(argv[4], hdr);
    auto col  = [&](const char* n) { for (size_t i = 0; i < hdr.size(); i++) if (hdr[i] == n) return (int)i; return -1; };
    int c_rpm = col("rpm"), c_thr = col("thr"), c_cl = col("clutch"), c_g = col("gear"), c_pt = col("pos_torque"), c_nt = col("neg_torque");
    int c_b = col("boost"), c_tun = col("tunnel");  // tunnel: the game's tunnel send level (0..1), optional
    if (rows.empty() || c_rpm < 0 || c_thr < 0 || c_cl < 0 || c_g < 0 || c_pt < 0 || c_nt < 0) { fprintf(stderr, "bad inputs csv\n"); return 1; }
    bool scalar = argc < 8 || atoi(argv[7]) != 0;
    double ntrans = argc >= 9 ? atof(argv[8]) : 0;
    const int B = 512;
    const char* names[2] = {"Engine", "Intake"};
    for (int k = 0; k < 2; k++) {
        const fh6::Set* set = car.find(names[k]);
        if (!set) continue;
        const fh6::Set* super = k == 1 ? car.find("Super") : nullptr;
        fh6::Shaper sh;
        fh6::Shaping sp;
        sp.rpm_scalar = scalar ? car.rpm_scalar : 1.0;
        fh6::Control c, c2;
        fh6::Voice v, v2;
        v.bind(set, car.redline);
        if (super) v2.bind(super, car.redline);
        if (k == 0) v.bind_oneshots(&car);
        std::vector<float> out(rows.size() * B), tmp(B);
        fh6::TunnelVerb tv;
        tv.setup(fh6::TunnelParams{});
        fh6::Ctl prev, prev2;
        int ups = 0, cuts = 0, lim_blocks = 0;
        for (size_t i = 0; i < rows.size(); i++) {
            auto& r = rows[i];
            fh6::GameIn in{r[c_rpm], r[c_thr], r[c_cl], r[c_pt], r[c_nt], (int)r[c_g], c_b >= 0 ? r[c_b] : r[c_thr]};
            double rpm, thr;
            fh6::Events ev;
            double dt = B / fh6::kRate;
            sh.step(in, dt, sp, set->get("LimiterBlendDuration", 200) / 1000.0, rpm, thr, ev);
            fh6::Ctl cur = c.step(*set, v.tune, rpm, thr, dt, sh.boost());
            cur.ntrans = ntrans;
            if (i == 0) prev = cur;
            v.on_block(ev, rpm);
            v.render(out.data() + i * B, B, prev, cur);
            prev = cur;
            if (super) {
                fh6::Ctl cur2 = c2.step(*super, v2.tune, rpm, thr, dt, sh.boost());
                cur2.ntrans = ntrans;
                if (i == 0) prev2 = cur2;
                v2.on_block(ev, rpm);
                v2.render(tmp.data(), B, prev2, cur2);
                for (int j = 0; j < B; j++) out[i * B + j] += tmp[j];
                prev2 = cur2;
            }
            if (c_tun >= 0) tv.process(out.data() + i * B, B, r[c_tun]);
            ups += ev.upshift;
            cuts += ev.cut;
            lim_blocks += ev.limiter > 0;
        }
        FILE* f = fopen(argv[5 + k], "wb");
        if (!f) return 1;
        fwrite(out.data(), 4, out.size(), f);
        fclose(f);
        printf("%s: %zu blocks, %d upshifts, %llu cracks, %llu backfires, %llu throttle stabs, %d fuel-cut blocks, %d blocks with "
               "the limiter on (rpm scalar %.2f)%s\n", names[k], rows.size(), ups, (unsigned long long)v.cracks_played,
               (unsigned long long)v.backfires_played, (unsigned long long)v.stabs_played, cuts, lim_blocks, sp.rpm_scalar,
               super ? ", with the supercharger" : "");
    }
    return 0;
}

static double db(double x) { return x > 1e-9 ? 20 * std::log10(x) : -180.0; }

// synth_test parts <EngineSynth> <car> <inputs.csv> <out-prefix> [level=1]
//   0.8.0. Renders each of the car's sets that plays at `level` on its own, driven as SynthWrapper drives it
//   (fh6::drive_set: by the engine's revs, the gearbox's output shaft or the turbo's speed), to
//   <out-prefix>-<n>-<channel>.f32, and the blow-off valve, gear lever and reverse tone to <out-prefix>-shots.f32.
//   inputs.csv as for p3, plus the optional columns trans_rpm, gear_ratio and turbo (a 0.8.0 capture has them).
//   Without trans_rpm the shaft's speed is made up from the revs and the gear (typical ratios): enough to hear the
//   whine move, not the car's own gearing.
static int run_parts(int argc, char** argv) {
    fh6::Car car;
    std::string err;
    if (!fh6::load_car(fh6::widen(argv[2]), argv[3], car, err)) { fprintf(stderr, "load: %s\n", err.c_str()); return 1; }
    std::vector<std::string> hdr;
    auto rows = read_csv(argv[4], hdr);
    auto col  = [&](const char* n) { for (size_t i = 0; i < hdr.size(); i++) if (hdr[i] == n) return (int)i; return -1; };
    int c_rpm = col("rpm"), c_thr = col("thr"), c_cl = col("clutch"), c_g = col("gear"), c_pt = col("pos_torque"), c_nt = col("neg_torque");
    int c_b = col("boost"), c_tr = col("trans_rpm"), c_gr = col("gear_ratio"), c_tu = col("turbo");
    if (rows.empty() || c_rpm < 0 || c_thr < 0 || c_cl < 0 || c_g < 0 || c_pt < 0 || c_nt < 0) { fprintf(stderr, "bad inputs csv\n"); return 1; }
    const std::string prefix = argv[5];
    int level = argc >= 7 ? atoi(argv[6]) : 1;
    const int B = 512;
    const double dt = B / fh6::kRate;
    static const double kRatio[10] = {3.5, 3.5, 2.2, 1.6, 1.25, 1.0, 0.82, 0.7, 0.6, 0.5};
    auto game = [&](size_t i) {
        auto& r = rows[i];
        fh6::GameIn in{r[c_rpm], r[c_thr], r[c_cl], r[c_pt], r[c_nt], (int)r[c_g], c_b >= 0 ? r[c_b] : r[c_thr]};
        int g         = in.gear < 0 ? 0 : in.gear > 9 ? 9 : in.gear;
        in.trans_rpm  = c_tr >= 0 ? r[c_tr] : in.rpm / kRatio[g];
        in.gear_ratio = c_gr >= 0 ? r[c_gr] : kRatio[g];
        in.turbo      = c_tu >= 0 ? r[c_tu] : -1;
        return in;
    };
    auto save = [&](const std::string& path, const std::vector<float>& x) {
        FILE* f = fopen(path.c_str(), "wb");
        if (!f) return false;
        fwrite(x.data(), 4, x.size(), f);
        fclose(f);
        return true;
    };
    auto level_of = [&](const std::vector<float>& x, double& peak, double& rms) {
        double sum = 0;
        peak       = 0;
        for (float s : x) {
            double a = std::fabs((double)s);
            if (a > peak) peak = a;
            sum += (double)s * s;
        }
        rms = x.empty() ? 0 : std::sqrt(sum / x.size());
    };
    printf("%s: %zu sets, redline %.0f, rpm scalar %.2f; level %d, %zu blocks (%.1f s), shaft speed %s, turbo speed %s\n",
           car.name.c_str(), car.sets.size(), car.redline, car.rpm_scalar, level, rows.size(), rows.size() * dt,
           c_tr >= 0 ? "from the csv" : "made up from revs and gear", c_tu >= 0 ? "from the csv" : "from the spool model");
    int n = 0;
    for (auto& set : car.sets) {
        ++n;
        if (level < set.lvl_lo || level > set.lvl_hi) {
            printf("  %d %s: not at level %d (plays at %d..%d)\n", n, set.channel.c_str(), level, set.lvl_lo, set.lvl_hi);
            continue;
        }
        int src      = fh6::src_of(&set);
        double scale = src == 2 ? fh6::top_of(&set) : 1;
        fh6::Shaper sh;
        fh6::Shaping sp;
        sp.rpm_scalar = car.rpm_scalar;
        fh6::Control c;
        fh6::Spool spool;
        fh6::Voice v;
        v.bind(&set, car.redline);
        std::vector<float> out(rows.size() * B);
        fh6::Ctl prev;
        double trans = 0, lo = 1e18, hi = -1e18, vmin = 1e18, vmax = -1e18;
        for (size_t i = 0; i < rows.size(); i++) {
            fh6::GameIn in = game(i);
            double rpm, thr;
            fh6::Events ev;
            sh.step(in, dt, sp, set.get("LimiterBlendDuration", 200) / 1000.0, rpm, thr, ev);
            fh6::Drive d;
            d.rpm     = rpm;
            d.thr     = thr;
            d.dt      = dt;
            d.boost   = sh.boost();
            d.nrpm    = fh6::clamp01(rpm / car.redline);
            double tr = std::fabs(in.trans_rpm);
            trans     = i == 0 ? tr : trans + (tr - trans) * (1 - std::exp(-dt / sp.rpm_tau));
            d.trans   = trans;
            d.ntrans  = fh6::clamp01(trans / car.redline);
            d.game_turbo = in.turbo;
            d.shift_ms   = sh.since_shift_done_ms();
            fh6::Ctl cur = fh6::drive_set(set, src, scale, c, spool, v.tune, d);
            if (i == 0) prev = cur;
            v.on_block(ev, rpm);
            v.render(out.data() + i * B, B, prev, cur);
            prev = cur;
            lo   = cur.rpm < lo ? cur.rpm : lo;
            hi   = cur.rpm > hi ? cur.rpm : hi;
            vmin = cur.vol < vmin ? cur.vol : vmin;
            vmax = cur.vol > vmax ? cur.vol : vmax;
        }
        double peak, rms;
        level_of(out, peak, rms);
        size_t loops = 0;
        for (auto& e : set.emitters) loops += e.loops.size();
        char name[64];
        snprintf(name, sizeof name, "-%d-%s.f32", n, set.channel.c_str());
        printf("  %d %s (%s, %zu emitters, %zu loops, levels %d..%d): driven by %s %.0f..%.0f (factor %.2f, MinRPM %.0f, MaxRPM "
               "%.0f%s), shift volume %.2f..%.2f, peak %.1f dBFS, rms %.1f dBFS%s\n", n, set.channel.c_str(),
               set.folder.c_str(), set.emitters.size(), loops, set.lvl_lo, set.lvl_hi, set.control.c_str(), lo, hi,
               set.get("ControlValueFactor", 1), set.get("MinRPM", 0), set.get("MaxRPM", 0),
               src == 2 ? (", a speed of 1 = " + std::to_string((int)scale)).c_str() : "", vmin, vmax, db(peak), db(rms),
               save(prefix + name, out) ? "" : " (couldn't write the file)");
    }

    // the blow-off valve, the gear lever (the outside sounds) and the reverse tone
    {
        for (auto& b : car.bovs)
            printf("  blow-off bank: %s, levels %d..%d, %s, %zu sounds (%s)\n", b.kind ? "centrifugal" : "turbo", b.lo, b.hi,
                   b.size == 0 ? "small" : b.size == 2 ? "large" : "medium", b.shots.size(), b.dir.c_str());
        int kind = car.bov_bank(0, level) ? 0 : car.bov_bank(1, level) ? 1 : -1;
        const fh6::Car::Bank* sized[3] = {nullptr, nullptr, nullptr};
        if (kind >= 0)
            for (int i = 0; i < 3; i++) sized[i] = car.bov_bank(kind, level, i);
        fh6::Shaper sh;
        fh6::Shaping sp;
        sp.rpm_scalar = car.rpm_scalar;
        fh6::Shots bov, lever;
        fh6::LoopTone tone;
        std::vector<float> out(rows.size() * B);
        int by_size[3] = {0, 0, 0}, changes = 0, rev = 0;
        uint32_t rng = 12345;
        for (size_t i = 0; i < rows.size(); i++) {
            fh6::GameIn in = game(i);
            double rpm, thr;
            fh6::Events ev;
            sh.step(in, dt, sp, 0.2, rpm, thr, ev);
            float* o = out.data() + i * B;
            if (ev.bov > 0) {
                int size = ev.bov_boost >= 0.80 ? 2 : ev.bov_boost >= 0.55 ? 1 : 0;  // SynthWrapper's defaults
                ++by_size[size];
                if (kind >= 0 && sized[size] && !sized[size]->shots.empty()) {
                    rng = rng * 1664525u + 1013904223u;
                    bov.play(&sized[size]->shots[(rng >> 16) % sized[size]->shots.size()], ev.bov);
                }
            }
            bov.add(o, B, 1.0);
            if (ev.gear_change) {
                ++changes;
                if (!car.gears_out.empty()) {
                    rng = rng * 1664525u + 1013904223u;
                    lever.play(&car.gears_out[(rng >> 16) % car.gears_out.size()], 1.0);
                }
            }
            lever.add(o, B, 0.4);
            if (!car.avas.empty()) tone.add(o, B, car.avas[0], ev.reverse, 0.5);
            rev += ev.reverse;
        }
        double peak, rms;
        level_of(out, peak, rms);
        printf("  shots: blow-offs %d small, %d medium, %d large (%s bank; %llu played), %d gear changes (%llu lever sounds of "
               "%zu outside, %zu inside), %d blocks in reverse (%s), peak %.1f dBFS, rms %.1f dBFS%s\n", by_size[0], by_size[1],
               by_size[2], kind < 0 ? "no" : kind ? "centrifugal" : "turbo", (unsigned long long)bov.played, changes,
               (unsigned long long)lever.played, car.gears_out.size(), car.gears_in.size(), rev,
               car.avas.empty() ? "no reverse tone" : "a reverse tone", db(peak), db(rms),
               save(prefix + "-shots.f32", out) ? "" : " (couldn't write the file)");
    }
    return 0;
}

// synth_test mix
//   0.9.0. FH6's mix (fh6::mix, fh6::Mix), the idle follower and the limiter's compressor against the numbers read
//   from FH6's event bank. Returns 1 at the first that is off.
static int run_mix() {
    using namespace fh6;
    int bad = 0;
    auto expect = [&](const char* what, double got, double want, double tol = 0.01) {
        if (std::fabs(got - want) > tol) {
            fprintf(stderr, "mix: %s is %.4f, not %.4f\n", what, got, want);
            ++bad;
        }
    };
    // the levels by upgrade and by camera, at the points the bank gives
    expect("turbo level 1, full throttle", mix::turbo_db(1, 1), -18);
    expect("turbo level 2", mix::turbo_db(2, 1), -15);
    expect("turbo level 3", mix::turbo_db(3, 1), -12);
    expect("turbo off the throttle", mix::turbo_db(3, 0), -54);
    expect("dsc level 3, cockpit", mix::dsc_db(3, 2), -13);
    expect("dsc level 0, bonnet", mix::dsc_db(0, 1), -10);
    expect("csc level 3, chase, no boost", mix::csc_db(3, 3, 0), -6);
    expect("csc level 3, chase, boost 0.7", mix::csc_db(3, 3, 0.6991), -6);
    expect("csc level 3, chase, full boost", mix::csc_db(3, 3, 1), -21);
    expect("turbo blow-off level 1, chase", mix::bov_db(false, 1, 3), -21);
    expect("turbo blow-off level 3, cockpit", mix::bov_db(false, 3, 2), -19);
    expect("csc blow-off level 2, chase", mix::bov_db(true, 2, 3), -15);
    expect("gearbox stock, chase", mix::trans_db(0, 3), -12);
    expect("gearbox sport, cockpit", mix::trans_db(2, 2), -1.992);
    expect("gearbox race, bonnet", mix::trans_db(3, 1), 3);
    expect("exhaust at idle", mix::exhaust_db(0, 0), 6);
    expect("exhaust above idle", mix::exhaust_db(0, 0.0996), 0);
    expect("exhaust, engine braking", mix::exhaust_db(-1, 1), 3);
    expect("exhaust, half engine braking", mix::exhaust_db(-0.49975, 1), 1.5);
    expect("engine off the throttle", mix::engine_db(0), -2);
    expect("engine at full throttle", mix::engine_db(1), 1);
    expect("master at 1000 rpm", mix::master_db(1000), 3);
    expect("master at 8000 rpm", mix::master_db(8000), 0);
    expect("backfire, stock exhaust, chase", mix::backfire_db(0, 3), -1);
    expect("backfire, race exhaust, cockpit", mix::backfire_db(3, 2), 5);
    expect("lever outside at idle", mix::lever_out_db(0), -21);
    expect("lever outside at the redline", mix::lever_out_db(1), -29);
    expect("upshift at 5000 rpm, foot down, chase", mix::shift_db(5000, 1, 3), -9);
    expect("upshift at 7000 rpm, cockpit", mix::shift_db(7000, 1, 2), -6);
    expect("upshift at 3000 rpm", mix::shift_db(3000, 1, 3), -51);
    expect("upshift off the throttle", mix::shift_db(6000, 0, 3), -51);
    expect("upshift at half throttle", mix::shift_db(6000, 0.5, 3), -30);
    expect("upshift's backfire, stock gearbox", mix::shift_backfire_db(0), 6);
    expect("upshift's backfire, race gearbox", mix::shift_backfire_db(3), 10);
    expect("upshift's backfire pitch, stock gearbox", mix::shift_backfire_semitones(1), -4);
    expect("upshift's backfire pitch, race gearbox", mix::shift_backfire_semitones(3), 0);
    expect("overrun at 6000 rpm, race exhaust", mix::overrun_db(6000, 3), -1);
    expect("overrun at 1500 rpm, stock exhaust", mix::overrun_db(1500, 0), -26);
    expect("overrun pitch at 1500 rpm", mix::overrun_semitones(1500), -7);
    expect("overrun pitch at 6000 rpm", mix::overrun_semitones(6000), 0);
    expect("overrun muffling, stock exhaust", mix::overrun_bright_db(0), -27);
    expect("overrun muffling, race exhaust", mix::overrun_bright_db(3), -6);
    expect("overrun chance, no turbo", mix::overrun_chance(0), 0.1);
    expect("overrun chance, sport turbo", mix::overrun_chance(2), 0.55);
    expect("overrun chance, race turbo", mix::overrun_chance(3), 1);
    expect("four semitones down", mix::semitones(-4), 0.793701, 1e-5);
    {   // the rise with the revs is early (most of it by the middle), and never falls
        double mid = mix::shift_db(4000, 1, 3), last = -100;
        if (!(mid > -30 && mid < -9)) { fprintf(stderr, "mix: an upshift at 4000 rpm is %.2f dB\n", mid); ++bad; }
        for (double x = 2500; x <= 7000; x += 100) {
            double v = mix::shift_db(x, 1, 3);
            if (v < last - 1e-9) { fprintf(stderr, "mix: the upshift's level falls at %.0f rpm\n", x); ++bad; }
            last = v;
        }
    }
    // the bends: a negative shape moves early, a positive one late, both between their ends
    double t_early = mix::turbo_db(1, 0.25) + 18, t_mid = -42 * 0.75;
    if (!(t_early > t_mid && t_early < 0)) { fprintf(stderr, "mix: the turbo's throttle curve doesn't rise early (%.2f)\n", t_early); ++bad; }
    if (!(mix::engine_db(0.5) < -0.5 && mix::engine_db(0.5) > -2)) { fprintf(stderr, "mix: the engine's throttle curve doesn't rise late\n"); ++bad; }
    for (double x = 0, last = 4; x <= 9000; x += 250) {  // master: never rising with the revs
        double v = mix::master_db(x);
        if (v > last + 1e-9 || v < 0 || v > 3) { fprintf(stderr, "mix: master at %.0f rpm is %.3f\n", x, v); ++bad; }
        last = v;
    }
    // Mix::of: with nothing asked of it (full throttle, high revs, no engine braking, chase) the engine's side is +1 dB
    MixIn in;
    in.rpm = 8000, in.thr = 1, in.idle_nrpm = 1, in.nrpm = 1;
    Mix m = Mix::of(in);
    expect("Mix engine", 20 * std::log10(m.engine), 1);
    expect("Mix exhaust", 20 * std::log10(m.exhaust), 0);
    expect("Mix merged", 20 * std::log10(m.merged), 0.5);
    expect("Mix master", 20 * std::log10(m.master), 0);
    expect("Mix turbo (level 1)", 20 * std::log10(m.turbo), -17);
    Mix none;
    if (none.crack != 1 || none.bang != 0 || none.overrun != 0) {
        fprintf(stderr, "mix: an untouched Mix plays an upshift bang or overrun pops\n");
        ++bad;
    }
    expect("Mix upshift bang (stock gearbox, 8000 rpm, foot down)", 20 * std::log10(m.bang), -3);
    expect("Mix gear crack", 20 * std::log10(m.crack), -9);
    expect("Mix overrun (stock exhaust, 8000 rpm)", 20 * std::log10(m.overrun), -12);
    in.shift_thr = 0;
    expect("Mix upshift bang, throttle lifted for the last 0.4 s", 20 * std::log10(Mix::of(in).bang), -45);
    in.shift_thr = -1;
    // a car that isn't the player's: the points FH6's events for one give
    expect("other car's turbo, stock, foot down, no boost", mix::other_turbo_db(0, 1, 0), -3);
    expect("other car's turbo, race", mix::other_turbo_db(3, 1, 0.5), 3);
    expect("other car's turbo, race, full boost", mix::other_turbo_db(3, 1, 1), -12);
    expect("other car's turbo off the throttle", mix::other_turbo_db(2, 0, 0), -41);
    expect("other car's dsc, race", mix::other_dsc_db(3), -13);
    expect("other car's dsc, stock", mix::other_dsc_db(0), -16);
    expect("other car's csc, race", mix::other_csc_db(3), -6);
    expect("other car's turbo blow-off, street", mix::other_bov_db(false, 1), -13);
    expect("other car's turbo blow-off, race", mix::other_bov_db(false, 3), -9);
    expect("other car's csc blow-off, sport", mix::other_bov_db(true, 2), -19);
    expect("other car's gearbox whine", mix::other_trans_db(), -6);
    expect("other car's backfire, stock exhaust", mix::other_backfire_db(0), 6);
    expect("other car's backfire, race exhaust", mix::other_backfire_db(3), 9);
    expect("other car's gear lever", mix::other_lever_db(), -9);
    expect("other car's upshift at 5000 rpm, foot down", mix::other_shift_db(5000, 1), -27);
    expect("other car's upshift at 3000 rpm", mix::other_shift_db(3000, 1), -42);
    {
        MixIn o = in;  // 8000 rpm, foot down
        o.other = true, o.neg_torque = -1, o.idle_nrpm = 0, o.cam_level = 3, o.rpm = 1000, o.thr = 0;
        o.turbo_level = 2, o.trans_level = 3, o.exhaust_level = 3;
        Mix x = Mix::of(o);  // at idle on engine braking with a race camshaft: nothing lifted, no lope
        expect("other car: engine", 20 * std::log10(x.engine), 0);
        expect("other car: exhaust", 20 * std::log10(x.exhaust), 0);
        expect("other car: merged", 20 * std::log10(x.merged), 0);
        expect("other car: master", 20 * std::log10(x.master), 0);
        expect("other car: gearbox whine, race gearbox", 20 * std::log10(x.trans), -6);
        expect("other car: backfire, race exhaust", 20 * std::log10(x.backfire), 9);
        expect("other car: lope", x.lope.wet, 0);
        expect("other car: upshift bang", x.bang, 0);
        o.rpm = 8000, o.thr = 1, o.boost = 0;
        x = Mix::of(o);
        expect("other car: turbo, sport, foot down", 20 * std::log10(x.turbo), 1);
        expect("other car: gear crack at 8000 rpm", 20 * std::log10(x.crack), -27);
        expect("other car: overrun (race exhaust, 8000 rpm)", 20 * std::log10(x.overrun), -1);
        // changing hands: half way is half way in every gain, and all the way is the other mix
        o.other = false, o.rpm = 1000, o.thr = 0;
        Mix a = Mix::of(o), b = a;
        o.other = true;
        Mix c = Mix::of(o);
        b.toward(c, 0.5);
        expect("half way: exhaust", b.exhaust, 0.5 * (a.exhaust + c.exhaust), 1e-9);
        expect("half way: gearbox whine", b.trans, 0.5 * (a.trans + c.trans), 1e-9);
        expect("half way: lope", b.lope.wet, 0.5 * a.lope.wet, 1e-9);
        if (!(a.lope.wet > 0)) { fprintf(stderr, "mix: the player's car has no lope at idle with a race camshaft\n"); ++bad; }
        b = a;
        b.toward(c, 1);
        expect("all the way: exhaust", b.exhaust, c.exhaust, 1e-12);
        expect("all the way: turbo", b.turbo, c.turbo, 1e-12);
        expect("all the way: lope", b.lope.wet, 0, 1e-12);
    }
    {  // FH6's low cut: the numbers it is fitted to, and that the filter as it runs has the gain the formula gives
        using fh6::LowCut;
        expect("low cut alone at 26.5 Hz", LowCut::db_at(26.5, 2), -28.6, 0.1);
        expect("low cut alone at 53 Hz", LowCut::db_at(53, 2), -3.1, 0.1);
        expect("low cut alone at 80 Hz", LowCut::db_at(80, 2), -0.2, 0.1);
        expect("low cut alone at 160 Hz", LowCut::db_at(160, 2), 0.0, 0.2);  // (+0.13 at most, near 130 Hz: the Q's)
        expect("FH2's own filter at 26.5 Hz", LowCut::fh2_bus_db(26.5), -10.0, 0.1);
        expect("FH2's own filter at 53 Hz", LowCut::fh2_bus_db(53), -5.2, 0.1);
        expect("FH2's own filter at 80 Hz", LowCut::fh2_bus_db(80), -3.0, 0.1);
        expect("low cut for FH2 at 26.5 Hz", LowCut::db_at(26.5, 1), -18.5, 0.1);
        expect("low cut for FH2 at 53 Hz", LowCut::db_at(53, 1), 2.1, 0.1);
        expect("low cut for FH2 at 80 Hz", LowCut::db_at(80, 1), 2.8, 0.1);
        expect("low cut for FH2 at 160 Hz", LowCut::db_at(160, 1), 1.1, 0.1);
        expect("low cut for FH2 at 1 kHz", LowCut::db_at(1000, 1), 0.0, 0.05);
        auto level_db = [](const std::vector<float>& x) {  // of the last two seconds (settled), against a 0.25 sine
            double sum = 0;
            for (size_t i = x.size() - 2 * 48000; i < x.size(); i++) sum += (double)x[i] * x[i];
            return 10 * std::log10(sum / (2 * 48000) / (0.25 * 0.25 / 2));
        };
        for (int mode : {1, 2}) {
            for (double hz : {20.0, 26.5, 40.0, 53.0, 80.0, 160.0, 1000.0}) {
                LowCut lc;
                std::vector<float> x(4 * 48000);
                for (size_t i = 0; i < x.size(); i++) x[i] = (float)(0.25 * std::sin(2 * 3.14159265358979 * hz * i / fh6::kRate));
                for (size_t i = 0; i < x.size(); i += 512) lc.process(x.data() + i, 512, mode);
                char name[80];
                snprintf(name, sizeof name, "low cut mode %d, a %g Hz tone through it", mode, hz);
                expect(name, level_db(x), LowCut::db_at(hz, mode), 0.05);
                if (mode != 1) continue;
                // ... and then through a filter like FH2's own (one 6 dB section at 80 Hz): FH6's cut alone is left
                const double k = std::tan(3.14159265358979 * LowCut::kFh2BusHz / fh6::kRate), g = 1 / (1 + k), a = (1 - k) / (1 + k);
                double x1 = 0, y1 = 0;
                for (auto& v : x) {
                    double y = g * (v - x1) + a * y1;
                    x1 = v, y1 = y, v = (float)y;
                }
                snprintf(name, sizeof name, "low cut mode 1 and FH2's filter after it, %g Hz", hz);
                expect(name, level_db(x), LowCut::db_at(hz, 2), 0.05);
            }
        }
        // off: not a sample changed; and switched off after being on, the sound is back whole within 80 ms
        LowCut lc;
        std::vector<float> x(48000), y;
        for (size_t i = 0; i < x.size(); i++) x[i] = (float)(0.25 * std::sin(2 * 3.14159265358979 * 30 * i / fh6::kRate));
        y = x;
        for (size_t i = 0; i + 512 <= y.size(); i += 512) lc.process(y.data() + i, 512, 0);
        if (y != x) { fprintf(stderr, "mix: the low cut, off, changed the sound\n"); ++bad; }
        for (size_t i = 0; i + 512 <= y.size() / 2; i += 512) lc.process(y.data() + i, 512, 1);
        size_t from = (y.size() / 2 / 512) * 512, done = from + 8 * 512;  // 8 blocks: 85 ms
        for (size_t i = from; i + 512 <= y.size(); i += 512) lc.process(y.data() + i, 512, 0);
        for (size_t i = done; i + 512 <= y.size(); i++)
            if (y[i] != x[i]) { fprintf(stderr, "mix: the low cut didn't let go after it was switched off\n"); ++bad; break; }
        // FH6's equalisers (twenty-sixth build): the master steps and the exhaust's, at their own frequencies (a shelf
        // gives half its gain at its corner), and a tone through each as the response says
        {
            const Fh6Eq master(Fh6Eq::kMaster), exhaust(Fh6Eq::kExhaust);
            expect("master steps at 120 Hz", master.db_at(120), -1.5, 0.05);
            expect("master steps at 1 kHz", master.db_at(1000), 0.0, 0.1);
            expect("master steps at 8 kHz", master.db_at(8000), 1.0, 0.15);
            expect("master steps at 16 kHz", master.db_at(16000), 1.8, 0.2);
            expect("exhaust's at 100 Hz", exhaust.db_at(100), 0.0, 0.05);
            expect("exhaust's at 1 kHz", exhaust.db_at(1000), 0.5, 0.1);
            expect("exhaust's at 4.5 kHz", exhaust.db_at(4500), 0.75, 0.15);
            expect("exhaust's at 12 kHz", exhaust.db_at(12000), 1.4, 0.15);
            const Fh6Eq tone(Fh6Eq::kTone);  // the thirty-third build's brightness
            expect("brightness at 60 Hz", tone.db_at(60), 0.0, 0.2);
            expect("brightness at 350 Hz", tone.db_at(350), 1.75, 0.1);
            expect("brightness at 2 kHz", tone.db_at(2000), 3.5, 0.1);
            expect("brightness at 12 kHz", tone.db_at(12000), 3.5, 0.05);
            for (int kind : {0, 1, 2}) {
                for (double hz : {60.0, 120.0, 1000.0, 4500.0, 8000.0, 12000.0}) {
                    Fh6Eq eq(kind == 2 ? Fh6Eq::kTone : kind ? Fh6Eq::kMaster : Fh6Eq::kExhaust);
                    std::vector<float> t(4 * 48000);
                    for (size_t i = 0; i < t.size(); i++) t[i] = (float)(0.25 * std::sin(2 * 3.14159265358979 * hz * i / fh6::kRate));
                    for (size_t i = 0; i < t.size(); i += 512) eq.process(t.data() + i, 512, true);
                    char name[80];
                    snprintf(name, sizeof name, "%s equaliser, a %g Hz tone through it", kind == 2 ? "brightness" : kind ? "master" : "exhaust", hz);
                    expect(name, level_db(t), eq.db_at(hz), 0.05);
                }
            }
            Fh6Eq eq;
            std::vector<float> t = x;
            for (size_t i = 0; i + 512 <= t.size(); i += 512) eq.process(t.data() + i, 512, false);
            if (t != x) { fprintf(stderr, "mix: the equaliser, off, changed the sound\n"); ++bad; }
        }
        // a silence after sound: the filter runs down and its sums are cleared, nothing odd comes out
        std::vector<float> z(4 * 48000, 0.0f);
        for (size_t i = 0; i < 4800; i++) z[i] = 0.25f;
        LowCut lz;
        for (size_t i = 0; i + 512 <= z.size(); i += 512) lz.process(z.data() + i, 512, 1);
        for (size_t i = 3 * 48000; i < z.size(); i++)
            if (!(std::fabs(z[i]) < 1e-12f)) { fprintf(stderr, "mix: the low cut didn't settle to silence\n"); ++bad; break; }
    }
    if (none.master != 1 || none.engine != 1 || none.exhaust != 1 || none.merged != 1 || none.turbo != 1 || none.dsc != 1 ||
        none.csc != 1 || none.trans != 1 || none.bov != 1 || none.cbov != 1 || none.backfire != 1 || none.lever_out != 1) {
        fprintf(stderr, "mix: an untouched Mix isn't all ones\n");
        ++bad;
    }
    // the idle follower: starts from the lowest recorded revs, follows the lowest seen; engine braking eased, held
    // through the limiter's fuel cuts
    MixFollow f;
    f.step(900, 0, false, 7000, 1500, 0.01);
    expect("idle, first guess", f.idle, 900);
    for (int i = 0; i < 100; i++) f.step(820, -1, false, 7000, 1500, 0.01);
    expect("idle, lowest seen", f.idle, 820);
    expect("idle revs, normalised", f.idle_nrpm(820, 7000), 0);
    expect("engine braking after a second", f.neg, -1, 0.001);
    for (int i = 0; i < 100; i++) f.step(7000, 0, true, 7000, 1500, 0.01);
    expect("engine braking held on the limiter", f.neg, -1, 0.001);
    // the rev limiter from the engine's own sound: FH2's fuel cuts as the game showed them (about 47 ms in every
    // 138, the revs dropping about 320 rpm in each). Held (as before), the throttle stays up and the revs hardly
    // move; passed on, the throttle shuts in every cut and is back between them, the revs follow most of the drop,
    // and the acc/dec blend is asked to keep up. Either way it counts as the limiter, and nothing reads as a lift.
    for (int pass = 0; pass < 2; pass++) {
        Shaper sh;
        Shaping sp;
        sp.cut_through = pass == 1;
        double dt = 512 / kRate, rpm = 0, thr = 0, lo = 1, hi = 0, rlo = 1e9, rhi = 0, tau = 0, lim = 0;
        bool lift = false;
        Events ev;
        for (int i = 0; i < 400; i++) {
            int k    = i % 13;
            bool cut = i >= 100 && k < 4;
            GameIn in{};
            in.rpm = i < 100 ? 7500 : k < 4 ? 7550 - 80.0 * (k + 1) : 7230 + 320.0 * (k - 3) / 9, in.thr = cut ? 0.5 : 1.0;
            in.gear = 3, in.pos_torque = cut ? 0 : 0.75, in.neg_torque = cut ? -1 : 0, in.boost = 1;
            sh.step(in, dt, sp, 0.2, rpm, thr, ev);
            lift = lift || ev.backfire || ev.overrun || ev.off_throttle || ev.throttle_stab;
            if (i < 200) continue;
            lo = std::fmin(lo, thr), hi = std::fmax(hi, thr), rlo = std::fmin(rlo, rpm), rhi = std::fmax(rhi, rpm);
            tau = std::fmax(tau, ev.accdec_tau), lim = ev.limiter;
        }
        if (pass == 0 ? !(lo > 0.95 && rhi - rlo < 80 && tau == 0) : !(lo < 0.05 && hi > 0.9 && rhi - rlo > 150 && tau > 0)) {
            fprintf(stderr, "mix: the limiter %s: throttle %.2f to %.2f, revs moving %.0f rpm, acc/dec easing %.3f s\n",
                    pass ? "passed on" : "held", lo, hi, rhi - rlo, tau);
            ++bad;
        }
        if (lim != 1 || lift) { fprintf(stderr, "mix: the limiter %s: limiter %.2f, a lift read %d\n", pass ? "passed on" : "held", lim, lift); ++bad; }
        if (pass == 1) {  // the Rev limiter slider at 0: the throttle held again
            Shaper s2;
            sp.cut_depth = 0;
            double l2 = 1;
            for (int i = 0; i < 300; i++) {
                bool cut = i % 13 < 4;
                GameIn in{};
                in.rpm = 7500, in.thr = cut ? 0.5 : 1.0, in.gear = 3, in.pos_torque = cut ? 0 : 0.75, in.neg_torque = cut ? -1 : 0;
                s2.step(in, dt, sp, 0.2, rpm, thr, ev);
                if (i > 100) l2 = std::fmin(l2, thr);
            }
            if (!(l2 > 0.95)) { fprintf(stderr, "mix: the limiter passed on at depth 0: throttle down to %.2f\n", l2); ++bad; }
        }
    }
    // the compressor: nothing in, nothing done; a full-scale key takes (0 + 15.5) * 3/4 = 11.6 dB off; under the
    // threshold nothing; 50 ms after the key stops it is back within 0.1 dB
    Ducker d;
    double g = 1;
    for (int i = 0; i < 4800; i++) g = d.step(0, 1);
    expect("ducker, silent key", g, 1, 0);
    for (int i = 0; i < 4800; i++) g = d.step(1.0, 1);
    expect("ducker, full-scale key (dB)", 20 * std::log10(g), -11.625, 0.01);
    for (int i = 0; i < 2400; i++) g = d.step(0, 1);
    expect("ducker, 50 ms after the key (dB)", 20 * std::log10(g), 0, 0.1);
    Ducker d2;
    for (int i = 0; i < 4800; i++) g = d2.step(0.16, 1);
    expect("ducker, key under the threshold", g, 1, 0);
    Ducker d3;
    for (int i = 0; i < 4800; i++) g = d3.step(1.0, 0.4);
    expect("ducker at depth 0.4 (dB)", 20 * std::log10(g), -4.65, 0.01);
    // The upshift's bang and the overrun's pops, on a voice with one made-up backfire sound (an 8 kHz tone, a tenth
    // of a second) and a set that plays nothing: the output is those sounds alone.
    {
        Car car;
        car.backfires.emplace_back(4800);
        for (int i = 0; i < 4800; i++) car.backfires[0][(size_t)i] = (float)(8000.0 * std::sin(2 * 3.14159265358979 * 8000.0 * i / kRate));
        Set set;
        const int B = 480;
        std::vector<float> out(B);
        auto run = [&](Voice& v, int blocks, bool upshift_first, bool overrun) {
            double sum = 0;
            Ctl c{3000, 0, 0, 0, 0};
            for (int i = 0; i < blocks; i++) {
                Events ev;
                ev.upshift = upshift_first && i == 0;
                ev.overrun = overrun;
                v.on_block(ev, 3000);
                v.render(out.data(), B, c, c);
                for (float x : out) sum += (double)x * x;
            }
            return std::sqrt(sum / ((double)blocks * B));
        };
        auto fresh = [&](Voice& v) {
            v.bind(&set, 7000);
            v.bind_oneshots(&car);
        };
        Voice off;
        fresh(off);
        if (run(off, 100, true, true) != 0 || off.bangs_played || off.overrun_pops) { fprintf(stderr, "mix: a voice not asked for them plays an upshift bang or overrun pops\n"); ++bad; }
        Voice bang;
        fresh(bang);
        bang.bang_gain = 0.5;
        double r = run(bang, 10, true, false);  // 0.1 s: the sound's length, at half level
        if (bang.bangs_played != 1 || bang.overrun_pops != 0) { fprintf(stderr, "mix: one upshift made %llu bang(s)\n", (unsigned long long)bang.bangs_played); ++bad; }
        expect("upshift bang level (dBFS)", db(r), db(0.5 * 8000 / 32768.0 / std::sqrt(2.0)), 1.0);
        run(bang, 5, false, false);  // lower in pitch, it lasts a little longer
        if (run(bang, 10, false, false) > 1e-6) { fprintf(stderr, "mix: the upshift's bang doesn't end\n"); ++bad; }
        Voice all;
        fresh(all);
        all.overrun_gain = 1, all.overrun_chance = 1;
        run(all, 100, false, true);  // a second: five times round FH6's six
        if (all.overrun_pops != 30) { fprintf(stderr, "mix: a second of overrun at every chance made %llu pops, not 30\n", (unsigned long long)all.overrun_pops); ++bad; }
        run(all, 20, false, false);  // the last ones ring out
        if (run(all, 100, false, false) > 1e-6 || all.overrun_pops != 30) { fprintf(stderr, "mix: the overrun's pops go on after it\n"); ++bad; }
        Voice few;
        fresh(few);
        few.overrun_gain = 1, few.overrun_chance = 0.1;
        run(few, 6000, false, true);  // a minute: 1,800 chances
        if (few.overrun_pops < 130 || few.overrun_pops > 230) { fprintf(stderr, "mix: a minute of overrun at one in ten made %llu pops\n", (unsigned long long)few.overrun_pops); ++bad; }
        // muffled: an 8 kHz sound keeps what the exhaust's level leaves above 400 Hz (the levels differ from run
        // to run, so compare two voices that draw the same numbers)
        Voice clear, dull;
        fresh(clear);
        fresh(dull);
        clear.overrun_gain = dull.overrun_gain = 1, clear.overrun_chance = dull.overrun_chance = 1;
        dull.overrun_bright = mix::lin(-27);
        double rc = run(clear, 300, false, true), rd = run(dull, 300, false, true);
        expect("overrun pops through a stock exhaust (dB)", db(rd) - db(rc), -27, 1.0);
    }
    {  // FH3's acc/dec changeover (Tune::accdec 1): the weights at its points, and ours untouched without it
        fh6::Set es;
        fh6::Tune t;
        t.accdec = 1;
        const double at[][3] = {{0, 0, 1}, {0.03, 0, 1}, {0.065, 0, 0.5}, {0.10, 0, 0}, {0.15, 0, 0}, {0.20, 0, 0},
                                {0.235, 0.5, 0}, {0.27, 1, 0}, {1, 1, 0}};
        for (const auto& p : at) {
            fh6::Control c;
            c.step(es, t, 3000, p[0], 512 / 48000.0);
            fh6::Ctl r = c.step(es, t, 3000, p[0], 512 / 48000.0);
            char name[80];
            snprintf(name, sizeof name, "FH3's changeover at throttle %.3f: acc", p[0]);
            expect(name, r.acc, p[1], 1e-6);
            snprintf(name, sizeof name, "FH3's changeover at throttle %.3f: dec", p[0]);
            expect(name, r.dec, p[2], 1e-6);
        }
        fh6::Control c;
        fh6::Tune ours;
        fh6::Ctl r = c.step(es, ours, 3000, 0.2, 512 / 48000.0);
        if (r.dec >= 0) { fprintf(stderr, "mix: our changeover gave a dec weight\n"); ++bad; }
        expect("our changeover at throttle 0.2: acc", r.acc, 0.5, 1e-6);
    }
    {  // FH3's gear change (Tune::gear 1): the envelope on the set with the M5 CS's numbers, and the upshift's clock
        fh6::GearCrack g;
        g.attack = 200, g.attack_amp = 0.558, g.hold = 103.6, g.decay = 45.8, g.sustain_amp = 0.348, g.release = 200;
        expect("gear crack envelope on the set at 0 ms", fh6::crack_duck(g, 0, 450), 1, 1e-9);
        expect("gear crack envelope on the set at 100 ms", fh6::crack_duck(g, 100, 450), 0.779, 1e-3);
        expect("gear crack envelope on the set at 200 ms", fh6::crack_duck(g, 200, 450), 0.558, 1e-3);
        expect("gear crack envelope on the set at 350 ms", fh6::crack_duck(g, 350, 450), 1 + 0.5 * (0.348 - 1), 1e-3);
        expect("gear crack envelope on the set at its end", fh6::crack_duck(g, 450, 450), 1, 1e-9);
        expect("gear crack envelope held in a long crack", fh6::crack_duck(g, 600, 2000), 0.348, 1e-9);
        fh6::GearCrack plain;
        expect("gear crack envelope with FH6's usual numbers", fh6::crack_duck(plain, 250, 450), 1, 1e-9);
        fh6::Shaper sh;
        fh6::Shaping sp;
        const double dt = 512 / 48000.0;
        auto step = [&](int gearv, double thr, double clutch) {
            fh6::GameIn in{};
            in.rpm = 5000, in.thr = thr, in.clutch = clutch, in.gear = gearv, in.pos_torque = thr, in.gear_ratio = 2;
            fh6::Events ev;
            double orpm = 0, othr = 0;
            sh.step(in, dt, sp, 0.2, orpm, othr, ev);
        };
        for (int i = 0; i < 100; i++) step(2, 1, 0);
        if (sh.since_upshift_ms() < 1e6) { fprintf(stderr, "mix: the upshift's clock ran with no upshift\n"); ++bad; }
        for (int i = 0; i < 8; i++) step(3, 0, 1);  // the upshift, throttle shut through it
        if (sh.since_upshift_ms() < 1e6) { fprintf(stderr, "mix: the upshift's clock started before the throttle came back\n"); ++bad; }
        step(3, 1, 0);
        expect("the upshift's clock when the throttle is back (ms)", sh.since_upshift_ms(), 0, 1e-9);
        for (int i = 0; i < 10; i++) step(3, 1, 0);
        expect("the upshift's clock ten blocks on (ms)", sh.since_upshift_ms(), 10 * dt * 1000, 1e-6);
        for (int i = 0; i < 8; i++) step(2, 0, 1);  // a downshift doesn't start it again
        for (int i = 0; i < 10; i++) step(2, 1, 0);
        expect("the upshift's clock after a downshift (ms)", sh.since_upshift_ms(), 28 * dt * 1000, 1e-6);
    }
    {  // FH6's cam lope: the tremolo's numbers by the revs, its cycle, and the gain it gives
        using namespace fh6::mix;
        expect("cam lope with a sport camshaft: wet", lope(2, 800).wet, 0, 0);
        Lope a = lope(3, 800);
        expect("cam lope at 800 rpm: wet", a.wet, 0.3, 1e-9);
        expect("cam lope at 800 rpm: rate (Hz), as FH6 was recorded", a.hz, 2.195, 1e-9);
        expect("cam lope at 800 rpm: depth", a.depth, 1, 1e-9);
        expect("cam lope at 800 rpm: input (dB)", 20 * std::log10(a.in), 2, 1e-9);
        Lope b = lope(3, 1350);
        expect("cam lope at 1,350 rpm: rate (Hz)", b.hz, (1.9333 + 0.5 * (4 - 1.9333)) * 2.195 / 1.9333, 1e-9);
        expect("cam lope at 1,350 rpm: depth", b.depth, 1 - 0.15625, 1e-9);
        expect("cam lope at 1,350 rpm: input (dB)", 20 * std::log10(b.in), 1.5, 1e-9);
        expect("cam lope at 1,500 rpm: wet", lope(3, 1500).wet, 0, 0);
        Lope c = lope(3, 1499.9);
        expect("cam lope just under 1,500 rpm: the gain in the dip", lope_gain(c.wet, c.in, c.depth, 0), 1, 1e-3);
        double sum = 0, lo = 1, hi = 0;
        int off = 0;
        for (int i = 0; i < 100000; i++) {
            double v = tremolo_level(i / 100000.0);
            sum += v, lo = std::fmin(lo, v), hi = std::fmax(hi, v);
            off += v == 0;
        }
        expect("tremolo cycle: its mean is the duty", sum / 100000, 0.84, 1e-4);
        expect("tremolo cycle: lowest", lo, 0, 0);
        expect("tremolo cycle: highest", hi, 1, 0);
        expect("tremolo cycle: the part of it at nothing", off / 100000.0, 0.16 - 0.76 * 0.16, 1e-4);
        expect("tremolo cycle: starts up", tremolo_level(kLopeUp), 1, 0);
        expect("cam lope at idle: the exhaust up (dB)", 20 * std::log10(lope_gain(a.wet, a.in, a.depth, 1)), 0.65, 0.01);
        expect("cam lope at idle: the exhaust in the dip", lope_gain(a.wet, a.in, a.depth, 0), 0.7, 1e-9);
        // it leaves as the throttle opens (SynthWrapper's own); lope_rule 2 is FH6's, by the revs alone
        expect("cam lope with the throttle shut", lope_throttle(0), 1, 0);
        expect("cam lope at throttle 0.03", lope_throttle(0.03), 1, 1e-12);
        expect("cam lope at throttle 0.065", lope_throttle(0.065), 0.5, 1e-9);
        // Tune::blend: the sum of acc and dec brought to the level of the two apart
        expect("level hold: the two out of step by a quarter turn (sum = parts)", blend_gain(1, 1, 2), 1, 1e-12);
        expect("level hold: the two in step (sum 3 dB over)", blend_gain(1, 1, 4), std::sqrt(0.5), 1e-12);
        expect("level hold: the two half cancelling (sum 3 dB under)", blend_gain(1, 1, 1), std::sqrt(2.0), 1e-12);
        expect("level hold: the two cancelling: no more than 6 dB", blend_gain(1, 1, 0.01), 2, 0);
        expect("level hold: one alone", blend_gain(3, 0, 3), 1, 0);
        expect("level hold: one 60 dB under the other", blend_gain(1, 1e-7, 1.0002), 1, 0);
        expect("level hold: silence", blend_gain(0, 0, 0), 1, 0);
        // Tune::even: one emitter's two loops and its granular
        expect("even level: two loops in step at half way (sum 3 dB over)", even_gain(0.5, 0.5, 0, 2), std::sqrt(0.5), 1e-12);
        expect("even level: loops and granular in step at half share", even_gain(0.5, 0, 0.5, 2), std::sqrt(0.5), 1e-12);
        expect("even level: three unrelated sources (sum = parts)", even_gain(0.2, 0.3, 0.5, 1), 1, 1e-12);
        expect("even level: sources half cancelling (sum 3 dB under)", even_gain(0.25, 0.25, 0.5, 0.5), std::sqrt(2.0), 1e-12);
        expect("even level: cancelling: no more than 6 dB", even_gain(0.5, 0.5, 0, 0.001), 2, 0);
        expect("even level: one loop alone", even_gain(3, 0, 0, 3), 1, 0);
        expect("even level: the granular alone", even_gain(0, 0, 3, 3), 1, 0);
        expect("even level: the others 60 dB under", even_gain(1, 1e-7, 1e-7, 1.0003), 1, 0);
        expect("even level: silence", even_gain(0, 0, 0, 0), 1, 0);
        // Shaping::free_rpm_tau: a blip from 800 to 3,000 rpm in 0.35 s and back down, standing (clutch in), in
        // neutral, and in gear with the clutch out
        auto blip_peak = [](double free_tau, double clutch, int gear, double catch_up = 0) {
            fh6::Shaper sh;
            fh6::Shaping sp;
            sp.free_rpm_tau = free_tau;
            sp.far_cents    = catch_up;
            double peak = 0, dt = 512.0 / 48000;
            for (int i = 0; i < 400; i++) {
                double t = i * dt, r = t < 1 ? 800 : t < 1.35 ? 800 + 2200 * (t - 1) / 0.35 : std::fmax(800, 3000 - 2000 * (t - 1.35));
                fh6::GameIn in{r, t >= 1 && t < 1.35 ? 1.0 : 0.0, clutch, 0, 0, gear, 0};
                double rpm, thr;
                fh6::Events ev;
                sh.step(in, dt, sp, 0.2, rpm, thr, ev);
                peak = std::fmax(peak, rpm);
            }
            return peak;
        };
        expect("a standing blip to 3,000, eased as in gear: its peak", blip_peak(0, 1, 1), 2596.5, 1);
        expect("a standing blip to 3,000, followed quickly: its peak", blip_peak(0.03, 1, 1), 2914.7, 1);
        expect("the same in neutral", blip_peak(0.03, 0, 0), blip_peak(0.03, 1, 1), 1e-9);
        expect("the same in gear with the clutch out: as before", blip_peak(0.03, 0, 2), blip_peak(0, 0, 2), 0);
        // Shaping::far_cents: the same move in gear, and the driveline's shuffle (a swing at 2.4 Hz)
        expect("that move in gear, catching up beyond a semitone: its peak", blip_peak(0, 0, 2, 100), 2850.0, 1);
        auto shuffle = [](double swing, double catch_up) {  // the eased swing in cents, 5,000 rpm, clutch out
            fh6::Shaper sh;
            fh6::Shaping sp;
            sp.far_cents = catch_up;
            double lo = 1e9, hi = 0, dt = 512.0 / 48000;
            for (int i = 0; i < 400; i++) {
                fh6::GameIn in{5000 * std::pow(2.0, swing * std::sin(2 * 3.14159265358979 * 2.4 * i * dt) / 1200), 1, 0, 1, 0, 4, 0};
                double rpm, thr;
                fh6::Events ev;
                sh.step(in, dt, sp, 0.2, rpm, thr, ev);
                if (i >= 200) lo = std::fmin(lo, rpm), hi = std::fmax(hi, rpm);
            }
            return 600 * std::log2(hi / lo);
        };
        expect("a 40-cent shuffle in gear: eased to (cents)", shuffle(40, 0), 16.2, 0.1);
        expect("... and the same with the catching up on", shuffle(40, 100), shuffle(40, 0), 0);
        expect("a 70-cent shuffle: the same either way too", shuffle(70, 100), shuffle(70, 0), 0);
        // Drive::trend_tau: the share of the time the granular is in (over half) through ten seconds in gear, the revs
        // from 5,000 rpm with a 70-cent shuffle at 2.4 Hz on them, by each block's change and by the trend. A set
        // with LoopRPMRate 696 and GranularRPMRate 1167 (the Camaro's race exhaust).
        auto granular = [](double pull, double swing, bool trend) {
            fh6::Shaper sh;
            fh6::Shaping sp;
            sp.far_cents = 100;
            fh6::Set set;
            set.s["LoopRPMRate"] = 696, set.s["GranularRPMRate"] = 1167, set.s["RPMSmoothing"] = 10;
            fh6::Control c;
            fh6::Tune t;
            t.rules = 1;
            double dt = 512.0 / 48000;
            int in_n = 0, n = 0;
            for (int i = 0; i < 1032; i++) {
                double base = 5000 + pull * std::fmax(0.0, i * dt - 1);  // the pull starts after a second
                fh6::GameIn in{base * std::pow(2.0, swing * std::sin(2 * 3.14159265358979 * 2.4 * i * dt) / 1200), 1, 0, 1, 0, 4, 0};
                double rpm, thr;
                fh6::Events ev;
                sh.step(in, dt, sp, 0.2, rpm, thr, ev);
                fh6::Ctl ctl = c.step(set, t, rpm, thr, dt, 0, trend && ev.in_gear ? sp.rpm_tau : 0);
                if (i >= 94 + 47) n++, in_n += ctl.share > 0.5;
            }
            return (double)in_n / n;
        };
        expect("steady revs with a 70-cent shuffle: granular in, by each block's change", granular(0, 70, false), 0.1684, 0.005);
        expect("... and by the trend: never", granular(0, 70, true), 0, 0);
        expect("a pull of 300 rpm a second with the shuffle: by each block's change", granular(300, 70, false), 0.6139, 0.005);
        expect("... and by the trend: never", granular(300, 70, true), 0, 0);
        expect("a pull of 2,000 rpm a second with the shuffle, by the trend: in but for the start", granular(2000, 70, true), 0.9607, 0.005);
        expect("cam lope at throttle 0.10", lope_throttle(0.10), 0, 1e-12);
        expect("cam lope at full throttle", lope_throttle(1), 0, 0);
        fh6::MixIn li;
        li.cam_level = 3, li.rpm = 900, li.thr = 0;
        expect("cam lope in the mix at idle", fh6::Mix::of(li).lope.wet, 0.3, 1e-9);
        li.thr = 0.12;
        expect("cam lope in the mix on a light throttle", fh6::Mix::of(li).lope.wet, 0, 0);
        li.lope_rule = 2;
        expect("cam lope in the mix on a light throttle, FH6's rule", fh6::Mix::of(li).lope.wet, 0.3, 1e-9);
    }
    if (bad) return 1;
    printf("mix: ok\n");
    return 0;
}

// synth_test car <EngineSynth> <car> <inputs.csv> <out-prefix> [name=value ...]
//   0.9.0. The car's Engine and Intake groups as SynthWrapper builds them (the engine, the exhaust, the gearbox; the
//   intake, the supercharger, the turbo and its blow-off valve), each part to its own buffer, with FH6's mix or
//   without. Writes <out-prefix>-engine.f32 and -intake.f32 (the groups' sums) and prints every part's level, over the
//   whole drive and over each stretch the csv marks (an optional `seg` column: a number per block).
//   inputs.csv as for parts. Options: level=1 (the engine's, exhaust's and intake's), turbo=1, super=0, trans=-1 (the
//   gearbox's level; -1 = level), view=3 (FH6's), mix=1, limiter=0 (LimiterMode: 0 the engine's own sound through
//   the fuel cuts, 1 the recordings over the engine, 2 the compressor only, 3 both), depth=1 (the Rev limiter slider),
//   bang=1 and overrun=1 (FH6's upshift bang and overrun pops, with the mix only), rules=1 (Tune::rules: 1 = the blend
//   and granular rules as FH3's synth has them, the mod's default; 0 = as before 0.9.0), accdec=0
//   (Tune::accdec: 1 = FH3's acc/dec changeover), gear=1 (Tune::gear: 1 = FH3's gear change, the mod's default: the
//   gear crack's envelope on the set, and the volume after a gear change after upshifts only, from when the throttle
//   is back; 0 = as before 0.9.0), cam=-1 (the camshaft's level, for FH6's cam lope; -1 = level), exh=-1 and
//   intake=-1 (the exhaust's and the intake's levels where they differ from `level`; -1 = level) and lope=1 (the
//   cam lope: 1 = off the throttle only, the mod's default; 2 = by the revs alone, as FH6's bank has it; 0 = none)
//   and idle=1 (Tune::idle: 1 = under a set's MinRPM its sound follows the revs down, the mod's default; 0 = it
//   stays at MinRPM, as before) and blend=1 (Tune::blend: 1 = the acc and dec emitters' sum kept at the level of the
//   two apart, the mod's default; 0 = left as it comes, as before) and free=1 (Shaping::free_rpm_tau: 1 = with
//   the clutch in or in neutral the revs are followed in 30 ms, the mod's default; 0 = eased as in gear, as before) and
//   far=1 (Shaping::far_cents: 1 = the rev easing quickens once the note is over 100 cents behind, the mod's
//   default; 0 = eased however far behind, as before) and even=1 (Tune::even: 1 = each emitter's own sources kept
//   at the level of the sources apart, the mod's default; 0 = left as it comes, as before) and trend=0
//   (Drive::trend_tau: 1 = in gear the loop<->granular rate goes by the revs' trend; 0 = by each block's change,
//   the mod's default).
static int run_car(int argc, char** argv) {
    fh6::Car car;
    std::string err;
    if (!fh6::load_car(fh6::widen(argv[2]), argv[3], car, err)) { fprintf(stderr, "load: %s\n", err.c_str()); return 1; }
    std::vector<std::string> hdr;
    auto rows = read_csv(argv[4], hdr);
    auto col  = [&](const char* n) { for (size_t i = 0; i < hdr.size(); i++) if (hdr[i] == n) return (int)i; return -1; };
    int c_rpm = col("rpm"), c_thr = col("thr"), c_cl = col("clutch"), c_g = col("gear"), c_pt = col("pos_torque"), c_nt = col("neg_torque");
    int c_b = col("boost"), c_tr = col("trans_rpm"), c_gr = col("gear_ratio"), c_tu = col("turbo"), c_seg = col("seg");
    if (rows.empty() || c_rpm < 0 || c_thr < 0 || c_cl < 0 || c_g < 0 || c_pt < 0 || c_nt < 0) { fprintf(stderr, "bad inputs csv\n"); return 1; }
    const std::string prefix = argv[5];
    int level = 1, tl = 1, sl = 0, trl = -1, view = 3, mixon = 1, lmode = 0, bang_on = 1, overrun_on = 1, rules = 1, accdec = 0, gear = 1, cam = -1, lope_on = 1, idle = 1, blend = 1, freerev = 1, farrev = 1, even = 1, trend = 0, other = 0, lowcut = 1, lcorder = 0, eqon = 1, toneon = 1;
    double depth = 1, cinema = 0, tin = -1, tout = -1, cgain = -1, cceil = -1, cmake = -1000, csoft = 0;
    int xl = -1, il = -1, slift = 1;
    for (int i = 6; i < argc; i++) {
        std::string a = argv[i];
        size_t eq = a.find('=');
        if (eq == std::string::npos) { fprintf(stderr, "bad option %s\n", argv[i]); return 2; }
        std::string k = a.substr(0, eq);
        double v = atof(a.c_str() + eq + 1);
        if (k == "level") level = (int)v;
        else if (k == "turbo") tl = (int)v;
        else if (k == "super") sl = (int)v;
        else if (k == "trans") trl = (int)v;
        else if (k == "view") view = (int)v;
        else if (k == "mix") mixon = (int)v;
        else if (k == "other") other = (int)v;  // 1: a car that isn't the player's (FH6's levels for one)
        else if (k == "lowcut") lowcut = (int)v;  // FH6's low cut on the two groups' sums (the parts never have it): 0 off, 1 allowing for FH2's own filter, 2 alone
        else if (k == "limiter") lmode = (int)v;
        else if (k == "depth") depth = v;
        else if (k == "bang") bang_on = (int)v;
        else if (k == "overrun") overrun_on = (int)v;
        else if (k == "rules") rules = (int)v;
        else if (k == "accdec") accdec = (int)v;
        else if (k == "gear") gear = (int)v;
        else if (k == "cam") cam = (int)v;
        else if (k == "exh") xl = (int)v;    // the exhaust's level, where it differs from the engine's (-1 = level)
        else if (k == "intake") il = (int)v; // the intake's level, likewise (the game's record has all three apart)
        else if (k == "lope") lope_on = (int)v;
        else if (k == "idle") idle = (int)v;
        else if (k == "blend") blend = (int)v;
        else if (k == "free") freerev = (int)v;
        else if (k == "far") farrev = (int)v;
        else if (k == "even") even = (int)v;
        else if (k == "trend") trend = (int)v;
        else if (k == "tone") toneon = (int)v;  // FH6's brightness (Fh6Eq::kTone, the thirty-third build) on the groups' sums: 1 on, 0 off
        else if (k == "eq") eqon = (int)v;  // FH6's equalisers (Fh6Eq): 1 the master steps on the groups' sums and the exhaust's on the exhaust part; 0 neither
        else if (k == "lcorder") lcorder = (int)v;  // 1: the low cut after cinematic mode, as the twenty-fourth build had it
        else if (k == "cinema") cinema = v;  // cinematic mode's strength (0: off)
        else if (k == "tin") tin = v;        // a tunnel from this second ...
        else if (k == "tout") tout = v;      // ... to this one (the game's tunnel send at 1 between them)
        else if (k == "cgain") cgain = v;    // to try: cinematic mode's echo gain at full strength, in place of its own
        else if (k == "cceil") cceil = v;    // to try: cinematic mode's ceiling (of the volume), in place of its own
        else if (k == "csoft") csoft = v;    // 1: cinematic mode's tanh ceiling, as the twenty-eighth build had it, in place of its limiter
        else if (k == "slift") slift = (int)v;  // 0: the throttle held through an upshift, as before the thirty-first build
        else if (k == "cmake") cmake = v;    // to try: cinematic mode's make-up gain in dB at full strength, in place of its own
        else { fprintf(stderr, "unknown option %s\n", k.c_str()); return 2; }
    }
    if (trl < 0) trl = level;
    if (xl < 0) xl = level;
    if (il < 0) il = level;
    const int B = 512;
    const double dt = B / fh6::kRate;
    static const double kRatio[10] = {3.5, 3.5, 2.2, 1.6, 1.25, 1.0, 0.82, 0.7, 0.6, 0.5};
    auto sibling = [&](const std::string&) { return level; };
    struct Part {
        std::string name;
        const fh6::Set* set = nullptr;
        int src = 0, part = 0;  // part: 0 engine side, 1 exhaust, 2 gearbox, 3 turbo, 4 dsc, 5 csc, 6 merged
        double scale = 1;
        fh6::Control control;
        fh6::Spool spool;
        fh6::Voice voice;
        fh6::Ctl prev;
        std::vector<float> out;
        fh6::Fh6Eq eq{fh6::Fh6Eq::kExhaust};  // the exhaust's equaliser in FH6's event (part 1 only)
    };
    auto make = [&](const char* name, const fh6::Set* set, int part) {
        auto p   = std::make_unique<Part>();
        p->name  = name;
        p->set   = set;
        p->part  = part;
        p->src   = fh6::src_of(set);
        p->scale = p->src == 2 ? fh6::top_of(set) : 1;
        p->voice.bind(set, car.redline);
        p->voice.tune.rules = rules;
        p->voice.tune.accdec = accdec;
        p->voice.tune.gear = gear;
        p->voice.tune.idle = idle;
        p->voice.tune.blend = blend;
        p->voice.tune.even = even;
        if (!car.cracks.empty()) {
            double n = 0;
            for (auto& c : car.cracks) n += (double)c.size();
            p->voice.duck_len = n / (double)car.cracks.size();
        }
        p->out.assign(rows.size() * B, 0.0f);
        return p;
    };
    std::vector<std::unique_ptr<Part>> eng, itk;
    const fh6::Set* e_set = car.pick("Engine", level, sibling);
    const fh6::Set* x_set = car.pick("Exhaust", xl, sibling);
    int main_part = 0;
    if (e_set) {
        const std::string& f = e_set->folder;
        main_part = f.find("__") != std::string::npos ? 6 : f.size() > 4 && f.compare(f.size() - 4, 4, "_Exh") == 0 ? 1 : 0;
        eng.push_back(make("Engine", e_set, main_part));
        eng.back()->voice.bind_oneshots(&car);
    }
    if (x_set) eng.push_back(make("Exhaust", x_set, 1));
    if (const fh6::Set* t = car.pick("Transmission", trl, sibling)) eng.push_back(make("Transmission", t, 2));
    if (const fh6::Set* i = car.pick("Intake", il, sibling)) itk.push_back(make("Intake", i, 0));
    const fh6::Set *csc = car.pick("CSC", sl, sibling), *sup = car.pick("Super", sl, sibling);
    if (sup) itk.push_back(make("Super", sup, 4));
    else if (csc) itk.push_back(make("CSC", csc, 5));
    const fh6::Set* turbo = car.pick("Turbo", tl, sibling);
    if (turbo) itk.push_back(make("Turbo", turbo, 3));
    bool fitted = turbo || !car.find("Turbo");
    int bkind = fitted && car.bov_bank(0, tl) ? 0 : !sup && csc && car.bov_bank(1, sl) ? 1 : -1;
    const fh6::Car::Bank* sized[3] = {nullptr, nullptr, nullptr};
    if (bkind >= 0)
        for (int i = 0; i < 3; i++) sized[i] = car.bov_bank(bkind, bkind ? sl : tl, i);
    double lowest = 0;
    if (e_set) {
        double f = e_set->get("ControlValueFactor", 1), low = 1e18;
        for (auto& e : e_set->emitters)
            if (!e.loops.empty() && e.loops.front().rpm < low) low = e.loops.front().rpm;
        lowest = low < 1e17 && f > 0 ? low / f : 0;
    }
    std::vector<float> key(B), bovbuf(rows.size() * B, 0.0f), sum_e(rows.size() * B, 0.0f), sum_i(rows.size() * B, 0.0f);
    fh6::Shots bov;
    uint32_t rng = 12345;
    int bovs = 0;
    double min_gr_db = 0;
    for (int grp = 0; grp < 2; grp++) {
        auto& parts = grp == 0 ? eng : itk;
        fh6::Shaper sh;
        fh6::Shaping sp;
        sp.rpm_scalar  = car.rpm_scalar;
        sp.cut_through = lmode == 0;
        sp.thr_direct  = accdec == 1;
        sp.free_rpm_tau = freerev ? 0.03 : 0;
        sp.far_cents    = farrev ? 100 : 0;
        sp.cut_depth   = depth;
        sp.lift_upshift = slift != 0;
        fh6::MixFollow follow;
        double trans = 0;
        for (size_t i = 0; i < rows.size(); i++) {
            auto& r = rows[i];
            fh6::GameIn in{r[c_rpm], r[c_thr], r[c_cl], r[c_pt], r[c_nt], (int)r[c_g], c_b >= 0 ? r[c_b] : r[c_thr]};
            int gi        = in.gear < 0 ? 0 : in.gear > 9 ? 9 : in.gear;
            in.trans_rpm  = c_tr >= 0 ? r[c_tr] : in.rpm / kRatio[gi];
            in.gear_ratio = c_gr >= 0 ? r[c_gr] : kRatio[gi];
            in.turbo      = c_tu >= 0 ? r[c_tu] : -1;
            double rpm, thr;
            fh6::Events ev;
            const fh6::Set* first = parts.empty() ? nullptr : parts[0]->set;
            sh.step(in, dt, sp, (first ? first->get("LimiterBlendDuration", 200) : 200.0) / 1000.0, rpm, thr, ev);
            fh6::Drive d;
            d.rpm     = rpm;
            d.thr     = thr;
            d.dt      = dt;
            d.boost   = sh.boost();
            d.nrpm    = fh6::clamp01(rpm / car.redline);
            double tr = std::fabs(in.trans_rpm);
            trans     = i == 0 ? tr : trans + (tr - trans) * (1 - std::exp(-dt / sp.rpm_tau));
            d.trans   = trans;
            d.ntrans  = fh6::clamp01(trans / car.redline);
            d.game_turbo = in.turbo;
            d.shift_ms   = gear == 1 ? sh.since_upshift_ms() : sh.since_shift_done_ms();
            d.accdec_tau = ev.accdec_tau;
            d.trend_tau  = trend && ev.in_gear ? sp.rpm_tau : 0;
            fh6::Mix mx;
            if (mixon) {
                follow.step(rpm, in.neg_torque, ev.cut || ev.limiter > 0, car.redline, lowest, dt);
                fh6::MixIn mi;
                mi.view = view, mi.rpm = rpm, mi.thr = thr, mi.boost = d.boost, mi.nrpm = d.nrpm;
                mi.idle_nrpm = follow.idle_nrpm(rpm, car.redline);
                mi.neg_torque = follow.neg;
                mi.exhaust_level = level, mi.turbo_level = tl, mi.super_level = sl, mi.trans_level = trl;
                mi.shift_thr     = ev.thr_recent;
                mi.overrun_turbo = car.find("Turbo") && car.pick("Turbo", tl, sibling) ? tl : 0;
                mi.cam_level     = lope_on ? (cam < 0 ? level : cam) : 0;
                mi.lope_rule     = lope_on == 2 ? 2 : 1;
                mi.other         = other != 0;
                mx = fh6::Mix::of(mi);
            }
            if (cinema > 0) mx.cinema(cinema);
            double duck = lmode == 1 || (mixon && other) ? 0.0 : depth;  // no compressor on another's car
            bool own_exhaust = grp == 0 && x_set != nullptr;
            for (size_t k = 0; k < parts.size(); k++) {
                Part& p = *parts[k];
                fh6::Ctl cur = fh6::drive_set(*p.set, p.src, p.scale, p.control, p.spool, p.voice.tune, d);
                if (i == 0) p.prev = cur;
                double pg = p.part == 1 ? mx.exhaust : p.part == 2 ? mx.trans : p.part == 3 ? mx.turbo : p.part == 4 ? mx.dsc
                            : p.part == 5 ? mx.csc : p.part == 6 ? mx.merged : mx.engine;
                p.voice.gain = mx.master * pg;
                p.voice.lope = fh6::mix::Lope{};  // the cam lope: on an exhaust set only
                if (p.part == 1) p.voice.lope = mx.lope;
                if (grp == 0 && k == 0) {  // the voice with the one-shots
                    p.voice.shot_gain     = mx.master;
                    p.voice.backfire_gain = mx.backfire;
                    p.voice.crack_mix      = mx.crack;
                    p.voice.bang_gain      = bang_on ? mx.bang : 0.0;
                    p.voice.bang_pitch     = mx.bang_pitch;
                    p.voice.overrun_gain   = overrun_on ? mx.overrun : 0.0;
                    p.voice.overrun_pitch  = mx.overrun_pitch;
                    p.voice.overrun_bright = mx.overrun_bright;
                    p.voice.overrun_chance = mx.overrun_chance;
                    p.voice.limiter_heard = lmode == 1 || lmode == 3 ? 1.0 : 0.0;
                    p.voice.key_out       = own_exhaust && duck > 0 ? key.data() : nullptr;
                    p.voice.duck_depth    = own_exhaust ? 0.0 : p.part == 6 ? 0.4 * duck : p.part == 1 ? duck : 0.0;
                } else if (grp == 0 && p.part == 1) {
                    p.voice.duck_key   = duck > 0 ? key.data() : nullptr;
                    p.voice.duck_depth = p.voice.duck_key ? duck : 0.0;
                }
                p.voice.on_block(ev, rpm);
                p.voice.render(p.out.data() + i * B, B, p.prev, cur);
                // FH6's equaliser on the exhaust, as the mod has it: the player's car with FH6's mix on
                if (grp == 0 && p.part == 1) p.eq.process(p.out.data() + i * B, B, eqon && mixon && !other);
                p.prev = cur;
            }
            if (grp == 0 && own_exhaust && duck > 0) {  // the deepest the key would push the exhaust, for the report
                fh6::Ducker probe;
                for (int j = 0; j < B; j++) {
                    double g = probe.step(key[j], duck);
                    if (20 * std::log10(g) < min_gr_db) min_gr_db = 20 * std::log10(g);
                }
            }
            if (grp == 1 && bkind >= 0) {
                int size = ev.bov_boost >= 0.80 ? 2 : ev.bov_boost >= 0.55 ? 1 : 0;
                const fh6::Car::Bank* bank = sized[size] ? sized[size] : sized[1];
                if (ev.bov > 0 && bank && !bank->shots.empty()) {
                    rng = rng * 1664525u + 1013904223u;
                    bov.play(&bank->shots[(rng >> 16) % bank->shots.size()], ev.bov);
                    ++bovs;
                }
                bov.add(bovbuf.data() + i * B, B, mx.master * (bkind ? mx.cbov : mx.bov));
            }
        }
    }
    for (auto& p : eng)
        for (size_t j = 0; j < sum_e.size(); j++) sum_e[j] += p->out[j];
    for (auto& p : itk)
        for (size_t j = 0; j < sum_i.size(); j++) sum_i[j] += p->out[j];
    for (size_t j = 0; j < sum_i.size(); j++) sum_i[j] += bovbuf[j];
    // cinematic mode and the tunnel, on each group's sum as the mod has them on each group's sound (only where asked
    // for: without cinema= and tin= the sums are left as they are), with FH6's low cut where the mod has it: after
    // the tunnel and before cinematic mode (lcorder=1: after it, as the twenty-fourth build had it)
    if (cinema > 0 || tin >= 0) {
        for (auto* x : {&sum_e, &sum_i}) {
            fh6::LowCut lc;
            fh6::Fh6Eq meq, mtone{fh6::Fh6Eq::kTone};
            fh6::Cinema cine;
            if (cceil > 0) cine.ceiling = cceil;
            if (cmake > -1000) cine.makeup_db = cmake;
            cine.soft = csoft != 0;
            fh6::TunnelVerb tv;
            fh6::TunnelParams tp;
            tv.setup(tp);
            for (size_t i = 0; i < rows.size(); i++) {
                float* b = x->data() + i * B;
                double t = i * dt;
                fh6::CinemaTunnel ct = fh6::CinemaTunnel::of(cinema * cine.mix());
                if (cinema > 0 && cgain >= 0) ct.gain = 1 + (cgain - 1) * cine.mix();
                tv.shape(tp.decay_s * ct.decay, tp.bass_db);
                tv.set_gain(tp.gain * ct.gain);
                tv.process(b, B, std::max(tin >= 0 && t >= tin && t < tout ? 1.0 : 0.0, ct.floor));
                if (lowcut && !lcorder) lc.process(b, B, lowcut == 2 ? 2 : 1);
                meq.process(b, B, eqon != 0);
                mtone.process(b, B, toneon != 0);
                cine.process(b, B, cinema > 0, cinema, 1.0);
                if (lowcut && lcorder) lc.process(b, B, lowcut == 2 ? 2 : 1);
            }
        }
    } else if (lowcut || eqon || toneon) {
        // FH6's low cut, master equaliser steps and brightness on each group's sum, as the mod has them on each
        // group's sound
        for (auto* x : {&sum_e, &sum_i}) {
            fh6::LowCut lc;
            fh6::Fh6Eq meq, mtone{fh6::Fh6Eq::kTone};
            for (size_t i = 0; i < rows.size(); i++) {
                lc.process(x->data() + i * B, B, lowcut == 2 ? 2 : lowcut ? 1 : 0);
                meq.process(x->data() + i * B, B, eqon != 0);
                mtone.process(x->data() + i * B, B, toneon != 0);
            }
        }
    }
    // levels: over the whole drive and by stretch
    int nseg = 1;
    if (c_seg >= 0)
        for (auto& r : rows) nseg = std::max(nseg, (int)r[c_seg] + 1);
    auto rms_db = [&](const std::vector<float>& x, int seg) {
        double sum = 0;
        size_t cnt = 0;
        for (size_t i = 0; i < rows.size(); i++) {
            if (seg >= 0 && (c_seg < 0 || (int)rows[i][c_seg] != seg)) continue;
            for (int j = 0; j < B; j++) sum += (double)x[i * B + j] * x[i * B + j];
            cnt += B;
        }
        return cnt ? db(std::sqrt(sum / cnt)) : -180.0;
    };
    auto line = [&](const char* name, const std::vector<float>& x) {
        printf("  %-13s %7.1f", name, rms_db(x, -1));
        for (int sgi = 0; sgi < nseg && c_seg >= 0; sgi++) printf(" %7.1f", rms_db(x, sgi));
        printf("\n");
    };
    printf("%s: level %d, turbo %d, supercharger %d, gearbox %d, FH6 view %d, mix %s, limiter mode %d (depth %.2f); main set %s; "
           "%d blow-off(s); rms dBFS, whole drive then each stretch\n", car.name.c_str(), level, tl, sl, trl, view,
           mixon ? "on" : "off", lmode, depth, main_part == 6 ? "engine with exhaust" : main_part == 1 ? "an exhaust set" : "engine",
           bovs);
    for (auto& p : eng) line(p->name.c_str(), p->out);
    for (auto& p : itk) line(p->name.c_str(), p->out);
    if (bkind >= 0) line("Blow-off", bovbuf);
    line("Engine group", sum_e);
    line("Intake group", sum_i);
    if (min_gr_db < 0) printf("  the exhaust's compressor: %.1f dB at its deepest\n", min_gr_db);
    if (!eng.empty())
        printf("  one-shots: %llu gear crack(s), %llu backfire(s), %llu throttle stab(s), %llu upshift bang(s), %llu overrun pop(s)\n",
               (unsigned long long)eng[0]->voice.cracks_played, (unsigned long long)eng[0]->voice.backfires_played,
               (unsigned long long)eng[0]->voice.stabs_played, (unsigned long long)eng[0]->voice.bangs_played,
               (unsigned long long)eng[0]->voice.overrun_pops);
    auto save = [&](const std::string& path, const std::vector<float>& x) {
        FILE* f = fopen(path.c_str(), "wb");
        if (!f) return false;
        fwrite(x.data(), 4, x.size(), f);
        fclose(f);
        return true;
    };
    if (!save(prefix + "-engine.f32", sum_e) || !save(prefix + "-intake.f32", sum_i)) { fprintf(stderr, "couldn't write the output\n"); return 1; }
    for (auto& p : eng) save(prefix + "-part-" + p->name + ".f32", p->out);
    for (auto& p : itk) save(prefix + "-part-" + p->name + ".f32", p->out);
    return 0;
}

// synth_test loopgrain <EngineSynth> <car> [even=0]
//   0.9.0. Every set of the car, each kind of emitter on its own (throttle 1: the acc emitters; 0: the dec ones),
//   held at steady revs from its lowest loop to its sweep's top in steps of 4%: the level of the loops alone (share
//   0), of the granular alone (share 1: at steady revs, its hold) and of the two at half share, mixed as Tune::rules
//   1 mixes them. One csv row per set, kind and revs (the set's own, rpm x ControlValueFactor); balmax and balmin
//   are the most and the least granular the set allows there. even=1: with Tune::even.
static int run_loopgrain(int argc, char** argv) {
    const int even = argc > 4 && std::string(argv[4]) == "even=1" ? 1 : 0;
    fh6::Car car;
    std::string err;
    if (!fh6::load_car(fh6::widen(argv[2]), argv[3], car, err)) { fprintf(stderr, "load: %s\n", err.c_str()); return 1; }
    printf("set,channel,kind,rpm,balmax,balmin,loops_db,grains_db,half_db\n");
    for (auto& set : car.sets) {
        double f = set.get("ControlValueFactor", 1);
        for (int kind = 0; kind < 2; kind++) {
            double lo = 1e9, hi = 0;
            for (auto& em : set.emitters) {
                if (em.acc != (kind == 0)) continue;
                lo = std::fmin(lo, em.loops.front().rpm);
                for (int i = 1; i <= em.top; i++) hi = std::fmax(hi, em.grain_rpm[(size_t)i]);
            }
            for (double rpm = lo; rpm <= hi; rpm *= 1.04) {
                double lv[3];
                for (int m = 0; m < 3; m++) {
                    fh6::Voice v;
                    v.tune.rules = 1, v.tune.idle = 1, v.tune.even = even;
                    v.bind(&set, car.redline);
                    fh6::Ctl c;
                    c.rpm = rpm / f, c.thr = kind == 0 ? 1 : 0, c.acc = c.thr, c.share = m == 2 ? 0.5 : m;
                    float buf[512];
                    double sum = 0;
                    long long cnt = 0;
                    for (int b = 0; b < 164; b++) {  // a quarter of a second to settle, then a second and a half
                        v.render(buf, 512, c, c);
                        if (b < 24) continue;
                        for (float x : buf) sum += (double)x * x;
                        cnt += 512;
                    }
                    lv[m] = 10 * std::log10(sum / (double)cnt + 1e-20);
                }
                printf("%s,%s,%s,%.1f,%.3f,%.3f,%.2f,%.2f,%.2f\n", set.folder.c_str(), set.channel.c_str(), kind == 0 ? "acc" : "dec", rpm,
                       set.balmax.empty() ? 1.0 : set.balmax.at(rpm), set.balmin.empty() ? 0.0 : set.balmin.at(rpm), lv[0], lv[1], lv[2]);
            }
        }
    }
    return 0;
}

// synth_test cinema: cinematic mode's own checks, on a made-up engine note
static int run_cinema() {
    const int B = 512, N = 48000 * 4;
    auto note = [&](double level) {  // 90 Hz and its harmonics, a little noise
        std::vector<float> x(N);
        uint32_t r = 1;
        for (int j = 0; j < N; j++) {
            double t = j / fh6::kRate, v = 0;
            for (int h = 1; h <= 8; h++) v += std::sin(2 * 3.14159265358979 * 90 * h * t + h) / h;
            r = r * 1664525u + 1013904223u;
            x[j] = (float)(level * (0.5 * v + 0.05 * ((r >> 8) / 8388608.0 - 1)));
        }
        return x;
    };
    auto rms = [](const std::vector<float>& x, int from) {
        double sum = 0;
        for (size_t j = from; j < x.size(); j++) sum += (double)x[j] * x[j];
        return std::sqrt(sum / (x.size() - from));
    };
    auto peak = [](const std::vector<float>& x) {  // once the switch's fade is over
        double p = 0;
        for (size_t j = 24000; j < x.size(); j++) p = std::max(p, (double)std::fabs(x[j]));
        return p;
    };
    int bad = 0;
    auto expect = [&](bool ok, const char* what) {
        if (!ok) { printf("cinema: FAILED: %s\n", what); ++bad; }
    };
    for (double ref : {1.0, 0.5, 2.0}) {
        std::vector<float> dry = note(0.1 * ref), off = dry, on = dry, quiet = note(0.02 * ref), qon = quiet, loud = note(1.5 * ref);
        fh6::Cinema a, b, c, d;
        for (int i = 0; i + B <= N; i += B) {
            a.process(off.data() + i, B, false, 1.0, ref);
            b.process(on.data() + i, B, true, 1.0, ref);
            c.process(qon.data() + i, B, true, 1.0, ref);
            d.process(loud.data() + i, B, true, 1.0, ref);
        }
        expect(std::memcmp(off.data(), dry.data(), N * sizeof(float)) == 0, "off, the sound is not touched");
        double up = db(rms(on, 24000) / rms(dry, 24000)), qup = db(rms(qon, 24000) / rms(quiet, 24000));
        printf("cinema: volume %.1f: a steady note %+.1f dB, a quiet one %+.1f dB, peaks %.3f and (overdriven) %.3f of a ceiling %.3f\n",
               ref, up, qup, peak(on), peak(loud), fh6::Cinema::kCeiling * ref);
        expect(up > 6 && up < 18, "a steady note is 6 to 18 dB louder");
        expect(qup > up + 2, "a quiet note is brought up more than a loud one");
        expect(peak(on) <= fh6::Cinema::kCeiling * ref * 1.0001, "the peaks stay under the ceiling");
        expect(peak(loud) <= fh6::Cinema::kCeiling * ref * 1.0001, "an overdriven note stays under the ceiling");
        for (float v : on) if (!(v == v)) { expect(false, "no NaN"); break; }
        // switching off fades back to the sound untouched
        std::vector<float> sw = dry;
        fh6::Cinema e;
        for (int i = 0; i + B <= N; i += B) e.process(sw.data() + i, B, i < N / 2, 1.0, ref);
        expect(std::memcmp(sw.data() + N - 48000, dry.data() + N - 48000, 48000 * sizeof(float)) == 0, "switched off, the sound is the plain one again");
        double jump = 0;
        for (int j = N / 2 - 2000; j < N / 2 + 8000; j++) jump = std::max(jump, (double)std::fabs(sw[j] - sw[j - 1]));
        double dryjump = 0;
        for (int j = 1; j < N; j++) dryjump = std::max(dryjump, (double)std::fabs(on[j] - on[j - 1]));
        expect(jump <= dryjump * 1.5, "switching makes no click");
    }
    {  // the tunnel: retuned while it rings, and the cinematic one louder and longer
        std::vector<float> x = note(0.1), y = x;
        fh6::TunnelVerb t0, t1;
        fh6::TunnelParams tp;
        t0.setup(tp), t1.setup(tp);
        fh6::CinemaTunnel ct = fh6::CinemaTunnel::of(1.0);
        std::vector<float> w0(N), w1(N);
        for (int i = 0; i + B <= N; i += B) {
            bool in = i < N / 2;
            if (!in) std::memset(x.data() + i, 0, B * sizeof(float)), std::memset(y.data() + i, 0, B * sizeof(float));
            t1.shape(tp.decay_s * ct.decay, tp.bass_db);
            t1.set_gain(tp.gain * ct.gain);
            t0.process(x.data() + i, B, in ? 1.0 : 0.0);
            t1.process(y.data() + i, B, in ? 1.0 : 0.0);
        }
        auto tail = [&](const std::vector<float>& v) {
            double sum = 0;
            for (int j = N / 2 + 48000; j < N; j++) sum += (double)v[j] * v[j];
            return std::sqrt(sum / (N / 2 - 48000));
        };
        printf("cinema: the tunnel's tail a second after the car has gone: %.1f dB as it was, %.1f dB cinematic\n", db(tail(x)), db(tail(y)));
        expect(tail(y) > tail(x) * 1.5, "the cinematic tunnel's tail is louder and longer");
        for (float v : y) if (!(v == v)) { expect(false, "no NaN in the tunnel"); break; }
    }
    {  // the mix: the bangs and pops up, the engine itself left
        fh6::MixIn mi;
        mi.rpm = 6000, mi.thr = 1, mi.nrpm = 0.8, mi.exhaust_level = 3, mi.turbo_level = 3, mi.trans_level = 3;
        fh6::Mix m0 = fh6::Mix::of(mi), m1 = m0;
        m1.cinema(1.0);
        expect(m1.engine == m0.engine && m1.exhaust == m0.exhaust && m1.master == m0.master, "the engine's own level is left to the processor");
        expect(std::fabs(db(m1.backfire / m0.backfire) - 5) < 1e-6 && std::fabs(db(m1.bang / m0.bang) - 4) < 1e-6, "backfires +5 dB, the upshift bang +4 dB");
        fh6::Mix m2 = m0;
        m2.cinema(0);
        expect(m2.backfire == m0.backfire && m2.overrun_chance == m0.overrun_chance, "strength 0 changes nothing");
    }
    printf(bad ? "cinema: %d check(s) failed\n" : "cinema: ok\n", bad);
    return bad ? 1 : 0;
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "mix") return run_mix();
    if (argc == 2 && std::string(argv[1]) == "cinema") return run_cinema();
    if (argc >= 4 && std::string(argv[1]) == "loopgrain") return run_loopgrain(argc, argv);
    if (argc >= 6 && std::string(argv[1]) == "car") return run_car(argc, argv);
    if (argc >= 4 && std::string(argv[1]) == "replay") return run_replay(argc, argv);
    if (argc >= 7 && std::string(argv[1]) == "p3") return run_p3(argc, argv);
    if (argc >= 6 && std::string(argv[1]) == "parts") return run_parts(argc, argv);
    if (argc == 2 && std::string(argv[1]) == "names") {
        // 0.8.1, fh6::case_variant: every spelling is another string, the same name in lower case, never the name
        // itself; one too many for the letters there are gives ""
        auto low = [](std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; };
        const std::string name = "FOR_GT_05"; // five letters: 31 spellings
        std::vector<std::string> seen{name};
        for (unsigned k = 1; k < 32; ++k) {
            std::string v = fh6::case_variant(name, k);
            bool ok = v.size() == name.size() && low(v) == low(name);
            for (auto& s : seen) ok = ok && s != v;
            if (!ok) { fprintf(stderr, "names: spelling %u of %s is %s\n", k, name.c_str(), v.c_str()); return 1; }
            seen.push_back(v);
        }
        if (fh6::case_variant(name, 1) != "fOR_GT_05" || fh6::case_variant(name, 2) != "FoR_GT_05" ||
            !fh6::case_variant(name, 32).empty() || !fh6::case_variant(name, 0).empty() ||
            !fh6::case_variant("05", 1).empty()) { fprintf(stderr, "names: wrong spelling\n"); return 1; }
        printf("names: ok (%s, %s, ... %s)\n", seen[1].c_str(), seen[2].c_str(), seen[31].c_str());
        return 0;
    }
    if (argc != 7) { fprintf(stderr, "usage: see synth_test.cpp\n"); return 2; }
    std::string mode = argv[1];
    std::wstring es = fh6::widen(argv[2]);
    fh6::Car car;
    std::string err;
    LARGE_INTEGER q0, q1, qf;
    QueryPerformanceFrequency(&qf);
    QueryPerformanceCounter(&q0);
    if (!fh6::load_car(es, argv[3], car, err)) { fprintf(stderr, "load: %s\n", err.c_str()); return 1; }
    QueryPerformanceCounter(&q1);
    printf("loaded %s: %zu channels, %.1f MB in %.0f ms\n", car.name.c_str(), car.sets.size(), car.bytes / 1048576.0,
           (q1.QuadPart - q0.QuadPart) * 1000.0 / qf.QuadPart);
    const fh6::Set* set = car.find(argv[4]);
    if (!set) { fprintf(stderr, "no channel %s\n", argv[4]); return 1; }
    fh6::Voice v;
    v.bind(set, car.redline);
    std::vector<std::string> hdr;
    auto rows = read_csv(argv[5], hdr);
    if (rows.empty()) { fprintf(stderr, "empty csv\n"); return 1; }
    const int B = 512;
    std::vector<float> out;
    if (mode == "exact") {
        auto ctl = [&](size_t i) { auto& r = rows[i]; return fh6::Ctl{r[0], r[1], r[2], r[3]}; };
        out.resize(rows.size() * B);
        size_t pos = 0;
        v.render(out.data(), B / 2, ctl(0), ctl(0));
        pos += B / 2;
        for (size_t i = 0; i + 1 < rows.size(); i++, pos += B) v.render(out.data() + pos, B, ctl(i), ctl(i + 1));
        v.render(out.data() + pos, B / 2, ctl(rows.size() - 1), ctl(rows.size() - 1));
    } else {
        int ir = -1, it = -1;
        for (size_t i = 0; i < hdr.size(); i++) {
            if (hdr[i] == "rpm") ir = (int)i;
            if (hdr[i] == "throttle") it = (int)i;
        }
        if (ir < 0 || it < 0) { fprintf(stderr, "no rpm/throttle columns\n"); return 1; }
        fh6::Control c;
        out.resize(rows.size() * B);
        fh6::Ctl prev;
        double worst = 0, total = 0;
        for (size_t i = 0; i < rows.size(); i++) {
            fh6::Ctl cur = c.step(*set, v.tune, rows[i][ir], rows[i][it], B / fh6::kRate);
            if (i == 0) prev = cur;
            QueryPerformanceCounter(&q0);
            v.render(out.data() + i * B, B, prev, cur);
            QueryPerformanceCounter(&q1);
            double us = (q1.QuadPart - q0.QuadPart) * 1e6 / qf.QuadPart;
            total += us;
            if (us > worst) worst = us;
            prev = cur;
        }
        printf("render: %.1f us per 512-sample block on average, worst %.1f us (a block lasts %.0f us)\n",
               total / rows.size(), worst, B / fh6::kRate * 1e6);
    }
    FILE* f = fopen(argv[6], "wb");
    if (!f) return 1;
    fwrite(out.data(), 4, out.size(), f);
    fclose(f);
    printf("wrote %zu samples\n", out.size());
    return 0;
}
