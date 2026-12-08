/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/* Linked right after conn.o: common's syncs of 8 Dec 2026 (net_avail, the 060's TLS) made it 76 bytes longer.
   The pad puts what follows (the repeats, iCalendar, the XML) back at 2.64's addresses modulo 256,
   as the 68030's caches see them (the guidelines' Speed). When conn
   changes size again, size it again the same way. */
#define PAD_NAME pad_conn
#define PAD_TEXT 180
#include "../common/atari/codepad.S"
