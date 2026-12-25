/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

/* Unit tests for what tests/parity does not cover. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "termc.h"

static int checks, failures;

static void check(int ok, const char *what, int line) {
    checks++;
    if (!ok) {
        failures++;
        printf("test_termc.c:%d: failed: %s\n", line, what);
    }
}
#define CHECK(condition) check(!!(condition), #condition, __LINE__)
#define CHECK_STR(actual, expected) check(strcmp(actual, expected) == 0, #actual " == " #expected, __LINE__)

/* Compare a string from the library and free it. */
static void check_owned(char *actual, const char *expected, const char *what, int line) {
    check(actual && strcmp(actual, expected) == 0, what, line);
    termc_free(actual);
}
#define CHECK_OWNED(actual, expected) check_owned(actual, expected, #actual, __LINE__)

static void test_styles(void) {
    char buf[TERMC_COLOR_BUFSIZE];
    termc_style style;
    uint8_t rgb[3];
    int i;
    CHECK_STR(termc_style_open(TERMC_BOLD), TERMC_SGR_BOLD);
    CHECK_STR(termc_style_close(TERMC_BOLD), "\033[22m");
    CHECK_STR(termc_style_open(TERMC_UNDERLINE_CURLY), "\033[4:3m");
    CHECK_STR(termc_style_open((termc_style)-1), "");
    CHECK(termc_style_name(TERMC_STYLE_COUNT) == NULL);
    for (i = 0; i < TERMC_STYLE_COUNT; i++)
        CHECK(termc_style_from_name(termc_style_name((termc_style)i), &style) && (int)style == i);
    CHECK(termc_style_from_name("bgGrey", &style) && style == TERMC_BG_BLACK_BRIGHT);
    CHECK(!termc_style_from_name("nope", &style));
    CHECK(termc_sgr_close_code(31) == 39);
    CHECK(termc_sgr_close_code(73) == -1);

    CHECK_STR(termc_color_ansi16(buf, TERMC_FOREGROUND, 31), "\033[31m");
    CHECK_STR(termc_color_ansi16(buf, TERMC_BACKGROUND, 91), "\033[101m");
    CHECK_STR(termc_color_ansi16(buf, TERMC_UNDERLINE_COLOR, 91), "\033[58;5;9m");
    CHECK_STR(termc_color_ansi256(buf, TERMC_BACKGROUND, 200), "\033[48;5;200m");
    CHECK_STR(termc_color_rgb(buf, TERMC_UNDERLINE_COLOR, 255, 255, 255), "\033[58;2;255;255;255m");
    CHECK_STR(termc_color_close(TERMC_UNDERLINE_COLOR), "\033[59m");

    CHECK(termc_rgb_to_ansi256(255, 136, 0) == 214);
    CHECK(termc_rgb_to_ansi256(128, 128, 128) == 244);
    CHECK(termc_ansi256_to_ansi16(196) == 91);
    CHECK(termc_rgb_to_ansi16(0, 0, 0) == 30);
    CHECK(termc_hex_to_rgb("#f80", rgb) && rgb[0] == 0xFF && rgb[1] == 0x88 && rgb[2] == 0);
    CHECK(termc_hex_to_rgb("C0FFEE", rgb) && rgb[0] == 0xC0 && rgb[1] == 0xFF && rgb[2] == 0xEE);
    CHECK(!termc_hex_to_rgb("#ff", rgb) && !termc_hex_to_rgb("gggggg", rgb) && !termc_hex_to_rgb("", rgb));
}

static void test_ansi(void) {
    char text[] = "\033[1mbold\033[22m";
    char plain[] = {'a', 'b'}; /* not NUL-terminated */
    size_t n = 0;
    CHECK(termc_has_ansi("\033[4mx", TERMC_NTS));
    CHECK(!termc_has_ansi("x[4m", TERMC_NTS));
    CHECK(!termc_has_ansi("\033[4m", 3)); /* only part of it is in range */
    CHECK(termc_ansi_match("\033]8;;http://x\007link", TERMC_NTS) == 14);
    CHECK(termc_ansi_match("\302\23331m", TERMC_NTS) == 5);
    CHECK(termc_ansi_find("ab\033[0m", TERMC_NTS, &n) != NULL && n == 4);
    CHECK_OWNED(termc_strip_ansi("\033[31mred\033[39m", TERMC_NTS, &n), "red");
    CHECK(n == 3);
    CHECK_OWNED(termc_strip_ansi("", TERMC_NTS, NULL), "");
    CHECK_OWNED(termc_strip_ansi(NULL, 0, NULL), "");
    CHECK(termc_strip_ansi_inplace(text, TERMC_NTS) == 4);
    CHECK_STR(text, "bold");
    CHECK(termc_strip_ansi_inplace(plain, 2) == 2);
}

typedef struct output {
    char data[512];
    size_t len;
    int abort_with;
} output;

static int collect(void *ctx, const char *data, size_t len) {
    output *out = ctx;
    if (out->abort_with) return out->abort_with;
    if (out->len + len > sizeof out->data) return 99;
    memcpy(out->data + out->len, data, len);
    out->len += len;
    return 0;
}

/* However the input is cut, the result is the same as without cuts. */
static void test_stripper(void) {
    static const char *const inputs[] = {
        "a\033[31mred\033[39m b",
        "\033]8;id=1;http://\303\251/\033\\link\033]8;;\007 \302\243 \302\2331m \302\235x\302\234.",
        "\033]P1234567\007x\033]P1234567x\033]R\033\\y\033]Rz\033]P12\007w",
        "\033P1$r\033\\x\033Pq\033[0m\033_apc\302\234\033#8\033(B\0337",
        "unterminated \033]8;;http://x",
        "unterminated \033[38;5",
        "\033", "\302", "\033]R\033", "\033]R", "\033P", "\033  ",
    };
    size_t i, first, second;
    for (i = 0; i < sizeof inputs / sizeof *inputs; i++) {
        const char *s = inputs[i];
        size_t n = strlen(s), expected_len;
        char *expected = termc_strip_ansi(s, n, &expected_len);
        for (first = 0; first <= n; first++) {
            for (second = first; second <= n; second++) {
                output out = {{0}, 0, 0};
                termc_stripper *st = termc_stripper_new(collect, &out);
                CHECK(termc_stripper_feed(st, s, first) == 0);
                CHECK(termc_stripper_feed(st, s + first, second - first) == 0);
                CHECK(termc_stripper_feed(st, s + second, n - second) == 0);
                CHECK(termc_stripper_finish(st) == 0);
                CHECK(out.len == expected_len && memcmp(out.data, expected, out.len) == 0);
                termc_stripper_free(st);
            }
        }
        termc_free(expected);
    }
    {
        output out = {{0}, 0, 7};
        termc_stripper *st = termc_stripper_new(collect, &out);
        CHECK(termc_stripper_feed(st, "x", 1) == 7);
        termc_stripper_free(st);
        termc_stripper_free(NULL);
    }
}

static void test_width(void) {
    CHECK(termc_string_width("", TERMC_NTS, 0) == 0);
    CHECK(termc_string_width(NULL, 0, 0) == 0);
    CHECK(termc_string_width("\033[1mabc\033[22m", TERMC_NTS, 0) == 3);
    CHECK(termc_string_width("\033[1m", TERMC_NTS, TERMC_WIDTH_COUNT_ANSI) == 3);
    CHECK(termc_string_width("\345\217\244", TERMC_NTS, 0) == 2);  /* CJK */
    CHECK(termc_string_width("e\314\201", TERMC_NTS, 0) == 1);     /* combining accent */
    CHECK(termc_string_width("\302\261", TERMC_NTS, 0) == 1);      /* plus-minus */
    CHECK(termc_string_width("\302\261", TERMC_NTS, TERMC_WIDTH_AMBIGUOUS_WIDE) == 2);
    /* woman, ZWJ, rocket, with an escape sequence inside of the cluster */
    CHECK(termc_string_width("\360\237\221\251\033[1m\342\200\215\360\237\232\200", TERMC_NTS, 0) == 2);
    /* one replacement character per ill-formed sequence */
    CHECK(termc_string_width("\377", TERMC_NTS, 0) == 1);
    CHECK(termc_string_width("\360\237\221", TERMC_NTS, 0) == 1);  /* truncated */
    CHECK(termc_string_width("\355\240\200", TERMC_NTS, 0) == 3);  /* surrogate */
    CHECK(termc_string_width("\300\200", TERMC_NTS, 0) == 2);      /* overlong */
}

static void test_slice(void) {
    CHECK_OWNED(termc_slice_ansi("\033[31mhello world\033[39m", TERMC_NTS, 6, TERMC_END, NULL),
                "\033[31mworld\033[39m");
    CHECK_OWNED(termc_slice_ansi("\033[31mhello\033[39m", TERMC_NTS, 1, 3, NULL), "\033[31mel\033[39m");
    CHECK_OWNED(termc_slice_ansi("abc", TERMC_NTS, 2, 2, NULL), "");
    CHECK_OWNED(termc_slice_ansi("abc", TERMC_NTS, 9, 20, NULL), "");
    CHECK_OWNED(termc_slice_ansi(NULL, 0, 0, 5, NULL), "");
    CHECK_OWNED(termc_slice_ansi("\345\217\244x", TERMC_NTS, 0, 1, NULL), ""); /* half of a wide one */
    CHECK_OWNED(termc_slice_ansi("\033]8;;http://x\007link\033]8;;\007", TERMC_NTS, 0, 2, NULL),
                "\033]8;;http://x\007li\033]8;;\007");
    CHECK_OWNED(termc_slice_ansi("a\377b", TERMC_NTS, 1, 2, NULL), "\377"); /* bytes are kept */
}

static void test_wrap(void) {
    CHECK_OWNED(termc_wrap_ansi("the quick brown fox", TERMC_NTS, 10, 0, NULL), "the quick\nbrown fox");
    CHECK_OWNED(termc_wrap_ansi("\033[31mred fox\033[39m", TERMC_NTS, 4, 0, NULL),
                "\033[31mred\033[39m\n\033[31mfox\033[39m");
    CHECK_OWNED(termc_wrap_ansi("abcdef", TERMC_NTS, 4, 0, NULL), "abcdef");
    CHECK_OWNED(termc_wrap_ansi("abcdef", TERMC_NTS, 4, TERMC_WRAP_HARD, NULL), "abcd\nef");
    CHECK_OWNED(termc_wrap_ansi("ab cdef", TERMC_NTS, 4, TERMC_WRAP_NO_WORD_WRAP, NULL), "ab c\ndef");
    CHECK_OWNED(termc_wrap_ansi("  a  ", TERMC_NTS, 9, TERMC_WRAP_NO_TRIM, NULL), "  a  ");
    CHECK_OWNED(termc_wrap_ansi("ab", TERMC_NTS, 0, TERMC_WRAP_HARD, NULL), "a\nb");
    CHECK_OWNED(termc_wrap_ansi(NULL, 0, 5, 0, NULL), "");
    /* The text is not normalized. */
    CHECK_OWNED(termc_wrap_ansi("e\314\201", TERMC_NTS, 5, 0, NULL), "e\314\201");
}

static void test_characters(void) {
    size_t n = 0;
    CHECK(termc_emoji_match("\360\237\230\200!", TERMC_NTS) == 4);
    CHECK(termc_emoji_match("7", TERMC_NTS) == 0);
    CHECK(termc_emoji_match("7\357\270\217\342\203\243", TERMC_NTS) == 7); /* keycap */
    CHECK(termc_emoji_match("\342\214\232\357\270\217", TERMC_NTS) == 6);  /* redundant VS16 */
    CHECK(termc_emoji_find("hi \360\237\207\272\360\237\207\270", TERMC_NTS, &n) != NULL && n == 8);
    CHECK(termc_emoji_find("hi", TERMC_NTS, NULL) == NULL);

    CHECK(termc_control_match("\n", TERMC_NTS) == 1);
    CHECK(termc_control_match("\177", TERMC_NTS) == 1);
    CHECK(termc_control_match("\0", 1) == 1);
    CHECK(termc_control_match("\302\205", TERMC_NTS) == 2);
    CHECK(termc_control_match("\302\240", TERMC_NTS) == 0);
    CHECK(termc_control_find("ab\a", TERMC_NTS, &n) != NULL && n == 1);
    CHECK_OWNED(termc_strip_control("a\a\tb\302\205\n", TERMC_NTS, "\n\t", NULL), "a\tb\n");
    CHECK_OWNED(termc_strip_control("a\0b\n", 4, NULL, NULL), "ab");
    CHECK_OWNED(termc_strip_control("a\0b", 3, "\n", NULL), "ab");
}

static void test_regex_arguments(void) {
    CHECK(termc_regex(TERMC_REGEX_ANSI, TERMC_REGEX_CURRENT) == termc_regex(TERMC_REGEX_ANSI, TERMC_REGEX_BYTES));
    CHECK(termc_regex((termc_regex_kind)9, TERMC_REGEX_UTF8) == NULL);
    CHECK(termc_regex(TERMC_REGEX_ANSI, (termc_regex_locale)9) == NULL);
}

int main(void) {
    CHECK_STR(termc_version(), TERMC_VERSION);
    test_styles();
    test_ansi();
    test_stripper();
    test_width();
    test_slice();
    test_wrap();
    test_characters();
    test_regex_arguments();
    printf("unit: %d checks, %d failed\n", checks, failures);
    return failures != 0;
}
