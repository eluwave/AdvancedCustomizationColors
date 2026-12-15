[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $Ue4ssSource,
    [Parameter(Mandatory)] [string] $Ue4ssDll,

    [string] $ImGuiSource,
    [string] $FmtSource,
    [string] $TextEditSource,
    [switch] $Protected,
    [string] $ZydisSource
)

$ErrorActionPreference = 'Stop'
$source = (Resolve-Path -LiteralPath $Ue4ssSource).Path
$loader = (Resolve-Path -LiteralPath $Ue4ssDll).Path
$revision = & git.exe -C $source rev-parse --short=8 HEAD
if ($LASTEXITCODE -ne 0 -or $revision -ne '17e30d5c' -or
    -not (Test-Path -LiteralPath (Join-Path $source 'deps/first/Unreal/include/Unreal/UObject.hpp'))) {
    throw 'Use UE4SS source at 17e30d5c with its Unreal submodule initialized.'
}

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$visualStudio = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $visualStudio) { throw 'Visual Studio with the MSVC x64 tools is required.' }
$env:Path = "$(Split-Path -Parent $vswhere);$env:Path"
$vcvars = Join-Path $visualStudio 'VC/Auxiliary/Build/vcvars64.bat'
$environment = & cmd.exe /d /c "call `"$vcvars`" >nul && set"
if ($LASTEXITCODE -ne 0) { throw 'Could not initialize the MSVC x64 tools.' }
foreach ($line in $environment) {
    if ($line -match '^([^=]+)=(.*)$') {
        [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process')
    }
}

$build = Join-Path $PSScriptRoot 'build'
$dist = Join-Path $PSScriptRoot 'dist'
$package = Join-Path $build 'local310/AdvancedCustomizationColors'
if ($Protected) { $package=Join-Path $build 'release310/AdvancedCustomizationColors' }
$dlls = Join-Path $package 'dlls'
New-Item -ItemType Directory -Force $build, $dlls | Out-Null

$exports = & dumpbin.exe /nologo /exports $loader
if ($LASTEXITCODE -ne 0) { throw 'Could not read UE4SS DLL exports.' }
$symbols = foreach ($line in $exports) {
    if ($line -match '^\s+\d+\s+[\da-fA-F]+\s+[\da-fA-F]+\s+(\?\S+)') { $Matches[1] }
}
if (-not ($symbols -like '??0CppUserModBase@*') -or -not ($symbols -like '?Realloc@FMemory@*')) {
    throw 'Use the matching UE4SS Shipping x64 DLL.'
}
$definition = Join-Path $build 'UE4SS.def'
$importLibrary = Join-Path $build 'UE4SS.lib'
@('LIBRARY UE4SS.dll', 'EXPORTS') + $symbols | Set-Content -LiteralPath $definition -Encoding Ascii
& lib.exe /nologo /machine:x64 "/def:$definition" "/out:$importLibrary"
if ($LASTEXITCODE -ne 0) { throw 'Could not build the UE4SS import library.' }

function Resolve-Dependency($Path, $Name, $Repository, $Tag, $Header) {
    if ($Path) {
        $checkout = (Resolve-Path -LiteralPath $Path).Path
    } else {
        $checkout = Join-Path $build $Name
        if (-not (Test-Path -LiteralPath $checkout)) {
            & git.exe -c advice.detachedHead=false clone --quiet --depth 1 --branch $Tag $Repository $checkout | Out-Host
            if ($LASTEXITCODE -ne 0) { throw "Could not obtain $Name." }
        }
    }
    if (-not (Test-Path -LiteralPath (Join-Path $checkout $Header))) { throw "$Name does not contain $Header." }
    return $checkout
}

$imgui = Resolve-Dependency $ImGuiSource imgui 'https://github.com/ocornut/imgui.git' 'v1.92.1' 'imgui.h'
$textEdit = Resolve-Dependency $TextEditSource textedit 'https://github.com/UE4SS-RE/ImGuiColorTextEdit.git' 'v1.2.0' 'TextEditor.h'
$fmt = Resolve-Dependency $FmtSource fmt 'https://github.com/fmtlib/fmt.git' '11.2.0' 'include/fmt/format.h'
$zydis = Resolve-Dependency $ZydisSource zydis 'https://github.com/zyantific/zydis.git' 'v4.1.1' 'include/Zydis/Zydis.h'
$zycore = Join-Path $zydis 'dependencies/zycore'
if (-not (Test-Path -LiteralPath (Join-Path $zycore 'include/Zycore/Zycore.h'))) {
    & git.exe -C $zydis submodule update --init --depth 1 dependencies/zycore
    if ($LASTEXITCODE -ne 0) { throw 'Could not obtain the Zydis Zycore headers.' }
}
$includes = @((Join-Path $source 'UE4SS/include'), $imgui, $textEdit, (Join-Path $fmt 'include'),
    (Join-Path $zydis 'include'), (Join-Path $zycore 'include'))
$includes += 'include/Unreal', 'include/Unreal/Core', 'generated_include' |
    ForEach-Object { Join-Path $source "deps/first/Unreal/$_" }
$includes += Get-ChildItem -LiteralPath (Join-Path $source 'deps/first') -Directory |
    ForEach-Object { Join-Path $_.FullName 'include' } | Where-Object { Test-Path -LiteralPath $_ }
$opts = @('/nologo', '/MD', '/EHsc', '/std:c++latest', '/O2', '/utf-8', '/DUNICODE', '/D_UNICODE',
    '/DUE_BUILD_SHIPPING=1', '/DPLATFORM_WINDOWS', '/DPLATFORM_MICROSOFT', '/DOVERRIDE_PLATFORM_HEADER_NAME=Windows',
    '/DUBT_COMPILED_PLATFORM=Win64', '/DFMT_HEADER_ONLY')
$opts += $includes | ForEach-Object { "/I$_" }

Push-Location -LiteralPath $build
try {
    $testArgs=@()
    if($Protected) {
        $base=Join-Path $dist 'SAOFB/Content/Paks/~mods/zzAdvancedCustomizationColors_99_P'
        $bundle=Join-Path $package 'Colors.acc'
        & cl.exe @opts (Join-Path $PSScriptRoot 'seal.cpp') "/Fe:$build/seal.exe"
        if ($LASTEXITCODE) {throw 'Bundle tool build failed'}
        & "$build/seal.exe" "$base.pak" "$base.sig" $bundle "$build/release_key.hpp"
        if ($LASTEXITCODE) {throw 'Bundle validation failed'}
        $opts+=@('/DACC_PROTECTED',"/I$build")
        $testArgs=@($bundle,"$base.pak","$base.sig")
    }
    & cl.exe @opts (Join-Path $PSScriptRoot 'tests.cpp') "/Fe:$build/tests.exe"
    if ($LASTEXITCODE) {throw 'Test build failed'}
    $game=Join-Path (Split-Path (Split-Path $loader)) 'SAOFB-Win64-Shipping.exe'
    if(Test-Path -LiteralPath $game){ $testArgs+=$game }
    & "$build/tests.exe" @testArgs
    if ($LASTEXITCODE) {throw 'Row selection test failed'}
    & cl.exe @opts /LD (Join-Path $PSScriptRoot 'main.cpp') "/Fe:$dlls/main.dll" `
        /link $importLibrary "/IMPLIB:$build/AdvancedCustomizationColors.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Could not build AdvancedCustomizationColors.' }
    $imports = & dumpbin.exe /nologo /imports (Join-Path $dlls 'main.dll')
    if ($LASTEXITCODE -ne 0 -or ($imports -match 'FWeakObjectPtr|Conv_ObjectToSoftObjectReference')) {
        throw 'Weak/soft object imports can reintroduce the Fatal Bullet UE4.17 level-entry crash.'
    }
} finally {
    Pop-Location
}

New-Item -ItemType File -Force -Path (Join-Path $package 'enabled.txt') | Out-Null
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'INSTALL.md') -Destination $package
Copy-Item -LiteralPath (Join-Path $fmt 'LICENSE') -Destination (Join-Path $package 'fmt-LICENSE.txt')
Copy-Item -LiteralPath (Join-Path $source 'LICENSE') -Destination (Join-Path $package 'UE4SS-LICENSE.txt')



if ($Protected) {
    $files=@(Get-ChildItem $package -File -Recurse)
    if ($files.Count -ne 6 -or ($files.Extension -match '^\.(pak|sig|uasset|uexp|hpp)$')) {throw 'Unexpected protected package contents'}
    Compress-Archive -Path $package -DestinationPath "$dist/AdvancedCustomizationColors-3.1.0.zip" -Force
    return
}
$pakFolder=Join-Path $package 'Paks'
New-Item -ItemType Directory -Force $pakFolder|Out-Null
foreach($ext in 'pak','sig'){
    Copy-Item -LiteralPath "$dist/SAOFB/Content/Paks/~mods/zzAdvancedCustomizationColors_99_P.$ext" -Destination "$pakFolder/zAdvancedCustomizationColors_99_P.$ext" -Force
}
if (@(Get-ChildItem $package -File -Recurse).Count -ne 7){throw 'Unexpected archive contents'}
Compress-Archive -Path $package -DestinationPath "$dist/AdvancedCustomizationColors-3.1.0-local.zip" -Force
