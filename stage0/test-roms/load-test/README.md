# Load test (LoadTestA.gb, LoadTestB.gb)

Checks that a game reaches the cart's memory whole. Written for
[issue 18](https://github.com/lukesau/ezgb/issues/18), where FW6 dropped
two bytes in every 64 KB of a game on cards with 32 KB clusters.

Each ROM is 256 KB, MBC5. Banks 1 to 15 hold a pattern in every byte,
`low ^ high*3 ^ bank*29 ^ seed`, so a byte that is missing, moved or left
over from another bank reads wrong. Bank 0 holds the program, which reads
all 245,760 bytes back and compares. A and B differ only in the seed
(`$A3` and `$5A`): run one after the other and bytes left in memory from
the first show up in the second.

The screen ends with `ALL BYTES OK`, or the first ten wrong bytes as
`bank:address expected GOT read` and the count of wrong bytes.

`loadtest-fault.gb` is A with the last two bytes of banks 1, 5, 9 and 13
wrong, the shape of the issue 18 fault, to see what a failure looks like.
In an emulator it shows 8 bytes wrong.

## Build

`make`, with GBDK 4.5.0 in `tools/gbdk-2020-4.5.0`. `loadtest.c` builds
bank 0 and `mk.py` adds the pattern and fixes the header.

| ROM | md5 |
|---|---|
| `LoadTestA.gb` | `75b7d3c2858dee9c324a88b5700a37eb` |
| `LoadTestB.gb` | `9416e4ab9ee8a5fb3873363b8898a7d7` |

The source was written on 2026-12-15 and put here on 2027-01-02; it
builds the same two ROMs that were used for the issue 18 tests.
