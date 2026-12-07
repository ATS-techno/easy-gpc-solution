// sync-frontend.mjs — assemble the Tauri frontend (src/) from the repo's
// source-of-truth files, so the UI is never duplicated by hand.
//
//   GPC_TwoModule.html  -> src/index.html   (with tauri-shim.js injected first)
//   help.html           -> src/help.html
//   demofiles/          -> src/demofiles/
//   ats_logo.png        -> src/ats_logo.png
//   src/tauri-shim.js   (already present, kept as-is)
//
// Run before `tauri dev` / `tauri build` (wired into package.json scripts and
// the CI workflow).

import { readFileSync, writeFileSync, mkdirSync, rmSync, cpSync, existsSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
const repoRoot = resolve(here, '../..');          // .../GPC Templates
const srcDir = join(here, 'src');

function read(p) { return readFileSync(p, 'utf8'); }

// 1) index.html = shim + main UI
const uiPath = join(repoRoot, 'GPC_TwoModule.html');
if (!existsSync(uiPath)) throw new Error('GPC_TwoModule.html not found at ' + uiPath);
let ui = read(uiPath);

// Inject the shim as the very first <script> so window.chrome.webview exists
// before the page's inline bridge script runs.
const shimTag = '<script src="./tauri-shim.js"></script>';
const headMarker = '<head>';
if (ui.includes(headMarker)) {
  ui = ui.replace(headMarker, headMarker + '\n' + shimTag);
} else {
  ui = shimTag + '\n' + ui;
}
writeFileSync(join(srcDir, 'index.html'), ui, 'utf8');
console.log('sync: index.html (UI + shim)');

// 2) help.html
const helpPath = join(repoRoot, 'help.html');
if (existsSync(helpPath)) {
  writeFileSync(join(srcDir, 'help.html'), read(helpPath), 'utf8');
  console.log('sync: help.html');
}

// 3) demofiles/
const demoSrc = join(repoRoot, 'demofiles');
const demoDst = join(srcDir, 'demofiles');
if (existsSync(demoSrc)) {
  rmSync(demoDst, { recursive: true, force: true });
  cpSync(demoSrc, demoDst, { recursive: true });
  console.log('sync: demofiles/');
}

// 4) ats_logo.png
const logoPath = join(repoRoot, 'ats_logo.png');
if (existsSync(logoPath)) {
  writeFileSync(join(srcDir, 'ats_logo.png'), readFileSync(logoPath));
  console.log('sync: ats_logo.png');
}

console.log('sync: frontend assembled into src/');
