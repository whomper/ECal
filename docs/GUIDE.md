# ECal - user guide

## Installing

ECal is a desk accessory: TOS loads it at boot from the root of the
boot drive, and it waits in the Desk menu as **E-Calendar** until you
choose it.

| Your Atari        | Copy to `C:\`    | Connects                        |
|-------------------|------------------|---------------------------------|
| Falcon, TT        | `ECAL.ACC`       | by itself (Direct connection, with `TLS.OVL`) or through the Gateway |
| ST, STE, Mega ST  | `ECAL.ACC`       | through the Gateway             |
| FireBee           | `ECAL.ACC` (the FireBee package's) | by itself (Direct connection, with its package's `TLS.OVL`) or through the Gateway |

One program for the ST, STE, TT and Falcon: an ST never loads
`TLS.OVL`, so it can leave it out. A Falcon or TT with a 68060 (CT60,
CT63) loads `TLS060.OVL` instead, the same made for the 68060, when it is
beside `TLS.OVL` (both are in the package). Before 2.25 an ST had `ECALST.ACC`:
delete it. The FireBee has a package of its own, `ECAL-x.y-FIREBEE.ZIP`,
with the same names, its `ECAL.PRG`, `ECAL.ACC` and `TLS.OVL` made
for its ColdFire. Each package says
so if it finds itself on the other machine.

The settings are in `ECAL.INF` in the root of the boot drive, next to
the accessory, where it can always find them. Everything else is in
ECal's folder, which can be anywhere, on any drive and as deep as you
like: `FOLDER=` in `ECAL.INF` says where.

```
C:\ECAL.ACC
C:\ECAL.INF               settings, accounts, calendars; FOLDER= names the folder
F:\...\ECAL.APP\          ECal's folder, wherever you keep it (this one is an example):
    ECAL.PRG              the program, if you use it
    ECAL.KEY              the key the passwords in ECAL.INF are encrypted with
    CACHE\                a copy of every calendar
    ALARMS.IDX            the coming reminders, for a quick start
    ECAL.FNT              which GDOS fonts are fixed-width (made by Font...)
    TLS.OVL               Direct connection: the TLS, loaded when first needed (copy it here)
    TLS060.OVL            the same for a 68060 (CT60, CT63), loaded there in its place
    CACERT.PEM            Direct connection: root certificates (copy them here)
    ROOTS.DAT             Direct connection: the same, decoded ahead of time
    SEED.DAT              Direct connection: the random seed, kept between sessions
    SIGS.DAT              Direct connection: certificates already checked, for a quicker connect
    ECAL.LOG              with Write a log on
    CRASH.LOG             what happened, if ECAL.PRG ever crashes
```

- **`ECAL.PRG`** is the same program, to start from the desktop or a
  shell; it ends when its window closes. It has a menu bar (**File**,
  **Edit**, **View**, **Event**, **Options**, **Help**) with the commands of the
  accessory's ≡ menu; **Event** has New event, New all-day event, Open, Duplicate and Delete. It uses the folder it was started from as ECal's
  folder and writes that into `FOLDER=`, so starting it once from your
  folder is all it takes for the accessory to find it too.
- **Both installed:** they share the settings and the calendars, and
  never work on them at once. While `ECAL.PRG` runs, the accessory stands
  aside: E-Calendar in the Desk menu brings the program's window to the front,
  and the program, not the accessory, refreshes and shows the reminders.
  When the accessory is next opened, it reads again whatever the program
  changed. Under MagiC or MiNT, where the accessory runs beside the
  programs, starting `ECAL.PRG` opens the accessory instead.
- **The accessory** reads `FOLDER=` when it starts. If it's empty, or
  the folder isn't there any more, the first time you open ECal it asks
  where the folder is: **Locate...** opens the file selector (pick any
  file in the folder), or **Use C:\ECAL** makes that folder and uses
  it. The answer is kept in `FOLDER=`.
- Settings from an older ECal, in `C:\ECAL\ECAL.INF` or in the
  program's folder, are copied to the root the first time.

**Memory.** The accessory takes its working memory once, at boot (an
accessory can't safely take more later), and leaves the rest to your
programs and the other accessories. The first time it takes 1.5 MB on a
Falcon or TT (4 MB in TT RAM), 256 KB on an ST, never more than a
quarter of what's free (half on a machine with less than 1 MB free).
Each refresh then measures what your calendars need and keeps it as
`MEMKB=` in ECAL.INF (written with the settings, when a calendar changed
or a setting did), with room to spare, and the next start takes that.
When little is free it takes all but the 32 KB the desktop needs to
start. The accessory needs 2 MB or more: on a 1 MB ST, where TOS keeps
every accessory loaded and little would be left for your programs, it
takes no memory and its Desk entry only says it needs 2 MB. Run
`ECAL.PRG` there instead, or remove ECAL.ACC from the boot drive. `HEAPKB=` in ECAL.INF sets an amount of your own, in kilobytes,
and ECal then keeps to it. With **Write a log** on, the log says how much
was free at boot, how much ECal took and how much it used. When the
memory runs out, ECal says so when you open it (and which calendar is
missing events) and takes four times as much at the next start (the
start after that measures it down again); or keep fewer days
(Settings > Refresh).

**TT RAM.** On a TT, or a Falcon with an accelerator's Fast RAM, TOS
loads ECal into TT RAM, and its memory comes from there too, leaving ST
RAM to the programs that need it. The accessory then takes 4 MB (still
at most half of what's free). The About box says "TT RAM" when ECal runs
there, and with **Write a log** on, the log's first line says where the
program and its memory are.

**The clock.** ECal's "today" is the Atari's clock, so set it (an ST
without a clock card starts each day at an old date; the Control Panel or
a clock program at boot sets it). In Settings > Time zones, tell ECal which time
zone the clock is in.

**STinG's Delay.** With STinG, set the Delay in `STING.CPX` to suit the
machine: 10 on a Falcon or TT, 25 to 50 on an ST, as STinG's manual says.
STinG looks at the network card that often, so it sets the speed of every
STinG program, ECal's refreshes among them (on a Falcon with a
NetUSBee, Delay 10 about doubles a download's speed).

**FOLDR100.PRG.** Under TOS, put Atari's `FOLDR100.PRG` first in `AUTO`,
renamed for more room (`FOLDR400.PRG`). TOS keeps an entry in a small
internal pool for every folder a program or accessory has looked into,
and halts with "OUT OF INTERNAL MEMORY" when it runs out; FOLDRxxx makes
the pool bigger.

**Updating.** Copy the new release's files over the old ones (the
accessory, `ECAL.PRG`, the guide, and for a Direct connection `TLS.OVL`,
`TLS060.OVL` and the certificates) and reboot. The settings, passwords and calendars
stay as they are.

## Settings

Options > **Settings...** (^,), or the ≡ menu (the button at the right
of the toolbar) in the accessory. As in every AERA program, the pages
are listed on the left; click one for its settings. From the keyboard,
Tab and Shift+Tab go through the settings and the list, Space checks a
check box or opens a pop-up, the arrow keys choose among radio buttons and,
in the list, the page. **OK** keeps the changes in all of them,
**Cancel** none. A number out of its limits is refused with an alert
that says what to type.

In this dialog and every other, a check box, a pop-up and a button act when
you let go of the mouse over them, as GEM's buttons do: one shows
pressed while you hold it, and moving off it before you let go leaves
everything as it was.

Where the AES draws dialogs in 3D (TOS 4, MagiC, N.AES, XaAES, EmuTOS
in color), ECal's dialogs and alerts take that look with 16 colors or
more: a gray ground, the AES's own raised buttons, white fields; on
TOS 1 to 3 they are flat and white. Under MiNT (XaAES, N.AES, MyAES)
and MagiC each dialog opens in a window of its own, which you can move
by its title bar and close with its closer or Undo, and the alerts are
the AES's.

![Settings](settings.png)

- **General**: the first day of the week (Sunday, Monday or Saturday),
  the first hour the day and week views show, the 24-hour clock, Hebrew
  dates next to the civil ones.
- **Events**: how long a new event lasts and the alert it starts with;
  **Show alerts** turns all reminders on or off.
- **Time zones**: see [Time zones](#time-zones).
- **Refresh**: how often every calendar is brought up to date, and
  whether opening the window does it. **Also with the window closed**
  (the accessory only, on at first) refreshes them in the background
  while you work in another program: once after it has read the
  calendars at start, then as often as **Refresh all** says. It works a
  little at a time while the machine is idle and fetches only what
  changed; problems show in the calendar list the next time you open
  ECal. (Through the Gateway that costs the Atari next to nothing;
  with a Direct connection each new connection's TLS handshake holds the machine
  for a second or two, so it starts one only while you aren't working.)
  **Read calendars** (the accessory only): when it reads the calendars
  kept on disk: after **1 minute** (as at first), at once (**At start**),
  after **5 minutes**, or only when **Opened**; its reminders come from
  the start either way (see [Reminders](#reminders)). **Keep on this Atari**: how many
  days back and ahead ECal keeps. It starts with 0 and 400: nothing from
  before today is copied, and repeating events show from today on. Fewer use
  less memory and sync faster.
- **Contacts**: for a machine short of memory, where EContact runs now and
  then as a program instead of as an accessory. Check **When EContact
  isn't loaded, read its contacts file** and give **EContact's folder**
  (Choose... finds it): EContact writes `CONTACTS.TXT` there, and ECal
  reads names from it while EContact isn't loaded. It is off unless you
  check it.
- **Gateway**: how ECal reaches the servers:
  - **Through the Gateway**: the AERA Gateway's address (`GATEWAY_IP`) and port 8180. Any Atari
    can use it, and a Falcon can too, to save time. Set up the AERA Gateway as
    [its own page](https://github.com/whomper/AERA-Gateway#readme) says, with ECal's gateway
    (`dav`) among those it runs, and allow only your Atari's address. To check it:
    http://GATEWAY_IP:8180/ in a browser.

    Then type `GATEWAY_IP` and port 8180 here.
  - **Direct connection** (TLS on this Atari, 68020 or better): ECal
    makes the secure connections itself. Needs a TT or Falcon, and
    `TLS.OVL`, `CACERT.PEM` and `ROOTS.DAT` in ECal's folder (on a
    FireBee its package's `TLS.OVL`: not tested on a FireBee here). ECal loads
    TLS.OVL (about 140 KB) when you check it, and says at once if it is
    missing or the Atari has no 68020; the accessory takes that memory
    from its own (MEMKB= then counts it). **Check certificates on the DSP** lets the Falcon's
    DSP56001 do the RSA arithmetic and the elliptic curves of each new
    connection (much faster than the 68030); the log says what it did
    ("X25519 on the DSP, 70 ms").
  - A server on your home network that speaks plain `http://` (a Radicale
    or Nextcloud without TLS) needs neither.
  - **Speed with a Direct connection**: the 68030 decrypts every byte and doesn't
    read from the network meanwhile, so the two take turns (about
    13 KB/s in EMail's measurements, against 37 KB/s through the Gateway). A
    bigger TCP receive window in STinG's configuration lets them overlap.

**Font...** in the Options menu (or the ≡ menu) picks the font for the window, as in EMail: the
system font in its two sizes, and with a GDOS (NVDI, SpeedoGDOS,
FontGDOS) its monospaced fonts in any size they come in. The first time
the selector opens, ECal measures every font to find the fixed-width
ones (the info line counts them: "Looking for fixed-width fonts: 12 of
240...") and keeps the answers in `ECAL.FNT`, so later openings are
quick; only fonts added since are measured. For the system font and
bitmap fonts, pick the Hebrew sample that reads correctly so ECal knows
where the font keeps its Hebrew letters. A vector font (Speedo,
TrueType, Type 1) is asked through NVDI 5 for its own Hebrew letters;
when it has none, or there is no NVDI 5, they are drawn in the system
font in the same cells, and the dialog's Type line says which.
Dialogs and menus stay in the system font.

The accessory loads GDOS fonts only when the machine starts. Under NVDI
it always does, so its Font... lists the same fonts as `ECAL.PRG`'s and
a font chosen there is used at once. Under FontGDOS or SpeedoGDOS it
loads them only when a GDOS font is chosen (memory it took later would
belong to the program in front): choose one in `ECAL.PRG`, then restart,
and from then on the accessory has its fonts too.

## Adding calendars

Options > **Add account or calendar...** (in the accessory, the ≡ menu):

- **iCloud**: your Apple ID and an **app-specific password** (see
  [App passwords](#app-passwords-icloud-fastmail-yahoo)); your normal
  password won't work. ECal finds
  all your iCloud calendars, with their colors. The password shows as
  `*****`; click the eye beside it to see what you typed, as in EMail.
- **Other CalDAV account**: the server's address and your login, e.g.
  `https://caldav.fastmail.com/`, `https://cloud.example.org/remote.php/dav`
  (Nextcloud), `https://caldav.calendar.yahoo.com`. The address of one
  calendar works too. Fastmail and Yahoo want an
  [app password](#app-passwords-icloud-fastmail-yahoo) too.
- **Subscribe to a published calendar**: a `webcal://` or `https://`
  address of an `.ics` file: public holidays, a sports team, a school, or a
  Google calendar (Google's CalDAV needs an OAuth sign-in ECal can't do,
  but every Google calendar has a "Secret address in iCal format" in its
  settings). Subscriptions are read-only and refresh on their own schedule.
- **On My Atari**: a calendar kept only on this computer. Right-click it
  to import an `.ics` file into it; right-click its account (On My Atari)
  for **New calendar...**.

The calendars appear on the left, under their accounts. Click a calendar's
check box to show or hide it; clicking its name only chooses it (a black
bar). Double-click the name for its name, color (twelve to choose from) and
whether its alerts show; right-click for more: **Show only this calendar**,
**Show all calendars**, **Get info...**, **Refresh**, **Import .ics file...**, and
**Unsubscribe...** for a subscription or **Delete calendar...** for one on the Atari. Right-click an account to refresh it, change its settings or
delete it from the Atari (nothing is deleted on the server).

## App passwords (iCloud, Fastmail, Yahoo)

iCloud, Fastmail and Yahoo refuse your normal password from a program
like ECal. Each lets you make an **app password** instead: a password
for ECal alone, which you type into ECal's **Password** field in place of
your normal one. You can revoke it on the same page at any time, and your
normal password stays as it is.

- **iCloud** (needs two-factor authentication on your Apple Account):
  sign in at [account.apple.com](https://account.apple.com), choose
  **Sign-In and Security**, then **App-Specific Passwords**, and generate
  one (name it ECal). In ECal: your Apple ID's address in **Apple ID**,
  the app-specific password in **Password**. Changing your Apple Account
  password revokes every app-specific password, so make a new one then.
  Apple's page: <https://support.apple.com/en-us/102654>.
- **Fastmail** (not on the Basic plan, which has no CalDAV): Settings >
  **Privacy & Security** > **Manage app passwords and access** > **New
  app password**, with access to calendars (CalDAV). In ECal: Other CalDAV
  account, `https://caldav.fastmail.com/`, your full Fastmail address as
  the user, the app password in **Password**. Fastmail shows it only once.
  Fastmail's page: <https://www.fastmail.help/hc/en-us/articles/360058752854>.
- **Yahoo**: sign in to Yahoo's **Account Security** page, and under
  **External connections** choose **Create app password**, name it ECal
  and generate it. In ECal: Other CalDAV account,
  `https://caldav.calendar.yahoo.com`, your Yahoo address as the user,
  the app password in **Password**. Yahoo's page:
  <https://help.yahoo.com/kb/SLN15241.html>.
- **Google**: an app password doesn't help. Google's CalDAV takes only an
  OAuth sign-in, which ECal can't do. Subscribe instead: in Google
  Calendar on a computer, Settings, choose the calendar under **Settings
  for my calendars**, then **Integrate calendar**, and copy the **Secret
  address in iCal format** into ECal's **Subscribe to a published
  calendar**. It is read-only in ECal; keep the address to yourself
  (**Reset** there makes a new one). Google's page:
  <https://support.google.com/calendar/answer/37648>.

## The window

![Week view](week.png)

The toolbar: the first button hides the calendar list on the left, so
the window is all calendar (click it again, or Shift+^S, to bring it back);
**‹ Today ›** move back, to today and forward; then the
period's name (double-click it to go to a date); **Day Week Month Year**;
**+** a new event; **Refresh** (with Shift: everything, see below);
**≡** the menu.

**Refresh** brings every calendar up to date, fetching only the events
that changed. With Shift (Shift+^R, or **Refresh everything** in the
File menu of `ECAL.PRG`) it also reads each account's list of calendars
again and checks every calendar, even one the server says hasn't
changed, and downloads every subscription again. Events whose copy on
the Atari matches the server's are kept, not fetched again.

**Download everything again...** (the File menu of `ECAL.PRG`, or the ≡
menu) keeps none of ECal's copy: every event of every calendar is
fetched from its server again. It's for a copy that has gone wrong;
the calendars on the Atari itself (On My Atari) stay as they are.

- **Month**: each day with its events; all-day and multi-day events as
  bars across the days, the others one line each, "+2 more" when they
  don't fit (click it for the day). Days of other months are gray.
- **Week** and **Day**: hours down the side, all-day events at the top,
  overlapping events side by side. Scroll with the arrows or the slider;
  a red line marks the time now. The day view shows the selected event's
  details on the right when the window is wide enough. Drag the gray line
  between the hours and the details to make the details wider or
  narrower; ECal keeps the width for next time. Notes longer than the
  details have room for scroll: with the mouse over them, the up and down
  arrow keys move them a line (with Shift, a page), or drag them up or
  down; a small arrow at the side says there is more above or below.
- **Year**: twelve months, days with events in bold. Click a month's name
  for that month, double-click a day for the day.

Today is in red everywhere. The info line under the title shows when
ECal last updated, the selected event, or what it's doing.

A loop at the right of an event's time line marks a repeating event, a
bell one with an alert (when alerts are on for its calendar); in a box
too narrow for them and the time, the time comes first.

Rest the mouse on an event for a moment and a tooltip shows its title and
when it starts and ends. Click an event to select it, double-click to
open it.

**Drag an event** to move it: in the day and week views to another day and
time (it snaps to quarter hours), in the month view and for all-day
events to another day, keeping its time and length. The info line says
where it will go while you drag. A repeating event asks whether to move
only this occurrence or this and all future ones, as the editor does.

Double-click an empty day or hour for a new event there. Right-click an event to open,
copy, duplicate or delete it; right-click a day for **New event...**, **New all-day
event**, **Show this day**, **Show this week** or **Today**. **Insert** opens the same menu from the keyboard: for the selected event,
else for the selected day.

**Hebrew dates** (Settings > General > Show Hebrew dates) show next to each day: the day of the
Hebrew month in each cell, the month's name on its first day, the full
date in day and week views.

As in EMail, the Options menu (and the ≡ menu) has three check items:

- **Work offline**: no connections at all; the calendars stay as they
  are on the Atari, and Refresh says ECal is offline. The info line says
  "Working offline".
- **Direct connection**: the same as the check box in Settings > Gateway.
- **Write a log**: `ECAL.LOG` in ECal's folder, the conversation with the
  servers (passwords left out) when something doesn't work; `LOG=` in
  ECAL.INF. Every line starts with the time of day ("14:05:31.27"), so the
  log shows where a sync spends its time.

F10 switches the Hebrew keyboard on and off (it has no menu entry). While it is on, its badge, the letters ayin and bet
(עב), shows at the right end of the toolbar and of each dialog's title.

Where the AES can iconify windows (MultiTOS, MagiC, XaAES, N.AES), the
window has the iconify button: ECal shrinks to its icon, with today's
date as the title. Reminders still come while it is iconified.

## Events

![New event](new-event.png)

- **Title**, **Location**, **Notes** take Hebrew: press **F10** for the
  Israeli keyboard (in every text field, as in EMail), F10 again for
  English. Text is laid out right to left when it starts in Hebrew.
- **People**: who is invited (see [Inviting people](#inviting-people)).
- **Starts / Ends**: dates as day.month.year (`12.10.2026`, `12.10`,
  `12/10/26`), times as `9:30`, `930` or `9:30pm`. A click in a date
  opens its month under it: click a day to take it, or move with the
  arrow keys and press **Return**; the arrows at its top go a month back
  or ahead, the dot to today. **Esc** or a click outside closes it, and
  typing goes on in the date as before. A new start date, picked or
  typed, moves the end date by as many days: the times and the length
  stay.
- **all-day** for birthdays, holidays, trips.
- **Calendar**: which calendar it goes in (only those you can change).
- **Zone** (with time zone support on): the event's time zone. The
  button opens the list of zones; "Floating", at its top, is for events
  that happen at the same clock time anywhere.
- **Repeat**: every day, weekday (Sunday to Thursday when the week starts
  on Sunday, Monday to Friday otherwise), week, two weeks, month, year,
  **every year on the Hebrew date** (birthdays, yahrzeits: 12 Tishri every
  year, whatever the civil date), or **Custom...**. The line
  under it says in words what the repeat is ("Every month on the last
  Friday"). **End repeat**: never, on a date, or after a number of times.
- **Custom...**: how often (every *n* days, weeks, months, years, hours,
  minutes), which weekdays, "on the [first/second/third/fourth/last]
  [day/weekday/weekend day/Sunday...]" of the month or year, days of the
  month (`1,15,-1` for the 1st, the 15th and the last), months, hours and
  minutes. At the bottom is the rule itself in iCalendar's words
  (`FREQ=MONTHLY;BYDAY=-1FR`), which you can also type into: anything
  RFC 5545 allows works there (`FREQ=YEARLY;BYMONTH=3;BYDAY=TH`,
  `FREQ=MONTHLY;BYDAY=MO,TU,WE,TH,FR;BYSETPOS=-1`,
  `FREQ=YEARLY;BYWEEKNO=20;BYDAY=MO`...).
- **Alert**: when to remind you. All-day events have "on the day (9:00)"
  and "1 day before (9:00)".

Changing or deleting an occurrence of a repeating event asks whether it's
**only this one** or **this and all future ones**, as on the Mac:

- **Only this one**: that occurrence becomes an exception with its own
  time, title, place or notes; the rest of the series stays. Moved again
  later, it stays one exception. Deleted, it's left out of the series.
- **All future ones**: the series ends before this occurrence and a new
  one starts here with the changes. On the first occurrence, that's the
  whole series.
- Changing the repeat itself applies from the chosen occurrence on.

Canceled events aren't shown: those the organizer canceled, those
whose title begins "Canceled:" or "Cancelled:" (as Outlook and Exchange
send them), and invitations you declined.

Events from iPhones, Macs, Outlook and Google with extra dates, excluded
dates or rules, or "this and future" changes show as they should.

ECal keeps what it doesn't edit: other programs' settings, attachments,
exceptions made on an iPhone all stay as they were when it saves an
event, and so do the answers of the people invited.

**Find event...** (Edit, ^F) looks through titles, places and notes, from as far back as
ECal keeps to two years ahead.

## Inviting people

**People** in the event lists who is invited, one after another. Someone
in your contacts in [EContact](https://github.com/whomper/EContact) shows
by name, anyone else by address; rest the mouse on a name for a moment to
see the address. Two lines hold six or so; "+3 more" shows the rest, and
« goes back to the start.

- **Add...** opens EContact's window to pick from, when EContact is
  loaded: choose one or more people, or a group for everyone in it, and
  the event comes back with them added. Without EContact it asks for an
  address (or several, with commas: `Dana Levi <dana@example.org>,
  sam@example.net`), added as typed.
- Click a name to choose it, or Tab to the list and use the arrow keys;
  **Remove** or Delete takes the chosen one away.

When you save, the people are written into the event with you as the
organizer, and iCloud (or another server that schedules, RFC 6638) emails
them the invitation and later their answers. You are your account's
user name, so it needs to be an address: an Apple ID is. Those you leave
on the list keep their answers when you add or remove someone else.

An invitation from someone else shows who sent it first, marked
"(organizer)", then the others invited; only the organizer can change
who comes. Invitations you declined aren't shown at all. An invitation
that came by email (an .ics file EMail hands ECal, or one you open)
fills the New Event dialog; saved, it stays the organizer's, with the
people as the invitation has them (see From other programs).

EContact keeps your contacts, and ECal asks it for the names behind the
addresses (the family's PEOPLE messages; EContact 1.41 or later, loaded
as an accessory or running). Without it, people show by address and are
added by address, unless Settings > Contacts has ECal read EContact's
contacts file: then they show by the names in it, and **Add...** opens a
list of them and of your groups (type to find someone; click marks, a
double click takes one, Return the ones marked; a group adds its people).
The list takes about as much memory as the file while it is open (some
75 KB for 600 cards); when the accessory hasn't that much left, an alert
says so and ECal asks for an address instead. **Contacts...** (the File menu in `ECAL.PRG`, the ≡ menu
in the accessory) opens EContact's window.

## From other programs

A desktop such as Thing, jinnee or Gemini, or any program (with the AV
protocol's VA_START), can hand ECal:

- **an .ics file with one event**, such as an invitation EMail received:
  the window opens with the New Event dialog filled from it (title, times,
  place, notes, alert and the people invited). Change what you like;
  **Add** saves it with the invitation's own UID, so a later update of the
  same invitation finds it and opens it with the new details, and Cancel
  saves nothing. A cancellation offers to delete the event it cancels;
- **an .ics file with several events**: after you say yes, they are
  imported into the only calendar that can take them, or into the one you
  pick;
- **a webcal: address**: Subscribe opens with it filled in.

**Import .ics...** (the File menu in `ECAL.PRG`, the ≡ menu in the
accessory) does the same with a file you choose. ECal reads the file at
once, so a program may write its next one over it.

`ECAL.PRG` takes .ics files the same way when the desktop starts it with
one: install it as the application for `.ICS` and double-click a file.

Under MultiTOS, MagiC or XaAES you can drag .ics files onto ECal's
window too, or text from another program: a new event opens with the
text as its title. Running as an accessory, ECal tells the desktop about
its window, so Thing and the like can drop .ics files on it there too.

## Copy and paste

^C copies the event you chose to the GEM clipboard, as text: its title,
when, where, then its notes (or **Copy** in the event's right-click
menu). In a dialog, ^C copies a field, ^X cuts it and ^V pastes into it,
in Notes the line the cursor is in; a calendar's address or an
app-specific password is easier to paste than to type. Nothing is ever
copied out of a password field.

## Reminders

When an event's alert comes due, ECal beeps and shows it over
whatever program is running, even with its window closed. **Show** opens
the day. Under MiNT with BGEM.NG running, the reminder is one of its
notifications instead, at the edge of the screen: **Show** opens the day,
**Later** puts it away. Settings > Events > **Show alerts** turns them all off; each calendar has
its own switch too (subscriptions start with theirs off).

The accessory doesn't have to be opened for its reminders, and it
reminds from the moment the desktop is up: it keeps the next eight days'
reminders in `ALARMS.IDX` in its folder, and at boot reads only
that. The calendars themselves it reads later, a minute after boot (or
as **Read calendars** in Settings > Refresh says), or when you open it.
It reads them a little at a time, between the moments the program in
front needs the machine, and stops whenever you move the mouse or type,
so the machine never feels slow because of it; then it builds the
reminders again and writes `ALARMS.IDX`. From then on it compares the
clock with them every half minute, which takes no time at all.
An accessory only runs while the program in front waits for GEM (the
desktop and most GEM programs do): during a TOS program or a game the
reminders wait, and come when you're back, if that's within two days.
Events added elsewhere arrive with the next refresh: the accessory
fetches them in the background (Settings > Refresh > **Also with the
window closed**) and their reminders come too, or open ECal.

## Time zones

Settings > Time zones:

- **The Atari's clock is in**: the zone the Atari's clock is set to. ECal needs
  it to know what time it is everywhere else. The button opens the list
  of zones.
- **Time zone support**: each event shows and edits its own zone, and
  **Show times in** lets you see the calendar as it looks from somewhere
  else, e.g. before a trip. Off, everything is shown in the clock's zone.

ECal knows the summer time rules of about 90 zones (Israel's, Europe's,
the US and Canada's, Australia's and New Zealand's, Chile, Egypt, Lebanon,
Cuba...) and learns others from the calendar data (Outlook's zones, for
instance).

## Keys

| Key                 | Does                                    |
|---------------------|-----------------------------------------|
| T, ^T, Clr/Home     | today                                   |
| D W M Y             | day, week, month, year view             |
| ← →                 | the day before/after (Shift: the period) |
| ↑ ↓                 | a week up/down (month); scroll the hours (day, week) |
| Tab, Shift+Tab      | the next/previous event                 |
| Return              | open the selected event (none: a new one) |
| Delete, Backspace   | delete the selected event               |
| Insert              | the right-click menu, for the selected event or day |
| Esc                 | nothing selected; while busy: stop      |
| Esc                 | in a text field: empty it               |
| Undo                | in a dialog or alert: Cancel            |
| N, ^N               | new event                               |
| ^F                  | find an event                           |
| ^G                  | go to a date                            |
| ^C                  | copy the selected event                 |
| ^C ^X ^V            | in a dialog: copy, cut, paste a field   |
| ^R                  | refresh (Shift+^R: everything)          |
| ^,                  | Settings                                |
| Shift+^S            | show/hide the calendar list             |
| ^U, ^Q              | close the window (`ECAL.PRG`: quit)     |
| F10                 | Hebrew keyboard                         |
| Help                | this guide (see below)                  |

Help > **Keys...** (or **Keys...** in the ≡ menu) shows these keys in a
window of their own.

In any dialog box or alert, Undo is Cancel: the dialog closes, what you
typed is thrown away and nothing is saved, deleted or sent (in an alert
without Cancel, it picks the button that does nothing, such as OK under
a reminder). So is Esc, except in a text field, as in every GEM program:
there Esc empties the field the cursor is in, and the dialog stays open.
A text of several lines (an event's notes) keeps its text on Esc.

A text field holds more than it shows: the text scrolls with the
cursor, so a long address, folder or title fits whole. Left and right
move the cursor, with Shift to the start or the end; Clr/Home goes to
the start (Shift+Clr/Home the end). ^C, ^X and ^V copy, cut and paste
the whole field; a password is never copied out.

While the busy bee shows (a refresh, saving an event to the server), Esc
or Undo stops what ECal is waiting for from the server, at once rather
than after the minute it would wait: the alert then says "stopped".
Anything else you type meanwhile is kept for afterwards.

Help (or Help > **ECal help**, or **ECal help** in the ≡ menu) opens this guide in
the viewer you named with `STGUIDE=` in the AES's environment (MiNT's
`XAAES.CNF`, MagiC's `MAGX.INF`), else EHypView, ST-Guide or HypView,
whichever is running (as an accessory, or as a program under MiNT or
MagiC, where ECal starts the viewer when none runs): copy `ECAL.HYP` and `ECAL.REF` into
ECal's folder, or into the viewer's help folder. Without a viewer, Help says how
to get one and offers the keys above instead.

## Which version

ECal > **About ECal...** (or the ≡ menu > **About ECal**) shows the version, e.g. `Version 2.11`, and
how ECal is connected. The number goes up with every release.

**Updating**: copy the new release's files over the old ones (the
accessory, `ECAL.PRG`, `ECAL.HYP` and `ECAL.REF`, and for a Direct
connection `TLS.OVL`, `TLS060.OVL` and the certificates) and reboot. The settings, passwords and calendars stay as
they are.

## ECAL.INF

The settings file explains itself, like EMail's: a note before each
setting and an empty line after it, so each reads as a paragraph of its
own; `1` for on and `0` for off. It can be edited with any text
editor while ECal isn't running (keys in any case, a note after a value
with ` ;`). A password typed in there in plain text is encrypted with
ECAL.KEY the next time ECal starts. ECal writes the file anew as
`ECAL.IN$` and only then puts it in the old one's place, so a reset or a
full disk while it writes leaves the old settings as they were.
When ECAL.KEY can't be written (a locked disk, a full one, a folder in its
place), the passwords go into ECAL.INF as they are, and ECal says so once
each time it starts; once ECAL.KEY can be written, they are encrypted the
next time ECal saves its settings.

`START=` near the top says when the accessory reads its calendars:
`now`, `opened`, or a number of seconds after boot (60 at first).
`ALARMS.IDX`, in ECal's folder, is ECal's own copy of the coming
reminders and of what they were made from; it can be deleted at any
time, and is made again once the calendars are read.
`SYNC_CLOSED=` is **Also with the window closed** (`1` at first; the
`BGSYNC=` of ECal before 2.7, off by default, is no longer read).

## The desktop icon

![ECal's icon](icon.png)

ECal's icon is a desk calendar with a clock, drawn in 256 colors, in
TOS's 16 and in black and white, like the other AERA programs' icons.
The release has it for the desktop (in the zip, in `icons/`), in two
files; take one:

- `ECAL.RSC`: under TOS, EmuTOS, or NVDI with TOS's palette loaded
  (COLORVDI).
- `ECALNV.RSC`: under NVDI with its own palette. The desktop takes an
  icon's 256 colors straight from the screen's palette, and NVDI's
  isn't TOS's: this one is drawn in NVDI's colors.

Each holds the black and white icon (for TOS 1 and 2) and a color one
with all three depths. Copy it into `DESKICON.RSC` / `DESKCICN.RSC` (or Thing's,
TeraDesk's or Jinnee's icon file) with a resource editor, and `ECAL.ICN` / `ECALMK.ICN` are the image and mask
for icon editors. For EmuTOS, `tools/icon/add_to_emuicon.py` adds it to
`EMUICON.RSC`; then pick it with Options > Install icon.

## When something goes wrong

- **"needs a secure connection"**: set up the Gateway, or a Direct connection.
- **"TLS.OVL is missing"** when you check Direct connection: copy TLS.OVL
  from the release into ECal's folder. "Needs a 68020 or better": an ST
  connects through the Gateway.
- **"Can't reach the Gateway"**: is the Gateway on, and is `ecalgate` running?
  Open `http://GATEWAY_IP:8180/` in any browser: it should answer. Use the
  AERA Gateway's IP address, not its name.
- **"refused the user name or password"**: iCloud, Fastmail and Yahoo
  want an app password, not your normal one: see
  [App passwords](#app-passwords-icloud-fastmail-yahoo).
- **"certificate is out of date (or the Atari's clock is wrong)"**: in
  a Direct connection the clock must be right to check certificates.
- An **!** next to an account in the sidebar: its last refresh failed; the
  calendar's info (double-click) shows why.
- `ECAL.LOG` (Options > Write a log) has the details.
- **A crash**: if ECal itself goes wrong (what would be 2 to 8 bombs),
  it says so, writes what happened to `CRASH.LOG` next to `ECAL.PRG` and
  quits, leaving the Atari running. A crash in the system or a driver
  still gives the bombs; TOS keeps a record of them, and ECal adds it to
  `CRASH.LOG` the next time it starts (and says so if the crash was in
  ECal). Send `CRASH.LOG`, with `ECAL.LOG` if the log was on, to the author. Under MiNT or MagiC, which
  handle crashes themselves, there is no `CRASH.LOG`, nor in the accessory.
