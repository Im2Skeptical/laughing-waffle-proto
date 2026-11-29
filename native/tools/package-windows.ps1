param(
    [ValidateSet('optimized', 'optimized-clang')]
    [string]$Preset = 'optimized'
)

$ErrorActionPreference = 'Stop'
& "$PSScriptRoot/bootstrap-windows.ps1" -WithClang:($Preset -eq 'optimized-clang')
. "$PSScriptRoot/env.ps1"
Push-Location (Split-Path -Parent $PSScriptRoot)
try {
    & cmake --preset $Preset
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed ($LASTEXITCODE)" }
    & cmake --build --preset $Preset --target waffle_full_game
    if ($LASTEXITCODE -ne 0) { throw "Windows Full game package failed ($LASTEXITCODE)" }
} finally {
    Pop-Location
}
