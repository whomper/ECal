#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""One click on a window's arrow, one step (common's gem_emu.c, a2ec483;
the guidelines 5.1). TOS's own AES repeats a held click every 20 ms with
no delay, so on a fast Falcon a click moved the hours two steps.

In the week view's hours, with the timed build (its AESDONE lines name
each WM_ARROWED: "arrow 3" a line down, "arrow 1" a page down; its
SCROLLMS lines say how far each glide's step moved the hours):
  - one click on the down arrow: one line;
  - five short clicks (30 to 150 ms, about 0.5 s apart): one line each;
  - the arrow held about 1.5 s: several lines (ECal's own glide while the
    button is held, views_arrow: one WM_ARROWED, its count printed);
  - one click on the slider's track: one page.

    tests/hatari/arrow_test.py WORK [--machine Falcon-4:16|ST:mono] [--acc]
        [--bin build/prof20/bin]

ECAL.PRG by default; --acc ECAL.ACC from the Desk menu (ST-2: no
accessory on a 1 MB machine, guidelines 2.1).
"""
import argparse
import os
import random
import re
import shutil
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from rig import Rig, SCAN, add_machine, is_st, machines  # noqa: E402
import speed_test  # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
failed = 0


def check(ok, what):
    global failed
    print("%s %s" % ("ok  " if ok else "FAIL", what), flush=True)
    if not ok:
        failed += 1


def text(log):
    with open(log, errors="replace") as f:
        return f.read()


def quiet(log, secs=2.0, limit=60):
    """until the console has said nothing new for secs"""
    end, n, since = time.time() + limit, -1, time.time()
    while time.time() < end:
        m = len(text(log))
        if m != n:
            n, since = m, time.time()
        elif time.time() - since >= secs:
            return
        time.sleep(0.25)


def arrows(log, pos):
    """the WM_ARROWED answered since pos: their parts (0-1 a page, 2-3 a line)"""
    return [int(a) for a in re.findall(r"AESDONE \d+ ms arrow (\d)", text(log)[pos:])]


def moved(log, pos):
    """the pixels the hours moved since pos, by the glide's steps"""
    return sum(abs(int(b)) for b in re.findall(r"SCROLLMS \S+ by (-?\d+)", text(log)[pos:]))


def scroll_bar(r):
    """the window's vertical bar: x, the up arrow's y, the down arrow's y and
    a point of the track off the slider (the hatched part)"""
    from PIL import Image
    im = Image.open(r.shot("_bar")).convert("L")
    w, h = im.size
    px = im.load()
    x = w - 12                       # (the bar: the window on the whole desk, its last column)
    up, down = (72, h - 37) if h == 480 else (66, h - 28)   # (Falcon 640x480; 640x400 mono)
    # the track between the arrows: hatched where it is not the slider
    ys = range(up + 12, down - 10)
    hatched = [y for y in ys if any(px[x + d, y] < 128 for d in (-3, -2, -1, 0, 1, 2, 3)) and
               any(px[x + d, y] >= 128 for d in (-3, -2, -1, 0, 1, 2, 3))]
    runs, cur = [], []
    for y in hatched:
        if cur and y != cur[-1] + 1:
            runs.append(cur)
            cur = []
        cur.append(y)
    if cur:
        runs.append(cur)
    best = max(runs, key=len) if runs else [up + 30]
    return x, up, down, best[len(best) // 2]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("work")
    add_machine(ap, "Falcon-4:16")
    ap.add_argument("--acc", action="store_true")
    ap.add_argument("--bin", default=os.path.join(ROOT, "build", "prof20", "bin"))
    ap.add_argument("--display", default=":99")
    ap.add_argument("--apart", type=float, default=0.5, help="seconds between the short clicks")
    a = ap.parse_args()
    hd = os.path.join(a.work, "hd")
    shutil.rmtree(a.work, ignore_errors=True)
    os.makedirs(hd)
    speed_test.seed(hd, a.work, a.acc)
    if a.acc:
        shutil.copy(machines.ci_path(a.bin, "ecal.acc"), machines.ci_path(hd, "ecal.acc"))
        auto = None
    else:
        shutil.copy(machines.ci_path(a.bin, "ecal.prg"), machines.ci_path(hd, "ecal/ecal.prg"))
        auto = "C:\\ecal\\ecal.prg"
    st = is_st(a.machine)
    log = os.path.join(a.work, "hatari.log")
    r = Rig(a.work, a.machine, display=a.display, auto=auto)
    print("%s, %s" % (a.machine, "ECAL.ACC" if a.acc else "ECAL.PRG"), flush=True)
    rnd = random.Random(5)
    try:
        time.sleep(40 if st else 25)
        if a.acc:
            r.click(18, 8)
            r.click(60, r.ecal_row())
            time.sleep(15)
        quiet(log, 3, 120)
        r.key(SCAN["w"])
        quiet(log, 3, 120)
        x, up, down, track = scroll_bar(r)
        print("the bar at x %d: up %d, down %d, the track %d" % (x, up, down, track), flush=True)
        if "AESPROF ECal" not in text(log):
            check(False, "a timed build (its AESPROF line): --bin build/prof20/bin")
            return

        def press(y, hold):
            r.move(x, y, 0.3)
            time.sleep(0.4)
            pos = len(text(log))
            r.xdo("mousedown", "1")
            time.sleep(hold)
            r.xdo("mouseup", "1")
            time.sleep(0.5)
            quiet(log, 2.0, 60)
            return pos

        pos = press(down, 0.08)
        got = arrows(log, pos)
        line = moved(log, pos)
        print("a line: %d pixels" % line, flush=True)
        check(got == [3] and line > 0, "one click on the down arrow: one line (%s)" % got)

        pos = len(text(log))
        holds = [rnd.uniform(0.03, 0.15) for _ in range(5)]
        r.move(x, up, 0.3)
        time.sleep(0.4)
        for hold in holds:
            r.xdo("mousedown", "1")
            time.sleep(hold)
            r.xdo("mouseup", "1")
            time.sleep(a.apart)
        quiet(log, 2.0, 60)
        got = arrows(log, pos)
        check(got == [2] * 5 and moved(log, pos) == 5 * line,
              "five short clicks on the up arrow (%s ms, %.1f s apart): one line each (%s)"
              % (", ".join("%d" % (h * 1000) for h in holds), a.apart, got))

        pos = press(down, 1.5)
        got = arrows(log, pos)
        lines = moved(log, pos) / float(line or 1)
        print("WM_ARROWED in a 1.5 s hold: %d; the hours moved %.1f lines" % (len(got), lines), flush=True)
        check(got and set(got) == {3} and lines >= 3, "the down arrow held 1.5 s: several lines (%.1f)" % lines)

        x2, up2, down2, track = scroll_bar(r)
        pos = press(track, 0.08)
        got = arrows(log, pos)
        check(len(got) == 1 and got[0] in (0, 1), "one click on the track (y %d): one page (%s)" % (track, got))
        r.shot("end")
    finally:
        r.stop()
        shutil.rmtree(os.path.join(a.work, "hd"), ignore_errors=True)
    print("%d failed" % failed)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
