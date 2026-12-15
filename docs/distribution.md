# Getting a modded kernel: download, build or patch

Since kernel 1.06 mod 1.0 a release is files built from this repository's
source: an `ezgb.dat` and a firmware updater. EZ Flash shared the 1.06
kernel source under the Apache License 2.0, and the FW6 firmware is built
from this project's Verilog, so nothing in a release is a patched copy of a
stock file.

| | You need | You run |
|---|---|---|
| **Download** | the [latest release](https://github.com/lukesau/ezgb/releases/latest) | copy the `.dat` to the card as `ezgb.dat` |
| **Build** | this repo, GBDK-2020 4.5.0 | `make mod-1.06` |

`make dist-1.06 FIRMWARE=<updater>` writes a release folder,
`dist/k1.06-mod-N.M/`: the kernel, the updater, `manifest.json` with
sizes and checksums, `README.txt` and a zip
([kernel/mod-1.06/tools/make-dist.sh](../kernel/mod-1.06/tools/make-dist.sh)).
The updater comes from `make stage0-fw6`
([stage0/ise](../stage0/ise/README.md)). A release is tagged
`k1.06-mod-N.M`, from `kernel/mod-1.06/VERSION`.

# Mod 7.2 and earlier: patches

The rest of this page is about the mod for kernels 1.04e and 1.05e and for
FW4 and FW5, last released as
[mod-7.2](https://github.com/lukesau/ezgb/releases/tag/mod-7.2). That mod
is EZ Flash's binaries with this project's code injected, so only the
difference between stock and modded was distributed, as IPS patches. It
gets no more releases.

| | You need | You run |
|---|---|---|
| **Patch** | the official `ezgb.dat` and an `.ips` | `kernel/tools/kernel-patch.py`, or any IPS patcher |
| **Build** | this repo, rgbds, Python 3 | `kernel/tools/build-kernel.sh` |

Both produce the same bytes.

## Patching

Take `ezgb.dat` from EZ Flash's firmware package for your kernel
([which one](kernel-versions.md)), then:

```bash
kernel/tools/kernel-patch.py apply ~/Downloads/ezgb.dat
```

The script detects the version by md5, refuses a wrong or already patched
file, verifies the result, and writes `ezgb-patched.dat` beside the input
(`-o PATH` to choose). Copy it to the card root as `ezgb.dat`.

The patches are plain IPS, so Flips, Lunar IPS or an online patcher also
work, but they check nothing. Compare md5s by hand against
[`patches/kernel/manifest.json`](../patches/kernel/manifest.json), which
records the stock and patched md5 of every version.

The 1.04e kernel runs on FW4 and FW5 carts alike, so a cart on FW4 needs no
firmware update to use the mod.

## Building

The committed disassembly reassembles the modded kernel, with no firmware
download:

```bash
kernel/tools/build-kernel.sh 1.05e-0731            # kernel/1.05e-0731/disassembly/game_trunc.gb
kernel/tools/build-kernel.sh 1.05e-0918 --install  # also copies it to kernel/1.05e-0918/kernel.gb
```

It runs `make` in `kernel/<ver>/disassembly` and then restores the four
header bytes `rgbfix` rewrites: `$0148` (ROM size), `$014D` (header
checksum) and `$014E`-`$014F` (global checksum, stale in the shipped
firmware; nothing verifies it). The result is checked against `patched_md5`
in the manifest. A mismatch means the disassembly has changes the patches
have not picked up yet, or a broken build.

## What a release carries

A release is tagged `mod-N.M`, from `patches/kernel/VERSION`, and carries:

- `ezgb-mod-N.M-for-<ver>.ips`, one per kernel
- `ezgb-firmware-mod-F-for-<fw>.ips`, one per firmware
- `manifest.json`
- `README.txt`, a patching guide rendered by `kernel/tools/make-dist.sh` from
  [`patches/kernel/release-README.txt`](../patches/kernel/release-README.txt)
  with the version and the md5 table filled in

```sh
gh release create mod-N.M --title mod-N.M --notes-file notes.md \
    dist/mod-N.M/*.ips patches/kernel/manifest.json dist/mod-N.M/README.txt
```

`make-dist.sh` checks every patch against its manifest before copying it
into `dist/mod-N.M/`, and also writes each patched kernel there for copying
to a card. Those `.dat` files stay on the machine.

## The firmware updater patch

The firmware mod is kept the same way: an IPS from EZ Flash's stock updater
to ours, one per firmware (`Update_FW4.gb` and `Update_FW5_2021-9-18.gb`),
in `patches/updater/` with its own `manifest.json` (stock and patched md5s,
and the stage1 version from `stage1/VERSION`).

```sh
# maintainer: build the updater, then diff it against the stock one
make updaters BUILD_HOST=<host>
kernel/tools/kernel-patch.py updater make fw5-0918 fpga/stage1/Update-fw5-0918.gb

# anyone: patch the official updater, md5-checked on both sides
kernel/tools/kernel-patch.py updater apply Update_FW5_2021-9-18.gb
```

The screen label is at most 16 characters, and names the firmware so the
updater says which cart it is for.

The patch carries only the bytes that differ from the stock updater: the
stage1 and PicoBlaze BRAM frames, the screen label, and the bitstream and
header checksums. How the updater is built is in
[setup.md](../stage0/docs/setup.md). The firmware also builds without the
stock updater, from the readable Verilog
([stage0/ise](../stage0/ise/README.md)); those builds are not what the
patches are made from.

## The patcher page

[lukesau.github.io/ezgb/patcher/](https://lukesau.github.io/ezgb/patcher/)
applies the mod 7.2 patches in the browser and checks each file before and
after. It is for that release only: kernels 1.04e and 1.05e, and firmware mod
2.1 for FW4 and FW5. The page lives on the `gh-pages` branch. What generated
it is in the repository's history up to the `mod-7.2` tag
(`scripts/make-patcher-page.py`, `scripts/patcher/`).

## Wrong patch

An ordinary IPS patcher writes a patch over any file, so every mix-up is
tested (`kernel/tools/test-patch-mismatch.py`, `--boot` for the kernel runs).

**A firmware patch on another updater.** The updater program itself runs as
stock and writes its slot B region. In every wrong combination that region
is a mix of two bitstreams whose CRC packets fail, while every stock and
correctly patched image passes. The FPGA does not configure from a bad CRC,
and the boot tally then keeps the cart on slot A
([picoblaze.md](../stage0/docs/picoblaze.md#at-boot-3f--0)), so the right
updater can be run again. The fallback is confirmed on an FW4 cart. On FW5
it is inferred from the updater writing the same slot.

**A kernel patch on another kernel.** A 1.05e patch on 1.04e, or the
reverse, halts on an illegal opcode at boot: blank screen, nothing written.
1.05e-0731 and 1.05e-0918 differ only in bank 1, so either one patched with
the other's patch would boot to a normal browser with its bank-1 hooks
sitting inside stock code, and the first save backup would corrupt the
`.sav`. The kernel therefore checks at boot that `BuildSaverBackupPath`
opens where its patch expects (`PatchGuard`, `01:7d70`,
[patch_guard.c](../kernel/mod/src/patch_guard.c)) and otherwise stops on a
WRONG PATCH screen before it touches a save.

`kernel-patch.py apply` and `updater apply` refuse a wrong base by md5. The
guard and the CRC protect someone using a
generic patcher.
