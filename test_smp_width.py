"""Measure actual cursor advancement after SMP emoji in the terminal.

Run this directly in ConEmu (not inside claude-deck).
Expected: cursor at column 3 after a width-2 SMP emoji at column 1.
Bug:      cursor at column 2 (advanced by 1 instead of 2).
"""
import sys, os, tty, termios, time

fd = sys.stdin.fileno()
old = termios.tcgetattr(fd)

def query_col():
    """Send DSR, read CPR response, return column (1-based)."""
    sys.stdout.write('\x1b[6n')
    sys.stdout.flush()
    resp = ''
    while True:
        ch = os.read(fd, 1).decode('ascii', errors='replace')
        resp += ch
        if ch == 'R':
            break
    parts = resp[resp.index('[') + 1:-1].split(';')
    return int(parts[1])

try:
    tty.setraw(fd)

    tests = [
        ('✅', 'BMP emoji (U+2705, width-2)'),
        ('\U0001F916', 'SMP emoji U+1F916 \U0001F916'),
        ('\U0001F7E2', 'SMP emoji U+1F7E2 \U0001F7E2'),
        ('\U0001F501', 'SMP emoji U+1F501 \U0001F501'),
        ('A', 'ASCII A (width-1, control)'),
    ]

    results = []
    for char, label in tests:
        sys.stdout.write('\x1b[1G\x1b[2K')  # col 1, clear line
        sys.stdout.write(char)
        sys.stdout.flush()
        col = query_col()
        results.append((label, col))

    termios.tcsetattr(fd, termios.TCSADRAIN, old)

    print('\r\n\r\nSMP width measurement results:')
    print('-' * 55)
    for label, col in results:
        expected = 2 if 'width-1' in label else 3
        status = 'ok' if col == expected else 'SHIFT'
        print(f'  {label}')
        print(f'    cursor at col {col}, expected {expected}  [{status}]')
    print()

except Exception as e:
    termios.tcsetattr(fd, termios.TCSADRAIN, old)
    print(f'\r\nError: {e}')
