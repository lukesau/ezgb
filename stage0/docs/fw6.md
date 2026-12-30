# FW5-0918 against FW6

FW6 is the firmware EZ Flash released with kernel 1.06e. This page
describes the build of 2026-11-30, a bitstream (`gbc_top.bit`) EZ Flash
sent after the release of 2026-11-27 (`Update_FW6_20261127.gb`), with the
SD clock divider's sixth bit back. It came without an updater: FW6's
updater writes slot B only, like FW4's and FW5's, and its program is
FW5's with another label and a longer wait
([stage0/updater](../updater/README.md)), so the one built here from
source carries this build. The whole of its slice logic is
proven against readable Verilog ([stage0/fw6/](../fw6/README.md)), and
everything below is read from the design. What sits outside the slices,
the clock buffers and what feeds them, is read from the bitstream and not
part of that proof.

On 2026-11-30 it ran on an FW5 cart here four ways: as received, with our
stage1, with the two PicoBlaze patches as well, and built by ISE from the
readable Verilog. Each booted, listed the card, started games and kept
the clock. That is one cart and one afternoon, not a test of what the
sections below say.

> **Correction (2026-12-15).** Until this date the page listed the
> loader's slower write clock among the differences and gave it no effect,
> and the table below called the loader "the same". It is not: on a card
> with clusters of 32 KB or more FW6 loses two bytes of every other 32 KB
> of a ROM ([The ROM load](#the-rom-load)). The FW6 mod 1.0 release was
> built from this design and has the fault too.

> **Correction (2026-11-30).** From 2026-11-27 this page and `stage0/fw6`
> described the release of that day. The build of 2026-11-30 differs from
> it where [The build of 2026-11-27](#the-build-of-2026-11-27) says. What
> the page said of the SD clock divider (five bits, 767 kHz for
> identification), of the 4-bit data cycle count (FW4's), of the carry
> (wrong after COMPARE only) and of where stage1's block RAMs sit was true
> of that release and is not true of this build. An FW6 mod built from
> this tree before this date, by either route, is the release of
> 2026-11-27 with our stage1 and patches.

> **Correction (2026-11-27).** From 2026-11-24 this page and `stage0/fw6`
> described the build released that day (`Update_FW6_20261124.gb`), which
> EZ Flash rolled back two days later. The build of 2026-11-27 differs
> from it where [The build of 2026-11-24](#the-build-of-2026-11-24) says.
> What the page said of `rtc_init` (the clock chip reset only when its
> seconds read exactly `$80`), of the PicoBlaze's gated clock and of the
> SD clock divider (383.5 kHz for identification) was true of that build
> and is not true of this one. Anything built on the 11-24 files, the
> FW6 mod included, describes a firmware EZ Flash no longer ships.

> **Correction (2026-11-24).** Until the release this page described a
> test build of 2026-11-17 (`Update_FW6_11-17.gb`), and so did
> `stage0/fw6`. The release is another build and differs from it where
> [The test build](#the-test-build) says. What the page said of the game
> clock (no latch, nothing but a game's write loads it) was true of the
> test build and is not true of FW6 as released.

## In short

| | FW5-0918 | FW6 |
|---|---|---|
| The version byte (`$7FC0 = 4`) | `$05` | `$06` |
| SD identification clock | divider `$48`, 336 kHz | divider `$3F`, 383.5 kHz |
| The PicoBlaze's clock | stopped in a game unless `$7F37` bit 7 is set | runs always; `$7F37` bit 7 has no register |
| A game's clock (MBC3) | the PicoBlaze computes it from the clock chip | counters in the FPGA |
| Loading that clock | the kernel writes `$A018-$A01C`, the PicoBlaze takes it from there | the same write loads the counters directly, as a game's write does |
| The `$6000` latch | copies the clock for the game to read | the same; until a game's first latch it reads the clock live |
| The kernel reading that clock | not possible | `$A018-$A01C` read it, live |
| Stage1 | bit planes in eight block RAMs and a ninth of bytes | the same bytes, in nine block RAMs of 2 KB; past `$47FF` it reads `$FF` |
| A ROM load in runs of 64 sectors or more | complete | [two bytes lost](#the-rom-load) in every other 32 KB |
| SD controller, flash, license check | | the same but for the widths under [The SD controller](#the-sd-controller); the first program differs in two words |
| Timeouts and CRC handling of the SD controller | timeouts 0, a data CRC error never completes | the same: [sd-recovery.md](sd-recovery.md) applies to FW6 as it does to FW5 |
| The PicoBlaze's timer (ports `A0`, `A1`) | paces the debug bytes | gone: `A0` reads 0 |

Everything else is FW5-0918 placed and routed again: the Game Boy
registers and bus, the unlock sequence, the fast-load key, the RTC bridge
the kernel reads, the memory controller, the reset logic.

## The PicoBlaze's programs

The first program differs in two words:

| Word | FW5-0918 | FW6 | |
|---|---|---|---|
| `$035` | `JUMP game_clock` | `JUMP idle` | the PicoBlaze no longer computes a game's clock; the routine is still there, never run |
| `$120` | `LOAD s0, 48` | `LOAD s0, 3F` | the SD clock divider `sdc_init` sets for card identification. The clock is CLK2X / (2 x (divider + 1)), and FW6's divider keeps bits 5:0 of what is written ([sd_clock_divider.v](../fw6/sd_clock_divider.v)), all of `$3F`: 49.09 MHz / 128 = 383.5 kHz, where FW5's `$48` gives 336 kHz. The SD specification allows 400 kHz for identification |

`rtc_init` is FW5's: it resets the clock chip when the seconds register's
bit 7 (power was lost) is set.

The second program loses one instruction: the `CALL delay_huge` at
`$1BD`, in the MultiBoot check, and the code after it moves up a word.

## The game clock

FW5 runs a game's clock through the PicoBlaze both ways
([firmware-diff.md](firmware-diff.md#the-game-clock)). FW6 keeps it in
the FPGA ([mbc3_rtc.v](../fw6/mbc3_rtc.v)):

- a 26-bit counter of PicoBlaze clock cycles ticks the second when it
  reaches 49,090,908, which is where the 49.0909 MHz figure for CLK2X
  comes from in EZ Flash's design;
- seconds, minutes, hours and a nine-bit day count from it, with the
  MBC3's field widths and its behavior past the range: seconds 60 to 63
  count on and wrap without a carry;
- DH bit 6 stops the clock and bit 7 is the day carry.

The counters run on the PicoBlaze's clock, which FW6 never stops
([The clocks](#the-clocks)), so the time runs in the kernel and in any
game.

**Loading it.** A write to a clock register flips a toggle on `/WR`
([mbc3_clock.v](../fw6/mbc3_clock.v)). The toggle crosses to the
PicoBlaze clock through two flip-flops, and the change loads that
counter from the written value. A seconds write also clears the
one-second counter. Two writes flip the toggles: a game's, to clock
registers `$08-$0C` through `$A000-$BFFF`, and the kernel's, to
`$A018-$A01C` of its register window. So the kernel sets a game's clock
the way the 1.05e kernel always did, with no PicoBlaze in between. Only
the bits the MBC3 has are kept: six of seconds and minutes, five of
hours, and bits 0, 6 and 7 of DH. A DL write loads the day's bit 8 as
well, from the DH value last written; a DH write loads bit 8, the halt
bit and the carry and leaves the low eight bits alone.

**Reading it.** A game that writes `$00` and then `$01` to `$6000-$7FFF`
gets a copy of the five registers, and reads the copy from then on. Until
its first latch after a console reset it reads the counters as they are.
The kernel reads them at `$A018-$A01C`, always as they are.

Nothing loads the counters from the clock chip. They start at zero when
the FPGA is configured, and the time a game sees is what the kernel
wrote before launching it plus what has run since.

The PicoBlaze's five command bits that told it of a game's write in FW5
are now the toggles. The routine that read them is the one `$035` no
longer jumps to.

## Stage1

FW5 stores stage1's first 16 KB as eight block RAMs of one bit each and
the next 2 KB as bytes in a ninth, and registers the address bits that
pick between them. FW6 stores it as bytes, 2 KB to a block RAM, nine in
address order (`X3Y29 X3Y21 X19Y25 X3Y5 X19Y21 X3Y9 X19Y29 X3Y17 X3Y25`),
all enabled together, and registers the byte that A14-A11 pick
([gb_bus.v](../fw6/gb_bus.v)). The contents are FW5-0918's stage1 with
`$FF` after its last byte, and a read past `$47FF` gives `$FF` where
FW5 gives `$00`.

## The clocks

Read from the clock buffers in the bitstream:

| Clock | FW5-0918 | FW6 |
|---|---|---|
| PicoBlaze | CLK2X through a buffer that passes it in kernel mode, and in a game only while `$7F37` bit 7 is set | CLK2X, always |
| SD controller's register side | CLK2X through a buffer that passes it in kernel mode | the same net as the PicoBlaze's, always |
| The loader's write to memory (16 registers of `sd_mem_path`) | the DCM's CLKFX (x10/3, 81.8 MHz) while the loader is busy | CLK2X (49.09 MHz) while the loader is busy; the buffer's select is the busy flag registered on the falling edge ([gb_bus.v](../fw6/gb_bus.v)) |
| Memory controller | CLKFX | CLKFX |

`$7F37` bit 7 was the kernel's way to keep the PicoBlaze running in a
game with a clock. FW6 has no register behind it
([gb_regs.v](../fw6/gb_regs.v)): the write does nothing, and the
PicoBlaze runs in every game.

## The ROM load

The loader copies a ROM in runs, each a fresh read into DMA address 0 with
the destination ORed on top. The length of a run comes from the load
command (`+$1F8`, in sectors), and stage1 and the kernels as EZ Flash wrote
them give the card's cluster size. With clusters of 32 KB, what cards of 4
to 32 GB are normally formatted with, a run is 64 sectors.

Two things happen after the last word of a run is taken from the FIFO:

- the sequencer writes its four bytes, 16 cycles of the loader's write
  clock;
- the filler's address steps to the next word, `$8000`, three CLK2X cycles
  after the write starts. Its bits 22:15 are the memory page, which is not
  latched with the word: the page controller sees it change, and shifts
  the new page into the 74HC595 in about 15 CLKFX cycles.

In FW5 both run on CLKFX (81.8 MHz) and the last byte is written about
210 ns after the start, the page changing at about 240. In FW6 the sequencer runs
on CLK2X (49.09 MHz): the last two bytes are written from about 225 to
345 ns, after or across the page change. They land 32 KB further on, where the next run
writes over them, and their own place keeps what the memory held. A run
into an odd 32 KB has the page bit set by its destination already, so
nothing changes there and nothing is lost.

So bytes `$7FFE` and `$7FFF` of banks 1, 5, 9, 13 and so on are never
written. The times are worked out from the design with no delays; the
third byte of the word is close to the edge, so a cart may lose one byte
where another loses two.

Simulated from the two stock bitstreams (2026-12-15,
`stage0/sim/gb_sdload.vh`), loading 192 KB:

| Run | FW5-0918 | FW6 |
|---|---|---|
| 8 sectors (4 KB clusters) | complete | complete |
| 32 sectors | complete | complete |
| 64 sectors (32 KB clusters) | complete | 6 bytes lost: `$7FFE` and `$7FFF` of banks 1, 5 and 9 |

This fits the games reported in
[issue 18](https://github.com/lukesau/ezgb/issues/18). Space Invaders
(Game Boy Color) and Tiny Toon Adventures: Babs' Big Break keep each bank's
number in its last byte, and the last byte of bank 1 of the Wario
Land DX hack is the `RET` that ends a routine. Ninja Gaiden Shadow DX has
data in the lost bytes, but what reads it has not been looked at.

Confirmed on a cart (2026-12-15), with one card of 32 KB clusters. On FW5
mod 2.1 the games ran with the 1.06 mod 1.1 kernel. On FW6 mod 1.0 with the
same kernel Space Invaders gave a white screen and Wario Land DX crashed,
and with the kernel that has the limit below they worked.

A firmware updater is loaded the same way. Started on FW6 from a card with
32 KB clusters by a kernel without the limit, it loses whatever it keeps at
those positions. EZ Flash's updaters have data there: two bytes of the image
they write in the FW6 one of 2026-11-27 and in the FW5 ones. The FW6 mod 1.0
and 1.1 updaters have none and load whole.

The build of 2026-11-24 wrote on CLKFX, as FW5 does: the fault came with
the build of 2026-11-27.

**The fix.** The page has to stay until the word is written. The word and its
address bits 14:2 are latched when the write starts (`adr_q`, `dat_q` in
[sd_mem_path.v](../fw5-0918/sd_mem_path.v)); bits 22:15 go to the page register
as they are, and the filler steps the address three CLK2X cycles later, with
thirteen still to go. The sequencer has a flag for the end of the write,
`done`, and the page register's 16 flip-flops share one clock enable. In the
FW6 mod that enable waits for the flag while a load runs
([psram_ctrl.v](../fw6/psram_ctrl.v), `PAGE_HOLD`):

```verilog
wire page_ce = ld ? sd_done : kernel_b3_lo | !n_save | !mem_ce9_n | u4_win;
```

where stock has

```verilog
wire page_ce = kernel_b3_lo | !n_save | ld | !mem_ce9_n | u4_win;
```

There is time for it: the next word of a page comes after a block's CRC, the
gap between blocks and eight clocks of data. Simulated (2026-12-15) on the
stock netlist with this one gate added, 192 KB loads in runs of 8, 32, 64
and 128 sectors are complete. With the gap between blocks down to 2 clocks,
in runs of 128 sectors, which change page in the middle of a run:

| | Stock | With the hold |
|---|---|---|
| The page switches after the last byte's write | 16 to 24 ns, inside a word | 156 ns at least |
| The next byte's write after the switch | 16 to 24 ns | 656 ns at least |
| Bytes lost of 192 KB | 12 | 0 |

These are from the design with no delays. The finished FW6 mod 1.1 bitstream,
simulated the same way, gives the same margins and loses nothing, also after
an SD error. On a cart (2026-12-15), with a card of 32 KB
clusters and the 1.06 mod 1.1 kernel, which has no limit, two test ROMs that
check every byte of themselves loaded whole. They did again on 2026-12-16 with
FW6 mod 1.2, which has the same logic and gives its version, and the 1.06 mod
1.3 kernel, which then has no limit either.
`stage0/tools/build-stage0.sh fw6` builds it, and proves the result equal to stock's netlist with that one
enable gated and nothing else changed (`--page-hold` in `mkise.py` and
`prove-ise.py`).

EZ Flash's fix came with FW7, released on 2026-12-30, and goes about it
another way ([fw7.md](fw7.md#the-rom-load)).

**The ways around it.** A run of 32 sectors never reaches the end of a page.

- The 1.06 mod kernel from 1.2 on (`Check_game_save_FAT`,
  `kernel/mod-1.06/source/Bank_fun.c`) asks for the cluster size or 32,
  whichever is less, so a game started from it loads whole on FW6 as EZ Flash
  released it. From 1.3 on it does so only on an FW6 that gives no mod
  version ([psram-map.md](../../docs/psram-map.md#marks-from-stage1)):
  EZ Flash's, FW6 mod 1.0, and 1.1, which has the fix but doesn't say so.
  An FW6 mod after 1.1 gives its version and gets whole clusters, and so do
  FW4 and FW5. On FW4, whose loader always pauses after a run, about 20 ms,
  the limit would double the pauses with 32 KB clusters.
- What stage1 loads is not covered by that. The kernel file still loses
  those bytes on a firmware with the fault: the English mod kernel has
  nothing there, the Chinese one has two bytes in each of banks 25 and 29,
  and the mod 7.1 and 7.2 kernels have two in bank 5. A game that FW6 mod
  1.0's stage1 fast launches loses them too.
- [run-limit-fw6.psm](../run-limit-fw6.psm) puts the same limit in the
  PicoBlaze's load routine (`cmd_load_rom`), for every load. It is for
  `build-stage1-updater.sh fw6`, which patches EZ Flash's bitstream and can't
  change its logic. A build with it, two test ROMs that check every byte of
  themselves and the 1.06 mod 1.1 kernel, which has no limit, loaded whole
  from a card of 32 KB clusters on a cart (2026-12-15). The FW6 mod release
  does not have it.

## The SD controller

The registers are narrower than FW5's
([sd_controller_wb.v](../fw6/sd_controller_wb.v),
[sd_cmd_master.v](../fw6/sd_cmd_master.v)):

| | FW4, FW5 | FW6 |
|---|---|---|
| Clock divider | 8 bits | 6 bits |
| Command timeout and its watchdog | 16 bits | 8 bits |

The program writes 0 to the timeout and no divider above `$3F`, so
neither width changes anything it does.

The data lines are FW5-0918's module as it is
([sd_data_serial.v](../fw5-0918/sd_data_serial.v)).

## The PicoBlaze's timer

FW5-0918 has a timer on ports `A0` and `A1` that paces the program's
debug bytes: `dbg_putc` waits while `A0` bit 2 is set. FW6 has no timer.
`OUTPUT A1` does nothing and `INPUT A0` reads 0, so `dbg_putc` returns at
once in its ten call sites. The delay routines are loops and do not use
it.

## The PicoBlaze's carry on COMPARE and TEST

In FW4 and FW5 an arithmetic instruction loads the carry flag with its
carry. FW6's carry chain reads that carry in its select
([picoblaze.v](../fw6/picoblaze.v)): when it is set the flag is set, and
when it is clear the flag takes the terms below it. For ADD, ADDCY, SUB
and SUBCY that is 0, the same result. For COMPARE it is the shift
carry, which is bit 7 of the first operand, or bit 0 when bit 3 of the
instruction word is set. So `COMPARE sX, kk` sets the carry when
sX < kk, and also when that bit of sX is 1.

The two programs test the carry after a COMPARE in three places, all
loops that count `s4` up to a constant with bit 3 set, so the extra term
is bit 0 of `s4`:

| Where | Loop | Effect |
|---|---|---|
| bank 1 `$0B3`, bank 2 `$1AE` | clear the scratchpad while `s4 < $3E` | none: `$3E` is even |
| bank 2 `$09E` | keep the license record's bytes while `s4 < $3F` | one more byte is kept, at scratchpad `$3F` |

Scratchpad `$3F` is `license_b`: the first program writes 0 or 1 there
to tell the second what to do, and the license scan leaves its second
verdict there (`$F2` for a pass). `flash_read_record` runs once for each
of the 42 records, so in FW6 each call leaves the record's byte 33 in
`$3F`. Traced through both programs (2026-11-27), that has no effect on a
cart whose records are good:

- when every record's checksum is right, the scan ends by storing its
  verdict in `$3F`, over the stray byte;
- when one is wrong, the scan publishes nothing and the stray byte of the
  last record stays. The ROM load also needs `license_a` (`$3E`) to be
  `$F1`, which only a clean scan stores, so the load is refused as in
  FW5. It would pass where FW5 refuses only on a cart whose last record
  has `$F2` at byte 33, after a clean scan and then a failed one without
  a power cycle between them.

Both carts dumped here have 42 good records, with `$16` and `$5C` in
that byte. This follows from the logic and the listings and is not
tested.

**TEST.** A TEST loads the carry with the parity of its result. In this
build an odd parity sets the flag, and an even one does not clear it: the
flag then takes the same shift carry, bit 7 of the first operand, or
bit 0 when bit 3 of the instruction word is set. The programs test the
carry after a TEST in four routines. Three come out as in FW5 (the DNA
read, the SPI read and the I2C bit read). The fourth is `i2c_read_ack`
(bank 1 `$2D2`, `TEST s5, 01`), whose callers return on carry: it reads a
NACK that is not there when bit 6 of the byte just written is 1. So
`rtc_write` returns before `i2c_stop` after a data byte with bit 6 set,
which is a seconds or minutes value of 40 to 59 or a year of 40 to 79.
The byte is already written by then, and the next transaction opens with
a start condition on a bus left without a stop. On the cart, the clock
set to 13:41 read back right after a power cycle (2026-11-30).

The carry select has come out three ways in the FW6 builds read here:
wrong after TEST in the test build, after COMPARE in the two releases,
and after both in this one. That is what a synthesis tool's choice looks
like and not a change in the source, and it has to be read again from
each new build.

## The other differences

None of these changes what the cart does:

| Where | What |
|---|---|
| Save page in game mode | page bits 4 and 5 take RAM bank register bits 6 and 5, where FW5 takes 5 and 6. The register's bits 7:4 are always written as one value ([psram_ctrl.v](../fw6/psram_ctrl.v)) |
| The loader's busy flag | one register and a copy half a clock later for the write clock's buffer, where FW5 keeps two copies |
| PicoBlaze `port_id` | bit 3 has a second register, which the input mux reads |
| PicoBlaze OUTPUT `A5-A9` | no registers behind them ([picoblaze_ports.v](../fw6/picoblaze_ports.v)) |
| PicoBlaze INPUT `A5-A9` | the value to load, with 0 in the bits FW6 does not keep |

## The build of 2026-11-27

`Update_FW6_20261127.gb` is the release, and what a cart updated with EZ
Flash's package runs. Read the same way (its export is `fpga/fw6`), it
differs from the build above in this:

| | 2026-11-27 | 2026-11-30 |
|---|---|---|
| SD clock divider | 5 bits: `$3F` divides as `$1F`, 767 kHz for identification, over the SD specification's 400 kHz | 6 bits: 383.5 kHz |
| 4-bit data cycle count | FW4's, `((blksize \| 4) << 1) + 2` | FW5's, `(blksize << 1) + 2`; equal for 512-byte blocks |
| The carry after TEST | the parity, as in FW4 and FW5 | [as above](#the-picoblazes-carry-on-compare-and-test) |
| The second `port_id` register | bit 1 | bit 3 |
| Stage1's block RAMs | `X3Y17 X3Y1 X3Y25 X3Y13 X3Y21 X3Y5 X3Y29 X3Y9 X19Y17` | other places, the same bytes |
| The PicoBlaze's programs | `X19Y29` and `X19Y25` | `X19Y1` and `X19Y5`, the same words |
| Flip-flops | 2,306 | 2,310 |

The command timeout's eight bits, the clocks, the game clock, the
programs and the carry on COMPARE are the same in both.

## The build of 2026-11-24

`Update_FW6_20261124.gb` was the first release, withdrawn by EZ Flash on
2026-11-26 for "a small bug" they did not name. Read the same way (its
export is kept as `fpga/fw6-1124`), it differs from the release of
2026-11-27 in this:

| | 2026-11-24 | 2026-11-27 |
|---|---|---|
| First PicoBlaze program, `$339` | `LOAD s0, 00`: `rtc_init` reset the clock chip only when its seconds read exactly `$80` | `AND sD, 80`, as FW5: whenever bit 7 is set |
| PicoBlaze and SD register clocks | gated as in FW5 (kernel mode, or `$7F37` bit 7) | never gated |
| The game clock in a game without `$7F37` bit 7 | stopped, with the PicoBlaze's clock | runs |
| A DL write | left the day's bit 8 alone | loads it from the last DH value |
| SD clock divider | 8 bits: `$3F`, 383.5 kHz | 5 bits: `$1F`, 767 kHz |
| SD command timeout | 16 bits | 8 bits |
| 4-bit data cycle count | FW5's | FW4's |
| PicoBlaze timer | FW5's | none |
| The loader's write clock | CLKFX | CLK2X |
| Stage1's block RAMs | `X3Y17 X3Y1 X3Y25 X3Y9 X3Y21 X3Y13 X3Y29 X3Y5 X19Y17` | three in other places, the same bytes |
| Updater program | FW5's with `ver:6` | 59 reads of `$A000` before `FlashPoll` starts polling |
| Flip-flops | 2,378 | 2,306 |

The second PicoBlaze program, the game clock's latch, the kernel's read
and write of the clock at `$A018-$A01C`, the version byte and the carry
on COMPARE are the same in both.

## The test build

`Update_FW6_11-17.gb` was a build EZ Flash sent a week before the
first release. It has that release's updater program and the same second
PicoBlaze program. Read from its bitstream the same way, it differs from
the release of 2026-11-24 in this:

| | Test build | Release of 2026-11-24 |
|---|---|---|
| Loading the game clock | only a game's write; the kernel's write at `$A018-$A01C` reached no counter | either write |
| The `$6000` latch | none: a game read the counters live | as above |
| The kernel reading the game clock | `$A018-$A01C` read 0 | they read the counters |
| First PicoBlaze program | `$120` only | `$035`, `$120`, `$339` |
| Stage1 | FW5's bit planes | bytes |
| PicoBlaze carry | TEST with even parity took the arithmetic carry (always 0 then) | COMPARE, as above |
| Clock load registers | all eight bits of each | the MBC3's bits |

> **Correction (2026-11-23).** This page, firmware-diff.md and the
> comments in both `mbc3_clock.v` files used to give the kernel's write
> addresses as `$A010-$A014`. The decode takes A4 and A3, so they are
> `$A018-$A01C`, as the kernel source has them. Nothing was built on the
> wrong addresses.

## How it was compared

FW6 packs its logic into other LUTs than FW5, so FW5's block files do not
carry to it block by block. It is proven with the whole design at once,
matched at the registers: [stage0/fw6/README.md](../fw6/README.md).
