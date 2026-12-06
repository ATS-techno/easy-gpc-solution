// crosscheck_wasm.js — 验证 web/wasm/gpcpp.wasm 与 C++(exe) 计算结果一致
// 用法: node web/crosscheck_wasm.js
'use strict';
const fs = require('fs');
const path = require('path');
const cp = require('child_process');
const os = require('os');

const ROOT = path.resolve(__dirname, '..'); // GPC Templates/
const CPP = path.join(ROOT, 'cpp', 'gpcpp');
const CLI = path.join(CPP, 'build_release', 'gpcpp_json_cli.exe');
const wasmDir = path.join(__dirname, 'wasm');

if (!fs.existsSync(CLI)) { console.error('build gpcpp first'); process.exit(2); }

function apiC(reqObj) {
  const tmp = path.join(os.tmpdir(), `gpcreq_${process.pid}_${Math.random().toString(36).slice(2)}.json`);
  fs.writeFileSync(tmp, JSON.stringify(reqObj));
  const out = cp.execSync(`"${CLI}" "${tmp}"`, { encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 });
  fs.unlinkSync(tmp);
  return JSON.parse(out.trim());
}

// load wasm module
const createModule = require(path.join(wasmDir, 'gpcpp.js'));

function apiW(reqObj, call) { return JSON.parse(call(JSON.stringify(reqObj))); }

function deepEq(a, b, tol = 1e-9) {
  if (a === null && b === null) return true;
  if (typeof a === 'number' && typeof b === 'number') return Math.abs(a - b) <= tol * (1 + Math.abs(b));
  if (Array.isArray(a) && Array.isArray(b)) return a.length === b.length && a.every((x, i) => deepEq(x, b[i], tol));
  if (a && b && typeof a === 'object' && typeof b === 'object') {
    const ka = Object.keys(a).sort(), kb = Object.keys(b).sort();
    return ka.length === kb.length && ka.every((k, i) => k === kb[i] && deepEq(a[k], b[k], tol));
  }
  return a === b;
}

(async () => {
  const Module = await createModule();
  const call = (req) => Module.ccall('gpc_api', 'string', ['string'], [JSON.stringify(req)]);

  // 构造若干请求：小用例 + 真实数据
  const reqs = [
    { cmd: 'version' },
    { cmd: 'base', slices: [[4, 0.02], [4.1, 0.02], [4.2, 0.021], [6, 0.9], [8, 0.02]] },
    { cmd: 'buildCal', points: [{ tr: 6, mw: 2e6 }, { tr: 8, mw: 5e5 }, { tr: 10, mw: 1e5 }, { tr: 12, mw: 2e4 }], deg: 2 },
    { cmd: 'mwAt', coef: [7, -0.1], tr: 9 },
  ];
  const demoDir = path.join(CPP, 'demo');
  const dataDir = path.join(ROOT, '..', 'demo_data');
  function slicesOf(txt) { // parse like parseChrom
    const out = [];
    txt.split(/\r?\n/).forEach(ln => {
      ln = ln.trim(); if (!ln || ln.startsWith('#')) return;
      const p = ln.split(/[\s,;]+/).filter(Boolean);
      if (p.length >= 2) { const a = +p[0], b = +p[1]; if (isFinite(a) && isFinite(b)) out.push([a, b]); }
    });
    return out;
  }
  const stdTxt = fs.readFileSync(path.join(dataDir, 'std_mix1.txt'), 'utf8');
  const unkTxt = fs.readFileSync(path.join(dataDir, 'sample_1.txt'), 'utf8');
  const demoS = slicesOf(fs.readFileSync(path.join(demoDir, 'demo_std.txt'), 'utf8'));
  const demoU = slicesOf(fs.readFileSync(path.join(demoDir, 'demo_s1.txt'), 'utf8'));
  const s1 = slicesOf(stdTxt), u1 = slicesOf(unkTxt);
  reqs.push({ cmd: 'findPeaks', slices: s1, thresholdPct: 2, minSep: 0.3 });
  reqs.push({ cmd: 'base', slices: u1 });
  reqs.push({ cmd: 'findPeaks', slices: u1, thresholdPct: 2, minSep: 0.3 });
  // report on demo (cal built from std peaks inside the C++ core)
  const pk = apiC({ cmd: 'findPeaks', slices: demoS, thresholdPct: 2, minSep: 0.3 }).peaks;
  const mw = [2e6, 5e5, 1e5, 2e4, 5e3, 1e3];
  const pts = pk.slice(0, 6).map((p, i) => ({ tr: p[0], mw: mw[i] }));
  reqs.push({ cmd: 'buildCal', points: pts, deg: 3 });
  const upk = apiC({ cmd: 'findPeaks', slices: demoU, thresholdPct: 2, minSep: 0.3 }).peaks;
  const pkFull = upk.map(p => { const lim = apiC({ cmd: 'peakLimits', slices: demoU, tr: p[0], a: 0, b: 0 }); return { tr: p[0], h: p[1], ta: lim.ta, tb: lim.tb }; });
  reqs.push({ cmd: 'report', slices: demoU, a: 0.0151, b: 0, peaks: pkFull, points: pts, deg: 3, ranges: [[1e3, 1e4], [1e4, 1e5], [1e5, 1e6]], smooth: 5, tM: 2.5 });
  // report on real data
  const spk2 = apiC({ cmd: 'findPeaks', slices: s1, thresholdPct: 2, minSep: 0.3 }).peaks;
  const pts2 = spk2.slice(0, 6).map((p, i) => ({ tr: p[0], mw: mw[i] }));
  const upk2 = apiC({ cmd: 'findPeaks', slices: u1, thresholdPct: 2, minSep: 0.3 }).peaks;
  const pkFull2 = upk2.map(p => { const lim = apiC({ cmd: 'peakLimits', slices: u1, tr: p[0], a: 0, b: 0 }); return { tr: p[0], h: p[1], ta: lim.ta, tb: lim.tb }; });
  reqs.push({ cmd: 'report', slices: u1, a: 0.02, b: 0.001, peaks: pkFull2, points: pts2, deg: 2, ranges: [[1e3, 1e4], [1e4, 1e5], [1e5, 1e6], [1e6, 1e7]], smooth: 3 });

  let fail = 0;
  for (const rq of reqs) {
    const c = apiC(rq);
    const w = JSON.parse(call(rq));
    if (!c.ok || !w.ok) { console.log('ERR branch:', rq.cmd, JSON.stringify(c).slice(0, 100), JSON.stringify(w).slice(0, 100)); fail++; continue; }
    const cmp = { ...c }; delete cmp.ok;
    const cmpw = { ...w }; delete cmpw.ok;
    const big = rq.cmd === 'report';
    const eq = deepEq(cmp, cmpw, big ? 1e-6 : 1e-9);
    console.log((eq ? 'OK  ' : 'FAIL') + ' ' + rq.cmd + (big ? ' (Mn=' + w.Mn.toFixed(0) + ' Mw=' + w.Mw.toFixed(0) + ' PDI=' + w.PDI.toFixed(4) + ')' : ''));
    if (!eq) {
      fail++;
      for (const k of Object.keys(cmp)) if (!deepEq(cmp[k], cmpw[k], big ? 1e-6 : 1e-9)) console.log('  key diff:', k, String(JSON.stringify(cmp[k])).slice(0, 80), 'vs', String(JSON.stringify(cmpw[k])).slice(0, 80));
    }
  }
  console.log(fail ? `\n=== ${fail} FAILED ===` : '\n=== wasm == native exe (all cases) ===');
  process.exit(fail ? 1 : 0);
})().catch(e => { console.error('fatal', e); process.exit(1); });
