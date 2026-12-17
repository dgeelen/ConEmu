#!/usr/bin/env python3
"""Diff conhost ground-truth widths (from bare-cmd probe) against ConEmu's
is_char_cjk() table, over the four ranges from fix-decawm-wrap.md Fix 3."""
import re
import sys

RANGES = [
    (0x2600, 0x26FF),
    (0x2700, 0x27BF),
    (0x2B00, 0x2BFF),
    (0x1F300, 0x1F9FF),
]


def is_char_cjk(ucs):
    """Exact transcription of src/common/wcwidth.cpp:196 (current source)."""
    return (ucs >= 0x1100 and (
        (ucs <= 0x115f) or
        (ucs == 0x2329 or ucs == 0x232a) or
        (0x2e80 <= ucs <= 0xa4cf and ucs != 0x303f) or
        (0xac00 <= ucs <= 0xd7a3) or
        (0xf900 <= ucs <= 0xfaff) or
        (0xfe10 <= ucs <= 0xfe19) or
        (0xfe30 <= ucs <= 0xfe6f) or
        (0xff00 <= ucs <= 0xff60) or
        (0xffe0 <= ucs <= 0xffe6) or
        (0x1F300 <= ucs <= 0x1F5FF) or
        (0x20000 <= ucs <= 0x2fffd) or
        (0x30000 <= ucs <= 0x3fffd)))


def parse_conhost_wide(path):
    """Extract the set of width-2 codepoints from the probe report."""
    wide = set()
    text = open(path, encoding="utf-8-sig").read()
    for line in text.splitlines():
        m = re.match(r"\s*width-2 codepoints:\s*(.*)", line)
        if not m:
            continue
        body = m.group(1)
        for tok in body.split(","):
            tok = tok.strip()
            rng = re.findall(r"U\+([0-9A-Fa-f]+)", tok)
            if len(rng) == 2:
                wide.update(range(int(rng[0], 16), int(rng[1], 16) + 1))
            elif len(rng) == 1:
                wide.add(int(rng[0], 16))
    return wide


def runs(cps):
    cps = sorted(cps)
    if not cps:
        return "(none)"
    out, start, prev = [], cps[0], cps[0]
    for c in cps[1:]:
        if c == prev + 1:
            prev = c
            continue
        out.append("U+%04X" % start if start == prev else "U+%04X-U+%04X" % (start, prev))
        start = prev = c
    out.append("U+%04X" % start if start == prev else "U+%04X-U+%04X" % (start, prev))
    return ", ".join(out)


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else "console-width-probe-result-bare-cmd.txt"
    conhost_wide = parse_conhost_wide(path)

    need_add = []   # conhost=2, is_char_cjk=false  -> ConEmu under-reports (must add)
    over_rep = []   # is_char_cjk=true, conhost=1    -> ConEmu over-reports (already too wide)
    agree2 = 0
    agree1 = 0
    for lo, hi in RANGES:
        for cp in range(lo, hi + 1):
            ch = is_char_cjk(cp)
            cw = cp in conhost_wide
            if cw and not ch:
                need_add.append(cp)
            elif ch and not cw:
                over_rep.append(cp)
            elif cw and ch:
                agree2 += 1
            else:
                agree1 += 1

    print("=== is_char_cjk() vs conhost ground truth (Fix 3 ranges) ===")
    print("source: %s" % path)
    print("agree width-2: %d    agree width-1: %d" % (agree2, agree1))
    print()
    print("(A) ConEmu UNDER-reports  [conhost=2, is_char_cjk=1]  -> Fix 3 must ADD %d cps:" % len(need_add))
    print("    " + runs(need_add))
    print()
    print("(B) ConEmu OVER-reports   [is_char_cjk=2, conhost=1]  -> already too wide, %d cps:" % len(over_rep))
    print("    " + runs(over_rep))


if __name__ == "__main__":
    main()
