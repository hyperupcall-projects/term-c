/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/. */

/* Slicing by terminal column, following slice-ansi 10. */

#include "internal.h"

/* ---- Escape sequences as slice-ansi reads them ---- */

/* Unlike termc_ansi_match(), malformed and unterminated sequences count as
   sequences too: a slice must never cut one in half. */

typedef enum seq_kind { SEQ_CONTROL, SEQ_SGR, SEQ_LINK_OPEN, SEQ_LINK_CLOSE } seq_kind;

typedef struct sequence {
    seq_kind kind;
    const char *text;
    size_t len;
    size_t params;     /* SGR: offset of the parameters */
    size_t terminator; /* links: offset of the string terminator */
} sequence;

static size_t parse_csi(const char *s, size_t n, sequence *seq) {
    size_t i;
    int is_sgr = 1;
    for (i = 2; i < n; i++) {
        char c = s[i];
        if (termc__is_csi_final(c)) {
            if (c == 'm' && is_sgr) {
                seq->kind = SEQ_SGR;
                seq->params = 2;
            }
            return i + 1;
        }
        if (!termc__is_csi_param(c) && !termc__is_csi_intermediate(c)) return i;
        if (!termc__is_digit(c) && c != ';' && c != ':') is_sgr = 0;
    }
    return n;
}

static size_t parse_string(const char *s, size_t n, int is_osc, sequence *seq) {
    size_t i, uri, length = 0;
    for (i = 2; i < n; i++) {
        if (is_osc && s[i] == BEL) length = i + 1;
        else if (s[i] == ESC && i + 1 < n && s[i + 1] == '\\') length = i + 2;
        else if (termc__c1(s, n, i) == 0x9C) length = i + 2;
        if (length) break;
    }
    if (!length) return n;
    /* A hyperlink is OSC 8 ; parameters ; URI ST, with an empty URI to end it. */
    if (is_osc && i >= 4 && s[2] == '8' && s[3] == ';') {
        for (uri = 4; uri < i && s[uri] != ';'; uri++) {}
        if (uri < i) {
            seq->kind = uri + 1 == i ? SEQ_LINK_CLOSE : SEQ_LINK_OPEN;
            seq->terminator = i;
        }
    }
    return length;
}

static size_t parse_sequence(const char *s, size_t n, sequence *seq) {
    unsigned command;
    seq->kind = SEQ_CONTROL;
    seq->text = s;
    seq->len = 0;
    if (n < 2) return 0;
    if (s[0] == ESC) command = (unsigned char)s[1] + 0x40u; /* the equivalent C1 control */
    else command = termc__c1(s, n, 0);
    switch (command) {
    case 0x9B: seq->len = parse_csi(s, n, seq); break;
    case 0x9C: seq->len = 2; break;
    case 0x9D: seq->len = parse_string(s, n, 1, seq); break;
    case 0x90:
    case 0x98:
    case 0x9E:
    case 0x9F: seq->len = parse_string(s, n, 0, seq); break;
    default: break;
    }
    return seq->len;
}

static size_t skip_sequence(const char *s, size_t n) {
    sequence seq;
    return parse_sequence(s, n, &seq);
}

/* ---- SGR parameters ---- */

typedef enum fragment_kind { FRAGMENT_NONE, FRAGMENT_RESET, FRAGMENT_END, FRAGMENT_START } fragment_kind;

typedef struct fragment {
    fragment_kind kind;
    int close;          /* the code that ends this style */
    const char *params; /* START: its parameters */
    size_t len;
} fragment;

typedef struct fragment_reader {
    const char *s;
    size_t n, i;
    int count;
} fragment_reader;

static size_t param_end(const char *s, size_t n, size_t i) {
    while (i < n && s[i] != ';') i++;
    return i;
}

static fragment_reader read_fragments(const sequence *seq) {
    fragment_reader r = {0};
    r.s = seq->text + seq->params;
    r.n = seq->len - seq->params - 1;
    return r;
}

static fragment next_fragment(fragment_reader *r) {
    fragment f = {FRAGMENT_NONE, 0, NULL, 0};
    while (r->i <= r->n) { /* an empty parameter list is one empty parameter */
        size_t start = r->i, end = param_end(r->s, r->n, start), at = start;
        int code = start == end ? 0 : termc__parse_int(r->s, end, &at);
        r->i = end + 1;
        if (code < 0) continue;
        r->count++;
        if (code == 0) {
            f.kind = FRAGMENT_RESET;
            return f;
        }
        if (termc__is_sgr_close(code)) {
            f.kind = FRAGMENT_END;
            f.close = code;
            return f;
        }
        /* 38;5;n and 38;2;r;g;b span several parameters; 38:5:n does not. */
        if ((code == 38 || code == 48 || code == 58) && !memchr(r->s + start, ':', end - start)) {
            size_t last = end;
            int mode, more;
            at = end + 1;
            mode = termc__parse_int(r->s, r->n, &at);
            more = mode == 5 ? 2 : mode == 2 ? 4 : 0;
            while (more && last < r->n) {
                last = param_end(r->s, r->n, last + 1);
                more--;
            }
            if (more == 0) end = last;
            r->i = end + 1;
        }
        f.kind = FRAGMENT_START;
        f.close = termc_sgr_close_code(code);
        if (f.close < 0) f.close = 0; /* unknown style: only a full reset ends it */
        f.params = r->s + start;
        f.len = end - start;
        return f;
    }
    if (r->count == 0) { /* no usable parameter at all */
        r->count = 1;
        f.kind = FRAGMENT_RESET;
    }
    return f;
}

/* ---- Output ---- */

typedef struct active_style {
    int close;
    int is_c1; /* written with the C1 introducer */
    const char *params;
    size_t len;
} active_style;

/* One entry per distinct close code, so the number is small and fixed. */
#define MAX_STYLES 16

typedef struct style_list {
    active_style items[MAX_STYLES];
    size_t count;
} style_list;

typedef enum link_phase {
    LINK_NONE,
    LINK_INHERITED, /* opened before the slice */
    LINK_PENDING,   /* written, but no text followed yet */
    LINK_VISIBLE
} link_phase;

typedef struct active_link {
    link_phase phase;
    sequence seq;
    size_t offset; /* PENDING: where it is in the output */
} active_link;

typedef struct writer {
    sbuf out;
    int emitting;
    style_list styles;
    active_link link;
    /* State before the styles opened since the last visible character, which
       are dropped if no more text follows. */
    struct {
        int is_set;
        size_t out_len;
        style_list styles;
        active_link link;
    } checkpoint;
} writer;

static size_t find_style(const style_list *l, int close) {
    size_t i;
    for (i = 0; i < l->count && l->items[i].close != close; i++) {}
    return i;
}

static void remove_style(style_list *l, int close) {
    size_t i = find_style(l, close);
    if (i < l->count) {
        l->count--;
        memmove(&l->items[i], &l->items[i + 1], (l->count - i) * sizeof l->items[0]);
    }
}

static void apply_fragment(style_list *l, const fragment *f, int is_c1) {
    if (f->kind == FRAGMENT_RESET) {
        l->count = 0;
        return;
    }
    remove_style(l, f->close);
    if (f->kind == FRAGMENT_START && l->count < MAX_STYLES) {
        active_style *item = &l->items[l->count++];
        item->close = f->close;
        item->is_c1 = is_c1;
        item->params = f->params;
        item->len = f->len;
    }
}

static void write_sgr(writer *w, const sequence *seq, int past_end) {
    int has_start = 0, has_closing_effect = 0;
    fragment_reader r = read_fragments(seq);
    fragment f;
    while ((f = next_fragment(&r)).kind != FRAGMENT_NONE) {
        if (f.kind == FRAGMENT_START) has_start = 1;
        else if (f.kind == FRAGMENT_RESET) has_closing_effect |= w->styles.count > 0;
        else has_closing_effect |= find_style(&w->styles, f.close) < w->styles.count;
    }
    if (past_end && (has_start || !has_closing_effect)) return;

    if (has_start && !w->checkpoint.is_set && w->emitting) {
        w->checkpoint.is_set = 1;
        w->checkpoint.out_len = w->out.len;
        w->checkpoint.styles = w->styles;
        w->checkpoint.link = w->link;
    }
    r = read_fragments(seq);
    while ((f = next_fragment(&r)).kind != FRAGMENT_NONE)
        apply_fragment(&w->styles, &f, seq->text[0] != ESC);
    if (w->emitting) termc__buf_append(&w->out, seq->text, seq->len);
}

/* End the active hyperlink, or take it back if it has no text. */
static void settle_link(writer *w) {
    const sequence *seq = &w->link.seq;
    if (w->link.phase == LINK_VISIBLE) {
        termc__buf_append(&w->out, seq->text, 2); /* the introducer, ESC ] or C1 OSC */
        termc__buf_puts(&w->out, "8;;");
        termc__buf_append(&w->out, seq->text + seq->terminator, seq->len - seq->terminator);
    } else if (w->link.phase == LINK_PENDING && !w->out.oom) {
        size_t offset = w->link.offset, end = offset + seq->len;
        memmove(w->out.data + offset, w->out.data + end, w->out.len - end);
        w->out.len -= seq->len;
        if (w->checkpoint.is_set && w->checkpoint.out_len > offset) {
            w->checkpoint.out_len -= seq->len;
            w->checkpoint.link.phase = LINK_NONE; /* it was this one */
        }
    }
    w->link.phase = LINK_NONE;
}

static void open_link(writer *w, const sequence *seq) {
    sequence copy = *seq; /* may point into w->link */
    w->link.seq = copy;
    if (!w->emitting) {
        w->link.phase = LINK_INHERITED;
        return;
    }
    w->link.phase = LINK_PENDING;
    w->link.offset = w->out.len;
    termc__buf_append(&w->out, copy.text, copy.len);
}

static void write_sequence(writer *w, const sequence *seq, int past_end) {
    switch (seq->kind) {
    case SEQ_SGR:
        write_sgr(w, seq, past_end);
        break;
    case SEQ_LINK_OPEN:
        if (past_end) break;
        settle_link(w); /* links do not nest */
        open_link(w, seq);
        break;
    case SEQ_LINK_CLOSE:
        if (past_end && w->link.phase == LINK_NONE) break;
        if (w->link.phase == LINK_PENDING) {
            settle_link(w);
            break;
        }
        w->link.phase = LINK_NONE;
        if (w->emitting) termc__buf_append(&w->out, seq->text, seq->len);
        break;
    case SEQ_CONTROL:
        if (!past_end && w->emitting) termc__buf_append(&w->out, seq->text, seq->len);
        break;
    }
}

static void write_text(writer *w, const char *s, size_t n) {
    if (!w->emitting || n == 0) return;
    termc__buf_append(&w->out, s, n);
    w->checkpoint.is_set = 0;
    if (w->link.phase == LINK_PENDING) w->link.phase = LINK_VISIBLE;
}

static void begin(writer *w) {
    size_t i;
    if (w->emitting) return;
    w->emitting = 1;
    for (i = 0; i < w->styles.count; i++) {
        const active_style *style = &w->styles.items[i];
        termc__buf_puts(&w->out, style->is_c1 ? "\302\233" : "\033[");
        termc__buf_append(&w->out, style->params, style->len);
        termc__buf_putc(&w->out, 'm');
    }
    if (w->link.phase != LINK_NONE) open_link(w, &w->link.seq);
}

static void discard_pending(writer *w) {
    if (w->link.phase != LINK_VISIBLE) settle_link(w);
    if (!w->checkpoint.is_set) return;
    w->out.len = w->checkpoint.out_len;
    w->styles = w->checkpoint.styles;
    w->link = w->checkpoint.link;
    w->checkpoint.is_set = 0;
}

char *termc_slice_ansi(const char *s, size_t len, size_t start, size_t end, size_t *out_len) {
    size_t n = termc__len(s, len), i = 0, position = 0;
    writer w;
    memset(&w, 0, sizeof w);
    while (i < n && start < end) {
        sequence seq;
        size_t cluster_end, width, text;
        if (parse_sequence(s + i, n - i, &seq)) {
            write_sequence(&w, &seq, position >= end);
            i += seq.len;
            continue;
        }
        /* A zero-width character at `end` belongs to the next slice. */
        if (position >= end) break;
        cluster_end = i + termc__cluster(s + i, n - i, skip_sequence, &width);
        if (width > end - position) {
            discard_pending(&w);
            break;
        }
        if (position >= start) begin(&w);
        for (text = i; i < cluster_end;) {
            if ((s[i] == ESC || s[i] == C1_LEAD) &&
                parse_sequence(s + i, cluster_end - i, &seq)) {
                write_text(&w, s + text, i - text);
                write_sequence(&w, &seq, 0);
                text = i += seq.len;
            } else {
                i++;
            }
        }
        write_text(&w, s + text, cluster_end - text);
        position += width;
    }
    if (w.emitting) {
        settle_link(&w);
        while (w.styles.count) termc__buf_put_sgr(&w.out, w.styles.items[--w.styles.count].close);
    }
    return termc__buf_finish(&w.out, out_len);
}
