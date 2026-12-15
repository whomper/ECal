/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/* Linked last, after common's tosflush.o (15 Dec 2026): the code's end,
   and so the data and bss after it, back at 2.67's places modulo 256, as
   the 68030's caches see them (the guidelines' Speed). When the code
   grows again, size it again the same way. */
#define PAD_NAME pad_end
#define PAD_TEXT 58
#include "../common/atari/codepad.S"
