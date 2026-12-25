/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

/* Reader for tests/parity/cases.txt */
#ifndef CASES_H
#define CASES_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct test_case {
    char *op, *params, *input, *expected;
    size_t input_len, expected_len;
} test_case;

/* Undo \xHH escapes in place; returns the new length. */
static size_t unescape(char *s) {
    char *out = s, *start = s;
    while (*s) {
        if (s[0] == '\\' && s[1] == 'x') {
            char hex[3];
            hex[0] = s[2];
            hex[1] = s[3];
            hex[2] = '\0';
            *out++ = (char)strtol(hex, NULL, 16);
            s += 4;
        } else {
            *out++ = *s++;
        }
    }
    *out = '\0';
    return (size_t)(out - start);
}

/* The fields point into a static buffer. Returns 0 at the end of the file. */
static int next_case(FILE *f, test_case *c) {
    static char line[1 << 16];
    char *fields[4];
    int i;
    if (!fgets(line, sizeof line, f)) return 0;
    line[strcspn(line, "\r\n")] = '\0';
    fields[0] = line;
    for (i = 1; i < 4; i++) {
        char *tab = strchr(fields[i - 1], '\t');
        if (!tab) {
            fprintf(stderr, "malformed case: %s\n", line);
            exit(2);
        }
        *tab = '\0';
        fields[i] = tab + 1;
    }
    c->op = fields[0];
    c->params = fields[1];
    c->input = fields[2];
    c->expected = fields[3];
    c->input_len = unescape(c->input);
    c->expected_len = unescape(c->expected);
    return 1;
}

static void print_escaped(const char *label, const char *s, size_t n) {
    size_t i;
    printf("  %-8s \"", label);
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c >= 0x20 && c < 0x7F && c != '\\') putchar(c);
        else printf("\\x%02x", c);
    }
    printf("\"\n");
}

#endif
