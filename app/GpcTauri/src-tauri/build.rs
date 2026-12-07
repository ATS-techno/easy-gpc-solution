// build.rs — compile the native gpcpp core (C++ + vendored SQLite) and link it
// into the Rust host. Uses the `cc` crate so it works with whatever C/C++
// compiler is on the host: MSVC/MinGW on Windows, Clang on macOS (CI).
//
// Two path hazards on this repo:
//   1. spaces + non-ASCII (GPC软件) in the source tree → stage to a clean temp dir
//   2. cc-rs/MSVC mangles absolute -I include paths (splits on backslash)
// Fix for (2): lay the headers out so every quoted #include resolves relative to
// the including file — NO -I flag is needed at all:
//   stage/src/*.cpp + sqlite3.c + sqlite3.h
//   stage/src/gpcpp/*.h        (so #include "gpcpp/gpcpp.hpp" works from src/)

fn main() {
    let manifest = std::env::var("CARGO_MANIFEST_DIR").unwrap();
    let src_tauri = std::path::PathBuf::from(&manifest);
    // up three levels: src-tauri → GpcTauri → app → <root>
    let gpcpp = src_tauri.join("../../../cpp/gpcpp").canonicalize().expect("cpp/gpcpp not found");

    // Stage into a clean ASCII temp dir.
    let stage = std::env::temp_dir().join("gpcpp_core_stage");
    let _ = std::fs::remove_dir_all(&stage);
    let src_dir = stage.join("src");
    std::fs::create_dir_all(&src_dir).unwrap();
    std::fs::create_dir_all(src_dir.join("gpcpp")).unwrap();

    // headers → src/gpcpp/  (quoted "gpcpp/x.h" resolves here)
    for h in &["gpcpp.hpp", "gpcpp_api.h", "gpcpp_db.h", "gpcpp_json.h"] {
        std::fs::copy(gpcpp.join("include/gpcpp").join(h), src_dir.join("gpcpp").join(h))
            .unwrap_or_else(|e| panic!("copy header {h}: {e}"));
    }
    // C++ sources + the C ABI wrapper → src/
    for f in &["gpcpp.cpp", "gpcpp_api.cpp", "gpcpp_db.cpp", "gpcpp_dll.cpp"] {
        std::fs::copy(gpcpp.join("src").join(f), src_dir.join(f))
            .unwrap_or_else(|e| panic!("copy source {f}: {e}"));
    }
    // SQLite amalgamation → src/ (sqlite3.c's #include "sqlite3.h" resolves here)
    std::fs::copy(gpcpp.join("third_party/sqlite/sqlite3.c"), src_dir.join("sqlite3.c"))
        .expect("copy sqlite3.c");
    std::fs::copy(gpcpp.join("third_party/sqlite/sqlite3.h"), src_dir.join("sqlite3.h"))
        .expect("copy sqlite3.h");

    // --- C++ core (no -I needed; includes are relative to src/) ---
    // Use the host's default C++ compiler so the objects match the linker:
    // MSVC cl.exe on Windows (pairs with MSVC link.exe), Clang on macOS.
    // (The core source is portable — no 0.0/0.0 NaN idiom — so MSVC accepts it.)
    let mut cpp = cc::Build::new();
    cpp.cpp(true)
        .std("c++17")
        .file(src_dir.join("gpcpp.cpp"))
        .file(src_dir.join("gpcpp_api.cpp"))
        .file(src_dir.join("gpcpp_db.cpp"))
        .file(src_dir.join("gpcpp_dll.cpp"));
    // The core has UTF-8 Chinese string literals (no BOM); on a GBK-code-page
    // Windows box MSVC must be told the source is UTF-8 or it misreads them.
    #[cfg(target_env = "msvc")]
    cpp.flag("/utf-8");
    cpp.compile("gpcpp_core");

    // --- vendored SQLite (C) ---
    let mut c = cc::Build::new();
    c.file(src_dir.join("sqlite3.c"))
        .define("SQLITE_THREADSAFE", Some("1"));
    c.flag_if_supported("-w");
    c.compile("gpcpp_sqlite");

    // Link the C++ runtime that the cc-compiled core needs. macOS uses LLVM's
    // libc++ (NOT the GNU stdc++ — linking -lstdc++ there fails with "library
    // 'stdc++' not found"); Linux and Windows/MinGW use stdc++. MSVC brings its
    // own C++ runtime, so nothing extra is needed there.
    #[cfg(target_os = "macos")]
    println!("cargo:rustc-link-lib=c++");
    #[cfg(all(unix, not(target_os = "macos")))]
    println!("cargo:rustc-link-lib=stdc++");
    #[cfg(all(windows, not(target_env = "msvc")))]
    println!("cargo:rustc-link-lib=dylib=stdc++");

    println!("cargo:rerun-if-changed={}", gpcpp.join("src").display());
    println!("cargo:rerun-if-changed={}", gpcpp.join("include").display());
    println!("cargo:rerun-if-changed={}", gpcpp.join("third_party/sqlite/sqlite3.c").display());
}
