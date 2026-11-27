param(
    [ValidateSet("all","server","client","clean")]
    [string]$Target = "all",
    [ValidateSet("Debug","Release")]
    [string]$BuildType = "Release"
)

$ErrorActionPreference = "Stop"
$RootDir    = Split-Path -Parent $MyInvocation.MyCommand.Path
$BuildRoot  = Join-Path $RootDir "build"
$Jobs       = [Environment]::ProcessorCount

function Build-Server {
    Write-Host ">>> Сборка сервера ($BuildType)"
    cmake -S "$RootDir\server" -B "$BuildRoot\server" -DCMAKE_BUILD_TYPE=$BuildType
    if ($LASTEXITCODE -ne 0) { throw "CMake configure (server) failed" }
    cmake --build "$BuildRoot\server" --config $BuildType --parallel $Jobs
    if ($LASTEXITCODE -ne 0) { throw "Build (server) failed" }
}

function Build-Client {
    Write-Host ">>> Сборка клиента ($BuildType)"
    cmake -S "$RootDir\client" -B "$BuildRoot\client" -DCMAKE_BUILD_TYPE=$BuildType
    if ($LASTEXITCODE -ne 0) { throw "CMake configure (client) failed" }
    cmake --build "$BuildRoot\client" --config $BuildType --parallel $Jobs
    if ($LASTEXITCODE -ne 0) { throw "Build (client) failed" }
}

switch ($Target) {
    "all"    { Build-Server; Build-Client }
    "server" { Build-Server }
    "client" { Build-Client }
    "clean"  {
        if (Test-Path $BuildRoot) { Remove-Item -Recurse -Force $BuildRoot }
        Write-Host ">>> Очищено $BuildRoot"
    }
}

Write-Host ">>> Готово. Бинарники: $BuildRoot\{server,client}\bin"