# ECal

<img src="docs/icon.png" width="96" align="right" alt="ECal icon: a white desk calendar with a red band and two grey rings at the top and grey day boxes, and a blue alarm clock in front of its lower right corner">

Every calendar you keep, on your Atari. ECal keeps iCloud, Fastmail, Nextcloud or any CalDAV calendar in step
with your Atari both ways, shows Google, holiday and sports feeds beside them, and reminds you of your events over
whatever you're doing: on an ST, STE, TT or Falcon, and on a FireBee or a Falcon with a CT60 or CT63.

**Highlights**

- **Your real calendars, not copies:** add an event on the Falcon and it's on your phone and computer a moment later;
  change it there and the Atari has it at the next refresh. iCloud, Fastmail, Nextcloud, Synology, Yahoo or any CalDAV server.
- **Reminders that find you:** the accessory pops them up over any GEM program, with its window closed, from the
  moment the desktop is up.
- **It looks after itself:** with its window shut it fetches what changed elsewhere a little at a time while the
  machine is idle, and stops the moment you touch the mouse.
- **A calendar you already know how to use:** day, week, month and year views laid out like the Mac's Calendar, each
  calendar in its own colour, today in red.
- **Secure on the Atari itself:** a TT, Falcon, CT60/CT63 or FireBee talks to iCloud on its own, with the Falcon's DSP
  doing the heavy maths; an ST or STE goes through the AERA Gateway.
- **Any repeat you can think of:** "the last Friday of every month", "every second Monday in March and September",
  "this one only" or "this and all future ones", as on your phone or Mac.
- **Subscriptions and invitations:** holidays, sports or a Google calendar's `.ics` address; invitations from EMail
  and people from EContact.
- **Hebrew, properly:** right to left, the Israeli keyboard, Hebrew dates beside the civil ones, and "every year
  on 12 Tishri".

ECal is the first calendar on the Atari to sync with iCloud.

![ECal's week view on a Falcon in 256 colours: a busy week of four calendars, Home, Work, Family and Atari club in red, olive, yellow and green, a fair all day for three days, and today's line at late morning](docs/showcase-week.png)

## Getting started

Download from **[Releases](https://github.com/whomper/ECal/releases/latest)** the package for your Atari:
`ecal-x.y.zip` for an ST, STE, TT or Falcon, or `ecal-x.y-firebee.zip` for a FireBee. Both hold the same names:

| File | What it is |
|---|---|
| `ECAL.ACC` / `ECAL.PRG` | the accessory, or the same as a program |
| `TLS.OVL`, `CACERT.PEM`, `ROOTS.DAT` | the Direct connection (TT, Falcon, FireBee), loaded only when used |
| `TLS060.OVL` | the same for a 68060 (CT60, CT63); not in the FireBee package |
| `ECAL.HYP`, `ECAL.REF` | the guide, opened by the Help key |
| `icons/` | ECal's desktop icon ([how](docs/GUIDE.md#the-desktop-icon)) |

1. Copy `ECAL.ACC` to the root of the boot drive, the rest to a folder of its own (it asks where).
2. On an ST or STE, set up the [AERA Gateway](https://github.com/whomper/AERA-Gateway) ([steps](docs/GUIDE.md#settings)).
3. Reboot, choose **E-Calendar** in the Desk menu; in **Settings...** give the Gateway or tick **Direct
   connection**, and the clock's time zone.
4. **Add account or calendar...** with an [app password](docs/GUIDE.md#app-passwords-icloud-fastmail-yahoo).
5. Press **Help** for the [guide](docs/GUIDE.md).

**Runs on:** an ST, STE, TT or Falcon, a Falcon with a CT60 or CT63, and a FireBee.

**Needs:** TOS 1.04 to 4.x, EmuTOS, FireTOS, MagiC or MiNT; ST medium or high, TT or Falcon resolution; 2 MB for the
accessory, 1 MB for `ECAL.PRG`; STinG or MiNTnet.

Everything ECal does, and how fast: [docs/FEATURES.md](docs/FEATURES.md).

## The Gateway

ECal connects by itself on a TT, a Falcon (a CT60 or CT63 too) or a FireBee. An ST or STE goes through
**[the AERA Gateway](https://github.com/whomper/AERA-Gateway)**, which makes the secure connections and trims big
feeds; the others can use it too, to save time. What it runs on and how to set it up: its [README](https://github.com/whomper/AERA-Gateway#readme).

## Building

```sh
sudo apt install gcc gcc-m68k-linux-gnu python3 zip   # Debian/Ubuntu; no MiNTLib needed
make                          # binary/: ECAL.ACC, ECAL.PRG and the files beside them
make firebee                  # binary/firebee/: the FireBee's ECAL.PRG and ECAL.ACC
make test                     # the core's unit tests, the fuzz inputs, the gateway's tests
make itest                    # against a local CalDAV server (Radicale)
```

Releases, the help file and the icons: [docs/DEVELOPING.md](docs/DEVELOPING.md).

## Source

```
src/      the calendar core: iCalendar, repeats, CalDAV, sync
ui/       the GEM program
common/   shared with the other AERA programs (AERA-Atari)
docs/     the user guide (ECAL.HYP's source); the rest of the tree in DEVELOPING.md
```

## Tests

ECal is tested on a real Falcon and in daily use there, and on the family's emulated machines: the ST, the TT,
the FireBee, a 68060 and MiNT. `make test`: dates, zones, iCalendar, every RFC 5545 repeat example, XML, and the core as ColdFire code under
qemu-m68k; the rest in [docs/DEVELOPING.md](docs/DEVELOPING.md#tests).

## Licence

GPL version 2 or later, without any warranty ([COPYING](COPYING)). Copyright (C) 2026 AERA | Erez Yaary.
Includes [BearSSL](common/third_party/bearssl) (MIT) and Mozilla's root certificates (MPL 2.0).

---

Part of **AERA** for Atari: [ECal](https://github.com/whomper/ECal) · [EContact](https://github.com/whomper/EContact) · [EMail](https://github.com/whomper/EMail) · [EFTP](https://github.com/whomper/EFTP) · [EHypView](https://github.com/whomper/EHypView) · [ClaudeST](https://github.com/whomper/ClaudeST) · [EWeb](https://github.com/whomper/EWeb) · [EUpdate](https://github.com/whomper/EUpdate) · [EPDF](https://github.com/whomper/EPDF) · [EBackup](https://github.com/whomper/EBackup) · [EPlay](https://github.com/whomper/EPlay) · [EVideo](https://github.com/whomper/EVideo) · 8-bit: [EDOS](https://github.com/whomper/EDOS) · [EFTP_XL](https://github.com/whomper/EFTP_XL) · Gateway: [AERA-Gateway](https://github.com/whomper/AERA-Gateway)
