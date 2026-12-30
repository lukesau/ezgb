# Stack test

A test ROM for [issue 22](https://github.com/lukesau/ezgb/issues/22). The
game in the issue, a color patch of Wario Land, still froze on the first
Game Boy Color CPU (`CPU CGB`) after the [write timing](../write-timing/README.md),
page and [bank](../bank-test/README.md) tests all ran clean. A disassembly
of the original game shows what none of those tests do: the game keeps its
stack at `$AFA0-$AFFF` and its sprite table at `$AF00`, both in the cart's
save RAM, along with nearly all of its variables. Every call, return,
push, pop and interrupt is then a save RAM access between two fetches from
ROM, two bytes back to back, and one wrong byte is a jump to nowhere.

```bash
make            # stacktest.gb, needs rgbds and Python 3
make fault      # stacktest-fault.gb, built to fail
```

It needs no special firmware.

## What it does

It is an MBC1 game with 8 KB of save RAM, as the game is. With the stack
at `$B000` and the code in ROM it runs four tests, in single speed (`1X`)
and on a Game Boy Color in double speed (`2X`):

| Row | Test |
|---|---|
| `PUSH` | two words pushed and popped and compared, 32,768 times, each with new values |
| `CALL` | 16,384 calls into bank 1 the way the game makes them: the bank to come back to is read from save RAM and pushed, the bank register written, and after the call popped and written back. The routine pushes, counts in save RAM, calls again and returns |
| `INT` | the `PUSH` test with the timer interrupt every 116 cycles. The handler counts in save RAM and in high RAM, and the counts are compared |
| `DMA` | the sprite table copied from save RAM by DMA 16 times, the routine in high RAM called with the stack in save RAM, and the sprite memory compared |
| `CRASH` | jumps to nowhere: an unused byte of the ROM is `$FF`, which is a call to `$0038`, and that counts one against the test that was running and goes on with the next |

Each count stops at `FF`. The first eight errors are listed:

```
K C ADDR EXPD READ
P 1 AFFE 4138 4139
D 1 FE33 0065 0066
```

`K` is the row's first letter (`X` for a crash), `C` the column, then the
stack pointer (the sprite memory address for `D`, the test's number for
`X`), the value expected and the value read. For the count compared at
the end of `INT` the two are the high RAM count and the save RAM count.

The last line has the pass, the column and the test being run, so a
freeze shows where it was. A pass takes about 16 seconds.

## Checked

In SameBoy the ROM runs with every count 0, and the build made to fail (a
changed value on one turn of each loop, an extra count, a changed sprite
byte, a jump to `$0038`) lists each kind in both columns.

The font is GBDK's 8px font (`stage1/font/font8.txt`).
