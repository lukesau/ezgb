# MBC1 test

A test ROM for [issue 22](https://github.com/lukesau/ezgb/issues/22). The
[stack test](../stack-test/README.md) ran clean on the first Game Boy
Color CPU (`CPU CGB`), and the reporter found that the unpatched games run
there without a crash: only the color patches freeze. His patched Wario
Land shows what the patch adds that no earlier test does:

- it keeps the MBC1 header and grows from 512 KB to 1 MB;
- it switches to double speed at boot;
- it reaches its new banks by writing 1 to the upper bank register
  (`ld [$4100], a`) right before a `call $4000`, from `rst $00` and from
  bank 0, and writes 0 after the call;
- its stack and variables are still in the cart's save RAM.

```bash
make            # mbc1test.gb, needs rgbds and Python 3
make fault      # mbc1test-fault.gb, built to fail
```

It needs no special firmware.

## What it does

It is an MBC1 game of 1 MB with 8 KB of save RAM. Every bank from 1 to
`$3F` has the same routine at `$4000` and its number at `$4080` (MBC1 has
no bank `$20`: that is bank `$21`). The routine pushes and pops eight
pairs of words and compares them, counts in save RAM, calls bank 0, and
gives back its bank's number twice: from its code and from the byte it
reads. With the stack at `$B000` there are three tests, and two more with
the stack in work RAM, in single speed
(`1X`) and on a Game Boy Color in double speed (`2X`):

| Row | Test |
|---|---|
| `READ` | 8,192 turns with no call at all: the upper register is set to 1 and the bank's number read four times in a row, then set to 0 and read four times again (since 1.2) |
| `BANK` | 4,096 calls, every bank in turn: the low bank register and then the upper one are written, the routine called, and both put back |
| `HI` | 8,192 calls the way the game's `rst $00` makes them: the low bank stays 3, the upper register is set to 1 for the call and to 0 after it. Bank `$23` has to answer, and bank 3 has to be there again afterwards |
| `INT` | 4,096 of the `HI` calls with the timer interrupt every 116 cycles. The handler counts in save RAM and in high RAM, and the counts are compared |
| `PLAIN` | the `HI` test with the stack in work RAM and a short routine that reads its bank's number and comes back: between the upper bank write and the read nothing is written to the cart (since 1.1) |
| `CRASH` | jumps to nowhere: an unused byte of the ROM is `$FF`, which is a call to `$0038`, and that counts one against the test that was running and goes on with the next |

Each count stops at `FF`. The first eight errors are listed:

```
K C ADDR EXPD READ
B 1 0139 0039 003A
H 2 0623 0003 0023
```

`K` is the row's first letter (`X` for a crash) and `C` the column. The
low byte of `ADDR` is the bank and the high byte says what was wrong:

| | |
|---|---|
| `01` | the routine that ran was another bank's |
| `02` | the byte read in the bank was another bank's |
| `03` | a push and pop in the bank did not match |
| `04` | the registers kept on the stack came back wrong |
| `05` | the count kept in save RAM is off (for `INT`: high RAM count and save RAM count) |
| `06` | with the upper register 0 again, the byte read was not bank 3's |
| `07` | `READ`, upper register 1: `EXPD` and `READ` are the four reads in order, which should all be `23` |
| `08` | `READ`, upper register 0 again: the four reads, which should all be `03` |

Then the value expected and the value read. For a crash `ADDR` is the
test's number.

The last line has the pass, the column and the test being run, so a
freeze shows where it was. A pass takes about 13 seconds.

## Checked

In SameBoy the ROM runs with every count 0, and the build made to fail (a
changed bank number on one turn of each loop, an extra count, a jump to
`$0038`) lists each kind in both columns. On an FW5 cart with FW7 it
runs with every count 0 (2026-12-30).

The font is GBDK's 8px font (`stage1/font/font8.txt`).

## Result on the CPU CGB

2026-12-30, the reporter's `CPU CGB` console, the firmware with the late
save RAM write, 40 passes:

| Row | `1X` | `2X` |
|---|---|---|
| `BANK` | `84` | `32` |
| `HI` | `FF` | `FF` |
| `INT` | `FF` | `FF` |
| `CRASH` | `73` | `74` |

It froze now and then. The eight errors listed are all of one kind: with
the upper register 1 and the low bank 3, bank `$21` answered where `$23`
should, both as the routine that ran and as the byte read. The same build
of the game with an MBC5 header (korxo's v1.2) runs on that console, and so
does Super Mario Land 2 DX. So what fails there is the MBC1 upper bank
write, in single speed as well. Why is not known yet.

Version 1.1 adds the `WRAM` and `PLAIN` rows to tell which writes are
involved. The errors listed do not fit a wrong bank register alone: bank
3 was there again each time the upper register went back to 0, so the low
bank bits were still 3. If `PLAIN` fails, the upper bank write is enough.
If only `HI` and `INT` fail, it takes writes to the save RAM between the
bank write and the read, and `WRAM` says whether the count is enough or it
takes the stack.

2026-12-30, version 1.1, the same console and firmware, 10 passes:

| Row | `1X` | `2X` |
|---|---|---|
| `BANK` | `00` | `00` |
| `HI` | `FF` | `FF` |
| `INT` | `FF` | `FF` |
| `WRAM` | `FF` | `FF` |
| `PLAIN` | `FF` | `FF` |
| `CRASH` | `0A` | `0A` |

The eight errors listed are all `H 2 0623 0003 0001`: with the upper
register 0 again, bank 1 answered where bank 3 should, and the call before
it had bank `$23` right. `PLAIN` fails, so the save RAM has no part in it:
the upper bank write alone is enough. `BANK`, which writes the low
register before every upper one, is clean this time.

Put next to the first result (bank `$21` for `$23` during the call, bank 3
right afterwards), the wrong bit is the same one both times, bit 1 of the
bank, and it is wrong in one of the two states of the upper register and
right in the other. The low bank register is written once per test and
nothing in the logic lets a `$4000-$5FFF` write change it, so this does not
look like the register. Bit 1 of the bank is bit 0 of the memory page, the
last bit sent to the 74HC595.

In simulation (the FW7 mod netlist, no delays) the `PLAIN` sequence reads
the right bank every time: both speeds with the times measured on this
console, the address leaving 0 to 230 ns after `/WR` rises in 7 ns steps,
13 clock phases, with and without A12 and A14 wrong for 25 ns after `/WR`
falls, 28,392 reads. So it is not a fault of the logic on a clean bus.

Version 1.2 has the `READ` row, run first so its errors are the ones
listed, and drops `WRAM`, which said nothing `PLAIN` did not. A line like
`R 1 0723 2123 2323` is a first read from bank `$21` and three from `$23`:
the page was not there yet for the first access. Four equal wrong reads
mean the wrong page stays. In SameBoy every count is 0, and the build made
to fail lists that line.

2026-12-30, version 1.2, the same console and firmware, 15 passes of a run
that froze often before it got that far:

| Row | `1X` | `2X` |
|---|---|---|
| `READ` | `FF` | `FF` |
| `BANK` | `0E` | `0F` |
| `HI` | `00` | `00` |
| `INT` | `00` | `00` |
| `PLAIN` | `00` | `FF` |
| `CRASH` | `38` | `3C` |

The list: `B 2 0204 0004 0044`, crashes in tests 1, 2 and 3, then
`P 2 0123 0023 0001`, `P 2 0223 0023 0034`, `P 2 0323 0000 009A`,
`P 2 0123 0023 0001`. No `R` line: the first pass of `READ` was clean in
both speeds, and its count filled up later, after the list was full. With
116 crashes in 150 runs of a test most runs ended early, which is why `HI`
and `INT` count nothing this time.

Two of the listed reads are not another bank's number at all: `44` for
`04` and `34` for `23`. So what comes back wrong on this console is not
always a whole bank. The three results differ too much from each other to
say more, and the question 1.2 was built for is not answered.

## The MBC5 control

`make` also builds `mbc5control.gb`: the same test with an MBC5 header.
Where the MBC1 build writes 1 and 0 to the upper bank register, it writes
the whole bank number, `$23` and 3, to the one bank register at `$2100`;
everything else is the same code at the same addresses. It is there to
tell whether what fails on the `CPU CGB` is the MBC1 mode or this pattern
of reads. In SameBoy every count is 0.
On an FW5 cart with the FW7 mod, version 1.2 and the control both run with
every count 0 on our consoles (2026-12-30), a Game Boy Color with a late
board among them.

2026-12-30, the control on the `CPU CGB`, the same firmware, 20 passes:
`READ`, `BANK`, `HI`, `INT` and `PLAIN` all `00` in both speeds, `CRASH`
`12` and `12`, every crash listed in test 1 (`BANK`), about one per run of
it.

So the wrong banks need the MBC1 mode: the same reads from the same
addresses are right when one register takes the whole bank number. The
crashes do not: `BANK` crashed about once per run in the MBC1 build too
(`0A` and `0A` in 10 passes of version 1.1). In the control `BANK` is the
only test that still writes to `$4000-$5FFF` in its loop (the RAM bank,
always 0), and it keeps its stack in save RAM. Every failure seen so far
has a write to `$4000-$5FFF` shortly before it.

One guess was that such a write sets the MBC1 mode bit by accident. In
simulation the mode bit set gives bank 3 where `$23` should be, which is
not what the console shows (`$21`), so that is not it.

## The register test

`make` also builds `regtest.gb` (`make fault`: `regtest-fault.gb`), an MBC1
game from the same source. It asks which write disturbs which register.
The four registers are set to known values (save RAM on, low bank 3, upper
bank 0, mode 0), one kind of write is made 16 times, and then the others
are looked at. 256 turns a row, in both speeds, with the stack in work
RAM:

| Row | The 16 writes |
|---|---|
| `W0000` | `$0A` to `$0000`, the value the RAM enable has |
| `W2100` | 3 to `$2100`, the value the low bank has |
| `W4100` | 0 to `$4100`, the value the upper bank has |
| `W41 T` | 1 and 0 to `$4100`, eight times |
| `WA900` | save RAM bytes at `$A900`, each write changing its byte |

The list has the row's letter (`0` `2` `4` `T` `A`), the column, and in
`ADDR` what was found wrong and the turn:

| | |
|---|---|
| `01` | the save RAM no longer reads back `5A`: it was turned off, or the byte changed |
| `02` | the low bank is no longer 3: `READ` is the bank that answered |
| `03` | with the upper register at 1 the bank is not `$23`: `READ` is the bank that answered (`03` would be the mode bit set, or the upper write not taken) |

After an error the registers are set again, so one disturbance counts
once. A pass takes about two seconds. In SameBoy every count is 0, and the
build made to fail (the save RAM turned off on one turn of each row) lists
`01` in every row.

On an FW5 cart with the FW7 mod it runs with every count 0 on our consoles
(2026-12-30).

2026-12-30, the `CPU CGB`, the same firmware, 10 passes: every row `FF` in
both speeds, `CRASH` `00`. The list is eight turns in a row of row `2` in
double speed, `033D` down to `0336`, all `EXPD 0023 READ 00AF`: with the
upper register at 1 the byte read at `$4080` was `AF`. The first pass was
clean up to there.

`AF` is not a bank number, and no bank of this ROM has `AF` at that place,
so this is not another bank of the game answering. It came back the same on
eight turns, and before each of them all four registers had been written
again. So whatever is wrong is not in the four MBC1 registers: writing them
does not put it right. What is left is the cart's other state, or the game
itself in the cart's memory no longer being what was loaded. That would
also fit the earlier results: a wrong byte that stays wrong until the game
is loaded again, a crash at the same point of every pass, and wrong values
that are no bank's number.

## The ROM check

`make` also builds `romcheck.gb` (`make fault`: `romcheck-fault.gb`), an
MBC1 game from the same source. It asks whether the game in the cart's
memory is still what was loaded. Each pass, in both speeds:

| Row | |
|---|---|
| `READ` | the `READ` test of the MBC1 test: the upper bank written `$2000` times, four reads after each write |
| `ROM` | every bank from 1 to `$3F` selected and all `$4000` bytes compared with what the source puts there |
| `BANK 0` | bank 0 summed and compared with the first sum taken (listed as `Z`, the sums in `EXPD` and `READ`) |

Only the `ROM` and `BANK 0` rows are listed, and at most two bytes of a
bank each run, so the eight lines can show more than one bank (version 1.1;
in 1.0 the `READ` errors came first and filled the list).

A `V` line is one wrong byte: `ADDR` its address, `EXPD` the bank and the
value expected, `READ` two more reads of it. A byte that reads the same
wrong value both times is stored wrong. The banks all hold the same bytes
but for their number, so a whole bank that is wrong lists the bank number
bytes (`4047`, `4069`, `4080`) and another bank's number.

A pass takes about 25 seconds. In SameBoy every count is 0, and the build
made to fail lists a `V` line.

2026-12-30, version 1.0 on the `CPU CGB`, the same firmware, 7 passes:
`READ` `FF` and `FF`, `ROM` `FF` and `FF`, `BANK 0` `07` and `10`, `CRASH`
`00`. The list is eight `READ` lines, all in double speed and all with the
upper bank 1: the four reads at `$4080` were `AE AE AE AE` (once `AE FF AE
AE`) where `23` belongs. No `V` line fit in the list, so which bytes are
wrong, and whether they stay wrong, is not answered. That is what 1.1 is
for.

What it does show:

- The `ROM` row fails, so what the banks give is not what was loaded, in
  some bank and at some time.
- The first eight errors of the whole run are in double speed. The normal
  speed column runs first, so its first run of both rows was clean. The
  register test and the MBC1 test 1.2 began the same way. Once it starts,
  the normal speed column fails too.
- With the upper bank 0 again the reads were right on those turns: bank 3
  answers, bank `$23` does not.
- The wrong value was `AF` in the register test and `AE` here, the same
  place in two ROMs that have the same bytes there.
- `BANK 0` counts more errors than the test makes runs of that row. That is
  not explained.

2026-12-31, version 1.1 on the `CPU CGB`, the same firmware. It froze in
the second pass: `READ` `FF` and `FF`, `ROM` `93` and `93`, `BANK 0` and
`CRASH` `00`.

| Col | Bank | Address | Loaded | Read twice |
|---|---|---|---|---|
| 2X | `04` | `6803` | `FF` | `BF BF` |
| 2X | `04` | `6806` | `FF` | `EF EF` |
| 2X | `23` | `4000` | `C5` | `FF FF` |
| 2X | `23` | `4001` | `D5` | `FF FF` |
| 2X | `24` | `6813` | `FF` | `7F 7F` |
| 2X | `24` | `6816` | `FF` | `BF BF` |
| 1X | `04` | `6803` | `FF` | `BF BF` |
| 1X | `04` | `6806` | `FF` | `EF EF` |

So the game in U9 is changed while it runs:

- The bytes are stored wrong. Each reads the same wrong value twice, and
  the two in bank 4 read the same again a pass later in the other speed.
- They are not bank number bytes, so this is not another bank answering.
- The first run of the `ROM` row, in normal speed, was clean: what was
  loaded was right. The damage came between that run and the first run in
  double speed. Between them are the change to double speed and the `READ`
  test in double speed.
- A run of the row finds about 50 to 70 wrong bytes of the 1 MB.
- Both kinds of change are there: one bit cleared in a byte of fill, and
  code bytes that became `FF`.
- `4000` and `4001` of bank `$23` are the first two instructions of that
  bank's routine. This ROM never calls it.

How U9 gets written is not known. The chip's write enable is shared with
U4 (`mem_we_n`), and the logic only lowers it for a save RAM access.

This would account for the earlier results: a byte that stays wrong until
the game is loaded again, values that are no bank's number, crashes at the
same place each pass, and a freeze.

## The cause test

`make` also builds `causetest.gb` (`make fault`: `causetest-fault.gb`), an
MBC1 game from the same source. It asks which activity changes the game in
the cart's memory. Each row does one thing `$1000` times and then runs the
ROM check. A byte found wrong is remembered (up to 255 of them), so a row
counts only the bytes that went wrong since the check before it. Once 255
are remembered the rows after that count old ones again, so the rows that
are known to do damage come last (version 1.1):

| Row | Before the check |
|---|---|
| `W0100` | `$0A` written to `$0100`, the value the RAM enable has |
| `W21 T` | `$13` and 3 written to `$2100`: the page changes, through the low bank |
| `W6100` | 0 written to `$6100`, the value the mode has |
| `RAM` | a high RAM write, a push and pop in work RAM and a save RAM write |
| `W4100` | 0 written to `$4100`, the value the upper bank has: no page change |
| `W41 T` | 1 and 0 written to `$4100`: the page changes, through the upper bank |

Between rows the test writes `$4100`, `$2100` and `$0000` once each and
draws the screen. The check itself reads every bank.

The list is as in the ROM check, with the row's letter first (`0` `2` `6`
`R` `4` `T`). A change of bank 0's sum is a line with `ADDR 0000`. There is
no `CRASH` row: a crash is an `X` line if the list has room.

A pass takes about three minutes. In SameBoy every count is 0, and the
build made to fail (nine wrong bytes that appear in the third row) counts
9 there once and nowhere after.

Version 1.0 had the rows `IDLE` (nothing), `W2100` (3 to `$2100`, no
change), `W4100` (1 and 0 to `$4100`), `HRAM`, `WRAM` and `SAVE`, `$4000`
times each.

2026-12-31, version 1.0 on the `CPU CGB`, the same firmware, one pass:

| Row | 1X | 2X |
|---|---|---|
| `IDLE` | 00 | 00 |
| `W2100` | 00 | 00 |
| `W4100` | 00 | FF |
| `HRAM` | 00 | FF |
| `WRAM` | 00 | FF |
| `SAVE` | 00 | FF |

All eight lines are from `W4100` in double speed:

| Bank | Address | Loaded | Read twice |
|---|---|---|---|
| `03` | `4000` | `C5` | `FF FF` |
| `03` | `4001` | `D5` | `3B 3B` |
| `10` | `4000` | `C5` | `E5 E5` |
| `10` | `400D` | `20` | `60 60` |
| `23` | `402D` | `23` | `22 22` |
| `23` | `4067` | `23` | `22 22` |
| `30` | `5C1F` | `FF` | `FE FE` |
| `30` | `5C8E` | `FF` | `7F 7F` |

- Writing 1 and 0 to `$4100` in double speed changes the game in U9, in
  many banks, more than 255 bytes of it. The same writes in normal speed
  change nothing.
- The change to double speed, the check itself, and writes of an unchanged
  value to `$2100` in either speed change nothing.
- The three rows after `W4100` say nothing: the 255 remembered bytes were
  used up, so they count the old ones again.
- Not answered: whether it is the write to `$4000-$5FFF` or the page
  change that follows it. In 1.0 the `$2100` writes did not change the
  page and the `$4100` writes did. 1.1 has both ways round.

2026-12-31, version 1.1 on the `CPU CGB`, the same firmware, two runs. The
first froze in the last row of the `2X` column; the second finished a pass.
Normal speed was `00` in every row both times.

| Row, `2X` | First run | Second run |
|---|---|---|
| `W0100` | 00 | 00 |
| `W21 T` | 00 | 00 |
| `W6100` | 32 | FF |
| `RAM` | 00 | C3 |
| `W4100` | 00 | FF |
| `W41 T` | froze | FF |

The lines, all in double speed (the first three are the first run):

| Row | Bank | Address | Loaded | Read twice |
|---|---|---|---|---|
| `6` | `01` | `6031` | `FF` | `DF DF` |
| `6` | `03` | `400D` | `20` | `A0 A0` |
| `6` | `03` | `4036` | `FF` | `EF EF` |
| `6` | `01` | `6031` | `FF` | `DF DF` |
| `6` | `02` | `60B6` | `FF` | `EF EF` |
| `6` | `02` | `60D8` | `FF` | `FD FD` |
| `6` | `03` | `6001` | `FF` | `3B 3B` |
| `6` | `03` | `6002` | `FF` | `BF BF` |
| `R` | `03` | `6117` | `FF` | `A1 A1` |
| `R` | `03` | `6118` | `FF` | `98 98` |
| `4` | `01` | `403D` | `EF` | `FF FF` |

- The page change is not the cause: `W21 T` changes the page as often as
  `W41 T` and nothing went wrong, twice.
- A write to `$6100` of the value the register already has does the
  damage, in double speed only. Nothing in the cart changes on such a
  write, so it is the write cycle itself.
- In the second run the rows after `W6100` say nothing (the 255 remembered
  bytes were used up). In the first run they do: `RAM` and `W4100` (the
  unchanged value) were clean.
- Most of the wrong bytes are near the address written: `60xx` and `61xx`
  for the `$6100` writes here, `40xx` for the `$4100` writes of 1.0. Bank 3
  was selected; banks 1 and 2 differ from it in one address bit each.
- `01:6031` went wrong in both runs with the same value.

So U9 takes a short write at about the address of the Game Boy's write.
The write enable is one pin for U4 and U9 (`mem_we_n`), made from A15, A14,
A13 and `/WR` with no clock; U9's select (`mem_ce9_n`) is A15. On this
console in double speed the address lines seem to move while `/WR` is still
low, so that the two overlap for a moment. Which lines, and in which order,
is not known: `$6100` (A13 high) did it alone, `$4100` (A13 low) did not
in one run, yet in 1.0 `$4100` writes of 1 and 0 did.

## The firmware test

`WE_SEL=3` with the FW7 mod's `WE_DELAY` (`psram_ctrl.v`,
`WE_SEL=3 stage0/tools/build-stage0.sh fw7`): in a game the write enable
opens only once the address has been a U4 access for two to three cycles
of the 81.8 MHz clock, about 24 to 37 ns. A match shorter than that cannot
open it, whichever lines make it.

In simulation (the netlists, no delays), a write to `$6100` or `$4100` at
double speed whose address becomes `$A100` for a while before `/WR` rises,
13 clock phases each:

| The address is `$A100` for | The mod as it was | With `WE_SEL=3` |
|---|---|---|
| 2 to 20 ns | the write enable opens, 13 of 13 | never |
| 26 ns | 13 of 13 | 3 of 13 |
| 32 ns | 13 of 13 | 7 or 8 of 13 |
| 38 ns and more | 13 of 13 | 13 of 13 |

Save RAM writes with the console's times, both speeds, with and without
A12 and A14 wrong for 25 ns after `/WR` falls: 104 of 104 read back right
in both builds.

Not run on a cart yet, and not proven to be the cause: the simulation shows
the gate does what it says, not that this is how U9 was written.

2026-12-31, the `WE_SEL=3` build on the `CPU CGB`, cause test 1.1, one
pass: no change. Normal speed `00` in every row; double speed `W0100` `00`,
`W21 T` `00`, `W6100` `FF`, and the rows after it full. `03:6001` read `3B`
and `03:6002` read `BF`, the values they had with the firmware before; bank
0's sum changed too.

So a short match of the save RAM address is not how U9 is written, or the
match lasts longer than 37 ns. The build works on our cart, saves too.

Things in the lines so far that a cause has to explain:

- writes to `$4000-$7FFF` do it, writes to `$0000-$3FFF` do not;
- double speed only;
- the wrong bytes are near the address written, and some are the same
  value run after run (`03:6001` `3B` three times, `03:4001` `3B` once);
- the values are not the byte written (`00`) and not a few bits cleared:
  `D5` became `3B`, `C5` became `E5`, `F5` and `FF`.

### Cause test 1.2

The rows now ask about the write itself, and each row's count is the wrong
bytes of its check over those of the check before, so a row is right even
when the 255 remembered bytes are used up (they are only for the list):

| Row | Before the check |
|---|---|
| `W4100` | 0 written to `$4100`, the value the upper bank has |
| `W61 OF` | 0 written to `$6100` with the save RAM off (`$00` at `$0000`) |
| `W6100` | 0 written to `$6100`, the save RAM on |
| `W61 FE` | `$FE` written to `$6100` |
| `W6000` | 0 written to `$6000` |
| `R6100` | `$6100` read, nothing written |

With the save RAM off the logic cannot lower the write enable for a Game
Boy write at all, so `W61 OF` says whether the write enable is the way in.
`W61 FE` says whether the byte written matters, `W6000` whether the wrong
bytes follow the address, `R6100` whether it takes a write. Letters in the
list: `4` `O` `6` `F` `0` `R`.


Result on the `CPU CGB` (2026-12-31, one pass, the firmware with the steady
address wait):

| Row | 1X | 2X |
|---|---|---|
| `W4100` | 00 | FF |
| `W61 OF` | 00 | 0A |
| `W6100` | 00 | FF |
| `W61 FE` | 00 | 00 |
| `W6000` | 00 | 00 |
| `R6100` | 00 | 00 |

The eight lines are all from `W4100` in double speed: `02:4001` `D5` read
`F5`, `02:400D` `20` read `A8`, `03:4000` `C5` read `CD`, `03:4001` `D5`
read `19`, `10:42BD` `FF` read `BF`, `10:43FF` `FF` read `7F`, `1C:5685`
`FF` read `EF`, `1C:5687` `FF` read `FD`.

What it says:

- The save RAM being on matters a great deal but is not the whole of it:
  with it off the same 8192 writes changed 10 bytes, with it on 255 or
  more. The write enable cannot open for a Game Boy write with the save
  RAM off, so some of the damage does not come through it.
- The byte written matters: `$00` to `$6100` does it, `$FE` does not. Both
  leave the mode bit as it was, so the logic is in the same state after
  either. What differs is the data bus during the write.
- `$6000` does not do it and `$6100` does. Either address bit 8 matters, or
  the byte on the bus just before the write does: `ld [$6000], a` ends in
  `$60` and `ld [$6100], a` in `$61`.
- Reads alone do nothing.

In the firmware the memory data pins are driven only while the write
enable is low (their tristate is `mem_we_n`), so the data bus reaches the
memory chips by no other way that is in the logic.

### Cause test 1.3

Save RAM on in every row, the mode bit left at 0:

| Row | Before the check |
|---|---|
| `W61 00` | `$00` written to `$6100`, the known case |
| `W61 F0` | `$F0` written to `$6100` |
| `W61 0E` | `$0E` written to `$6100` |
| `HL6100` | `$00` to `$6100` with `ld [hl], a` |
| `HL6000` | `$00` to `$6000` with `ld [hl], a` |
| `W4000` | `$00` written to `$4000` |

`W61 F0` and `W61 0E` say which half of the byte has to be low. With
`ld [hl], a` the byte on the bus before the write is the opcode (`$77`) at
both addresses, so `HL6100` and `HL6000` tell address bit 8 from the last
byte read. `W4000` asks the same of the `$4000` range. Letters in the
list: `0` `F` `E` `H` `L` `4`.

Result on the `CPU CGB` (2026-12-31, one pass):

| Row | 1X | 2X |
|---|---|---|
| `W61 00` | 00 | FF |
| `W61 F0` | 00 | 00 |
| `W61 0E` | 00 | 00 |
| `HL6100` | 00 | 00 |
| `HL6000` | 00 | FF |
| `W4000` | 00 | 00 |

Lines from `W61 00`: `01:6031` `FF` read `DF` (the third run with this
byte and this value), `03:4004` `A8` read `A9`, `03:4011` `20` read `60`,
and `03:61BD`, `03:61BE` `FF` read `FB` (listed again under `F`, `E` and
`H` because the 255 remembered bytes were used up; those rows count 0).

What it says:

- Only `$00` does it. `$F0` and `$0E` do not, so it is not one half of the
  byte.
- It is not address bit 8 alone and not the last byte read alone. With
  `ld [nn], a`, `$6100` and `$4100` do it and `$6000` and `$4000` do not.
  With `ld [hl], a` it is the other way around: `$6000` does it and `$6100`
  does not, with the same code and the same bytes on the bus before.

Every case so far, with the read before the write (in ROM bank 0) and the
bytes on the data bus:

| Read before | Byte read | Write | Byte written | Result |
|---|---|---|---|---|
| `$0B61`, `$0B64` | `$61` | `$6100` | `$00` | damage |
| `$0B60`, `$0B63` | `$41` | `$4100` | `$00` | damage |
| `$0B96`, `$0B97` | `$77` | `$6000` | `$00` | damage |
| `$0B96`, `$0B97` | `$77` | `$6100` | `$00` | none |
| `$0B92`, `$0B95` | `$60` | `$6000` | `$00` | none |
| `$0B52`, `$0B55` | `$40` | `$4000` | `$00` | none |
| `$0B71`, `$0B74` | `$61` | `$6100` | `$F0` | none |
| `$0B81`, `$0B84` | `$61` | `$6100` | `$0E` | none |
| `$0B83`, `$0B86` | `$61` | `$6100` | `$FE` | none |

No single line of the address or the data separates the two groups. A
cause that depends on the whole pattern of lines changing at once is an
electrical one on the console side of the cart (lines disturbing each
other as they switch), seen by the cart as a short wrong address or
select. Not shown yet.

## The measurement (meastest.gb)

More rows of the cause test would add cases without showing what the cart
sees. This ROM needs a firmware that looks: FW7 with the two earlier
changes and `stage0/fw7/rom_meas.v` (`ROM_MEAS=1 WE_SEL=3` to
`stage0/tools/build-stage0.sh`), which watches one signal at a time while
the console's `/WR` is low in a write to `$0000-$7FFF` and counts the
writes in which it was true. The signals are the 16 address lines and the
8 data lines at either level, and the logic of the memory pins: U4
selected, the write enable low, U9 not selected. A flip-flop's
asynchronous set catches the signal, so a pulse of a nanosecond or two
counts; the other modes count only the first two to three cycles of the
81.8 MHz clock after `/WR` fell, only the time after those, or only a
signal seen at two clock edges in a row (12 to 24 ns or longer).

The ROM runs eight patterns, 128 writes for each signal: the loops of
cause test 1.3 at the same places in the ROM, and the two of 1.2 that 1.3
left out (at new places, so these two are not known to behave as they did):

| | Pattern | On the CPU CGB |
|---|---|---|
| `A` | `$00` to `$6100`, `ld [nn], a` | damage |
| `B` | `$00` to `$4100`, `ld [nn], a` (new place) | damage in 1.2 |
| `C` | `$00` to `$6000`, `ld [hl], a` | damage |
| `D` | `$00` to `$6100`, `ld [hl], a` | none |
| `E` | `$00` to `$6000`, `ld [nn], a` (new place) | none in 1.2 |
| `F` | `$00` to `$4000`, `ld [nn], a` | none |
| `G` | `$F0` to `$6100` | none |
| `H` | `$0E` to `$6100` | none |

Then one pass of three rows like the cause test's, `RUN 1` to `RUN 3`,
each running `A`, `B` and `C` 8192 times and then the ROM check. The three
are the same test.

> **Correction (2027-01-01).** Version 1.0 of the ROM and the first build
> of the firmware (label `To FW7 MEAS2`) had three rows `FIX 2`, `FIX 1`
> and `FIX 0`, with two changes to the chip selects that the ROM switched
> on for a game: U4 selected only once the address had been a save RAM
> access for two to three clock cycles, and U9 kept selected until A15 had
> been high that long. With that firmware the menu crashed now and then on
> an SD card read, on two carts here (one of them on an external 3.3 V
> supply, so not the cell) and on the CPU CGB console, though the changes
> were off in the menu. Cause not found: clock margins and size were those
> of builds that run, and the one difference in the menu is that the
> select pins were built from other logic. The firmware now only listens
> (label `To FW7 MEAS3`, `psram_ctrl.v` as in the build without the
> measurement), and ROM 1.1 has the three plain rows. The Game Boy Advance
> result below is from the first build.

After the pass the ROM stops, and a button shows the next of four screens:

1. the three rows and the wrong bytes listed;
2. double speed, a row a pattern (`*` marks the damaging ones): for each
   address line A15 to A0, how often it was seen at the level it does not
   have in the address written, at any time and then after the first two
   to three cycles. One digit a line: `0` never, `1` in 1 to 8 of the 128
   writes, up to `F` for 113 or more;
3. double speed: the same for D7 to D0 against the byte written, then six
   counts in full (`80` is every write): `U4` U4 selected, `UL` the same
   for 12 to 24 ns or longer, `WE` the write enable low, `W9` the write
   enable low with U9 selected, `X9` U9 not selected, `XL` the same for 12
   to 24 ns or longer;
4. single speed: the address lines and the six counts.

`make fake` builds the ROM with made-up counts to check the screens in an
emulator. Without the firmware the ROM says so and the three rows are the
same test three times.

In simulation of the built firmware (`stage0/sim/gb_meas.vh`) every signal
and mode counts as described: a 3 ns wrong level on a line counts in the
modes for any time and for the first cycles, and not in the late and the
long ones; 40 ns counts in the long one. A wrong address of `$A100` for
5 ns in a write to `$6100` selects U4 and drops U9's select in every
write, and does not open the write enable. Save RAM writes are right, 104
of 104 in single and double speed and with the CPU CGB's address change.
In SameBoy
the ROM shows its four screens with the made-up counts, and without the
firmware says so.

### On a Game Boy Advance (2027-01-01)

The reference for a console without the fault. The three rows are `00` at
both speeds. No address line is seen at the wrong level in any pattern, at
any time or late, at either speed, and the six counts are `00` everywhere:
U4 is never selected, the write enable never opens and U9 never loses its
select during these writes.

The data lines are the one place with counts. Late they are all `0`. At
any time:

| Pattern | Byte written | D7..D0 |
|---|---|---|
| `A` to `E` | `$00` | `FFFFFFFF` |
| `F` | `$00` | `FF000F0F` |
| `G` | `$F0` | `0000FFFF` |
| `H` | `$0E` | `FFFF000F` |

A line written low is seen high at the start of nearly every write, and a
line written high is never seen low: the bus is high when `/WR` falls and
the console drives the byte after that. In `F` four of the low lines are
not seen high; that is not explained.

### On the CPU CGB (2027-01-01)

David's console, firmware `To FW7 MEAS3`, ROM 1.1.

The three rows:

| | Single | Double |
|---|---|---|
| `RUN 1` | `FF` | `FF` |
| `RUN 2` | `00` | `7B` |
| `RUN 3` | `00` | `FF` |

The damage is there as before. The first check is the first look at the
ROM after the measurement, which ran the patterns at both speeds, so the
`FF` of `RUN 1` at single speed is mostly or all damage from before it;
the next two single speed rows add nothing, and every double speed row
adds. The eight bytes listed are from that first check, one bit each, both
directions:

| Bank | Address | Loaded | Read twice |
|---|---|---|---|
| `01` | `$411E` | `FF` | `FE` |
| `01` | `$6031` | `FF` | `DF` |
| `02` | `$4003` | `01` | `81` |
| `02` | `$4007` | `08` | `88` |
| `03` | `$4000` | `C5` | `CD` |
| `03` | `$4001` | `D5` | `DD` |
| `05` | `$6E31` | `FF` | `DF` |
| `05` | `$6E80` | `FF` | `DF` |

The address lines, at any time (A15 first, lines not shown are `0`):

| Pattern | Write | Double | Single | On the CPU CGB before |
|---|---|---|---|---|
| `A` | `$00` to `$6100`, `ld [nn], a` | A15 `F`, A12 `F` | A15 `F`, A12 `1` | damage |
| `B` | `$00` to `$4100`, `ld [nn], a` | A15 `F`, A13 `F`, A12 `F` | A15 `F`, A13 `F`, A12 `F` | damage in 1.2 |
| `C` | `$00` to `$6000`, `ld [hl], a` | A15 `F`, A12 `D` | A15 `5` | damage |
| `D` | `$00` to `$6100`, `ld [hl], a` | A15 `F`, A12 `F` | A15 `F` | none |
| `E` | `$00` to `$6000`, `ld [nn], a` | A15 `F`, A12 `B` | A15 `5` | none in 1.2 |
| `F` | `$00` to `$4000`, `ld [nn], a` | none | A15 `3` | none |
| `G` | `$F0` to `$6100` | none | none | none |
| `H` | `$0E` to `$6100` | none | none | none |

Late, at double speed, every line is `0`. The six counts: `X9` (U9 not
selected) is `80` at double speed in `A` to `E` and `00` in `F` to `H`; at
single speed it is `80` in `A`, `B` and `D`, `2D` in `C`, `21` in `E`,
`14` in `F` and `00` in `G` and `H`. `U4`, `UL`, `WE`, `W9` and `XL` are
`00` everywhere. The data lines are as on the Game Boy Advance (`F` reads
`FF0F0F0F`), late all `0`.

What this shows:

- In a write of `$00` to the ROM area the cart sees A15 high for a short
  time, and with it A12 (A13 too in `B`), lines that are low in the
  address written. It is over within the first two to three clock cycles
  and shorter than 12 to 24 ns. The Game Boy Advance never shows it.
- It goes with the byte: `$00` shows it, `$F0` and `$0E` at the same
  address do not. Eight data lines fall together in a write of `$00`, so
  this looks like the falling data lines lifting address lines that are
  low, in the console or on the way to the cart. Not shown which.
- With A15 high the address is no ROM address, so U9 loses its select for
  that moment in the middle of the access, in every such write. The
  address is not a save RAM address either, so U4 is never selected, and
  the write enable never opens: nothing writes to the memory.
- U9 is a pSRAM, a dynamic memory that does its own refresh inside an
  access. A select pulled away for a few nanoseconds, or an address pin
  (A12, A13) that moves in the middle of an access, is outside what such a
  part allows and can lose bits anywhere. That would fit single bits
  changed both ways in places the test never addressed. It is a reading of
  the result, not shown.
- It is not the whole story. `D` and `E` show the same lines as `A` and
  `C` and did no damage in the cause test, and single speed shows A15 too
  and does no damage. The counts say a line was seen, not for how long or
  when, so how wide the pulse is and where it falls in the access can
  still differ between these.

The next step is a firmware that does not pass this on to U9: its select
and address held steady while `/WR` is low in a game. If the three rows
then read `00`, the reading above holds.

### The write deselect (2027-01-01)

A test build on that reading: `WR_DESEL=1` with the measurement
(`psram_ctrl.v`, label `To FW7 MEAS4`). In a game U9 is not selected while
`/WR` is low. A write never needs U9, so what A15, A12 and A13 do during
one no longer reaches it: its select rises once when `/WR` falls and comes
back when `/WR` ends. The menu's accesses are as before, and the page logic
reads the select without the new term. With this build the `X9` count is
`80` in every pattern, by design.

A latch of the address at `/WR` would not do: on the CPU CGB the address
arrives up to two cycles after `/WR` falls.

In simulation of the built firmware, 64 writes of `$00` to `$6100` that
show `$F100` for 3 ns, with a ROM read after each: U9's select rises 64
times and falls 0 times while `/WR` is low, where the build before it
rises 64 and falls 64, and the 64 reads are right in both. The signals
and modes count as before, and save RAM writes are right, 104 of 104 in
each of the three cases. Timing is met. Not yet run on a cart.

On a Game Boy Advance (2027-01-01) this build does the damage itself. The
same console and cart read `00` in every row with the build before it:

| | Single | Double |
|---|---|---|
| `RUN 1` | `FF` | `01` |
| `RUN 2` | `00` | `FF` |
| `RUN 3` | `00` | `00` |

As on the CPU CGB the first check also finds what the measurement left, so
the single speed `FF` is not known to be from single speed. The address
lines are `0` everywhere, `X9` and `XL` are `80` in every pattern as the
build intends, and the data lines read as before. The menu ran without a
crash. Of the eight bytes listed, four are two pairs with the same values
in two banks (`06` and `0D`, `$x438` and `$x439`, `FF` read as `C3` and
`7D`), so more than one bit can go in a byte.

So the write deselect is no fix, and it is the better result for it: a
console without the fault shows the damage once U9's select is taken away
in the middle of an access. The address of the write starts an access of
U9, and the select rises when `/WR` falls, a short time into it. That is
what the A15 pulse does on the CPU CGB, and it says why only double speed
does damage there: at single speed the access has had longer before the
pulse comes. `WR_DESEL=1` stays as the way to make the damage on any
console.

### The A15 filter (2027-01-01)

The other way round: `A15_HOLD=2` (label `To FW7 MEAS5`). In a game, while
`/WR` is low, A15 counts as high in `psram_ctrl.v` only once it has been
high at two clock edges in a row (12 to 24 ns), so the pulse does not
reach U9's select, its address pins' enable or the bank bits. A real
change to `$A000` during a write is taken that much later. A12 and A13
still reach U9's address pins as the console drives them.

In simulation of the built firmware a wrong address for 5 ns in a write to
`$6100` no longer selects U4, drops U9's select or releases the address
pins (0 of 8 each, 8 of 8 in the build that only listens), and in the 64
writes that show `$F100` for 3 ns U9's select does not move while `/WR` is
low; the 64 reads between them are right. A15 itself is still counted by
the measurement. Save RAM writes are right, 104 of 104 in single and
double speed and with the CPU CGB's address change. Timing is met. Not yet
run on a cart.

On a Game Boy Advance (2027-01-01): the three rows read `00` at both
speeds and the menu ran without a crash. That console has no pulse to
filter, so this says the build does no harm; whether it stops the damage
is for the CPU CGB to show.

On the CPU CGB (2027-01-02, reported by davidmorom): the damage is gone.
Every row reads `00` at both speeds, with no wrong bytes listed. The pulse
is still there: the address lines read as before (`F00F` in A and D,
`F0FF` in B, `F00D` in E at double speed, none late; `F00F`, `F0FF`,
`F00C`, `F00F`, `F007` at single speed), and F, G and H show none. What
changed is the count of writes in which U9 was not selected: `X9` was `80`
in A to E and is now `00` in every pattern at both speeds, as are `U4`,
`UL`, `WE`, `W9` and `XL`. So the pulse on A15 dropping U9's select in the
middle of an access was the cause, and A12 and A13 reaching U9's address
pins do no harm. He also played the first two levels of Wario Land DX 1.0
on this build, which could not be done before.

### The candidate (2027-01-02)

The same filter without the measurement: `WE_SEL=3 A15_HOLD=2`, label
`To FW7 A15`. Timing is met. In simulation of the built firmware the 64
writes that show `$F100` for 3 ns leave U9's select alone while `/WR` is
low and the 64 reads between them are right; save RAM writes are right,
104 of 104 in single and double speed and with the CPU CGB's address
change. 

On a cart (2027-01-02): the menu, both load tests, the page test and
games ran without a fault on a console that has no pulse. The CPU CGB is
still to run it.
