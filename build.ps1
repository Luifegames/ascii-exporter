# Compila ASCII Renderer (gratis) y ASCII Exporter (pago) y arma carpetas listas para distribuir en .\dist
#   .\build.ps1
param(
    [string]$QtDir    = "C:\Qt\6.12.0\mingw_64",
    [string]$MinGW    = "C:\Qt\Tools\mingw1310_64\bin",
    [string]$CMake    = "C:\Qt\Tools\CMake_64\bin\cmake.exe",
    [string]$Ninja    = "C:\Qt\Tools\Ninja",
    [string]$FfmpegDir = "C:\ffmpeg\bin"
)
$ErrorActionPreference = "Stop"
$root  = $PSScriptRoot
$build = Join-Path $root "build"
$dist  = Join-Path $root "dist"

$env:PATH = "$MinGW;$Ninja;$QtDir\bin;$env:PATH"

& $CMake -S $root -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$QtDir"
if ($LASTEXITCODE) { throw "Fallo la configuracion de CMake" }
& $CMake --build $build --parallel
if ($LASTEXITCODE) { throw "Fallo la compilacion" }

function Publish($exeName, $folder) {
    $out = Join-Path $dist $folder
    if (Test-Path $out) { Remove-Item $out -Recurse -Force }
    New-Item -ItemType Directory -Force $out | Out-Null
    Copy-Item (Join-Path $build "$exeName.exe") $out
    & "$QtDir\bin\windeployqt.exe" --release --no-system-d3d-compiler --no-opengl-sw `
        --no-quick-import --skip-plugin-types qmltooling,generic,networkinformation,tls `
        (Join-Path $out "$exeName.exe") | Out-Null
    if ($LASTEXITCODE) { throw "Fallo windeployqt para $exeName" }
    Copy-Item (Join-Path $root "LEEME.txt") $out -ErrorAction SilentlyContinue
    Copy-Item (Join-Path $root "README.txt") $out -ErrorAction SilentlyContinue
    Copy-Item (Join-Path $root "resources\intro.mp4") $out   # video de demostracion inicial
    return $out
}

$free = Publish "AsciiRenderer" "AsciiRenderer"
$pro  = Publish "AsciiExporter" "AsciiExporter"

# La version Pro necesita ffmpeg.exe y ffprobe.exe para exportar video
foreach ($t in "ffmpeg.exe", "ffprobe.exe") {
    $src = Join-Path $FfmpegDir $t
    if (Test-Path $src) { Copy-Item $src $pro }
    else { Write-Warning "No se encontro $src : copialo a mano en $pro para exportar video." }
}

Compress-Archive -Path "$free\*" -DestinationPath "$dist\AsciiRenderer.zip" -Force
Compress-Archive -Path "$pro\*"  -DestinationPath "$dist\AsciiExporter.zip"  -Force
Write-Host "`nListo:" -ForegroundColor Green
Write-Host "  $free"
Write-Host "  $pro"
Write-Host "  $dist\AsciiRenderer.zip"
Write-Host "  $dist\AsciiExporter.zip"
