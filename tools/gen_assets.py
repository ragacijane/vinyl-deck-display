#!/usr/bin/env python3
"""
Generise originalne demonstracione omote ploca i sliku vinila, pa ih
pretvara u LVGL v9 C nizove (assets/images/*.c).

Sve slike su proceduralno napravljene ovim skriptom (nema tudjih fotografija),
tako da se slobodno mogu koristiti i rade bez interneta.

Potrebno samo ako menjas slike:  pip install pillow numpy
Pokretanje:                      python3 tools/gen_assets.py
"""
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets", "images")
PREVIEW = os.path.join(ROOT, "docs", "assets-preview")
FONTS = os.path.join(ROOT, "tools", "fonts_src")
S = 375          # velicina omota u pikselima (na ekranu 1:1)
SS = 2           # supersampling za glatke ivice
RNG = np.random.default_rng(7)


def font(name, size):
    return ImageFont.truetype(os.path.join(FONTS, name), round(size * S / 300) * SS)


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def vgrad(w, h, stops):
    """Vertikalni gradijent; stops = [(pozicija 0..1, (r,g,b)), ...]"""
    img = Image.new("RGB", (w, h))
    px = img.load()
    for y in range(h):
        t = y / (h - 1)
        for i in range(len(stops) - 1):
            if stops[i][0] <= t <= stops[i + 1][0]:
                lt = (t - stops[i][0]) / max(1e-6, stops[i + 1][0] - stops[i][0])
                c = lerp(stops[i][1], stops[i + 1][1], lt)
                break
        for x in range(w):
            px[x, y] = c
    return img


def grain(img, amount=10):
    a = np.asarray(img).astype(np.int16)
    n = RNG.normal(0, amount, a.shape[:2])[..., None]
    a = np.clip(a + n, 0, 255).astype(np.uint8)
    return Image.fromarray(a)


def vignette(img, strength=0.45):
    w, h = img.size
    y, x = np.mgrid[0:h, 0:w]
    d = np.sqrt(((x - w / 2) / (w / 2)) ** 2 + ((y - h / 2) / (h / 2)) ** 2) / math.sqrt(2)
    m = 1 - strength * np.clip(d, 0, 1) ** 2
    a = np.asarray(img).astype(np.float32) * m[..., None]
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))


def spaced(draw, xy, text, fnt, fill, spacing):
    x, y = xy
    for ch in text:
        draw.text((x, y), ch, font=fnt, fill=fill)
        x += draw.textlength(ch, font=fnt) + spacing * SS * S / 300


def finish(img):
    img = img.resize((S, S), Image.LANCZOS)
    return grain(vignette(img), 7)


# ---------------------------------------------------------------- omoti

def cover_blue_hour():
    W = S * SS
    img = vgrad(W, W, [(0, (14, 24, 46)), (0.6, (24, 52, 88)), (1, (10, 18, 34))])
    d = ImageDraw.Draw(img)
    cream = (236, 226, 204)
    # mesec
    cx, cy, r = int(W * 0.62), int(W * 0.42), int(W * 0.26)
    moon = Image.new("L", (W, W), 0)
    ImageDraw.Draw(moon).ellipse((cx - r, cy - r, cx + r, cy + r), fill=255)
    # horizontalne trake preko meseca (kao klavijatura / zaluzine)
    stripes = Image.new("L", (W, W), 255)
    sd = ImageDraw.Draw(stripes)
    for i in range(9):
        y0 = cy + int(r * 0.05) + i * int(r * 0.13)
        sd.rectangle((0, y0, W, y0 + int(r * 0.045 + i * 1.6)), fill=0)
    mask = Image.fromarray(np.minimum(np.asarray(moon), np.asarray(stripes)))
    img.paste(Image.new("RGB", (W, W), cream), (0, 0), mask)
    # tanke linije
    gold = (201, 160, 92)
    d.line((int(W * 0.08), int(W * 0.78), int(W * 0.92), int(W * 0.78)), fill=gold, width=2 * SS)
    spaced(d, (int(W * 0.08), int(W * 0.08)), "KVARTET MARLOW", font("Inter-Medium.ttf", 13), cream, 3)
    d.text((int(W * 0.08), int(W * 0.80)), "Plavi sat", font=font("Playfair-Italic.ttf", 36), fill=cream)
    return finish(img)


def cover_danube():
    W = S * SS
    img = vgrad(W, W, [(0, (38, 12, 22)), (0.45, (150, 52, 34)), (0.62, (236, 150, 66)),
                       (0.621, (40, 22, 30)), (1, (14, 8, 14))])
    d = ImageDraw.Draw(img)
    # sunce na horizontu
    hz = int(W * 0.62)
    r = int(W * 0.20)
    sun = Image.new("L", (W, W), 0)
    ImageDraw.Draw(sun).ellipse((W // 2 - r, hz - r, W // 2 + r, hz + r), fill=255)
    sun_col = vgrad(W, W, [(0, (255, 214, 140)), (0.62, (246, 128, 58)), (1, (246, 128, 58))])
    cut = np.asarray(sun).copy()
    cut[hz:, :] = 0
    img.paste(sun_col, (0, 0), Image.fromarray(cut))
    # reka: talasaste linije sa odsjajem
    for i in range(14):
        y = hz + 10 * SS + i * int(W * 0.026)
        amp = 3 * SS + i * 0.6 * SS
        pts = [(x, y + amp * math.sin(x / (22.0 * SS) + i * 0.9)) for x in range(0, W + 8, 8)]
        t = 1 - i / 14
        col = lerp((24, 12, 20), (246, 150, 70), t * 0.75)
        d.line(pts, fill=col, width=max(1, int((2.4 - i * 0.1) * SS)))
    cream = (250, 232, 208)
    spaced(d, (int(W * 0.08), int(W * 0.08)), "ORKESTAR TIHE REKE", font("Inter-Medium.ttf", 12), cream, 3)
    d.text((int(W * 0.08), int(W * 0.13)), "Ponoćni Dunav", font=font("Playfair-Regular.ttf", 34), fill=cream)
    return finish(img)


def cover_neon():
    W = S * SS
    img = Image.new("RGB", (W, W), (10, 8, 16))
    d = ImageDraw.Draw(img)
    # op-art koncentricni prstenovi sa pomerenim centrima
    for i in range(22, 0, -1):
        t = i / 22
        r = int(W * 0.46 * t)
        cx = int(W * 0.5 + (1 - t) * W * 0.12)
        cy = int(W * 0.46 - (1 - t) * W * 0.05)
        col = lerp((236, 64, 142), (38, 208, 206), 1 - t) if i % 2 == 0 else (10, 8, 16)
        d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=col)
    glow = img.filter(ImageFilter.GaussianBlur(18 * SS))
    img = Image.blend(img, glow, 0.35)
    # tamna traka pri dnu da bi tekst bio citljiv
    a = np.asarray(img).astype(np.float32)
    fade = np.clip((np.arange(W) / W - 0.62) / 0.16, 0, 1) ** 1.5 * 0.85
    a *= (1 - fade)[:, None, None]
    img = Image.fromarray(a.astype(np.uint8))
    d = ImageDraw.Draw(img)
    white = (238, 236, 244)
    spaced(d, (int(W * 0.08), int(W * 0.86)), "SINTIJA VEKTOR", font("Inter-Medium.ttf", 12), white, 4)
    d.text((int(W * 0.08), int(W * 0.74)), "Neonski puls", font=font("Inter-Light.ttf", 30), fill=white)
    return finish(img)


def cover_autumn():
    W = S * SS
    img = vgrad(W, W, [(0, (22, 40, 32)), (1, (12, 24, 20))])
    d = ImageDraw.Draw(img)
    gold = (206, 170, 102)
    cream = (234, 224, 200)
    m = int(W * 0.06)
    d.rectangle((m, m, W - m, W - m), outline=gold, width=2 * SS)
    d.rectangle((m + 6 * SS, m + 6 * SS, W - m - 6 * SS, W - m - 6 * SS), outline=gold, width=1 * SS)
    # stilizovane orguljske cevi / lisce: vertikalni stubovi sa lukovima
    n = 11
    bw = int(W * 0.045)
    x0 = int(W * 0.5 - (n * bw * 1.6) / 2)
    for i in range(n):
        h = int(W * (0.18 + 0.22 * math.sin(math.pi * (i + 0.5) / n)))
        x = int(x0 + i * bw * 1.6)
        yb = int(W * 0.66)
        col = lerp((176, 92, 44), (214, 160, 72), i / (n - 1))
        d.rounded_rectangle((x, yb - h, x + bw, yb), radius=bw // 2, fill=col)
    d.line((int(W * 0.18), int(W * 0.68), int(W * 0.82), int(W * 0.68)), fill=gold, width=2 * SS)
    f = font("Playfair-Regular.ttf", 30)
    t = "Jesenja svita"
    d.text(((W - d.textlength(t, font=f)) / 2, int(W * 0.72)), t, font=f, fill=cream)
    f2 = font("Inter-Medium.ttf", 11)
    t2 = "KAMERNI ANSAMBL OPUS 7"
    tw = sum(d.textlength(c, font=f2) + 3 * SS for c in t2)
    spaced(d, ((W - tw) / 2, int(W * 0.84)), t2, f2, gold, 3)
    return finish(img)


# ---------------------------------------------------------------- vinil

def vinyl(size=300):
    W = size * SS
    y, x = np.mgrid[0:W, 0:W]
    cx = cy = (W - 1) / 2
    dx, dy = x - cx, y - cy
    r = np.sqrt(dx * dx + dy * dy) / (W / 2)
    ang = np.arctan2(dy, dx)
    base = np.full((W, W), 16.0)
    # brazde
    grooves = (5.0 * np.sin(r * 520) + 3.0 * np.sin(r * 1310 + 1.3)) * (1 + (np.cos(2 * (ang + 0.75)) ** 10) * 2.5)
    zone = (r > 0.36) & (r < 0.96)
    base += np.where(zone, grooves, 0)
    # tihe trake izmedju numera
    for rr in (0.52, 0.64, 0.77, 0.88):
        base += np.where(np.abs(r - rr) < 0.006, 9, 0)
    # anizotropni odsjaj (dva suprotna klina svetla)
    sheen = (np.cos(2 * (ang + 0.75)) ** 10) * 70 * np.clip((r - 0.3) / 0.6, 0, 1)
    base += np.where(zone, sheen, 0)
    # ivica
    base += np.where((r > 0.965) & (r < 1.0), 14, 0)
    v = np.clip(base, 0, 255)
    rgb = np.stack([v, v * 0.97, v * 0.95], -1)
    alpha = np.clip((1.0 - r) * W / 2, 0, 1) * 255
    rgba = np.concatenate([rgb, alpha[..., None]], -1).astype(np.uint8)
    img = Image.fromarray(rgba, "RGBA").resize((size, size), Image.LANCZOS)
    return img


# ---------------------------------------------------------------- Nixie cifre

def nixie(ch, w=140, h=230):
    """Vraca (nit, sjaj) kao alfa slike; boju dodaje LVGL (image_recolor)."""
    f = ImageFont.truetype(os.path.join(FONTS, "Inter-ExtraLight.ttf"), 215 * SS)
    core = Image.new("L", (w * SS, h * SS), 0)
    ImageDraw.Draw(core).text((w * SS // 2, h * SS // 2), ch, font=f, fill=255, anchor="mm",
                              stroke_width=SS, stroke_fill=255)
    core = core.resize((w, h), Image.LANCZOS)
    c = np.asarray(core).astype(np.float32)
    near = np.asarray(core.filter(ImageFilter.GaussianBlur(4))).astype(np.float32)
    far = np.asarray(core.filter(ImageFilter.GaussianBlur(13))).astype(np.float32)
    g = np.clip(near * 1.1 + far * 1.3, 0, 235)
    # sjaj se gasi ka ivici slike da se ne vidi pravougaonik
    y, x = np.mgrid[0:h, 0:w]
    edge = np.clip(np.minimum(np.minimum(x, w - 1 - x), np.minimum(y, h - 1 - y)) / 14.0, 0, 1)
    return Image.fromarray(c.astype(np.uint8)), Image.fromarray((g * edge).astype(np.uint8))


# ---------------------------------------------------------------- LVGL izvoz

def write_c(img, name, fmt):
    w, h = img.size
    if fmt == "A8":
        data = np.asarray(img.convert("L")).tobytes()
        cf, stride = "LV_COLOR_FORMAT_A8", w
    elif fmt == "RGB565":
        a = np.asarray(img.convert("RGB")).astype(np.uint16)
        v = ((a[..., 0] >> 3) << 11) | ((a[..., 1] >> 2) << 5) | (a[..., 2] >> 3)
        data = v.astype("<u2").tobytes()
        cf, stride = "LV_COLOR_FORMAT_RGB565", w * 2
    else:  # ARGB8888 (u memoriji B,G,R,A)
        a = np.asarray(img.convert("RGBA"))
        data = a[..., [2, 1, 0, 3]].tobytes()
        cf, stride = "LV_COLOR_FORMAT_ARGB8888", w * 4
    lines = []
    for i in range(0, len(data), 24):
        lines.append("    " + ",".join("0x%02x" % b for b in data[i:i + 24]) + ",")
    src = f"""/* Automatski generisano: tools/gen_assets.py - ne menjati rucno. */
#include "lvgl.h"

#ifndef LV_ATTRIBUTE_LARGE_CONST
#define LV_ATTRIBUTE_LARGE_CONST
#endif

static LV_ATTRIBUTE_LARGE_CONST const uint8_t {name}_map[] = {{
{chr(10).join(lines)}
}};

const lv_image_dsc_t {name} = {{
    .header.magic = LV_IMAGE_HEADER_MAGIC,
    .header.cf = {cf},
    .header.w = {w},
    .header.h = {h},
    .header.stride = {stride},
    .data_size = sizeof({name}_map),
    .data = {name}_map,
}};
"""
    with open(os.path.join(OUT, name + ".c"), "w") as f:
        f.write(src)
    img.save(os.path.join(PREVIEW, name + ".png"))
    print("  ", name, w, "x", h, fmt)


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    os.makedirs(PREVIEW, exist_ok=True)
    write_c(cover_blue_hour(), "img_cover_blue_hour", "RGB565")
    write_c(cover_danube(), "img_cover_danube", "RGB565")
    write_c(cover_neon(), "img_cover_neon", "RGB565")
    write_c(cover_autumn(), "img_cover_autumn", "RGB565")
    write_c(vinyl(S), "img_vinyl", "ARGB8888")
    for n in range(10):
        core, halo = nixie(str(n))
        write_c(core, f"img_nixie_core_{n}", "A8")
        write_c(halo, f"img_nixie_glow_{n}", "A8")
