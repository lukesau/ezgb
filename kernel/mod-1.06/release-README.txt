EZ Flash Jr kernel 1.06 mod @VERSION@
=================================

A kernel for the EZ Flash Junior, built from EZ Flash's 1.06 kernel source
with this project's fixes and features. What it changes, and the source, is
at https://github.com/lukesau/ezgb (kernel/mod-1.06, commit @COMMIT@).

The Jr loads ezgb.dat from the microSD card at every power-on. Changing the
kernel is changing that file, and putting the old file back undoes it. No
firmware updater is involved.


1. The file
-----------

  @NAME@.dat

It is a whole kernel, not a patch.


2. Install
----------

  1. Keep a copy of the ezgb.dat that is on the card's root now.
  2. Copy the file to the card's root and name it ezgb.dat.
  3. Power on. The HELP tab shows K1.06 MOD @VERSION@.

To go back, put your copy of the old ezgb.dat on the card again.

Settings are kept in EZGB.CFG on the card's root, and the recent list and
save backups in /SAVER, as the stock kernel has them.


3. What it runs on
------------------

It has run on two carts, one sold with FW4 and one with FW5, both updated
to FW6: with FW6 as EZ Flash released it, and with the firmware mod below.
It has also run on FW5 with this project's firmware mod 2.1. On FW4, and
on FW5 as EZ Flash released it, it has not been tried: this kernel is
larger than the stock one (256 KB). If the cart
does not start with it, put the old ezgb.dat back.

On a Game Boy Player, mod 1.0 of this kernel and FW6 mod 1.0 boot and play
games, with the Player's disc and with Game Boy Interface. A user reported
this in issue 16 on GitHub.

Some features need the firmware mod below: color themes and the color
picker, the jump past the boot ROM for color games, and a fast launch
that never loads the kernel. Without it the kernel shows what the console
and firmware can do and leaves the rest out.


4. Checksums
------------

@KERNELS@

  macOS:    md5 ezgb.dat
  Linux:    md5sum ezgb.dat
  Windows:  certutil -hashfile ezgb.dat MD5


5. Firmware
-----------

The firmware is optional and separate from the kernel. An updater is a
Game Boy program: copy it to the card, start it from the file list like a
game, follow what it says, and switch off when it is done. The boot splash
then shows the firmware mod's version. The HELP tab's first line has the
firmware number, such as FW6, and the mod's version after it with FW6 mod
1.2 or later. Earlier firmware mods don't give the kernel their version.

An updater rewrites the cart's FPGA configuration. It writes the second of
two images and never the first, so a write that is cut short leaves the
cart starting from the first, and the updater can be run again. What that
does not cover is an image that is written whole and starts, but cannot
read the card: then no updater can be started, and the cart needs a flash
programmer. Run it on the console's wall adapter if you have one, or on
full batteries, with a card the cart reads without trouble, and do not
switch off until it says it is done.

To go back, run EZ Flash's updater for the firmware you had.

If the cart has FW6, FW6 mod 1.2 is recommended. EZ Flash's FW6 and FW6
mod 1.0 lose a few bytes of every game they load when the card has 32 KB
clusters, and some games then crash. FW6 mod 1.1 and 1.2 fix it. This
kernel also avoids it, by loading in smaller pieces on an FW6 that gives no
version, except for a game that FW6 mod 1.0 fast launches: the firmware
loads that one itself. FW4 and FW5 load everything.

An updater is loaded like a game. On one of those two firmwares start it
from kernel 1.06 mod 1.2 or later, which loads it whole.

@FIRMWARE@
