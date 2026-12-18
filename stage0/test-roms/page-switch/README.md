# Page switch test

A test ROM for [issue 22](https://github.com/lukesau/ezgb/issues/22): a
game that freezes on a Game Boy Color with the first CPU revision
(`CPU CGB`) and runs on later ones.

The Jr keeps a game's ROM and its save RAM in two memory chips that share
their upper address lines, the memory page, which the FPGA sends to a
74HC595. An access to the other chip than the last one sends a new page,
which takes about 140 ns, and the chip's strobes do not wait for it
([psram_ctrl.v](../../fw5-0918/psram_ctrl.v)). A game that runs from a high
ROM bank and uses the save RAM as work RAM changes the page on almost
every access, and in double speed the time for it is half. That this is
what fails on that console is a theory. This ROM tests it.

```bash
make            # pagetest.gb, needs rgbds and Python 3
make fault      # pagetest-fault.gb, built to fail
```

## What it does

It is an MBC5 game with 32 KB of save RAM, as the game in the issue is. The
same loops are in ROM banks `01`, `03`, `05`, `09`, `11` and `1F` and, as a
reference, in work RAM, where no instruction fetch touches the cart and the
page stays where it is. Each bank is run against both halves of the save
RAM, in single speed and, on a Game Boy Color, in double speed.

| Column | Counts |
|---|---|
| `RD` | bytes written from work RAM that read back wrong from the ROM bank's code: a read right after the page changed |
| `WR` | bytes written from the ROM bank's code that read back wrong from work RAM: a write right after the page changed |
| `FE` | instructions after a save RAM access that came from another bank: a ROM read right after the page changed back |
| `CO` | bytes of the other half of the save RAM that a write from the ROM bank's code changed |

A count stops at `FFF`. The row being run has a `*`, so a freeze shows
where it was. The test repeats, and the line at the bottom has the number
of passes and `ALL OK` or `FAILED`. Under it is the first wrong byte:
which column (`R`, `W` or `C`), the speed, the bank, the address, and what
was read against what was expected. A read that fails in `RD` is read
again from work RAM for that line, so a byte that shows as right there was
stored right and read wrong.

Bank `01` with the first half of the save RAM and bank `03` with the
second share a page with it, so nothing changes there. `FE` is counted in
banks `01` and `03`: with the page left at the save RAM's, a fetch from any
other test bank lands in one of those two, on an instruction that counts.

## Checked

In SameBoy, on its Game Boy and Game Boy Color models: it passes started
as a cartridge, and started from the 1.06 mod 1.3 kernel and from 1.06e.
`pagetest-fault.gb` fails as built, one column in each of four banks. It
has not been run on a cart, and whether it fails where the game does is
what it is for finding out.

The font is GBDK's 8px font (`stage1/font/font8.txt`).
