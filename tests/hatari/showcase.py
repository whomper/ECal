#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""The showcase pictures (the guidelines 1.5, decided 10 Dec 2026): ECal at
its best, on the reference configuration, Falcon-4:256 with TOS 4.04 and
NVDI (AERA_WITH_NVDI=1; the owner's TOS image and NVDI, never in git), at
640 by 480, saved as palette PNGs:

    showcase-week.png   a full week of a busy calendar: four calendars in colour,
               a fair all day for three days, a club evening, invitees
    showcase-event.png  one of its events open: where, the people invited, notes

Everything in them is made here, names and addresses made up
(example.org). ECal fills the desk on its first start; the pointer goes to
the screen's corner before each picture.

    make shots      (AERA_WITH_NVDI=1 tests/hatari/showcase.py build/shots --update)

They land in WORK/shots; --update copies them into docs/.
"""
import argparse
import os
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from rig import Rig, K, SCAN, machines  # noqa: E402
import ui_tour  # noqa: E402

ROOT = ui_tour.ROOT
CORNER = (639, 479)
# a city where it is late morning when the picture is taken, so the week
# shows the working day and today's red line whatever the hour here
CITIES = ("Pacific/Honolulu", "America/Anchorage", "America/Los_Angeles", "America/Denver", "America/Chicago",
          "America/New_York", "America/Halifax", "America/Sao_Paulo", "Atlantic/Azores", "Europe/London",
          "Europe/Berlin", "Europe/Athens", "Africa/Nairobi", "Asia/Dubai", "Asia/Karachi", "Asia/Dhaka",
          "Asia/Bangkok", "Asia/Singapore", "Asia/Tokyo", "Australia/Sydney", "Pacific/Auckland")


def late_morning():
    from datetime import datetime
    from zoneinfo import ZoneInfo

    def off(z):
        t = datetime.now(ZoneInfo(z))
        return abs(t.hour * 60 + t.minute - 11 * 60)
    return min(CITIES, key=off)


def seed(hd):
    """the week the picture shows (this week, Sunday first), written by cal-cli"""
    d = os.path.join(hd, "seed")
    shutil.rmtree(d, ignore_errors=True)

    def cli(*a):
        subprocess.run([ui_tour.CLI, d] + list(a), check=True, stdout=subprocess.DEVNULL)

    now = time.time()
    sun = now - ((time.localtime(now).tm_wday + 1) % 7) * 86400

    def day(k, hhmm=None):
        s = time.strftime("%Y%m%d", time.localtime(sun + k * 86400))
        return s + "T" + hhmm if hhmm else s + "T0000"

    cli("zone", os.environ["TZ"])
    for name in ("Home", "Work", "Family", "Atari club"):
        cli("local", name)
    inf = machines.ci_path(d, "ecal.inf")      # (the week's first days are past: kept, as a busy user keeps them)
    with open(inf, newline="") as f:
        t = f.read()
    with open(inf, "w", newline="") as f:
        f.write(t.replace("PAST_DAYS=0\r\n", "PAST_DAYS=14\r\n"))
    HOME, WORK, FAMILY, CLUB = "0", "1", "2", "3"
    events = [
        (FAMILY, "Brunch", day(0, "1000"), "90", None),
        (HOME, "Cycling", day(0, "1400"), "120", None),
        (WORK, "Standup", day(1, "0915"), "15", "FREQ=WEEKLY;BYDAY=MO,TU,WE,TH,FR"),
        (WORK, "Planning", day(1, "1030"), "90", None),
        (HOME, "Gym", day(1, "1600"), "60", "FREQ=WEEKLY;BYDAY=MO,TH"),
        (HOME, "Dentist", day(2, "0800"), "45", None),
        (WORK, "Design", day(2, "1100"), "60", None),
        (WORK, "Client", day(2, "1430"), "45", None),
        (WORK, "Jo 1:1", day(3, "1000"), "30", "FREQ=WEEKLY"),
        (FAMILY, "Swimming", day(3, "1530"), "60", "FREQ=WEEKLY"),
        (CLUB, "Retro fair", day(4), "0", "FREQ=DAILY;COUNT=3"),
        (WORK, "Workshop", day(4, "1300"), "180", None),
        (WORK, "Release", day(5, "1000"), "60", None),
        (HOME, "Lunch", day(5, "1230"), "60", None),
        (FAMILY, "Football", day(6, "0900"), "90", None),
        (CLUB, "Meet-up", day(6, "1100"), "180", None),
        (FAMILY, "Mia's birthday", day(3), "0", "FREQ=YEARLY"),
    ]
    for cal, title, start, mins, rule in events:
        cli("add", cal, title, start, mins, *([rule] if rule else []))
    cli("invite", "Planning",
        "Jo Lee <jo@example.org>, Sam Taylor <sam.taylor@example.net>, Alex Morgan <alex.morgan@example.org>")
    cli("invite", "Design", "Jo Lee <jo@example.org>, Robin Park <robin@example.org>")
    cli("invite", "Lunch", "Alex Morgan <alex.morgan@example.org>")
    shutil.copy(machines.ci_path(d, "ecal.inf"), os.path.join(hd, "ecal.inf"))
    shutil.copy(machines.ci_path(d, "ecal.key"), os.path.join(hd, "ecal.key"))
    os.makedirs(os.path.join(hd, "cache"), exist_ok=True)
    for f in os.listdir(machines.ci_path(d, "cache")):
        shutil.copy(os.path.join(machines.ci_path(d, "cache"), f), os.path.join(hd, "cache", f.lower()))
    shutil.rmtree(d)
    inf = os.path.join(hd, "ecal.inf")
    with open(inf, newline="") as f:
        t = f.read()
    with open(inf, "w", newline="") as f:
        f.write(t.replace("HEBDATES=1", "HEBDATES=0") + "sync_open=0\r\n")


def palette_png(src, dst):
    from PIL import Image
    im = Image.open(src).convert("RGB")
    im.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).save(dst, optimize=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("work")
    ap.add_argument("--update", action="store_true", help="copy them into docs/")
    ap.add_argument("--display", default=":99")
    ap.add_argument("--event-at", default="170,230", help="x,y of Planning in the week (to open it)")
    a = ap.parse_args()
    if os.environ.get("AERA_WITH_NVDI") != "1":
        sys.exit("showcase: the reference configuration takes AERA_WITH_NVDI=1")
    work = os.path.abspath(a.work)
    shutil.rmtree(work, ignore_errors=True)
    hd = os.path.join(work, "hd")
    os.makedirs(hd)
    shutil.copy(machines.ci_path(os.path.join(ROOT, "binary"), "ecal.prg"), os.path.join(hd, "ecal.prg"))
    os.environ["TZ"] = late_morning()        # (the Atari's clock too: Hatari takes it from here)
    time.tzset()
    seed(hd)
    r = Rig(work, machines.ERZ_MACHINE, display=a.display)
    out = []
    try:
        time.sleep(20)
        r.key(SCAN["w"])
        time.sleep(3)
        r.key(K["HOME"])                # today's week
        time.sleep(3)
        r.key(SCAN["s"], shift=True, ctrl=True)     # the calendar list hidden: the days the whole width
        time.sleep(3)
        if a.event_at:                  # (before the pointer goes to the corner: Hatari moves the
            x, y = (int(v) for v in a.event_at.split(","))     # Atari's mouse by steps, the edge loses them)
            r.click(x, y, double=True)
            time.sleep(4)
            r.key(K["TAB"])             # Location
            r.type("Room 2, by the window", pace=0.06)
            r.click(360, 360)           # Notes
            time.sleep(0.5)
            r.type("The board's numbers first, then the release dates.", pace=0.05)
            r.click(260, 81)            # back to the title
            time.sleep(1)
            r.move(*CORNER)
            time.sleep(1)
            out.append(("event", r.shot("event-raw")))
            r.key(0x61)                 # Undo: closed as it was
            time.sleep(2)
        r.move(*CORNER)
        time.sleep(1)
        out.append(("week", r.shot("week-raw")))
    finally:
        r.stop()
        for d in (hd, hd + ".home"):    # (his TOS and NVDI stay out of what is kept)
            shutil.rmtree(d, ignore_errors=True)
    for name, raw in out:
        dst = os.path.join(work, "shots", "showcase-" + name + ".png")
        palette_png(raw, dst)
        print(dst)
        if a.update:
            shutil.copy(dst, os.path.join(ROOT, "docs", os.path.basename(dst)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
