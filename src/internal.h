/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

/* Shared between the implementation files; not installed. */
#ifndef TERMC_INTERNAL_H
#define TERMC_INTERNAL_H

#include <string.h>

#include "termc.h"

#define ESC '\033'
#define BEL '\007'
/* C1 controls are U+0080-U+009F, which UTF-8 encodes as C2 80 - C2 9F. */
#define C1_LEAD '\302'

/* Resolve a public (s, len) pair. */
static inline size_t termc__len(const char *s, size_t len) {
    return len == TERMC_NTS ? strlen(s) : len;
}

/* The C1 control starting at s[i], or 0. */
static inline unsigned termc__c1(const char *s, size_t n, size_t i) {
    if (i + 1 < n && s[i] == C1_LEAD && ((unsigned char)s[i + 1] & 0xE0) == 0x80)
        return (unsigned char)s[i + 1];
    return 0;
}

static inline int termc__is_csi_param(char c) { return c >= '0' && c <= '?'; }
static inline int termc__is_csi_intermediate(char c) { return c >= ' ' && c <= '/'; }
static inline int termc__is_csi_final(char c) { return c >= '@' && c <= '~'; }
static inline int termc__is_digit(char c) { return c >= '0' && c <= '9'; }

/* Read decimal digits from s[*i], saturating. Returns -1 if there are none. */
int termc__parse_int(const char *s, size_t n, size_t *i);

/* ---- Growable string ---- */

typedef struct sbuf {
    char *data;
    size_t len, cap;
    int oom; /* sticky; appends become no-ops */
} sbuf;

void termc__buf_append(sbuf *b, const char *s, size_t n);
void termc__buf_puts(sbuf *b, const char *s);
void termc__buf_putc(sbuf *b, char c);
/* Append ESC [ code m. */
void termc__buf_put_sgr(sbuf *b, int code);
/* Hand the string to the caller, or free it and return NULL if out of memory. */
char *termc__buf_finish(sbuf *b, size_t *out_len);
void termc__buf_free(sbuf *b);

/* ---- Escape sequences ---- */

/* Length of the escape sequence at `s`, or 0. Different parts of the library
   recognize slightly different sets, following their JavaScript originals. */
typedef size_t (*seq_match_fn)(const char *s, size_t n);

/* termc_ansi_match() for partial input. With `resume` not NULL, running out of
   input sets it to a nonzero offset to pass back in, unchanged, once more
   input was appended; otherwise it is set to 0. */
size_t termc__ansi_scan(const char *s, size_t n, size_t *resume);

/* The ansi-styles close code for an SGR code, or -1; and whether `code` is
   itself such a close code. */
int termc__is_sgr_close(int code);

/* ---- Unicode ---- */

/* Bit layout of a property record. Keep in sync with tools/gen_tables.py. */
enum {
    PROP_GCB_MASK = 0xF,
    PROP_INCB_SHIFT = 4,
    PROP_PICTOGRAPHIC = 1 << 6,
    PROP_WIDE = 1 << 7,
    PROP_AMBIGUOUS = 1 << 8,
    PROP_INVISIBLE = 1 << 9,
    PROP_EMOJI = 1 << 10,
    PROP_EMOJI_PRESENTATION = 1 << 11,
    PROP_MODIFIER_BASE = 1 << 12
};

unsigned termc__props(uint32_t cp);

/* Decode one code point from s[0..n), n > 0. Returns the bytes consumed; an
   ill-formed sequence yields U+FFFD, as recommended by the Unicode Standard. */
size_t termc__decode(const char *s, size_t n, uint32_t *cp);

/* Grapheme cluster segmentation (UAX #29), one code point at a time.
   Zero-initialize. */
typedef struct segmenter {
    unsigned char started, prev, ri_odd, pict, linker;
} segmenter;

/* Feed a code point; returns 1 if a cluster boundary precedes it. */
int termc__segmenter_next(segmenter *g, unsigned props);
/* Whether the character fed last can join a following ASCII character. */
int termc__segmenter_joins_ascii(const segmenter *g);

/* Terminal width of one grapheme cluster, one code point at a time.
   Zero-initialize. */
typedef struct cluster {
    size_t marks;                                 /* leading prepended marks */
    size_t sum;                                   /* visible widths up to a ZWJ */
    size_t stray_raw, stray_visible, stray_joined; /* emoji modifiers */
    uint32_t first;                               /* first code point after the marks */
    uint32_t visible[2];                          /* first visible one and its successor */
    uint32_t prev;
    unsigned visible_props;
    unsigned char started, visible_count, zwj, joined;
} cluster;

void termc__cluster_add(cluster *c, uint32_t cp, unsigned props, unsigned flags);
size_t termc__cluster_width(const cluster *c, unsigned flags);

/* Width of `s`, skipping the sequences `skip` matches (NULL skips nothing). */
size_t termc__width(const char *s, size_t n, seq_match_fn skip, unsigned flags);

/* One grapheme cluster of s[0..n) starting at s[0], which must not be the
   start of a sequence. Sequences inside of the cluster belong to it; those
   after its last character do not. Returns its length in bytes. */
size_t termc__cluster(const char *s, size_t n, seq_match_fn skip, size_t *width);

#endif
