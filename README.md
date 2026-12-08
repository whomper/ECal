# ECal

<img src="docs/icon.png" width="96" align="right" alt="ECal icon: a white desk calendar with a red band and two grey rings at the top and grey day boxes, and a blue alarm clock in front of its lower right corner">

A calendar for the Atari ST, STE, TT, Falcon and FireBee: a GEM desk accessory that syncs with iCloud and
any CalDAV server.

**Highlights**

- **Like the Mac's Calendar:** day, week, month and year views, each calendar in its own colour.
- **iCloud and CalDAV** (Fastmail, Nextcloud, Radicale...) synced both ways, `.ics` subscriptions, and calendars kept on the Atari.
- **Every repeat** RFC 5545 has, with "only this one" or "all future ones" edits.
- **Invitations and reminders:** people invited by name from [EContact](https://github.com/whomper/EContact); reminders over any program, synced with the window closed.
- **At home in GEM:** accessory (2 MB) or program, right-click menus, drag and drop, iconify; dialogs in windows under MiNT and MagiC.
- **Every Atari, the FireBee too:** one package for the ST, STE, TT and Falcon, one built for the FireBee's ColdFire.
- **Secure:** TLS 1.2 on the TT, Falcon and FireBee, the Falcon's DSP helping; the ST and STE through the Gateway.
- **Fast on a stock machine:** the week view in about half a second on a 16 MHz Falcon, 1.5 s on an 8 MHz ST.
- **Hebrew** throughout: right to left, the Israeli keyboard (F10), Hebrew dates and repeats.
- **Time zones, offline, TT RAM and GDOS fonts.**

![ECal's month view on a Falcon in 256 colours: the Home, Work and Family calendars in red, olive and yellow, the calendar list and a small month on the left](docs/month.png)

## Getting started

Download from **[Releases](https://github.com/whomper/ECal/releases/latest)** the package for your Atari:
`ECAL-x.y.zip` for an ST, STE, TT or Falcon, or
`ECAL-x.y-FIREBEE.ZIP` for a FireBee. Both hold the same names:

| File | What it is |
|---|---|
| `ECAL.ACC` / `ECAL.PRG` | the accessory, or the same as a program (the FireBee's made for its ColdFire) |
| `TLS.OVL`, `CACERT.PEM`, `ROOTS.DAT` | the Direct connection (TT, Falcon, FireBee), loaded only when used |
| `TLS060.OVL` | the same for a 68060 (CT60, CT63), loaded there in place of `TLS.OVL`; not in the FireBee package |
| `ECAL.HYP`, `ECAL.REF` | the guide, opened by the Help key |
| `icons/` | ECal's desktop icon ([how](docs/GUIDE.md#the-desktop-icon)) |

1. Copy `ECAL.ACC` to the root of the boot drive, the rest to a folder of its own (it asks where).
2. On an ST or STE, set up the Gateway on a Raspberry Pi ([steps](docs/GUIDE.md#settings)).
3. Reboot, choose **E-Calendar** in the Desk menu; in **Settings...** give the Gateway or tick **Direct
   connection**, and the clock's time zone.
4. **Add account or calendar...** with an [app password](docs/GUIDE.md#app-passwords-icloud-fastmail-yahoo).
5. Press **Help** for the [guide](docs/GUIDE.md).

**Needs:** TOS 1.04 to 4.x, EmuTOS, FireTOS, MagiC or MiNT; ST medium or high, TT or Falcon resolution; 2 MB for the
accessory, 1 MB for `ECAL.PRG`; STinG or MiNTnet.
Under TOS, `FOLDR100.PRG` first in `AUTO`; STinG's Delay set to the machine ([why](docs/GUIDE.md#installing)).

Everything ECal does, and how fast: [docs/FEATURES.md](docs/FEATURES.md).

## The Gateway

ECal connects by itself on a Falcon, TT or FireBee. An ST or STE goes through
**[AERA-Gateway](https://github.com/whomper/AERA-Gateway)**, a small service on a Raspberry Pi or in Docker that makes
the secure connections and trims big feeds (optional on the others): its [README](https://github.com/whomper/AERA-Gateway#readme).

## Building

```sh
sudo apt install gcc gcc-m68k-linux-gnu python3 zip   # Debian/Ubuntu; no MiNTLib needed
make                          # binary/: ECAL.ACC, ECAL.PRG, TLS.OVL, TLS060.OVL (a 68060's), TLSFB.OVL (the FireBee's TLS.OVL), CACERT.PEM, ROOTS.DAT
make firebee                  # binary/firebee/: the FireBee's ECAL.PRG and ECAL.ACC (common's mkfirebee.py)
make test                     # the core's unit tests, the fuzz inputs, the gateway's tests
make itest                    # against a local CalDAV server (Radicale)
make dist HCP=/path/to/hcp    # dist/: a release's files and ECAL-x.y.zip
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

`make test`: dates, zones, iCalendar, every RFC 5545 repeat example, XML, and the core as ColdFire code under
qemu-m68k against the host's; the rest in [docs/DEVELOPING.md](docs/DEVELOPING.md#tests).

## Licence

GPL version 2 or later, without any warranty ([COPYING](COPYING)). Copyright (C) 2026 AERA | Erez Yaary.
Includes [BearSSL](common/third_party/bearssl) (MIT) and Mozilla's root certificates (MPL 2.0).

---

Part of **AERA** for Atari: [ECal](https://github.com/whomper/ECal) · [EContact](https://github.com/whomper/EContact) · [EMail](https://github.com/whomper/EMail) · [EFTP](https://github.com/whomper/EFTP) · [EHypView](https://github.com/whomper/EHypView) · [ClaudeST](https://github.com/whomper/ClaudeST) · [EWeb](https://github.com/whomper/EWeb) · [EUpdate](https://github.com/whomper/EUpdate) · [EPDF](https://github.com/whomper/EPDF) · 8-bit: [EDOS](https://github.com/whomper/EDOS) · [EFTP_XL](https://github.com/whomper/EFTP_XL) · Gateway: [AERA-Gateway](https://github.com/whomper/AERA-Gateway)
