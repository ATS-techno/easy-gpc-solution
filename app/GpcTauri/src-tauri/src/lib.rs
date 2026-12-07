// lib.rs — Tauri application entry. Wires the web bridge (host_call) and the
// native core, mirroring the C# host's startup (open db, select project,
// auto-backup timer).

mod bridge;
mod gpcpp;
mod paths;

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    let builder = tauri::Builder::default()
        .plugin(tauri_plugin_dialog::init())
        .plugin(tauri_plugin_opener::init())
        .invoke_handler(tauri::generate_handler![bridge::host_call])
        .setup(|app| {
            // Open (create) the database and pick/create the project.
            if let Err(e) = bridge::init(&app.handle().clone()) {
                eprintln!("host init failed: {e}");
            }
            // Periodic auto-backup every 30 min (snapshot only if >=6h old).
            std::thread::spawn(|| loop {
                std::thread::sleep(std::time::Duration::from_secs(30 * 60));
                bridge::auto_backup(paths::backup_dir(), 6 * 3600);
            });
            Ok(())
        });

    builder
        .build(tauri::generate_context!())
        .expect("error while building tauri application")
        .run(|app, event| {
            if let tauri::RunEvent::Exit = event {
                gpcpp::db_close();
                let _ = app;
            }
        });
}
