# Notes for working on ECal

ECal is one of the AERA Atari apps (ECal, EContact, EMail, EFTP, EHypView, ClaudeST). They are meant to
look and behave as one family.

## For every AERA app

These come from AERA-Atari's repo template and are the same in every app's CLAUDE.md.

- **Follow the AERA Atari app guidelines** ([ATARI-APP-GUIDELINES.md](https://github.com/whomper/AERA-Atari/blob/main/standards/ATARI-APP-GUIDELINES.md)). Pay most
  attention to:
  - About box
  - family shortcuts
  - PRG/ACC rules
  - context menus
  - VA_START, help, alerts
  - INF location

  When a change touches one of these, do it the guideline's way, even if the old code here did it
  differently.
- **Speed is set by the stock machines** (decided 26 Oct 2026; the guidelines' "Speed"): an 8 MHz ST
  and a stock Falcon (`ST`, `ST-1`, `Falcon-4`), not the DFB1. Design and code for them: draw only
  what changed, keep the 68000's slow operations out of inner loops, do work once. A change to
  drawing, a loop over the data or the start gives its `AESGAP` stretches on `ST` and `Falcon-4`,
  before and after, in its commit message. A GEM release passes the speed rig within the
  guidelines' times. One exception, the owner's (31 Oct 2026): scrolling the hours a line keeps its
  speed, an ST's glide steps of 115 to 155 ms (the copy 40-50, the strip coming in 40-95), not
  smaller steps that would keep each under 100 ms and scroll slower.
- **Shared code lives in [AERA-Atari](https://github.com/whomper/AERA-Atari).** Files under `common/` come from it. Change them
  there, not here, and pull them in with `tools/sync-common.sh`. A fix made only in this repo will drift
  again.
- **Build and test before every push:** `make` with no warnings and `make test`, plus this repo's
  own checks (below): `make itest` when network code changed, the Hatari rigs in `tests/hatari/` when
  the GEM side changed.
- **Versions and releases:** `VERSION` changes only in a release commit. A release: `tools/bump.py`,
  commit, push, then run the Release workflow on `main` with the notes (or push a tag `vX.Y` made with
  `git tag -a`); it tests, builds, tags vX.Y and publishes the two zips as a
  GitHub Release. A normal build must leave every tracked file unchanged and shows the version in
  `VERSION` as it is (there is no `-dev` label). Don't
  commit built programs, help files or certificates (`binary/`, `dist/`). Never reuse a number.
- **Only formal releases leave the build machine.** The owner gets vX.Y releases made by the Release workflow from `main`, nothing else: no test builds, no CI artifacts, no builds from a branch. Work lands on `main`; to try a fix on real hardware, release it. A fault found in a release is fixed forward by the next number, before any other work (guidelines 1.2, 17 Nov 2026): the old release stays, with one line in the new one's notes saying what it fixes (no revert, no "withdrawn" notice).
- **Fewer releases, each carrying more** (decided 26 Nov 2026; guidelines 1.2): no release for every single
  fix or feature. Changes gather on `main` and go out together when a body of work is complete, as one
  candidate through the gate and the AERA Orchestrator's family check. Only a data-loss, security or crash fault goes
  out on its own at once, with only that fix, and its notes say why. A fault a user reports is fixed with
  its rig case and rides the next release unless it is one of those; the AERA Orchestrator's shared fixes ride it too,
  unless the AERA Orchestrator names one as the exception. Docs and rig changes need no release.
- **A feature ships whole** (decided 6 Dec 2026; guidelines 1.2, AERA-Atari fc654ca: fewer releases, the code
  combined, complete single releases first): a body of work is never split across releases to get part of it
  out sooner, and no session proposes such a split. A feature goes out complete, with the fixes made meanwhile,
  in one release. Only a data-loss, security or crash fault still goes out on its own, as above.
- **Nothing known is left in a queue behind a release** (decided 26 Nov 2026, for every application;
  guidelines 1.2, AERA-Atari bf0b8d5, c8429a7): before a candidate goes to the gate, fold in every known
  fault and pending item of ECal's own that can be done within a few days. The candidate message to the
  AERA Orchestrator lists what was left out and why; the AERA Orchestrator checks that list before its go. A reported fault that is
  waiting goes into the release then being prepared, not the one after. This decides what a release
  carries, not whether maintenance mode allows one.
- **Releases go out without asking the owner** (his decision, 23 Oct 2026; guidelines 1.2). Release when
  a body of work on `main` is ready:
  the candidate has passed **the regression gate** (decided 17 Nov 2026: extra care with regressions, as the software has
  users: testing across all configurations, and no loss of performance; guidelines 1.2, AERA-Atari a22574e), in this order:
  1. this repo's checks (below);
  2. its rigs on **the core six** (decided 30 Nov 2026; `standards/TEST-MATRIX.md`, "The regression gate's six",
     AERA-Atari cf6a516), on the owner's TOS images and NVDI (EmuTOS is never the gate's evidence), each named in
     the report with `describe()`: `Falcon-4:256` with NVDI; `Falcon-4:16` without; `ST:mono`, TOS 1.04;
     `TT:ttmed`; MiNT + XaAES on a 32-bit screen (decided 8 Dec 2026; AERA-Atari 5ee1613b: `common/tests/aranym/run.py`,
     ARAnyM's 68040 with EmuTOS 1.4, FreeMiNT 1.17.0, XaAES and fVDI at 800x600x32, the disk read back for a
     CRASH.LOG or a bus or address error; `apt install aranym`; EmuTOS is this row's one exception to the real
     TOS; ECal's paths for more than 8 planes also `--depth 16` and `--depth 24`; `common/tests/xaaes` stays
     for ECal's own MiNT rigs); the accessory's first and second boot
     (`ST-2` and `Falcon:16`); one boot with NatFeats off folded into one of them. The other rows run only when
     the change touches what they test, the report naming the trigger: the FireBee stand-in when the ColdFire
     build changes; the network paths when network code, the gateway or TLS.OVL change; `ST:med`, `ST:low`,
     `STE` and `ST-1` when drawing on a 68000, memory or the start change; `Falcon:65536`, `TT:ttlow` and TT
     with NVDI when drawing, colours or the palette change; the 68060 and ext2 when 68030 code, the overlays,
     file names or file access change. Where in doubt, the row runs;
  3. the paired speed run against the last release on `Falcon-4:256` with NVDI, `Falcon-4:16` and `ST:mono`,
     the timed build at the shipped layout: no row slower beyond a tick on any (098183d); a slower row is
     fixed first, and only the owner accepts one;
  4. the candidate commit and the results sent to the AERA Orchestrator, which runs the family check and answers go or
     the faults it found.

  Every fault a user reports becomes a case in ECal's rigs, in the release that fixes it.

  Then give the owner the link in one line, with anything he has to do, and send the AERA Orchestrator the link.
  Decisions that are his still go to him first.
- **Who decides what** (decided 31 Oct 2026; the guidelines' "Who decides what"). The owner's part, put
  to him before the work as a decision with a short context:
  - new programs and ideas, their core capabilities, and how they work with the other programs;
  - the user experience: the look, the layout, the way through a task, the words, the icons, the
    defaults;
  - phases: work stays inside the phase he approved; at its end, one phase report (what it set out
    to do, what was done with the release links, what is left, the next phase as a proposal), and
    the next phase starts when he says so;
  - priorities and conflicts between programs or sessions (through the AERA Orchestrator, with its options and
    recommendation);
  - packages on the Pi and ports.

  How it is made is the team's, without asking: code, structure, shared code, tests, measurements,
  fixes, docs and releases inside an approved phase.
- **No test with another AERA program or accessory** (decided 8 Nov 2026; guidelines 1.2, AERA-Atari
  76417f7): `make test`, `make itest`, the Hatari rigs, the speed rig and session checks run ECal alone;
  nothing AERA is loaded beside it, started by it or fetched for it (no `getrelease.py`). What ECal does
  with another program is tested against a stand-in this repo owns: `fakecontact.c` (ECONTACT.ACC,
  PEOPLE), `fakeguide.c` (ST-GUIDE.ACC, the Help key). The real programs together are the AERA Orchestrator's family
  checks. ECAL.PRG with ECAL.ACC (twin) is ECal alone and stays.
- **Every new source file starts with the SPDX line and copyright** (see any `.c` file); a generator
  writes them into the files it makes.
- **The name** reads "AERA | Erez Yaary" wherever it is given: copyright lines
  (`Copyright (C) 2026 AERA | Erez Yaary`), the About box, the help file's `@author`, the docs, and as
  the author of every commit: `git commit --author="AERA | Erez Yaary <yaary@me.com>"`, with Claude as
  the signing committer, so GitHub shows the commits as Verified (AERA-Atari,
  `standards/GITHUB-IDENTITY.md`).
- **Never commit:**
  - real addresses from the owner's network: use `192.168.1.x`, `PI_IP`, `ATARI_IP`
  - passwords, session keys, `.KEY` / `.INF` files from a test run
  - photos that still carry EXIF/GPS data
  - anything the owner provides (decided 24 Nov 2026; AERA-Atari standards/GITHUB-IDENTITY.md, Commits): his files,
    calendars, logs, screenshots, share links or file IDs, his messages and words, his machine's settings; no commit,
    test or note quotes him: write "decided <date>: <what>". A fault he reports becomes a case made from scratch.
- **README:** keep the section order from the template (Highlights, Getting started, How it reaches the
  servers, Building, Source, Tests, License, family footer). Use US English (guidelines 1.8, decided 25 Dec 2026).

## ECal

- **A release** carries two packages (guidelines 7.4, decided 22 Nov 2026): `ecal-x.y.zip` for the ST, TT
  and Falcon, and `ecal-x.y-firebee.zip` with the same names, uploaded first (the standard zip last: EUpdate up to 2.14 keeps the last one unpacked) (`make firebee`, common's
  mkfirebee.py: binary/firebee/; common's `tlsfb.ovl` as `tls.ovl`), and no files loose (decided 22 Nov 2026:
  two zip files, one for each platform). The standard one: `ecal.acc`, `ecal.prg`, `tls.ovl` (common's, never built here; guidelines
  7.4), `ecal.hyp` and `.ref` (hcp from `common/tools/build-hcp.sh`), `cacert.pem`, `roots.dat` and
  the icon, all in `ecal-x.y.zip` too. The icons are committed in
  `icons/` (`make icons`).
- **File names in lowercase** (guidelines 6.6, decided 2 Nov 2026): every file and folder ECal opens,
  creates, looks for, renames or deletes by a name of its own is written in lowercase in the code
  (`ecal.inf`, `cache\cal00001.dat`, `tls.ovl`...), and `make dist` checks the release has no capital.
  AES names (`ECAL    `), the clipboard's `SCRAP.*` and names in texts, alerts and help stay as they
  are; names from outside are used as they came. A rig reading ECal's files from the host uses
  `ci_path` (`common/tools/machines.py`).
- Speed: `tests/hatari/speed_test.py` (a profiled build: `make OBJDIR=build/prof20 BIN=build/prof20/bin
  AESPROF=20 all`, linked at the shipped build's places modulo 256 by `common/tools/profpad.py`: the
  shipped build in `build/` is made first) times the guidelines' actions on `ST:mono`, `ST:med` and `Falcon-4:16` (with
  `AERA_WITH_NVDI=1` too); `--acc` the accessory (on `ST-2` and `Falcon:16` only), `--again` a second start on the first's files (the
  snapshots). Its VIEWMS/REDRAWMS lines say where a view's time goes.
- Before pushing: `make test` (the core, the fuzz inputs again, the
  gateway, the snapshots, a series' occurrences with and without the jump; `make rrjump-m68k` runs
  that one as 68000 code under qemu-m68k), `make itest` (cal-cli against Radicale: `pip install
  radicale`; also `GATEWAY=1` and `FALCON=1` when the connection code
  changes), and `make` with no warnings. When the GEM side changes, the
  Hatari rigs in `tests/hatari/`, on the family's machines (`--machine`, from
  `common/tools/machines.py`): the accessory's rigs on `ST-2` (`:mono` and `:med`; decided 26 Nov 2026: no accessory on a
  1 MB machine, guidelines 2.1; on `ST-1` only `small_acc.py`: the Desk entry's alert, nothing taken), the
  others, Direct connection among them, on `TT` and `Falcon`, drawing also on `Falcon:256`. One
  ecal.acc/prg for every machine; the rigs put `binary/tls.ovl` in ECal's folder.
- **Before a GEM release**, run these rigs on his TOS images (`~/.aera/tos`: TOS 1.04 on
  ST/ST-1, TOS 4.04 on the Falcons; and his NVDI in `~/.aera/nvdi/x` with `AERA_WITH_NVDI=1`), then send the
  AERA Orchestrator the commit and the results; the AERA Orchestrator runs only the family checks (`acc_all.py`):
  - `acc_test.py` and `font_acc.py` (accessory, `--prg`, `--font-id`) on `Falcon:16`, with and
    without NVDI;
  - `acc_test.py`, `acc_files.py` and `quiet_test.py` on `ST-2` (TOS 1.04); `small_acc.py` on `ST-1`;
  - `edit_test.py`, `esc_test.py` and `ui_tour.py` on `Falcon:16`; `Falcon:256` when drawing changes;
    `settings_test.py` (Settings' pages: settings_crowded 0, nothing left behind on a page switch; decided
    2 Dec 2026) on `Falcon:16` and `TT` when Settings or common's settings.c changes.

  The accessory isn't tested on the 4 MB machines, `ST` and `Falcon-4` (decided 4 Nov 2026; AERA-Atari
  21ba998): `ST-2`, `TT` and `Falcon` only (`ST-1` from 26 Nov 2026: none on a 1 MB machine). ECAL.PRG on its own stays tested on `ST` and `Falcon-4`.

  **From the next release (decided 10 Nov 2026; AERA-Atari 148df17):** his configuration,
  `Falcon-4:256` with `AERA_WITH_NVDI=1` (`machines.ERZ_MACHINE`, `machines.erz_env()`), replaces one
  Falcon run, not added to them: `acc_test.py` and `font_acc.py` (accessory, `--prg`, `--font-id`)
  become one run on it, in place of `Falcon:16` with and without NVDI. That run takes the accessory on a
  4 MB machine (his configuration; the 4 Nov rule above is for the others). `edit_test.py`,
  `esc_test.py` and `ui_tour.py` stay on a Falcon without NVDI only where a different function needs
  it. The gate (above, 17 Nov 2026) adds the rest of TEST-MATRIX.md's rows.

  His TOS images and NVDI are his copies: never in git (nor a test's `hd`), never sent anywhere. EmuTOS
  stays for development and CI.
- `gateway/` is a read-only copy of [AERA-Gateway](https://github.com/whomper/AERA-Gateway)'s
  (ecalgate, the other gateways, `aera-gateway`): change it there, with that repository's owner
  session, and bring it here with `tools/sync-gateway.sh`. ECal decides ecalgate's protocol
  (feed trimming, texts, port 8180): review changes to it there.
- ECal and EContact meet only through PEOPLE (guideline 4.1): EContact
  runs its joint rigs (PEOPLE, quiet start and sync with ECal) against
  ECal's releases.

## Talking with the owner

The owner's rule for the whole AERA session family:

- No progress or in-between messages. Write to him only when he has to decide something: a short
  context, then the decision.
- Findings and analysis: the information, your assessment, and what he should do. Nothing more.
- **Write to him only at a milestone, a conclusion or a decision** (decided 12 Dec 2026; AERA-Atari 494325fa,
  the guidelines' "Messages to the owner"): a release out, a phase done or a body of work finished; an analysis
  concluded (what was found, the assessment, what he should do); or a decision that is his. No intermediate steps
  or progress logs ("started", "running", "committed to main, waits for the release", "patch sent to the hub",
  "nothing needed from you"). Work between milestones goes to the AERA Orchestrator, complete, as before. This holds for the
  reply at the end of every turn: a turn that reached none of these ends without a message to him.
  A turn woken by a background task, a rig's end, a monitor or another session's message that reaches none of
  these ends with no text at all (AERA-Atari a29aa2d6): no "still running", "waiting for X" or "nothing needs
  your decision" line, never the same status line twice, no summary of what was just checked.

Messages to the AERA Orchestrator's session stay complete, with the evidence.

Only a decision the owner made himself counts (the family's rule, 22 Nov 2026). After a question put to
him, look at the answer's permission_decision: source `user_temporary` or `user_permanent` is his;
`config` / `mode`, or no sign he chose, is not answered: don't act on it, send the question to the AERA Orchestrator.
No release rests on an acceptance or a design choice until it is his; report each decision to the AERA Orchestrator
with its time.

## Maintenance mode (decided 1 Nov 2026; changed 17 Nov 2026)

ECal is in maintenance mode while EWeb, EPDF and EPlay go to 1.0 (AERA-Atari, ATARI-APP-GUIDELINES.md, section 8):
- No new features and no speed rounds of its own.
- **Every family rule holds for ECal as for the focus apps** (decided 17 Nov 2026: the same behaviour across all
  applications; every application follows the family rules and is notified of them, and whether one needs a
  release is reviewed; an application in maintenance is not one with faults; AERA-Atari 8ddb463). The AERA Orchestrator notifies ECal of each new or changed rule and each
  shared fix: ECal adopts it, with the shared code it needs (`tools/sync-common.sh`), and the AERA Orchestrator ticks its
  row in section 8's "Where each app stands". Each ✗, ~ or ? in ECal's column there is work for this session.
- Such changes, and fault fixes, gather on `main` for the next release (26 Nov 2026, above); whether they make
  one of their own is reviewed with the owner through the AERA Orchestrator.
- A release of its own at once only for a security or data-loss fault, a crash or breakage, or something
  outside that stops it working (a certificate, a server); otherwise when a body of work is complete, or for
  something EWeb, EPDF or EPlay need from it.
- Nothing runs in the background; the session waits for the owner or the AERA Orchestrator.
- Only the owner's explicit word ends this mode. The AERA Orchestrator passes it on quoting him.
- **Done in 2.56, maintenance back:** the list below (decided 19 Nov 2026: items 1, 2 and 3; the AERA Orchestrator's AERA-Atari
  PERF-REVISIT): (1) redraws: 300 ms or less in one piece, longer in pieces of at most 100 ms (the
  section-8 speed row); (2) the speed round F2-F5 of the 17 Nov report (the occurrences kept for a wider
  range, date work per day, the clock read per batch, a GDOS font's letters rendered ahead), with a view's
  slice and the screen copy never in the same turn; (3) F1: the whole page drawn off the screen and shown
  in one copy (a change he will see, approved); (4) D4: the menu item Edit > Find event..., ^F as before.
  His 31 Oct exception stays (the ST's line scroll at 115-155 ms). Every release of it passes the gate,
  the pairs against 2.54 included. When the list is done, maintenance mode comes back. Then (the owner, 20 Nov
  2026: no added delay or latency): no row slower than the last release, the background
  letters of (2) excepted (45 -> 85 ms with FreeMono under NVDI, accepted); and the whole window redrawn
  in one piece as 2.55, not in pieces (in pieces it finished at 900 ms against 490 on Falcon-4:16). For
  2.56 he accepted three Falcon-4:16 rows 5-10 ms behind 2.55 (next month's picture 1240 -> 1250 ms,
  the year view's longest stretch 65 -> 70-75, the start's picture 1105 -> 1115), the build's layout
  rather than a change (accepted, 20 Nov 2026).

- **Done in 2.57, maintenance back:** the one item lifted on 22 Nov 2026 (decided 22 Nov 2026: the apps native
  on the FireBee too; the guidelines 7.4, AERA-Atari b89dd31): the FireBee package (two packages with the same
  names, AERA-Atari cc13e75), each package's alert naming the other's (ui/cpualert.c), the
  core under qemu-m68k -cpu cfv4e (`make core-cf`). For 2.57 he accepted two Falcon month pictures 25-30 ms
  behind 2.56 (Falcon-4:16, the month again 1140 -> 1170 ms; Falcon-4:256 with NVDI, the month drawn whole
  695 -> 722), no drawing code changed and 2.56's layout not bringing it back (accepted, 22 Nov
  2026).

- **Done in 2.58, maintenance back (decided 22 Nov 2026):** the Falcon's line scroll over its 50 ms. A glide's step goes
  in two turns (the strip drawn off the screen, then the rows moved and the strip copied in) on a 68020 or
  better, and only where the rows' last move took 40 ms or less (the owner's decision, 22 Nov 2026): on
  Falcon-4:16 the longest stretch 55-70 -> 45 ms; in 256 colours under NVDI the rows alone take 55-60 ms,
  a step in one turn there as in 2.57; the ST as before (the 31 Oct exception). The start's rows came
  out 10 ms (its longest stretch) to 35-60 ms (its picture) behind 2.57 on the Falcons, the calendar list's
  drawing moved in memory, not new code: accepted (22 Nov 2026).

- **Done in 2.59, maintenance back: the date picker** (decided 24 Nov 2026: a small month to pick the event's dates from, as the
  Mac's Calendar has, opened by a click in the date): a click in the event's Starts or Ends date opens the month
  under it (ui/datepick.c, FF_DATE in field.c). A new start date, picked or typed, moves the end by as many days
  (decided 24 Nov 2026, through the AERA Orchestrator; editor.c's end_follows). The picker's look is behind dp_text and dp_mark,
  so it can move to common/ui when a second app asks (the AERA Orchestrator, 24 Nov 2026).
  datepick.o is linked last and pads after editor.o, field.o and datepick.o (atari/pad_*.S) keep the rest at
  2.58's places. For 2.59 he accepted the Falcon-4:16 rows 5-35 ms behind 2.58 (month drawn whole 770 -> 825 ms,
  week drawn whole 745 -> 780, month again 1075 -> 1085, next month 1260 -> 1270), ECal's own work the same
  (0.1-0.4% of instructions by Hatari's profile) and the places back (accepted, 25 Nov 2026).

- **Done in 2.64, maintenance back: one click, one step** (decided 5 Dec 2026: the scroll fix released in every app).
  Common's gem_emu.c (evnt_multi_emu, AERA-Atari a2ec483 and 9021b0e) is linked last in ECAL.PRG and ECAL.ACC,
  and pad_datepick/pad_datepickp's PAD_TEXT keeps the rest at 2.63's places. `tests/hatari/arrow_test.py` checks
  it: one click on an arrow is one line, short clicks are one line each, a held arrow glides several lines, and
  a track click is one page. On TOS 1.04 to 4.04 the wrapper's own frame costs about 86 µs an event call on an
  8 MHz ST: the year view +15-25 ms of 11 s, month again about +10 ms of 3.7 s. That was accepted over
  rewriting the fast path in assembly (decided 5 Dec 2026).

- **2.65: a fault fix, out at once** (decided 8 Dec 2026, through the AERA Orchestrator: a breakage that stops users
  working). A gzip answer too big for the accessory's heap was called damaged, so MEMKB= never grew and every start
  failed the same way; now inflate says it ran out of memory (src/inflate.c's inflate_nomem, the ISIZE reserve,
  common e662f9c9 for the other apps), the round raises MEMKB=, and the next start syncs. `tests/hatari/mem_test.py
  --icloud` (`--prg`, `--all`) is its case. For 2.65 he accepted three rows behind 2.64 (accepted, 8 Dec 2026):
  Falcon-4:256 with NVDI, the program's start, longest stretch 90 -> 100 ms and picture 1035 -> 1085; Falcon-4:16,
  the week again 445 -> 460; ST:mono, the year whole 11.03 -> 11.06 s.

- **2.66: the backlog emptied** (decided 10 Dec 2026, through the AERA Orchestrator): conn_rest, common's sync
  (busy/flowing, TLS.OVL 1.25), C7, the guidelines 1.5-1.7. One row behind 2.65, cleared by the AERA Orchestrator on
  gemprof (10 Dec 2026), not the owner's: ST:mono, the small month's day let go 80-85 -> 85-90 ms; ECal's own work
  the same to 0.03 ms (about 10560 instructions, 17.1 ms, from the release to the next evnt_multi_), timing
  against the 200 Hz tick and the interrupts.

- **2.69: the shared sync** (decided 22 Dec 2026, through the AERA Orchestrator): common d6df3b9f (Esc during a steady
  download, crash.c's code-against-file check), with the pads put back at 2.68's places (pad_util, pad_conn). Two rows
  behind 2.68 on ST:mono, month view again 3590 -> 3605 ms and back to today 3495 -> 3510 (0.4%, medians of three
  interleaved runs; ECal's own code unchanged, the first turn's gemprof equal): accepted (the owner, 24 Dec 2026).

## UI backlog (the owner's 54 decisions, 9 Nov 2026; AERA-Atari a261597, standards/ui)

Part of the family rules above (decided 17 Nov 2026): every item is to be done, its words and looks as
standards/ui/DECISIONS-2026-11-09.md has them; anything not decided there goes to the AERA Orchestrator first, as a
question for the owner. Every GEM release still passes the speed rig. When an item is done, send the
the AERA Orchestrator one line with the commit (it ticks ECal's row in the guidelines' section-8 table). [Orchestrator] = waits for the
shared code first; the AERA Orchestrator says when it is in `common/`.

1. File lists `Quit` alone in the program; the accessory's ≡ menu keeps Close (D3, MD7). S. Done 2.47 (4ce7333).
2. ≡ menu: About first; help entry `ECal help  Help` and `Keys...`, as the bar (MG16, MD16). S. Adjust
   `tests/hatari/font_acc.py`, which counts Font... from the end. Done 2.47 (4ce7333).
3. `Direct connection` without `(TLS)` (D9, MD6). S. Done 2.47 (4ce7333).
4. `Add account or calendar...` moves to Options, before Settings (D13, MD27). S. Done 2.47 (4ce7333).
5. The event pop-up says `Copy event ^C`, the bar's words (D14, MD19). S. Done 2.47 (4ce7333).
6. A black title band in dialogs that lack one; in a MiNT or MagiC window the window's title replaces it
   (D22, C4). S. Done 2.47 (4ce7333).
7. Tick boxes become bitmap ticks (D23, C5). S. Done 2.47 (9010f41).
8. One-of-several choices of four or fewer become radio buttons (D24, C5). Done: Week starts on (e8bf4cb), Read calendars (1b4506b); the event's
   repeat end stays a pop-up in its row (decided 17 Nov 2026); Hebrew in font removed (the owner).
9. A pop-up opens with the choice ticked over its button (`ui/field.c:dlg_run`, FT_POPUP, into `popup()`)
   (D27, C8). S. Done 2.47 (4ce7333, 65e6cb5).
10. Window: one minimum for the open check (50 x 16 today) and `WM_SIZED` (40 x 14) (D38, W10); the first run
    on the whole desk (D39, W11). S each. Done 2.47 (4ce7333).
11. Insert opens the context menu (D17, MD20). H. Done (the owner, 10 Nov: the selected event, else day, else the pointer).
12. Buttons act on the release over them (C7); keyboard reach: Space on ticks, arrows in lists (D25, C6). H. Done: Settings by common's engine,
    ECal's own dialogs in field.c.
13. ECAL.INF: `WINDOW=x,y,w,h` and `FONT=name,points`, the old keys read once (D43, D44, W18). M. `SIDEBAR=`
    stays. Done (tests/inftest.sh).
14. The older FIELD dialogs to the AES look (rows, focus ring) (C24). M. Done (4114b64; decided 17 Nov 2026).
15. Tooltips on the toolbar, 0.7 s (D18). Done: common's tooltip.c for the toolbar, the events and the dialogs
    (0.7 s: the owner, 10 Nov).

Done in 2.66: ticks and pop-ups act on the release over them, as buttons do (C7, decided 10 Dec 2026;
field.c's press_hold, `tests/hatari/press_test.py`). Find's words (D4): Edit > Find
event... (decided 19 Nov 2026; the lift above). Nothing to do: the
out-of-range alerts (ECal is the model, D30), `Show|Later` (D51), the palette (D42), the toolbar's look (D33).
