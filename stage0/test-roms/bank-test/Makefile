# The bank test ROM (README.md). Needs rgbds and Python 3.
#
#   make            banktest.gb
#   make fault      banktest-fault.gb, built to fail
#   make clean

FONT := ../../../stage1/font/font8.txt

all: banktest.gb
fault: banktest-fault.gb

font.inc: $(FONT) ../page-switch/mkfont.py
	python3 ../page-switch/mkfont.py $(FONT) $@

bank0.gb: banktest.asm font.inc
	rgbasm -o banktest.o banktest.asm
	rgblink -o $@ -n banktest.sym banktest.o

banktest.gb: bank0.gb mkrom.py
	python3 mkrom.py bank0.gb $@
	rgbfix -v -c -m 0x1B -r 3 -p 0xFF -t BANKTEST $@
	python3 mkrom.py --sum $@

banktest-fault.gb: bank0.gb mkrom.py
	python3 mkrom.py bank0.gb $@ --fault
	rgbfix -v -c -m 0x1B -r 3 -p 0xFF -t BANKTEST $@
	python3 mkrom.py --sum $@ --fault

clean:
	rm -f *.o *.gb *.sym font.inc

.PHONY: all fault clean
