# The stack test ROM (README.md). Needs rgbds and Python 3.
#
#   make            stacktest.gb
#   make fault      stacktest-fault.gb, built to fail
#   make clean

FONT := ../../../stage1/font/font8.txt

all: stacktest.gb
fault: stacktest-fault.gb

font.inc: $(FONT) ../page-switch/mkfont.py
	python3 ../page-switch/mkfont.py $(FONT) $@

stacktest.gb: stacktest.asm font.inc
	rgbasm -o stacktest.o stacktest.asm
	rgblink -p 0xFF -o $@ -n stacktest.sym stacktest.o
	rgbfix -v -c -m 0x03 -r 2 -p 0xFF -t STACKTEST $@

stacktest-fault.gb: stacktest.asm font.inc
	rgbasm -D FAULT -o stacktest-fault.o stacktest.asm
	rgblink -p 0xFF -o $@ stacktest-fault.o
	rgbfix -v -c -m 0x03 -r 2 -p 0xFF -t STACKTEST $@

clean:
	rm -f *.o *.gb *.sym font.inc

.PHONY: all fault clean
