# Сборка HoverGrid16 (Windows x64, Release)
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    $vsCmake = "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
    if (Test-Path $vsCmake) {
        $env:PATH = "$vsCmake;$env:PATH"
    } else {
        throw "CMake не найден. Установите CMake 3.22+ или Visual Studio 2022 с C++ workload."
    }
}

cmake -B build -A x64
cmake --build build --config Release --parallel

Write-Host ""
Write-Host "Готово:"
Write-Host "  VST3:       build\HoverGrid16_artefacts\Release\VST3\HoverGrid16.vst3"
Write-Host "  Standalone: build\HoverGrid16_artefacts\Release\Standalone\HoverGrid16.exe"
