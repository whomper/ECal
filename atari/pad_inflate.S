/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/* Linked right after inflate.o: the answer's room taken from gzip's ISIZE (8 Dec 2026) made it 120 bytes longer.
   The pad puts what follows (the HTTP) back at 2.64's addresses modulo 256,
   as the 68030's caches see them (the guidelines' Speed). When inflate
   changes size again, size it again the same way. */
#define PAD_NAME pad_inflate
#define PAD_TEXT 136
#include "../common/atari/codepad.S"
