#!/usr/bin/env python3
"""Split a 32 KB stage1 image into the BRAM contents s3patch writes back.

Inverse of stage1-from-bram.py. $0000-$3FFF become eight 16K x 1 bit
planes, $4000-$47FF the x9 byte BRAM; $4800-$7FFF must be zero (not stored).
FW6 stores bytes instead: nine x9 BRAMs of 2 KB each, in address order,
with $FF after the image's last byte, as its stock stage1 has.

    stage1-to-bram.py stage1.gb OUT_DIR [--layout fw4]

Writes OUT_DIR/<tile>.DATA.bin and prints the matching s3patch --set args.
"""

import argparse
import pathlib
import sys

LAYOUTS = {
    # bit 0..7 plane BRAMs, then the byte BRAM (see stage0/docs/flash-map.md)
    "fw4": (["D0X19Y5", "D0X19Y21", "D0X19Y25", "D0X3Y13",
             "D0X3Y17", "D0X19Y13", "D0X19Y9", "D0X19Y29"], "D0X19Y17"),
    # FW5-0918 (Update_FW5_2021-9-18.gb), found with stage1-from-bram.py --discover
    "fw5-0918": (["D0X19Y29", "D0X19Y5", "D0X3Y25", "D0X19Y9",
                  "D0X3Y29", "D0X19Y25", "D0X3Y21", "D0X3Y9"], "D0X3Y17"),
}
# FW6 (the build of 2026-11-30) and FW7: $0000-$47FF as bytes, 2 KB to a BRAM
BYTES = {
    "fw6": ["D0X3Y29", "D0X3Y21", "D0X19Y25", "D0X3Y5", "D0X19Y21",
            "D0X3Y9", "D0X19Y29", "D0X3Y17", "D0X3Y25"],
    "fw7": ["D0X3Y13", "D0X3Y21", "D0X3Y1", "D0X3Y25", "D0X3Y9",
            "D0X3Y17", "D0X3Y5", "D0X3Y29", "D0X19Y17"],
}


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("stage1", type=pathlib.Path)
    ap.add_argument("out", type=pathlib.Path)
    ap.add_argument("--layout", default="fw4", choices=sorted(list(LAYOUTS) + list(BYTES)))
    args = ap.parse_args()
    img = args.stage1.read_bytes()
    if len(img) != 0x8000:
        sys.exit("stage1 must be 32 KB")
    if any(img[0x4800:]):
        sys.exit("$4800-$7FFF must be zero: that range is not stored in BRAM")
    args.out.mkdir(parents=True, exist_ok=True)
    sets = []
    if args.layout in BYTES:
        end = max((a for a in range(0x4800) if img[a]), default=-1) + 1
        data = img[:end] + b"\xff" * (0x4800 - end)
        for k, tile in enumerate(BYTES[args.layout]):
            (args.out / f"{tile}.DATA.bin").write_bytes(data[k * 0x800:(k + 1) * 0x800])
            sets.append(f"--set {tile}.BEL:BRAM:DATA={args.out / f'{tile}.DATA.bin'}")
        print(" ".join(sets))
        return
    planes, byte_bram = LAYOUTS[args.layout]
    for bit, tile in enumerate(planes):
        out = bytearray(2048)
        for a in range(0x4000):
            if img[a] >> bit & 1:
                out[a // 8] |= 1 << (a % 8)
        (args.out / f"{tile}.DATA.bin").write_bytes(out)
        sets.append(f"--set {tile}.BEL:BRAM:DATA={args.out / f'{tile}.DATA.bin'}")
    (args.out / f"{byte_bram}.DATA.bin").write_bytes(img[0x4000:0x4800])
    sets.append(f"--set {byte_bram}.BEL:BRAM:DATA={args.out / f'{byte_bram}.DATA.bin'}")
    print(" ".join(sets))


if __name__ == "__main__":
    main()
