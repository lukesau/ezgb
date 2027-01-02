# LoadTestA.gb and LoadTestB.gb: 256 KB of a known pattern, checked from bank 0
LCC = ../../../tools/gbdk-2020-4.5.0/gbdk/bin/lcc

all: LoadTestA.gb LoadTestB.gb loadtest-fault.gb

raw%.gb: loadtest.c
	$(LCC) -DSEED_$* -Wm-yn"LOADTEST$*" -o $@ $<

LoadTestA.gb: rawA.gb mk.py
	python3 mk.py $< $@ 0xA3
LoadTestB.gb: rawB.gb mk.py
	python3 mk.py $< $@ 0x5A
# the same ROM as A with two wrong bytes at the end of banks 1, 5, 9 and 13
loadtest-fault.gb: rawA.gb mk.py
	python3 mk.py $< $@ 0xA3 fault

clean:
	rm -f raw?.gb raw?.ihx raw?.map raw?.noi *.o *.lst *.sym *.asm LoadTest?.gb loadtest-fault.gb
