$ErrorActionPreference = "Stop"

Add-Type -AssemblyName System.Windows.Forms

$projectRoot = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$version = "1.1.0"

function Show-Error([string]$message) {
    [System.Windows.Forms.MessageBox]::Show(
        $message,
        "Biegai Osnildo - Pacote nao criado",
        [System.Windows.Forms.MessageBoxButtons]::OK,
        [System.Windows.Forms.MessageBoxIcon]::Error
    ) | Out-Null
    throw $message
}

function Read-CacheValue([string[]]$cacheLines, [string]$name) {
    $escaped = [Regex]::Escape($name)
    $line = $cacheLines | Where-Object { $_ -match "^${escaped}:[^=]+=" } | Select-Object -First 1
    if (-not $line) {
        return $null
    }
    return ($line -replace "^[^=]+=", "").Trim()
}

$dialog = New-Object System.Windows.Forms.OpenFileDialog
$dialog.Title = "Selecione o CMakeCache.txt da compilacao RELEASE"
$dialog.Filter = "CMakeCache.txt|CMakeCache.txt"
$dialog.FileName = "CMakeCache.txt"
$dialog.InitialDirectory = $projectRoot
$dialog.CheckFileExists = $true

if ($dialog.ShowDialog() -ne [System.Windows.Forms.DialogResult]::OK) {
    exit 0
}

$cachePath = $dialog.FileName
$buildDir = Split-Path -Parent $cachePath
$cacheLines = Get-Content -LiteralPath $cachePath
$buildType = Read-CacheValue $cacheLines "CMAKE_BUILD_TYPE"
$configurationTypes = Read-CacheValue $cacheLines "CMAKE_CONFIGURATION_TYPES"

if ($buildType -and $buildType -ne "Release") {
    Show-Error "A pasta escolhida foi compilada como '$buildType'. No Qt Creator, troque Debug para Release, compile e execute este gerador novamente."
}

if (-not $buildType -and -not $configurationTypes) {
    Show-Error "Nao foi possivel confirmar que a compilacao escolhida e Release."
}

$cmakeCommand = Read-CacheValue $cacheLines "CMAKE_COMMAND"
if (-not $cmakeCommand -or -not (Test-Path -LiteralPath $cmakeCommand)) {
    Show-Error "O CMake usado pelo Qt Creator nao foi encontrado."
}

$cxxCompiler = Read-CacheValue $cacheLines "CMAKE_CXX_COMPILER"
if (-not $cxxCompiler -or $cxxCompiler -notmatch "(?i)(mingw|g\+\+\.exe)") {
    Show-Error "Para gerar um pacote portatil sem instaladores adicionais, selecione no Qt Creator um kit Desktop Qt 6 MinGW 64-bit em modo Release."
}

$qt6Directory = Read-CacheValue $cacheLines "Qt6_DIR"
if (-not $qt6Directory) {
    Show-Error "A instalacao do Qt 6 nao foi encontrada no CMakeCache.txt selecionado."
}

$qtRoot = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $qt6Directory))
$winDeployQt = Join-Path $qtRoot "bin\windeployqt.exe"
if (-not (Test-Path -LiteralPath $winDeployQt)) {
    Show-Error "O windeployqt.exe nao foi encontrado em: $winDeployQt"
}

Write-Host "Compilando a versao Release..."
& $cmakeCommand --build $buildDir --config Release --target BiegaiOsnildoApp
if ($LASTEXITCODE -ne 0) {
    Show-Error "A compilacao Release falhou. Verifique a aba Compile Output do Qt Creator."
}

$executables = Get-ChildItem -LiteralPath $buildDir -Filter "BiegaiOsnildoApp.exe" -File -Recurse |
    Sort-Object LastWriteTime -Descending

if ($configurationTypes) {
    $executables = $executables | Where-Object { $_.FullName -match "[\\/]Release[\\/]" }
}

$applicationExe = $executables | Select-Object -First 1
if (-not $applicationExe) {
    Show-Error "O executavel Release BiegaiOsnildoApp.exe nao foi encontrado."
}

$desktop = [Environment]::GetFolderPath("Desktop")
$packageName = "BiegaiOsnildo-Pronto-v$version"
$packageDir = Join-Path $desktop $packageName
$zipPath = Join-Path $desktop "$packageName.zip"

if ((Test-Path -LiteralPath $packageDir) -or (Test-Path -LiteralPath $zipPath)) {
    $stamp = Get-Date -Format "yyyyMMdd-HHmmss"
    $packageName = "$packageName-$stamp"
    $packageDir = Join-Path $desktop $packageName
    $zipPath = Join-Path $desktop "$packageName.zip"
}

New-Item -ItemType Directory -Path $packageDir | Out-Null
$destinationExe = Join-Path $packageDir "BiegaiOsnildoApp.exe"
Copy-Item -LiteralPath $applicationExe.FullName -Destination $destinationExe

Write-Host "Copiando bibliotecas do Qt e o driver SQLite..."
& $winDeployQt --release --no-translations --compiler-runtime $destinationExe
if ($LASTEXITCODE -ne 0) {
    Show-Error "O windeployqt nao conseguiu preparar as bibliotecas do aplicativo."
}

$requiredFiles = @(
    "BiegaiOsnildoApp.exe",
    "Qt6Core.dll",
    "Qt6Gui.dll",
    "Qt6Widgets.dll",
    "Qt6Sql.dll",
    "platforms\qwindows.dll",
    "sqldrivers\qsqlite.dll"
)

foreach ($relativePath in $requiredFiles) {
    $fullPath = Join-Path $packageDir $relativePath
    if (-not (Test-Path -LiteralPath $fullPath)) {
        Show-Error "O pacote ficou incompleto. Arquivo ausente: $relativePath"
    }
}

$instructions = Join-Path $projectRoot "deployment\LEIA-ME-PARA-O-PAI.txt"
Copy-Item -LiteralPath $instructions -Destination (Join-Path $packageDir "LEIA-ME.txt")
Set-Content -LiteralPath (Join-Path $packageDir "VERSAO.txt") -Value "Biegai Osnildo - versao $version" -Encoding UTF8

Write-Host "Compactando o pacote final..."
Compress-Archive -Path (Join-Path $packageDir "*") -DestinationPath $zipPath -CompressionLevel Optimal

[System.Windows.Forms.MessageBox]::Show(
    "Pacote criado com sucesso na Area de Trabalho:`n`n$zipPath`n`nEnvie esse ZIP completo. O outro computador nao precisa ter Qt Creator.",
    "Biegai Osnildo - Pacote pronto",
    [System.Windows.Forms.MessageBoxButtons]::OK,
    [System.Windows.Forms.MessageBoxIcon]::Information
) | Out-Null

Start-Process explorer.exe -ArgumentList "/select,`"$zipPath`""
