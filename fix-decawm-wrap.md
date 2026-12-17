# Session summary — status

Everything below the separator is the original plan/investigation record. This
top section is where things actually landed.

## What was fixed

Full-screen TUI apps run through the Cygwin connector were corrupted because
DECAWM off (`ESC [ ? 7 l`) wasn't honored on the real console. Fixing that
exposed a cursor-position desync, and separately the width table disagreed with
the console for symbols/emoji. Four fixes, landed as **3 commits** on branch
`fix-decawm-wrap`:

- `08f68ddb9` **Make DECAWM-off behave correctly in the Cygwin connector**
  (Fix 1 + Fix 4, merged since Fix 4 is inert without Fix 1):
  - `Ansi.cpp` — translate DECAWM to `SetConsoleMode`
    (`ENABLE_WRAP_AT_EOL_OUTPUT`) so the real console stops wrapping.
  - `ExtConsole.cpp` — don't wrap the tracked cursor at the margin when
    autowrap is off (clamp), and after each write pin the console cursor to the
    parked column computed from `get_wcwidth` (wide glyphs = 2 cells). Adds
    `wcwidth.cpp` to `ConEmuHk.vcxproj`.
- `a4a09ac23` **Advance the Table cursor by character display width**
  (`ConData.cpp`, `Table::Write`) — internal correctness, no visible change.
- `a547fdf6a` **Match `is_char_cjk` to the console's width-2 set** — replace the
  blanket `0x1F300-0x1F5FF` rule with a measured, sorted `bisearch` table;
  adds `WcWidth` unit tests.

## How it was diagnosed

Ground truth for cursor/width behavior was measured against **bare conhost**
(Windows 11 build 26100) by writing codepoints and reading the cursor advance —
never trusting a probe run *inside* ConEmu (that path is contaminated by the
hooks). Temporary logging in `ExtWriteText` pinpointed that, with wrap disabled,
the tracked cursor still wrapped at the margin and miscounted wide glyphs.

## Testing / current state

- Builds clean **x64 + Win32** Release. (Toolchain notes below.)
- `Tests_Release_x64.exe`: **96 passed / 5 failed**; the 5 are pre-existing
  environment-dependent failures (`ServerDllTest.RunGuiMacro_*`,
  `Ansi.CheckFishPrompt`, `Ansi.CheckLineFeed*`), unchanged from the baseline.
  New `WcWidth.*` (6 tests) all pass.
- Behavioral probes (`claude-deck/test/`, run via `run-probe-dev.cmd`):
  `cursor_at_col.py` and `cursor_probe.py --count 0|1|2` all go from 46
  mismatches to **0**, including emoji rows.

## Build / toolchain notes (this machine)

- MSBuild from **VS18 Insiders**; the projects pin `v141_xp`/`v142`, which
  aren't installed, so build with
  `/p:PlatformToolset=v143 /p:WindowsTargetPlatformVersion=10.0.26100.0`.
- Submodules must be initialized (`git submodule update --init --recursive`).
- The Cygwin connector is a **separate repo** (`../cygwin-connector`), built
  with Cygwin64 gcc; `conemu-cyg-64.exe` is copied into `Release\ConEmu\`.

## Helper scripts (repo root, untracked)

- `run-dev.cmd` — run the dev (or installed) build against `dev` / `real` /
  `live` config. `run-dev.cmd dev -cfg live` = fixed build on your real live
  settings (close installed ConEmu first).
- `run-probe-dev.cmd` + `claude-deck/test/run_probes.sh` — run the probes
  headlessly and write result files.
- `deploy-fix-to-install.ps1` — patch the installed binaries (self-elevates,
  backs up to `…\ConEmu\_fix_backup`, `-Restore` reverts, `-IncludeConnector`
  copies the built connector).
- `console-width-probe.ps1`, `gen_table.py`, `width_diff.py` — measure conhost
  widths and (re)generate the `is_char_cjk` table.
- `PR_DESCRIPTION.md` — drafted PR body (probes to be attached, not committed —
  ConEmu keeps no in-repo probe scripts).

## Where we stand / next steps

- All fixes committed on `fix-decawm-wrap`; PR description drafted.
- **Now:** daily-drive via `run-dev.cmd dev -cfg live` to shake it out.
- **Then:** if solid, `deploy-fix-to-install.ps1 -IncludeConnector` to run it as
  the real install — **disable ConEmu auto-update first**, or an update will
  overwrite the patched (same-version `230724`) binaries.
- Loose ends: `Release/.gitignore` change is uncommitted (unrelated dev-instance
  ignores); the sections below still label the connector fix "Fix 4" though it's
  merged into commit `08f68ddb9`.

---

# Fix: translate DECAWM to SetConsoleMode on the real console

## Problem

When the Cygwin connector is active, DECAWM off (`\x1b[?7l`) only sets
internal flags (`gDisplayOpt.WrapWasSet`/`WrapAt`) but never calls
`SetConsoleMode` to clear `ENABLE_WRAP_AT_EOL_OUTPUT` on the real Windows
console. The real console keeps auto-wrapping, which breaks full-screen TUI
apps that rely on DECAWM off to prevent line wrapping.

## Where to change

**One file: `src/ConEmuHk/Ansi.cpp`**, in the DECAWM handler at the
existing `case 7:` block (currently around line 3268).

## Current code (around line 3268)

```cpp
case 7:
    //ESC [ ? 7 h
    //    DECAWM (default off): Set autowrap on.  ...
    //ESC [ = 7 h
    //    Enables line wrapping
    //ESC [ 7 ; _col_ h
    //    Our extension. _col_ - wrap at column (1-based), default = 80
    if ((gDisplayOpt.WrapWasSet = (Code.Action == L'h')))
    {
        gDisplayOpt.WrapAt = ((Code.ArgC > 1) && (Code.ArgV[1] > 0)) ? static_cast<SHORT>(Code.ArgV[1]) : 80;
    }
    break;
```

This sets internal flags only. The real console's `ENABLE_WRAP_AT_EOL_OUTPUT`
mode is never touched.

## What to add

After the existing `gDisplayOpt` flag logic, add a `SetConsoleMode` call
that mirrors the DECAWM state onto the real console. The pattern already
exists elsewhere in the codebase — see `ExtConsole.cpp:1193` for a
reference.

Add to the `case 7:` block, after the existing if-block:

```cpp
case 7:
    if ((gDisplayOpt.WrapWasSet = (Code.Action == L'h')))
    {
        gDisplayOpt.WrapAt = ((Code.ArgC > 1) && (Code.ArgV[1] > 0)) ? static_cast<SHORT>(Code.ArgV[1]) : 80;
    }
    // Translate DECAWM to the real console's wrap mode.
    // The real Windows console does not understand VT sequences;
    // it has its own ENABLE_WRAP_AT_EOL_OUTPUT flag via SetConsoleMode.
    {
        DWORD Mode = 0;
        if (GetConsoleMode(hConsoleOutput, &Mode))
        {
            if (Code.Action == L'h')
                Mode |= ENABLE_WRAP_AT_EOL_OUTPUT;
            else
                Mode &= ~ENABLE_WRAP_AT_EOL_OUTPUT;
            SetConsoleMode(hConsoleOutput, Mode);
        }
    }
    break;
```

## Important details

- `hConsoleOutput` is already in scope — it is a local variable in the
  enclosing function (`WriteProcessed3`), obtained from
  `GetStdHandle(STD_OUTPUT_HANDLE)`. The commented-out code at line 3447
  used the same variable.

- Use raw `GetConsoleMode`, not `GetConsoleModeCached`. The cached version
  (in `hlpConsole.cpp`) caches for 250ms and is used in the write path.
  After our `SetConsoleMode` call, the cache will naturally refresh on the
  next read (within 250ms or when `bForced` is set). The existing
  `ewtf_DontWrap` code at `ExtConsole.cpp:1193` also uses raw
  `SetConsoleMode` without explicit cache invalidation.

- `Code.Action` is `L'h'` for "set" (enable DECAWM = enable wrap) and
  `L'l'` for "reset" (disable DECAWM = disable wrap). This matches the
  commented-out code at line 3447-3457.

- The commented-out code at lines 3431-3458 is a SEPARATE switch block
  that was never active. Do NOT uncomment it — it handles mode numbers
  0/1/2/3 (screen size modes) that are unrelated. Our fix goes in the
  ACTIVE `case 7:` block at line 3268.

## How to test

1. Build the x64 Release configuration.
2. Run `run-dev.cmd dev -cfg dev` (dev.xml now has the connector enabled).
3. In the Cygwin bash that opens, run:
   ```
   python3 /cygdrive/c/source/claude-deck/test/cursor_probe.py --count 1
   ```
4. **Before fix**: every row shows `*** ROW MISMATCH` — the cursor wraps
   on every line containing a ✅ emoji.
5. **After fix**: zero mismatches — cursor tracks perfectly, matching the
   `--count 0` (control) results.

## What NOT to change

- Do NOT touch `ExtConsole.cpp` — the `ewtf_WrapAt` / `bWrap` logic there
  will automatically pick up the new console mode because it reads
  `ENABLE_WRAP_AT_EOL_OUTPUT` via `GetConsoleMode` (line 1069).
- Do NOT touch `ConAnsiImpl.cpp` — the connector/server-side ANSI
  processor already handles DECAWM correctly in its internal Table state.
- Do NOT uncomment the old switch block at lines 3431-3458.

---

# Fix 2: Table cursor should advance by character display width

## Problem

`Table::Write` in `ConData.cpp` advances the cursor by +1 per `wchar_t`,
regardless of character display width. BMP characters with display width 2
(e.g. ✅ U+2705, ❌ U+274C, ⭐ U+2B50) advance the Table cursor by 1
instead of 2, causing the Table's cursor position to drift out of sync.

This doesn't cause visible symptoms today (the GUI reads the real console,
not the Table), but it's a correctness bug that will matter if ConEmu ever
uses the Table for display or cursor reporting (there's a
`// #condata need to implement` TODO at `ConAnsiImpl.cpp:675` for exactly
that).

## Where to change

**One file: `src/ConEmuCD/ConData.cpp`**, line 1276.

## Current code (line 1276)

```cpp
// advance cursor position
SetCursor({m_Cursor.x + 1, m_Cursor.y});
```

## Fix

Add `#include "../common/wcwidth.h"` to the includes at the top of the
file (after the existing `#include "../common/CEStr.h"` on line 34), then
change line 1276:

```cpp
// advance cursor position
const int w = get_wcwidth(static_cast<ucs32>(text[pos]));
SetCursor({m_Cursor.x + (w > 0 ? w : 1), m_Cursor.y});
```

## Details

- `get_wcwidth` is declared in `common/wcwidth.h` (line 46) as
  `int get_wcwidth(ucs32 ucs)`. It returns 2 for CJK and wide characters.
  The `ucs32` type is a 32-bit unsigned int.

- `text[pos]` is a `wchar_t` (16-bit). For BMP characters like U+2705 the
  cast to `ucs32` is safe. For surrogate pairs (above U+FFFF), each
  surrogate half is processed as a separate `wchar_t`, each advancing +1.
  Since surrogate pairs represent width-2 characters, the 1+1 = 2 advance
  is accidentally correct. No surrogate decoding is needed.

- `get_wcwidth` can return -1 for control characters, 0 for combining
  marks, 1 for normal characters, or 2 for wide characters. The guard
  `w > 0 ? w : 1` preserves the existing +1 behavior for unexpected
  return values. Control characters and combining marks are already
  handled before reaching line 1276 (see the assert on line 1270).

- The `is_char_cjk` table in `wcwidth.cpp` has the same gap as before
  (U+2705 falls between 0x232a and 0x2e80), so `get_wcwidth(0x2705)`
  currently returns 1. This means the Table fix alone won't help for ✅
  until the width table is also updated. But the fix is still correct —
  it moves the cursor advancement from hardcoded +1 to
  whatever-the-width-function-says, which is the right architecture. The
  width table is a separate concern.

## How to test

This fix has no user-visible effect today (the GUI reads the real console).
It can be verified by enabling `TABLE_UNITTESTS` (line 43 of ConData.cpp)
and adding a test that writes a known-width-2 CJK character (e.g. U+3131,
which IS in ConEmu's width table) and checks the cursor position.

---

# Fix 3: Match the width table to the Windows console for symbols/emoji

> NOTE: This section was revised after empirical measurement. The original
> draft proposed adding whole blocks (`0x2600-0x26FF`, `0x2700-0x27BF`,
> `0x2B00-0x2BFF`, and extending SMP to `0x1F9FF`). Measurement showed that
> is wrong — whole blocks over-mark hundreds of codepoints the console
> renders width-1. See "Why not whole blocks" below.

## Problem

`is_char_cjk()` in `wcwidth.cpp` decides which characters are width-2. It
disagrees with the Windows console in **two** directions:

- **Under-reports (491 codepoints):** the gap between `0x232a` and `0x2e80`
  excludes common symbols/emoji (✅ U+2705, ❌ U+274C, ⭐ U+2B50, all
  emoticons U+1F600-1F64F, transport U+1F680-…), and the SMP rule stops at
  `0x1F5FF`. The console renders all of these width-2; ConEmu says width-1.
- **Over-reports (209 codepoints):** the blanket `0x1F300 <= ucs <= 0x1F5FF`
  rule marks the *entire* block width-2, but the console treats 209 of them
  (weather/map/office symbols: 🌡 U+1F321, 🗺 U+1F5FA, 🏔 U+1F3D4, …) as
  width-1. This is a pre-existing bug, independent of the under-reporting.

## Ground truth & methodology

There is no Win32 API that returns a glyph's cell width. The authoritative
width is **what conhost does**, measured by cursor advance: write the
codepoint with `WriteConsoleW`, read `dwCursorPosition.X` via
`GetConsoleScreenBufferInfo`. `console-width-probe.ps1` (repo root) sweeps
the four blocks and reports it; `width_diff.py` diffs that against the
current `is_char_cjk()`.

Caveats that shaped the fix:
- **Run in BARE conhost.** Measured on Win11 build 26100, classic console
  window. The numbers are specific to that conhost; its width table varies
  by Windows build, so this matches one generation, not a universal truth.
- **Do NOT trust a probe run inside ConEmu.** It reads the conhost cursor
  through ConEmuHk's hooks and is a contaminated hybrid (some codepoints
  reflect conhost, some reflect `is_char_cjk`). The bare-conhost run is the
  only clean signal for the *target*; the source code is the clean signal
  for the *current* state.

## Why not whole blocks

Whole-block ranges add the 491 needed codepoints but also re-mark hundreds
of console-width-1 codepoints as width-2 (new over-reporting), and they
never fix the existing 209-codepoint over-report. Across the four blocks the
console marks only ~1050 of ~3300 codepoints width-2 — the set is sparse
and must be enumerated, not approximated by blocks.

## Where to change

**One file: `src/common/wcwidth.cpp`**, in `is_char_cjk()` (line 196).

## Fix: a sorted interval table + bisearch

Match `is_char_combining()`'s existing pattern (it already `bisearch`es a
sorted `interval[]` table). This keeps the boolean fast-path for CJK/Latin
text and confines the sparse symbol/emoji set to one generated table.

1. **Remove** the blanket SMP line from the boolean expression (the table
   below covers SMP precisely, fixing the 209-codepoint over-report):

   ```cpp
           (ucs >= 0x1F300 && ucs <= 0x1F5FF) || /* Miscellaneous Symbols and Pictographs */
   ```

2. **Restructure** `is_char_cjk()` so the existing fast-path runs first,
   then falls through to a `bisearch` over the new table:

   ```cpp
   bool is_char_cjk(ucs32 ucs)
   {
       if (ucs >= 0x1100
           && ((ucs <= 0x115f) ||                  /* Hangul Jamo init. consonants */
               (ucs == 0x2329 || ucs == 0x232a) || /* Angular brackets */
               (ucs >= 0x2e80 && ucs <= 0xa4cf &&
                   ucs != 0x303f) ||               /* CJK ... Yi */
               (ucs >= 0xac00 && ucs <= 0xd7a3) || /* Hangul Syllables */
               (ucs >= 0xf900 && ucs <= 0xfaff) || /* CJK Compatibility Ideographs */
               (ucs >= 0xfe10 && ucs <= 0xfe19) || /* Vertical forms */
               (ucs >= 0xfe30 && ucs <= 0xfe6f) || /* CJK Compatibility Forms */
               (ucs >= 0xff00 && ucs <= 0xff60) || /* Fullwidth Forms */
               (ucs >= 0xffe0 && ucs <= 0xffe6) ||
               (ucs >= 0x20000 && ucs <= 0x2fffd) ||
               (ucs >= 0x30000 && ucs <= 0x3fffd)))
           return true;

       /* Symbol/emoji codepoints the Windows console renders width-2.
        * Sparse, so enumerated rather than approximated by whole blocks.
        * Measured by cursor-advance probe against conhost (Win11 26100);
        * regenerate with gen_table.py if targeting a different build. */
       static const struct interval cjk_wide[] =
       {
           { 0x2614, 0x2615 }, { 0x2630, 0x2637 }, { 0x2648, 0x2653 },
           { 0x267F, 0x267F }, { 0x268A, 0x268F }, { 0x2693, 0x2693 },
           { 0x26A1, 0x26A1 }, { 0x26AA, 0x26AB }, { 0x26BD, 0x26BE },
           { 0x26C4, 0x26C5 }, { 0x26CE, 0x26CE }, { 0x26D4, 0x26D4 },
           { 0x26EA, 0x26EA }, { 0x26F2, 0x26F3 }, { 0x26F5, 0x26F5 },
           { 0x26FA, 0x26FA }, { 0x26FD, 0x26FD }, { 0x2705, 0x2705 },
           { 0x270A, 0x270B }, { 0x2728, 0x2728 }, { 0x274C, 0x274C },
           { 0x274E, 0x274E }, { 0x2753, 0x2755 }, { 0x2757, 0x2757 },
           { 0x2795, 0x2797 }, { 0x27B0, 0x27B0 }, { 0x27BF, 0x27BF },
           { 0x2B1B, 0x2B1C }, { 0x2B50, 0x2B50 }, { 0x2B55, 0x2B55 },
           { 0x1F300, 0x1F320 }, { 0x1F32D, 0x1F335 }, { 0x1F337, 0x1F37C },
           { 0x1F37E, 0x1F393 }, { 0x1F3A0, 0x1F3CA }, { 0x1F3CF, 0x1F3D3 },
           { 0x1F3E0, 0x1F3F0 }, { 0x1F3F4, 0x1F3F4 }, { 0x1F3F8, 0x1F43E },
           { 0x1F440, 0x1F440 }, { 0x1F442, 0x1F4FC }, { 0x1F4FF, 0x1F53D },
           { 0x1F54B, 0x1F54E }, { 0x1F550, 0x1F567 }, { 0x1F57A, 0x1F57A },
           { 0x1F595, 0x1F596 }, { 0x1F5A4, 0x1F5A4 }, { 0x1F5FB, 0x1F64F },
           { 0x1F680, 0x1F6C5 }, { 0x1F6CC, 0x1F6CC }, { 0x1F6D0, 0x1F6D2 },
           { 0x1F6D5, 0x1F6D7 }, { 0x1F6DC, 0x1F6DF }, { 0x1F6EB, 0x1F6EC },
           { 0x1F6F4, 0x1F6FC }, { 0x1F7E0, 0x1F7EB }, { 0x1F7F0, 0x1F7F0 },
           { 0x1F90C, 0x1F93A }, { 0x1F93C, 0x1F945 }, { 0x1F947, 0x1F9FF }
       };
       return bisearch(ucs, cjk_wide, countof(cjk_wide));
   }
   ```

   60 intervals (first U+2614, last U+1F9FF). Latin text costs one extra
   integer compare (`bisearch` early-returns when `ucs < table[0].first`);
   CJK matches the fast-path and never reaches the table.

## Remove the TODO

Delete the now-resolved comment near line 288:
```cpp
//TODO: Add (0x2700 ... 0x27BF) Dingbats (gh-722)?
```

## Confirmed width-2 characters (bare conhost, Win11 26100)

| Char | Codepoint | Block | Before | After |
|------|-----------|-------|--------|-------|
| ✅ | U+2705 | Dingbats | 1 | 2 |
| ❌ | U+274C | Dingbats | 1 | 2 |
| ⭐ | U+2B50 | Misc Symbols & Arrows | 1 | 2 |
| 🌡 | U+1F321 | Misc Symbols & Pictographs | 2 (wrong) | 1 |
| ㄱ | U+3131 | CJK (Hangul) | 2 | 2 |
| 🔄 | U+1F504 | Misc Symbols & Pictographs | 2 | 2 |

## What NOT to change

- Do NOT use whole blocks — see "Why not whole blocks".
- The table must stay **sorted and non-overlapping** for `bisearch`;
  regenerate it with `gen_table.py` rather than editing by hand.
- Do NOT add box-drawing (0x2500-0x257F) or block elements
  (0x2580-0x259F); the console renders those width-1.
- Do NOT change `is_char_combining()` or `is_char_ambiguous()` — separate
  concerns. `is_char_ambiguous()` overlaps some 0x2600 codepoints but is
  only consulted in CJK-legacy mode; putting the measured set in
  `is_char_cjk()` makes these unconditionally width-2, matching the console.

## Reality check before investing

ConEmu currently mis-renders ~700 codepoints in these blocks vs conhost
(491 too narrow, 209 too wide). The 491 include common emoji, so the gain
is real for emoji-heavy TUIs — but it is invisible for normal text, and
Fix 1 is what resolves the actual reported wrap bug. Confirm emoji actually
look misaligned in the dev build before committing to this table.

---

# Fix 4: Keep the connector cursor at the margin when autowrap is off

## Ordering: this completes Fix 1 — it must come *with or after* it, never before

Fix 4 is gated on the console's real wrap mode:
`bWrap = (Mode & ENABLE_WRAP_AT_EOL_OUTPUT)`. That bit is only cleared
because **Fix 1** translates DECAWM-off into `SetConsoleMode`. Applied
*before* Fix 1, `bWrap` is still true, so both new branches below are gated
off and the change is dead code. So Fix 4 is the second half of "make
DECAWM-off correct" — keep it in the same commit as Fix 1 or in a commit
that follows it.

## Problem

Fixing the wrap (Fix 1) exposed a pre-existing cursor desync that was
previously masked: when a line filled the width with DECAWM off, the
reported cursor landed at column 1 instead of the last column. (While lines
still wrapped, a cursor-position probe hit a row mismatch first and never
checked the column.) Two causes in `ExtWriteText`
(`src/ConEmuHk/ExtConsole.cpp`):

1. The per-character path wraps at `x2 >= WrapAtCol` **without checking
   `bWrap`**, so it wrapped its tracked cursor at the buffer edge even when
   autowrap was off.
2. It advances the tracked column by **one per `wchar_t`** (`x2++`), so
   wide glyphs (CJK, emoji) are undercounted; with a wide glyph present the
   tracked column never reaches the margin, while the real console — which
   counts cells, and wraps its own cursor at EOL even with the wrap flag
   cleared in this non-VT connector path — is left wrapped to the next
   row's start.

Bare conhost handles DECAWM-off correctly (cursor parks in the last column),
so this is purely ConEmu's connector emulation.

## Fix

In `ExtWriteText`:

- **Honor autowrap at the margin.** Only wrap (`x2 = 0; ++y2`) when
  `bWrap || bVirtualWrap`; otherwise clamp `x2 = WrapAtCol - 1` so the
  tracked cursor parks in the last column instead of advancing a row.
- **Pin the real cursor by display width.** After the write, when autowrap
  is off and the buffer holds no control chars, recompute the parked column
  as `min(startX + sum(get_wcwidth(ch)), WrapAtCol - 1)` on the original row
  and `SetConsoleCursorPosition` there. Using `get_wcwidth` makes wide
  glyphs count as two cells, matching the console.

This needs `get_wcwidth`, so `common/wcwidth.cpp` is added to
`ConEmuHk.vcxproj` (ConEmuHk linked common-kernel, not common-user, so it
did not have it). That also brings Fix 3's width table to the connector.

## How it was found / verified

Self-contained file logging in `ExtWriteText` (entry `bWrap`/`WrapAtCol`/
`Mode`, the margin event, and the real console cursor at exit) showed
`bWrap=0` yet the cursor driven to column 0. The probes
`test/cursor_at_col.py` (margin sweep) and `test/cursor_probe.py --count
0|1|2` (run via `run-probe-dev.cmd`) go from 46 mismatches to **0** across
all cases, including emoji rows.
