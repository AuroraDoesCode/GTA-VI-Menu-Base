# Downloads source-only development dependencies. Does not install anything into GTA IV.
$ErrorActionPreference = 'Stop'
$Root = Split-Path $PSScriptRoot -Parent
$ThirdParty = Join-Path $Root 'third_party'

function Get-SourceZip([string]$Uri,[string]$Destination,[string]$RequiredFile) {
    if (Test-Path (Join-Path $Destination $RequiredFile)) {
        Write-Host "Already installed: $Destination"
        return
    }
    if (Test-Path $Destination) { throw "Incomplete dependency directory: $Destination. Move it aside before retrying." }
    $Temp = Join-Path ([System.IO.Path]::GetTempPath()) ([Guid]::NewGuid().ToString())
    New-Item -ItemType Directory $Temp | Out-Null
    try {
        $Zip = Join-Path $Temp 'source.zip'
        Invoke-WebRequest -Uri $Uri -OutFile $Zip -UseBasicParsing
        $Unpack = Join-Path $Temp 'unpack'
        Expand-Archive -LiteralPath $Zip -DestinationPath $Unpack
        $Dirs = @(Get-ChildItem -Directory -LiteralPath $Unpack)
        if ($Dirs.Count -ne 1 -or !(Test-Path (Join-Path $Dirs[0].FullName $RequiredFile))) {
            throw "Unexpected dependency archive layout: $Uri"
        }
        Move-Item -LiteralPath $Dirs[0].FullName -Destination $Destination
        Write-Host "Installed source dependency: $Destination"
    } finally { Remove-Item -LiteralPath $Temp -Recurse -Force }
}

New-Item -ItemType Directory -Force $ThirdParty | Out-Null
Get-SourceZip 'https://github.com/violetfrost/gtaiv-scripthook-sdk/archive/c2a3b386356172aa2132b36a88bef40b0ed7f239.zip' (Join-Path $ThirdParty 'gtaiv-scripthook-sdk') 'ScriptHook/ScriptThread.h'
Get-SourceZip 'https://github.com/ocornut/imgui/archive/refs/tags/v1.91.9b.zip' (Join-Path $ThirdParty 'imgui') 'imgui.cpp'
$LuaDestination = Join-Path $ThirdParty 'lua-5.4.9'
if (!(Test-Path (Join-Path $LuaDestination 'src/lua.h'))) {
    if (Test-Path $LuaDestination) { throw "Incomplete Lua directory: $LuaDestination. Move it aside before retrying." }
    $Temp = Join-Path ([System.IO.Path]::GetTempPath()) ([Guid]::NewGuid().ToString())
    New-Item -ItemType Directory $Temp | Out-Null
    try {
        $Archive = Join-Path $Temp 'lua-5.4.9.tar.gz'
        Invoke-WebRequest -Uri 'https://www.lua.org/ftp/lua-5.4.9.tar.gz' -OutFile $Archive -UseBasicParsing
        $Hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $Archive).Hash.ToLowerInvariant()
        if ($Hash -ne '2335b6c582a52654f94612bf10d2f4672805d05329aa6568b1d8cd9e5c6fb8e6') { throw 'Lua source checksum mismatch.' }
        & tar.exe -xzf $Archive -C $Temp
        if ($LASTEXITCODE -ne 0 -or !(Test-Path (Join-Path $Temp 'lua-5.4.9/src/lua.h'))) { throw 'Lua source extraction failed.' }
        Move-Item -LiteralPath (Join-Path $Temp 'lua-5.4.9') -Destination $LuaDestination
        Write-Host "Installed Lua 5.4.9 source: $LuaDestination"
    } finally { Remove-Item -LiteralPath $Temp -Recurse -Force }
}
Write-Host 'Development dependencies ready. No runtime DLLs or game files were changed.'
