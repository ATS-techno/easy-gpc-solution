using System;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;

namespace GpcWorkstation;

/// <summary>
/// Locations of the program assets and the user data.
///
///   * Program assets (UI web\, native core bin\gpcpp.dll): an installed copy ships
///     them next to the EXE and we read them from the install directory. A portable
///     single-file EXE (assets embedded) falls back to %LOCALAPPDATA%\GPCWorkstation
///     and extracts them there, so it keeps working with no installer.
///   * User data (database, backups, WebView2 profile) ALWAYS lives under
///     %LOCALAPPDATA%\GPCWorkstation — per-user, and it survives upgrades / uninstalls.
/// </summary>
internal static class AppPaths
{
    // User data root (database, backups, WebView2 profile) — never in the install dir.
    public static string BaseDir { get; } = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "GPCWorkstation");

    // Install directory — where this EXE lives.
    public static string ProgramDir { get; } =
        Path.GetDirectoryName(Environment.ProcessPath) ?? AppContext.BaseDirectory;

    // Program assets. Default to the LocalAppData copy; ResolveAssets() switches them
    // to the install dir when the installed files are present.
    public static string WebRoot { get; private set; } = Path.Combine(BaseDir, "web");
    public static string BinDir { get; private set; } = Path.Combine(BaseDir, "bin");

    public static string UserDataDir => Path.Combine(BaseDir, "webview");
    public static string DatabaseFile => Path.Combine(BaseDir, "gpc.db");

    /// <summary>
    /// Point WebRoot/BinDir at the install dir when the installed web\index.html and
    /// bin\gpcpp.dll are present; otherwise fall back to LocalAppData and materialise
    /// the embedded assets there (portable single-file EXE).
    /// </summary>
    public static void ResolveAssets()
    {
        string installWeb = Path.Combine(ProgramDir, "web");
        string installBin = Path.Combine(ProgramDir, "bin");
        if (File.Exists(Path.Combine(installWeb, "index.html")) &&
            File.Exists(Path.Combine(installBin, "gpcpp.dll")))
        {
            WebRoot = installWeb;
            BinDir = installBin;
            return;
        }
        WebRoot = Path.Combine(BaseDir, "web");
        BinDir = Path.Combine(BaseDir, "bin");
        ExtractAssets();
    }

    /// <summary>Writes the embedded UI/engine to disk (only when it changed).</summary>
    public static void ExtractAssets()
    {
        Directory.CreateDirectory(WebRoot);
        Directory.CreateDirectory(BinDir);
        Directory.CreateDirectory(Path.Combine(WebRoot, "web", "wasm"));

        WriteResource("web.index.html", Path.Combine(WebRoot, "index.html"));
        WriteResource("web.help.html", Path.Combine(WebRoot, "help.html"));

        // demo data (2 calibration mixtures + 3 samples), read by the UI over fetch()
        string demo = Path.Combine(WebRoot, "demofiles");
        Directory.CreateDirectory(demo);
        foreach (string f in new[] { "std_mix1.txt", "std_mix2.txt", "sample_1.txt", "sample_2.txt", "sample_3.txt" })
            WriteResource("web.demofiles." + f, Path.Combine(demo, f));
        WriteResource("web.web.wasm.gpcpp.js", Path.Combine(WebRoot, "web", "wasm", "gpcpp.js"));
        WriteResource("web.ats_logo.png", Path.Combine(WebRoot, "ats_logo.png"));
        WriteResource("native.gpcpp.dll", Path.Combine(BinDir, "gpcpp.dll"));
    }

    private static void WriteResource(string resourceName, string targetPath)
    {
        using Stream? src = Assembly.GetExecutingAssembly().GetManifestResourceStream(resourceName);
        if (src is null) return;

        // skip when the file is already up to date (the DLL may be locked while running)
        if (File.Exists(targetPath) && new FileInfo(targetPath).Length == src.Length) return;

        using var ms = new MemoryStream();
        src.CopyTo(ms);
        byte[] data = ms.ToArray();
        File.WriteAllBytes(targetPath, data);
    }
}

/// <summary>
/// Thin bridge to the native C++ core (gpcpp.dll). The whole GPC engine and the
/// SQLite store live in that library; this class only forwards JSON requests.
/// </summary>
internal static class Native
{
    static Native()
    {
        NativeLibrary.SetDllImportResolver(typeof(Native).Assembly, (name, asm, path) =>
            name.Equals("gpcpp", StringComparison.OrdinalIgnoreCase)
                ? NativeLibrary.Load(Path.Combine(AppPaths.BinDir, "gpcpp.dll"))
                : IntPtr.Zero);
    }

    [DllImport("gpcpp", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr gpc_api([MarshalAs(UnmanagedType.LPUTF8Str)] string request);

    [DllImport("gpcpp", CallingConvention = CallingConvention.Cdecl)]
    private static extern void gpc_db_close();

    /// <summary>Sends one JSON request to the core and returns the JSON answer.</summary>
    public static string Call(string requestJson)
    {
        IntPtr ptr = gpc_api(requestJson);
        return Marshal.PtrToStringUTF8(ptr) ?? "{\"ok\":false,\"error\":\"empty answer\"}";
    }

    public static void Close() => gpc_db_close();
}
