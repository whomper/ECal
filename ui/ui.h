/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * ui.h - ECal's GEM interface: one window with a toolbar, the
 * calendar list on the left and the day, week, month or year on the
 * right, much like the Mac's Calendar; dialogs drawn by field.c so that
 * every text field takes Hebrew.
 */
#ifndef UI_H
#define UI_H

#include "tos.h"
#include "gem.h"
#include "../src/calstore.h"

typedef struct { short x, y, w, h; } GRECT;

/* screen and font */
extern short vdi_h, cw, ch, scr_w, scr_h, desk_x, desk_y, desk_w, desk_h, planes;
extern short gl_wchar, gl_hchar;
extern short ap_id;
extern short is_acc;		/* started as a desk accessory */
extern short ncolors;		/* 2, 4, 16, 256 */

/* ---- drawing (draw.c) ---- */
#define TX_BOLD     1
#define TX_INVERSE  2	/* white text */
#define TX_RIGHT    4	/* right-to-left text against the right edge */
#define TX_LIGHT    8	/* drawn as normal text now: grey was hard to read */
#define TX_LTR     16	/* left-to-right even when it starts in Hebrew */
#define TX_CENTER  32
#define TX_UNDER   64
#define TX_DIM    128	/* what can't be used (disabled controls): light grey, else dotted */
#define TX_GREY   256	/* secondary text: labels, hints, Hebrew dates (dark grey) */
#define TX_PALE   512	/* what recedes: other months' days, hidden calendars (light grey) */
#define TX_WHITE 1024	/* its cells plain white, nothing in them to keep: black text may go
			   in by text_plain, cells and all (common/ui/text.h) */
void fill(GRECT *r, short color);
void set_wrmode(short mode);	/* VDI writing mode, through draw.c's cache */
void fill_pat(GRECT *r, short color, short interior, short style);
void frame(GRECT *r, short color);
void frame_strip(GRECT *r, short color, short w);
void xor_frame(GRECT *r);	/* an outline in XOR (twice: gone) */
void xor_fill(GRECT *r);	/* a box in inverse by XOR (twice: gone) */
void clip_on(GRECT *r);
void clip_off(void);
int win_save_under(const GRECT *r);	/* the screen under a dialog kept (win.c) */
int win_restore_under(const GRECT *r);	/* and back: 0 if it was not kept */
void win_clear(GRECT *r);	/* r in colour 0, fast where it can be (win.c) */
void win_mini_later(long day0);	/* the small month, next turn (win.c) */
void win_redraw_later(const GRECT *a);	/* a piece of the view, next turn */
void text_font_now(short id);	/* the font just set, to text.c (draw.c) */
void text_at(short x, short y, const char *s, long n, short cols, short flags);
short text_x(short x);			/* where text_at puts text that starts at x */
extern short text_bytes;		/* text on a byte while the window is drawn (draw.c, win.c) */
void text_color(short color);	/* for the next text_at; 1 = black, reset after */
void hline(short x1, short x2, short y);
void vline(short x, short y1, short y2);
void line_col(short x1, short y1, short x2, short y2, short color);
long wrap_text(const char *s, long n, short width, long *breaks, long max);
short line_rtl(const char *s, long n);
int  rect_hit(const GRECT *r, short x, short y);
int  rect_and(GRECT *a, const GRECT *b);	/* a = a & b; 0 if empty */
void st_ram_init(void);		/* at start-up */
#define MARK_LOOP 0
#define MARK_BELL 1
short mark_w(void);		/* a mark's size for the font: 16 or 8 pixels */
void draw_mark(short x, short y, short size, int which, short color, const GRECT *clip);	/* top left */
void *st_ram(long n);		/* 1 KB of ST RAM for a bitmap to blit (one at a time) */

/* colours of a calendar on this screen: a pen and a fill pattern */
typedef struct {
	short color;		/* VDI colour index for bars and dots */
	short interior, style;	/* fill for event boxes (a light tint) */
} PEN;
void pen_of(int cal, PEN *p);
void pen_color(short k, PEN *p);	/* colour k of the eight */
#include "popup.h"		/* popup(), popup_area: common/ui */
/* a popup over the window: what it covered is repainted at once, before
   the choice opens a dialog (GEM's redraw message would wait for it) */
short win_popup(short x, short y, const char *const *labels, short n);
short red_color(void);		/* "today" */
short grey_color(void);		/* lines (the light grey) */
short text_grey(int pale);	/* the dark (0) or light (1) grey for text; 1 (black) without */
/* the AES's 3D background under what is drawn (a dialog in the 3D look,
   field.c), or 0 (white): the light grey would vanish on it, so the
   dark one takes its place */
extern short on_3d;

/* ---- the window (win.c) ---- */
extern short win_h;		/* AES handle, -1 when closed */
extern short win_iconified;	/* shown as the icon */
extern GRECT work;		/* its work area */
void win_open(void);
void win_close(void);
void win_redraw(GRECT *area);	/* NULL: everything */
void win_each_rect(const GRECT *area, void (*fn)(GRECT *), GRECT *r);	/* fn(r) in each visible piece within area */
int win_show_buffer(const GRECT *area);
/* area again from the off-screen buffer: 0 where it can't */
void win_buffer_init(void);
void win_buffer_fonts(void);	/* GDOS fonts loaded later: on the bitmap too */
const char *win_drawing(void);	/* how the window is drawn, for the log */
void draw_forget(void);		/* the VDI attributes set again at the next use */
void win_scroll(const GRECT *a, short dy);	/* a's content up by dy pixels */
#ifdef AES_PROFILE
void views_glide_check(void);	/* GLIDEMS when a glide has ended */
#endif
int win_scroll_pending(void);	/* a glide's step waiting for its second half */
int win_scroll_step_waits(void);	/* only the step's second half (not the sliders) */
int win_scroll_finish(void);	/* that half: the rows moved, the strip copied in */
int win_scroll_done(void);	/* it ran this turn */
void win_scroll_turn(void);	/* a new turn */
void win_scroll_sliders(void);	/* the sliders a turn after a glide's end */
void win_message(short *msg);
void win_status(const char *s);	/* the info line */
void win_status_later(const char *s);	/* win_status in the next turn */
void win_frame_refresh(void);
int  win_instant(short mx, short my);	/* a toolbar button: no double click to wait for */
#ifdef AES_PROFILE
void press_begin(void);		/* the speed rig's: a click came */
void press_drawn(void);		/* and what its press shows is drawn */
#else
#define press_begin()
#define press_drawn()
#endif
int  win_press_held(const GRECT *b, short inset, short mx, short my);	/* a button of ECal's own held: 1 if let go over it */
void win_track_idle(void);	/* its look while held (main.c's ui_track) */
short win_press_id(short mx, short my);	/* what a press is on, for press_double */
short side_press_id(short mx, short my);
short views_press_id(short mx, short my);
int views_count(void);		/* the view's occurrences (the log) */
int views_divider_at(short mx, short my);	/* over the day view's divider */
int views_drag_divider(short mx, short my);	/* a press on it: dragged, 1 */
int  ui_track(const GRECT *r, short x, short y);	/* main.c: a press held, PRESS_IN/OUT/DRAG (click.h) */
int  win_mouse(short mx, short my, short button, short clicks, short kstate);
int  win_key(short kstate, short key);
void win_layout(void);		/* after a size or font change */
void win_title(void);
void win_redraw_title(int buttons);	/* the toolbar's title (and view buttons) only */
void win_view_later(void);		/* the view drawn again in slices (a new page) */
int win_view_step(unsigned long ms);	/* a slice of it: 1 while more */
void win_view_finish(void);
int win_view_busy(void);
void win_sliders(void);

/* layout: filled in by win_layout */
extern GRECT r_tool, r_side, r_view;

/* ---- the views (views.c) ---- */
extern long cur_day;		/* the selected day (days since 1970, view zone) */
extern short cur_view;
extern OCC sel_occ;		/* the selected occurrence (ev NULL: none) */
void views_scroll_to(short hour);	/* scroll there: the events move too */
int  win_tool_tip(short x, short y, char *out, int size);	/* the toolbar's tip there: 1 */
int  dlg_tip_repaint(const GRECT *r);	/* field.c: the tip's box gone over an open dialog: 1 */
int  views_tip(short mx, short my, char *title, int tn, char *when, int wn);	/* the event under the mouse: 1, none 0, -1 not laid out yet */
void views_copy(void);				/* ^C: the event chosen, to the clipboard */
void views_invalidate(void);	/* events changed: collect again */
void views_relayout(void);
void about_ready(void);	/* the About box's icon map made ahead, while idle */
int win_warm_pending(void);	/* a GDOS font's letters still to draw ahead (F5) */
void win_warm_step(void);
int font_warm(short x, short y, int i, int n, short *w);	/* a GDOS font's letters drawn once ahead: the next, 0 done */	/* the window's layout changed: lay out again, the occurrences kept */
void views_draw(GRECT *clip);
void views_now_moved(void);		/* the minute's tick: the "now" line */
int  views_gliding(void);		/* a key's hour still gliding: */
int views_tiles(GRECT *t, int max);	/* the view in pieces, to draw a piece at a time */
int views_events(void);			/* the day's and week's events drawn after the pieces: how many, 0 none */
void views_events_apart(int on);	/* the pieces without them */
int views_events_draw(int i, unsigned long until, unsigned long *dearest);
int views_prepare(unsigned long ms);
extern const char *views_phase;	/* collected and laid out a slice at a time: 1 while more */
void views_glide(void);			/* its next step, from the event loop */
int  views_click(short mx, short my, short clicks, short kstate, short button);
int  views_key(short kstate, short key);
void views_title(char *out, int size);	/* "October 2026" */
void views_step(int dir);	/* previous / next period */
void views_today(void);
void views_goto(long day, short view);
void views_select_none(void);
void views_arrow(short what);	/* WM_ARROWED: 0 page up .. 3 line down */
void views_slide(short pos);	/* WM_VSLID, 0..1000 */
void views_slider(long *size, long *pos);	/* the slider's, 0..1000 */
int  occ_find_again(void);	/* after a reload, find the selected one again */

/* ---- the sidebar (sidebar.c) ---- */
void side_draw(GRECT *clip);
void side_redraw_mini(void);		/* the small month alone */
void side_redraw_mini_from(long day0);	/* its two days' boxes, the day moved from day0 */
void side_redraw_mini_half(int half);	/* 0 its head and first weeks, 1 the rest */
int  side_click(short mx, short my, short clicks, short button);
int  side_instant(short mx, short my);	/* over a tick box: no double click to wait for */

/* ---- dialogs drawn by us (field.c) ---- */
/* FT_CHOOSE: a button showing a choice from a long list, its label and
   "...", no arrow; a click hands it to changed(), which opens the list
   dialog (the guidelines, 5.7) */
enum { FT_LABEL, FT_TEXT, FT_PASS, FT_BUTTON, FT_CHECK, FT_POPUP, FT_MULTI, FT_HEAD, FT_COLOR, FT_PEOPLE,
       FT_CHOOSE };
#define FF_DEFAULT  1	/* Return presses it */
#define FF_CANCEL   2	/* Esc presses it */
#define FF_DISABLED 4
#define FF_LTR      8	/* text field for addresses, numbers: never right to left */
#define FF_DANGER  16	/* the Delete button */
#define FF_SHOWN   32	/* a password field shown in clear (its eye clicked) */
#define FF_DIGITS  64	/* a number field: only digits can be typed */
#define FF_ACTION 128	/* a button that acts in the dialog (changed()), leaving it open */
#define FF_DATE   256	/* a date (12.10.2026): a click opens the month under it (datepick.c) */
#define FF_LIST   512	/* a click opens a list under it: changed() is called with val -1 to fill
			   items and nitems (none: no list), then with the row taken in val */
typedef struct {
	short type, flags;
	short x, y, w, h;	/* in characters */
	const char *label;
	char *buf;		/* text fields */
	short max;		/* its size */
	short val;		/* check: 0/1; popup: chosen item; color: index */
	const char *const *items;	/* popup labels; people: their names */
	short nitems;
	const char *const *tips;	/* people: what pointing at each shows (the address) */
	short cur, first;	/* cursor and scroll (text fields) */
	short page;		/* in a dialog with sections: its section, 1...; 0 on all */
} FIELD;
typedef struct DLG DLG;
struct DLG {
	const char *title;
	short w, h;		/* in characters */
	FIELD *f;
	short n;
	short focus;
	/* called when a popup, check, color or people field changes, or an
	   FF_ACTION button is pressed; may redraw */
	void (*changed)(DLG *d, short i);
	/* Delete pressed in people field i: take its chosen one (val) away */
	void (*removed)(DLG *d, short i);
	void *ud;
	/* sections, as in EMail's Settings: their names in a list on the
	   left (side characters wide), the chosen one's fields on the right
	   under its name */
	const char *const *pages;
	short npages, page, side;
	/* names came from EContact (people_ask.c): show them; may redraw */
	void (*names)(DLG *d);
};
short dlg_run(DLG *d);		/* the button pressed (field index), -1 Esc */
void  dlg_redraw_field(DLG *d, short i);
void  dlg_redraw(DLG *d);		/* all of it (after a dialog opened from it) */
void  dlg_after_selector(DLG *d);	/* the file selector closed over it: what was under it */
extern void (*dlg_after)(void);	/* when the last dialog closes */
void  dlg_names_came(void);
/* people_init's picked: the people chosen in EContact's window (editor.c) */
#include "people_ask.h"
void  editor_people_picked(const PERSON *list, int n);
/* the messages that come while the people dialog on EContact's file is
   open (common/ui/people_file.c): kept, and sent again after it */
void  editor_file_message(short *m);
void  people_setup(void);	/* EContact's file as Settings > Contacts says (main.c) */	/* people_init's names_came: the open dialog's names() */
#include "alert.h"		/* alert(): common/ui */
/* a list to pick from (a calendar, a zone): index or -1 */
short dlg_pick(const char *title, const char *const *items, short n, short sel);
int   dlg_ask(const char *title, const char *label, char *buf, short len);
/* the month under a date field (datepick.c): at (x, y), above alt_y where
   it doesn't fit below; now: today, weekstart: 0 Sunday, 1 Monday...
   1 a day taken (*day), 2 a key that types (*kstate, *key: the field's),
   0 closed; | 4: the screen under it not kept */
int   date_pick(short x, short y, short alt_y, long *day, long now, int weekstart, short *kstate, short *key);
/* dates as typed: 12.10.2026, 12/10/26, 12.10 (editor.c) */
void  fmt_date(long day, char *out, int size);
int   parse_date(const char *s, long *day);

/* ---- the dialogs (dialogs.c, editor.c) ---- */
int  editor_open(EVENT *e, CTIME occ_start, CTIME orig);	/* 1 if changed; orig: OCC.orig */
void editor_new(long day, short hour_min, short allday);
void editor_new_titled(long day, const char *text);	/* text dropped: a new event */
void editor_new_from(EVENT *e);	/* an .ics file's event (an invitation), in the dialog; e is freed */
/* an occurrence dragged to new_start (the view's wall time): 1 if saved */
int  editor_move(EVENT *e, CTIME occ_start, CTIME orig, CTIME new_start);
void dlg_subscribe(const char *url);
void dlg_add_account(void);
int  dlg_account(int a);	/* 1 changed, -1 deleted */
int  dlg_calendar(int c);	/* name, colour, alarms of one calendar; 1 if changed */
void dlg_settings(void);
void dlg_connection(void);
void dlg_goto(void);
void find_dialog(void);
void no_memory(void);		/* the alert when a dialog finds no memory for itself */
void dlg_about(void);
void icon_today(char *s, int size);	/* "Oct 14" */
void icon_window(GRECT *area);		/* the iconified window: icon and today */
void keys_dialog(void);
#include "help.h"		/* help_init (at start-up), help_show: common/ui */
void help_open(void);		/* ECAL.HYP in EHypView or ST-Guide, or the keys */
void font_apply(void);		/* opt.font_id/pt -> the VDI font, cw, ch */
int  font_boot(int want);	/* the accessory, before its first event call */
int  font_gdos_loaded(void);
void font_menu(void);		/* the font selector (font.c) */
void font_reselect(void);	/* the text font again, after drawing in another */
/* how the text font gets its Hebrew letters */
#define HM_MAP     0		/* the Atari codes (system and bitmap fonts) */
#define HM_UNICODE 1		/* a vector font's own, found by Unicode (NVDI) */
#define HM_SYSTEM  2		/* a vector font without them: the system font's */
extern short font_cells;	/* how a GDOS font's runs are drawn (font.c, from EMail): */
#define FC_RUNS 0		/* in one call (the system font; a GDOS font a cell wide to the pixel) */
#define FC_CELLS 1		/* a character to a cell (a proportional font) */
#define FC_JUSTIFY 2		/* in one call, made to fill their cells (a monospaced font of a
				   fractional width) */
extern short heb_mode;
extern unsigned short heb_idx[27];
void font_sys_push(void);	/* the system font, for a dialog or popup */
void font_sys_pop(void);	/* back to the window's font */
short font_sys_suspend(void);	/* the window's font under open dialogs */
void font_sys_resume(short k);
const char *zone_pick(const char *current, int floating);	/* a zone name, or NULL */

/* ---- main.c ---- */
void status(const char *msg);
void status_updated(void);	/* back to "Updated 10:42" */
void busy(int on);
void cmd_refresh(int force);
void cmd_menu(short x, short y);	/* the toolbar's menu */
void cmd_delete_selected(void);
enum { EV_OPEN, EV_DUP, EV_DEL };
int views_selected(void);
void views_event(int what);
void cmd_new_event(void);
void cmd_import(int cal);
void after_change(void);		/* events changed: redraw all */
#include "hebkey.h"		/* hebrew_kbd, set_hebrew_kbd, key_char, the badge: common/ui */
void settings_later(void);	/* save the settings in a few seconds (main.c) */
void mem_ran_out(void);		/* MEMKB= doubled for the next start (main.c) */
const char *mem_full_advice(void);	/* a "memory is full" alert's last lines */
void settings_flush(void);	/* now, if anything is waiting */
void closing_down(int quitting);	/* the last steps, on the info line */
void falcon_dsp_init(void);		/* dsp_ovl.c */
const char *falcon_dsp_state(void);
int calendars_read(void);
void falcon_dsp_ec_init(void);		/* dsp_ovl.c (TLS.OVL's DSP) */
const char *falcon_dsp_ec_state(void);
int  falcon_mode_set(int on);
extern short quit_now;
void set_logging(void);

#define K_ALT 0x08
#define KEY_SCAN(k)  (((unsigned short)(k)) >> 8)
#define KEY_ASCII(k) ((unsigned char)((k) & 0xff))

#endif
