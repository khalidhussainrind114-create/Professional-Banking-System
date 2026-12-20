$ErrorActionPreference = "Stop"

Write-Host "Aurelia Banking System - Windows Qt 6 build" -ForegroundColor Cyan

if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    throw "CMake was not found. Install CMake and add it to PATH."
}

if (-not $env:Qt6_DIR -and -not $env:CMAKE_PREFIX_PATH) {
    Write-Host 'Example: $env:Qt6_DIR = "C:\Qt\6.8.3\mingw_64\lib\cmake\Qt6"' -ForegroundColor Yellow
    throw "Set Qt6_DIR or CMAKE_PREFIX_PATH to your Qt 6 kit before building."
}

# Respect an explicitly selected generator. Otherwise use Ninja when available.
$GeneratorArgs = @()
if ($env:CMAKE_GENERATOR) {
    $GeneratorArgs = @("-G", $env:CMAKE_GENERATOR)
} elseif (Get-Command ninja -ErrorAction SilentlyContinue) {
    $GeneratorArgs = @("-G", "Ninja")
}

$QtArgs = @()
if ($env:Qt6_DIR) {
    $QtArgs = @("-DQt6_DIR=$env:Qt6_DIR")
} else {
    $QtArgs = @("-DCMAKE_PREFIX_PATH=$env:CMAKE_PREFIX_PATH")
}

cmake -S . -B build @GeneratorArgs -DCMAKE_BUILD_TYPE=Release -DBUILD_DESKTOP=ON @QtArgs
if ($LASTEXITCODE -ne 0) { throw "CMake configuration failed. Check that the Qt kit and compiler match." }

cmake --build build --config Release --target banking_desktop banking_app banking_tests banking_reliability_tests banking_dsa_tests banking_migration_tests banking_validation_tests
if ($LASTEXITCODE -ne 0) { throw "Compilation failed." }

ctest --test-dir build -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw "One or more tests failed." }

$Exe = Join-Path (Get-Location) "build\banking_desktop.exe"
if (-not (Test-Path $Exe)) {
    $Exe = Join-Path (Get-Location) "build\Release\banking_desktop.exe"
}
if (-not (Test-Path $Exe)) {
    throw "The banking_desktop.exe target was not produced."
}

# Copy Qt runtime libraries and platform plugins beside the executable when
# the matching kit provides windeployqt.
if ($env:Qt6_DIR) {
    $QtRoot = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $env:Qt6_DIR))
    $DeployTool = Join-Path $QtRoot "bin\windeployqt.exe"
    if (Test-Path $DeployTool) {
        Write-Host "Deploying Qt runtime dependencies..." -ForegroundColor Cyan
        & $DeployTool --compiler-runtime $Exe
        if ($LASTEXITCODE -ne 0) { throw "windeployqt failed to deploy runtime dependencies." }
    } else {
        Write-Host "windeployqt was not found; run from the matching Qt kit environment." -ForegroundColor Yellow
    }
}

Write-Host "Build and tests completed. Launching Aurelia..." -ForegroundColor Green
& $Exe
