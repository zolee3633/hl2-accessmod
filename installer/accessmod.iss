; Half-Life 2 AccessMod - akadálymentes Windows-telepítő (Inno Setup)
;
; Egy mod az egyesített Steam-kiadáshoz (Half-Life 2 + Episode One +
; Episode Two egyetlen játékból választható).
;
; Szabványos varázsló-vezérlők, NVDA-val felolvasható. A telepítő:
;   - észleli a Steam telepítését (registry: HKCU\Software\Valve\Steam),
;   - ellenőrzi az egyesített Half-Life 2 telepítést (AppID 220:
;     appmanifest_220.acf és steamapps\common\Half-Life 2\hl2,
;     episodic, ep2 mappák),
;   - ellenőrzi a Source SDK Base 2013 Singleplayer meglétét
;     (appmanifest_243730.acf): a mod saját DLL-jei ezen a motoron
;     futnak, az egyesített HL2 önmagában nem tölt be mod-DLL-t.
;     Hiány esetén magyarul figyelmeztet és útmutatást ad,
;   - a modot a steamapps\sourcemods\hl2_accessmod mappába másolja,
;   - asztali és Start menü parancsikont hoz létre (a -game paraméter
;     a mod mappa teljes útvonala idézőjelekkel, mert a motor a relatív
;     nevet a SDK Base mappájában keresné, nem a sourcemods alatt),
;   - eltávolítót ad (a naplók és mentések megmaradnak, lásd README).
;
; Frissítéskor (korábbi telepítés észlelésekor):
;   - kiolvassa a telepített verziót (accessmod_version.txt, illetve
;     a Windows eltávolítási bejegyzése), és magyarul tájékoztat,
;   - biztonsági másolatot készít a felhasználói adatokról a mod
;     backup\pre-<régi verzió>-<dátum> mappájába: billentyűprofil és
;     cfg fájlok, mentések (save mappa), naplók (*.log),
;   - a felhasználói fájlokat nem írja felül (cfg\accessmod.cfg csak
;     akkor kerül be, ha még nincs; a billentyűprofil, a mentések és
;     a naplók érintetlenek), így a beállítások megmaradnak,
;   - 0.12.1: ha a játék fut (zárolt DLL), a telepítő a másolás
;     előtt magyar üzenettel leáll, és semmit nem módosít: nincs
;     restartreplace, nincs kevert régi+új DLL-készlet, nincs
;     kötelező újraindítás;
;   - 0.12.1: a cfg\config.cfg-ből kiveszi a korábbi verzió által
;     archivált snd_* hangbeállításokat (biztonsági mentés után),
;     mert azok a játék indulásakor, még a mod naplózása előtt
;     érvényesülhetnek;
;   - visszaállás az előző verzióra: a régi telepítő újrafuttatása,
;     szükség esetén a backup mappából a cfg/save fájlok visszamásolása
;     (részletek a README frissítési fejezetében).
; A frissítés soha nem történik meg magától: ezt a telepítőt a
; felhasználó tölti le és indítja el, jóváhagyással.
;
; A fordításhoz a dist\package\hl2_accessmod mappának léteznie kell;
; ezt a ci\build-windows.ps1 készíti elő. Fordítás:
;   ISCC.exe /DMyAppVersion=0.12.1 installer\accessmod.iss

#ifndef MyAppVersion
  #define MyAppVersion "0.12.1"
#endif
#define MyAppName "Half-Life 2 - AccessMod"
#define MyAppPublisher "AccessMod projekt"
#define ModDirName "hl2_accessmod"

[Setup]
AppId={{8F3A2C41-6B7D-4E5A-9C1F-ACCE550D0001}
; A fenti GUID a [Code] resz eltavolitasi-kulcs kereseseiben is szerepel literal formaban; egyutt modositando.
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={code:GetDefaultModDir}
DisableDirPage=no
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
OutputDir=..\dist
OutputBaseFilename=hl2_accessmod_telepito_{#MyAppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
; A mod mappa neve rögzített, a telepítő nem tesz hozzá verzió-almappát.
DirExistsWarning=no
; 0.12.1: a jatekot NEM zarjuk be magunktol, es NINCS
; restartreplace (ujrainditas utani csere) sem: az korabban
; kevert regi+uj DLL-keszletet hagyhatott, ha a felhasznalo
; ujrainditas elott inditotta a jatekot, es az log nelkuli
; indulasi kilepest okozhatott. Ehelyett a telepito a masolas
; elott ellenorzi, zarolt-e barmelyik DLL (futo jatek); ha igen,
; egyertelmu magyar uzenettel leall, es semmit nem modosit.
CloseApplications=no
RestartApplications=no

[Languages]
Name: "hungarian"; MessagesFile: "compiler:Languages\Hungarian.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Asztali parancsikon létrehozása"; GroupDescription: "Parancsikonok:"
Name: "startmenuicon"; Description: "Start menü parancsikon létrehozása"; GroupDescription: "Parancsikonok:"

[Files]
; A programfájlok felülíródnak frissítéskor, a felhasználói adatok nem:
; a billentyűprofil, a saját cfg, a mentések, a naplók és a biztonsági
; másolatok érintetlenek maradnak.
Source: "..\dist\package\{#ModDirName}\*"; DestDir: "{app}"; Excludes: "cfg\accessmod.cfg,cfg\accessmod_keys.cfg,cfg\config.cfg,cfg\accessmod_latest_version.txt,save\*,backup\*,*.log,bin\client.dll,bin\server.dll,bin\Tolk.dll,bin\nvdaControllerClient32.dll,bin\SAAPI32.dll,bin\dolapi32.dll"; Flags: recursesubdirs createallsubdirs ignoreversion
; A DLL-ek kulon sorokban, restartreplace NELKUL (0.12.1): zarolt
; DLL eseten a PrepareToInstall mar a masolas elott leallitja a
; telepitest, igy sosem marad regi+uj vegyes keszlet, es
; ujrainditasra sincs szukseg.
Source: "..\dist\package\{#ModDirName}\bin\client.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "..\dist\package\{#ModDirName}\bin\server.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "..\dist\package\{#ModDirName}\bin\Tolk.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "..\dist\package\{#ModDirName}\bin\nvdaControllerClient32.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "..\dist\package\{#ModDirName}\bin\SAAPI32.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "..\dist\package\{#ModDirName}\bin\dolapi32.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
; Az alapértelmezett cfg csak első telepítéskor kerül be; frissítéskor
; a felhasználó saját beállításai maradnak érvényben.
Source: "..\dist\package\{#ModDirName}\cfg\accessmod.cfg"; DestDir: "{app}\cfg"; Flags: onlyifdoesntexist ignoreversion
Source: "..\dist\package\README.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autodesktop}\Half-Life 2 AccessMod"; Filename: "{code:GetSdkBaseExe}"; Parameters: "-game ""{app}"""; WorkingDir: "{code:GetSdkBaseDir}"; Tasks: desktopicon; Comment: "Half-Life 2 AccessMod indítása (HL2, Episode One és Episode Two egy modban)"
Name: "{autoprograms}\Half-Life 2 AccessMod"; Filename: "{code:GetSdkBaseExe}"; Parameters: "-game ""{app}"""; WorkingDir: "{code:GetSdkBaseDir}"; Tasks: startmenuicon; Comment: "Half-Life 2 AccessMod indítása (HL2, Episode One és Episode Two egy modban)"
Name: "{autoprograms}\Half-Life 2 AccessMod eltávolítása"; Filename: "{uninstallexe}"; Tasks: startmenuicon

[Run]
Filename: "{code:GetSdkBaseExe}"; Parameters: "-game ""{app}"""; WorkingDir: "{code:GetSdkBaseDir}"; Description: "AccessMod indítása most"; Flags: nowait postinstall skipifsilent unchecked

[Code]
var
  SteamPath: String;
  SdkBaseDir: String;
  PreviousDir: String;
  PreviousVersion: String;
  BackupDir: String;
  AudioLinesRemoved: Integer;

function NormalizePath(P: String): String;
begin
  Result := P;
  StringChangeEx(Result, '/', '\', True);
  if (Length(Result) > 0) and (Result[Length(Result)] = '\') then
    Delete(Result, Length(Result), 1);
end;

function FindSteamPath(): String;
var
  P: String;
begin
  Result := '';
  if RegQueryStringValue(HKCU, 'Software\Valve\Steam', 'SteamPath', P) then
    Result := NormalizePath(P)
  else if RegQueryStringValue(HKLM, 'SOFTWARE\WOW6432Node\Valve\Steam', 'InstallPath', P) then
    Result := NormalizePath(P)
  else if RegQueryStringValue(HKLM, 'SOFTWARE\Valve\Steam', 'InstallPath', P) then
    Result := NormalizePath(P);
end;

{ Steam könyvtárak: a fő telepítés + libraryfolders.vdf "path" bejegyzései.
  Egyszerű szöveges keresés, elég a manifest/exe megtalálásához. }
procedure CollectLibraryRoots(Roots: TStringList);
var
  VdfPath, Line, P: String;
  Lines: TArrayOfString;
  I, Q1, Q2: Integer;
begin
  Roots.Add(SteamPath);
  VdfPath := SteamPath + '\steamapps\libraryfolders.vdf';
  if LoadStringsFromFile(VdfPath, Lines) then
  begin
    for I := 0 to GetArrayLength(Lines) - 1 do
    begin
      Line := Lines[I];
      if Pos('"path"', Line) > 0 then
      begin
        Q1 := Pos('"', Copy(Line, Pos('"path"', Line) + 6, Length(Line)));
        if Q1 > 0 then
        begin
          P := Copy(Line, Pos('"path"', Line) + 6 + Q1, Length(Line));
          Q2 := Pos('"', P);
          if Q2 > 1 then
          begin
            P := Copy(P, 1, Q2 - 1);
            StringChangeEx(P, '\\', '\', True);
            Roots.Add(NormalizePath(P));
          end;
        end;
      end;
    end;
  end;
end;

function FindSdkBaseDir(): String;
var
  Roots: TStringList;
  I: Integer;
  Candidate: String;
begin
  Result := '';
  Roots := TStringList.Create;
  try
    CollectLibraryRoots(Roots);
    for I := 0 to Roots.Count - 1 do
    begin
      Candidate := Roots[I] + '\steamapps\common\Source SDK Base 2013 Singleplayer';
      if FileExists(Candidate + '\hl2.exe') then
      begin
        Result := Candidate;
        Exit;
      end;
    end;
  finally
    Roots.Free;
  end;
end;

function SdkBaseManifestExists(): Boolean;
var
  Roots: TStringList;
  I: Integer;
begin
  Result := False;
  Roots := TStringList.Create;
  try
    CollectLibraryRoots(Roots);
    for I := 0 to Roots.Count - 1 do
    begin
      if FileExists(Roots[I] + '\steamapps\appmanifest_243730.acf') then
      begin
        Result := True;
        Exit;
      end;
    end;
  finally
    Roots.Free;
  end;
end;


{ Egyesített Half-Life 2 (AppID 220): a 20. évfordulós frissítés óta egy
  telepítés tartalmazza mindhárom kampányt; a tartalommappák:
  common\Half-Life 2\hl2, episodic (Episode One), ep2 (Episode Two). }
function FindUnifiedHl2Dir(): String;
var
  Roots: TStringList;
  I: Integer;
  Candidate: String;
begin
  Result := '';
  Roots := TStringList.Create;
  try
    CollectLibraryRoots(Roots);
    for I := 0 to Roots.Count - 1 do
    begin
      Candidate := Roots[I] + '\steamapps\common\Half-Life 2';
      if DirExists(Candidate + '\hl2') and DirExists(Candidate + '\episodic')
        and DirExists(Candidate + '\ep2') then
      begin
        Result := Candidate;
        Exit;
      end;
    end;
  finally
    Roots.Free;
  end;
end;

function UnifiedHl2ManifestExists(): Boolean;
var
  Roots: TStringList;
  I: Integer;
begin
  Result := False;
  Roots := TStringList.Create;
  try
    CollectLibraryRoots(Roots);
    for I := 0 to Roots.Count - 1 do
    begin
      if FileExists(Roots[I] + '\steamapps\appmanifest_220.acf') then
      begin
        Result := True;
        Exit;
      end;
    end;
  finally
    Roots.Free;
  end;
end;

function GetDefaultModDir(Param: String): String;
begin
  if SteamPath <> '' then
    Result := SteamPath + '\steamapps\sourcemods\{#ModDirName}'
  else
    Result := ExpandConstant('{userdocs}') + '\{#ModDirName}';
end;

function GetSdkBaseDir(Param: String): String;
begin
  if SdkBaseDir <> '' then
    Result := SdkBaseDir
  else if SteamPath <> '' then
    Result := SteamPath + '\steamapps\common\Source SDK Base 2013 Singleplayer'
  else
    Result := ExpandConstant('{app}');
end;

function GetSdkBaseExe(Param: String): String;
begin
  Result := GetSdkBaseDir('') + '\hl2.exe';
end;

function FindPreviousInstall(): String; forward;
function PreviousDisplayVersion(): String; forward;
function CompareVersions(A, B: String): Integer; forward;

function InitializeSetup(): Boolean;
var
  Msg: String;
begin
  Result := True;
  SteamPath := FindSteamPath();
  SdkBaseDir := '';
  if SteamPath = '' then
  begin
    Msg := 'A telepítő nem találta a Steam telepítését.' + #13#10#13#10 +
      'Az AccessMod a Steam sourcemods mappájába települ, és a Source SDK ' +
      'Base 2013 Singleplayer motoron fut, az egyesített Half-Life 2 ' +
      '(Episode One és Episode Two is) tartalmával. Telepítsd a Steamet, majd ' +
      'futtasd újra ezt a telepítőt. Ha a Steam mégis telepítve van, ' +
      'folytathatod, és a következő oldalon kézzel megadhatod a mod ' +
      'mappáját (Steam\steamapps\sourcemods\hl2_accessmod).' + #13#10#13#10 +
      'Folytatod a telepítést?';
    if MsgBox(Msg, mbConfirmation, MB_YESNO) = IDNO then
      Result := False;
    Exit;
  end;

  if (FindUnifiedHl2Dir() = '') and (not UnifiedHl2ManifestExists()) then
  begin
    Msg := 'Az egyesített Half-Life 2 telepítés (amely az Episode One és ' +
      'Episode Two kampányt is tartalmazza) nem található a Steam ' +
      'könyvtárakban. Az AccessMod mindhárom kampányhoz ezt a telepítést ' +
      'feltételezi.' + #13#10#13#10 +
      'Telepítés: Steam könyvtár, "Half-Life 2", Telepítés. Egyetlen ' +
      'telepítés elég: a három kampány egy játékból választható.' + #13#10#13#10 +
      'A modot ettől még feltelepítheted most. Folytatod?';
    if MsgBox(Msg, mbConfirmation, MB_YESNO) = IDNO then
    begin
      Result := False;
      Exit;
    end;
  end;

  SdkBaseDir := FindSdkBaseDir();
  if (SdkBaseDir = '') and (not SdkBaseManifestExists()) then
  begin
    Msg := 'A Source SDK Base 2013 Singleplayer nem található a Steam ' +
      'könyvtárakban. Enélkül az AccessMod nem fog elindulni.' + #13#10#13#10 +
      'Telepítés: Steam könyvtár, Eszközök (Tools) szűrő, ' +
      '"Source SDK Base 2013 Singleplayer", Telepítés. Ha a mod ezután ' +
      'sem indul, a SDK Base tulajdonságainál a Béták fülön válaszd az ' +
      '"upcoming" ágat, ha elérhető.' + #13#10#13#10 +
      'A modot ettől még feltelepítheted most, és az SDK Base-t később ' +
      'is telepítheted. Folytatod?';
    if MsgBox(Msg, mbConfirmation, MB_YESNO) = IDNO then
      Result := False;
  end;

  { Korábbi telepítés: frissítési tájékoztatás jóváhagyással. }
  PreviousDir := FindPreviousInstall();
  PreviousVersion := PreviousDisplayVersion();
  if (PreviousDir <> '') and not WizardSilent then
  begin
    if (PreviousVersion <> '') and
       (CompareVersions(PreviousVersion, '{#MyAppVersion}') > 0) then
    begin
      Msg := 'Figyelem: a telepített AccessMod verzió (' +
        PreviousVersion + ') újabb, mint ez a telepítő ' +
        '({#MyAppVersion}). Ez visszaállás lenne egy régebbi ' +
        'verzióra. A beállításaid, billentyűprofilod és mentéseid ' +
        'megmaradnak, és biztonsági másolat is készül a mod backup ' +
        'mappájába.' + #13#10#13#10 + 'Folytatod a visszaállást?';
      if MsgBox(Msg, mbConfirmation, MB_YESNO) = IDNO then
        Result := False;
    end
    else if PreviousVersion = '{#MyAppVersion}' then
    begin
      Msg := 'Az AccessMod {#MyAppVersion} verziója már telepítve ' +
        'van. Ez újratelepítés/javítás lesz: a beállításaid, ' +
        'billentyűprofilod és mentéseid megmaradnak, és biztonsági ' +
        'másolat készül a mod backup mappájába.' + #13#10#13#10 +
        'Folytatod?';
      if MsgBox(Msg, mbConfirmation, MB_YESNO) = IDNO then
        Result := False;
    end
    else
    begin
      Msg := 'Korábbi AccessMod telepítést találtam' +
        ' (verzió: ' + PreviousVersion + '). Ez frissítés lesz ' +
        '{#MyAppVersion} verzióra.' + #13#10#13#10 +
        'A beállításaid, a billentyűprofilod, a mentéseid és a ' +
        'naplóid megmaradnak. Frissítés előtt biztonsági másolat ' +
        'készül róluk a mod backup mappájába, így vissza tudsz állni ' +
        'az előző verzióra.' + #13#10#13#10 + 'Folytatod a frissítést?';
      if MsgBox(Msg, mbConfirmation, MB_YESNO) = IDNO then
        Result := False;
    end;
  end;
end;

{ --- Frissítés: korábbi telepítés, biztonsági mentés, megőrzés --- }

function ReadInstalledVersion(Dir: String): String;
var
  Lines: TArrayOfString;
  I: Integer;
  Line: String;
begin
  Result := '';
  if LoadStringsFromFile(Dir + '\accessmod_version.txt', Lines) then
  begin
    for I := 0 to GetArrayLength(Lines) - 1 do
    begin
      Line := Trim(Lines[I]);
      if Copy(Line, 1, 8) = 'version=' then
      begin
        Result := Trim(Copy(Line, 9, Length(Line)));
        Exit;
      end;
    end;
  end;
end;

function FindPreviousInstall(): String;
var
  P: String;
begin
  Result := '';
  { Az Inno Setup eltávolítási bejegyzése az előző telepítés helye és
    verziója. }
  if RegQueryStringValue(HKCU,
      'Software\Microsoft\Windows\CurrentVersion\Uninstall\{8F3A2C41-6B7D-4E5A-9C1F-ACCE550D0001}_is1',
      'InstallLocation', P) and (P <> '') then
    Result := NormalizePath(P)
  else if RegQueryStringValue(HKLM,
      'Software\Microsoft\Windows\CurrentVersion\Uninstall\{8F3A2C41-6B7D-4E5A-9C1F-ACCE550D0001}_is1',
      'InstallLocation', P) and (P <> '') then
    Result := NormalizePath(P);
  if (Result <> '') and not DirExists(Result) then
    Result := '';
  if Result = '' then
  begin
    { Telepítő nélküli (zip) korábbi telepítés a szokásos helyen. }
    P := GetDefaultModDir('');
    if FileExists(P + '\gameinfo.txt') then
      Result := P;
  end;
end;

function PreviousDisplayVersion(): String;
var
  P: String;
begin
  Result := '';
  if PreviousDir <> '' then
    Result := ReadInstalledVersion(PreviousDir);
  if Result = '' then
  begin
    if RegQueryStringValue(HKCU,
        'Software\Microsoft\Windows\CurrentVersion\Uninstall\{8F3A2C41-6B7D-4E5A-9C1F-ACCE550D0001}_is1',
        'DisplayVersion', P) then
      Result := P
    else if RegQueryStringValue(HKLM,
        'Software\Microsoft\Windows\CurrentVersion\Uninstall\{8F3A2C41-6B7D-4E5A-9C1F-ACCE550D0001}_is1',
        'DisplayVersion', P) then
      Result := P;
  end;
end;

{ Egyszerű verzióösszehasonlítás: -1, 0 vagy 1. }
function CompareVersions(A, B: String): Integer;
var
  PartsA, PartsB: TArrayOfString;
  I, VA, VB: Integer;
begin
  Result := 0;
  StringChangeEx(A, '-', '.', True);
  StringChangeEx(B, '-', '.', True);
  PartsA := StringSplit(A, ['.'], stExcludeEmpty);
  PartsB := StringSplit(B, ['.'], stExcludeEmpty);
  for I := 0 to 2 do
  begin
    VA := 0; VB := 0;
    if I < GetArrayLength(PartsA) then VA := StrToIntDef(PartsA[I], 0);
    if I < GetArrayLength(PartsB) then VB := StrToIntDef(PartsB[I], 0);
    if VA < VB then begin Result := -1; Exit; end;
    if VA > VB then begin Result := 1; Exit; end;
  end;
end;

function CopyTree(SrcDir, DstDir: String): Boolean;
var
  FindRec: TFindRec;
begin
  Result := True;
  if not DirExists(SrcDir) then
    Exit;
  if not ForceDirectories(DstDir) then
  begin
    Result := False;
    Exit;
  end;
  if FindFirst(SrcDir + '\*', FindRec) then
  begin
    try
      repeat
        if (FindRec.Name <> '.') and (FindRec.Name <> '..') then
        begin
          if (FindRec.Attributes and FILE_ATTRIBUTE_DIRECTORY) <> 0 then
          begin
            if not CopyTree(SrcDir + '\' + FindRec.Name,
                DstDir + '\' + FindRec.Name) then
              Result := False;
          end
          else if not FileCopy(SrcDir + '\' + FindRec.Name,
              DstDir + '\' + FindRec.Name, False) then
            Result := False;
        end;
      until not FindNext(FindRec);
    finally
      FindClose(FindRec);
    end;
  end;
end;

function BackupOneFile(Src, DstDir: String): Boolean;
begin
  Result := True;
  if FileExists(Src) then
  begin
    ForceDirectories(DstDir);
    Result := FileCopy(Src, DstDir + '\' + ExtractFileName(Src), False);
  end;
end;

{ Biztonsági másolat a felhasználói adatokról frissítés előtt.
  Visszatérési érték: a mentés mappája, vagy üres szöveg hiba esetén. }
function BackupUserData(AppDir: String): String;
var
  Stamp, OldVer, Dst: String;
  Ok: Boolean;
  FindRec: TFindRec;
  Info: TArrayOfString;
begin
  Result := '';
  OldVer := PreviousVersion;
  if OldVer = '' then
    OldVer := ReadInstalledVersion(AppDir);
  if OldVer = '' then
    OldVer := 'ismeretlen';
  Stamp := GetDateTimeString('yyyymmdd-hhnnss', '-', '-');
  Dst := AppDir + '\backup\pre-' + OldVer + '-' + Stamp;
  if not ForceDirectories(Dst) then
    Exit;
  Ok := True;
  { cfg: billentyűprofil, saját beállítások, motor config }
  if DirExists(AppDir + '\cfg') then
    if not CopyTree(AppDir + '\cfg', Dst + '\cfg') then Ok := False;
  { mentések }
  if DirExists(AppDir + '\save') then
    if not CopyTree(AppDir + '\save', Dst + '\save') then Ok := False;
  { naplók a mod gyökerében }
  if FindFirst(AppDir + '\*.log', FindRec) then
  begin
    try
      repeat
        if (FindRec.Attributes and FILE_ATTRIBUTE_DIRECTORY) = 0 then
          if not BackupOneFile(AppDir + '\' + FindRec.Name, Dst) then
            Ok := False;
      until not FindNext(FindRec);
    finally
      FindClose(FindRec);
    end;
  end;
  BackupOneFile(AppDir + '\accessmod_version.txt', Dst);
  SetArrayLength(Info, 4);
  Info[0] := 'AccessMod biztonsagi mentes frissites elott';
  Info[1] := 'Korabbi verzio: ' + OldVer;
  Info[2] := 'Uj verzio: {#MyAppVersion}';
  Info[3] := 'Visszaallas: futtasd a regi telepitot, vagy masold vissza ' +
    'ebbol a mappabol a cfg es save fajlokat a mod mappajaba.';
  SaveStringsToFile(Dst + '\MENTES_INFO.txt', Info, False);
  SetArrayLength(Info, 1);
  Info[0] := Dst;
  SaveStringsToFile(AppDir + '\backup\LAST_BACKUP.txt', Info, False);
  if Ok then
    Result := Dst;
end;


{ --- 0.12.1: zarolt fajl ellenorzese masolas elott --- }

{ CreateFileW: a meglevo fajlt irasra nyitjuk meg (OPEN_EXISTING,
  tartalom nem valtozik). Ha a futo jatek betoltotte a DLL-t, az
  iras megosztasi hiba miatt sikertelen: igy derul ki a zarolas
  meg azelott, hogy egyetlen fajlt is felulirnank. }
function CreateFileW(lpFileName: String; dwDesiredAccess: Cardinal;
  dwShareMode: Cardinal; lpSecurityAttributes: Integer;
  dwCreationDisposition: Cardinal; dwFlagsAndAttributes: Cardinal;
  hTemplateFile: Integer): Integer;
  external 'CreateFileW@kernel32.dll stdcall';
function CloseHandle(hObject: Integer): Boolean;
  external 'CloseHandle@kernel32.dll stdcall';

function IsFileLocked(Path: String): Boolean;
var
  H: Integer;
begin
  Result := False;
  if not FileExists(Path) then
    Exit;
  { GENERIC_WRITE = $40000000, FILE_SHARE_READ = 1, OPEN_EXISTING = 3 }
  H := CreateFileW(Path, $40000000, 1, 0, 3, 0, 0);
  if H = -1 then
    Result := True
  else
    CloseHandle(H);
end;

{ Ha barmelyik felulirando fajl zarolt/nem irhato, magyar hibauzenetet
  ad vissza; kulonben ures szoveget. A DLL-keszlet minden tagjat
  ellenorzi, hogy frissiteskor sosem maradjon kevert keszlet. }
function LockedFilesMessage(AppDir: String): String;
var
  Names: TArrayOfString;
  I: Integer;
  LockedList: String;
begin
  SetArrayLength(Names, 10);
  Names[0] := 'bin\client.dll';
  Names[1] := 'bin\server.dll';
  Names[2] := 'bin\Tolk.dll';
  Names[3] := 'bin\nvdaControllerClient32.dll';
  Names[4] := 'bin\SAAPI32.dll';
  Names[5] := 'bin\dolapi32.dll';
  Names[6] := 'gameinfo.txt';
  Names[7] := 'accessmod_version.txt';
  Names[8] := 'cfg\accessmod_audio.cfg';
  Names[9] := 'cfg\config.cfg';
  LockedList := '';
  for I := 0 to GetArrayLength(Names) - 1 do
    if IsFileLocked(AppDir + '\' + Names[I]) then
      LockedList := LockedList + #13#10 + '  - ' + Names[I];
  if LockedList = '' then
    Result := ''
  else
    Result := 'A telepítés nem indult el, mert a következő fájlok ' +
      'zároltak vagy nem írhatók (leggyakrabban azért, mert a játék ' +
      'még fut):' + LockedList + #13#10#13#10 +
      'Semmi nem változott: a jelenlegi AccessMod telepítésed ' +
      'érintetlen, nem maradt félkész vagy kevert DLL-készlet.' +
      #13#10#13#10 +
      'Zárd be teljesen a Half-Life 2 AccessMod játékot (ha nem ' +
      'látszik ablak, a Feladatkezelőben keresd a hl2.exe ' +
      'folyamatot, és fejezd be), várj néhány másodpercet, majd ' +
      'futtasd újra ezt a telepítőt. Újraindításra nincs szükség.';
end;

{ 0.12.1: a korabbi verzio (0.11.1) archivalt snd_* convarjai a
  cfg\config.cfg-ben maradtak, es a motor azokat indulaskor, meg a
  mod naplozasa elott ervenyesiti; a snd_mix_async 1 egyes gepeken
  indulasi kilepest okozhat. Ezeket a sorokat kivesszuk (a
  biztonsagi mentes mar elkeszult), a biztonsagos ertekeket az uj
  accessmod_audio.cfg allitja be ujra. Visszateresi ertek: a
  kivett sorok szama. }
function CleanArchivedAudioConvars(AppDir: String): Integer;
var
  Keys: TArrayOfString;
  Lines, Kept: TArrayOfString;
  I, K: Integer;
  Line, Lower, Key, NextChar: String;
  Drop: Boolean;
begin
  Result := 0;
  if not LoadStringsFromFile(AppDir + '\cfg\config.cfg', Lines) then
    Exit;
  SetArrayLength(Keys, 6);
  Keys[0] := 'snd_mix_async';
  Keys[1] := 'snd_noextraupdate';
  Keys[2] := 'snd_pitchquality';
  Keys[3] := 'snd_async_minsize';
  Keys[4] := 'snd_async_fullyasync';
  Keys[5] := 'snd_mixahead';
  SetArrayLength(Kept, 0);
  for I := 0 to GetArrayLength(Lines) - 1 do
  begin
    Line := Lines[I];
    Lower := Lowercase(Trim(Line));
    Drop := False;
    for K := 0 to GetArrayLength(Keys) - 1 do
    begin
      Key := Keys[K];
      if Copy(Lower, 1, Length(Key)) = Key then
      begin
        NextChar := Copy(Lower, Length(Key) + 1, 1);
        if (NextChar = '') or (NextChar = ' ') or
           (NextChar = #9) or (NextChar = '"') then
          Drop := True;
      end;
    end;
    if Drop then
      Result := Result + 1
    else
    begin
      SetArrayLength(Kept, GetArrayLength(Kept) + 1);
      Kept[GetArrayLength(Kept) - 1] := Line;
    end;
  end;
  if Result > 0 then
    SaveStringsToFile(AppDir + '\cfg\config.cfg', Kept, False);
end;

{ Telepítés előtt: ha a célmappában korábbi AccessMod van, biztonsági
  másolat készül. Hiba esetén a telepítés nem indul el, hogy a
  beállítások és mentések ne vesszenek el. }
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  AppDir: String;
begin
  Result := '';
  AppDir := WizardDirValue;
  BackupDir := '';
  AudioLinesRemoved := 0;
  { 0.12.1: eloszor a zarolas-ellenorzes, meg a biztonsagi mentes
    elott, hogy zarolt DLL eseten tenyleg semmi ne valtozzon. }
  Result := LockedFilesMessage(AppDir);
  if Result <> '' then
    Exit;
  if FileExists(AppDir + '\gameinfo.txt') or
     FileExists(AppDir + '\accessmod_version.txt') then
  begin
    BackupDir := BackupUserData(AppDir);
    if BackupDir = '' then
      Result := 'A frissítés előtti biztonsági mentés nem sikerült ' +
        '(nem írható a mod mappa: ' + AppDir + '). A telepítés nem ' +
        'indult el, a meglévő beállításaid és mentéseid érintetlenek. ' +
        'Ellenőrizd a mappa írhatóságát, majd futtasd újra a telepítőt.'
    else
    begin
      Log('AccessMod frissítés: biztonsági mentés készült: ' + BackupDir);
      { 0.12.1: archivalt snd_* sorok kivetele a config.cfg-bol,
        a biztonsagi mentes elkeszulte utan. }
      AudioLinesRemoved := CleanArchivedAudioConvars(AppDir);
      Log('AccessMod: config.cfg-bol kivett archivalt hangbeallitasok: ' +
        IntToStr(AudioLinesRemoved));
    end;
  end;
end;

{ Telepítés után: ha bármely felhasználói fájl mégis hiányozna,
  a biztonsági mentésből pótoljuk. A mentés maga megmarad
  visszaálláshoz. }

{ 0.11.0: telepitesi diagnosztika NVDA-val felolvashato txt-be.
  Ha a jatek log nelkul lep ki, ez a fajl mutatja, hova telepult a mod,
  megvannak-e a DLL-ek, mekkorak es mi az MD5-uk, es honnan indulna. }
procedure WriteInstallDiagnostic(AppDir: String);
var
  Lines: TArrayOfString;
  Names: TArrayOfString;
  I: Integer;
  Size: Int64;
  Full: String;
begin
  SetArrayLength(Names, 8);
  Names[0] := 'accessmod_version.txt';
  Names[1] := 'gameinfo.txt';
  Names[2] := 'bin\client.dll';
  Names[3] := 'bin\server.dll';
  Names[4] := 'bin\Tolk.dll';
  Names[5] := 'bin\nvdaControllerClient32.dll';
  Names[6] := 'bin\SAAPI32.dll';
  Names[7] := 'bin\dolapi32.dll';
  SetArrayLength(Lines, 0);
  SetArrayLength(Lines, GetArrayLength(Lines) + 1);
  Lines[GetArrayLength(Lines) - 1] := 'AccessMod telepitesi ellenorzes';
  SetArrayLength(Lines, GetArrayLength(Lines) + 1);
  Lines[GetArrayLength(Lines) - 1] := 'Datum: ' + GetDateTimeString('yyyy-mm-dd hh:nn:ss', '-', ':');
  SetArrayLength(Lines, GetArrayLength(Lines) + 1);
  Lines[GetArrayLength(Lines) - 1] := 'Telepito verzio: {#MyAppVersion}';
  SetArrayLength(Lines, GetArrayLength(Lines) + 1);
  Lines[GetArrayLength(Lines) - 1] := 'Mod mappa: ' + AppDir;
  SetArrayLength(Lines, GetArrayLength(Lines) + 1);
  Lines[GetArrayLength(Lines) - 1] := 'SDK Base exe: ' + GetSdkBaseExe('');
  SetArrayLength(Lines, GetArrayLength(Lines) + 1);
  Lines[GetArrayLength(Lines) - 1] := 'Parancsikon cel: ' + GetSdkBaseExe('') + ' -game "' + AppDir + '"';
  for I := 0 to GetArrayLength(Names) - 1 do
  begin
    Full := AppDir + '\' + Names[I];
    SetArrayLength(Lines, GetArrayLength(Lines) + 1);
    if FileExists(Full) and FileSize64(Full, Size) then
      Lines[GetArrayLength(Lines) - 1] := Names[I] + ': megvan, ' +
        Format('%d', [Size]) + ' bajt, MD5=' + GetMD5OfFile(Full)
    else
      Lines[GetArrayLength(Lines) - 1] := Names[I] + ': HIANYZIK';
  end;
  SetArrayLength(Lines, GetArrayLength(Lines) + 1);
  Lines[GetArrayLength(Lines) - 1] :=
    'Megjegyzes: 0.12.1 ota a telepito zarolt DLL eseten nem telepit ' +
    'reszlegesen, es ujrainditas utani csere sincs: a DLL-keszlet egyben ' +
    'frissul. Config.cfg-bol kivett archivalt hangbeallitasok szama: ' +
    IntToStr(AudioLinesRemoved) + '.';
  SaveStringsToFile(AppDir + '\accessmod_telepites_ellenorzes.txt', Lines, False);
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  AppDir: String;
begin
  if (CurStep = ssPostInstall) and (BackupDir <> '') then
  begin
    AppDir := ExpandConstant('{app}');
    if not FileExists(AppDir + '\cfg\accessmod_keys.cfg') then
      BackupOneFile(BackupDir + '\cfg\accessmod_keys.cfg', AppDir + '\cfg');
    if not FileExists(AppDir + '\cfg\accessmod.cfg') then
      BackupOneFile(BackupDir + '\cfg\accessmod.cfg', AppDir + '\cfg');
    if not DirExists(AppDir + '\save') and DirExists(BackupDir + '\save') then
      CopyTree(BackupDir + '\save', AppDir + '\save');
    Log('AccessMod frissítés kész. Biztonsági mentés: ' + BackupDir);
  end;
  if CurStep = ssPostInstall then
  begin
    AppDir := ExpandConstant('{app}');
    WriteInstallDiagnostic(AppDir);
    { 0.11.0: kulcsfajlok ellenorzese telepites utan. }
    if (not FileExists(AppDir + '\bin\client.dll')) or
       (not FileExists(AppDir + '\bin\server.dll')) or
       (not FileExists(AppDir + '\bin\Tolk.dll')) or
       (not FileExists(AppDir + '\gameinfo.txt')) then
      MsgBox('Figyelem: a telepítés után hiányzik egy kulcsfájl ' +
        '(bin\client.dll, bin\server.dll, bin\Tolk.dll vagy ' +
        'gameinfo.txt) a mod mappájából: ' + AppDir + #13#10#13#10 +
        'Zárd be a játékot, majd futtasd újra ezt a telepítőt. ' +
        'Ha a hiba megmarad, jelezd vissza a telepítő verziójával.',
        mbError, MB_OK)
    else
      Log('AccessMod telepites ellenorizve: client.dll, server.dll, Tolk.dll, gameinfo.txt megvan.');
  end;
end;
