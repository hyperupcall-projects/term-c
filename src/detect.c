/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

/* Terminal capability detection, following supports-color 11 and
   supports-hyperlinks 5. */

#ifndef _WIN32
#  define _POSIX_C_SOURCE 200809L /* fileno() */
#endif

#include "internal.h"

#include <stdlib.h>

#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  include <io.h>
#  include <windows.h>
#  define isatty _isatty
#  define fileno _fileno
#else
#  include <unistd.h>
#endif

static const char *get(const termc_detect_options *o, const char *name) {
    return o->get_env ? o->get_env(o->get_env_ctx, name) : getenv(name);
}

/* The variable if it is set and not empty */
static const char *get_nonempty(const termc_detect_options *o, const char *name) {
    const char *value = get(o, name);
    return value && *value ? value : NULL;
}

static int is_one_of(const char *value, const char *const *list) {
    for (; value && *list; list++)
        if (strcmp(value, *list) == 0) return 1;
    return 0;
}

static int any_set(const termc_detect_options *o, const char *const *names) {
    for (; *names; names++)
        if (get(o, *names)) return 1;
    return 0;
}

/* Whether any of the flags is on the command line, before a "--" */
static int has_flag(const termc_detect_options *o, const char *const *flags) {
    int i;
    if (!o->argv) return 0;
    for (i = 0; i < o->argc && o->argv[i]; i++) {
        if (strcmp(o->argv[i], "--") == 0) return 0;
        if (is_one_of(o->argv[i], flags)) return 1;
    }
    return 0;
}

static int all_digits(const char *s) {
    if (!*s) return 0;
    while (termc__is_digit(*s)) s++;
    return !*s;
}

/* Leading integer as JavaScript's parseInt() reads it, or -1 */
static int leading_int(const char *s) {
    size_t i = 0;
    return termc__parse_int(s, strlen(s), &i);
}

static char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }

/* `s` starts with the lowercase `prefix`, ignoring case */
static int starts_with(const char *s, const char *prefix) {
    while (*prefix && lower(*s) == *prefix) s++, prefix++;
    return !*prefix;
}

static int contains(const char *s, const char *needle) {
    for (; *s; s++)
        if (starts_with(s, needle)) return 1;
    return 0;
}

static int ends_with(const char *s, const char *suffix) {
    size_t n = strlen(s), m = strlen(suffix);
    return n >= m && starts_with(s + n - m, suffix);
}

/* ---- Color ---- */

/* The level FORCE_COLOR asks for, or -1 */
static int forced_level(const char *value) {
    size_t i = 0;
    int level;
    if (!value) return -1;
    if (!*value || strcmp(value, "true") == 0) return 1;
    if (strcmp(value, "false") == 0) return 0;
    if (!all_digits(value)) return -1;
    level = termc__parse_int(value, strlen(value), &i);
    return level > 3 ? 3 : level;
}

#ifdef _WIN32
static int windows_level(void) {
    typedef LONG(WINAPI * version_fn)(OSVERSIONINFOW *);
    OSVERSIONINFOW info;
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    /* GetVersionEx() lies to programs without a manifest. */
    version_fn get_version = ntdll ? (version_fn)(void (*)(void))GetProcAddress(ntdll, "RtlGetVersion") : NULL;
    memset(&info, 0, sizeof info);
    info.dwOSVersionInfoSize = sizeof info;
    if (!get_version || get_version(&info) != 0) return TERMC_COLOR_BASIC;
    if (info.dwMajorVersion < 10 || info.dwBuildNumber < 10586) return TERMC_COLOR_BASIC;
    return info.dwBuildNumber >= 14931 ? TERMC_COLOR_TRUECOLOR : TERMC_COLOR_256;
}
#endif

/* TeamCity shows colors since 9.1. */
static int teamcity_has_color(const char *version) {
    size_t digits = strspn(version, "0123456789");
    if (digits >= 2) return version[digits] == '.';
    if (strncmp(version, "9.", 2) != 0) return 0;
    version += 2;
    digits = strspn(version, "0123456789");
    return digits > strspn(version, "0") && version[digits] == '.';
}

static int color_level(const termc_detect_options *o) {
    static const char *const no_color[] = {"--no-color", "--no-colors", "--color=false",
                                           "--color=never", NULL};
    static const char *const color[] = {"--color", "--colors", "--color=true", "--color=always", NULL};
    static const char *const color_16m[] = {"--color=16m", "--color=full", "--color=truecolor", NULL};
    static const char *const color_256[] = {"--color=256", NULL};
    static const char *const ci_truecolor[] = {"GITHUB_ACTIONS", "GITEA_ACTIONS", "CIRCLECI", NULL};
    static const char *const ci_basic[] = {"TRAVIS", "APPVEYOR", "GITLAB_CI", "BUILDKITE", "DRONE", NULL};
    static const char *const truecolor_terms[] = {"xterm-kitty", "xterm-ghostty", "wezterm", NULL};

    const char *force_color = get(o, "FORCE_COLOR");
    const char *term = get(o, "TERM"), *value;
    int force = forced_level(force_color), min;

    if (force < 0) force = has_flag(o, no_color) ? 0 : has_flag(o, color) ? 1 : -1;
    if (force == 0) return TERMC_COLOR_NONE;
    if (has_flag(o, color_16m)) return TERMC_COLOR_TRUECOLOR;
    if (has_flag(o, color_256)) return TERMC_COLOR_256;
    /* A number is an exact level. Otherwise it is only a lower bound. */
    if (force_color && all_digits(force_color)) return force;

    /* Azure Pipelines; not a terminal */
    if (get(o, "TF_BUILD") && get(o, "AGENT_NAME")) return TERMC_COLOR_BASIC;
    if (!o->is_tty && force < 0) return TERMC_COLOR_NONE;
    min = force > 0 ? force : TERMC_COLOR_NONE;
    if (term && strcmp(term, "dumb") == 0) return min;

#ifdef _WIN32
    (void)value;
    (void)ci_truecolor;
    (void)ci_basic;
    (void)truecolor_terms;
    return windows_level();
#else
    if (get(o, "CI")) {
        if (any_set(o, ci_truecolor)) return TERMC_COLOR_TRUECOLOR;
        value = get(o, "CI_NAME");
        if (any_set(o, ci_basic) || (value && strcmp(value, "codeship") == 0)) return TERMC_COLOR_BASIC;
        return min;
    }
    if ((value = get(o, "TEAMCITY_VERSION")) != NULL) return teamcity_has_color(value);

    value = get(o, "COLORTERM");
    if (value && strcmp(value, "truecolor") == 0) return TERMC_COLOR_TRUECOLOR;
    if (is_one_of(term, truecolor_terms)) return TERMC_COLOR_TRUECOLOR;
    if ((value = get(o, "TERM_PROGRAM")) != NULL) {
        if (strcmp(value, "iTerm.app") == 0) {
            const char *version = get(o, "TERM_PROGRAM_VERSION");
            size_t digits = version ? strspn(version, "0123456789") : 0;
            int is_number = digits && (version[digits] == '.' || !version[digits]);
            return is_number && leading_int(version) >= 3 ? TERMC_COLOR_TRUECOLOR : TERMC_COLOR_256;
        }
        if (strcmp(value, "Apple_Terminal") == 0) return TERMC_COLOR_256;
    }
    if (term) {
        if (ends_with(term, "-256") || ends_with(term, "-256color")) return TERMC_COLOR_256;
        if (starts_with(term, "screen") || starts_with(term, "xterm") || starts_with(term, "vt100") ||
            starts_with(term, "vt220") || starts_with(term, "rxvt") || contains(term, "color") ||
            contains(term, "ansi") || contains(term, "cygwin") || contains(term, "linux"))
            return TERMC_COLOR_BASIC;
    }
    return get(o, "COLORTERM") ? TERMC_COLOR_BASIC : min;
#endif
}

/* ---- Hyperlinks ---- */

typedef struct version {
    int major, minor; /* -1 if missing */
} version;

static version parse_version(const char *s) {
    version v = {-1, -1};
    size_t n;
    if (!s) return v;
    n = strlen(s);
    if ((n == 3 || n == 4) && all_digits(s)) { /* "4601" stands for 0.46.1 */
        v.major = 0;
        v.minor = leading_int(s) / 100;
        return v;
    }
    v.major = leading_int(s);
    s = strchr(s, '.');
    if (s) v.minor = leading_int(s + 1);
    return v;
}

/* Nix packages WezTerm as "0-unstable-YYYY-MM-DD". */
static const char *nix_unstable_date(const char *s) {
    static const char shape[] = "0-unstable-dddd-dd-dd";
    size_t i;
    if (!s || strlen(s) != sizeof shape - 1) return NULL;
    for (i = 0; shape[i]; i++)
        if (i >= 11 && shape[i] == 'd' ? !termc__is_digit(s[i]) : s[i] != shape[i]) return NULL;
    return s + 11;
}

int termc_supports_hyperlinks_ex(const termc_detect_options *options) {
    static const char *const off[] = {"--no-hyperlink", "--no-hyperlinks", "--hyperlink=false",
                                      "--hyperlink=never", NULL};
    static const char *const on[] = {"--hyperlink=true", "--hyperlink=always", NULL};
    static const char *const programs[] = {"ghostty", "zed", "Orca", "WarpTerminal", "herdr",
                                           "codebuddy", NULL};
    static const char *const terms[] = {"alacritty", "xterm-kitty", NULL};
    static const termc_detect_options none = {0, 0, NULL, NULL, NULL};
    const termc_detect_options *o = options ? options : &none;
    const char *value;

    if ((value = get_nonempty(o, "FORCE_HYPERLINK")) != NULL) {
        /* On, unless it is some spelling of zero */
        char *end;
        long number = strtol(value, &end, 10);
        return end == value || number != 0;
    }
    if (has_flag(o, off)) return 0;
    if (get_nonempty(o, "NETLIFY") || has_flag(o, on)) return 1;
    if (color_level(o) == TERMC_COLOR_NONE || !o->is_tty) return 0;
    if (get(o, "WT_SESSION")) return 1; /* Windows Terminal */
#ifdef _WIN32
    (void)programs;
    (void)terms;
    (void)parse_version;
    (void)nix_unstable_date;
    return 0;
#else
    if (get_nonempty(o, "CI") || get_nonempty(o, "TEAMCITY_VERSION")) return 0;

    if ((value = get_nonempty(o, "TERM_PROGRAM")) != NULL) {
        const char *text = get(o, "TERM_PROGRAM_VERSION");
        version v = parse_version(text);
        if (strcmp(value, "iTerm.app") == 0) return v.major == 3 ? v.minor >= 1 : v.major > 3;
        if (strcmp(value, "WezTerm") == 0) {
            const char *date = nix_unstable_date(text);
            return date ? strcmp(date, "2020-06-20") >= 0 : v.major >= 20200620;
        }
        if (strcmp(value, "vscode") == 0) /* Cursor is a fork with its own versions */
            return get_nonempty(o, "CURSOR_TRACE_ID") || v.major > 1 || (v.major == 1 && v.minor >= 72);
        if (is_one_of(value, programs)) return 1;
    }
    if ((value = get_nonempty(o, "VTE_VERSION")) != NULL) {
        version v = parse_version(value);
        if (strcmp(value, "0.50.0") == 0) return 0; /* crashes on hyperlinks */
        return v.major > 0 || v.minor >= 50;
    }
    return is_one_of(get(o, "TERM"), terms);
#endif
}

termc_color_level termc_supports_color_ex(const termc_detect_options *options) {
    static const termc_detect_options none = {0, 0, NULL, NULL, NULL};
    return (termc_color_level)color_level(options ? options : &none);
}

static termc_detect_options options_for(FILE *stream) {
    termc_detect_options o = {0, 0, NULL, NULL, NULL};
    o.is_tty = stream && isatty(fileno(stream));
    return o;
}

termc_color_level termc_supports_color(FILE *stream) {
    termc_detect_options o = options_for(stream);
    return termc_supports_color_ex(&o);
}

int termc_supports_hyperlinks(FILE *stream) {
    termc_detect_options o = options_for(stream);
    return termc_supports_hyperlinks_ex(&o);
}
