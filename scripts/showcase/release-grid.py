#!/usr/bin/env python3
"""The release feature grid (docs/releases/k1.06-mod-N.M.png): two rows of
three shots of the 1.06 mod, taken as make-showcase-banner.py takes them.

    SAMEBOY_EZFLASH_JR_LOG=1 SHOWCASE_KERNEL=<kernel.gb> scripts/showcase/release-grid.py out.png

The kernel is a copy of the release ezgb.dat with the header's CGB flag set
($0143 = $80), which is the mode the firmware mod starts it in.
"""
import importlib.util, sys, os
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
spec = importlib.util.spec_from_file_location("b", ROOT + "/scripts/make-showcase-banner.py")
b = importlib.util.module_from_spec(spec); spec.loader.exec_module(b)
tap, Shot = b.tap, b.Shot
S, BIG = b.STARS, ["UI=12"]
b.SHOTS = [
    Shot("light", "", cfg=BIG, stars=S, steps=tap(b.DOWN, 2)),
    Shot("purple", "", cfg=BIG + ["THEME=4"], stars=S, steps=tap(b.DOWN, 3)),
    Shot("dv", "", cfg=["THEME=7", b.PINK] + BIG, stars=S, steps=tap(b.DOWN, 4)),
    Shot("themes", "", cfg=["COLORS=1E2A44,F2D7A0,E0A040", "THEME=6"] + BIG, steps=tap(b.SELECT) + tap(b.LEFT) + [("wait", 2.0)]),
    Shot("menu", "", cfg=["THEME=1"] + BIG, stars=S, steps=tap(b.DOWN, 3) + [("hold", b.A, 1.2), ("wait", 1.0)]),
    Shot("ezf", "", cfg=["UI=EZF"], stars=S, steps=tap(b.DOWN, 2)),
]
b.LAYOUT = [["light", "purple", "dv"], ["themes", "menu", "ezf"]]
b.main()
