# Configures, builds and tests FROM ZERO, then copies the result to dist\.
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot

# Use a portable toolchain in %LOCALAPPDATA%\fromzero-toolchain if one exists.
$tc = Join-Path $env:LOCALAPPDATA 'fromzero-toolchain'
if (Test-Path $tc) {
    Get-ChildItem $tc -Directory | ForEach-Object {
        $bin = if (Test-Path "$($_.FullName)\bin") { "$($_.FullName)\bin" } else { $_.FullName }
        $env:PATH = "$bin;$env:PATH"
    }
}

$cfg = @('-S', '.', '-B', 'build', '-DCMAKE_BUILD_TYPE=Release')
if (-not (Test-Path build\CMakeCache.txt) -and (Get-Command ninja -ErrorAction SilentlyContinue)) {
    $cfg += @('-G', 'Ninja')
    if (-not (Get-Command cl -ErrorAction SilentlyContinue)) {
        if (Get-Command gcc -ErrorAction SilentlyContinue) { $cfg += '-DCMAKE_C_COMPILER=gcc' }
        elseif (Get-Command clang -ErrorAction SilentlyContinue) { $cfg += '-DCMAKE_C_COMPILER=clang' }
    }
}
cmake @cfg; if ($LASTEXITCODE) { exit 1 }
cmake --build build --config Release; if ($LASTEXITCODE) { exit 1 }
ctest --test-dir build -C Release --output-on-failure; if ($LASTEXITCODE) { exit 1 }

$out = if (Test-Path build\Release\FromZero.exe) { 'build\Release' } else { 'build' }
New-Item -ItemType Directory -Force dist | Out-Null
Copy-Item "$out\FromZero.exe", "$out\z8tool.exe" dist -Force
Write-Host "Built dist\FromZero.exe"
