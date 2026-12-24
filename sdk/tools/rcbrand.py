#!/usr/bin/env python3
# PROJECT:     LiberNT build tools
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Show the product name of brand.h in the texts of resource scripts and message files
# COPYRIGHT:   Copyright 2026 LiberNT

import os
import re
import subprocess
import sys

HEADER = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "include", "libernt", "brand.h")
STRING = re.compile(rb'"(?:[^"\\\r\n]|\\.|"")*"')
NAME = re.compile(rb"(?:(?<![A-Za-z0-9_\\/.@%])|(?<=\\[nrt0]))LiberNT(?![A-Za-z0-9_\\/@]|\.[A-Za-z0-9])")
NAME_BEFORE_ESCAPE = re.compile(rb"(?:(?<![A-Za-z0-9_\\/.@%])|(?<=\\[nrt0]))LiberNT(?=\\[nrt0])")
CREDIT = re.compile(rb"copyright|\(c\)|\xc2\xa9|contributors|LiberNT Project|libernt\.com|(?<![0-9])20[2-9][0-9](?![0-9])", re.I)
SEGMENT = re.compile(rb"(\\n|\\r)")


def brand_name():
    with open(HEADER, encoding="utf-8") as header:
        match = re.search(r'^#define OS_BRAND_NAME\s+"([^"\\]+)"', header.read(), re.M)
    if not match:
        sys.exit("rcbrand.py: OS_BRAND_NAME is missing from " + HEADER)
    return match.group(1).encode("utf-8")


def rebrand(text, name, quoted=True):
    def replace_text(text):
        parts = SEGMENT.split(text)
        for i, part in enumerate(parts):
            if b"LiberNT" not in part or CREDIT.search(part):
                continue
            joined = (parts[i - 1] if i else b"") + part + (parts[i + 1] if i + 1 < len(parts) else b"")
            start = len(parts[i - 1]) if i else 0
            end = len(joined) - (len(parts[i + 1]) if i + 1 < len(parts) else 0)
            spans = {m.span() for pattern in (NAME, NAME_BEFORE_ESCAPE) for m in pattern.finditer(joined, start, end)}
            for left, right in sorted(spans, reverse=True):
                part = part[:left - start] + name + part[right - start:]
            parts[i] = part
        return b"".join(parts)

    lines = text.split(b"\n")
    for i, line in enumerate(lines):
        if b"LiberNT" in line and not line.startswith(b"#" if quoted else b";"):
            lines[i] = STRING.sub(lambda match: replace_text(match.group(0)), line) if quoted else replace_text(line)
    return b"\n".join(lines)


def option(args, name):
    return args[args.index(name) + 1] if name in args[:-1] else None


def main():
    args = sys.argv[1:]
    if not args:
        sys.exit("usage: rcbrand.py <preprocessor> [argument]... | --mc <source.mc> <branded.mc>")
    name = brand_name()
    if args[0] == "--mc":
        with open(args[1], "rb") as file:
            text = file.read()
        with open(args[2], "wb") as file:
            file.write(rebrand(text, name, False))
        return
    output, depfile = option(args, "-o"), option(args, "-MF")
    result = subprocess.run(args, stdout=None if output else subprocess.PIPE)
    if result.returncode:
        sys.exit(result.returncode)
    if output:
        with open(output, "rb") as file:
            text = file.read()
        changed = rebrand(text, name)
        if changed != text:
            with open(output, "wb") as file:
                file.write(changed)
    else:
        sys.stdout.buffer.write(rebrand(result.stdout, name))
    if depfile and os.path.isfile(depfile):
        with open(depfile, "r+", encoding="utf-8", errors="surrogateescape") as file:
            text = file.read().rstrip()
            for path in (HEADER, __file__):
                text += " " + os.path.abspath(path).replace("\\", "/").replace(" ", "\\ ")
            file.seek(0)
            file.write(text + "\n")
            file.truncate()


if __name__ == "__main__":
    main()
