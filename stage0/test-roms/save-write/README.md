# Save RAM write test

A second test ROM for [issue 22](https://github.com/lukesau/ezgb/issues/22).
The [page switch test](../page-switch/README.md) showed that on the
reporter's `CPU CGB` console about one save RAM write in 150,000 stores a
wrong byte, with or without ROM code involved. Three things stood out in
its lists of wrong bytes, and this ROM tests each of them:

- Writing a byte the value it already has never failed.
- A wrong byte was the new value with some of the old value's 1 bits left.
- 32 of 33 wrong bytes were at even addresses.

```bash
make            # savewrite.gb, needs rgbds and Python 3
make fault      # savewrite-fault.gb, built to fail
```

## What it does

It is an MBC5 game with 32 KB of save RAM. All of its loops run from work
RAM, in single speed, so it also runs on a Game Boy. Each test puts an old
value in one half of the save RAM, writes, and reads the whole half back.
Value `A` of a byte is its address's high byte rotated left, xor the low
byte. `B` is the complement.

| Test | Old value | Written |
|---|---|---|
| `B>A UP` | B | A, every address, upward (what the page switch test did) |
| `B>A DOWN` | B | A, every address, downward |
| `B>A EVEN` | B | A at even addresses only |
| `B>A ODD` | B | A at odd addresses only |
| `00>A UP` | 00 | A |
| `FF>A UP` | FF | A |
| `FF>00 UP` | FF | 00: every bit goes from 1 to 0 |
| `00>FF UP` | 00 | FF: every bit goes from 0 to 1 |
| `A>A UP` | A | A again |

`EVEN` and `ODD` count the wrong bytes at even and at odd addresses, up to
`FFFF`. The row being run has a `*`. The first 16 wrong bytes are kept.
Holding any button shows them, and the first is also at the bottom of the
main screen:

```
T ADDR OL EX RD NB
4 B048 D6 D6 FF 29
```

`T` is the test, counted from 1, then the address, the value before the
write, the value expected, the value read, and the byte at the neighbor
address (the lowest bit flipped) at that moment.

## What the results would mean

- `B>A EVEN` fails and `B>A ODD` does not: the write to the even address
  is what fails. No write went to an odd address in that test, so the
  lowest address line never moved.
- `B>A ODD` has errors in the `EVEN` column: writing an odd address
  changes its even neighbor, which that test never writes.
- `00>A UP` and `00>FF UP` clean while `FF>A UP` and `FF>00 UP` fail: bits
  fail to go from 1 to 0, which is a write that ends before the cell has
  the new value. Errors in `00>A UP` mean something puts 1 bits in that
  neither value had.
- `B>A DOWN` moves the errors to odd addresses: it is the second write of
  a pair that matters, not the address.

## Results

2026-12-27, version 1.0, from the reporter of issue 22 on the `CPU CGB`
console, 22 passes each.

| Test | `WE_HOLD=2` firmware, even / odd | `WE_SETUP=3` firmware, even / odd |
|---|---|---|
| `B>A UP` | 4 / 0 | 41 / 4A8 |
| `B>A DOWN` | 2 / 0 | D0 / C93 |
| `B>A EVEN` | 0 / 0 | 2D / 18 |
| `B>A ODD` | 0 / 1 | 3B3 / 4FC |
| `00>A UP` | 2 / 0 | A90 / 802 |
| `FF>A UP` | A / 0 | 9 / 298 |
| `FF>00 UP` | 0 / 0 | A7F / 94C |
| `00>FF UP` | 0 / 0 | 0 / 0 |
| `A>A UP` | 0 / 0 | 0 / 27 |

On the firmware he had, the wrong bytes are at even addresses whichever
way the loop runs, a wrong byte has each bit from either the old or the new
value (`AD` over `00` read `2D`, `07` over `FF` read `F7`), and the tests
that write one value everywhere never fail. `B>A EVEN` and `B>A ODD` have
too few errors to tell apart.

The `WE_SETUP=3` firmware, which starts the write 24 to 37 ns after the
address arrives and passes on two other consoles, is about a thousand
times worse on his. The page switch test on it: `RAM` 696 and 763 in 7
passes. So the theory behind that build is wrong, and the result says
something else: on this console the time in which the save RAM chip can
be written is short enough that 30 ns less of it breaks most writes. The
`WE_PULSE=6` build, which ends the write 73 to 85 ns after its start,
changed nothing, so that time is shorter than that. Writing `FF` over `00`
still never fails, writing `00` over `FF` fails most.

## Checked

In SameBoy, on its Game Boy and Game Boy Color models: it passes, and
`savewrite-fault.gb` counts one even and one odd byte in `B>A ODD` on each
run of it.

The font is GBDK's 8px font (`stage1/font/font8.txt`).
