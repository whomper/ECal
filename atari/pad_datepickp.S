/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/* Linked right after datepick.o in ECAL.PRG (pad_datepick.S in ECAL.ACC, whose dialog.c is not dialog_cpu.c): linked last, its strings (in the block the linker merges every string into, at the start of the read-only data) and read-only data move what follows them.
   It puts what follows back at 2.58's addresses modulo 256, as the
   68030's caches see them (the guidelines' Speed; checked symbol by
   symbol by common/tools/profpad.py against 2.58's ELF). When datepick.c
   changes size again, size it again the same way.
   Its code (PAD_TEXT) evens common's gem_emu.o, linked after it (the
   click's repeats on an arrow or track; common a2ec483): what follows
   at 2.63's places modulo 256. */
#define PAD_NAME pad_datepick
#define PAD_TEXT 252
#define PAD_STR 64
#define PAD_RO 238
#include "../common/atari/codepad.S"
