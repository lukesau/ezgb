# The save RAM write test ROM (README.md). Needs rgbds and Python 3.
#
#   make            savewrite.gb
#   make fault      savewrite-fault.gb: the B>A ODD test is built to fail,
#                   one even and one odd byte, to check that the test sees it
#   make clean

FONT := ../../../stage1/font/font8.txt

all: savewrite.gb
fault: savewrite-fault.gb

font.inc: $(FONT) ../page-switch/mkfont.py
	python3 ../page-switch/mkfont.py $(FONT) $@

savewrite.gb: savewrite.asm font.inc
	rgbasm -o savewrite.o savewrite.asm
	rgblink -o $@ -n savewrite.sym savewrite.o
	rgbfix -v -c -m 0x1B -r 3 -p 0xFF -t SAVEWRITE $@

savewrite-fault.gb: savewrite.asm font.inc
	rgbasm -D FAULT -o savewrite-fault.o savewrite.asm
	rgblink -o $@ savewrite-fault.o
	rgbfix -v -c -m 0x1B -r 3 -p 0xFF -t SAVEWRITE $@

clean:
	rm -f *.o *.gb *.sym font.inc

.PHONY: all fault clean
