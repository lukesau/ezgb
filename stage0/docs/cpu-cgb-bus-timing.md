# Game Boy Color `CPU CGB` cartridge bus timing

Write timing on the cartridge bus of three consoles, measured from the
cart, and what the first Game Boy Color CPU does differently. It is here
for anyone building a flash cart or an FPGA mapper who meets a game that
runs on every console but an early Game Boy Color.

The first Game Boy Color CPU is marked `CPU CGB` with no letter after it
(emulators call it CGB-0, test suites `cgb0`). Later ones are `CPU CGB A`
to `E`. We found no published write timing for it. The best public
reference, appendix C of gekkio's
[Complete Technical Reference](https://gekkio.fi/files/gb-docs/gbctr.pdf),
has the shape of the cycles without times, taken from a Super Game Boy 2.

All of this comes from [issue 22](https://github.com/lukesau/ezgb/issues/22):
a color patch of an old game froze on one console and ran on another, with
the same EZ Flash Jr and the same card.

## In short

- On the `CPU CGB`, address lines A12 and A14 change for about 25 ns
  after `/WR` falls, on writes that change bits on the data bus. On a
  `CPU CGB B` and a Game Boy Advance SP they never do.
- The `/WR` pulse, the data setup and the data hold are the same on all
  three consoles.
- A cart that starts its RAM write the moment `/WR` falls can store a
  wrong byte on the `CPU CGB`, about one write in 150,000 on the Jr.
- Starting the write 40 to 50 ns after `/WR` falls fixes it: no wrong
  byte in 572 passes of the test, and the games then run.

## How it was measured

A build of the Jr's FPGA firmware samples `/WR`, the address and the data
lines at 81.8 MHz and counts cycles of 12.2 ns, each time good to one
cycle either way ([wr_meas.v](../fw7/wr_meas.v)). A ROM writes the first
half of the save RAM twice, 16,384 writes, and shows the smallest and
largest of each time. The ROM, the firmware build and every raw result are
in [test-roms/write-timing](../test-roms/write-timing/README.md).

The numbers are what the FPGA sees at its pins through the cart's level
shifters, not what a probe on the console would show.

## The times

Smallest to largest, in ns, single speed / double speed:

| | Game Boy Advance SP | `CPU CGB B` | `CPU CGB` |
|---|---|---|---|
| Address's last change to `/WR` falling | 330-378 / 159-195 | 330-354 / 146-171 | 0-354 / 0-171 |
| `/WR` low | 342-378 / 159-195 | 354-366 / 171-183 | 354-366 / 171-183 |
| `/WR` rising to the address's next change | 220-256 / 110-134 | 122-256 / 61-134 | 0-256 / 0-134 |
| `/WR` falling to the data's last change | 0-24 | 0-12 | 0-24 |
| `/WR` rising to the data's next change | 24-37 | 24-37 | 24-37 |
| Writes of 16,384 with an address change while `/WR` is low | 0 | 0 | 255 or more |

The three parts of a write add up to the CPU cycle, 954 ns in single speed
and 477 ns in double speed. The 0 in the `CPU CGB` column is not a short
setup: it is the address moving again after `/WR` has fallen.

## What the `CPU CGB` does

A later build of the measurement watched only the address during a write
and kept which lines moved and when (572 passes):

- Only A12 and A14 change.
- They change only in the first two samples after `/WR` falls, about
  25 ns.
- It goes with the data bus switching. Writes that change their byte show
  it in at least 255 of 16,384. Writes of the value already there show it
  in about 25 to 60.
- The cart's drive strength has no part in it: with the data pads at 2 mA
  the counts are the same.

So at the start of a write, while the console's data pins switch, two
address lines read wrong for a moment. Whether they move or only glitch at
the cart's pins the FPGA cannot tell.

## What it does to a cart

On the Jr, A14 is part of the save RAM chip's select and A12 goes to the
chip. The stock firmware gives the chip its write strobe for as long as
`/WR` is low and the address is a save RAM address. While A14 reads wrong
the chip is deselected, so the strobe has a short first pulse, at an
address that may be wrong in A12. The result on that console:

- About one save RAM write in 150,000 stores a wrong byte.
- A wrong byte is the new value with some of the old value's 1 bits left.
- Writing a byte the value it already has never fails.
- A game that keeps its stack or its variables in save RAM crashes within
  minutes. A game that only saves there writes far less and rarely shows
  it.

Any design that makes a RAM write strobe from `/WR` and the address with
plain logic, and whose memory can take a wrong address or a cut strobe in
those 25 ns, is open to the same thing.

## The fix

Start the write to the chip after the address has settled. In
[psram_ctrl.v](../fw7/psram_ctrl.v) (`WE_DELAY`) `/WR` goes through a
shift register on the 81.8 MHz clock, and the chip's write strobe waits
for its fourth stage, 37 to 49 ns after `/WR` falls:

```verilog
reg [`WE_DELAY:0] we_dl;
always @(posedge clk_fx) we_dl <= {we_dl[`WE_DELAY-1:0], !wr_n};
wire we_gb_p = we_gb & (we_dl[`WE_DELAY] | kernel_mode);
```

The strobe still ends with `/WR`. In double speed that leaves 120 to
145 ns of write, which the chip takes. What was tried first and did not
work:

| Change | Result on the `CPU CGB` |
|---|---|
| End the strobe early (73 to 85 ns long) | no change |
| Hold the data to the chip past the end of the write | no change |
| Delay counted from the chip select instead of from `/WR` | about a thousand times worse: the A14 change restarts the count |
| Hold A0 to the chip through the write | no change |
| Start the strobe 2 to 3 samples after `/WR` falls | no wrong byte in 572 passes |

With the fix in FW7, Super Mario Land 2 DX and the MBC5 build of Wario
Land DX run on that console.

## Still open

An MBC1 game of 1 MB still fails there with the fix: with the upper bank
register at 1 and the low bank at 3, bank `$21` answers where `$23`
should, in single speed as well
([test-roms/mbc1-test](../test-roms/mbc1-test/README.md)). The same game
with an MBC5 header runs. The cause is not known yet.

## Things that were not the cause

- The time the Jr takes to change its memory page (a 74HC595, about
  140 ns, shared by the ROM and the save RAM chips).
- The cart and the console driving the data bus against each other.
- Double speed: every error also shows in single speed.
- Bank register writes on an MBC5 game
  ([test-roms/bank-test](../test-roms/bank-test/README.md)).
