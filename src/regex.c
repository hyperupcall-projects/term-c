/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

/* The matchers of ansi.c and unicode.c as POSIX extended regular expressions.

   regcomp() reads a pattern in the encoding of the current locale. In a
   single-byte locale a multibyte character is a sequence of units, and cannot
   be in a bracket expression; in a UTF-8 locale it is one unit, and its bytes
   cannot be matched separately. So there are two versions of each pattern.

   Bracket expressions list their members instead of using ranges, except for
   ranges of bytes, since ranges follow the collation order of the locale. */

#include "internal.h"

#include <stdlib.h>

#include "regex_tables.h"

#define DIGIT "0123456789"
#define UPPER "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
#define LOWER "abcdefghijklmnopqrstuvwxyz"
#define HEX DIGIT "ABCDEFabcdef"

/* U+0080 - U+009F */
#define C1_CONTROLS                                                                            \
    "\302\200" "\302\201" "\302\202" "\302\203" "\302\204" "\302\205" "\302\206" "\302\207"    \
    "\302\210" "\302\211" "\302\212" "\302\213" "\302\214" "\302\215" "\302\216" "\302\217"    \
    "\302\220" "\302\221" "\302\222" "\302\223" "\302\224" "\302\225" "\302\226" "\302\227"    \
    "\302\230" "\302\231" "\302\232" "\302\233" "\302\234" "\302\235" "\302\236" "\302\237"
/* U+0001 - U+001F and DEL */
#define C0_CONTROLS                                                                            \
    "\001\002\003\004\005\006\007\010\011\012\013\014\015\016\017"                             \
    "\020\021\022\023\024\025\026\027\030\031\032\033\034\035\036\037\177"

/* One character that is neither in `ascii` nor a C1 control */
#define NOT_BYTES(ascii) "([^" ascii "\302]|\302[\240-\277])"
#define NOT_UTF8(ascii) "[^" ascii C1_CONTROLS "]"

#define ST "(\033\\\\|\302\234)"
#define OSC_END "(\007|" ST ")"
#define ABORT "\030\032\033"

/* POSIX picks the longest alternative, ansi-regex the first one. That matters
   for the palette controls ESC ] R and ESC ] P with seven hex digits, which an
   OSC string would otherwise extend; the second line leaves them out. */
#define ANSI_PATTERN(NOT)                                                                      \
    "\033](P[" HEX "]{7}|R)" OSC_END "?"                                                       \
    "|\033](" NOT("PR\007" ABORT) NOT("\007" ABORT) "*"                                        \
        "|P[" HEX "]{0,6}(" NOT(HEX "\007" ABORT) NOT("\007" ABORT) "*)?)?" OSC_END            \
    "|\302\235" NOT("\007" ABORT) "*" OSC_END                                                  \
    "|(\033[PX^_k]|\302\220|\302\230|\302\236|\302\237)" NOT(ABORT) "*" ST                     \
    "|(\033\\[|\302\233)[" DIGIT ":;<=>?]*[ !\"#$%&'()*+,./-]*"                                \
        "[]@" UPPER "[\\^_`" LOWER "{|}~]"                                                     \
    "|\033([ !\"#$%&'()*+,./-]+[]" DIGIT ":;<=>?@" UPPER "[\\^_`" LOWER "{|}~]"                \
        "|[" DIGIT "ABCDEFGHIJKLMNOPRSTZcfghijklmnoqrstuy=><~|}])"

static const char ansi_bytes[] = ANSI_PATTERN(NOT_BYTES);
static const char ansi_utf8[] = ANSI_PATTERN(NOT_UTF8);
static const char control_bytes[] = "[" C0_CONTROLS "]|\302[\200-\237]";
static const char control_utf8[] = "[" C0_CONTROLS C1_CONTROLS "]";

const char *termc_regex(termc_regex_kind kind, termc_regex_locale locale) {
    int utf8;
    if (locale == TERMC_REGEX_CURRENT) utf8 = MB_CUR_MAX > 1;
    else if (locale == TERMC_REGEX_BYTES || locale == TERMC_REGEX_UTF8) utf8 = locale == TERMC_REGEX_UTF8;
    else return NULL;
    switch (kind) {
    case TERMC_REGEX_ANSI: return utf8 ? ansi_utf8 : ansi_bytes;
    case TERMC_REGEX_EMOJI: return (const char *)(utf8 ? emoji_ere_utf8 : emoji_ere_bytes);
    case TERMC_REGEX_CONTROL: return utf8 ? control_utf8 : control_bytes;
    }
    return NULL;
}
