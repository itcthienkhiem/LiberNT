#!/usr/bin/env python3
# PROJECT:     LiberNT artwork tools
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Draw the KienOS mark and wordmark into every image the system shows
# COPYRIGHT:   Copyright 2026 LiberNT

import re
import struct
import sys
from io import BytesIO
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[3]
UNITS = (392, 320)
CYAN, BLUE, VIOLET, PINK, CORAL, AMBER = ((34, 211, 238), (41, 98, 255), (124, 58, 237), (236, 72, 153),
                                          (255, 122, 69), (255, 201, 60))
SHARDS = (
    (((36, 0), (132, 0), (96, 320), (0, 320)), ((36, 0), (96, 320)), (CYAN, BLUE)),
    (((146, 156), (258, 0), (380, 0), (210, 196)), ((146, 180), (380, 0)), (VIOLET, PINK)),
    (((226, 212), (296, 132), (392, 320), (280, 320)), ((226, 160), (392, 320)), (PINK, CORAL)),
    (((116, 260), (164, 212), (212, 260), (164, 308)), ((116, 212), (212, 308)), (AMBER, CORAL)),
)
FONTS = ROOT / "media/fonts"


def read_header():
    text = (ROOT / "sdk/include/libernt/bootmark.h").read_text()
    body = text[text.index("BootMarkShards"):text.index("};", text.index("BootMarkShards"))]
    points = [int(n) for n in re.findall(r"\{\s*(\d+),\s*(\d+)\s*\}", body) for n in n]
    assert points == [n for shard in SHARDS for point in shard[0] for n in point], "bootmark.h has another shape"


def mark(width, solid=None, shade=1.0):
    height = max(1, round(UNITS[1] * width / UNITS[0]))
    big = width * 8 / UNITS[0]
    size = (width * 8, height * 8)
    out = np.zeros((size[1], size[0], 4), dtype=np.float32)
    y, x = np.mgrid[0:size[1], 0:size[0]].astype(np.float32) / big
    for polygon, (start, end), (first, last) in SHARDS:
        mask = Image.new("L", size)
        ImageDraw.Draw(mask).polygon([(px * big, py * big) for px, py in polygon], fill=255)
        dx, dy = end[0] - start[0], end[1] - start[1]
        t = np.clip(((x - start[0]) * dx + (y - start[1]) * dy) / (dx * dx + dy * dy), 0, 1)[..., None]
        color = np.array(solid, np.float32) if solid else np.array(first) * (1 - t) + np.array(last) * t
        color = color * shade if shade <= 1 else 255 - (255 - color) / shade
        inside = np.asarray(mask) > 127
        out[inside, :3] = np.broadcast_to(color, out[..., :3].shape)[inside]
        out[inside, 3] = 255
    alpha = out[..., 3:].reshape(height, 8, width, 8, 1).mean((1, 3))
    rgb = (out[..., :3] * out[..., 3:] / 255).reshape(height, 8, width, 8, 3).mean((1, 3))
    rgb = np.where(alpha > 0, rgb * 255 / np.maximum(alpha, 1e-6), 0)
    return Image.fromarray(np.concatenate([rgb, alpha], 2).round().astype(np.uint8), "RGBA")


def lockup(height, text, solid=None):
    logo = mark(round(height * UNITS[0] / UNITS[1]), solid)
    bold = ImageFont.truetype(str(FONTS / "SourceSansPro-Bold.ttf"), round(height * 1.3))
    thin = ImageFont.truetype(str(FONTS / "SourceSansPro-Regular.ttf"), round(height * 1.3))
    gap = round(height * 0.3)
    left = logo.width + gap
    split = left + bold.getlength("Kien")
    out = Image.new("RGBA", (round(split + thin.getlength("OS")) + 2, round(height * 1.24)), text + (0,))
    layer = Image.new("L", out.size)
    draw = ImageDraw.Draw(layer)
    base = round(height * 1.02)
    draw.text((left, base), "Kien", 255, bold, anchor="ls")
    draw.text((split, base), "OS", 255, thin, anchor="ls")
    out.putalpha(layer)
    out.alpha_composite(logo, (0, base - logo.height))
    return out.crop(out.getbbox())


def center(canvas, image, x=None, y=None):
    canvas.alpha_composite(image, ((canvas.width - image.width) // 2 if x is None else x,
                                   (canvas.height - image.height) // 2 if y is None else y))
    return canvas


def fitted(width, height, text, solid=None):
    size = height
    image = lockup(size, text, solid)
    while image.width > width or image.height > height:
        size -= 1
        image = lockup(size, text, solid)
    return image


def dusk(size):
    y, x = np.mgrid[0:size[1], 0:size[0]]
    t = (x / size[0] * 0.4 + y / size[1] * 0.6)[..., None]
    first, last = np.array((20, 22, 58)), np.array((92, 34, 120))
    return Image.fromarray((first * (1 - t) + last * t).round().astype(np.uint8)).convert("RGBA")


def save_bmp(path, image):
    image.save(ROOT / path, "BMP")


def save_ico(path, sizes, solid=None):
    frames = [center(Image.new("RGBA", (size, size)), mark(round(size * 0.94), solid)) for size in sizes]
    body, offset, entries = b"", 6 + 16 * len(frames), b""
    for frame in frames:
        size = frame.width
        pixels = np.asarray(frame)[::-1, :, [2, 1, 0, 3]].tobytes()
        stride = (size + 31) // 32 * 4
        mask = np.packbits(np.asarray(frame)[::-1, :, 3] == 0, axis=1)
        rows = b"".join(row.tobytes().ljust(stride, b"\0") for row in mask)
        data = struct.pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0, len(pixels) + len(rows), 0, 0, 0, 0)
        data += pixels + rows
        entries += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(data), offset + len(body))
        body += data
    (ROOT / path).write_bytes(struct.pack("<HHH", 0, 1, len(frames)) + entries + body)


def svg(view, transform, shade=1.0, extra=""):
    stops, shapes = "", ""
    for index, (polygon, (start, end), colors) in enumerate(SHARDS):
        first, last = ("#%02X%02X%02X" % tuple(
            round(c * shade if shade <= 1 else 255 - (255 - c) / shade) for c in color) for color in colors)
        stops += (f'    <linearGradient id="g{index}" gradientUnits="userSpaceOnUse" x1="{start[0]}" y1="{start[1]}" '
                  f'x2="{end[0]}" y2="{end[1]}"><stop stop-color="{first}"/><stop offset="1" stop-color="{last}"/>'
                  '</linearGradient>\n')
        shapes += f'    <polygon fill="url(#g{index})" points="' + " ".join(f"{x},{y}" for x, y in polygon) + '"/>\n'
    return (f'<svg xmlns="http://www.w3.org/2000/svg" {view}>\n  <title>KienOS mark</title>\n  <defs>\n{stops}  </defs>\n'
            f'  <g{transform}>\n{shapes}  </g>\n</svg>\n')


def start_button():
    folder = ROOT / "media/graphics/start-button"
    for name, state, width, shade in (("color", "default", 27.0, 1.0), ("hover", "hover", 27.0, 1.35),
                                      ("pressed", "pressed", 25.0, 0.8)):
        scale = width / UNITS[0]
        left, top = (32 - width) / 2, (32 - UNITS[1] * scale) / 2
        (folder / f"reactos-start-{name}.svg").write_text(
            svg('width="32" height="32" viewBox="0 0 32 32"',
                f' transform="translate({left:.4f} {top:.4f}) scale({scale:.6f})"', shade), newline="\n")
        center(Image.new("RGBA", (640, 640)), mark(round(width * 16), shade=shade)).save(folder / f"{state}.png",
                                                                                      optimize=True)


def main():
    read_header()
    here = Path(__file__).resolve().parent
    white, ink = (255, 255, 255), (28, 28, 44)
    (here / "kienos-mark.svg").write_text(svg('width="392" height="320" viewBox="0 0 392 320" role="img"', ""),
                                          newline="\n")
    lockup(300, ink).save(here / "kienos-logo.png", optimize=True)
    center(dusk((2000, 667)), lockup(280, white)).convert("RGB").save(here / "kienos-banner.png", optimize=True)

    premultiplied = np.asarray(center(Image.new("RGBA", (48, 42)), mark(48))).astype(np.uint32)
    premultiplied = np.concatenate([(premultiplied[..., :3] * premultiplied[..., 3:] + 127) // 255,
                                    premultiplied[..., 3:]], 2)
    (ROOT / "bootloader/gui/assets/logo.rgba").write_bytes(premultiplied.astype(np.uint8).tobytes())

    source = ROOT / "ntos/inbv/resources/reactos_logo.bmp"
    old = source.read_bytes()
    offset, width, height = struct.unpack_from("<I", old, 10)[0], *struct.unpack_from("<ii", old, 18)
    masks = struct.unpack_from("<IIII", old, 14 + 40)
    word = np.asarray(center(Image.new("RGBA", (width, abs(height)), white + (0,)),
                             fitted(width - 8, abs(height) - 8, white))).astype(np.uint32)
    value = sum(word[..., i] << ((masks[i] & -masks[i]).bit_length() - 1) for i in range(4))
    value = value[::-1] if height > 0 else value
    source.write_bytes(old[:offset] + value.astype("<u4").tobytes() + old[offset + width * abs(height) * 4:])

    vga = Image.new("RGBA", (190, 224), (0, 0, 0, 255))
    center(vga, mark(96), y=52)
    title = ImageDraw.Draw(vga)
    font = ImageFont.truetype(str(FONTS / "SourceSansPro-Bold.ttf"), 46)
    title.text((95, 192), "KienOS", white, font, anchor="ms")
    save_bmp("ntos/inbv/resources/logo.bmp", quantized(vga.convert("RGB")))

    for folder in ("base/system/userinit/res", "dll/cpl/sysdm/resources"):
        word = center(Image.new("RGBA", (320, 159), ink + (0,)), fitted(290, 80, ink))
        glow = np.asarray(word)[..., 3]
        from PIL import ImageFilter
        halo = Image.fromarray(glow).filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.GaussianBlur(4))
        back = Image.new("RGBA", word.size, white + (0,))
        back.putalpha(halo)
        back.alpha_composite(word)
        save_bmp(f"{folder}/rosbitmap.bmp", Image.fromarray(np.asarray(back)[..., :3].copy()))
        save_bmp(f"{folder}/rosbitmap_mask.bmp", back.getchannel("A"))
    (ROOT / "dll/cpl/sysdm/resources/reactos-banner.svg").write_text(
        svg('width="320" height="159" viewBox="-36 -78 392 476" role="img"', ""), newline="\n")

    for path, note in (("dll/win32/shell32/res/bitmaps/aboutbanner.bmp", ""),
                       ("dll/win32/syssetup/resources/reactos.bmp",
                        "Based on LiberNT and ReactOS \u00a9 1996\u20132026 ReactOS and LiberNT contributors")):
        old = Image.open(ROOT / path).convert("RGBA")
        y, x = np.mgrid[0:old.height, 0:old.width]
        t = np.clip(np.hypot((x - old.width / 2) / (old.width / 2), (y - old.height / 2) / old.height), 0, 1)[..., None]
        back = np.array((246, 245, 253)) * (1 - t) + np.array((205, 206, 238)) * t
        back = Image.fromarray(back.round().astype(np.uint8)).convert("RGBA")
        center(back, fitted(old.width - 40, 40, ink), y=9)
        if note:
            ImageDraw.Draw(back).text((6, 68), note, ink, ImageFont.truetype(str(FONTS / "SourceSansPro-Regular.ttf"), 10),
                                      anchor="ls")
        save_bmp(path, back.convert("RGB"))

    save_bmp("base/setup/libernt/res/watermark.bmp", center(dusk((164, 400)), mark(112), y=108).convert("RGB"))
    old = Image.open(ROOT / "base/system/logonui/res/123.bmp").convert("RGBA")
    back = center(Image.new("RGBA", old.size, old.getpixel((0, 0))), mark(50, white), y=8)
    ImageDraw.Draw(back).text((68, 78), "KienOS", white, ImageFont.truetype(str(FONTS / "SourceSansPro-Bold.ttf"), 27),
                              anchor="ms")
    save_bmp("base/system/logonui/res/123.bmp", back.convert("RGB"))

    save_ico("base/applications/osk/res/reactos.ico", (16,))
    save_ico("subsystems/win/win32k/user/user32/resources/oic_reactos.ico", (48, 32, 16))
    save_ico("base/shell/explorer/res/ico/258.ico", (64, 48, 40, 36, 32, 28, 24, 20, 16))
    small = center(Image.new("RGBA", (25, 20)), mark(23))
    data = np.asarray(small)[::-1, :, [2, 1, 0, 3]].tobytes()
    path = ROOT / "base/shell/explorer/res/bmp/143.bmp"
    old = path.read_bytes()
    path.write_bytes(old[:54] + data + old[54 + len(data):])
    start_button()


def quantized(image):
    small = image.quantize(16, dither=Image.Dither.NONE)
    colors = small.getpalette()[:48]
    order = sorted(range(16), key=lambda i: sum(colors[i * 3:i * 3 + 3]))
    index = np.asarray(small)
    remap = np.zeros(256, np.uint8)
    for new, i in enumerate(order):
        remap[i] = new
    out = Image.fromarray(remap[index], "P")
    out.putpalette([c for i in order for c in colors[i * 3:i * 3 + 3]])
    return Packed(out)


class Packed:
    def __init__(self, image):
        self.image = image

    def save(self, path, _format):
        pixels = np.asarray(self.image)[::-1]
        packed = (pixels[:, ::2] << 4) | pixels[:, 1::2]
        stride = (packed.shape[1] + 3) // 4 * 4
        body = BytesIO()
        for row in packed:
            body.write(row.tobytes().ljust(stride, b"\0"))
        palette = self.image.getpalette()[:48]
        table = b"".join(bytes((palette[i + 2], palette[i + 1], palette[i], 0)) for i in range(0, 48, 3))
        data = body.getvalue()
        header = struct.pack("<IiiHHIIiiII", 40, self.image.width, self.image.height, 1, 4, 0, len(data), 2835, 2835, 16, 0)
        Path(path).write_bytes(b"BM" + struct.pack("<IHHI", 54 + 64 + len(data), 0, 0, 118) + header + table + data)


if __name__ == "__main__":
    sys.exit(main())
