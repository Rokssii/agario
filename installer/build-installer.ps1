# Собирает Agario-1.0.0-Setup.exe.
# Сначала должны быть собраны agar_client.exe и agar_server.exe
# (конфигурация x64-Release). Скрипт сам находит компилятор Inno Setup
# и каталог библиотек Visual C++.

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$bin = Join-Path $root "out\build\x64-Release\bin"

foreach ($name in @("agar_client.exe", "agar_server.exe")) {
    $path = Join-Path $bin $name
    if (-not (Test-Path $path)) {
        throw "Нет $path. Сначала соберите x64-Release."
    }
}

$isccCandidates = @(
    "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe",
    "$env:ProgramFiles\Inno Setup 6\ISCC.exe",
    "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe"
)
$iscc = $isccCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) {
    throw "Не найден ISCC.exe. Установите Inno Setup 6."
}

$crt = Get-ChildItem "${env:ProgramFiles}\Microsoft Visual Studio\*\*\VC\Redist\MSVC\*\x64\Microsoft.VC145.CRT\vcruntime140.dll" -ErrorAction SilentlyContinue |
    Select-Object -First 1
if (-not $crt) {
    throw "Не найден каталог Microsoft.VC145.CRT в Visual Studio."
}
$crtDir = $crt.DirectoryName

& $iscc "/DBinDir=$bin" "/DCrtDir=$crtDir" (Join-Path $PSScriptRoot "agario.iss")
if ($LASTEXITCODE -ne 0) {
    throw "ISCC завершился с кодом $LASTEXITCODE"
}

Write-Host "Готово: $root\out\installer\Agario-1.0.0-Setup.exe"
