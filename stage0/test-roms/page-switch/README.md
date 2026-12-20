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
where it was. The test repeats, and the line near the bottom has the number
of passes and `ALL OK` or `FAILED`.

The `RAM` row between the two tables counts errors with no ROM code
involved: each half of the save RAM is read back from work RAM right after
it is written from work RAM, before the ROM bank's code runs. An error
there has nothing to do with the page.

The first 16 wrong bytes are kept. Holding any button shows them, and the
first is also on the last line of the main screen:

```
KS BK ADDR EX READS
C1 11 B048 29 FFFFFF
```

`K` is the check (`R`, `W`, `C`, or `A` and `B` for the two `RAM` checks),
`S` the speed, then the bank, the address and the byte expected. The three
reads are the byte as the check read it, read again from work RAM, and
read again from ROM code. Three equal wrong bytes were stored wrong. A
wrong byte that reads right afterward was a read error.

Bank `01` with the first half of the save RAM and bank `03` with the
second share a page with it, so nothing changes there. `FE` is counted in
banks `01` and `03`: with the page left at the save RAM's, a fetch from any
other test bank lands in one of those two, on an instruction that counts.

## Checked

In SameBoy, on its Game Boy and Game Boy Color models: it passes, and
`pagetest-fault.gb` fails as built, one column in each of four banks, with
the wrong bytes in the list. Version 1.0 also passed started from the 1.06
mod 1.3 kernel and from 1.06e.

## Results

2026-12-18, version 1.0, from the reporter of issue 22, one Jr on FW6 mod
1.2 and one card: the `CPU CGB B` console passed 57 times. The `CPU CGB`
console failed, and passed with another flash cart. In 58 passes `RD` and
`FE` stayed at zero in every row, `WR` had 0 to 4 and `CO` 0 to 5 per row,
no more in double speed than in single speed, and the first wrong byte was
`FF` for `29` at `B048`, a value neither pattern has there. That is not what
the page theory predicts: it expects `RD` and `FE` errors, and more of them
in double speed. About one byte in a million is wrong on that console
whatever the page does. Version 1.1 adds the `RAM` row and the list of
wrong bytes to find out whether those are bad writes or bad reads.

> **Correction, 2026-12-19.** The page theory at the top of this file is
> wrong for this console, and so were the next two. Version 1.1 on FW6 mod
> 1.2 (10 passes): `RAM` 3 and 2, every wrong byte stored wrong (three
> equal reads), in checks `B`, `C` and `W` only. A test firmware that ends
> the save RAM write strobe early (`WE_PULSE=6`, 29 passes, `RAM` 23 and
> 15) and one that holds the data past the end of the write (`WE_HOLD=2`,
> 45 passes, `RAM` 15 and 20) changed nothing, so it is neither data that
> is gone at the end of the write nor data that arrives late. What the
> lists do show: a write of the value a byte already has (check `A`) never
> fails, a wrong byte is the new value with some of the old value's 1 bits
> left, and 32 of 33 wrong bytes are at even addresses. The
> [save RAM write test](../save-write/README.md) follows those up.

The font is GBDK's 8px font (`stage1/font/font8.txt`).
