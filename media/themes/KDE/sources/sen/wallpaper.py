#!/usr/bin/env python3
#
# PROJECT:     LiberNT themes
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Paints the wallpapers of the Sen and Sen Dem themes
# COPYRIGHT:   Copyright 2026 LiberNT
#

import math
import pathlib
import sys

import numpy as np
from PIL import Image, ImageFilter

WIDTH, HEIGHT, SCALE = 1920, 1200, 2
W, H = WIDTH * SCALE, HEIGHT * SCALE
HORIZON = 0.70

STYLES = {
    'Sen': {
        'sky': [(0.0, (196, 112, 146)), (0.38, (226, 154, 170)), (0.70, (250, 214, 200))],
        'water': [(0.70, (222, 160, 178)), (1.0, (158, 92, 128))],
        'disc': (255, 255, 250), 'glow': (255, 214, 196), 'disc_alpha': 0.75,
        'base': (255, 246, 240), 'tip': (226, 74, 132), 'back': (240, 150, 182), 'rim': (255, 255, 255),
        'leaf': ((98, 150, 122), (46, 98, 82)), 'shade': (120, 30, 74), 'heart': (247, 200, 92), 'stars': 0,
    },
    'Sen Dem': {
        'sky': [(0.0, (18, 12, 34)), (0.45, (38, 22, 58)), (0.70, (76, 40, 84))],
        'water': [(0.70, (48, 26, 62)), (1.0, (14, 9, 26))],
        'disc': (255, 240, 226), 'glow': (190, 110, 160), 'disc_alpha': 0.92,
        'base': (255, 214, 226), 'tip': (196, 52, 124), 'back': (122, 46, 108), 'rim': (255, 224, 238),
        'leaf': ((44, 84, 86), (18, 38, 50)), 'shade': (16, 4, 24), 'heart': (255, 206, 112), 'stars': 260,
    },
}


def ramp(position, stops):
    places = [stop[0] for stop in stops]
    return np.stack([np.interp(position, places, [stop[1][i] for stop in stops]) for i in range(3)], -1)


def blend(canvas, box, colour, alpha):
    x0, y0, x1, y1 = box
    area = canvas[y0:y1, x0:x1]
    area += (np.asarray(colour, np.float32) - area) * alpha[..., None]


def petal(canvas, style, origin, angle, length, width, back):
    x, y = origin
    reach = int(length * 1.05 + width)
    x0, x1 = max(0, int(x - reach)), min(W, int(x + reach))
    y0, y1 = max(0, int(y - reach)), min(H, int(y + reach))
    py, px = np.mgrid[y0:y1, x0:x1].astype(np.float32)
    dx, dy = px - x, py - y
    c, s = math.cos(angle), math.sin(angle)
    u = (dx * s - dy * c) / length
    v = (dx * c + dy * s)
    inside = np.clip(u, 0.0001, 0.9999)
    half = width * np.sin(np.pi * inside ** 0.82) ** 0.72 * (1 - 0.34 * inside ** 5)
    distance = np.minimum(half - np.abs(v), np.minimum(u, 1 - u) * length)
    alpha = np.clip(distance / 1.6 + 0.5, 0, 1)
    side = v / np.maximum(half, 1)
    colour = ramp(inside ** (1.5 if not back else 0.9), [(0, style['base'] if not back else style['back']), (0.45, tuple(
        (np.array(style['base']) * 0.55 + np.array(style['tip']) * 0.45) if not back else style['back'])), (1, style['tip'])])
    light = 1 + 0.10 * side * (-1 if angle > 0 else 1) - 0.13 * np.abs(side) ** 3
    veins = 1 + 0.018 * np.cos(side * 26) * np.sin(np.pi * inside)
    colour = np.clip(colour * (light * veins)[..., None], 0, 255)
    rim = np.exp(-(np.maximum(distance, 0) / 5.0) ** 2) * inside * 0.55
    colour += (np.array(style['rim'], np.float32) - colour) * rim[..., None]
    shadow = Image.fromarray((alpha * 255).astype(np.uint8)).resize((max(1, (x1 - x0) // 8), max(1, (y1 - y0) // 8)))
    shadow = shadow.filter(ImageFilter.GaussianBlur(5)).resize((x1 - x0, y1 - y0), Image.BILINEAR)
    blend(canvas, (x0, y0, x1, y1), style['shade'], np.asarray(shadow, np.float32) / 255 * 0.20)
    blend(canvas, (x0, y0, x1, y1), colour, alpha * (0.97 if not back else 0.93))


def leaf(canvas, style, cx, cy, rx, ry):
    x0, x1 = max(0, int(cx - rx - 4)), min(W, int(cx + rx + 4))
    y0, y1 = max(0, int(cy - ry - 4)), min(H, int(cy + ry + 4))
    py, px = np.mgrid[y0:y1, x0:x1].astype(np.float32)
    dx, dy = (px - cx) / rx, (py - cy) / ry
    r = np.hypot(dx, dy)
    theta = np.arctan2(dy, dx)
    alpha = np.clip((1 - r) * ry / 1.6 + 0.5, 0, 1)
    colour = ramp(np.clip(0.5 + dy * 0.5, 0, 1), [(0, style['leaf'][0]), (1, style['leaf'][1])])
    colour *= (1 + 0.07 * np.cos(theta * 13) * r)[..., None]
    rim = np.exp(-((1 - r) * ry / 5) ** 2) * 0.35 * (dy < 0.1)
    colour += (np.array(style['rim'], np.float32) - colour) * rim[..., None]
    blend(canvas, (x0, y0, x1, y1), np.clip(colour, 0, 255), alpha * 0.94)


def paint(name):
    style = STYLES[name]
    rows = np.linspace(0, 1, H)
    line = np.where((rows < HORIZON)[:, None], ramp(rows, style['sky']), ramp(rows, style['water'])).astype(np.float32)
    canvas = np.repeat(line[:, None, :], W, axis=1)
    y, x = np.ogrid[0:H, 0:W]
    cx, cy, radius = W * 0.60, H * 0.40, H * 0.235
    distance = np.hypot(x - cx, y - cy).astype(np.float32)
    sky = (y < H * HORIZON)
    blend(canvas, (0, 0, W, H), style['glow'], np.exp(-(distance / (radius * 1.9)) ** 2) * 0.62 * sky)
    if style['stars']:
        random = np.random.default_rng(8)
        for _ in range(style['stars']):
            sx, sy = int(random.integers(4, W - 4)), int(random.integers(4, int(H * 0.55)))
            size, power = int(random.integers(1, 3)), random.uniform(0.15, 0.75)
            canvas[sy:sy + size, sx:sx + size] += (255 - canvas[sy:sy + size, sx:sx + size]) * power
    blend(canvas, (0, 0, W, H), style['disc'], np.clip((radius - distance) / 2 + 0.5, 0, 1) * style['disc_alpha'] * sky)

    fx, fy, size = W * 0.60, H * 0.735, H * 0.40
    leaf(canvas, style, W * 0.24, H * 0.83, W * 0.125, H * 0.034)
    leaf(canvas, style, W * 0.885, H * 0.80, W * 0.10, H * 0.026)
    leaf(canvas, style, fx - size * 0.15, fy + H * 0.012, size * 1.18, H * 0.055)
    for degrees, length, width in ((0, 1.0, 0.18), (-20, 0.98, 0.18), (20, 0.98, 0.18), (-40, 0.96, 0.18), (40, 0.96, 0.18),
                                   (-60, 0.95, 0.165), (60, 0.95, 0.165), (-78, 0.92, 0.14), (78, 0.92, 0.14)):
        petal(canvas, style, (fx, fy), math.radians(degrees), size * length, size * width, True)
    blend(canvas, (0, 0, W, H), style['heart'], np.exp(-((x - fx) / (size * 0.20)) ** 2 - ((y - fy + size * 0.42) / (size * 0.20)) ** 2) * 0.75)
    for degrees, length, width in ((-68, 0.84, 0.17), (68, 0.84, 0.17), (-49, 0.83, 0.185), (49, 0.83, 0.185),
                                   (-30, 0.80, 0.19), (30, 0.80, 0.19), (-13, 0.74, 0.19), (13, 0.74, 0.19), (0, 0.62, 0.20)):
        petal(canvas, style, (fx, fy + size * 0.02), math.radians(degrees), size * length, size * width, False)

    top = int(H * 0.765)
    depth = H - top
    offset = np.arange(depth)
    source = np.clip(top - (offset * 1.55).astype(int), 0, H - 1)
    mirror = canvas[source]
    shift = (np.sin(offset / 13.0 + np.sin(offset / 47.0) * 2) * (3 + offset * 0.045)).astype(int)
    for row in range(depth):
        mirror[row] = np.roll(mirror[row], shift[row], axis=0)
    fade = (0.42 * (1 - offset / depth) ** 1.3 * np.minimum(1, offset / (depth * 0.16)))[:, None] * np.ones((1, W))
    leaves = canvas[top:].copy()
    water = np.repeat(line[top:, None, :], W, axis=1)
    open_water = np.clip(1 - np.abs(leaves - water).sum(-1) / 60, 0, 1)
    canvas[top:] += (mirror - canvas[top:]) * (fade * open_water)[..., None]
    ripple = np.hypot((x - fx) / 1.0, (y - H * 0.80) * 6.2)
    rings = np.exp(-((ripple % (W * 0.085)) - W * 0.0425) ** 2 / 90) * np.exp(-ripple / (W * 0.30)) * 0.30
    area = rings[top:] * open_water * np.minimum(1, offset / (depth * 0.16))[:, None]
    canvas[top:] += (np.array(style['rim'], np.float32) - canvas[top:]) * area[..., None]
    noise = np.random.default_rng(3).normal(0, 1.1, (H, W, 1)).astype(np.float32)
    image = Image.fromarray(np.clip(canvas + noise, 0, 255).astype(np.uint8))
    return image.resize((WIDTH, HEIGHT), Image.LANCZOS)


target = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parents[5] / 'modules' / 'wallpapers'
for title in STYLES:
    paint(title).save(target / (title + '.jpg'), quality=90, progressive=True, optimize=True)
    print(title)
