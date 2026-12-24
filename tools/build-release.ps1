# Copyright (C) 2026 SideQuestMentality
# SPDX-License-Identifier: GPL-2.0-or-later
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$ObsSourceZip,
    [Parameter(Mandatory)][string]$ObsBin,
    [switch]$Render
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

function Invoke-BuildStep {
    param([string]$Program)
    & $Program @args
    if ($LASTEXITCODE -ne 0) { throw "$Program failed ($LASTEXITCODE)" }
}

$root = Split-Path $PSScriptRoot -Parent
$version = (Get-Content -LiteralPath "$root/VERSION" -Raw).Trim()
$revision = 'unavailable'
if ((Test-Path -LiteralPath "$root/.git") -and (Get-Command git.exe -ErrorAction SilentlyContinue)) {
    $revision = Invoke-BuildStep git.exe -C $root rev-parse HEAD
    if (Invoke-BuildStep git.exe --no-optional-locks -C $root status --porcelain) {
        $revision += '+dirty'
    }
}
$archive = (Resolve-Path -LiteralPath $ObsSourceZip).Path
$obs = (Resolve-Path -LiteralPath $ObsBin).Path
$dll = Join-Path $obs 'obs.dll'
$sourceHash = (Get-FileHash -LiteralPath $archive).Hash
$dllHash = (Get-FileHash -LiteralPath $dll).Hash
if ($sourceHash -ne '85A9D6D3DCDB6C972A445E8F0B3C03E1DB9D914E9666C3A94BF0A15DF4CADCE7' -or
    $dllHash -ne '4AA1EFD403D8C61A54C2E72D04C9B94DAD9D53F0D96CD5D6E61B2FC218B67F0F') {
    throw "Unexpected OBS 33.0.3 input. Verify against BUILD.md. ZIP $sourceHash, obs.dll $dllHash"
}

$findVS = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = Invoke-BuildStep $findVS -latest -products '*' -version '[16,17)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio 2019 x64 C++ tools required' }
$toolset = (Get-Content "$vs/VC/Auxiliary/Build/Microsoft.VCToolsVersion.default.txt" -Raw).Trim()
if ($toolset -ne '14.29.30133') { throw "Expected MSVC tools 14.29.30133, found $toolset" }
$tools = "$vs/VC/Tools/MSVC/$toolset/bin/Hostx64/x64"
$cmake = "$vs/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe"
if (!(Test-Path $cmake)) { $cmake = (Get-Command cmake.exe).Source }
$ctest = Join-Path (Split-Path $cmake) 'ctest.exe'
$out = Join-Path $root ("build/verify-" + [guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Path $out | Out-Null
Write-Host "Building $version in $out"

# Generate the import library from the verified binary without loading it.
Invoke-BuildStep tar.exe -xf $archive -C $out 'obs-studio-33.0.3/libobs'
$headers = "$out/obs-studio-33.0.3/libobs"
$exports = Invoke-BuildStep "$tools/dumpbin.exe" /exports $dll
$names = @($exports | ForEach-Object {
    if ($_ -match '^\s*\d+\s+[0-9A-F]+\s+[0-9A-F]+\s+(\S+)') { $Matches[1] }
})
if ($names.Count -ne 1781 -or $names -notcontains 'obs_register_source_s') {
    throw "Unexpected obs.dll export table ($($names.Count) names)"
}
@('LIBRARY obs.dll', 'EXPORTS') + $names | Set-Content "$out/obs.def" -Encoding Ascii
Invoke-BuildStep "$tools/lib.exe" /nologo /machine:x64 "/def:$out/obs.def" "/out:$out/obs.lib"

Invoke-BuildStep $cmake -S $root -B $out -G 'Visual Studio 16 2019' -A x64 `
    "-DCMAKE_GENERATOR_INSTANCE=$vs" '-DCMAKE_SYSTEM_VERSION=10.0.19041.0' `
    -DSCO_REQUIRE_OBS=ON -DCV_TEST_TOOLS=ON "-DOBS_HEADERS=$headers" "-DOBS_IMPORT_LIBRARY=$out/obs.lib"
if (!(Select-String -LiteralPath "$out/SimControlOverlay.vcxproj" -SimpleMatch '<WindowsTargetPlatformVersion>10.0.19041.0</WindowsTargetPlatformVersion>' -Quiet)) {
    throw 'Windows SDK 10.0.19041.0 required'
}
Invoke-BuildStep $cmake --build $out --config Release --target SimControlOverlay sim-control-overlay CVTests CVSimulator
$bin = "$out/Release"
$files = foreach ($name in 'SimControlOverlay.exe','sim-control-overlay.dll') {
    $file = Get-Item -LiteralPath "$bin/$name"
    $info = $file.VersionInfo
    $numeric = $version.Substring(1).Replace('-alpha.', '.')
    $fileNumber = [version]::new($info.FileMajorPart,$info.FileMinorPart,$info.FileBuildPart,$info.FilePrivatePart)
    $productNumber = [version]::new($info.ProductMajorPart,$info.ProductMinorPart,$info.ProductBuildPart,$info.ProductPrivatePart)
    if ($info.ProductVersion -cne $version -or $info.FileVersion -cne $version -or
        $fileNumber.ToString() -ne $numeric -or $productNumber.ToString() -ne $numeric -or
        $info.OriginalFilename -cne $name -or !$info.IsPreRelease) {
        throw "Incorrect version resource in $name"
    }
    [ordered]@{ name=$name; sha256=(Get-FileHash $file.FullName).Hash }
}
Invoke-BuildStep $ctest --test-dir $out -C Release --output-on-failure
if ($Render) {
    Invoke-BuildStep $cmake --build $out --config Release --target CVObsProbe CVTestSource
    & "$root/tests/run.ps1" -BuildDir $out -ReportDir "$out/reports" -ObsBin $obs
}
$result = [ordered]@{
    version=$version; revision=$revision; architecture='x64'; configuration='Release'
    cmake=(Invoke-BuildStep $cmake --version)[0]; toolset=$toolset; windowsSdk='10.0.19041.0'
    obs='33.0.3'; sourceZipSha256=$sourceHash; obsDllSha256=$dllHash
    regressionAndReplay='passed'; rendering=$(if ($Render) {'passed'} else {'skipped'})
    files=$files
}
$result | ConvertTo-Json -Depth 4 | Set-Content "$out/verification.json" -Encoding UTF8
Write-Host "Verified $version. See $out/verification.json"
