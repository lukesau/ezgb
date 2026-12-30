# FW6 against FW7

EZ Flash released FW7 with kernel 1.07e on 2026-12-30:
`Update_FW7_20261225.gb`, their fix for FW6's ROM load fault
([fw6.md](fw6.md#the-rom-load)). Read from its bitstream and compared with
the FW6 build of 2026-11-30. An earlier build, `Update_FW7_20261216.gb`,
came by email on 2026-12-16 and is [compared below](#the-build-of-2026-12-16).

> **Correction (2026-12-30).** Until this date this page and `stage0/fw7`
> described the build of 2026-12-16 as FW7. The released FW7 is another
> build, with other logic in the loader, and what was said here about the
> load holding for runs of any length is true of the 12-16 build and of the
> FW7 mod only. The release loses a word when a run crosses a page
> ([below](#runs-that-cross-a-page)). The FW7 mod of 2026-12-16 that ran on
> a cart was the 12-16 logic.

## In short

| | FW6 (2026-11-30) | FW7 (2026-12-25) |
|---|---|---|
| The ROM load | can lose the last bytes of a 32 KB stretch with clusters of 32 KB and up | whole with runs of 64 sectors or fewer, [below](#the-rom-load) |
| Version byte | 6 | 7 |
| The loader's clock | a buffer that passes the 2x clock while a load runs | the 2x clock itself |
| The PicoBlaze's second `port_id` register | bit 3 | gone |
| The PicoBlaze's carry after `TEST` | the parity when it is odd | the parity, as KCPSM3 |
| SD data cycles in 4-bit mode | FW5-0918's count | FW4's count, the same for 512-byte blocks |
| Stage1 and the PicoBlaze's programs | | the same bytes in other block RAMs |
| The pads, SD command path, game clock | | the same |
| Flip-flops | 2,310 | 2,316 |

The memory page of a running game goes through the same logic as in FW6.

The updater's program is FW6's of 2026-11-27 with the digit 7 on the
version line ([updater](../updater/README.md)).

## The ROM load

FW6 takes the word to write and the low bits of its address at the start of
the write, and the page (bits 22:15) straight from the filler, whose
address moves on while the word is still being written. FW7 changes that
path:

- **The whole address is taken with the word**, the page included, as the
  filler's write request rises (`adr_q` in
  [sd_mem_path.v](../fw7/sd_mem_path.v)), and the page controller reads
  that copy ([psram_ctrl.v](../fw7/psram_ctrl.v)). It is all on the 2x
  clock: FW6 clocked the word from a signal it made from the start of the
  write.
- **A new page gets time to settle.** For a word on the same page as the
  last one the sequencer writes at once. For another page it first waits
  15 cycles of the clock, 306 ns, while the page goes out to the 74HC595:

```verilog
wire wr_start = we_q & !we_qq;      // the filler's write request, rising
wire page_same = (adr_q[22:15] | load_addr[13:6]) == (wbm_adr_o[22:15] | load_addr[13:6]);
always @(posedge clk_sys4)
    if (wr_start) {done, cnt} <= page_same ? 5'd0 : 5'd17;
    else if (!done | cnt != 4'd0) {done, cnt} <= {done, cnt} + 5'd1;
```

The filler is FW4's, unchanged
([sd_fifo_filler.v](../fw4/rtl/sd_fifo_filler.v)): it takes a word from the
FIFO every 16 cycles while there is one.

### Runs that cross a page

A word on the same page takes 16 cycles to write, which is the filler's
pace. A word on a new page takes 15 more, and nothing holds the filler
back meanwhile, so the next word's request restarts the sequencer before
the first word of the page is written.

Within a run the page changes only when the run's own address reaches bit
15, which a run of 64 sectors (32 KB) or fewer never does: its page comes
from `load_addr`, set between runs. A longer run crosses a page every
32 KB.

Simulated with no delays (2026-12-30, `stage0/sim/gb_sdload.vh`, a 192 KB
load of EZ Flash's bitstream):

| Run | Result |
|---|---|
| 8, 32, 64 sectors | complete |
| 128 sectors | 14 bytes read `FF`: the first word after each page change (`$8003`, `$10000`-`$10003`, `$18000`-`$18003`, `$20003`, `$28000`-`$28003`) |

The kernel's runs are one cluster long, so this is cards with clusters
over 32 KB, 64 KB in practice. It has not been tried on a cart.

The 1.06 mod kernel keeps a load's runs to 64 sectors on an FW7 without a
mod version, as it keeps them to 32 on such an FW6
([psram-map.md](../../docs/psram-map.md#marks-from-stage1)).

## The build of 2026-12-16

The same fix with a handshake where the release has none:

- **The acknowledge waits for the memory.** While a word is being written
  the filler takes no other: its acknowledge waits until the sequencer is
  idle or in its last cycle, and the word, its address and the start of the
  sequencer are taken on that acknowledge.
- The loader's registers ran on a buffer that passed the 2x clock only
  while a load ran, as FW6's do, and the page shifter's SD clock went
  through a second buffer.
- The PicoBlaze had FW6's second `port_id` register (of bit 6) and FW6's
  carry after `TEST`. The SD data cycle count was FW5-0918's.

The block RAMs hold the same bytes in both builds, and the updater's
program is the same.

Simulated the same way, the 12-16 build's loads in runs of 8, 32, 64 and
128 sectors are complete, and so are 64 and 128 with the gap between
blocks down to 2 clocks. At the closest the page switches 956 ns after the
last byte's write, and the next byte is written 176 to 180 ns after the
switch.

## The FW7 mod

`make stage0-fw7` builds it from the Verilog
([stage0/ise](../ise/README.md)): the released FW7's logic with the 12-16
build's handshake in the loader (`LOAD_WAIT` in
[sd_mem_path.v](../fw7/sd_mem_path.v) and
[sd_fifo_filler.v](../fw7/sd_fifo_filler.v), `mkise.py --load-wait`), our
stage1, and the two PicoBlaze patches FW6 also has (SD recovery and the
flash read). Its version is in `stage1/VERSION.fw7`.

```verilog
// sd_fifo_filler.v: in a load the word waits until the last one is written
wire mem_rdy = !load_busy_2x | ({done, cnt} == 5'd16) | ({done, cnt} == 5'd15);
assign wbm_ack_i = wbm_stb_o & (ack_cnt == 2'd2) & mem_rdy;

// sd_mem_path.v: the word, its address and the sequencer start on the acknowledge
wire wr_start = wbm_ack_i;
```

Without the option the same sources build the released FW7, proven
equivalent to EZ Flash's bitstream (`PATCHES=0 STAGE1=stock
stage0/tools/build-stage0.sh fw7`). The mod's build differs from it by the
handshake, so it is not proven against stock. It is simulated instead:
192 KB loads in runs of 8, 32, 64 and 128 sectors are all complete
(2026-12-30).

The mod writes its version to pSRAM, so the kernel gives it whole clusters.

It also starts a game's save RAM writes late (`WE_DELAY=-3`, `psram_ctrl.v`):
the write to the chip begins 3 to 4 cycles of the 81.8 MHz clock after
`/WR` falls, because on the first Game Boy Color CPU two address lines are
still moving then ([issue 22](https://github.com/lukesau/ezgb/issues/22),
[write-timing](../test-roms/write-timing/README.md)). The menu's writes are
as before. `WE_DELAY=0` builds without it. With it the same loads are
complete in simulation, and 24 single sector reads after the load leave the
loaded bytes as they were.
