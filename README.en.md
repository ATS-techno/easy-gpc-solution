# Easy GPC Solution

[English] | [中文](README.md)

Open-source **Gel Permeation Chromatography (GPC) / Size Exclusion Chromatography (SEC)** data analysis platform.

From building calibration curves from standards, to sample molecular-weight distribution calculation, overlay comparison, and report generation — all in one place.

![version](https://img.shields.io/badge/version-v1.2.0-blue)
![platform](https://img.shields.io/badge/platform-Windows%20%7C%20macOS-lightgrey)
![license](https://img.shields.io/badge/license-GPL--3.0-green)

---

## Table of Contents

- [Installation](#installation)
- [Quick Start](#quick-start)
- [Features](#features)
- [Methodology](#methodology)
- [Data Format](#data-format)
- [Export Reference](#export-reference)
- [Data & Backup](#data--backup)
- [Architecture](#architecture)
- [Build from Source](#build-from-source)
- [Directory Structure](#directory-structure)
- [Known Limitations](#known-limitations)
- [License](#license)

---

## Installation

### Windows

**Option 1 — Installer (recommended).** Download `EasyGPC_Solution_Setup_v1.2.0.exe` (~61 MB) and double-click to install.

The installer auto-detects the **Microsoft Edge WebView2 runtime** — the program's only external dependency. If missing, it installs it silently (requires internet); you can also download it manually: <https://developer.microsoft.com/microsoft-edge/webview2/>

Installs in **per-user** mode — no administrator rights required.

**Option 2 — Portable.** Copy `EasyGPC_Solution.exe` (65 MB) and run it directly; no installation needed. Requires WebView2 to be present (bundled with Windows 11 and recent Windows 10).

### macOS

Download a `.dmg` from the [v1.2.0 Release](https://github.com/284531733/easy-gpc-solution/releases/tag/v1.2.0) page:

- `Easy.GPC.Solution_1.2.0_aarch64.dmg` — **Apple Silicon** (M1/M2/M3/M4)
- `Easy.GPC.Solution_1.2.0_x64.dmg` — **Intel**

> **Note:** the macOS build is not yet code-signed / notarized. On first launch, **right-click → Open** (or System Settings → Privacy & Security → "Open Anyway").

### Dependencies

| Component | Install needed? |
|---|---|
| .NET 8 runtime | ❌ Bundled in the EXE |
| Native C++ core `gpcpp` | ❌ Embedded in the EXE, unpacked at launch |
| UCRT / KERNEL32 | ❌ Built into Windows 10+ |
| **WebView2 runtime** | ✅ **The only external dependency** (Windows) |

System requirements: Windows 10 (1809+) / Windows 11, 64-bit; or macOS (Apple Silicon / Intel).

---

## Quick Start

1. **Import standards** — click or drag data files (CSV / TXT) into the "Standards" area on the left.
2. **Build calibration** — click a file name to load → `Auto Peak` → enter each peak's nominal molecular weight → `Fit Calibration` → `Save as Method`.
3. **Import samples** — click or drag data files into the "Samples" area on the left.
4. **Process a sample** — click the sample file name to load → `Auto Peak` → `Compute Report`.
5. **Generate the report** — `View Report` → `Print / Save PDF`.

> No data? On the home screen click **Load Demo Project** — it loads two **cross-covering** standard mixtures (std_mix1: high-MW range + low-MW bridge peaks; std_mix2: low-MW range + high-MW bridge peaks), merged into one calibration curve spanning 200 – 2,000,000 g/mol with evenly spaced log₁₀M (11 standard points, R² ≈ 0.99998), plus 3 samples, so you can walk through the whole workflow.

Press **F1** or click **Help** at the top to open the full in-app help document.

---

## Features

### Module A · Build Calibration
- Interactive chromatogram: baseline mode (drag two points), peak-selection mode, auto peak detection, clear peaks
- Peak table: start / end / t<sub>R</sub> / height / area / area% / W<sub>0.5</sub> / A<sub>s</sub> / N
- Standard pool: enter nominal molecular weights, check the points to include in the fit; supports merging and weighted averaging
- Calibration fit: linear / quadratic / cubic, reports r and R²
- Save as a reusable method; method JSON import/export

### Module B · Data Processing
- Sample chromatogram + peak-selection table (with Mw from the calibration and an "include" checkbox)
- Calibration peak-overlay plot + per-peak molecular-weight table (M<sub>p</sub> / M<sub>n</sub> / M<sub>z</sub> / M<sub>z+1</sub> / PDI + area-weighted peak average)
- Distribution / cumulative plot + distribution table
- **Range content**: a live table under the MW-range input listing each range's weight fraction, share, and slice count, with a final "outside range" row for uncovered material
- Molecular-weight summary: M<sub>n</sub> / M<sub>w</sub> / M<sub>p</sub> / M<sub>z</sub> / M<sub>z+1</sub> / PDI / per-range shares / peak count
- Parameters: MW ranges, calibration t<sub>R</sub> range, distribution smoothing window, dead time, resampling
- Processed samples are marked **✓ Processed** in the sidebar

### Module V · View Data
Overlay multiple chromatograms for comparison; drag the x-axis to zoom, double-click to reset; normalization removes injection-volume differences.

### Module R · Report
Chromatogram, peak table, overlay plot, per-peak MW, distribution plot, distribution table, MW summary, **range content** + signature block and report timestamp; printable or saveable as PDF. Six worksheets can be switched between, with one-click combined export. **Batch reports** render the chromatogram, overlay, and distribution/cumulative charts for each processed sample into the document.

### More
- **Bilingual UI** (English / 中文), instant language switch
- **Three themes** (Slate / Ocean / Dark); chart canvases recolor with the theme
- **Batch reports**: select multiple processed samples, generate and print several reports at once
- **Database backup**: automatic (startup + periodic, keeps 10) and manual; switch / import databases
- **Method library**: save / load / JSON import-export
- **Project files**: sequence + methods + results saved and opened together
- **In-app help** (F1, covering data & backup, methodology, FAQ)

---

## Methodology

**Conventional calibration** — fit the standards' retention times t<sub>R</sub> against log<sub>10</sub>M with a polynomial to obtain the calibration curve log<sub>10</sub>M = f(t<sub>R</sub>); use the correlation coefficient r and coefficient of determination R² as goodness-of-fit criteria.

**Slice integration** — within each peak interval, discretize the elution curve into slices by retention time, assign each slice a molecular weight from the calibration curve, then compute moments over the **baseline-subtracted** response.

**Moment definitions**

| Quantity | Definition |
|---|---|
| Number-average M<sub>n</sub> | Σw / Σ(w/M) |
| Weight-average M<sub>w</sub> | Σ(w·M) / Σw |
| Z-average M<sub>z</sub> | Σ(w·M²) / Σ(w·M) |
| Z+1-average M<sub>z+1</sub> | Σ(w·M³) / Σ(w·M²) |
| Polydispersity index PDI | M<sub>w</sub> / M<sub>n</sub> |

**System suitability** — capacity factor k′, theoretical plates N, tailing factor A<sub>s</sub>, adjacent-peak resolution R<sub>s</sub>.

**Range content** — for a given MW range [M<sub>lo</sub>, M<sub>hi</sub>], the range weight fraction is the (normalized) sum of Σw over the slices falling inside the range; slices not covered by any range count as "outside range". Shares the same source as the range columns in the MW summary.

> Smoothing and resampling only change the shape of the distribution curve — they **do not change the moment results**.

---

## Data Format

Supports **ASCII plain text** exported by essentially any chromatography data system — two columns per line, `tR(min), response(AU)`:

```
tR(min), response(AU)
```

| Rule | Description |
|---|---|
| Separator | comma / tab / space / semicolon, mixable |
| Comments | lines starting with `#` are skipped |
| Blank lines | skipped |
| **Two columns** | columns 1 & 2 → (t<sub>R</sub>, response) |
| **Three+ columns** | columns **2 & 3** (column 1 skipped — for systems whose first column is an index / injection number) |
| Numbers | both values must be finite numbers, otherwise the line is dropped |
| Extensions | `.csv` `.txt` `.tsv` `.dat` |

**Example** (two columns):

```
# comment lines are skipped
5.50, 0.839
6.55, 0.790
7.60, 0.742
```

**Example** (three columns with a leading index — columns 2 & 3 are used):

```
1, 5.50, 0.839
2, 6.55, 0.790
```

---

## Export Reference

Each chart has **its own** export button; the export matches that chart:

| Location | Button | File | Content |
|---|---|---|---|
| A · Chromatogram | Export CSV (slice tR,response) | `chrom_std.csv` | Standard chromatogram data |
| A · Chromatogram | Export CSV (tR,M) | `calibration.csv` | Calibration standard points |
| B · Chart ① Sample chromatogram | Export CSV | `chrom_sample.csv` | Sample chromatogram data |
| B · Chart ① Sample chromatogram | Export PNG | `chrom.png` | Sample chromatogram |
| B · Chart ② Calibration overlay | Export CSV | `peak_mw.csv` | Per-peak MW table (with peak-average row) |
| B · Chart ② Calibration overlay | Export PNG | `overlay.png` | Calibration overlay plot |
| B · Chart ③ Distribution/cumulative | Distribution CSV | `distribution.csv` | log<sub>10</sub>M, dW/d(logM), cumulative |
| B · Chart ③ Distribution/cumulative | Distribution PNG | `distribution.png` | Distribution/cumulative plot |
| B · MW summary | Export CSV | — | Summary table |
| R · Worksheets | One-click export worksheets CSV | — | Six worksheets merged |

PNG is exported at the canvas's native resolution (1160×928), independent of the on-screen scaled size.

---

## Data & Backup

- **Database**: methods and project data are stored in `%LOCALAPPDATA%\GPCWorkstation\gpc.db` (SQLite, created on first launch). The settings menu (⚙ Settings ▾) shows the path and lets you import / switch databases.
- **Automatic backup**: one backup at startup; then checked roughly every 30 minutes, backing up once 6 hours have passed since the last. Backups are stored in `%LOCALAPPDATA%\GPCWorkstation\backups\gpc_yyyyMMdd_HHmmss.db`, keeping at most 10.
- **Manual backup**: the settings menu's "Backup Database" opens a save dialog.
- **Cross-device migration**: export methods as JSON and re-import; or copy `gpc.db` to another machine and load it via "Import Database / Switch Database".

---

## Architecture

```
┌─────────────────────────────────────────────────────────┐
│  EasyGPC_Solution.exe  (.NET 8 WPF, self-contained)     │
│                                                          │
│  ┌───────────────────────────────────────────────────┐  │
│  │  WebView2 control  →  https://app.local/index.html │  │
│  │                                                    │  │
│  │  UI layer: HTML / CSS / JS (Chromium rendering)     │  │
│  │  GPC_TwoModule.html · help.html                     │  │
│  └──────────────────────┬────────────────────────────┘  │
│                         │ postMessage / JSON             │
│  ┌──────────────────────▼────────────────────────────┐  │
│  │  Host layer: C# (message dispatch, print, state)    │  │
│  └──────────────────────┬────────────────────────────┘  │
│                         │ P/Invoke                       │
│  ┌──────────────────────▼────────────────────────────┐  │
│  │  Native core gpcpp (C++ + SQLite)                   │  │
│  │  calibration fit · slice integration · moments ·     │  │
│  │  system suitability · persistence                   │  │
│  └───────────────────────────────────────────────────┘  │
└─────────────────────────────────────────────────────────┘
```

- **The UI is a web page**: the entire UI is HTML/CSS/JS, rendered in WebView2 (Edge Chromium) inside the EXE window; press F12 for dev tools.
- **Computation is native**: the algorithms and database live in the C++ core `gpcpp`; JS calls it through a message bridge (`engine` / `db` / `state` / `print` / `info`).
- **macOS variant**: a **Tauri** host (`app/GpcTauri`, Rust + WKWebView) reuses the same HTML UI and the same C++ core, and is built for macOS via GitHub Actions. The Rust host exposes the same bridge commands through Tauri IPC.
- **Program files live in the install directory** (Windows): the installed copy places the UI (`web\`) and native core (`bin\gpcpp.dll`) next to the EXE and reads them from there at runtime; the portable single EXE falls back to unpacking its embedded resources to `%LOCALAPPDATA%\GPCWorkstation\`.
- **User data lives in %LOCALAPPDATA%**: the database `gpc.db`, automatic backups `backups\`, and the WebView2 profile `webview\` always live under `%LOCALAPPDATA%\GPCWorkstation\`, unaffected by upgrades / uninstalls.

### Install directory layout

```
%LOCALAPPDATA%\Programs\Easy GPC Solution\   (installed)
├── EasyGPC_Solution.exe      main program
├── web\                      UI (index.html / help.html / ats_logo.png / demofiles / wasm)
├── bin\gpcpp.dll             native core
├── README.md · LICENSE · RELEASE_NOTES.md
└── unins000.exe              uninstaller

%LOCALAPPDATA%\GPCWorkstation\               (user data; portable also unpacks UI here)
├── gpc.db · backups\        database and backups
├── webview\                 WebView2 profile
└── web\ · bin\              portable only: unpacked UI and core
```

---

## Build from Source

### Windows

**Dependencies**

- **.NET 8 SDK**
- **MSYS2 UCRT64**: `mingw-w64-ucrt-x86_64-{gcc,cmake,ninja}` (g++ 16+ / CMake 4+ / Ninja)
- **Inno Setup 6** (only for packaging the installer)

The toolchain defaults to `%LOCALAPPDATA%\GpcCppToolchain\`.

**Steps**

```powershell
# 1. Native C++ core (14 targets + 3 tests)
powershell -ExecutionPolicy Bypass -File cpp\gpcpp\build.ps1

# 2. Desktop EXE (native core + dotnet publish single-file)
powershell -ExecutionPolicy Bypass -File app\build.ps1

# 3. Installer (optional)
& "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe" installer.iss
```

Outputs: `dist\EasyGPC_Solution.exe` (65 MB), `dist\EasyGPC_Solution_Setup_v1.2.0.exe` (61 MB).

> ⚠️ **After changing the HTML you must re-run `app\build.ps1`** — the page is an embedded resource of the EXE; without a rebuild you keep running the old page.

### macOS

The macOS app is built with **Tauri** (`app/GpcTauri`) and compiled in CI on GitHub's macOS runners (`.github/workflows/macos-tauri.yml`), producing `.app` / `.dmg` for both Apple Silicon and Intel.

To build locally on a Mac:

```bash
cd app/GpcTauri
npm install
node sync-frontend.mjs        # assemble the frontend from the repo's source files
npx tauri build               # or: npx tauri build --target x86_64-apple-darwin
```

The native C++ core (`cpp/gpcpp`) is compiled by `src-tauri/build.rs` with Clang and linked into the Rust host automatically.

---

## Directory Structure

```
GPC软件/GPC Templates/
├── GPC_TwoModule.html      main UI (modules A/B/V/R + sequence bar + home)
├── help.html               in-app help document
├── installer.iss           Inno Setup installer script
├── LICENSE                 GPL-3.0
├── README.md / README.en.md / RELEASE_NOTES.md
├── ats_logo.png / ats.ico
├── .github/workflows/      GitHub Actions (macOS Tauri build)
├── app/
│   ├── build.ps1           one-click EXE build (Windows)
│   ├── GpcWorkstation/     WPF host (C#)
│   │   ├── MainWindow.xaml(.cs)   WebView2 host + message bridge
│   │   ├── Native.cs              resource unpack + P/Invoke
│   │   └── GpcWorkstation.csproj  embedded-resource declaration
│   └── GpcTauri/           Tauri host (Rust) for macOS
│       ├── src-tauri/             Rust bridge + FFI to gpcpp + build.rs
│       ├── src/                   frontend (tauri-shim.js; generated at build)
│       └── sync-frontend.mjs      assembles the frontend from repo sources
├── cpp/gpcpp/              native C++ core
│   ├── build.ps1
│   ├── src/ · include/ · cli/ · tests/
│   └── third_party/sqlite/
├── web/wasm/               WASM build of the core (browser route)
└── dist/                   build outputs
```

---

## Known Limitations

- **Windows**: the WPF + WebView2 host is Windows-only. The UI layer and native core are reused as-is.
- **macOS**: supported via the **Tauri** host (`app/GpcTauri`), built in CI. The macOS build is **not yet code-signed / notarized** (requires an Apple Developer ID certificate); until then, first launch needs right-click → Open.
- **WebView2 runtime required** (Windows): the EXE does not bundle it; it cannot start without it.
- The browser-side WASM build (`web/wasm/`) is currently only used for cross-checking and has not been released as a standalone product.

---

## License

This project is released under the **GNU General Public License v3.0** — see [LICENSE](LICENSE).

Copyright © 2026 ATS

> Third-party components retain their own licenses: .NET runtime (MIT), SQLite (public domain), WebView2 runtime (Microsoft license, installed only as an external dependency, not distributed with this project).
