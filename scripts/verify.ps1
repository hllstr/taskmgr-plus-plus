# SPDX-License-Identifier: GPL-3.0-only
[CmdletBinding()]
param([switch]$Full)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$bin = Join-Path $root 'build'
$exe = Join-Path $bin 'Taskmgr++.exe'
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) {
    throw 'Run .\build.ps1 -Tests first.'
}

$licenseHash = '3972DC9744F6499F0F9B2DBF76696F2AE7AD8AF9B23DDE66D6AF86C9DFB36986'
if ((Get-FileHash -LiteralPath (Join-Path $root 'LICENSE')).Hash -ne $licenseHash) {
    throw 'Unexpected GPLv3 license text. Check the original bytes and line endings.'
}
# Check the exact resource payloads even with a standalone binary.
$latin1 = [Text.Encoding]::GetEncoding(28591)
$binary = $latin1.GetString([IO.File]::ReadAllBytes($exe))
foreach ($file in 'LICENSE','licenses/Goose-Apache-2.0.txt','licenses/LLVM.txt','licenses/MinGW-w64-runtime.txt') {
    $text = $latin1.GetString([IO.File]::ReadAllBytes((Join-Path $root $file)))
    if (!$text -or $binary.IndexOf($text, [StringComparison]::Ordinal) -lt 0) {
        throw "Missing or outdated license resource in the executable ($file)"
    }
}
$info = (Get-Item -LiteralPath $exe).VersionInfo
if ($info.CompanyName -cne 'hllstr' -or $info.LegalCopyright -cnotlike '*hllstr and contributors' -or
    $info.Comments -cne 'Designed and developed by hllstr') {
    throw 'Unexpected developer credit in Windows version information.'
}
$version = $info.ProductVersion
Write-Output "Taskmgr++ $version, four embedded license texts verified"

function Invoke-LocalCheck([string] $Name) {
    $path = Join-Path $bin $Name
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing $Name. Build with -Tests." }
    $proc = Start-Process -FilePath $path -WorkingDirectory $bin -WindowStyle Hidden -Wait -PassThru
    if ($proc.ExitCode -ne 0) { throw "$Name failed with exit code $($proc.ExitCode)" }
    Write-Output "$Name passed"
}

Invoke-LocalCheck 'smoke.exe'
if ($Full) {
    Invoke-LocalCheck 'names.exe'
    Invoke-LocalCheck 'checks.exe'
    $log = Join-Path $bin 'checks.log'
    if (!(Select-String -LiteralPath $log -Pattern '^Failures: 0$' -Quiet)) {
        throw 'The QA run did not complete successfully.'
    }
    $total = @(Select-String -LiteralPath $log -Pattern '^PASS ').Count
    Write-Output "$total assertions passed"
}
