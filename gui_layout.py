#!/usr/bin/env python3
"""gui_layout.py - writes assets/GUI-Popout.json, Model 6's window in the MPC desktop software.

    python3 "plugins/Model 6/gui_layout.py"      (after a build, so build/params.json exists; and after art.py)

The window mirrors the touch UI: a header with the title and six page tabs (BOARD, DIST, MOD, FILTER, DELAY,
AMP); each tab shows that page's artwork with its controls on the same plates as on the MPC. Designed at 2x
(2400 x 1320, drawn at scale 0.5 -> a 1200 x 660 window). The touch layout's coordinates map onto the
artwork by F = 2400 / 1280; the film-strip pictures (LEDs, mini pedals) are the touch UI's own files,
stretched to their bounds; the page backgrounds are resized copies (desk_bg_*.jpg) since plain images are
not scaled on the desktop.
"""
import json
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools"))
from gui_builder import Layout  # noqa: E402

ASSETS = os.path.join(HERE, "assets")
W, H = 2400, 1320
HEAD = 142                     # header height (design pixels)
F = W / 1280.0                 # touch page -> desktop scale
PAGE_H = int(round(628 * F))   # 1178
SLOT_X = [23, 343, 663, 983]
SLOT_Y = [45, 196, 346, 497]

L = Layout(os.path.join(HERE, "build", "params.json"), accent="ffffc23d", text="fff4f1ea", dim="ffd8d2c6",
           background="ff111015", panel="ff1b1a20")
L.TOGGLE = (120, 60)
L.kit_strip("knob_d", "knob_uni", 150, 150)
L.kit_strip("knob_d_bi", "knob_bi", 150, 150)

ui = json.load(open(os.path.join(HERE, "ui.json")))
params = {p["name"]: p for p in json.load(open(os.path.join(HERE, "build", "params.json")))["params"]}


def S(v):
    return int(round(v * F))


def when_of(spec):
    vw = spec.get("visibleWhen") if isinstance(spec, dict) else None
    return L.when(vw["param"], vw["choice"]) if vw else None


def control(spec, col, row):
    """One touch slot's control, placed on its plate (positions relative to the page group)."""
    if not isinstance(spec, dict) or "param" not in spec:
        return []
    name, widget = spec["param"], spec.get("widget")
    p = params[name]
    x, y = S(SLOT_X[col]), S(SLOT_Y[row])          # slot = 521 x 200
    wh = when_of(spec)
    out = []
    choices = p.get("choices") or []
    if widget == "switch" and (p.get("kind") == "bool" or len(choices) <= 2 and "On" in name):
        out += L.name(name, x + 28, y + 30, 300, 48, 34, just="left verticallyCentred", when=wh)
        out += L.value(name, x + 28, y + 100, 200, 60, 44, just="left verticallyCentred", when=wh)
        out += L.toggle(name, x + 360, y + 64, when=wh)
    elif widget == "switch":
        out += L.segmented(name, x + 28, y + 16, seg_w=220, seg_h=104, when=wh)
    else:
        bip = spec.get("polarity") == "bipolar"
        out += L.knob(name, x + 18, y + 25, "knob_d_bi" if bip else "knob_d", when=wh)
        out += L.name(name, x + 190, y + 26, 320, 48, 34, just="left verticallyCentred", when=wh)
        if spec.get("overlay") == "menu" and choices:
            out += L.combo(name, x + 186, y + 92, 310, 72, when=wh, just="left verticallyCentred")
        else:
            out += L.value(name, x + 190, y + 100, 300, 64, 44, just="left verticallyCentred", when=wh)
    return out


def art_entries(page):
    out = []
    for a in page.get("art", []):
        wh = when_of(a)
        frames = a.get("frames", 1)
        out += L.strip(a["image"], S(a["x"]), S(a["y"]), S(a["w"]), S(a["h"]), frames, param=a.get("param"), when=wh)
    return out


def desk_background(page):
    src = os.path.join(ASSETS, page["background"])
    name = "desk_" + os.path.splitext(page["background"])[0] + ".jpg"
    Image.open(src).convert("RGB").resize((W, PAGE_H), Image.LANCZOS).save(os.path.join(ASSETS, name), quality=90)
    return name


root = []
# Header: title, maker, then the page tabs.
root += L.rect(0, 0, W, HEAD, "ff0b0a0e")
root += L.text("MODEL 6", 40, 22, 420, 96, 76, "ffffc23d", "Bold")
root += L.text("ECHOSCAPE  ·  five-pedal modeling board", 420, 46, 760, 48, 32, "ffd8d2c6")
names = [pg["name"] for pg in ui["pages"]]
root += L.tabs("page", names, W - 40 - len(names) * 186, 34, 180, 76, gap=6)

for i, page in enumerate(ui["pages"]):
    kids = L.image(desk_background(page), 0, 0, W, PAGE_H)
    kids += art_entries(page)
    for k, spec in enumerate(page["controls"]):
        kids += control(spec, k % 4, k // 4)
    root += L.group(kids, 0, HEAD, W, PAGE_H, when=L.on_tab("page", i), name="page_" + page["name"].lower())

L.save(os.path.join(ASSETS, "GUI-Popout.json"), "Model 6", root, W, H)
print("wrote assets/GUI-Popout.json")
