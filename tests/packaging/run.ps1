#Requires -Version 7.0
# Copyright (C) 2026 SideQuestMentality
# SPDX-License-Identifier: GPL-2.0-or-later
param(
    [Parameter(Mandatory)][string]$PackageDir,
    [Parameter(Mandatory)][string]$Iscc,
    [Parameter(Mandatory)][string]$Probe,
    [Parameter(Mandatory)][string]$ObsBin
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot/../..").Path
$pkg = (Resolve-Path -LiteralPath $PackageDir).Path
$report = Get-Content "$pkg/verification.json" -Raw | ConvertFrom-Json
if ((Get-FileHash "$ObsBin/obs.dll").Hash -ne $report.obsDllSha256) { throw 'Wrong OBS runtime' }
$tag = $report.version
$base = "SimControlOverlay-$tag-windows-x64"
$work = (New-Item -ItemType Directory "$root/build/installer-test-$([guid]::NewGuid().ToString('N').Substring(0,10))").FullName
Write-Host "Test root $work"
$app = "$work/Program Files/Sim Control Overlay"
$plugins = "$work/ProgramData/obs-studio/plugins"
$dll = 'sim-control-overlay/sim-control-overlay.dll'
$exe = 'SimControlOverlay.exe'
$link = "$work/Start Menu/Sim Control Overlay.lnk"
$portable = "$work/portable"
$payload = "$pkg/payload"
function Assert-SameFile($a,$b) {
    if ((Get-FileHash -LiteralPath $a).Hash -ne (Get-FileHash -LiteralPath $b).Hash) { throw "Mismatch $a" }
}
function Test-PluginDiscovery($path) {
    $old = $env:Path
    try {
        $env:Path = "$ObsBin;$old"
        & $Probe $path | Out-Null
        if ($LASTEXITCODE) { throw "OBS discovery failed in $path" }
    } finally { $env:Path = $old }
}
function New-TestInstaller($source,$dir) {
    $numeric = $tag.Substring(1).Replace('-alpha.','.')
    & $Iscc /Q "/DTestRoot=$work" "/DTag=$tag" "/DNumeric=$numeric" "/DPayload=$source" "/O$work/$dir" "$root/installer/SimControlOverlay.iss"
    if ($LASTEXITCODE) { throw 'Test installer compilation failed' }
}
function Invoke-TestSetup($action,$program,$options='',[int]$expected=0) {
    $argsList = "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP- /LOG=""$work/$action.log"" $options"
    $result = Start-Process -FilePath $program -ArgumentList $argsList -WindowStyle Hidden -Wait -PassThru
    if ($result.ExitCode -ne $expected) { throw "$action returned $($result.ExitCode), see $work/$action.log" }
    Write-Host "PASS $action"
}
function Assert-Preserved {
    foreach ($p in $profiles) {
        if ((Get-Content -LiteralPath $p -Raw) -cne 'fixture') { throw "Changed user file $p" }
    }
}
foreach ($entry in $report.files) {
    $relative = if ($entry.name -eq $exe) { $exe } else { $dll }
    if ((Get-FileHash "$payload/$relative").Hash -ne $entry.sha256) { throw "Wrong binary $relative" }
}
$expected = @($exe,$dll,'QUICKSTART.md','ABOUT.md','NOTICES.md','LICENSE.txt','portable.ini','sim-control-overlay/data/')
$zip = "$pkg/dist/$base-portable.zip"
$checksums = @(Get-Content "$pkg/dist/SHA256SUMS.txt")
$source = "SimControlOverlay-$tag-source.zip"
if ($checksums.Count -ne 3) { throw 'Expected three release checksums.' }
foreach ($artifact in "$base-portable.zip","$base-setup.exe",$source) {
    if ("$((Get-FileHash "$pkg/dist/$artifact").Hash)  $artifact" -cnotin $checksums) {
        throw "Incorrect checksum for $artifact"
    }
}
$sourceRoot = "SimControlOverlay-$tag/"
$paths = @(git.exe -C $root ls-tree -r --name-only $report.revision)
if ($LASTEXITCODE -or !$paths.Count) { throw 'Cannot list the verified source revision.' }
$archive = [IO.Compression.ZipFile]::OpenRead("$pkg/dist/$source")
try {
    $names = @($archive.Entries | Where-Object Name | ForEach-Object FullName)
    $expectedSource = @($paths | ForEach-Object { "$sourceRoot$_" })
    if (Compare-Object $expectedSource $names -CaseSensitive) { throw 'Source ZIP differs from the release inventory.' }
} finally { $archive.Dispose() }
Write-Host 'PASS release checksums and source archive inventory'
$archive = [IO.Compression.ZipFile]::OpenRead($zip)
try {
    if (Compare-Object $expected $archive.Entries.FullName -CaseSensitive) { throw 'Unexpected ZIP layout' }
} finally { $archive.Dispose() }
[IO.Compression.ZipFile]::ExtractToDirectory($zip,$portable)
if ((Get-Item "$portable/portable.ini").Length) { throw 'Expected empty portable marker' }
foreach ($file in $expected) {
    if (!$file.EndsWith('/')) { Assert-SameFile "$portable/$file" "$payload/$file" }
}
Test-PluginDiscovery $portable
Write-Host 'PASS ZIP contents, hashes and OBS source discovery'

# Only execute separately compiled, non-elevating fixtures. Never run dist/setup.
New-TestInstaller $payload current
$setup = "$work/current/$base-setup.exe"
Copy-Item $payload "$work/previous" -Recurse
foreach ($file in $exe,$dll) {
    # Distinct inert payloads to prove replacement in both directions.
    Set-Content "$work/previous/$file" "previous $file"
}
(Get-FileHash "$work/previous/$dll").Hash | Set-Content "$work/previous/plugin.sha256" -Encoding ascii -NoNewline
New-TestInstaller "$work/previous" old
$oldSetup = "$work/old/$base-setup.exe"
$local = "$work/LocalAppData/SimControlOverlay"
New-Item -ItemType Directory $local | Out-Null
$profiles = @("$local/ControlVisualizer.ini","$local/ControlVisualizer-Flight.ini","$local/.profiles-migrated-v1","$portable/ControlVisualizer.ini")
foreach ($p in $profiles) { Set-Content $p 'fixture' -NoNewline }
[IO.Compression.ZipFile]::ExtractToDirectory($zip,$portable,$true)
Assert-Preserved
Invoke-TestSetup dashboard $setup '/COMPONENTS=dashboard'
foreach ($doc in 'QUICKSTART.md','NOTICES.md','ABOUT.md','LICENSE.txt') { Assert-SameFile "$app/$doc" "$payload/$doc" }
if (!(Test-Path $link) -or (Test-Path "$plugins/$dll") -or (Test-Path "$app/portable.ini")) { throw 'Dashboard layout' }
Assert-SameFile "$app/$exe" "$payload/$exe"
$profiles += "$app/ControlVisualizer-Legacy.ini"
Set-Content $profiles[-1] 'fixture' -NoNewline
Invoke-TestSetup full $setup '/COMPONENTS=dashboard,obs'
foreach ($doc in 'QUICKSTART.md','NOTICES.md','ABOUT.md','LICENSE.txt') { Assert-SameFile "$app/$doc" "$payload/$doc" }
Assert-SameFile "$plugins/$dll" "$payload/$dll"
if (!(Test-Path "$plugins/sim-control-overlay/data")) { throw 'Missing OBS data folder' }
Test-PluginDiscovery $plugins
Invoke-TestSetup preventPartial $setup '/COMPONENTS=dashboard' 7
$lock = [IO.File]::Open("$plugins/$dll",'Open','Read','None')
try { Invoke-TestSetup preventLocked $setup '' 7 } finally { $lock.Dispose() }
Invoke-TestSetup prior $oldSetup
Invoke-TestSetup upgrade $setup
Assert-SameFile "$app/$exe" "$payload/$exe"
Assert-SameFile "$plugins/$dll" "$payload/$dll"
Assert-Preserved
Invoke-TestSetup rollback $oldSetup
Assert-SameFile "$app/$exe" "$work/previous/$exe"
Assert-SameFile "$plugins/$dll" "$work/previous/$dll"
Assert-Preserved
Invoke-TestSetup restore $setup
foreach ($doc in 'QUICKSTART.md','NOTICES.md','ABOUT.md','LICENSE.txt') { Assert-SameFile "$app/$doc" "$payload/$doc" }
if (Test-Path "$app/portable.ini") { throw 'Portable marker in installed version' }
Invoke-TestSetup uninstall "$app/unins000.exe"
if ((Test-Path "$plugins/$dll") -or (Test-Path "$app/$exe") -or (Test-Path $link)) { throw 'Owned files left behind' }
Assert-Preserved
Invoke-TestSetup reinstall $setup
Assert-SameFile "$plugins/$dll" "$payload/$dll"
Set-Content "$plugins/$dll" 'external copy' -NoNewline
Invoke-TestSetup preventOverwrite $setup '' 7
Invoke-TestSetup preserveExternal "$app/unins000.exe"
if ((Get-Content "$plugins/$dll" -Raw) -cne 'external copy') { throw 'External copy changed' }
Assert-Preserved
Write-Host 'PASS installation lifecycle and fixture preservation'
