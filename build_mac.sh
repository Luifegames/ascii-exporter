#!/usr/bin/env bash
# Compila ASCII Renderer (gratis) y ASCII Exporter (pago) para macOS
# y genera un .dmg de cada uno en dist-mac/. Debe ejecutarse en un Mac.
#
# Requisitos: Xcode Command Line Tools (xcode-select --install), cmake y ninja
#   (brew install cmake ninja), python3.
# Qt: si no defines QT_DIR, se descarga Qt automaticamente con aqtinstall.
# ffmpeg: si no defines FFMPEG_DIR (carpeta con ffmpeg y ffprobe), se descargan
#   binarios estaticos de ffmpeg.martin-riedl.de y se unen en uno universal (arm64 + Intel).
#
# Uso:  ./build_mac.sh            (o QT_DIR=~/Qt/6.x/macos FFMPEG_DIR=~/ffmpeg ./build_mac.sh)
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
BUILD="$ROOT/build-mac"
DIST="$ROOT/dist-mac"
TOOLS="$ROOT/.tools-mac"
QT_VERSION="${QT_VERSION:-6.8.3}"
ARCHS="${ARCHS:-arm64;x86_64}"          # binario universal (Apple Silicon + Intel)
mkdir -p "$TOOLS" "$DIST"

# --- Qt ---------------------------------------------------------------------
if [ -z "${QT_DIR:-}" ]; then
    QT_DIR="$TOOLS/qt/$QT_VERSION/macos"
    if [ ! -d "$QT_DIR" ]; then
        echo ">> Descargando Qt $QT_VERSION (aqtinstall)..."
        python3 -m pip install --user --quiet aqtinstall
        python3 -m aqt install-qt mac desktop "$QT_VERSION" clang_64 -m qtmultimedia -O "$TOOLS/qt"
    fi
fi
echo ">> Qt: $QT_DIR"

# --- Compilar -----------------------------------------------------------------
cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_PREFIX_PATH="$QT_DIR" -DCMAKE_OSX_ARCHITECTURES="$ARCHS" \
      -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0
cmake --build "$BUILD" --parallel

# --- ffmpeg (solo para ASCII Exporter) -------------------------------------------
if [ -z "${FFMPEG_DIR:-}" ]; then
    FFMPEG_DIR="$TOOLS/ffmpeg"
    if [ ! -x "$FFMPEG_DIR/ffmpeg" ] || [ ! -x "$FFMPEG_DIR/ffprobe" ]; then
        # Binarios estaticos de ffmpeg.martin-riedl.de para Apple Silicon (arm64) e Intel (amd64);
        # se unen con lipo en un binario universal, igual que la app.
        echo ">> Descargando ffmpeg estatico (ffmpeg.martin-riedl.de)..."
        mkdir -p "$FFMPEG_DIR"
        for tool in ffmpeg ffprobe; do
            for arch in arm64 amd64; do
                rm -rf "$TOOLS/$tool-$arch"
                mkdir -p "$TOOLS/$tool-$arch"
                curl -fL -o "$TOOLS/$tool-$arch.zip" \
                    "https://ffmpeg.martin-riedl.de/redirect/latest/macos/$arch/release/$tool.zip"
                unzip -o -q "$TOOLS/$tool-$arch.zip" -d "$TOOLS/$tool-$arch"
            done
            lipo -create "$(find "$TOOLS/$tool-arm64" -type f -name "$tool" | head -1)" \
                         "$(find "$TOOLS/$tool-amd64" -type f -name "$tool" | head -1)" \
                 -output "$FFMPEG_DIR/$tool"
            chmod +x "$FFMPEG_DIR/$tool"
        done
        lipo -info "$FFMPEG_DIR/ffmpeg" "$FFMPEG_DIR/ffprobe"
    fi
fi

# --- Empaquetar ---------------------------------------------------------------
make_dmg() {  # make_dmg <Target> "<Nombre visible>" <pro 0|1>
    local name="$1" display="$2" pro="$3"
    local stage="$BUILD/dmg-$name"
    local app="$stage/$display.app"
    rm -rf "$stage"
    mkdir -p "$stage"
    cp -R "$BUILD/$name.app" "$app"

    echo ">> Empaquetando $display..."
    "$QT_DIR/bin/macdeployqt" "$app" -always-overwrite

    # El programa busca intro.mp4 (y ffmpeg) junto a su ejecutable (Contents/MacOS)
    cp "$ROOT/resources/intro.mp4" "$app/Contents/MacOS/"
    if [ "$pro" = 1 ]; then
        cp "$FFMPEG_DIR/ffmpeg" "$FFMPEG_DIR/ffprobe" "$app/Contents/MacOS/"
    fi

    # Firma ad-hoc (necesaria en Apple Silicon). Para distribuir sin avisos de Gatekeeper
    # hay que firmar con un "Developer ID" de Apple y notarizar (ver README).
    codesign --force --deep --sign - "$app"

    cp "$ROOT/README.txt" "$ROOT/LEEME.txt" "$stage/"
    ln -s /Applications "$stage/Applications"
    rm -f "$DIST/$name-macOS.dmg"
    # hdiutil a veces falla al azar en CI ("Resource busy"): se reintenta
    local attempt
    for attempt in 1 2 3 4 5; do
        if hdiutil create -volname "$display" -srcfolder "$stage" -ov -format UDZO "$DIST/$name-macOS.dmg"; then
            break
        fi
        if [ "$attempt" = 5 ]; then echo "hdiutil fallo 5 veces" >&2; exit 1; fi
        echo ">> hdiutil fallo (intento $attempt), reintentando..."
        sleep 5
    done
}

make_dmg AsciiRenderer "ASCII Renderer" 0
make_dmg AsciiExporter "ASCII Exporter" 1

echo
echo "Listo:"
ls -lh "$DIST"/*.dmg
