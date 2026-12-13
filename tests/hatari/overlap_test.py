#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""Another program's window over ECal's under a multitasking AES (FreeMiNT
with XaAES, common/tests/xaaes/run.py): what ECal draws outside a WM_REDRAW,
during a press or a drag, goes through its window's rectangle list
(win.c's win_each_rect), never over the other window (the hub, 13 Dec 2026:
EUpdate painted its list over a window on top of it).

COVERWIN.PRG (tests/hatari/coverwin.c, make coverwin) is the other
program: its window, filled with one colour, lies under ECal's until the
pointer comes into its trigger while a button is held on ECal's, then
comes on top. Two cases, each its own boot:

  button  a toolbar button (Year) held, the cover coming up over part of
          it while held, let go over it: the held look's two flips
          (win.c's held_flip);
  drag    an event dragged in the month view across the cover's place,
          the cover topped on the way, the repeating event's question
          cancelled (views.c's drag_event's frame; the divider's line goes
          the same way).

Each: the cover came up ("COVER topped"), its work area is one colour in
each shot it is on top in (held, after), the last one among them, and no
CRASH.LOG.

What XaAES lets happen: a press on a window not on top only tops it; a
window topped while ECal holds the screen (a drag's BEG_UPDATE) comes up
when ECal lets go; one topped while a toolbar button is held ends the
press. So the faulty builds (2.67 and before) pass here too: the case
keeps the rectangle-list path under the AES it runs on, the press and the
drag working with it.

    tests/hatari/overlap_test.py WORK [--case button|drag|all]
"""
import argparse
import glob
import os
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(__file__))
import ui_tour  # noqa: E402
from rig import machines  # noqa: E402

ROOT = ui_tour.ROOT
RUN = os.path.join(ROOT, "common", "tests", "xaaes", "run.py")
CASES = {
    # the cover's outside x y w h, then its trigger x y w h; the steps
    "button": ("460 50 150 150 438 75 14 4", "hold 445 63 445 77 40 250;wait 3;shot"),
    "drag": ("330 250 200 200 400 280 40 40", "hold 270 296 500 296 20 200;wait 3;click 434 305;wait 2;click 434 305;wait 3;move 100 400;wait 2;move 420 300;wait 3;shot"),
}
fails = []


def check(what, ok):
    print(("  ok   " if ok else "  FAIL ") + what)
    if not ok:
        fails.append(what)


def cover_clean(shot, area):
    """the cover's work area all one colour (the pointer's square left out);
    None where the cover isn't on top in the shot (mostly not its green)"""
    from PIL import Image
    im = Image.open(shot).convert("RGB")
    px = im.load()
    x, y, w, h = area
    seen = {}
    for yy in range(y + 2, y + h - 2):
        for xx in range(x + 2, x + w - 2):
            c = px[xx, yy]
            seen[c] = seen.get(c, 0) + 1
    main = max(seen, key=seen.get)
    if main != (0, 255, 0):
        return None, 0
    other = sum(n for c, n in seen.items() if c != main)
    return other <= 16 * 16, other     # (the pointer, if it lies there)


def run_case(work, name):
    cover, steps = CASES[name]
    w = os.path.join(work, name)
    f = os.path.join(work, name + "-files")
    shutil.rmtree(w, ignore_errors=True)
    shutil.rmtree(f, ignore_errors=True)
    os.makedirs(f)
    ui_tour.seed(f, english=True)
    shutil.copy(machines.ci_path(os.path.join(ROOT, "binary"), "ecal.prg"), os.path.join(f, "ECAL.PRG"))
    shutil.copy(machines.ci_path(os.path.join(ROOT, "binary"), "tls.ovl"), os.path.join(f, "tls.ovl"))
    shutil.copy(os.path.join(ROOT, "build", "COVERWIN.PRG"), os.path.join(f, "COVERWIN.PRG"))
    with open(os.path.join(f, "COVER.TXT"), "w") as fh:
        fh.write(cover)
    copies = [os.path.join(f, n) for n in ("COVERWIN.PRG", "COVER.TXT", "tls.ovl", "ecal.inf", "ecal.key", "cache")]
    cmd = [sys.executable, RUN, w, machines.emutos(), os.path.join(f, "ECAL.PRG"), "--copy"] + copies + [
        "--cnf", "run c:\\COVERWIN.PRG", "--display", ":97", "--wait", "60",
        "--steps", "until COVER open 120;wait 10;" + steps]
    print("%s: %s" % (name, " ".join(cmd[-1:])), flush=True)
    p = subprocess.run(cmd)
    check("%s: run.py's steps done" % name, p.returncode == 0)
    log = open(os.path.join(w, "hatari.log"), errors="replace").read()
    check("%s: the cover came up over ECal's window" % name, "COVER topped" in log)
    area = None
    for line in log.splitlines():
        if line.startswith("COVER open "):
            area = tuple(int(v) for v in line.split()[2:6])
    shots = sorted(glob.glob(os.path.join(w, "shots", "*.png")))
    check("%s: two shots (held, after)" % name, area is not None and len(shots) >= 2)
    if area:
        for s in shots:
            ok, n = cover_clean(s, area)
            if ok is None:
                print("  --   %s: %s: the cover not on top in it (XaAES brings it up when ECal lets go)"
                      % (name, os.path.basename(s)))
                continue
            check("%s: nothing of ECal's over the cover in %s (%d pixels off)" % (name, os.path.basename(s), n), ok)
        last = cover_clean(shots[-1], area)[0] if shots else None
        check("%s: the cover on top in the last shot" % name, last is not None)
    crash = [x for x in glob.glob(os.path.join(w, "out", "*")) if os.path.basename(x).upper() == "CRASH.LOG"]
    check("%s: no CRASH.LOG" % name, not crash)
    shutil.rmtree(f, ignore_errors=True)
    shutil.rmtree(os.path.join(w, "hd"), ignore_errors=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("work")
    ap.add_argument("--case", default="all", choices=["all"] + sorted(CASES))
    a = ap.parse_args()
    work = os.path.abspath(a.work)
    os.makedirs(work, exist_ok=True)
    subprocess.run(["make", "-C", ROOT, "coverwin"], check=True, stdout=subprocess.DEVNULL)
    for name in (sorted(CASES) if a.case == "all" else [a.case]):
        run_case(work, name)
    print("overlap_test: %s" % ("FAIL: " + "; ".join(fails) if fails else "all ok"))
    sys.exit(1 if fails else 0)


if __name__ == "__main__":
    main()
