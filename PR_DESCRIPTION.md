# Fix DECAWM (autowrap-off) handling and cursor tracking in the Cygwin connector

## Summary

Full-screen TUI apps run through the Cygwin/MSYS connector were corrupted
because ConEmu did not honor **DECAWM off** (`ESC [ ? 7 l`): the real Windows
console kept auto-wrapping, so apps that disable wrap to draw a full-width
last column got pushed onto the next line. Fixing that exposed a second,
previously masked defect — the reported cursor column collapsed to 1 on a
filled line — plus a long-standing mismatch between ConEmu's character-width
table and what the console actually renders for symbols/emoji.

This PR makes autowrap-off behave correctly end-to-end, and aligns the width
table with the console.

## Changes

**1. Honor DECAWM on the real console, and keep the connector cursor at the margin**
- `ESC [ ? 7 l/h` now translates to `SetConsoleMode` (`ENABLE_WRAP_AT_EOL_OUTPUT`)
  so the real console stops wrapping — previously it only set internal flags.
- `ExtWriteText` no longer wraps its tracked cursor at the buffer edge when
  autowrap is off (it clamps to the last column), and after each write it pins
  the console cursor to the parked column computed from character **display
  widths** (via `get_wcwidth`), because the console wraps its own cursor at the
  margin and miscounts wide glyphs in this non-VT path. `wcwidth.cpp` is now
  compiled into ConEmuHk.
- These two halves are one commit: the cursor fix is gated on the wrap mode the
  first half clears, so it is inert without it.

**2. Advance the `condata::Table` cursor by character display width**
- `Table::Write` stepped one cell per `wchar_t`; wide glyphs (CJK, emoji) now
  advance by their width, keeping the table cursor in sync. (Internal
  correctness; no visible change today.)

**3. Match `is_char_cjk` to the console's width-2 set for symbols/emoji**
- The old table both under- and over-reported vs the console: the
  `0x232a`–`0x2e80` gap and the `0x1F5FF` SMP cutoff left common symbols/emoji
  at width 1, while the blanket `0x1F300`–`0x1F5FF` rule marked ~200
  console-width-1 pictographs as width 2.
- Replaced the blanket SMP rule with a sorted interval table of exactly the
  codepoints the console renders width-2, measured empirically (see Testing),
  looked up via the existing `bisearch`. Adds `WcWidth` unit tests.

## Testing

- **Unit tests:** new `src/common/wcwidth_test.cpp` (`WcWidth.*`, 6 cases)
  covers the width-2 set, the codepoints that must stay width-1, and range
  boundaries. Runs in the existing `Tests` suite.
- **Behavioral verification (manual):** two probe scripts drive a cygwin
  session and read back the cursor via DSR (`ESC [ 6 n`):
  - `cursor_at_col.py` — writes lines of increasing length with DECAWM off and
    checks the cursor never wraps past the last column.
  - `cursor_probe.py --count {0,1,2}` — writes full-width rows (0, 1, or 2
    width-2 `✅` per row) and checks every row's cursor position.

  Before: every full-width row mismatched (46/46 per run, cursor reported at
  column 1). After: **0 mismatches** across all four runs, including emoji
  rows. Width-2 truth for the table was obtained by writing each codepoint and
  reading the cursor advance (`GetConsoleScreenBufferInfo`) in **bare conhost**.

  > The probe scripts are attached to this PR rather than committed: they need a
  > built ConEmu + connector + Cygwin to run, and the repo keeps its tests as
  > C++/gtest. They are the documented manual check for changes 1–2, which can't
  > be unit-tested without a live console.

## Notes

- Width-2 results are specific to the conhost generation they were measured on
  (Windows 11 build 26100); conhost's table varies across Windows builds. The
  measured set is documented and regenerable.
- No change to `is_char_combining`/`is_char_ambiguous`, box-drawing, or any
  non-connector write path.

🤖 Generated with [Claude Code](https://claude.com/claude-code)
