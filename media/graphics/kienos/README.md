# KienOS mark

`generate.py` draws every image of the system mark: `kienos-mark.svg`, `kienos-logo.png` and `kienos-banner.png` here, and the bitmaps and icons of the boot screen, Setup, logon, About and System dialogs. The mark was drawn from scratch and uses nothing of `media/graphics/branding`, which belongs to the LiberNT project.

- The shape comes from `sdk/include/libernt/bootmark.h`, which the boot manager, the kernel boot screen and dxdiag draw directly. The script stops when its points and that header differ.
- The name comes from `sdk/include/libernt/brand.h`. `sdk/tools/rcbrand.py` applies it to the texts of resource scripts and message files at build time. The registry data in `image/data`, `image/bcd` and the shortcuts in `image/data/CMakeLists.txt` spell it out and change with it by hand.
- Internal names stay LiberNT: registry keys, file names, EFI paths, window classes, and the product name inside `ntdll.dll` that every program checks when it starts.
