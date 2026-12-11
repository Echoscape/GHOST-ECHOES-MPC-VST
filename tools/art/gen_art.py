#!/usr/bin/env python3
"""Store art for an ECHOSCAPE Vapor plugin: the MPC browser tile (270x110), a GitHub social card (1280x640) and a README
banner, drawn with the GUI's own skin helpers (vapor.py) so they match the plugin.

    python3 gen_art.py <out dir> <1280x628 GUI screenshot> ["Plugin Name"] ["TAGLINE"]   (default: Ghost Echoes)"""
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vapor as V  # noqa: E402
from PIL import Image, ImageDraw  # noqa: E402

OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)
S = V.S
PLUGIN = sys.argv[3] if len(sys.argv) > 3 else "Ghost Echoes"
PAL = V.PAL[PLUGIN]
NAME = PLUGIN.upper()
KANA = V.KANA[PLUGIN]
TAG = sys.argv[4] if len(sys.argv) > 4 else "16 TEMPO-SYNCED DELAYS"


def backdrop(w, h, horizon, sun_c, sun_r, seed=7, bands=3, shift=8):
    img = V.vgrad(w, h, [(0, V.rgb(PAL["top"])), (1, V.rgb(PAL["bot"]))]).convert("RGBA")
    V.sun(img, sun_c[0], sun_c[1], sun_r, PAL["sun"][0], PAL["sun"][1])
    V.grid_floor(img, horizon, PAL["grid"], alpha=150)
    if bands:   # glitch the scenery only: text drawn later stays clean
        V.glitch_bands(img, random.Random(seed), n=bands, maxshift=shift, region=(0, sun_c[1] - sun_r, w, h))
    return img


def title_width(size):
    tmp = Image.new("RGBA", (4000 * S, 400 * S))
    return V.chrome_title(tmp, 0, 0, NAME, size, PAL)


def fitted_title(img, cx, y, max_w, size):
    while title_width(size) > max_w and size > 8:
        size -= 2
    w = title_width(size)
    V.chrome_title(img, int(cx - w / 2), y, NAME, size, PAL)
    return size


def finish(img):
    V.scanlines(img, alpha=18)
    return V.down(img)


def subline(img, y_mid, kana_size, tag, tag_scale, gap):
    """kana (kana_size in skin units: font() scales it) + a pixel-font tag, one centred line around y_mid"""
    f = V.font(V.F_CJK, kana_size)
    l, t, r, b = f.getbbox(KANA)
    kw = r - l
    tw = V.pixfont.text_width(tag, tag_scale)
    x = (img.width - (kw + gap + tw)) / 2
    kx, ky = int(x - l), int(y_mid - (t + b) / 2)
    o = max(2, kana_size // 6)
    for dx, dy in ((-o, 0), (o, 0), (0, -o), (0, o), (-o, -o), (o, o), (-o, o), (o, -o)):   # dark outline
        V.kana(img, kx + dx, ky + dy, KANA, kana_size, "#06000f")
    V.kana(img, kx, ky, KANA, kana_size, PAL["a1"])
    V.pix_text_fx(img, int(x + kw + gap), int(y_mid - tag_scale * 3.5), tag, tag_scale, (240, 235, 255, 255))


def tile():
    """Instruments-browser tile: 270 x 110."""
    w, h = 270 * S, 110 * S
    img = backdrop(w, h, horizon=84 * S, sun_c=(w // 2, 84 * S), sun_r=34 * S, bands=0)
    fitted_title(img, w // 2, 4 * S, 254 * S, 40)
    subline(img, 92 * S, 11, "ECHOSCAPE", 1.6 * S, 12 * S)
    finish(img).convert("RGB").save(os.path.join(OUT, "tile.png"))


def social():
    """GitHub social preview: 1280 x 640, with the real GUI inset."""
    w, h = 1280 * S, 640 * S
    img = backdrop(w, h, horizon=470 * S, sun_c=(w // 2, 470 * S), sun_r=230 * S)
    fitted_title(img, w // 2, 10 * S, 1100 * S, 120)
    subline(img, 200 * S, 26, TAG, 3 * S, 30 * S)
    gh = 330 * S
    gui = Image.open(GUI).convert("RGBA").resize((int(gh * 1280 / 628), gh), Image.LANCZOS)
    gx, gy = (w - gui.width) // 2, 240 * S
    frame = Image.new("RGBA", (gui.width + 10 * S, gui.height + 10 * S), V.rgb(PAL["a1"]) + (255,))
    gl = Image.new("RGBA", img.size, (0, 0, 0, 0))
    gl.paste(frame, (gx - 5 * S, gy - 5 * S))
    img.alpha_composite(V.glow(gl, 20 * S, 1.0))
    img.alpha_composite(frame, (gx - 5 * S, gy - 5 * S))
    img.alpha_composite(gui, (gx, gy))
    tag = "ECHOSCAPE  -  FOR MPC STANDALONE"
    V.pix_text_fx(img, int((w - V.pixfont.text_width(tag, 2.2 * S)) / 2), h - 34 * S, tag, 2.2 * S, (245, 240, 255, 255))
    finish(img).convert("RGB").save(os.path.join(OUT, "social-preview.png"))


def banner():
    """README banner: 1280 x 320."""
    w, h = 1280 * S, 320 * S
    img = backdrop(w, h, horizon=262 * S, sun_c=(w // 2, 262 * S), sun_r=120 * S)
    fitted_title(img, w // 2, 16 * S, 1100 * S, 120)
    subline(img, 232 * S, 26, TAG + " FOR MPC", 3 * S, 30 * S)
    finish(img).convert("RGB").save(os.path.join(OUT, "banner.png"))


GUI = sys.argv[2]
tile()
social()
banner()
print("ok")
