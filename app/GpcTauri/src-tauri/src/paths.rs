// paths.rs — mirrors Native.cs AppPaths.
//
//   * User data (database, backups, WebView2/webview profile) ALWAYS lives under
//     the per-user data dir so it survives upgrades/uninstalls.
//   * Program assets (web UI, native core) live next to the executable when
//     installed; the Tauri bundle places the frontend inside the .app, so the
//     web assets are read from the bundle. The native core is linked in.

use std::path::PathBuf;

fn data_root() -> PathBuf {
    // %LOCALAPPDATA%\GPCWorkstation on Windows; ~/Library/Application Support/GPCWorkstation on macOS
    let base = dirs::data_local_dir().unwrap_or_else(|| dirs::document_dir().unwrap_or_else(|| std::env::temp_dir()));
    base.join("GPCWorkstation")
}

/// Root of user data (database, backups, webview profile).
pub fn base_dir() -> PathBuf {
    data_root()
}

/// SQLite database file (created on first open by the core).
pub fn database_file() -> PathBuf {
    data_root().join("gpc.db")
}

/// Automatic-backup folder.
pub fn backup_dir() -> PathBuf {
    data_root().join("backups")
}

/// WebView2 / webview user-data dir.
pub fn user_data_dir() -> PathBuf {
    data_root().join("webview")
}

/// User's Documents folder (dialog default), with a temp fallback.
pub fn documents_dir() -> PathBuf {
    dirs::document_dir().unwrap_or_else(|| std::env::temp_dir())
}
