#define PatchName "Elpestis Patch"
#define PatchVersion "1.0.9"

[Setup]
AppId=ElpestisPatchRE4UHD
AppName={#PatchName}
AppVersion={#PatchVersion}
AppPublisher=XssentialPilar
AppPublisherURL=https://github.com/XssentialPilar/Resident-Evil-4-UHD-elpestis-patch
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
Source: "{#PayloadDir}\bio4.payload"; Flags: dontcopy
Source: "{#PayloadDir}\engine.restore"; Flags: dontcopy
Source: "{#PayloadDir}\elpestis.dll"; Flags: dontcopy
Source: "{#PayloadDir}\Elpestis-SDL3.dll"; Flags: dontcopy
Source: "{#PayloadDir}\Elpestis-SDL3-LICENSE.txt"; Flags: dontcopy

[Code]
const
  OriginalSha = '{#OriginalSha}';
  PatchedSha = '{#PatchedSha}';
  LoaderSha = '{#LoaderSha}';
  RuntimeSha = '{#RuntimeSha}';
  LicenseSha = '{#LicenseSha}';
  Stable108LoaderSha = 'cf185abeab16d03f142ca5bbc7699724ac4fab7f58bd989a1a779c583d34980e';
  Refreshed107LoaderSha = 'ae7eac967eb4f8597030b3218c89d2f97f3057adb67a05cc792963eed2910839';
  StickTestLoaderSha = 'bc78125128f26a942ab7e1f0a99ba6a4eb288b304ec41f7076f7cb5720669043';
  Original107LoaderSha = '75b861d1cc9b6746d7bd9f6acddbe9a3be9153f42e0bf0450963eb89235421a1';
  TimingLoaderSha = '01cfe8f472e2812ee92a9cb77d46a312611d1c4748466712c977e80cc8f0e4bd';
  PromptTestLoaderSha = 'b672aac7f4e13586a0eb273f6de1b237f64aaa8f400bc4a62d4886ec0e374071';
  AcousticPatchedSha = '7c38f6ae982527d22b495e2a8a0b6f17b711d2f0dea78a59ae20a253fb1672cb';
  AcousticLoaderSha = '57997b2e2e944fb857f5c3425a48a1b31581c5720d24b365158e06e099075af3';
  SchedulerPatchedSha = '0a36af301defa6c93fe7f5cb9d4f3048c19c03ef62cae5ce3b4d576ac27f151c';
  SchedulerLoaderSha = 'cdcce1ddc53960ccd1a264b6ee1f41d333cae0499e44b3f4947c0b19258dea02';
  TransitionPatchedSha = '39a1335074b5d9dcec5ff65fa0735785fde29827bc6f258802852a1f292fb902';
  PreviousPatchedSha = '6edf61f5b52e910e01180d49096b07403c818000d23bf260effe5f4fa970216a';
  PreviousLoaderSha = '65eddb1fd5eb6505f46b191e012e068f1c6f0a34e3947d7d02d29e5c86e70bf1';
  TransitionLoaderSha = '051486cfdc30cf9cb1cb626fb9f370ced383adb3a92b011d2ada900ba341a068';
  LanguageLoaderSha = '36684f10866d2eeb5f3553ea7cf55d1ff88a907f6d020acf74f8bfe726efc832';
  Missing = '-';
  InstallAction = 0;
  UninstallAction = 1;
  VerifyAction = 2;
  ReadOnly = 1;
  InvalidAttributes = $FFFFFFFF;

type
  TFiles = record
    Game: String;
    Loader, Runtime, LicenseFile: String;
  end;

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
function GetAttributes(Path: String): LongWord;
  external 'GetFileAttributesW@kernel32.dll stdcall';
function SetAttributes(Path: String; Attributes: LongWord): Boolean;
  external 'SetFileAttributesW@kernel32.dll stdcall';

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
  if not DirExists(AddBackslash(Root) + 'BIO4') then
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
  Attributes: LongWord;
  WasReadOnly: Boolean;
begin
  Temp := TempIn(ExtractFileDir(Target));
  try
    if not CopyFile(Source, Temp, False) then
      Fail('FileError');
    if Fingerprint(Temp) <> Expected then
      Fail('IntegrityError');
    Attributes := GetAttributes(Target);
    WasReadOnly := (Attributes <> InvalidAttributes) and ((Attributes and ReadOnly) <> 0);
    if WasReadOnly and not SetAttributes(Target, Attributes and not ReadOnly) then
      Fail('FileError');
    { MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH }
    if not MoveFileAtomic(Temp, Target, 9) then
    begin
      if WasReadOnly then
        SetAttributes(Target, Attributes);
      Fail('FileError');
    end;
  finally
    if FileExists(Temp) then
    begin
      SetAttributes(Temp, GetAttributes(Temp) and not ReadOnly);
      DeleteFile(Temp);
    end;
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

procedure BuildOriginalGame(Patched, Delta, Output: String);
var
  Input, Image: TFileStream;
  Count, Index, Offset, Size, EndOfPrevious: Integer;
  Bytes: AnsiString;
begin
  if not CopyFile(Patched, Output, False) then
    Fail('FileError');
  if not SetAttributes(Output, GetAttributes(Output) and not ReadOnly) then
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
  if Fingerprint(Output) <> OriginalSha then
    Fail('IntegrityError');
end;

function FileSet(Game, Loader, Runtime, LicenseFile: String): TFiles;
begin
  Result.Game := Game;
  Result.Loader := Loader;
  Result.Runtime := Runtime;
  Result.LicenseFile := LicenseFile;
end;

function ReadFiles(Paths: TFiles): TFiles;
begin
  Result := FileSet(Fingerprint(Paths.Game), Fingerprint(Paths.Loader),
                    Fingerprint(Paths.Runtime), Fingerprint(Paths.LicenseFile));
end;

function SameFiles(First, Second: TFiles): Boolean;
begin
  Result := (First.Game = Second.Game) and (First.Loader = Second.Loader) and
            (First.Runtime = Second.Runtime) and (First.LicenseFile = Second.LicenseFile);
end;

function SavedPath(Store, Digest: String): String;
begin
  if Digest = Missing then
    Result := ''
  else
    Result := AddBackslash(Store) + Digest + '.bak';
end;

procedure SaveFile(Store, Source, Digest: String);
var
  Target: String;
begin
  if Digest = Missing then
    Exit;
  Target := SavedPath(Store, Digest);
  if Fingerprint(Target) <> Digest then
    AtomicCopy(Source, Target, Digest);
end;

function ValidDigest(Digest: String): Boolean;
var
  Index: Integer;
begin
  Result := Digest = Missing;
  if Length(Digest) <> 64 then
    Exit;
  for Index := 1 to Length(Digest) do
    if Pos(Digest[Index], '0123456789abcdef') = 0 then
      Exit;
  Result := True;
end;

function StoredFileIsValid(Store, Digest: String): Boolean;
begin
  Result := Digest = Missing;
  if not Result then
    Result := Fingerprint(SavedPath(Store, Digest)) = Digest;
end;

function ReadRestorePoint(State, Store: String; Current: TFiles; var Previous: TFiles; var Legacy: Boolean): Boolean;
var
  Lines: TArrayOfString;
begin
  Result := False;
  Legacy := False;
  if not LoadStringsFromFile(State, Lines) then
    Exit;
  if GetArrayLength(Lines) = 3 then
  begin
    if Lines[0] <> 'ELPESTIS-2' then
      Exit;
    Legacy := True;
    Previous := FileSet(Lines[1], Lines[2], Current.Runtime, Current.LicenseFile);
    if Previous.Runtime = RuntimeSha then Previous.Runtime := Missing;
    if Previous.LicenseFile = LicenseSha then Previous.LicenseFile := Missing;
  end
  else
  begin
    if GetArrayLength(Lines) <> 5 then
      Exit;
    if Lines[0] <> 'ELPESTIS-3' then
      Exit;
    Previous := FileSet(Lines[1], Lines[2], Lines[3], Lines[4]);
  end;
  if not ValidDigest(Previous.Game) or not ValidDigest(Previous.Loader) or
     not ValidDigest(Previous.Runtime) or not ValidDigest(Previous.LicenseFile) then
    Exit;
  Result := StoredFileIsValid(Store, Previous.Game) and StoredFileIsValid(Store, Previous.Loader);
  if Result and not Legacy then
    Result := StoredFileIsValid(Store, Previous.Runtime) and StoredFileIsValid(Store, Previous.LicenseFile);
end;

procedure WriteRestorePoint(State, Store: String; Previous: TFiles);
var
  Temp: String;
begin
  SaveFile(Store, State, Fingerprint(State));
  Temp := TempIn(ExtractFileDir(State));
  try
    if not SaveStringToFile(Temp, 'ELPESTIS-3'#13#10 + Previous.Game + #13#10 + Previous.Loader + #13#10 +
       Previous.Runtime + #13#10 + Previous.LicenseFile, False) then
      Fail('FileError');
    AtomicCopy(Temp, State, Fingerprint(Temp));
  finally
    DeleteFile(Temp);
  end;
end;

function IsPatchGame(Sha: String): Boolean;
begin
  Result := (Sha = PatchedSha) or (Sha = AcousticPatchedSha) or (Sha = SchedulerPatchedSha) or
            (Sha = TransitionPatchedSha) or (Sha = PreviousPatchedSha);
end;

function IsPatchLoader(Sha: String): Boolean;
begin
  Result := (Sha = LoaderSha) or (Sha = Stable108LoaderSha) or
            (Sha = Original107LoaderSha) or
            (Sha = Refreshed107LoaderSha) or (Sha = StickTestLoaderSha) or
            (Sha = TimingLoaderSha) or (Sha = PromptTestLoaderSha) or
            (Sha = AcousticLoaderSha) or
            (Sha = SchedulerLoaderSha) or (Sha = LanguageLoaderSha) or
            (Sha = TransitionLoaderSha) or (Sha = PreviousLoaderSha);
end;

function InitialRestorePoint(Paths, Current: TFiles; Store: String): TFiles;
var
  Original, Patched: String;
begin
  Result := Current;
  if IsPatchGame(Current.Game) then
  begin
    if not StoredFileIsValid(Store, OriginalSha) then
    begin
      ExtractTemporaryFile('engine.restore');
      Original := ExpandConstant('{tmp}\bio4.original');
      Patched := Paths.Game;
      if Current.Game <> PatchedSha then
      begin
        Patched := ExpandConstant('{tmp}\bio4.payload');
        if not FileExists(Patched) then
          ExtractTemporaryFile('bio4.payload');
        if Fingerprint(Patched) <> PatchedSha then
          Fail('IntegrityError');
      end;
      BuildOriginalGame(Patched, ExpandConstant('{tmp}\engine.restore'), Original);
      SaveFile(Store, Original, OriginalSha);
    end;
    Result.Game := OriginalSha;
  end;
  if IsPatchLoader(Current.Loader) then
    Result.Loader := Missing;
  if Current.Runtime = RuntimeSha then Result.Runtime := Missing;
  if Current.LicenseFile = LicenseSha then Result.LicenseFile := Missing;
end;

procedure RemoveFile(Path: String);
var
  Attributes: LongWord;
  WasReadOnly: Boolean;
begin
  if not FileExists(Path) then
    Exit;
  Attributes := GetAttributes(Path);
  WasReadOnly := (Attributes <> InvalidAttributes) and ((Attributes and ReadOnly) <> 0);
  if WasReadOnly and not SetAttributes(Path, Attributes and not ReadOnly) then
    Fail('FileError');
  if not DeleteFile(Path) then
  begin
    if WasReadOnly then
      SetAttributes(Path, Attributes);
    Fail('FileError');
  end;
end;

procedure PutFile(Target, Source, Digest: String);
begin
  if Digest = Missing then
    RemoveFile(Target)
  else
    AtomicCopy(Source, Target, Digest);
end;

procedure ApplyChange(Path, Source, Current, Desired: String; var Changed: Boolean);
begin
  if Current <> Desired then
  begin
    PutFile(Path, Source, Desired);
    Changed := True;
  end;
end;

procedure UndoChange(Path, Store, Digest: String; Changed: Boolean; var Recovered: Boolean);
begin
  if Changed then
  try
    PutFile(Path, SavedPath(Store, Digest), Digest);
  except
    Recovered := False;
  end;
end;

procedure InstallFiles(Paths, Current, Desired, Source: TFiles; Store, RetireState: String);
var
  ChangedGame, ChangedLoader, ChangedRuntime, ChangedLicense, Recovered: Boolean;
begin
  if not SameFiles(ReadFiles(Paths), Current) then
    Fail('FilesInUse');
  ChangedGame := False;
  ChangedLoader := False;
  ChangedRuntime := False;
  ChangedLicense := False;
  try
    ApplyChange(Paths.LicenseFile, Source.LicenseFile, Current.LicenseFile, Desired.LicenseFile, ChangedLicense);
    ApplyChange(Paths.Runtime, Source.Runtime, Current.Runtime, Desired.Runtime, ChangedRuntime);
    ApplyChange(Paths.Loader, Source.Loader, Current.Loader, Desired.Loader, ChangedLoader);
    ApplyChange(Paths.Game, Source.Game, Current.Game, Desired.Game, ChangedGame);
    if not SameFiles(ReadFiles(Paths), Desired) then
      Fail('IntegrityError');
    if RetireState <> '' then
      RemoveFile(RetireState);
  except
    Recovered := True;
    UndoChange(Paths.Game, Store, Current.Game, ChangedGame, Recovered);
    UndoChange(Paths.Loader, Store, Current.Loader, ChangedLoader, Recovered);
    UndoChange(Paths.Runtime, Store, Current.Runtime, ChangedRuntime, Recovered);
    UndoChange(Paths.LicenseFile, Store, Current.LicenseFile, ChangedLicense, Recovered);
    if not Recovered then
      Fail('RollbackError');
    RaiseLastException;
  end;
end;

procedure ChangeGame(Bin: String; Action: Integer);
var
  Paths, Current, Desired, Previous, Source: TFiles;
  PatchDir, Store, State: String;
  HasRestorePoint, Legacy: Boolean;
begin
  Paths := FileSet(AddBackslash(Bin) + 'bio4.exe', AddBackslash(Bin) + 'dinput8.dll',
                   AddBackslash(Bin) + 'Elpestis-SDL3.dll', AddBackslash(Bin) + 'Elpestis-SDL3-LICENSE.txt');
  PatchDir := AddBackslash(Bin) + '.elpestis';
  Store := AddBackslash(PatchDir) + 'backups';
  State := AddBackslash(PatchDir) + 'restore-point.txt';
  Log('Elpestis operation ' + IntToStr(Action) + ', locale ' + ActiveLanguage);

  if Action <> VerifyAction then
  begin
    EnsureAvailable(Paths.Game);
    EnsureAvailable(Paths.Loader);
    EnsureAvailable(Paths.Runtime);
    EnsureAvailable(Paths.LicenseFile);
  end;
  Current := ReadFiles(Paths);
  Desired := FileSet(PatchedSha, LoaderSha, RuntimeSha, LicenseSha);
  if Action = VerifyAction then
  begin
    if SameFiles(Current, Desired) then
      CompletionMessage := 'Verified'
    else if (Current.Game = OriginalSha) and not IsPatchLoader(Current.Loader) then
      CompletionMessage := 'Stock'
    else
      Fail('RepairNeeded');
    Exit;
  end;

  HasRestorePoint := ReadRestorePoint(State, Store, Current, Previous, Legacy);
  if (Action = UninstallAction) and not HasRestorePoint and
     not IsPatchGame(Current.Game) and
     not IsPatchLoader(Current.Loader) then
  begin
    if FileExists(State) then
      Fail('BackupIssue');
    CompletionMessage := 'NoPatch';
    Exit;
  end;

  if Action = InstallAction then
  begin
    ExtractTemporaryFile('bio4.payload');
    ExtractTemporaryFile('elpestis.dll');
    ExtractTemporaryFile('Elpestis-SDL3.dll');
    ExtractTemporaryFile('Elpestis-SDL3-LICENSE.txt');
    Source := FileSet(ExpandConstant('{tmp}\bio4.payload'), ExpandConstant('{tmp}\elpestis.dll'),
                      ExpandConstant('{tmp}\Elpestis-SDL3.dll'), ExpandConstant('{tmp}\Elpestis-SDL3-LICENSE.txt'));
    if not SameFiles(ReadFiles(Source), Desired) then
      Fail('IntegrityError');
  end;

  if not ForceDirectories(Store) then
    Fail('FileError');
  SaveFile(Store, Paths.Game, Current.Game);
  SaveFile(Store, Paths.Loader, Current.Loader);
  SaveFile(Store, Paths.Runtime, Current.Runtime);
  SaveFile(Store, Paths.LicenseFile, Current.LicenseFile);
  if not HasRestorePoint then
    Previous := InitialRestorePoint(Paths, Current, Store);

  if Action = InstallAction then
  begin
    if (not HasRestorePoint) or Legacy then
      WriteRestorePoint(State, Store, Previous);
    InstallFiles(Paths, Current, Desired, Source, Store, '');
    CompletionMessage := 'Installed';
  end
  else
  begin
    Source := FileSet(SavedPath(Store, Previous.Game), SavedPath(Store, Previous.Loader),
                      SavedPath(Store, Previous.Runtime), SavedPath(Store, Previous.LicenseFile));
    InstallFiles(Paths, Current, Previous, Source, Store, State);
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
