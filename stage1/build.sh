#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only OR Apache-2.0
# Copyright (C) Luke Esau. Dual licensed: the repository's AGPLv3 or the
# Apache License 2.0, at your choice (LICENSE, LICENSE-APACHE-2.0, and the
# License section of the README).
# Build stage1 from source: stage1.gb, 32 KB, for the slot B BRAMs.
# Needs SDCC (sm83), rgbfix, and the icon tiles from the splash build
# (fpga/bootsplash/build/icon.2bpp, stage1/fw4/patches/bootsplash/build.sh).
# Output: fpga/stage1/ (ignored, like every built firmware image), or
# STAGE1_OUT.
set -e
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/.." && pwd)
root=${EZGB_ROOT:-$repo}                  # checkout whose fpga/ holds inputs/outputs
out="${STAGE1_OUT:-$root/fpga/stage1}"        # STAGE1_OUT: build somewhere else
b="$out/build"
mkdir -p "$b"

python3 "$repo/stage1/tools/font8-pack.py" "$here/font/font8.txt" "$b/font8.c"
python3 - "$root/fpga/bootsplash/build/icon.2bpp" "$b/icon.c" "$repo/stage1/tools" <<'PY'
import sys
sys.path.insert(0, sys.argv[3])
from packbits import pack, c_array
data = open(sys.argv[1], "rb").read()
assert len(data) == 6 * 7 * 16, len(data)
with open(sys.argv[2], "w") as f:
    f.write("/* the boot icon's 42 tiles, packed (stage1/tools/packbits.py) */\n#include <stdint.h>\n")
    f.write(c_array("icon_tiles", pack(data)))
PY

python3 "$repo/stage1/tools/mkwordmark.py" "$here/art/ezflash.txt" "$here/art/jr.txt"     "$b/wordmark.c" --jr-at 86,4 --pivot 0,0 \
    --width 16 --height 4 --letters-x 10 --stages 4 ${WORDMARK_FLAGS:---no-halo} > "$b/wordmark.txt"

# stage1/VERSION: line 1 the firmware number (what the version register
# reads), line 2 the mod version; shown as FW5-MOD 2.1
# VERSION_FILE picks another file of the same two lines (stage1/VERSION.fw6:
# the FW6 mod counts its versions on its own)
vf=${VERSION_FILE:-$here/VERSION}
fw=$(sed -n 1p "$vf"); mod=$(sed -n 2p "$vf")
major=${mod%%.*}; minor=${mod#*.}         # numbers, for the kernel (hw.h PSRAM_FW_MOD)
# STAGE1_CFLAGS=-DFORCE_DMG: test build for acting as a DMG on a color console.
# No CGB flag, so the boot ROM picks compatibility mode, and a DMG's registers
# in the record (docs/skip-boot-rom.md)
cgb_flag=-c
case "${STAGE1_CFLAGS:-}" in *-DFORCE_DMG*) cgb_flag=; mod="$mod-DMG" ;; esac
printf '#define FW_NUMBER %s\n#define FW_TEXT "FW%s-MOD %s"\n#define FW_MOD_MAJOR %s\n#define FW_MOD_MINOR %s\n' \
    "$fw" "$fw" "$mod" "$major" "$minor" > "$b/version.h"
CFLAGS="-msm83 --opt-code-size --max-allocs-per-node 20000 -I$here/src -I$b ${STAGE1_CFLAGS:-}"
# STAGE1_CFLAGS=-DGBP_DEBUG: the Game Boy Player debug build (src/gbp.c), its
# main in place of main.c's and only what that needs. GBP_BUILD=<n> numbers it
srcs="$(ls "$here"/src/*.c | grep -v /gbp.c) $b/font8.c $b/icon.c $b/wordmark.c"
asms="crt0 handoff game_handoff"
case "${STAGE1_CFLAGS:-}" in *-DGBP_DEBUG*)
    srcs="$here/src/gbp.c $here/src/fat.c $here/src/fpga.c $here/src/video.c $b/font8.c"
    asms="crt0 handoff"
    CFLAGS="$CFLAGS -DGBP_BUILD=\"${GBP_BUILD:-1}\"" ;;
esac
rels=""
for c in $srcs; do
    o="$b/$(basename "${c%.c}").rel"
    sdcc $CFLAGS -c "$c" -o "$o"
    rels="$rels $o"
done
arels=""
for s in $asms; do
    sdasgb -plosgff -o "$b/$s.rel" "$here/src/$s.s"
    arels="$arels $b/$s.rel"
done
# _HOME, then _INITIALIZER/_GSINIT after it, must end below _CODE. SDCC puts
# library routines such as the 32-bit divide in _HOME; the check below fails
# the build if they ever reach _CODE (they did at $0200 once rtc.c came in)
sdldgb -n -m -w -i "$b/stage1.ihx" -b _HOME=0x0150 -b _CODE=0x0400 -b _DATA=0xC000 \
    -k "$(dirname "$(which sdcc)")/../share/sdcc/lib/sm83" -l sm83 \
    $arels $rels
makebin -s 32768 "$b/stage1.ihx" "$b/stage1.raw"

# no two ROM areas may overlap
python3 - "$b/stage1.map" <<'PY'
import re, sys
m = open(sys.argv[1]).read()
s = {k: int(v, 16) for v, k in re.findall(r"([0-9A-F]{8})\s+s__(\w+)", m)}
l = {k: int(v, 16) for v, k in re.findall(r"([0-9A-F]{8})\s+l__(\w+)", m)}
rom = sorted((s[a], s[a] + l.get(a, 0), a) for a in ("HOME", "CODE", "INITIALIZER", "GSINIT", "GSFINAL") if a in s)
for (s1, e1, a1), (s2, e2, a2) in zip(rom, rom[1:]):
    if e1 > s2 and e1 > s1 and e2 > s2:
        sys.exit(f"stage1 link: _{a1} ({s1:#x}-{e1:#x}) overlaps _{a2} ({s2:#x}-{e2:#x})")
PY

# $0000-$47FF is BRAM; $4800-$7FFF has nothing behind it and must be zero
python3 - "$b/stage1.raw" "$out/stage1.gb" <<'PY'
import sys
d = bytearray(open(sys.argv[1], "rb").read())
used = max(i for i, x in enumerate(d) if x not in (0x00, 0xFF)) + 1
if used > 0x4800:
    sys.exit(f"stage1 is {used:#x} bytes: over the $4800 the BRAMs hold")
for i in range(0x4800, 0x8000):
    d[i] = 0
d[0x143] = 0                            # no CGB flag unless rgbfix -c sets it
open(sys.argv[2], "wb").write(d)
print(f"stage1: {used} bytes used of {0x4800}")
PY
# -s -l 0x33: SGB flag and old licensee $33, as stock 0918 (the SGB BIOS
# ignores a header without both)
rgbfix -v $cgb_flag -s -l 0x33 -t BOOTLOADER -p 0 "$out/stage1.gb"
