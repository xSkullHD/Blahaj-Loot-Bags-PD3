"""Draws the Customizer's UI icons and the round finish chips for the bag list."""
import math
import sys
from pathlib import Path

import cairocffi as cairo
import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
THUMBS = HERE.parent / "Thumbs"
S = 128


def surface():
    surf = cairo.ImageSurface(cairo.FORMAT_ARGB32, S, S)
    return surf, cairo.Context(surf)


def save(surf, name):
    surf.flush()
    a = np.frombuffer(surf.get_data(), np.uint8).reshape(S, S, 4).astype(np.float32)
    rgb = a[..., [2, 1, 0]]
    alpha = a[..., 3:4]
    rgb = np.where(alpha > 0, rgb * 255.0 / np.maximum(alpha, 1), 0)   # un-premultiply
    out = np.concatenate([rgb, alpha], -1).clip(0, 255).astype(np.uint8)
    Image.fromarray(out, "RGBA").save(HERE / f"{name}.png")


def check():
    surf, c = surface()
    c.set_source_rgb(1, 1, 1)
    c.set_line_width(15)
    c.set_line_cap(cairo.LINE_CAP_ROUND)
    c.set_line_join(cairo.LINE_JOIN_ROUND)
    c.move_to(26, 68)
    c.line_to(52, 94)
    c.line_to(103, 37)
    c.stroke()
    save(surf, "T_BlahajIcon_Check")


def gear():
    surf, c = surface()
    cx = cy = S / 2
    teeth, r_out, r_in = 8, 54, 42
    c.new_path()
    for i in range(teeth * 2):
        a0 = (i / (teeth * 2)) * 2 * math.pi
        a1 = ((i + 1) / (teeth * 2)) * 2 * math.pi
        r = r_out if i % 2 == 0 else r_in
        inset = 0.06 if i % 2 == 0 else 0.0
        c.arc(cx, cy, r, a0 + inset, a1 - inset)
    c.close_path()
    c.set_source_rgb(1, 1, 1)
    c.fill()
    c.arc(cx, cy, 25, 0, 2 * math.pi)
    c.set_operator(cairo.OPERATOR_CLEAR)
    c.fill()

    # Wrench across the gear, separated from it by a clear gap.
    def wrench(width_pad):
        c.save()
        c.translate(cx, cy)
        c.rotate(-math.pi / 4)
        c.new_path()
        c.rectangle(-9 - width_pad, -6, 18 + 2 * width_pad, 62 + width_pad)      # handle
        c.arc(0, 58, 9 + width_pad, 0, math.pi)                                 # rounded end
        c.new_sub_path()
        c.arc(0, -16, 24 + width_pad, 0, 2 * math.pi)                           # head
        c.restore()

    wrench(7)
    c.fill()
    c.set_operator(cairo.OPERATOR_OVER)
    c.set_source_rgb(1, 1, 1)
    wrench(0)
    c.fill()
    # Jaw opening.
    c.save()
    c.translate(cx, cy)
    c.rotate(-math.pi / 4)
    c.set_operator(cairo.OPERATOR_CLEAR)
    c.rectangle(-9, -44, 18, 26)
    c.fill()
    c.arc(0, -18, 9, 0, 2 * math.pi)
    c.fill()
    c.restore()
    save(surf, "T_BlahajIcon_Gear")


def heart():
    surf, c = surface()
    c.translate(S / 2, S / 2 + 6)
    r = 50
    c.move_to(0, r * 0.75)
    c.curve_to(-r * 1.25, -r * 0.05, -r * 0.62, -r * 1.05, 0, -r * 0.42)
    c.curve_to(r * 0.62, -r * 1.05, r * 1.25, -r * 0.05, 0, r * 0.75)
    c.close_path()
    c.set_source_rgb(0.86, 0.12, 0.20)
    c.fill()
    save(surf, "T_BlahajIcon_Heart")


def star():
    surf, c = surface()
    c.translate(S / 2, S / 2 + 5)
    pts = []
    for i in range(10):
        a = -math.pi / 2 + i * math.pi / 5
        r = 56 if i % 2 == 0 else 24
        pts.append((r * math.cos(a), r * math.sin(a)))
    c.move_to(*pts[0])
    for p in pts[1:]:
        c.line_to(*p)
    c.close_path()
    c.set_line_join(cairo.LINE_JOIN_ROUND)
    c.set_line_width(10)
    c.set_source_rgb(0.976, 0.745, 0.180)
    c.fill_preserve()
    c.stroke()
    save(surf, "T_BlahajIcon_Star")


def chips():
    mask = Image.new("L", (S * 4, S * 4), 0)
    from PIL import ImageDraw
    ImageDraw.Draw(mask).ellipse((0, 0, S * 4 - 1, S * 4 - 1), fill=255)
    mask = mask.resize((S, S), Image.LANCZOS)
    white = Image.new("RGBA", (S, S), (255, 255, 255, 255))
    white.putalpha(mask)
    white.save(HERE / "T_BlahajChip_00.png")
    for i in range(1, 14):
        thumb = Image.open(THUMBS / f"T_BlahajThumb_{i:02d}.png").convert("RGBA")
        w, h = thumb.size
        inner = thumb.crop((int(w * 0.14), int(h * 0.14), int(w * 0.86), int(h * 0.86))).resize((S, S), Image.LANCZOS)
        inner.putalpha(mask)
        inner.save(HERE / f"T_BlahajChip_{i:02d}.png")


check()
gear()
heart()
star()
chips()
print("ok")
