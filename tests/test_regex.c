/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

/* Check that the POSIX patterns find exactly what the native matchers find.
   Usage: test_regex cases.txt [locale] */

#include <locale.h>
#include <regex.h>

#include "cases.h"
#include "termc.h"

typedef const char *(*find_fn)(const char *s, size_t len, size_t *match_len);

int main(int argc, char **argv) {
    static const struct {
        const char *name;
        termc_regex_kind kind;
        find_fn find;
    } kinds[] = {
        {"ansi", TERMC_REGEX_ANSI, termc_ansi_find},
        {"emoji", TERMC_REGEX_EMOJI, termc_emoji_find},
        {"control", TERMC_REGEX_CONTROL, termc_control_find},
    };
    regex_t re[3];
    test_case c;
    int i, matches = 0, failed = 0;
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) {
        fprintf(stderr, "usage: test_regex cases.txt [locale]\n");
        return 2;
    }
    if (argc > 2 && !setlocale(LC_ALL, argv[2])) {
        printf("regex: locale %s is not available, skipped\n", argv[2]);
        return 77;
    }
    for (i = 0; i < 3; i++) {
        int error = regcomp(&re[i], termc_regex(kinds[i].kind, TERMC_REGEX_CURRENT), REG_EXTENDED);
        if (error) {
            char message[128];
            regerror(error, &re[i], message, sizeof message);
            printf("regcomp %s: %s\n", kinds[i].name, message);
            return 1;
        }
    }
    while (next_case(f, &c)) {
        for (i = 0; i < 3; i++) {
            const char *s = c.input;
            for (;;) {
                regmatch_t m;
                size_t n = 0;
                const char *match = kinds[i].find(s, TERMC_NTS, &n);
                int found = regexec(&re[i], s, 1, &m, 0) == 0;
                if (found != (match != NULL) ||
                    (found && (m.rm_so != match - s || (size_t)(m.rm_eo - m.rm_so) != n))) {
                    if (++failed <= 10) {
                        printf("%s: native %ld+%lu, regex %ld+%ld\n", kinds[i].name,
                               match ? (long)(match - s) : -1L, (unsigned long)n,
                               found ? (long)m.rm_so : -1L, found ? (long)(m.rm_eo - m.rm_so) : 0L);
                        print_escaped("input", s, strlen(s));
                    }
                    break;
                }
                if (!found) break;
                matches++;
                s = match + n;
            }
        }
    }
    fclose(f);
    for (i = 0; i < 3; i++) regfree(&re[i]);
    printf("regex (%s): %d matches, %d failed\n", argc > 2 ? argv[2] : "C", matches, failed);
    return failed || matches == 0;
}
