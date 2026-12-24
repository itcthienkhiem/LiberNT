#!/usr/bin/env python3
#
# PROJECT:     LiberNT themes
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Generates the Sen and Pha Le themes from the Earzu structure
# COPYRIGHT:   Copyright 2026 LiberNT
#

import json
import math
import pathlib
import re
import shutil

ROOT = pathlib.Path(__file__).resolve().parents[1]

THEMES = [
    {
        'id': 'org.libernt.sen', 'name': 'Sen', 'title': 'Sen', 'dir': 'sen',
        'from': ('org.libernt.earzu', 'Earzu', 'earzu'),
        'description': 'Lotus pink on warm pearl glass, built on the Earzu structure by Earzu Chan',
        'accents': {(0, 113, 224): (190, 36, 104), (0, 113, 223): (190, 36, 104), (21, 128, 239): (211, 58, 124),
                    (0, 88, 196): (160, 22, 84)},
        'pair': ('org.libernt.sen', 'org.libernt.sendark'), 'accent': ((190, 36, 104), (255, 158, 196)),
        'hue': 355, 'chroma': 1.15, 'floor': 0.004,
        'glass': {'tint-hue': '355', 'tint-chroma': '0.018', 'saturation': '1.6'},
        'shadow': ('0 32px 80px #4a102e42, 0 8px 22px #4a102e24', '0 12px 32px #4a102e24, 0 3px 8px #4a102e12'),
    },
    {
        'id': 'org.libernt.sendark', 'name': 'SenDem', 'title': 'Sen \u0110\u00eam', 'dir': 'sen-dem',
        'from': ('org.libernt.earzudark', 'EarzuDark', 'earzu-dark'),
        'description': 'Moonlit lotus on deep plum glass, built on the Earzu Dark structure by Earzu Chan',
        'accents': {(121, 186, 255): (255, 158, 196), (121, 185, 255): (255, 158, 196), (109, 173, 255): (244, 140, 182),
                    (139, 199, 255): (255, 180, 210), (6, 16, 28): (44, 8, 26)},
        'pair': ('org.libernt.sen', 'org.libernt.sendark'), 'accent': ((190, 36, 104), (255, 158, 196)),
        'hue': 318, 'chroma': 1.7, 'floor': 0.0,
        'glass': {'tint-hue': '318', 'tint-chroma': '0.034', 'saturation': '1.5'},
        'shadow': ('0 32px 80px #0009, 0 8px 22px #00000052', '0 12px 32px #00000057, 0 3px 8px #0003'),
    },
    {
        'id': 'org.libernt.phale', 'name': 'PhaLe', 'title': 'Pha L\u00ea', 'dir': 'pha-le',
        'from': ('org.libernt.earzu', 'Earzu', 'earzu'),
        'description': 'Clear crystal glass over blue and violet light, built on the Earzu structure by Earzu Chan',
        'accents': {(0, 113, 224): (58, 84, 226), (0, 113, 223): (58, 84, 226), (21, 128, 239): (84, 108, 242),
                    (0, 88, 196): (42, 62, 192)},
        'pair': ('org.libernt.phale', 'org.libernt.phaledark'), 'accent': ((58, 84, 226), (156, 178, 255)),
        'hue': 276, 'chroma': 1.1, 'floor': 0.004,
        'glass': {'tint-hue': '276', 'tint-chroma': '0.016', 'saturation': '1.9', 'tint-a0': '0.62', 'tint-a1': '0.34',
                  'mica-a0': '0.84', 'mica-a1': '0.66', 'widgets/panel-background': '52', 'dialogs/background': '72'},
        'frame': {'opacity': '0.62', 'saturation': '1.9'},
        'shadow': ('0 36px 90px #1b1a5c47, 0 10px 26px #1b1a5c26', '0 14px 36px #1b1a5c26, 0 3px 8px #1b1a5c14'),
    },
    {
        'id': 'org.libernt.phaledark', 'name': 'PhaLeDem', 'title': 'Pha L\u00ea \u0110\u00eam', 'dir': 'pha-le-dem',
        'from': ('org.libernt.earzudark', 'EarzuDark', 'earzu-dark'),
        'description': 'Smoked crystal glass over neon light, built on the Earzu Dark structure by Earzu Chan',
        'accents': {(121, 186, 255): (156, 178, 255), (121, 185, 255): (156, 178, 255), (109, 173, 255): (136, 160, 250),
                    (139, 199, 255): (178, 196, 255), (6, 16, 28): (12, 16, 52)},
        'pair': ('org.libernt.phale', 'org.libernt.phaledark'), 'accent': ((58, 84, 226), (156, 178, 255)),
        'hue': 276, 'chroma': 1.55, 'floor': 0.0,
        'glass': {'tint-hue': '276', 'tint-chroma': '0.034', 'saturation': '1.8', 'tint-a0': '0.34', 'tint-a1': '0.54',
                  'mica-a0': '0.56', 'mica-a1': '0.70', 'widgets/panel-background': '52', 'dialogs/background': '72'},
        'frame': {'opacity': '0.58', 'saturation': '1.8'},
        'shadow': ('0 36px 90px #0009, 0 10px 26px #00000052', '0 14px 36px #00000057, 0 3px 8px #0003'),
    },
]


def to_oklch(rgb):
    r, g, b = [(c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4) for c in (v / 255 for v in rgb)]
    l = (0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b) ** (1 / 3)
    m = (0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b) ** (1 / 3)
    s = (0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b) ** (1 / 3)
    a = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s
    b = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s
    return (0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s, math.hypot(a, b), math.degrees(math.atan2(b, a)) % 360)


def from_oklch(lch):
    a = lch[1] * math.cos(math.radians(lch[2]))
    b = lch[1] * math.sin(math.radians(lch[2]))
    l = (lch[0] + 0.3963377774 * a + 0.2158037573 * b) ** 3
    m = (lch[0] - 0.1055613458 * a - 0.0638541728 * b) ** 3
    s = (lch[0] - 0.0894841775 * a - 1.2914855480 * b) ** 3
    linear = (4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s,
              -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
              -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s)
    return tuple(round(255 * min(1, max(0, 12.92 * c if c <= 0.0031308 else 1.055 * c ** (1 / 2.4) - 0.055)))
                 for c in linear)


def recolour(theme, rgb):
    if rgb in theme['accents']:
        return theme['accents'][rgb]
    lightness, chroma, hue = to_oklch(rgb)
    if rgb in ((0, 0, 0), (255, 255, 255)) or chroma > 0.045:
        return rgb
    chroma = max(chroma * theme['chroma'], theme['floor'] if lightness > 0.9 else 0)
    return from_oklch((lightness, chroma, theme['hue']))


def recolour_hex(theme, text):
    def swap(match):
        value = match.group(1)
        return '#%02x%02x%02x' % recolour(theme, tuple(int(value[i:i + 2], 16) for i in (0, 2, 4)))
    return re.sub(r'#([0-9a-fA-F]{6})\b', swap, text)


def recolour_triples(theme, text):
    def swap(match):
        rgb = recolour(theme, tuple(int(match.group(i)) for i in (2, 3, 4)))
        return '%s=%d,%d,%d%s' % ((match.group(1),) + rgb + (match.group(5) or '',))
    return re.sub(r'(?m)^([A-Za-z]+)=(\d+),(\d+),(\d+)(,\d+)?$', swap, text)


def set_values(text, values):
    for key, value in values.items():
        text, count = re.subn(r'(?m)^%s=.*$' % re.escape(key), lambda match: '%s=%s' % (key, value), text)
        assert count, key
    return text


def accent_reference(theme, text):
    values = dict(zip(('Light', 'Dark'), theme['accent']))
    return re.sub(r'(?m)^(Light|Dark)=0\.\d+,0\.\d+,255$',
                  lambda match: '%s=%.4f,%.4f,%.2f' % ((match.group(1),) + to_oklch(values[match.group(1)])), text)


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding='utf-8', newline='\n')


def read(path):
    return path.read_text(encoding='utf-8').replace('\r\n', '\n')


def metadata(theme, structure, identifier):
    plugin = {'Authors': [{'Name': 'LiberNT'}], 'Category': '', 'Description': theme['description'], 'Id': identifier,
              'License': 'GPL-2.0-or-later', 'Name': theme['title'], 'Version': '1.0'}
    data = {'KPlugin': plugin}
    if structure:
        data = {'KPackageStructure': structure, 'KPlugin': plugin}
    if structure == 'Plasma/LookAndFeel':
        data['X-Plasma-APIVersion'] = '2'
    if not structure:
        data['X-Plasma-API-Minimum-Version'] = '6.0'
    return json.dumps(data, indent=4, ensure_ascii=False) + '\n'


def luminance(rgb):
    parts = [(c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4) for c in (v / 255 for v in rgb)]
    return 0.2126 * parts[0] + 0.7152 * parts[1] + 0.0722 * parts[2]


def contrast(first, second):
    high, low = sorted((luminance(first), luminance(second)), reverse=True)
    return (high + 0.05) / (low + 0.05)


def check_contrast(theme, scheme):
    shell = dict(re.findall(r'(?m)^([A-Za-z]+)=(\d+,\d+,\d+)$', scheme.split('[LiberNT:Shell]')[1].split('[')[0]))
    colour = {key: tuple(map(int, value.split(','))) for key, value in shell.items()}
    for text, base, wanted in (('Text', 'Window', 7), ('Text', 'Card', 7), ('TextSecondary', 'Window', 4.5),
                               ('TextSecondary', 'Card', 4.5), ('AccentText', 'Accent', 4.5), ('Accent', 'Window', 4.5),
                               ('Accent', 'Card', 4.5)):
        ratio = contrast(colour[text], colour[base])
        print('%-8s %-13s on %-7s %5.2f (needs %s)' % (theme['name'], text, base, ratio, wanted))
        assert ratio >= wanted


def generate(theme):
    package, scheme_name, source = theme['from']
    name, folder = theme['name'], theme['dir']

    scheme = recolour_triples(theme, read(ROOT / 'color-schemes' / (scheme_name + '.colors')))
    scheme = set_values(accent_reference(theme, scheme), {'ColorScheme': name, 'Name': theme['title'], 'PaneRadius': '12'})
    check_contrast(theme, scheme)
    write(ROOT / 'color-schemes' / (name + '.colors'), scheme)

    widgets = ROOT / 'Kvantum' / scheme_name
    config = recolour_hex(theme, read(widgets / (scheme_name + '.kvconfig')))
    config = set_values(accent_reference(theme, config), {'author': 'LiberNT', 'comment': theme['description'], 'item-radius': '8'})
    write(ROOT / 'Kvantum' / name / (name + '.kvconfig'), config)
    write(ROOT / 'Kvantum' / name / (name + '.svg'), recolour_hex(theme, read(widgets / (scheme_name + '.svg'))))

    decoration = ROOT / 'aurorae' / 'themes' / source
    target = ROOT / 'aurorae' / 'themes' / folder
    for image in sorted(decoration.glob('*.svg')):
        write(target / image.name, recolour_hex(theme, read(image)))
    frame = accent_reference(theme, recolour_triples(theme, read(decoration / (source + 'rc'))))
    write(target / (folder + 'rc'), set_values(frame, theme.get('frame', {})))
    write(target / 'metadata.json', metadata(theme, 'KWin/Decoration', folder))

    style = ROOT / 'plasma' / 'desktoptheme' / source
    target = ROOT / 'plasma' / 'desktoptheme' / folder
    for image in sorted(style.rglob('*.svg')):
        write(target / image.relative_to(style), recolour_hex(theme, read(image)))
    values = dict(theme['glass'], active=theme['shadow'][0], inactive=theme['shadow'][1])
    write(target / 'plasmarc', set_values(accent_reference(theme, read(style / 'plasmarc')), values))
    write(target / 'metadata.json', metadata(theme, None, folder))

    look = ROOT / 'plasma' / 'look-and-feel' / package
    target = ROOT / 'plasma' / 'look-and-feel' / theme['id']
    defaults = set_values(read(look / 'contents' / 'defaults'), {
        'AccentColor': '%d,%d,%d' % theme['accent'][0], 'ColorScheme': name, 'theme': name, 'name': folder,
        'Dark': '%d,%d,%d' % theme['accent'][1]})
    defaults = defaults.replace('library=org.kde.kwin.aurorae\ntheme=' + name,
                                'library=org.kde.kwin.aurorae\ntheme=__aurorae__svg__' + folder)
    assert '__aurorae__svg__' + folder in defaults
    defaults = defaults.rstrip('\n') + '\n\n[LiberNT:Mode]\nLight=%s\nDark=%s\n' % theme['pair']
    write(target / 'contents' / 'defaults', defaults)
    write(target / 'metadata.json', metadata(theme, 'Plasma/LookAndFeel', theme['id']))
    script = pathlib.Path('contents') / 'layouts' / 'org.kde.plasma.desktop-layout.js'
    (target / script).parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(look / script, target / script)


for entry in THEMES:
    generate(entry)
