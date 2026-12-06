// gpcpp_cli.cpp - console demo / smoke test for the gpcpp core library.
// Loads JS-serialized demo data (demo_std.txt / demo_s1.txt) when present for a
// bit-faithful cross-check; otherwise synthesizes Gaussian peaks.
#include "gpcpp/gpcpp.hpp"

#include <cmath>
#include <cstdio>
#include <array>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace gpcpp;

static std::vector<Slice> genChrom(const std::vector<std::array<double, 3>>& mus,
                                   double noise, double t0, double t1, int N) {
    std::vector<Slice> r;
    auto gauss = [](double mu, double sigma, double h, double t) {
        return h * std::exp(-0.5 * std::pow((t - mu) / sigma, 2.0));
    };
    for (int i = 0; i < N; ++i) {
        double t = t0 + (t1 - t0) * i / (N - 1);
        double h = 0.01;
        for (const auto& m : mus) h += gauss(m[0], m[1], m[2], t);
        r.push_back({t, h + noise});
    }
    return r;
}

static std::vector<Slice> loadDemo(const std::string& path, const std::vector<Slice>& fallback) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return fallback;
    std::stringstream sb; sb << f.rdbuf();
    auto v = parseChrom(sb.str());
    return v.empty() ? fallback : v;
}

int main(int argc, char** argv) {
    std::printf("=== gpcpp core smoke test ===\n");
    std::string dir = (argc > 1) ? argv[1] : "demo";
    auto rd = [&](const char* nm, const std::vector<Slice>& fb) { return loadDemo(dir + "/" + nm, fb); };

    auto stdChrom = rd("demo_std.txt",
        genChrom({{6, .3, .9}, {8, .3, .85}, {10, .3, .8},
                  {12, .3, .75}, {14, .3, .7}, {16, .3, .65}}, 0.01, 4, 18, 220));
    std::vector<double> stdMW = {2e6, 5e5, 1e5, 2e4, 5e3, 1e3};
    auto sPeaks = findPeaks(stdChrom, 2.0, 0.3, baseLine(stdChrom));
    std::printf("standards: found %zu peaks\n", sPeaks.size());
    std::vector<CalPoint> pts;
    for (size_t i = 0; i < sPeaks.size() && i < stdMW.size(); ++i)
        pts.push_back({sPeaks[i].tr, stdMW[i]});
    auto cal = fitCalibration(pts, CalType::Cubic);
    std::printf("cal cubic: r2=%.6f coef=[%.4g, %.4g, %.4g, %.4g]\n", cal.r2,
                cal.coef.size() > 0 ? cal.coef[0] : 0, cal.coef.size() > 1 ? cal.coef[1] : 0,
                cal.coef.size() > 2 ? cal.coef[2] : 0, cal.coef.size() > 3 ? cal.coef[3] : 0);

    auto sample = rd("demo_s1.txt", genChrom({{7.5, .8, .6}, {10.8, 1.2, 1.0}}, 0.005, 4, 18, 180));
    Baseline base = baseLine(sample);
    std::printf("base a=%.6f b=%.6f sampleN=%zu\n", base.a, base.b, sample.size());
    auto peaks = findPeaks(sample, 2.0, 0.3, base);
    std::printf("sample: found %zu peaks\n", peaks.size());
    for (const auto& p : peaks)
        std::printf("  peak tr=%.3f ta=%.3f tb=%.3f area=%.5f\n", p.tr, p.ta, p.tb, p.area);

    std::vector<std::pair<double, double>> ranges = {{1e3, 1e4}, {1e4, 1e5}, {1e5, 1e6}};
    Moments m = computeMoments(sample, base, peaks, cal, ranges);
    std::printf("moments: Mn=%.0f Mw=%.0f MP=%.0f Mz=%.0f Mz1=%.0f PDI=%.4f sumW=%.5f\n",
                m.Mn, m.Mw, m.MP, m.Mz, m.Mz1, m.PDI, m.sumW);

    auto dist = buildDistribution(m.slices, 0, 11);
    auto cum = cumulative(dist);
    std::printf("dist pts=%zu  cum last=%.4f\n", dist.size(), cum.empty() ? 0.0 : cum.back().second);

    auto per = computePerPeakMW(sample, base, peaks, cal);
    std::printf("per-peak:\n");
    for (const auto& p : per.peaks)
        std::printf("  tR=%.2f area=%.4f Mw=%.0f Mn=%.0f PDI=%.3f\n", p.tr, p.area, p.Mw, p.Mn, p.PDI);
    std::printf("  PEAK-AVG Mw=%.0f Mn=%.0f Mz=%.0f PDI=%.3f\n",
                per.average.Mw, per.average.Mn, per.average.Mz, per.average.PDI);

    for (const auto& p : peaks) {
        Shape s = shapeParams(sample, p, base.a);
        std::printf("shape tR=%.2f W0.5=%.3f As=%.3f N=%.0f\n", p.tr, s.w_half, s.As, s.N);
    }
    std::printf("=== done ===\n");
    return 0;
}
