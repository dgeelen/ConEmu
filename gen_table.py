#!/usr/bin/env python3
"""Emit the C++ interval[] table of console-width-2 symbol/emoji codepoints,
parsed from the bare-conhost probe report."""
import re

wide = set()
text = open("console-width-probe-result-bare-cmd.txt", encoding="utf-8-sig").read()
for line in text.splitlines():
    m = re.match(r"\s*width-2 codepoints:\s*(.*)", line)
    if not m:
        continue
    for tok in m.group(1).split(","):
        r = re.findall(r"U\+([0-9A-Fa-f]+)", tok)
        if len(r) == 2:
            wide.update(range(int(r[0], 16), int(r[1], 16) + 1))
        elif len(r) == 1:
            wide.add(int(r[0], 16))

# collapse to sorted intervals
cps = sorted(wide)
intervals = []
start = prev = cps[0]
for c in cps[1:]:
    if c == prev + 1:
        prev = c
        continue
    intervals.append((start, prev))
    start = prev = c
intervals.append((start, prev))

# format three per line, like the combining[] table
parts = ["{{ 0x{:04X}, 0x{:04X} }}".format(a, b) for a, b in intervals]
lines = []
for i in range(0, len(parts), 3):
    lines.append("\t\t" + ", ".join(parts[i:i + 3]) + ",")
# drop trailing comma on last entry
lines[-1] = lines[-1].rstrip(",")
print("\n".join(lines))
print("\n// {} intervals, first=U+{:04X} last=U+{:04X}".format(
    len(intervals), intervals[0][0], intervals[-1][1]))
