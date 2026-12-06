// crosscheck.js — JS (gpc_core.js) ↔ C++ (gpcpp_json_cli.exe) 一致性验证
// 用法: node web/crosscheck.js  （需先构建 C++：build.ps1）
// 对 demo/ 与 ../demo_data/ 的全部数据跑完整流程：基线→寻峰→校准→矩量，
// 比较 Mn/Mw/MP/Mz/Mz+1/PDI/区间/分布/累积/峰级/系统适用性。
'use strict';
const fs = require('fs');
const path = require('path');
const cp = require('child_process');

const ROOT = path.resolve(__dirname, '..');            // GPC Templates/
const CPP = path.join(ROOT, 'cpp', 'gpcpp');
const CLI = path.join(CPP, 'build_release', 'gpcpp_json_cli.exe');
const js = require(path.join(ROOT, 'gpc_core.js'));

if (!fs.existsSync(CLI)) { console.error('C++ CLI not built. Run cpp/gpcpp/build.ps1 first.'); process.exit(2); }

function apiC(reqObj) {
  const tmp = path.join(require('os').tmpdir(), `gpcreq_${process.pid}_${Math.random().toString(36).slice(2)}.json`);
  fs.writeFileSync(tmp, JSON.stringify(reqObj));
  const out = cp.execSync(`"${CLI}" "${tmp}"`, { encoding: 'utf8', maxBuffers: 10 * 1024 * 1024 });
  fs.unlinkSync(tmp);
  const r = JSON.parse(out.trim());
  if (!r.ok) throw new Error('C++ API error: ' + r.error);
  return r;
}

let fails = 0, checks = 0;
function near(name, a, b, tol = 1e-9) {
  checks++;
  const ok = (a == null && b == null) || Math.abs(a - b) <= tol * (1 + Math.abs(b));
  if (!ok) { fails++; console.log(`FAIL ${name}: js=${a} cpp=${b}`); }
}
function cmpArr(name, A, B, tol = 1e-9) {
  checks++;
  if (A.length !== B.length) { fails++; console.log(`FAIL ${name}: length js=${A.length} cpp=${B.length}`); return; }
  for (let i = 0; i < A.length; i++) {
    if (Math.abs(A[i][0] - B[i][0]) > tol * 10 || Math.abs(A[i][1] - B[i][1]) > tol * (1 + Math.abs(B[i][1]))) {
      fails++; console.log(`FAIL ${name}[${i}]: js=${A[i]} cpp=${B[i]}`); return;
    }
  }
}

function runCase(name, stdText, unkText, mwList, calDeg) {
  const std = js.parseChrom(stdText), unk = js.parseChrom(unkText);
  if (!std.length || !unk.length) { console.log(`skip ${name}: empty parse`); return; }
  const sBase = js.baseLine(std), uBase = js.baseLine(unk);
  // C++ 侧同样输入
  const cBase = apiC({ cmd: 'base', slices: unk }).a;
  near(`${name} base a`, uBase.a, cBase, 1e-12);
  // 峰
  const sPeaks = js.findPeaks(std, 2, 0.3, sBase).map(p => ({ tr: p[0], h: p[1] }));
  const cPeaks = apiC({ cmd: 'findPeaks', slices: std, thresholdPct: 2, minSep: 0.3, a: sBase.a, b: sBase.b }).peaks;
  checks++; if (sPeaks.length !== cPeaks.length) { fails++; console.log(`FAIL ${name} std peak count js=${sPeaks.length} cpp=${cPeaks.length}`); return; }
  sPeaks.forEach((p, i) => { near(`${name} pk${i} tr`, p.tr, cPeaks[i][0], 1e-12); near(`${name} pk${i} h`, p.h, cPeaks[i][1], 1e-12); });
  const uPeaksAll = js.findPeaks(unk, 2, 0.3, uBase).map(p => {
    const [ta, tb] = js.peakLimits(unk, p[0], uBase);
    return { tr: p[0], h: p[1], ta, tb, area: js.peakArea(unk, ta, tb, uBase), on: true };
  });
  const cPeaksAll = apiC({ cmd: 'findPeaks', slices: unk, thresholdPct: 2, minSep: 0.3, a: uBase.a, b: uBase.b }).peaks
    .map(p => { const lim = apiC({ cmd: 'peakLimits', slices: unk, tr: p[0], a: uBase.a, b: uBase.b });
      const area = apiC({ cmd: 'peakArea', slices: unk, ta: lim.ta, tb: lim.tb, a: uBase.a, b: uBase.b }).area;
      return { tr: p[0], h: p[1], ta: lim.ta, tb: lim.tb, area, on: true }; });
  checks++; if (uPeaksAll.length !== cPeaksAll.length) { fails++; console.log(`FAIL ${name} unk peak count js=${uPeaksAll.length} cpp=${cPeaksAll.length}`); return; }
  uPeaksAll.forEach((p, i) => { near(`${name} upk${i} tr`, p.tr, cPeaksAll[i].tr, 1e-12); near(`${name} upk${i} area`, p.area, cPeaksAll[i].area, 1e-9); });
  // 校准
  const pts = sPeaks.slice(0, mwList.length).map((p, i) => ({ tr: p.tr, mw: mwList[i] }));
  const cal = js.buildCal(pts, calDeg);
  const cCal = apiC({ cmd: 'buildCal', points: pts, deg: calDeg + 1 }).calibration;
  cal.coef.forEach((c, i) => near(`${name} cal c${i}`, c, cCal.coef[i], 1e-9));
  near(`${name} cal r2`, cal.r2, cCal.r2, 1e-9);
  // 完整报告
  const ranges = [[1e3, 1e4], [1e4, 1e5], [1e5, 1e6]];
  const rep = js.report({ sl: unk, base: uBase, peaks: uPeaksAll, cal, ranges, resample: 0, smooth: 3 });
  const crep = apiC({ cmd: 'report', slices: unk, a: uBase.a, b: uBase.b, peaks: cPeaksAll, cal: { coef: cal.coef }, ranges, smooth: 3, tM: 0 });
  ['Mn', 'Mw', 'MP', 'Mz', 'Mz1', 'PDI', 'sumW'].forEach(k => near(`${name} ${k}`, rep[k], crep[k], 1e-6));
  ranges.forEach((_, i) => near(`${name} range${i}`, rep.ranges[i], crep.ranges[i], 1e-6));
  cmpArr(`${name} slices`, rep.slices, crep.slices, 1e-6);
  cmpArr(`${name} dist`, rep.slicesSmooth, crep.distribution, 1e-6);
  cmpArr(`${name} cum`, rep.cum, crep.cumulative, 1e-6);
  rep.perPeak.forEach((p, i) => { ['Mw', 'Mn', 'Mz', 'Mz1', 'PDI'].forEach(k => near(`${name} perPeak${i} ${k}`, p[k], crep.perPeak[i][k], 1e-6)); });
  ['Mw', 'Mn', 'Mz', 'Mz1'].forEach(k => near(`${name} peakAvg ${k}`, rep.peakAvg[k], crep.peakAvg[k], 1e-6));
  // 系统适用性：JS 端按 bReport 公式复算
  const sys = uPeaksAll.map(p => { const s = js.shapeParams(unk, uBase, p.ta, p.tr, p.h); const Wb = s && s.W05 ? 4 * s.W05 / 2.3548 : null; return { W05: s ? s.W05 : null, As: s ? s.As : null, Wb }; });
  crep.sys.forEach((c, i) => {
    near(`${name} sys${i} W05`, sys[i].W05 || 0, c.W05 || 0, 1e-6);
    near(`${name} sys${i} As`, sys[i].As == null ? 0 : sys[i].As, c.As == null ? 0 : c.As, 1e-6);
  });
  console.log(`case ${name}: Mn=${rep.Mn ? rep.Mn.toFixed(0) : '-'} Mw=${rep.Mw ? rep.Mw.toFixed(0) : '-'} PDI=${rep.PDI ? rep.PDI.toFixed(3) : '-'} (js==cpp within tol)`);
}

const demoDir = path.join(CPP, 'demo');
const dataDir = path.join(ROOT, '..', 'demo_data');
const stdMw = [2e6, 5e5, 1e5, 2e4, 5e3, 1e3];

runCase('demo_s1', fs.readFileSync(path.join(demoDir, 'demo_std.txt'), 'utf8'), fs.readFileSync(path.join(demoDir, 'demo_s1.txt'), 'utf8'), stdMw, 2);
const stdMix1 = fs.readFileSync(path.join(dataDir, 'std_mix1.txt'), 'utf8');
const stdMix2 = fs.readFileSync(path.join(dataDir, 'std_mix2.txt'), 'utf8');
const mw6 = [2e6, 5e5, 1e5, 2e4, 5e3, 1e3];
const mw1 = [2e6, 5e5, 1e5, 2e4];
for (const s of ['sample_1.txt', 'sample_2.txt', 'sample_3.txt']) {
  runCase(s, stdMix1, fs.readFileSync(path.join(dataDir, s), 'utf8'), mw6, 2);
}
runCase('mix2+s1', stdMix2, fs.readFileSync(path.join(dataDir, 'sample_1.txt'), 'utf8'), mw1, 2);
runCase('mix2+s1-linear', stdMix2, fs.readFileSync(path.join(dataDir, 'sample_1.txt'), 'utf8'), mw1, 0);

console.log(`\n=== ${checks - fails}/${checks} checks passed, ${fails} failed ===`);
process.exit(fails ? 1 : 0);
