#!/usr/bin/env python3
# This Source Code Form is subject to the terms of the Mozilla Public
# License, v. 2.0. If a copy of the MPL was not distributed with this
# file, You can obtain one at https://mozilla.org/MPL/2.0/.
"""Generate src/unicode_tables.h and src/regex_tables.h from Unicode data.

    tools/gen_tables.py UCD_DIR             use the data files in UCD_DIR
    tools/gen_tables.py UCD_DIR --download  fetch them into UCD_DIR first

The generated files are committed, so building the library needs neither
Python nor network access.
"""

import argparse
import pathlib
import urllib.request

UNICODE_VERSION = "18.0.0"
BASE_URL = f"https://www.unicode.org/Public/{UNICODE_VERSION}/"
FILES = [
    "ucd/EastAsianWidth.txt",
    "ucd/DerivedCoreProperties.txt",
    "ucd/auxiliary/GraphemeBreakProperty.txt",
    "ucd/extracted/DerivedGeneralCategory.txt",
    "ucd/emoji/emoji-data.txt",
    "ucd/emoji/emoji-variation-sequences.txt",
    "emoji/emoji-test.txt",
]

SRC = pathlib.Path(__file__).resolve().parent.parent / "src"
N = 0x110000
BLOCK = 128

GCB = ["Other", "CR", "LF", "Control", "Extend", "ZWJ", "Regional_Indicator",
       "Prepend", "SpacingMark", "L", "V", "T", "LV", "LVT"]
INCB = {"Consonant": 1, "Linker": 2, "Extend": 3}

# Bit layout of a property record. Keep in sync with src/internal.h.
INCB_SHIFT = 4
PICTOGRAPHIC = 1 << 6
WIDE = 1 << 7
AMBIGUOUS = 1 << 8
INVISIBLE = 1 << 9
EMOJI = 1 << 10
EMOJI_PRESENTATION = 1 << 11
MODIFIER_BASE = 1 << 12

# Visible format characters (spacing Prepended_Concatenation_Mark).
PREPENDED_MARKS = {*range(0x600, 0x606), 0x6DD, 0x890, 0x891, 0x8E2, 0x110BD, 0x110CD}


def rows(path):
    """Yield (first, last, [fields...]) for each data line."""
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        fields = [f.strip() for f in line.split(";")]
        first, _, last = fields[0].partition("..")
        yield int(first, 16), int(last or first, 16), fields[1:]


def build_properties(ucd):
    prop = [0] * N

    def mark(path, wanted, bits):
        for a, b, f in rows(ucd / path):
            if f[0] in wanted:
                for c in range(a, b + 1):
                    prop[c] |= bits

    for a, b, f in rows(ucd / "GraphemeBreakProperty.txt"):
        for c in range(a, b + 1):
            prop[c] |= GCB.index(f[0])
    for a, b, f in rows(ucd / "DerivedCoreProperties.txt"):
        if f[0] == "InCB":
            for c in range(a, b + 1):
                prop[c] |= INCB[f[1]] << INCB_SHIFT

    mark("EastAsianWidth.txt", {"W", "F"}, WIDE)
    mark("EastAsianWidth.txt", {"A"}, AMBIGUOUS)
    mark("emoji-data.txt", {"Extended_Pictographic"}, PICTOGRAPHIC)
    mark("emoji-data.txt", {"Emoji"}, EMOJI)
    mark("emoji-data.txt", {"Emoji_Presentation"}, EMOJI_PRESENTATION)
    mark("emoji-data.txt", {"Emoji_Modifier_Base"}, MODIFIER_BASE)
    mark("DerivedCoreProperties.txt", {"Default_Ignorable_Code_Point"}, INVISIBLE)
    mark("DerivedGeneralCategory.txt", {"Cc", "Cf", "Mn", "Me"}, INVISIBLE)
    for c in PREPENDED_MARKS:
        prop[c] &= ~INVISIBLE
    return prop


def emoji_sequences(ucd):
    seqs = set()
    for line in (ucd / "emoji-test.txt").read_text(encoding="utf-8").splitlines():
        if line and line[0] != "#":
            seqs.add(tuple(int(x, 16) for x in line.split(";")[0].split()))
    # A redundant VS16 after a character that is already an emoji by default.
    for line in (ucd / "emoji-variation-sequences.txt").read_text(encoding="utf-8").splitlines():
        line = line.split("#")[0]
        if "emoji style" in line:
            cps = tuple(int(x, 16) for x in line.split(";")[0].split())
            if cps[:1] in seqs:
                seqs.add(cps)
    return seqs


def minimal_automaton(seqs):
    """Return (nodes, root); a node is (accept, ((cp, target), ...))."""
    trie = [False, {}]
    for seq in seqs:
        node = trie
        for cp in seq:
            node = node[1].setdefault(cp, [False, {}])
        node[0] = True
    nodes, index = [], {}

    def intern(node):
        key = (node[0], tuple(sorted((cp, intern(t)) for cp, t in node[1].items())))
        if key not in index:
            index[key] = len(nodes)
            nodes.append(key)
        return index[key]

    return nodes, intern(trie)


def automaton_to_ere(nodes, root, encode, ranges):
    """Render the automaton as a POSIX ERE (bytes). `encode` turns one symbol
    of the automaton into the bytes that stand for it in the pattern. Without
    `ranges`, bracket expressions list every member."""
    def symbol_set(symbols):
        """One bracket expression (or literal) matching any of the symbols."""
        runs = []
        for s in symbols:
            if ranges and runs and runs[-1][1] == s - 1:
                runs[-1][1] = s
            else:
                runs.append([s, s])
        if len(symbols) == 1:
            return b"\\*" if symbols[0] == 0x2A else encode(symbols[0])
        out = b""
        for a, b in runs:
            out += encode(a)
            if b > a:
                out += (b"-" if b > a + 1 else b"") + encode(b)
        return b"[" + out + b"]"

    def expr(n):
        accept, edges = nodes[n]
        if not edges:
            return b""
        by_target = {}
        for symbol, target in edges:
            by_target.setdefault(target, []).append(symbol)
        alts = [symbol_set(symbols) + expr(target) for target, symbols in by_target.items()]
        body = b"|".join(alts)
        if accept:
            return b"(" + body + b")?"
        return b"(" + body + b")" if len(alts) > 1 and n != root else body
    return expr(root)


def ints(values, fmt="{}"):
    out, line = [], "   "
    for v in values:
        item = " " + fmt.format(v) + ","
        if len(line) + len(item) > 78:
            out.append(line)
            line = "   "
        line += item
    out.append(line)
    return "\n".join(out)


HEADER = ("/* This Source Code Form is subject to the terms of the Mozilla Public\n"
          " * License, v. 2.0. If a copy of the MPL was not distributed with this\n"
          " * file, You can obtain one at https://mozilla.org/MPL/2.0/. */\n\n"
          "/* Generated by tools/gen_tables.py from Unicode "
          f"{UNICODE_VERSION}. Do not edit. */\n")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("ucd", type=pathlib.Path)
    ap.add_argument("--download", action="store_true")
    args = ap.parse_args()
    if args.download:
        args.ucd.mkdir(parents=True, exist_ok=True)
        for f in FILES:
            urllib.request.urlretrieve(BASE_URL + f, args.ucd / f.rsplit("/", 1)[1])

    prop = build_properties(args.ucd)
    records = sorted(set(prop))
    assert len(records) <= 256
    rec_index = {r: i for i, r in enumerate(records)}
    blocks, block_index, stage1 = [], {}, []
    for i in range(0, N, BLOCK):
        b = tuple(rec_index[p] for p in prop[i:i + BLOCK])
        if b not in block_index:
            block_index[b] = len(blocks)
            blocks.append(b)
        stage1.append(block_index[b])
    assert len(blocks) <= 0xFFFF

    sequences = emoji_sequences(args.ucd)
    nodes, root = minimal_automaton(sequences)
    edges, node_rows = [], []
    for accept, node_edges in nodes:
        first = len(edges)
        for cp, target in node_edges:
            last = edges[-1] if len(edges) > first else None
            if last and last[1] == cp - 1 and last[2] == target:
                last[1] = cp
            else:
                edges.append([cp, cp, target])
        node_rows.append((first, len(edges) - first, int(accept)))

    out = HEADER
    out += "#ifndef TERMC_UNICODE_TABLES_H\n#define TERMC_UNICODE_TABLES_H\n\n#include <stdint.h>\n\n"
    out += f'#define UNICODE_VERSION_STRING "{UNICODE_VERSION}"\n'
    out += f"#define PROP_BLOCK {BLOCK}\n\n"
    out += f"static const uint16_t prop_records[{len(records)}] = {{\n{ints(records)}\n}};\n\n"
    out += f"static const uint16_t prop_stage1[{len(stage1)}] = {{\n{ints(stage1)}\n}};\n\n"
    flat = [v for b in blocks for v in b]
    out += f"static const uint8_t prop_stage2[{len(flat)}] = {{\n{ints(flat)}\n}};\n\n"
    out += "/* Minimal automaton over code points accepting every emoji sequence. */\n"
    out += "struct emoji_edge { uint32_t first, last; uint16_t target; };\n"
    out += "struct emoji_node { uint16_t first_edge, edge_count; uint8_t accept; };\n\n"
    out += f"#define EMOJI_ROOT {root}\n"
    out += f"static const struct emoji_node emoji_nodes[{len(node_rows)}] = {{\n"
    out += ints(["{%d,%d,%d}" % r for r in node_rows]) + "\n};\n\n"
    out += f"static const struct emoji_edge emoji_edges[{len(edges)}] = {{\n"
    out += ints(["{0x%X,0x%X,%d}" % tuple(e) for e in edges]) + "\n};\n\n#endif\n"
    (SRC / "unicode_tables.h").write_text(out)

    ere_utf8 = automaton_to_ere(nodes, root, lambda cp: chr(cp).encode(), ranges=False) + b"\0"
    byte_seqs = [tuple("".join(map(chr, q)).encode()) for q in sequences]
    ere_bytes = automaton_to_ere(
        *minimal_automaton(byte_seqs), lambda b: bytes([b]), ranges=True) + b"\0"
    out = HEADER
    out += "#ifndef TERMC_REGEX_TABLES_H\n#define TERMC_REGEX_TABLES_H\n\n"
    out += "/* POSIX EREs, too long for portable string literals. */\n\n"

    def ere_array(name, ere):
        return f"static const unsigned char {name}[{len(ere)}] = {{\n{ints(ere)}\n}};\n"

    out += "/* For single-byte locales such as \"C\". */\n"
    out += ere_array("emoji_ere_bytes", ere_bytes)
    out += """
/* For UTF-8 locales. Bracket members are listed rather than written as ranges
   because ranges are only defined for the POSIX locale: glibc follows the
   locale's collation order and rejects ranges of emoji. */
"""
    out += ere_array("emoji_ere_utf8", ere_utf8) + "\n#endif\n"
    (SRC / "regex_tables.h").write_text(out)

    print(f"records={len(records)} blocks={len(blocks)} "
          f"prop_bytes={2 * len(records) + 2 * len(stage1) + len(flat)} "
          f"emoji_nodes={len(nodes)} emoji_edges={len(edges)} ere={len(ere_bytes)}/{len(ere_utf8)}")


if __name__ == "__main__":
    main()
