; Build using Inno Setup 6.3+ and the Release executable.
; The version is read from the EXE, which CMake derives from project(VERSION).
#ifndef AppExe
  #define AppExe AddBackslash(SourcePath) + "..\build\Release\TinyVSR.exe"
#endif
#define AppVersion GetStringFileInfo(AppExe, "ProductVersion")
#define AppBinaryVersion GetVersionNumbersString(AppExe)
#define AppName "TinyVSR"
#define RunKey "Software\Microsoft\Windows\CurrentVersion\Run"
#define ApprovedKey "Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run"

[Setup]
AppId=TinyVSR.qonty27
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=qonty27
AppPublisherURL=https://github.com/qonty27/TinyVSR
AppSupportURL=https://github.com/qonty27/TinyVSR/issues
AppUpdatesURL=https://github.com/qonty27/TinyVSR/releases
DefaultDirName={localappdata}\Programs\TinyVSR
DefaultGroupName=TinyVSR
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
MinVersion=10.0
AppMutex=Local\TinyVSR.Tray
SetupMutex=Local\TinyVSR.Setup
CloseApplications=no
RestartApplications=no
ChangesEnvironment=yes
UninstallDisplayIcon={app}\TinyVSR.exe
SetupIconFile=..\resources\on.ico
LicenseFile=..\LICENSE
OutputDir=..\dist
OutputBaseFilename=TinyVSR-Setup-x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UsePreviousTasks=no
VersionInfoVersion={#AppBinaryVersion}
VersionInfoProductVersion={#AppBinaryVersion}
VersionInfoProductTextVersion={#AppVersion}
VersionInfoDescription=TinyVSR Installer

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[CustomMessages]
english.StartupTask=Start TinyVSR with Windows
russian.StartupTask=Запускать TinyVSR вместе с Windows
english.StartMenuTask=Create a Start menu shortcut
russian.StartMenuTask=Создать ярлык в меню «Пуск»
english.DesktopTask=Create a desktop shortcut
russian.DesktopTask=Создать ярлык на рабочем столе
english.PathTask=Add TinyVSR to PATH
russian.PathTask=Добавить TinyVSR в PATH
english.PathFailed=Could not update the user PATH. TinyVSR can still be used with its full path.
russian.PathFailed=Не удалось обновить PATH пользователя. TinyVSR можно запускать по полному пути.
english.LaunchTask=Launch TinyVSR
russian.LaunchTask=Запустить TinyVSR

[Tasks]
Name: "autostart"; Description: "{cm:StartupTask}"; Flags: unchecked
Name: "startmenuicon"; Description: "{cm:StartMenuTask}"; Flags: unchecked
Name: "desktopicon"; Description: "{cm:DesktopTask}"; Flags: unchecked
Name: "addtopath"; Description: "{cm:PathTask}"; Flags: unchecked

[Files]
Source: "{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\TinyVSR"; Filename: "{app}\TinyVSR.exe"; Tasks: startmenuicon
Name: "{autodesktop}\TinyVSR"; Filename: "{app}\TinyVSR.exe"; Tasks: desktopicon

[Registry]
Root: HKCU; Subkey: "{#RunKey}"; ValueType: string; ValueName: "TinyVSR"; ValueData: """{app}\TinyVSR.exe"""; Tasks: autostart
Root: HKCU; Subkey: "{#ApprovedKey}"; ValueType: none; ValueName: "TinyVSR"; Flags: deletevalue; Tasks: autostart

[Run]
Filename: "{app}\TinyVSR.exe"; Description: "{cm:LaunchTask}"; Flags: nowait postinstall skipifsilent

[Code]
const
  EnvironmentKey = 'Environment';
  InstallerKey = 'Software\TinyVSR\Installer';
  PathOwner = 'PathEntry';
  PathCreated = 'PathCreated';

// Query the original registry type without expanding environment variables.
// Inno Setup 6 uses a 32-bit setup process, including x64 install mode.
function RegGetValueType(Key: LongWord; SubKey, ValueName: String;
  Flags: LongWord; var ValueType: LongWord; Data: LongWord;
  var DataSize: LongWord): LongInt;
  external 'RegGetValueW@advapi32.dll stdcall';

function ReadUserPath(var Value: String; var ValueType: LongWord): Boolean;
var
  Size: LongWord;
begin
  Value := '';
  ValueType := 2; // REG_EXPAND_SZ for a new PATH.
  Result := True;
  if not RegValueExists(HKCU, EnvironmentKey, 'Path') then
    Exit;

  Size := 0;
  // RRF_NOEXPAND | RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ
  Result := RegGetValueType($80000001, EnvironmentKey, 'Path', $10000006,
    ValueType, 0, Size) = 0;
  if Result then
    Result := RegQueryStringValue(HKCU, EnvironmentKey, 'Path', Value);
end;

function WriteUserPath(Value: String; ValueType: LongWord): Boolean;
begin
  if ValueType = 1 then
    Result := RegWriteStringValue(HKCU, EnvironmentKey, 'Path', Value)
  else
    Result := RegWriteExpandStringValue(HKCU, EnvironmentKey, 'Path', Value);
end;

function NormalizePathEntry(Value: String): String;
begin
  Value := Trim(Value);
  if (Length(Value) >= 2) and (Value[1] = '"') and
     (Value[Length(Value)] = '"') then
    Value := Copy(Value, 2, Length(Value) - 2);
  while (Length(Value) > 3) and (Value[Length(Value)] = '\') do
    Delete(Value, Length(Value), 1);
  Result := Value;
end;

// Compare complete entries, not substrings; preserve unrelated PATH content.
function FindPathEntry(Value, Dir: String; var StartPos, EntryLen: Integer): Boolean;
var
  I, Start: Integer;
  Entry: String;
begin
  Result := False;
  Start := 1;
  for I := 1 to Length(Value) + 1 do
  begin
    if I <= Length(Value) then
      if Value[I] <> ';' then
        Continue;

    Entry := Copy(Value, Start, I - Start);
    if CompareText(NormalizePathEntry(Entry), NormalizePathEntry(Dir)) = 0 then
    begin
      StartPos := Start;
      EntryLen := I - Start;
      Result := True;
      Exit;
    end;
    Start := I + 1;
  end;
end;

function AddInstalledPath(Dir: String): Boolean;
var
  Value, Owner: String;
  ValueType, Created: LongWord;
  StartPos, EntryLen: Integer;
begin
  Result := False;
  if not ReadUserPath(Value, ValueType) then
    Exit;
  if FindPathEntry(Value, Dir, StartPos, EntryLen) then
  begin
    // Existing user entries are not claimed by the installer.
    Result := True;
    Exit;
  end;

  // An existing marker belongs to a different installation directory.
  // Do not overwrite it or silently orphan its entry.
  if RegQueryStringValue(HKCU, InstallerKey, PathOwner, Owner) then
    if CompareText(Owner, Dir) <> 0 then
      Exit;

  Created := 0;
  if not RegValueExists(HKCU, EnvironmentKey, 'Path') then
    Created := 1;
  if Value <> '' then
    Value := Value + ';';
  Value := Value + Dir;

  if not RegWriteStringValue(HKCU, InstallerKey, PathOwner, Dir) then
    Exit;
  if not RegWriteDWordValue(HKCU, InstallerKey, PathCreated, Created) then
  begin
    RegDeleteValue(HKCU, InstallerKey, PathOwner);
    Exit;
  end;

  Result := WriteUserPath(Value, ValueType);
  if not Result then
  begin
    RegDeleteValue(HKCU, InstallerKey, PathOwner);
    RegDeleteValue(HKCU, InstallerKey, PathCreated);
  end;
end;

function RemoveInstalledPath(Dir: String): Boolean;
var
  Value, Owner: String;
  ValueType, Created: LongWord;
  StartPos, EntryLen: Integer;
begin
  Result := True;
  if not RegQueryStringValue(HKCU, InstallerKey, PathOwner, Owner) then
    Exit;
  if CompareText(Owner, Dir) <> 0 then
    Exit;

  Result := False;
  if not ReadUserPath(Value, ValueType) then
    Exit;
  if FindPathEntry(Value, Dir, StartPos, EntryLen) then
  begin
    // Remove exactly one owned entry and its adjacent separator.
    if StartPos > 1 then
      Delete(Value, StartPos - 1, EntryLen + 1)
    else if EntryLen < Length(Value) then
      Delete(Value, 1, EntryLen + 1)
    else
      Value := '';

    Created := 0;
    RegQueryDWordValue(HKCU, InstallerKey, PathCreated, Created);
    if (Value = '') and (Created = 1) then
    begin
      if not RegDeleteValue(HKCU, EnvironmentKey, 'Path') then
        Exit;
    end
    else if not WriteUserPath(Value, ValueType) then
      Exit;
  end;

  RegDeleteValue(HKCU, InstallerKey, PathOwner);
  RegDeleteValue(HKCU, InstallerKey, PathCreated);
  Result := True;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
    if WizardIsTaskSelected('addtopath') then
      if not AddInstalledPath(ExpandConstant('{app}')) then
      begin
        Log(CustomMessage('PathFailed'));
        SuppressibleMsgBox(CustomMessage('PathFailed'), mbInformation, MB_OK, IDOK);
      end;
end;

// Keep user preferences on uninstall. Remove startup only when it points
// to this installation, not to a separate portable copy.
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Command, ExePath: String;
begin
  if CurUninstallStep = usUninstall then
  begin
    if not RemoveInstalledPath(ExpandConstant('{app}')) then
    begin
      Log(CustomMessage('PathFailed'));
      SuppressibleMsgBox(CustomMessage('PathFailed'), mbInformation, MB_OK, IDOK);
    end;
    ExePath := ExpandConstant('{app}\TinyVSR.exe');
    if RegQueryStringValue(HKCU, '{#RunKey}', 'TinyVSR', Command) then
    begin
      if (CompareText(Command, '"' + ExePath + '"') = 0) or
         (CompareText(Command, ExePath) = 0) then
      begin
        RegDeleteValue(HKCU, '{#RunKey}', 'TinyVSR');
        RegDeleteValue(HKCU, '{#ApprovedKey}', 'TinyVSR');
      end;
    end;
  end;
end;
