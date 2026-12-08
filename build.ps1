# Сборка всего дерева из корневого CMakeLists.txt.
# Раньше скрипт конфигурировал server/ и client/ по отдельности, но это не
# самостоятельные проекты: общая библиотека протокола подключается сверху.
param(
    [ValidateSet("all","server","client","test","clean")]
    [string]$Target = "all",
    [ValidateSet("Debug","Release")]
    [string]$BuildType = "Release"
)

$ErrorActionPreference = "Stop"
$RootDir   = Split-Path -Parent $MyInvocation.MyCommand.Path
$BuildRoot = Join-Path $RootDir "build\cmake"
$Jobs      = [Environment]::ProcessorCount

if ($Target -eq "clean") {
    if (Test-Path (Join-Path $RootDir "build")) {
        Remove-Item -Recurse -Force (Join-Path $RootDir "build")
    }
    Write-Host ">>> Очищено $(Join-Path $RootDir 'build')"
    exit 0
}

$Server = "ON"
$Client = "ON"
$Tests  = "ON"
switch ($Target) {
    "server" { $Client = "OFF" }
    "client" { $Server = "OFF"; $Tests = "OFF" }
    "test"   { $Server = "OFF"; $Client = "OFF" }
}

Write-Host ">>> Конфигурация ($BuildType) server=$Server client=$Client tests=$Tests"
cmake -S $RootDir -B $BuildRoot `
    -DBUILD_SERVER=$Server -DBUILD_CLIENT=$Client -DBUILD_TESTS=$Tests
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }

cmake --build $BuildRoot --config $BuildType --parallel $Jobs
if ($LASTEXITCODE -ne 0) { throw "Build failed" }

Write-Host ">>> Готово. Бинарники: $BuildRoot\bin (у Visual Studio ещё и подкаталог $BuildType)"
