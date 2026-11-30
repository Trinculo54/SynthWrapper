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
#include <windows.h>

#include <cstdio>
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

int main(int argc, char** argv) {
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
