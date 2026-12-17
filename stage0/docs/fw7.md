# FW6 against FW7

`Update_FW7_20261216.gb` came from EZ Flash by email on 2026-12-16, with
their fix for FW6's ROM load fault
([fw6.md](fw6.md#the-rom-load)). Read from its bitstream and compared with
the FW6 build of 2026-11-30.

## In short

| | FW6 (2026-11-30) | FW7 |
|---|---|---|
| The ROM load | can lose the last bytes of a 32 KB stretch with clusters of 32 KB and up | fixed, [below](#the-rom-load) |
| Version byte | 6 | 7 |
| The second `port_id` register | bit 3 | bit 6; a synthesis tool's choice |
| Stage1 and the PicoBlaze's programs | | the same bytes in other block RAMs |
| The clocks, pads, SD controller, game clock | | the same |
| Flip-flops | 2,310 | 2,316 |

The memory page of a running game goes through the same logic as in FW6.

The updater's program is FW6's of 2026-11-27 with the digit 7 on the
version line ([updater](../updater/README.md)).

## The ROM load

FW6 takes the word to write and the low bits of its address at the start of
the write, and the page (bits 22:15) straight from the filler, whose
address moves on while the word is still being written. FW7 changes three
things in that path:

- **The whole address is taken with the word**, the page included, when
  the filler acknowledges it (`adr_q` in
  [sd_mem_path.v](../fw7/sd_mem_path.v)), and the page controller reads
  that copy ([psram_ctrl.v](../fw7/psram_ctrl.v)). FW6 clocked the word
  from a signal it made from the start of the write. FW7 does it on the
  loader's write clock, with an enable.
- **The acknowledge waits for the memory.** While a word is being written
  the filler takes no other ([sd_fifo_filler.v](../fw7/sd_fifo_filler.v)).
- **A new page gets time to settle.** The sequencer starts on the
  acknowledge. For a word on the same page as the last one it writes at
  once. For another page it first waits 15 cycles of the write clock,
  306 ns, while the page goes out to the 74HC595:

```verilog
wire page_same = (adr_q[22:15] | load_addr[13:6]) == (wbm_adr_o[22:15] | load_addr[13:6]);
always @(posedge clk_sys4)
    if (wbm_ack_i) {done, cnt} <= page_same ? 5'd0 : 5'd17;
    else if (!done | cnt != 4'd0) {done, cnt} <= {done, cnt} + 5'd1;
```

The FW6 mod's fix (`PAGE_HOLD`) keeps FW6's path and holds the page
register until the word is written. Both close the fault. FW7's does not
depend on how long the gap between two blocks is, so the FW7 mod uses it as
it is and has no change of ours in the logic.

Simulated with no delays (2026-12-16, `stage0/sim/gb_sdload.vh`), 192 KB
loads in runs of 8, 32, 64 and 128 sectors are complete, and so are 64 and
128 with the gap between blocks down to 2 clocks. That holds for EZ Flash's
bitstream and for the FW7 mod's. At the closest the page switches
956 ns after the last byte's write in theirs and 964 ns in ours, and
the next byte is written 176 to 180 ns after the switch.

## The FW7 mod

`make stage0-fw7` builds it from the Verilog
([stage0/ise](../ise/README.md)): FW7's logic, our stage1, and the two
PicoBlaze patches FW6 also has (SD recovery and the flash read), proven
equivalent to EZ Flash's bitstream. Its version is in
`stage1/VERSION.fw7`.

The 1.06 mod kernel limits the length of a load's runs on an FW6 without a
mod version only, so FW7 gets whole clusters, EZ Flash's and the mod's
([psram-map.md](../../docs/psram-map.md#marks-from-stage1)).

On a cart (2026-12-16), with a card of 32 KB clusters and the 1.06 mod 1.3
kernel, which puts no limit on FW7, two test ROMs that check every byte of
themselves loaded whole, and Space Invaders runs, which FW6 as EZ Flash
released it loads wrong. EZ Flash's FW7 has not been run on a cart here.
