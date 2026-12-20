param([ValidateSet('Release','Debug')][string]$Configuration='Release')
$ErrorActionPreference='Stop'
$Root = Split-Path $PSScriptRoot -Parent
& (Join-Path $PSScriptRoot 'setup-deps.ps1')
cmake -S $Root -B (Join-Path $Root 'build') -G 'Visual Studio 17 2022' -A Win32
if($LASTEXITCODE -ne 0) { throw 'Configure failed.' }
cmake --build (Join-Path $Root 'build') --config $Configuration
if($LASTEXITCODE -ne 0) { throw 'Build failed.' }
ctest --test-dir (Join-Path $Root 'build') -C $Configuration --output-on-failure
if($LASTEXITCODE -ne 0) { throw 'Tests failed.' }
Write-Host "ASI: build/$Configuration/AuroraIV.asi"
