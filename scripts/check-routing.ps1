# SPDX-License-Identifier: GPL-3.0-only
# Exercise only the pure routing paths. Keep the original exports in src intact.
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
try {
    $dir = (New-Item -ItemType Directory -Force -Path 'build/routing').FullName
    $utf8 = [Text.UTF8Encoding]::new($false)
    # Let Goose omit unrelated host entry points that require native callbacks.
    foreach ($file in Get-ChildItem -LiteralPath 'src' -Filter '*.goose' -File) {
        $code = [IO.File]::ReadAllText($file.FullName) -creplace '(?m)^export fn ', 'fn '
        [IO.File]::WriteAllText((Join-Path $dir $file.Name), $code, $utf8)
    }
    Copy-Item -Path 'tests/routing/*.goose' -Destination $dir -Force
    Set-Location -LiteralPath $dir
    goose run compare.goose --debug
    if ($LASTEXITCODE) { throw "Goose routing comparison failed ($LASTEXITCODE)." }
} finally { Pop-Location }
