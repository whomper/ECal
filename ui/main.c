/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * main.c - Calendar: start-up as a desk accessory or as a program, the
 * event loop, reminders, refreshing, and the commands behind the
 * toolbar's menu.
 *
 * As an accessory (ECAL.ACC in the boot drive's root) it waits in
 * the Desk menu: choosing "ECal" opens the window over whatever
 * program is running. Reminders pop up even while the window is closed.
 * Its files live in X:\ECAL\ on the boot drive. As a program
 * (ECAL.PRG) it keeps them next to itself and ends when the window
 * closes.
 */
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "ui.h"
#include "click.h"
#include "conn.h"
#include "secret.h"
#include "busy.h"
#include "tls.h"
#include "tlsovl.h"
#include "people_ask.h"
#include "people_file.h"
#include "../src/http.h"
#include "../src/plat.h"
#include "util.h"
#include "bidi.h"
#include "../src/version.h"
#include "crash.h"
#include "av.h"
#include "dd.h"
#include "aboutbox.h"
#include "mbar.h"
#include "twin.h"
#include "bgwork.h"
#include "accmem.h"
#include "dialog.h"
#include "../src/alarms.h"
#include "notify.h"
#include "tooltip.h"

short vdi_h, cw, ch, scr_w, scr_h, desk_x, desk_y, desk_w, desk_h, planes;
short gl_wchar, gl_hchar, ap_id, is_acc, ncolors, quit_now;
extern short _is_acc;		/* crt0.S */

static short menu_id = -1;
static int data_ready;

/* 1 once the calendars are read (the About box's count) */
int calendars_read(void)
{
	return data_ready;
}
static int settings_ready;	/* ECAL.INF read: at the first opening, or in the background */
static int fonts_ready;		/* the window's font set up (at the first opening only:
				   GDOS fonts loaded at boot would be the program in front's) */
static char workdir[160];	/* ECal's folder: calendars, keys, certificates, log */
static char inf_file[40];	/* ECAL.INF, in the root of the boot drive */
static unsigned long last_refresh, last_minute;
/* the accessory's background refresh (work_step) */
static int bg_next = -1;		/* the next calendar to refresh, -1 none */
static int bg_first = 1;		/* the first refresh after START= still to come */
static int bg_changed;			/* this round: 1 events changed, 2 ECAL.INF to write */
static CTIME alarm_checked;	/* the clock's time the reminders were last looked at */
static long alarm_day;
static long shown_today = -1;

/* ---------------- small things ---------------- */

/* settings changed by a click (a calendar shown or hidden, the window
   moved) are written a few seconds later, when nothing else happens: the
   click shows at once instead of waiting for the disk. Closing the window
   or quitting writes them at once */
static int settings_dirty;
static unsigned long settings_at;
static int about_readied;	/* the About box's icon map made (its first timer event) */

void settings_later(void)
{
	settings_dirty = 1;
	settings_at = pf_ms();
}

static void save_alarms(void);

/* the accessory, its window closed, writes ECAL.INF in the background:
   1 and 2 its text, 3 the file */
static int inf_stage;
static SBUF inf_text;

void settings_flush(void)
{
	if (settings_dirty || inf_stage) {
		settings_dirty = 0;
		inf_stage = 0;
		sb_free(&inf_text);
		store_save_settings();
		save_alarms();		/* ALARMS.IDX's stamp: ECAL.INF changed (in steps) */
	}
}

/* Closing the window (quitting: also the program): each step on the
   info line, so a slow one (a secure connection to say goodbye to, a
   floppy to write to) doesn't look like a hang */
void closing_down(int quitting)
{
	char host[100], m[160];
	busy(1);
	if (settings_dirty) {
		status("Closing: saving your settings...");
		settings_flush();
	}
	if (quitting) {
		http_kept_host(host, sizeof(host));
		if (host[0]) {
			snprintf(m, sizeof(m), "Closing: ending the connection to %s...", host);
			status(m);
		}
		http_close_all();
	}
	if (opt.log) {
		status("Closing: writing ECAL.LOG...");
		conn_log_flush();
	}
	status(quitting ? "Closing ECal..." : "Closing the window...");
	busy(0);
}

/* the info line (the Hebrew keyboard's badge is in the toolbar) */
void status(const char *msg)
{
	crash_note(msg);		/* for CRASH.LOG, should ECal crash */
	if (win_h <= 0)
		return;
	win_status(msg);
}

/* the bee; while it shows, Esc or Undo stops the network (busy.h) */
void busy(int on)
{
	busy_bee(on);
}

/* a password that can't be encrypted goes into ECAL.INF as it is, and the
   user is told, once (the AERA guidelines, 7.2) */
static void warn_plain(const char *keyfile)
{
	alert(1, "[1][ECal can't write its key file, %s, so the passwords in ECAL.INF are kept unencrypted. "
		 "Is the disk locked or full?][ OK ]", keyfile);
}

void set_logging(void)
{
	conn_log_flush();
	conn_log_size = pf_handle_size;	/* the log's cap (256 KB, then the .OLD file) from the open handle: conn.c */
	if (opt.log)
		path_join(conn_logfile, sizeof(conn_logfile), workdir, "ecal.log");
	else
		conn_logfile[0] = 0;
}

static void updated_status(void);

/* the Hebrew keyboard switched (common/ui/hebkey.c): its badge at the
   toolbar's right end (the info line is the AES's: guideline 5.3) and
   the info line again */
static void kbd_changed(void)
{
	if (win_h > 0) {
		win_layout();
		win_redraw(&r_tool);
	}
	if (data_ready)
		updated_status();
}

void after_change(void)
{
	alarms_changed();	/* the reminders built again, in the background */
	views_select_none();
	views_invalidate();
	win_redraw(0);
	if (cal_note[0]) {
		status(cal_note);	/* a save that went another way: said once */
		cal_note[0] = 0;
	}
}

/* ---------------- Direct connection ---------------- */

/* Direct connection (FALCON= in ECAL.INF): the TLS on this Atari, from
   TLS.OVL in ECal's folder (the guidelines, 7.4). Loaded now, when it is
   ticked, so a missing file or a 68000 is said at once */
int falcon_mode_set(int on)
{
	if (on) {
		char err[160];
		if (!tls_ovl_load(err, sizeof(err))) {
			if (is_acc && strstr(err, "no memory")) {
				mem_ran_out();	/* more at the next start (MEMKB=) */
				alert(1, "[3][%s.|ECal takes more memory at the next start: restart, then tick it again.][ OK ]", err);
			} else {
				alert(1, "[3][%s.][ OK ]", err);
			}
			return 0;
		}
		if (!pf_exists(conn_cacert)) {
			alert(1, "[3][A Direct connection needs the root certificates: put CACERT.PEM and ROOTS.DAT in ECal's folder.][ OK ]");
			return 0;
		}
	}
	opt.falcon = (short)on;
	http_close_all();
	falcon_dsp_init();
	falcon_dsp_ec_init();
	store_save_settings();
	return 1;
}

/* ---------------- refreshing ---------------- */

static void updated_status(void)
{
	char s[120], lab[16];
	DT d;
	CTIME now = now_utc();
	ct_split(tz_to_local(view_zone(), now), &d);
	tz_label(view_zone(), now, lab, sizeof(lab));
	if (opt.offline)
		snprintf(s, sizeof(s), "Working offline   %s %s", tz_city(view_zone()), lab);
	else
		snprintf(s, sizeof(s), "Updated %02d:%02d   %s %s", d.hour, d.min, tz_city(view_zone()), lab);
	status(s);
}

void status_updated(void)
{
	if (data_ready)
		updated_status();
	else
		status("");
}

static void refresh(int force, int quiet)
{
	int r;
	if (!naccts)
		return;
	if (opt.offline) {
		if (!quiet)
			alert(1, "[1][ECal is working offline.|Switch it off in the menu (the button at the right of the toolbar) to refresh.][ OK ]");
		return;
	}
	busy(1);
	status("Updating...");
	conn_log_hold(1);
	r = sync_all(force);
	conn_log_hold(0);
	busy(0);
	last_refresh = pf_ms();
	bg_first = 0;
	after_change();
	if (r < 0) {
		status(cal_err);
		if (!quiet)
			alert(1, "[1][%s][ OK ]", cal_err);
	} else {
		updated_status();
	}
}

void cmd_refresh(int force)
{
	refresh(force, 0);
}

/* every event fetched again, none of ECal's copy kept: for a copy gone
   wrong (Refresh everything keeps each event whose copy matches) */
static void cmd_download_again(void)
{
	if (alert(1, "[2][Download every calendar again?|ECal's copy is replaced by the|servers'. Calendars on this|Atari stay as they are.][Download|Cancel]") == 1)
		refresh(SYNC_AGAIN, 0);
}

/* subscriptions with their own interval, and "refresh all every..." */
static void auto_refresh(void)
{
	unsigned long now = pf_ms();
	int i, due = 0;
	if (!naccts || opt.offline)
		return;
	if (opt.refresh > 0 && now - last_refresh > (unsigned long)opt.refresh * 60000UL)
		due = 1;
	for (i = 0; i < ncals && !due; i++) {
		ACCOUNT *a = &accts[cals[i].acct];
		if (a->refresh > 0 && cals[i].synced &&
		    now_utc() - cals[i].synced >= a->refresh && now - last_refresh > 60000UL) {
			busy(1);
			status("Updating...");
			sync_calendar(&cals[i], 0);
			busy(0);
			store_save_settings();
			after_change();
			updated_status();
			last_refresh = now;
			return;
		}
	}
	if (due)
		refresh(0, 1);
}

/* ---------------- reminders ---------------- */

static void open_window(void);

/* a reminder's notification (BGEM.NG, the guidelines, 4.5): its day, by
   the number given with it, for its Show button */
static long note_day[8];
static short note_next;

static void reminder_clicked(short id, short button)
{
	if (button != 1 || id < 0 || id >= 8)
		return;			/* Later */
	if (win_h <= 0)
		open_window();
	if (win_h > 0)
		views_goto(note_day[id], V_DAY);
}

static void show_alarm(const ALARM *a, void *ud)
{
	char t[16], line[100];
	DT d;
	long days = ct_days(a->start) - ct_days(now_clock());
	short b;
	(void)ud;
	ct_split(a->start, &d);
	fmt_time(d.hour, d.min, opt.h24, t, sizeof(t));
	if (a->allday)
		snprintf(line, sizeof(line), "%s", days == 0 ? "today" : days == 1 ? "tomorrow" : "all day");
	else if (days == 0)
		snprintf(line, sizeof(line), "today at %s", t);
	else if (days == 1)
		snprintf(line, sizeof(line), "tomorrow at %s", t);
	else
		snprintf(line, sizeof(line), "%s %d %s, %s", wday_short[d.wday], d.day, month_short[d.mon - 1], t);
	{
		/* where BGEM.NG shows notifications, a reminder is one; where
		   notify_send gives 0, the bell and the alert, as always (the
		   guidelines, 4.5) */
		char text[200];
		short id = note_next;
		snprintf(text, sizeof(text), "%s%s%s", line, a->place[0] ? "|" : "", a->place);
		note_day[id] = ct_days(a->start);
		if (notify_send(a->title, text, "Show|Later", id)) {
			note_next = (short)((note_next + 1) & 7);
			return;
		}
	}
	Bconout(2, 7);
	/* OK last: Esc only dismisses it (guideline 3.5) */
	b = alert(2, "[1][%s|%s%s%s][Show| OK ]", a->title, line, a->place[0] ? "|" : "", a->place);
	if (b == 1) {
		if (win_h <= 0)
			open_window();
		if (win_h > 0)
			views_goto(ct_days(a->start), V_DAY);
	}
}

/* the reminders whose time came since the last look: a clock
   comparison with the queue (src/alarms.c), built in the background */
static void check_alarms(void)
{
	CTIME now = now_clock(), from;
	if (!opt.alarms)
		return;
	if (alarm_checked == 0 || now - alarm_checked > 2 * MIN_PER_DAY || now < alarm_checked) {
		alarm_checked = now;		/* first look: nothing from the past */
		return;
	}
	if (now == alarm_checked)
		return;
	from = alarm_checked;
	alarm_checked = now;		/* before the alerts: they wait for the user */
	alarms_due(from, now, show_alarm, 0);
}

/* ALARMS.IDX next to the caches: the accessory's reminders at boot.
   Written in steps: each file's stamp is a directory search */
static const char *idx_files[MAXCAL + 1];
static int idx_n, idx_i = -1;		/* idx_i: the next file to stamp; -1 none */
static unsigned long idx_stamp;
/* what ALARMS.IDX on the disk says (guidelines 6.5: not written again
   when nothing in it would change): its queue and settings, and our
   writes to the files it was made from (store_gen) by then */
static int idx_known;
static unsigned long idx_q, idx_gen, idx_q_new, idx_gen_new;

static unsigned long idx_contents(void)
{
	return alarms_hash() ^ ((unsigned long)opt.alarms << 1) ^ ((unsigned long)opt.h24 << 2);
}

static void save_alarms(void)
{
	if (!workdir[0] || !settings_ready || !alarm_built)
		return;
	idx_q_new = idx_contents();
	idx_gen_new = store_gen;
	if (idx_known && idx_q_new == idx_q && idx_gen_new == idx_gen)
		return;		/* as it is on the disk */
	idx_n = store_files(idx_files, MAXCAL + 1);
	idx_i = 0;
	idx_stamp = ALARM_STAMP0;
}

static int save_alarms_pending(void)
{
	return idx_i >= 0;
}

/* ALARMS.IDX waits for a refresh's end, and for ECAL.INF it leads to (the
   ctags): its stamp has them all, so written before them it would be
   written again after (guidelines 6.5) */
static int idx_wait(void)
{
	return sync_busy() || bg_next >= 0 || settings_dirty || inf_stage;	/* (to its end step: the ctags) */
}

static void save_alarms_step(void)
{
	char p[200];
	if (idx_i == 0 && store_known(&idx_stamp)) {
		idx_i = idx_n;	/* the files' last look stands: none of its own */
		return;
	}
	if (idx_i < idx_n) {
		idx_stamp = alarms_stamp_add(idx_stamp, idx_files[idx_i++]);
		if (idx_i == idx_n)
			store_adopt(idx_stamp);	/* a look, as store_changed's */
		return;
	}
	if (idx_i == idx_n) {
		path_join(p, sizeof(p), workdir, "alarms.idx");
		alarms_save_begin(p, idx_files, idx_n, idx_stamp, opt.alarms, opt.h24);
		idx_i++;
		return;
	}
	switch (alarms_save_step()) {
	case 0:
		idx_known = 1;	/* written */
		idx_q = idx_q_new;
		idx_gen = idx_gen_new;
		/* fall through */
	case -1:
		idx_i = -1;
	}
}

static void alarms_boot(void)
{
	char p[200];
	int on = 1, h24 = opt.h24;
	if (!workdir[0])
		return;
	path_join(p, sizeof(p), workdir, "alarms.idx");
	if (alarms_load(p, now_clock(), &on, &h24)) {
		opt.alarms = (short)on;
		opt.h24 = (short)h24;
	}
}

/* ---------------- commands ---------------- */

void cmd_new_event(void)
{
	editor_new(cur_day, -1, 0);
}

void cmd_delete_selected(void)
{
	EVENT *e = sel_occ.ev;
	EVENT *m;
	CTIME occ;
	int how = SAVE_ALL, ok;
	if (!e)
		return;
	if (!cal_writable(&cals[e->cal])) {
		alert(1, "[1][This event is in a calendar you can't change.][ OK ]");
		return;
	}
	m = ev_master(e);
	occ = sel_occ.orig;	/* the start the series gave it, even if it was moved */
	if (m && m->rr) {
		short b = alert(1, "[2][Delete only this occurrence of|\"%s\",|or this and all future ones?][Only this|All future|Cancel]",
				e->summary ? e->summary : "");
		if (b == 3)
			return;
		how = b == 1 ? SAVE_THIS : SAVE_FUTURE;
	} else if (alert(2, "[2][Delete \"%s\"?][Delete|Cancel]", e->summary ? e->summary : "New Event") != 1) {
		return;
	}
	busy(1);
	ok = ev_delete(e, how, occ);
	busy(0);
	if (!ok)
		alert(1, "[1][Couldn't delete it:|%s][ OK ]", cal_err);
	after_change();
}

static void import_file(int cal, const char *path);

/* an .ics file picked in the file selector; 0 for none */
static int pick_ics(char *path, int size)
{
	char name[20] = "", dir[200];
	short button = 0;
	snprintf(dir, sizeof(dir), "%s\\*.ics", workdir);
	if (!fsel_exinput(dir, name, &button, "Import which .ics file?") || !button || !name[0])
		return 0;
	{
		char *slash = strrchr(dir, '\\');
		if (slash)
			slash[1] = 0;
		snprintf(path, size, "%s%s", dir, name);
	}
	return 1;
}

/* the sidebar's Import: every event in the file, into that calendar */
void cmd_import(int cal)
{
	char path[200];
	if (pick_ics(path, sizeof(path)))
		import_file(cal, path);
}

static int cal_for_import(void);

/* an .ics file, from the File menu or another program (VA_START: EMail's
   invitations, the desktop): read at once, as EMail writes the next one
   over it. One event (an invitation) opens the New Event dialog with its
   details, or the event it updates (the same UID); several are imported
   after asking; a cancellation offers to delete the event it cancels */
static void open_ics(const char *path)
{
	EVENT *e, *old;
	char method[16];
	int n, ci;
	busy(1);
	n = cal_read_ics(path, &e, method, sizeof(method));
	busy(0);
	if (n < 0) {
		alert(1, "[1][Couldn't read %s:|%s][ OK ]", path, cal_err);
		return;
	}
	old = e ? cal_find_uid(e->uid, &ci) : 0;
	if (!strcmp(method, "CANCEL")) {
		if (old && cal_writable(&cals[ci])) {
			if (alert(2, "[2][A cancellation: \"%.30s\"|was cancelled. Delete it|from %.30s?][Delete|Keep]",
				  old->summary ? old->summary : "", cals[ci].name) == 1) {
				busy(1);
				if (!ev_delete(old, SAVE_ALL, CT_NONE))
					alert(1, "[1][Couldn't delete it:|%s][ OK ]", cal_err);
				busy(0);
				after_change();
			}
		} else {
			alert(1, "[1][A cancellation: \"%.30s\"|was cancelled (it isn't|in your calendars).][ OK ]",
			      e && e->summary ? e->summary : "an event");
		}
		ev_free(e);
		cal_invite_done();
		return;
	}
	if (n == 1 && e) {
		if (old) {
			/* the same invitation again, updated: its details over the
			   event's own, saved in its place */
			if (alert(1, "[1][This invitation updates|\"%.30s\" in %.30s.][ Open | Cancel ]",
				  old->summary ? old->summary : "", cals[ci].name) != 1) {
				ev_free(e);
				cal_invite_done();
				return;
			}
			e->cal = (short)ci;
			e->res = old->res;
		}
		editor_new_from(e);
		cal_invite_done();
		return;
	}
	ev_free(e);
	cal_invite_done();
	if (n == 0) {
		alert(1, "[1][There are no events in|%s.][ OK ]", path);
		return;
	}
	if (n == 1 ? alert(2, "[2][Changes to an event (not the|event itself): import them|into a calendar?][Import|Cancel]") == 1
		   : alert(2, "[2][%d events: import them all|into a calendar?][Import|Cancel]", n) == 1) {
		int cal = cal_for_import();
		if (cal >= 0)
			import_file(cal, path);
	}
}

/* the events in an .ics file into the calendar */
static void import_file(int cal, const char *path)
{
	int n;
	busy(1);
	if (!cal_import(cal, path, &n)) {
		busy(0);
		alert(1, "[1][Import stopped: %s|(%d events imported)][ OK ]", cal_err, n);
	} else {
		busy(0);
		alert(1, "[1][%d event%s imported into|%s.][ OK ]", n, n == 1 ? "" : "s", cals[cal].name);
	}
	after_change();
}

/* EContact's CONTACTS.TXT when EContact isn't loaded (the guidelines,
   4.1): an option, off unless chosen in Settings > Contacts */
void people_setup(void)
{
	if (opt.peoplefile && opt.peopledir[0])
		people_file(opt.peopledir, editor_file_message);
	else
		people_file(0, 0);
}

/* EContact's window (github.com/whomper/EContact), where invitees are
   picked from: an empty VA_START opens it (common/ui/av.c) */
static void open_contacts(void)
{
	if (!av_send("ECONTACT", ""))
		alert(1, "[1][EContact isn't loaded: put ECONTACT.ACC|in the root of the boot drive|and restart.][ OK ]");
}

/* the commands of the menu bar (the program) and the toolbar's menu */
enum { C_NONE, C_ABOUT, C_NEW, C_ADD, C_REFRESH, C_REFRESH_ALL, C_AGAIN, C_QUIT, C_COPY, C_DAY, C_WEEK,
       C_MONTH, C_YEAR, C_TODAY, C_GOTO, C_FIND, C_SIDE, C_SET, C_FONT, C_OFFL, C_FALC,
       C_LOG, C_HELP, C_KEYS, C_CONTACTS, C_IMPORT, C_CLOSE, C_NEW_ALLDAY, C_OPEN, C_DUP,
       C_DEL };

static const MBAR_ITEM m_desk[] = {
	{ "About ECal...", 0, C_ABOUT },
	{ 0, 0, 0 }
};
static const MBAR_ITEM m_file[] = {
	{ "Import .ics...", 0, C_IMPORT },
	{ "Contacts...", 0, C_CONTACTS },
	{ "-", 0, 0 },
	{ "Refresh", "^R", C_REFRESH },
	{ "Refresh everything", "\x01^R", C_REFRESH_ALL },
	{ "Download everything again...", 0, C_AGAIN },
	{ "-", 0, 0 },
	{ "Quit", "^Q", C_QUIT },	/* alone: one window, and ^U quits too (D3) */
	{ 0, 0, 0 }
};
static const MBAR_ITEM m_edit[] = {
	{ "Copy event", "^C", C_COPY },
	{ "-", 0, 0 },
	{ "Find event...", "^F", C_FIND },	/* in Edit (D4; decided 19 Nov 2026) */
	{ 0, 0, 0 }
};
static const MBAR_ITEM m_view[] = {
	{ "Day", "D", C_DAY },
	{ "Week", "W", C_WEEK },
	{ "Month", "M", C_MONTH },
	{ "Year", "Y", C_YEAR },
	{ "-", 0, 0 },
	{ "Today", "^T", C_TODAY },
	{ "Go to date...", "^G", C_GOTO },
	{ "-", 0, 0 },
	{ "Calendar list", "\x01^S", C_SIDE },
	{ 0, 0, 0 }
};
/* the commands on events, New among them, in their own menu (the
   guidelines, 3.1; a tester, 27 Oct 2026) */
static const MBAR_ITEM m_event[] = {
	{ "New event", "^N", C_NEW },
	{ "New all-day event", 0, C_NEW_ALLDAY },
	{ "-", 0, 0 },
	{ "Open...", 0, C_OPEN },
	{ "Duplicate", 0, C_DUP },
	{ "Delete...", 0, C_DEL },
	{ 0, 0, 0 }
};
static const MBAR_ITEM m_opts[] = {
	{ "Add account or calendar...", 0, C_ADD },	/* accounts before Settings (D13) */
	{ "Settings...", "^,", C_SET },
	{ "Font...", 0, C_FONT },
	{ "-", 0, 0 },
	{ "Work offline", 0, C_OFFL },
	{ "Direct connection", 0, C_FALC },
	{ "Write a log", 0, C_LOG },
	{ 0, 0, 0 }
};
static const MBAR_ITEM m_help[] = {
	{ "ECal help", "Help", C_HELP },
	{ "Keys...", 0, C_KEYS },
	{ 0, 0, 0 }
};
static const MBAR_TITLE bar[] = {
	{ " ECal ", m_desk },
	{ " File ", m_file },
	{ " Edit ", m_edit },
	{ " View ", m_view },
	{ " Event ", m_event },
	{ " Options ", m_opts },
	{ " Help ", m_help },
	{ 0, 0 }
};
static MBAR mb;
static int has_menu;

static void check(int cmd, int on)
{
	/* only what changed: each tick is an AES call (10 of them, 23 ms of
	   a key on an ST) */
	static signed char was[64];
	short o;
	on = on ? 1 : 0;
	if (cmd >= 0 && cmd < 64 && was[cmd] == on + 1)
		return;
	o = mbar_object(&mb, cmd);
	if (o > 0)
		menu_icheck(mb.tree, o, on);
	if (cmd >= 0 && cmd < 64)
		was[cmd] = (signed char)(on + 1);
}

/* the Event menu's items for the event chosen, greyed without one; the
   AES is asked only when that changes */
static void event_items(void)
{
	static int was = -1;
	int s = views_selected(), i;
	static const int cmd[] = { C_OPEN, C_DUP, C_DEL };
	if (s == was)
		return;
	was = s;
	for (i = 0; i < 3; i++) {
		short o = mbar_object(&mb, cmd[i]);
		if (o > 0)
			menu_ienable(mb.tree, o, i == 0 ? s > 0 : s == 2);
	}
}

/* the menu bar's ticks, as things are now */
static void menu_update(void)
{
	if (!has_menu)
		return;
	check(C_DAY, cur_view == V_DAY);
	check(C_WEEK, cur_view == V_WEEK);
	check(C_MONTH, cur_view == V_MONTH);
	check(C_YEAR, cur_view == V_YEAR);
	check(C_SIDE, opt.sidebar);
	check(C_OFFL, opt.offline);
	check(C_FALC, opt.falcon);
	check(C_LOG, opt.log);
	event_items();
}

int data_wait(void);

/* keys that only move around the calendar: they don't wait for the
   calendars to be read (data_wait) */
static int nav_key(short kstate, short key)
{
	short scan = KEY_SCAN(key);
	unsigned char a = KEY_ASCII(key);
	if (key_ctrl(kstate, key))
		return scan == 0x14 || scan == 0x22;	/* ^T today, ^G go to */
	if (kstate & K_ALT)
		return 0;
	switch (scan) {
	case 0x48: case 0x50: case 0x4b: case 0x4d:	/* the arrows */
	case 0x47: case 0x01:				/* Clr/Home, Esc */
		return 1;
	}
	return a && strchr("tTdDwWmMyY", a) != 0;
}

static void command(int c)
{
	switch (c) {
	case C_ABOUT: case C_DAY: case C_WEEK: case C_MONTH: case C_YEAR: case C_TODAY: case C_GOTO:
	case C_SIDE: case C_HELP: case C_KEYS: case C_QUIT:
		break;
	default:
		data_wait();	/* the rest needs the calendars read */
	}
	switch (c) {
	case C_ABOUT: dlg_about(); break;
	case C_NEW: cmd_new_event(); break;
	case C_NEW_ALLDAY: editor_new(cur_day, -1, 1); break;
	case C_OPEN: views_event(EV_OPEN); break;
	case C_DUP: views_event(EV_DUP); break;
	case C_DEL: views_event(EV_DEL); break;
	case C_ADD: dlg_add_account(); break;
	case C_REFRESH: cmd_refresh(0); break;
	case C_REFRESH_ALL: cmd_refresh(SYNC_ALL); break;
	case C_AGAIN: cmd_download_again(); break;
	case C_COPY: views_copy(); break;
	case C_DAY: views_goto(cur_day, V_DAY); break;
	case C_WEEK: views_goto(cur_day, V_WEEK); break;
	case C_MONTH: views_goto(cur_day, V_MONTH); break;
	case C_YEAR: views_goto(cur_day, V_YEAR); break;
	case C_TODAY: views_today(); break;
	case C_GOTO: dlg_goto(); break;
	case C_FIND: find_dialog(); break;
	case C_SIDE:
		opt.sidebar = !opt.sidebar;
		settings_later();
		win_layout();
		win_redraw(0);
		break;
	case C_OFFL:
		opt.offline = !opt.offline;
		if (opt.offline)
			http_close_all();
		store_save_settings();
		updated_status();
		break;
	case C_FALC:
		if (falcon_mode_set(!opt.falcon)) {
			http_close_all();
			store_save_settings();
		}
		break;
	case C_LOG:
		opt.log = !opt.log;
		set_logging();
		store_save_settings();
		break;
	case C_SET: dlg_settings(); break;
	case C_FONT: font_menu(); break;
	case C_HELP: help_open(); break;
	case C_KEYS: keys_dialog(); break;
	case C_CONTACTS: open_contacts(); break;
	case C_IMPORT: {
		char path[200];
		if (pick_ics(path, sizeof(path)))
			open_ics(path);
		break;
	}
	case C_CLOSE:
		/* ^U: the program has one window, so it quits; the accessory
		   closes its window (the guidelines, 3.2) */
	case C_QUIT:
		if (c == C_QUIT || !is_acc)
			quit_now = 1;
		win_close();
		break;
	}
	menu_update();
}

/* the toolbar's menu: the menu bar's commands, for the accessory, which
   has none */
void cmd_menu(short x, short y)
{
	static const struct {
		const char *text;
		short cmd;
	} m[] = {
		{ "About ECal...", C_ABOUT },		/* first (1.3, MG16) */
		{ "-", 0 },
		{ "Import .ics...", C_IMPORT },
		{ "New event            N", C_NEW },
		{ "-", 0 },
		{ "Go to date...       ^G", C_GOTO },
		{ "Find event...       ^F", C_FIND },
		{ "Today                T", C_TODAY },
		{ "Contacts...", C_CONTACTS },
		{ "-", 0 },
		{ "Download everything again...", C_AGAIN },
		{ "-", 0 },
		{ "Calendar list      \x01^S", C_SIDE },
		{ "-", 0 },
		/* as EMail's Options menu */
		{ "Work offline", C_OFFL },
		{ "Direct connection", C_FALC },
		{ "Write a log", C_LOG },
		{ "-", 0 },
		{ "Add account or calendar...", C_ADD },
		{ "Settings...         ^,", C_SET },
		{ "Font...", C_FONT },
		{ "-", 0 },
		/* as the bar's Help menu (MD16) */
		{ "ECal help          Help", C_HELP },
		{ "Keys...", C_KEYS },
		{ "-", 0 },
		{ "Quit                ^Q", C_QUIT },	/* the accessory: Close ^U */
	};
	enum { N = sizeof(m) / sizeof(m[0]) };
	char ticked[N][40];
	const char *items[N];
	short i, k, n = N;
	for (i = 0; i < N; i++) {
		int on = (m[i].cmd == C_SIDE && opt.sidebar) || (m[i].cmd == C_OFFL && opt.offline) ||
			 (m[i].cmd == C_FALC && opt.falcon) || (m[i].cmd == C_LOG && opt.log);
		items[i] = m[i].text;
		if (on) {
			snprintf(ticked[i], sizeof(ticked[i]), "\x08%s", m[i].text);	/* the tick, in the margin (popup_m) */
			items[i] = ticked[i];
		}
	}
	if (is_acc)
		items[N - 1] = "Close               ^U";
	k = win_popup(x, y, items, n);
	if (k == N - 1 && is_acc)
		command(C_CLOSE);
	else if (k >= 0 && k < N)
		command(m[k].cmd);
}

/* ---------------- start-up ---------------- */

/* ECAL.INF lives in the root of the boot drive, where an accessory can
   always find it; FOLDER= in it says where the rest of ECal's files are.
   The program writes the folder it was started from; the accessory takes
   it from there, and asks when it is missing (locate_folder). */

/* ECAL.INF as the start found it, read once (guidelines 6.5: the
   settings file once per start) and without malloc, since the accessory
   asks it things before its heap is taken: FOLDER=, HEAPKB=, START=,
   FONT_ID=. The settings are then read from the same copy, when the file
   fitted and hasn't changed since */
static char inf_boot[8192];
static long inf_boot_len = -2;		/* -2: not read yet; -1: none, or used up */
static unsigned long inf_boot_stamp;	/* its date and size then */
static long inf_boot_size;

static const char *inf_start(void)
{
	if (inf_boot_len == -2) {
		int h;
		inf_boot_len = -1;
		if ((h = pf_open(inf_file, PF_READ)) >= 0) {
			long n;
			inf_boot_stamp = pf_handle_info(h, &inf_boot_size);	/* no look */
			n = pf_read(h, inf_boot, sizeof(inf_boot) - 1);
			pf_close(h);
			if (n >= 0) {
				inf_boot[n] = 0;
				inf_boot_len = n;
			}
		}
	}
	return inf_boot_len >= 0 ? inf_boot : "";
}

/* KEY= from ECAL.INF ("" when it has none). ECAL.PRG and ECAL.ACC write
   FOLDER= and START= near the top */
static void inf_value(const char *key, char *out, int size)
{
	const char *t = inf_start(), *k;
	int kl = (int)strlen(key);
	out[0] = 0;
	for (k = t; (k = str_istr(k, key)); k += kl)
		if (k == t || k[-1] == '\n') {
			int n = (int)strcspn(k + kl, "\r\n");
			str_copy(out, k + kl, n + 1 < size ? n + 1 : size);
			break;
		}
}

static void inf_folder(char *out, int size)
{
	inf_value("folder=", out, size);
	{
		int n = (int)strlen(out);
		while (n > 3 && (out[n - 1] == '\\' || out[n - 1] == ' '))
			out[--n] = 0;
	}
}

static void find_workdir(void)
{
	char old[200];
	short boot = boot_drive();
	snprintf(inf_file, sizeof(inf_file), "%c:\\ecal.inf", 'A' + boot);
	if (is_acc) {
		inf_folder(workdir, sizeof(workdir));
		if (!inf_boot_stamp) {
			/* settings from before ECAL.INF moved to the root */
			snprintf(workdir, sizeof(workdir), "%c:\\ecal", 'A' + boot);
			path_join(old, sizeof(old), workdir, "ecal.inf");
			if (!pf_exists(old))
				workdir[0] = 0;
		}
		if (workdir[0] && strlen(workdir) > 3 && !pf_exists(workdir))
			workdir[0] = 0;		/* gone: ask at the first opening (a
						   drive's root has no entry to find) */
		return;
	}
	/* the program's own folder, from the command it was started with
	   (app_dir, gem.c), never the current one: TOS 1.04 and 4.04 leave
	   that at the desktop's for a program another starts (guidelines
	   6.1, 28 Oct 2026) */
	str_copy(workdir, app_dir(), sizeof(workdir));
	if (strlen(workdir) > 3 && workdir[strlen(workdir) - 1] == '\\')
		workdir[strlen(workdir) - 1] = 0;
}

/* the old place's ECAL.INF to the root, the first time */
static void move_inf(void)
{
	char old[200], *t;
	long len;
	if (inf_boot_stamp || !workdir[0])
		return;		/* (the start found it in the root) */
	path_join(old, sizeof(old), workdir, "ecal.inf");
	if (!strcasecmp(old, inf_file) || !(t = pf_load(old, &len)))
		return;
	pf_save(inf_file, t, len);
	free(t);
}

/* the accessory without its folder: the user shows it where it is;
   0 if they cancel (nothing made, asked again at the next opening) */
static int locate_folder(void)
{
	char path[200], name[20] = "", why[200];
	short button = 0, boot = boot_drive();
	inf_folder(why, sizeof(why));
	for (;;) {
		short k = why[0] ? alert(1, "[2][ECal's folder is not at|%s.|Show me where it is?][Locate...|Use %c:\\ECAL|Cancel]",
					 why, 'A' + boot)
				 : alert(1, "[2][Where is ECal's folder, with|its calendars, keys and|certificates?][Locate...|Use %c:\\ECAL|Cancel]",
					 'A' + boot);
		char *e;
		if (k == 3)
			return 0;	/* Cancel, Esc (guideline 3.5) */
		if (k != 1)
			break;
		snprintf(path, sizeof(path), "%c:\\*.*", 'A' + boot);
		if (!fsel_exinput(path, name, &button, "ECal's folder: pick any file in it") || !button)
			continue;
		e = strrchr(path, '\\');
		if (e)
			*e = 0;
		if (strlen(path) == 2)
			strcat(path, "\\");
		if (pf_exists(path) || strlen(path) == 3) {
			str_copy(workdir, path, sizeof(workdir));
			return 1;
		}
	}
	snprintf(workdir, sizeof(workdir), "%c:\\ecal", 'A' + boot);
	pf_mkdir(workdir);
	return 1;
}

/* an accessory takes its memory once, now: later it would belong to
   whichever program is in front (common/ui/accmem.c, the guidelines 2.1):
   at the first start 1.5 MB with TLS on a 68030 (256 KB without, or on an
   ST), 4 MB in TT RAM, then what the refreshes measured (MEMKB=);
   HEAPKB=n in ECAL.INF as the user says */
static long boot_free, boot_taken;	/* KB at boot, for the log */
static int no_vdi;			/* no workstation at boot: no window */
static int mem_out;			/* the memory ran out this time */

static void acc_heap(void)
{
	char kb[12];
	long heapkb, memkb;
	inf_value("heapkb=", kb, sizeof(kb));
	heapkb = atol(kb);
	inf_value("memkb=", kb, sizeof(kb));
	memkb = atol(kb);
	{
		/* a 68030 first takes 1.5 MB; a 68020 with a Direct connection
		   on, 256 KB and TLS.OVL's 140 KB (MEMKB= then measures it) */
		long cpu = get_cookie(0x5F435055L), first = 256L * 1024;
		inf_value("falcon=", kb, sizeof(kb));
		if (cpu >= 30)
			first = 1536L * 1024;
		else if (cpu >= 20 && atol(kb))
			first += 160L * 1024;
		if (!acc_heap_take(first, 4096L * 1024, heapkb, memkb))
			heap_add(0, 0);	/* none, and never more later */
	}
	boot_free = acc_heap_avail / 1024;
	boot_taken = acc_heap_bytes / 1024;
}

/* the memory ran out: the accessory takes four times as much at the next
   start (MEMKB=, acc_mem_full_kb), unless the user chose its amount (HEAPKB=) */
void mem_ran_out(void)
{
	long kb;
	if (!is_acc || opt.heapkb >= 64)
		return;
	mem_out = 1;
	kb = acc_mem_full_kb();
	if (kb > opt.memkb) {
		opt.memkb = (short)(kb > 32000 ? 32000 : kb);
		settings_later();
	}
}

/* the end of an alert that says the memory is full */
const char *mem_full_advice(void)
{
	return is_acc && opt.heapkb < 64 ? "ECal takes more at|the next start, or keep|fewer days (Settings)."
					 : "Give ECal more memory|(HEAPKB= in ECAL.INF) or keep|fewer days (Settings).";
}

static void files_check(void);

static int sync_pending;	/* the first refresh, once the window is drawn */
static void net_tick(void);
static void connecting(int begins);

/* the settings in three steps (the accessory reads them in the
   background): ECAL.INF and the keys, the files' stamps, the rest */
static int settings_stage;
static int mark_begun;		/* stage 1 looks at the files itself */

static int settings_step(void)
{
	if (settings_stage == 0) {
		if (!workdir[0] && !locate_folder())
			return 0;	/* cancelled: no settings, no window */
		secret_warn = warn_plain;	/* before anything is saved */
		move_inf();
		store_init_begin(workdir, inf_file);
		settings_stage = 1;
		mark_begun = 0;
		return 1;
	}
	if (settings_stage == 1) {
		/* the files as we found them, before they are read: a file a
		   step, or the stamp ALARMS.IDX's check took of them at boot */
		const char *f[3];
		int n = store_files(f, 3);
		unsigned long h, inf;
		long size;
		if (!mark_begun && alarms_check_stamp(f, n, &h)) {
			store_mark_known(h);
			inf = alarms_check_first(&size);
		} else {
			mark_begun = 1;
			if (store_mark_step())
				return 1;
			if (store_known(&h))
				alarms_verify_with(f, n, h);	/* the check needs no looks of its own */
			inf = store_inf_seen(&size);
		}
		/* the copy read at the start, if the file is as it was then */
		if (inf_boot_len >= 0 && inf_boot_len < (long)sizeof(inf_boot) - 1 &&
		    inf == inf_boot_stamp && size == inf_boot_size)
			store_init_text(inf_boot);
		inf_boot_len = -1;	/* later readings (ECAL.PRG changed it) go to the file */
		settings_stage = 3;
		return 1;
	}
	if (settings_stage == 3) {
		/* ECAL.INF, a few lines a step */
		if (store_init_step())
			return 1;
		if (strcasecmp(opt.folder, workdir))
			store_save_settings();	/* FOLDER= as it is now */
		settings_stage = 2;
		return 1;
	}
	if (settings_stage == 2) {
		path_join(conn_cacert, sizeof(conn_cacert), workdir, "cacert.pem");
		path_join(tls_ovl_path, sizeof(tls_ovl_path), workdir, "tls.ovl");
		path_join(tls_roots_cache, sizeof(tls_roots_cache), workdir, "roots.dat");
		path_join(tls_seed_path, sizeof(tls_seed_path), workdir, "seed.dat");
		path_join(tls_sigs_path, sizeof(tls_sigs_path), workdir, "sigs.dat");
		/* CACERT.PEM read a piece at a time, never open across the
		   network's waits (guidelines 2.2); ROOTS.DAT then checked by
		   its date and size, from one directory look */
		tls_read_at = pf_read_at;
		tls_file_stamp = pf_stamp;
		tls_file_info = pf_info;
		pf_size_open = pf_handle_size;	/* pf_load: the file opened, no look first */
		tls_tz_minutes = tz_offset(home_zone(), now_utc());
		set_logging();
		settings_stage = 4;
		return 1;
	}
	if (settings_stage == 4) {
		net_init();
		settings_stage = 5;
		return 1;
	}
	settings_stage = 0;
	pf_idle = busy_idle;
	conn_tick = net_tick;
	http_connecting = connecting;
	cal_status = status;
	tls_note = status;
	falcon_dsp_init();
	falcon_dsp_ec_init();
	cur_view = opt.view >= V_DAY && opt.view <= V_YEAR ? opt.view : V_MONTH;
	cur_day = ct_days(now_view());
	shown_today = cur_day;
	views_scroll_to(opt.daystart);
	/* passwords typed into ECAL.INF by hand: encrypt them right away */
	if (store_plain_passwords && !store_lost_passwords)
		store_save_settings();
	hebrew_kbd_hook = kbd_changed;
	{
		/* where TOS put us: TT/Fast RAM starts at 16 MB */
		char m[100];
		void *h = malloc(16);
		snprintf(m, sizeof(m), "ECal %s: program at %08lx (%s RAM), memory at %08lx (%s RAM)",
			 cal_version, (unsigned long)settings_step,
			 (unsigned long)settings_step >= 0x01000000UL ? "TT" : "ST",
			 (unsigned long)h, (unsigned long)h >= 0x01000000UL ? "TT" : "ST");
		free(h);
		conn_log("ECal", "--", m, (long)strlen(m));
		if (is_acc) {
			snprintf(m, sizeof(m), "at boot: %ld KB free, the accessory took %ld KB", boot_free, boot_taken);
			if (heap_early)	/* (a malloc before acc_heap: a bug) */
				snprintf(m + strlen(m), sizeof(m) - strlen(m), ", and %ld KB before it",
					 heap_early / 1024);
			conn_log("ECal", "--", m, (long)strlen(m));
		}
		if (no_vdi)
			snprintf(m, sizeof(m), "no VDI workstation (too little memory at boot): no window");
		else
			snprintf(m, sizeof(m), "the window is drawn %s%s", win_drawing(),
				 !opt.offscreen ? "; OFFSCREEN=0: on the screen" : "");
		conn_log("ECal", "--", m, (long)strlen(m));
		if (*tos_clock())
			conn_log("ECal", "--", tos_clock(), (long)strlen(tos_clock()));
		conn_log_flush();
	}
	people_setup();		/* EContact's file, if chosen */
	settings_ready = 1;
	return 0;
}

static void load_settings(void)
{
	while (settings_step())
		;
}

/* the calendars from the copies on disk, with the window already open */
static int bg_loaded;		/* calendars read so far (the accessory, after boot) */

static int lost_told;
#ifdef AES_PROFILE
static unsigned long load_t0;	/* when the first calendar began to be read */
#endif
static int view_due;		/* a calendar was read with the window open: the view drawn again */
static void tell_lost(void);

/* one step of reading the calendars: 0 when all are read. With the
   window open (it opens before they are read: the guidelines, Speed),
   each calendar shows when it is read, and the status line says which
   is being read */
static int load_step(void)
{
	if (cal_loading()) {
		cal_load_step();
		if (win_h > 0) {
			views_invalidate();	/* nothing kept from a calendar half read */
			if (!cal_loading())
				view_due = 1;
		}
		return 1;
	}
	if (bg_loaded < ncals) {
		if (win_h > 0 && !data_ready) {
			char m[80];
			snprintf(m, sizeof(m), "Reading %.60s...", cals[bg_loaded].name);
			status(m);
		}
#ifdef AES_PROFILE
		if (!bg_loaded)
			load_t0 = pf_ms();
#endif
		cal_load_begin(&cals[bg_loaded++]);
		return 1;
	}
	if (!data_ready) {
#ifdef AES_PROFILE
		{
			/* the speed rig's: how long the calendars took to read */
			char b[48];
			snprintf(b, sizeof(b), "AESREADY %lu ms\n", pf_ms() - load_t0);
			nf_debug(b);
		}
#endif
		views_invalidate();
		data_ready = 1;
		lost_told = 0;
		alarms_changed();
		if (win_h > 0) {
			views_select_none();	/* (one picked while they were read) */
			view_due = 1;
			updated_status();
			tell_lost();
			if (store_lost_passwords)
				alert(1, "[1][ECAL.KEY is missing or new: type the passwords again (right-click an account).][ OK ]");
		}
	}
	return 0;
}

/* messages while ECal waits for the network (busy.c): our window's
   redraws at once, the rest kept for the main loop's next turn (a
   background step, a refresh: not the moment to open the window) */
static short busy_kept[8][8];
static int nbusy_kept;

static void busy_msg(const short *msg)
{
	if (msg[0] == WM_REDRAW && win_h > 0 && msg[3] == win_h) {
		win_message((short *)msg);
		return;
	}
	if (nbusy_kept < 8)
		memcpy(busy_kept[nbusy_kept++], msg, sizeof(busy_kept[0]));
}

static void busy_resend(void)
{
	int i;
	for (i = 0; i < nbusy_kept; i++)
		appl_write(ap_id, 16, busy_kept[i]);
	nbusy_kept = 0;
}

/* events read but not kept for want of memory (a 1 MB ST): said once,
   with the window open */
static void tell_lost(void)
{
	int i, n = 0, some = 0;
	char which[80] = "";
	if (lost_told || win_h <= 0)
		return;
	lost_told = 1;
	for (i = 0; i < ncals; i++)
		if (cals[i].lost) {
			if (cals[i].lost < 0)
				some = 1;
			else
				n += cals[i].lost;
			if (!which[0])
				str_copy(which, cals[i].name, sizeof(which));
		}
	if (!n && !some)
		return;
	mem_ran_out();
	if (some)
		alert(1, "[1][Memory is full: not all of|%s and maybe others could be|read. %s][ OK ]", which, mem_full_advice());
	else
		alert(1, "[1][Memory is full: %d event%s could|not be read (in %s and maybe|others). %s][ OK ]", n, n == 1 ? "" : "s", which, mem_full_advice());
}

/* What changes the calendars, or needs all of them, waits for them to
   be read: the rest at once, the user having asked (they are read in
   the background since the window opened). 0: the settings aren't */
int data_wait(void)
{
	/* what waits for the calendars waits for a view being drawn too:
	   its events are those of the page drawn */
	win_view_finish();
	if (data_ready || !settings_ready)
		return data_ready;
	busy(1);
	while (load_step())
		;
	busy(0);
	return 1;
}

/* First the window, then today from the copies on disk, and only then,
   from the event loop once everything is drawn, the refresh */
static int welcomed;		/* "Welcome to ECal!" said this session */

static void open_window(void)
{
	if (no_vdi) {
		/* (alert() measures with the VDI) */
		form_alert(1, "[1][ECal couldn't open the screen|(VDI) at boot: too little|memory was free. Restart with|fewer programs or accessories.][ OK ]");
		return;
	}
	if (!screen_check("ECal", scr_w))	/* not in ST low (the accessory) */
		return;
	int first = win_h <= 0;
	bg_opened();			/* the user is here: work may go on */
	/* the arrow: the desktop shows the bee while it starts a program, and
	   the calendars, read in the background since 2.32, no longer end
	   with busy(0) to take it away (a tester, 28 Oct 2026) */
	if (first)
		graf_mouse(ARROW, 0);
	if (first && sync_busy()) {
		sync_stop();		/* a background refresh half way: the window's own finishes it */
		bg_next = -1;
		conn_log_hold(0);	/* a round given up: its log written out */
		views_select_none();
		views_invalidate();
	}
	if (first)
		files_check();
	if (!settings_ready)
		load_settings();
	if (!settings_ready)
		return;			/* the folder question cancelled */
	if (!fonts_ready) {
		font_apply();
		fonts_ready = 1;
	}
	win_open();
	if (win_h <= 0 || !first)
		return;
	/* today's events, from what is kept here: drawn by the redraw the
	   AES sends for a window just opened, not here as well (a view drawn
	   twice took 1.7 s more on an ST; the guidelines, Speed). Not read
	   yet: read in the background (load_step), the window working
	   meanwhile and each calendar shown as it comes (reading them first
	   held an ST for 22 s) */
	alarms_changed();
	views_select_none();
	views_invalidate();
	if (data_ready) {
		updated_status();
		tell_lost();
	} else {
		status("Reading your calendars...");
	}
	if (!naccts && !welcomed) {
		/* once a session: opened again (the accessory, after its
		   window was closed), Add account... is in the menu */
		welcomed = 1;
		alert(1, "[1][Welcome to ECal!||Let's add your iCloud or other calendar.][ OK ]");
		dlg_add_account();
	} else if (naccts && opt.sync_open && !opt.offline) {
		sync_pending = 1;	/* as EMail's first check: problems in an alert */
	}
}

/* the calendar an .ics file from another program goes into: the only
   one that can take it, else the one picked; -1 for none */
static int cal_for_import(void)
{
	const char *items[48];
	short idx[48], n = 0, i, r;
	for (i = 0; i < ncals && n < 48; i++)
		if (cal_writable(&cals[i])) {
			items[n] = cals[i].name;
			idx[n++] = i;
		}
	if (!n) {
		alert(1, "[1][Add a calendar first: Add account|or calendar... in the menu (On|My Atari needs no server).][ OK ]");
		return -1;
	}
	if (n == 1)
		return idx[0];
	r = dlg_pick("Import into which calendar?", items, n, 0);
	return r >= 0 && r < n ? idx[r] : -1;
}

/* VA_START (common/ui/av.c), from the desktop or another program:
   nothing opens the window; .ics files are opened (open_ics: an
   invitation in the New Event dialog), a webcal: address subscribed to */
static void av_start(const char *s)
{
	char path[200];
	const char *p = s;
	open_window();
	data_wait();
	if (win_h <= 0)
		return;
	if (!strncasecmp(s, "webcal", 6)) {
		dlg_subscribe(s);
		return;
	}
	while ((p = av_arg(p, path, sizeof(path))) != 0) {
		long l = (long)strlen(path);
		if (l < 4 || strcasecmp(path + l - 4, ".ICS")) {
			alert(1, "[1][ECal takes calendars (.ics|files, webcal: addresses):|%s isn't one.][ OK ]", path);
			continue;
		}
		open_ics(path);
	}
}

static void wait_release(void)
{
	short mx, my, mb, ks;
	for (;;) {
		graf_mkstate(&mx, &my, &mb, &ks);
		if (!(mb & 3))
			return;
		evnt_timer_(10);
	}
}


/* where the pointer rests (the tips: common's tooltip.c) */
static short hover_x = -1, hover_y = -1;

/* the flat hand over the day view's divider, while the window is on
   top (WINDOWS 2.1); the arrow again off it */
static short flat_shown;
static void pointer_at(short x, short y)
{
	short on = 0, t, d;
	if (views_divider_at(x, y) && wind_find(x, y) == win_h) {
		wind_get(0, WF_TOP, &t, &d, &d, &d);
		on = t == win_h;
	}
	if (on != flat_shown) {
		flat_shown = on;
		graf_mouse(on ? FLAT_HAND : ARROW, 0);
	}
}

/* the tip for the pointer at (x, y) (common's tooltip.c, D18): the
   toolbar's buttons, and the event under it, its title and its time
   (a second line, dim); only over ECal's window on top */
static int ecal_tip(short x, short y, char *out, int size)
{
	char title[80], when[60], *b;
	short t, dd;
	if (win_h <= 0 || win_iconified || win_view_busy() || wind_find(x, y) != win_h)
		return 0;
	wind_get(0, WF_TOP, &t, &dd, &dd, &dd);
	if (t != win_h)
		return 0;
	if (win_tool_tip(x, y, out, size))
		return 1;
	if (views_tip(x, y, title, sizeof(title), when, sizeof(when)) <= 0)
		return 0;
	title[40] = 0;
	while ((b = strchr(title, '|')) != 0)
		*b = '/';		/* ('|' would split the tip's lines) */
	snprintf(out, size, "%s|%s", title, when);
	return 1;
}

/* the tip's box gone: the window under it drawn again; where it
   reached past the window, the AES asked */
static void tip_repaint(const GRECT *r)
{
	GRECT a = *r;
	if (dlg_tip_repaint(r))
		return;		/* (a dialog of ours open: field.c's) */
	if (win_h > 0 && a.x >= work.x && a.y >= work.y && a.x + a.w <= work.x + work.w &&
	    a.y + a.h <= work.y + work.h) {
		if (!win_show_buffer(&a))	/* (the picture under it, from the buffer) */
			win_redraw(&a);
	}
	else
		form_dial(FMD_FINISH, a.x, a.y, a.w, a.h);
}

static int tip_line_rtl(const char *s, short n)
{
	return line_rtl(s, n) != 0;
}

/* The accessory, its window closed: see work_step() */
static unsigned long step_max[8];	/* the longest step seen of each kind of work */
static unsigned long slice_ms = BG_SLICE_030;	/* bgwork's slice (BG_SLICE_000 on a 68000) */
#define VIEW_SLICE_MS 70UL	/* a slice of a view being drawn: with the turn around it, a key
				   answered within 100 ms (the guidelines, Speed) */

/* The accessory stands aside while ECAL.PRG runs (twin.h; the AERA
   guidelines, 2.3): it doesn't sync, show reminders or open its window,
   and hands AC_OPEN and VA_START to the program. What the program
   changed in ECAL.INF and the caches meanwhile is read again before
   anything is written. */
static int prg_was;

static void files_reload(void)
{
	static const char m[] = "the files changed since ECal last wrote them: reading them again";
	conn_log("ECal", "--", m, (long)(sizeof(m) - 1));
	sync_stop();
	http_close_all();
	views_select_none();
	cal_load_stop();
	store_release();
	views_invalidate();
	settings_ready = 0;
	settings_stage = 0;
	data_ready = 0;
	bg_loaded = 0;
	bg_next = -1;
	conn_log_hold(0);	/* a round given up: its log written out */
	find_workdir();			/* FOLDER= may name another folder now */
}

static void files_check(void)
{
	if (is_acc && settings_ready && store_changed())
		files_reload();
}

static int prg_runs(void)
{
	static unsigned long asked;
	unsigned long now = pf_ms();
	if (!is_acc)
		return 0;
	if (asked && now - asked < 1000UL)
		return prg_was;		/* asked the AES (appl_find) a moment ago */
	asked = now ? now : 1;
	if (twin_prg() >= 0) {
		prg_was = 1;
		return 1;
	}
	if (prg_was) {
		prg_was = 0;
		files_check();
	}
	return 0;
}

/* a background refresh due (BGSYNC, the accessory with its window closed) */
static int bg_sync_due(void)
{
	unsigned long now = pf_ms();
	int i, due;
	if (!is_acc || win_h > 0 || !opt.bgsync || opt.offline || !naccts || !data_ready)
		return 0;
	if (bg_next >= 0 || bg_first)
		return 1;
	due = opt.refresh > 0 && now - last_refresh > (unsigned long)opt.refresh * 60000UL;
	for (i = 0; i < ncals && !due; i++) {
		ACCOUNT *a = &accts[cals[i].acct];
		due = a->refresh > 0 && cals[i].synced && now_utc() - cals[i].synced >= a->refresh &&
		      now - last_refresh > 60000UL;
	}
	return due;
}

/* Work done in the background, in slices between event calls
   (common/ui/bgwork.c): the settings, then the calendars an event at a
   time, then the reminders an event at a time, then (BGSYNC) a refresh
   a calendar at a time. The accessory starts it START= after boot, or
   when it is opened; reminders come from ALARMS.IDX meanwhile. */
static int work_pending(void)
{
	/* (while ECAL.PRG runs, bg_may_work() says no: the work is its) */
	if (!settings_ready)
		return workdir[0] != 0;	/* the folder is asked for at the first opening */
	return !data_ready || alarms_pending() || save_alarms_pending() || inf_stage || cal_snap_pending() ||
	       bg_sync_due();
}

/* what the next step does: 1 settings, 2 calendars, 3 reminders, 4 ALARMS.IDX, 5 refresh,
   6 refresh waiting for the server (timed apart: a step of it is the network's time),
   7 writing ECAL.INF, 0 writing a calendar's snapshot */
static int work_kind(void)
{
	if (!settings_ready)
		return 1;
	if (!data_ready || cal_loading())
		return 2;
	if (alarms_pending())
		return 3;
	if (save_alarms_pending() && !idx_wait())
		return 4;
	if (inf_stage)
		return 7;
	if (cal_snap_pending())
		return 0;
	if (sync_busy() ? sync_net_step() : bg_next >= 0 && bg_next < ncals)
		return 6;
	return 5;
}

/* a long answer coming in with the window closed: the machine handed
   back now and then while it does (the waits for it already do), half a
   slice after the last time, or after the slice began */
static unsigned long net_back;

static void net_tick(void)
{
	unsigned long now = pf_ms();
	if (!is_acc || win_h > 0 || now - net_back < slice_ms / 2)
		return;
	net_back = now;
	evnt_timer_(0);
}

/* a step that waits for the server; the opening of a connection in it
   (with a Direct connection, the TLS handshake on the Atari) is timed apart,
   up to an event call once it is open */
static void net_tag(void)
{
	aes_profile_tag("work: refresh (network)");
}

static void connecting(int begins)
{
	if (!is_acc || win_h > 0)
		return;
	if (begins) {
		aes_profile_tag("work: refresh (new connection)");
	} else {
		evnt_timer_(0);
		aes_profile_tag("work: refresh (network)");
	}
}

static void work_step(void)
{
	if (!settings_ready) {
		aes_profile_tag(settings_stage == 0 || settings_stage == 3 ? "work: settings (ECAL.INF)" :
				settings_stage == 1 ? "work: settings (stamps)" :
				settings_stage == 2 ? "work: settings (log)" :
				settings_stage == 4 ? "work: settings (network)" : "work: settings (the rest)");
		settings_step();
		return;
	}
	aes_profile_tag("work: calendars");
	if (load_step())
		return;
	if (alarms_pending()) {
		aes_profile_tag(alarms_sorting() ? "work: reminders (sorting)" : "work: reminders");
		if (!alarms_step())
			save_alarms();	/* the next steps write it */
		return;
	}
	if (save_alarms_pending() && !idx_wait()) {
		/* once the refresh is over, not after each calendar */
		aes_profile_tag("work: ALARMS.IDX");
		save_alarms_step();
		return;
	}
	if (inf_stage) {
		aes_profile_tag(inf_stage <= 3 ? "work: ECAL.INF (text)" : "work: ECAL.INF (write)");
		if (inf_stage == 1) {
			/* the options in two halves (an ST: 50 ms each), then the
			   accounts and calendars */
			sb_init(&inf_text);
			store_settings_text(&inf_text, 0);
			inf_stage = 2;
		} else if (inf_stage == 2) {
			store_settings_text(&inf_text, 2);
			inf_stage = 3;
		} else if (inf_stage == 3) {
			store_settings_text(&inf_text, 1);
			inf_stage = 4;
		} else {
			store_write_text(&inf_text);	/* (the files' look takes it as ours later) */
			inf_stage = 0;
			save_alarms();	/* its stamp has ECAL.INF's */
		}
		return;
	}
	if (cal_snap_pending()) {
		/* what was read, kept for the next start (calstore.c's snapshot) */
		aes_profile_tag("work: snapshot");
		cal_snap_step();
		return;
	}
	aes_profile_tag("work: refresh");
	if (!bg_sync_due())
		return;
	if (bg_next < 0) {
		/* before anything is written: has ECAL.PRG changed the
		   files? A file a step */
		int changed, i;
		aes_profile_tag("work: refresh (files)");
		if (store_changed_step(&changed))
			return;
		if (changed) {
			files_reload();
			return;
		}
		for (i = 0; i < naccts; i++)
			accts[i].err[0] = 0;	/* this round's shown at the next opening */
		bg_first = 0;
		bg_changed = 0;
		bg_next = 0;
		conn_log_hold(1);	/* the log written with its buffer, not a line at a time (6.5) */
		return;
	}
	if (sync_busy()) {
		/* a CalDAV calendar, in steps (calstore.c) */
		if (sync_net_step()) {
			net_tag();
		} else {
#ifdef AES_PROFILE
			static char tag[40];
			snprintf(tag, sizeof(tag), "work: refresh (%s)", sync_phase_name());
			aes_profile_tag(tag);
#endif
		}
		if (!sync_step()) {
			bg_changed |= sync_changes;
			sync_changes = 0;
		}
		return;
	}
	if (bg_next < ncals) {
		CALENDAR *c = &cals[bg_next++];
		if (sync_begin(c, 0))
			return;
		/* a subscription: fetched in one step, read again in steps
		   (load_step); errors stay in the account */
		net_tag();
		cal_defer_load = 1;
		if (sync_calendar(c, 0) > 0)
			bg_changed = 3;
		cal_defer_load = 0;
		if (cal_loading())
			data_ready = 0;
		return;
	}
	bg_next = -1;
	last_refresh = pf_ms();
	http_close_all();
	{
		/* what the data needs, for the accessory's next start (MEMKB=,
		   guidelines 2.1), and each account's problem this round */
		char m[160];
		int i;
		for (i = 0; i < naccts; i++)
			if (strstr(accts[i].err, "memory"))
				mem_ran_out();
		if (is_acc && opt.heapkb < 64) {
			/* the most it held, and 256 KB for a calendar's answer more;
			   not less after it ran out (the peak was the heap's then).
			   Written with the settings' next save (the ctags after a
			   change, say), not on its own: ECAL.INF and ALARMS.IDX
			   written again for it alone cost the disk (6.5) */
			long kb = acc_mem_kb(heap_use, 256L * 1024);
			if (acc_mem_moved(kb, opt.memkb) && !(mem_out && kb < opt.memkb))
				opt.memkb = (short)(kb > 32000 ? 32000 : kb);
		}
		acc_mem_line(m, sizeof(m), opt.heapkb >= 64 ? opt.heapkb : opt.memkb);
		conn_log("ECal", "--", m, (long)strlen(m));
		for (i = 0; i < naccts; i++)
			if (accts[i].err[0]) {
				snprintf(m, sizeof(m), "%.30s: %.80s", accts[i].name, accts[i].err);
				conn_log("ECal", "!!", m, (long)strlen(m));
			}
	}
	conn_log_hold(0);	/* (writes it out) */
	if (bg_changed & 2)
		settings_later();	/* the ctags */
	if (bg_changed & 1) {
		views_select_none();	/* (it may have been one of the events replaced) */
		views_invalidate();
		alarms_changed();	/* the reminders, then ALARMS.IDX, in steps */
	}
}


/* one step of quitting in ECAL.LOG, on the disk at once: if the machine
   bombs after the window has gone (EFTP and EMail, 10 Nov 2026), the
   last line says where */
static void quit_step(const char *what)
{
	conn_log("ECal", " -- quit: ", what, (long)strlen(what));
	conn_log_flush();
}

/* ECal (the program) crashed and CRASH.LOG is written
   (common/atari/crash.c): say so and leave GEM tidy. Only the AES and
   VDI: the heap may be what went wrong */
static void crash_quit(const char *what)
{
	char a[200];
	graf_mouse(ARROW, 0);
	snprintf(a, sizeof(a), "[3][ECal has crashed|(%s).|What happened is in|CRASH.LOG, next to ECAL.PRG.][ Quit ]", what);
	form_alert(1, a);
	if (win_h > 0) {
		wind_close(win_h);
		wind_delete(win_h);
	}
	v_clsvwk(vdi_h);
	appl_exit();
}


#ifdef STACK_PROBE
/* make STACKPROBE=1: the stack painted at start, and on the console
   (natfeats) the least of it never touched so far, STACKFREE bytes, as
   the rigs drive ECal (how big it can be: STACK in the Makefile) */
static unsigned long *stk_lo, stk_best;
static void stk_paint(void)
{
	/* the stack is crt0.S's BSS right after _is_acc */
	unsigned long *p = (unsigned long *)(((unsigned long)(&_is_acc + 1) + 3) & ~3UL), here;
	stk_lo = p;
	here = (unsigned long)&p - 512;
	while ((unsigned long)p < here)
		*p++ = 0x5AA5C33CUL;
}
static void stk_check(void)
{
	unsigned long *p = stk_lo, untouched;
	while (*p == 0x5AA5C33CUL)
		p++;
	untouched = (unsigned long)p - (unsigned long)stk_lo;
	if (!stk_best || untouched + 64 < stk_best) {
		char b[40];
		stk_best = untouched;
		snprintf(b, sizeof(b), "STACKFREE %lu\n", untouched);
		nf_debug(b);
	}
}
#endif
/* the window drawn again under a dialog window (MiNT, MagiC: the
   guidelines, 3.5), in its own font */
static void redraw_under(const short *m)
{
	short mm[8], k = font_sys_suspend();
	memcpy(mm, m, sizeof(mm));
	win_message(mm);
	font_sys_resume(k);
}

/* while a press is held (common's press_track, ui_track): the
   background's steps go on, a slice a turn, and window messages are
   answered; not the view's slices, which would lay out again the rows
   the press is on */
static void track_idle(void)
{
	win_track_idle();	/* (a button's pressed look, as the mouse is over it or not) */
	if (work_pending() && bg_may_work()) {
		bg_begin();
		work_step();
	}
}

static void track_msg(short *m)
{
	if (m[0] >= WM_REDRAW && m[0] <= 40)	/* (the window's: WM_REDRAW to WM_ALLICONIFY) */
		win_message(m);
}

/* a press held on r, from (x, y): PRESS_IN let go over it, PRESS_OUT
   elsewhere, PRESS_DRAG moved while held; PRESS_OUT whenever the
   calendars changed meanwhile (what the press was on may be gone) */
int ui_track(const GRECT *r, short x, short y)
{
	unsigned long gen = store_gen;
	short dx, dy;
	int k = press_track(r, x, y, track_idle, track_msg, &dx, &dy);
	return store_gen != gen ? PRESS_OUT : k;	/* (a drag too: its row may be gone) */
}

#if defined(AES_PROFILE) || defined(STACK_PROBE)
/* the profiled and stack-probe builds are the rigs' own: their NatFeats
   lines always on (common's nf.S looks for NatFeats only when nf_on is
   set; 15 Nov 2026). The release builds never call nf_debug */
long nf_on = 1;
#endif

/* under 2 MB of ST RAM the accessory doesn't run (decided 26 Nov 2026,
   the guidelines 2.1): TOS keeps it loaded, so it takes nothing more, no
   heap, font, overlay nor background work, and its Desk entry says so with
   the AES's own alert (common's accmem.c) */
static void small_machine(void)
{
	short msg[8];
	AEVENT ev;
	menu_id = menu_register(ap_id, "  E-Calendar");
	for (;;)
		if (evnt_multi_(MU_MESAG, 0, 0, 0, 0, msg, &ev) & MU_MESAG)
			if (msg[0] == AC_OPEN && msg[4] == menu_id)
				acc_small_alert("ECal", "ECAL.ACC");
}

/* (main() is common's atari/cpucheck.c, cpucheck_cf.S in the FireBee package: the
   alert of ui/cpualert.c where this edition is the other machine's) */
int app_main(void)
{
	short work_out[57], msg[8], d;
	AEVENT ev;

	is_acc = _is_acc;
#ifdef STACK_PROBE
	stk_paint();
#endif
	{
		extern int mem_unaligned_ok;
		mem_unaligned_ok = get_cookie(0x5F435055L) >= 20;	/* _CPU */
	}
	ap_id = appl_init();
	if (ap_id < 0)
		return 1;
	if (is_acc && acc_small_machine())
		small_machine();	/* (never returns) */
	key_state_init();	/* a Shift or Ctrl typed during the long start keeps its state (gem.h; guidelines 3.2) */
	tip_init(tip_repaint);	/* (BubbleGEM's text where it can read it: taken now) */
	tip_rtl = tip_line_rtl;
	twin_init("ECAL");
	if (!is_acc && twin_handover(av_command())) {
		appl_exit();		/* ECAL.ACC runs, and has it */
		return 0;
	}
	if (is_acc)
		menu_id = menu_register(ap_id, "  E-Calendar");
	/* notifications through BGEM.NG (the guidelines, 4.5): an accessory's
	   text in global memory, taken before its first event call */
	notify_init("ECAL");
	notify_ask();		/* until BGEM.NG answers, a reminder is our alert */
	notify_clicked = reminder_clicked;
	{
		short phys = graf_handle(&gl_wchar, &gl_hchar, &d, &d);
		cw = gl_wchar;
		ch = gl_hchar;
		vdi_h = v_opnvwk_(phys, work_out);
		if (vdi_h <= 0) {
			/* the VDI short of memory (NVDI at boot, with programs and
			   accessories starting): once more a moment later, then
			   no drawing at all (the guidelines, 2.1) */
			evnt_timer_(500);
			vdi_h = v_opnvwk_(phys, work_out);
		}
	}
	wind_get(0, WF_WORKXYWH, &desk_x, &desk_y, &desk_w, &desk_h);
	if (vdi_h > 0) {
		scr_w = work_out[0] + 1;
		scr_h = work_out[1] + 1;
		ncolors = work_out[13];
		vq_extnd(vdi_h, 1, work_out);
		planes = work_out[4];
		if (ncolors <= 0 || planes > 8)
			ncolors = 256;
		vst_alignment(vdi_h, 0, 5);
	} else {
		vdi_h = 0;
		no_vdi = 1;
		scr_w = desk_x + desk_w;
		scr_h = desk_y + desk_h;
		ncolors = 2;
		planes = 1;
		if (!is_acc) {
			form_alert(1, "[1][ECal couldn't open the screen|(VDI): too little memory is|free. Quit a program or an|accessory and try again.][ OK ]");
			appl_exit();
			return 1;
		}
	}
	store_watch = is_acc;
	find_workdir();
	crash_install(workdir, "ECal", cal_version);	/* the program only */
	crash_cleanup = crash_quit;
	crash_report = conn_log_append;	/* the report in ECAL.LOG too */
	busy_message = busy_msg;
	if (is_acc) {
		/* GDOS fonts now or not at all (font.c): under NVDI always, else as ECAL.INF says */
		char f[40];
		int want;
		inf_value("font=", f, sizeof(f));	/* FONT=name,points (D43), else the old FONT_ID= */
		if (f[0])
			want = strncasecmp(f, "System,", 7) != 0;
		else {
			inf_value("font_id=", f, sizeof(f));
			want = f[0] && atoi(f) != 1;
		}
		if (!no_vdi)
			font_boot(want);
	}
	st_ram_init();
	if (!no_vdi)
		win_buffer_init();
	help_init();
	av_init("ECAL");		/* the desktop's AV server, if one runs yet */
	dlg_after = win_frame_refresh;
	dlg_title = "ECal";		/* dialog windows on MiNT and MagiC (the guidelines, 3.5) */
	dlg_redraw_hook = redraw_under;
	if (!is_acc && !screen_check("ECal", scr_w)) {	/* not in ST low */
		v_clsvwk(vdi_h);
		appl_exit();
		return 1;
	}
	{
		/* when work may start: the accessory START= after boot (ECAL.INF,
		   read before its heap is taken), the program at once */
		char st[16];
		inf_value("start=", st, sizeof(st));
		bg_init(is_acc ? bg_parse(st) : BG_NOW);
		slice_ms = get_cookie(0x5F435055L) >= 20 ? BG_SLICE_030 : BG_SLICE_000;	/* _CPU */
		cal_piece = get_cookie(0x5F435055L) >= 20 ? 32768L : 16384L;	/* guidelines 6.5 */
		cal_gather = cal_piece;
		if (!is_acc) {
			/* the program's heap grows (TT RAM first, common/atari/libc.c):
			   a refresh gathers up to an eighth of what is free, 512 KB at
			   most, and writes it in one go */
			long fr = (long)Mxalloc(-1L, 3);
			if (fr == -32 || fr < 0)
				fr = (long)Malloc(-1L);
			fr /= 8;
			if (fr > 512L * 1024)
				fr = 512L * 1024;
			if (fr > cal_gather)
				cal_gather = fr;
		}
		if (!is_acc)
			bg_opened();
	}
	if (is_acc) {
		acc_heap();
		if (boot_taken < 512)
			conn_log_hold_bytes = 0;	/* a small fixed heap: the log keeps its 4 KB through a refresh */
	}
	/* names from EContact for invitations (the guidelines, 4.1), from the
	   accessory's heap: a malloc before it is taken grows the heap from
	   GEMDOS instead, by 512 KB at once (common/atari/libc.c) */
	people_init(64, 0, dlg_names_came, editor_people_picked);
	if (!is_acc) {
		/* the menu bar (the accessory has the toolbar's menu) */
		if (mbar_build(&mb, bar, gl_wchar, gl_hchar, scr_w, scr_h) == 0)
			has_menu = menu_bar(mb.tree, 1) != 0;
		if (av_command()[0])
			av_start(av_command());	/* an .ics the desktop opens with ECal */
		else
			open_window();
		menu_update();		/* the settings are read now */
	}
	alarms_boot();			/* reminders at once, the calendars read later */
#ifdef AES_PROFILE
	nf_debug("AESPROF ECal: timing the stretches between event calls\n");
#endif
	crash_offer("ECal", "next to ECAL.PRG");

	while (!quit_now) {
		short flags = MU_MESAG | MU_TIMER, which, glided;
		unsigned long wait = sync_pending ? 150 : 1000;
		if (win_h > 0)
			flags |= MU_KEYBD | MU_BUTTON;
		if (win_h > 0 && !win_iconified && !win_view_busy())
			flags |= MU_M1;	/* (not while a view is drawn: no tips then, and it came back each turn) */
		/* the mouse moving away from where it was last seen */
		evnt_set_m1(1, hover_x, hover_y, 1, 1);
		if (win_h > 0 && !win_iconified)
			wait = tip_wait(wait);	/* (sooner when a tip is due) */
		wait = bg_timer(work_pending(), wait);
		if (views_gliding() && win_h > 0 && wait > 20)
			wait = 20;
		if (win_scroll_pending())
			wait = 0;	/* a glide's step half done: the rest at once (win.c) */
		if (win_warm_pending() && !work_pending() && wait > 20)
			wait = 20;	/* (a GDOS font's letters ahead, a few a turn: win.c) */
		if (win_view_busy())
			wait = 0;	/* the next slice of a view at once, keys first */	/* the hours gliding, a step a turn */
		/* a click comes at once (one asked for); press_double says if it
		   ends a double click (common/ui/click.c, the guidelines 5.8) */
		/* a refresh waiting: shortly, once the redraws are done */
		conn_stop = 0;		/* a stop is for one operation */
		busy_resend();		/* messages that came meanwhile */
#ifdef STACK_PROBE
		stk_check();
#endif
		people_poll();		/* questions to EContact */
		/* a key typed while busy comes first, as if typed now */
#ifdef AES_PROFILE
		static char tag[24];	/* what the last stretch answered */
		static unsigned long answered;
		if (answered && strcmp(tag, "tick") && strcmp(tag, "mouse")) {
			/* a key, click or message done with, back here: the speed
			   rig's sign that the action is over */
			char b[48];
			snprintf(b, sizeof(b), "AESDONE %lu ms %s\n", pf_ms() - answered, tag);
			nf_debug(b);
		}
#endif
		if (win_h > 0 && busy_key(&ev))
			which = MU_KEYBD;
		else
			which = evnt_multi_(flags, is_acc ? 0x102 : 0x101, 3, 0, wait, msg, &ev);
		/* (the program: one click, a press handed over at once (5.8).
		   The accessory: two, and the AES's count. With one, under TOS,
		   its double click lost the second press in 2 tries of 3 on
		   ST:mono, idle or not, while the program's never did (the rig,
		   1 Nov 2026; the hub's decision until press_track's polling is
		   tried) */
#ifdef AES_PROFILE
		{
			/* what this stretch answers, for the AESGAP and AESDONE lines */
			answered = pf_ms();
			if ((which & MU_MESAG) && msg[0] == WM_ARROWED)
				snprintf(tag, sizeof(tag), "arrow %d", msg[4]);	/* (arrow_test.py: 0-1 a page, 2-3 a line) */
			else if (which & MU_MESAG)
				snprintf(tag, sizeof(tag), "message %d", msg[0]);
			else if (which & MU_KEYBD)
				snprintf(tag, sizeof(tag), "key %02x", KEY_SCAN(ev.kreturn));
			else if (which & MU_BUTTON)
				str_copy(tag, "click", sizeof(tag));
			else
				str_copy(tag, which & MU_M1 ? "mouse" : "tick", sizeof(tag));
			aes_profile_tag(tag);	/* (common's AESGAP lines print the last tag set) */
		}
#endif
		/* a glide's step half done last turn: on the screen before anything
		   is answered (win.c) */
		win_scroll_turn();
		win_scroll_finish();
#ifdef AES_PROFILE
		views_glide_check();
#endif
		if (win_iconified)	/* an icon takes no keys or clicks (taken, not left for later) */
			which &= ~(MU_KEYBD | MU_BUTTON);
		if (which & MU_M1) {
			short k;
			graf_mkstate(&hover_x, &hover_y, &k, &k);
			pointer_at(hover_x, hover_y);
		}
		/* the tip: away at a move, key, click or message; shown when the
		   pointer has rested 0.7 s (common's tooltip.c, D18) */
		tip_tick(which, win_h > 0 && !win_iconified && !win_view_busy() ? hover_x : -1, hover_y, ecal_tip);
		if ((which & MU_MESAG) && notify_message(msg))
			which &= ~MU_MESAG;	/* BGEM.NG's: its answer, a button clicked */
		if (which & MU_MESAG) {
			const char *va;
			switch (msg[0]) {
			case AC_OPEN:
				if (msg[4] == menu_id) {
					if (twin_pass(""))	/* ECAL.PRG runs: its window to the front */
						break;
					av_init("ECAL");	/* a desktop started since */
					open_window();
				}
				break;
			case MN_SELECTED:
				if (has_menu) {
					command(mbar_command(&mb, msg[4]));
					menu_tnormal(mb.tree, msg[3], 1);
				}
				break;
			case AC_CLOSE:
				twin_reset();		/* another program in front */
				/* the program in front ended: the AES took our window */
				if (msg[3] == menu_id) {
					av_window(win_h, 0);
					win_h = -1;
					settings_flush();
				}
				break;
			case AP_TERM:
				if (!is_acc)
					quit_now = 1;
				win_close();
				break;
			default: {
				DROP d;
				/* dropped: .ics files as VA_START's; text, a new event */
				switch (dd_message(msg, DD_WANT_FILES | DD_WANT_TEXT, &d)) {
				case DD_FILES: av_start(d.data); break;
				case DD_TEXT:
					open_window();
					data_wait();
					if (win_h > 0)
						editor_new_titled(cur_day, d.data);
					break;
				case DD_NONE:
					switch (av_message(msg, &va)) {
					case AV_START:
						if (!(is_acc && twin_pass(va)))
							av_start(va);
						break;
					case AV_PEOPLE:
						people_message(va, msg[1]);	/* EContact's answer */
						break;
					case AV_DONE:
						break;
					default:
						win_message(msg);
					}
				}
				dd_done(&d);
			}
			}
		}
		if ((which & MU_KEYBD) && win_h > 0) {
			short scan = KEY_SCAN(ev.kreturn);
			if (scan == 0x44)
				set_hebrew_kbd(!hebrew_kbd);
			else if (scan == 0x62)
				help_open();
			else if (!crash_test(scan)) {	/* test builds: F1-F5 crash */
				if (!nav_key(ev.kstate, ev.kreturn))
					data_wait();
				win_key(ev.kstate, ev.kreturn);
			}
		}
		if ((which & MU_BUTTON) && win_h > 0) {
			short h = wind_find(ev.mx, ev.my), t, dd;
			press_begin();
#ifdef AES_PROFILE
			{
				/* the speed rig's: each press as the AES hands it over (is
				   the button still down? the AES's count) */
				char b[64];
				short x, y, mb, ks;
				graf_mkstate(&x, &y, &mb, &ks);
				snprintf(b, sizeof(b), "AESBUTTON breturn %d down %d\n", ev.breturn, mb & 1);
				nf_debug(b);
			}
#endif
			wind_get(0, WF_TOP, &t, &dd, &dd, &dd);
			if (h == win_h) {
				/* the events and the calendars' list need them read */
				if (rect_hit(&r_view, ev.mx, ev.my) || rect_hit(&r_side, ev.mx, ev.my))
					data_wait();
				if (h != t)
					wind_set(h, WF_TOP, 0, 0, 0, 0);
				else {
					/* selected on press, done on release (the guidelines
					   5.8; common/ui/click.c): the AES hands the press over
					   at once (one click asked for), press_double says if
					   it ends a double click, and each row or button waits
					   for its release with press_track (ui_track) */
					short n = 1;
					if (!(ev.mbutton & 2) && press_double(win_press_id(ev.mx, ev.my), ev.mx, ev.my))
						n = 2;
					if (is_acc && !(ev.mbutton & 2) && ev.breturn >= 2)
						n = 2;	/* (the accessory: the AES's count, asked for above) */
					win_mouse(ev.mx, ev.my, ev.mbutton, n, ev.kstate);
					press_drawn();
				}
			}
			wait_release();
		}
		if (which & (MU_KEYBD | MU_BUTTON | MU_MESAG))
			menu_update();
		if ((which & MU_TIMER) && !about_readied) {
			about_readied = 1;
			about_ready();	/* (its first timer event: the About box's icon map) */
		}
		if ((which & MU_TIMER) && settings_dirty && pf_ms() - settings_at >= 3000UL) {
			if (is_acc && win_h <= 0) {
				settings_dirty = 0;
				inf_stage = 1;	/* in the background (work_step) */
			} else {
				aes_profile_tag("settings: ECAL.INF");
				settings_flush();
			}
		}
		glided = 0;
		if (views_gliding() && win_h > 0 && !win_iconified && !win_view_busy() && !(which & (MU_KEYBD | MU_BUTTON | MU_MESAG))) {
			views_glide();	/* (a turn that answered a key glided a step already) */
			glided = 1;
		}
		if (!(which & (MU_MESAG | MU_KEYBD | MU_BUTTON)))
			win_scroll_sliders();	/* (a glide's end: its sliders, a turn of their own) */
#ifdef AES_PROFILE
		views_glide_check();
#endif
		bg_tick();
		if (which & MU_TIMER) {
			prg_runs();		/* ECAL.PRG ended: what it changed is read again */
			alarms_verify_step();	/* ALARMS.IDX's files at boot: one a tick until checked */
			if (alarms_verified) {
				/* right as it is: not written again for the same */
				alarms_verified = 0;
				idx_known = 1;
				idx_q = idx_contents();
				idx_gen = store_gen;
			}
		}
		if (!(which & (MU_MESAG | MU_KEYBD | MU_BUTTON)) && win_warm_pending() && !work_pending()) {
			aes_profile_tag("work: a font's letters ahead");
			win_warm_step();
		}
		if (win_view_busy()) {
			/* a view being drawn, a slice a turn (not after a key, click
			   or message: what answered it has had this turn) */
			if (!(which & (MU_MESAG | MU_KEYBD | MU_BUTTON)) && !glided) {
				aes_profile_tag("view: a slice");
				win_view_step(VIEW_SLICE_MS);
			}
		} else if (view_due) {
			/* a calendar read: the view drawn again, in slices */
			view_due = 0;
			aes_profile_tag("work: a calendar read, the view drawn");
			if (win_h > 0)
				win_view_later();
		} else if (!(which & (MU_MESAG | MU_KEYBD | MU_BUTTON)) && work_pending() && bg_may_work()) {
			/* (not after a key, click or message: what answered it, a
			   redraw say, has had this turn) */
			/* steps while the slice has room for one more half as long
			   again as the longest of its kind so far (one can be
			   longer than any before it), and a tick of the 200 Hz
			   clock that times them to spare: one begun at its end
			   would overrun */
			unsigned long s0 = pf_ms(), t;
			int k, n = 0;
			bg_begin();
			net_back = s0;
			do {
				aes_profile_tag("work");
				k = work_kind();
				t = pf_ms();
				work_step();
				t = pf_ms() - t;
#ifdef AES_PROFILE
				if (t >= 30) {
					char b[48];
					snprintf(b, sizeof(b), "STEPMS %lu kind %d\n", t, k);
					nf_debug(b);
				}
#endif
				if (t > step_max[k])
					step_max[k] = t;
				n++;
				/* a kind not timed yet only begins a slice */
				k = work_kind();
			} while (work_pending() && bg_more() && step_max[k] &&
				 pf_ms() - s0 + step_max[k] * 3 / 2 + 5 <= slice_ms);
		}
		if ((which & MU_TIMER) && sync_pending && win_h > 0 && data_ready) {
			sync_pending = 0;
			refresh(0, 0);
		}
		if (which & MU_TIMER) {
			unsigned long now = pf_ms();
			if (now - last_minute >= 30000UL) {
				long t, day = ct_days(now_clock());
#ifdef AES_PROFILE
				unsigned long p0 = pf_ms(), p1, p2;
#endif
				last_minute = now;
				aes_profile_tag("reminder check");
				if (prg_was)		/* ECAL.PRG shows them */
					alarm_checked = now_clock();
				else
					check_alarms();
				if (day != alarm_day) {
					if (alarm_day)
						alarms_changed();	/* a new day: the queue reaches a day further */
					alarm_day = day;
				}
#ifdef AES_PROFILE
				p1 = pf_ms();
#endif
				if (data_ready && win_h > 0) {
					t = ct_days(now_view());
					if (t != shown_today) {
						/* midnight: today moved */
						if (cur_day == shown_today)
							cur_day = t;
						shown_today = t;
						if (win_iconified)
							win_title();	/* its date */
						after_change();
					} else if (!win_view_busy()) {
						views_now_moved();	/* the red "now" line, if it moved */
					}
#ifdef AES_PROFILE
					p2 = pf_ms();
#endif
					auto_refresh();
				}
#ifdef AES_PROFILE
				else
					p2 = pf_ms();
				if (pf_ms() - p0 >= 20) {
					char b[80];
					snprintf(b, sizeof(b), "REMINDMS reminders %lu, the view %lu, refresh %lu\n",
						 p1 - p0, p2 - p1, pf_ms() - p2);
					nf_debug(b);
				}
#endif
			}
		}
	}
	win_close();			/* its steps on the info line, if still open */
	quit_step("the window closed");
	settings_flush();
	quit_step("settings saved");
	http_close_all();
	quit_step("the connections closed");
	{
		/* where this session waited longest (common/atari/gem.c): a real
		   machine says it in the log (the guidelines, Speed) */
		const char *w = aes_slowest();
		char m[200];
		if (w[0]) {
			snprintf(m, sizeof(m), "longest waits: %s", w);
			conn_log("ECal", "--", m, (long)strlen(m));
		}
	}
	av_exit();
	if (has_menu)
		menu_bar(mb.tree, 0);
	mbar_free(&mb);
	v_clsvwk(vdi_h);
	quit_step("menu bar and VDI given back");
	crash_remove();
	{
		const char *o = crash_over();
		char t[220];
		snprintf(t, sizeof(t), "crash catcher off%s%s", *o ? "; hooked over it: " : "", o);
		quit_step(t);
	}
	quit_step("out of the AES");
	appl_exit();
	return 0;
}
