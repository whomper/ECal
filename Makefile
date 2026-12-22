# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
# ECal - a calendar desk accessory for the Atari ST/STE/TT/Falcon, in C.
#
#   make            builds binary/ecal.acc (the desk accessory) and ecal.prg
#                   (the same program, to start from the desktop) with a stock
#                   m68k ELF cross compiler (Debian/Ubuntu: apt install
#                   gcc-m68k-linux-gnu). No MiNTLib: the program is freestanding
#                   and common/tools/elf2tos.py writes the TOS header.
#   make test       builds the calendar core for this computer and runs the
#                   unit tests; `make itest` also syncs with a local CalDAV
#                   server (Radicale) directly and through the AERA Gateway.
#   make help       binary/ecal.hyp, the guide for ST-Guide (needs hcp:
#                   common/tools/build-hcp.sh builds it)
#   make dist       a release in dist/: ecal-x.y.zip and ecal-x.y-firebee.zip
#
# binary/ is what make builds, never committed: releases carry the
# programs (.github/workflows/release.yml, on a tag vX.Y).
#
# The Atari runtime, TLS and Hebrew text come from EMail
# (github.com/whomper/EMAIL), which took them from Claude ST.

CROSS   ?= m68k-linux-gnu-
CC      := $(CROSS)gcc
GCCINC  := $(shell $(CC) -print-file-name=include 2>/dev/null)
CFLAGS  := -m68000 -Os -fomit-frame-pointer -ffreestanding -fno-builtin \
           -fno-pic -fno-pie -fno-tree-loop-distribute-patterns -fno-store-merging \
           -fdisable-tree-bswap -fno-asynchronous-unwind-tables -Wall -Wno-pointer-sign \
           -DCAL_TOS -nostdinc -isystem $(GCCINC) -Iatari/include -Icommon/atari/include \
           -Isrc -Icommon/src -Iatari -Icommon/atari -Iui -Icommon/ui -Icommon/third_party/bearssl/inc \
           -DTLS_FULL_EDITION=\"ECAL.ACC\" -DDLG_CLICK
# make AESPROF=50: every stretch of 50 ms or more between event calls
# goes to the emulator's console (common/atari/gem.c; make profile)
ifdef STACKPROBE
CFLAGS  += -DSTACK_PROBE
endif
ifdef AESPROF
CFLAGS  += -DAES_PROFILE=$(AESPROF)
endif
# make AESPROF=20 VIEWSLICE=0: with it, each slice of a view's work said
# (VIEWSLICE <ms> <phase>; 90 ms and longer without)
ifdef VIEWSLICE
CFLAGS  += -DVIEWSLICE_MS=$(VIEWSLICE)
endif
LDFLAGS := -m68000 -nostdlib -static -no-pie -Wl,--emit-relocs -Wl,-T,common/atari/link.ld \
           -Wl,--build-id=none -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments
# each function and variable in a section of its own, and the linker
# keeps only those reached from _start: common's files carry code other
# apps use (text.c's CPU drawing for dialogs, 7.6 KB), resident in every
# accessory otherwise (the hub's first-boot rule, 1 Nov 2026: 16 KB less)
CFLAGS  += -ffunction-sections -fdata-sections
LDFLAGS += -Wl,--gc-sections
# the pads that keep the code after a grown file at the last release's places
# (atari/pad_*.S), kept by -u as the link drops unused sections
LDFLAGS += $(foreach s,pad_util pad_win pad_end pad_conn pad_conn_bss pad_draw pad_ovl pad_ovl_bss pad_settings_bss pad_libc pad_dialog pad_tlsovl pad_tlsovl_ro pad_popup pad_alert pad_alert_data pad_text pad_text_bss pad_texta pad_texta_bss pad_views pad_views_bss pad_draw_bss pad_editor pad_field pad_field_ro pad_field_bss pad_datepick pad_datepick_ro pad_datepick_str,-Wl,-u,$(s))

# BearSSL 0.6: on the Atari only its MD5 (Digest logins), as 68000 code; the
# TLS is TLS.OVL's (the guidelines, 7.4). The build machine's tests link it
# all, with src/tls.c
BSSL    := common/third_party/bearssl
BSSLSRC := $(wildcard $(BSSL)/src/*/*.c)
BSSLDEF := -DBR_USE_URANDOM=0 -DBR_USE_GETENTROPY=0 -DBR_USE_UNIX_TIME=0 \
           -DBR_USE_WIN32_TIME=0 -DBR_USE_WIN32_RAND=0 -DBR_RDRAND=0
BSSLCF  := -m68030 -O2 -fomit-frame-pointer -ffreestanding -fno-builtin -fno-pic -fno-pie \
           -fno-tree-loop-distribute-patterns -fno-asynchronous-unwind-tables -w \
           -nostdinc -isystem $(GCCINC) -Iatari/include -Icommon/atari/include -I$(BSSL)/inc -I$(BSSL)/src $(BSSLDEF)
HBSSLOBJ = $(patsubst $(BSSL)/src/%.c,$(OBJDIR)/hbssl/%.o,$(BSSLSRC))

CORE    := util charset conn tls bidi secret futil ctime tz ics rrule xml inflate http caldav calstore alarms
# on the Atari the TLS is TLS.OVL's: tls_ovl.c and ovl.c load it and hand
# tls.h's calls on, dsp_ovl.c the DSP's (common/README.md, "TLS.OVL")
ACORE   := $(patsubst conn,conn pad_conn,$(patsubst util,util pad_util,$(filter-out tls,$(CORE)))) ovl pad_ovl
ATARI   := libc pad_libc tos plat_tos net_tos sting gem tls_ovl pad_tlsovl
UI      := main hebkey win pad_win draw pad_draw popup pad_popup dsp_ovl views pad_views sidebar editor pad_editor dialogs field pad_field about font fontsel help av alert pad_alert aboutbox iconify clip dd mbar twin busy bgwork accmem dialog pad_dialog av_people people_ask people_file notify aboutline text pad_text pad_texta click dlgbuild lfield eye tooltip settings pad_settings
STBSSL  := hash/md5 codec/dec32le codec/enc32le

OBJDIR  := build
OBJS0   := $(OBJDIR)/crt0.o $(OBJDIR)/sting_s.o $(OBJDIR)/nf.o $(OBJDIR)/crash.o $(OBJDIR)/crash_s.o \
           $(addprefix $(OBJDIR)/,$(addsuffix .o,$(ACORE) $(ATARI) $(UI))) \
           $(addprefix $(OBJDIR)/st/,$(addsuffix .o,$(notdir $(STBSSL))))
# (cpucheck.c, the start that says which edition belongs on the machine,
# and ECal's alerts last: the code before them where 2.56 had it; then
# the date picker, so nothing of 2.58's moves for it)
# and common's gem_emu.o last of all (evnt_multi_emu: one click on an
# arrow or track, one step), pad_datepick evening it; then common's
# tosflush.o (EmuTOS's directory written after a rename, 15 Dec 2026),
# after everything that was there
OBJS    := $(OBJS0) $(OBJDIR)/version.o $(OBJDIR)/cpualert.o $(OBJDIR)/cpucheck.o $(OBJDIR)/datepick.o $(OBJDIR)/pad_datepick.o $(OBJDIR)/gem_emu.o $(OBJDIR)/tosflush.o $(OBJDIR)/pad_end.o
HDRS    := $(wildcard src/*.h atari/*.h atari/include/*.h ui/*.h \
           common/src/*.h common/atari/*.h common/atari/include/*.h common/ui/*.h common/dsp/*.h)

# what goes onto the Atari: binary/ (built, never committed)
BIN     := binary

all: $(BIN)/ecal.acc $(BIN)/ecal.prg $(BIN)/tls.ovl $(BIN)/tls060.ovl $(BIN)/tlsfb.ovl $(BIN)/roots.dat

# TLS.OVL: the family's, built in AERA-Atari and taken with common/,
# never built here (the guidelines, 7.4)
$(BIN)/tls.ovl: common/tlsovl/tls.ovl | $(BIN)
	cp $< $@

# tls060.ovl: its 68060 build, common's too, beside tls.ovl in the standard
# package only: tls_ovl.c loads it on a 68060 (_CPU 60, no _CF_) and falls
# back to tls.ovl without it (the guidelines, 7.4 and 1.1; decided 8 Dec 2026)
$(BIN)/tls060.ovl: common/tlsovl/tls060.ovl | $(BIN)
	cp $< $@

# tlsfb.ovl: the same for a FireBee's ColdFire, common's too; the FireBee
# package carries it as tls.ovl, the name tls_ovl.c loads (the guidelines,
# 7.4; decided 22 Nov 2026: the FireBee's files under their standard names)
$(BIN)/tlsfb.ovl: common/tlsovl/tlsfb.ovl | $(BIN)
	cp $< $@

# as 68000 code: no stores or loads joined into words (an odd address
# would be an address error), as in CFLAGS
STBSSLCF = $(subst -m68030,-m68000 -fno-store-merging -fdisable-tree-bswap,$(BSSLCF))
$(OBJDIR)/st/%.o: $(BSSL)/src/hash/%.c
	@mkdir -p $(dir $@)
	$(CC) $(STBSSLCF) -c -o $@ $<
$(OBJDIR)/st/%.o: $(BSSL)/src/codec/%.c
	@mkdir -p $(dir $@)
	$(CC) $(STBSSLCF) -c -o $@ $<

# one program, two names: it sees at start-up whether TOS loaded it as
# an accessory or started it as an application. ECAL.PRG has dialog.c's
# drawing by the CPU too (-DDLG_CPU: dialogs a third faster on an 8 MHz
# ST); ECAL.ACC hasn't, the 5 KB more an accessory is a first boot can't
# afford (the hub, 1 Nov 2026)
$(BIN)/ecal.acc: $(OBJDIR)/cal.elf common/tools/elf2tos.py | $(BIN)
	PRGFLAGS=7 python3 common/tools/elf2tos.py $< $@
$(BIN)/ecal.prg: $(OBJDIR)/cal_prg.elf common/tools/elf2tos.py | $(BIN)
	PRGFLAGS=7 python3 common/tools/elf2tos.py $< $@

# the FireBee package (the guidelines, 7.4; decided 22 Nov 2026: two
# packages, the same names inside): the same sources as ColdFire code, by
# common's mkfirebee.py from the rules above (cpucheck.c becomes
# cpucheck_cf.S, -lgcc ll64.c), in $(BIN)/firebee/
FBBIN   := $(BIN)/firebee
firebee: $(FBBIN)/ecal.prg $(FBBIN)/ecal.acc
$(FBBIN)/ecal.prg: $(OBJDIR)/cal_prg.elf common/tools/mkfirebee.py
	@mkdir -p $(FBBIN)
	python3 common/tools/mkfirebee.py --elf $(OBJDIR)/cal_prg.elf --outdir $(OBJDIR)/cf/ $@
$(FBBIN)/ecal.acc: $(OBJDIR)/cal.elf common/tools/mkfirebee.py
	@mkdir -p $(FBBIN)
	python3 common/tools/mkfirebee.py --elf $(OBJDIR)/cal.elf --outdir $(OBJDIR)/cfacc/ $@

# ECal's icon for the desktop: icons/, ui/icon*.h and docs/icon*.png, from
# its drawing in common/icons/ECAL.txt (the guidelines, 5.5), committed; a
# release carries icons/
icons:
	python3 common/tools/appicon.py ECAL --rsc icons/ECAL.RSC --rscnv icons/ECALNV.RSC \
		--icn icons/ECAL.ICN --mask icons/ECALMK.ICN \
		--headers ui --docs docs

# a stand-in ST-Guide for tests/hatari/help_test.py
fakeguide: $(OBJDIR)/ST-GUIDE.ACC
$(OBJDIR)/ST-GUIDE.ACC: $(OBJDIR)/fakeguide.elf common/tools/elf2tos.py
	python3 common/tools/elf2tos.py $< $@
# (gem.c's AES calls time themselves: tos.c's clock, libc's snprintf, nf.S)
FAKEGUIDE_OBJS := $(addprefix $(OBJDIR)/,crt0.o gem.o fakeguide.o tos.o libc.o nf.o)
$(OBJDIR)/fakeguide.elf: $(FAKEGUIDE_OBJS) common/atari/link.ld
	$(CC) $(LDFLAGS) -o $@ $(FAKEGUIDE_OBJS) -lgcc
$(OBJDIR)/fakeguide.o: tests/hatari/fakeguide.c common/atari/gem.h | $(OBJDIR)
	$(CC) $(CFLAGS) -c -o $@ $<

# a stand-in EContact for tests/hatari/people_test.py (the guidelines, 1.2):
# common's EContact side of PEOPLE, answering from a list of its own
fakecontact: $(OBJDIR)/ECONTACT.ACC
$(OBJDIR)/ECONTACT.ACC: $(OBJDIR)/fakecontact.elf common/tools/elf2tos.py
	python3 common/tools/elf2tos.py $< $@
FAKECONTACT_OBJS := $(addprefix $(OBJDIR)/,crt0.o gem.o fakecontact.o av.o av_people.o people_ask.o twin.o tos.o libc.o nf.o)
$(OBJDIR)/fakecontact.elf: $(FAKECONTACT_OBJS) common/atari/link.ld
	$(CC) $(LDFLAGS) -o $@ $(FAKECONTACT_OBJS) -lgcc
$(OBJDIR)/fakecontact.o: tests/hatari/fakecontact.c common/atari/gem.h common/ui/people_ask.h | $(OBJDIR)
	$(CC) $(CFLAGS) -c -o $@ $<

# a stand-in program started at boot, in front while the accessory starts
# (tests/hatari/small_acc.py)
holdfront: $(OBJDIR)/HOLDFRNT.PRG
$(OBJDIR)/HOLDFRNT.PRG: $(OBJDIR)/holdfront.elf common/tools/elf2tos.py
	python3 common/tools/elf2tos.py $< $@
HOLDFRONT_OBJS := $(addprefix $(OBJDIR)/,crt0.o gem.o holdfront.o tos.o libc.o nf.o)
$(OBJDIR)/holdfront.elf: $(HOLDFRONT_OBJS) common/atari/link.ld
	$(CC) $(LDFLAGS) -o $@ $(HOLDFRONT_OBJS) -lgcc
$(OBJDIR)/holdfront.o: tests/hatari/holdfront.c common/atari/gem.h | $(OBJDIR)
	$(CC) $(CFLAGS) -c -o $@ $<

# another program's window over ECal's under XaAES (tests/hatari/overlap_test.py)
coverwin: $(OBJDIR)/COVERWIN.PRG
$(OBJDIR)/COVERWIN.PRG: $(OBJDIR)/coverwin.elf common/tools/elf2tos.py
	python3 common/tools/elf2tos.py $< $@
COVERWIN_OBJS := $(addprefix $(OBJDIR)/,crt0.o gem.o coverwin.o tos.o libc.o nf.o)
$(OBJDIR)/coverwin.elf: $(COVERWIN_OBJS) common/atari/link.ld
	$(CC) $(LDFLAGS) -o $@ $(COVERWIN_OBJS) -lgcc
$(OBJDIR)/coverwin.o: tests/hatari/coverwin.c common/atari/gem.h | $(OBJDIR)
	$(CC) $(CFLAGS) -c -o $@ $<

PRGOBJS := $(patsubst $(OBJDIR)/pad_dialog.o,$(OBJDIR)/pad_dialogp.o,$(filter-out $(OBJDIR)/dialog.o $(OBJDIR)/pad_texta.o $(OBJDIR)/datepick.o $(OBJDIR)/pad_datepick.o $(OBJDIR)/gem_emu.o $(OBJDIR)/tosflush.o $(OBJDIR)/pad_end.o,$(OBJS))) $(OBJDIR)/dialog_cpu.o $(OBJDIR)/datepick.o $(OBJDIR)/pad_datepickp.o $(OBJDIR)/gem_emu.o $(OBJDIR)/tosflush.o $(OBJDIR)/pad_end.o
SHIPDIR := build
ifneq ($(AESPROF),)
ifneq ($(OBJDIR),$(SHIPDIR))
# the timed build (make AESPROF=..., speed_test.py's) linked at the shipped
# build's places modulo 256, as the 68030's caches see them, so the rig
# times the layout that ships (common/tools/profpad.py; the hub, 17 Nov
# 2026): the objects AES_PROFILE changes are left out of the comparison,
# and pads after them put the rest back. The shipped build is made first
TIMED   := draw field gem main sidebar views win
EXCL    := $(foreach o,$(TIMED),--exclude $(SHIPDIR)/$(o).o --exclude $(OBJDIR)/$(o).o)
$(SHIPDIR)/cal.elf $(SHIPDIR)/cal_prg.elf &: FORCE
	$(MAKE) OBJDIR=$(SHIPDIR) AESPROF= VIEWSLICE= STACKPROBE= $(SHIPDIR)/cal.elf $(SHIPDIR)/cal_prg.elf
$(OBJDIR)/cal.elf: $(OBJS) common/atari/link.ld $(SHIPDIR)/cal.elf common/tools/profpad.py common/atari/codepad.S
	python3 common/tools/profpad.py --ship $(SHIPDIR)/cal.elf --out $@ --cpu=-m68000 --dir $(OBJDIR)/pads_acc \
	    $(EXCL) -- $(CC) $(LDFLAGS) $(OBJS) -lgcc
$(OBJDIR)/cal_prg.elf: $(PRGOBJS) common/atari/link.ld $(SHIPDIR)/cal_prg.elf common/tools/profpad.py common/atari/codepad.S
	python3 common/tools/profpad.py --ship $(SHIPDIR)/cal_prg.elf --out $@ --cpu=-m68000 --dir $(OBJDIR)/pads_prg \
	    $(EXCL) -- $(CC) $(LDFLAGS) $(PRGOBJS) -lgcc
SHIPPED := 1
endif
endif
ifndef SHIPPED
# (the map beside each ELF: profpad.py reads where the read-only data starts)
$(OBJDIR)/cal.elf: $(OBJS) common/atari/link.ld
	$(CC) $(LDFLAGS) -Wl,-Map,$@.map -o $@ $(OBJS) -lgcc
$(OBJDIR)/cal_prg.elf: $(PRGOBJS) common/atari/link.ld
	$(CC) $(LDFLAGS) -Wl,-Map,$@.map -o $@ $(PRGOBJS) -lgcc
endif
$(OBJDIR)/dialog_cpu.o: common/ui/dialog.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) -DDLG_CPU -c -o $@ $<
# common's long fields (dlgbuild's db_long and db_pass), beside ECal's own
# field.c (its FIELD dialogs): lfield.o, the name field.o being ECal's
$(OBJDIR)/lfield.o: common/ui/field.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: src/%.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) -c -o $@ $<
$(OBJDIR)/%.o: atari/%.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) -c -o $@ $<
$(OBJDIR)/%.o: ui/%.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) -c -o $@ $<
$(OBJDIR)/%.o: common/src/%.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) -c -o $@ $<
$(OBJDIR)/%.o: common/atari/%.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) -c -o $@ $<
$(OBJDIR)/%.o: common/ui/%.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) -c -o $@ $<
# the stack, one size for every Atari: what the rigs measured (STACKFREE
# with make STACKPROBE=1: 16.8 KB at most, a Direct connection's TLS
# handshake on the Falcon; 14 KB syncing through the Gateway on the 1 MB ST),
# with room for STinG, whose calls run on it; 48 KB left a 1 MB ST's
# desktop none
STACK   ?= 24576
$(OBJDIR)/crt0.o: common/atari/crt0.S Makefile | $(OBJDIR)
	$(CC) -m68000 -DSTACK_SIZE=$(STACK) -c -o $@ $<
$(OBJDIR)/sting_s.o: common/atari/sting.S | $(OBJDIR)
	$(CC) -m68000 -c -o $@ $<
$(OBJDIR)/nf.o: common/atari/nf.S | $(OBJDIR)
	$(CC) -m68000 -c -o $@ $<
$(OBJDIR)/crash_s.o: common/atari/crash.S | $(OBJDIR)
	$(CC) -m68000 -c -o $@ $<
# the pads that keep the code after a grown shared file where it was
# (atari/pad_*.S; the guidelines' Speed, a row slower is put back first)
$(OBJDIR)/pad_%.o: atari/pad_%.S | $(OBJDIR)
	$(CC) -m68000 -c -o $@ $<

$(OBJDIR) $(BIN):
	mkdir -p $@

# the version: VERSION holds the last release (major.minor, e.g. 1.97),
# and the build never writes it; every build shows it as it is.
# tools/bump.py starts a release.
VERSION_STR := $(shell cat VERSION)

# written again whenever the string changes
$(OBJDIR)/version.c: FORCE | $(OBJDIR)
	@printf '/* written by the Makefile: do not edit */\nconst char cal_version[] = "%s";\n' "$(VERSION_STR)" > $@.new
	@if cmp -s $@.new $@; then rm $@.new; else mv $@.new $@; fi
FORCE:
$(OBJDIR)/version.o: $(OBJDIR)/version.c
	$(CC) $(CFLAGS) -c -o $@ $<

# ---- host build: the same calendar core, for tests and cal-cli ----
HOSTCC     ?= cc
HOSTCFLAGS := -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare \
              -Wno-format-truncation -Isrc -Icommon/src -fsanitize=address,undefined
HOSTSRC    := $(foreach m,$(CORE),$(firstword $(wildcard src/$(m).c common/src/$(m).c))) tests/host/plat_posix.c tests/host/version_host.c
HOSTLIB    := $(OBJDIR)/libbearssl-host.a

$(OBJDIR)/hbssl/%.o: $(BSSL)/src/%.c
	@mkdir -p $(dir $@)
	$(HOSTCC) -O2 -w -I$(BSSL)/inc -I$(BSSL)/src -c -o $@ $<

$(HOSTLIB): $(HBSSLOBJ)
	rm -f $@
	ar rcs $@ $^

$(OBJDIR)/cal-cli: tests/host/cal_cli.c $(HOSTSRC) $(HDRS) $(HOSTLIB) | $(OBJDIR)
	$(HOSTCC) $(HOSTCFLAGS) -I$(BSSL)/inc -o $@ tests/host/cal_cli.c $(HOSTSRC) $(HOSTLIB)

$(OBJDIR)/unit: tests/unit.c $(HOSTSRC) $(HDRS) $(HOSTLIB) | $(OBJDIR)
	$(HOSTCC) $(HOSTCFLAGS) -I$(BSSL)/inc -o $@ tests/unit.c $(HOSTSRC) $(HOSTLIB)

$(OBJDIR)/mkroots: common/tools/mkroots.c $(HOSTSRC) $(HDRS) $(HOSTLIB) | $(OBJDIR)
	$(HOSTCC) $(HOSTCFLAGS) -I$(BSSL)/inc -o $@ common/tools/mkroots.c $(HOSTSRC) $(HOSTLIB)

# the root certificates: Mozilla's list, kept in common/
$(BIN)/cacert.pem: common/certs/CACERT.PEM | $(BIN)
	cp $< $@
# made again, and mkroots with it, whenever common/ changes: the rigs use
# build/mkroots too, and an old one wrote ROOTS.DAT in an old format
$(BIN)/roots.dat: $(BIN)/cacert.pem $(OBJDIR)/mkroots
	$(OBJDIR)/mkroots $(BIN)/cacert.pem $@

# the help file for ST-Guide and HypView, from docs/GUIDE.md; needs hcp
# (github.com/th-otto/hypview): make help HCP=/path/to/hcp
HCP     ?= hcp
help: $(BIN)/ecal.hyp
$(BIN)/ecal.hyp: docs/GUIDE.md tools/guide2stg.py VERSION docs/front.json docs/help/WINDOW.IMG \
                 common/help/ECAL.IMG common/tools/helpfront.py common/tools/gemimg.py | $(OBJDIR) $(BIN)
	python3 tools/guide2stg.py docs/GUIDE.md $(OBJDIR)/ECAL.STG VERSION
	python3 common/tools/helpfront.py page docs/front.json $(OBJDIR)/ECAL.STG $(OBJDIR)/ECAL.STG
	$(HCP) -o $@ $(OBJDIR)/ECAL.STG

# a release: two packages and nothing else (the guidelines, 7.4; decided
# 22 Nov 2026: two zip files, one for each platform), dist/ecal-x.y.zip
# for the ST, TT and Falcon and dist/ecal-x.y-firebee.zip for the FireBee,
# the same names in both (the icons in icons/): the FireBee's ECAL.PRG and
# ECAL.ACC (make firebee) and TLS.OVL, common's ColdFire build (tlsfb.ovl)
# under the standard name; tls060.ovl in the standard one only. Every name in lowercase (the guidelines, 6.6)
DIST    := $(BIN)/ecal.acc $(BIN)/ecal.prg $(BIN)/tls.ovl $(BIN)/tls060.ovl $(BIN)/cacert.pem $(BIN)/roots.dat \
           $(BIN)/ecal.hyp $(BIN)/ecal.ref
FBDIST  := $(FBBIN)/ecal.acc $(FBBIN)/ecal.prg $(BIN)/cacert.pem $(BIN)/roots.dat \
           $(BIN)/ecal.hyp $(BIN)/ecal.ref
ICONS   := icons/ECAL.RSC icons/ECALNV.RSC icons/ECAL.ICN icons/ECALMK.ICN
dist: all firebee help
	rm -rf dist
	mkdir -p dist/zip/icons dist/fbzip/icons
	cp $(DIST) dist/zip/
	cp $(FBDIST) dist/fbzip/
	cp $(BIN)/tlsfb.ovl dist/fbzip/tls.ovl
	for f in $(ICONS); do b=$$(basename $$f | tr A-Z a-z); \
		cp $$f dist/zip/icons/$$b; cp $$f dist/fbzip/icons/$$b; done
	cd dist/zip && zip -q -9 -r ../ecal-$(VERSION_STR).zip .
	cd dist/fbzip && zip -q -9 -r ../ecal-$(VERSION_STR)-firebee.zip .
	rm -rf dist/zip dist/fbzip
	@if ls dist | grep -q '[A-Z]' || unzip -Z1 dist/ecal-$(VERSION_STR).zip | grep -q '[A-Z]' || \
	    unzip -Z1 dist/ecal-$(VERSION_STR)-firebee.zip | grep -q '[A-Z]'; then \
		echo "dist: a name with capitals (the guidelines, 6.6)"; exit 1; fi
	@unzip -Z1 dist/ecal-$(VERSION_STR).zip | grep -qx tls060.ovl && \
	    ! unzip -Z1 dist/ecal-$(VERSION_STR)-firebee.zip | grep -qx tls060.ovl || \
		{ echo "dist: tls060.ovl in the standard zip only (the guidelines, 7.4)"; exit 1; }

# ---- fuzzing (the AERA guidelines, 7.1): what servers send, from
# libFuzzer, with AddressSanitizer and UBSan. The network is
# common/tests/fuzz/fuzz_net.c: the server says the fuzz input. Needs
# clang with libFuzzer (Debian/Ubuntu: clang, libclang-rt-dev); make fuzz
# runs each target FUZZTIME seconds from tests/fuzz/seeds (mkseeds.py)
FUZZCC    ?= clang
FUZZTIME  ?= 60
FUZZERS   := dav ics rrule xml inflate
FUZZFLAGS := -g -O1 -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=undefined -DFUZZ_NET \
             -Isrc -Icommon/src -Icommon/tests/fuzz -I$(BSSL)/inc

$(OBJDIR)/fuzz_%: tests/fuzz/fuzz_%.c $(HOSTSRC) $(HDRS) $(HOSTLIB) common/tests/fuzz/fuzz_net.c | $(OBJDIR)
	$(FUZZCC) $(FUZZFLAGS) -o $@ $< $(HOSTSRC) common/tests/fuzz/fuzz_net.c $(HOSTLIB)

fuzz: $(addprefix $(OBJDIR)/fuzz_,$(FUZZERS))
	@for f in $(FUZZERS); do \
	  mkdir -p $(OBJDIR)/corpus/$$f; \
	  echo "fuzz_$$f: $(FUZZTIME) s"; \
	  $(OBJDIR)/fuzz_$$f -max_total_time=$(FUZZTIME) -timeout=10 -rss_limit_mb=1024 \
	    -artifact_prefix=$(OBJDIR)/crash-$$f- $(OBJDIR)/corpus/$$f tests/fuzz/seeds/$$f \
	    $$(ls -d tests/fuzz/found/$$f 2>/dev/null) \
	    > $(OBJDIR)/fuzz_$$f.log 2>&1 || { tail -40 $(OBJDIR)/fuzz_$$f.log; exit 1; }; \
	  grep -E "^#[0-9]+.*DONE" $(OBJDIR)/fuzz_$$f.log | tail -1; \
	done

# the same targets without libFuzzer (common/tests/fuzz/replay.c), with
# this computer's compiler: make test runs the seeds again, and the inputs
# that once broke a parser (tests/fuzz/found)
REPLAYFLAGS := $(HOSTCFLAGS) -fno-sanitize-recover=undefined -DFUZZ_NET -Icommon/tests/fuzz -I$(BSSL)/inc
REPLAYSRC   := common/tests/fuzz/fuzz_net.c common/tests/fuzz/replay.c

$(OBJDIR)/replay_%: tests/fuzz/fuzz_%.c $(HOSTSRC) $(HDRS) $(HOSTLIB) $(REPLAYSRC) | $(OBJDIR)
	$(HOSTCC) $(REPLAYFLAGS) -o $@ $< $(HOSTSRC) $(REPLAYSRC) $(HOSTLIB)

# a turn between an answer's head and its body (conn_rest), on fuzz_net.c's network
$(OBJDIR)/httprest: tests/httprest.c $(HOSTSRC) $(HDRS) $(HOSTLIB) common/tests/fuzz/fuzz_net.c | $(OBJDIR)
	$(HOSTCC) $(REPLAYFLAGS) -o $@ tests/httprest.c $(HOSTSRC) common/tests/fuzz/fuzz_net.c $(HOSTLIB)

# a series' occurrences the same with and without the jump to the range
RRJUMP_SRC := tests/rrjump.c src/rrule.c src/ics.c common/src/ctime.c common/src/tz.c common/src/util.c \
              common/src/charset.c tests/host/plat_posix.c tests/host/version_host.c
$(OBJDIR)/rrjump: $(RRJUMP_SRC) $(HDRS) | $(OBJDIR)
	$(HOSTCC) $(HOSTCFLAGS) -o $@ $(RRJUMP_SRC)

# the same as 68000 code under qemu-m68k: the digest must match the build machine's
rrjump-m68k: $(RRJUMP_SRC) | $(OBJDIR)
	m68k-linux-gnu-gcc -m68000 -O2 -static -w -Isrc -Icommon/src -o $(OBJDIR)/rrjump-m68k $(RRJUMP_SRC)
	qemu-m68k $(OBJDIR)/rrjump-m68k

test: $(OBJDIR)/unit $(addprefix $(OBJDIR)/replay_,$(FUZZERS)) $(OBJDIR)/cal-cli $(OBJDIR)/rrjump $(OBJDIR)/httprest
	$(OBJDIR)/unit
	$(OBJDIR)/httprest
	$(OBJDIR)/rrjump
	CLI=$(OBJDIR)/cal-cli tests/alarms.sh
	CLI=$(OBJDIR)/cal-cli tests/snaptest.sh
	CLI=$(OBJDIR)/cal-cli tests/inftest.sh
	@for f in $(FUZZERS); do \
	  $(OBJDIR)/replay_$$f tests/fuzz/seeds/$$f $$(ls -d tests/fuzz/found/$$f 2>/dev/null) || exit 1; \
	done
	python3 -m unittest discover -s gateway -p 'test_aeragate.py'
	python3 -m unittest discover -s gateway -p 'test_ecalgate.py'
	@if command -v $(CC) >/dev/null; then $(MAKE) --no-print-directory oddaccess; \
	else echo "oddaccess: no $(CC) here, left to CI's Atari build"; fi
	@if command -v $(CC) >/dev/null && command -v qemu-m68k >/dev/null; then $(MAKE) --no-print-directory core-cf; \
	else echo "core-cf: no $(CC) or qemu-m68k here (the core as ColdFire code)"; fi

# a word or long at an odd stack offset: an address error on a 68000
# (common/tools/oddaccess.py), in every 68000 program built here
ODDELFS := $(OBJDIR)/cal.elf $(OBJDIR)/fakeguide.elf
oddaccess: $(ODDELFS)
	python3 common/tools/oddaccess.py $(ODDELFS)

# the programs built to time themselves, in build/prof/bin, for
# tests/hatari/quiet_test.py (binary/ stays as it is)
profile:
	$(MAKE) OBJDIR=build/prof BIN=build/prof/bin AESPROF=50 all

itest: $(OBJDIR)/cal-cli
	tests/integration.sh

clean:
	rm -rf $(OBJDIR) $(BIN) dist

# the showcase pictures (the guidelines 1.5): docs/showcase-*.png, on the
# reference configuration, Falcon-4:256 with TOS 4.04 and NVDI
shots: all $(OBJDIR)/cal-cli
	AERA_WITH_NVDI=1 python3 tests/hatari/showcase.py $(OBJDIR)/shots --update

.PHONY: icons fakeguide fakecontact holdfront coverwin all help dist test itest fuzz clean profile rrjump-m68k oddaccess shots FORCE

# ---- the core as ColdFire code (the FireBee edition, guidelines 7.4) ----
# tests/rrjump.c (the parser, a series' occurrences, the time zones) and
# tests/corecheck.c built with -mcpu=5475 against common's atari/libc.c,
# the FireBee package's own, run under qemu-m68k -cpu cfv4e (tests/coldfire/cfrun.c:
# GEMDOS's memory calls stood in for); their output must be the host's,
# byte for byte
CFT     := common/tests/coldfire
CFFLAGS := -mcpu=5475 -O2 -fomit-frame-pointer -ffreestanding -fno-builtin -fno-pic -fno-pie \
           -fno-tree-loop-distribute-patterns -w -DCAL_TOS -nostdinc -isystem $(GCCINC) \
           -Iatari/include -Icommon/atari/include -Isrc -Icommon/src -I$(CFT)
CFCORE  := src/rrule.c src/ics.c common/src/ctime.c common/src/tz.c common/src/util.c common/src/charset.c \
           common/atari/libc.c
CFD     := $(OBJDIR)/corecf
CFLD    := $(CC) -mcpu=5475 -nostdlib -static -no-pie -Wl,-z,noexecstack
$(CFD)/%.o: %.c $(HDRS)
	@mkdir -p $(dir $@)
	$(CC) $(CFFLAGS) -c -o $@ $<
$(CFD)/rt.o: $(CFT)/rt.S
	@mkdir -p $(dir $@)
	$(CC) -mcpu=5475 -c -o $@ $<
$(CFD)/tests/%.cf.o: tests/%.c $(HDRS)
	@mkdir -p $(dir $@)
	$(CC) $(CFFLAGS) -Dmain=cf_main -Dprintf=cf_printf -c -o $@ $<
$(CFD)/ll64.o: common/atari/ll64.c
	@mkdir -p $(dir $@)
	$(CC) $(CFFLAGS) -c -o $@ $<
# (no -lgcc, which is 68020 code: common's ll64.c, as tools/mkfirebee.py)
CFOBJS  := $(addprefix $(CFD)/,$(CFCORE:.c=.o)) $(CFD)/tests/coldfire/cfrun.o $(CFD)/$(CFT)/gemdos.o $(CFD)/rt.o \
           $(CFD)/ll64.o
$(CFD)/%-cf: $(CFD)/tests/%.cf.o $(CFOBJS)
	$(CFLD) -o $@ $^
# the calendars corecheck reads, as C strings: bigcal.py's (a fixed day) and the fuzz seeds
CORECALS := $(wildcard tests/fuzz/seeds/ics/*)
$(CFD)/corecal.h: tests/coldfire/mkcorecal.py tests/host/bigcal.py $(CORECALS)
	@mkdir -p $(CFD)/cal
	python3 tests/host/bigcal.py $(CFD)/cal 20261122 --big
	python3 tests/coldfire/mkcorecal.py $@ $(CFD)/cal/FAMILY.ICS $(CFD)/cal/HOME.ICS \
	    $(CFD)/cal/SUBS.ICS $(CFD)/cal/WORK.ICS $(CORECALS)
$(CFD)/tests/corecheck.cf.o: $(CFD)/corecal.h
$(CFD)/tests/corecheck.cf.o: CFFLAGS += -I$(CFD)
CORECHECK_SRC := tests/corecheck.c src/rrule.c src/ics.c common/src/ctime.c common/src/tz.c common/src/util.c \
                 common/src/charset.c tests/host/plat_posix.c tests/host/version_host.c
$(OBJDIR)/corecheck: $(CORECHECK_SRC) $(CFD)/corecal.h $(HDRS) | $(OBJDIR)
	$(HOSTCC) $(HOSTCFLAGS) -I$(CFD) -o $@ $(CORECHECK_SRC)
core-cf: $(OBJDIR)/rrjump $(CFD)/rrjump-cf $(OBJDIR)/corecheck $(CFD)/corecheck-cf
	@for t in rrjump corecheck; do \
	  $(OBJDIR)/$$t > $(CFD)/$$t.host || exit 1; \
	  qemu-m68k -cpu cfv4e $(CFD)/$$t-cf > $(CFD)/$$t.cf || { echo "$$t-cf failed"; exit 1; }; \
	  cmp $(CFD)/$$t.host $(CFD)/$$t.cf || exit 1; \
	  echo "$$t, ColdFire as the host: $$(tail -n 1 $(CFD)/$$t.cf)"; \
	done
