# FW7

FW7 as readable Verilog: the release of 2026-12-25
(`Update_FW7_20261225.gb`). It is FW6 with the loader's write path made
again, so this directory has only the modules that changed. `fw7_top.v`
instantiates `stage0/fw7/<block>.v` where FW7 has a module here, and
otherwise FW6's (`stage0/fw6/`), FW5-0918's (`stage0/fw5-0918/`) or FW4's
(`stage0/fw4/rtl/`), the first that exists. What changed is in
[stage0/docs/fw7.md](../docs/fw7.md).

Until 2026-12-30 this directory described the build EZ Flash sent on
2026-12-16. That build's loader is kept as the `LOAD_WAIT` option, which the
FW7 mod builds with.

| File | What |
|---|---|
| `sd_mem_path.v` | FW5-0918's, with the word and its whole address taken as the filler's write request rises, and the sequencer that waits for a new page. `LOAD_WAIT`: taken on the filler's acknowledge |
| `sd_fifo_filler.v` | FW4's. `LOAD_WAIT`: the acknowledge waits until the last word is written |
| `psram_ctrl.v` | FW6's, with the loader's page taken from the word being written |
| `gb_bus.v` | FW6's without the loader's clock select |
| `gb_data_out.v` | FW6's, with version byte 7 |
| `picoblaze.v`, `picoblaze_ports.v` | FW6's without the second `port_id` register, and the carry after `TEST` as KCPSM3's |
| `sd_data_serial.v` | FW5-0918's with FW4's count of data cycles in 4-bit mode |
| `fw7_top.v` | the stitched top, as FW6's |
| `fw7_logic.blk` | every slice bel of FW7 as one block, each register named `u_<block>__<name>` |
| `fw7.names`, `fw7.ports` | the registers and nets FW7 has and FW5 does not, for `fw6-carry.py`; its `.alias` and `.drop` are FW6's |

The PicoBlaze's programs are FW6's (`stage0/fw6/picoblaze/`).

## The proof

```bash
FW=fw7 stage0/tools/fw6-prove.sh     # needs fpga/fw7-1225 (export-netlist.sh of the bitstream)
```

proves the whole design as FW6's is ([../fw6/README.md](../fw6/README.md#the-proof)):
2,316 registers, 3,486 signals, every invariant of the modules included.

`make stage0-fw7 BUILD_HOST=<build host>` builds the FW7 mod from it, with
`LOAD_WAIT`. `PATCHES=0 STAGE1=stock stage0/tools/build-stage0.sh fw7` builds
the release as it is and proves the build against EZ Flash's bitstream. The
export is made from EZ Flash's updater when `fpga/fw7-1225` is not there.
