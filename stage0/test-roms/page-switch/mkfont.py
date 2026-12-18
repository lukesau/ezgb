#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""stage1/font/font8.txt (GBDK's 8px font) as rgbasm db lines, ASCII $20-$5A.

    mkfont.py font8.txt font.inc
"""
import sys

glyphs, cur = {}, None
for line in open(sys.argv[1]):
    line = line.rstrip("\n")
    if not line or line.startswith("# "):
        continue
    if line.startswith("= "):
        cur = " " if line[2:] == "sp" else line[2:]
        glyphs[cur] = []
    else:
        glyphs[cur].append(sum(0x80 >> i for i, ch in enumerate(line) if ch == "#"))
with open(sys.argv[2], "w") as f:
    for code in range(0x20, 0x5B):
        f.write("    db " + ", ".join(f"${b:02X}" for b in glyphs.get(chr(code), [0] * 8)) + "\n")
