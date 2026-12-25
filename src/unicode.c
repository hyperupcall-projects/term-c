/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

/* UTF-8 decoding, grapheme clusters, terminal width and emoji matching.
   The width rules are those of string-width 9. */

#include "internal.h"

#include "unicode_tables.h"

/* Same order as GCB in tools/gen_tables.py. */
enum {
    GCB_OTHER, GCB_CR, GCB_LF, GCB_CONTROL, GCB_EXTEND, GCB_ZWJ, GCB_RI,
    GCB_PREPEND, GCB_SPACING_MARK, GCB_L, GCB_V, GCB_T, GCB_LV, GCB_LVT
};
enum { INCB_NONE, INCB_CONSONANT, INCB_LINKER, INCB_EXTEND };

#define ZWJ 0x200D
#define VS15 0xFE0E
#define VS16 0xFE0F

unsigned termc__props(uint32_t cp) {
    if (cp > 0x10FFFF) return 0;
    return prop_records[prop_stage2[(size_t)prop_stage1[cp / PROP_BLOCK] * PROP_BLOCK +
                                    cp % PROP_BLOCK]];
}

size_t termc__decode(const char *s, size_t n, uint32_t *cp) {
    const unsigned char *u = (const unsigned char *)s;
    unsigned char lo = 0x80, hi = 0xBF; /* allowed range of the second byte */
    size_t need, i;
    uint32_t c = u[0];
    if (c < 0x80) {
        *cp = c;
        return 1;
    }
    if (c >= 0xC2 && c <= 0xDF) {
        need = 2;
        c &= 0x1F;
    } else if (c >= 0xE0 && c <= 0xEF) {
        need = 3;
        if (c == 0xE0) lo = 0xA0; /* overlong */
        if (c == 0xED) hi = 0x9F; /* surrogates */
        c &= 0x0F;
    } else if (c >= 0xF0 && c <= 0xF4) {
        need = 4;
        if (c == 0xF0) lo = 0x90; /* overlong */
        if (c == 0xF4) hi = 0x8F; /* above U+10FFFF */
        c &= 0x07;
    } else {
        *cp = 0xFFFD;
        return 1;
    }
    for (i = 1; i < need; i++) {
        if (i >= n || u[i] < lo || u[i] > hi) {
            *cp = 0xFFFD;
            return i;
        }
        c = c << 6 | (u[i] & 0x3F);
        lo = 0x80;
        hi = 0xBF;
    }
    *cp = c;
    return need;
}

/* ---- Grapheme clusters ---- */

static int boundary_between(const segmenter *g, unsigned cur, unsigned props) {
    unsigned prev = g->prev;
    if (prev == GCB_CR && cur == GCB_LF) return 0;                                 /* GB3 */
    if (prev >= GCB_CR && prev <= GCB_CONTROL) return 1;                           /* GB4 */
    if (cur >= GCB_CR && cur <= GCB_CONTROL) return 1;                             /* GB5 */
    if (prev == GCB_L && (cur == GCB_L || cur == GCB_V || cur >= GCB_LV)) return 0; /* GB6 */
    if ((prev == GCB_LV || prev == GCB_V) && (cur == GCB_V || cur == GCB_T)) return 0; /* GB7 */
    if ((prev == GCB_LVT || prev == GCB_T) && cur == GCB_T) return 0;              /* GB8 */
    if (cur == GCB_EXTEND || cur == GCB_ZWJ || cur == GCB_SPACING_MARK) return 0;  /* GB9, 9a */
    if (prev == GCB_PREPEND) return 0;                                             /* GB9b */
    if (g->linker && (props >> PROP_INCB_SHIFT & 3) == INCB_CONSONANT) return 0; /* GB9c */
    if (g->pict == 2 && (props & PROP_PICTOGRAPHIC)) return 0;                     /* GB11 */
    if (prev == GCB_RI && cur == GCB_RI && g->ri_odd) return 0;                    /* GB12, 13 */
    return 1;                                                                      /* GB999 */
}

int termc__segmenter_next(segmenter *g, unsigned props) {
    unsigned cur = props & PROP_GCB_MASK;
    unsigned incb = props >> PROP_INCB_SHIFT & 3;
    int boundary = !g->started || boundary_between(g, cur, props);

    g->ri_odd = cur == GCB_RI && !(g->started && g->prev == GCB_RI && g->ri_odd);

    /* 1 after \p{Extended_Pictographic} Extend*, 2 after a ZWJ following that */
    if (props & PROP_PICTOGRAPHIC)
        g->pict = 1;
    else if (g->pict == 1 && cur == GCB_ZWJ)
        g->pict = 2;
    else if (!(g->pict == 1 && cur == GCB_EXTEND))
        g->pict = 0;

    /* Set after \p{InCB=Linker} \p{InCB=Extend}* */
    if (incb == INCB_LINKER)
        g->linker = 1;
    else if (incb != INCB_EXTEND)
        g->linker = 0;

    g->prev = (unsigned char)cur;
    g->started = 1;
    return boundary;
}

int termc__segmenter_joins_ascii(const segmenter *g) { return g->started && g->prev == GCB_PREPEND; }

/* ---- Width ---- */

static int is_modifier(uint32_t cp) { return cp >= 0x1F3FB && cp <= 0x1F3FF; }

/* Vowel signs that merge with a preceding one into a single glyph. */
static int is_kirat_rai_vowel(uint32_t cp) { return cp >= 0x16D63 && cp <= 0x16D6A; }

/* Visible signs, such as ARABIC NUMBER SIGN, that span what follows them. */
static int is_prepended_mark(uint32_t cp) {
    return (cp >= 0x600 && cp <= 0x605) || cp == 0x6DD || cp == 0x890 || cp == 0x891 ||
           cp == 0x8E2 || cp == 0x110BD || cp == 0x110CD;
}

static int is_hangul(uint32_t cp) {
    return (cp >= 0x1100 && cp <= 0x11FF) || (cp >= 0xA960 && cp <= 0xA97C) ||
           (cp >= 0xAC00 && cp <= 0xD7A3) || (cp >= 0xD7B0 && cp <= 0xD7C6) ||
           (cp >= 0xD7CB && cp <= 0xD7FB);
}

static size_t east_asian_width(unsigned props, unsigned flags) {
    if (props & PROP_WIDE) return 2;
    return (props & PROP_AMBIGUOUS) && (flags & TERMC_WIDTH_AMBIGUOUS_WIDE) ? 2 : 1;
}

void termc__cluster_add(cluster *c, uint32_t cp, unsigned props, unsigned flags) {
    /* A modifier not applied to anything is shown as a separate swatch. */
    int stray = is_modifier(cp) && c->prev != ZWJ && !(termc__props(c->prev) & PROP_MODIFIER_BASE);
    int prev_zwj = c->prev == ZWJ;

    if (is_kirat_rai_vowel(cp) && is_kirat_rai_vowel(c->prev)) return;
    if (!c->started && is_prepended_mark(cp)) {
        c->marks++;
        return;
    }
    c->prev = cp;
    if (!c->started) {
        c->started = 1;
        c->first = cp;
    } else if (stray) {
        c->stray_raw++;
    }

    if (c->visible_count == 0) {
        if (props & PROP_INVISIBLE) return;
        c->visible[0] = cp;
        c->visible_props = props;
        c->visible_count = 1;
        c->sum = east_asian_width(props, flags);
        return;
    }
    if (c->visible_count == 1) {
        c->visible[1] = cp;
        c->visible_count = 2;
    }
    if (stray) {
        c->stray_visible++;
        if (c->joined) c->stray_joined++;
    }
    if (prev_zwj && (props & PROP_PICTOGRAPHIC)) c->joined = 1;
    if (cp == ZWJ) c->zwj = 1;
    if (!c->zwj && !(props & PROP_INVISIBLE)) c->sum += east_asian_width(props, flags);
}

/* Whether the visible part starts with an emoji shown in emoji style. */
static int starts_with_emoji(const cluster *c) {
    unsigned props = c->visible_props;
    uint32_t next = c->visible_count > 1 ? c->visible[1] : 0;
    return (props & PROP_EMOJI_PRESENTATION) || (props & PROP_GCB_MASK) == GCB_RI ||
           ((props & PROP_EMOJI) && next == VS16) ||
           ((props & PROP_MODIFIER_BASE) && is_modifier(next));
}

size_t termc__cluster_width(const cluster *c, unsigned flags) {
    size_t width;
    int emoji;
    if (c->visible_count == 0) return c->marks;
    emoji = starts_with_emoji(c);
    if (is_hangul(c->first)) /* one syllable block */
        width = east_asian_width(termc__props(c->first), flags) + 2 * c->stray_raw;
    else if ((c->visible_props & PROP_EMOJI_PRESENTATION) && c->visible[0] < 0x10000 &&
             c->visible_count > 1 && c->visible[1] == VS15) /* text style requested */
        width = 1;
    else if (emoji)
        width = 2 + 2 * c->stray_visible;
    else if (c->joined) /* ZWJ sequence lacking a VS16 */
        width = 2 + 2 * c->stray_joined;
    else
        width = c->sum;
    /* A wide glyph takes prepended marks into its own cells. */
    if (width >= 2 && (emoji || c->joined || east_asian_width(c->visible_props, flags) == 2))
        return width;
    return c->marks + width;
}

static int is_printable_ascii(char c) { return c >= ' ' && c <= '~'; }

size_t termc__width(const char *s, size_t n, seq_match_fn skip, unsigned flags) {
    segmenter g = {0};
    cluster c = {0};
    size_t width = 0, i = 0;
    uint32_t cp, prev = 0;
    while (i < n) {
        unsigned props;
        /* An ASCII character followed by another one is a whole cluster. */
        if (is_printable_ascii(s[i]) && (i + 1 == n || is_printable_ascii(s[i + 1])) &&
            !termc__segmenter_joins_ascii(&g)) {
            width += termc__cluster_width(&c, flags);
            memset(&c, 0, sizeof c);
            memset(&g, 0, sizeof g);
            prev = 0;
            do {
                width++;
                i++;
            } while (i < n && is_printable_ascii(s[i]) &&
                     (i + 1 == n || is_printable_ascii(s[i + 1])));
            continue;
        }
        if (skip && (s[i] == ESC || s[i] == C1_LEAD)) {
            size_t m = skip(s + i, n - i);
            if (m) {
                i += m;
                continue;
            }
        }
        i += termc__decode(s + i, n - i, &cp);
        if (is_kirat_rai_vowel(cp) && is_kirat_rai_vowel(prev)) continue;
        prev = cp;
        props = termc__props(cp);
        if (termc__segmenter_next(&g, props)) {
            width += termc__cluster_width(&c, flags);
            memset(&c, 0, sizeof c);
        }
        termc__cluster_add(&c, cp, props, flags);
    }
    return width + termc__cluster_width(&c, flags);
}

size_t termc_string_width(const char *s, size_t len, unsigned flags) {
    return termc__width(s, termc__len(s, len),
                        flags & TERMC_WIDTH_COUNT_ANSI ? NULL : termc_ansi_match, flags);
}

size_t termc__cluster(const char *s, size_t n, seq_match_fn skip, size_t *width) {
    segmenter g = {0};
    cluster c = {0};
    size_t i = 0, end = 0;
    while (i < n) {
        uint32_t cp;
        unsigned props;
        size_t m = i && (s[i] == ESC || s[i] == C1_LEAD) ? skip(s + i, n - i) : 0;
        if (m) {
            i += m;
            continue;
        }
        m = termc__decode(s + i, n - i, &cp);
        props = termc__props(cp);
        if (termc__segmenter_next(&g, props) && i) break;
        termc__cluster_add(&c, cp, props, 0);
        i += m;
        end = i;
    }
    *width = termc__cluster_width(&c, 0);
    return end;
}

/* ---- Emoji ---- */

size_t termc_emoji_match(const char *s, size_t len) {
    size_t n = termc__len(s, len), i = 0, matched = 0;
    unsigned node = EMOJI_ROOT;
    while (i < n) {
        uint32_t cp;
        size_t lo = emoji_nodes[node].first_edge;
        size_t hi = lo + emoji_nodes[node].edge_count;
        size_t end = hi;
        i += termc__decode(s + i, n - i, &cp);
        while (lo < hi) { /* first edge with last >= cp */
            size_t mid = lo + (hi - lo) / 2;
            if (emoji_edges[mid].last < cp)
                lo = mid + 1;
            else
                hi = mid;
        }
        if (lo == end || emoji_edges[lo].first > cp) break;
        node = emoji_edges[lo].target;
        if (emoji_nodes[node].accept) matched = i;
    }
    return matched;
}

const char *termc_emoji_find(const char *s, size_t len, size_t *match_len) {
    size_t n = termc__len(s, len), i = 0;
    while (i < n) {
        uint32_t cp;
        size_t m = termc_emoji_match(s + i, n - i);
        if (m) {
            if (match_len) *match_len = m;
            return s + i;
        }
        i += termc__decode(s + i, n - i, &cp);
    }
    return NULL;
}

/* ---- Control characters ---- */

size_t termc_control_match(const char *s, size_t len) {
    size_t n = termc__len(s, len);
    if (n == 0) return 0;
    if ((unsigned char)s[0] < 0x20 || s[0] == 0x7F) return 1;
    return termc__c1(s, n, 0) ? 2 : 0;
}

const char *termc_control_find(const char *s, size_t len, size_t *match_len) {
    size_t n = termc__len(s, len), i;
    for (i = 0; i < n; i++) {
        size_t m = termc_control_match(s + i, n - i);
        if (m) {
            if (match_len) *match_len = m;
            return s + i;
        }
    }
    return NULL;
}

char *termc_strip_control(const char *s, size_t len, const char *keep, size_t *out_len) {
    size_t n = termc__len(s, len), i = 0;
    sbuf out = {0};
    while (i < n) {
        size_t m = termc_control_match(s + i, n - i);
        if (m == 1 && keep && s[i] != '\0' && strchr(keep, s[i])) m = 0;
        if (m) {
            i += m;
        } else {
            termc__buf_putc(&out, s[i++]);
        }
    }
    return termc__buf_finish(&out, out_len);
}
