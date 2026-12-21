# SPDX-License-Identifier: GPL-3.0-only
# Run after build.ps1. Instrument the host and the generated Goose translation
# unit together. All fixtures are local console programs with synthetic input.
[CmdletBinding()]
param([string]$ToolchainBin)
$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
try {
    if ($ToolchainBin) { $env:Path = (Resolve-Path -LiteralPath $ToolchainBin).Path + ';' + $env:Path }
    if (!(Test-Path -LiteralPath 'build/core.c')) { throw 'Run build.ps1 first.' }
    $out = 'build/sanitized'
    New-Item -ItemType Directory -Force -Path $out | Out-Null
    $flags = @('-std=c17','-O1','-g','-fno-omit-frame-pointer','-fsanitize=address,undefined','-fno-sanitize-recover=all')
    $libs = @('-luser32','-lgdi32','-ladvapi32','-lshell32','-lpsapi','-lpdh','-lws2_32',
        '-liphlpapi','-lwtsapi32','-lwevtapi','-lsetupapi')
    clang @flags -c build/core.c -o "$out/core.o"
    if ($LASTEXITCODE) { throw 'Goose core instrumentation failed.' }
    foreach ($name in 'names','panels','sensor_replay','grid_bench','replay') {
        clang @flags -Wall -iquote src -Ibuild "tests/$name.c" "$out/core.o" build/resources.o `
            '-Wl,--gc-sections' '-Wl,--stack,4194304' @libs -o "$out/$name.exe"
        if ($LASTEXITCODE) { throw "Driver build failed for $name." }
        & "$out/$name.exe"
        if ($LASTEXITCODE) { throw "$name failed with status $LASTEXITCODE." }
    }
} finally { Pop-Location }
