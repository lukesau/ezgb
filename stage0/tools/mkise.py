#!/usr/bin/env python3
"""Write an ISE project for the readable design: Verilog, UCF, XST script.

    stage0/tools/mkise.py OUTDIR --bram DIR [--bram DIR ...] [--fw fw4|fw5-0918|fw6|fw7]

The design is the firmware's stitched top (fw4: stage0/fw4/rtl/fw4_top.v;
fw5-0918: stage0/fw5-0918/fw5_top.v; fw6: stage0/fw6/fw6_top.v; fw7: stage0/fw7/fw7_top.v), the primitives as the bitstream has
them over the readable <prefix>_logic, and the blocks its header lists,
each from the first module directory that has it (FW5: stage0/fw5-0918,
then FW4's). The top is copied to OUTDIR/top.v with the unused DCMs and
block RAMs left out and the two clock pads marked, and compiled against
stage0/ise/s3prims_ise.v.

OUTDIR/top.ucf places every pad and block RAM where the bitstream has
them, with stage0/ise/<fw>.ucf (IO standards, pull-ups, timing) appended.
--page-hold builds FW6 with our fix for its ROM load fault: psram_ctrl.v's
PAGE_HOLD branch, with the byte sequencer's done flag wired to it.

Block RAM contents are INIT_xx / INITP_xx constraints from the blobs:
<tile>.DATA.bin and <tile>.DATAP.bin (stage1-to-bram.py,
picoblaze-patch.py) or <tile>.BEL.BRAM.DATA.bin (s3decode --blob-dir). The
first --bram directory holding a tile's blob wins, so stage1 and patch
blobs go first.

--place also puts every flip-flop and each of the PicoBlaze's LUT RAMs in
the cell it has in the stock bitstream, as stage0/ise/<fw>.place lists
them: the readable design keeps the hardware's registers one for one, so
stock's placement carries over and map packs the logic around it. The
slice sites come from stage0/ise/xc3s200a-slices.txt (xdl -report);
stage0/ise/<fw>.unplace lists the flip-flops left to ISE.

--derive-place DESIGN.v writes stage0/ise/<fw>.place: DESIGN.v is the
stock export the blocks were carved from, and each flip-flop a block file
names goes to the cell that names it. Only this step reads anything of
stock's.
"""
import argparse
import pathlib
import re
import shutil
import sys

repo = pathlib.Path(__file__).resolve().parents[2]
ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
ap.add_argument("out", type=pathlib.Path)
ap.add_argument("--bram", type=pathlib.Path, action="append", default=[])
ap.add_argument("--fw", default="fw4")
ap.add_argument("--place", action="store_true", help="place the flip-flops and LUT RAMs as stage0/ise/<fw>.place has them")
ap.add_argument("--derive-place", type=pathlib.Path, metavar="DESIGN.v",
                help="write stage0/ise/<fw>.place from the stock export and the block files, and place by it")
ap.add_argument("--blocks", type=pathlib.Path, help="the block files, for --derive-place (default the firmware's)")
ap.add_argument("--we-pulse", type=int, help="a test: end the Game Boy's save RAM write this many clk_fx cycles in (psram_ctrl.v WE_PULSE)")
ap.add_argument("--we-hold", type=int, help="FW7, a test: stretch the Game Boy's save RAM write by up to this many clk_fx cycles, data latched (psram_ctrl.v WE_HOLD)")
ap.add_argument("--we-setup", type=int, help="FW7, a test: start the Game Boy's save RAM write this many clk_fx cycles after the address (psram_ctrl.v WE_SETUP)")
ap.add_argument("--we-delay", type=int, help="FW7: start the Game Boy's save RAM write this many clk_fx cycles after /WR fell (psram_ctrl.v WE_DELAY); negative: only in a game")
ap.add_argument("--we-sel", type=int, help="FW7, with --we-delay: the write also waits until the address has been a save RAM access for this many clk_fx cycles (psram_ctrl.v WE_SEL)")
ap.add_argument("--wr-desel", action="store_true", help="FW7, a test: in a game U9 is not selected while /WR is low (psram_ctrl.v WR_DESEL)")
ap.add_argument("--a15-hold", type=int, help="FW7, a test: in a game write A15 counts as high only after this many clk_fx edges (psram_ctrl.v A15_HOLD)")
ap.add_argument("--rom-meas", action="store_true", help="FW7, a measurement: what the cart sees in the Game Boy's writes to $0000-$7FFF (stage0/fw7/rom_meas.v)")
ap.add_argument("--wr-meas", action="store_true", help="FW7, a measurement: time the Game Boy's save RAM writes (stage0/fw7/wr_meas.v)")
ap.add_argument("--d-drive", type=int, help="a test: drive the Game Boy's data bus (P3 P9 P10 P12 P13 P15 P16 P19) at this many mA, not the stock 4")
ap.add_argument("--page-hold", action="store_true", help="FW6: hold the memory page until a loaded word is written")
ap.add_argument("--load-wait", action="store_true", help="FW7: the filler waits until a loaded word is written (sd_mem_path.v, sd_fifo_filler.v LOAD_WAIT)")
args = ap.parse_args()
if args.page_hold and args.fw != "fw6":
    ap.error("--page-hold is for FW6")
if args.load_wait and args.fw != "fw7":
    ap.error("--load-wait is for FW7")

FW = {"fw4": ("stage0/fw4/rtl/fw4_top.v", ["stage0/fw4/rtl"], "stage0/fw4/blocks"),
      "fw5-0918": ("stage0/fw5-0918/fw5_top.v", ["stage0/fw5-0918", "stage0/fw4/rtl"], "fpga/fw5-nx/edge/blk"),
      # FW6 has one block file for the whole design, each register named u_<block>__<name>
      "fw6": ("stage0/fw6/fw6_top.v", ["stage0/fw6", "stage0/fw5-0918", "stage0/fw4/rtl"], "stage0/fw6"),
      "fw7": ("stage0/fw7/fw7_top.v", ["stage0/fw7", "stage0/fw6", "stage0/fw5-0918", "stage0/fw4/rtl"], "stage0/fw7")}
top_rel, rtl_dirs, blk_dir = FW[args.fw]
top_v = repo / top_rel
rtl_dirs = [repo / d for d in rtl_dirs]
blk_dir = args.blocks or repo / blk_dir
src = top_v.read_text()
args.out.mkdir(parents=True, exist_ok=True)
top_name = re.search(r"^module (\w+_top)\b", src, re.M)[1]
block_names = re.search(r"^// blocks: (.*)$", src, re.M)[1].split()


def module_file(name):
    return next(d / f"{name}.v" for d in rtl_dirs if (d / f"{name}.v").exists())


# the top: one instance per line after the wire declarations
lines = src.split("\n")
start = next(i for i, l in enumerate(lines) if l.startswith(f"module {top_name}"))
kept, pads, brams = [], [], []
for i, l in enumerate(lines):
    if re.match(r"\w+ u_\w+ \(", l):
        # a block file can give two nets one name (FW5's two copies of a
        # register); yosys takes the connection twice, XST refuses it.
        # Keep the first: the proof against stock checks the choice
        seen = set()
        def first(m):
            if m[1] in seen:
                return ""
            seen.add(m[1])
            return m[0]
        l = re.sub(r",?\s*\.(\w+)\((?:[^()]|\([^()]*\))*\)", first, l)
        l = re.sub(r"\(\s*,\s*", "(", l)
    if i > start:
        if l.startswith("s3_dcm ") and ".CLKIN(1'b0)" in l:
            continue
        if l.startswith("s3_bram ") and ".CLKA(1'b0)" in l and ".CLKB(1'b0)" in l:
            continue
        if l.startswith("s3_bufgmux "):
            # a mux whose select is tied passes one input: make it a BUFG so
            # timing analysis doesn't time the other clock through it
            if re.search(r"\.O\(\)", l):
                continue
            m = re.search(r"\.S\(1'b([01])\)", l)
            if m:
                i = re.search(rf"\.I{m[1]}\(([^()]*)\)", l)[1]
                l = re.sub(r"\(\.I0\(.*\.O\(", f"(.I({i}), .O(", l.replace("s3_bufgmux ", "s3_bufg ", 1))
        if l.startswith("s3_ioi "):
            m = re.search(r"\.PAD\((P\d+)\)", l)
            mo = re.search(r'\.MUX_O\("(\w+)"\)', l)[1]
            clk = re.search(r"\.CLKPAD\((n_\w+)\)", l)
            if clk and re.search(r"\b" + clk[1] + r"\b", "\n".join(lines[start + 1:i] + lines[i + 1:])):
                l = l.replace("s3_ioi #(", "s3_ioi #(.CLOCK_PAD(1), ", 1)
            pads.append((m[1], mo))
        if l.startswith("s3_bram "):
            brams.append(re.search(r"\) i_(D0X\d+Y\d+)_bram \(", l)[1])
    kept.append(l)
if args.page_hold:
    for mod, port in (("sd_mem_path", "done"), ("psram_ctrl", "sd_done")):
        i, = [i for i, l in enumerate(kept) if l.startswith(f"{mod} u_{mod} (")]
        assert f".{port}(" not in kept[i], port
        kept[i] = kept[i].replace(f"u_{mod} (", f"u_{mod} (.{port}(page_hold_done), ", 1)
    i = min(i for i, l in enumerate(kept) if re.match(r"\w+ u_\w+ \(", l))
    kept.insert(i, "wire page_hold_done;")
if args.load_wait:
    i, = [i for i, l in enumerate(kept) if l.startswith("sd_mem_path u_sd_mem_path (")]
    j, = [j for j, l in enumerate(kept) if l.startswith("sd_fifo_filler u_sd_fifo_filler (")]
    def conn(port):
        m = re.search(rf"\.{port}\((\{{[^{{}}]*\}}|[^()]*)\)", kept[i])
        return f".{port}({m[1]})"
    kept[j] = kept[j].replace("u_sd_fifo_filler (", f"u_sd_fifo_filler ({conn('load_busy_2x')}, {conn('done')}, {conn('cnt')}, .wbm_ack_i(load_wait_ack), ", 1)
    kept[i] = kept[i].replace("u_sd_mem_path (", "u_sd_mem_path (.wbm_ack_i(load_wait_ack), ", 1)
    i = min(i for i, l in enumerate(kept) if re.match(r"\w+ u_\w+ \(", l))
    kept.insert(i, "wire load_wait_ack;")
if args.we_hold:
    for mod in ("sd_mem_path", "psram_ctrl"):
        i, = [i for i, l in enumerate(kept) if l.startswith(f"{mod} u_{mod} (")]
        kept[i] = kept[i].replace(f"u_{mod} (", f"u_{mod} (.we_latch(we_hold_latch), .we_ext(we_hold_ext), ", 1)
    i = min(i for i, l in enumerate(kept) if re.match(r"\w+ u_\w+ \(", l))
    kept.insert(i, "wire we_hold_latch, we_hold_ext;")
if args.wr_meas:
    def inst(mod):
        i, = [i for i, l in enumerate(kept) if l.startswith(f"{mod} u_{mod} (")]
        return i
    def net(line, port):
        return re.search(rf"\.{port}\(([^()]*)\)", line)[1]
    pc, mp = kept[inst("psram_ctrl")], kept[inst("sd_mem_path")]
    a = ", ".join(net(pc, f"a{k}") for k in range(15, -1, -1))
    d = ", ".join(net(mp, f"d{k}") for k in range(7, -1, -1))
    meas = (f"wr_meas u_wr_meas (.clk({net(pc, 'clk_fx')}), .rst_n({net(pc, 'gb_reset_n')}), .wr_n({net(pc, 'wr_n')}), "
            f".a({{{a}}}), .d({{{d}}}), .kernel_mode({net(pc, 'kernel_mode')}), .sel(wr_meas_sel), .en(wr_meas_en), "
            f".a0_x(wr_meas_a0), .we_ok(wr_meas_we_ok), .q(wr_meas_q));")
    kept[inst("psram_ctrl")] = pc.replace("u_psram_ctrl (", "u_psram_ctrl (.meas_sel(wr_meas_sel), .meas_a0(wr_meas_a0), .meas_we_ok(wr_meas_we_ok), ", 1)
    i = inst("gb_data_out")
    kept[i] = kept[i].replace("u_gb_data_out (", "u_gb_data_out (.meas_en(wr_meas_en), .meas_q(wr_meas_q), ", 1)
    i = min(i for i, l in enumerate(kept) if re.match(r"\w+ u_\w+ \(", l))
    kept[i:i] = ["wire wr_meas_sel, wr_meas_en, wr_meas_a0, wr_meas_we_ok;", "wire [7:0] wr_meas_q;", meas]
if args.rom_meas:
    def inst(mod):
        i, = [i for i, l in enumerate(kept) if l.startswith(f"{mod} u_{mod} (")]
        return i
    def net(line, port):
        return re.search(rf"\.{port}\(([^()]*)\)", line)[1]
    pc, mp = kept[inst("psram_ctrl")], kept[inst("sd_mem_path")]
    a = ", ".join(net(pc, f"a{k}") for k in range(15, -1, -1))
    d = ", ".join(net(mp, f"d{k}") for k in range(7, -1, -1))
    meas = (f"rom_meas u_rom_meas (.clk({net(pc, 'clk_fx')}), .rst_n({net(pc, 'gb_reset_n')}), .wr_n({net(pc, 'wr_n')}), "
            f".a({{{a}}}), .d({{{d}}}), .kernel_mode({net(pc, 'kernel_mode')}), .ce4_n({net(pc, 'mem_ce4_n')}), "
            f".ce9_n({net(pc, 'mem_ce9_n')}), .we_n({net(pc, 'mem_we_n')}), .a_t({net(pc, 'mem_a_t')}), "
            f".en(rom_meas_en), .q(rom_meas_q));")
    i = inst("gb_data_out")
    kept[i] = kept[i].replace("u_gb_data_out (", "u_gb_data_out (.meas_en(rom_meas_en), .meas_q(rom_meas_q), ", 1)
    i = min(i for i, l in enumerate(kept) if re.match(r"\w+ u_\w+ \(", l))
    kept[i:i] = ["wire rom_meas_en;", "wire [7:0] rom_meas_q;", meas]
if args.a15_hold:
    i, = [i for i, l in enumerate(kept) if l.startswith("psram_ctrl u_psram_ctrl (")]
    assert ".a15(" in kept[i]
    kept[i] = kept[i].replace(".a15(", ".a15_pin(", 1)
(args.out / "top.v").write_text("\n".join(kept))

# block RAM sites: two columns, X3 and X19, eight RAMs each, one per 4 rows
def site(tile):
    x, y = map(int, re.match(r"D0X(\d+)Y(\d+)", tile).groups())
    return f"RAMB16_X{ {3: 0, 19: 1}[x] }Y{(y - 1) // 4}"


def blob(tile, kind):
    for d in args.bram:
        for name in (f"{tile}.{kind}.bin", f"{tile}.BEL.BRAM.{kind}.bin"):
            if (d / name).exists():
                return (d / name).read_bytes()
    return None


ucf = [f"# written by stage0/tools/mkise.py from {top_v.relative_to(repo)}"]
for p, mo in sorted(pads, key=lambda x: int(x[0][1:])):
    ucf.append(f'NET "{p}" LOC = "{p}";')
# clock buffers and the DCM where the bitstream has them, so an export of
# the result names their nets as stock's does. Left and right muxes k are
# sites Y = k + 2; bottom and top k = 0..3 are X2Y1, X2Y0, X1Y1, X1Y0 (top Y + 10)
def bufg_site(tile, k):
    if tile == "X0Y17":
        return f"BUFGMUX_X0Y{k + 2}"
    if tile == "X25Y17":
        return f"BUFGMUX_X3Y{k + 2}"
    x, y = [(2, 1), (2, 0), (1, 1), (1, 0)][k]
    return f"BUFGMUX_X{x}Y{y + (10 if tile == 'X13Y33' else 0)}"


for l in kept:
    m = re.match(r"s3_bufg(?:mux)? (i_(X\d+Y\d+)c_BUFGMUX(\d)) ", l)
    if m:
        ucf.append(f'INST "{m[1]}/b" LOC = "{bufg_site(m[2], int(m[3]))}";')
    m = re.match(r"s3_dcm .*?\) (i_X(\d+)Y(\d+)_dcm) ", l)
    if m:
        ucf.append(f'INST "{m[1]}/dcm" LOC = "DCM_X{int(m[2]) - 12}Y{0 if m[3] == "1" else 1}";')
missing = []
for t in sorted(brams):
    inst = f"i_{t}_bram/ram"
    ucf.append(f'INST "{inst}" LOC = "{site(t)}";')
    data, par = blob(t, "DATA"), blob(t, "DATAP")
    if data is None:
        missing.append(t)
        continue
    assert len(data) == 2048, (t, len(data))
    for k in range(64):
        ucf.append(f'INST "{inst}" INIT_{k:02X} = {int.from_bytes(data[32 * k:32 * k + 32], "little"):064X};')
    if par is not None:
        assert len(par) == 256, (t, len(par))
        for k in range(8):
            ucf.append(f'INST "{inst}" INITP_{k:02X} = {int.from_bytes(par[32 * k:32 * k + 32], "little"):064X};')
# ---- placement: each slice flip-flop and each of the PicoBlaze's LUT RAMs
# where the stock bitstream has it. stage0/ise/<fw>.place holds it, one
# "instance cell" line per flip-flop (X3Y5_S1.FFX) and one "instance site"
# line per LUT RAM (SLICE_X4Y8), so a build needs nothing of stock's.
# --derive-place writes that file from the stock export and the block files.
place_file = repo / "stage0" / "ise" / f"{args.fw}.place"
sx = {}
for l in open(repo / "stage0" / "ise" / "xc3s200a-slices.txt"):
    t, site, _ = l.split()
    x = int(re.match(r"CLB_X(\d+)Y", t)[1])
    sxx = int(re.match(r"SLICE_X(\d+)Y", site)[1])
    sx[x] = min(sx.get(x, sxx), sxx)
place, ram_place = [], []       # (instance, cell), (instance, site)
if args.derive_place:
    sys.path.insert(0, str(repo / "stage0" / "tools"))
    import carve
    d = carve.Design(str(args.derive_place))
    whole = blk_dir / f"{top_name[:-4]}_logic.blk"      # FW6: one block file
    if whole.exists():
        _, _, wcells, wnames = carve.read_block(str(whole), d)
    for name in block_names:
        if whole.exists():
            cells = wcells
            names = {n: v[len(f"u_{name}__"):] for n, v in wnames.items() if v.startswith(f"u_{name}__")}
        else:
            name, _, cells, names = carve.read_block(str(blk_dir / f"{name}.blk"), d)
        cells = set(cells)
        # a block file may name an output port where the register behind it
        # is "assign port = reg": place the register
        body = re.sub(r"//.*", "", module_file(name).read_text())
        alias = {}
        for a in re.findall(r"\bassign\b(.*?);", body, re.S):
            for part in a.split(","):
                m = re.fullmatch(r"\s*(\w+)\s*=\s*(\w+)\s*", part)
                if m:
                    alias[m[1]] = m[2]
        for net, new in names.items():
            m = re.fullmatch(r"n_(X\d+Y\d+_S\d)_([XY])Q", net)
            if not m or f"{m[1]}.FF{m[2]}" not in cells:
                continue
            base = re.match(r"\w+", new)[0]
            new = alias.get(base, base) + new[len(base):]
            place.append((f"u_logic/u_{name}/" + re.sub(r"\[(\d+)\]", r"_\1", new), f"{m[1]}.FF{m[2]}"))
    # the LUT RAMs: the picoblaze block file names each RAM cell
    # (X7Y26_S0_G.m regs0.sx); a RAM64X1S takes two slices and is placed by
    # its lower one
    rams = {}
    for l in open(whole if whole.exists() else blk_dir / "picoblaze.blk"):
        m = re.match(r"X(\d+)Y(\d+)_S(\d)_[FG]\.m\s+(\w+)\.", l)
        if m:
            x, y, k = int(m[1]), int(m[2]), int(m[3])
            rams.setdefault(m[4], set()).add((sx[x] + (k & 1), 2 * (y - 1) + (k >> 1)))
    for base, sites in sorted(rams.items()):
        site_x, site_y = min(sites, key=lambda t: (t[1], t[0]))
        ram_place.append((f"u_logic/u_picoblaze/{base}/r", f"SLICE_X{site_x}Y{site_y}"))
    place_file.write_text(f"# {args.fw}: where the stock bitstream has each slice flip-flop and LUT RAM\n"
                          "# (stage0/tools/mkise.py --derive-place)\n"
                          + "".join(f"{i} {c}\n" for i, c in place + ram_place))
elif args.place:
    for l in open(place_file):
        if l.strip() and not l.startswith("#"):
            inst, where = l.split()
            (ram_place if where.startswith("SLICE_") else place).append((inst, where))
placed = 0
if place:
    unplace = set()
    up = repo / "stage0" / "ise" / f"{args.fw}.unplace"
    if up.exists():
        unplace = {l.split("#")[0].strip() for l in open(up)} - {""}
    if args.load_wait:      # the write request's two registers are not in that build
        unplace |= {"u_logic/u_sd_mem_path/we_q", "u_logic/u_sd_mem_path/we_qq"}
    ucf.append("\n# stock flip-flop placement (--place)")
    for inst, cell in place:
        if inst in unplace:
            continue
        x, y, k, xy = re.fullmatch(r"X(\d+)Y(\d+)_S(\d)\.FF([XY])", cell).groups()
        x, y, k = int(x), int(y), int(k)
        ucf.append(f'INST "{inst}" LOC = "SLICE_X{sx[x] + (k & 1)}Y{2 * (y - 1) + (k >> 1)}" | BEL = "FF{xy}";')
        placed += 1
    for inst, site in ram_place:
        ucf.append(f'INST "{inst}" LOC = "{site}";')
if place:
    # every named flip-flop's stock cell, for prove-ise.py
    (args.out / "place.txt").write_text("".join(f"{i} {c}\n" for i, c in place))
hand = repo / "stage0" / "ise" / f"{args.fw}.ucf"
ucf.append(f"\n# {hand.relative_to(repo)}")
ucf.append(hand.read_text())
if args.d_drive:
    ucf.append("# --d-drive: the Game Boy's data bus, D0 to D7")
    ucf += [f'NET "P{n}" DRIVE = {args.d_drive};' for n in (3, 9, 10, 12, 13, 15, 16, 19)]
if args.rom_meas:
    ucf.append("# --rom-meas: the watched signal goes to a synchronizer from every clock")
    ucf.append('INST "u_logic/u_rom_meas/x_s_0" TNM = "rom_meas_sync";')
    ucf.append('TIMESPEC "TS_rom_meas" = FROM FFS TO "rom_meas_sync" TIG;')
(args.out / "top.ucf").write_text("\n".join(ucf) + "\n")

srcs = []
for n in block_names:
    shutil.copy(module_file(n), args.out / f"{n}.v")
    srcs.append(f"{n}.v")
if args.page_hold:
    f = args.out / "psram_ctrl.v"
    f.write_text("`define PAGE_HOLD\n" + f.read_text())
if args.load_wait:
    for n in ("sd_mem_path.v", "sd_fifo_filler.v"):
        f = args.out / n
        f.write_text("`define LOAD_WAIT\n" + f.read_text())
if args.we_hold:
    for n in ("psram_ctrl.v", "sd_mem_path.v"):
        f = args.out / n
        f.write_text(f"`define WE_HOLD {args.we_hold}\n" + f.read_text())
if args.we_setup:
    f = args.out / "psram_ctrl.v"
    f.write_text(f"`define WE_SETUP {args.we_setup}\n" + f.read_text())
if args.a15_hold:
    f = args.out / "psram_ctrl.v"
    f.write_text(f"`define A15_HOLD {args.a15_hold}\n" + f.read_text())
if args.wr_desel:
    f = args.out / "psram_ctrl.v"
    f.write_text("`define WR_DESEL\n" + f.read_text())
if args.we_sel:
    f = args.out / "psram_ctrl.v"
    f.write_text(f"`define WE_SEL {args.we_sel}\n" + f.read_text())
if args.we_delay:
    f = args.out / "psram_ctrl.v"
    f.write_text(f"`define WE_DELAY {abs(args.we_delay)}\n" + ("`define WE_DELAY_GAME\n" if args.we_delay < 0 else "") + f.read_text())
if args.wr_meas:
    for n in ("psram_ctrl.v", "gb_data_out.v"):
        f = args.out / n
        f.write_text(("`define WR_MEAS\n" if n == "psram_ctrl.v" else "`define MEAS_OUT\n") + f.read_text())
    shutil.copy(repo / "stage0" / "fw7" / "wr_meas.v", args.out / "wr_meas.v")
    srcs.append("wr_meas.v")
if args.rom_meas:
    f = args.out / "gb_data_out.v"
    f.write_text("`define MEAS_OUT\n" + f.read_text())
    shutil.copy(repo / "stage0" / "fw7" / "rom_meas.v", args.out / "rom_meas.v")
    srcs.append("rom_meas.v")
if args.we_pulse:
    f = args.out / "psram_ctrl.v"
    f.write_text(f"`define WE_PULSE {args.we_pulse}\n" + f.read_text())
shutil.copy(repo / "stage0" / "ise" / "s3prims_ise.v", args.out / "s3prims_ise.v")
(args.out / "top.prj").write_text("".join(f"verilog work {n}\n" for n in srcs + ["s3prims_ise.v", "top.v"]))
(args.out / "top.name").write_text(top_name + "\n")      # the top module, for build-ise.sh
(args.out / "fw").write_text(args.fw + "\n")
# map options the firmware needs (FW5: the placer cost table that meets hold)
mopt = repo / "stage0" / "ise" / f"{args.fw}.map"
(args.out / "map.opts").write_text(mopt.read_text().split("#")[0].strip() + "\n" if mopt.exists() else "\n")
print(f"{args.out}: {len(pads)} pads, {len(brams)} block RAMs, {placed} flip-flops placed" + (f", no contents for {' '.join(missing)}" if missing else ""))
