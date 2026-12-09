# Cómo compilar ASCII Renderer / ASCII Exporter

Cada plataforma genera las dos versiones: **ASCII Renderer** (gratis, solo previsualiza)
y **ASCII Exporter** (de pago, exporta).

| Plataforma | Dónde se compila | Comando | Resultado |
|---|---|---|---|
| Windows | Windows con Qt 6 (MinGW) | `.\build.ps1` | `dist\AsciiRenderer.zip`, `dist\AsciiExporter.zip` |
| Linux | Ubuntu 22.04+ o WSL con Ubuntu | `./build_linux.sh` | `dist-linux/*.AppImage` |
| macOS | Un Mac (Xcode Command Line Tools) | `./build_mac.sh` | `dist-mac/*.dmg` |

Los scripts de Linux y macOS descargan solos Qt (con `aqtinstall`), las herramientas de
empaquetado y un ffmpeg estático para ASCII Exporter. Puedes usar tu propio Qt con
`QT_DIR=/ruta/a/Qt/6.x/<compilador> ./build_linux.sh` (o `build_mac.sh`).

## Linux desde Windows (WSL)

1. En PowerShell como administrador: `wsl --install -d Ubuntu-22.04` y reinicia.
2. Dentro de Ubuntu:
   ```bash
   sudo apt update
   sudo apt install -y build-essential cmake ninja-build python3-pip curl file \
        libgl1-mesa-dev libxkbcommon-x11-0 libxcb-cursor0 libfuse2 libpulse0
   cd "/mnt/c/Luife/Proyectos/Ascii Previewer/AsciiPreviewerCpp"
   ./build_linux.sh
   ```

## Linux y macOS sin tener Mac: GitHub Actions

El archivo `.github/workflows/build.yml` compila Linux y macOS en los servidores de GitHub
(gratis para repositorios públicos, y con minutos incluidos para privados):

1. Crea un repositorio en GitHub y sube esta carpeta (`AsciiPreviewerCpp`) a la rama `main`.
2. Cada vez que subas cambios se compila solo; también puedes lanzarlo en
   **Actions → Build Linux & macOS → Run workflow**.
3. Descarga los resultados en la sección **Artifacts** de la ejecución
   (`linux-appimages` y `macos-dmgs`).

## Firma en macOS

`build_mac.sh` firma las apps de forma *ad-hoc*: funcionan, pero macOS avisa la primera vez
(clic derecho → Abrir). Para que abran sin aviso hace falta una cuenta de Apple Developer
(99 USD/año), firmar con tu certificado "Developer ID Application" y notarizar con
`xcrun notarytool`.

## ffmpeg en macOS

Si no defines `FFMPEG_DIR`, se descargan los binarios estáticos de
[ffmpeg.martin-riedl.de](https://ffmpeg.martin-riedl.de) para Apple Silicon e Intel y se unen
con `lipo` en un binario universal. Para usar otros, pon `ffmpeg` y `ffprobe` en una carpeta
y ejecuta `FFMPEG_DIR=/esa/carpeta ./build_mac.sh`.
