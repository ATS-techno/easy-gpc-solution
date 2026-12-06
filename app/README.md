# GpcWorkstation — 桌面工作站（EXE）

把 `GPC_TwoModule.html` 的 OpenLAB CDS 风格界面和 **C++ 算法核心**打包成一个
可双击运行的 Windows 程序：

```
GpcWorkstation.exe        (单文件，68 MB，自带 .NET 运行时)
```

* 界面：WPF + WebView2（内嵌 `GPC_TwoModule.html`，通过 `https://app.local/` 提供，
  这样 IndexedDB / 存储都可用）；
* 计算：调用**原生 C++** 核心 `gpcpp.dll`（P/Invoke，JSON 协议），不是 WASM，也不是 JS；
* 数据：全部存进 **SQLite 数据库** `%LOCALAPPDATA%\GPCWorkstation\gpc.db`
  （工程、序列数据、方法含标准点、结果）。

## 构建

```powershell
# 1) .NET 8 SDK（一次性）
curl.exe -sS -L -o $env:LOCALAPPDATA\GpcCppToolchain\dotnet-install.ps1 https://dot.net/v1/dotnet-install.ps1
powershell -ExecutionPolicy Bypass -File $env:LOCALAPPDATA\GpcCppToolchain\dotnet-install.ps1 `
    -Channel 8.0 -InstallDir $env:LOCALAPPDATA\GpcCppToolchain\dotnet -NoPath

# 2) 原生核心 + EXE（一条命令）
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

`build.ps1` 会：编译 `cpp/gpcpp`（得到 `build_release\gpcpp.dll`）→ `dotnet publish`
（单文件、自包含）→ 把 `GpcWorkstation.exe` 复制到 `GPC Templates\dist\`。

只重编 EXE（核心没改）：`build.ps1 -SkipNative`

## 运行时目录

| 文件 | 说明 |
|---|---|
| `%LOCALAPPDATA%\GPCWorkstation\gpc.db` | SQLite 数据库（工程 / 序列 / 方法 / 结果） |
| `%LOCALAPPDATA%\GPCWorkstation\web\` | 从 EXE 解出的界面资源（index.html、gpcpp.js、logo） |
| `%LOCALAPPDATA%\GPCWorkstation\bin\gpcpp.dll` | 从 EXE 解出的原生 C++ 核心 |
| `%LOCALAPPDATA%\GPCWorkstation\webview\` | WebView2 用户数据（缓存、LocalStorage） |

EXE 可以随便复制到别的盘/别的机器：首次启动会把内嵌资源解到上面这些位置。

## 页面 ↔ 程序 的桥接协议

页面用 `window.chrome.webview.postMessage({id, cmd, payload})` 发请求，
程序用 `PostWebMessageAsString` 回 `{id, ok, data, error}`：

| cmd | payload | 作用 |
|---|---|---|
| `engine` | JSON API 请求（`report` 等） | 交给原生 C++ 计算，返回 JSON |
| `db` | `db_*` 命令 | 读写 SQLite（自动带上当前 project_id、方法名→id、样品名→id） |
| `state` | — | 工程快照：序列数据（含点）、方法（含标准点）、结果 |
| `print` | — | 调 `CoreWebView2.ShowPrintUI()` 打印/存 PDF（只输出报告文档） |

没有宿主程序时（直接用浏览器打开 HTML），页面自动回落到 WASM 引擎 + 页内 JS，
功能不变，只是不落数据库。

## 源码位置

```
app/GpcWorkstation/          WPF 宿主
  MainWindow.xaml.cs         WebView2 + 消息桥 + 下载/打印
  Native.cs                  P/Invoke 到 gpcpp.dll、资源解包、路径
  GpcWorkstation.csproj      单文件发布、嵌入 HTML/JS/DLL
../cpp/gpcpp/                C++ 核心（含 SQLite 数据层与 gpcpp.dll 导出）
../GPC_TwoModule.html        界面（同时也是浏览器版）
```

## 自检

```powershell
# 单元 + JSON CLI + 数据库三层测试
powershell -ExecutionPolicy Bypass -File ..\cpp\gpcpp\build.ps1
# JS 与 C++ 数值一致（333 项）
& "$env:LOCALAPPDATA\GpcCppToolchain\emsdk\emsdk\node\24.19.0_64bit\node.exe" ..\web\crosscheck.js
```
