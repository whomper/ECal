/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/* Linked right after conn.o: common's sync of 10 Dec 2026 (AERA-Atari
   9b0765b) made its bss 8 bytes longer. The pad puts what follows back at
   2.65's addresses modulo 256, as the 68030's caches see them (the
   guidelines' Speed). When conn's bss changes size again, size it again.
   Common's sync of 21 Dec 2026 (conn.c's stop check) made its code 2 bytes
   shorter: PAD_TEXT 2 (kept with -u pad_conn in the Makefile). */
#define PAD_NAME pad_conn
#define PAD_TEXT 2
#define PAD_BSS 204
#include "../common/atari/codepad.S"
