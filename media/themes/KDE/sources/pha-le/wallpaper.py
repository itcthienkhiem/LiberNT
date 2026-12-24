#!/usr/bin/env python3
#
# PROJECT:     LiberNT themes
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Paints the wallpapers of the Pha Le and Pha Le Dem themes
# COPYRIGHT:   Copyright 2026 LiberNT
#

import pathlib
import re
import sys

import numpy as np
from PIL import Image, ImageFilter

WIDTH, HEIGHT, SCALE = 1920, 1200, 2
W, H = WIDTH * SCALE, HEIGHT * SCALE

STYLES = {
    'Pha Le': {
        'back': ((226, 234, 255), (242, 232, 252), (214, 226, 254)),
        'veil': ((64, 190, 250), (58, 110, 255), (118, 88, 250), (238, 104, 190), (255, 160, 130)),
        'strength': 0.74, 'edge': 0.62, 'glass': (0.20, (255, 255, 255)), 'rim': 0.95, 'shadow': 0.30,
    },
    'Pha Le Dem': {
        'back': ((8, 10, 30), (18, 12, 44), (6, 8, 24)),
        'veil': ((32, 176, 240), (38, 92, 255), (116, 62, 246), (226, 60, 168), (255, 122, 92)),
        'strength': 0.80, 'edge': 0.46, 'glass': (0.10, (214, 222, 255)), 'rim': 0.80, 'shadow': 0.55,
    },
}

HEADER = pathlib.Path(__file__).resolve().parents[5] / 'sdk' / 'include' / 'libernt' / 'bootmark.h'
POINTS = [(int(x), int(y)) for x, y in re.findall(r'\{\s*(\d+),\s*(\d+)\s*\}', HEADER.read_text(encoding='utf-8'))]
MARK = [np.array(POINTS[i:i + 4], np.float64) for i in range(0, len(POINTS), 4)]
MARK_WIDTH, MARK_HEIGHT = 392, 320


def smooth(value):
    value = np.clip(value, 0, 1)
    return value * value * (3 - 2 * value)


def spectrum(position, colours):
    position = np.clip(position, 0, 1) * (len(colours) - 1)
    places = np.arange(len(colours))
    return np.stack([np.interp(position, places, [colour[i] for colour in colours]) for i in range(3)], -1)


def blur(image, radius):
    small = Image.fromarray(np.clip(image, 0, 255).astype(np.uint8)).resize((W // 4, H // 4), Image.BOX)
    return np.asarray(small.filter(ImageFilter.GaussianBlur(radius / 4)).resize((W, H), Image.BICUBIC), np.float32)


def shard(px, py, corners, radius):
    edges = np.roll(corners, -1, axis=0) - corners
    outward = np.stack([edges[:, 1], -edges[:, 0]], -1) / np.hypot(*edges.T)[:, None]
    limits = (outward * corners).sum(-1) - radius
    inner = np.array([np.linalg.solve(outward[[i - 1, i]], limits[[i - 1, i]]) for i in range(len(corners))], np.float32)
    nearest = np.full(px.shape, np.inf, np.float32)
    behind = np.full(px.shape, -np.inf, np.float32)
    for i, (start, end) in enumerate(zip(inner, np.roll(inner, -1, axis=0))):
        side = end - start
        along = np.clip(((px - start[0]) * side[0] + (py - start[1]) * side[1]) / (side @ side), 0, 1)
        nearest = np.minimum(nearest, np.hypot(px - start[0] - along * side[0], py - start[1] - along * side[1]))
        behind = np.maximum(behind, px * np.float32(outward[i][0]) + py * np.float32(outward[i][1]) - np.float32(limits[i]))
    return np.where(behind > 0, nearest, -nearest) - radius


def veils(style):
    x = np.linspace(0, 1.6, W, dtype=np.float32)[None, :]
    y = np.linspace(0, 1, H, dtype=np.float32)[:, None]
    mix = smooth(0.62 * y + 0.24 * x)
    canvas = spectrum(mix, style['back']).astype(np.float32)
    count = 9
    for index in range(count):
        t = index / (count - 1)
        curve = (0.16 + 0.60 * t + (0.17 - 0.05 * t) * np.sin(2.25 * x + 0.62 * index + 0.5)
                 + 0.055 * np.sin(5.1 * x - 0.85 * index) - 0.26 * (x - 0.8) * (1 - 0.5 * t))
        slope = np.gradient(curve[0], x[0])[None, :]
        depth = (y - curve) / np.sqrt(1 + slope ** 2)
        length = 0.13 + 0.12 * (0.5 + 0.5 * np.sin(3.0 * x + 1.7 * index))
        inside = smooth(depth * H / 3 + 0.5)
        veil = inside * np.exp(-np.maximum(depth, 0) / length)
        colour = spectrum((0.5 + 0.5 * np.sin(1.9 * x + 0.74 * index - 0.6))[0], style['veil'])[None]
        light = 0.80 + 0.34 * np.sin(2.4 * x + 1.1 * index + 5 * depth)
        amount = (veil * style['strength'] * (0.55 + 0.45 * np.sin(1.35 * x + 0.9 * index) ** 2))[..., None]
        canvas += (np.clip(colour * light[..., None], 0, 255) - canvas) * amount
        edge = inside * np.exp(-np.maximum(depth, 0) / 0.006) * style['edge'] * (0.35 + 0.65 * np.sin(1.6 * x + index) ** 2)
        canvas += (255 - canvas) * edge[..., None]
    return canvas


def mark(canvas, style):
    unit = H * 0.40 / MARK_HEIGHT
    left, top = W * 0.5 - MARK_WIDTH * unit / 2, H * 0.47 - MARK_HEIGHT * unit / 2
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    px, py = (x - left) / unit, (y - top) / unit
    shapes = [shard(px, py, corners, 11) for corners in MARK]
    joined = np.minimum.reduce(shapes)
    shade = np.clip(0.5 - (np.roll(joined, int(18 * unit), axis=0)) / 60, 0, 1)
    shade = blur(np.repeat((shade * 255)[..., None], 3, -1), 60 * SCALE)[..., 0] / 255
    outside = np.clip(joined * unit + 0.5, 0, 1)
    canvas -= canvas * (shade * outside * style['shadow'])[..., None]
    frosted = blur(canvas, 26 * SCALE)
    for shape in shapes:
        cover = np.clip(0.5 - shape * unit, 0, 1)
        gy, gx = np.gradient(shape)
        size = np.maximum(np.hypot(gx, gy), 1e-6)
        nx, ny = gx / size, gy / size
        bevel = np.clip(1 + shape / 26, 0, 1) ** 2
        sx = np.clip(x - nx * bevel * 95 * unit, 0, W - 1).astype(np.int32)
        sy = np.clip(y - ny * bevel * 95 * unit, 0, H - 1).astype(np.int32)
        body = frosted[sy, sx]
        grey = body.mean(-1, keepdims=True)
        body = np.clip(grey + (body - grey) * 1.45, 0, 255)
        amount, tint = style['glass']
        sheen = amount + 0.20 * np.clip(1 - (py + px * 0.35) / 330, 0, 1)
        body += (np.array(tint, np.float32) - body) * sheen[..., None]
        facing = np.clip(-(nx * 0.55 + ny * 0.83), 0, 1)
        opposite = np.clip(nx * 0.55 + ny * 0.83, 0, 1)
        line = np.exp(-(shape / 2.0) ** 2)
        glow = np.exp(shape / 10)
        body += (255 - body) * (np.clip(line * (0.22 + facing + 0.5 * opposite) + 0.30 * glow * facing, 0, 1)
                                * style['rim'])[..., None]
        canvas += (body - canvas) * cover[..., None]
    return canvas


def paint(name):
    style = STYLES[name]
    canvas = mark(veils(style), style)
    image = Image.fromarray(np.clip(canvas, 0, 255).astype(np.uint8)).resize((WIDTH, HEIGHT), Image.LANCZOS)
    noise = np.random.default_rng(3).normal(0, 0.9, (HEIGHT, WIDTH, 1)).astype(np.float32)
    return Image.fromarray(np.clip(np.asarray(image, np.float32) + noise, 0, 255).astype(np.uint8))


target = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parents[5] / 'modules' / 'wallpapers'
for title in STYLES:
    paint(title).save(target / (title + '.jpg'), quality=91, progressive=True, optimize=True)
    print(title)
