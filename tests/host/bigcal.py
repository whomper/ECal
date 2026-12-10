#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""Calendars the size of a real one, for timing and for the reminder
queue: Work (250 events), Home (150), Family (60, 30 of them yearly
birthdays from long ago) and a 120-event calendar standing in for a
subscription, around today, with series, exceptions and alerts; and,
as real calendars have them (the guidelines 1.7, decided 10 Dec 2026),
invitations (an organiser, people invited, some still to answer, where
and long notes folded as servers send them), days away and conferences
over several days, and a flight through the night: about 640 events.

    bigcal.py OUTDIR [YYYYMMDD] [--big]   writes WORK.ICS HOME.ICS FAMILY.ICS SUBS.ICS

--big: a large calendar, about 1050 events, Work 500,
Home 350 and Family 200, the added ones spread over the year ahead with
alerts on most (the reminders' queue, sorted at the start, grows with
them).

Import each with cal-cli DIR import CAL FILE. The same seed always gives
the same events.
"""
import datetime as dt
import os
import random
import sys

big = "--big" in sys.argv
args = [x for x in sys.argv[1:] if x != "--big"]
out = args[0]
today = dt.date.today() if len(args) < 2 else dt.datetime.strptime(args[1], "%Y%m%d").date()
rnd = random.Random(1960)
TZ = "Asia/Jerusalem"
VTZ = """BEGIN:VTIMEZONE\r
TZID:Asia/Jerusalem\r
BEGIN:STANDARD\r
DTSTART:19701025T020000\r
RRULE:FREQ=YEARLY;BYMONTH=10;BYDAY=-1SU\r
TZOFFSETFROM:+0300\r
TZOFFSETTO:+0200\r
END:STANDARD\r
BEGIN:DAYLIGHT\r
DTSTART:19700327T020000\r
RRULE:FREQ=YEARLY;BYMONTH=3;BYDAY=FR;BYMONTHDAY=23,24,25,26,27,28,29\r
TZOFFSETFROM:+0200\r
TZOFFSETTO:+0300\r
END:DAYLIGHT\r
END:VTIMEZONE\r
"""


def stamp(d, h=0, m=0):
    return "%04d%02d%02dT%02d%02d00" % (d.year, d.month, d.day, h, m)


def alarm(mins):
    if mins is None:
        return ""
    sign = "-" if mins >= 0 else ""
    m = abs(mins)
    trig = ("P%dD" % (m // 1440)) if m and m % 1440 == 0 else ("PT%dH" % (m // 60) if m and m % 60 == 0 else "PT%dM" % m)
    if mins < 0:
        trig = "PT%dH" % (m // 60)
    return "BEGIN:VALARM\r\nACTION:DISPLAY\r\nDESCRIPTION:Reminder\r\nTRIGGER:%s%s\r\nEND:VALARM\r\n" % (sign, trig)


class Cal:
    def __init__(self, name):
        self.name, self.ev, self.n = name, [], 0

    def add(self, summary, start, mins=60, rrule=None, alert=None, allday=False, extra="", days=1):
        self.n += 1
        uid = "%s-%d@bigcal" % (self.name.lower(), self.n)
        if allday:
            when = "DTSTART;VALUE=DATE:%04d%02d%02d\r\nDTEND;VALUE=DATE:%s\r\n" % (
                start.year, start.month, start.day, (start + dt.timedelta(days=days)).strftime("%Y%m%d"))
        else:
            end = start + dt.timedelta(minutes=mins)
            when = "DTSTART;TZID=%s:%s\r\nDTEND;TZID=%s:%s\r\n" % (TZ, stamp(start, start.hour, start.minute),
                                                                   TZ, stamp(end, end.hour, end.minute))
        r = "RRULE:%s\r\n" % rrule if rrule else ""
        self.ev.append("BEGIN:VEVENT\r\nUID:%s\r\nDTSTAMP:20260101T000000Z\r\n%s%sSUMMARY:%s\r\n%s%sEND:VEVENT\r\n"
                       % (uid, when, r, summary, extra, alarm(alert)))
        return uid

    def write(self):
        with open(os.path.join(out, self.name.upper() + ".ICS"), "w", newline="") as f:
            f.write("BEGIN:VCALENDAR\r\nVERSION:2.0\r\nPRODID:bigcal\r\n" + VTZ + "".join(self.ev) + "END:VCALENDAR\r\n")


def fold(line):
    """a content line folded at 75 octets, as servers send long ones"""
    b = line.encode("utf-8")
    parts = []
    while len(b) > 75:
        cut = 75 if not parts else 74
        while cut and (b[cut] & 0xC0) == 0x80:
            cut -= 1
        parts.append(b[:cut])
        b = b[cut:]
    parts.append(b)
    return "\r\n ".join(x.decode("utf-8") for x in parts) + "\r\n"


# what real calendars have beside the above, from a generator of its own,
# so the events above stay as they were (corecheck, the speed pairs)
real = random.Random(1987)
PEOPLE = ["Jo Lee", "Sam Taylor", "Alex Morgan", "Robin Park", "Dana Cohen", "Chris Novak", "Lee Wong",
          "Maya Singh", "Tom Berg", "Noa Levi"]
ME = "mailto:me@example.org"


def invited(organiser=None, answer="ACCEPTED", n=3):
    who = real.sample(PEOPLE, n + 1)
    org = organiser or who[0]
    lines = ["ORGANIZER;CN=%s:mailto:%s@example.org" % (org, org.split()[0].lower())]
    for p in who[1:]:
        lines.append("ATTENDEE;CUTYPE=INDIVIDUAL;ROLE=REQ-PARTICIPANT;PARTSTAT=%s;CN=%s:mailto:%s@example.org"
                     % (real.choice(["ACCEPTED", "ACCEPTED", "TENTATIVE", "NEEDS-ACTION"]), p,
                        p.replace(" ", ".").lower()))
    lines.append("ATTENDEE;CUTYPE=INDIVIDUAL;ROLE=REQ-PARTICIPANT;PARTSTAT=%s;RSVP=TRUE;CN=Me:%s" % (answer, ME))
    return "".join(fold(x) for x in lines)


def at(day_off, h, m=0):
    d = today + dt.timedelta(days=day_off)
    return dt.datetime(d.year, d.month, d.day, h, m)


os.makedirs(out, exist_ok=True)
work = Cal("Work")
work.add("Standup", at(-120, 9, 15), 15, "FREQ=DAILY;BYDAY=SU,MO,TU,WE,TH", alert=5)
work.add("Team meeting", at(-300, 10), 60, "FREQ=WEEKLY;BYDAY=SU", alert=15)
work.add("One to one", at(-200, 14), 30, "FREQ=WEEKLY;INTERVAL=2;BYDAY=TU", alert=10)
work.add("Month-end report", at(-400, 17), 60, "FREQ=MONTHLY;BYDAY=MO,TU,WE,TH,FR;BYSETPOS=-1", alert=60)
uid = work.add("Design review", at(-60, 12), 60, "FREQ=WEEKLY;BYDAY=WE", alert=10)
# one occurrence moved, with its own alert
mv = today + dt.timedelta(days=(2 - today.weekday()) % 7)      # this week's Wednesday
work.ev.append("BEGIN:VEVENT\r\nUID:%s\r\nDTSTAMP:20260101T000000Z\r\nRECURRENCE-ID;TZID=%s:%s\r\n"
               "DTSTART;TZID=%s:%s\r\nDTEND;TZID=%s:%s\r\nSUMMARY:Design review (moved)\r\n%sEND:VEVENT\r\n"
               % (uid, TZ, stamp(mv, 12), TZ, stamp(mv, 15), TZ, stamp(mv, 16), alarm(30)))
while work.n < 250:
    off = rnd.randint(-90, 40)
    work.add("Meeting %d" % work.n, at(off, rnd.randint(8, 17), rnd.choice([0, 30])), rnd.choice([30, 60, 90]),
             alert=rnd.choice([None, None, 10, 15, 30]))
while big and work.n < 500:
    work.add("Planning %d" % work.n, at(rnd.randint(0, 365), rnd.randint(8, 17), rnd.choice([0, 30])),
             rnd.choice([30, 60]), alert=rnd.choice([None, 10, 15, 30]))
for i in range(40):     # invitations: ten still to answer
    off = real.randint(-30, 45)
    extra = invited(answer="NEEDS-ACTION" if i < 10 else "ACCEPTED", n=real.randint(2, 6))
    extra += fold("LOCATION:%s" % real.choice(["Room 2", "Room 4, second floor", "Video call",
                                                "The café on the corner", "Head office, Hall B"]))
    if i % 3 == 0:
        extra += fold("DESCRIPTION:Agenda: the numbers from last quarter\\, what the customers asked for\\, "
                      "and who takes which part of the release. Please read the notes from last time "
                      "before we meet\\; the link to them is in the team's shared folder.")
    work.add(real.choice(["Project sync", "Quarterly review", "Customer call", "Hiring panel", "Budget talk",
                          "Kick-off"]) + " %d" % i, at(off, real.randint(8, 16), real.choice([0, 30])),
             real.choice([30, 45, 60, 90]), alert=real.choice([None, 10, 15]), extra=extra)
work.add("Trade fair", today + dt.timedelta(days=real.randint(10, 20)), allday=True, days=3,
         extra=fold("LOCATION:Exhibition centre, Hall 5"))
work.add("Team offsite", today + dt.timedelta(days=real.randint(-20, -5)), allday=True, days=2,
         extra=invited(n=6))
work.write()

home = Cal("Home")
home.add("Gym", at(-500, 7), 45, "FREQ=WEEKLY;BYDAY=MO,TH", alert=30)
home.add("Rubbish out", at(-800, 20), 15, "FREQ=WEEKLY;BYDAY=TU", alert=0)
while home.n < 150:
    off = rnd.randint(-120, 60)
    home.add("Errand %d" % home.n, at(off, rnd.randint(9, 20)), 60, alert=rnd.choice([None, 60, 1440]))
while big and home.n < 350:
    home.add("Appointment %d" % home.n, at(rnd.randint(0, 365), rnd.randint(9, 20)), 60,
             alert=rnd.choice([None, 30, 60, 1440]))
for k in range(4):      # days away
    home.add(real.choice(["Holiday in the hills", "Trip to the coast", "Visiting friends", "Ski week"]),
             today + dt.timedelta(days=real.randint(-80, 120)), allday=True, days=real.randint(4, 10))
for k in range(2):      # a flight through the night, there and back
    d = at(real.randint(5, 60), 22, 30)
    home.add("Flight %d" % k, d, 460, alert=180, extra=fold("LOCATION:Terminal 3"))
home.write()

fam = Cal("Family")
for i in range(30):
    born = dt.date(rnd.randint(1950, 1995), rnd.randint(1, 12), rnd.randint(1, 28))
    fam.add("Birthday %d" % i, born, allday=True, rrule="FREQ=YEARLY", alert=rnd.choice([-540, 900, None]))
# two that always fall in the next days: on the day (9:00) and the day before
fam.add("Grandma's birthday", dt.date(1941, (today + dt.timedelta(days=3)).month, (today + dt.timedelta(days=3)).day),
        allday=True, rrule="FREQ=YEARLY", alert=-540)
fam.add("Uncle's birthday", dt.date(1958, (today + dt.timedelta(days=5)).month, (today + dt.timedelta(days=5)).day),
        allday=True, rrule="FREQ=YEARLY", alert=900)
while fam.n < 60:
    off = rnd.randint(-60, 60)
    fam.add("Family %d" % fam.n, at(off, rnd.randint(10, 19)), 120, alert=rnd.choice([None, 60]))
while big and fam.n < 200:
    fam.add("Visit %d" % fam.n, at(rnd.randint(0, 365), rnd.randint(10, 19)), 120, alert=rnd.choice([None, 60, 120]))
for k in range(2):      # school holidays
    fam.add("School holidays", today + dt.timedelta(days=real.randint(-40, 90)), allday=True,
            days=real.randint(7, 14))
fam.add("Swimming lesson", at(-90, 16, 30), 45, "FREQ=WEEKLY;BYDAY=WE;COUNT=30", alert=30,
        extra=invited(organiser="Swim school", n=1))
fam.write()

subs = Cal("Subs")
for i in range(120):
    off = rnd.randint(-100, 100)
    subs.add("Holiday %d" % i, today + dt.timedelta(days=off), allday=True)
subs.write()
print(out)
