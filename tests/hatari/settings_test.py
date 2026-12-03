#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""Settings' pages (the guidelines' Settings, decided 2 Dec 2026), in Hatari
with ECAL.PRG on a 640x480 screen:

    tests/hatari/settings_test.py WORK [--machine Falcon|TT]

- every page opened from General, and its picture kept; the fullest page
  (the one drawn lowest in the pages' area) found from them;
- every other page opened again from the fullest one: the pages' area as
  it was from General, nothing of the fullest page left behind;
- General as Settings opens, against General reached from the fullest page;
- ECAL.LOG (LOG=1): "Settings: 0 in the row above the buttons" each time
  (settings_crowded: no page's object in the row of air above Cancel and
  OK, or outside the pages' area).
Screenshots in WORK/shots.
"""
import argparse
import os
import re
import shutil
import sys

sys.path.insert(0, os.path.dirname(__file__))
import ui_tour  # noqa: E402
from rig import Rig, add_machine, machines  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
UNDO = 0x61
PAGES = ("General", "Events", "Time zones", "Refresh", "Contacts", "Gateway")
LIST_X, LIST_DY = 140, 40			# the list of pages at 640x480: its names 40 pixels apart
EDGE_X = 102					# a column inside the list, left of its names and of the band's word
fails = []


def check(what, ok):
    print(("  ok   " if ok else "  FAIL ") + what)
    if not ok:
        fails.append(what)


AREA = None


def place(work, name):
    """the dialog's place from a picture of it opened at General: down the list's left column, the dark
    runs are the band, General's bar and the dialog's lower edge. The list's first name is 40 pixels under
    the band's top, the pages' area from the band's foot to 34 pixels over the lower edge (the buttons and
    the row of air left out)"""
    from PIL import Image
    global AREA
    im = Image.open(os.path.join(work, "shots", name + ".png")).convert("L")
    runs, y = [], 40
    while y < im.size[1] and len(runs) < 3:
        if im.getpixel((EDGE_X, y)) < 64:
            y0 = y
            while y < im.size[1] and im.getpixel((EDGE_X, y)) < 64:
                y += 1
            if runs or y - y0 >= 14:	# the band first (the menu bar and the toolbar above it are thinner)
                runs.append((y0, y))
        y += 1
    band, _, edge = runs
    AREA = (205, band[1] + 2, 548, edge[0] - 34)
    return band[0] + 40


def area(work, name):
    from PIL import Image
    return Image.open(os.path.join(work, "shots", name + ".png")).convert("L").crop(AREA)


def differ(a, b):
    """the pixels of the pages' area that differ between two pictures"""
    pa, pb = a.load(), b.load()
    w, h = a.size
    return sum(1 for j in range(h) for i in range(w) if pa[i, j] != pb[i, j])


def ink(a):
    """how full a page is: the lowest row it draws in, then how much it draws (the pixels not of the
    dialog's background)"""
    bg = a.getpixel((a.size[0] - 4, a.size[1] - 4))
    px = a.load()
    rows = [j for j in range(a.size[1]) if any(px[i, j] != bg for i in range(a.size[0]))]
    return (max(rows) if rows else 0,
            sum(1 for j in range(a.size[1]) for i in range(a.size[0]) if px[i, j] != bg))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("work")
    add_machine(ap, "Falcon")
    a = ap.parse_args()
    work = os.path.abspath(a.work)
    shutil.rmtree(work, ignore_errors=True)
    hd = os.path.join(work, "hd")
    os.makedirs(hd)
    shutil.copy(machines.ci_path(os.path.join(ROOT, "binary"), "ecal.prg"), os.path.join(hd, "ecal.prg"))
    ui_tour.seed(hd, english=True)
    inf = machines.ci_path(hd, "ecal.inf")
    t = open(inf, "rb").read()
    t = re.sub(rb"(?m)^LOG=0", b"LOG=1", t) if re.search(rb"(?m)^LOG=", t) else \
        re.sub(rb"(\[OPTIONS\]\r?\n)", rb"\1LOG=1\r\n", t, count=1)
    open(inf, "wb").write(t)
    r = Rig(work, a.machine)

    y0 = [0]

    def page(i):
        r.click(LIST_X, y0[0] + i * LIST_DY)
        r.wait(1.5)

    opened = 0
    try:
        r.wait(20)
        r.ctrl(",")				# Settings, at General
        r.wait(3)
        opened += 1
        r.move(20, 470)				# the pointer out of the dialog for the picture of its place
        r.shot("0-place")
        y0[0] = place(work, "0-place")
        print("the list's first name at y %d, the pages' area %s" % (y0[0], AREA))
        r.move(LIST_X, y0[0])			# the pointer where the clicks leave it, out of the pages' area
        r.shot("0-fresh")
        for i in range(1, len(PAGES)):
            page(i)
            r.shot("1-%d" % i)
            page(0)				# back to General between pages
        r.shot("1-0")
        r.key(UNDO)
        r.wait(2)
        pics = {i: area(work, "1-%d" % i) for i in range(len(PAGES))}
        full = max(pics, key=lambda i: ink(pics[i]))
        print("the fullest page: %s" % PAGES[full])
        check("General back from the other pages as Settings opened it",
              differ(area(work, "0-fresh"), pics[0]) == 0)
        r.ctrl(",")
        r.wait(3)
        opened += 1
        for i in range(len(PAGES)):
            if i == full:
                continue
            page(full)
            page(i)
            r.shot("2-%d" % i)
            n = differ(pics[i], area(work, "2-%d" % i))
            check("%s from %s: as from General (%d pixels differ)" % (PAGES[i], PAGES[full], n), n == 0)
        page(0 if full else 1)
        page(full)
        r.shot("2-%d" % full)
        n = differ(pics[full], area(work, "2-%d" % full))
        check("%s again: as from General (%d pixels differ)" % (PAGES[full], n), n == 0)
        r.key(UNDO)
        r.wait(2)
        r.shot("3-end")
    finally:
        r.stop()
    log = open(machines.ci_path(hd, "ecal.log"), "rb").read().decode("latin-1")
    counts = [int(x) for x in re.findall(r"Settings: (\d+) in the row above the buttons", log)]
    check("ECAL.LOG: settings_crowded 0 each time Settings opened (%s)" % counts,
          len(counts) == opened and not any(counts))
    crash = [os.path.join(d, f) for d, _, fs in os.walk(hd) for f in fs if f.lower() == "crash.log"]
    check("no crash (CRASH.LOG)", not crash)
    print("settings test: " + ("all passed" if not fails else "%d failed" % len(fails)))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
