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
four ways, one column each: from work RAM in single speed (`R1`) and
double speed (`R2`), and from cart ROM in single (`C1`) and double speed
(`C2`). It repeats, and the numbers are over all passes. On a Game Boy the
double speed columns stay `--`. Without the firmware the last line says
`NO TIMING FIRMWARE`.

All numbers are hexadecimal. A time in ns is the number times 12.2.

The chip is written while `/WR` is low and the address is a save RAM
address, and it takes the data that is there when that ends. So the time
it has is `WL`, less whatever `AW MAX` cuts off the end, and the data has
to be there `DS` into it.

## Checked

The firmware's module in simulation (Icarus Verilog) against writes with
known times: 122 ns setup, 244 ns low and 61 ns hold read back as `0A`,
`14` and `05`, and a write whose address leaves 30 ns before `/WR` rises
reads back as `AW` `02`. The ROM in SameBoy on both models, with
the made-up numbers of `make fake`.

## Results

2026-12-27, a Game Boy Advance SP with an FW5 cart, 10 passes. Work RAM and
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

The control writes were first at `$E5Ax` in the echo RAM; on this console
the firmware never saw them. A build that took them at `$BFAx` in any mode
would not boot a kernel (an updater started as `ezgb.dat` brought the cart
back); the cause was not found. They are now taken only in a game.

The font is GBDK's 8px font (`stage1/font/font8.txt`).
