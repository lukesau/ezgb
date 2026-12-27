# The write timing test ROM (README.md). Needs rgbds and Python 3.
#
#   make            writetiming.gb
#   make fake       writetiming-fake.gb: reads made-up numbers in place of the
#                   firmware's, to check the screen in an emulator
#   make clean

FONT := ../../../stage1/font/font8.txt

all: writetiming.gb
fake: writetiming-fake.gb

font.inc: $(FONT) ../page-switch/mkfont.py
	python3 ../page-switch/mkfont.py $(FONT) $@

writetiming.gb: writetiming.asm font.inc
	rgbasm -o writetiming.o writetiming.asm
	rgblink -o $@ -n writetiming.sym writetiming.o
	rgbfix -v -c -m 0x1B -r 3 -p 0xFF -t WRITETIMING $@

writetiming-fake.gb: writetiming.asm font.inc
	rgbasm -D FAKE -o writetiming-fake.o writetiming.asm
	rgblink -o $@ writetiming-fake.o
	rgbfix -v -c -m 0x1B -r 3 -p 0xFF -t WRITETIMING $@

clean:
	rm -f *.o *.gb *.sym font.inc

.PHONY: all fake clean
