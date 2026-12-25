/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

/* A tour of termc. Build with:
     cc examples/demo.c -Iinclude build/make/libtermc.a -o demo */

#include <stdio.h>

#include <termc.h>

int main(int argc, char **argv) {
    termc_detect_options detect = {0};
    char color[TERMC_COLOR_BUFSIZE];
    char *text, *slice;

    /* Pick the best form of a color that the terminal supports. Passing argv
       makes --color and --no-color work. */
    detect.is_tty = 1;
    detect.argc = argc;
    detect.argv = (const char *const *)argv;
    switch (termc_supports_color_ex(&detect)) {
    case TERMC_COLOR_TRUECOLOR:
        termc_color_rgb(color, TERMC_FOREGROUND, 255, 136, 0);
        break;
    case TERMC_COLOR_256:
        termc_color_ansi256(color, TERMC_FOREGROUND, termc_rgb_to_ansi256(255, 136, 0));
        break;
    case TERMC_COLOR_BASIC:
        termc_color_ansi16(color, TERMC_FOREGROUND, termc_rgb_to_ansi16(255, 136, 0));
        break;
    default:
        color[0] = '\0';
    }
    printf("%stermc%s supports %s hyperlinks here\n", color, *color ? TERMC_SGR_FG_OFF : "",
           termc_supports_hyperlinks_ex(&detect) ? "clickable" : "no");

    /* Wrap styled text; styles are closed and reopened around line breaks. */
    text = termc_wrap_ansi("The quick brown " TERMC_SGR_RED "fox jumped over" TERMC_SGR_FG_OFF
                           " the lazy " TERMC_SGR_GREEN "dog \360\237\220\225 and ran away."
                           TERMC_SGR_FG_OFF, TERMC_NTS, 20, 0, NULL);
    if (!text) return 1;
    puts(text);

    slice = termc_slice_ansi(text, TERMC_NTS, 4, 9, NULL);
    if (slice) printf("columns 4-9: %s (%lu wide)\n", slice,
                      (unsigned long)termc_string_width(slice, TERMC_NTS, 0));
    termc_free(slice);
    termc_free(text);
    return 0;
}
