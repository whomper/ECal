/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/* Linked right after conn.o: common's sync of 10 Dec 2026 (AERA-Atari
   9b0765b) made its bss 8 bytes longer. The pad puts what follows back at
   2.65's addresses modulo 256, as the 68030's caches see them (the
   guidelines' Speed). When conn's bss changes size again, size it again. */
#define PAD_NAME pad_conn
#define PAD_TEXT 0
#define PAD_BSS 248
#include "../common/atari/codepad.S"
