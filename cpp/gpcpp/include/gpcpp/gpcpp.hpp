// gpcpp.hpp - GPC/SEC offline algorithm core (port of GPC_TwoModule.html JS)
// Pure logic, no UI. Algorithms follow IUPAC moment definitions for
// molar mass distribution (Mn, Mw, Mz, Mz+1) via continuous slice moments.
#ifndef GPCPP_HPP
#define GPCPP_HPP

#include <vector>
#include <utility>
#include <string>

namespace gpcpp {

using Slice = std::pair<double, double>;   // (tR, response)

// ---------- Baseline ----------
struct Baseline { double a = 0.0; double b = 0.0; };
Baseline baseLine(const std::vector<Slice>& sl);

// Parse chromatogram text: lines "tR, resp" or "name tR resp"; blank/# lines
// skipped. Mirrors JS parseChrom().
std::vector<Slice> parseChrom(const std::string& text);

// ---------- Peak finding ----------
struct Peak {
    double tr = 0.0;   // retention time at apex
    double h = 0.0;    // height above baseline at apex
    double ta = 0.0;   // integration start
    double tb = 0.0;   // integration end
    double area = 0.0; // area above baseline within [ta,tb]
};

// thresholdPct: fraction of max peak height (0..100). minSep: min distance between peaks.
std::vector<Peak> findPeaks(const std::vector<Slice>& sl, double thresholdPct, double minSep);
std::vector<Peak> findPeaks(const std::vector<Slice>& sl, double thresholdPct, double minSep,
                            const Baseline& bl);
// base is the baseline line value (a + b*t) at t.
std::pair<double, double> peakLimits(const std::vector<Slice>& sl, double tr, const Baseline& bl);
std::pair<double, double> peakLimits(const std::vector<Slice>& sl, double tr, double base);
double peakArea(const std::vector<Slice>& sl, double ta, double tb, const Baseline& bl);
double peakArea(const std::vector<Slice>& sl, double ta, double tb, double base);

// ---------- Peak-shape parameters (HPLC/USP) ----------
struct Shape {
    double w_half = 0.0;   // width at half height
    double As = 0.0;       // asymmetry factor at 5% height
    double N = 0.0;        // theoretical plates from half-height
};
Shape shapeParams(const std::vector<Slice>& sl, const Peak& p, double base);

// ---------- Calibration curve: log10(M) = polynomial in tR ----------
enum class CalType { Linear = 1, Quadratic = 2, Cubic = 3 };

struct CalPoint { double tr = 0.0; double mw = 0.0; };

struct Calibration {
    std::vector<double> coef;   // coef[0] + coef[1]*tR + ...
    CalType type = CalType::Linear;
    double r2 = 0.0;
};

// Least-squares polynomial fit of log10(mw) vs tr (degree 1..3).
Calibration fitCalibration(const std::vector<CalPoint>& pts, CalType type);

// Evaluate Mw (g/mol) at a retention time using the calibration.
double mwAt(const Calibration& cal, double tr);

// ---------- Moments / molecular-weight averages ----------
struct Moments {
    double Mn = 0.0;
    double Mw = 0.0;
    double MP = 0.0;
    double Mz = 0.0;
    double Mz1 = 0.0;
    double PDI = 0.0;
    double sumW = 0.0;
    std::vector<Slice> slices;   // (log10M, dW) per slice, integration order
    std::vector<double> ranges;  // weight fraction per MW range (same order as input)
};

// Compute moments by slicing each selected peak's [ta,tb] window in tR.
// ranges: list of (lo,hi) in g/mol; results are weight fractions.
Moments computeMoments(const std::vector<Slice>& sl, const Baseline& base,
                       const std::vector<Peak>& peaks, const Calibration& cal,
                       const std::vector<std::pair<double,double>>& ranges);

// ---------- Distribution curve post-processing ----------
// Sort slices by log10M, optionally resample onto N equal bins in logM,
// then moving-average smooth (window w points). Returns (log10M, dW).
std::vector<Slice> buildDistribution(const std::vector<Slice>& slices,
                                     int resampleN, int smoothW);

// Cumulative weight fraction (small M -> large M) for (log10M, dW) pairs.
// Returns (log10M, cumulativeFraction 0..1).
std::vector<Slice> cumulative(const std::vector<Slice>& slices);

// ---------- Per-peak molecular weights + peak average ----------
struct PeakMW {
    double tr = 0.0;
    double area = 0.0;
    double Mw = 0.0;   // peak weight-average Mw
    double Mn = 0.0;
    double Mz = 0.0;
    double Mz1 = 0.0;
    double PDI = 0.0;
};

struct PeakMWResult {
    std::vector<PeakMW> peaks;
    PeakMW average;   // area(weight)-weighted average across peaks
};

PeakMWResult computePerPeakMW(const std::vector<Slice>& sl, const Baseline& base,
                              const std::vector<Peak>& peaks, const Calibration& cal);

} // namespace gpcpp

#endif // GPCPP_HPP
