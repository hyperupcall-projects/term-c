/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

/* Compare with recorded results of the JavaScript packages.
   Usage: test_parity cases.txt */

#include "cases.h"
#include "termc.h"

static const char *lookup(void *ctx, const char *name) {
    static char values[8][256]; /* several results are in use at once */
    static int slot;
    const char *entry = ctx;
    size_t n = strlen(name);
    while (entry && *entry) {
        const char *end = strchr(entry, '\n');
        size_t length = end ? (size_t)(end - entry) : strlen(entry);
        if (length > n && strncmp(entry, name, n) == 0 && entry[n] == '=') {
            char *copy = values[slot = (slot + 1) % 8];
            memcpy(copy, entry + n + 1, length - n - 1);
            copy[length - n - 1] = '\0';
            return copy;
        }
        entry = end ? end + 1 : NULL;
    }
    return NULL;
}

/* The result as a string to free, or NULL for an unknown operation */
static char *run(const test_case *c, size_t *len) {
    char *out = malloc(4096), *params = NULL;
    const char *s = c->input;
    size_t n = c->input_len, m, a = 0, used = 0;
    long x = 0, y = 0;
    if (!out) exit(2);
    *out = '\0';
    if (strcmp(c->op, "detect") != 0) sscanf(c->params, "%ld %ld", &x, &y);

    if (strcmp(c->op, "has") == 0) {
        sprintf(out, "%d", termc_has_ansi(s, n));
    } else if (strcmp(c->op, "width") == 0) {
        sprintf(out, "%lu", (unsigned long)termc_string_width(s, n, (unsigned)x));
    } else if (strcmp(c->op, "emoji") == 0) {
        const char *match;
        while ((match = termc_emoji_find(s + a, n - a, &m)) != NULL) {
            size_t at = (size_t)(match - s);
            used += (size_t)sprintf(out + used, "%s%lu+%lu", used ? " " : "", (unsigned long)at,
                                    (unsigned long)m);
            a = at + m;
        }
    } else if (strcmp(c->op, "detect") == 0) {
        const char *argv[8];
        termc_detect_options o;
        char *word;
        memset(&o, 0, sizeof o);
        params = c->params;
        o.is_tty = params[0] == '1';
        for (word = strtok(params + 1, " "); word && o.argc < 8; word = strtok(NULL, " "))
            argv[o.argc++] = word;
        o.argv = argv;
        o.get_env = lookup;
        o.get_env_ctx = c->input;
        sprintf(out, "%d %d", (int)termc_supports_color_ex(&o), termc_supports_hyperlinks_ex(&o));
    } else {
        free(out);
        if (strcmp(c->op, "strip") == 0) return termc_strip_ansi(s, n, len);
        if (strcmp(c->op, "slice") == 0)
            return termc_slice_ansi(s, n, (size_t)x, y < 0 ? TERMC_END : (size_t)y, len);
        if (strcmp(c->op, "wrap") == 0) return termc_wrap_ansi(s, n, (size_t)x, (unsigned)y, len);
        return NULL;
    }
    *len = strlen(out);
    return out;
}

int main(int argc, char **argv) {
    test_case c;
    int total = 0, failed = 0;
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) {
        fprintf(stderr, "usage: test_parity cases.txt\n");
        return 2;
    }
    while (next_case(f, &c)) {
        size_t len = 0;
        char *actual;
#ifdef _WIN32
        if (strcmp(c.op, "detect") == 0) continue; /* recorded for Unix */
#endif
        actual = run(&c, &len);
        total++;
        if (!actual || len != c.expected_len || memcmp(actual, c.expected, len) != 0) {
            if (++failed <= 10) {
                printf("%s %s (case %d)\n", c.op, c.params, total);
                print_escaped("input", c.input, c.input_len);
                print_escaped("expected", c.expected, c.expected_len);
                print_escaped("actual", actual ? actual : "", actual ? len : 0);
            }
        }
        termc_free(actual);
    }
    fclose(f);
    printf("parity: %d cases, %d failed\n", total, failed);
    return failed || total == 0;
}
