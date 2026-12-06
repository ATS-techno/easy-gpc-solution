; ============================================================================
;  Easy GPC Solution - Windows installer (Inno Setup 6)
;
;  What this installer does
;    1. installs EasyGPC_Solution.exe (self-contained .NET 8 + native core)
;    2. verifies the WebView2 runtime and installs it when missing
;       (the only external dependency - .NET, UCRT and gpcpp.dll are bundled)
;    3. creates Start Menu / optional desktop shortcuts and an uninstaller
;
;  Build:  ISCC.exe installer.iss
;  Output: dist\EasyGPC_Solution_Setup_v1.2.0.exe
; ============================================================================

#define AppName        "Easy GPC Solution"
#define AppShortName   "Easy GPC Solution"
#define AppVersion     "1.2.0"
#define AppPublisher   "ATS"
#define AppExe         "EasyGPC_Solution.exe"
#define AppId          "{{8E3D5C41-9B27-4F6A-A5D8-3C1E7B904A2F}"
#define Wv2Setup       "MicrosoftEdgeWebview2Setup.exe"

[Setup]
AppId={#AppId}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
VersionInfoVersion={#AppVersion}
VersionInfoProductName={#AppName}
VersionInfoProductVersion={#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={autopf}\{#AppShortName}
DefaultGroupName={#AppShortName}
; per-user install: no elevation required, works on locked-down machines
PrivilegesRequiredOverridesAllowed=dialog
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName} {#AppVersion}
OutputDir=dist
OutputBaseFilename=EasyGPC_Solution_Setup_v{#AppVersion}
Compression=lzma2/fast
SolidCompression=yes
WizardStyle=modern
DisableProgramGroupPage=yes
AllowNoIcons=yes
ShowLanguageDialog=yes

[Languages]
Name: "chinese"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
; the application: single self-contained EXE (native core + UI + help are embedded
; as a fallback, but the installed copy below is what the EXE reads at runtime)
Source: "dist\{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion
; program assets shipped next to the EXE — the EXE reads these from its own dir
Source: "GPC_TwoModule.html"; DestDir: "{app}\web"; DestName: "index.html"; Flags: ignoreversion
Source: "help.html"; DestDir: "{app}\web"; Flags: ignoreversion
Source: "ats_logo.png"; DestDir: "{app}\web"; Flags: ignoreversion
Source: "demofiles\*"; DestDir: "{app}\web\demofiles"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "web\wasm\gpcpp.js"; DestDir: "{app}\web\web\wasm"; Flags: ignoreversion
Source: "cpp\gpcpp\build_release\gpcpp.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
; documentation
Source: "README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "RELEASE_NOTES.md"; DestDir: "{app}"; Flags: ignoreversion
; WebView2 Evergreen bootstrapper, only extracted when the runtime is missing
Source: "dist\{#Wv2Setup}"; DestDir: "{tmp}"; Flags: deleteafterinstall; Check: not IsWebView2Installed

[Icons]
Name: "{group}\{#AppShortName}"; Filename: "{app}\{#AppExe}"
Name: "{group}\{cm:UninstallProgram,{#AppShortName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppShortName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent

[Code]
const
  Wv2Key32 = 'SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}';
  Wv2Key64 = 'SOFTWARE\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}';
  Wv2KeyCU = 'Software\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}';

{ Reads the runtime version from the EdgeUpdate client key. }
function Wv2Version(HK: Integer; SubKey: String): String;
var
  V: String;
begin
  V := '';
  RegQueryStringValue(HK, SubKey, 'pv', V);
  if V = '' then
    RegQueryStringValue(HK, SubKey, 'PV', V);
  Result := V;
end;

{ True when a usable WebView2 runtime is present (machine, user or HKCU scope). }
function IsWebView2Installed: Boolean;
var
  V: String;
begin
  Result := False;
  V := Wv2Version(HKLM, Wv2Key64);  if V <> '' then begin Result := True; exit; end;
  V := Wv2Version(HKLM, Wv2Key32);  if V <> '' then begin Result := True; exit; end;
  V := Wv2Version(HKCU, Wv2KeyCU);  if V <> '' then begin Result := True; exit; end;
  if IsWin64 then
  begin
    V := Wv2Version(HKLM, Wv2Key64);
    if V <> '' then Result := True;
  end;
end;

procedure InitializeWizard;
begin
  if not IsWebView2Installed then
    SuppressibleMsgBox(
      '未检测到 Microsoft Edge WebView2 运行时。' + #13#10 + #13#10 +
      '本程序界面依赖该组件，点击"确定"后将在后台自动安装（约 2 MB，需要联网）。' + #13#10 +
      '安装完成后程序即可正常启动。',
      mbInformation, MB_OK, IDOK);
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  Launched: Boolean;
  Code: Integer;
  Exe: String;
begin
  if CurStep = ssPostInstall then
  begin
    if not IsWebView2Installed then
    begin
      Exe := ExpandConstant('{tmp}\{#Wv2Setup}');
      if FileExists(Exe) then
      begin
        { /silent /install : silent Evergreen install; no reboot requested }
        Launched := Exec(Exe, '/silent /install', '', SW_HIDE, ewWaitUntilTerminated, Code);
        if (not Launched) or (Code <> 0) or (not IsWebView2Installed) then
          MsgBox(
            'WebView2 运行时自动安装未成功（返回码 ' + IntToStr(Code) + '）。' + #13#10 + #13#10 +
            '请手动下载并安装后再启动程序：' + #13#10 +
            'https://developer.microsoft.com/microsoft-edge/webview2/',
            mbError, MB_OK);
      end;
    end;
  end;
end;

function InitializeUninstall: Boolean;
begin
  Result := True;
end;
