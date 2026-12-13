/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/* COVERWIN.PRG: a stand-in for another program's window lying over ECal's
   under a multitasking AES (tests/hatari/overlap_test.py, FreeMiNT with
   XaAES). C:\COVER.TXT says "x y w h tx ty tw th": the window's outside,
   and a trigger. It opens the window there, under ECal's (started first),
   fills it with colour 3 through its rectangle list, says "COVER open X Y
   W H" (its work area) through NatFeats, and tops itself when the pointer
   comes into the trigger ("COVER topped"): a press held on ECal's window
   goes on with this one over it. Anything ECal draws over it outside a
   WM_REDRAW shows in a screenshot (the hub, 13 Dec 2026). Quits on
   AP_TERM or after 10 minutes. */
#include <stdio.h>
#include <string.h>
#include "tos.h"
#include "gem.h"

long nf_on = 1;		/* a test program: NatFeats always */

static short vh, win = -1;

static void redraw(short x, short y, short w, short h)
{
	short r[4], clip[4];
	wind_update(BEG_UPDATE);
	v_hide_c(vh);
	wind_get(win, WF_FIRSTXYWH, &r[0], &r[1], &r[2], &r[3]);
	while (r[2] > 0 && r[3] > 0) {
		short x1 = r[0] > x ? r[0] : x, y1 = r[1] > y ? r[1] : y;
		short x2 = r[0] + r[2] < x + w ? r[0] + r[2] : x + w;
		short y2 = r[1] + r[3] < y + h ? r[1] + r[3] : y + h;
		if (x2 > x1 && y2 > y1) {
			clip[0] = x1;
			clip[1] = y1;
			clip[2] = x2 - 1;
			clip[3] = y2 - 1;
			vs_clip(vh, 1, clip);
			vsf_interior(vh, FIS_SOLID);
			vsf_color(vh, 3);
			vswr_mode(vh, MD_REPLACE);
			vr_recfl(vh, clip);
			vs_clip(vh, 0, clip);
		}
		wind_get(win, WF_NEXTXYWH, &r[0], &r[1], &r[2], &r[3]);
	}
	v_show_c(vh, 1);
	wind_update(END_UPDATE);
}

int main(void)
{
	short work_out[57], msg[8], d, mx, my, mb, armed = 0, x = 200, y = 150, w = 200, h = 150, tx = 0, ty = 0, tw = 0, th = 0, said = 0;
	char line[80], b[64];
	long fh, n, ticks = 0;
	AEVENT ev;

	if (appl_init() < 0)
		return 1;
	fh = Fopen("C:\\COVER.TXT", 0);
	if (fh >= 0) {
		n = Fread((short)fh, sizeof(b) - 1, b);
		Fclose((short)fh);
		b[n > 0 ? n : 0] = 0;
		{
			short *v[8] = { &x, &y, &w, &h, &tx, &ty, &tw, &th }, i;
			char *p = b;
			for (i = 0; i < 8; i++) {
				while (*p == ' ')
					p++;
				if (*p < '0' || *p > '9')
					break;
				*v[i] = 0;
				while (*p >= '0' && *p <= '9')
					*v[i] = (short)(*v[i] * 10 + *p++ - '0');
			}
		}
	}
	vh = graf_handle(&d, &d, &d, &d);
	vh = v_opnvwk_(vh, work_out);
	win = wind_create(NAME | MOVER, x, y, w, h);
	wind_set_str(win, WF_NAME, " Cover ");
	wind_open(win, x, y, w, h);
	graf_mouse(ARROW, 0);
	for (;;) {
		evnt_multi_(MU_MESAG | MU_TIMER, 0, 0, 0, 20, msg, &ev);
		if (ev.which & MU_MESAG) {
			if (msg[0] == AP_TERM)
				break;
			if (msg[3] == win && msg[0] == WM_REDRAW)
				redraw(msg[4], msg[5], msg[6], msg[7]);
			if (msg[3] == win && msg[0] == WM_TOPPED)
				wind_set(win, WF_TOP, win, 0, 0, 0);
			if (msg[3] == win && msg[0] == WM_MOVED)
				wind_set(win, WF_CURRXYWH, msg[4], msg[5], msg[6], msg[7]);
			continue;
		}
		/* on top again when the pointer comes into the trigger: a press
		   held on ECal's window goes on there, this window over it (a
		   background program's graf_mkstate has no button under XaAES) */
		graf_mkstate(&mx, &my, &mb, &d);
		if (mx >= tx && mx < tx + tw && my >= ty && my < ty + th) {
			if (armed) {
				wind_set(win, WF_TOP, win, 0, 0, 0);
				nf_debug("COVER topped\n");
				armed = 0;
			}
		} else
			armed = 1;
		if (!said) {
			short wx, wy, ww, wh;
			wind_get(win, WF_WORKXYWH, &wx, &wy, &ww, &wh);
			sprintf(line, "COVER open %d %d %d %d\n", wx, wy, ww, wh);
			nf_debug(line);
			said = 1;
		}
		if (++ticks > 30000)
			break;
	}
	wind_close(win);
	wind_delete(win);
	v_clsvwk(vh);
	appl_exit();
	return 0;
}
