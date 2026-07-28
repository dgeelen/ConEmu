<#
.SYNOPSIS
    Measure how many cells the Windows console actually gives each codepoint, by
    writing it and reading the cursor advance. Reports which characters the
    console treats as width-2 and diffs that against the ranges proposed in
    fix-decawm-wrap.md (Fix 3).

.DESCRIPTION
    There is no Win32 API that returns a glyph's cell width. The ground truth is
    the cursor advance after a write: SetConsoleCursorPosition to column 0,
    WriteConsoleW the codepoint, then GetConsoleScreenBufferInfo and read X.
    X == 0/1/2 is the width the console used.

    IMPORTANT: width is host-specific. conhost (classic console / cmd window),
    Windows Terminal, and ConEmu can each answer differently, and conhost's
    table changed across Windows builds. For Fix 3 you want BARE conhost:

      * Run in a classic console window: Win+R -> "cmd" -> then
        powershell -ExecutionPolicy Bypass -File console-width-probe.ps1
      * NOT inside Windows Terminal (different width engine).
      * To see what ConEmu's own console reports, run it inside the dev build.

    Output must go to a real console buffer; if stdout is redirected/piped the
    measurement APIs fail. Use -OutFile to also save the report.

.PARAMETER OutFile
    Optional path to also write the full report to.
#>
[CmdletBinding()]
param([string]$OutFile)

$src = @'
using System;
using System.Runtime.InteropServices;
public static class Con {
    [StructLayout(LayoutKind.Sequential)] public struct COORD { public short X; public short Y; }
    [StructLayout(LayoutKind.Sequential)] public struct SMALL_RECT { public short Left, Top, Right, Bottom; }
    [StructLayout(LayoutKind.Sequential)] public struct CSBI {
        public COORD dwSize; public COORD dwCursorPosition; public ushort wAttributes;
        public SMALL_RECT srWindow; public COORD dwMaximumWindowSize;
    }
    [DllImport("kernel32.dll", SetLastError=true)] public static extern IntPtr GetStdHandle(int n);
    [DllImport("kernel32.dll", SetLastError=true)] public static extern bool GetConsoleScreenBufferInfo(IntPtr h, out CSBI i);
    [DllImport("kernel32.dll", SetLastError=true)] public static extern bool SetConsoleCursorPosition(IntPtr h, COORD c);
    [DllImport("kernel32.dll", SetLastError=true, CharSet=CharSet.Unicode)]
    public static extern bool WriteConsoleW(IntPtr h, string s, uint n, out uint written, IntPtr reserved);

    public static IntPtr Out = GetStdHandle(-11);

    // Measure cursor advance for one codepoint written at column 0 of probeRow.
    public static int Width(int cp, short probeRow) {
        COORD home; home.X = 0; home.Y = probeRow;
        if (!SetConsoleCursorPosition(Out, home)) return -99;
        string s = char.ConvertFromUtf32(cp);
        uint w;
        if (!WriteConsoleW(Out, s, (uint)s.Length, out w, IntPtr.Zero)) return -98;
        CSBI i;
        if (!GetConsoleScreenBufferInfo(Out, out i)) return -97;
        return i.dwCursorPosition.X; // started at 0, so X == advance
    }
    public static short CursorRow() {
        CSBI i; GetConsoleScreenBufferInfo(Out, out i); return i.dwCursorPosition.Y;
    }
    public static int BufWidth() {
        CSBI i; GetConsoleScreenBufferInfo(Out, out i); return i.dwSize.X;
    }
    public static void ClearRow(short row, int cols) {
        COORD home; home.X = 0; home.Y = row; SetConsoleCursorPosition(Out, home);
        uint w; WriteConsoleW(Out, new string(' ', Math.Min(cols, 200)), (uint)Math.Min(cols,200), out w, IntPtr.Zero);
        SetConsoleCursorPosition(Out, home);
    }
}
'@
Add-Type -TypeDefinition $src -ErrorAction Stop

if ([Con]::BufWidth() -lt 8) {
    Write-Error "No real console buffer (stdout is redirected?). Run this directly in a console window."
    exit 1
}

# Ranges to sweep, from fix-decawm-wrap.md Fix 3.
$ranges = @(
    @{ Name = 'Misc Symbols';                 Lo = 0x2600;  Hi = 0x26FF  },
    @{ Name = 'Dingbats';                      Lo = 0x2700;  Hi = 0x27BF  },
    @{ Name = 'Misc Symbols & Arrows';         Lo = 0x2B00;  Hi = 0x2BFF  },
    @{ Name = 'Symbols/Pictographs/Emoticons'; Lo = 0x1F300; Hi = 0x1F9FF }
)

# What Fix 3 proposes to mark width-2 (whole blocks).
function Test-Proposed([int]$cp) {
    return (($cp -ge 0x2600 -and $cp -le 0x26FF) -or
            ($cp -ge 0x2700 -and $cp -le 0x27BF) -or
            ($cp -ge 0x2B00 -and $cp -le 0x2BFF) -or
            ($cp -ge 0x1F300 -and $cp -le 0x1F9FF))
}

$probeRow = [Con]::CursorRow()
$cols = [Con]::BufWidth()

# Writing <=2 cells at column 0 without a newline never scrolls, so the current
# cursor row is a safe scratch line regardless of where it sits in the buffer.

$measured = @{}   # cp -> width
foreach ($r in $ranges) {
    for ($cp = $r.Lo; $cp -le $r.Hi; $cp++) {
        $measured[$cp] = [Con]::Width($cp, $probeRow)
    }
}
[Con]::ClearRow($probeRow, $cols)

# Collapse a sorted list of ints into "a-b, c, d-e" runs.
function Format-Runs([int[]]$cps) {
    if (-not $cps -or $cps.Count -eq 0) { return '(none)' }
    $cps = $cps | Sort-Object
    $out = @(); $start = $cps[0]; $prev = $cps[0]
    foreach ($c in $cps[1..($cps.Count-1)]) {
        if ($c -eq $prev + 1) { $prev = $c; continue }
        $out += if ($start -eq $prev) { 'U+{0:X4}' -f $start } else { 'U+{0:X4}-U+{1:X4}' -f $start,$prev }
        $start = $c; $prev = $c
    }
    $out += if ($start -eq $prev) { 'U+{0:X4}' -f $start } else { 'U+{0:X4}-U+{1:X4}' -f $start,$prev }
    return ($out -join ', ')
}

$lines = @()
$lines += "=== Windows console width probe ==="
$lines += "Host: measure cursor advance via WriteConsoleW + GetConsoleScreenBufferInfo"
$lines += "Buffer width: $cols cells"
$lines += ""

$allWide = @()
foreach ($r in $ranges) {
    $cps = $r.Lo..$r.Hi
    $w2 = @($cps | Where-Object { $measured[$_] -eq 2 })
    $w1 = @($cps | Where-Object { $measured[$_] -eq 1 })
    $w0 = @($cps | Where-Object { $measured[$_] -eq 0 })
    $err = @($cps | Where-Object { $measured[$_] -lt 0 })
    $allWide += $w2
    $lines += ("{0}  (U+{1:X4}..U+{2:X4})" -f $r.Name, $r.Lo, $r.Hi)
    $lines += ("  width-2: {0,4}   width-1: {1,4}   width-0: {2,3}   err: {3}" -f $w2.Count, $w1.Count, $w0.Count, $err.Count)
    $lines += ("  width-2 codepoints: " + (Format-Runs $w2))
    $lines += ""
}

# Diff against Fix 3's proposed whole-block table.
$proposedWide = @()
foreach ($r in $ranges) { foreach ($cp in $r.Lo..$r.Hi) { if (Test-Proposed $cp) { $proposedWide += $cp } } }
$missed   = @($allWide | Where-Object { -not (Test-Proposed $_) })            # console wide, table narrow
$overReach = @($proposedWide | Where-Object { $measured[$_] -ne $null -and $measured[$_] -ne 2 })  # table wide, console not

$lines += "=== Diff vs fix-decawm-wrap.md Fix 3 proposed ranges ==="
$lines += "Console width-2 but NOT covered by proposed table (under-coverage):"
$lines += "  " + (Format-Runs $missed)
$lines += ""
$lines += "Proposed width-2 but console reports width!=2 (over-coverage):"
$lines += "  " + (Format-Runs $overReach)
$lines += ""

# Sanity: the specific characters the doc claims are width-2.
$lines += "=== Doc 'confirmed width-2' sanity check ==="
foreach ($c in @(0x2705,0x274C,0x2B50,0x3131,0x1F504)) {
    $w = if ($measured.ContainsKey($c)) { $measured[$c] } else { [Con]::Width($c, $probeRow); }
    $lines += ("  U+{0:X4}  measured width = {1}" -f $c, $w)
}
[Con]::ClearRow($probeRow, $cols)

$report = $lines -join [Environment]::NewLine
Write-Output $report
if ($OutFile) {
    $report | Out-File -FilePath $OutFile -Encoding utf8
    Write-Output ""
    Write-Output "Report written to $OutFile"
}
