# ======================================================================
#  ezgb (new_kernel_en)  -  build with GBDK-2020 / SDCC 4.5.1
#  --------------------------------------------------------------------
#  Toolchain : tools/gbdk-2020-4.5.0          (override: make GBDK=...)
#  Sources   : source/  (.c/.h)
#  Attic     : attic/   (unused copies, not built)
#  Build dir : build/    intermediates (LANG=en)
#              build/zh  intermediates (LANG=zh) - kept apart so the two
#                        languages can never link each other's objects
#  Release   : release/  ezgb.dat                    (LANG=en)
#                        ezgb_zh.dat                 (LANG=zh)
#              only .dat is produced - that is the name the flasher expects
#
#  Language  : LANG=en  (default)  the 1.06e image, byte for byte
#              LANG=zh            same image + Chinese file names
#
#              en: 10 ROM banks, fatfs code page 437, 8x8 tile list
#              zh: 26 ROM banks, fatfs code page 936, 12px pixel list
#                  (banks 10-21 GB2312 font, 22-25 code page tables)
#
#  Targets   : all (default, follows LANG) | both | clean | distclean
#  Note      : run with GNU make inside an sh-capable shell (MSYS2/Git Bash)
# ======================================================================

GBDK  ?= ../../tools/gbdk-2020-4.5.0/gbdk
LCC   := $(GBDK)/bin/lcc
REL   := release

# ---- language switch -------------------------------------------------
#  LANG=en must compile/link exactly like 1.06e: no -D, unchanged source list.
#  Check: make (default en) writes release/en/ezgb.dat with the expected md5.
LANG  ?= en

ifeq ($(LANG),zh)
  BUILD    := build/zh
  PROG     := ezgb_zh
  RELDIR   := $(REL)/zh
  # mod: 32 banks, not the 30 the source as received fills (see ROMBANKS below)
  ROMBANKS := -Wm-yo32
  LANGDEF  := -DLANG_ZH
  # extra objects for the zh build: pixel font engine + GB2312 font + cp936 tables
  # ui_zh_fast.s: bank 2 assembly glyph writer (zh only)
  LANG_SRCS := ui_zh_home ui_zh ui_zh_fast asc12x6 list_zh
  LANG_SRCS += hzk12_0 hzk12_1 hzk12_2 hzk12_3 hzk12_4 hzk12_5 \
               hzk12_6 hzk12_7 hzk12_8 hzk12_9 hzk12_10 hzk12_11
  LANG_SRCS += cp936_0 cp936_1 cp936_2 cp936_3 cp936_4 cp936_5 cp936_6 cp936_7
else
  BUILD    := build
  PROG     := ezgb
  RELDIR   := $(REL)/en
  # mod: 16 banks, not the 10 the source as received fills (see ROMBANKS below)
  ROMBANKS := -Wm-yo16
  LANGDEF  :=
  # en only: fast rectangle fill (bank 1) replacing per-pixel box(M_FILL)
  LANG_SRCS := fill_fast
  # mod: the 12px proportional font and its file list (English build only)
  LANG_SRCS += font12 font12_data list12
endif

# ---- debug switch ----------------------------------------------------
#  mod: make DEBUG=1 turns on what is for development only and never in a
#  release: MOD_DEBUG is defined for the C sources and set to 1 for the
#  assembly ones (build/.../debug.inc). Today that is the check of a loaded
#  game's checksum (source/launch.s), and the HELP tab's version line says
#  DEBUG. A debug build has its own intermediates (build/debug) and its own
#  name, ezgb-debug.dat, so it cannot be taken for the release.
DEBUG ?= 0
ifneq ($(DEBUG),0)
  BUILD    := $(patsubst build%,build/debug%,$(BUILD))
  DEBUGDEF := -DMOD_DEBUG
  DEBUGVAL := 1
  RELNAME  := ezgb-debug.dat
else
  DEBUGDEF :=
  DEBUGVAL := 0
  RELNAME  := ezgb.dat
endif
#  ROMCHECK: the check of a loaded game's checksum, which holds a launch on a
#  white screen for about 6 s a megabyte. On in a debug build; DEBUG=1
#  ROMCHECK=0 is a debug build without it.
ROMCHECK ?= $(DEBUGVAL)

# modules - order is link order, do not reorder
SRCS := main ezgb_hw diskio ff ff_1 ff_2 ff_3 ff_4 ffunicode \
        SD_operate GBcard_OP RTC Help UI Bank_fun
# mod: drawing is the library module with the VRAM race fixed, linked ahead of
# the library; vram_put is the fill's tile writer
SRCS += drawing vram_put browser ezcfg launch sgb list8 setpage rommenu modmisc sdlist savemgr ff_5 plays textview msgbox rows rect
SRCS += $(LANG_SRCS)

OBJS   := $(addprefix $(BUILD)/,$(addsuffix .o,$(SRCS)))
TARGET := $(BUILD)/$(PROG).dat
#  Deliverables go straight to release/en/ or release/zh/, both named ezgb.dat
RELDAT := $(RELDIR)/$(RELNAME)

#  EXTRA_DEFS: extra macros for debug builds that never reach the release, e.g.
#
#  Compile flags:
#  -Wf--include=port_types.h  force BYTE back to unsigned (GBDK-2020 defines
#                             it as signed char, which breaks FatFs' DDEM
#                             (0xE5) directory-entry checks)
CFLAGS := -Isource -I$(BUILD) -Wf--include=port_types.h $(LANGDEF) $(DEBUGDEF) $(EXTRA_DEFS)

#  Link flags:
#  $(ROMBANKS)      mod: the kernel is not held to the stock bank count. Stage1
#                   loads the whole file by its size and the bank register is
#                   a plain 8-bit latch, so up to 256 banks work; the count is
#                   kept to what the code needs, since every boot loads all
#                   of it. A power of two, as makebin wants.
#                   en: 16 banks => 262144 bytes (stock: 10)
#                   zh: 32 banks => 524288 bytes (stock: 30)
#  -Wm-yt0x01      MBC1 cartridge
#  -Wm-ys          mod: the SGB flag ($0146 = $03); without it the SGB BIOS
#                  ignores the header packets SGB BOOT sends
#  -Wm-yn"EZGB"    cartridge title
#  -Wl-b_CODE=0x600  keep 0x0200-0x05FF reserved, same as the original ROM
LDFLAGS := $(ROMBANKS) -Wm-yt0x01 -Wm-ys -Wm-yn"EZGB" -Wl-b_CODE=0x600

all: checktext $(RELDAT)

#  Build both languages one after the other (each in its own obj dir).
both:
	$(MAKE) LANG=en all
	$(MAKE) LANG=zh all

#  UI text width check: strings in ui_text.h must fit the dialog / screen.
#  Skipped (with a warning) when python is not on PATH.
checktext:
	@if command -v python3 >/dev/null 2>&1; then \
		python3 tools/check_ui_text.py || exit 1; \
	else echo "[WARN] python not found - ui_text width check skipped"; fi

$(BUILD):
	-mkdir -p $(BUILD)

$(REL):
	-mkdir -p $(REL)

#  lcc returns 0 even when the compiler subprocess fails, so a failed compile
#  must not be masked by a stale .o. Two guards:
#    1) delete the old .o first - prefixed with '-' because on some MSYS2
#       setups rm cannot delete files written by the Windows lcc.exe
#       (the build still works, so the failure is not fatal);
#    2) after compiling, require the .o to exist AND to be newer than the .c,
#       which catches the "rm failed, compile failed, stale .o left" case.
#  Every .o depends on every .h. Crude but necessary: ZH_ROWS / ZH_COLS / ZH_PITCH
#  in ui_zh.h decide the generated coordinates, so editing a header without
#  recompiling leaves a ROM with stale values that looks like a rendering bug.
#  (Seen: changing the row count only relinked, md5 stayed the same.)
HEADERS := $(wildcard source/*.h) $(BUILD)/mod_version.h

#  mod: the version the HELP tab shows comes from the VERSION file
#  mod: the 12px glyph set, packed from the 0918 mod's sheet
FONT12 := build/font12.bin build/font12-metrics.bin
build/font12.bin: ../mod/font12/font12.txt ../tools/font12-pack.py | $(BUILD)
	python3 ../tools/font12-pack.py -i ../mod/font12/font12.txt -o build/font12.bin -m build/font12-metrics.bin
build/font12-metrics.bin: build/font12.bin
#  mod: EZ Flash's 6x12 font as a second set for the same renderer (EZF)
FONT12 += build/font12_ezf.bin build/font12_ezf-metrics.bin
build/font12_ezf.bin: source/asc12x6.c tools/ezf-pack.py build/font12.bin
	python3 tools/ezf-pack.py source/asc12x6.c build/font12.bin build/font12-metrics.bin build/font12_ezf.bin build/font12_ezf-metrics.bin
build/font12_ezf-metrics.bin: build/font12_ezf.bin
#  mod: the 0918 mod's slim set, a fixed 6 px (SLIM)
FONT12 += build/font12_slim.bin build/font12_slim-metrics.bin
build/font12_slim.bin: ../mod/font12/font12_dv.txt ../tools/font12-pack.py | $(BUILD)
	python3 ../tools/font12-pack.py -i ../mod/font12/font12_dv.txt -o build/font12_slim.bin -m build/font12_slim-metrics.bin --mono 6
build/font12_slim-metrics.bin: build/font12_slim.bin
$(BUILD)/font12_data.o: $(FONT12)

$(BUILD)/mod_version.h: VERSION | $(BUILD)
	printf '#define MOD_VERSION "%s"\n' "$$(head -1 VERSION)" > $@

$(BUILD)/%.o : source/%.c $(HEADERS) | $(BUILD)
	-@rm -f $@
	$(LCC) -c -o $@ $< $(CFLAGS)
	@test -f $@ -a $@ -nt $< || { echo "[ERROR] compile failed: $<"; exit 1; }

#  Font / code-page blobs: a .s that does nothing but .incbin the .bin and
#  puts it in its own _CODE_<n> bank.  Nothing else may live in that file,
#  otherwise the bank does not start at the window base and every glyph
#  address would be off.
#  written again only when a value changes, so a switch reassembles
$(BUILD)/debug.inc: FORCE | $(BUILD)
	@printf '        MOD_DEBUG = %s\n        ROM_CHECK = %s\n' "$(DEBUGVAL)" "$(ROMCHECK)" > $@.new
	@cmp -s $@.new $@ && rm -f $@.new || mv -f $@.new $@
FORCE:

$(BUILD)/%.o : source/%.s $(BUILD)/debug.inc | $(BUILD)
	-@rm -f $@
	$(LCC) -Wa-I$(BUILD) -c -o $@ $<
	@test -f $@ -a $@ -nt $< || { echo "[ERROR] assemble failed: $<"; exit 1; }

#  mod: the makefile too, so a change of the link flags (the bank count) relinks
$(TARGET): $(OBJS) makefile | $(BUILD)
	@# mod: a bank that outgrows its 16 KB only gets a warning from the linker, and the
	@# kernel then crashes where the code ran off its end. It is an error here.
	$(LCC) -o $@ $(OBJS) $(LDFLAGS) 2>&1 | tee $(BUILD)/link.log
	@if grep -q 'spans into the next' $(BUILD)/link.log; then echo 'ERROR: a bank is full (see above)'; rm -f $@; exit 1; fi

# publish: .dat only (the name the flasher expects)
$(RELDAT): $(TARGET) | $(REL)
	-mkdir -p $(RELDIR)
	cp -f $< $@

clean:
	-rm -f $(BUILD)/*.o $(BUILD)/*.dat $(BUILD)/*.gbc $(BUILD)/*.map \
	       $(BUILD)/*.ihx $(BUILD)/*.sym $(BUILD)/*.asm $(BUILD)/*.lst \
	       $(BUILD)/*.noi $(BUILD)/*.cdb

distclean: clean
	-rm -f $(REL)/en/ezgb.dat $(REL)/zh/ezgb.dat
	-rm -f $(REL)/ezgb.dat $(REL)/ezgb_zh.dat	# leftovers of the old layout
	-rm -f $(REL)/ezgb.gbc $(REL)/ezgb_zh.gbc

.PHONY: all both checktext clean distclean
