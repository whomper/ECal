#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""zone_test.py [WORK]: Settings > Time zones' pick list under XaAES.

ARAnyM's 68040 with FreeMiNT and XaAES (common/tests/aranym/run.py). EMail's
list of the same kind, built in the open Settings window's dialog tree, took
its program to a bus error on Cancel and OK (20 Dec 2026). ECal's list is a
box of its own (field.c's dlg_pick, drawn without a tree) over a Settings
window whose tree the engine keeps, and this is its case: Settings > Time
zones, the clock's zone chosen, the shown zone's list opened and left with Esc,
the clock's zone chosen again, OK in Settings, the program quit. The run passes only when
ECAL.LOG has ECal's own "quit: out of the AES" line (a bus error under XaAES
shows in an alert and no log) and the disk has no CRASH.LOG."""
import os
import shutil
import subprocess
import sys

here = os.path.dirname(os.path.abspath(__file__))
root = os.path.dirname(os.path.dirname(here))
sys.path.insert(0, os.path.join(root, "tests", "hatari"))
sys.path.insert(0, os.path.join(root, "common", "tools"))
import machines  # noqa: E402
import ui_tour  # noqa: E402

work = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else "/tmp/ecal-zone")
files = work.rstrip("/") + "-files"
shutil.rmtree(files, ignore_errors=True)
os.makedirs(files)
ui_tour.seed(files, english=True)
inf = os.path.join(files, "ecal.inf")
text = open(inf, newline="").read().replace("LOG=0", "LOG=1")     # ECAL.LOG for the quit line
open(inf, "w", newline="").write(text)
prg = os.path.join(files, "ECAL.PRG")
shutil.copy(machines.ci_path(os.path.join(root, "binary"), "ecal.prg"), prg)
shutil.copy(machines.ci_path(os.path.join(root, "binary"), "tls.ovl"), os.path.join(files, "tls.ovl"))
copies = [os.path.join(files, n) for n in ("tls.ovl", "ecal.inf", "ecal.key", "cache")]
# Options > Settings..., the Time zones page, the clock's zone (America/Los_Angeles chosen with
# Return), the shown zone's list opened and left with Esc, the clock's again (America/Vancouver),
# Settings' OK, ^Q
steps = ";".join([
    "wait 3", "click 300 8", "click 320 45", "wait 3", "click 230 273", "wait 2",
    "click 440 217", "wait 2", "click 300 171", "wait 1", "key Return", "wait 2",
    "click 440 305", "wait 2", "key Escape", "wait 2",
    "click 440 217", "wait 2", "click 300 189", "wait 1", "key Return", "wait 2",
    "click 575 401", "wait 3", "ctrl q", "wait 6"])
r = subprocess.run([sys.executable, os.path.join(root, "common", "tests", "aranym", "run.py"), work, prg,
                    "--copy"] + copies + ["--wait", "60", "--steps", steps,
                    "--expect-in", "ECAL.LOG", "quit: out of the AES"])
shutil.rmtree(files, ignore_errors=True)
sys.exit(r.returncode)
