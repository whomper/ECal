/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/* Linked right after http.o: memory said for what is too big (8 Dec 2026) made it 38 bytes longer.
   The pad puts what follows (CalDAV and the calendar store) back at 2.64's addresses modulo 256,
   as the 68030's caches see them (the guidelines' Speed). When http
   changes size again, size it again the same way. */
#define PAD_NAME pad_http
#define PAD_TEXT 218
#include "../common/atari/codepad.S"
