/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 AERA | Erez Yaary */
/*
 * inflate.h - gzip/DEFLATE decompression of HTTP answers (inflate.c).
 * Each appends what it unpacks to out; 1 when the data was whole. After a 0,
 * inflate_nomem says whether memory ran out (1) or the data was damaged (0).
 */
#ifndef INFLATE_H
#define INFLATE_H

#include "util.h"

int inflate_raw(const unsigned char *in, long n, SBUF *out);
int inflate_gzip(const unsigned char *in, long n, SBUF *out);
int inflate_zlib(const unsigned char *in, long n, SBUF *out);
extern int inflate_nomem;

#endif
