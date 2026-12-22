# SPDX-License-Identifier: GPL-3.0-only
# Match only deterministic outputs. The drivers also emit timings.
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
try {
    $baseline = Get-Content -LiteralPath 'tests/phase22-digests.txt'
    foreach ($driver in 'panels','grid_bench','replay','sensor_replay') {
        $expected = @(foreach ($line in $baseline) {
            if ($line -cmatch "^$driver ([a-f0-9]+)$") { $Matches[1] }
        })
        if (!$expected.Count) { throw "Missing $driver baseline." }
        $lines = & ".\build\$driver.exe"
        if ($LASTEXITCODE) { throw "$driver failed ($LASTEXITCODE)." }
        $actual = @(foreach ($line in $lines) {
            if ($line -cmatch '\bdigest=([a-f0-9]+)\b') { $Matches[1] }
        })
        if ($actual.Count -ne $expected.Count) { throw "Incomplete or unexpected $driver output." }
        for ($i = 0; $i -lt $expected.Count; $i++) {
            if ($actual[$i] -cne $expected[$i]) {
                throw "$driver case $i expected $($expected[$i]), got $($actual[$i])."
            }
        }
        Write-Output "$driver matched $($expected.Count) Phase 22 signatures"
    }
} finally { Pop-Location }
