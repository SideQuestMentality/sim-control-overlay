# Copyright (C) 2026 SideQuestMentality
# SPDX-License-Identifier: GPL-2.0-or-later
param(
    [string]$BuildDir = 'build\phase26',
    [string]$ReportDir = 'reports',
    [switch]$Desktop,
    [string]$ObsBin
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
Push-Location $root
try {
    $bin=(Resolve-Path (Join-Path $BuildDir 'Release')).Path
    $out=(New-Item -ItemType Directory -Force -Path $ReportDir).FullName
    $report=Join-Path $out 'compatibility.json'
    $argsList=@($root,$report)
    if($Desktop){$argsList+='--desktop'}
    & "$bin\CVTests.exe" @argsList
    $status=$LASTEXITCODE
    if(!(Test-Path $report)){throw 'No test results'}
    $data=Get-Content -Raw $report | ConvertFrom-Json
    $render='not run'
    if($ObsBin){
        $obs=(Resolve-Path $ObsBin).Path
        $previous=$env:Path
        Push-Location $obs
        try {
            $env:Path="$obs;$previous"
            $lines=& "$bin\CVObsProbe.exe" "$bin\CVTestSource.dll" "$obs\libobs-d3d11.dll" | Select-String '^(CHECK |FAIL |FLAG |clamp passed)'
            $exitCode=$LASTEXITCODE
            $count=@($lines | Select-String '^CHECK ').Count
            $render=if(!$exitCode -and $count -eq 306){'pass'}else{'fail'}
            $lines | ForEach-Object {$_.Line} | Set-Content "$out\render.log" -Encoding utf8
            "OBS checks $count / 306, $render"
        } finally {
            $env:Path=$previous
            Pop-Location
        }
    }
    $data | Add-Member obsRender $render
    $data | ConvertTo-Json -Depth 6 | Set-Content $report -Encoding utf8
    $rows=@(Import-Csv flight-peripherals.csv | Where-Object 'Profile Priority' -eq 'P1' | ForEach-Object {
        [pscustomobject]@{Model=$_.'Exact Model';Category=$_.'Device Type';Priority='P1';Definition='pending';Simulation='not run';Hardware='not verified'}
    })
    foreach ($id in 'x56','twcs','bravo','boeing','airbus','tfrp','logitech-pedals'){
        $model=((Get-Content "devices/$id.cvdevice" -First 1) -split '"')[1]
        $record=@($rows | Where-Object Model -eq $model)
        $kind=if ($id -in 'tfrp','logitech-pedals'){'Pedals'}else{'Throttle'}
        $test=@($data.cases | Where-Object case -eq "$kind $id")
        if ($record.Count -ne 1 -or $test.Count -ne 1){throw "Missing profile or test for $id"}
        $record[0].Definition="$id.cvdevice (synthetic)"
        $record[0].Simulation=$test[0].result
    }
    foreach ($file in 'left','right'){
        $first=Get-Content "devices\vkb-$file.cvdevice" -First 1
        $model=($first -split '"')[1].Trim()
        $caseIndex=if ($file -eq 'left'){0}else{1}
        $rows+=[pscustomobject]@{Model=$model;Category='Joystick';Priority='Reference';Definition="vkb-$file.cvdevice";Simulation=$data.cases[$caseIndex].result;Hardware='capabilities captured'}
    }
    $rows | Export-Csv "$out\peripherals.csv" -NoTypeInformation -Encoding utf8
    if($status -or $render -eq 'fail' -or $data.failed){throw 'Regression failure'}
} finally {Pop-Location}
