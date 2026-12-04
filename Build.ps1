param(
    [Parameter(Mandatory)][string]$Sdk,
    [Parameter(Mandatory)][string]$MenuSource
)

$ErrorActionPreference = 'Stop'
$Sdk = (Resolve-Path -LiteralPath $Sdk).Path
$MenuSource = (Resolve-Path -LiteralPath $MenuSource).Path
$menuSdk = Join-Path $MenuSource 'Source'
$menuRoot = Join-Path $MenuSource 'Dependencies/AsiModMenu'
if (!(Test-Path -LiteralPath (Join-Path $Sdk 'Src/LESDK/Headers.hpp') -PathType Leaf)) {
    throw 'Pass the LExSDKv2 checkout to -Sdk.'
}
if (!(Test-Path -LiteralPath (Join-Path $menuSdk 'AsiModMenu.hpp') -PathType Leaf) -or
    !(Test-Path -LiteralPath (Join-Path $menuRoot 'Build.ps1') -PathType Leaf)) {
    throw 'Pass the Universal Dynamic Stats source checkout to -MenuSource.'
}
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio x64 C++ tools are required.' }
& (Join-Path $vs 'Common7/Tools/Launch-VsDevShell.ps1') -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
$menuLibrary = Join-Path $menuRoot 'Build/EmbeddedMenu.lib'
# Build the shared settings library against the same SDK used by Commander.
& (Join-Path $menuRoot 'Build.ps1') -SdkPath $Sdk -AbiPath $menuSdk
$build = (New-Item -ItemType Directory -Force (Join-Path $PSScriptRoot 'Build')).FullName
$common = (New-Item -ItemType Directory -Force "$build/SDK/LESDK/Common").FullName

# Match the MSVC compatibility adjustments used by Universal Dynamic Stats.
foreach ($file in @('FString.hpp', 'SFXName.hpp', 'Core.hpp', 'Common.cpp')) {
    $source = Get-Content -LiteralPath "$Sdk/Src/LESDK/Common/$file" -Raw
    if ($file -eq 'FString.hpp') { $source = $source.Substring(0, $source.IndexOf('// ! std::formatter specializations')) }
    if ($file -eq 'SFXName.hpp') { $source = $source.Substring(0, $source.IndexOf('// ! std::hash specialization')) + "`n#pragma pack(pop)" }
    if ($file -in @('Core.hpp', 'Common.cpp')) { $source = $source.Replace('::LESDK::', 'LESDK::').Replace('::Detail::', 'Detail::') }
    Set-Content -LiteralPath "$common/$file" -Value $source -Encoding utf8
}

$flags = @('/nologo', '/std:c++20', '/permissive', '/EHsc', '/MT', '/O2', '/utf-8', '/bigobj', '/Gy',
    '/DNDEBUG', '/DNOMINMAX', '/DWIN32_LEAN_AND_MEAN', '/DSDK_TARGET_LE1', "/I$build/SDK", "/I$Sdk/Src", "/I$Sdk/External")
$flags += "/I$menuSdk", "/I$menuRoot/Source"
Push-Location $build
try {
    & cl @flags /c "$PSScriptRoot/Source/Plugin.cpp" "$PSScriptRoot/Source/SDK.cpp" "$PSScriptRoot/Source/Hud.cpp"
    if ($LASTEXITCODE) { throw 'Compilation failed.' }
    & link /nologo /dll /out:CommanderYourPresenceHasBeenRequested.asi Plugin.obj SDK.obj Hud.obj $menuLibrary bcrypt.lib user32.lib gdi32.lib d3d11.lib dxgi.lib
    if ($LASTEXITCODE) { throw 'Link failed.' }
    & cl /nologo /std:c++20 /EHsc /MT /W4 /utf-8 /DNOMINMAX "/I$menuSdk" "$PSScriptRoot/Tests/State.cpp" /Fe:StateTests.exe
    if ($LASTEXITCODE) { throw 'Test compilation failed.' }
    & ./StateTests.exe
    if ($LASTEXITCODE) { throw 'Campaign state replay failed.' }
    & cl /nologo /std:c++20 /EHsc /MT /W4 /utf-8 /DNOMINMAX "/I$menuSdk" "$PSScriptRoot/Tests/Settings.cpp" /Fe:SettingsTests.exe
    if ($LASTEXITCODE) { throw 'Settings test compilation failed.' }
    & ./SettingsTests.exe
    if ($LASTEXITCODE) { throw 'Settings tests failed.' }
    & cl @flags /UNDEBUG "$PSScriptRoot/Tests/HudArguments.cpp" Hud.obj SDK.obj /Fe:HudArgumentsTests.exe
    if ($LASTEXITCODE) { throw 'HUD argument test compilation failed.' }
    & ./HudArgumentsTests.exe
    if ($LASTEXITCODE) { throw 'HUD argument tests failed.' }
    Write-Output 'Verified HUD arguments and allocator ownership for every toast row.'
} finally {
    Pop-Location
}
