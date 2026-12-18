# The page switch test ROM (README.md). Needs rgbds and Python 3.
#
#   make            pagetest.gb
#   make fault      pagetest-fault.gb: banks 05, 09, 11 and 1F are built to
#                   fail, one column each, to check that the test sees it
#   make clean

FONT := ../../../stage1/font/font8.txt

all: pagetest.gb
fault: pagetest-fault.gb

font.inc: $(FONT) mkfont.py
	python3 mkfont.py $(FONT) $@

pagetest.gb: pagetest.asm font.inc
	rgbasm -o pagetest.o pagetest.asm
	rgblink -o $@ -n pagetest.sym pagetest.o
	rgbfix -v -c -m 0x1B -r 3 -p 0xFF -t PAGETEST $@

pagetest-fault.gb: pagetest.asm font.inc
	rgbasm -D FAULT -o pagetest-fault.o pagetest.asm
	rgblink -o $@ pagetest-fault.o
	rgbfix -v -c -m 0x1B -r 3 -p 0xFF -t PAGETEST $@

clean:
	rm -f *.o *.gb *.sym font.inc

.PHONY: all fault clean
