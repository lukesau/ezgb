# Bank test

A test ROM for [issue 22](https://github.com/lukesau/ezgb/issues/22). The
[write timing test](../write-timing/README.md) found that on the first
Game Boy Color CPU (`CPU CGB`) address lines A12 and A14 change for about
25 ns after `/WR` falls, and delaying the save RAM write past that stopped
the wrong bytes in the save RAM. The game in the issue still froze. This
ROM looks at what the same change could do on a write to the cart's
registers: A12 reaches the chip that holds the game's ROM directly, and
the chip stays selected during such a write.

```bash
make            # banktest.gb, needs rgbds and Python 3
make fault      # banktest-fault.gb, built to fail
```

It needs no special firmware.

## What it does

It is an MBC5 game of 64 banks (1 MB). Bank n holds, at address a, the
byte `low(a) ^ (high(a) + n)`, so every byte says which bank and which
address it belongs to. For each bank in turn it

1. writes to the registers 8,192 times as fast as it can: `$FF` over a ROM
   byte that is `$00` and `$00` over one that is `$FF` (before `/WR` falls
   the cart drives the ROM byte at the address written, so all eight data
   lines change, one way and the other), with the RAM enable, a RAM bank
   and the ROM bank's bit 8 written as a game writes them;
2. selects the bank and compares all of it.

After the last bank it sums bank 0, where its own code is. The checks run
from work RAM, so they do not depend on the ROM they check.

| Column | The register writes run from | Speed |
|---|---|---|
| `R1`, `R2` | work RAM | single, double |
| `C1`, `C2` | ROM bank 0, as a game's do | single, double |

| Row | Counts, up to `FF` |
|---|---|
| `BANK` | banks whose first byte was another bank's |
| `DATA` | wrong bytes in a bank |
| `BANK 0` | passes where bank 0's sum had changed |

The first eight errors are kept and listed:

```
K C BK ADDR EX RD RD
D 1 05 5234 63 73 73
B 1 09 4000 49 4A 4A
```

`K` is the row (`B`, `D`, or `Z` for bank 0), `C` the column 1-4, then the
bank, the address, the byte expected, the byte read, and the byte read
again. Two equal wrong reads: the byte is stored wrong. A second read
that is right: a read error. For `B` the second read is after selecting
the bank again, and the byte read less `$40` is the bank that answered.
For `Z` the two reads are the sum found and `EX` the low byte of the sum
expected.

The last line has the pass, the column and the bank being run, so a
freeze shows where it was. A pass takes about a minute.

## Checked

In SameBoy the ROM runs with every count 0, and the build made to fail (a
wrong byte in bank 5, bank 9 holding bank 10's bytes, a changed byte in
bank 0) lists all three in every column.

The font is GBDK's 8px font (`stage1/font/font8.txt`).
