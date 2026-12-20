# SPDX-License-Identifier: GPL-3.0-only
# Run from a clone with the v1.0.0 tag. Build this branch with -Tests first.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$BaselineExe,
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
foreach ($side in 'base','candidate') {
    $dir = Join-Path $run $side
    New-Item -ItemType Directory -Path $dir | Out-Null
    $exe = if ($side -eq 'base') { $original } else { $candidate }
    Copy-Item -LiteralPath $exe -Destination (Join-Path $dir 'Taskmgr++.exe')
    Copy-Item -LiteralPath (Join-Path $root 'assets/config.ini'),(Join-Path $root 'assets/themes') -Recurse -Destination $dir
    $hash = (Get-FileHash -LiteralPath (Join-Path $dir 'Taskmgr++.exe')).Hash
    if ($side -eq 'base' -and $hash -ne $expected) { throw 'The v1.0.0 copy changed.' }
    "$side $hash" | Add-Content -LiteralPath (Join-Path $run 'versions.log')
}

function Invoke-Observer([string]$Side, [string]$Tool, [string]$Label, [string]$Argument) {
    $dir = Join-Path $run $Side
    $log = Join-Path $dir "$Label.log"
    $options = @{
        FilePath = Join-Path $build $Tool
        WorkingDirectory = $dir
        WindowStyle = 'Hidden'
        RedirectStandardOutput = $log
        PassThru = $true
        Wait = $true
    }
    if ($Argument) { $options.ArgumentList = $Argument }
    Write-Output "$Side $Label"
    $process = Start-Process @options
    Get-Content -LiteralPath $log
    if ($process.ExitCode) { throw "$Side $Label failed with exit code $($process.ExitCode)" }
}

if ($Suite -in 'all','replay','render') {
    $reference = Join-Path $run 'reference'
    New-Item -ItemType Directory -Path $reference | Out-Null
    $archive = Join-Path $run 'reference.tar'
    $tag = git -C $root rev-parse 'v1.0.0^{commit}'
    if ($tag -ne '4966d336ed17ee85d2c6c6a929c9d9f56c85668b') { throw 'Unexpected v1.0.0 tag.' }
    git -C $root archive --format=tar v1.0.0 -o $archive
    if ($LASTEXITCODE) { throw 'Failed to archive reference.' }
    tar -xf $archive -C $reference
    if ($LASTEXITCODE) { throw 'Failed to extract reference.' }
    Push-Location -LiteralPath $reference
    try {
        & .\build.ps1 -Tests
        if ($LASTEXITCODE) { throw 'Failed to build reference.' }
        if ($Suite -in 'all','replay') {
            $driver = Join-Path $root 'tests/replay.c'
            clang -std=c17 -Wall -O2 -iquote src -Ibuild '-Wl,--gc-sections' '-Wl,--stack,4194304' -s -static `
                $driver build/core.o build/resources.o -o build/replay.exe -luser32 -lgdi32 -ladvapi32 `
                -lshell32 -lpsapi -lpdh -lws2_32 -liphlpapi -lwtsapi32 -lwevtapi -lsetupapi
            if ($LASTEXITCODE) { throw 'Failed to compile the common replay driver.' }
        }
    } finally { Pop-Location }
    foreach ($test in 'replay','render') {
        if ($Suite -notin 'all',$test) { continue }
        $tool = if ($test -eq 'render') { 'bench.exe' } else { 'replay.exe' }
        $signature = $null
        $iteration = 0
        foreach ($side in 'base','candidate','candidate','base') {
            $iteration++
            $dir = Join-Path $run $side
            $bin = if ($side -eq 'base') { Join-Path $reference 'build' } else { $build }
            $exe = Join-Path $dir $tool
            Copy-Item -LiteralPath (Join-Path $bin $tool) -Destination $exe -Force
            $log = Join-Path $dir "$test-$iteration.log"
            Write-Output "$side $test $iteration"
            if ($test -eq 'render') {
                $process = Start-Process -FilePath $exe -WorkingDirectory $dir -WindowStyle Hidden -Wait -PassThru
                if ($process.ExitCode) { throw 'Offscreen benchmark failed.' }
                Copy-Item -LiteralPath (Join-Path $dir 'bench.log') -Destination $log
            } else {
                & $exe | Set-Content -LiteralPath $log -Encoding ASCII
                if ($LASTEXITCODE) { throw 'Synthetic replay failed.' }
                $hashes = @(Select-String -LiteralPath $log -Pattern 'digest=([a-f0-9]{16})' |
                    ForEach-Object { $_.Matches[0].Groups[1].Value })
                if ($hashes.Count -ne 5) { throw 'Incomplete replay.' }
                $key = $hashes -join ','
                if (!$signature) { $signature = $key }
                if ($signature -ne $key) { throw 'Replay mismatch.' }
            }
            Get-Content -LiteralPath $log
        }
    }
}
if ($Suite -in 'all','live') {
    foreach ($side in 'base','candidate') { Invoke-Observer $side 'profile-app.exe' 'startup' '--startup' }
    foreach ($side in 'base','candidate') { Invoke-Observer $side 'profile-app.exe' 'live' "$Seconds" }
}
if ($Suite -in 'all','stability') {
    foreach ($side in 'base','candidate') { Invoke-Observer $side 'stability.exe' 'stability' "$SoakSeconds" }
}
