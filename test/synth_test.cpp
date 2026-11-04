// Offline check of synth_core.h against the P1 prototype (proto\p2_compare.py drives it).
//
//   synth_test exact  <EngineSynth> <car> <channel> <ctl.csv> <out.f32>
//       ctl.csv: one row per 512-sample block, "rpm,thr,share,acc", the prototype's own control values. Values are
//       interpolated between block centres exactly as the prototype does, so the output should match it sample for sample.
//   synth_test stream <EngineSynth> <car> <channel> <trace.csv> <out.f32>
//       trace.csv: a SynthWrapper capture's blocks (columns rpm, throttle). Runs as in game: Control per block, values
//       ramped from the previous block's. Prints the render time per block.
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

// synth_test p3 <EngineSynth> <car> <inputs.csv> <out-engine.f32> <out-intake.f32> [scalar=0|1]
//   inputs.csv: one row per 512-sample block with the game's raw inputs: rpm,thr,clutch,gear,pos_torque,neg_torque
//   [,boost]. Runs the whole in-game chain (Shaper, Control, Voice with one-shots) for the Engine group and the Intake
//   group (Intake set + the Super set, as SynthWrapper 0.4 plays them). Without a boost column, boost = throttle
//   (what the GTD's probe drive showed).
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
            if (i == 0) prev = cur;
            v.on_block(ev, rpm);
            v.render(out.data() + i * B, B, prev, cur);
            prev = cur;
            if (super) {
                fh6::Ctl cur2 = c2.step(*super, v2.tune, rpm, thr, dt, sh.boost());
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

int main(int argc, char** argv) {
    if (argc >= 7 && std::string(argv[1]) == "p3") return run_p3(argc, argv);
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
