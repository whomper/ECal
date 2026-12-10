/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * httprest.c - http.c gives the machine a turn between an answer's head
 * and its body (conn_rest; common's http.c, 18fc36f5): the head's lines
 * come a byte at a time, and with the body after them in the same slice
 * an answer's tail took a stock Falcon 40-80 ms between event calls.
 * The answer comes at once (common/tests/fuzz/fuzz_net.c), so conn.c's
 * own turns, after 40 ms, don't come: the turn seen is conn_rest's.
 */
#include <stdio.h>
#include <string.h>
#include "util.h"
#include "conn.h"
#include "http.h"
#include "fuzz_net.h"
#include "plat.h"

static HTTPRESP rs;
static SBUF body;
static int turns, between;

static void turn(void)
{
	turns++;
	if (rs.status == 200 && !body.len)	/* the head read, none of the body */
		between++;
}

int main(void)
{
	static const char answer[] =
		"HTTP/1.1 200 OK\r\nContent-Type: text/calendar\r\nContent-Length: 15\r\n\r\nBEGIN:VCALENDAR";
	HTTPREQ rq;
	char err[200];
	int ok, fails = 0;

	fuzz_net_set((const unsigned char *)answer, (long)sizeof(answer) - 1);
	memset(&http_cfg, 0, sizeof(http_cfg));
	strcpy(http_cfg.gate, "192.168.1.x");
	http_cfg.gateport = 8180;
	memset(&rq, 0, sizeof(rq));
	rq.method = "GET";
	rq.url = "http://cal.example.org/holidays.ics";
	pf_idle = turn;
	ok = http_request(&rq, &rs, &body, err, sizeof(err));
	pf_idle = 0;

#define CHECK(c, what) do { printf("%s %s\n", (c) ? "  ok  " : "  FAIL", what); if (!(c)) fails++; } while (0)
	CHECK(ok && rs.status == 200 && body.len == 15 && !memcmp(body.s, "BEGIN:VCALENDAR", 15),
	      "the answer, whole");
	CHECK(turns >= 1, "a turn while the answer came");
	CHECK(between == 1, "a turn after the head, before the body");
	http_close_all();
	sb_free(&body);
	printf(fails ? "httprest: %d failed\n" : "httprest: all passed\n", fails);
	return fails != 0;
}
