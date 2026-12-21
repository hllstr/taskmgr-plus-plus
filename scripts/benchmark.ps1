# SPDX-License-Identifier: GPL-3.0-only
# Run from a clone with the v1.0.0 tag. Build this branch with -Tests first.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$BaselineExe,
    [string]$PriorExe,
    [switch]$IncludePrior,
    [ValidateRange(1,10)][int]$ReplayRounds = 1,
    [switch]$Concurrent,
    [ValidateRange(5,300)][int]$Seconds = 15,
    [ValidateSet('all','replay','render','live','stability')][string]$Suite = 'all',
    [ValidateRange(0,10800)][int]$SoakSeconds = 0
)
$ErrorActionPreference = 'Stop'
$original = (Resolve-Path -LiteralPath $BaselineExe).Path
$expected = '8759095A1A6A7C49A1AE9F7F5F2947652EC7436CC8A418DD1B6118B72A02CAF0'
if ((Get-FileHash -LiteralPath $original).Hash -ne $expected) { throw 'Unexpected v1.0.0 executable.' }
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root 'build'
$candidate = Join-Path $build 'Taskmgr++.exe'
if (!(Test-Path -LiteralPath $candidate)) { throw 'Build the candidate with -Tests first.' }
$run = Join-Path $build ('ab-' + [guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Path $run | Out-Null
Write-Output "Results $run"
# The middle executable is optional and was never part of the stable release.
$executables = [ordered]@{base = $original}
$revisions = [ordered]@{base = '4966d336ed17ee85d2c6c6a929c9d9f56c85668b'}
$bins = @{candidate = $build}
function Initialize-Reference([string]$Side) {
    if ($bins.ContainsKey($Side)) { return }
    $reference = Join-Path $run "$Side-source"
    New-Item -ItemType Directory -Path $reference | Out-Null
    $archive = Join-Path $run "$Side.tar"
    git -C $root archive --format=tar $revisions[$Side] -o $archive
    if ($LASTEXITCODE) { throw "Failed to archive $Side." }
    tar -xf $archive -C $reference
    if ($LASTEXITCODE) { throw "Failed to extract $Side." }
    # Apply identical instrumentation to reference sources, never to a release binary.
    Copy-Item -LiteralPath (Join-Path $root 'tests/bench.h') -Destination (Join-Path $reference 'tests/bench.h')
    $bins[$Side] = Join-Path $reference 'build'
    Push-Location -LiteralPath $reference
    try {
        & .\build.ps1 -Tests
        if ($LASTEXITCODE) { throw "Failed to build $Side." }
    } finally { Pop-Location }
}
if ($IncludePrior -or $PriorExe) {
    $revisions.prior = '526dc46add4cc58e2783112be610d23fe72be5e8'
}
if ($PriorExe) {
    $prior = (Resolve-Path -LiteralPath $PriorExe).Path
    if ((Get-FileHash -LiteralPath $prior).Hash -ne '0F8BEE4B3BAB8BB08A9FFD4F15AB620CA1CC12B4290CFCABE1B742BF2B4B2A50') {
        throw 'Unexpected first Goose Core binary.'
    }
    $executables.prior = $prior
} elseif ($IncludePrior) {
    Initialize-Reference 'prior'
    $executables.prior = Join-Path $bins.prior 'Taskmgr++.exe'
}
$executables.candidate = $candidate
$sides = @($executables.Keys)
foreach ($side in $sides) {
    $dir = Join-Path $run $side
    New-Item -ItemType Directory -Path $dir | Out-Null
    $exe = $executables[$side]
    Copy-Item -LiteralPath $exe -Destination (Join-Path $dir 'Taskmgr++.exe')
    Copy-Item -LiteralPath (Join-Path $root 'assets/config.ini'),(Join-Path $root 'assets/themes') -Recurse -Destination $dir
    $hash = (Get-FileHash -LiteralPath (Join-Path $dir 'Taskmgr++.exe')).Hash
    if ($hash -ne (Get-FileHash -LiteralPath $exe).Hash) { throw 'Copy verification failed.' }
    "$side $hash" | Add-Content -LiteralPath (Join-Path $run 'versions.log')
}

function Invoke-Observer([string]$Tool, [string]$Label, [string]$Argument) {
    $runs = @()
    foreach ($side in $sides) {
        $dir = Join-Path $run $side
        $log = Join-Path $dir "$Label.log"
        $options = @{
            FilePath = Join-Path $build $Tool
            WorkingDirectory = $dir
            WindowStyle = 'Hidden'
            RedirectStandardOutput = $log
            PassThru = $true
            ArgumentList = $Argument
        }
        Write-Output "$side $Label"
        $process = Start-Process @options
        $null = $process.Handle
        $runs += [pscustomobject]@{ Child = $process; Log = $log; Side = $side }
        if ($Concurrent -and $Label -ne 'startup') { Start-Sleep -Seconds 2 }
        else { $process.WaitForExit() }
    }
    $failed = @()
    foreach ($record in $runs) {
        $record.Child.WaitForExit()
        Get-Content -LiteralPath $record.Log
        if ($record.Child.ExitCode -ne 0) { $failed += $record.Side }
    }
    if ($failed.Count) { throw "$Label failed for $failed" }
}

if ($Suite -in 'all','replay','render') {
    $tag = git -C $root rev-parse 'v1.0.0^{commit}'
    if ($tag -ne $revisions.base) { throw 'Unexpected v1.0.0 tag.' }
    foreach ($side in $revisions.Keys) {
        Initialize-Reference $side
        Push-Location -LiteralPath (Split-Path -Parent $bins[$side])
        try {
            if ($Suite -in 'all','replay') {
                $drivers = @('replay','panels')
                if ($side -eq 'prior') { $drivers += 'grid_bench' }
                foreach ($name in $drivers) {
                    $driver = Join-Path $root "tests/$name.c"
                    clang -std=c17 -Wall -O2 -iquote src -Ibuild '-Wl,--gc-sections' '-Wl,--stack,4194304' -s -static `
                        $driver build/core.o build/resources.o -o "build/$name.exe" -luser32 -lgdi32 -ladvapi32 `
                        -lshell32 -lpsapi -lpdh -lws2_32 -liphlpapi -lwtsapi32 -lwevtapi -lsetupapi
                    if ($LASTEXITCODE) { throw "Failed to compile $name against $side." }
                }
            }
        } finally { Pop-Location }
    }
    foreach ($test in 'panels','grid_bench','replay','render') {
        if ($Suite -eq 'render' -and $test -ne 'render') { continue }
        if ($Suite -eq 'replay' -and $test -eq 'render') { continue }
        $tool = if ($test -eq 'render') { 'bench.exe' } else { "$test.exe" }
        $signature = $null
        $iteration = 0
        # Rotate first position between balanced forward / reverse blocks.
        $order = @($sides)
        if ($test -ne 'panels') {
            $pool = @($sides | Where-Object { $_ -ne 'base' -or $test -ne 'grid_bench' })
            $rounds = if ($test -eq 'render') { 1 } else { $ReplayRounds }
            $order = @()
            for ($r = 0; $r -lt $rounds; $r++) {
                $forward = @(for ($i = 0; $i -lt $pool.Count; $i++) { $pool[($i + $r) % $pool.Count] })
                $order += $forward
                [array]::Reverse($forward)
                $order += $forward
            }
        }
        foreach ($side in $order) {
            $iteration++
            $dir = Join-Path $run $side
            $exe = Join-Path $dir $tool
            Copy-Item -LiteralPath (Join-Path $bins[$side] $tool) -Destination $exe -Force
            $log = Join-Path $dir "$test-$iteration.log"
            Write-Output "$side $test $iteration"
            if ($test -eq 'render') {
                $process = Start-Process -FilePath $exe -WorkingDirectory $dir -WindowStyle Hidden -Wait -PassThru
                if ($process.ExitCode) { throw 'Offscreen benchmark failed.' }
                Copy-Item -LiteralPath (Join-Path $dir 'bench.log') -Destination $log
            } else {
                & $exe | Set-Content -LiteralPath $log -Encoding ASCII
                if ($LASTEXITCODE) { throw "$test failed for $side." }
                $hashes = @(Select-String -LiteralPath $log -Pattern 'digest=([a-f0-9]{8,16})$' |
                    ForEach-Object { $_.Matches[0].Groups[1].Value })
                $expectedCount = @{panels = 24; grid_bench = 1; replay = 7}
                if ($hashes.Count -ne $expectedCount[$test]) { throw "Incomplete $test." }
                $key = $hashes -join ','
                if (!$signature) { $signature = $key }
                if ($signature -ne $key) { throw "$test mismatch in $side." }
            }
            Get-Content -LiteralPath $log
        }
    }
}
if ($Suite -in 'all','live') {
    Invoke-Observer 'profile-app.exe' 'startup' '--startup'
    Invoke-Observer 'profile-app.exe' 'live' "$Seconds"
}
if ($Suite -in 'all','stability') {
    Invoke-Observer 'stability.exe' 'stability' "$SoakSeconds"
}
