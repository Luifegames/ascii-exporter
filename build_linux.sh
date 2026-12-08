#!/usr/bin/env bash
# Compila ASCII Renderer (gratis) y ASCII Exporter (pago) para Linux x86_64
# y genera un AppImage de cada uno en dist-linux/ (un solo archivo que corre en casi cualquier distro).
#
# Requisitos (Ubuntu 22.04 o WSL con Ubuntu):
#   sudo apt install build-essential cmake ninja-build python3-pip curl file \
#        libgl1-mesa-dev libxkbcommon-x11-0 libxcb-cursor0 libfuse2 libpulse0
# Qt: si no defines QT_DIR, se descarga Qt automaticamente con aqtinstall.
#
# Uso:  ./build_linux.sh            (o QT_DIR=/ruta/a/Qt/6.x/gcc_64 ./build_linux.sh)
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
BUILD="$ROOT/build-linux"
DIST="$ROOT/dist-linux"
TOOLS="$ROOT/.tools-linux"
QT_VERSION="${QT_VERSION:-6.8.3}"
mkdir -p "$TOOLS" "$DIST"

# --- Qt ---------------------------------------------------------------------
if [ -z "${QT_DIR:-}" ]; then
    QT_DIR="$TOOLS/qt/$QT_VERSION/gcc_64"
    if [ ! -d "$QT_DIR" ]; then
        echo ">> Descargando Qt $QT_VERSION (aqtinstall)..."
        python3 -m pip install --user --quiet aqtinstall
        python3 -m aqt install-qt linux desktop "$QT_VERSION" linux_gcc_64 -m qtmultimedia -O "$TOOLS/qt"
    fi
fi
echo ">> Qt: $QT_DIR"

# --- Compilar -----------------------------------------------------------------
cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_DIR"
cmake --build "$BUILD" --parallel

# --- Herramientas de empaquetado ------------------------------------------------
download() {  # download <archivo> <url>
    if [ ! -f "$TOOLS/$1" ]; then curl -fL -o "$TOOLS/$1" "$2"; fi
    chmod +x "$TOOLS/$1"
}
download linuxdeploy-x86_64.AppImage \
    https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage
download linuxdeploy-plugin-qt-x86_64.AppImage \
    https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage

# ffmpeg/ffprobe estaticos (solo para ASCII Exporter)
if [ ! -x "$TOOLS/ffmpeg/ffmpeg" ]; then
    echo ">> Descargando ffmpeg estatico..."
    curl -fL -o "$TOOLS/ffmpeg.tar.xz" https://johnvansickle.com/ffmpeg/releases/ffmpeg-release-amd64-static.tar.xz
    mkdir -p "$TOOLS/ffmpeg"
    tar -xf "$TOOLS/ffmpeg.tar.xz" -C "$TOOLS/ffmpeg" --strip-components=1
fi

export QMAKE="$QT_DIR/bin/qmake"
export LD_LIBRARY_PATH="$QT_DIR/lib:${LD_LIBRARY_PATH:-}"
export EXTRA_QT_MODULES="svg"          # icono de flecha del combobox (SVG)
export APPIMAGE_EXTRACT_AND_RUN=1      # permite correr linuxdeploy sin FUSE (WSL, Docker, CI)
export PATH="$TOOLS:$PATH"

# --- Empaquetar ---------------------------------------------------------------
make_appimage() {  # make_appimage <Target> "<Nombre visible>" <pro 0|1>
    local name="$1" display="$2" pro="$3"
    local lower; lower="$(echo "$name" | tr '[:upper:]' '[:lower:]')"
    local appdir="$BUILD/$name.AppDir"
    rm -rf "$appdir"
    mkdir -p "$appdir/usr/bin"

    # El programa busca intro.mp4 (y ffmpeg) junto a su ejecutable
    cp "$ROOT/resources/intro.mp4" "$appdir/usr/bin/"
    if [ "$pro" = 1 ]; then
        cp "$TOOLS/ffmpeg/ffmpeg" "$TOOLS/ffmpeg/ffprobe" "$appdir/usr/bin/"
    fi
    cp "$ROOT/README.txt" "$ROOT/LEEME.txt" "$appdir/"

    cat > "$BUILD/$lower.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=$display
Comment=Photo and video to ASCII art
Exec=$name %f
Icon=$lower
Terminal=false
Categories=Graphics;AudioVideo;Video;
EOF
    cp "$ROOT/resources/icon_256.png" "$BUILD/$lower.png"

    echo ">> Empaquetando $display..."
    (cd "$DIST" && OUTPUT="$name-x86_64.AppImage" "$TOOLS/linuxdeploy-x86_64.AppImage" \
        --appdir "$appdir" \
        --executable "$BUILD/$name" \
        --desktop-file "$BUILD/$lower.desktop" \
        --icon-file "$BUILD/$lower.png" \
        --plugin qt \
        --output appimage)
}

make_appimage AsciiRenderer "ASCII Renderer" 0
make_appimage AsciiExporter "ASCII Exporter" 1

echo
echo "Listo:"
ls -lh "$DIST"/*.AppImage
