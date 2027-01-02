# EZ Flash Jr from source

The EZ Flash Jr is a Game Boy / Game Boy Color flash cartridge. This
repository rebuilds its FW4 and FW5 software from source: the menu (the
"kernel"), the bootloader and the FPGA design. The Game Boy programs compile
to the stock bytes, and the FPGA design is readable Verilog proven equivalent
to the stock bitstream.

That work was done from the released binaries. EZ Flash has since shared the
source for kernel 1.06, which is here under the Apache License 2.0
([kernel/stock-1.06](kernel/stock-1.06/README.md)), and released 1.06e with
FW6 (2026-11-24, replaced on 2026-11-27). The rebuilds below don't use it.

**License in short.** The repository is AGPLv3. Two parts are also under
the Apache License 2.0, so that EZ Flash, or anyone, can use them in
software they ship: the whole firmware mod (our stage1 and the PicoBlaze
patches, on FW4, FW5, FW6 and FW7) and the whole of this project's mod of
kernel 1.06 ([kernel/mod-1.06](kernel/mod-1.06/README.md)). Not only the
boot splash: every feature in either. [License](#license) has the list.

| Piece | What it is | Source | Result |
|---|---|---|---|
| Kernel 1.04e, 1.05e-0731, 1.05e-0918 | the menu, loaded from the SD card as `ezgb.dat` | [kernel/stock](kernel/stock/README.md): C, GBDK, FatFs | identical to stock |
| Stage1, FW4 and FW5-0918 | the bootloader, stored in the FPGA's block RAM | [stage1/decomp](stage1/decomp/README.md): C, GBDK | identical to stock |
| The updater's program, FW4 and FW5-0918 | the first 32 KB of an updater, the Game Boy program that writes the flash | [stage0/updater](stage0/updater/README.md): C | identical to stock |
| Slot B, FW4 and FW5-0918 | the rest of an updater, the FPGA configuration it writes | [stage0](stage0/README.md): Verilog, the PicoBlaze's two programs, stage1 | proven equivalent to the stock netlist |

The first three come out as the same bytes EZ Flash shipped, checked by
hash. Slot B does not: ISE places and routes the logic its own way, so the
bitstream built here has different bits from the stock one and is proven to
be the same circuit instead. An updater is its program followed
by slot B, so an updater built entirely from source does not have the
official file's hash. Its program does, and with the stock bitstream after
it the whole file does.

Both from-source firmwares have been flashed to carts with the updater
built from source, and run the kernels built from source.

FW4 and FW5 are the two firmware generations; a cart runs one or the other
([which is which](docs/kernel-versions.md)). EZ Flash released 1.04e with
FW4 and both 1.05e builds with FW5.

## Building

```sh
stage1/decomp/tools/build-sdcc29.sh    # once: SDCC 2.9.0 into tools/sdcc-2.9.0
make                                   # three kernels, two stage1s, two updater programs
make compare                           # that, then every result against stock.sha1
```

[stock.sha1](stock.sha1) lists the hash of each stock binary, and a build
fails if its result is not the one listed. This needs SDCC 2.9.0 (the
compiler EZ Flash used), a current SDCC, RGBDS, GNU make and Python 3.

The FPGA side needs Xilinx ISE 14.7 on a Linux machine and, for the proof,
yosys and the official updater to prove against:

```sh
make stage0-stock BUILD_HOST=<build host>            # both firmwares, proven
PROVE=0 make stage0-stock BUILD_HOST=<build host>    # built, not proven
```

[INSTALL.md](INSTALL.md) has the tools, the versions checked and the build
host setup.

## How it is put together

- **Kernel:** C compiled with SDCC 2.9.0 against GBDK 2.96a and FatFs
  R0.11a, with the edits EZ Flash made to both marked. One tree builds all
  three kernels; 1.05e-0731 is the reference the other two are written
  against ([kernel/stock](kernel/stock/README.md)). Each build also has an
  annotated disassembly that assembles to the stock kernel
  ([kernel/stock/disassembly](kernel/stock/disassembly/),
  [differences between the builds](docs/kernel-diffs.md)).
- **Stage1:** the bootloader that finds `ezgb.dat` on the card and starts
  it, in C for both firmwares ([stage1/decomp](stage1/decomp/README.md)),
  with a disassembly of each ([stage1/stock.md](stage1/stock.md)).
- **FPGA:** the bitstream is decoded to a netlist
  ([index](docs/fpga.md),
  [floorplan viewer](https://lukesau.github.io/ezgb/floorplan/)) and
  rewritten as readable Verilog, proven equivalent block by block and then
  as a whole ([stage0](stage0/README.md),
  [design](stage0/docs/design.md), [blocks](stage0/docs/blocks.md)). ISE
  builds a slot B image from that Verilog, which is proven against stock
  again ([stage0/ise](stage0/ise/README.md)).
- **PicoBlaze:** the soft CPU inside the FPGA that runs the SD card, the
  loader, the clock and the flash. Its two programs are annotated listings
  that assemble to the stock words
  ([picoblaze.md](stage0/docs/picoblaze.md)).
- **Updater:** a cut-down kernel that writes slot B to the configuration
  flash ([updater.md](stage0/docs/updater.md),
  [flash map](stage0/docs/flash-map.md)).
- **Hardware:** the [board](docs/hardware-board.md), the
  [registers](stage0/docs/design.md#registers-written-by-the-game-boy), the
  [boot and launch paths](docs/boot-and-launch.md), the
  [FW4 to FW5 changes](stage0/docs/firmware-diff.md) and
  [why the coin cell dies in a month](docs/battery-sram-swap.md).

Three pieces have no published source to match and are rebuilt from the
stock bytes: a few library routines in assembly, the Verilog, and the
PicoBlaze's programs ([INSTALL.md](INSTALL.md#what-is-not-from-found-source)).
Code that is other people's keeps its license
([THIRD-PARTY.md](THIRD-PARTY.md)).

## The mod

![The modded kernel's file browser in its light, dark and DV themes, the theme settings page, the hold-A options menu, and the firmware mod's boot screen](docs/banner.png)

A nicer menu with themes, fonts, save management and fast launch, plus an
optional firmware with a replacement bootloader. Since kernel 1.06 mod 1.0
it is built from source, on the 1.06 kernel source EZ Flash shared
([kernel/mod-1.06](kernel/mod-1.06/README.md)), and released as files:
an `ezgb.dat` to copy to the card and a firmware updater to run from it.
Nothing has to be patched. To build it or add a feature, start with
[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).

### Getting it

Download the
[latest release](https://github.com/lukesau/ezgb/releases/latest):

| File | |
|---|---|
| `ezgb-k1.06-mod-N.M.dat` | the kernel |
| `Update-fw6-mod-N.M.gb` | the firmware updater, optional |

Keep a copy of the `ezgb.dat` on your card, then copy the kernel
to the card root as `ezgb.dat`. The HELP tab shows `MOD N.M` when it's
running.

Nothing is flashed: the Jr loads `ezgb.dat` from the microSD card at every
power-on, so swapping kernels is swapping a file.

#### The firmware mod

Optional: FW6 built from this repository's Verilog, with a new bootloader
(a themed splash, fast launch, missing save files made at boot), the kernel
in color mode on a GBC or GBA, and SD error recovery. It is not an official
EZ Flash firmware. Unlike the kernel it is flashed, like an official
firmware update. An interrupted write nearly always falls back to the
cart's factory firmware, but in rare cases needs hardware tools to repair.
The release notes explain the risk.

#### Archive: the IPS patches

Before the 1.06 source the mod was a set of IPS patches on EZ Flash's
files: kernels 1.04e and 1.05e, and the FW4 and FW5 updaters. The last of
them is [mod-7.2](https://github.com/lukesau/ezgb/releases/tag/mod-7.2).
It is kept as an archive, gets no more updates, and is not what to install
now: kernel 1.06 mod runs on every firmware, FW4 and FW5 included, and
leaves out the features a firmware can't do. The
[patcher page](https://lukesau.github.io/ezgb/patcher/) still applies the
old patches in a browser; `kernel/tools/kernel-patch.py` or any IPS tool
also works ([docs/distribution.md](docs/distribution.md)).

### Features

Each links to a doc with the details.

**Look**

- [12px font](docs/font12.md): a proportional font with kerning, 10 rows a
  page, on every screen. `FONT:` on the SET tab.
- [Themes](docs/themes.md): light, dark, DV, four colors, or your own
  background, text and accent from a picker on the SET tab.
- [File icons and a readable highlight](docs/browser.md#icons-and-the-selection-bar): white on
  black instead of black on dark gray, which is hard to read on an original
  Game Boy without the contrast turned all the way up.
- [Clean ROM names](docs/browser.md#clean-names): `Tetris (World) (Rev 1).gb`
  shows as `Tetris`.
- [Closed boxes](docs/prompts.md) for the prompts and the START
  overlay, and [no streaks](docs/drawing-timing.md) in the text.

**Browser**

- [Sorted](docs/browser.md#sorting), folders first, with
  [clutter hidden](docs/browser.md#what-is-hidden): macOS junk, `.gba` and `.nds` files,
  saves, kernels, the settings file, names starting with `_`, and whatever
  the card's `.ezgbhide` lists.
- [Fast navigation](docs/browser.md#moving-around): the list wraps, shows `n/total`,
  and speeds up when UP or DOWN is held.
- [No lost button presses](docs/input.md): the pad is read every
  frame.
- [Hold A for options](docs/rom-menu.md): start, manage saves, star.
- [Text viewer](docs/text-viewer.md): A on a `.txt`, `.ini` or `.md` file
  opens it to read.
- [Stars and play counts](docs/stars.md): starred ROMs stay on top, and the
  list can sort by most played.

**Saves and clock**

- [Manage saves](docs/save-manager.md): back up, restore and delete a ROM's
  saves on the cart, with an optional
  [daily backup](docs/save-manager.md#daily-backup).
- [Safe with a dead battery](docs/prompts.md): records that faded in
  cart RAM are checked before use, so no garbage gets written to the card.
- [RTC backup](docs/ezgb-cfg.md): the clock is copied to the card and
  offered back when the coin cell lets it reset.

**Launching**

- [Fast launch](docs/fast-launch.md): boot straight into a ROM,
  [set up on the cart](docs/set-tab.md). Hold START at power-on
  for the browser.
- [Skip the boot ROM](docs/skip-boot-rom.md): a game starts without the
  console's boot animation playing a second time.
- [Faster loading on FW5](stage0/docs/firmware-diff.md) on every console,
  not just a GBC.
- [Super Game Boy support](docs/sgb-boot.md), after nitro2k01's SGB Enabler.
- Game Boy Player: kernel 1.06 mod 1.0 and firmware FW6 mod 1.0 boot and
  play games on a Player, with the Player's disc and with Game Boy
  Interface, as does FW6 with kernel 1.06e as EZ Flash released them
  (reported by a user in
  [issue 16](https://github.com/lukesau/ezgb/issues/16)).
- [Last ROM](docs/last-rom.md): START relaunches the last game, even after
  the battery dies.

## Repo layout

```
kernel/     The menu program
              stock/                           all three kernels from source, and their
                                               annotated disassembly
              1.04e/ 1.05e-0731/ 1.05e-0918/   disassembly, symbols and notes per build
              mod/                             the mod: C and asm sources, inject tooling
              stock-1.06/ mod-1.06/            EZ Flash's 1.06 source as received, and
                                               with this project's mod
              tools/                           build, port, inject and release scripts
stage1/     The bootloader
              decomp/                          EZ Flash's stage1 from source
              fw4/ fw5-0918/                   EZ Flash's stage1, disassembled
              src/ art/ font/ tools/           the mod's replacement
stage0/     The FPGA design
              fw4/ fw5-0918/                   per firmware: Verilog and block files, PicoBlaze
                                               listings, bitstream decode, pin and register maps
              ise/                             building slot B with ISE, and its proof
              updater/                         the updater from source
              sim/ netlist/ lib/ tools/ docs/  shared: simulation, analysis, tools, write-ups
docs/       Hardware notes, findings, the mod's feature write-ups
patches/    IPS patches of mod 7.2 for the older kernels and updaters, SameBoy stub
scripts/    Emulator, SD image and banner helpers
stock.sha1  The hash of every stock binary the build is checked against
```

EZ Flash's binaries (kernels, bitstreams, updaters) and third-party tools
are not tracked. The source build needs none of them; the mod and the
proofs read a dump the checkout supplies
([docs/DEVELOPMENT.md](docs/DEVELOPMENT.md#setting-up-a-checkout)).

## Credits

- **[EZ Flash](https://www.ezflash.cn/)**: made the cart, and shared the
  kernel 1.06 source with this project.
- **[daid/ezflashjr](https://github.com/daid/ezflashjr)** by Daid, with
  contributions from nitro2k01: the cart's register protocol
  (`doc/Protocol.md`), stage1 dumps, board survey, and archived official
  firmware. The SameBoy EZ Jr stub's game-launch path is built on its protocol
  doc, and several hardware docs here start from its findings.
- **[fishcu](https://github.com/fishcu)**: shared their own EZ-Flash Junior
  research notes, which caught stock FW5 stage1's `$7FD3` write (the reason
  the fast-load key works on CGB with stock firmware, and that the legacy
  kernel mod 5.5 had turned it off), the updater's `$7FC0` writes and
  stage1's cart type.
- **[davidesqalv](https://github.com/davidesqalv)**: his fork,
  [ezgb-dv](https://github.com/davidesqalv/ezgb-dv), had starred games, play
  count sorting, file names without extensions and a smaller status box
  first. The legacy kernel mod 7.1 brought those over, and the DV theme is
  an homage to his look: his icons and 12px font choice (Tamzen 6x12), black
  with lime and blue. The list navigation and the daily save backup are his
  code.
- **[davidmorom](https://github.com/davidmorom)**: reported that games
  froze on the first Game Boy Color CPU (`CPU CGB`) and then ran dozens of
  test ROMs and test firmware builds on his console, with photos of every
  result, in [issue 22](https://github.com/lukesau/ezgb/issues/22). I don't
  have that console, so the
  [bus timing write-up](stage0/docs/cpu-cgb-bus-timing.md) and both
  firmware fixes for it exist because of his patience.
- **[prjcombine](https://codeberg.org/prjunnamed/prjcombine)**: coolest
  project ever. I thought reverse engineering the FPGA bitstream would be a
  research project of its own, but they already did that research.
- **[omega-de-kernel](https://github.com/ezflash-team/omega-de-kernel)**: EZ
  Flash's published GBA kernel source, used to interpret the Jr's register
  design.
- **[SameBoy](https://github.com/LIJI32/SameBoy)**,
  **[mgbdis](https://github.com/mattcurrie/mgbdis)**,
  **[rgbds](https://github.com/gbdev/rgbds)** and pret's
  **[gb-asm-tools](https://github.com/pret/gb-asm-tools)**: emulation,
  disassembly, and assembly.

## License

AGPLv3, see [LICENSE](LICENSE). It covers this project's work: the notes,
the tooling, the mod, the readable Verilog. It does not relicense EZ
Flash's code: the FW4 and FW5 code is here as source written from their
binaries, the kernel 1.06 source is theirs under the
[Apache License 2.0](LICENSE-APACHE-2.0), and their binaries are not in the
repository. Other people's code keeps its
license; [THIRD-PARTY.md](THIRD-PARTY.md) lists it.

### Also under the Apache License 2.0

Two parts of this project's work are dual licensed: you may take them
under the AGPLv3 above or under the
[Apache License 2.0](LICENSE-APACHE-2.0), at your choice. They are the
parts EZ Flash could use in the software it ships, which the AGPLv3 would
not let it do.

- **The firmware mod, all of it** (the FW4, FW5, FW6 and FW7 mod firmware):
  everything this project runs in the FPGA's place of EZ Flash's.
  - our stage1, all of it: `stage1/src/`, the art in `stage1/art/`, the
    tools that build it (`stage1/tools/mkwordmark.py`, `mkicon.py`,
    `font8-pack.py`, `packbits.py`) and `stage1/build.sh`. That is the
    boot splash, fast launch from stage1, the save backup and the creation
    of a missing save, the clock restore, the Super Game Boy packets and
    the jump past the boot ROM
    ([stage1/docs/design.md](stage1/docs/design.md))
  - the three PicoBlaze patches: `stage0/sd-recover-fw5-0918.psm` (SD error
    recovery), `stage0/flash-read.psm` (reading the flash and the Device
    DNA) and `stage0/run-limit-fw6.psm` (the FW6 ROM load workaround)

  Not part of it: `stage1/font/font8.txt`, which is GBDK's 8px font and
  keeps GBDK's license; and the icon and the EZ-FLASH name the splash
  draws, which are EZ Flash's marks, to which neither license gives anyone
  else a right.
- **The kernel 1.06 mod, all of it**, in `kernel/mod-1.06`: every
  file there this project wrote, and its changes to EZ Flash's files,
  which are Apache already. [Its README](kernel/mod-1.06/README.md#license)
  names the three things in that folder that are someone else's and keep
  their license.

The rest of the repository is AGPLv3 only.
