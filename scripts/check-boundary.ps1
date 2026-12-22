# SPDX-License-Identifier: GPL-3.0-only
# Check direct call chains in the production translation unit. Indirect
# callbacks and OS-triggered reentry require separate runtime review.
$ErrorActionPreference = 'Stop'
Push-Location (Split-Path -Parent $PSScriptRoot)
try {
    $imports = @{}
    $exports = @{}
    foreach ($file in Get-ChildItem -Path src -Filter '*.goose') {
        foreach ($line in Get-Content -LiteralPath $file.FullName) {
            if ($line -match '^\s*(extern|export)\s+fn\s+(\w+)\s*\(') {
                if ($Matches[1] -eq 'extern') { $imports[$Matches[2]] = $true }
                else { $exports[$Matches[2]] = $true }
            }
        }
    }
    $calls = @{}
    $name = ''
    clang -std=c17 -Ibuild -S -emit-llvm -O0 -Xclang -femit-all-decls src/host.c -o - |
        Select-String -Pattern '^define |^  .*call .*@' | ForEach-Object {
            if ($_.Line -match '@([\w.]+)\(') {
                $callee = $Matches[1]
                if ($_.Line.StartsWith('define ')) {
                    $name = $callee
                    $calls[$name] = @{}
                } elseif ($name) {
                    $calls[$name][$callee] = $true
                }
            }
        }
    if ($LASTEXITCODE -or !$calls.Count -or !$imports.Count -or !$exports.Count) {
        throw 'Incomplete host graph. Build first and check the Clang version.'
    }
    $found = 0
    # ETW runs on its own thread. scanDefault holds the Windows process heap
    # lock. Neither context may enter Goose, even through a native helper.
    $native = @('accountEvent', 'consumeTrace', 'scanDefault', 'seeWindow', 'detachTraffic')
    foreach ($entry in (@($imports.Keys) + $native)) {
        if (!$calls.ContainsKey($entry)) { throw "Missing host definition for $entry" }
        $queue = [System.Collections.Generic.Queue[string]]::new()
        $queue.Enqueue($entry)
        $paths = @{$entry = $entry}
        while ($queue.Count) {
            $node = $queue.Dequeue()
            foreach ($target in $calls[$node].Keys) {
                if ($paths.ContainsKey($target)) { continue }
                $paths[$target] = $paths[$node] + ' -> ' + $target
                $allocates = $entry -eq 'scanDefault' -and
                    $target -in @('malloc','calloc','realloc','free','HeapAlloc','HeapReAlloc','HeapFree')
                if ($exports.ContainsKey($target) -or $allocates) {
                    Write-Output $paths[$target]
                    $found++
                } elseif ($calls.ContainsKey($target)) {
                    $queue.Enqueue($target)
                }
            }
        }
    }
    Write-Output "Externs $($imports.Count), exports $($exports.Count), native roots $($native.Count), forbidden paths $found"
    if ($found) { throw 'Unsafe direct call across the runtime or heap lock boundary.' }
} finally { Pop-Location }
