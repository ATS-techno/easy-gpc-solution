using System;
using System.IO;
using System.Linq;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Threading;
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.Wpf;

namespace GpcWorkstation;

public partial class MainWindow : Window
{
    private const string HostName = "app.local";
    private string _projectId = "";

    public MainWindow()
    {
        InitializeComponent();
        System.Windows.Media.ImageSource? appIcon = LoadIcon();
        if (appIcon is not null) Icon = appIcon;
        Loaded += async (_, _) => await StartAsync();
        Closing += (_, _) =>
        {
            // a final snapshot, so the last state is never lost
            RunAutoBackup(TimeSpan.FromHours(1));
            Native.Close();
        };
    }

    /// <summary>Application icon (ATS) taken from the embedded ico.</summary>
    private static System.Windows.Media.ImageSource? LoadIcon()
    {
        try
        {
            using Stream? stream = typeof(MainWindow).Assembly.GetManifestResourceStream("app.ats.ico");
            if (stream is null) return null;
            var image = new System.Windows.Media.Imaging.BitmapImage();
            image.BeginInit();
            image.CacheOption = System.Windows.Media.Imaging.BitmapCacheOption.OnLoad;
            image.StreamSource = stream;
            image.EndInit();
            image.Freeze();
            return image;
        }
        catch (Exception)
        {
            return null;
        }
    }

    private async Task StartAsync()
    {
        try
        {
            AppPaths.ResolveAssets();
            var env = await CoreWebView2Environment.CreateAsync(null, AppPaths.UserDataDir);
            await Browser.EnsureCoreWebView2Async(env);
        }
        catch (Exception ex)
        {
            MessageBox.Show("无法初始化界面内核（WebView2）：\n" + ex.Message, "Easy GPC Solution",
                            MessageBoxButton.OK, MessageBoxImage.Error);
            return;
        }

        CoreWebView2 web = Browser.CoreWebView2;
        web.Settings.AreDefaultContextMenusEnabled = true;
        web.Settings.IsStatusBarEnabled = false;
        web.Settings.IsZoomControlEnabled = true;
        web.Settings.AreDevToolsEnabled = true;  // 启用开发者工具
        web.Settings.IsWebMessageEnabled = true;

        // the UI is served from https://app.local/ -> storage (IndexedDB etc.) works
        web.SetVirtualHostNameToFolderMapping(HostName, AppPaths.WebRoot,
                                               CoreWebView2HostResourceAccessKind.DenyCors);
        web.WebMessageReceived += OnMessage;
        web.DownloadStarting += OnDownload;
        web.NewWindowRequested += (_, e) => e.Handled = true;
        web.NavigationStarting += (_, e) =>
        {
            if (!e.Uri.StartsWith($"https://{HostName}", StringComparison.OrdinalIgnoreCase)) e.Cancel = true;
        };
        web.PermissionRequested += (_, e) => e.State = CoreWebView2PermissionState.Allow;

        OpenDatabase();

        // automatic snapshots: one at start-up (if the last one is old enough) and
        // every 30 minutes thereafter; the newest 10 copies are kept.
        RunAutoBackup(TimeSpan.FromHours(6));
        _backupTimer = new DispatcherTimer { Interval = TimeSpan.FromMinutes(30) };
        _backupTimer.Tick += (_, _) => RunAutoBackup(TimeSpan.FromHours(6));
        _backupTimer.Start();

        web.Navigate($"https://{HostName}/index.html");
    }

    /// <summary>Opens (and creates) the SQLite database that holds data and methods.</summary>
    private void OpenDatabase()
    {
        try
        {
            string db = AppPaths.DatabaseFile;
            string answer = Native.Call(JsonSerializer.Serialize(new { cmd = "db_open", path = db }));
            using (JsonDocument doc = JsonDocument.Parse(answer))
            {
                if (doc.RootElement.TryGetProperty("ok", out var ok) && !ok.GetBoolean())
                    throw new InvalidOperationException(answer);
            }

            SelectOrCreateProject();
        }
        catch (Exception ex)
        {
            MessageBox.Show("无法打开数据库：\n" + ex.Message, "Easy GPC Solution", MessageBoxButton.OK, MessageBoxImage.Warning);
        }
    }

    /// <summary>
    /// Reuses the first project of the currently open database, or creates one.
    /// The file itself is created by the core (sqlite3_open + schema) when it does
    /// not exist yet, so a fresh path always yields a usable database.
    /// </summary>
    private void SelectOrCreateProject()
    {
        string answer = Native.Call("{\"cmd\":\"db_project_list\"}");
        using (JsonDocument doc = JsonDocument.Parse(answer))
        {
            if (doc.RootElement.TryGetProperty("projects", out var projects) &&
                projects.GetArrayLength() > 0)
            {
                _projectId = projects[0].GetProperty("id").GetString() ?? "";
            }
        }

        if (string.IsNullOrEmpty(_projectId))
        {
            answer = Native.Call(JsonSerializer.Serialize(new { cmd = "db_project_new", name = "工作站工程" }));
            using JsonDocument doc = JsonDocument.Parse(answer);
            _projectId = doc.RootElement.GetProperty("id").GetString() ?? "";
        }
    }

    // ---------------------------------------------------------------- automatic backups
    private const int BackupKeep = 10;
    private DispatcherTimer? _backupTimer;

    private string BackupDir => Path.Combine(AppPaths.BaseDir, "backups");

    /// <summary>Newest snapshot in the backup folder, or null when there is none.</summary>
    private string? NewestBackup()
    {
        try
        {
            if (!Directory.Exists(BackupDir)) return null;
            string[] files = Directory.GetFiles(BackupDir, "gpc_*.db");
            return files.Length == 0 ? null : files.OrderByDescending(f => f, StringComparer.Ordinal).First();
        }
        catch
        {
            return null;
        }
    }

    /// <summary>
    /// Takes a timestamped snapshot of the database (WAL safe through the native core)
    /// and prunes the folder to the newest <see cref="BackupKeep"/> copies.
    /// A snapshot is only taken when the previous one is older than minAge.
    /// </summary>
    private void RunAutoBackup(TimeSpan minAge)
    {
        try
        {
            Directory.CreateDirectory(BackupDir);
            string? newest = NewestBackup();
            if (newest != null && DateTime.Now - File.GetLastWriteTime(newest) < minAge) return;

            string target = Path.Combine(BackupDir, $"gpc_{DateTime.Now:yyyyMMdd_HHmmss}.db");
            string answer = Native.Call(JsonSerializer.Serialize(new
            {
                cmd = "db_backup",
                path = AppPaths.DatabaseFile,
                to = target
            }));

            using JsonDocument doc = JsonDocument.Parse(answer);
            if (doc.RootElement.TryGetProperty("ok", out JsonElement ok) && !ok.GetBoolean()) return;

            foreach (string old in Directory.GetFiles(BackupDir, "gpc_*.db")
                         .OrderByDescending(f => f, StringComparer.Ordinal).Skip(BackupKeep))
            {
                try { File.Delete(old); } catch { /* keep going */ }
            }
        }
        catch
        {
            // a failing backup must never disturb the application
        }
    }

    /// <summary>Backup folder state, shown in the settings panel.</summary>
    private string BuildBackupInfo()
    {
        string? newest = NewestBackup();
        int count = 0;
        try { if (Directory.Exists(BackupDir)) count = Directory.GetFiles(BackupDir, "gpc_*.db").Length; } catch { }
        return JsonSerializer.Serialize(new
        {
            ok = true,
            dir = BackupDir,
            count,
            keep = BackupKeep,
            last = newest != null ? File.GetLastWriteTime(newest).ToString("yyyy-MM-dd HH:mm") : "",
            interval = "6h"
        });
    }

    // ---------------------------------------------------------------- message bridge
    private void OnMessage(object? sender, CoreWebView2WebMessageReceivedEventArgs e)
    {
        int id = 0;
        string cmd = "";
        string payload = "{}";

        try
        {
            using JsonDocument doc = JsonDocument.Parse(e.WebMessageAsJson);
            JsonElement root = doc.RootElement;
            id = root.GetProperty("id").GetInt32();
            cmd = root.GetProperty("cmd").GetString() ?? "";
            if (root.TryGetProperty("payload", out JsonElement pl))
            {
                payload = pl.ValueKind switch
                {
                    JsonValueKind.String => pl.GetString() ?? "{}",
                    JsonValueKind.Null or JsonValueKind.Undefined => "{}",
                    _ => pl.GetRawText()
                };
            }
        }
        catch (Exception)
        {
            return;
        }

        string data = "{}";
        bool ok = true;
        string error = "";

        try
        {
            switch (cmd)
            {
                case "engine":
                    data = Native.Call(payload);
                    break;

                case "db":
                    data = Native.Call(PrepareDbRequest(payload));
                    break;

                case "state":
                    data = BuildState();
                    break;

                case "backup":
                    data = BackupDatabase();
                    break;

                case "backups":
                    data = BuildBackupInfo();
                    break;

                case "db_pick":
                    data = PickDatabase();
                    break;

                case "print":
                    Browser.CoreWebView2.ShowPrintUI();
                    break;

                case "info":
                    data = JsonSerializer.Serialize(new
                    {
                        version = typeof(MainWindow).Assembly.GetName().Version?.ToString(),
                        database = AppPaths.DatabaseFile,
                        project = _projectId
                    });
                    break;

                default:
                    ok = false;
                    error = "unknown command: " + cmd;
                    break;
            }
        }
        catch (Exception ex)
        {
            ok = false;
            error = ex.Message;
        }

        string message = JsonSerializer.Serialize(new { id, ok, data, error });
        Browser.CoreWebView2.PostWebMessageAsString(message);
    }

    /// <summary>
    /// Prepares a database request: adds the current project id and resolves
    /// method/sample names into the ids used by the schema. Nested values keep
    /// their JSON type (arrays must stay arrays).
    /// </summary>
    private string PrepareDbRequest(string payload)
    {
        try
        {
            using JsonDocument doc = JsonDocument.Parse(payload);
            JsonObject obj = JsonNode.Parse(doc.RootElement.GetRawText())?.AsObject() ?? new JsonObject();
            if (!obj.ContainsKey("project_id")) obj["project_id"] = _projectId;

            string cmd = obj["cmd"]?.GetValue<string>() ?? "";
            if (cmd == "db_result_save")
            {
                string methodName = obj["method_name"]?.GetValue<string>() ?? "";
                if (methodName.Length > 0 && !obj.ContainsKey("method_id"))
                {
                    string id = FindId("db_method_list", "name", methodName);
                    if (id.Length > 0) obj["method_id"] = id;
                }
                string sampleName = obj["sample_name"]?.GetValue<string>() ?? "";
                if (sampleName.Length > 0 && !obj.ContainsKey("sample_item_id"))
                {
                    string id = FindId("db_item_list", "name", sampleName);
                    if (id.Length > 0) obj["sample_item_id"] = id;
                }
            }
            return obj.ToJsonString();
        }
        catch (Exception)
        {
            return payload;
        }
    }

    /// <summary>Looks up an id by name in a db_* list answer.</summary>
    private string FindId(string listCmd, string field, string name)
    {
        try
        {
            string answer = Native.Call(JsonSerializer.Serialize(new { cmd = listCmd, project_id = _projectId }));
            using JsonDocument doc = JsonDocument.Parse(answer);
            string key = listCmd == "db_method_list" ? "methods" : "items";
            if (!doc.RootElement.TryGetProperty(key, out JsonElement arr)) return "";
            foreach (JsonElement item in arr.EnumerateArray())
            {
                if (item.TryGetProperty(field, out JsonElement value) &&
                    string.Equals(value.GetString(), name, StringComparison.Ordinal))
                    return item.TryGetProperty("id", out JsonElement id) ? id.GetString() ?? "" : "";
            }
        }
        catch (Exception)
        {
            // fall through
        }
        return "";
    }

    /// <summary>Project snapshot (sequence items with their points, methods with standard points).</summary>
    private string BuildState()
    {
        string export = Native.Call(JsonSerializer.Serialize(new { cmd = "db_project_export", project_id = _projectId }));
        using JsonDocument doc = JsonDocument.Parse(export);
        if (!doc.RootElement.TryGetProperty("data", out JsonElement data)) return export;

        JsonObject root = JsonNode.Parse(data.GetRawText())?.AsObject() ?? new JsonObject();

        // methods: attach the standard points (method_points)
        if (root["methods"] is JsonArray methods)
        {
            foreach (JsonNode? node in methods)
            {
                if (node is not JsonObject m) continue;
                string id = m["id"]?.GetValue<string>() ?? "";
                string got = Native.Call(JsonSerializer.Serialize(new { cmd = "db_method_get", id }));
                using JsonDocument md = JsonDocument.Parse(got);
                if (md.RootElement.TryGetProperty("points", out JsonElement pts))
                    m["points"] = JsonNode.Parse(pts.GetRawText());
            }
        }

        return JsonSerializer.Serialize(new
        {
            ok = true,
            project = root["project"],
            items = root["items"],
            methods = root["methods"],
            results = root["results"]
        });
    }

    // ---------------------------------------------------------------- database backup
    /// <summary>
    /// Opens a database file the user chooses. The core creates the file (with the
    /// full schema) when it does not exist, so any .db path can be used as the
    /// working database - it stays a single, self-contained file that can be
    /// copied to another machine.
    /// </summary>
    private string PickDatabase()
    {
        Microsoft.Win32.OpenFileDialog dlg = new()
        {
            Title = "打开数据库",
            Filter = "SQLite 数据库 (*.db)|*.db|所有文件 (*.*)|*.*",
            DefaultExt = ".db",
            InitialDirectory = Path.GetDirectoryName(AppPaths.DatabaseFile) ?? Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments)
        };

        if (dlg.ShowDialog(this) != true)
            return JsonSerializer.Serialize(new { ok = true, cancelled = true });

        string path = dlg.FileName;
        string answer = Native.Call(JsonSerializer.Serialize(new { cmd = "db_open", path }));
        using JsonDocument doc = JsonDocument.Parse(answer);
        if (doc.RootElement.TryGetProperty("ok", out JsonElement okEl) && !okEl.GetBoolean())
        {
            string err = doc.RootElement.TryGetProperty("error", out JsonElement e) ? e.GetString() ?? "" : "cannot open database";
            return JsonSerializer.Serialize(new { ok = false, error = err });
        }

        SelectOrCreateProject();
        return JsonSerializer.Serialize(new { ok = true, cancelled = false, path });
    }

    /// <summary>
    /// Asks the user where to save a copy of the database, then takes a consistent
    /// online snapshot through the native core (db_backup uses SQLite's backup API,
    /// so data still sitting in gpc.db-wal is included - a plain file copy would lose it).
    /// </summary>
    private string BackupDatabase()
    {
        string stamp = DateTime.Now.ToString("yyyyMMdd_HHmmss");
        Microsoft.Win32.SaveFileDialog dlg = new()
        {
            FileName = $"gpc_backup_{stamp}.db",
            Title = "备份数据库",
            Filter = "SQLite 数据库 (*.db)|*.db|所有文件 (*.*)|*.*",
            DefaultExt = ".db",
            InitialDirectory = Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments)
        };

        if (dlg.ShowDialog(this) != true)
            return JsonSerializer.Serialize(new { ok = true, cancelled = true });

        string target = dlg.FileName;
        string answer = Native.Call(JsonSerializer.Serialize(new
        {
            cmd = "db_backup",
            path = AppPaths.DatabaseFile,
            to = target
        }));

        using JsonDocument doc = JsonDocument.Parse(answer);
        if (doc.RootElement.TryGetProperty("ok", out JsonElement okEl) && !okEl.GetBoolean())
            return answer;

        long bytes = doc.RootElement.TryGetProperty("bytes", out JsonElement b) ? b.GetInt64() : 0;
        return JsonSerializer.Serialize(new
        {
            ok = true,
            cancelled = false,
            path = target,
            bytes,
            source = AppPaths.DatabaseFile
        });
    }

    // ---------------------------------------------------------------- downloads
    private void OnDownload(object? sender, CoreWebView2DownloadStartingEventArgs e)
    {
        try
        {
            Microsoft.Win32.SaveFileDialog dlg = new()
            {
                FileName = Path.GetFileName(e.ResultFilePath),
                Title = "保存导出文件"
            };
            if (dlg.ShowDialog(this) == true)
            {
                e.ResultFilePath = dlg.FileName;
            }
            else
            {
                e.Cancel = true;
            }
        }
        catch (Exception)
        {
            e.Cancel = true;
        }
    }
}
