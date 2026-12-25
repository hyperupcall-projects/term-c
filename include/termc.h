/*
 * termc - terminal string styling, measuring and slicing for C and C++.
 *
 * SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 *
 * Conventions
 *   - Strings are UTF-8. Invalid bytes are never dropped or rewritten; they
 *     are measured like U+FFFD, the character terminals show for them.
 *   - Every (s, len) pair accepts TERMC_NTS as `len` for a NUL-terminated `s`.
 *     With an explicit length, `s` may contain NUL bytes.
 *   - Functions returning `char *` return a new NUL-terminated string to be
 *     released with termc_free(), or NULL when out of memory. `out_len`, when
 *     not NULL, receives its length.
 *   - There is no global state. Everything is safe to call from any thread,
 *     except that terminal detection reads the environment.
 */
#ifndef TERMC_H
#define TERMC_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define TERMC_VERSION_MAJOR 0
#define TERMC_VERSION_MINOR 1
#define TERMC_VERSION_PATCH 0
#define TERMC_VERSION "0.1.0"

/* Define TERMC_SHARED when using termc as a Windows DLL. The CMake, Meson and
   pkg-config files do this for you. */
#if defined(_WIN32) && defined(TERMC_SHARED)
#  ifdef TERMC_BUILDING
#    define TERMC_API __declspec(dllexport)
#  else
#    define TERMC_API __declspec(dllimport)
#  endif
#elif defined(__GNUC__) && defined(TERMC_BUILDING)
#  define TERMC_API __attribute__((visibility("default")))
#else
#  define TERMC_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Length argument: `s` is NUL-terminated. */
#define TERMC_NTS ((size_t)-1)

TERMC_API void termc_free(void *ptr);
TERMC_API const char *termc_version(void);
/* Version of the Unicode data in use, such as "18.0.0". */
TERMC_API const char *termc_unicode_version(void);

/* ------------------------------------------------------------------------ */
/* Styles (ansi-styles)                                                     */
/* ------------------------------------------------------------------------ */

/* String literals for compile-time concatenation:
     puts(TERMC_SGR_BOLD "important" TERMC_SGR_BOLD_OFF);                   */
#define TERMC_SGR_RESET                     "\033[0m"
#define TERMC_SGR_BOLD                      "\033[1m"
#define TERMC_SGR_DIM                       "\033[2m"
#define TERMC_SGR_ITALIC                    "\033[3m"
#define TERMC_SGR_UNDERLINE                 "\033[4m"
#define TERMC_SGR_UNDERLINE_DOUBLE          "\033[4:2m"
#define TERMC_SGR_UNDERLINE_CURLY           "\033[4:3m"
#define TERMC_SGR_UNDERLINE_DOTTED          "\033[4:4m"
#define TERMC_SGR_UNDERLINE_DASHED          "\033[4:5m"
#define TERMC_SGR_OVERLINE                  "\033[53m"
#define TERMC_SGR_INVERSE                   "\033[7m"
#define TERMC_SGR_HIDDEN                    "\033[8m"
#define TERMC_SGR_STRIKETHROUGH             "\033[9m"
#define TERMC_SGR_BLACK                     "\033[30m"
#define TERMC_SGR_RED                       "\033[31m"
#define TERMC_SGR_GREEN                     "\033[32m"
#define TERMC_SGR_YELLOW                    "\033[33m"
#define TERMC_SGR_BLUE                      "\033[34m"
#define TERMC_SGR_MAGENTA                   "\033[35m"
#define TERMC_SGR_CYAN                      "\033[36m"
#define TERMC_SGR_WHITE                     "\033[37m"
#define TERMC_SGR_BLACK_BRIGHT              "\033[90m"
#define TERMC_SGR_RED_BRIGHT                "\033[91m"
#define TERMC_SGR_GREEN_BRIGHT              "\033[92m"
#define TERMC_SGR_YELLOW_BRIGHT             "\033[93m"
#define TERMC_SGR_BLUE_BRIGHT               "\033[94m"
#define TERMC_SGR_MAGENTA_BRIGHT            "\033[95m"
#define TERMC_SGR_CYAN_BRIGHT               "\033[96m"
#define TERMC_SGR_WHITE_BRIGHT              "\033[97m"
#define TERMC_SGR_BG_BLACK                  "\033[40m"
#define TERMC_SGR_BG_RED                    "\033[41m"
#define TERMC_SGR_BG_GREEN                  "\033[42m"
#define TERMC_SGR_BG_YELLOW                 "\033[43m"
#define TERMC_SGR_BG_BLUE                   "\033[44m"
#define TERMC_SGR_BG_MAGENTA                "\033[45m"
#define TERMC_SGR_BG_CYAN                   "\033[46m"
#define TERMC_SGR_BG_WHITE                  "\033[47m"
#define TERMC_SGR_BG_BLACK_BRIGHT           "\033[100m"
#define TERMC_SGR_BG_RED_BRIGHT             "\033[101m"
#define TERMC_SGR_BG_GREEN_BRIGHT           "\033[102m"
#define TERMC_SGR_BG_YELLOW_BRIGHT          "\033[103m"
#define TERMC_SGR_BG_BLUE_BRIGHT            "\033[104m"
#define TERMC_SGR_BG_MAGENTA_BRIGHT         "\033[105m"
#define TERMC_SGR_BG_CYAN_BRIGHT            "\033[106m"
#define TERMC_SGR_BG_WHITE_BRIGHT           "\033[107m"
#define TERMC_SGR_UNDERLINE_BLACK           "\033[58;5;0m"
#define TERMC_SGR_UNDERLINE_RED             "\033[58;5;1m"
#define TERMC_SGR_UNDERLINE_GREEN           "\033[58;5;2m"
#define TERMC_SGR_UNDERLINE_YELLOW          "\033[58;5;3m"
#define TERMC_SGR_UNDERLINE_BLUE            "\033[58;5;4m"
#define TERMC_SGR_UNDERLINE_MAGENTA         "\033[58;5;5m"
#define TERMC_SGR_UNDERLINE_CYAN            "\033[58;5;6m"
#define TERMC_SGR_UNDERLINE_WHITE           "\033[58;5;7m"
#define TERMC_SGR_UNDERLINE_BLACK_BRIGHT    "\033[58;5;8m"
#define TERMC_SGR_UNDERLINE_RED_BRIGHT      "\033[58;5;9m"
#define TERMC_SGR_UNDERLINE_GREEN_BRIGHT    "\033[58;5;10m"
#define TERMC_SGR_UNDERLINE_YELLOW_BRIGHT   "\033[58;5;11m"
#define TERMC_SGR_UNDERLINE_BLUE_BRIGHT     "\033[58;5;12m"
#define TERMC_SGR_UNDERLINE_MAGENTA_BRIGHT  "\033[58;5;13m"
#define TERMC_SGR_UNDERLINE_CYAN_BRIGHT     "\033[58;5;14m"
#define TERMC_SGR_UNDERLINE_WHITE_BRIGHT    "\033[58;5;15m"
#define TERMC_SGR_BOLD_OFF            "\033[22m" /* also ends dim */
#define TERMC_SGR_DIM_OFF             "\033[22m" /* also ends bold */
#define TERMC_SGR_ITALIC_OFF          "\033[23m"
#define TERMC_SGR_UNDERLINE_OFF       "\033[24m"
#define TERMC_SGR_OVERLINE_OFF        "\033[55m"
#define TERMC_SGR_INVERSE_OFF         "\033[27m"
#define TERMC_SGR_HIDDEN_OFF          "\033[28m"
#define TERMC_SGR_STRIKETHROUGH_OFF   "\033[29m"
#define TERMC_SGR_FG_OFF              "\033[39m"
#define TERMC_SGR_BG_OFF              "\033[49m"
#define TERMC_SGR_UNDERLINE_COLOR_OFF "\033[59m"

/* X(enumerator, name, SGR parameters that open it, SGR code that closes it) */
#define TERMC_STYLE_LIST(X) \
    X(RESET,                    "reset",                  "0",       0) \
    X(BOLD,                     "bold",                   "1",       22) \
    X(DIM,                      "dim",                    "2",       22) \
    X(ITALIC,                   "italic",                 "3",       23) \
    X(UNDERLINE,                "underline",              "4",       24) \
    X(UNDERLINE_DOUBLE,         "underlineDouble",        "4:2",     24) \
    X(UNDERLINE_CURLY,          "underlineCurly",         "4:3",     24) \
    X(UNDERLINE_DOTTED,         "underlineDotted",        "4:4",     24) \
    X(UNDERLINE_DASHED,         "underlineDashed",        "4:5",     24) \
    X(OVERLINE,                 "overline",               "53",      55) \
    X(INVERSE,                  "inverse",                "7",       27) \
    X(HIDDEN,                   "hidden",                 "8",       28) \
    X(STRIKETHROUGH,            "strikethrough",          "9",       29) \
    X(BLACK,                    "black",                  "30",      39) \
    X(RED,                      "red",                    "31",      39) \
    X(GREEN,                    "green",                  "32",      39) \
    X(YELLOW,                   "yellow",                 "33",      39) \
    X(BLUE,                     "blue",                   "34",      39) \
    X(MAGENTA,                  "magenta",                "35",      39) \
    X(CYAN,                     "cyan",                   "36",      39) \
    X(WHITE,                    "white",                  "37",      39) \
    X(BLACK_BRIGHT,             "blackBright",            "90",      39) \
    X(RED_BRIGHT,               "redBright",              "91",      39) \
    X(GREEN_BRIGHT,             "greenBright",            "92",      39) \
    X(YELLOW_BRIGHT,            "yellowBright",           "93",      39) \
    X(BLUE_BRIGHT,              "blueBright",             "94",      39) \
    X(MAGENTA_BRIGHT,           "magentaBright",          "95",      39) \
    X(CYAN_BRIGHT,              "cyanBright",             "96",      39) \
    X(WHITE_BRIGHT,             "whiteBright",            "97",      39) \
    X(BG_BLACK,                 "bgBlack",                "40",      49) \
    X(BG_RED,                   "bgRed",                  "41",      49) \
    X(BG_GREEN,                 "bgGreen",                "42",      49) \
    X(BG_YELLOW,                "bgYellow",               "43",      49) \
    X(BG_BLUE,                  "bgBlue",                 "44",      49) \
    X(BG_MAGENTA,               "bgMagenta",              "45",      49) \
    X(BG_CYAN,                  "bgCyan",                 "46",      49) \
    X(BG_WHITE,                 "bgWhite",                "47",      49) \
    X(BG_BLACK_BRIGHT,          "bgBlackBright",          "100",     49) \
    X(BG_RED_BRIGHT,            "bgRedBright",            "101",     49) \
    X(BG_GREEN_BRIGHT,          "bgGreenBright",          "102",     49) \
    X(BG_YELLOW_BRIGHT,         "bgYellowBright",         "103",     49) \
    X(BG_BLUE_BRIGHT,           "bgBlueBright",           "104",     49) \
    X(BG_MAGENTA_BRIGHT,        "bgMagentaBright",        "105",     49) \
    X(BG_CYAN_BRIGHT,           "bgCyanBright",           "106",     49) \
    X(BG_WHITE_BRIGHT,          "bgWhiteBright",          "107",     49) \
    X(UNDERLINE_BLACK,          "underlineBlack",         "58;5;0",  59) \
    X(UNDERLINE_RED,            "underlineRed",           "58;5;1",  59) \
    X(UNDERLINE_GREEN,          "underlineGreen",         "58;5;2",  59) \
    X(UNDERLINE_YELLOW,         "underlineYellow",        "58;5;3",  59) \
    X(UNDERLINE_BLUE,           "underlineBlue",          "58;5;4",  59) \
    X(UNDERLINE_MAGENTA,        "underlineMagenta",       "58;5;5",  59) \
    X(UNDERLINE_CYAN,           "underlineCyan",          "58;5;6",  59) \
    X(UNDERLINE_WHITE,          "underlineWhite",         "58;5;7",  59) \
    X(UNDERLINE_BLACK_BRIGHT,   "underlineBlackBright",   "58;5;8",  59) \
    X(UNDERLINE_RED_BRIGHT,     "underlineRedBright",     "58;5;9",  59) \
    X(UNDERLINE_GREEN_BRIGHT,   "underlineGreenBright",   "58;5;10", 59) \
    X(UNDERLINE_YELLOW_BRIGHT,  "underlineYellowBright",  "58;5;11", 59) \
    X(UNDERLINE_BLUE_BRIGHT,    "underlineBlueBright",    "58;5;12", 59) \
    X(UNDERLINE_MAGENTA_BRIGHT, "underlineMagentaBright", "58;5;13", 59) \
    X(UNDERLINE_CYAN_BRIGHT,    "underlineCyanBright",    "58;5;14", 59) \
    X(UNDERLINE_WHITE_BRIGHT,   "underlineWhiteBright",   "58;5;15", 59)

typedef enum termc_style {
#define TERMC_STYLE_ENUM(id, name, open, close) TERMC_##id,
    TERMC_STYLE_LIST(TERMC_STYLE_ENUM)
#undef TERMC_STYLE_ENUM
    TERMC_STYLE_COUNT
} termc_style;

/* Escape sequences that start and end a style; "" for an invalid style. */
TERMC_API const char *termc_style_open(termc_style style);
TERMC_API const char *termc_style_close(termc_style style);
/* The ansi-styles name, such as "bgRedBright"; NULL for an invalid style. */
TERMC_API const char *termc_style_name(termc_style style);
/* Look up a style by that name ("gray" and "grey" work as in ansi-styles).
   Returns 1 and sets `*style`, or returns 0. */
TERMC_API int termc_style_from_name(const char *name, termc_style *style);
/* The SGR code that ends the style started by `sgr_code` (31 -> 39), or -1. */
TERMC_API int termc_sgr_close_code(int sgr_code);

typedef enum termc_layer {
    TERMC_FOREGROUND,
    TERMC_BACKGROUND,
    TERMC_UNDERLINE_COLOR
} termc_layer;

/* Large enough for any sequence written by the three functions below. */
#define TERMC_COLOR_BUFSIZE 24

/* Write the sequence that selects a color into `buf` and return `buf`.
   `code` is a foreground SGR code: 30-37 or 90-97. */
TERMC_API char *termc_color_ansi16(char buf[TERMC_COLOR_BUFSIZE], termc_layer layer, int code);
TERMC_API char *termc_color_ansi256(char buf[TERMC_COLOR_BUFSIZE], termc_layer layer, uint8_t index);
TERMC_API char *termc_color_rgb(char buf[TERMC_COLOR_BUFSIZE], termc_layer layer,
                                uint8_t red, uint8_t green, uint8_t blue);
/* The sequence that restores the default color of a layer. */
TERMC_API const char *termc_color_close(termc_layer layer);

/* Downsample colors for terminals that support fewer of them. */
TERMC_API uint8_t termc_rgb_to_ansi256(uint8_t red, uint8_t green, uint8_t blue);
TERMC_API int termc_ansi256_to_ansi16(uint8_t index);
TERMC_API int termc_rgb_to_ansi16(uint8_t red, uint8_t green, uint8_t blue);
/* Parse "#rrggbb" or "#rgb", with or without "#". Returns 0 if invalid. */
TERMC_API int termc_hex_to_rgb(const char *hex, uint8_t rgb[3]);

/* ------------------------------------------------------------------------ */
/* ANSI escape sequences (has-ansi, strip-ansi)                             */
/* ------------------------------------------------------------------------ */

/* Length in bytes of the escape sequence that starts exactly at `s`, or 0.
   Recognizes CSI, OSC, DCS, SOS, PM, APC and two-byte escapes, with 7-bit
   introducers or with C1 controls encoded as UTF-8. */
TERMC_API size_t termc_ansi_match(const char *s, size_t len);
/* First escape sequence in `s`, or NULL. `match_len` may be NULL. */
TERMC_API const char *termc_ansi_find(const char *s, size_t len, size_t *match_len);
TERMC_API int termc_has_ansi(const char *s, size_t len);

TERMC_API char *termc_strip_ansi(const char *s, size_t len, size_t *out_len);
/* Strip without allocating. Returns the new length. Writes a terminating NUL
   when `len` is TERMC_NTS or when anything was removed. */
TERMC_API size_t termc_strip_ansi_inplace(char *s, size_t len);

/* Incremental stripping, for input that arrives in arbitrary chunks. */
typedef struct termc_stripper termc_stripper;
/* Receives output. Return 0 to continue; anything else aborts. */
typedef int (*termc_write_fn)(void *ctx, const char *data, size_t len);

TERMC_API termc_stripper *termc_stripper_new(termc_write_fn write, void *ctx);
/* Return 0, -1 when out of memory, or the nonzero value `write` returned.
   A sequence cut off at the end of a chunk is held back until it completes. */
TERMC_API int termc_stripper_feed(termc_stripper *stripper, const char *data, size_t len);
/* Flush what is held back and reset the stripper for reuse. */
TERMC_API int termc_stripper_finish(termc_stripper *stripper);
TERMC_API void termc_stripper_free(termc_stripper *stripper);
/* Copy `in` to `out` until end of file. Returns 0, or -1 on error. */
TERMC_API int termc_strip_ansi_stream(FILE *in, FILE *out);

/* ------------------------------------------------------------------------ */
/* Measuring, slicing and wrapping (string-width, slice-ansi, wrap-ansi)    */
/* ------------------------------------------------------------------------ */

enum {
    /* Count East Asian Ambiguous characters as two columns, not one. */
    TERMC_WIDTH_AMBIGUOUS_WIDE = 1 << 0,
    /* Measure escape sequences as if they were text. */
    TERMC_WIDTH_COUNT_ANSI = 1 << 1
};

/* Terminal columns `s` occupies. `flags` is 0 or TERMC_WIDTH_* values. */
TERMC_API size_t termc_string_width(const char *s, size_t len, unsigned flags);

/* `end` argument: slice to the end of the string. */
#define TERMC_END ((size_t)-1)

/* The part of `s` between two columns, never splitting a character. Styles
   and hyperlinks active in the slice are opened and closed within it. */
TERMC_API char *termc_slice_ansi(const char *s, size_t len, size_t start, size_t end,
                                 size_t *out_len);

enum {
    /* Break words longer than a row, so that no row exceeds `columns`. */
    TERMC_WRAP_HARD = 1 << 0,
    /* Fill every row completely, breaking words anywhere. */
    TERMC_WRAP_NO_WORD_WRAP = 1 << 1,
    /* Keep the spaces at the start and end of rows. */
    TERMC_WRAP_NO_TRIM = 1 << 2
};

/* Word-wrap to `columns` (at least 1). `flags` is 0 or TERMC_WRAP_* values.
   Styles and hyperlinks are closed before each line break and reopened after
   it. Tabs become spaces and "\r\n" becomes "\n". */
TERMC_API char *termc_wrap_ansi(const char *s, size_t len, size_t columns, unsigned flags,
                                size_t *out_len);

/* ------------------------------------------------------------------------ */
/* Emoji and control characters (emoji-regex, control-regex)                */
/* ------------------------------------------------------------------------ */

/* Length in bytes of the longest emoji sequence that starts exactly at `s`,
   or 0. Covers every sequence in Unicode's emoji-test.txt, including those
   with missing variation selectors and text-style characters such as U+00A9. */
TERMC_API size_t termc_emoji_match(const char *s, size_t len);
TERMC_API const char *termc_emoji_find(const char *s, size_t len, size_t *match_len);

/* Control characters: C0 (U+0000-U+001F), DEL and C1 (U+0080-U+009F). */
TERMC_API size_t termc_control_match(const char *s, size_t len);
TERMC_API const char *termc_control_find(const char *s, size_t len, size_t *match_len);
/* Remove control characters except those in the string `keep`, for example
   "\n\t"; NULL keeps none. To sanitize a log, strip ANSI sequences first. */
TERMC_API char *termc_strip_control(const char *s, size_t len, const char *keep,
                                    size_t *out_len);

/* ------------------------------------------------------------------------ */
/* Patterns for the C library's <regex.h>                                   */
/* ------------------------------------------------------------------------ */

typedef enum termc_regex_kind {
    TERMC_REGEX_ANSI,
    TERMC_REGEX_EMOJI,
    TERMC_REGEX_CONTROL
} termc_regex_kind;

typedef enum termc_regex_locale {
    TERMC_REGEX_CURRENT, /* pick by the current LC_CTYPE, as regcomp() does */
    TERMC_REGEX_BYTES,   /* "C" and other single-byte locales */
    TERMC_REGEX_UTF8     /* UTF-8 locales */
} termc_regex_locale;

/* A POSIX extended regular expression matching the same UTF-8 text as the
   functions above:

     regex_t re;
     regcomp(&re, termc_regex(TERMC_REGEX_ANSI, TERMC_REGEX_CURRENT), REG_EXTENDED);

   Call setlocale() first, if at all. The whole match is group 0; the other
   groups are an implementation detail. regexec() cannot see NUL bytes.
   Returns NULL for invalid arguments. */
TERMC_API const char *termc_regex(termc_regex_kind kind, termc_regex_locale locale);

/* ------------------------------------------------------------------------ */
/* Terminal capabilities (supports-color, supports-hyperlinks)              */
/* ------------------------------------------------------------------------ */

typedef enum termc_color_level {
    TERMC_COLOR_NONE = 0,
    TERMC_COLOR_BASIC = 1,    /* 16 colors */
    TERMC_COLOR_256 = 2,
    TERMC_COLOR_TRUECOLOR = 3 /* 24-bit */
} termc_color_level;

/* Based on the environment and on whether `stream` is a terminal. */
TERMC_API termc_color_level termc_supports_color(FILE *stream);
TERMC_API int termc_supports_hyperlinks(FILE *stream);

typedef struct termc_detect_options {
    /* Whether the output is a terminal. */
    int is_tty;
    /* Command line to search for flags such as --no-color, --color=256 and
       --no-hyperlink. A C library cannot find these itself: pass the
       arguments of main(), or 0 and NULL to ignore flags. */
    int argc;
    const char *const *argv;
    /* Replacement for getenv(), or NULL. */
    const char *(*get_env)(void *ctx, const char *name);
    void *get_env_ctx;
} termc_detect_options;

TERMC_API termc_color_level termc_supports_color_ex(const termc_detect_options *options);
TERMC_API int termc_supports_hyperlinks_ex(const termc_detect_options *options);

#ifdef __cplusplus
}
#endif

#endif
