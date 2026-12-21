#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""Inviting a person with no EContact, then typing with the People field in focus
(a tester's crash report, 21 Dec 2026: a bus error in the event dialog's key
handler, strlen of a field that has no text, as soon as a name was typed; fixed
by 2.55's typed_field check; this is its case, made from scratch).

New event, Add... (no EContact: the Invite dialog asks for an address), the
address typed and OK, then Tab to the People field and letters, Backspace and
Delete typed on it, then Esc. Passes when ECal still answers (the shots show the
dialog, then the month) and there is no CRASH.LOG.

    tests/hatari/invite_type_test.py WORK [--machine Falcon|TT|ST:mono|...] [--prg FILE]
"""
import argparse
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(__file__))
import ui_tour  # noqa: E402
from rig import Rig, K, SCAN, add_machine, machines  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
ADD_X, ADD_Y = 517, 125
MONO_ADD = (517, 103)
fails = []


def check(what, ok):
    print(("  ok   " if ok else "  FAIL ") + what)
    if not ok:
        fails.append(what)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("work")
    add_machine(ap, "Falcon")
    ap.add_argument("--prg", help="the program to try (default binary/ecal.prg)")
    a = ap.parse_args()
    work = os.path.abspath(a.work)
    shutil.rmtree(work, ignore_errors=True)
    hd = os.path.join(work, "hd")
    os.makedirs(hd)
    shutil.copy(a.prg or machines.ci_path(os.path.join(ROOT, "binary"), "ecal.prg"), os.path.join(hd, "ecal.prg"))
    ui_tour.seed(hd, english=True)
    r = Rig(work, a.machine, auto="C:\\ecal.prg")
    try:
        r.wait(20)
        r.key(SCAN["n"])			# a new event
        r.wait(2)
        r.type("Planning")
        r.shot("1-new")
        mono = r.machine.screen == "mono"
        r.click(*(MONO_ADD if mono else (ADD_X, ADD_Y)))	# Add...: no EContact, an address is asked for
        r.wait(4)
        r.shot("2-invite")
        r.type("bob@example.org")
        r.key(K["RETURN"])
        r.wait(3)
        r.shot("3-invited")
        r.key(K["TAB"])			# Location (Title, Location, People)
        r.key(K["TAB"])			# People
        r.wait(1)
        r.type("name")
        r.key(K["BACKSPACE"])
        r.key(K["DELETE"])
        r.wait(2)
        r.shot("4-typed")
        r.key(K["ESC"])			# the dialog away
        r.wait(3)
        r.shot("5-after")
    finally:
        r.stop()
    crash = [f for d, _, fs in os.walk(hd) for f in fs if f.lower() == "crash.log"]
    check("no crash (CRASH.LOG)", not crash)
    print("shots in", os.path.join(work, "shots"))
    print("invite type test:", "all passed" if not fails else "%d failed" % len(fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
