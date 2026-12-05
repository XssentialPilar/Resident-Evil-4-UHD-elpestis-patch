#define PatchName "Elpestis Patch"
#define PatchVersion "1.0.0"

[Setup]
AppId=ElpestisPatchRE4UHD
AppName={#PatchName}
AppVersion={#PatchVersion}
AppPublisher=XssentialPilar
AppPublisherURL=https://github.com/XssentialPilar/elpestis-patch
VersionInfoDescription={#PatchName}
VersionInfoVersion={#PatchVersion}
DefaultDirName={code:DetectGame}
OutputBaseFilename=ElpestisSetup
MinVersion=6.1
ArchitecturesAllowed=x86compatible
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog commandline
ShowLanguageDialog=yes
LanguageDetectionMethod=uilanguage
UsePreviousLanguage=no
UsePreviousAppDir=no
AppendDefaultDirName=no
DisableDirPage=no
DirExistsWarning=no
CreateAppDir=yes
Uninstallable=no
CloseApplications=no
SetupMutex=ElpestisPatchRE4UHDSetup
DisableProgramGroupPage=yes
DisableWelcomePage=yes
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: en; MessagesFile: "compiler:Default.isl"
Name: es; MessagesFile: "compiler:Languages\Spanish.isl"
Name: fr; MessagesFile: "compiler:Languages\French.isl"
Name: de; MessagesFile: "compiler:Languages\German.isl"
Name: it; MessagesFile: "compiler:Languages\Italian.isl"
Name: ptbr; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: ja; MessagesFile: "compiler:Languages\Japanese.isl"
Name: ko; MessagesFile: "compiler:Languages\Korean.isl"
Name: zhcn; MessagesFile: "languages\ChineseSimplified.isl"
Name: zhtw; MessagesFile: "languages\ChineseTraditional.isl"
Name: ru; MessagesFile: "compiler:Languages\Russian.isl"
Name: pl; MessagesFile: "compiler:Languages\Polish.isl"

#include "Messages.iss"

[Files]
Source: "{#PayloadDir}\engine.delta"; Flags: dontcopy
Source: "{#PayloadDir}\elpestis.dll"; Flags: dontcopy

[Code]
const
  OriginalSha = '{#OriginalSha}';
  PatchedSha = '{#PatchedSha}';
  LoaderSha = '{#LoaderSha}';
  Missing = '-';
  InstallAction = 0;
  UninstallAction = 1;
  VerifyAction = 2;

var
  ActionPage: TInputOptionWizardPage;
  CompletionMessage: String;
  FailureMessage: String;

function MoveFileAtomic(const ExistingFile, NewFile: String; Flags: LongWord): Boolean;
  external 'MoveFileExW@kernel32.dll stdcall';
function NewTemporaryFile(Path, Prefix: String; Unique: LongWord; Output: String): LongWord;
  external 'GetTempFileNameW@kernel32.dll stdcall';
function OpenFileExclusive(Path: String; Access, Sharing, Security, Creation, Flags: LongWord; Template: THandle): THandle;
  external 'CreateFileW@kernel32.dll stdcall';
function CloseHandle(Handle: THandle): Boolean;
  external 'CloseHandle@kernel32.dll stdcall';

procedure Fail(Key: String);
begin
  FailureMessage := CustomMessage(Key);
  RaiseException(FailureMessage);
end;

function NormalPath(Path: String): String;
begin
  Result := RemoveBackslashUnlessRoot(ExpandFileName(Trim(Path)));
end;

function GameBin(Path: String): String;
var
  Root: String;
begin
  Root := NormalPath(Path);
  if CompareText(ExtractFileName(Root), 'Bin32') = 0 then
    Root := ExtractFileDir(Root);
  Result := AddBackslash(Root) + 'Bin32';
  if not DirExists(AddBackslash(Root) + 'BIO4') or
     not FileExists(AddBackslash(Result) + 'bio4.exe') then
    Result := '';
end;

function GameInLibrary(Root: String): String;
var
  Game: String;
begin
  Result := '';
  if Root = '' then
    Exit;
  Game := AddBackslash(Root) + 'steamapps\common\Resident Evil 4';
  if GameBin(Game) <> '' then
    Result := Game;
end;

function DetectGame(Unused: String): String;
var
  SteamPath, Line, Library: String;
  Lines: TArrayOfString;
  Index, ClosingQuote: Integer;
begin
  Result := '';
  if not RegQueryStringValue(HKCU, 'Software\Valve\Steam', 'SteamPath', SteamPath) then
    RegQueryStringValue(HKLM32, 'Software\Valve\Steam', 'InstallPath', SteamPath);
  if SteamPath = '' then
    SteamPath := ExpandConstant('{commonpf32}\Steam');
  Result := GameInLibrary(SteamPath);
  if Result <> '' then
    Exit;
  if LoadStringsFromFile(AddBackslash(SteamPath) + 'steamapps\libraryfolders.vdf', Lines) then
    for Index := 0 to GetArrayLength(Lines) - 1 do
    begin
      Line := Trim(Lines[Index]);
      if Copy(Line, 1, 6) <> '"path"' then
        Continue;
      Line := Trim(Copy(Line, 7, Length(Line)));
      if Copy(Line, 1, 1) <> '"' then
        Continue;
      Delete(Line, 1, 1);
      ClosingQuote := Pos('"', Line);
      Library := Copy(Line, 1, ClosingQuote - 1);
      StringChangeEx(Library, '\\', '\', True);
      Result := GameInLibrary(Library);
      if Result <> '' then
        Exit;
    end;
  Result := AddBackslash(SteamPath) + 'steamapps\common\Resident Evil 4';
end;

function Fingerprint(FileName: String): String;
begin
  if DirExists(FileName) then
    Fail('FileError');
  Result := Missing;
  if FileExists(FileName) then
  begin
    Result := Lowercase(GetSHA256OfFile(FileName));
    if Length(Result) <> 64 then
      Fail('FileError');
  end;
end;

function TempIn(Directory: String): String;
begin
  SetLength(Result, 260);
  if NewTemporaryFile(Directory, 'elp', 0, Result) = 0 then
    Fail('FileError');
  SetLength(Result, Pos(#0, Result) - 1);
end;

procedure AtomicCopy(Source, Target, Expected: String);
var
  Temp: String;
begin
  Temp := TempIn(ExtractFileDir(Target));
  try
    if not CopyFile(Source, Temp, False) then
      Fail('FileError');
    if Fingerprint(Temp) <> Expected then
      Fail('IntegrityError');
    { MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH }
    if not MoveFileAtomic(Temp, Target, 9) then
      Fail('FileError');
  finally
    if FileExists(Temp) then
      DeleteFile(Temp);
  end;
end;

procedure EnsureAvailable(FileName: String);
var
  Handle: THandle;
begin
  if not FileExists(FileName) then
    Exit;
  Handle := OpenFileExclusive(FileName, $80000000, 0, 0, 3, 0, 0);
  if Handle = THandle(-1) then
    Fail('FilesInUse');
  CloseHandle(Handle);
end;

function ReadBytes(Stream: TFileStream; Count: Integer): AnsiString;
begin
  SetLength(Result, Count);
  Stream.ReadBuffer(Result, Count);
end;

function ReadInt(Stream: TFileStream): Integer;
var
  Bytes: AnsiString;
begin
  Bytes := ReadBytes(Stream, 4);
  Result := Ord(Bytes[1]) or (Ord(Bytes[2]) shl 8) or
    (Ord(Bytes[3]) shl 16) or (Ord(Bytes[4]) shl 24);
end;

procedure BuildPatchedGame(Original, Delta, Output: String);
var
  Input, Image: TFileStream;
  Count, Index, Offset, Size, EndOfPrevious: Integer;
  Bytes: AnsiString;
begin
  if not CopyFile(Original, Output, False) then
    Fail('FileError');
  Input := TFileStream.Create(Delta, fmOpenRead);
  try
    Image := TFileStream.Create(Output, fmOpenReadWrite);
    try
      if (ReadBytes(Input, 8) <> 'ELPDEL01') or (ReadInt(Input) <> Image.Size) then
        Fail('IntegrityError');
      Count := ReadInt(Input);
      if (Count <= 0) or (Count > Input.Size div 9) then
        Fail('IntegrityError');
      EndOfPrevious := 0;
      for Index := 1 to Count do
      begin
        Offset := ReadInt(Input);
        Size := ReadInt(Input);
        if (Offset < EndOfPrevious) or (Size <= 0) or
           (Offset > Image.Size - Size) or (Size > Input.Size - Input.Position) then
          Fail('IntegrityError');
        Bytes := ReadBytes(Input, Size);
        Image.Position := Offset;
        Image.WriteBuffer(Bytes, Size);
        EndOfPrevious := Offset + Size;
      end;
      if Input.Position <> Input.Size then
        Fail('IntegrityError');
    finally
      Image.Free;
    end;
  finally
    Input.Free;
  end;
  if Fingerprint(Output) <> PatchedSha then
    Fail('IntegrityError');
end;

procedure ChangeGame(Bin: String; Action: Integer);
var
  Game, Loader, BackupDir, Backup, LoaderPayload, NewGame, OldGame: String;
  GameSha, CurrentLoader, CurrentBackup: String;
  ChangedGame, ChangedLoader, Recovered: Boolean;
begin
  Game := AddBackslash(Bin) + 'bio4.exe';
  Loader := AddBackslash(Bin) + 'dinput8.dll';
  BackupDir := AddBackslash(Bin) + '.elpestis';
  Backup := AddBackslash(BackupDir) + 'bio4.original';
  if Action <> VerifyAction then
  begin
    EnsureAvailable(Game);
    EnsureAvailable(Loader);
  end;
  GameSha := Fingerprint(Game);
  CurrentLoader := Fingerprint(Loader);
  CurrentBackup := Fingerprint(Backup);
  Log('Elpestis operation ' + IntToStr(Action) + ', locale ' + ActiveLanguage);
  if (GameSha <> OriginalSha) and (GameSha <> PatchedSha) then
    Fail('UnsupportedGame');
  if (CurrentLoader <> Missing) and (CurrentLoader <> LoaderSha) then
    Fail('LoaderConflict');
  if CurrentBackup <> OriginalSha then
  begin
    if (CurrentBackup <> Missing) or (GameSha = PatchedSha) then
      Fail('BackupIssue');
  end;

  if Action = VerifyAction then
  begin
    if (GameSha = PatchedSha) and (CurrentLoader = LoaderSha) then
      CompletionMessage := 'Verified'
    else if (GameSha = OriginalSha) and (CurrentLoader = Missing) then
      CompletionMessage := 'Stock'
    else
      Fail('RepairNeeded');
    Exit;
  end;

  if Action = InstallAction then
  begin
    if CurrentBackup = Missing then
    begin
      if not ForceDirectories(BackupDir) then
        Fail('FileError');
      AtomicCopy(Game, Backup, OriginalSha);
    end;
    ExtractTemporaryFile('engine.delta');
    ExtractTemporaryFile('elpestis.dll');
    LoaderPayload := ExpandConstant('{tmp}\elpestis.dll');
    if Fingerprint(LoaderPayload) <> LoaderSha then
      Fail('IntegrityError');
    NewGame := ExpandConstant('{tmp}\bio4.patched');
    BuildPatchedGame(Backup, ExpandConstant('{tmp}\engine.delta'), NewGame);
    ChangedLoader := False;
    ChangedGame := False;
    try
      if CurrentLoader <> LoaderSha then
      begin
        AtomicCopy(LoaderPayload, Loader, LoaderSha);
        ChangedLoader := True;
      end;
      if GameSha <> PatchedSha then
      begin
        AtomicCopy(NewGame, Game, PatchedSha);
        ChangedGame := True;
      end;
      if (Fingerprint(Game) <> PatchedSha) or (Fingerprint(Loader) <> LoaderSha) then
        Fail('IntegrityError');
    except
      Recovered := True;
      try
        if ChangedGame then
          AtomicCopy(Backup, Game, OriginalSha);
      except
        Recovered := False;
      end;
      if ChangedLoader and not DeleteFile(Loader) then
        Recovered := False;
      if not Recovered then
        Fail('RollbackError');
      RaiseException(GetExceptionMessage);
    end;
    CompletionMessage := 'Installed';
  end
  else
  begin
    ChangedGame := False;
    ChangedLoader := False;
    OldGame := ExpandConstant('{tmp}\bio4.pre-uninstall');
    LoaderPayload := ExpandConstant('{tmp}\loader.pre-uninstall');
    if (GameSha = PatchedSha) and not CopyFile(Game, OldGame, False) then
      Fail('FileError');
    if (CurrentLoader = LoaderSha) and not CopyFile(Loader, LoaderPayload, False) then
      Fail('FileError');
    try
      if GameSha = PatchedSha then
      begin
        AtomicCopy(Backup, Game, OriginalSha);
        ChangedGame := True;
      end;
      if CurrentLoader = LoaderSha then
      begin
        if not DeleteFile(Loader) then
          Fail('FilesInUse');
        ChangedLoader := True;
      end;
      if (Fingerprint(Game) <> OriginalSha) or (Fingerprint(Loader) <> Missing) then
        Fail('IntegrityError');
    except
      Recovered := True;
      try
        if ChangedGame then
          AtomicCopy(OldGame, Game, PatchedSha);
        if ChangedLoader then
          AtomicCopy(LoaderPayload, Loader, LoaderSha);
      except
        Recovered := False;
      end;
      if not Recovered then
        Fail('RollbackError');
      RaiseException(GetExceptionMessage);
    end;
    CompletionMessage := 'Removed';
  end;
end;

procedure InitializeWizard;
var
  Action: String;
begin
  ActionPage := CreateInputOptionPage(wpSelectDir, CustomMessage('ActionTitle'),
    CustomMessage('ActionSubtitle'), CustomMessage('ActionDescription'), True, False);
  ActionPage.Add(CustomMessage('Install'));
  ActionPage.Add(CustomMessage('Uninstall'));
  ActionPage.Add(CustomMessage('Verify'));
  ActionPage.SelectedValueIndex := InstallAction;
  Action := Lowercase(ExpandConstant('{param:ELPESTISOP|install}'));
  if Action = 'uninstall' then
    ActionPage.SelectedValueIndex := UninstallAction
  else if Action = 'verify' then
    ActionPage.SelectedValueIndex := VerifyAction;
end;

function NextButtonClick(PageID: Integer): Boolean;
begin
  Result := True;
  if (PageID = wpSelectDir) and (GameBin(WizardDirValue) = '') then
  begin
    SuppressibleMsgBox(CustomMessage('ChooseGame'), mbError, MB_OK, IDOK);
    Result := False;
  end;
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfo, MemoDirInfo, MemoTypeInfo,
  MemoComponentsInfo, MemoGroupInfo, MemoTasksInfo: String): String;
begin
  Result := MemoDirInfo + NewLine + NewLine + CustomMessage('ActionTitle') + NewLine +
    Space + ActionPage.CheckListBox.ItemCaption[ActionPage.SelectedValueIndex];
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Bin: String;
begin
  Result := '';
  FailureMessage := '';
  Bin := GameBin(WizardDirValue);
  if Bin = '' then
  begin
    Result := CustomMessage('ChooseGame');
    Exit;
  end;
  try
    ChangeGame(Bin, ActionPage.SelectedValueIndex);
    Log('Elpestis result: ' + CompletionMessage);
  except
    Log('Elpestis diagnostic: ' + GetExceptionMessage);
    Result := FailureMessage;
    if Result = '' then
      Result := CustomMessage('FileError');
    Log('Elpestis error: ' + Result);
  end;
end;

procedure CurPageChanged(PageID: Integer);
begin
  if PageID = wpReady then
    WizardForm.NextButton.Caption := CustomMessage('ApplyAction');
  if (PageID = wpFinished) and (CompletionMessage <> '') then
    WizardForm.FinishedLabel.Caption := CustomMessage(CompletionMessage);
end;
