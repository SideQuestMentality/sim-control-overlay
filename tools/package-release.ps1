#Requires -Version 7.0
# Copyright (C) 2026 SideQuestMentality
# SPDX-License-Identifier: GPL-2.0-or-later
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$BuildDir,
    [Parameter(Mandatory)][string]$Iscc
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$build = (Resolve-Path -LiteralPath $BuildDir).Path
$compiler = (Resolve-Path -LiteralPath $Iscc).Path
$tag = (Get-Content "$root/VERSION" -Raw).Trim()
$report = Get-Content -LiteralPath "$build/verification.json" -Raw | ConvertFrom-Json
if ($tag -cnotmatch '^v\d+\.\d+\.\d+-alpha\.\d+$' -or $report.version -cne $tag -or
    $report.revision -cnotmatch '^[0-9a-f]{40}$' -or $report.architecture -cne 'x64' -or
    $report.configuration -cne 'Release' -or $report.regressionAndReplay -cne 'passed' -or
    $report.rendering -cne 'passed' -or $report.files.Count -ne 2) {
    throw 'Expected a clean verified x64 Release build with -Render for VERSION'
}

if (!(Test-Path -LiteralPath "$root/.git") -or (Test-Path -LiteralPath "$root/RELEASE-PLAN.md")) {
    throw 'Package only from the reviewed public repository.'
}
$revision = git.exe -C $root rev-parse --verify HEAD
if ($LASTEXITCODE -or $revision -cne $report.revision) { throw 'Build revision differs from the packaging checkout.' }
$changes = git.exe --no-optional-locks -C $root status --porcelain --untracked-files=all
if ($LASTEXITCODE -or $changes) { throw 'Packaging requires a clean checkout.' }
$work = (New-Item -ItemType Directory -Path "$root/build/package-$([guid]::NewGuid().ToString('N').Substring(0,10))").FullName
$payload = "$work/payload"
$plugin = 'sim-control-overlay'
New-Item -ItemType Directory "$payload/$plugin/data","$work/dist" | Out-Null
foreach ($name in 'SimControlOverlay.exe',"$plugin.dll") {
    $target = if ($name -like '*.dll') { "$payload/$plugin/$name" } else { "$payload/$name" }
    Copy-Item -LiteralPath "$build/Release/$name" -Destination $target
    $info = (Get-Item $target).VersionInfo
    $matchesForFile = @($report.files | Where-Object name -CEQ $name)
    if ($matchesForFile.Count -ne 1 -or (Get-FileHash $target).Hash -ne $matchesForFile[0].sha256 -or
        $info.OriginalFilename -cne $name -or $info.FileVersion -cne $tag -or $info.ProductVersion -cne $tag) {
        throw "Unverified release binary $name"
    }
}
foreach ($doc in 'QUICKSTART.md','ABOUT.md','NOTICES.md','LICENSE.txt') {
    Copy-Item -LiteralPath "$root/$doc" -Destination $payload
}

$base = "SimControlOverlay-$tag-windows-x64"
$zip = "$work/dist/$base-portable.zip"
New-Item -ItemType File "$payload/portable.ini" | Out-Null
[IO.Compression.ZipFile]::CreateFromDirectory($payload,$zip)
# The installer has an explicit file list. Its ownership hash stays out of the ZIP.
(Get-FileHash "$payload/$plugin/$plugin.dll").Hash | Set-Content "$payload/plugin.sha256" -Encoding ascii -NoNewline
$numeric = $tag.Substring(1).Replace('-alpha.','.')
& $compiler /Qp "/DTag=$tag" "/DNumeric=$numeric" "/DPayload=$payload" "/O$work/dist" "$root/installer/SimControlOverlay.iss" | Out-Host
if ($LASTEXITCODE) { throw 'Inno Setup compilation failed' }
$source = "$work/dist/SimControlOverlay-$tag-source.zip"
git.exe -C $root archive --format=zip "--prefix=SimControlOverlay-$tag/" "--output=$source" $revision
if ($LASTEXITCODE) { throw 'Could not archive the verified release revision.' }
$artifacts = @("$work/dist/$base-setup.exe",$zip,$source)
$hashes = foreach ($file in $artifacts) {
    "$((Get-FileHash -LiteralPath $file).Hash)  $(Split-Path $file -Leaf)"
}
$hashes | Set-Content "$work/dist/SHA256SUMS.txt" -Encoding ascii
Copy-Item -LiteralPath "$build/verification.json" -Destination $work
Write-Host "Packaged $tag from $($report.revision) in $work/dist"
$work
