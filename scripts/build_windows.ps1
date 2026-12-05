param([string]$Repository = (Split-Path -Parent $PSScriptRoot))
$ErrorActionPreference = 'Stop'
$Repository = (Resolve-Path -LiteralPath $Repository).Path
if (-not (Test-Path -LiteralPath (Join-Path $Repository 'CMakeLists.txt'))) { throw 'CMakeLists.txt nuk u gjet.' }
$toolchain = 'C:\msys64\ucrt64\bin'
if (Test-Path -LiteralPath $toolchain) { $env:Path = "$toolchain;$env:Path" }
foreach ($name in @('cmake', 'ctest')) {
    if (-not (Get-Command $name -ErrorAction SilentlyContinue)) { throw "Mungon $name ne PATH." }
}
Push-Location -LiteralPath $Repository
try {
    $configure = @('-S', '.', '-B', 'build-final', '-DCMAKE_BUILD_TYPE=Release', '-DBUILD_TESTING=ON')
    if (Test-Path -LiteralPath (Join-Path $toolchain 'g++.exe')) {
        if (-not (Get-Command ninja -ErrorAction SilentlyContinue)) { throw 'Mungon Ninja ne MSYS2 UCRT64.' }
        $compiler = (Join-Path $toolchain 'g++.exe') -replace '\\','/'
        $configure += @('-G', 'Ninja', "-DCMAKE_CXX_COMPILER=$compiler")
    }
    & cmake @configure
    if ($LASTEXITCODE -ne 0) { throw 'Konfigurimi deshtoi. Dergo daljen e plote.' }
    & cmake --build build-final --config Release --parallel 1
    if ($LASTEXITCODE -ne 0) { throw 'Kompilimi deshtoi. Dergo daljen e plote; testet nuk u ekzekutuan.' }
    & ctest --test-dir build-final -C Release --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw 'Testet deshtuan. Dergo rezultatin e plote.' }
    $executable = Join-Path $Repository 'build-final\chronos_nexus.exe'
    if (-not (Test-Path -LiteralPath $executable)) { $executable = Join-Path $Repository 'build-final\Release\chronos_nexus.exe' }
    if (-not (Test-Path -LiteralPath $executable)) { throw 'Programi chronos_nexus.exe nuk u gjet.' }
    New-Item -ItemType Directory -Path 'results' -Force | Out-Null
    & $executable --input datasets/demo.cnx --output results/demo-windows.json --time-ms 5000 --memory-mb 512
    if ($LASTEXITCODE -ne 0) { throw 'Demonstrimi deshtoi.' }
    $result = Get-Content -LiteralPath 'results/demo-windows.json' -Raw | ConvertFrom-Json
    if ($result.status -ne 'completed' -or -not $result.horizon_reached) {
        throw "Demonstrimi nuk perfundoi: $($result.status). Dergo results/demo-windows.json."
    }
    Write-Host 'NDERTIMI, TESTET DHE DEMONSTRIMI KALUAN.' -ForegroundColor Green
    Write-Host "Piket demo: $($result.civilization_score.total)"
    Write-Host 'Rezultati: results/demo-windows.json'
} finally { Pop-Location }
