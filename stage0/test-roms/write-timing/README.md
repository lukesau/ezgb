# Write timing test

A third test for [issue 22](https://github.com/lukesau/ezgb/issues/22).
The [save RAM write test](../save-write/README.md) showed that on the
reporter's `CPU CGB` console the time in which the save RAM chip can be
written is short. This one measures it: a firmware that times the
console's writes, and a ROM that makes the writes and shows the times.

```bash
make            # writetiming.gb, needs rgbds and Python 3
make fake       # writetiming-fake.gb, shows made-up numbers without the firmware
```

The firmware is FW7 with [wr_meas.v](../../fw7/wr_meas.v) added, and is
not a release:

```bash
WR_MEAS=1 stage0/tools/build-stage0.sh fw7 "To FW7 TIMING" Update-fw7-timing.gb
```

## What it measures

The firmware samples the console's `/WR`, address and data lines at
81.8 MHz and counts cycles of 12.2 ns, each time good to one cycle either
way. The FPGA has room for one timer, so a run of writes measures one
time, and the firmware keeps the smallest and the largest of it:

| Row | Time |
|---|---|
| `SU` | from the address's last change to `/WR` falling |
| `WL` | `/WR` low |
| `AH` | from `/WR` rising to the address's next change, 0 if it changed while `/WR` was low |
| `DS` | from `/WR` falling to the data's last change while `/WR` was low, 0 if it did not change |
| `DH` | from `/WR` rising to the data's next change |
| `AW N` | writes in a run whose address changed while `/WR` was low, up to `FF` |
| `AW MAX` | the longest time from that change to `/WR` rising |
| `WR N` | writes the firmware saw in a run, up to `FF`: the check that it sees them |

A run is the first half of the save RAM written twice, 16,384 writes that
each change their byte. The ROM does six runs, one per time, in each of
four ways, one column each: writes that change every byte in single speed
(`C1`) and double speed (`C2`), and writes of the value already there in
single (`S1`) and double speed (`S2`; six of its writes still change a
byte, the control writes among them). Version 1.0 had work RAM and cart
ROM columns instead (`R1` `R2` `C1` `C2`), which read the same. It repeats, and the numbers are over all passes. On a Game Boy the
double speed columns stay `--`. Without the firmware the last line says
`NO TIMING FIRMWARE`.

All numbers are hexadecimal. A time in ns is the number times 12.2.

The chip is written while `/WR` is low and the address is a save RAM
address, and it takes the data that is there when that ends. So the time
it has is `WL`, less whatever `AW MAX` cuts off the end, and the data has
to be there `DS` into it.

## Version 1.2

The FPGA has no room for more, so the firmware that goes with version 1.2
(the same `--wr-meas` build, later source) drops the times above, which
are known, and watches only the address during a write:

| Row | |
|---|---|
| `AW N` | writes in a run whose address changed while `/WR` was low, up to `FF` |
| `AL MAX` | the longest time from `/WR` falling to the last such change |
| `MK LO`, `MK HI` | the address lines that changed, one bit a line: A0-A7, A8-A15 |

The firmware can also change the save RAM write when the ROM asks
(`$A0` + n written to `$BFA2`, only in a game): 1 holds A0 to the chip
from before `/WR` fell until after it rose, 2 starts the write two to
three cycles late, 3 does both. After the measurement each pass writes
the whole save RAM twice under each of the four, in both speeds, every
write changing its byte, and reads it back. `ERRORS, FIX 0 TO 3` shows the
wrong bytes for each, four digits, 0 being the normal write.

## Checked

The firmware's module in simulation (Icarus Verilog) against writes with
known times: 122 ns setup, 244 ns low and 61 ns hold read back as `0A`,
`14` and `05`, and a write whose address leaves 30 ns before `/WR` rises
reads back as `AW` `02`. The ROM in SameBoy on both models, with
the made-up numbers of `make fake`.

## Results

2026-12-27, version 1.0, a Game Boy Advance SP with an FW5 cart, 10 passes. Work RAM and
cart ROM columns are the same, so one of each speed is shown:

| Row | Single speed | ns | Double speed | ns |
|---|---|---|---|---|
| `SU` | `1B`-`1F` | 330-378 | `0D`-`10` | 159-195 |
| `WL` | `1C`-`1F` | 342-378 | `0D`-`10` | 159-195 |
| `AH` | `12`-`15` | 220-256 | `09`-`0B` | 110-134 |
| `DS` | `00`-`02` | 0-24 | `00`-`02` | 0-24 |
| `DH` | `02`-`03` | 24-37 | `02`-`03` | 24-37 |
| `AW N` | `00` | | `00` | |
| `WR N` | `FF` | | `FF` | |

The three parts add up to the CPU cycle (954 ns, 477 ns in double speed).
The address never moves while `/WR` is low, and the data is there within
two clock cycles of `/WR` falling and stays two or three after it rises.

2026-12-28, version 1.0, davidmorom's two Game Boy Colors (issue 22), 5
passes each, single speed / double speed:

| Row | CPU CGB B (works) | CPU CGB (fails) |
|---|---|---|
| `SU` | `1B`-`1D` / `0C`-`0E` | `00`-`1D` / `00`-`0E` |
| `WL` | `1D`-`1E` / `0E`-`0F` | `1D`-`1E` / `0E`-`0F` |
| `AH` | `0A`-`15` / `05`-`0B` | `00`-`15` / `00`-`0B` |
| `DS` | `00`-`01` | `00`-`02` |
| `DH` | `02`-`03` | `02`-`03` |
| `AW N` | `00` | `FF` |
| `AW MAX` | `00` | `1D` / `0E` |

The `/WR` pulse and the data are the same on both. On the CPU CGB the
firmware sees an address line change at the moment `/WR` falls or just
after it (`SU MIN` 0, `AW MAX` the whole pulse), in at least 255 writes of a
run; on the CPU CGB B and the Advance SP, never. Which lines, and whether
they move or only glitch, this version cannot tell. One explanation to
test: with no `/RD` the FPGA drives the data bus until `/WR` falls, with
the byte now in the save RAM, so for a moment it and the console drive
against each other on every bit the write changes, and the disturbance
reaches the address lines. That would fit the errors only happening when a
byte changes. Version 1.1 tests it: its `S` columns write the value
already there.

2026-12-28, version 1.1, the same two consoles (6 and 5 passes). The CPU
CGB B shows `AW N` `00` in all four columns. The CPU CGB:

| Row | `C1` | `C2` | `S1` | `S2` |
|---|---|---|---|---|
| `SU` | `00`-`1D` | `00`-`0E` | `00`-`1D` | `00`-`0E` |
| `AH` | `00`-`15` | `00`-`0B` | `00`-`15` | `00`-`0B` |
| `AW N` | `FF` | `FF` | `3C` | `40` |
| `AW MAX` | `1D` | `0E` | `1D` | `0E` |

Writing the value already there takes the count from at least 255 (the
counter stops there) down to 60 and 64, out of 16,381 writes. So the two
sides driving the data bus against each other accounts for most of it, but
not all: about one same-value write in 270 still shows an address change
(only 6 writes of an `S` run change a byte). `DH MAX` `C4`/`E7` in the `S`
columns is on both consoles and is expected, the data does not change
after such a write.

2026-12-29, the same firmware with the data pads at 2 mA (`D_DRIVE=2`),
version 1.1 on the CPU CGB, 7 passes: `AW N` `FF` `FF` `3B` `43`, every
other row as before, and Wario Land crashes the same way. Halving the
cart's drive changes nothing, so the cart driving against the console is
not what matters. What the `S` columns show still stands: the address
changes go with the data lines switching at the start of a write.

2026-12-29, version 1.2 on the CPU CGB, 572 passes:

| Row | `C1` | `C2` | `S1` | `S2` |
|---|---|---|---|---|
| `AW N` | `FF` | `FF` | `18` | `1A` |
| `AL MAX` | `02` | `02` | `02` | `02` |
| `MK LO` | `00` | `00` | `00` | `00` |
| `MK HI` | `50` | `50` | `50` | `50` |

`ERRORS, FIX 0 TO 3`: `0020` `001D` `0000` `0000`.

Only A12 and A14 change, and only in the first two cycles (about 25 ns)
after `/WR` falls. Holding A0 does nothing (29 wrong bytes against 32 for
the normal write). Starting the write two to three cycles after `/WR`
fell gives no wrong byte in 572 passes, with or without the A0 hold: the
write then starts after the address lines have settled. A14 is part of
the save RAM's select, so while it is wrong the chip is deselected and
the write strobe is cut short at an address that may be wrong in A12.

This also explains the `WE_SETUP` test, which made things far worse. It
counted its delay from the select, not from `/WR`: the write started with
`/WR` as always, the A14 change dropped the select and with it the write
for three cycles, and the short first pulse was all the worse for it.

On the Advance SP the same firmware and ROM ran 619 passes with every row
`00` and no wrong byte under any of the four.

The control writes were first at `$E5Ax` in the echo RAM; on this console
the firmware never saw them. A build that took them at `$BFAx` in any mode
would not boot a kernel (an updater started as `ezgb.dat` brought the cart
back); the cause was not found. They are now taken only in a game.

The font is GBDK's 8px font (`stage1/font/font8.txt`).
