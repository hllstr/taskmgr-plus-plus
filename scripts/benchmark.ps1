# SPDX-License-Identifier: GPL-3.0-only
# Run from a clone with the v1.0.0 tag. Build this branch with -Tests first.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$BaselineExe,
    [string]$PriorExe,
    [switch]$IncludePrior,
    [string]$Phase6Exe,
    [switch]$IncludePhase6,
    [string]$Phase14Exe,
    [switch]$IncludePhase14,
    [ValidateRange(1,10)][int]$ReplayRounds = 1,
    [switch]$Concurrent,
    [ValidateRange(5,300)][int]$Seconds = 15,
    [ValidateSet('all','replay','render','memory','live','idle','stability')][string[]]$Suite = 'all',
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
# Earlier experimental revisions are optional. Their release-mode binaries were experimental.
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
if ($IncludePhase6 -or $Phase6Exe) {
    $revisions.phase6 = '7801743354d9321f4462d927e17333f44c900acd'
}
if ($Phase6Exe) {
    $phase6 = (Resolve-Path -LiteralPath $Phase6Exe).Path
    if ((Get-FileHash -LiteralPath $phase6).Hash -ne 'D24E4F14BA7FD171961F992AFA5F3C16D5E8882C8BA57CC9F62AE706114384AD') {
        throw 'Unexpected Phase 6 executable.'
    }
    $executables.phase6 = $phase6
} elseif ($IncludePhase6) {
    Initialize-Reference 'phase6'
    $executables.phase6 = Join-Path $bins.phase6 'Taskmgr++.exe'
}
if ($IncludePhase14 -or $Phase14Exe) {
    $revisions.phase14 = 'a16d84412d0635a58debcfe91a0280140b673cf9'
}
if ($Phase14Exe) {
    $phase14 = (Resolve-Path -LiteralPath $Phase14Exe).Path
    if ((Get-FileHash -LiteralPath $phase14).Hash -ne '074BC09E5F5C42B8FCBAC6520B7F54ADD9E2761EA941DDE6C84BF1BA4CF1AB0D') {
        throw 'Unexpected Phase 14 executable.'
    }
    $executables.phase14 = $phase14
} elseif ($IncludePhase14) {
    Initialize-Reference 'phase14'
    $executables.phase14 = Join-Path $bins.phase14 'Taskmgr++.exe'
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

# Isolate the allocation probe from every production and timing build.
# Instrument the generated translation unit and native adapter identically.
function Invoke-MemoryProbe([string]$Side) {
    $dir = Join-Path $run $Side
    $sourceRoot = Split-Path -Parent $bins[$Side]
    Copy-Item -LiteralPath (Join-Path $sourceRoot 'src') -Destination $dir -Recurse
    $testDir = New-Item -ItemType Directory -Path (Join-Path $dir 'tests')
    Copy-Item -LiteralPath (Join-Path $root 'tests/memory_bench.h') -Destination (Join-Path $testDir.FullName 'bench.h')
    $flags = @('-std=c17','-O2','-D_WIN32_WINNT=0x0A00','-include',(Join-Path $root 'tests/track_alloc.h'),
               '-ffunction-sections','-fdata-sections')
    $obj = Join-Path $dir 'probe-core.o'
    $exe = Join-Path $dir 'memory.exe'
    clang @flags -iquote $bins[$Side] -c (Join-Path $root 'tests/probe_stack.c') -o $obj
    if ($LASTEXITCODE) { throw "Failed to instrument Goose for $Side." }
    clang @flags -Wall -DBENCH -mwindows -municode "-I$($bins[$Side])" (Join-Path $dir 'src/host.c') `
        $obj (Join-Path $bins[$Side] 'resources.o') -o $exe '-Wl,--gc-sections' '-Wl,--stack,4194304' -s -static `
        -luser32 -lgdi32 -ladvapi32 -lshell32 -lpsapi -lpdh -lws2_32 -liphlpapi -lwtsapi32 -lwevtapi -lsetupapi
    if ($LASTEXITCODE) { throw "Failed to instrument the adapter for $Side." }
    $p = Start-Process -FilePath $exe -WorkingDirectory $dir -WindowStyle Hidden -Wait -PassThru
    if ($p.ExitCode) { throw "Memory probe failed for $Side." }
    $lines = @(Get-Content -LiteralPath (Join-Path $dir 'memory.log'))
    if ($lines.Count -ne 4 -or $lines[0] -notmatch '^stage=idle ' -or $lines[1] -notmatch '^phase=view loops=100 ' -or
        $lines[2] -notmatch '^phase=sample loops=20 ' -or $lines[3] -notmatch '^stage=return ') {
        throw "Incomplete memory probe for $Side."
    }
    Write-Output "$Side memory"
    $lines
}

$replay = 'all' -in $Suite -or 'replay' -in $Suite
$render = 'all' -in $Suite -or 'render' -in $Suite
$memory = 'all' -in $Suite -or 'memory' -in $Suite
if ($replay -or $render -or $memory) {
    $tag = git -C $root rev-parse 'v1.0.0^{commit}'
    if ($tag -ne $revisions.base) { throw 'Unexpected v1.0.0 tag.' }
    foreach ($side in $revisions.Keys) {
        Initialize-Reference $side
        Push-Location -LiteralPath (Split-Path -Parent $bins[$side])
        try {
            if ($replay) {
                $drivers = @('replay','panels','sensor_replay')
                if ($side -ne 'base') { $drivers += 'grid_bench' }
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
    foreach ($test in 'panels','sensor_replay','grid_bench','replay','render') {
        if (!$replay -and $test -ne 'render') { continue }
        if (!$render -and $test -eq 'render') { continue }
        $tool = if ($test -eq 'render') { 'bench.exe' } else { "$test.exe" }
        $signature = $null
        $iteration = 0
        # Rotate first position between balanced forward / reverse blocks.
        $order = @($sides)
        if ($test -notin 'panels','sensor_replay') {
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
                $expectedCount = @{panels = 24; sensor_replay = 1; grid_bench = 1; replay = 7}
                if ($hashes.Count -ne $expectedCount[$test]) { throw "Incomplete $test." }
                $key = $hashes -join ','
                if (!$signature) { $signature = $key }
                if ($signature -ne $key) { throw "$test mismatch in $side." }
            }
            Get-Content -LiteralPath $log
        }
    }
}
if ($memory) {
    foreach ($side in $sides) { Invoke-MemoryProbe $side }
}
if ('all' -in $Suite -or 'live' -in $Suite) {
    Invoke-Observer 'profile-app.exe' 'startup' '--startup'
    Invoke-Observer 'profile-app.exe' 'live' "$Seconds"
}
# A separate repeat omits the remaining live stages and reverses launch order.
if ('idle' -in $Suite) {
    [array]::Reverse($sides)
    try { Invoke-Observer 'profile-app.exe' 'idle' "--idle $Seconds" }
    finally { [array]::Reverse($sides) }
}
if ('all' -in $Suite -or 'stability' -in $Suite) {
    Invoke-Observer 'stability.exe' 'stability' "$SoakSeconds"
}
