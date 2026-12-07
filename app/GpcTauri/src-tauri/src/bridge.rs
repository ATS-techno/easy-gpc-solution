// bridge.rs — the Tauri host bridge, mirroring the C# WebView2 host
// (MainWindow.xaml.cs OnMessage). The web page sends
//   {id, cmd, payload}
// and expects back
//   {id, ok, data, error}
// where `data` is a JSON *string* (the page does JSON.parse on it).
//
// Commands: engine, db, state, backup, backups, db_pick, print, info.

use serde_json::{json, Value};
use std::path::PathBuf;
use std::sync::Mutex;
use tauri::{AppHandle, Manager};

use crate::gpcpp;
use crate::paths;

/// Shared host state: the open database path and the active project id.
#[derive(Clone)]
pub struct HostState {
    pub db_path: PathBuf,
    pub project_id: String,
}

static HOST: Mutex<Option<HostState>> = Mutex::new(None);

/// Initialise the host: open (create) the database and select/create a project.
/// Mirrors C# OpenDatabase() + SelectOrCreateProject().
pub fn init(app: &AppHandle) -> Result<(), String> {
    let db = paths::database_file();
    let answer = gpcpp::call(&json!({ "cmd": "db_open", "path": db.to_string_lossy() }).to_string());
    let v: Value = serde_json::from_str(&answer).map_err(|e| e.to_string())?;
    if v.get("ok").and_then(|x| x.as_bool()) != Some(true) {
        return Err(v.get("error").and_then(|x| x.as_str()).unwrap_or("db_open failed").to_string());
    }
    let project_id = select_or_create_project()?;
    *HOST.lock().unwrap() = Some(HostState { db_path: db, project_id });
    // automatic backup at startup (best-effort)
    auto_backup(paths::backup_dir(), 6 * 3600);
    Ok(())
}

fn state() -> HostState {
    HOST.lock().unwrap().clone().unwrap_or(HostState {
        db_path: paths::database_file(),
        project_id: String::new(),
    })
}
/// Mirror of C# SelectOrCreateProject().
fn select_or_create_project() -> Result<String, String> {
    let sid = state().project_id;
    if !sid.is_empty() {
        return Ok(sid);
    }
    let answer = gpcpp::call(&json!({ "cmd": "db_project_list" }).to_string());
    if let Ok(v) = serde_json::from_str::<Value>(&answer) {
        if let Some(projects) = v.get("projects").and_then(|x| x.as_array()) {
            if let Some(first) = projects.first() {
                if let Some(id) = first.get("id").and_then(|x| x.as_str()) {
                    return Ok(id.to_string());
                }
            }
        }
    }
    let answer = gpcpp::call(&json!({ "cmd": "db_project_new", "name": "工作站工程" }).to_string());
    let v: Value = serde_json::from_str(&answer).map_err(|e| e.to_string())?;
    v.get("id").and_then(|x| x.as_str()).map(|s| s.to_string())
        .ok_or_else(|| "db_project_new failed".to_string())
}

/// Mirror of C# PrepareDbRequest(): inject project_id and resolve names→ids.
fn prepare_db_request(payload: &str) -> String {
    let mut obj: Value = match serde_json::from_str(payload) {
        Ok(v) => v,
        Err(_) => return payload.to_string(),
    };
    let map = match obj.as_object_mut() {
        Some(m) => m,
        None => return payload.to_string(),
    };
    let pid = state().project_id;
    map.entry("project_id").or_insert(json!(pid));

    let cmd = map.get("cmd").and_then(|x| x.as_str()).unwrap_or("").to_string();
    if cmd == "db_result_save" {
        if !map.contains_key("method_id") {
            if let Some(name) = map.get("method_name").and_then(|x| x.as_str()) {
                if !name.is_empty() {
                    if let Some(id) = find_id("db_method_list", "name", name) {
                        map.insert("method_id".into(), json!(id));
                    }
                }
            }
        }
        if !map.contains_key("sample_item_id") {
            if let Some(name) = map.get("sample_name").and_then(|x| x.as_str()) {
                if !name.is_empty() {
                    if let Some(id) = find_id("db_item_list", "name", name) {
                        map.insert("sample_item_id".into(), json!(id));
                    }
                }
            }
        }
    }
    serde_json::to_string(&obj).unwrap_or_else(|_| payload.to_string())
}

/// Mirror of C# FindId().
fn find_id(list_cmd: &str, field: &str, name: &str) -> Option<String> {
    let pid = state().project_id;
    let answer = gpcpp::call(&json!({ "cmd": list_cmd, "project_id": pid }).to_string());
    let v: Value = serde_json::from_str(&answer).ok()?;
    let key = if list_cmd == "db_method_list" { "methods" } else { "items" };
    let arr = v.get(key)?.as_array()?;
    for item in arr {
        if item.get(field).and_then(|x| x.as_str()) == Some(name) {
            if let Some(id) = item.get("id").and_then(|x| x.as_str()) {
                return Some(id.to_string());
            }
        }
    }
    None
}

/// Mirror of C# BuildState(): export the project and attach method points.
fn build_state() -> String {
    let pid = state().project_id;
    let export = gpcpp::call(&json!({ "cmd": "db_project_export", "project_id": pid }).to_string());
    let doc: Value = match serde_json::from_str(&export) {
        Ok(v) => v,
        Err(_) => return export,
    };
    let data = match doc.get("data") {
        Some(d) => d,
        None => return export,
    };
    let mut root = data.clone();
    if let Some(methods) = root.get_mut("methods").and_then(|x| x.as_array_mut()) {
        for m in methods.iter_mut() {
            if let Some(id) = m.get("id").and_then(|x| x.as_str()) {
                let got = gpcpp::call(&json!({ "cmd": "db_method_get", "id": id }).to_string());
                if let Ok(gv) = serde_json::from_str::<Value>(&got) {
                    if let Some(points) = gv.get("points") {
                        m["points"] = points.clone();
                    }
                }
            }
        }
    }
    json!({
        "ok": true,
        "project": root.get("project").cloned().unwrap_or(Value::Null),
        "items": root.get("items").cloned().unwrap_or(Value::Null),
        "methods": root.get("methods").cloned().unwrap_or(Value::Null),
        "results": root.get("results").cloned().unwrap_or(Value::Null),
    })
    .to_string()
}

/// Mirror of C# BackupDatabase(): save-file dialog + db_backup.
fn backup_database(app: &AppHandle) -> String {
    use tauri_plugin_dialog::{DialogExt, FilePath};
    let stamp = chrono::Local::now().format("%Y%m%d_%H%M%S");
    let target = app.dialog().file()
        .set_title("备份数据库")
        .set_file_name(format!("gpc_backup_{stamp}.db"))
        .blocking_save_file();
    match target {
        Some(FilePath::Path(target)) => {
            let db = state().db_path.to_string_lossy().to_string();
            let answer = gpcpp::call(&json!({ "cmd": "db_backup", "path": db, "to": target.to_string_lossy() }).to_string());
            match serde_json::from_str::<Value>(&answer) {
                Ok(v) if v.get("ok").and_then(|x| x.as_bool()) == Some(true) => json!({ "ok": true, "path": target.to_string_lossy() }).to_string(),
                Ok(v) => json!({ "ok": false, "error": v.get("error").and_then(|x| x.as_str()).unwrap_or("backup failed") }).to_string(),
                Err(e) => json!({ "ok": false, "error": e.to_string() }).to_string(),
            }
        }
        _ => json!({ "ok": true, "cancelled": true }).to_string(),
    }
}

/// Mirror of C# BuildBackupInfo().
fn build_backup_info() -> String {
    let dir = paths::backup_dir();
    let count = std::fs::read_dir(&dir)
        .map(|rd| rd.filter_map(|e| e.ok()).filter(|e| {
            e.file_name().to_string_lossy().starts_with("gpc_")
                && e.file_name().to_string_lossy().ends_with(".db")
        }).count())
        .unwrap_or(0);
    let newest = newest_backup();
    let last = newest.as_ref()
        .and_then(|p| std::fs::metadata(p).ok())
        .and_then(|md| md.modified().ok())
        .map(|t| {
            let dt: chrono::DateTime<chrono::Local> = t.into();
            dt.format("%Y-%m-%d %H:%M").to_string()
        })
        .unwrap_or_default();
    json!({ "ok": true, "dir": dir.to_string_lossy(), "count": count, "keep": 10, "last": last, "interval": "6h" }).to_string()
}

fn newest_backup() -> Option<PathBuf> {
    let dir = paths::backup_dir();
    let mut files: Vec<PathBuf> = std::fs::read_dir(&dir).ok()?
        .filter_map(|e| e.ok())
        .map(|e| e.path())
        .filter(|p| {
            p.file_name().map(|n| n.to_string_lossy().starts_with("gpc_") && n.to_string_lossy().ends_with(".db")).unwrap_or(false)
        })
        .collect();
    files.sort();
    files.last().cloned()
}

/// Mirror of C# RunAutoBackup(): snapshot if older than min_age seconds, keep 10.
pub fn auto_backup(dir: PathBuf, min_age_secs: i64) {
    let _ = std::fs::create_dir_all(&dir);
    if let Some(newest) = newest_backup() {
        if let Ok(md) = std::fs::metadata(&newest) {
            if let Ok(modified) = md.modified() {
                let age = std::time::SystemTime::now().duration_since(modified).unwrap_or_default();
                if (age.as_secs() as i64) < min_age_secs {
                    return;
                }
            }
        }
    }
    let stamp = chrono::Local::now().format("%Y%m%d_%H%M%S");
    let target = dir.join(format!("gpc_{stamp}.db"));
    let db = state().db_path.to_string_lossy().to_string();
    let answer = gpcpp::call(&json!({ "cmd": "db_backup", "path": db, "to": target.to_string_lossy() }).to_string());
    if let Ok(v) = serde_json::from_str::<Value>(&answer) {
        if v.get("ok").and_then(|x| x.as_bool()) != Some(true) {
            return;
        }
    }
    // keep newest 10
    let mut all: Vec<PathBuf> = std::fs::read_dir(&dir).into_iter().flatten().flatten()
        .map(|e| e.path())
        .filter(|p| p.file_name().map(|n| n.to_string_lossy().starts_with("gpc_") && n.to_string_lossy().ends_with(".db")).unwrap_or(false))
        .collect();
    all.sort();
    while all.len() > 10 {
        let old = all.remove(0);
        let _ = std::fs::remove_file(old);
    }
}

/// Mirror of C# PickDatabase(): open-file dialog + db_open + reselect project.
fn pick_database(app: &AppHandle) -> String {
    use tauri_plugin_dialog::{DialogExt, FilePath};
    let db_dir = state().db_path.parent().map(|p| p.to_path_buf()).unwrap_or_else(paths::documents_dir);
    let picked = app.dialog().file()
        .set_title("打开数据库")
        .set_directory(db_dir)
        .blocking_pick_file();
    match picked {
        Some(FilePath::Path(path)) => {
            let answer = gpcpp::call(&json!({ "cmd": "db_open", "path": path.to_string_lossy() }).to_string());
            match serde_json::from_str::<Value>(&answer) {
                Ok(v) if v.get("ok").and_then(|x| x.as_bool()) == Some(true) => {
                    {
                        let mut g = HOST.lock().unwrap();
                        if let Some(s) = g.as_mut() {
                            s.db_path = path.clone();
                            s.project_id = String::new();
                        }
                    }
                    match select_or_create_project() {
                        Ok(pid) => {
                            let mut g = HOST.lock().unwrap();
                            if let Some(s) = g.as_mut() { s.project_id = pid; }
                            json!({ "ok": true, "path": path.to_string_lossy() }).to_string()
                        }
                        Err(e) => json!({ "ok": false, "error": e }).to_string(),
                    }
                }
                Ok(v) => json!({ "ok": false, "error": v.get("error").and_then(|x| x.as_str()).unwrap_or("db_open failed") }).to_string(),
                Err(e) => json!({ "ok": false, "error": e.to_string() }).to_string(),
            }
        }
        _ => json!({ "ok": true, "cancelled": true }).to_string(),
    }
}

/// The single Tauri command the page's shim calls. Takes {id, cmd, payload}
/// and returns {id, ok, data, error} (data is a JSON string).
#[tauri::command]
pub fn host_call(app: AppHandle, req: Value) -> Value {
    let id = req.get("id").cloned().unwrap_or(Value::Null);
    let cmd = req.get("cmd").and_then(|x| x.as_str()).unwrap_or("").to_string();
    let payload = match req.get("payload") {
        Some(Value::String(s)) => s.clone(),
        Some(v) if !v.is_null() => v.to_string(),
        _ => "{}".to_string(),
    };

    let (ok, data, error) = match cmd.as_str() {
        "engine" => (true, gpcpp::call(&payload), String::new()),
        "db" => (true, gpcpp::call(&prepare_db_request(&payload)), String::new()),
        "state" => (true, build_state(), String::new()),
        "backup" => (true, backup_database(&app), String::new()),
        "backups" => (true, build_backup_info(), String::new()),
        "db_pick" => (true, pick_database(&app), String::new()),
        "info" => (
            true,
            json!({
                "version": env!("CARGO_PKG_VERSION"),
                "database": state().db_path.to_string_lossy(),
                "project": state().project_id,
                "core": gpcpp::version(),
            })
            .to_string(),
            String::new(),
        ),
        "print" => {
            // Trigger the webview's print dialog.
            if let Some(w) = app.get_webview_window("main") {
                let _ = w.print();
            }
            (true, "{}".to_string(), String::new())
        }
        other => (false, "{}".to_string(), format!("unknown command: {other}")),
    };

    json!({ "id": id, "ok": ok, "data": data, "error": error })
}
