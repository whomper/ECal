#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""Esc stops the network (the AERA guidelines, 7.1): ECAL.ACC refreshes
through a "gateway" that takes the connection and never answers, as a
server can. Esc while the busy bee shows must end the wait at once, not
after the 60 s timeout, and ECal must carry on: a key typed meanwhile
(Ctrl+N, a new event) is not lost. TOS 1.04 and 4.04 give that key with the
kstate of when ECal reads it, without Control, which key_ctrl() makes
up for (the guidelines 3.2); EmuTOS keeps Control with the key, so
there it passes either way.

Hatari has no network card: FAKESTNG.PRG carries the Atari's TCP
connections over the emulated serial port to serial_bridge.py
(common/tools/machines.py's network()), as in net_test.py.

    tests/hatari/stop_test.py WORKDIR [--machine ST-2:mono|ST-2:med|...] [--flowing]

--flowing: the same Esc during a steady download (common d6df3b9f, 21 Dec 2026): the "gateway" answers
at once and sends a huge body without a pause, so no read ever comes back empty, and conn_stop used to
be looked at only then. Esc must end it within a few seconds, with ECal's "stopped" line in its log.
"""
import argparse
import os
import shutil
import socket
import subprocess
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(__file__))
import rig  # noqa: E402
from rig import K, machines  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
GW = 18181


def changed(a, b):
    """the share of the middle of the screen that differs: an alert box"""
    from PIL import Image, ImageChops
    x, y = Image.open(a).convert("RGB"), Image.open(b).convert("RGB")
    w, h = x.size
    box = (w // 4, h // 3, 3 * w // 4, 2 * h // 3)
    d = ImageChops.difference(x.crop(box), y.crop(box)).convert("L").point(lambda v: 255 if v else 0)
    return d.histogram()[255] / float((box[2] - box[0]) * (box[3] - box[1]))


def silent_server(stop):
    """takes connections and says nothing"""
    s = socket.socket()
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(("127.0.0.1", GW))
    s.listen(4)
    s.settimeout(0.5)
    held = []
    while not stop.is_set():
        try:
            c, _ = s.accept()
            held.append(c)
        except socket.timeout:
            pass
    for c in held:
        c.close()
    s.close()


def flowing_server(stop):
    """answers the first request at once with a body that never ends in practice (a megabyte a
    second more than the serial line takes), sent without a pause"""
    s = socket.socket()
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(("127.0.0.1", GW))
    s.listen(4)
    s.settimeout(0.5)
    conns = []

    def serve(c):
        try:
            c.settimeout(5)
            got = b""
            while b"\r\n\r\n" not in got:
                d = c.recv(4096)
                if not d:
                    return
                got += d
            c.sendall(b"HTTP/1.1 207 Multi-Status\r\nContent-Type: application/xml\r\n"
                      b"Content-Length: 900000000\r\n\r\n")
            chunk = b"<x>" + b"a" * 1000 + b"</x>\n"
            c.settimeout(None)
            while not stop.is_set():
                c.sendall(chunk)
        except OSError:
            pass
        finally:
            c.close()

    while not stop.is_set():
        try:
            c, _ = s.accept()
            conns.append(c)
            threading.Thread(target=serve, args=(c,), daemon=True).start()
        except socket.timeout:
            pass
    s.close()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("work")
    ap.add_argument("--flowing", action="store_true", help="Esc during a steady download")
    rig.add_machine(ap, "ST-2")
    a = ap.parse_args()
    work = os.path.abspath(a.work)
    shutil.rmtree(work, ignore_errors=True)
    hd = os.path.join(work, "hd")
    os.makedirs(os.path.join(hd, "AUTO"))
    os.makedirs(os.path.join(hd, "ecal"))
    fails = []

    def check(what, ok):
        print(("  ok   " if ok else "  FAIL ") + what)
        if not ok:
            fails.append(what)

    stop = threading.Event()
    threading.Thread(target=flowing_server if a.flowing else silent_server, args=(stop,), daemon=True).start()
    shutil.copy(machines.ci_path(os.path.join(ROOT, "binary"), "ecal.acc"), os.path.join(hd, "ecal.acc"))
    with open(os.path.join(hd, "ecal", "ecal.inf"), "w", newline="") as f:
        f.write("home_tz=Asia/Jerusalem\r\nview_tz=Asia/Jerusalem\r\ngate=127.0.0.1\r\ngateport=%d\r\n"
                "sync_open=1\r\nlog=1\r\n[account]\r\nname=Server\r\nkind=0\r\n"
                "url=http://127.0.0.1:15232/\r\nuser=alice\r\npass=wonderland\r\n" % GW)
    r = rig.Rig(work, a.machine, network=True, auto=None)
    try:
        time.sleep(18)
        r.click(18, 8)                  # the Desk menu: ECal, which refreshes at once
        time.sleep(1)
        r.click(60, r.ecal_row())
        time.sleep(12)                  # connected, and waiting for the answer
        waiting = r.shot("s1-waiting")
        r.ctrl("n")                     # typed while busy: kept for afterwards
        time.sleep(0.5)
        r.key(K["ESC"])
        pressed = time.time()
        stopped = None
        while time.time() - pressed < 50 and stopped is None:
            time.sleep(1)
            log = machines.ci_path(hd, "ecal/ecal.log")
            text = open(log, encoding="latin-1").read() if os.path.exists(log) else ""
            if "stopped" in text:
                stopped = time.time() - pressed
        stopped_shot = r.shot("s2-stopped")
        check("Esc ended the %s (%s)" % ("download" if a.flowing else "wait",
                                         "%.0f s" % stopped if stopped is not None else "not at all"),
              stopped is not None and stopped < (6 if a.flowing else 15))
        r.key(K["RETURN"])              # the alert that says so, if any
        time.sleep(3)
        new_event = r.shot("s3-new-event")
    finally:
        r.stop()
        stop.set()
    log = machines.ci_path(hd, "ecal/ecal.log")
    text = open(log, encoding="latin-1").read() if os.path.exists(log) else ""
    check("no timeout", "timed out" not in text)
    if a.flowing:
        print("screenshots in", os.path.join(work, "shots"))
        print("stop test (flowing):", "all passed" if not fails else "%d failed" % len(fails))
        return 1 if fails else 0
    check("Ctrl+N typed meanwhile opened New Event (its alert: no calendar to add to)",
          changed(waiting, new_event) > 0.05 and changed(stopped_shot, new_event) > 0.05)
    print("screenshots in", os.path.join(work, "shots"))
    print("stop test:", "all passed" if not fails else "%d failed" % len(fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
