# SPDX-License-Identifier: GPL-3.0-only
param([string]$ToolchainBin,[switch]$Tests,[switch]$HeapProfile)
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
if ($ToolchainBin) { $env:Path = (Resolve-Path -LiteralPath $ToolchainBin).Path + ';' + $env:Path }
New-Item -ItemType Directory -Path build -Force | Out-Null
$env:GOOSE_HOME = Join-Path $PWD 'build\goose-home'
function Confirm-NativeExit { if ($LASTEXITCODE -ne 0) {throw "Native compiler failed ($LASTEXITCODE)"} }
# Embed shipped palettes so Ctrl+T also works with just the EXE.
$keys = 'Background Sidebar Panel Text Muted Bright Selection SelectionText Hover Accent Subtle Good Warning Critical HeatLow HeatMedium HeatHigh'.Split(' ')
$tables = foreach ($name in 'Carbon','Carbon Classic','Slate') {
    $fields = @{}
    foreach ($line in (Get-Content -LiteralPath "assets/themes/$name.ini")) {
        if ($line -match '^([a-zA-Z]+)=([0-9a-fA-F]{6})$') { $fields[$Matches[1]] = $Matches[2] }
    }
    $data = foreach ($key in $keys) {
        if ($fields.ContainsKey($key)) { '0x' + $fields[$key] } else { '0xffffffff' }
    }
    '{L"' + $name + '", {' + ($data -join ',') + '}},'
}
$labels = ($keys | ForEach-Object { 'L"' + $_ + '"' }) -join ','
$header = "static const W *const roleNames[] = {$labels};" + [Environment]::NewLine +
    'static const struct { const W *name; DWORD rgb[N(roleNames)]; } presets[] = {' +
    ($tables -join [Environment]::NewLine) + '};'
Set-Content -LiteralPath 'build/palettes.h' -Value $header -Encoding ASCII
# One dialog and action ID table for native dispatch and Goose menus.
$actions = foreach ($line in Get-Content -LiteralPath 'src/commands.goose') {
    if ($line -match '^let ([AD]_[A-Z_]+): i32 = ([0-9]+);$') {
        '    ' + ($Matches[1] -replace '^D_', '') + ' = ' + $Matches[2] + ','
    }
}
if (!$actions) { throw 'Missing Goose action IDs.' }
Set-Content -LiteralPath 'build/actions.h' -Value (@('enum {') + $actions + @('};')) -Encoding ASCII
goose check src/main.goose
Confirm-NativeExit
goose --standalone --header build/core.h -o build/core.c src/main.goose
Confirm-NativeExit
clang -std=c17 -O2 -ffunction-sections -fdata-sections -c build/core.c -o build/core.o
Confirm-NativeExit
windres -I assets -i assets/app.rc -O coff -o build/resources.o
Confirm-NativeExit
$flags = @('-std=c17','-Wall','-Ibuild','-O2','-municode','-mwindows','-Wl,--gc-sections','-Wl,--stack,4194304','-s','-static',
 'src/host.c','build/core.o','build/resources.o','-luser32','-lgdi32','-ladvapi32','-lshell32','-lpsapi','-lpdh','-lws2_32','-liphlpapi','-lwtsapi32','-lwevtapi','-lsetupapi')
clang @flags -o build/Taskmgr++.exe
Confirm-NativeExit
if ($HeapProfile) {
    $console = $flags | Where-Object { $_ -notin '-mwindows','-municode','src/host.c' }
    clang @console tests/sensor_compare.c -o build/sensor_compare.exe
    Confirm-NativeExit
    clang @console tests/sensor_cost.c -o build/sensor_cost.exe
    Confirm-NativeExit
    clang @flags -DHEAP_DIAG -DHEAP_LEGACY_QUERY -o build/profile-before.exe
    Confirm-NativeExit
    clang @flags -DHEAP_DIAG -o build/profile.exe
    Confirm-NativeExit
}
if ($Tests) {
    $replay = $flags | Where-Object { $_ -notin '-mwindows','-municode','src/host.c' }
    foreach ($test in 'replay','panels','grid_bench','names','sensor_replay') {
        clang @replay -iquote src "tests/$test.c" -o "build/$test.exe"
        Confirm-NativeExit
    }
    clang -mwindows -Os -s tests/dummy.c -o build/qa-child.exe
    Confirm-NativeExit
    clang -Wall -s -O2 tests/profile.c -o build/profile-app.exe -luser32 -lpsapi
    Confirm-NativeExit
    clang -Wall -s -O2 tests/stability.c -o build/stability.exe -luser32 -lpsapi
    Confirm-NativeExit
    clang -Wall -s -O2 tests/compare.c -o build/compare.exe -luser32 -lpsapi
    Confirm-NativeExit
    clang -s -O2 tests/smoke.c -o build/smoke.exe -luser32
    Confirm-NativeExit
    clang @flags -DQA -o build/checks.exe
    Confirm-NativeExit
    clang @flags -DBENCH -o build/bench.exe
    Confirm-NativeExit
}
Write-Output "Built $PWD\build\Taskmgr++.exe"
