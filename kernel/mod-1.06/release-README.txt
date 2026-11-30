EZ Flash Jr kernel 1.06 mod @VERSION@
=================================

A kernel for the EZ Flash Junior, built from EZ Flash's 1.06 kernel source
with this project's fixes and features. What it changes, and the source, is
at https://github.com/lukesau/ezgb (kernel/mod-1.06, commit @COMMIT@).

The Jr loads ezgb.dat from the microSD card at every power-on. Changing the
kernel is changing that file, and putting the old file back undoes it. No
firmware updater is involved.


1. Pick a file
--------------

  @NAME@-en.dat   English, with the 12px font
  @NAME@-zh.dat   English and Chinese file names

Both are whole kernels, not patches.


2. Install
----------

  1. Keep a copy of the ezgb.dat that is on the card's root now.
  2. Copy the file you picked to the card's root and name it ezgb.dat.
  3. Power on. The HELP tab shows MOD @VERSION@.

To go back, put your copy of the old ezgb.dat on the card again.

Settings are kept in EZGB.CFG on the card's root, and the recent list and
save backups in /SAVER, as the stock kernel has them.


3. What it runs on
------------------

It has run on an FW5 cart with this project's firmware mod. On a cart with
EZ Flash's firmware it has not been tried: this kernel is larger than the
stock one (256 KB, or 512 KB with Chinese), and whether the stock loader
takes a file that size is not known. If the cart does not start with it,
put the old ezgb.dat back.


4. Checksums
------------

@KERNELS@

  macOS:    md5 ezgb.dat
  Linux:    md5sum ezgb.dat
  Windows:  certutil -hashfile ezgb.dat MD5


5. Firmware
-----------

A firmware updater rewrites the cart's FPGA configuration. One that is
interrupted, or built for another cart, can leave the cart starting from
its fallback image only. Run one on full batteries and do not switch off
until it says it is done.

@FIRMWARE@
