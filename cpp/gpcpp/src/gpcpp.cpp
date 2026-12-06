#include "gpcpp/gpcpp.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numeric>
#include <sstream>

namespace gpcpp {
namespace {

double interpAt(const std::vector<Slice>& sl, double t) {
    if (sl.empty()) return 0.0;
    if (t <= sl.front().first) return sl.front().second;
    if (t >= sl.back().first) return sl.back().second;
    for (size_t i = 0; i + 1 < sl.size(); ++i) {
        if (sl[i].first <= t && t <= sl[i + 1].first) {
            double d = (sl[i + 1].first - sl[i].first) ? (sl[i + 1].first - sl[i].first) : 1e-300;
            double f = (t - sl[i].first) / d;
            return sl[i].second + (sl[i + 1].second - sl[i].second) * f;
        }
    }
    return sl.back().second;
}

// Solve a small dense linear system Ax=b by Gaussian elimination with
// partial pivoting. n is tiny (<=4). Mirrors the JS polyfit solver.
bool solveLinear(std::vector<std::vector<double>> A, std::vector<double> b,
                 std::vector<double>& x) {
    int n = static_cast<int>(A.size());
    for (int i = 0; i < n; ++i) {
        int p = i;
        for (int k = i + 1; k < n; ++k)
            if (std::fabs(A[k][i]) > std::fabs(A[p][i])) p = k;
        std::swap(A[i], A[p]);
        std::swap(b[i], b[p]);
        double piv = A[i][i] ? A[i][i] : 1e-300;
        for (int k = i + 1; k < n; ++k) {
            double f = A[k][i] / piv;
            for (int j = i; j < n; ++j) A[k][j] -= f * A[i][j];
            b[k] -= f * b[i];
        }
    }
    x.assign(n, 0.0);
    for (int i = n - 1; i >= 0; --i) {
        double s = b[i];
        for (int j = i + 1; j < n; ++j) s -= A[i][j] * x[j];
        x[i] = s / (A[i][i] ? A[i][i] : 1e-300);
    }
    return true;
}

std::vector<double> polyfit(const std::vector<double>& x, const std::vector<double>& y, int deg) {
    int n = deg + 1;
    std::vector<std::vector<double>> A(n, std::vector<double>(n, 0.0));
    std::vector<double> b(n, 0.0);
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            double s = 0.0;
            for (size_t k = 0; k < x.size(); ++k) s += std::pow(x[k], i + j);
            A[i][j] = s;
        }
        double s = 0.0;
        for (size_t k = 0; k < x.size(); ++k) s += std::pow(x[k], i) * y[k];
        b[i] = s;
    }
    std::vector<double> c;
    solveLinear(A, b, c);
    return c;
}

double polyval(const std::vector<double>& c, double x) {
    double y = 0.0;
    for (int i = static_cast<int>(c.size()) - 1; i >= 0; --i) y = y * x + c[i];
    return y;
}

// Intersections of the chromatogram (baseline-subtracted) with a horizontal
// line y=th, ported from JS crossings().
std::vector<double> crossings(const std::vector<Slice>& adj, double th) {
    std::vector<double> out;
    std::vector<double> s(adj.size());
    for (size_t i = 0; i < adj.size(); ++i) s[i] = adj[i].second - th;
    for (size_t i = 0; i + 1 < s.size(); ++i) {
        double a = s[i], b = s[i + 1];
        if (a == 0.0) { if (b < 0) out.push_back(adj[i].first); }
        else if (b == 0.0) { /* handled by next segment */ }
        else if (a * b < 0)
            out.push_back(adj[i].first + (adj[i + 1].first - adj[i].first) * (a / (a - b)));
    }
    if (!s.empty() && s.back() == 0.0 && s.size() > 1 && s[s.size() - 2] > 0)
        out.push_back(adj.back().first);
    return out;
}

} // namespace

std::vector<Slice> parseChrom(const std::string& text) {
    std::vector<Slice> out;
    std::istringstream ss(text);
    std::string line;
    while (std::getline(ss, line)) {
        size_t s = line.find_first_not_of(" \t\r\n");
        if (s == std::string::npos) continue;
        size_t e = line.find_last_not_of(" \t\r\n");
        line = line.substr(s, e - s + 1);
        if (line.empty() || line[0] == '#') continue;
        std::vector<double> nums;
        std::istringstream ls(line + " ");
        std::string tok;
        while (std::getline(ls, tok, ',')) {
            std::istringstream ts(tok);
            std::string sub;
            while (ts >> sub) {
                char* endp = nullptr;
                double v = std::strtod(sub.c_str(), &endp);
                if (endp && *endp == '\0' && !sub.empty()) nums.push_back(v);
            }
        }
        if (nums.size() >= 3) out.push_back({nums[1], nums[2]});
        else if (nums.size() == 2) out.push_back({nums[0], nums[1]});
    }
    return out;
}

Baseline baseLine(const std::vector<Slice>& sl) {
    Baseline bl;
    int n = static_cast<int>(sl.size());
    if (n == 0) return bl;
    int seg = std::max(2, static_cast<int>(std::floor(n * 0.05)));
    double sum = 0.0;
    for (int i = 0; i < seg && i < n; ++i) sum += sl[i].second;
    bl.a = sum / seg;
    bl.b = 0.0;
    return bl;
}

std::vector<Peak> findPeaks(const std::vector<Slice>& sl, double thresholdPct, double minSep) {
    return findPeaks(sl, thresholdPct, minSep, Baseline{0.0, 0.0});
}

std::vector<Peak> findPeaks(const std::vector<Slice>& sl, double thresholdPct, double minSep,
                            const Baseline& bl) {
    std::vector<Peak> peaks;
    if (sl.empty()) return peaks;
    std::vector<Slice> adj(sl.size());
    for (size_t i = 0; i < sl.size(); ++i)
        adj[i] = {sl[i].first, sl[i].second - (bl.a + bl.b * sl[i].first)};
    double hmax = 0.0;
    for (const auto& s : adj) if (s.second > hmax) hmax = s.second;
    double th = hmax * thresholdPct / 100.0;

    struct Cand { double t, h; };
    std::vector<Cand> c;
    for (size_t i = 1; i + 1 < adj.size(); ++i) {
        double b = adj[i].second;
        if (adj[i - 1].second <= b && b > adj[i + 1].second && b > th) {
            c.push_back({sl[i].first, b});
            ++i;  // JS does i+=2 then continue; the loop ++ adds one more
        }
    }
    std::sort(c.begin(), c.end(), [](const Cand& a, const Cand& b) { return a.h > b.h; });
    std::vector<Cand> kept;
    for (const auto& p : c) {
        bool ok = true;
        for (const auto& k : kept)
            if (std::fabs(p.t - k.t) < minSep) { ok = false; break; }
        if (ok) kept.push_back(p);
    }
    std::sort(kept.begin(), kept.end(), [](const Cand& a, const Cand& b) { return a.t < b.t; });

    for (const auto& k : kept) {
        Peak p;
        p.tr = k.t;
        p.h = k.h;
        auto lim = peakLimits(sl, p.tr, bl);
        p.ta = lim.first;
        p.tb = lim.second;
        p.area = peakArea(sl, p.ta, p.tb, bl);
        peaks.push_back(p);
    }
    return peaks;
}

std::pair<double, double> peakLimits(const std::vector<Slice>& sl, double tr, double base) {
    return peakLimits(sl, tr, Baseline{base, 0.0});
}

std::pair<double, double> peakLimits(const std::vector<Slice>& sl, double tr, const Baseline& bl) {
    if (sl.empty()) return {0.0, 0.0};
    int n = static_cast<int>(sl.size());
    int idx = 0;
    for (int i = 1; i < n; ++i)
        if (std::fabs(sl[i].first - tr) < std::fabs(sl[idx].first - tr)) idx = i;
    int i0 = idx;
    while (i0 > 0 && sl[i0 - 1].second < sl[i0].second) --i0;
    int i1 = idx;
    while (i1 < n - 1 && sl[i1 + 1].second < sl[i1].second) ++i1;
    double tL = sl[i0].first, tR = sl[i1].first;
    int b0 = idx, b1 = idx;
    double th = sl[idx].second * 0.005;  // JS: bl.a + (sl[idx][1]-bl.a)*0.005
    while (b0 > 0 && sl[b0 - 1].second > th) --b0;
    while (b1 < n - 1 && sl[b1 + 1].second > th) ++b1;
    if (sl[b1].first - sl[b0].first < tR - tL) { tL = sl[b0].first; tR = sl[b1].first; }
    return {tL, tR};
}

double peakArea(const std::vector<Slice>& sl, double ta, double tb, double base) {
    return peakArea(sl, ta, tb, Baseline{base, 0.0});
}

double peakArea(const std::vector<Slice>& sl, double ta, double tb, const Baseline& bl) {
    if (sl.empty()) return 0.0;
    double a = std::min(ta, tb), b = std::max(ta, tb);
    double s = 0.0;
    for (size_t i = 0; i + 1 < sl.size(); ++i) {
        double t0 = sl[i].first, t1 = sl[i + 1].first;
        if (t1 <= a || t0 >= b) continue;
        double x0 = std::max(t0, a), x1 = std::min(t1, b);
        if (x1 <= x0) continue;
        double y0 = interpAt({{t0, sl[i].second}, {t1, sl[i + 1].second}}, x0) - (bl.a + bl.b * x0);
        double y1 = interpAt({{t0, sl[i].second}, {t1, sl[i + 1].second}}, x1) - (bl.a + bl.b * x1);
        s += (y0 + y1) / 2.0 * (x1 - x0);
    }
    return std::max(0.0, s);
}

Shape shapeParams(const std::vector<Slice>& sl, const Peak& p, double base) {
    Shape out;
    if (sl.empty() || p.h <= 0) return out;
    int iR = 0;
    for (size_t i = 0; i < sl.size(); ++i) { if (sl[i].first >= p.tr) { iR = static_cast<int>(i); break; } iR = static_cast<int>(i); }
    int half = std::max(6, static_cast<int>(std::ceil(std::fabs(p.tr - p.ta))) * 3);
    int a0 = std::max(0, iR - half), a1 = std::min(static_cast<int>(sl.size()) - 1, iR + half);
    std::vector<Slice> win2(sl.begin() + a0, sl.begin() + a1 + 1);
    if (win2.size() < 3) return out;
    std::vector<Slice> gadj(sl.size());
    for (size_t i = 0; i < sl.size(); ++i) gadj[i] = {sl[i].first, sl[i].second - base};
    double yTop = interpAt(win2, p.tr) - base;
    if (yTop <= 0) return out;
    auto c50 = crossings(gadj, yTop * 0.5);
    std::sort(c50.begin(), c50.end());
    double W05 = 0.0; bool haveW05 = false;
    for (size_t i = 1; i < c50.size(); ++i)
        if (c50[i - 1] < p.tr && c50[i] > p.tr) { W05 = c50[i] - c50[i - 1]; haveW05 = true; break; }
    if (!haveW05 && c50.size() >= 2) { W05 = c50.back() - c50.front(); haveW05 = true; }
    if (haveW05 && W05 > 2 * (p.tr - p.ta)) W05 = 2 * (p.tr - p.ta);
    out.w_half = W05;
    out.N = (W05 > 0) ? 5.54 * std::pow(p.tr / W05, 2.0) : 0.0;
    auto c05 = crossings(gadj, yTop * 0.05);
    std::sort(c05.begin(), c05.end());
    for (size_t i = 1; i < c05.size(); ++i)
        if (c05[i - 1] < p.tr && c05[i] > p.tr) {
            double f = p.tr - c05[i - 1];
            double W005 = c05[i] - c05[i - 1];
            out.As = (f > 0) ? W005 / (2 * f) : 0.0;
            break;
        }
    return out;
}

Calibration fitCalibration(const std::vector<CalPoint>& pts, CalType type) {
    Calibration cal;
    cal.type = type;
    int deg = static_cast<int>(type);  // 1,2,3
    if (static_cast<int>(pts.size()) < deg + 1) deg = std::max(0, static_cast<int>(pts.size()) - 1);
    std::vector<double> tr, lm;
    for (const auto& p : pts) { tr.push_back(p.tr); lm.push_back(std::log10(p.mw)); }
    cal.coef = polyfit(tr, lm, deg);
    int n = static_cast<int>(pts.size());
    double ybar = n ? std::accumulate(lm.begin(), lm.end(), 0.0) / n : 0.0;
    double ssr = 0.0, sst = 0.0;
    for (int i = 0; i < n; ++i) {
        double fit = polyval(cal.coef, tr[i]);
        ssr += (lm[i] - fit) * (lm[i] - fit);
        sst += (lm[i] - ybar) * (lm[i] - ybar);
    }
    cal.r2 = sst ? 1.0 - ssr / sst : 1.0;
    return cal;
}

double mwAt(const Calibration& cal, double tr) {
    return std::pow(10.0, polyval(cal.coef, tr));
}

Moments computeMoments(const std::vector<Slice>& sl, const Baseline& base,
                       const std::vector<Peak>& peaks, const Calibration& cal,
                       const std::vector<std::pair<double, double>>& ranges) {
    Moments m;
    double sw = 0, swm = 0, swm2 = 0, swm3 = 0, swinv = 0;
    for (const auto& p : peaks) {
        for (size_t i = 0; i + 1 < sl.size(); ++i) {
            double t0 = sl[i].first, t1 = sl[i + 1].first;
            if (t1 <= p.ta || t0 >= p.tb) continue;
            double x0 = std::max(t0, p.ta), x1 = std::min(t1, p.tb);
            if (x1 <= x0) continue;
            double y0 = std::max(0.0, interpAt({{t0, sl[i].second}, {t1, sl[i + 1].second}}, x0) - (base.a + base.b * x0));
            double y1 = std::max(0.0, interpAt({{t0, sl[i].second}, {t1, sl[i + 1].second}}, x1) - (base.a + base.b * x1));
            double w = (y0 + y1) / 2.0 * (x1 - x0);
            double M = mwAt(cal, (x0 + x1) / 2.0);
            m.slices.push_back({std::log10(M ? M : 1.0), w});
            sw += w; swm += w * M; swm2 += w * M * M; swm3 += w * M * M * M;
            if (M) swinv += w / M;
        }
    }
    m.sumW = sw;
    m.Mn = sw ? sw / swinv : 0.0;
    m.Mw = sw ? swm / sw : 0.0;
    m.Mz = swm ? swm2 / swm : 0.0;
    m.Mz1 = swm2 ? swm3 / swm2 : 0.0;
    m.PDI = (m.Mn && m.Mw) ? m.Mw / m.Mn : 0.0;
    size_t pi = 0;
    for (size_t i = 1; i < m.slices.size(); ++i) if (m.slices[i].second > m.slices[pi].second) pi = i;
    m.MP = m.slices.empty() ? 0.0 : std::pow(10.0, m.slices[pi].first);
    for (const auto& r : ranges) {
        double s = 0.0;
        for (const auto& x : m.slices) { double M = std::pow(10.0, x.first); if (M >= r.first && M <= r.second) s += x.second; }
        m.ranges.push_back(sw ? s / sw : 0.0);
    }
    return m;
}

std::vector<Slice> buildDistribution(const std::vector<Slice>& slices, int resampleN, int smoothW) {
    std::vector<Slice> sorted = slices;
    std::sort(sorted.begin(), sorted.end(), [](const Slice& a, const Slice& b) { return a.first < b.first; });
    std::vector<Slice> data;
    if (resampleN <= 0) {
        data = sorted;
    } else {
        double lo = sorted.front().first, hi = sorted.back().first;
        if (!(hi > lo)) { data = sorted; }
        else {
            std::vector<double> sum(resampleN, 0.0);
            std::vector<double> wsum(resampleN, 0.0);
            double w = (hi - lo) / resampleN;
            for (const auto& s : sorted) {
                int bi = static_cast<int>(std::floor((s.first - lo) / w));
                if (bi < 0) bi = 0; if (bi >= resampleN) bi = resampleN - 1;
                sum[bi] += s.second; wsum[bi] += 1.0;
            }
            for (int i = 0; i < resampleN; ++i) {
                double c = lo + w * (i + 0.5);
                data.push_back({c, wsum[i] ? sum[i] / wsum[i] : 0.0});
            }
        }
    }
    int half = std::max(0, (smoothW - 1) / 2);
    std::vector<Slice> smoo(data.size());
    int n = static_cast<int>(data.size());
    for (int i = 0; i < n; ++i) {
        double a = 0.0; int cnt = 0;
        for (int j = std::max(0, i - half); j <= std::min(n - 1, i + half); ++j) { a += data[j].second; ++cnt; }
        smoo[i] = {data[i].first, cnt ? a / cnt : 0.0};
    }
    return smoo;
}

std::vector<Slice> cumulative(const std::vector<Slice>& slices) {
    std::vector<Slice> sorted = slices;
    std::sort(sorted.begin(), sorted.end(), [](const Slice& a, const Slice& b) { return a.first < b.first; });
    double tot = 0.0;
    for (const auto& s : sorted) tot += s.second;
    if (tot == 0) tot = 1.0;
    std::vector<Slice> out;
    double acc = 0.0;
    for (const auto& s : sorted) { acc += s.second; out.push_back({s.first, acc / tot}); }
    return out;
}

PeakMWResult computePerPeakMW(const std::vector<Slice>& sl, const Baseline& base,
                              const std::vector<Peak>& peaks, const Calibration& cal) {
    PeakMWResult res;
    double aw = 0, awMw = 0, awMn = 0, awMz = 0, awMz1 = 0;
    for (const auto& p : peaks) {
        double sw = 0, swm = 0, swm2 = 0, swm3 = 0, swinv = 0;
        for (size_t i = 0; i + 1 < sl.size(); ++i) {
            double t0 = sl[i].first, t1 = sl[i + 1].first;
            if (t1 <= p.ta || t0 >= p.tb) continue;
            double x0 = std::max(t0, p.ta), x1 = std::min(t1, p.tb);
            if (x1 <= x0) continue;
            double y0 = std::max(0.0, interpAt({{t0, sl[i].second}, {t1, sl[i + 1].second}}, x0) - (base.a + base.b * x0));
            double y1 = std::max(0.0, interpAt({{t0, sl[i].second}, {t1, sl[i + 1].second}}, x1) - (base.a + base.b * x1));
            double w = (y0 + y1) / 2.0 * (x1 - x0);
            double M = mwAt(cal, (x0 + x1) / 2.0);
            sw += w; swm += w * M; swm2 += w * M * M; swm3 += w * M * M * M;
            if (M) swinv += w / M;
        }
        PeakMW pm;
        pm.tr = p.tr;
        pm.area = p.area;
        pm.Mw = sw ? swm / sw : 0.0;
        pm.Mn = sw ? sw / swinv : 0.0;
        pm.Mz = swm ? swm2 / swm : 0.0;
        pm.Mz1 = swm2 ? swm3 / swm2 : 0.0;
        pm.PDI = (pm.Mn && pm.Mw) ? pm.Mw / pm.Mn : 0.0;
        res.peaks.push_back(pm);
        double wgt = p.area;
        aw += wgt; awMw += wgt * pm.Mw; awMn += wgt * pm.Mn; awMz += wgt * pm.Mz; awMz1 += wgt * pm.Mz1;
    }
    if (aw) {
        res.average.Mw = awMw / aw;
        res.average.Mn = awMn / aw;
        res.average.Mz = awMz / aw;
        res.average.Mz1 = awMz1 / aw;
        res.average.PDI = (res.average.Mn && res.average.Mw) ? res.average.Mw / res.average.Mn : 0.0;
    }
    return res;
}

} // namespace gpcpp
