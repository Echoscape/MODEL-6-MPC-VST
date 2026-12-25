#!/usr/bin/env python3
"""art.py - paints every picture Model 6's skin uses into assets/.

    python3 "plugins/Model 6/art.py"            # all pages
    python3 "plugins/Model 6/art.py" dist mod   # some pages

Pages: dist (grungy metal), delay (psychedelic echo), filter (scratchy ink + watercolour),
mod (liquid chrome swirl), amp (stencil graffiti on brick), board (pedalboard + mini pedals).
Original artwork only: no logos, names or trade dress of any real pedal maker.
"""
import math
import os
import random
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageChops

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from art_lib import *  # noqa: F401,F403

ASSETS = os.path.join(HERE, "assets")


FACE_MODE = False                       # True: paint pages without control plates (faces for the mini pedals)
FACES = os.path.join(HERE, "build", "art_faces")


def save(img, name):
    if FACE_MODE and name.startswith("bg_"):
        os.makedirs(FACES, exist_ok=True)
        img.save(os.path.join(FACES, "face_" + name[3:]))
        return
    img.save(os.path.join(ASSETS, name))
    print("wrote", name, img.size)


# The slots each page uses (col, row) - plates go under these so text stays readable.
USED = {
    "dist":   [(0, 0), (1, 0), (2, 0), (0, 1), (1, 1), (2, 1), (1, 3)],
    "mod":    [(0, 0), (1, 0), (2, 0), (3, 0), (0, 1), (1, 1), (1, 3)],
    "filter": [(0, 0), (1, 0), (2, 0), (3, 0), (0, 1), (1, 1), (2, 1), (1, 3)],
    "delay":  [(0, 0), (1, 0), (2, 0), (3, 0), (0, 1), (1, 1), (2, 1), (3, 1), (1, 3)],
    "amp":    [(0, 0), (1, 0), (2, 0), (3, 0), (0, 1), (1, 1), (2, 1), (3, 1), (0, 2), (1, 3)],
}
TITLE_BAND = (0, 330, W, 160)


def used(key):
    return [] if FACE_MODE else USED[key]          # row 3 area (between the knob rows and the footswitch row)


# ================================================================================================ DIST

def steel(w, h, seed=1, tone=(150, 152, 158)):
    """Brushed steel with uneven tone."""
    r = rng(seed)
    grain = r.random((h, w)).astype(np.float32)
    grain = motion_blur_x(grain, 60)
    grain = normalise(grain)
    low = fbm(w, h, 220, 4, seed + 5)
    v = 0.55 + 0.25 * (grain - 0.5) * 2.2 + 0.35 * (low - 0.5)
    base = np.array(tone, np.float32)
    rgb = base[None, None, :] * v[..., None]
    return rgb


def grunge(rgb, seed=2, rust=0.8, grime=0.7):
    h, w = rgb.shape[:2]
    # Rust: blotchy orange-brown where coarse noise is high, with fine pitting inside.
    n = fbm(w, h, 140, 5, seed)
    pit = fbm(w, h, 10, 3, seed + 9)
    rust_a = np.clip((n - 0.56) * 5.0, 0, 1) * (0.55 + 0.45 * pit) * rust
    rust_c = colorize(fbm(w, h, 40, 4, seed + 3), [(0, (92, 40, 18)), (0.5, (150, 72, 28)), (1, (196, 112, 52))])
    rgb = rgb * (1 - rust_a[..., None]) + rust_c * rust_a[..., None]
    # Grime: darker toward edges and in low spots.
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    edge = np.minimum.reduce([xx, yy, w - 1 - xx, h - 1 - yy]) / 90.0
    vign = 1.0 - grime * 0.55 * np.clip(1.0 - edge, 0, 1) ** 2
    dirt = 1.0 - grime * 0.35 * np.clip((fbm(w, h, 70, 4, seed + 13) - 0.45) * 2.5, 0, 1)
    return rgb * (vign * dirt)[..., None]


def scratches(img, seed=3, n=260):
    rnd = random.Random(seed)
    c = Cairo(img.width, img.height)
    cr = c.ctx
    for _ in range(n):
        x, y = rnd.uniform(0, img.width), rnd.uniform(0, img.height)
        ang = rnd.gauss(0.0, 0.5) if rnd.random() < 0.7 else rnd.uniform(0, math.pi)
        ln = rnd.uniform(15, 140)
        light = rnd.random() < 0.6
        c.rgba((235, 235, 240, rnd.randint(25, 70)) if light else (20, 18, 16, rnd.randint(30, 80)))
        cr.set_line_width(rnd.uniform(0.6, 1.6))
        cr.move_to(x, y)
        cr.curve_to(x + math.cos(ang) * ln * 0.3, y + math.sin(ang) * ln * 0.3 + rnd.uniform(-4, 4),
                    x + math.cos(ang) * ln * 0.7, y + math.sin(ang) * ln * 0.7 + rnd.uniform(-4, 4),
                    x + math.cos(ang) * ln, y + math.sin(ang) * ln)
        cr.stroke()
    img.alpha_composite(c.image())


def bolt(img, cx, cy, r=13, seed=0):
    """A hex bolt head with a rust ring."""
    c = Cairo(img.width, img.height)
    cr = c.ctx
    c.rgba((40, 30, 24, 140)); cr.arc(cx + 1.5, cy + 2.5, r + 4, 0, 2 * math.pi); cr.fill()      # shadow
    c.rgba((120, 62, 30, 120)); cr.arc(cx, cy, r + 5, 0, 2 * math.pi); cr.fill()                  # rust ring
    pts = [(cx + r * math.cos(math.pi / 3 * i + seed), cy + r * math.sin(math.pi / 3 * i + seed)) for i in range(6)]
    grad = cairo.LinearGradient(cx - r, cy - r, cx + r, cy + r)
    grad.add_color_stop_rgba(0, 0.86, 0.86, 0.88, 1); grad.add_color_stop_rgba(1, 0.32, 0.32, 0.35, 1)
    cr.set_source(grad)
    cr.move_to(*pts[0]); [cr.line_to(*p) for p in pts[1:]]; cr.close_path(); cr.fill_preserve()
    c.rgba((20, 20, 22, 200)); cr.set_line_width(1.2); cr.stroke()
    c.rgba((30, 30, 34, 220)); cr.arc(cx, cy, r * 0.38, 0, 2 * math.pi); cr.fill()
    img.alpha_composite(c.image())


def recessed_plate(img, rect, radius=14, fill=(22, 22, 26, 225), light=(230, 230, 235, 70), dark=(0, 0, 0, 160)):
    """A recessed (inset) panel: dark fill, dark top-left inner edge, light bottom-right lip."""
    x, y, w, h = rect
    c = Cairo(img.width, img.height)
    cr = c.ctx

    def rr(dx, dy, ww, hh, r):
        cr.new_sub_path()
        cr.arc(dx + ww - r, dy + r, r, -math.pi / 2, 0)
        cr.arc(dx + ww - r, dy + hh - r, r, 0, math.pi / 2)
        cr.arc(dx + r, dy + hh - r, r, math.pi / 2, math.pi)
        cr.arc(dx + r, dy + r, r, math.pi, 1.5 * math.pi)
        cr.close_path()

    c.rgba(light); rr(x + 1.5, y + 2, w, h, radius); cr.fill()            # bottom-right lip catches light
    c.rgba(dark); rr(x - 1.5, y - 1.5, w, h, radius); cr.fill()           # top-left shadow edge
    c.rgba(fill); rr(x, y, w, h, radius); cr.fill()
    img.alpha_composite(c.image())


def engraved_text(img, xy, text, fnt, anchor="mm", depth=3, fill=(26, 24, 24, 235), hi=(235, 235, 240, 110)):
    w, h = img.size
    img.alpha_composite(text_layer(w, h, (xy[0] + depth * 0.6, xy[1] + depth * 0.8), text, fnt, hi, anchor))
    img.alpha_composite(text_layer(w, h, (xy[0] - depth * 0.4, xy[1] - depth * 0.5), text, fnt, (0, 0, 0, 120), anchor))
    img.alpha_composite(text_layer(w, h, xy, text, fnt, fill, anchor))


def page_dist():
    rgb = steel(W, H, seed=11)
    rgb = grunge(rgb, seed=12, rust=0.9, grime=0.8)
    img = to_img(rgb)
    scratches(img, seed=13)

    # Diamond-tread strip along the footswitch row.
    c = Cairo(W, H); cr = c.ctx
    ty0 = 478
    for j, y in enumerate(range(ty0, H + 20, 22)):
        for i, x in enumerate(range(-20 + (11 if j % 2 else 0), W + 20, 22)):
            ang = 0.6 if (i + j) % 2 else -0.6
            cr.save(); cr.translate(x, y); cr.rotate(ang)
            c.rgba((210, 212, 218, 90)); cr.rectangle(-8, -2.2, 16, 4.4); cr.fill()
            c.rgba((10, 10, 12, 90)); cr.rectangle(-8, 2.2, 16, 1.6); cr.fill()
            cr.restore()
    c.rgba((0, 0, 0, 150)); cr.rectangle(0, ty0 - 16, W, 4); cr.fill()
    c.rgba((230, 230, 235, 60)); cr.rectangle(0, ty0 - 12, W, 2); cr.fill()
    img.alpha_composite(c.image())

    # Welded seam frame.
    frame = Cairo(W, H); cr = frame.ctx
    frame.rgba((0, 0, 0, 120)); cr.set_line_width(10); cr.rectangle(5, 5, W - 10, H - 10); cr.stroke()
    frame.rgba((210, 210, 215, 60)); cr.set_line_width(2); cr.rectangle(11, 11, W - 22, H - 22); cr.stroke()
    img.alpha_composite(frame.image())

    for (col, row) in used("dist"):
        recessed_plate(img, slot_rect(col, row, 7))

    # Serial plate in the free top-right corner.
    px, py, pw, ph = SLOT_X[3] - 4, SLOT_Y[0] - 4, SLOT_W + 8, 2 * SLOT_H + 51
    plate = to_img(grunge(steel(pw, ph, seed=21, tone=(178, 176, 168)), seed=22, rust=0.5, grime=0.5))
    plate.putalpha(rounded_mask(pw, ph, (0, 0, pw - 1, ph - 1), 10))
    sh = Image.new("RGBA", (W, H), (0, 0, 0, 0)); sh.paste(Image.new("RGBA", (pw, ph), (0, 0, 0, 170)), (px + 5, py + 7), plate)
    img.alpha_composite(sh.filter(ImageFilter.GaussianBlur(6)))
    img.alpha_composite(plate, (px, py))
    engraved_text(img, (px + pw / 2, py + 52), "GRIT UNIT", font("BlackOpsOne-Regular.ttf", 38), depth=2)
    engraved_text(img, (px + pw / 2, py + 104), "No. 06", font("BlackOpsOne-Regular.ttf", 30), depth=2)
    engraved_text(img, (px + pw / 2, py + 152), "8 DRIVE MODELS", font("BlackOpsOne-Regular.ttf", 22), depth=1.5)
    engraved_text(img, (px + pw / 2, py + 196), "ECHOSCAPE", font("BlackOpsOne-Regular.ttf", 22), depth=1.5)
    for bx, by in [(px + 18, py + 18), (px + pw - 18, py + 18), (px + 18, py + ph - 18), (px + pw - 18, py + ph - 18)]:
        bolt(img, bx, by, 8, seed=bx * 0.1)

    # Big engraved title across the middle band.
    engraved_text(img, (W / 2, 404), "DISTORTION", font("MetalMania-Regular.ttf", 112), depth=4,
                  fill=(30, 22, 20, 240), hi=(240, 230, 220, 120))
    # Hazard stripes either side of the footswitch row.
    hz = Cairo(W, H); cr = hz.ctx
    for x0, x1 in [(SLOT_X[2] - 8, W - 30)]:
        cr.save(); cr.rectangle(x0, 520, x1 - x0, 60); cr.clip()
        for k in range(-4, 40):
            hz.rgba((236, 178, 34, 190)) if k % 2 else hz.rgba((18, 16, 14, 200))
            xs = x0 + k * 28
            cr.move_to(xs, 580); cr.line_to(xs + 28, 580); cr.line_to(xs + 88, 520); cr.line_to(xs + 60, 520); cr.close_path(); cr.fill()
        cr.restore()
    img.alpha_composite(hz.image())
    # Grime over the stripes too.
    dirt = to_img(np.zeros((H, W, 3)), np.clip((fbm(W, H, 50, 4, 77) - 0.5) * 1.6, 0, 0.55))
    img.alpha_composite(dirt)

    for bx, by in [(30, 30), (W - 30, 30), (30, H - 30), (W - 30, H - 30), (W / 2, 30), (W / 2, H - 30)]:
        bolt(img, bx, by, 13, seed=bx * 0.01)
    save(img.convert("RGB").convert("RGBA"), "bg_dist.png")
    return img


# ================================================================================================ DELAY

def hsv(h, s, v, a=255):
    import colorsys
    r, g, b = colorsys.hsv_to_rgb(h % 1.0, s, v)
    return (int(r * 255), int(g * 255), int(b * 255), a)


def rr_path(cr, x, y, w, h, r):
    cr.new_sub_path()
    cr.arc(x + w - r, y + r, r, -math.pi / 2, 0)
    cr.arc(x + w - r, y + h - r, r, 0, math.pi / 2)
    cr.arc(x + r, y + h - r, r, math.pi / 2, math.pi)
    cr.arc(x + r, y + r, r, math.pi, 1.5 * math.pi)
    cr.close_path()


def echo_text(img, xy, text, fnt, n=7, step=(9, 7), hue0=0.83, anchor="mm", front=(255, 250, 240, 255)):
    """Text with a trail of hue-shifted, fading echoes behind it (furthest drawn first)."""
    w, h = img.size
    for i in range(n, 0, -1):
        a = int(220 * (1 - i / (n + 1)) ** 1.3)
        col = hsv(hue0 + i * 0.07, 0.85, 1.0, a)
        lay = text_layer(w, h, (xy[0] + step[0] * i, xy[1] + step[1] * i), text, fnt, col, anchor)
        img.alpha_composite(lay)
    g = text_layer(w, h, xy, text, fnt, hsv(hue0, 0.6, 1.0, 255), anchor)
    img.alpha_composite(glow(g, 14, 1.6))
    img.alpha_composite(text_layer(w, h, xy, text, fnt, front, anchor))


def page_delay():
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    cx, cy = 980.0, 420.0
    rad = np.hypot(xx - cx, yy - cy)
    ang = np.arctan2(yy - cy, xx - cx)
    warp = fbm(W, H, 260, 4, 41)
    # Concentric ripples that twist with angle: the "echo" of a sound wave.
    rings = 0.5 + 0.5 * np.sin(rad / 23.0 - ang * 2.0 + warp * 6.0)
    swirl = 0.5 + 0.5 * np.sin(ang * 5.0 + rad / 90.0 + warp * 4.0)
    t = 0.55 * rings + 0.45 * swirl
    rgb = colorize(t, [(0, (18, 6, 40)), (0.35, (56, 12, 92)), (0.6, (140, 24, 120)), (0.8, (232, 84, 96)), (1.0, (255, 186, 70))])
    dark = np.clip(1.15 - rad / 1300.0, 0.35, 1.0) * (0.55 + 0.45 * fbm(W, H, 120, 3, 42))
    rgb = rgb * dark[..., None] * 0.85
    img = to_img(rgb)

    # Echo-trailed pedal outlines: the pedal casts a rainbow of delayed copies down-right.
    for i in range(9, -1, -1):
        c = Cairo(W, H); cr = c.ctx
        off = i * 14
        a = 255 if i == 0 else int(150 * (1 - i / 10) ** 1.2)
        c.rgba(hsv(0.55 + i * 0.06, 0.9, 1.0, a))
        cr.set_line_width(4 if i == 0 else 3)
        rr_path(cr, 6 + off, 6 + off * 0.6, W - 12 - 10 * 14, H - 12 - 10 * 14 * 0.6, 30)
        cr.stroke()
        img.alpha_composite(c.image())

    # Plates: smoked glass with a neon rim and its own small echo.
    for (col, row) in used("delay"):
        x, y, w, h = slot_rect(col, row, 7)
        c = Cairo(W, H); cr = c.ctx
        for k in (3, 2, 1):
            c.rgba(hsv(0.5 + 0.08 * k, 0.9, 1.0, 70 - 15 * k)); cr.set_line_width(2)
            rr_path(cr, x + 5 * k, y + 4 * k, w, h, 16); cr.stroke()
        c.rgba((10, 4, 22, 220)); rr_path(cr, x, y, w, h, 16); cr.fill()
        c.rgba((120, 230, 255, 200)); cr.set_line_width(2); rr_path(cr, x, y, w, h, 16); cr.stroke()
        img.alpha_composite(glow(c.image(), 3, 1.0))
        img.alpha_composite(c.image())

    echo_text(img, (W / 2 - 90, 404), "ECHO", font("Monoton-Regular.ttf", 120), n=6, step=(30, -6), hue0=0.52)
    sub = font("Audiowide-Regular.ttf", 24)
    img.alpha_composite(text_layer(W, H, (W / 2 - 90, 470), "9 ECHOES  ·  UP TO 4 SECONDS  ·  TEMPO SYNC", sub, (255, 236, 220, 230), "mm"))

    # Echo dots trailing off to the right of the footswitch.
    c = Cairo(W, H); cr = c.ctx
    for i in range(9):
        r = 26 - i * 2.4
        c.rgba(hsv(0.52 + i * 0.06, 0.8, 1.0, int(230 * (1 - i / 10))))
        cr.arc(700 + i * 62, 551, r, 0, 2 * math.pi); cr.fill()
    img.alpha_composite(glow(c.image(), 8, 1.4)); img.alpha_composite(c.image())
    save(img, "bg_delay.png")
    return img


# ================================================================================================ FILTER

def paper(w, h, seed=51):
    base = np.array((245, 239, 225), np.float32)
    fib = motion_blur_x(rng(seed).random((h, w)).astype(np.float32), 9)
    tone = fbm(w, h, 200, 4, seed + 1)
    speck = (rng(seed + 2).random((h, w)) > 0.9985).astype(np.float32)
    v = 0.94 + 0.05 * (normalise(fib) - 0.5) + 0.06 * (tone - 0.5) - 0.25 * blur(speck, 0.8)
    return base[None, None, :] * v[..., None]


def wash_alpha(w, h, shape_mask_arr, seed, strength=0.75, edge=1.6, gran=0.35):
    """Watercolour pigment alpha from a 0..1 shape: soft, granulated, darker at the drying edge."""
    soft = blur(shape_mask_arr, 2.0)
    inner = blur(shape_mask_arr, 9.0)
    rim = np.clip(soft - inner, 0, 1) * edge                        # pigment pools at the edge
    g = fbm(w, h, 6, 3, seed) * gran + fbm(w, h, 60, 3, seed + 1) * 0.35
    return np.clip(soft * (strength - 0.35 + g) + rim, 0, 1)


def blob_shape(w, h, cx, cy, r, seed, rough=0.45, stretch=(1.0, 1.0)):
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    n = fbm(w, h, r * 0.6, 4, seed)
    d = np.hypot((xx - cx) / stretch[0], (yy - cy) / stretch[1]) / r
    return (d + (n - 0.5) * rough * 2.0 < 1.0).astype(np.float32)


def multiply_pigment(rgb, alpha, colour):
    c = np.array(colour, np.float32) / 255.0
    return rgb * (1.0 - alpha[..., None] * (1.0 - c[None, None, :]))


def splatter(w, h, cx, cy, spread, n, seed):
    rnd = random.Random(seed)
    m = Image.new("L", (w, h), 0); d = ImageDraw.Draw(m)
    for _ in range(n):
        ang = rnd.uniform(0, 2 * math.pi); dist = abs(rnd.gauss(0, spread))
        r = max(1.0, rnd.paretovariate(2.2) * 2.0)
        x, y = cx + math.cos(ang) * dist, cy + math.sin(ang) * dist
        d.ellipse([x - r, y - r, x + r, y + r], fill=255)
    return np.asarray(m, np.float32) / 255.0


def ink_rect(cr, x, y, w, h, rnd, passes=3, amount=2.2):
    for _ in range(passes):
        o = rnd.uniform(-2.5, 2.5)
        jitter_line(cr, x - 6 + o, y + o, x + w + 7, y + rnd.uniform(-2, 2), rnd, amount)
        jitter_line(cr, x + w + o, y - 6, x + w + rnd.uniform(-2, 2), y + h + 7, rnd, amount)
        jitter_line(cr, x + w + 6, y + h + o, x - 7, y + h + rnd.uniform(-2, 2), rnd, amount)
        jitter_line(cr, x + o, y + h + 6, x + rnd.uniform(-2, 2), y - 7, rnd, amount)
        cr.stroke()


def page_filter():
    rgb = paper(W, H)
    # Watercolour splashes: big soft blooms in four hues, each with splatter.
    blooms = [(170, 430, 170, (40, 170, 190), (1.5, 0.9)), (560, 560, 150, (240, 120, 60), (1.3, 0.8)),
              (900, 380, 190, (220, 60, 130), (1.4, 1.0)), (1180, 560, 140, (250, 200, 50), (1.0, 1.2)),
              (1060, 110, 150, (90, 120, 220), (1.5, 0.9)), (320, 90, 120, (120, 200, 90), (1.8, 0.8))]
    for i, (cx, cy, r, col, st) in enumerate(blooms):
        a = wash_alpha(W, H, blob_shape(W, H, cx, cy, r, 60 + i, 0.5, st), 70 + i, 0.8)
        rgb = multiply_pigment(rgb, a * 0.85, col)
        s = splatter(W, H, cx, cy, r * 0.9, 70, 90 + i)
        rgb = multiply_pigment(rgb, blur(s, 0.7) * 0.9, tuple(int(v * 0.8) for v in col))
    # Dark ink washes under every control so the white text stays readable.
    for k, (col, row) in enumerate(used("filter")):
        x, y, w, h = slot_rect(col, row, 6)
        yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
        n = fbm(W, H, 40, 4, 200 + k)
        inside = ((xx > x - (n - 0.5) * 18) & (xx < x + w + (n - 0.5) * 18) &
                  (yy > y - (n - 0.5) * 14) & (yy < y + h + (n - 0.5) * 14)).astype(np.float32)
        a = wash_alpha(W, H, inside, 300 + k, strength=1.25, edge=0.6, gran=0.15)
        rgb = multiply_pigment(rgb, np.clip(a, 0, 0.97), (30, 24, 66))
    img = to_img(rgb)

    rnd = random.Random(7)
    c = Cairo(W, H); cr = c.ctx
    cr.set_line_cap(cairo.LINE_CAP_ROUND)
    # Scratchy sketch of the pedal's body, drawn several times like a restless pen.
    c.rgba((20, 18, 30, 210)); cr.set_line_width(2.0)
    ink_rect(cr, 12, 12, W - 24, H - 24, rnd, passes=3, amount=3.0)
    for (col, row) in used("filter"):
        x, y, w, h = slot_rect(col, row, 6)
        c.rgba((20, 18, 30, 170)); cr.set_line_width(1.4)
        ink_rect(cr, x, y, w, h, rnd, passes=2, amount=1.6)
    # Cross-hatching in the corners of the body.
    c.rgba((30, 26, 40, 90)); cr.set_line_width(1.0)
    for (x0, y0, sx, sy) in [(20, H - 20, 1, -1), (W - 20, H - 20, -1, -1)]:
        for k in range(0, 160, 9):
            jitter_line(cr, x0 + sx * k, y0, x0, y0 + sy * k, rnd, 1.0, 12); cr.stroke()
            jitter_line(cr, x0 + sx * k, y0 + sy * 6, x0 + sx * 6, y0 + sy * k, rnd, 1.0, 12); cr.stroke()
    # A hand-sketched resonant filter curve across the free right side of the middle band.
    c.rgba((22, 20, 34, 220)); cr.set_line_width(3.0)
    for p in range(3):
        cr.move_to(700, 380 + rnd.uniform(-2, 2))
        for i in range(0, 501, 6):
            t = i / 500.0
            peak = 70 * math.exp(-((t - 0.55) ** 2) / 0.004)
            yv = 380 - peak + (max(t - 0.55, 0.0) ** 1.4) * 260
            cr.line_to(700 + i + rnd.uniform(-1.2, 1.2), yv + rnd.uniform(-1.2, 1.2))
        cr.stroke()
    jitter_line(cr, 690, 470, 1220, 470, rnd, 1.2); cr.stroke()
    jitter_line(cr, 700, 300, 700, 478, rnd, 1.2); cr.stroke()
    img.alpha_composite(c.image())

    ink = (22, 20, 34, 255)
    hand = font("RockSalt-Regular.ttf", 78)
    img.alpha_composite(text_layer(W, H, (330, 408), "Filter", hand, ink, "mm"))
    c2 = Cairo(W, H); cr = c2.ctx; c2.rgba((200, 40, 110, 220)); cr.set_line_width(4); cr.set_line_cap(cairo.LINE_CAP_ROUND)
    jitter_line(cr, 150, 462, 520, 452, rnd, 2.0, 30); cr.stroke()
    jitter_line(cr, 180, 474, 470, 468, rnd, 2.0, 30); cr.stroke()
    img.alpha_composite(c2.image())
    small = font("RockSalt-Regular.ttf", 20)
    img.alpha_composite(text_layer(W, H, (962, 495), "freq  ->", small, ink, "mm"))
    img.alpha_composite(text_layer(W, H, (1010, 305), "Q!", font("RockSalt-Regular.ttf", 30), (200, 40, 110, 255), "mm"))
    save(img, "bg_filter.png")
    return img


# ================================================================================================ MOD

def warp_sample(field, xs, ys):
    from scipy.ndimage import map_coordinates
    return map_coordinates(field, [ys, xs], order=1, mode="mirror")


def liquid_chrome(w, h, seed=31, scale=420.0, swirl_c=(0.62, 0.55), swirl_amt=2.6):
    """Domain-warped, swirled noise rendered as polished liquid chrome with an oil-slick sheen."""
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    # A big twist around one point: the "swirl".
    cx, cy = w * swirl_c[0], h * swirl_c[1]
    dx, dy = xx - cx, yy - cy
    r = np.hypot(dx, dy)
    a = swirl_amt * np.exp(-r / (0.45 * w))
    sx = cx + dx * np.cos(a) - dy * np.sin(a)
    sy = cy + dx * np.sin(a) + dy * np.cos(a)
    big = 1.8
    fw, fh = int(w * big), int(h * big)
    n1 = fbm(fw, fh, scale, 3, seed, gain=0.45)
    n2 = fbm(fw, fh, scale, 3, seed + 7, gain=0.45)
    ox, oy = w * 0.4, h * 0.4
    qx = warp_sample(n1, sx + ox, sy + oy) - 0.5
    qy = warp_sample(n2, sx + ox, sy + oy) - 0.5
    k = scale * 1.1
    v = warp_sample(n1, sx + ox + k * qx, sy + oy + k * qy)
    v = blur(normalise(v), 3.0)
    # Chrome: broad reflective bands (sky, horizon line, ground) following the flowing field.
    t = (v * 7.0) % 1.0
    refl = colorize(t, [(0, (8, 8, 16)), (0.1, (40, 42, 60)), (0.36, (196, 204, 226)), (0.48, (255, 255, 255)),
                        (0.53, (24, 24, 38)), (0.72, (96, 102, 128)), (1, (8, 8, 16))])
    gy, gx = np.gradient(v)
    shade = np.clip(0.5 + (gx * -0.6 + gy * -0.8) * 160.0, 0, 1)
    spec = np.clip((shade - 0.8) * 5.0, 0, 1) ** 2
    rgb = refl * (0.75 + 0.5 * shade[..., None])
    # Thin-film iridescence (oil slick) washing over the mid-tones.
    lum = rgb.mean(axis=2) / 255.0
    film = colorize((v * 2.2) % 1.0, [(0, (255, 90, 210)), (0.25, (90, 170, 255)), (0.5, (70, 255, 210)),
                                       (0.75, (255, 225, 110)), (1, (255, 90, 210))])
    amt = np.clip(0.45 * (1 - np.abs(lum - 0.45) * 1.8), 0, 0.4)
    rgb = rgb * (1 - amt[..., None]) + film * amt[..., None]
    rgb = rgb + 110.0 * spec[..., None]
    return rgb, v


def chrome_text(img, xy, text, fnt, anchor="mm", seed=5):
    w, h = img.size
    mask = text_mask(w, h, xy, text, fnt, anchor)
    bbox = mask.getbbox()
    yy = np.mgrid[0:h, 0:w][0].astype(np.float32)
    t = np.clip((yy - bbox[1]) / max(1, bbox[3] - bbox[1]), 0, 1)
    ramp = colorize(t, [(0, (255, 255, 255)), (0.45, (150, 160, 190)), (0.5, (30, 30, 44)), (0.62, (120, 110, 160)),
                        (0.8, (235, 220, 255)), (1, (90, 90, 120))])
    outline = text_layer(w, h, xy, text, fnt, (10, 8, 20, 255), anchor, stroke=5, stroke_fill=(10, 8, 20, 255))
    img.alpha_composite(glow(outline, 12, 1.2))
    img.alpha_composite(outline)
    img.alpha_composite(texture_fill(mask, ramp))


def chrome_plate(img, rect, radius=16):
    x, y, w, h = rect
    c = Cairo(W, H); cr = c.ctx
    g = cairo.LinearGradient(x, y, x, y + h)
    for p, col in [(0, (1, 1, 1, 1)), (0.48, (0.55, 0.58, 0.68, 1)), (0.52, (0.12, 0.12, 0.18, 1)), (1, (0.85, 0.85, 0.95, 1))]:
        g.add_color_stop_rgba(p, *col)
    rr_path(cr, x - 4, y - 4, w + 8, h + 8, radius + 4); cr.set_source(g); cr.fill()
    c.rgba((12, 10, 24, 246)); rr_path(cr, x, y, w, h, radius); cr.fill()
    img.alpha_composite(c.image())


def page_mod():
    rgb, _ = liquid_chrome(W, H, seed=31)
    img = to_img(rgb)
    for (col, row) in used("mod"):
        chrome_plate(img, slot_rect(col, row, 6))
    chrome_text(img, (W / 2 + 140, 412), "MODULATION", font("Audiowide-Regular.ttf", 92))
    sub = font("Audiowide-Regular.ttf", 22)
    lay = text_layer(W, H, (W / 2 + 140, 476), "CHORUS · FLANGE · PHASE · VIBE · TREM · ROTARY · RING · PAN", sub, (255, 255, 255, 240), "mm",
                     stroke=3, stroke_fill=(10, 8, 20, 220))
    img.alpha_composite(lay)
    save(img, "bg_mod.png")
    return img


# ================================================================================================ AMP

def brick_wall(w, h, seed=81, bw=124, bh=42, mortar=6):
    r = np.random.default_rng(seed)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    row = (yy // bh).astype(int)
    shift = (row % 2) * (bw // 2)
    col = ((xx + shift) // bw).astype(int)
    bx = (xx + shift) % bw
    by = yy % bh
    is_mortar = (bx < mortar) | (by < mortar)
    ids = (row * 97 + col * 13) % 1024
    tint = r.random(1024)[ids]
    brick = colorize(tint, [(0, (122, 58, 42)), (0.5, (150, 74, 52)), (1, (170, 104, 78))])
    grain = fbm(w, h, 8, 3, seed + 1)
    brick = brick * (0.75 + 0.45 * grain[..., None])
    mort = np.array((150, 144, 132), np.float32) * (0.8 + 0.3 * fbm(w, h, 5, 2, seed + 2))[..., None]
    rgb = np.where(is_mortar[..., None], mort, brick)
    # Mortar lines are recessed: shade the edge just below/right of them.
    edge = ((bx >= mortar) & (bx < mortar + 3)) | ((by >= mortar) & (by < mortar + 3))
    rgb = rgb * np.where(edge, 0.72, 1.0)[..., None]
    return rgb, is_mortar


def spray(img, mask, colour, seed=0, overspray=6, alpha=1.0, drips=0, drip_len=(20, 90)):
    """Stencil spray paint: hard-edged fill with a speckled overspray halo and optional drips."""
    w, h = img.size
    m = np.asarray(mask, np.float32) / 255.0
    halo = blur(m, overspray) * 0.55
    speck = (rng(seed).random((h, w)) < blur(m, overspray * 1.6) * 0.2).astype(np.float32) * 0.7
    a = np.clip(np.maximum(m * (0.95 + 0.05 * fbm(w, h, 4, 2, seed + 3)), np.maximum(halo, speck)), 0, 1) * alpha
    layer = to_img(np.broadcast_to(np.array(colour[:3], np.float32), (h, w, 3)).copy(), a)
    img.alpha_composite(layer)
    if drips:
        rnd = random.Random(seed)
        ys, xs = np.nonzero(m > 0.5)
        if len(xs):
            c = Cairo(w, h); cr = c.ctx; cr.set_line_cap(cairo.LINE_CAP_ROUND)
            c.rgba((colour[0], colour[1], colour[2], int(235 * alpha)))
            for _ in range(drips):
                i = rnd.randrange(len(xs)); x = xs[i]
                col = np.nonzero(m[:, x] > 0.5)[0]; yb = col.max()
                ln = rnd.uniform(*drip_len); wd = rnd.uniform(2.0, 4.5)
                cr.set_line_width(wd); cr.move_to(x, yb - 2); cr.line_to(x + rnd.uniform(-1.5, 1.5), yb + ln); cr.stroke()
                cr.arc(x, yb + ln, wd * 0.9, 0, 2 * math.pi); cr.fill()
            img.alpha_composite(c.image())


def amp_stencil_mask(w, h, x, y, s):
    """An original stencil of an amp stack: head with knobs, a 2-speaker cab whose top speaker is a heart."""
    m = Image.new("L", (w, h), 0); d = ImageDraw.Draw(m)
    # Head.
    d.rounded_rectangle([x, y, x + 300 * s, y + 70 * s], radius=8 * s, fill=255)
    for k in range(6):
        cx = x + (60 + k * 40) * s; cy = y + 40 * s
        d.ellipse([cx - 9 * s, cy - 9 * s, cx + 9 * s, cy + 9 * s], fill=0)          # cut-out knobs (stencil holes)
    d.rectangle([x + 18 * s, y + 14 * s, x + 30 * s, y + 26 * s], fill=0)
    # Handle.
    d.rounded_rectangle([x + 110 * s, y - 16 * s, x + 190 * s, y - 4 * s], radius=6 * s, fill=255)
    # Cab, with stencil "bridges" left uncut around the speakers.
    cy0 = y + 80 * s
    d.rounded_rectangle([x, cy0, x + 300 * s, cy0 + 230 * s], radius=10 * s, fill=255)
    # Bottom speaker: ring cut-out with a bridge.
    bx, by, br = x + 150 * s, cy0 + 168 * s, 50 * s
    d.ellipse([bx - br, by - br, bx + br, by + br], fill=0)
    d.ellipse([bx - br * 0.55, by - br * 0.55, bx + br * 0.55, by + br * 0.55], fill=255)
    d.rectangle([bx - 4 * s, by - br, bx + 4 * s, by + br], fill=255)
    return m


def heart_mask(w, h, cx, cy, size):
    m = Image.new("L", (w, h), 0); d = ImageDraw.Draw(m)
    pts = []
    for i in range(200):
        t = 2 * math.pi * i / 200
        hx = 16 * math.sin(t) ** 3
        hy = 13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)
        pts.append((cx + hx * size / 16, cy - hy * size / 16))
    d.polygon(pts, fill=255)
    return m


def page_amp():
    rgb, is_mortar = brick_wall(W, H)
    # Whitewash over most of the wall, peeling away in patches to show the bricks.
    peel = fbm(W, H, 120, 5, 91)
    wash = np.clip((peel - 0.36) * 6.0, 0, 1) * (0.85 + 0.15 * fbm(W, H, 6, 2, 92))
    white = np.array((236, 232, 222), np.float32) * (0.92 + 0.08 * fbm(W, H, 30, 3, 93))[..., None]
    white = np.where(is_mortar[..., None], white * 0.93, white)
    rgb = rgb * (1 - wash[..., None]) + white * wash[..., None]
    grime = 1.0 - 0.25 * np.clip(fbm(W, H, 90, 4, 94) - 0.5, 0, 1) * 2
    img = to_img(rgb * grime[..., None])

    # Old, half-buffed tags underneath everything (faded, painted over).
    tags = [("ECHO", (255, 60, 150), 120, 210, -8, "PermanentMarker-Regular.ttf", 120),
            ("M6", (40, 200, 255), 830, 270, 6, "RubikWetPaint-Regular.ttf", 150),
            ("LOUD", (250, 210, 40), 1080, 420, -12, "PermanentMarker-Regular.ttf", 90)]
    for txt, col, x, y, rot, fn, size in tags:
        lay = text_layer(W, H, (x, y), txt, font(fn, size), col + (150,), "mm")
        lay = lay.rotate(rot, center=(x, y), resample=Image.BICUBIC)
        a = np.asarray(lay, np.float32); a[..., 3] *= np.clip(fbm(W, H, 40, 3, x) * 1.6 - 0.3, 0, 1)
        img.alpha_composite(Image.fromarray(a.astype(np.uint8), "RGBA"))

    # Spray-painted black panels under the controls.
    for k, (col, row) in enumerate(used("amp")):
        x, y, w, h = slot_rect(col, row, 7)
        m = shape_mask(W, H, lambda d: d.rectangle([x, y, x + w, y + h], fill=255))
        spray(img, m, (14, 14, 16), seed=400 + k, overspray=5, alpha=1.0, drips=3 if row < 2 else 2, drip_len=(10, 40))

    # The stencil: an amp stack with a red heart for a speaker, sprayed on the wall.
    s = 0.86
    ax, ay = 975, 345
    spray(img, amp_stencil_mask(W, H, ax, ay - 16, s * 0.9), (12, 12, 14), seed=501, overspray=4, drips=7, drip_len=(18, 60))
    spray(img, heart_mask(W, H, ax + 135 * s * 0.9, ay + 135 * s * 0.9, 48), (214, 28, 40), seed=502, overspray=5, drips=3,
          drip_len=(20, 70))
    # Stencil lettering.
    sten = font("BlackOpsOne-Regular.ttf", 96)
    spray(img, text_mask(W, H, (360, 388), "TURN IT UP", sten, "lm"), (12, 12, 14), seed=503, overspray=4, drips=6,
          drip_len=(14, 50))
    spray(img, text_mask(W, H, (660, 455), "AMP · CAB · ROOM", font("BlackOpsOne-Regular.ttf", 30), "mm"), (214, 28, 40),
          seed=504, overspray=3)
    # A little sprayed arrow pointing at the footswitch.
    arr = shape_mask(W, H, lambda d: d.polygon([(640, 548), (700, 548), (700, 530), (736, 560), (700, 590), (700, 572), (640, 572)], fill=255))
    spray(img, arr, (214, 28, 40), seed=505, overspray=4, drips=2, drip_len=(10, 30))
    # Hand-tagged signature.
    sig = text_layer(W, H, (860, 600), "echoscape", font("PermanentMarker-Regular.ttf", 30), (12, 12, 14, 230), "lm")
    img.alpha_composite(sig.rotate(-4, center=(860, 600), resample=Image.BICUBIC))
    save(img, "bg_amp.png")
    return img


# ================================================================================================ BOARD

MINI_W, MINI_H = 278, 284          # each mini pedal (art at y 330: row 3 at y 16, row 4 at y 167 inside it)
AMP_W, AMP_H = 1238, 283           # the mini amp head (art at y 30: row 1 at y 15, row 2 at y 166 inside it)

MINI = {
    # page bg, title, font, size, title colour, LED colour, title stroke
    "dist":   ("bg_dist.png",   "DISTORTION", "MetalMania-Regular.ttf", 44, (240, 232, 220), (255, 50, 30)),
    "mod":    ("bg_mod.png",    "MODULATION", "Audiowide-Regular.ttf", 28, (255, 255, 255), (190, 90, 255)),
    "filter": ("bg_filter.png", "Filter",     "RockSalt-Regular.ttf", 34, (22, 20, 34), (255, 150, 30)),
    "delay":  ("bg_delay.png",  "ECHO",       "Monoton-Regular.ttf", 50, (255, 250, 240), (60, 220, 255)),
}


def cover(img, w, h, focus=(0.5, 0.5)):
    """Scale to cover w x h and crop around a focus point."""
    s = max(w / img.width, h / img.height)
    r = img.resize((max(w, int(img.width * s + 0.5)), max(h, int(img.height * s + 0.5))), Image.LANCZOS)
    x = int((r.width - w) * focus[0]); y = int((r.height - h) * focus[1])
    return r.crop((x, y, x + w, y + h))


def led(img, cx, cy, colour, lit, r=9, halo=3.0):
    c = Cairo(img.width, img.height); cr = c.ctx
    c.rgba((10, 10, 12, 255)); cr.arc(cx, cy, r + 3, 0, 2 * math.pi); cr.fill()
    if lit:
        g = cairo.RadialGradient(cx - r * 0.3, cy - r * 0.3, 1, cx, cy, r)
        g.add_color_stop_rgba(0, 1, 1, 1, 1)
        g.add_color_stop_rgba(0.35, colour[0] / 255, colour[1] / 255, colour[2] / 255, 1)
        g.add_color_stop_rgba(1, colour[0] / 400, colour[1] / 400, colour[2] / 400, 1)
        cr.set_source(g)
    else:
        c.rgba((colour[0] // 5 + 20, colour[1] // 5 + 20, colour[2] // 5 + 20, 255))
    cr.arc(cx, cy, r, 0, 2 * math.pi); cr.fill()
    lay = c.image()
    if lit:
        hl = Image.new("RGBA", img.size, (0, 0, 0, 0))
        ImageDraw.Draw(hl).ellipse([cx - r * halo, cy - r * halo, cx + r * halo, cy + r * halo], fill=colour + (200,))
        img.alpha_composite(hl.filter(ImageFilter.GaussianBlur(r * 1.2)))
    img.alpha_composite(lay)


def mini_pedal(key, lit):
    bg_name, title, fnt, size, tcol, lcol = MINI[key]
    page = Image.open(os.path.join(FACES, "face_" + bg_name[3:])).convert("RGBA")
    out = Image.new("RGBA", (MINI_W, MINI_H), (0, 0, 0, 0))
    bx, by, bw, bh = 6, 4, MINI_W - 12, MINI_H - 10
    # Drop shadow, then the enclosure filled with a miniature of its page.
    sh = Image.new("RGBA", (MINI_W, MINI_H), (0, 0, 0, 0))
    ImageDraw.Draw(sh).rounded_rectangle([bx + 3, by + 6, bx + bw + 3, by + bh + 6], 20, fill=(0, 0, 0, 200))
    out.alpha_composite(sh.filter(ImageFilter.GaussianBlur(5)))
    face = cover(page, bw, bh, (0.5, 0.2))
    mask = rounded_mask(bw, bh, (0, 0, bw - 1, bh - 1), 18)
    out.paste(face, (bx, by), mask)
    if lit:   # coloured rim light when on
        rim = Image.new("RGBA", (MINI_W, MINI_H), (0, 0, 0, 0))
        ImageDraw.Draw(rim).rounded_rectangle([bx - 2, by - 2, bx + bw + 2, by + bh + 2], 21, outline=lcol + (255,), width=4)
        out.alpha_composite(rim.filter(ImageFilter.GaussianBlur(4)))
        out.alpha_composite(rim)
    else:     # switched-off pedals sit a little darker
        dim = Image.new("RGBA", (bw, bh), (0, 0, 0, 80)); out.paste(Image.alpha_composite(face, dim), (bx, by), mask)
    edge = Image.new("RGBA", (MINI_W, MINI_H), (0, 0, 0, 0))
    ImageDraw.Draw(edge).rounded_rectangle([bx, by, bx + bw, by + bh], 18, outline=(0, 0, 0, 230), width=2)
    out.alpha_composite(edge)
    # Title on a translucent band (row 3 area) and the LED above it.
    band_y = 46
    tl = Image.new("RGBA", (MINI_W, MINI_H), (0, 0, 0, 0))
    dark_title = tcol[0] < 100
    ImageDraw.Draw(tl).rounded_rectangle([bx + 10, band_y - 26, bx + bw - 10, band_y + 30], 10,
                                          fill=(250, 246, 236, 200) if dark_title else (8, 6, 16, 170))
    out.alpha_composite(tl)
    out.alpha_composite(text_layer(MINI_W, MINI_H, (MINI_W / 2, band_y + 2), title, font(fnt, size), tcol + (255,), "mm"))
    led(out, MINI_W / 2, 100, lcol, lit, 8)
    # Footswitch plate for the switch widget (row 4 area).
    fs = Image.new("RGBA", (MINI_W, MINI_H), (0, 0, 0, 0))
    ImageDraw.Draw(fs).rounded_rectangle([8, 160, MINI_W - 8, 279], 14, fill=(10, 9, 14, 255), outline=(255, 255, 255, 40), width=2)
    out.alpha_composite(fs)
    return out


def mini_amp(lit):
    out = Image.new("RGBA", (AMP_W, AMP_H), (0, 0, 0, 0))
    # Tolex box.
    sh = Image.new("RGBA", (AMP_W, AMP_H), (0, 0, 0, 0))
    ImageDraw.Draw(sh).rounded_rectangle([6, 8, AMP_W - 2, AMP_H - 2], 22, fill=(0, 0, 0, 200))
    out.alpha_composite(sh.filter(ImageFilter.GaussianBlur(6)))
    tol = 34 + 26 * fbm(AMP_W, AMP_H, 2.5, 2, 601) + 10 * fbm(AMP_W, AMP_H, 40, 3, 602)
    tol_rgb = np.dstack([tol * 0.95, tol * 0.92, tol]).astype(np.float32)
    box = to_img(tol_rgb); box.putalpha(rounded_mask(AMP_W, AMP_H, (2, 2, AMP_W - 6, AMP_H - 8), 20))
    out.alpha_composite(box)
    # Grille cloth panel (row 1 area), lit from behind by the tubes when on.
    gx, gy, gw, gh = 22, 14, AMP_W - 44, 122
    weave = 0.5 + 0.25 * np.sin(np.mgrid[0:gh, 0:gw][1] * 1.3) * np.sin(np.mgrid[0:gh, 0:gw][0] * 1.3)
    weave = weave + 0.2 * fbm(gw, gh, 3, 2, 603)
    grille = colorize(normalise(weave), [(0, (24, 22, 20)), (1, (78, 72, 64))])
    if lit:
        yy, xx = np.mgrid[0:gh, 0:gw].astype(np.float32)
        warm = np.exp(-(((xx - gw / 2) / (gw * 0.42)) ** 2) - (((yy - gh * 0.9) / (gh * 0.7)) ** 2))
        grille = grille + np.array((255, 110, 30), np.float32) * (0.55 * warm)[..., None] * normalise(weave)[..., None]
    g = to_img(grille); g.putalpha(rounded_mask(gw, gh, (0, 0, gw - 1, gh - 1), 12))
    out.alpha_composite(g, (gx, gy))
    # Stencil logo sprayed on the grille.
    m = text_mask(AMP_W, AMP_H, (AMP_W / 2, 76), "MODEL 6", font("BlackOpsOne-Regular.ttf", 74), "mm")
    spray(out, m, (236, 232, 222), seed=611, overspray=3, drips=5, drip_len=(8, 26))
    hm = heart_mask(AMP_W, AMP_H, AMP_W / 2 + 205, 62, 16)
    spray(out, hm, (214, 28, 40), seed=612, overspray=3, drips=1, drip_len=(8, 20))
    tag = text_layer(AMP_W, AMP_H, (60, 112), "echoscape", font("PermanentMarker-Regular.ttf", 26), (255, 60, 150, 230), "lm")
    out.alpha_composite(tag.rotate(3, center=(60, 112), resample=Image.BICUBIC))
    led(out, AMP_W - 70, 74, (255, 40, 40), lit, 13)
    out.alpha_composite(text_layer(AMP_W, AMP_H, (AMP_W - 70, 104), "AMP", font("BlackOpsOne-Regular.ttf", 18), (236, 232, 222, 255), "mm"))
    # Control strip (row 2 area): a dark faceplate with plates under the four controls.
    ImageDraw.Draw(out).rounded_rectangle([22, 148, AMP_W - 22, AMP_H - 18], 12, fill=(12, 11, 14, 240), outline=(230, 190, 80, 160), width=2)
    return out


def board_background():
    rng_ = np.random.default_rng(700)
    loops = fbm(W, H, 1.6, 2, 701)
    tone = 30 + 16 * loops + 8 * fbm(W, H, 80, 3, 702)
    rgb = np.dstack([tone * 0.96, tone * 0.96, tone]).astype(np.float32)
    img = to_img(rgb)
    # Patch cables between the pedals and up to the amp (drawn behind the minis).
    c = Cairo(W, H); cr = c.ctx; cr.set_line_cap(cairo.LINE_CAP_ROUND)
    cables = [((10, 470), (60, 600), (0, 470), (30, 470), (255, 196, 40)),
              ((288, 420), (360, 420), (300, 560), (350, 560), (255, 70, 150)),
              ((608, 430), (680, 430), (620, 300), (670, 300), (90, 200, 255)),
              ((928, 420), (1000, 420), (940, 560), (990, 560), (140, 255, 120)),
              ((1250, 440), (1278, 330), (1275, 400), (1275, 360), (255, 196, 40))]
    for (x0, y0), (x1, y1), (c1x, c1y), (c2x, c2y), col in cables:
        for wdt, a, off in [(13, 200, 3), (10, 255, 0)]:
            c.rgba((0, 0, 0, a) if off else col + (255,)); cr.set_line_width(wdt)
            cr.move_to(x0 + off, y0 + off); cr.curve_to(c1x + off, c1y + off, c2x + off, c2y + off, x1 + off, y1 + off); cr.stroke()
        c.rgba((255, 255, 255, 90)); cr.set_line_width(2.5)
        cr.move_to(x0 - 2, y0 - 3); cr.curve_to(c1x - 2, c1y - 3, c2x - 2, c2y - 3, x1 - 2, y1 - 3); cr.stroke()
    img.alpha_composite(c.image())
    return img


def page_board():
    global FACE_MODE
    FACE_MODE = True                      # plate-free versions of the four pedal pages for the minis
    for k in ["dist", "mod", "filter", "delay"]:
        PAGES[k]()
    FACE_MODE = False
    img = board_background()
    save(img, "bg_board.png")
    # Each mini is cut where the Q-Link focus rectangle starts, so a rectangle never cuts through a picture:
    # pedals at y 330 split at y 487 (row 4's rectangle), the amp at y 30 split at y 186 (row 2's rectangle).
    for key in ["dist", "mod", "filter", "delay"]:
        frames = [mini_pedal(key, False), mini_pedal(key, True)]
        save(film_strip([f.crop((0, 0, MINI_W, 157)) for f in frames]), f"mini_{key}_top.png")
        save(film_strip([f.crop((0, 157, MINI_W, MINI_H)) for f in frames]), f"mini_{key}_fs.png")
    frames = [mini_amp(False), mini_amp(True)]
    save(film_strip([f.crop((0, 0, AMP_W, 156)) for f in frames]), "mini_amp_top.png")
    save(film_strip([f.crop((0, 156, AMP_W, AMP_H)) for f in frames]), "mini_amp_ctl.png")


# On / off LEDs beside each pedal page's footswitch (frame 0 off, 1 on).
def page_leds():
    for key, col in [("dist", (255, 50, 30)), ("mod", (190, 90, 255)), ("filter", (255, 150, 30)),
                     ("delay", (60, 220, 255)), ("amp", (255, 40, 40))]:
        frames = []
        for lit in (False, True):
            f = Image.new("RGBA", (160, 160), (0, 0, 0, 0))
            led(f, 80, 80, col, lit, 16, halo=2.0)
            frames.append(f)
        save(film_strip(frames), f"led_{key}.png")
    # Delay page: what the hidden Time / Division slot shows instead.
    for name, line1, line2 in [("sync_note.png", "SYNCED", "to the MPC tempo"), ("free_note.png", "FREE TIME", "set in ms")]:
        f = Image.new("RGBA", (278, 107), (0, 0, 0, 0))
        g = text_layer(278, 107, (139, 42), line1, font("Monoton-Regular.ttf", 34), (60, 220, 255, 255), "mm")
        f.alpha_composite(glow(g, 6, 1.5)); f.alpha_composite(g)
        f.alpha_composite(text_layer(278, 107, (139, 82), line2, font("Audiowide-Regular.ttf", 22), (255, 236, 220, 255), "mm"))
        save(f, name)


PAGES = {"dist": page_dist, "delay": page_delay, "filter": page_filter, "mod": page_mod, "amp": page_amp,
         "board": page_board, "leds": page_leds}

if __name__ == "__main__":
    os.makedirs(ASSETS, exist_ok=True)
    which = sys.argv[1:] or list(PAGES)
    for k in which:
        PAGES[k]()
