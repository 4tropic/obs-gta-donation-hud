param(
    [string]$ZigExe = "$PSScriptRoot\_deps\zig\zig.exe",
    [string]$OutDir = "$PSScriptRoot\dist"
)

$ErrorActionPreference = "Stop"

if (-not (Test-Path $ZigExe)) {
    $cmd = Get-Command $ZigExe -ErrorAction SilentlyContinue
    if ($cmd) {
        $ZigExe = $cmd.Source
    } else {
        throw "Zig compiler not found at: $ZigExe"
    }
}

New-Item -ItemType Directory -Force -Path "$PSScriptRoot\_deps" | Out-Null
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$ObsLib = "$PSScriptRoot\_deps\obs.lib"
Write-Host "Generating import library: $ObsLib"
& $ZigExe dlltool -m i386:x86-64 -d "$PSScriptRoot\src\obs.def" -l $ObsLib
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$OutDll = "$OutDir\gta-donation-hud.dll"
Write-Host "Compiling $OutDll ..."
& $ZigExe c++ `
    -target x86_64-windows-gnu `
    -shared `
    -O2 `
    -std=c++17 `
    -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -DNOMINMAX `
    -I"$PSScriptRoot\src" `
    "$PSScriptRoot\src\plugin.cpp" `
    "$PSScriptRoot\src\hud_renderer.cpp" `
    "$PSScriptRoot\src\net_clients.cpp" `
    $ObsLib `
    -lwinhttp -lgdiplus -lwinmm -luser32 -lgdi32 `
    -static-libgcc -static-libstdc++ `
    -o $OutDll

if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Build succeeded: $OutDll"
