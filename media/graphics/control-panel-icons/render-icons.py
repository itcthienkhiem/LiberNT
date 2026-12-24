#!/usr/bin/env python3
"""Encode the supplied Control Panel artwork as ReactOS icon resources."""

from pathlib import Path
import runpy

from PIL import Image


TARGETS = (
    ("console", ("dll/cpl/console/res/terminal.ico",)),
    ("sound", ("dll/cpl/mmsys/resources/3004.ico",)),
    ("wined3d-options", ("dll/cpl/wined3dcfg/resources/wined3dcfg.ico",)),
)


def main():
    assets = Path(__file__).resolve().parent
    root = assets.parents[2]
    write_ico = runpy.run_path(
        str(assets.parent / "user-folders/render-icons.py"))["write_ico"]

    for name, target_paths in TARGETS:
        source_path = assets / (name + ".png")
        with Image.open(source_path) as source:
            image = source.convert("RGBA")
            assert image.size == (512, 512)
            assert image.getchannel("A").getextrema() == (0, 255)
            for target in target_paths:
                write_ico(image, root / target)
                print(f"{name} -> {target}")


if __name__ == "__main__":
    main()
