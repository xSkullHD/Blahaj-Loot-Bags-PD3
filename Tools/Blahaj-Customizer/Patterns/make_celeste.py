"""Generates T_Blahaj_Celeste.png: a seamless pastel purple / pink / blue abstract pattern."""
import math
import random
import sys

import cairocffi as cairo
import numpy as np
from PIL import Image

S = 1024
OUT = sys.argv[1] if len(sys.argv) > 1 else "T_Blahaj_Celeste.png"
rng = random.Random(7)


def hexc(h, a=1.0):
    return (int(h[0:2], 16) / 255, int(h[2:4], 16) / 255, int(h[4:6], 16) / 255, a)


# ---- Seamless soft base: periodic blend of lavender, periwinkle, pink and violet ----
y, x = np.mgrid[0:S, 0:S] / S * 2 * np.pi
f1 = np.sin(x + 0.8 * np.sin(y * 2)) * 0.5 + 0.5
f2 = np.sin(2 * y + np.sin(x) * 1.3 + 1.0) * 0.5 + 0.5
f3 = np.sin(x * 2 + y + 2.1) * 0.5 + 0.5
lav, peri, pink, violet = (np.array(hexc(h)[:3]) for h in ("C3B1F7", "A9C2FF", "F6B3DD", "9C7FE8"))
base = lav[None, None] * 1.0
base = base + (peri - base) * f1[..., None] * 0.85
base = base + (pink - base) * (f2[..., None] ** 1.6) * 0.8
base = base + (violet - base) * (f3[..., None] ** 3) * 0.55
rgba = np.dstack([base[..., 2], base[..., 1], base[..., 0], np.ones((S, S))])  # cairo ARGB32 is BGRA
buf = (np.clip(rgba, 0, 1) * 255).astype(np.uint8).copy()
surface = cairo.ImageSurface.create_for_data(bytearray(buf.tobytes()) if False else memoryview(buf).cast("B"), cairo.FORMAT_ARGB32, S, S)
ctx = cairo.Context(surface)


def wrapped(draw, x, y, r):
    """Draw at (x, y) and at every wrapped copy that could reach the tile."""
    for dx in (-S, 0, S):
        for dy in (-S, 0, S):
            if -r < x + dx < S + r and -r < y + dy < S + r:
                ctx.save()
                ctx.translate(x + dx, y + dy)
                draw()
                ctx.restore()


# ---- Flowing ribbons (periodic curves across the tile) ----
def ribbon(phase, amp, freq, offset, width, color):
    for dy in (-S, 0, S):
        ctx.new_path()
        for i in range(0, S * 2 + 1, 4):
            t = i
            yy = offset + amp * math.sin(2 * math.pi * freq * t / S + phase) + 0.35 * amp * math.sin(2 * math.pi * 2 * freq * t / S + phase * 1.7)
            if i == 0:
                ctx.move_to(t - S / 2, yy + dy)
            else:
                ctx.line_to(t - S / 2, yy + dy)
        ctx.set_source_rgba(*color)
        ctx.set_line_width(width)
        ctx.set_line_cap(cairo.LINE_CAP_ROUND)
        ctx.stroke()


ribbon(0.0, 70, 1, 180, 46, hexc("FFFFFF", 0.20))
ribbon(0.0, 70, 1, 180, 16, hexc("E7DBFF", 0.55))
ribbon(1.7, 85, 1, 520, 58, hexc("8FB4FF", 0.28))
ribbon(1.7, 85, 1, 520, 10, hexc("FFFFFF", 0.45))
ribbon(3.4, 60, 2, 820, 40, hexc("F59BD3", 0.30))
ribbon(3.4, 60, 2, 820, 8, hexc("FFE8F6", 0.55))


# ---- Shapes ----
def sparkle(r, color, glow=True):
    def draw():
        if glow:
            g = cairo.RadialGradient(0, 0, 0, 0, 0, r * 1.4)
            g.add_color_stop_rgba(0, 1, 1, 1, 0.45)
            g.add_color_stop_rgba(1, 1, 1, 1, 0.0)
            ctx.set_source(g)
            ctx.arc(0, 0, r * 1.4, 0, 2 * math.pi)
            ctx.fill()
        ctx.new_path()
        k = 0.18
        ctx.move_to(0, -r)
        ctx.curve_to(r * k, -r * k, r * k, -r * k, r, 0)
        ctx.curve_to(r * k, r * k, r * k, r * k, 0, r)
        ctx.curve_to(-r * k, r * k, -r * k, r * k, -r, 0)
        ctx.curve_to(-r * k, -r * k, -r * k, -r * k, 0, -r)
        ctx.close_path()
        ctx.set_source_rgba(*color)
        ctx.fill()
    return draw


def heart(r, color, angle):
    def draw():
        ctx.rotate(angle)
        ctx.new_path()
        ctx.move_to(0, r * 0.35)
        ctx.curve_to(-r * 1.1, -r * 0.35, -r * 0.45, -r * 1.05, 0, -r * 0.45)
        ctx.curve_to(r * 0.45, -r * 1.05, r * 1.1, -r * 0.35, 0, r * 0.35)
        ctx.close_path()
        ctx.set_source_rgba(*color)
        ctx.fill_preserve()
        ctx.set_source_rgba(1, 1, 1, 0.55)
        ctx.set_line_width(max(1.5, r * 0.12))
        ctx.stroke()
    return draw


def moon(r, color, angle):
    def draw():
        ctx.rotate(angle)
        ctx.push_group()
        ctx.arc(0, 0, r, 0, 2 * math.pi)
        ctx.set_source_rgba(*color)
        ctx.fill()
        ctx.set_operator(cairo.OPERATOR_CLEAR)
        ctx.arc(r * 0.45, -r * 0.2, r * 0.85, 0, 2 * math.pi)
        ctx.fill()
        ctx.pop_group_to_source()
        ctx.paint()
    return draw


def dot(r, color):
    def draw():
        ctx.arc(0, 0, r, 0, 2 * math.pi)
        ctx.set_source_rgba(*color)
        ctx.fill()
    return draw


def bubble(r, color):
    def draw():
        ctx.arc(0, 0, r, 0, 2 * math.pi)
        ctx.set_source_rgba(*color)
        ctx.set_line_width(max(2.0, r * 0.18))
        ctx.stroke()
    return draw


# Poisson-ish placement so shapes don't pile up.
placed = []


def spot(min_gap, tries=400):
    for _ in range(tries):
        px, py = rng.uniform(0, S), rng.uniform(0, S)
        ok = True
        for qx, qy, qg in placed:
            dx = min(abs(px - qx), S - abs(px - qx))
            dy = min(abs(py - qy), S - abs(py - qy))
            if math.hypot(dx, dy) < max(min_gap, qg):
                ok = False
                break
        if ok:
            placed.append((px, py, min_gap))
            return px, py
    return rng.uniform(0, S), rng.uniform(0, S)


pinks = [hexc("F27FC4"), hexc("FF9ED6"), hexc("E86AB8")]
purples = [hexc("7E5BDB"), hexc("9B7BF0"), hexc("6A4CC9")]
blues = [hexc("6FA8FF"), hexc("8CC8FF"), hexc("5B8EF0")]

for _ in range(7):
    x, y = spot(150)
    wrapped(sparkle(rng.uniform(46, 62), hexc("FFFFFF")), x, y, 90)
for _ in range(6):
    x, y = spot(120)
    wrapped(heart(rng.uniform(30, 40), rng.choice(pinks), rng.uniform(-0.5, 0.5)), x, y, 60)
for _ in range(5):
    x, y = spot(120)
    wrapped(moon(rng.uniform(28, 36), rng.choice(purples), rng.uniform(0, 6.28)), x, y, 50)
for _ in range(7):
    x, y = spot(90)
    wrapped(sparkle(rng.uniform(20, 28), rng.choice([hexc("DDEBFF"), hexc("FFE3F4"), hexc("E9E0FF")])), x, y, 40)
for _ in range(10):
    x, y = spot(70)
    wrapped(bubble(rng.uniform(10, 18), rng.choice(blues)[:3] + (0.8,)), x, y, 25)
for _ in range(26):
    x, y = spot(40)
    wrapped(dot(rng.uniform(4, 8), rng.choice(pinks + purples + blues)[:3] + (0.85,)), x, y, 10)
for _ in range(30):
    x, y = spot(30)
    wrapped(sparkle(rng.uniform(6, 10), hexc("FFFFFF", 0.95), glow=False), x, y, 12)

surface.flush()
out = np.frombuffer(surface.get_data(), np.uint8).reshape(S, S, 4)
Image.fromarray(out[..., [2, 1, 0]].copy()).save(OUT)
print("wrote", OUT)
