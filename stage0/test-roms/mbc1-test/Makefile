# The MBC1 test ROM (README.md). Needs rgbds and Python 3.
#
#   make            mbc1test.gb
#                   mbc5control.gb, the same test as an MBC5 game
#                   regtest.gb, the register test
#                   romcheck.gb, the ROM check
#                   causetest.gb, the cause test
#                   meastest.gb, the measurement (needs its firmware)
#   make fake       meastest-fake.gb: made-up numbers, to check the screens
#   make fault      mbc1test-fault.gb and regtest-fault.gb, built to fail
#   make clean

FONT := ../../../stage1/font/font8.txt

all: mbc1test.gb mbc5control.gb regtest.gb romcheck.gb causetest.gb meastest.gb
fake: meastest-fake.gb
fault: mbc1test-fault.gb regtest-fault.gb romcheck-fault.gb causetest-fault.gb

font.inc: $(FONT) ../page-switch/mkfont.py
	python3 ../page-switch/mkfont.py $(FONT) $@

mbc1test.gb: mbc1test.asm font.inc
	rgbasm -o mbc1test.o mbc1test.asm
	rgblink -p 0xFF -o $@ -n mbc1test.sym mbc1test.o
	rgbfix -v -c -m 0x03 -r 2 -p 0xFF -t MBC1TEST $@

mbc5control.gb: mbc1test.asm font.inc
	rgbasm -D MBC5 -o mbc5control.o mbc1test.asm
	rgblink -p 0xFF -o $@ mbc5control.o
	rgbfix -v -c -m 0x1B -r 2 -p 0xFF -t MBC5CTRL $@

regtest.gb: mbc1test.asm font.inc
	rgbasm -D REGTEST -o regtest.o mbc1test.asm
	rgblink -p 0xFF -o $@ regtest.o
	rgbfix -v -c -m 0x03 -r 2 -p 0xFF -t REGTEST $@

regtest-fault.gb: mbc1test.asm font.inc
	rgbasm -D REGTEST -D FAULT -o regtest-fault.o mbc1test.asm
	rgblink -p 0xFF -o $@ regtest-fault.o
	rgbfix -v -c -m 0x03 -r 2 -p 0xFF -t REGTEST $@

romcheck.gb: mbc1test.asm font.inc
	rgbasm -D ROMCHECK -o romcheck.o mbc1test.asm
	rgblink -p 0xFF -o $@ romcheck.o
	rgbfix -v -c -m 0x03 -r 2 -p 0xFF -t ROMCHECK $@

romcheck-fault.gb: mbc1test.asm font.inc
	rgbasm -D ROMCHECK -D FAULT -o romcheck-fault.o mbc1test.asm
	rgblink -p 0xFF -o $@ romcheck-fault.o
	rgbfix -v -c -m 0x03 -r 2 -p 0xFF -t ROMCHECK $@

causetest.gb: mbc1test.asm font.inc
	rgbasm -D ROMCHECK -D CAUSE -o causetest.o mbc1test.asm
	rgblink -p 0xFF -o $@ causetest.o
	rgbfix -v -c -m 0x03 -r 2 -p 0xFF -t CAUSETEST $@

causetest-fault.gb: mbc1test.asm font.inc
	rgbasm -D ROMCHECK -D CAUSE -D FAULT -o causetest-fault.o mbc1test.asm
	rgblink -p 0xFF -o $@ causetest-fault.o
	rgbfix -v -c -m 0x03 -r 2 -p 0xFF -t CAUSETEST $@

meastest.gb: mbc1test.asm font.inc
	rgbasm -D ROMCHECK -D CAUSE -D MEAS -o meastest.o mbc1test.asm
	rgblink -p 0xFF -o $@ -n meastest.sym meastest.o
	rgbfix -v -c -m 0x03 -r 2 -p 0xFF -t MEASTEST $@

meastest-fake.gb: mbc1test.asm font.inc
	rgbasm -D ROMCHECK -D CAUSE -D MEAS -D MEASFAKE -o meastest-fake.o mbc1test.asm
	rgblink -p 0xFF -o $@ meastest-fake.o
	rgbfix -v -c -m 0x03 -r 2 -p 0xFF -t MEASTEST $@

mbc1test-fault.gb: mbc1test.asm font.inc
	rgbasm -D FAULT -o mbc1test-fault.o mbc1test.asm
	rgblink -p 0xFF -o $@ mbc1test-fault.o
	rgbfix -v -c -m 0x03 -r 2 -p 0xFF -t MBC1TEST $@

clean:
	rm -f *.o *.gb *.sym font.inc

.PHONY: all fault fake clean
