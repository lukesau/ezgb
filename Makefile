# The stock software from source:
#
#   make                                the three stock kernels, both stock
#                                       stage1s and both updater programs
#                                       (INSTALL.md)
#   make compare                        that, then each against stock.sha1
#   make check BUILD_HOST=<host>        that, and both stock firmwares from the
#                                       Verilog (stage0-stock below)
#   make clean
#
# The firmware mod: stage1 into slot B, then the updater, in one step. Each
# step is stage0/tools/build-stage1-updater.sh; the build host runs s3patch
# (stage0/docs/setup.md). Outputs go in fpga/stage1/ (ignored).
#
#   make updaters BUILD_HOST=<host>     Update-fw4.gb and Update-fw5-0918.gb
#   make check-slotb BUILD_HOST=<host>  the stock stage1, built from source, in
#                                       stock slot B: must give stock's bitstream
#   make stage0 BUILD_HOST=<host>       slot B built from the readable Verilog
#                                       with ISE, proven equivalent to stock,
#                                       with stage1 in it: Update-fw4-ise.gb and
#                                       Update-fw5-0918-ise.gb (stage0/ise/README.md;
#                                       FW5 needs stage0/tools/fw5-prove.sh run first)
#   make stage0-stock BUILD_HOST=<host> the stock firmware from source: both
#                                       slot B images with the stock stage1 and
#                                       PicoBlaze programs, proven equivalent to
#                                       stock (fpga/ise/<fw>-stock-nopatch/proj/top.raw).
#                                       PROVE=0 skips the proof and needs no
#                                       file of EZ Flash's
#
#   make stage0-fw6 BUILD_HOST=<host>   the same for FW6:
#                                       Update-fw6-ise.gb, versioned by
#                                       stage1/VERSION.fw6. The proof needs its
#                                       export in fpga/fw6-1130 (stage0/fw6/README.md)
#   make stage0-fw7 BUILD_HOST=<host>   and FW7: Update-fw7-ise.gb, stage1/VERSION.fw7,
#                                       proven against EZ Flash's updater
#
# The 1.06 kernel, from EZ Flash's source, with GBDK-2020 4.5.0 in
# tools/gbdk-2020-4.5.0 (or GBDK2020=<its gbdk folder>):
#
#   make stock-1.06                     kernel/stock-1.06 as received
#   make mod-1.06                       kernel/mod-1.06, with this project's fixes
#   make mod-1.06 DEBUG=1               the same with the development checks, as ezgb-debug.dat
#   make dist-1.06                      its release folder, dist/k1.06-mod-<version>
#                                       (kernel/mod-1.06/tools/make-dist.sh)
#
# STAGE1=stock builds the updaters with the stock stage1 from source instead of
# ours; PATCHES=0 leaves the PicoBlaze programs stock.

MOD := $(shell sed -n 2p stage1/VERSION)
MOD6 := $(shell sed -n 2p stage1/VERSION.fw6)
MOD7 := $(shell sed -n 2p stage1/VERSION.fw7)
OUT := fpga/stage1
export STAGE1 PATCHES PROVE UPDATER BUILD_HOST

stock:
	$(MAKE) -C kernel/stock
	$(MAKE) -C stage1/decomp
	$(MAKE) -C stage0/updater

compare: stock
	@shasum -c stock.sha1 2>/dev/null || sha1sum -c stock.sha1

check: compare stage0-stock

clean:
	$(MAKE) -C kernel/stock clean
	$(MAKE) -C stage1/decomp clean
	$(MAKE) -C stage0/updater clean

updaters: $(OUT)/Update-fw4.gb $(OUT)/Update-fw5-0918.gb

$(OUT)/Update-fw4.gb: FORCE
	stage0/tools/build-stage1-updater.sh fw4 "To FW4-MOD $(MOD)" $@

$(OUT)/Update-fw5-0918.gb: FORCE
	stage0/tools/build-stage1-updater.sh fw5-0918 "To FW5-MOD $(MOD)" $@

stage0: $(OUT)/Update-fw4-ise.gb $(OUT)/Update-fw5-0918-ise.gb

$(OUT)/Update-fw4-ise.gb: FORCE
	stage0/tools/build-stage0.sh fw4 "FW4 ISE MOD $(MOD)" $@

$(OUT)/Update-fw5-0918-ise.gb: FORCE
	stage0/tools/build-stage0.sh fw5-0918 "FW5 ISE MOD $(MOD)" $@

stage0-fw6: $(OUT)/Update-fw6-ise.gb

$(OUT)/Update-fw6-ise.gb: FORCE
	VERSION_FILE=$(CURDIR)/stage1/VERSION.fw6 stage0/tools/build-stage0.sh fw6 "To FW6-MOD $(MOD6)" $@

stage0-fw7: $(OUT)/Update-fw7-ise.gb

$(OUT)/Update-fw7-ise.gb: FORCE
	VERSION_FILE=$(CURDIR)/stage1/VERSION.fw7 stage0/tools/build-stage0.sh fw7 "To FW7-MOD $(MOD7)" $@

GBDK2020 ?= $(CURDIR)/tools/gbdk-2020-4.5.0/gbdk

stock-1.06:
	$(MAKE) -C kernel/stock-1.06 GBDK=$(GBDK2020) LCC=$(GBDK2020)/bin/lcc both

mod-1.06:
	$(MAKE) -C kernel/mod-1.06 GBDK=$(GBDK2020) both

dist-1.06:
	GBDK2020=$(GBDK2020) kernel/mod-1.06/tools/make-dist.sh $(FIRMWARE)

stage0-stock:
	STAGE1=stock PATCHES=0 stage0/tools/build-stage0.sh fw4
	STAGE1=stock PATCHES=0 stage0/tools/build-stage0.sh fw5-0918

check-slotb:
	STAGE1=stock PATCHES=0 stage0/tools/build-stage1-updater.sh fw4
	STAGE1=stock PATCHES=0 stage0/tools/build-stage1-updater.sh fw5-0918

FORCE:
.PHONY: stock-1.06 mod-1.06 dist-1.06 stock compare check clean updaters check-slotb stage0 stage0-fw6 stage0-fw7 stage0-stock FORCE
