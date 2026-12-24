; Copyright (C) 2026 SideQuestMentality
; SPDX-License-Identifier: GPL-2.0-or-later
#define Product "Sim Control Overlay"
#define Plugin "sim-control-overlay"
#define Dashboard "SimControlOverlay.exe"
#ifdef TestRoot
  #define AppRoot TestRoot + "\Program Files\Sim Control Overlay"
  #define Plugins TestRoot + "\ProgramData\obs-studio\plugins"
  #define Menu TestRoot + "\Start Menu"
#else
  #define AppRoot "{autopf}\Sim Control Overlay"
  #define Plugins "{commonappdata}\obs-studio\plugins"
  #define Menu "{commonprograms}"
#endif
#define PluginRoot Plugins + "\" + Plugin

[Setup]
AppId=SimControlOverlay
AppName={#Product}
AppVersion={#Tag}
VersionInfoVersion={#Numeric}
DefaultDirName={#AppRoot}
DisableDirPage=yes
DisableProgramGroupPage=yes
UsePreviousAppDir=no
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
OutputBaseFilename=SimControlOverlay-{#Tag}-windows-x64-setup
UninstallDisplayIcon={app}\{#Dashboard}
CloseApplications=no
RestartApplications=no
AllowCancelDuringInstall=no
Compression=lzma2
SolidCompression=yes
#ifdef TestRoot
PrivilegesRequired=lowest
CreateUninstallRegKey=no
UsePreviousSetupType=no
#else
PrivilegesRequired=admin
#endif

[Messages]
SelectComponentsLabel2=Exit the dashboard and close OBS before installing. The OBS plugin is shared by all Windows users.

[Types]
Name: "full"; Description: "Dashboard and OBS plugin"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "dashboard"; Description: "Sim Control Overlay dashboard"; Types: full custom; Flags: fixed
Name: "obs"; Description: "OBS Studio plugin (all users)"; Types: full

[Dirs]
Name: "{#PluginRoot}\data"; Components: obs

[Files]
Source: "{#Payload}\{#Dashboard}"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Payload}\QUICKSTART.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Payload}\ABOUT.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Payload}\NOTICES.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Payload}\LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Payload}\{#Plugin}\{#Plugin}.dll"; DestDir: "{#PluginRoot}"; Components: obs; Flags: ignoreversion uninsneveruninstall
Source: "{#Payload}\plugin.sha256"; DestDir: "{app}"; Components: obs; Flags: ignoreversion

[Icons]
Name: "{#Menu}\{#Product}"; Filename: "{app}\{#Dashboard}"

#ifndef TestRoot
[Run]
Filename: "{app}\{#Dashboard}"; Description: "Launch Sim Control Overlay"; Flags: nowait postinstall skipifsilent runasoriginaluser
#endif

[Code]
function PluginFile: String;
begin
  Result := ExpandConstant('{#PluginRoot}\{#Plugin}.dll');
end;

function OwnsPlugin: Boolean;
var
  Expected: AnsiString;
begin
  Result := False;
  if not LoadStringFromFile(ExpandConstant('{app}\plugin.sha256'), Expected) then exit;
  if not FileExists(PluginFile) then exit;
  Result := CompareText(Trim(String(Expected)), GetSHA256OfFile(PluginFile)) = 0;
end;

function OpenExclusive(Path: String; Access, Share, Security, Disposition, Flags, Template: LongWord): Integer;
  external 'CreateFileW@kernel32.dll stdcall';
function CloseFileHandle(Handle: Integer): Boolean;
  external 'CloseHandle@kernel32.dll stdcall';

function Busy(Path: String): Boolean;
var
  F: Integer;
begin
  Result := False;
  if not FileExists(Path) then exit;
  { OPEN_EXISTING, no sharing. Never create or truncate a file. }
  F := OpenExclusive(Path, $40000000, 0, 0, 3, 0, 0);
  Result := F = -1;
  if not Result then CloseFileHandle(F);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := '';
  if (CompareText(ExpandConstant('{app}'), ExpandConstant('{#AppRoot}')) <> 0)
     or FileExists(ExpandConstant('{app}\portable.ini')) then
    Result := 'Use the default installation folder and keep portable copies separate.'
  else if Busy(ExpandConstant('{app}\{#Dashboard}')) or Busy(PluginFile) then
    Result := 'Exit the dashboard from the tray and close OBS before continuing.'
  else if FileExists(ExpandConstant('{app}\{#Dashboard}')) and not FileExists(ExpandConstant('{app}\unins000.dat')) then
    Result := 'Back up and move the existing dashboard folder before installing.'
  else if not WizardIsComponentSelected('obs') then begin
    if FileExists(ExpandConstant('{app}\plugin.sha256')) then
      Result := 'Keep the OBS plugin selected to update both components together.'
  end else if FileExists(ExpandConstant('{#Plugins}\control-visualizer\control-visualizer.dll'))
#ifndef TestRoot
      or FileExists(ExpandConstant('{autopf}\obs-studio\obs-plugins\64bit\control-visualizer.dll'))
      or FileExists(ExpandConstant('{autopf}\obs-studio\obs-plugins\64bit\{#Plugin}.dll'))
#endif
      or FileExists(ExpandConstant('{#Plugins}\control-visualizer\bin\64bit\control-visualizer.dll'))
      or FileExists(ExpandConstant('{#PluginRoot}\bin\64bit\{#Plugin}.dll'))
      or (FileExists(PluginFile) and not OwnsPlugin) then
    Result := 'Close OBS and back up the existing overlay plugin outside the OBS plugins folder. Remove the old copy before continuing.';
end;

function InitializeUninstall: Boolean;
begin
  Result := False;
  if Busy(ExpandConstant('{app}\{#Dashboard}')) or (OwnsPlugin and Busy(PluginFile)) then begin
    SuppressibleMsgBox('Exit the dashboard and close OBS before uninstalling.', mbError, MB_OK, IDOK);
    exit;
  end;
  Result := True;
  if OwnsPlugin then
    Result := SuppressibleMsgBox('This removes the OBS plugin for all users. Profiles and OBS scenes will be kept. Continue?',
      mbConfirmation, MB_YESNO, IDYES) = IDYES;
end;

procedure CurUninstallStepChanged(Step: TUninstallStep);
var
  Command: String;
begin
  if Step <> usUninstall then exit;
  if OwnsPlugin then begin
    if not DeleteFile(PluginFile) then RaiseException('Could not remove the OBS plugin.');
  end;
#ifndef TestRoot
  if RegQueryStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'ControlVisualizer', Command) then
    if CompareText(Command, ExpandConstant('"{app}\{#Dashboard}" --tray')) = 0 then
      RegDeleteValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'ControlVisualizer');
#endif
end;
