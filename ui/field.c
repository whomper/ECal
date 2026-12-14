/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * field.c - dialogs drawn by ECal itself.
 *
 * GEM's own text fields show text left to right only, so a Hebrew title
 * would come out backwards. Here every text field keeps its text in
 * logical order and shows it through the bidi algorithm (bidi.c), with
 * the cursor where a reader expects it; F10 switches to the Israeli
 * keyboard as everywhere else in ECal and EMail. The rest is
 * ordinary: buttons, tick boxes, pop-up menus, a row of colours, a
 * notes box of several lines.
 */
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include "click.h"
#include "ui.h"
#include "bidi.h"
#include "util.h"
#include "clip.h"
#include "../src/plat.h"
#include "av.h"
#include <tos.h>
#include "people_ask.h"
#include "dialog.h"
#include "dlgbuild.h"
#include "tooltip.h"

static GRECT box;		/* the dialog on screen */
static short rh;		/* pixels per row */
static short pad;
static short depth;		/* dialogs open (one can open another: Custom repeat) */
void (*dlg_after)(void);	/* called when the last dialog closes (window frame) */

/* the 3D look (the guidelines, 5.6): where the AES draws its dialogs in
   3D, ECal's own look the same:
   the box on the AES's 3D background, exit buttons and pop-ups raised,
   fields and tick boxes white. It takes the AES's greys, so 16 colours
   or more; everywhere else the box stays white */
#define BG3D 8			/* LWHITE: the 3D background of TOS 4 and MagiC */
#define SHADE3D 9		/* LBLACK: a raised object's shadow */
static short bg;		/* the box's colour: 0, or BG3D */

static void look_3d(void)
{
	bg = dlg_3d_ok() && ncolors >= 16 ? BG3D : 0;
}

/* drawing on the box: the greys follow its colour (draw.c) */
static void on_box(int on)
{
	on_3d = on ? bg : 0;
}

/* an object raised in the 3D look: light at the top and left, the shadow
   at the bottom and right, inside its frame; pressed, the other way */
static void raised(const GRECT *r, int pressed)
{
	short x0 = r->x + 1, y0 = r->y + 1, x1 = r->x + r->w - 2, y1 = r->y + r->h - 2;
	short lt = pressed ? SHADE3D : 0, dk = pressed ? 0 : SHADE3D;
	line_col(x0, y0, x1 - 1, y0, lt);
	line_col(x0, y0, x0, y1 - 1, lt);
	line_col(x0, y1, x1, y1, dk);
	line_col(x1, y0, x1, y1, dk);
}

/* where the dialog may be drawn now: all of it on TOS; in a window (MiNT,
   MagiC: the guidelines, 3.5) only while it is in front or within the
   piece the AES asked for, else 0 and the AES is asked to have it drawn
   (common/ui/dialog.c) */
static GRECT clip_now;		/* the clip clip_box set: the AES's buttons draw within it too */

static int clip_box(const GRECT *in)
{
	GRECT c = *in;
	if (!rect_and(&c, &box) || !dlg_cut(&c.x, &c.y, &c.w, &c.h))
		return 0;
	clip_on(&c);
	clip_now = c;
	return 1;
}

/* an exit button is the AES's own G_BUTTON (the guidelines, 5.6; a
   tester's report, 27 Oct 2026), drawn by objc_draw with dlg_3d's flags, so
   that it looks as every other program's buttons do on that AES: flat
   on TOS 1 to 3, raised on TOS 4, MagiC and XaAES */
static void aes_button(const FIELD *f, const GRECT *r, int pressed)
{
	OBJECT t[2];
	memset(t, 0, sizeof(t));
	t[0].ob_next = -1;
	t[0].ob_head = t[0].ob_tail = 1;
	t[0].ob_type = G_IBOX;
	t[0].ob_width = scr_w;
	t[0].ob_height = scr_h;
	t[1].ob_head = t[1].ob_tail = -1;
	t[1].ob_type = G_BUTTON;
	t[1].ob_flags = SELECTABLE | EXIT | LASTOB | ((f->flags & FF_DEFAULT) ? DEFAULT : 0);
	t[1].ob_state = ((f->flags & FF_DISABLED) ? DISABLED : 0) | (pressed ? SELECTED : 0);
	t[1].ob_spec = (long)f->label;
	/* the AES draws an exit button's frame outside the object, 2 or 3
	   pixels (a default one's thicker, raised on TOS 4): the object inset
	   by that, so what is drawn keeps within its field's place and clear
	   of the fields above and below (the New Event dialog's Add and Remove
	   reached into Location and Calendar; a tester's report, 28 Oct 2026) */
	t[1].ob_x = r->x + 2;
	t[1].ob_y = r->y + 3;
	t[1].ob_width = r->w - 4;
	t[1].ob_height = r->h - 6;
	dlg_3d(t);
	objc_draw(t, 1, 0, clip_now.x, clip_now.y, clip_now.w, clip_now.h);
}

#define FX(f) (box.x + pad + (f)->x * cw)
#define FY(f) (box.y + pad + (f)->y * rh)

/* the dialog being run, for what depends on its section */
static DLG *cur_dlg;

/* A dialog over the screen (TOS) is drawn a part at a time: its box and
   title at once, its sections and fields in slices between event calls,
   so a key is answered while they come (the guidelines' Speed: a dialog
   opened within 150 ms; an ST took 400 ms to draw Settings whole).
   todo: the next part still to draw, -1 the sections, cur_dlg->n none */
static int frame_only;
static short todo, clear_y;	/* clear_y: the inside cleared down to here */
#define DRAW_SLICE_MS 60UL
#define CLEAR_BAND 96		/* lines of the inside cleared at a time (an ST: about 25 ms) */

static int shown_now(const FIELD *f)
{
	return !cur_dlg || !cur_dlg->npages || !f->page || f->page == cur_dlg->page;
}

static int focusable(const FIELD *f)
{
	if (!shown_now(f))
		return 0;
	if (f->type == FT_PEOPLE)
		return f->nitems > 0 && !(f->flags & FF_DISABLED);
	return (f->type == FT_TEXT || f->type == FT_PASS || f->type == FT_MULTI) && !(f->flags & FF_DISABLED);
}

/* a field typed into: there Esc empties, not cancels (the guidelines, 3.5) */
static int typed_field(const FIELD *f)
{
	return f && (f->type == FT_TEXT || f->type == FT_PASS || f->type == FT_MULTI);
}

static void field_rect(const FIELD *f, GRECT *r)
{
	r->x = FX(f) - 2;
	r->y = FY(f) - 2;
	r->w = f->w * cw + 4;
	r->h = (f->type == FT_MULTI || f->type == FT_PEOPLE ? f->h : 1) * ch + 4;
	if (f->type == FT_BUTTON || f->type == FT_POPUP || f->type == FT_CHOOSE) {
		r->y--;
		r->h += 2;
	}
}

/* the shown text of a password field */
static void shown(const FIELD *f, char *out, int size)
{
	int n = (int)strlen(f->buf), i;
	if (f->type != FT_PASS || (f->flags & FF_SHOWN)) {
		str_copy(out, f->buf, size);
		return;
	}
	if (n > size - 1)
		n = size - 1;
	for (i = 0; i < n; i++)
		out[i] = '*';
	out[n] = 0;
}

/* x offset (pixels from the field's left) of the cursor at logical
   index c of the visible text s[0..n) */
static short cursor_x(const char *s, short n, short c, short w, short rtl)
{
	char vis[BIDI_MAX];
	short pos[BIDI_MAX];
	unsigned char odd[BIDI_MAX];
	short xoff = rtl ? (w - n) * cw : 0;
	if (n <= 0)
		return rtl ? w * cw - 1 : 0;
	bidi_visual_map(s, n, rtl, vis, pos, odd);
	if (c < n)
		return xoff + (odd[c] ? (pos[c] + 1) * cw - 1 : pos[c] * cw);
	return xoff + (odd[n - 1] ? pos[n - 1] * cw : (pos[n - 1] + 1) * cw);
}

static short index_at(const char *s, short n, short px, short w, short rtl)
{
	char vis[BIDI_MAX];
	short pos[BIDI_MAX], i, vc;
	unsigned char odd[BIDI_MAX];
	short xoff = rtl ? (w - n) * cw : 0;
	if (n <= 0)
		return 0;
	bidi_visual_map(s, n, rtl, vis, pos, odd);
	vc = (px - xoff) / cw;
	if (px < xoff)
		return rtl ? n : 0;
	if (vc >= n)
		return rtl ? 0 : n;
	for (i = 0; i < n; i++)
		if (pos[i] == vc)
			return odd[i] ? i + (((px - xoff) % cw) < cw / 2 ? 1 : 0)
				      : i + (((px - xoff) % cw) >= cw / 2 ? 1 : 0);
	return n;
}

static short field_rtl(const FIELD *f, const char *s, short n)
{
	if (f->flags & FF_LTR)
		return 0;
	if (!n)
		return hebrew_kbd;
	return line_rtl(s, n);
}

/* the lines of a notes box */
static long multi_lines(const FIELD *f, long *br, long max)
{
	return wrap_text(f->buf, (long)strlen(f->buf), f->w, br, max);
}

static void draw_text_field(FIELD *f, int focus)
{
	GRECT r;
	char s[256];
	field_rect(f, &r);
	fill(&r, 0);
	/* one line, as the AES's fields (C24): the cursor shows the focus,
	   no second line round it */
	frame(&r, (f->flags & FF_DISABLED) ? grey_color() : 1);
	if (f->type == FT_MULTI) {
		long br[64], nl = multi_lines(f, br, 64), len = (long)strlen(f->buf), i, curl = 0;
		for (i = 0; i < nl; i++)
			if (br[i] <= f->cur)
				curl = i;
		if (curl < f->first)
			f->first = (short)curl;
		if (curl >= f->first + f->h)
			f->first = (short)(curl - f->h + 1);
		for (i = f->first; i < nl && i < f->first + f->h; i++) {
			long a = br[i], b = i + 1 < nl ? br[i + 1] : len, k;
			short rtl;
			while (b > a && (f->buf[b - 1] == '\n'))
				b--;
			k = b - a;
			if (k > f->w)
				k = f->w;
			rtl = field_rtl(f, f->buf + a, (short)k);
			text_at(FX(f), FY(f) + (short)(i - f->first) * ch, f->buf + a, k, f->w, rtl ? TX_RIGHT : TX_LTR);
			if (focus && i == curl) {
				short cx = cursor_x(f->buf + a, (short)k, (short)(f->cur - a > k ? k : f->cur - a), f->w, rtl);
				short y = FY(f) + (short)(i - f->first) * ch;
				line_col(FX(f) + cx, y, FX(f) + cx, y + ch - 1, 1);
			}
		}
		if (focus && !nl)
			line_col(FX(f) + (hebrew_kbd ? f->w * cw - 1 : 0), FY(f), FX(f) + (hebrew_kbd ? f->w * cw - 1 : 0), FY(f) + ch - 1, 1);
		return;
	}
	shown(f, s, sizeof(s));
	{
		short n = (short)strlen(s), vis, rtl;
		if (f->cur > n)
			f->cur = n;
		/* scroll so the cursor shows; it fits after the last
		   character, so a field typed full doesn't scroll */
		if (f->cur < f->first)
			f->first = f->cur;
		if (f->cur > f->first + f->w)
			f->first = f->cur - f->w;
		if (f->first > n)
			f->first = n;
		if (f->first < 0)
			f->first = 0;
		vis = n - f->first > f->w ? f->w : n - f->first;
		rtl = field_rtl(f, s + f->first, vis);
		if (vis > 0)
			text_at(FX(f), FY(f), s + f->first, vis, f->w,
				(rtl ? TX_RIGHT : TX_LTR) | ((f->flags & FF_DISABLED) ? TX_DIM : 0));
		if (focus) {
			short cx = cursor_x(s + f->first, vis, f->cur - f->first, f->w, rtl);
			line_col(FX(f) + cx, FY(f), FX(f) + cx, FY(f) + ch - 1, 1);
		}
	}
}

/* ---- the eye beside a password field, as in EMail: open while the
   password is hidden, crossed out while it is shown ---- */

static const char *const eye_art[16] = {
	"................",
	"................",
	"................",
	".....######.....",
	"...##......##...",
	"..#....##....#..",
	".#....####....#.",
	"#.....####.....#",
	".#....####....#.",
	"..#....##....#..",
	"...##......##...",
	".....######.....",
	"................",
	"................",
	"................",
	"................",
};

static void eye_rect(const FIELD *f, GRECT *r)
{
	r->x = FX(f) + (f->w + 1) * cw;
	r->y = FY(f) + (ch - (ch >= 16 ? 16 : 8)) / 2;
	r->w = 16;
	r->h = ch >= 16 ? 16 : 8;
}

static void draw_eye(const FIELD *f)
{
	static unsigned short bits[16];
	static const short colors[2] = { 1, 0 };
	short rows = ch >= 16 ? 16 : 8, r, c, pxy[8];
	MFDB src, dst;
	GRECT e;
	for (r = 0; r < rows; r++) {
		const char *a = eye_art[rows == 16 ? r : r * 2 + 1];
		unsigned short v = 0;
		for (c = 0; c < 16; c++)
			v = (unsigned short)((v << 1) | (a[c] == '#'));
		if (f->flags & FF_SHOWN)	/* a stroke from bottom left to top right */
			v |= (unsigned short)((0x8000 >> ((rows - 1 - r) * 16 / rows)) | (0x4000 >> ((rows - 1 - r) * 16 / rows)));
		bits[r] = v;
	}
	eye_rect(f, &e);
	memset(&src, 0, sizeof(src));
	memset(&dst, 0, sizeof(dst));
	src.fd_addr = st_ram(sizeof(bits));
	if (!src.fd_addr)
		return;
	memcpy(src.fd_addr, bits, sizeof(bits));
	src.fd_w = 16;
	src.fd_h = rows;
	src.fd_wdwidth = 1;
	src.fd_nplanes = 1;
	pxy[0] = 0;
	pxy[1] = 0;
	pxy[2] = 15;
	pxy[3] = rows - 1;
	pxy[4] = e.x;
	pxy[5] = e.y;
	pxy[6] = e.x + 15;
	pxy[7] = e.y + rows - 1;
	vrt_cpyfm(vdi_h, 1, pxy, &src, &dst, colors);
}

static int eye_hit(const FIELD *f, short mx, short my)
{
	GRECT e;
	if (f->type != FT_PASS)
		return 0;
	eye_rect(f, &e);
	e.x -= 2;
	e.y -= 2;
	e.w += 4;
	e.h += 4;
	return rect_hit(&e, mx, my);
}

/* ---- people: an event's invitees, one after the other ("Dana Levi,
   Sam Cohen, kim@x.org") on as many lines as the field is high, from
   the first shown (first); "+3 more" when they don't all fit, and a «
   before them when the first ones are scrolled away ---- */
static void set_focus(DLG *d, short i);

#define PMAX 48
typedef struct {
	GRECT r[PMAX];		/* each one shown: items[first + k] */
	short n;
	short more;		/* how many more after them */
	GRECT more_r, back_r;	/* "+3 more", and the « (w 0: none) */
} PLAY;

static void people_layout(const FIELD *f, PLAY *p)
{
	short x0 = FX(f), x = x0, line = 0, w = f->w * cw, i, last_y = FY(f) + (f->h - 1) * ch;
	short mw = 9 * cw;	/* "+99 more" */
	memset(p, 0, sizeof(*p));
	if (f->first > 0) {
		p->back_r.x = x;
		p->back_r.y = FY(f);
		p->back_r.w = 2 * cw;
		p->back_r.h = ch;
		x += 2 * cw;
	}
	for (i = f->first; i < f->nitems && p->n < PMAX; i++) {
		short cwid = (short)strlen(f->items[i]) * cw;
		GRECT *r = &p->r[p->n];
		if (cwid > w)
			cwid = w;
		if (x > x0 && x + cwid > x0 + w) {
			line++;
			x = x0;
		}
		if (line >= f->h)
			break;
		r->x = x;
		r->y = FY(f) + line * ch;
		r->w = cwid;
		r->h = ch;
		x += cwid + 2 * cw;	/* ", " */
		p->n++;
	}
	if (f->first + p->n < f->nitems) {
		/* room for "+3 more" at the end of the last line */
		while (p->n > 0) {
			GRECT *l = &p->r[p->n - 1];
			if (l->y < last_y || l->x + l->w + 2 * cw + mw <= x0 + w)
				break;
			p->n--;
		}
		p->more = f->nitems - f->first - p->n;
		if (p->n && p->r[p->n - 1].y == last_y)
			p->more_r.x = p->r[p->n - 1].x + p->r[p->n - 1].w + 2 * cw;
		else
			p->more_r.x = x0;
		p->more_r.y = last_y;
		p->more_r.w = mw;
		p->more_r.h = ch;
	}
}

/* what is at mx, my: a person (its index), -2 "+3 more", -3 the «, -1 nothing */
static short people_at(const FIELD *f, short mx, short my)
{
	PLAY p;
	short k;
	people_layout(f, &p);
	for (k = 0; k < p.n; k++)
		if (rect_hit(&p.r[k], mx, my))
			return f->first + k;
	if (p.more && rect_hit(&p.more_r, mx, my))
		return -2;
	if (p.back_r.w && rect_hit(&p.back_r, mx, my))
		return -3;
	return -1;
}

/* the chosen one scrolled into sight */
static void people_show(FIELD *f)
{
	PLAY p;
	if (f->first >= f->nitems)
		f->first = f->nitems ? f->nitems - 1 : 0;
	if (f->val < 0 || f->val >= f->nitems)
		return;
	if (f->val < f->first) {
		f->first = f->val;
		return;
	}
	people_layout(f, &p);
	if (f->val >= f->first + p.n)
		f->first = f->val;
}

static void draw_people(FIELD *f, int focus)
{
	PLAY p;
	GRECT r;
	short k, dis = (f->flags & FF_DISABLED) ? TX_DIM : 0;
	field_rect(f, &r);
	fill(&r, 0);
	frame(&r, dis ? grey_color() : 1);	/* (one line, C24: the keys' ring shows the focus, D25) */
	people_layout(f, &p);
	if (p.back_r.w)
		text_at(p.back_r.x, p.back_r.y, "\xAE", 1, 1, TX_LTR | dis);
	for (k = 0; k < p.n; k++) {
		const char *l = f->items[f->first + k];
		long n = (long)strlen(l);
		short sel = f->first + k == f->val;
		if (sel) {
			GRECT b = p.r[k];
			b.x -= 2;
			b.w += 4;
			fill(&b, 1);
		}
		text_at(p.r[k].x, p.r[k].y, l, n, p.r[k].w / cw,
			(line_rtl(l, n) ? TX_RIGHT : TX_LTR) | (sel ? TX_INVERSE : 0) | dis);
		if (k < p.n - 1 || p.more)
			text_at(p.r[k].x + p.r[k].w, p.r[k].y, ",", 1, 1, TX_LTR | dis);
	}
	if (p.more) {
		char t[16];
		snprintf(t, sizeof(t), "+%d more", p.more);
		text_at(p.more_r.x, p.more_r.y, t, (long)strlen(t), 9, TX_LTR | dis);
	}
}

/* a click in a people field: one chosen, or scrolled by "+3 more" or « */
static void people_click(DLG *d, short i, short mx, short my)
{
	FIELD *f = &d->f[i];
	short k = people_at(f, mx, my);
	if (k == -2) {
		PLAY p;
		people_layout(f, &p);
		f->first += p.n ? p.n : 1;
	} else if (k == -3) {
		f->first = 0;
	} else if (k >= 0) {
		f->val = k;
	}
	if (d->focus != i)
		set_focus(d, i);
	else
		dlg_redraw_field(d, i);
	if (d->changed)
		d->changed(d, i);
}

/* keys in a people field: left and right choose, Delete takes the
   chosen one away (removed()); 1 if taken */
static int people_key(DLG *d, short i, short key)
{
	FIELD *f = &d->f[i];
	short scan = KEY_SCAN(key);
	if (scan == 0x53 || scan == 0x0e) {
		if (f->val >= 0 && d->removed)
			d->removed(d, i);
		return 1;
	}
	if (scan == 0x4b || scan == 0x4d) {
		short v = f->val < 0 ? f->first : f->val + (scan == 0x4b ? -1 : 1);
		if (v >= 0 && v < f->nitems) {
			f->val = v;
			people_show(f);
			dlg_redraw_field(d, i);
			if (d->changed)
				d->changed(d, i);
		}
		return 1;
	}
	return 0;
}

/* ---- a tip for what the mouse points at in a people field (the
   address): common's tooltip.c, 0.7 s as every tip (D18; decided 10 Nov
   2026), its box taken away by dlg_tip_repaint ---- */
static int tips_on;		/* a dialog with tips is open (cur_dlg) */

static void draw_all_in(DLG *d, const GRECT *clip);

static int dlg_tip_text(short mx, short my, char *out, int size)
{
	DLG *d = cur_dlg;
	short i;
	if (!d)
		return 0;
	for (i = 0; i < d->n; i++) {
		FIELD *f = &d->f[i];
		GRECT r;
		short k;
		if (f->type != FT_PEOPLE || !f->tips || !shown_now(f))
			continue;
		field_rect(f, &r);
		if (!rect_hit(&r, mx, my))
			continue;
		k = people_at(f, mx, my);
		if (k >= 0 && f->tips[k] && *f->tips[k]) {
			str_copy(out, f->tips[k], size);
			return 1;
		}
	}
	return 0;
}

/* the tip's box gone while a dialog is open: the dialog drawn again
   where it was, and what the box covered outside it (the window under
   it, else the AES); 0 when no dialog of ours has tips open */
int dlg_tip_repaint(const GRECT *r)
{
	GRECT a = *r, p[4];
	short n = 0, i;
	if (!tips_on || !cur_dlg)
		return 0;
	if (rect_and(&a, &box))
		draw_all_in(cur_dlg, &a);
	/* above, below, left and right of the dialog */
	if (r->y < box.y) {
		p[n] = *r;
		p[n++].h = box.y - r->y;
	}
	if (r->y + r->h > box.y + box.h) {
		p[n] = *r;
		p[n].y = box.y + box.h;
		p[n++].h = r->y + r->h - (box.y + box.h);
	}
	a = *r;
	if (a.y < box.y) {
		a.h -= box.y - a.y;
		a.y = box.y;
	}
	if (a.y + a.h > box.y + box.h)
		a.h = box.y + box.h - a.y;
	if (a.h > 0 && a.x < box.x) {
		p[n] = a;
		p[n++].w = box.x - a.x;
	}
	if (a.h > 0 && a.x + a.w > box.x + box.w) {
		p[n] = a;
		p[n].x = box.x + box.w;
		p[n++].w = a.x + a.w - (box.x + box.w);
	}
	for (i = 0; i < n; i++)
		if (p[i].w > 0 && p[i].h > 0) {
			font_sys_pop();
			win_redraw(&p[i]);
			font_sys_push();
			form_dial(FMD_FINISH, p[i].x, p[i].y, p[i].w, p[i].h);	/* (the desktop's part) */
		}
	return 1;
}

static void draw_field_only(DLG *d, short i);
static void ring_rect(const FIELD *f, GRECT *r);
static short ring;	/* the keys' focus ring shown (D25): a key used since the last click */
static short key_again, ks_again;	/* a key the date picker closed on: the loop's next */

static void draw_field(DLG *d, short i)
{
	FIELD *f = &d->f[i];
	draw_field_only(d, i);
	if (ring && d->focus == i && !typed_field(f)) {
		GRECT r;
		ring_rect(f, &r);
		frame(&r, 1);		/* the focus (D25): a thin ring round it */
	}
}

static void draw_field_only(DLG *d, short i)
{
	FIELD *f = &d->f[i];
	GRECT r;
	short dis = (f->flags & FF_DISABLED) ? TX_DIM : 0;
	switch (f->type) {
	case FT_LABEL:
	case FT_HEAD:
		text_at(FX(f), FY(f), f->label, (long)strlen(f->label), f->w ? f->w : (short)strlen(f->label),
			(f->type == FT_HEAD ? TX_BOLD : 0) | (line_rtl(f->label, (long)strlen(f->label)) ? TX_RIGHT : TX_LTR) | dis);
		break;
	case FT_PEOPLE:
		draw_people(f, d->focus == i);
		break;
	case FT_TEXT:
	case FT_PASS:
	case FT_MULTI:
		draw_text_field(f, d->focus == i);
		if (f->type == FT_PASS)
			draw_eye(f);
		break;
	case FT_BUTTON:
		field_rect(f, &r);
		aes_button(f, &r, 0);
		break;
	case FT_CHECK: {
		/* the family's tick box (D23, C5): common's bitmaps (dlgbuild.c, EMail's 16 by 16, 8 rows on
		   small fonts), white inside, drawn by the VDI from ST RAM (draw.c) */
		MFDB src, dst;
		short pxy[8], colors[2], rows;
		unsigned short *bits = st_ram(32);
		GRECT in;
		db_tick_bits(ch);
		rows = db_tick_on.bi_hl;
		in.x = FX(f) + 2;
		in.y = FY(f) + (ch - rows) / 2 + (rows == 16 ? 2 : 1);
		in.w = 12;
		in.h = rows - (rows == 16 ? 4 : 2);
		fill(&in, 0);
		if (bits) {
			memcpy(bits, (f->val ? db_tick_on : db_tick_off).bi_pdata, rows * 2);
			memset(&src, 0, sizeof(src));
			memset(&dst, 0, sizeof(dst));
			src.fd_addr = bits;
			src.fd_w = 16;
			src.fd_h = rows;
			src.fd_wdwidth = 1;
			src.fd_nplanes = 1;
			pxy[0] = pxy[1] = 0;
			pxy[2] = 15;
			pxy[3] = rows - 1;
			pxy[4] = FX(f);
			pxy[5] = FY(f) + (ch - rows) / 2;
			pxy[6] = pxy[4] + 15;
			pxy[7] = pxy[5] + rows - 1;
			colors[0] = dis ? grey_color() : 1;
			colors[1] = 0;
			vrt_cpyfm(vdi_h, 2, pxy, &src, &dst, colors);	/* transparent: the ground stays round it */
		}
		text_at(FX(f) + 3 * cw, FY(f), f->label, (long)strlen(f->label), f->w - 3, TX_LTR | dis);
		break;
	}
	case FT_CHOOSE:
	case FT_POPUP: {
		const char *l = f->type == FT_CHOOSE ? (f->label ? f->label : "") :
				f->val >= 0 && f->val < f->nitems ? f->items[f->val] : "";
		field_rect(f, &r);
		fill(&r, bg);
		frame(&r, dis ? grey_color() : 1);
		if (bg)
			raised(&r, 0);	/* raised, as the AES's pop-ups; flat a framed box (5.7, C24) */
		while (*l == ' ')
			l++;
		/* (the text a cell in: on a byte where the box is, the
		   guidelines' Speed, and their 8-pixel margin) */
		if (f->type == FT_CHOOSE) {
			/* the choice and "...": a dialog opens, not a menu (5.7) */
			char t[64];
			snprintf(t, sizeof(t), "%.*s...", f->w - 5 > 0 ? f->w - 5 : 0, l);
			text_at(FX(f) + cw, FY(f), t, (long)strlen(t), f->w - 2, TX_LTR | dis);
			break;
		}
		text_at(FX(f) + cw, FY(f), l, (long)strlen(l), f->w - 2,
			(line_rtl(l, (long)strlen(l)) ? 0 : TX_LTR) | dis);
		text_at(FX(f) + (f->w - 1) * cw, FY(f), "\x02", 1, 1, TX_LTR | dis);
		break;
	}
	case FT_COLOR: {
		short k;
		for (k = 0; k < NCOLORS; k++) {
			GRECT b;
			PEN p;
			pen_color(k, &p);
			b.x = FX(f) + k * 3 * cw;
			b.y = FY(f) - 1;
			b.w = 2 * cw;
			b.h = ch + 2;
			fill(&b, bg);
			b.x += 2;
			b.y += 2;
			b.w -= 4;
			b.h -= 4;
			if (ncolors >= 16)
				fill(&b, p.color);
			else
				fill_pat(&b, p.color, p.interior, p.style == 2 ? 4 : p.style);
			b.x -= 2;
			b.y -= 2;
			b.w += 4;
			b.h += 4;
			frame(&b, f->val == k ? 1 : bg);
			if (f->val == k) {
				b.x--;
				b.y--;
				b.w += 2;
				b.h += 2;
				frame(&b, 1);
			}
		}
		break;
	}
	}
}

/* ---- sections ---- */

static void draw_all(DLG *d);

static void section_rect(DLG *d, short k, GRECT *r)
{
	r->x = box.x + 5;
	r->y = box.y + pad + (1 + 2 * k) * rh - 3;
	r->w = d->side * cw + pad - 6;
	r->h = ch + 6;
}

static short section_at(DLG *d, short mx, short my)
{
	short k;
	for (k = 0; k < d->npages; k++) {
		GRECT r;
		section_rect(d, k, &r);
		r.y -= rh / 2;		/* the space between the names counts too */
		r.h += rh;
		if (rect_hit(&r, mx, my))
			return k + 1;
	}
	return 0;
}

/* one entry of the list of sections (k from 0), as d->page says */
static void draw_section(DLG *d, short k)
{
	GRECT r;
	const char *s;
	if (k < 0 || k >= d->npages)
		return;
	s = d->pages[k];
	section_rect(d, k, &r);
	graf_mouse(M_OFF, 0);
	if (clip_box(&r)) {
		fill(&r, k + 1 == d->page ? 1 : bg);
		text_at(box.x + pad, r.y + 3, s, (long)strlen(s), d->side, TX_LTR | (k + 1 == d->page ? TX_INVERSE : 0));
	}
	clip_off();
	graf_mouse(M_ON, 0);
}

/* the list of sections, the line beside it, and the chosen one's name
   over a rule */
static void draw_sections(DLG *d)
{
	short k, lx = box.x + pad + d->side * cw + cw / 2;
	short hx = box.x + pad + (d->side + 2) * cw, hy = box.y + pad + rh;
	for (k = 0; k < d->npages; k++) {
		GRECT r;
		const char *s = d->pages[k];
		section_rect(d, k, &r);
		fill(&r, k + 1 == d->page ? 1 : bg);
		text_at(box.x + pad, r.y + 3, s, (long)strlen(s), d->side, TX_LTR | (k + 1 == d->page ? TX_INVERSE : 0));
	}
	line_col(lx, box.y + ch + 6, lx, box.y + box.h - 4, 1);
	if (d->page >= 1 && d->page <= d->npages) {
		const char *s = d->pages[d->page - 1];
		text_at(hx, hy, s, (long)strlen(s), d->w - d->side - 2, TX_LTR | TX_BOLD);
		line_col(hx, hy + ch + 3, box.x + box.w - pad, hy + ch + 3, 1);
	}
}

static void set_page(DLG *d, short p)
{
	short i;
	d->page = p;
	d->focus = -1;
	for (i = 0; i < d->n; i++)
		if (focusable(&d->f[i])) {
			d->focus = i;
			break;
		}
	draw_all(d);
}

static void draw_all(DLG *d)
{
	draw_all_in(d, &box);
}

/* the dialog, or the part of it in clip */
static void draw_all_in(DLG *d, const GRECT *clip)
{
	GRECT t;
	short i;
	char title[80];
	if (!clip_box(clip))
		return;
	graf_mouse(M_OFF, 0);
	on_box(1);
	/* (only the frame at first: the inside is cleared a band at a time
	   with the rest, draw_some) */
	if (!frame_only) {
		if (bg) {
			fill(&box, bg);
		} else {
			GRECT c = box;
			if (rect_and(&c, &clip_now))
				win_clear(&c);
		}
	}
	frame(&box, 1);		/* one frame, as the AES's (D22, C4: the double frame went) */
	{
		/* the two rows inside it in the ground, as the inner frame
		   was, so drawing in slices leaves nothing of what was under */
		GRECT in = box;
		short k;
		for (k = 1; k <= 2; k++) {
			in.x++;
			in.y++;
			in.w -= 2;
			in.h -= 2;
			frame(&in, bg ? bg : 0);
		}
	}
	t.x = box.x + 3;
	t.y = box.y + 3;
	t.w = box.w - 6;
	t.h = ch + 2;
	if (dlg_in_window()) {
		/* the window's title bar names it */
		hebrew_badge_right(vdi_h, t.x, t.y, t.w, t.h, 1);	/* the Hebrew keyboard's, while on */
	} else {
		short cols = (short)((t.w - cw) / cw), n;
		fill(&t, 1);
		snprintf(title, sizeof(title), "%s", d->title ? d->title : "");
		n = (short)strlen(title);
		/* the family's band (D22, C4): white on black, the text at the
		   left after one space, not bold (te_color 0x1071's look) */
		text_at(t.x + cw, t.y + 1, title, n, cols,
			TX_INVERSE | (line_rtl(title, n) ? TX_RIGHT : TX_LTR));
		hebrew_badge_right(vdi_h, t.x, t.y, t.w, t.h, 0);	/* white on the band */
	}
	if (frame_only) {
		/* the rest in slices (draw_some): the inside below the title
		   cleared, the sections, the fields */
		clear_y = t.y + t.h;
		todo = d->npages ? -1 : 0;
	} else {
		if (d->npages)
			draw_sections(d);
		for (i = 0; i < d->n; i++)
			if (shown_now(&d->f[i]))
				draw_field(d, i);
		if (d == cur_dlg) {
			todo = d->n;
			clear_y = box.y + box.h;
		}
	}
	on_box(0);
	graf_mouse(M_ON, 0);
}

/* the dialog's next parts, for about ms */
static void draw_some(DLG *d, unsigned long ms)
{
	unsigned long t0 = pf_ms();
	short bottom = box.y + box.h - 3;
	if (todo >= d->n || !clip_box(&box))
		return;
	graf_mouse(M_OFF, 0);
	on_box(1);
	while (clear_y < bottom && pf_ms() - t0 < ms) {
		/* the inside, within the frame's two rows, a band at a time */
		GRECT c;
		c.x = box.x + 3;
		c.y = clear_y;
		c.w = box.w - 6;
		c.h = bottom - clear_y < CLEAR_BAND ? bottom - clear_y : CLEAR_BAND;
		if (bg)
			fill(&c, bg);
		else
			win_clear(&c);
		clear_y += c.h;
	}
	if (clear_y < bottom || (todo < 0 && pf_ms() != t0)) {
		/* (the sections, dearer than a field, begin a slice of their own) */
		on_box(0);
		graf_mouse(M_ON, 0);
		return;
	}
	if (todo < 0) {
		draw_sections(d);
		todo = 0;
	}
	while (todo < d->n && pf_ms() - t0 < ms) {
		if (shown_now(&d->f[todo]))
			draw_field(d, todo);
		todo++;
	}
	on_box(0);
	graf_mouse(M_ON, 0);
}

void dlg_redraw_field(DLG *d, short i)
{
	GRECT r;
	FIELD *f = &d->f[i];
	if (!clip_box(&box))
		return;
	graf_mouse(M_OFF, 0);
	field_rect(f, &r);
	if (f->type == FT_LABEL || f->type == FT_HEAD || f->type == FT_CHECK || f->type == FT_COLOR) {
		r.x = FX(f) - 2;
		r.w = (f->type == FT_COLOR ? NCOLORS * 3 : f->w ? f->w : (short)strlen(f->label)) * cw + 6;
		r.y = FY(f) - 3;
		r.h = ch + 6;
		rect_and(&r, &box);
		fill(&r, bg);
	} else {
		r.x -= 2;
		r.y -= 2;
		r.w += 5;
		r.h += 5;
		fill(&r, bg);
	}
	on_box(1);
	draw_field(d, i);
	on_box(0);
	graf_mouse(M_ON, 0);
}

/* the keyboard reaches every control (D25, 5.10): Tab and Shift+Tab go
   through the text fields, ticks, pop-ups, buttons and colours; Space
   acts on the one with the focus. A thin ring shows that one, from the
   first such key until the next click */
static int reach(const FIELD *f)
{
	if (focusable(f))
		return 1;
	return shown_now(f) && !(f->flags & FF_DISABLED) &&
	       (f->type == FT_CHECK || f->type == FT_POPUP || f->type == FT_BUTTON || f->type == FT_CHOOSE ||
		f->type == FT_COLOR);
}

/* the ring's place: inside what dlg_redraw_field clears round the field */
static void ring_rect(const FIELD *f, GRECT *r)
{
	if (f->type == FT_CHECK || f->type == FT_COLOR) {
		r->x = FX(f) - 2;
		r->y = FY(f) - 2;
		r->w = (f->type == FT_COLOR ? NCOLORS * 3 - 1 : f->w ? f->w : (short)strlen(f->label)) * cw + 4;
		r->h = ch + 4;
		return;
	}
	field_rect(f, r);
	r->x--;
	r->y--;
	r->w += 2;
	r->h += 2;
}

static void open_popup(DLG *d, short i)
{
	FIELD *f = &d->f[i];
	GRECT r;
	short k, j;
	char tick[16][64];
	const char *lab[16];
	field_rect(f, &r);
	/* popup_over (D27, C8): the ticked row over the button; its labels
	   are the words, the ticked one "\x08" and the words (popup.h's new
	   contract). It draws over the dialog and saves nothing: redraw after */
	for (j = 0; j < f->nitems && j < 16; j++) {
		const char *w = f->items[j];
		while (*w == ' ')
			w++;
		lab[j] = w;
		if (j == f->val) {
			tick[j][0] = '\x08';
			str_copy(tick[j] + 1, w, sizeof(tick[j]) - 1);
			lab[j] = tick[j];
		}
	}
	k = popup_over(r.x, r.y, lab, j, f->val);
	draw_all(d);
	if (k >= 0 && k != f->val) {
		f->val = k;
		dlg_redraw_field(d, i);
		if (d->changed)
			d->changed(d, i);
	}
}

/* the next control the keys reach, from `from` (-1: none yet) */
static short next_reach(DLG *d, short from, short dir)
{
	short i = from, k;
	for (k = 0; k < d->n; k++) {
		i += dir;
		if (i < 0)
			i = d->n - 1;
		if (i >= d->n)
			i = 0;
		if (reach(&d->f[i]))
			return i;
	}
	return from;
}

static short next_focus(DLG *d, short from, short dir)
{
	short i = from, k;
	for (k = 0; k < d->n; k++) {
		i += dir;
		if (i < 0)
			i = d->n - 1;
		if (i >= d->n)
			i = 0;
		if (focusable(&d->f[i]))
			return i;
	}
	return from;
}

static void set_focus(DLG *d, short i)
{
	short old = d->focus;
	d->focus = i;
	if (old >= 0 && old != i)
		dlg_redraw_field(d, old);
	/* a date left: the dialog sees it (the event's end follows its start) */
	if (old >= 0 && old != i && (d->f[old].flags & FF_DATE) && d->changed)
		d->changed(d, old);
	if (i >= 0)
		dlg_redraw_field(d, i);
}

static void press_effect(DLG *d, short i)
{
	GRECT r;
	field_rect(&d->f[i], &r);
	if (!clip_box(&box))
		return;
	graf_mouse(M_OFF, 0);
	if (d->f[i].type == FT_BUTTON) {	/* the AES's button, selected and back */
		aes_button(&d->f[i], &r, 1);
		evnt_timer_(90);
		aes_button(&d->f[i], &r, 0);
		graf_mouse(M_ON, 0);
		return;
	}
	if (bg) {		/* pressed in, then out again */
		raised(&r, 1);
		evnt_timer_(90);
		raised(&r, 0);
		graf_mouse(M_ON, 0);
		return;
	}
	set_wrmode(3);
	fill(&r, 1);
	evnt_timer_(90);
	fill(&r, 1);
	set_wrmode(1);
	graf_mouse(M_ON, 0);
}

/* a tick's box, inside its frame: what a press shows inverted */
static void tick_rect(const FIELD *f, GRECT *r)
{
	short rows;
	db_tick_bits(ch);
	rows = db_tick_on.bi_hl;
	r->x = FX(f) + 2;
	r->y = FY(f) + (ch - rows) / 2 + (rows == 16 ? 2 : 1);
	r->w = 12;
	r->h = rows - (rows == 16 ? 4 : 2);
}

/* a button, a tick or a pop-up clicked: pressed while held over it, its
   work on the release over it, nothing elsewhere (C7, 5.8; buttons were
   the press, a 90 ms flash; ticks and pop-ups the press until 2.66,
   decided 10 Dec 2026). A tick's box shows the press, its whole row takes
   the release. 1 when it was let go over it */
static int press_hold(DLG *d, short i)
{
	GRECT r, dr;
	short mx, my, mb, ks, in = 1, now;
	int tick = d->f[i].type == FT_CHECK, flat = tick || !bg;
	field_rect(&d->f[i], &r);
	dr = r;
	if (tick)
		tick_rect(&d->f[i], &dr);
	if (!clip_box(&box))
		return 0;
	for (;;) {
		graf_mouse(M_OFF, 0);
		if (d->f[i].type == FT_BUTTON)
			aes_button(&d->f[i], &dr, in);
		else if (!flat)
			raised(&dr, in);
		else if (in) {
			set_wrmode(3);
			fill(&dr, 1);
			set_wrmode(1);
		}
		graf_mouse(M_ON, 0);
		do {
			evnt_timer_(10);
			graf_mkstate(&mx, &my, &mb, &ks);
			now = rect_hit(&r, mx, my);
		} while ((mb & 1) && now == in);
		if (d->f[i].type != FT_BUTTON && flat && in) {
			graf_mouse(M_OFF, 0);	/* (the inverse taken back) */
			set_wrmode(3);
			fill(&dr, 1);
			set_wrmode(1);
			graf_mouse(M_ON, 0);
		}
		if (!(mb & 1))
			break;
		in = now;
	}
	if (in) {
		graf_mouse(M_OFF, 0);
		if (d->f[i].type == FT_BUTTON)
			aes_button(&d->f[i], &dr, 0);
		else if (!flat)
			raised(&dr, 0);
		graf_mouse(M_ON, 0);
	}
	return in;
}

/* ^C ^X ^V (common/ui/clip.c). With nothing selected, the field, and in a
   field of several lines the line the cursor is in; nothing is copied out
   of a password. A paste goes in as far as the field takes it, its first
   line only unless the field has more */
static int clip_field(DLG *d, FIELD *f, int what)
{
	char t[1200], *p;
	short n = (short)strlen(f->buf), s = 0, e = n;
	if (f->type == FT_MULTI) {
		for (s = f->cur; s > 0 && f->buf[s - 1] != '\n'; s--)
			;
		for (e = f->cur; e < n && f->buf[e] != '\n'; e++)
			;
	}
	if (what == CLIP_PASTE) {
		clip_get(t, sizeof(t));
		if (f->type != FT_MULTI)
			clip_line(t);
		for (p = t; *p && n < f->max - 1; p++) {
			unsigned char a = *p == '\t' ? ' ' : (unsigned char)*p;
			if ((a < 32 && a != '\n') || ((f->flags & FF_DIGITS) && (a < '0' || a > '9')) ||
			    (f->type == FT_PASS && a >= 0x80))
				continue;
			memmove(f->buf + f->cur + 1, f->buf + f->cur, n - f->cur + 1);
			f->buf[f->cur++] = (char)a;
			n++;
		}
	} else {
		if (f->type == FT_PASS || !clip_put(f->buf + s, e - s) || what != CLIP_CUT)
			return 1;
		if (f->type == FT_MULTI && e < n)
			e++;			/* the line goes with its end */
		memmove(f->buf + s, f->buf + e, n - e + 1);
		f->cur = s;
		f->first = 0;
	}
	dlg_redraw_field(d, (short)(f - d->f));
	return 1;
}

/* typing into a text field; 1 if the key was taken */
static int edit_key(DLG *d, FIELD *f, short kstate, short key)
{
	short scan = KEY_SCAN(key), n = (short)strlen(f->buf);
	unsigned char a = key_char(kstate, key);
	short rtl = field_rtl(f, f->buf, n);
	if (key_ctrl(kstate, key) && clip_key(key))
		return clip_field(d, f, clip_key(key));
	switch (scan) {
	case 0x0e:		/* Backspace */
		if (f->cur > 0) {
			memmove(f->buf + f->cur - 1, f->buf + f->cur, n - f->cur + 1);
			f->cur--;
		}
		break;
	case 0x53:		/* Delete */
		if (f->cur < n)
			memmove(f->buf + f->cur, f->buf + f->cur + 1, n - f->cur);
		break;
	case 0x4b:		/* left: on screen, so backwards in Hebrew */
	case 0x4d:
		if (kstate & (K_LSHIFT | K_RSHIFT))	/* with Shift: to that end */
			f->cur = (scan == 0x4b) != (rtl != 0) ? 0 : n;
		else if ((scan == 0x4b) != (rtl != 0)) {
			if (f->cur > 0)
				f->cur--;
		} else if (f->cur < n) {
			f->cur++;
		}
		break;
	case 0x47:		/* Clr/Home: start, with Shift the end */
		f->cur = (kstate & (K_LSHIFT | K_RSHIFT)) ? n : 0;
		break;
	case 0x48:
	case 0x50:
		if (f->type == FT_MULTI) {
			long br[64], nl = multi_lines(f, br, 64), i, line = 0;
			for (i = 0; i < nl; i++)
				if (br[i] <= f->cur)
					line = i;
			if (scan == 0x48 && line > 0)
				f->cur = (short)(br[line - 1] + (f->cur - br[line] < br[line] - br[line - 1] ? f->cur - br[line] : br[line] - br[line - 1] - 1));
			else if (scan == 0x50 && line + 1 < nl) {
				long next_end = line + 2 < nl ? br[line + 2] - 1 : n;
				f->cur = (short)(br[line + 1] + (f->cur - br[line]));
				if (f->cur > next_end)
					f->cur = (short)next_end;
			} else
				return 0;
			break;
		}
		return 0;
	case 0x1c:
	case 0x72:
		if (f->type != FT_MULTI || key_ctrl(kstate, key))
			return 0;
		a = '\n';
		/* fall through */
	default:
		if (a < 32 && a != '\n')
			return 0;
		if ((f->flags & FF_DIGITS) && (a < '0' || a > '9'))
			return 1;	/* a number field: taken, and ignored */
		if (n >= f->max - 1)
			return 1;	/* full */
		if (f->type == FT_PASS && a >= 0x80)
			return 1;
		memmove(f->buf + f->cur + 1, f->buf + f->cur, n - f->cur + 1);
		f->buf[f->cur++] = (char)a;
	}
	dlg_redraw_field(d, (short)(f - d->f));
	return 1;
}

static int click_field(DLG *d, short i, short mx, short my)
{
	FIELD *f = &d->f[i];
	if (f->type == FT_MULTI) {
		long br[64], nl = multi_lines(f, br, 64), line = f->first + (my - FY(f)) / ch;
		long len = (long)strlen(f->buf), a, b;
		if (line >= nl)
			line = nl - 1;
		if (line < 0) {
			f->cur = (short)len;
		} else {
			a = br[line];
			b = line + 1 < nl ? br[line + 1] : len;
			while (b > a && f->buf[b - 1] == '\n')
				b--;
			if (b - a > f->w)
				b = a + f->w;
			f->cur = (short)(a + index_at(f->buf + a, (short)(b - a), mx - FX(f), f->w,
						      field_rtl(f, f->buf + a, (short)(b - a))));
		}
	} else {
		char s[256];
		short n, vis;
		shown(f, s, sizeof(s));
		n = (short)strlen(s);
		vis = n - f->first > f->w ? f->w : n - f->first;
		f->cur = f->first + index_at(s + f->first, vis, mx - FX(f), f->w, field_rtl(f, s + f->first, vis));
	}
	set_focus(d, i);
	return 1;
}

static short field_at(DLG *d, short mx, short my)
{
	short i;
	for (i = d->n - 1; i >= 0; i--) {
		FIELD *f = &d->f[i];
		GRECT r;
		if (f->type == FT_LABEL || f->type == FT_HEAD || !shown_now(f))
			continue;
		if (eye_hit(f, mx, my))
			return i;
		field_rect(f, &r);
		if (f->type == FT_CHECK) {
			r.w = ((short)strlen(f->label) + 3) * cw + 4;
		} else if (f->type == FT_COLOR) {
			r.w = NCOLORS * 3 * cw;
		}
		if (rect_hit(&r, mx, my))
			return i;
	}
	return -1;
}

static short find_flag(DLG *d, short flag)
{
	short i;
	for (i = 0; i < d->n; i++)
		if (d->f[i].type == FT_BUTTON && (d->f[i].flags & flag) && !(d->f[i].flags & FF_DISABLED) &&
		    shown_now(&d->f[i]))
			return i;
	return -1;
}

void dlg_redraw(DLG *d)
{
	draw_all(d);
}

/* Messages while a dialog holds the screen (the guidelines, 4.1): a
   PEOPLE answer from EContact is taken at once, the rest kept and sent
   back to us when the last dialog closes, for the main loop */
static short kept_msg[8][8];
static int nkept;
extern short ap_id;

static void dlg_message(const short *m)
{
	if (av_modal_message(m))
		return;
	if (nkept < 8)
		memcpy(kept_msg[nkept++], m, sizeof(kept_msg[0]));
}

static void dlg_resend(void)
{
	int i;
	for (i = 0; i < nkept; i++)
		appl_write(ap_id, 16, kept_msg[i]);
	nkept = 0;
}

/* after the file selector over dialog d: the window under where it was
   drawn again now (in its own font), then the dialog over it, rather
   than the selector's picture left beside the dialog until it closes */
void dlg_after_selector(DLG *d)
{
	short m[8];
	AEVENT e;
	for (;;) {
		dlg_evnt(MU_MESAG | MU_TIMER, 0, 0, 0, 50, m, &e);
		if (!(e.which & MU_MESAG))
			break;
		if (m[0] == WM_REDRAW) {
			font_sys_pop();
			win_message(m);
			font_sys_push();
		} else {
			dlg_message(m);
		}
	}
	dlg_redraw(d);
}

void dlg_names_came(void)
{
	if (cur_dlg && cur_dlg->names)
		cur_dlg->names(cur_dlg);
}

/* a piece of the dialog drawn again when the AES asks (in a window) */
static void area_draw(short x, short y, short w, short h)
{
	GRECT c;
	c.x = x;
	c.y = y;
	c.w = w;
	c.h = h;
	if (cur_dlg)
		draw_all_in(cur_dlg, &c);
}

/* where the dialog is now: in a window it may have been moved */
static void box_now(void)
{
	dlg_area(&box.x, &box.y, &box.w, &box.h);
}

/* a box of ours opened: on MiNT and MagiC a window of the AES's (the
   guidelines, 3.5; common/ui/dialog.c); on TOS and EmuTOS over the screen
   as ECal always drew it, the AES told of 2 pixels more, which TOS
   1.04's redraw of the window under it needs. 1: close it with
   dlg_close */
static short boxes;		/* boxes over the screen open now */
static int under;		/* the screen under the first kept (win_save_under) */

static int open_box(GRECT *b, const char *name, void (*draw)(short x, short y, short w, short h))
{
	if (dlg_windowed()) {
		dlg_name(name);
		dlg_open_area(draw, &b->x, &b->y, &b->w, &b->h);
		return 1;
	}
	wind_update(BEG_UPDATE);
	wind_update(3);		/* BEG_MCTRL: the dialog owns the mouse */
	if (boxes++ == 0) {
		GRECT u = *b;
		u.w += 2;
		u.h += 2;
		under = win_save_under(&u);
	}
	/* START only with its FINISH (close_box's, where the screen isn't put
	   back): MyAES keeps the area its caller's until then (the hub, 14 Dec
	   2026; common 2bfdd980) */
	if (!(boxes == 1 && under))
		form_dial(FMD_START, b->x, b->y, b->w + 2, b->h + 2);
	draw(b->x, b->y, b->w, b->h);
	return 0;
}

/* 1 when the screen under it was put back as it was: no window, nor
   anything else, to draw again */
static int close_box(const GRECT *b, int via_dlg)
{
	int back = 0;
	if (via_dlg) {
		dlg_close();
		return 0;
	}
	if (--boxes == 0 && under) {
		GRECT u = *b;
		u.w += 2;
		u.h += 2;
		back = win_restore_under(&u);
		under = 0;
	}
	if (!back)
		form_dial(FMD_FINISH, b->x, b->y, b->w + 2, b->h + 2);
	wind_update(2);
	wind_update(END_UPDATE);
	return back;
}

/* a click in a date field: the month under it (FF_DATE, datepick.c) */
static void open_date(DLG *d, short i)
{
	FIELD *f = &d->f[i];
	GRECT r;
	long day;
	short ks = 0, key = 0, mx, my, mb, k;
	int res;
	field_rect(f, &r);
	if (!parse_date(f->buf, &day))
		day = ct_days(now_view());
	do
		graf_mkstate(&mx, &my, &mb, &k);
	while (mb & 3);
	res = date_pick(r.x - 2, r.y + r.h + 2, r.y - 2, &day, ct_days(now_view()), opt.weekstart, &ks, &key);
	if (res & 4)
		draw_all(d);
	if ((res & 3) == 1) {
		fmt_date(day, f->buf, f->max);
		f->cur = (short)strlen(f->buf);
		f->first = 0;
		dlg_redraw_field(d, i);
		if (d->changed)
			d->changed(d, i);
	} else if ((res & 3) == 2) {
		key_again = key;
		ks_again = ks;
	}
}

/* a click in a field with a list (FF_LIST): the dialog's rows under it, as
   the month opens under a date (the event's end times, decided 26 Nov 2026) */
static void open_list(DLG *d, short i)
{
	FIELD *f = &d->f[i];
	GRECT r;
	short mx, my, mb, k;
	f->val = -1;
	f->nitems = 0;
	d->changed(d, i);
	if (f->nitems <= 0)
		return;
	field_rect(f, &r);
	do
		graf_mkstate(&mx, &my, &mb, &k);
	while (mb & 3);
	k = popup_m_alt(r.x - 2, r.y + r.h + 2, r.y - 2, f->items, f->nitems);
	if (!popup_put_back)
		draw_all(d);
	if (k >= 0) {
		f->val = k;
		d->changed(d, i);
		f->cur = (short)strlen(f->buf);
		f->first = 0;
		dlg_redraw_field(d, i);
	}
}

short dlg_run(DLG *d)
{
	short result = -2, i, mx, my, mb, ks, m[8], tips = 0, hx = -1, hy = -1, via;
	AEVENT e;
	GRECT outer = box;		/* the dialog under this one, if any */
	short outer_rh = rh, outer_pad = pad, outer_todo = todo, outer_clear = clear_y;
	DLG *outer_dlg = cur_dlg;
	font_sys_push();
	look_3d();
	cur_dlg = d;
	todo = d->n;		/* (frame_only draws its box: the rest after) */
	clear_y = 32767;
	if (d->npages && (d->page < 1 || d->page > d->npages))
		d->page = 1;
	pad = cw + 2;
	rh = ch + ch * 3 / 8;	/* the family's row with a framed field: a cell and 3/8 of one (C24; 22 pixels a
				   row on a 16-pixel font as before, 11 on an 8-pixel one, was 14) */
	/* a dialog taller than the desktop (the event's on a monochrome ST,
	   400 lines) has its rows closer, so that its buttons show */
	if (d->h * rh + 2 * pad > desk_h && d->h > 0) {
		rh = (desk_h - 2 * pad) / d->h;
		if (rh < ch + 2)
			rh = ch + 2;
	}
	box.w = d->w * cw + 2 * pad;
	box.h = d->h * rh + 2 * pad;
	if (box.w > desk_w)
		box.w = desk_w;
	if (box.h > desk_h)
		box.h = desk_h;
	box.x = desk_x + (desk_w - box.w) / 2;
	box.y = desk_y + (desk_h - box.h) / 2;
	/* its text on a byte: TOS draws text off one several times slower
	   (the guidelines, Speed; Settings on an ST 390 ms drawn, 17 of its
	   20 texts off a byte) */
	if (cw == 8) {
		short x = (short)(((box.x + pad + 4) & ~7) - pad);
		if (x + box.w > desk_x + desk_w)
			x -= 8;
		if (x >= desk_x)
			box.x = x;
	}
	/* the title bar takes the first row */
	for (i = 0; i < d->n; i++) {
		d->f[i].cur = d->f[i].buf ? (short)strlen(d->f[i].buf) : 0;
		d->f[i].first = 0;
		if (d->f[i].type == FT_MULTI)
			d->f[i].cur = 0;
	}
	if (d->focus < 0 || d->focus >= d->n || !focusable(&d->f[d->focus]))
		d->focus = next_focus(d, -1, 1);
	if (d->focus >= 0 && !focusable(&d->f[d->focus]))
		d->focus = -1;
	depth++;
	/* over the screen on TOS, drawn at once; a window of the AES's on
	   MiNT and MagiC (the guidelines, 3.5) */
#ifdef AES_PROFILE
	{
		extern long prof_texts, prof_texts_off;
		long tx0 = prof_texts, to0 = prof_texts_off;
		unsigned long t0 = pf_ms();
		char b[100];
		frame_only = !dlg_windowed();
		via = open_box(&box, d->title, area_draw);
		frame_only = 0;
		snprintf(b, sizeof(b), "DLGMS %s at %d: drawn %lu ms (%ld texts, %ld off a byte, %d fields)\n",
			 d->title ? d->title : "", box.x, pf_ms() - t0, prof_texts - tx0, prof_texts_off - to0, d->n);
		nf_debug(b);
	}
#else
	frame_only = !dlg_windowed();
	via = open_box(&box, d->title, area_draw);
	frame_only = 0;
#endif
	graf_mouse(ARROW, 0);
	/* a people field: what the mouse rests on tells its address */
	for (i = 0; i < d->n; i++)
		if (d->f[i].type == FT_PEOPLE && d->f[i].tips)
			tips = 1;
	if (tips)
		graf_mkstate(&hx, &hy, &mb, &ks);
	tips_on = tips;
	ring = 0;
	while (result == -2) {
		if (key_again) {
			e.which = MU_KEYBD;
			e.kreturn = key_again;
			e.kstate = ks_again;
			key_again = 0;
		} else if (tips) {
			evnt_set_m1(1, hx, hy, 1, 1);
			dlg_evnt(MU_KEYBD | MU_BUTTON | MU_M1 | MU_MESAG | MU_TIMER, 0x101, 3, 0,
				 todo < d->n ? 0 : tip_wait(1000), m, &e);
			box_now();
			if (e.which & MU_M1) {
				hx = e.mx;
				hy = e.my;
			}
			tip_tick(e.which, hx, hy, dlg_tip_text);
		} else {
			dlg_evnt(MU_KEYBD | MU_BUTTON | MU_MESAG | MU_TIMER, 0x101, 3, 0, todo < d->n ? 0 : 200, m, &e);
			box_now();
		}
		if (e.which & MU_MESAG)
			dlg_message(m);
		people_poll();
		if (e.which & MU_KEYBD) {
			short scan = KEY_SCAN(e.kreturn);
			FIELD *f = d->focus >= 0 ? &d->f[d->focus] : 0;
			if (scan == 0x44) {			/* F10: the Hebrew keyboard */
				set_hebrew_kbd(!hebrew_kbd);
				draw_all(d);
			} else if (dlg_cancel_key(e.kreturn, typed_field(f))) {
				/* Undo, and Esc where no text field has the cursor: as
				   Cancel (the guidelines, 3.5) */
				result = find_flag(d, FF_CANCEL);
				if (result < 0)
					result = -1;
			} else if (dlg_esc(e.kreturn)) {
				/* Esc in a text field empties it, as GEM's do, and the
				   dialog stays; a text of several lines keeps it (3.5) */
				if (f->type != FT_MULTI && f->buf[0]) {
					f->buf[0] = 0;
					f->cur = f->first = 0;
					dlg_redraw_field(d, d->focus);
				}
			} else if (scan == 0x0f) {
				/* Tab, Shift+Tab: every control (D25), the ring shown */
				short dir = (e.kstate & (K_LSHIFT | K_RSHIFT)) || key_shift(e.kstate, e.kreturn) ? -1 : 1;
				ring = 1;
				set_focus(d, next_reach(d, d->focus, dir));
			} else if ((scan == 0x48 || scan == 0x50) && (!f || f->type != FT_MULTI)) {
				/* Up, Down: the next text field, as GEM's; from a tick, a
				   pop-up or a button, the next control */
				short dir = scan == 0x48 ? -1 : 1;
				if (f && !typed_field(f) && f->type != FT_PEOPLE) {
					ring = 1;
					set_focus(d, next_reach(d, d->focus, dir));
				} else if (d->focus >= 0)
					set_focus(d, next_focus(d, d->focus, dir));
			} else if (f && f->type == FT_COLOR && (scan == 0x4b || scan == 0x4d)) {
				/* Left, Right: the colour before or after */
				short k = (short)(f->val + (scan == 0x4b ? -1 : 1));
				if (k >= 0 && k < NCOLORS) {
					f->val = k;
					dlg_redraw_field(d, d->focus);
					if (d->changed)
						d->changed(d, d->focus);
				}
			} else if (f && !typed_field(f) && f->type != FT_PEOPLE && scan == 0x39) {
				/* Space: the control with the focus acts (D25) */
				short at = d->focus;
				switch (f->type) {
				case FT_CHECK:
					f->val = !f->val;
					dlg_redraw_field(d, at);
					if (d->changed)
						d->changed(d, at);
					break;
				case FT_POPUP:
					open_popup(d, at);
					break;
				case FT_BUTTON:
					press_effect(d, at);
					if (!(f->flags & FF_ACTION))
						result = at;
					else if (d->changed)
						d->changed(d, at);
					break;
				case FT_CHOOSE:
					press_effect(d, at);
					if (d->changed)
						d->changed(d, at);
					break;
				}
			} else if (f && f->type == FT_PEOPLE && people_key(d, d->focus, e.kreturn)) {
				/* chosen, or one to take away */
			} else if (f && typed_field(f) && edit_key(d, f, e.kstate, e.kreturn)) {
				/* typed */
			} else if (scan == 0x1c || scan == 0x72) {	/* Return */
				short b = find_flag(d, FF_DEFAULT);
				if (b >= 0) {
					press_effect(d, b);
					result = b;
				}
			}
		}
		if ((e.which & MU_BUTTON) && d->npages) {
			short k = section_at(d, e.mx, e.my);
			if (k) {
				/* as tabs (the guidelines 5.8): the section shown chosen
				   on the press, only it and the one before drawn; its page
				   on the release over it, back as it was elsewhere */
				short was = d->page;
				if (k != was) {
					d->page = k;
					draw_section(d, was - 1);
					draw_section(d, k - 1);
				}
				e.which &= ~MU_BUTTON;
				do {
					graf_mkstate(&mx, &my, &mb, &ks);
				} while (mb & 3);
				if (k != was) {
					d->page = was;
					if (section_at(d, mx, my) == k)
						set_page(d, k);
					else {
						draw_section(d, k - 1);
						draw_section(d, was - 1);
					}
				}
			}
		}
		if ((e.which & MU_BUTTON) && ring) {
			/* a click: the ring goes until the next key */
			ring = 0;
			if (d->focus >= 0 && !typed_field(&d->f[d->focus]))
				dlg_redraw_field(d, d->focus);
		}
		if (e.which & MU_BUTTON) {
			short hit = field_at(d, e.mx, e.my);
			if (hit >= 0 && !(d->f[hit].flags & FF_DISABLED)) {
				FIELD *f = &d->f[hit];
				switch (f->type) {
				case FT_PEOPLE:
					people_click(d, hit, e.mx, e.my);
					break;
				case FT_TEXT:
				case FT_PASS:
				case FT_MULTI:
					if (eye_hit(f, e.mx, e.my)) {
						/* show or hide the password; the dialog stays */
						f->flags ^= FF_SHOWN;
						dlg_redraw_field(d, hit);
						break;
					}
					click_field(d, hit, e.mx, e.my);
					if (f->flags & FF_DATE)
						open_date(d, hit);
					else if ((f->flags & FF_LIST) && d->changed)
						open_list(d, hit);
					break;
				case FT_BUTTON:
					if (!press_hold(d, hit))
						break;		/* let go elsewhere: nothing */
					if (!(f->flags & FF_ACTION))
						result = hit;
					else if (d->changed)
						d->changed(d, hit);
					break;
				case FT_CHECK:
					if (!press_hold(d, hit))
						break;		/* let go elsewhere: nothing */
					f->val = !f->val;
					dlg_redraw_field(d, hit);
					if (d->changed)
						d->changed(d, hit);
					break;
				case FT_CHOOSE:
					if (press_hold(d, hit) && d->changed)
						d->changed(d, hit);
					break;
				case FT_POPUP:
					if (press_hold(d, hit))
						open_popup(d, hit);
					break;
				case FT_COLOR: {
					short k = (e.mx - FX(f)) / (3 * cw);
					if (k >= 0 && k < NCOLORS) {
						f->val = k;
						dlg_redraw_field(d, hit);
						if (d->changed)
							d->changed(d, hit);
					}
					break;
				}
				}
			}
			do {
				graf_mkstate(&mx, &my, &mb, &ks);
			} while (mb & 3);
		}
		if (result == -2 && todo < d->n)
			draw_some(d, DRAW_SLICE_MS);
	}
	tip_hide();
	tips_on = 0;
	ring = 0;
	clip_off();
	close_box(&box, via);
	/* back to the dialog underneath: its place, and the caller repaints it */
	box = outer;
	rh = outer_rh;
	pad = outer_pad;
	todo = outer_todo;
	clear_y = outer_clear;
	cur_dlg = outer_dlg;
	font_sys_pop();
	if (--depth == 0) {
		dlg_resend();
		if (dlg_after)
			dlg_after();	/* (the frame: also where the screen was put back, its info
					   line may have changed meanwhile) */
	}
	return result;
}

/* ---------------- a list to pick from ---------------- */

/* the list being picked from, for its drawing (also when the AES asks
   for a piece of its window) */
static struct {
	const char *title;
	const char *const *items;
	short n, sel, first, rows, w;
	GRECT b, list;
} pk;

/* where the list's parts are, from where its box is now */
static void pick_place(void)
{
	pk.list.x = pk.b.x + cw;
	pk.list.y = pk.b.y + 2 * (ch + 2);
	pk.list.w = pk.b.w - 2 * cw;
	pk.list.h = pk.rows * (ch + 2);
}

static void pick_draw(short x, short y, short w, short h)
{
	GRECT c;
	short i;
	c.x = x;
	c.y = y;
	c.w = w;
	c.h = h;
	if (!rect_and(&c, &pk.b) || !dlg_cut(&c.x, &c.y, &c.w, &c.h))
		return;
	clip_on(&c);
	graf_mouse(M_OFF, 0);
	look_3d();
	on_box(1);
	fill(&pk.b, bg);
	frame(&pk.b, 1);
	text_at(pk.b.x + cw, pk.b.y + 4, pk.title, (long)strlen(pk.title), pk.w, TX_BOLD | TX_LTR);
	if (bg)
		fill(&pk.list, 0);	/* the list white, as a field */
	frame(&pk.list, 1);
	for (i = 0; i < pk.rows && pk.first + i < pk.n; i++) {
		GRECT r;
		const char *s = pk.items[pk.first + i];
		r.x = pk.list.x + 1;
		r.y = pk.list.y + i * (ch + 2) + 1;
		r.w = pk.list.w - 2;
		r.h = ch + 1;
		if (r.y >= c.y + c.h || r.y + r.h <= c.y)
			continue;	/* (a row drawn alone: the others not) */
		fill(&r, pk.first + i == pk.sel ? 1 : 0);
		text_at(r.x + cw, r.y, s, (long)strlen(s), pk.w,
			(pk.first + i == pk.sel ? TX_INVERSE : 0) | (line_rtl(s, (long)strlen(s)) ? 0 : TX_LTR));
	}
	text_at(pk.b.x + cw, pk.list.y + pk.list.h + 4, "\x01\x02 Return: choose  Esc: cancel", 30, pk.w, TX_GREY | TX_LTR);
	on_box(0);
	graf_mouse(M_ON, 0);
}

/* one row of the list as it is now (k: its index in the items) */
static void pick_row(short k)
{
	short i = k - pk.first;
	if (i < 0 || i >= pk.rows)
		return;
	pick_draw(pk.list.x + 1, pk.list.y + i * (ch + 2) + 1, pk.list.w - 2, ch + 1);
}

short dlg_pick(const char *title, const char *const *items, short n, short sel)
{
	short rows = (desk_h - 8 * ch) / (ch + 2), w = 10, i, first, res = -2, m[8], via, last_k = -1;
	unsigned long last_t = 0;
	AEVENT e;
	if (rows > n)
		rows = n;
	if (rows < 3)
		rows = 3;
	for (i = 0; i < n; i++)
		if ((short)strlen(items[i]) > w)
			w = (short)strlen(items[i]);
	if ((short)strlen(title) > w)
		w = (short)strlen(title);
	if (w < 30)
		w = 30;		/* the hint at the bottom */
	w += 4;
	if (sel < 0)
		sel = 0;
	first = sel - rows / 2;
	if (first > n - rows)
		first = n - rows;
	if (first < 0)
		first = 0;
	pk.title = title;
	pk.items = items;
	pk.n = n;
	pk.sel = sel;
	pk.first = first;
	pk.rows = rows;
	pk.w = w;
	pk.b.w = w * cw + 4 * cw;
	pk.b.h = (rows + 3) * (ch + 2) + ch;
	pk.b.x = desk_x + (desk_w - pk.b.w) / 2;
	pk.b.y = desk_y + (desk_h - pk.b.h) / 2;
	pick_place();
	via = open_box(&pk.b, title, pick_draw);
	pick_place();
	while (res == -2) {
		short mx, my, mb, ks;
		dlg_evnt(MU_KEYBD | MU_BUTTON | MU_MESAG, 0x101, 3, 0, 0, m, &e);	/* (one click: the press at once, 5.8) */
		dlg_area(&pk.b.x, &pk.b.y, &pk.b.w, &pk.b.h);
		pick_place();
		if (e.which & MU_MESAG) {
			dlg_message(m);
			people_poll();
		}
		if (e.which & MU_KEYBD) {
			short sc = KEY_SCAN(e.kreturn);
			unsigned char a = KEY_ASCII(e.kreturn);
			if (dlg_esc(e.kreturn))	/* Esc, Undo: a list without a field (3.5) */
				res = -1;
			else if (sc == 0x1c || sc == 0x72)
				res = sel;
			else if (sc == 0x48 && sel > 0) {
				sel--;
				if (sel < first)
					first = sel;
			} else if (sc == 0x50 && sel < n - 1) {
				sel++;
				if (sel >= first + rows)
					first = sel - rows + 1;
			} else if (a >= 'A') {
				/* jump to the next item starting with that letter */
				for (i = 1; i <= n; i++) {
					short k = (sel + i) % n;
					const char *s = items[k];
					while (*s == ' ')
						s++;
					if ((*s | 32) == (a | 32)) {
						sel = k;
						first = sel - rows / 2;
						break;
					}
				}
			}
		}
		if (e.which & MU_BUTTON) {
			if (rect_hit(&pk.list, e.mx, e.my)) {
				short k = first + (e.my - pk.list.y) / (ch + 2);
				if (k < n) {
					/* the row selected on the press, only it and the
					   one before drawn; a double click chooses on its
					   second release (the guidelines 5.8) */
					unsigned long t = pf_ms();
					int dbl = k == last_k && t - last_t < press_dclick();	/* (the desktop's double-click time) */
					if (k != pk.sel) {
						short was = pk.sel;
						pk.sel = sel = k;
						pick_row(was);
						pick_row(k);
					}
					do {
						graf_mkstate(&mx, &my, &mb, &ks);
					} while (mb & 3);
					if (dbl && first + (my - pk.list.y) / (ch + 2) == k && rect_hit(&pk.list, mx, my))
						res = sel;
					last_k = dbl ? -1 : k;
					last_t = t;
				}
			} else if (!rect_hit(&pk.b, e.mx, e.my)) {
				res = -1;
			} else if (e.my < pk.list.y) {
				first -= rows - 1;
			} else if (e.my > pk.list.y + pk.list.h) {
				first += rows - 1;
			}
			do {
				graf_mkstate(&mx, &my, &mb, &ks);
			} while (mb & 3);
		}
		if (first > n - rows)
			first = n - rows;
		if (first < 0)
			first = 0;
		if (res == -2 && (sel != pk.sel || first != pk.first)) {
			pk.sel = sel;
			pk.first = first;
			pick_draw(pk.b.x, pk.b.y, pk.b.w, pk.b.h);
		}
	}
	clip_off();
	close_box(&pk.b, via);
	if (!depth)
		dlg_resend();
	return res;
}

int dlg_ask(const char *title, const char *label, char *buf, short len)
{
	FIELD f[4];
	DLG d;
	/* the field 30 wide at most (longer text scrolls in it): narrower
	   than the dialog it is asked from, so nothing of it is left over */
	short fw = len < 30 ? len : 30, w = fw + (short)strlen(label) + 4, r;
	if (w < 36)
		w = 36;
	memset(f, 0, sizeof(f));
	memset(&d, 0, sizeof(d));
	f[0].type = FT_LABEL;
	f[0].x = 0;
	f[0].y = 2;
	f[0].label = label;
	f[1].type = FT_TEXT;
	f[1].x = (short)strlen(label) + 1;
	f[1].y = 2;
	f[1].w = fw < w - f[1].x - 1 ? fw : w - f[1].x - 1;
	f[1].buf = buf;
	f[1].max = len + 1;
	f[2].type = FT_BUTTON;
	f[2].flags = FF_CANCEL;
	f[2].x = w - 22;
	f[2].y = 4;
	f[2].w = 10;
	f[2].label = "Cancel";
	f[3].type = FT_BUTTON;
	f[3].flags = FF_DEFAULT;
	f[3].x = w - 10;
	f[3].y = 4;
	f[3].w = 10;
	f[3].label = "OK";
	d.title = title;
	d.w = w;
	d.h = 5;
	d.f = f;
	d.n = 4;
	d.focus = 1;
	r = dlg_run(&d);
	return r == 3;
}
