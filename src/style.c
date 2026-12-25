/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

/* SGR style codes and color conversion, following ansi-styles 7. */

#include "internal.h"

typedef struct style_info {
    const char *name, *open, *close;
} style_info;

static const style_info styles[TERMC_STYLE_COUNT] = {
#define STYLE_INFO(id, name, open, close) {name, "\033[" open "m", "\033[" #close "m"},
    TERMC_STYLE_LIST(STYLE_INFO)
#undef STYLE_INFO
};

static int is_valid(termc_style style) { return (unsigned)style < TERMC_STYLE_COUNT; }

const char *termc_style_open(termc_style style) { return is_valid(style) ? styles[style].open : ""; }

const char *termc_style_close(termc_style style) {
    return is_valid(style) ? styles[style].close : "";
}

const char *termc_style_name(termc_style style) {
    return is_valid(style) ? styles[style].name : NULL;
}

int termc_style_from_name(const char *name, termc_style *style) {
    static const struct {
        const char *name;
        termc_style style;
    } aliases[] = {
        {"gray", TERMC_BLACK_BRIGHT},
        {"grey", TERMC_BLACK_BRIGHT},
        {"bgGray", TERMC_BG_BLACK_BRIGHT},
        {"bgGrey", TERMC_BG_BLACK_BRIGHT},
        {"underlineGray", TERMC_UNDERLINE_BLACK_BRIGHT},
        {"underlineGrey", TERMC_UNDERLINE_BLACK_BRIGHT},
    };
    size_t i;
    for (i = 0; i < TERMC_STYLE_COUNT; i++) {
        if (strcmp(name, styles[i].name) == 0) {
            *style = (termc_style)i;
            return 1;
        }
    }
    for (i = 0; i < sizeof aliases / sizeof aliases[0]; i++) {
        if (strcmp(name, aliases[i].name) == 0) {
            *style = aliases[i].style;
            return 1;
        }
    }
    return 0;
}

int termc_sgr_close_code(int code) {
    if ((code >= 30 && code <= 37) || (code >= 90 && code <= 97) || code == 38) return 39;
    if ((code >= 40 && code <= 47) || (code >= 100 && code <= 107) || code == 48) return 49;
    switch (code) {
    case 0: return 0;
    case 1:
    case 2: return 22;
    case 3: return 23;
    case 4: return 24;
    case 7: return 27;
    case 8: return 28;
    case 9: return 29;
    case 53: return 55;
    case 58: return 59;
    default: return -1;
    }
}

int termc__is_sgr_close(int code) {
    switch (code) {
    case 0: case 22: case 23: case 24: case 27: case 28: case 29:
    case 39: case 49: case 55: case 59:
        return 1;
    default:
        return 0;
    }
}

char *termc_color_ansi16(char buf[TERMC_COLOR_BUFSIZE], termc_layer layer, int code) {
    /* SGR 58 has no 16-color form, so use the equivalent palette index. */
    if (layer == TERMC_UNDERLINE_COLOR)
        return termc_color_ansi256(buf, layer, (uint8_t)(code < 90 ? code - 30 : code - 90 + 8));
    snprintf(buf, TERMC_COLOR_BUFSIZE, "\033[%dm", layer == TERMC_BACKGROUND ? code + 10 : code);
    return buf;
}

static int extended_code(termc_layer layer) {
    return layer == TERMC_FOREGROUND ? 38 : layer == TERMC_BACKGROUND ? 48 : 58;
}

char *termc_color_ansi256(char buf[TERMC_COLOR_BUFSIZE], termc_layer layer, uint8_t index) {
    snprintf(buf, TERMC_COLOR_BUFSIZE, "\033[%d;5;%dm", extended_code(layer), index);
    return buf;
}

char *termc_color_rgb(char buf[TERMC_COLOR_BUFSIZE], termc_layer layer, uint8_t red, uint8_t green,
                      uint8_t blue) {
    snprintf(buf, TERMC_COLOR_BUFSIZE, "\033[%d;2;%d;%d;%dm", extended_code(layer), red, green, blue);
    return buf;
}

const char *termc_color_close(termc_layer layer) {
    return layer == TERMC_FOREGROUND   ? TERMC_SGR_FG_OFF
           : layer == TERMC_BACKGROUND ? TERMC_SGR_BG_OFF
                                       : TERMC_SGR_UNDERLINE_COLOR_OFF;
}

/* round(value * steps / range); there are no ties for the values used here */
static int scale(int value, int range, int steps) { return (2 * value * steps + range) / (2 * range); }

uint8_t termc_rgb_to_ansi256(uint8_t red, uint8_t green, uint8_t blue) {
    if (red == green && green == blue) { /* the extended grayscale ramp */
        if (red < 8) return 16;
        if (red > 248) return 231;
        return (uint8_t)(scale(red - 8, 247, 24) + 232);
    }
    return (uint8_t)(16 + 36 * scale(red, 255, 5) + 6 * scale(green, 255, 5) + scale(blue, 255, 5));
}

int termc_ansi256_to_ansi16(uint8_t index) {
    int red, green, blue, max, code;
    if (index < 8) return 30 + index;
    if (index < 16) return 90 + index - 8;
    if (index >= 232) return (index - 232) * 10 + 8 >= 128 ? 37 : 30;
    red = (index - 16) / 36; /* 0-5 */
    green = (index - 16) % 36 / 6;
    blue = (index - 16) % 6;
    max = red > green ? red : green;
    if (blue > max) max = blue;
    code = 30 + ((blue >= 3) << 2 | (green >= 3) << 1 | (red >= 3));
    return max == 5 ? code + 60 : code;
}

int termc_rgb_to_ansi16(uint8_t red, uint8_t green, uint8_t blue) {
    return termc_ansi256_to_ansi16(termc_rgb_to_ansi256(red, green, blue));
}

int termc_hex_to_rgb(const char *hex, uint8_t rgb[3]) {
    int digits[6], i;
    size_t n;
    if (*hex == '#') hex++;
    n = strlen(hex);
    if (n != 3 && n != 6) return 0;
    for (i = 0; i < (int)n; i++) {
        char c = hex[i];
        if (termc__is_digit(c)) digits[i] = c - '0';
        else if (c >= 'a' && c <= 'f') digits[i] = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') digits[i] = c - 'A' + 10;
        else return 0;
    }
    for (i = 0; i < 3; i++)
        rgb[i] = (uint8_t)(n == 3 ? digits[i] * 17 : digits[2 * i] * 16 + digits[2 * i + 1]);
    return 1;
}
