# FW7

FW7 as readable Verilog (`Update_FW7_20261216.gb`). It is FW6 with the
loader's write path made again, so this directory has only the modules
that changed. `fw7_top.v` instantiates `stage0/fw7/<block>.v` where FW7 has
a module here, and otherwise FW6's (`stage0/fw6/`), FW5-0918's
(`stage0/fw5-0918/`) or FW4's (`stage0/fw4/rtl/`), the first that exists.
What changed is in [stage0/docs/fw7.md](../docs/fw7.md).

| File | What |
|---|---|
| `sd_mem_path.v` | FW5-0918's, with the word and its whole address taken on the filler's acknowledge, and the sequencer that waits for a new page |
| `sd_fifo_filler.v` | FW4's, with the acknowledge waiting until the last word is written |
| `psram_ctrl.v` | FW6's, with the loader's page taken from the word being written |
| `gb_data_out.v` | FW6's, with version byte 7 |
| `picoblaze.v`, `picoblaze_ports.v` | FW6's, with the second `port_id` register a copy of bit 6 |
| `fw7_top.v` | the stitched top, as FW6's |
| `fw7_logic.blk` | every slice bel of FW7 as one block, each register named `u_<block>__<name>` |
| `fw7.names`, `fw7.ports` | the registers and nets FW7 has and FW5 does not, for `fw6-carry.py`; its `.alias` and `.drop` are FW6's |

The PicoBlaze's programs are FW6's (`stage0/fw6/picoblaze/`).

## The proof

```bash
FW=fw7 stage0/tools/fw6-prove.sh     # needs fpga/fw7 (export-netlist.sh of the bitstream)
```

proves the whole design as FW6's is ([../fw6/README.md](../fw6/README.md#the-proof)):
2,316 registers, 3,482 signals, every invariant of the modules included.

`make stage0-fw7 BUILD_HOST=<build host>` builds the FW7 mod from it. The
export is made from EZ Flash's updater when `fpga/fw7` is not there.
