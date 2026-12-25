/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "internal.h"

#include <limits.h>
#include <stdlib.h>

#include "unicode_tables.h"

void termc_free(void *ptr) { free(ptr); }

const char *termc_version(void) { return TERMC_VERSION; }

const char *termc_unicode_version(void) { return UNICODE_VERSION_STRING; }

int termc__parse_int(const char *s, size_t n, size_t *i) {
    int value = 0;
    if (*i >= n || !termc__is_digit(s[*i])) return -1;
    for (; *i < n && termc__is_digit(s[*i]); ++*i) {
        int digit = s[*i] - '0';
        value = value > (INT_MAX - digit) / 10 ? INT_MAX : value * 10 + digit;
    }
    return value;
}

/* Make room for `extra` more bytes and a NUL. */
static int sbuf_reserve(sbuf *b, size_t extra) {
    size_t cap;
    char *data;
    if (b->oom) return 0;
    if (extra < b->cap - b->len) return 1; /* cap == len == 0 initially */
    if (extra > SIZE_MAX / 2 - b->len) {
        b->oom = 1;
        return 0;
    }
    cap = b->cap ? b->cap * 2 : 64;
    if (cap <= b->len + extra) cap = b->len + extra + 1;
    data = realloc(b->data, cap);
    if (!data) {
        b->oom = 1;
        return 0;
    }
    b->data = data;
    b->cap = cap;
    return 1;
}

void termc__buf_append(sbuf *b, const char *s, size_t n) {
    if (n && sbuf_reserve(b, n)) {
        memcpy(b->data + b->len, s, n);
        b->len += n;
    }
}

void termc__buf_puts(sbuf *b, const char *s) { termc__buf_append(b, s, strlen(s)); }

void termc__buf_putc(sbuf *b, char c) { termc__buf_append(b, &c, 1); }

void termc__buf_put_sgr(sbuf *b, int code) {
    char text[32];
    int n = snprintf(text, sizeof text, "\033[%dm", code);
    termc__buf_append(b, text, (size_t)n);
}

char *termc__buf_finish(sbuf *b, size_t *out_len) {
    if (!sbuf_reserve(b, 0)) {
        termc__buf_free(b);
        return NULL;
    }
    b->data[b->len] = '\0';
    if (out_len) *out_len = b->len;
    return b->data;
}

void termc__buf_free(sbuf *b) {
    free(b->data);
    memset(b, 0, sizeof *b);
}
