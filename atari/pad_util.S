/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/* Linked right after util.o: common's sync of 25 Nov 2026 (AERA-Atari bfc4656) changed its size.
   The pad puts what follows back at 2.59's addresses modulo 256, as
   the 68030's caches see them (the guidelines' Speed; checked symbol
   by symbol against 2.59's ELF with common/tools/profpad.py). When
   util changes size again, size it again the same way. Common's sync of 21 Dec 2026
   (crash.c grew by 84 bytes, linked before util.o) took it from 190 to 106: what
   follows is back at 2.68's places. */
#define PAD_NAME pad_util
#define PAD_TEXT 106
#include "../common/atari/codepad.S"
