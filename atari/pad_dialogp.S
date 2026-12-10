/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/* pad_dialog.S's place in ECAL.PRG, where dialog.o isn't (dialog_cpu.o
   is linked at its end): common's aboutbox.c (bold on deep screens,
   96d7c8310) came 96 bytes longer before it. The pad puts what follows
   (the people files, notify, aboutline and text.o's drawing) back at
   2.64's addresses modulo 256, as the 68030's caches see them (the
   guidelines' Speed). When what comes before changes size, size it
   again the same way. */
#define PAD_NAME pad_dialog
#define PAD_TEXT 140
#include "../common/atari/codepad.S"
