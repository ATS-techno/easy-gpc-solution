// gpcpp_tests.cpp - minimal dependency-free unit tests for gpcpp core.
#include "gpcpp/gpcpp.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace gpcpp;

static int g_fail = 0, g_pass = 0;
static void check(const char* name, double got, double want, double tol = 1e-6) {
    bool ok = std::fabs(got - want) <= tol * (1.0 + std::fabs(want));
    if (ok) { ++g_pass; }
    else { ++g_fail; std::printf("FAIL %s: got %.10g want %.10g\n", name, got, want); }
}
static void checkTrue(const char* name, bool cond) {
    if (cond) ++g_pass; else { ++g_fail; std::printf("FAIL %s (cond)\n", name); }
}

int main(int argc, char** argv) {
    std::string dir = (argc > 1) ? argv[1] : ".";
    auto loadFile = [&](const std::string& nm) {
        auto v = parseChrom([&]{ FILE* f=nullptr; fopen_s(&f,(dir+"/"+nm).c_str(),"rb"); if(!f) return std::string{};
            std::string s; char buf[4096]; size_t n; while((n=fread(buf,1,4096,f))>0) s.append(buf,buf+n); fclose(f); return s; }());
        return v;
    };

    // parseChrom: 2-col and 3-col, comments, blank lines
    {
        auto v = parseChrom("# comment\n\n1.0, 2.0\nname 3.0 4.0\n");
        checkTrue("parseChrom size", v.size() == 2);
        check("parseChrom[0].first", v[0].first, 1.0);
        check("parseChrom[1].second", v[1].second, 4.0);
    }

    // Calibration on a perfect linear log10M vs tr: logM = 6 - 0.1*tr
    {
        std::vector<CalPoint> pts = {{5, std::pow(10, 5.5)}, {10, std::pow(10, 5.0)}, {15, std::pow(10, 4.5)}};
        auto cal = fitCalibration(pts, CalType::Linear);
        check("cal r2", cal.r2, 1.0, 1e-9);
        check("mwAt tr=5", mwAt(cal, 5), std::pow(10, 5.5), 1e-6);
        check("mwAt tr=20", mwAt(cal, 20), std::pow(10, 4.0), 1e-6);
    }

    // Moments: two equal slices, M=1e4 and M=1e6, equal weights.
    // Build a 2-peak chromatogram from a linear calibration to control Mw exactly.
    {
        // calibration logM = 7 - tr  (tr=5 -> 2e6, tr=6 -> 1e6, tr=3 -> 1e4)
        std::vector<CalPoint> pts = {{3, 1e4}, {6, 1e6}};
        Calibration cal = fitCalibration(pts, CalType::Linear);
        // two sharp peaks (delta-like) at tr=3 and tr=6, equal area
        std::vector<Slice> sl = {{2.9,0},{3.0,1},{3.1,0},{5.9,0},{6.0,1},{6.1,0}};
        Baseline base{0.0, 0.0};
        std::vector<Peak> peaks = {{3.0,1,2.95,3.05,0.1},{6.0,1,5.95,6.05,0.1}};
        Moments m = computeMoments(sl, base, peaks, cal, {});
        // equal mass at M=1e4 and M=1e6 => Mn = 2/(1/1e4+1/1e6), Mw = (1e4+1e6)/2
        double Mn = 2.0/(1e-4+1e-6), Mw = (1e4+1e6)/2.0;
        check("mom Mn", m.Mn, Mn, 1e-3);
        check("mom Mw", m.Mw, Mw, 1e-3);
        checkTrue("mom PDI plausible", m.PDI > 25.4 && m.PDI < 25.6);
    }

    // buildDistribution smooth: constant input stays constant
    {
        std::vector<Slice> s = {{1,5},{2,5},{3,5},{4,5}};
        auto d = buildDistribution(s, 0, 3);
        for (auto& x : d) check("smooth const", x.second, 5.0, 1e-9);
    }

    // cumulative reaches 1.0
    {
        std::vector<Slice> s = {{1,1},{2,3},{3,1}};
        auto c = cumulative(s);
        check("cum last", c.back().second, 1.0, 1e-9);
    }

    // Bit-faithful cross-check against JS reference if demo files present
    {
        auto sample = loadFile("demo_s1.txt");
        auto stdc = loadFile("demo_std.txt");
        if (!sample.empty() && !stdc.empty()) {
            auto base = baseLine(sample);
            check("demo base a", base.a, 0.015111111111111112, 1e-9);
            auto peaks = findPeaks(sample, 2.0, 0.3, base);
            checkTrue("demo peaks==2", peaks.size() == 2);
            if (peaks.size() == 2) {
                check("demo p0 tr", peaks[0].tr, 7.6, 1e-6);
                check("demo p0 ta", peaks[0].ta, 4.940, 1e-3);
                check("demo p0 tb", peaks[0].tb, 8.540, 1e-3);
                check("demo p0 area", peaks[0].area, 0.74075, 1e-4);
            }
            auto sp = findPeaks(stdc, 2.0, 0.3, baseLine(stdc));
            std::vector<double> mw = {2e6,5e5,1e5,2e4,5e3,1e3};
            std::vector<CalPoint> pts; for (size_t i=0;i<sp.size()&&i<mw.size();++i) pts.push_back({sp[i].tr,mw[i]});
            auto cal = fitCalibration(pts, CalType::Cubic);
            Moments m = computeMoments(sample, base, peaks, cal, {});
            check("demo Mn", m.Mn, 43328.0, 1e-3);
            check("demo Mw", m.Mw, 226074.0, 1e-3);
            check("demo Mz", m.Mz, 833395.0, 1e-3);
            check("demo PDI", m.PDI, 5.2177, 1e-3);
            check("demo sumW", m.sumW, 3.72698, 1e-4);
        }
    }

    std::printf("=== %d passed, %d failed ===\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
