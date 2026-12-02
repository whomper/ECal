/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/* Linked right after settings.o: common's sync of 2 Dec 2026 (b13dbef, settings_crowded) made its
   BSS 4 bytes longer. The pad puts the BSS after it (the AES arrays among it) back at 2.62's
   addresses modulo 256 (the guidelines' Speed). When settings.o's BSS changes size again, size it
   again the same way. */
#define PAD_NAME pad_settings
#define PAD_BSS 252
#include "../common/atari/codepad.S"
