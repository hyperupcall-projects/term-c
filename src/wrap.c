/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

/* Word wrapping, following wrap-ansi 11, except that text is not converted to
   Unicode Normalization Form C: its bytes are passed through unchanged. */

#include "internal.h"

#include <stdlib.h>

#define TAB_SIZE 8

/* ---- Escape sequences as wrap-ansi reads them ---- */

/* Anything not recognized here is treated as text. */

typedef struct span {
    const char *s;
    size_t n;
} span;

typedef struct sequence {
    enum { SEQ_OTHER, SEQ_SGR, SEQ_LINK } kind;
    span params; /* SGR and LINK */
    span uri;    /* LINK; empty to end a link */
} sequence;

static span make_span(const char *s, size_t from, size_t to) {
    span r;
    r.s = s + from;
    r.n = to - from;
    return r;
}

static size_t match_csi(const char *s, size_t n, sequence *seq) {
    size_t i = 2, params_end;
    int is_sgr = 1;
    for (; i < n && termc__is_csi_param(s[i]); i++)
        if (!termc__is_digit(s[i]) && s[i] != ':' && s[i] != ';') is_sgr = 0;
    params_end = i;
    while (i < n && termc__is_csi_intermediate(s[i])) i++;
    if (i == n || !termc__is_csi_final(s[i])) return 0;
    if (is_sgr && s[i] == 'm' && i == params_end) {
        seq->kind = SEQ_SGR;
        seq->params = make_span(s, 2, i);
    }
    return i + 1;
}

static size_t match_osc(const char *s, size_t n, sequence *seq) {
    size_t end = 2, length, uri;
    while (end < n && !termc_control_match(s + end, n - end)) end++;
    if (end == n) return 0;
    if (s[end] == BEL) length = end + 1;
    else if (s[end] == ESC && end + 1 < n && s[end + 1] == '\\') length = end + 2;
    else return 0;
    if (end >= 4 && s[2] == '8' && s[3] == ';') {
        for (uri = 4; uri < end && s[uri] != ';'; uri++) {}
        if (uri < end) {
            seq->kind = SEQ_LINK;
            seq->params = make_span(s, 4, uri);
            seq->uri = make_span(s, uri + 1, end);
        }
    }
    return length;
}

static size_t match_sequence(const char *s, size_t n, sequence *seq) {
    seq->kind = SEQ_OTHER;
    if (n < 2) return 0;
    if (termc__c1(s, n, 0) == 0x9B) return match_csi(s, n, seq);
    if (s[0] != ESC) return 0;
    if (s[1] == '[') return match_csi(s, n, seq);
    if (s[1] == ']') return match_osc(s, n, seq);
    /* Character set selection, such as the ESC ( B in the output of tput. */
    if ((s[1] == '(' || s[1] == ')') && n > 2 && s[2] >= '0' && s[2] <= '~') return 3;
    return 0;
}

static size_t skip_sequence(const char *s, size_t n) {
    sequence seq;
    return match_sequence(s, n, &seq);
}

/* Length of the sequence at s[i], with a cheap rejection of ordinary text. */
static size_t sequence_at(const char *s, size_t n, size_t i) {
    return s[i] == ESC || s[i] == C1_LEAD ? skip_sequence(s + i, n - i) : 0;
}

static size_t visible_width(const char *s, size_t n) { return termc__width(s, n, skip_sequence, 0); }

/* ---- Breaking one line into rows ---- */

/* The rows are stored back to back in `text`; row i starts at starts[i]. */
typedef struct row_list {
    sbuf text;
    size_t *starts;
    size_t count, cap;
} row_list;

static void add_row(row_list *r) {
    if (r->count == r->cap) {
        size_t cap = r->cap ? r->cap * 2 : 16;
        size_t *starts = cap <= SIZE_MAX / sizeof *starts
                             ? realloc(r->starts, cap * sizeof *starts) : NULL;
        if (!starts) {
            r->text.oom = 1;
            return;
        }
        r->starts = starts;
        r->cap = cap;
    }
    r->starts[r->count++] = r->text.len;
}

/* Lay out a word that may be broken anywhere. Takes the width of the last row
   and returns the new one. */
static size_t wrap_word(row_list *rows, const char *s, size_t n, size_t columns, size_t row_width) {
    size_t i = 0, last;
    while (i < n) {
        size_t width = 0, length = sequence_at(s, n, i);
        if (!length) length = termc__cluster(s + i, n - i, skip_sequence, &width);
        if (width > 0 && row_width > 0 && row_width + width > columns) {
            add_row(rows);
            row_width = 0;
        }
        termc__buf_append(&rows->text, s + i, length);
        row_width += width;
        i += length;
        if (row_width == columns && i < n) {
            add_row(rows);
            row_width = 0;
        }
    }
    if (rows->text.oom) return 0;
    /* Zero-width leftovers do not deserve a row of their own. */
    last = rows->starts[rows->count - 1];
    if (row_width == 0 && rows->text.len > last && rows->count > 1)
        last = rows->starts[--rows->count - 1];
    return visible_width(rows->text.data + last, rows->text.len - last);
}

static void wrap_line(row_list *rows, const char *s, size_t n, size_t columns, unsigned flags) {
    int trim = !(flags & TERMC_WRAP_NO_TRIM);
    int word_wrap = !(flags & TERMC_WRAP_NO_WORD_WRAP);
    size_t start = 0, row_width = 0;

    rows->text.len = 0;
    rows->count = 0;
    add_row(rows);
    if (trim) { /* a line of only spaces is empty */
        size_t i = 0;
        while (i < n && s[i] == ' ') i++;
        if (i == n) return;
    }

    for (;;) { /* for each word, separated by single spaces */
        const char *word = s + start;
        size_t end = start, length, width, m;
        while (end < n && s[end] != ' ') end += (m = sequence_at(s, n, end)) ? m : 1;
        length = end - start;
        width = visible_width(word, length);

        if (start > 0) {
            if (row_width >= columns && !trim) {
                add_row(rows);
                row_width = 0;
            }
            if ((row_width > 0 && row_width < columns) || !trim) {
                termc__buf_putc(&rows->text, ' ');
                row_width++;
            }
        }

        if ((flags & TERMC_WRAP_HARD) && word_wrap && width > columns) {
            /* Start on this row only if that does not take more breaks. */
            size_t breaks_here = 1 + (width + row_width - columns - 1) / columns;
            size_t breaks_next = (width - 1) / columns;
            if (breaks_next < breaks_here) {
                add_row(rows);
                row_width = 0;
            }
            row_width = wrap_word(rows, word, length, columns, row_width);
        } else if (!word_wrap && width > 0 && row_width + width > columns &&
                   (row_width < columns || width > columns)) {
            if (row_width >= columns) {
                add_row(rows);
                row_width = 0;
            }
            row_width = wrap_word(rows, word, length, columns, row_width);
        } else {
            if (row_width + width > columns && row_width > 0 && width > 0) {
                add_row(rows);
                row_width = 0;
            }
            termc__buf_append(&rows->text, word, length);
            row_width += width;
        }

        if (end == n || rows->text.oom) return;
        start = end + 1;
    }
}

/* Append a row without the spaces after its last visible character, but with
   the sequences among them. */
static void append_trimmed(sbuf *out, const char *s, size_t n) {
    size_t i, m, start, last_visible = 0;
    int pass;
    /* The text between two sequences is one run. The first pass finds the last
       run that has visible characters; only it and later ones are trimmed. */
    for (pass = 0; pass < 2; pass++) {
        for (i = start = 0; i <= n; i += m ? m : 1) {
            size_t end = i;
            m = i < n ? sequence_at(s, n, i) : 0;
            if (i < n && !m) continue;
            if (pass == 0 || start >= last_visible)
                while (end > start && s[end - 1] == ' ') end--;
            if (pass == 0) {
                if (termc__width(s + start, end - start, NULL, 0) > 0) last_visible = start;
            } else {
                termc__buf_append(out, s + start, end - start);
                termc__buf_append(out, s + i, m);
            }
            start = i + m;
        }
    }
}

static void expand_tabs(sbuf *out, const char *s, size_t n) {
    size_t i = 0, start = 0, column = 0, m;
    while (i < n) {
        if (s[i] != '\t') {
            i += (m = sequence_at(s, n, i)) ? m : 1;
            continue;
        }
        termc__buf_append(out, s + start, i - start);
        column += visible_width(s + start, i - start);
        do {
            termc__buf_putc(out, ' ');
        } while (++column % TAB_SIZE);
        start = ++i;
    }
    termc__buf_append(out, s + start, n - start);
}

/* ---- Closing and reopening styles around line breaks ---- */

typedef struct active_style {
    int family; /* the close code for colors, minus the open code for the rest */
    int close;
    int codes[5];
    int code_count;
    span raw; /* colon form, kept as written; replaces `codes` if not empty */
} active_style;

/* Three color families and eight other styles. */
#define MAX_STYLES 12

typedef struct style_list {
    active_style items[MAX_STYLES];
    size_t count;
} style_list;

static void remove_styles(style_list *l, int by_close, int value) {
    size_t i, kept = 0;
    for (i = 0; i < l->count; i++) {
        const active_style *item = &l->items[i];
        if ((by_close ? item->close : item->family) != value) l->items[kept++] = *item;
    }
    l->count = kept;
}

/* Whether `s` is a complete 38:5:n, 38:2:r:g:b or 38:2:space:r:g:b color. */
static int parse_colon_color(span p, int *code) {
    int values[6], count = 0;
    size_t i = 0;
    for (;;) {
        size_t start = i;
        if (count == 6) return 0;
        values[count] = termc__parse_int(p.s, p.n, &i);
        if (i < p.n && p.s[i] != ':') return 0;
        if (i == start && count != 2) return 0; /* only the color space can be empty */
        count++;
        if (i == p.n) break;
        i++;
    }
    *code = values[0];
    if (*code != 38 && *code != 48 && *code != 58) return 0;
    if (values[1] == 5) return count == 3 && values[2] >= 0;
    return values[1] == 2 && (count == 6 || (count == 5 && values[2] >= 0));
}

static void apply_sgr(style_list *l, span p, int resets_only) {
    size_t i = 0;
    while (i <= p.n) {
        active_style style;
        size_t end = i, at = i;
        int code;
        memset(&style, 0, sizeof style);
        while (end < p.n && p.s[end] != ';') end++;

        if (memchr(p.s + i, ':', end - i)) {
            span raw = make_span(p.s, i, end);
            i = end + 1;
            if (!parse_colon_color(raw, &code)) continue;
            style.raw = raw;
        } else {
            code = i == end ? 0 : termc__parse_int(p.s, end, &at);
            i = end + 1;
            style.codes[style.code_count++] = code;
            if (code == 38 || code == 48 || code == 58) {
                /* The color takes up the following parameters. */
                int k, mode = termc__parse_int(p.s, p.n, &i);
                int wanted = mode == 5 ? 1 : mode == 2 ? 3 : 0;
                if (!wanted) return;
                style.codes[style.code_count++] = mode;
                for (k = 0; k < wanted; k++) {
                    int value;
                    while (i < p.n && p.s[i] != ';') i++;
                    i++;
                    value = termc__parse_int(p.s, p.n, &i);
                    if (value < 0) return;
                    style.codes[style.code_count++] = value;
                }
                while (i < p.n && p.s[i] != ';') i++;
                i++;
            }
        }

        if (code == 0) {
            l->count = 0;
        } else if (termc__is_sgr_close(code)) {
            remove_styles(l, 1, code);
        } else if (!resets_only && (style.close = termc_sgr_close_code(code)) > 0) {
            int is_color = style.close == 39 || style.close == 49 || style.close == 59;
            style.family = is_color ? style.close : -code;
            remove_styles(l, 0, style.family);
            if (l->count < MAX_STYLES) l->items[l->count++] = style;
        }
    }
}

static void open_styles(sbuf *out, const style_list *l) {
    size_t i;
    int k;
    for (i = 0; i < l->count; i++) {
        const active_style *style = &l->items[i];
        termc__buf_puts(out, "\033[");
        termc__buf_append(out, style->raw.s, style->raw.n);
        for (k = 0; k < style->code_count; k++) {
            char number[16];
            snprintf(number, sizeof number, k ? ";%d" : "%d", style->codes[k]);
            termc__buf_puts(out, number);
        }
        termc__buf_putc(out, 'm');
    }
}

static void put_link(sbuf *out, span params, span uri) {
    termc__buf_puts(out, "\033]8;");
    termc__buf_append(out, params.s, params.n);
    termc__buf_putc(out, ';');
    termc__buf_append(out, uri.s, uri.n);
    termc__buf_putc(out, BEL);
}

static void restore_styles(sbuf *out, const char *s, size_t n) {
    static const span empty = {"", 0};
    span link_params = empty, link_uri = empty;
    style_list active, opening;
    sequence seq;
    size_t i = 0, copied = 0, k, m;
    active.count = 0;

    while (i < n) {
        if (s[i] == ESC || s[i] == C1_LEAD) {
            m = match_sequence(s + i, n - i, &seq);
            if (m && seq.kind == SEQ_SGR) {
                apply_sgr(&active, seq.params, 0);
            } else if (m && seq.kind == SEQ_LINK) {
                link_params = seq.params;
                link_uri = seq.uri;
            }
            i += m ? m : 1;
            continue;
        }
        if (s[i] != '\n') {
            i++;
            continue;
        }

        termc__buf_append(out, s + copied, i - copied);
        if (i > copied) { /* styles are not opened on empty rows */
            if (link_uri.n) put_link(out, empty, empty);
            for (k = active.count; k-- > 0;) termc__buf_put_sgr(out, active.items[k].close);
        }
        termc__buf_putc(out, '\n');
        copied = ++i;
        if (i == n || s[i] == '\n') continue;

        /* Do not reopen what the row starts by closing. */
        opening = active;
        for (k = i; k < n && (m = match_sequence(s + k, n - k, &seq)) != 0; k += m)
            if (seq.kind == SEQ_SGR) apply_sgr(&opening, seq.params, 1);
        open_styles(out, &opening);
        if (link_uri.n) put_link(out, link_params, link_uri);
    }
    termc__buf_append(out, s + copied, n - copied);
}

char *termc_wrap_ansi(const char *s, size_t len, size_t columns, unsigned flags, size_t *out_len) {
    size_t n = termc__len(s, len), start = 0, i;
    sbuf line = {0}, joined = {0}, out = {0};
    row_list rows;
    memset(&rows, 0, sizeof rows);
    if (columns == 0) columns = 1;

    for (;;) {
        const char *newline = n > start ? memchr(s + start, '\n', n - start) : NULL;
        size_t next = newline ? (size_t)(newline - s) : n;
        size_t end = newline && next > start && s[next - 1] == '\r' ? next - 1 : next;
        line.len = 0;
        expand_tabs(&line, s + start, end - start);
        wrap_line(&rows, line.data ? line.data : "", line.len, columns, flags);
        if (rows.text.oom || line.oom) break;
        for (i = 0; i < rows.count; i++) {
            size_t from = rows.starts[i];
            size_t to = i + 1 < rows.count ? rows.starts[i + 1] : rows.text.len;
            if (i) termc__buf_putc(&joined, '\n');
            if (from == to) continue;
            if (flags & TERMC_WRAP_NO_TRIM) termc__buf_append(&joined, rows.text.data + from, to - from);
            else append_trimmed(&joined, rows.text.data + from, to - from);
        }
        if (!newline) break;
        termc__buf_putc(&joined, '\n');
        start = next + 1;
    }

    out.oom = rows.text.oom || line.oom || joined.oom;
    if (!out.oom) restore_styles(&out, joined.data, joined.len);
    termc__buf_free(&rows.text);
    free(rows.starts);
    termc__buf_free(&line);
    termc__buf_free(&joined);
    return termc__buf_finish(&out, out_len);
}
