# Easy GPC Solution

[中文] | [English](README.en.md)

开源的凝胶渗透色谱（GPC）/ 尺寸排阻色谱（SEC）数据处理平台。

从标准品建立校准曲线，到样品分子量分布计算、叠加对比与报告生成，一站式完成。

![version](https://img.shields.io/badge/version-v1.2.0-blue)
![platform](https://img.shields.io/badge/platform-Windows%20%7C%20macOS-lightgrey)
![license](https://img.shields.io/badge/license-GPL--3.0-green)

---

## 目录

- [安装](#安装)
- [快速开始](#快速开始)
- [功能](#功能)
- [方法学](#方法学)
- [数据格式](#数据格式)
- [导出文件对照](#导出文件对照)
- [数据与备份](#数据与备份)
- [架构](#架构)
- [从源码构建](#从源码构建)
- [目录结构](#目录结构)
- [已知限制](#已知限制)
- [许可证](#许可证)

---

## 安装

### 方式一：安装包（推荐）

下载 `EasyGPC_Solution_Setup_v1.2.0.exe`（约 61 MB），双击安装。

安装包会自动检测 **Microsoft Edge WebView2 运行时**——这是本程序唯一的外部依赖。缺失时会自动静默安装（需联网）；也可手动下载：<https://developer.microsoft.com/microsoft-edge/webview2/>

安装为**当前用户**模式，不需要管理员权限。

### 方式二：绿色版

直接复制 `EasyGPC_Solution.exe`（65 MB）运行，无需安装。

前提是系统已装 WebView2（Windows 11 与新版 Windows 10 均自带）。

### 依赖说明

| 组件 | 是否需要安装 |
|---|---|
| .NET 8 运行时 | ❌ 已自包含在 EXE 内 |
| 原生 C++ 核心 `gpcpp.dll` | ❌ 已嵌入 EXE，启动时解包 |
| UCRT / KERNEL32 | ❌ Windows 10+ 自带 |
| **WebView2 运行时** | ✅ **唯一外部依赖** |

系统要求：Windows 10 (1809+) / Windows 11，64 位。

---

## 快速开始

1. **导入标准品** —— 左侧「标品」区域点击或拖入数据文件（CSV / TXT）
2. **建立标曲** —— 点击文件名载入 → `自动提峰` → 填入各峰标称分子量 → `拟合标曲` → `保存为处理方法`
3. **导入样品** —— 左侧「样品」区域点击或拖入数据文件
4. **处理样品** —— 点击样品文件名载入 → `自动提峰` → `计算报告`
5. **出报告** —— `查看报告` → `打印 / 存 PDF`

> 没有数据？首页点 **载入示例工程**，会载入两份**交叉覆盖**的标准品（std_mix1 高分子量段 + 低分子桥峰，std_mix2 低分子量段 + 高分子桥峰），合并成一条覆盖 200 – 2,000,000 g/mol、log₁₀M 等差的标曲（11 个标准点，R² ≈ 0.99998），外加 3 个样品，可完整走通全流程。

程序内按 **F1** 或点顶部 **帮助** 可打开完整帮助文档。

---

## 功能

### 模块 A · 建立标曲
- 色谱图交互：基线模式（拖动两点定基线）、选峰模式、自动提峰、清除峰
- 峰表：起点 / 终点 / t<sub>R</sub> / 峰高 / 面积 / 面积% / W<sub>0.5</sub> / A<sub>s</sub> / N
- 标品池：填入标称分子量，勾选参与拟合的点；支持合并与加权平均
- 标曲拟合：线性 / 平方 / 三次，给出 r 与 R²
- 保存为可复用的处理方法；支持方法 JSON 导入导出

### 模块 B · 数据处理
- 样品色谱图 + 选峰表格（含由标曲算出的 Mw 与「纳入」勾选）
- 标曲峰叠加图 + 按峰分子量表（M<sub>p</sub> / M<sub>n</sub> / M<sub>z</sub> / M<sub>z+1</sub> / PDI + 面积加权峰平均）
- 分布 / 累积图 + 分布表格
- **区间含量**：MW 区间输入框下方实时列出各区间的重量分率、占比、切片数，末行「区间外」显示未覆盖含量
- 分子量汇总：M<sub>n</sub> / M<sub>w</sub> / M<sub>p</sub> / M<sub>z</sub> / M<sub>z+1</sub> / PDI / 分段区间占比 / 峰数
- 参数：MW 区间、标曲区间 t<sub>R</sub>、分布平滑窗口、死时间、重采样
- 计算过的样品在侧栏标记 **✓ 已处理**

### 模块 V · 查看数据
多条色谱图叠加对比；拖动横轴放大、双击复位；归一化消除进样量差异。

### 模块 R · 报告
色谱图、选峰表格、叠加图、按峰分子量、分布图、分布表格、分子量汇总、**区间含量** + 签章栏与报告时间；可打印或存为 PDF。六个工作表可切换视图，并支持一键合并导出。**批量报告**为每个已处理样品渲染色谱图、叠加图、分布/累积图三张图嵌入文档。

### 其他
- **中英双语界面**，语言切换即时生效
- **三套主题**（石板 / 海洋 / 暗色），图表画布随主题换色
- **批量报告**：多选已处理样品，一次生成并打印多份报告
- **数据库备份**：自动备份（启动 + 周期性，保留 10 份）与手动备份，可切换 / 导入数据库
- **方法库**：方法保存 / 载入 / JSON 导入导出
- **工程文件**：序列 + 方法 + 结果整体保存与打开
- **程序内帮助文档**（F1，含数据与备份、方法学、常见问题）

---

## 方法学

**常规校准** —— 以标准品的保留时间 t<sub>R</sub> 对 log<sub>10</sub>M 作多项式拟合，得到校准曲线 log<sub>10</sub>M = f(t<sub>R</sub>)；以相关系数 r 与决定系数 R² 作为拟合优度判据。

**切片积分** —— 在峰区间内按保留时间将洗脱曲线离散为切片，由校准曲线为每个切片赋予分子量，再对**基线扣除后**的响应求矩。

**矩量定义**

| 量 | 定义 |
|---|---|
| 数均分子量 M<sub>n</sub> | Σw / Σ(w/M) |
| 重均分子量 M<sub>w</sub> | Σ(w·M) / Σw |
| Z 均分子量 M<sub>z</sub> | Σ(w·M²) / Σ(w·M) |
| Z+1 均分子量 M<sub>z+1</sub> | Σ(w·M³) / Σ(w·M²) |
| 多分散性指数 PDI | M<sub>w</sub> / M<sub>n</sub> |

**系统适用性** —— 容量因子 k′、理论塔板数 N、拖尾因子 A<sub>s</sub>、相邻峰分离度 R<sub>s</sub>。

**区间含量** —— 对给定 MW 区间 [M<sub>lo</sub>, M<sub>hi</sub>]，区间重量分率为落在区间内切片的 Σw 之和（归一化）；未被任何区间覆盖的切片计入「区间外」。与分子量汇总的区间列同源。

> 平滑与重采样仅改变分布曲线形态，**不改变矩量计算结果**。

---

## 数据格式

支持任意色谱采集系统导出的 **ASCII 纯文本**，每行两列 `tR(min), 响应(AU)`：

```
tR(min), 响应(AU)
```

| 规则 | 说明 |
|---|---|
| 列分隔符 | 逗号 / 制表符 / 空格 / 分号，可混用 |
| 注释 | `#` 开头的行跳过 |
| 空行 | 跳过 |
| **两列** | 取第 1、2 列 → (t<sub>R</sub>, 响应) |
| **≥3 列** | 取第 **2、3** 列（跳过第 1 列，适配首列为序号 / 进样号的系统） |
| 数值 | 两列都必须是有限数字，否则该行丢弃 |
| 扩展名 | `.csv` `.txt` `.tsv` `.dat` |

**示例**（两列）：

```
# 注释行会被跳过
5.50, 0.839
6.55, 0.790
7.60, 0.742
```

**示例**（首列为序号的三列，取后两列）：

```
1, 5.50, 0.839
2, 6.55, 0.790
```

---

## 导出文件对照

每张图下方都有**自己的**导出按钮，导出内容与该图一一对应：

| 位置 | 按钮 | 文件 | 内容 |
|---|---|---|---|
| A · 色谱图 | 导出 CSV（切片 tR,响应） | `chrom_std.csv` | 标准品色谱数据 |
| A · 色谱图 | 导出 CSV（tR,M） | `calibration.csv` | 标曲标准点 |
| B · 图① 样品色谱图 | 导出 CSV | `chrom_sample.csv` | 样品色谱数据 |
| B · 图① 样品色谱图 | 导出 PNG | `chrom.png` | 样品色谱图 |
| B · 图② 标曲峰叠加图 | 导出 CSV | `peak_mw.csv` | 按峰分子量表（含峰平均行） |
| B · 图② 标曲峰叠加图 | 导出 PNG | `overlay.png` | 标曲峰叠加图 |
| B · 图③ 分布/累积图 | 分布 CSV | `distribution.csv` | log<sub>10</sub>M、dW/d(logM)、累积 |
| B · 图③ 分布/累积图 | 分布 PNG | `distribution.png` | 分布/累积图 |
| B · 分子量汇总 | 导出 CSV | — | 汇总表 |
| R · 工作表 | 一键导出工作表 CSV | — | 六个工作表合并 |

PNG 为画布原始分辨率（1160×928），与窗口中显示的缩放尺寸无关。

---

## 数据与备份

- **数据库**：方法与工程数据存于 `%LOCALAPPDATA%\GPCWorkstation\gpc.db`（SQLite，首次启动自动创建）。设置菜单（⚙ 设置 ▾）可查看路径、导入 / 切换数据库。
- **自动备份**：启动时备份一次；之后每隔约 30 分钟检查，距上次满 6 小时再备。备份存于 `%LOCALAPPDATA%\GPCWorkstation\backups\gpc_yyyyMMdd_HHmmss.db`，最多保留 10 份。
- **手动备份**：设置菜单「备份数据库」弹出另存对话框。
- **跨设备迁移**：方法可导出 JSON 再导入；或直接把 `gpc.db` 拷到另一台机器，用「导入数据库 / 切换数据库」载入。

---

## 架构

```
┌─────────────────────────────────────────────────────────┐
│  EasyGPC_Solution.exe  (.NET 8 WPF, 自包含)      │
│                                                          │
│  ┌───────────────────────────────────────────────────┐  │
│  │  WebView2 控件  →  https://app.local/index.html     │  │
│  │                                                    │  │
│  │  界面层：HTML / CSS / JS（Chromium 内核渲染）        │  │
│  │  GPC_TwoModule.html · help.html                    │  │
│  └──────────────────────┬────────────────────────────┘  │
│                         │ postMessage / JSON             │
│  ┌──────────────────────▼────────────────────────────┐  │
│  │  宿主层：C#（消息分发、打印、状态）                  │  │
│  └──────────────────────┬────────────────────────────┘  │
│                         │ P/Invoke                       │
│  ┌──────────────────────▼────────────────────────────┐  │
│  │  原生核心 gpcpp.dll（C++ + SQLite）                │  │
│  │  校准拟合 · 切片积分 · 矩量 · 系统适用性 · 持久化    │  │
│  └───────────────────────────────────────────────────┘  │
└─────────────────────────────────────────────────────────┘
```

- **界面是网页**：整个 UI 由 HTML/CSS/JS 构成，在 EXE 窗口内的 WebView2（Edge Chromium 内核）中渲染；按 F12 可开开发者工具。
- **计算在原生层**：算法与数据库都在 C++ 核心 `gpcpp.dll` 内，JS 通过消息桥调用（`engine` / `db` / `state` / `print` / `info`）。
- **macOS 版**：通过 **Tauri** 宿主（`app/GpcTauri`，Rust + WKWebView）复用同一套 HTML UI 与同一个 C++ 核心，在 GitHub Actions 上为 macOS 构建；Rust 宿主用 Tauri IPC 暴露同样的桥命令。
- **程序文件在安装目录**：安装版把 UI（`web\`）与原生核心（`bin\gpcpp.dll`）铺在 EXE 旁边，运行时直接从安装目录读取；绿色版单 EXE 则回退到把内嵌资源解包到 `%LOCALAPPDATA%\GPCWorkstation\`。
- **用户数据在 %LOCALAPPDATA%**：数据库 `gpc.db`、自动备份 `backups\`、WebView2 配置 `webview\` 始终存于 `%LOCALAPPDATA%\GPCWorkstation\`，升级 / 卸载不受影响。

### 安装目录布局

```
%LOCALAPPDATA%\Programs\Easy GPC Solution\   （安装版）
├── EasyGPC_Solution.exe      主程序
├── web\                      UI（index.html / help.html / ats_logo.png / demofiles / wasm）
├── bin\gpcpp.dll             原生核心
├── README.md · LICENSE · RELEASE_NOTES.md
└── unins000.exe              卸载器

%LOCALAPPDATA%\GPCWorkstation\               （用户数据，绿色版也解包 UI 到这里）
├── gpc.db · backups\        数据库与备份
├── webview\                 WebView2 配置
└── web\ · bin\              仅绿色版：解包出的 UI 与核心
```

---

## 从源码构建

### 依赖

- **.NET 8 SDK**
- **MSYS2 UCRT64**：`mingw-w64-ucrt-x86_64-{gcc,cmake,ninja}`（g++ 16+ / CMake 4+ / Ninja）
- **Inno Setup 6**（仅打包安装包时需要）

工具链默认放在 `%LOCALAPPDATA%\GpcCppToolchain\`。

### 构建步骤

```powershell
# 1. 原生 C++ 核心（14 个目标 + 3 项测试）
powershell -ExecutionPolicy Bypass -File cpp\gpcpp\build.ps1

# 2. 桌面 EXE（原生核心 + dotnet publish 单文件）
powershell -ExecutionPolicy Bypass -File app\build.ps1

# 3. 安装包（可选）
& "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe" installer.iss
```

产物：`dist\EasyGPC_Solution.exe`（65 MB）、`dist\EasyGPC_Solution_Setup_v1.2.0.exe`（61 MB）。

> ⚠️ **改完 HTML 必须重新跑 `app\build.ps1`** —— 页面是嵌入 EXE 的资源，不重建则运行的仍是旧页面。

---

## 目录结构

```
GPC软件/GPC Templates/
├── GPC_TwoModule.html      主界面（模块 A/B/V/R + 序列栏 + 首页）
├── help.html               程序内帮助文档
├── installer.iss           Inno Setup 安装包脚本
├── LICENSE                 GPL-3.0
├── README.md / RELEASE_NOTES.md
├── ats_logo.png / ats.ico
├── app/
│   ├── build.ps1           一键构建 EXE
│   └── GpcWorkstation/     WPF 外壳（C#）
│       ├── MainWindow.xaml(.cs)   WebView2 宿主 + 消息桥
│       ├── Native.cs              资源解包 + P/Invoke
│       └── GpcWorkstation.csproj  嵌入资源声明
├── cpp/gpcpp/              原生 C++ 核心
│   ├── build.ps1
│   ├── src/ · include/ · cli/ · tests/
│   └── third_party/sqlite/
├── web/wasm/               WASM 版核心（浏览器端路线）
└── dist/                   构建产物
```

---

## 已知限制

- **Windows**：WPF + WebView2 宿主是 Windows 专属；界面层与原生核心可原样复用。
- **macOS**：已通过 **Tauri** 宿主（`app/GpcTauri`）支持，在 GitHub Actions 上构建。macOS 版**尚未签名 / 公证**（需苹果 Developer ID 证书）；在此之前首次打开需右键 → 打开。
- **需要 WebView2 运行时**（Windows）：EXE 不打包该运行时；缺失时无法启动。
- 浏览器端 WASM 版本（`web/wasm/`）目前仅用于交叉校验，尚未作为独立产品发布。

---

## 许可证

本项目以 **GNU General Public License v3.0** 发布，详见 [LICENSE](LICENSE)。

Copyright © 2026 ATS

> 依赖的第三方组件各自遵循其原有许可：.NET 运行时（MIT）、SQLite（公有领域）、WebView2 运行时（Microsoft 许可，仅作为外部依赖安装，不随本项目分发）。
