/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

/* Finding and removing ANSI escape sequences. The grammar is that of
   ansi-regex 6.6; termc_regex() expresses the same one as a POSIX pattern. */

#include "internal.h"

#include <stdlib.h>

static int is_two_byte_final(char c) {
    return c != '\0' && strchr("0123456789ABCDEFGHIJKLMNOPRSTZcfghijklmnoqrstuy=><~|}", c) != NULL;
}

static int is_hex(char c) {
    return termc__is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

/* The input ended early. `offset` is where scanning can continue. */
static size_t out_of_input(size_t *resume, size_t offset, size_t length_if_final) {
    if (!resume) return length_if_final;
    *resume = offset;
    return 0;
}

static size_t scan_csi(const char *s, size_t n, size_t from, size_t *resume) {
    size_t i = from;
    if (i == 2 || !termc__is_csi_intermediate(s[i - 1]))
        while (i < n && termc__is_csi_param(s[i])) i++;
    while (i < n && termc__is_csi_intermediate(s[i])) i++;
    if (i == n) return out_of_input(resume, i, 0);
    return termc__is_csi_final(s[i]) ? i + 1 : 0;
}

/* Linux console palette controls, ESC ] R and ESC ] P plus seven hex digits.
   They have a fixed length, but may be followed by a string terminator. */
static size_t scan_palette(const char *s, size_t n, size_t *resume) {
    size_t i = 3;
    if (n < 3) return out_of_input(resume, 2, 0);
    if (s[2] == 'P') {
        while (i < n && i < 10 && is_hex(s[i])) i++;
        if (i < 10) return i == n ? out_of_input(resume, 2, 0) : 0;
    } else if (s[2] != 'R') {
        return 0;
    }
    if (i == n) return out_of_input(resume, 2, i);
    if (s[i] == BEL) return i + 1;
    if (s[i] == ESC || s[i] == C1_LEAD) {
        if (i + 1 == n) return out_of_input(resume, 2, i);
        if (s[i] == ESC ? s[i + 1] == '\\' : s[i + 1] == '\234') return i + 2;
    }
    return i;
}

/* A string terminated by ST or, for OSC, by BEL. Any other escape or C1
   control aborts it, so an unterminated string cannot swallow what follows. */
static size_t scan_string(const char *s, size_t n, size_t from, int is_osc, size_t *resume) {
    size_t fallback = s[0] == ESC && is_two_byte_final(s[1]) ? 2 : 0;
    size_t i;
    for (i = from; i < n; i++) {
        unsigned c1;
        switch (s[i]) {
        case BEL:
            if (is_osc) return i + 1;
            break;
        case '\030': /* CAN */
        case '\032': /* SUB */
            return fallback;
        case ESC:
            if (i + 1 == n) return out_of_input(resume, i, fallback);
            return s[i + 1] == '\\' ? i + 2 : fallback;
        case C1_LEAD:
            if (i + 1 == n) return out_of_input(resume, i, fallback);
            c1 = termc__c1(s, n, i);
            if (c1) return c1 == 0x9C ? i + 2 : fallback;
            break;
        default:
            break;
        }
    }
    return out_of_input(resume, n, fallback);
}

size_t termc__ansi_scan(const char *s, size_t n, size_t *resume) {
    size_t from = resume && *resume > 2 ? *resume : 2; /* every introducer is two bytes */
    size_t length;
    if (resume) *resume = 0;
    if (n == 0 || (s[0] != ESC && s[0] != C1_LEAD)) return 0;
    if (n == 1) return out_of_input(resume, 1, 0);

    if (s[0] == C1_LEAD) {
        switch ((unsigned char)s[1]) {
        case 0x9B:
            return scan_csi(s, n, from, resume);
        case 0x9D:
            return scan_string(s, n, from, 1, resume);
        case 0x90:
        case 0x98:
        case 0x9E:
        case 0x9F:
            return scan_string(s, n, from, 0, resume);
        default:
            return 0;
        }
    }

    switch (s[1]) {
    case '[':
        return scan_csi(s, n, from, resume);
    case ']':
        length = scan_palette(s, n, resume);
        if (length || (resume && *resume)) return length;
        return scan_string(s, n, from, 1, resume);
    case 'P':
    case 'X':
    case '^':
    case '_':
    case 'k':
        return scan_string(s, n, from, 0, resume);
    default:
        break;
    }

    if (termc__is_csi_intermediate(s[1])) {
        size_t i = from;
        while (i < n && termc__is_csi_intermediate(s[i])) i++;
        if (i == n) return out_of_input(resume, i, 0);
        return s[i] >= '0' && s[i] <= '~' ? i + 1 : 0;
    }
    return is_two_byte_final(s[1]) ? 2 : 0;
}

size_t termc_ansi_match(const char *s, size_t len) {
    return termc__ansi_scan(s, termc__len(s, len), NULL);
}

const char *termc_ansi_find(const char *s, size_t len, size_t *match_len) {
    size_t n = termc__len(s, len), i;
    for (i = 0; i < n; i++) {
        if (s[i] == ESC || s[i] == C1_LEAD) {
            size_t m = termc__ansi_scan(s + i, n - i, NULL);
            if (m) {
                if (match_len) *match_len = m;
                return s + i;
            }
        }
    }
    return NULL;
}

int termc_has_ansi(const char *s, size_t len) { return termc_ansi_find(s, len, NULL) != NULL; }

size_t termc_strip_ansi_inplace(char *s, size_t len) {
    size_t n = termc__len(s, len), read = 0, write = 0, m;
    const char *match;
    while ((match = termc_ansi_find(s + read, n - read, &m)) != NULL) {
        size_t text = (size_t)(match - (s + read));
        if (write != read) memmove(s + write, s + read, text);
        write += text;
        read += text + m;
    }
    if (read == 0) return n;
    memmove(s + write, s + read, n - read);
    write += n - read;
    s[write] = '\0';
    return write;
}

char *termc_strip_ansi(const char *s, size_t len, size_t *out_len) {
    size_t n = termc__len(s, len);
    char *copy = n < SIZE_MAX ? malloc(n + 1) : NULL;
    if (!copy) return NULL;
    if (n) memcpy(copy, s, n);
    copy[n] = '\0';
    n = termc_strip_ansi_inplace(copy, n);
    if (out_len) *out_len = n;
    return copy;
}

/* ---- Incremental stripping ---- */

struct termc_stripper {
    termc_write_fn write;
    void *ctx;
    sbuf held;     /* the start of a sequence whose end was not seen yet */
    size_t resume; /* how far `held` was scanned */
};

termc_stripper *termc_stripper_new(termc_write_fn write, void *ctx) {
    termc_stripper *st = calloc(1, sizeof *st);
    if (st) {
        st->write = write;
        st->ctx = ctx;
    }
    return st;
}

void termc_stripper_free(termc_stripper *st) {
    if (st) {
        termc__buf_free(&st->held);
        free(st);
    }
}

/* Write the text in s[0..n). Unless `final`, stop at a sequence that is cut
   off. `*used` is set to the number of bytes dealt with. */
static int strip_chunk(termc_stripper *st, const char *s, size_t n, int final, size_t *used) {
    size_t i = 0, start = 0;
    int status;
    while (i < n) {
        size_t m = 0;
        if (s[i] == ESC || s[i] == C1_LEAD) {
            m = termc__ansi_scan(s + i, n - i, final ? NULL : &st->resume);
            if (!final && st->resume) break;
        }
        if (m) {
            if (i > start && (status = st->write(st->ctx, s + start, i - start)) != 0) return status;
            start = i + m;
        }
        i += m ? m : 1;
    }
    *used = i;
    return i > start ? st->write(st->ctx, s + start, i - start) : 0;
}

int termc_stripper_feed(termc_stripper *st, const char *data, size_t len) {
    size_t n = termc__len(data, len), used = 0;
    int status;
    if (n == 0) return 0;
    if (st->held.len == 0) {
        if ((status = strip_chunk(st, data, n, 0, &used)) != 0) return status;
        termc__buf_append(&st->held, data + used, n - used);
        return st->held.oom ? -1 : 0;
    }
    termc__buf_append(&st->held, data, n);
    if (st->held.oom) return -1;
    if ((status = strip_chunk(st, st->held.data, st->held.len, 0, &used)) != 0) return status;
    st->held.len -= used;
    memmove(st->held.data, st->held.data + used, st->held.len);
    return 0;
}

int termc_stripper_finish(termc_stripper *st) {
    size_t used;
    int status = st->held.oom ? -1 : 0;
    if (status == 0 && st->held.len)
        status = strip_chunk(st, st->held.data, st->held.len, 1, &used);
    termc__buf_free(&st->held);
    st->resume = 0;
    return status;
}

static int write_file(void *ctx, const char *data, size_t len) {
    return fwrite(data, 1, len, (FILE *)ctx) == len ? 0 : -1;
}

int termc_strip_ansi_stream(FILE *in, FILE *out) {
    char chunk[4096];
    int c = 0, status = 0;
    termc_stripper *st = termc_stripper_new(write_file, out);
    if (!st) return -1;
    while (status == 0 && c != EOF) {
        /* Pass on whole lines as they arrive instead of waiting for a full
           buffer, so that this works in the middle of a live pipeline. */
        size_t n = 0;
        while (n < sizeof chunk && (c = getc(in)) != EOF) {
            chunk[n++] = (char)c;
            if (c == '\n') break;
        }
        status = termc_stripper_feed(st, chunk, n);
    }
    if (status == 0) status = termc_stripper_finish(st);
    termc_stripper_free(st);
    return status == 0 && !ferror(in) && fflush(out) == 0 ? 0 : -1;
}
