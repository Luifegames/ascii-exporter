"""
Genera resources/intro.mp4: el video de demostracion que ASCII Renderer / ASCII Exporter
cargan al abrirse.

  - A la izquierda, la mascara 3D de pixelAlp (CC BY 4.0) girando, renderizada con Blender.
  - A la derecha, "ASCII EXPORTER" se forma a partir de una lluvia de caracteres tipo Matrix.

Uso:  python tools/make_intro.py      (requiere numpy, Pillow, Blender 4 y ffmpeg en el PATH o en C:\\ffmpeg\\bin)
"""
import math
import os
import random
import shutil
import subprocess

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

W, H = 1280, 720
FPS = 30
SECONDS = 8.0
FRAMES = int(FPS * SECONDS)
CELL = 10                       # tamano de celda de la lluvia (coincide con la fuente por defecto)
FONTS = "C:/Windows/Fonts/"
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "resources", "intro.mp4")

random.seed(7)
np.random.seed(7)


def smooth(e0, e1, x):
    t = min(1.0, max(0.0, (x - e0) / (e1 - e0)))
    return t * t * (3 - 2 * t)


# ---------------------------------------------------------------------------
# Mascara 3D: cuadros renderizados en Blender por render_mask.py.
# Modelo "V for Vendetta - Anonymous Mask" por pixelAlp (CC BY 4.0):
# https://sketchfab.com/3d-models/v-for-vendetta-anonymous-mask-e8a690b21b864e49aab97fb773c8b39a
# ---------------------------------------------------------------------------
MASK_DIR = os.path.join(HERE, "mask", "frames")
MASK_CX, MASK_CY = 330, 360          # centro de la mascara en pantalla
MASK_SIZE = 640                      # tamano de los cuadros renderizados
BLENDER = "C:/Program Files/Blender Foundation/Blender 4.0/blender.exe"


def ensure_mask_frames():
    if os.path.exists(os.path.join(MASK_DIR, f"{FRAMES - 1:04d}.png")):
        return
    print("Renderizando la mascara en Blender (tarda unos minutos)...")
    subprocess.run([shutil.which("blender") or BLENDER, "-b", "-P", os.path.join(HERE, "render_mask.py"),
                    "--", "--frames", str(FRAMES), "--size", str(MASK_SIZE)], check=True)


def render_mask(i):
    """Devuelve (rgb, alpha) del cuadro i de la mascara."""
    im = np.asarray(Image.open(os.path.join(MASK_DIR, f"{i:04d}.png")).convert("RGBA")).astype(np.float32)
    return im[..., :3], im[..., 3] / 255.0


# ---------------------------------------------------------------------------
# Titulo y lluvia Matrix
# ---------------------------------------------------------------------------
COLS, ROWS = W // CELL, H // CELL
RAIN_CHARS = "0123456789ABCDEFXYZ#$%&@*+=<>?!:;"
rain_font = ImageFont.truetype(FONTS + "consolab.ttf", CELL)
GLYPHS = {}
for ch in RAIN_CHARS:
    g = Image.new("L", (CELL, CELL), 0)
    ImageDraw.Draw(g).text((CELL / 2, CELL / 2), ch, font=rain_font, fill=255, anchor="mm")
    GLYPHS[ch] = np.asarray(g).astype(np.float32) / 255


def build_title():
    area_x0, area_x1 = 640, 1235
    img = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(img)
    lines = ["ASCII", "EXPORTER"]
    boxes, fonts = [], []
    for text in lines:
        size = 200
        while True:
            f = ImageFont.truetype(FONTS + "ariblk.ttf", size)
            bb = d.textbbox((0, 0), text, font=f)
            if bb[2] - bb[0] <= area_x1 - area_x0 or size < 20:
                break
            size -= 2
        fonts.append(f)
        boxes.append(bb)
    gap = 26
    total = sum(b[3] - b[1] for b in boxes) + gap
    y = (H - total) / 2
    for text, f, bb in zip(lines, fonts, boxes):
        x = area_x0 + ((area_x1 - area_x0) - (bb[2] - bb[0])) / 2 - bb[0]
        d.text((x, y - bb[1]), text, font=f, fill=255)
        y += bb[3] - bb[1] + gap
    return np.asarray(img).astype(np.float32) / 255


TITLE = build_title()
title_cells = TITLE.reshape(ROWS, CELL, COLS, CELL).mean(axis=(1, 3)) > 0.38
title_glow = np.asarray(Image.fromarray((TITLE * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(14))) / 255.0

settled = np.zeros((ROWS, COLS), bool)
settle_time = np.full((ROWS, COLS), 1e9)
cell_chars = np.random.choice(list(RAIN_CHARS), size=(ROWS, COLS))


class Drop:
    def __init__(self, col, first=False):
        self.col = col
        self.reset(first)

    def reset(self, first=False):
        self.y = random.uniform(-ROWS, 0) if first else random.uniform(-20, -2)
        self.speed = random.uniform(0.35, 1.1)
        self.length = random.randint(8, 26)


drops = [Drop(c, True) for c in range(COLS) for _ in range(3)]


def render_rain(frame_idx, t):
    """Capa RGB de la lluvia + actualiza las celdas del titulo que ya 'cayeron'."""
    intensity = np.zeros((ROWS, COLS), np.float32)
    head = np.zeros((ROWS, COLS), bool)
    p_settle = 0.0 if t < 0.9 else 0.10 + 0.6 * smooth(0.9, 4.4, t)
    for dp in drops:
        prev = int(dp.y)
        dp.y += dp.speed
        r_head = int(dp.y)
        # celdas del titulo que la gota cruza en este cuadro
        for r in range(max(prev, 0), min(r_head + 1, ROWS)):
            if title_cells[r, dp.col] and not settled[r, dp.col] and random.random() < p_settle:
                settled[r, dp.col] = True
                settle_time[r, dp.col] = t
        for k in range(dp.length):
            r = r_head - k
            if 0 <= r < ROWS:
                v = (1 - k / dp.length) ** 1.6
                if v > intensity[r, dp.col]:
                    intensity[r, dp.col] = v
                if k == 0:
                    head[r, dp.col] = True
        if dp.y - dp.length > ROWS:
            dp.reset()
    if t >= 4.5:                                     # completa las celdas que falten
        rest = title_cells & ~settled
        settled[rest] = True
        settle_time[rest] = t

    # cambia caracteres al azar para que "parpadeen"
    flip = np.random.random((ROWS, COLS)) < 0.06
    cell_chars[flip] = np.random.choice(list(RAIN_CHARS), size=flip.sum())

    layer = np.zeros((H, W, 3), np.float32)
    rows, cols = np.nonzero(intensity > 0.04)
    for r, c in zip(rows, cols):
        g = GLYPHS[cell_chars[r, c]]
        v = intensity[r, c]
        col = (200, 255, 210) if head[r, c] else (20 * v, 255 * v, 80 * v)
        col = np.array(col, np.float32)
        sl = layer[r * CELL:(r + 1) * CELL, c * CELL:(c + 1) * CELL]
        # bloque tenue + caracter brillante: asi cada celda tiene luminancia suficiente
        # para que el convertidor ASCII la represente con un caracter denso
        sl[:] = np.maximum(sl, col * 0.55)
        np.maximum(sl, g[..., None] * col, out=sl)
    return layer


def render_title_blocks(t):
    layer = np.zeros((H, W, 3), np.float32)
    rows, cols = np.nonzero(settled)
    for r, c in zip(rows, cols):
        age = t - settle_time[r, c]
        flash = max(0.0, 1 - age * 3)              # destello al "pegarse"
        col = np.array([60 + 195 * flash, 255, 130 + 125 * flash], np.float32)
        layer[r * CELL + 1:(r + 1) * CELL - 1, c * CELL + 1:(c + 1) * CELL - 1] = col
    return layer


def frame(i):
    t = i / FPS
    img = np.zeros((H, W, 3), np.float32)

    # Lluvia (se atenua cuando aparece el titulo final)
    rain = render_rain(i, t)
    rain_level = 1.0 - 0.55 * smooth(5.0, 6.0, t)
    img = np.maximum(img, rain * rain_level)

    # Titulo: bloques que caen -> texto nitido con brillo
    blocks = render_title_blocks(t)
    morph = smooth(5.0, 5.9, t)
    flash = math.exp(-((t - 4.6) / 0.18) ** 2)
    crisp = TITLE[..., None] * np.array([215, 255, 225], np.float32)
    glow = title_glow[..., None] * np.array([0, 255, 110], np.float32) * (0.55 + 0.25 * math.sin(t * 5))
    title = blocks * (1 - morph) + (crisp + glow) * morph
    title = np.minimum(255, title * (1 + 0.8 * flash))
    img = np.maximum(img, title)

    # Mascara girando (2 vueltas completas: el video hace bucle sin cortes)
    mrgb, malpha = render_mask(i)
    appear = smooth(0.0, 1.0, t)
    h = MASK_SIZE // 2
    y0, x0 = MASK_CY - h, MASK_CX - h
    region = img[y0:y0 + MASK_SIZE, x0:x0 + MASK_SIZE]
    a = (malpha * appear)[..., None]
    region[:] = region * (1 - a) + mrgb * a

    # Fundido de entrada y salida
    fade = smooth(0.0, 0.5, t) * (1 - smooth(SECONDS - 0.45, SECONDS, t))
    return np.clip(img * fade, 0, 255).astype(np.uint8)


def find_ffmpeg():
    return shutil.which("ffmpeg") or "C:/ffmpeg/bin/ffmpeg.exe"


def main():
    ensure_mask_frames()
    cmd = [find_ffmpeg(), "-y", "-v", "error", "-f", "rawvideo", "-pix_fmt", "rgb24",
           "-s", f"{W}x{H}", "-framerate", str(FPS), "-i", "pipe:0",
           "-c:v", "libx264", "-preset", "slow", "-crf", "16", "-pix_fmt", "yuv420p",
           "-movflags", "+faststart", os.path.abspath(OUT)]
    proc = subprocess.Popen(cmd, stdin=subprocess.PIPE)
    for i in range(FRAMES):
        proc.stdin.write(frame(i).tobytes())
        if i % 30 == 0:
            print(f"cuadro {i}/{FRAMES}")
    proc.stdin.close()
    proc.wait()
    print("Listo:", os.path.abspath(OUT))


if __name__ == "__main__":
    main()
