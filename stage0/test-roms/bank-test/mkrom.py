#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) Luke Esau.
"""The bank test ROM from its bank 0: adds banks 1-63, each byte
low(a) ^ (high(a) + n) at address a, and after rgbfix (--sum) stores the
sum of bank 0's bytes but the last two in those two.

  mkrom.py bank0.gb out.gb [--fault]
  mkrom.py --sum out.gb [--fault]
"""
import sys
NBANK = 64
if sys.argv[1] == "--sum":
    rom = bytearray(open(sys.argv[2], "rb").read())
    s = sum(rom[:0x3FFE]) & 0xFFFF
    rom[0x3FFE:0x4000] = s.to_bytes(2, "little")
    if "--fault" in sys.argv:           # and a changed byte in bank 0
        rom[0x3F00] ^= 0x01
    open(sys.argv[2], "wb").write(rom)
else:
    rom = bytearray(open(sys.argv[1], "rb").read()[:0x4000])
    for n in range(1, NBANK):
        rom += bytes((a & 0xFF) ^ (((a >> 8) + n) & 0xFF) for a in range(0x4000, 0x8000))
    if "--fault" in sys.argv:           # built to fail: one wrong byte in bank 5, bank 9 holding bank 10
        rom[5 * 0x4000 + 0x1234] ^= 0x10
        rom[9 * 0x4000:10 * 0x4000] = rom[10 * 0x4000:11 * 0x4000]
    open(sys.argv[2], "wb").write(rom)
