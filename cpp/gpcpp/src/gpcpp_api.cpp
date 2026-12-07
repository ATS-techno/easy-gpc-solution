// gpcpp_api.cpp — JSON API for the gpcpp core (cmd dispatch, no exceptions escape).
#include "gpcpp/gpcpp_api.h"
#include "gpcpp/gpcpp.hpp"
#include "gpcpp/gpcpp_json.h"

#ifndef __EMSCRIPTEN__
#include "gpcpp/gpcpp_db.h"
#endif

#include <algorithm>
#include <cmath>

namespace gpcpp {
namespace {

using gpcjson::Value;
using gpcjson::ValuePtr;
namespace j = gpcjson;

std::string err(const std::string& msg) { return "{\"ok\":false,\"error\":" + j::dump(j::str(msg)) + "}"; }
// okWrap appends a serialized object body starting with '{' onto {"ok":true,...}.
std::string okWrap(const std::string& objJson) { return "{\"ok\":true," + objJson.substr(1); }
std::string okRaw(const std::string& keyAndValue) { return "{\"ok\":true," + keyAndValue + "}"; }

std::vector<Slice> toSlices(const Value& v) {
    std::vector<Slice> out;
    if (v.type != Value::Arr) return out;
    for (const auto& e : v.arr) {
        if (e->type == Value::Arr && e->arr.size() >= 2)
            out.push_back({e->arr[0]->asNum(), e->arr[1]->asNum()});
    }
    return out;
}

std::vector<CalPoint> toCalPoints(const Value& v) {
    std::vector<CalPoint> out;
    if (v.type != Value::Arr) return out;
    for (const auto& e : v.arr) {
        if (e->type == Value::Obj && e->has("tr") && e->has("mw"))
            out.push_back({e->at("tr")->asNum(), e->at("mw")->asNum()});
        else if (e->type == Value::Arr && e->arr.size() >= 2)
            out.push_back({e->arr[0]->asNum(), e->arr[1]->asNum()});
    }
    return out;
}

std::string calTypeToStr(CalType t) {
    switch (t) { case CalType::Quadratic: return "Quadratic"; case CalType::Cubic: return "Cubic"; default: return "Linear"; }
}

ValuePtr calToJson(const Calibration& cal) {
    auto coefs = j::arr();
    for (double c : cal.coef) coefs->arr.push_back(j::num(c));
    return j::obj({{"coef", coefs}, {"type", j::str(calTypeToStr(cal.type))}, {"r2", j::num(cal.r2)}});
}

// Reads peak objects and reports which entries are enabled (core Peak has no
// "on" flag; disabled entries are filtered out here).
std::vector<Peak> peaksFromJson(const Value& v, const std::vector<Slice>& sl, const Baseline& bl,
                                std::vector<bool>& onOut) {
    std::vector<Peak> peaks;
    if (v.type != Value::Arr) return peaks;
    for (const auto& e : v.arr) {
        if (e->type != Value::Obj) continue;
        onOut.push_back(!(e->has("on") && e->at("on")->type == Value::Bool && !e->at("on")->b));
        Peak p;
        p.tr = e->at("tr")->asNum();
        p.h = e->at("h")->asNum();
        p.ta = e->at("ta")->asNum();
        p.tb = e->at("tb")->asNum();
        p.area = e->has("area") && !e->at("area")->isNull() ? e->at("area")->asNum() : peakArea(sl, p.ta, p.tb, bl);
        peaks.push_back(p);
    }
    return peaks;
}

std::vector<std::pair<double, double>> rangesFromJson(const Value& v) {
    std::vector<std::pair<double, double>> out;
    if (v.type != Value::Arr) return out;
    for (const auto& e : v.arr)
        if (e->type == Value::Arr && e->arr.size() >= 2)
            out.push_back({e->arr[0]->asNum(), e->arr[1]->asNum()});
    return out;
}

// ---------- commands ----------

std::string cmdParse(const ValuePtr& req) {
    auto out = j::arr();
    auto v = req->at("text");
    for (const auto& s : parseChrom(v->asStr())) out->arr.push_back(j::pairArr(s.first, s.second));
    return okWrap(j::dump(j::obj({{"slices", out}})));
}

std::string cmdBase(const ValuePtr& req) {
    auto sl = toSlices(*req->at("slices"));
    if (sl.empty()) return err("base: empty slices");
    auto bl = baseLine(sl);
    return okWrap(j::dump(j::obj({{"a", j::num(bl.a)}, {"b", j::num(bl.b)}})));
}

std::string cmdFindPeaks(const ValuePtr& req) {
    auto sl = toSlices(*req->at("slices"));
    if (sl.empty()) return err("findPeaks: empty slices");
    Baseline bl{req->at("a")->asNum(), req->at("b")->asNum()};
    double thr = req->has("thresholdPct") ? req->at("thresholdPct")->asNum(2.0) : 2.0;
    double sep = req->has("minSep") ? req->at("minSep")->asNum(0.3) : 0.3;
    auto peaks = findPeaks(sl, thr, sep, bl);
    auto out = j::arr();
    for (const auto& p : peaks) out->arr.push_back(j::pairArr(p.tr, p.h));
    return okWrap(j::dump(j::obj({{"peaks", out}})));
}

std::string cmdPeakLimits(const ValuePtr& req) {
    auto sl = toSlices(*req->at("slices"));
    if (sl.empty()) return err("peakLimits: empty slices");
    if (!req->has("tr")) return err("peakLimits: missing tr");
    Baseline bl{req->at("a")->asNum(), req->at("b")->asNum()};
    auto lim = peakLimits(sl, req->at("tr")->asNum(), bl);
    return okWrap(j::dump(j::obj({{"ta", j::num(lim.first)}, {"tb", j::num(lim.second)}})));
}

std::string cmdPeakArea(const ValuePtr& req) {
    auto sl = toSlices(*req->at("slices"));
    if (sl.empty()) return err("peakArea: empty slices");
    Baseline bl{req->at("a")->asNum(), req->at("b")->asNum()};
    double area = peakArea(sl, req->at("ta")->asNum(), req->at("tb")->asNum(), bl);
    return okWrap(j::dump(j::obj({{"area", j::num(area)}})));
}

std::string cmdShape(const ValuePtr& req) {
    auto sl = toSlices(*req->at("slices"));
    if (sl.empty()) return err("shape: empty slices");
    Peak p;
    p.tr = req->at("tr")->asNum();
    p.h = req->at("h")->asNum();
    p.ta = req->at("ta")->asNum();
    p.tb = req->at("tb")->asNum();
    Baseline bl{req->at("a")->asNum(), req->at("b")->asNum()};
    Shape s = shapeParams(sl, p, bl.a + bl.b * p.tr);
    return okWrap(j::dump(j::obj({
        {"W05", j::num(s.w_half)}, {"Wb", j::num(s.w_half * 4.0 / 2.3548)},
        {"N", j::num(s.N)}, {"As", j::num(s.As)}})));
}

std::string cmdBuildCal(const ValuePtr& req) {
    auto pts = toCalPoints(*req->at("points"));
    int deg = (int)req->at("deg")->asNum(1.0);
    if (pts.empty()) return err("buildCal: no points");
    CalType ct = deg >= 3 ? CalType::Cubic : deg == 2 ? CalType::Quadratic : CalType::Linear;
    auto cal = fitCalibration(pts, ct);
    return okWrap(j::dump(j::obj({{"calibration", calToJson(cal)}})));
}

std::string cmdMwAt(const ValuePtr& req) {
    Calibration cal;
    const auto& c = req->at("coef");
    if (c->type != Value::Arr) return err("mwAt: missing coef");
    for (const auto& e : c->arr) cal.coef.push_back(e->asNum());
    double mw = mwAt(cal, req->at("tr")->asNum());
    return okWrap(j::dump(j::obj({{"mw", j::num(mw)}})));
}

// Full report: slices + peaks + calibration -> moments, per-peak, distribution,
// cumulative, MW ranges, system suitability. Field semantics match
// gpc_core.js report() (ported from GPC_TwoModule.html bReport).
std::string cmdReport(const ValuePtr& req) {
    auto sl = toSlices(*req->at("slices"));
    if (sl.empty()) return err("report: empty slices");
    Baseline bl{req->at("a")->asNum(), req->at("b")->asNum()};

    // calibration: either {cal:{coef,...}} or {points:[{tr,mw}],deg}
    Calibration cal;
    if (req->has("cal") && req->at("cal")->has("coef")) {
        const auto& c = req->at("cal")->at("coef");
        for (const auto& e : c->arr) cal.coef.push_back(e->asNum());
    } else if (req->has("points")) {
        auto pts = toCalPoints(*req->at("points"));
        int deg = (int)req->at("deg")->asNum(1.0);
        CalType ct = deg >= 3 ? CalType::Cubic : deg == 2 ? CalType::Quadratic : CalType::Linear;
        cal = fitCalibration(pts, ct);
    } else {
        return err("report: provide cal.coef or points+deg");
    }
    if (cal.coef.empty()) return err("report: calibration has no coefficients");

    std::vector<bool> onFlags;
    auto allPeaks = peaksFromJson(*req->at("peaks"), sl, bl, onFlags);
    std::vector<Peak> sel;
    for (size_t i = 0; i < allPeaks.size(); ++i)
        if (onFlags[i]) sel.push_back(allPeaks[i]);

    auto rangesIn = rangesFromJson(*req->at("ranges"));
    auto m = computeMoments(sl, bl, sel, cal, rangesIn);
    auto per = computePerPeakMW(sl, bl, sel, cal);

    int resample = (int)req->at("resample")->asNum(0);
    int smooth = req->has("smooth") ? (int)req->at("smooth")->asNum(3) : 3;
    if (smooth < 1) smooth = 1;
    // Page parity (GPC_TwoModule.html report): resample into logM bins when
    // resample>0, then moving-average the CURVE with a CLAMPED window at the
    // edges (divisor = actual point count); cumulative over the smoothed curve.
    auto dist = buildDistribution(m.slices, resample, smooth);
    auto cum = cumulative(dist);

    // system suitability (mirrors module B JS): k', N(baseline), As, W0.5, Rs
    double tM = req->at("tM")->asNum(0);
    auto sys = j::arr();
    for (size_t i = 0; i < sel.size(); ++i) {
        Shape s = shapeParams(sl, sel[i], bl.a + bl.b * sel[i].tr);
        double Wb = s.w_half > 0 ? 4.0 * s.w_half / 2.3548 : 0.0;
        // NaN placeholders for "not computable" (portable: MSVC rejects 0.0/0.0)
        double k = tM > 0 ? (sel[i].tr - tM) / tM : std::nan("");
        double N = Wb > 0 ? 16.0 * std::pow(sel[i].tr / Wb, 2.0) : std::nan("");
        double Rs = std::nan("");
        if (i + 1 < sel.size()) {
            Shape s2 = shapeParams(sl, sel[i + 1], bl.a + bl.b * sel[i + 1].tr);
            double Wb1 = Wb, Wb2 = s2.w_half > 0 ? 4.0 * s2.w_half / 2.3548 : 0.0;
            if (Wb1 + Wb2 > 0) Rs = 2.0 * (sel[i + 1].tr - sel[i].tr) / (Wb1 + Wb2);
        }
        sys->arr.push_back(j::obj({
            {"tr", j::num(sel[i].tr)}, {"area", j::num(sel[i].area)},
            {"k", j::num(k)}, {"N", j::num(N)}, {"As", j::num(s.As)},
            {"W05", j::num(s.w_half)}, {"Rs", j::num(Rs)}}));
    }

    auto slicesArr = j::arr();
    for (const auto& s : m.slices) slicesArr->arr.push_back(j::pairArr(s.first, s.second));
    auto distArr = j::arr();
    for (const auto& s : dist) distArr->arr.push_back(j::pairArr(s.first, s.second));
    auto cumArr = j::arr();
    for (const auto& s : cum) cumArr->arr.push_back(j::pairArr(s.first, s.second));
    auto rangesArr = j::arr();
    for (double r : m.ranges) rangesArr->arr.push_back(j::num(r));
    auto perArr = j::arr();
    for (const auto& p : per.peaks) perArr->arr.push_back(j::obj({
        {"tr", j::num(p.tr)}, {"area", j::num(p.area)}, {"Mw", j::num(p.Mw)}, {"Mn", j::num(p.Mn)},
        {"Mz", j::num(p.Mz)}, {"Mz1", j::num(p.Mz1)}, {"PDI", j::num(p.PDI)}}));

    return okWrap(j::dump(j::obj({
        {"Mn", j::num(m.Mn)}, {"Mw", j::num(m.Mw)}, {"MP", j::num(m.MP)},
        {"Mz", j::num(m.Mz)}, {"Mz1", j::num(m.Mz1)}, {"PDI", j::num(m.PDI)},
        {"sumW", j::num(m.sumW)}, {"ranges", rangesArr},
        {"slices", slicesArr}, {"distribution", distArr}, {"cumulative", cumArr},
        {"perPeak", perArr},
        {"peakAvg", j::obj({{"Mw", j::num(per.average.Mw)}, {"Mn", j::num(per.average.Mn)},
                            {"Mz", j::num(per.average.Mz)}, {"Mz1", j::num(per.average.Mz1)},
                            {"PDI", j::num(per.average.PDI)}})},
        {"sys", sys},
        {"calibration", calToJson(cal)}})));
}

} // namespace

std::string apiHandle(const std::string& req) {
    try {
        auto root = gpcjson::parse(req);
        if (!root || root->type != Value::Obj) return err("invalid JSON request");
        const std::string cmd = root->at("cmd")->asStr();
        if (cmd == "parse") return cmdParse(root);
        if (cmd == "base") return cmdBase(root);
        if (cmd == "findPeaks") return cmdFindPeaks(root);
        if (cmd == "peakLimits") return cmdPeakLimits(root);
        if (cmd == "peakArea") return cmdPeakArea(root);
        if (cmd == "shape") return cmdShape(root);
        if (cmd == "buildCal") return cmdBuildCal(root);
        if (cmd == "mwAt") return cmdMwAt(root);
        if (cmd == "report") return cmdReport(root);
        if (cmd == "version") return okRaw("\"version\":\"gpcpp 1\"");
#ifndef __EMSCRIPTEN__
        if (cmd.rfind("db_", 0) == 0) return dbApiHandle(req);
#else
        if (cmd.rfind("db_", 0) == 0) return err("database commands need the native build");
#endif
        return err("unknown cmd: " + cmd);
    } catch (const std::exception& e) {
        return err(std::string("exception: ") + e.what());
    } catch (...) {
        return err("unknown exception");
    }
}

} // namespace gpcpp
