param([int]$Jobs = 4, [ValidatePattern('^[D-Zd-z]$')][string]$Drive = 'Z', [switch]$Test)
$ErrorActionPreference = 'Stop'

$Drive = $Drive.ToUpperInvariant()
$cmakeCommand = Get-Command cmake -ErrorAction SilentlyContinue
if ($cmakeCommand) {
    $cmakePath = $cmakeCommand.Source
} else {
    $portableName = 'cmake-3.31.8-windows-x86_64'
    $portableRoot = Join-Path $env:TEMP 'SmartNotes-tools'
    $cmakePath = Join-Path $portableRoot "$portableName\bin\cmake.exe"
    if (!(Test-Path -LiteralPath $cmakePath)) {
        throw 'Установите CMake 3.24 или новее и добавьте cmake в PATH.'
    }
}
if ($cmakePath -match '[^\x00-\x7F]') { throw 'Установите CMake в каталог без кириллицы.' }
if (!(Get-Command g++ -ErrorAction SilentlyContinue)) { throw 'Добавьте MinGW g++ в PATH.' }
$ownsDrive = $false
if (Test-Path "${Drive}:\") {
    throw "Диск ${Drive}: занят. Выберите свободную букву, например: .\Build.ps1 -Drive Y"
} else {
    & subst.exe "${Drive}:" $PSScriptRoot
    if ($LASTEXITCODE -ne 0) { throw 'Не удалось создать временный путь для сборки.' }
    $ownsDrive = $true
}
$buildName = if ($Drive -eq 'Z') { 'build-ascii' } else { "build-ascii-$Drive" }
try {
    $sourcePath = "${Drive}:/"
    $buildPath = "${Drive}:/$buildName"
    & $cmakePath -S $sourcePath -B $buildPath -G 'MinGW Makefiles' -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
    if ($LASTEXITCODE -ne 0) { throw 'Не удалось настроить CMake.' }
    & $cmakePath --build $buildPath -j $Jobs
    if ($LASTEXITCODE -ne 0) { throw 'Не удалось собрать SmartNotes.' }
    if ($Test) {
        $ctestPath = Join-Path (Split-Path -Parent $cmakePath) 'ctest.exe'
        & $ctestPath --test-dir $buildPath --output-on-failure -j $Jobs
        if ($LASTEXITCODE -ne 0) { throw 'Не все тесты пройдены.' }
    }
} finally {
    if ($ownsDrive) { & subst.exe "${Drive}:" /D }
}
Write-Host "Сборка завершена. Из корня проекта выполните: .\$buildName\SmartNotes.exe"
