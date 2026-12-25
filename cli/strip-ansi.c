/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

/* strip-ansi: remove ANSI escape sequences from an argument or from stdin. */

#ifndef _WIN32
#  define _POSIX_C_SOURCE 200809L /* fileno() */
#endif

#include <stdio.h>
#include <string.h>

#include <termc.h>

#ifdef _WIN32
#  include <fcntl.h>
#  include <io.h>
#  define isatty _isatty
#  define fileno _fileno
#else
#  include <unistd.h>
#endif

static const char usage[] =
    "Usage\n"
    "  $ strip-ansi <text>\n"
    "  $ echo <text> | strip-ansi\n"
    "\n"
    "Example\n"
    "  $ ls --color | strip-ansi\n";

int main(int argc, char **argv) {
    int i = 1;
    if (argc > 1 && strcmp(argv[1], "--help") == 0) {
        fputs(usage, stdout);
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--version") == 0) {
        puts(termc_version());
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--") == 0) i++;

#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    if (i < argc) {
        size_t n = termc_strip_ansi_inplace(argv[i], TERMC_NTS);
        if (fwrite(argv[i], 1, n, stdout) != n || fflush(stdout) != 0) {
            perror("strip-ansi");
            return 1;
        }
        return 0;
    }
    if (isatty(fileno(stdin))) {
        fputs("Input required\n", stderr);
        return 1;
    }
    if (termc_strip_ansi_stream(stdin, stdout) != 0) {
        perror("strip-ansi");
        return 1;
    }
    return 0;
}
