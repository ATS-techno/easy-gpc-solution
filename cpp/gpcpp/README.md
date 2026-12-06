# gpcpp — GPC algorithm core (C++17)

The calculation core behind **GPC_TwoModule.html**: parsing of chromatograms, baseline,
peak detection, peak integration, calibration fitting and the molecular-weight
moment calculations (slice method).

## Source layout

```
cpp/gpcpp/
  include/gpcpp/
    gpcpp.hpp        algorithm core (header + implementation)
    gpcpp_json.h     minimal JSON reader/writer (header-only)
    gpcpp_api.h      JSON API layer (one request in, one response out)
  src/
    gpcpp.cpp        core implementation
    gpcpp_api.cpp    command dispatch for the JSON API
    gpcpp_db.cpp     SQLite store (projects / sequence items / methods / results)
    gpcpp_dll.cpp    C ABI wrapper -> gpcpp.dll (loaded by the desktop EXE)
    gpcpp_wasm.cpp   Emscripten binding:  gpc_api(const char* json) -> const char*
  cli/
    gpcpp_cli.cpp     command line front end (native)
    gpcpp_json_cli.cpp  JSON API front end (reads a request file, prints the response)
  tests/
    gpcpp_tests.cpp  unit tests (ctest "unit")
    api_smoke.json   sample request for the JSON API
    run_json_cli.cmake  ctest driver for the JSON CLI
  demo/              small demo chromatograms
  build.ps1          native build (portable MSYS2 UCRT64 toolchain) + ctest
  build-ucrt64.ps1   same build, straight into build_ucrt64 (no ASCII mirror)
  build-wasm.ps1     Emscripten build -> web/wasm/gpcpp.js
  CMakeLists.txt     targets: gpcpp (static lib), gpcpp_dll (shared), gpcpp_cli,
                     gpcpp_json_cli, gpcpp_tests
  third_party/sqlite/  vendored SQLite amalgamation (public domain)
```

## Build

Native (portable MSYS2 UCRT64 in `%LOCALAPPDATA%\GpcCppToolchain\portable\msys64`):

```powershell
powershell -ExecutionPolicy Bypass -File cpp\gpcpp\build.ps1            # Release + ctest
powershell -ExecutionPolicy Bypass -File cpp\gpcpp\build.ps1 -BuildType Debug
```

Artifacts land in `cpp/gpcpp/build_release/`
(`gpcpp_cli.exe`, `gpcpp_json_cli.exe`, `gpcpp_tests.exe`, `libgpcpp.a`).

WebAssembly (emsdk in `%LOCALAPPDATA%\GpcCppToolchain\emsdk\emsdk`):

```powershell
powershell -ExecutionPolicy Bypass -File cpp\gpcpp\build-wasm.ps1        # single file (file:// safe)
powershell -ExecutionPolicy Bypass -File cpp\gpcpp\build-wasm.ps1 -NoSingleFile
```

Output: `web/wasm/gpcpp.js` (+ `gpcpp.wasm` when `-NoSingleFile` is used).
The single-file build embeds the wasm as base64 so a page opened straight from
disk can load the engine without a cross-origin fetch.

## JSON API

`gpcpp::apiHandle(json)` takes `{"cmd": "...", ...}` and always answers with
`{"ok":true,...}` or `{"ok":false,"error":"..."}`.

| cmd | input | output |
| --- | --- | --- |
| `version` | – | `{"ok":true,"version":"..."}` |
| `parse` | `text` | `{"points":[[tR,response],...]}` |
| `base` | `points` | `{"a":..,"b":..}` |
| `findPeaks` | `points`, `noise`, `minSep`, `base` | `{"peaks":[[tR,height],...]}` |
| `peakLimits` | `points`, `tR`, `base` | `{"ta":..,"tb":..}` |
| `peakArea` | `points`, `ta`, `tb`, `base` | `{"area":..}` |
| `shape` | `points`, `ta`, `tb`, `base` | `{"W05":..,"As":..,"N":..}` |
| `buildCal` | `points` (tR + Mw), `deg` | `{"coef":[...],"r":..,"r2":..}` |
| `mwAt` | `coef`, `tR` | `{"mw":..}` |
| `report` | full sample request | moments, per-peak results, distribution, calibration info |

## Consistency checks

```powershell
node web\crosscheck.js        # JS mirror (gpc_core.js) vs the native C++ core
node web\crosscheck_wasm.js   # WebAssembly engine vs the native C++ core
```

Both harnesses must report `333/333` identical results.

## Shared library (gpcpp.dll)

`build.ps1` also produces **`build_release/gpcpp.dll`** — the same core with a
plain C ABI, used by the desktop application (`app/GpcWorkstation`):

```c
const char* gpc_api(const char* requestJson);  // JSON request -> JSON answer
void        gpc_db_close();
```

The library is linked statically (`-static`), so it has no runtime dependencies
beyond the Windows API and can be embedded into a single-file EXE.
The `db_*` commands are only available in the native build (not in the WASM one).
