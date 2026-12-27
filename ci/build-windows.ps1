# Half-Life 2 AccessMod (HL2 + Episode One + Episode Two) - Windows build (helyi és CI közös szkript)
#
# Mit csinál:
#   1. Letölti a rögzített Source SDK 2013 és Tolk commitot (ha még nincs meg).
#   2. Alkalmazza a src/patches módosításait, bemásolja az AccessMod forrást.
#   3. VPC-vel episodic projekteket generál, MSBuilddel Release/Win32 fordít.
#   4. Forrásból fordítja a Tolk x86 DLL-t (JNI nélkül), másolja a kliens
#      DLL-eket és a licencszövegeket a mod/bin mappába.
#   5. Hordozható zipet készít (tools/package.py), és ha van Inno Setup,
#      akadálymentes telepítőt is fordít (installer/accessmod.iss).
#
# Előfeltétel helyi futtatáshoz: Visual Studio 2022 (MSVC v143 x86/x64
# build tools, Windows 10/11 SDK), Git, Python 3. A GitHub Actions
# workflow (.github/workflows/build.yml) ugyanezt futtatja windows-latesten.
#
# FIGYELEM: ez a szkript a fejlesztői környezetben (Linux, GitHub-hozzáférés
# nélkül) nem futott le; első CI-futáskor a napló alapján javítandó, ha kell.

param(
    [string]$Version = "0.12.1",
    [string]$WorkDir = "$PSScriptRoot\..\build-work"
)

$ErrorActionPreference = "Stop"
# A git/MSBuild a haladást és figyelmeztetéseket stderr-re írja; pwsh-ben
# ez natív parancshibaként elszállhat, ezért kikapcsoljuk: a kilépési
# kódot minden lépésben magunk ellenőrizzük.
$PSNativeCommandUseErrorActionPreference = $false
# Hiba esetén GitHub-annotációként is kiírjuk az okot, így a futás
# oldalán hitelesítés nélkül is látható, melyik lépés szállt el
# (a teljes napló csak bejelentkezve érhető el).
trap {
    $msg = $_.Exception.Message -replace "`r?`n", "%0A"
    Write-Host "::error title=AccessMod build hiba::$msg"
    exit 1
}
$Root = (Resolve-Path "$PSScriptRoot\..").Path
if (-not [System.IO.Path]::IsPathRooted($WorkDir)) {
    $WorkDir = Join-Path $Root $WorkDir
}
$WorkDir = [System.IO.Path]::GetFullPath($WorkDir)
# A singleplayer ág kell: a master a multiplayer/TF2 kód és alapból
# win64 projekteket generál, miközben a Source SDK Base 2013
# Singleplayer motor Win32 DLL-eket tölt be.
$SdkCommit = "77567eb4bce8d7b6b7f73e929fcde3a331c0216e"
$TolkCommit = "e5149f0cb6ef9b941673017e0e7b7c409e485fbe"
$SdkDir = Join-Path $WorkDir "source-sdk-2013"
$TolkDir = Join-Path $WorkDir "tolk"

function Invoke-Step($Name, [scriptblock]$Body) {
    Write-Host "`n=== $Name ===" -ForegroundColor Cyan
    $global:LASTEXITCODE = 0
    & $Body
    if ($LASTEXITCODE -ne 0) { throw "$Name sikertelen (exit $LASTEXITCODE)" }
}

# Verziókonzisztencia: a csomag/telepítő verziója nem térhet el a kódba
# fordított ACCESSMOD_VERSION-tól (a mod ezt mondja be induláskor).
$versionHeader = Get-Content "$Root\src\accessmod\shared\version.h" -Raw
if ($versionHeader -match '#define\s+ACCESSMOD_VERSION\s+"([^"]+)"') {
    if ($Matches[1] -ne $Version) {
        throw "Verzióeltérés: a build $Version, de a kód ACCESSMOD_VERSION értéke $($Matches[1])."
    }
} else {
    throw "Nem található ACCESSMOD_VERSION a src\accessmod\shared\version.h fájlban."
}

New-Item -ItemType Directory -Force $WorkDir | Out-Null

# --- 1. SDK és Tolk letöltése rögzített commitra ---------------------------
if (-not (Test-Path "$SdkDir\.git")) {
    Invoke-Step "Source SDK 2013 klónozás" {
        git clone https://github.com/ValveSoftware/source-sdk-2013 $SdkDir
    }
}
Invoke-Step "SDK commit rögzítése: $SdkCommit" {
    git -C $SdkDir fetch --quiet origin
    if ($LASTEXITCODE -ne 0) { throw "SDK fetch sikertelen (exit $LASTEXITCODE)" }
    # Előbb visszaállítjuk a tiszta fát (előző futás patch-e/forrásmásolata),
    # csak utána váltunk commitot: fordított sorrendben a checkout a helyi
    # módosítások miatt elakadhatna.
    git -C $SdkDir checkout --quiet -- .
    if ($LASTEXITCODE -ne 0) { throw "SDK fa visszaállítása sikertelen (exit $LASTEXITCODE)" }
    git -C $SdkDir clean -fdq src/game/client/accessmod src/game/server/accessmod `
        src/game/client/shared src/game/server/shared
    if ($LASTEXITCODE -ne 0) { throw "SDK takarítás sikertelen (exit $LASTEXITCODE)" }
    git -C $SdkDir checkout --quiet $SdkCommit
}

if (-not (Test-Path "$TolkDir\.git")) {
    Invoke-Step "Tolk klónozás" { git clone https://github.com/dkager/tolk $TolkDir }
}
Invoke-Step "Tolk commit rögzítése: $TolkCommit" {
    git -C $TolkDir fetch --quiet origin
    if ($LASTEXITCODE -ne 0) { throw "Tolk fetch sikertelen (exit $LASTEXITCODE)" }
    git -C $TolkDir checkout --quiet -- .
    if ($LASTEXITCODE -ne 0) { throw "Tolk fa visszaállítása sikertelen (exit $LASTEXITCODE)" }
    git -C $TolkDir checkout --quiet $TolkCommit
}

# --- 2. Patch és forrásmásolás ---------------------------------------------
Invoke-Step "SDK patch alkalmazása" {
    $patchLog = Join-Path $env:TEMP "accessmod-sdk-patch.log"
    cmd /c "git -C `"$SdkDir`" apply --check --verbose `"$Root\src\patches\0001-accessmod-hooks.patch`" > `"$patchLog`" 2>&1"
    if (Test-Path $patchLog) { Get-Content $patchLog | Write-Host }
    if ($LASTEXITCODE -ne 0) {
        if (Test-Path $patchLog) {
            $lines = @(Get-Content $patchLog -Tail 80)
            $errs = (($lines -join "%0A") -replace "%", "%25" -replace "`r", "") -replace "%250A", "%0A"
            Write-Host "::error title=SDK patch hiba::$errs"
        }
        throw "SDK patch ellenőrzése sikertelen (exit $LASTEXITCODE)"
    }
    git -C $SdkDir apply "$Root\src\patches\0001-accessmod-hooks.patch"
}

# Az include-ok (../shared/...) miatt a shared fejlécek mindkét oldalra kerülnek:
#   game/client/accessmod/*.cpp -> ../shared = game/client/shared
#   game/server/accessmod/*.cpp -> ../shared = game/server/shared
$copyMap = @(
    @{ From = "$Root\src\accessmod\client"; To = "$SdkDir\src\game\client\accessmod" },
    @{ From = "$Root\src\accessmod\server"; To = "$SdkDir\src\game\server\accessmod" },
    @{ From = "$Root\src\accessmod\shared"; To = "$SdkDir\src\game\client\shared" },
    @{ From = "$Root\src\accessmod\shared"; To = "$SdkDir\src\game\server\shared" }
)
foreach ($m in $copyMap) {
    New-Item -ItemType Directory -Force $m.To | Out-Null
    Copy-Item "$($m.From)\*" $m.To -Force
}
Write-Host "AccessMod forrás bemásolva az SDK-ba."

# VS2022 kompatibilitás: a régi SDK typeinfo.h-t include-ol, ami modern
# MSVC-ben már nincs (helyette <typeinfo>).
Get-ChildItem "$SdkDir\src" -Recurse -Include *.h, *.cpp, *.hpp |
    Select-String -Pattern 'typeinfo\.h' -List |
    ForEach-Object {
        (Get-Content $_.Path -Raw) -replace '#include\s*[<"]typeinfo\.h[>"]', '#include <typeinfo>' |
            Set-Content $_.Path -NoNewline
        Write-Host "typeinfo.h javítva: $($_.Path)"
    }

# VS2022 kompatibilitás: az OVERRIDE makró override-ként hibát ad olyan
# destruktoroknál, amelyek bázisa nem virtuális (C2282). Üresre állítjuk.
$platformH = "$SdkDir\src\public\tier0\platform.h"
if (Test-Path $platformH) {
    (Get-Content $platformH -Raw) -replace '#define OVERRIDE override', '#define OVERRIDE' |
        Set-Content $platformH -NoNewline
    Write-Host "OVERRIDE makró semlegesítve: $platformH"
}

# A Panel privát virtuális bázisa miatt a leszármazottak implicit
# destruktora deleted lesz újabb fordítóknál (C4624/C2282).
$panelH = "$SdkDir\src\public\vgui_controls\Panel.h"
if (Test-Path $panelH) {
    (Get-Content $panelH -Raw) `
        -replace 'virtual\s+private\s+IForceVirtualInheritancePanel', 'virtual public IForceVirtualInheritancePanel' `
        -replace 'private\s+virtual\s+IForceVirtualInheritancePanel', 'public virtual IForceVirtualInheritancePanel' `
        -replace 'virtual\s+IForceVirtualInheritancePanel', 'virtual public IForceVirtualInheritancePanel' |
        Set-Content $panelH -NoNewline
    Write-Host "Panel virtuális bázis javítva: $panelH"
    $panelLine = (Select-String -Path $panelH -Pattern 'class Panel' | Select-Object -First 1).Line
    Write-Host "::warning title=Panel deklaráció::$panelLine"
}

# memoverride.cpp: új CRT-ben az _CRTNOALIAS/_CRTRESTRICT makrók
# szintaxishibát adnak; üresre állítjuk az ALLOC_CALL/FREE_CALL-t.
$memOverride = "$SdkDir\src\public\tier0\memoverride.cpp"
# A singleplayer ág memoverride.cpp-je régi CRT-hez készült; a master
# ág verziója kezeli az új CRT-t (_MSC_VER >= 1900 ágak).
Invoke-WebRequest -Uri "https://raw.githubusercontent.com/ValveSoftware/source-sdk-2013/master/src/public/tier0/memoverride.cpp" -OutFile $memOverride
Write-Host "memoverride.cpp master verzióra cserélve"

# pointeroverride.asm custom build: a $(VC_ExecutablePath_x64_x86)
# makró VS2022-ben üres; ml.exe a PATH-ból hívandó.
# pointeroverride.asm custom build: a $(VC_ExecutablePath_x64_x86)
# makró VS2022-ben üres; az ml.exe teljes útvonalát írjuk be.
$mlExe = Get-ChildItem "${env:ProgramFiles}\Microsoft Visual Studio" -Recurse -Filter ml.exe -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -match 'Hostx86\\x86' } | Select-Object -First 1 -ExpandProperty FullName
if (-not $mlExe) { throw "ml.exe nem található" }
Write-Host "ml.exe: $mlExe"
Get-ChildItem "$SdkDir\src\vpc_scripts\*.vpc" | ForEach-Object {
    (Get-Content $_.FullName -Raw).Replace('$(VC_ExecutablePath_x64_x86)\ml.exe', $mlExe) |
        Set-Content $_.FullName -NoNewline
}
# A custom build lépés nem fut le; előre lefordítjuk az obj-t.
foreach ($dir in @("game\client", "game\server")) {
    $intDir = "$SdkDir\src\$dir\Release_mod_episodic"
    New-Item -ItemType Directory -Force $intDir | Out-Null
    & $mlExe /safeseh /c /Cp /Fo"$intDir\pointeroverride.obj" "$SdkDir\src\public\tier0\pointeroverride.asm"
    if ($LASTEXITCODE -ne 0) { throw "pointeroverride.asm fordítása sikertelen ($dir)" }
}

# --- 3. VPC projektgenerálás + MSBuild --------------------------------------
if ($env:GITHUB_ACTIONS -eq "true") {
    # A régi VPC a solution írásához VS2010-es registrykulcsot keres;
    # VS2022-es CI gépen ez hiányzik (ValveSoftware/source-sdk-2013#72).
    foreach ($key in @(
        "HKLM\SOFTWARE\WOW6432Node\Microsoft\VisualStudio\10.0\VC\Projects\{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}",
        "HKLM\SOFTWARE\WOW6432Node\Microsoft\VisualStudio\10.0\Projects\{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}"
    )) {
        reg add $key /v DefaultProjectExtension /t REG_SZ /d vcproj /f | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "VPC registry-javítás sikertelen: $key" }
    }
}
# VS2022 engedélyezése a VPC-ben (Mapbase CI alapján).
$toolsetsVpc = "$SdkDir\src\vpc_scripts\newer_vs_toolsets.vpc"
if (Test-Path $toolsetsVpc) {
    (Get-Content $toolsetsVpc -Raw) -replace '(\$Conditional\s+VS2022\s+)"[^"]*"', '$1"1"' |
        Set-Content $toolsetsVpc -NoNewline
    Write-Host "VS2022 engedélyezve: $toolsetsVpc"
} else {
    Write-Host "::warning title=Toolsets fájl hiányzik::$toolsetsVpc nem található"
    $vpcScripts = Get-ChildItem "$SdkDir\src\vpc_scripts" -ErrorAction SilentlyContinue |
        ForEach-Object { $_.Name }
    Write-Host "vpc_scripts tartalma: $($vpcScripts -join ', ')"
}

Invoke-Step "VPC: episodic projektek generálása" {
    Push-Location "$SdkDir\src"
    try {
        $vpcLog = Join-Path $env:TEMP "accessmod-vpc.log"
        cmd /c ".\devtools\bin\vpc.exe /hl2 /episodic /define:SOURCESDK +game /mksln games.sln > `"$vpcLog`" 2>&1"
        if (Test-Path $vpcLog) { Get-Content $vpcLog | Write-Host }
        if ($LASTEXITCODE -ne 0 -and (Test-Path $vpcLog)) {
            $lines = @(Get-Content $vpcLog -Tail 80)
            $errs = (($lines -join "%0A") -replace "%", "%25" -replace "`r", "") -replace "%250A", "%0A"
            Write-Host "::error title=VPC hiba::$errs"
        }
    } finally { Pop-Location }
}

# VS2022 kompatibilitás: régi kód figyelmeztetései ne legyenek hibák.
# A /WX a generált projektben van, MSBuild property nem írja felül.
Get-ChildItem "$SdkDir\src" -Recurse -Filter *.vcxproj | ForEach-Object {
    $text = Get-Content $_.FullName -Raw
    $new = $text -replace '<TreatWarningAsError>true</TreatWarningAsError>', '<TreatWarningAsError>false</TreatWarningAsError>'
    $new = $new -replace '<ConformanceMode>true</ConformanceMode>', '<ConformanceMode>false</ConformanceMode>'
    # Kikapcsolt kivételkezelés mellett a destruktorok deleteddé válnak (C4624/C2282).
    $new = $new -replace '<ExceptionHandling>false</ExceptionHandling>', '<ExceptionHandling>Sync</ExceptionHandling>'
    # Release konfigurációban hiányozhat az elem: minden ClCompile-ba betesszük.
    $new = $new -replace '</ClCompile>', '<ExceptionHandling>Sync</ExceptionHandling></ClCompile>'
    $new = $new -replace '_HAS_EXCEPTIONS=0;?', ''
    $new = $new -replace '/WX(?![-\w])', '/WX-'
    $new = $new -replace '/std:c\+\+\w+', ''
    # Régi kód: C++14 szabvány (újabb szinten C2282 stb. hibák jönnek).
    if ($new -match '<LanguageStandard>') {
        $new = $new -replace '<LanguageStandard>[^<]*</LanguageStandard>', '<LanguageStandard>stdcpp14</LanguageStandard>'
    } else {
        $new = $new -replace '</ClCompile>', '<LanguageStandard>stdcpp14</LanguageStandard></ClCompile>'
    }
    # Destruktor kivételspecifikáció (C2282) régi kódnál.
    if ($new -match '<AdditionalOptions>') {
        $new = $new -replace '<AdditionalOptions>', '<AdditionalOptions>/permissive /Zc:implicitNoexcept- '
    } else {
        $new = $new -replace '</ClCompile>', '<AdditionalOptions>/permissive /Zc:implicitNoexcept-</AdditionalOptions></ClCompile>'
    }
    # Új CRT: legacy stdio szimbólumok + hypot ütközés feloldása.
    $new = $new -replace '</Link>', '<AdditionalDependencies>legacy_stdio_definitions.lib;legacy_stdio_wide_specifiers.lib;%(AdditionalDependencies)</AdditionalDependencies><AdditionalOptions>/FORCE:MULTIPLE %(AdditionalOptions)</AdditionalOptions></Link>'
    if ($new -ne $text) {
        Set-Content $_.FullName $new -NoNewline
        Write-Host "WX kikapcsolva: $($_.FullName)"
    }
}

$msbuild = (Get-Command msbuild -ErrorAction SilentlyContinue).Source
if (-not $msbuild) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vsPath = & $vswhere -latest -property installationPath
    $msbuild = Join-Path $vsPath "MSBuild\Current\Bin\MSBuild.exe"
}
Write-Host "MSBuild: $msbuild"
if (-not (Test-Path $msbuild)) { throw "MSBuild nem található: $msbuild" }
$projList = Get-ChildItem "$SdkDir\src\game" -Recurse -Filter "*.vcxproj" -ErrorAction SilentlyContinue |
    ForEach-Object { $_.FullName.Substring($SdkDir.Length + 1) }
Write-Host "Generált projektek:`n$($projList -join "`n")"
if (-not (Test-Path "$SdkDir\src\game\client\client_episodic.vcxproj")) {
    $diag = ($projList -join "%0A")
    Write-Host "::error title=Projektfájl hiányzik::client_episodic.vcxproj nem található. Generált projektek:%0A$diag"
    throw "client_episodic.vcxproj nem található a VPC generálás után."
}

$clientProjText = Get-Content "$SdkDir\src\game\client\client_episodic.vcxproj" -Raw
$optLines = @($clientProjText -split "`n" |
    Where-Object { $_ -match 'AdditionalOptions|LanguageStandard|ConformanceMode|PlatformToolset|ExceptionHandling|RuntimeLibrary|PreprocessorDefinitions' } |
    ForEach-Object { $_.Trim() } | Select-Object -Unique -First 20)
$optDiag = ($optLines -join "%0A") -replace "%", "%25" -replace "`r", ""
$optDiag = $optDiag -replace "%250A", "%0A"
Write-Host "::warning title=Kliensprojekt kapcsolók::$optDiag"

$winSdk = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\Include" -Directory -ErrorAction SilentlyContinue |
    Sort-Object Name -Descending | Select-Object -First 1 -ExpandProperty Name
if (-not $winSdk) { $winSdk = "10.0" }
Write-Host "Windows SDK: $winSdk"

foreach ($proj in @("game\client\client_episodic.vcxproj", "game\server\server_episodic.vcxproj")) {
    Invoke-Step "MSBuild: $proj (Release, Win32)" {
        $logBase = Join-Path $env:TEMP ("accessmod-msbuild-" + [System.IO.Path]::GetFileNameWithoutExtension($proj))
        $errLog = "$logBase-errors.log"
        $fullLog = "$logBase-full.log"
        $consoleLog = "$logBase-console.log"
        cmd /c "`"$msbuild`" `"$SdkDir\src\$proj`" /p:Configuration=Release /p:Platform=Win32 /p:PlatformToolset=v143 /p:WindowsTargetPlatformVersion=$winSdk /p:TreatWarningAsError=false /m /v:minimal `"/flp:errorsonly;logfile=$errLog`" `"/flp1:logfile=$fullLog;verbosity=normal`" > `"$consoleLog`" 2>&1"
        if (Test-Path $consoleLog) { Get-Content $consoleLog | Write-Host }
        if ($LASTEXITCODE -ne 0) {
            $lines = @()
            if (Test-Path $fullLog) {
                # Egyedi hibák + a hozzájuk tartozó C4624 (deleted destructor) okok.
                $lines = @(Select-String -Path $fullLog -Pattern "error C|warning C4624|note:" |
                    ForEach-Object { $_.Line.Trim() } | Select-Object -Unique -First 60)
            }
            if ($lines.Count -eq 0 -and (Test-Path $errLog)) { $lines += Get-Content $errLog -TotalCount 80 }
            if ($lines.Count -eq 0 -and (Test-Path $fullLog)) {
                $lines = @(Select-String -Path $fullLog -Pattern "error|Error|ERROR|fatal" |
                    Select-Object -First 80 | ForEach-Object { $_.Line })
            }
            if ($lines.Count -eq 0 -and (Test-Path $fullLog)) {
                $lines = @(Get-Content $fullLog -Tail 60)
            }
            if ($lines.Count -eq 0 -and (Test-Path $consoleLog)) {
                $lines = @(Get-Content $consoleLog -Tail 60)
            }
            if ($lines.Count -gt 0) {
                $errs = ($lines -join "%0A") -replace "%", "%25" -replace "`r", ""
                # A %0A sorelválasztókat visszaállítjuk a %-escape után:
                $errs = $errs -replace "%250A", "%0A"
                Write-Host "::error title=MSBuild hibák ($proj)::$errs"
            } else {
                Write-Host "::error title=MSBuild hibák ($proj)::Nincs naplófájl (errLog=$errLog fullLog=$fullLog)"
            }
        }
    }
}

$binDir = "$Root\mod\bin"
New-Item -ItemType Directory -Force $binDir | Out-Null
foreach ($dll in @("client.dll", "server.dll")) {
    # A VPC kimenete: game\mod_episodic\bin (GAMENAME=mod_episodic,
    # SOURCESDK define-nal). Ezt preferáljuk; a keresés csak tartalék,
    # hogy ne egy régi, másik projektből származó DLL kerüljön a csomagba.
    $expected = "$SdkDir\game\mod_episodic\bin\$dll"
    if (Test-Path $expected) {
        Copy-Item $expected "$binDir\$dll" -Force
        Write-Host "$dll <= $expected"
        continue
    }
    $found = Get-ChildItem $SdkDir -Recurse -Filter $dll -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -match "mod_episodic|Release" } |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if (-not $found) { throw "Nem található a fordított $dll az SDK mappában." }
    Copy-Item $found.FullName "$binDir\$dll" -Force
    Write-Warning "$dll a várt hely ($expected) helyett innen került elő: $($found.FullName)"
}

# --- 4. Tolk x86 fordítása forrásból (JNI nélkül) ---------------------------
# A Tolk eredeti Makefile-ja JNI-t is fordít (Java fejlécek kellenének).
# Mi csak a natív DLL-t építjük: ugyanazok a források, TolkJNI.cpp nélkül,
# _WITH_JNI define nélkül. A DLL-t külön fájlként, licencszövegekkel
# szállítjuk (LGPLv3), a forrás elérhetőségét a README rögzíti.
$vcvars = $null
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (Test-Path $vswhere) {
    $vsPath = & $vswhere -latest -property installationPath
    $vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars32.bat"
}
Invoke-Step "Tolk.dll fordítása (x86, JNI nélkül)" {
    Push-Location "$TolkDir\src"
    try {
        $sources = "Tolk.cpp ScreenReaderDriverJAWS.cpp ScreenReaderDriverNVDA.cpp " +
            "ScreenReaderDriverSA.cpp ScreenReaderDriverSNova.cpp ScreenReaderDriverWE.cpp " +
            "ScreenReaderDriverZT.cpp ScreenReaderDriverSAPI.cpp fsapi.c wineyes.c zt.c"
        # /link /MACHINE:X86: ha véletlenül x64 cl futna, a linkelés
        # hibázik, nem készül csendben rossz architektúrájú Tolk.dll.
        $cl = "cl /nologo /O2 /EHsc /LD /W3 /D_EXPORTING /DUNICODE /D_UNICODE " +
              "/Fe:`"$binDir\Tolk.dll`" $sources User32.lib Ole32.lib OleAut32.lib " +
              "/link /MACHINE:X86"
        if ($vcvars -and (Test-Path $vcvars)) {
            cmd /c "`"$vcvars`" >nul && $cl"
        } else {
            cmd /c $cl
        }
    } finally { Pop-Location }
}
foreach ($dll in @("nvdaControllerClient32.dll", "SAAPI32.dll", "dolapi32.dll")) {
    Copy-Item "$TolkDir\libs\x86\$dll" "$binDir\$dll" -Force
}
Copy-Item "$TolkDir\LICENSE.txt" "$binDir\LICENSE-Tolk.txt" -Force
Copy-Item "$TolkDir\LICENSE-NVDA.txt" "$binDir\LICENSE-NVDA.txt" -Force
Write-Host "Tolk DLL-ek és licencek a mod/bin mappában."

# --- 5. Csomagolás: hordozható zip + telepítő -------------------------------
Invoke-Step "Hordozható zip csomagolása" {
    python "$Root\tools\package.py" --version $Version --require-binaries
}

# A telepítő a kicsomagolt modmappából dolgozik:
$stage = "$Root\dist\package\hl2_accessmod"
if (Test-Path "$Root\dist\package") { Remove-Item "$Root\dist\package" -Recurse -Force }
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item "$Root\mod\*" $stage -Recurse -Force
Remove-Item "$stage\bin\README.txt" -ErrorAction SilentlyContinue
# Felhasználói adatok nem kerülhetnek a telepítőbe (frissítéskor a
# telepítő megőrzi őket, lásd installer/accessmod.iss):
foreach ($userFile in @("cfg\accessmod_keys.cfg", "cfg\config.cfg",
        "cfg\accessmod_latest_version.txt")) {
    Remove-Item "$stage\$userFile" -ErrorAction SilentlyContinue
}
foreach ($userDir in @("save", "backup")) {
    Remove-Item "$stage\$userDir" -Recurse -Force -ErrorAction SilentlyContinue
}
Get-ChildItem $stage -Recurse -Filter "*.log" -ErrorAction SilentlyContinue |
    Remove-Item -Force -ErrorAction SilentlyContinue
# A telepített verzió fájlja a build verziószámával:
@"
# Half-Life 2 AccessMod - telepitett verzio.
# A telepito frissiteskor ebbol olvassa ki a korabbi verzioszamot.
# Ne szerkeszd kezzel.
version=$Version
"@ | Set-Content "$stage\accessmod_version.txt" -Encoding ASCII
Copy-Item "$Root\README.md" "$Root\dist\package\README.md" -Force

$iscc = (Get-Command iscc -ErrorAction SilentlyContinue).Source
if (-not $iscc) {
    foreach ($candidate in @("${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe",
                             "$env:ProgramFiles\Inno Setup 6\ISCC.exe")) {
        if (Test-Path $candidate) { $iscc = $candidate; break }
    }
}
if ($iscc) {
    $isccLog = "$Root\dist\iscc.log"
    $isccOut = & $iscc "/DMyAppVersion=$Version" "$Root\installer\accessmod.iss" 2>&1
    $isccOut | Set-Content $isccLog
    $isccOut | ForEach-Object { Write-Host $_ }
    if ($LASTEXITCODE -ne 0) {
        $tail = ($isccOut | Select-Object -Last 30) -join "%0A"
        Write-Host "::error title=Inno Setup hiba::$tail"
        throw "Inno Setup telepítő fordítása sikertelen (exit $LASTEXITCODE)"
    }
} elseif ($env:GITHUB_ACTIONS -eq "true") {
    # CI-ben a telepítő kötelező eredmény: csendes kihagyás helyett hiba,
    # hogy ne csak zip készüljön artifactként.
    throw "Inno Setup (ISCC.exe) nem található a CI környezetben: telepítő nem készült."
} else {
    Write-Warning "Inno Setup (ISCC.exe) nem található: telepítő nem készült, csak a hordozható zip."
}

Write-Host "`nBuild kész. Eredmények: $Root\dist" -ForegroundColor Green
Get-ChildItem "$Root\dist" -File | ForEach-Object { Write-Host " - $($_.Name) ($($_.Length) bájt)" }
