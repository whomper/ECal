#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""Ticks and pop-ups act on the release over them, as buttons do (C7, the
guidelines 5.8; decided 10 Dec 2026). In a new event:

  - all-day pressed and dragged off before the release: still unticked;
  - Alert pressed and dragged down onto where its list would be: no list
    opened, so nothing picked (on the press it opened and the release
    picked a row);
  - all-day clicked: ticked;
  - Repeat clicked: its list opens on the release, and a click on the row
    under the ticked one picks it.

The event saved is all-day, repeats, and has no alert.

    tests/hatari/press_test.py WORK [--machine Falcon|TT|ST:mono|...] [--acc]
"""
import argparse
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(__file__))
import ui_tour  # noqa: E402
from notes_test import open_cache  # noqa: E402
from rig import Rig, K, SCAN, add_machine, machines  # noqa: E402

fails = []


def check(what, ok):
    print(("  ok   " if ok else "  FAIL ") + what)
    if not ok:
        fails.append(what)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("work")
    add_machine(ap, "Falcon")
    ap.add_argument("--acc", action="store_true", help="ECal as the accessory")
    a = ap.parse_args()
    work = os.path.abspath(a.work)
    shutil.rmtree(work, ignore_errors=True)
    hd = os.path.join(work, "hd")
    os.makedirs(hd)
    if a.acc:
        shutil.copy(machines.ci_path(os.path.join(ui_tour.ROOT, "binary"), "ecal.acc"), os.path.join(hd, "ecal.acc"))
        top = os.path.join(hd, "ecal")
        os.makedirs(top)
    else:
        shutil.copy(machines.ci_path(os.path.join(ui_tour.ROOT, "binary"), "ecal.prg"), os.path.join(hd, "ecal.prg"))
        top = hd
    ui_tour.seed(top, english=True)
    r = Rig(work, a.machine, auto=None if a.acc else "C:\\ecal.prg")
    # the new event's all-day tick, Repeat and Alert (640 by 400 the
    # dialog sits higher than on 640 by 480)
    mono = r.machine.screen == "mono"
    tick = (183, 137) if mono else (183, 169)
    rep = (280, 217) if mono else (280, 257)
    alert = (280, 257) if mono else (280, 301)
    try:
        r.wait(16)
        if a.acc:
            r.click(18, 8)
            r.wait(1)
            r.click(60, r.ecal_row())
            r.wait(6)
        r.key(SCAN["n"])                # a new event, the cursor in its Title
        r.wait(3)
        r.type("Press test")
        r.drag(tick[0], tick[1], 320, tick[1] + 60)     # off before the release
        r.wait(1)
        r.shot("1-tick-dragged-off")
        r.drag(alert[0], alert[1], alert[0], alert[1] + 40)  # down where its list would be
        r.wait(1)
        r.shot("2-alert-dragged-off")
        r.click(*tick)                  # ticked on the release
        r.wait(1)
        r.click(*rep)                   # its list, on the release
        r.wait(1)
        r.shot("3-repeat-open")
        r.click(rep[0], rep[1] + 18)    # the row under None
        r.wait(1)
        r.shot("4-picked")
        r.key(K["RETURN"])              # Add: saved
        r.wait(5)
    finally:
        r.stop()
    t = open_cache(top)
    check("the event saved", "SUMMARY:Press test" in t)
    ev = t[t.rfind("BEGIN:VEVENT", 0, t.find("SUMMARY:Press test")):]
    ev = ev[:ev.find("END:VEVENT")]
    check("all-day: ticked once, by the click (not by the press dragged off)", "DTSTART;VALUE=DATE:" in ev)
    check("no alert: a press dragged off Alert picked nothing", "BEGIN:VALARM" not in ev)
    check("repeats: Repeat's list opened on the release, a row picked", "RRULE:" in ev)
    crash = [f for d, _, fs in os.walk(hd) for f in fs if f.lower() == "crash.log"]
    check("no crash (CRASH.LOG)", not crash)
    print("screenshots in", os.path.join(work, "shots"))
    print("press test:", "all passed" if not fails else "%d failed" % len(fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
