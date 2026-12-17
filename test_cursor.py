"""Measure cursor advancement after SMP emoji via /dev/tty.

Works from non-interactive shells because it opens the controlling
terminal directly.
"""
import os, sys

tty_fd = os.open('/dev/tty', os.O_RDWR | os.O_NOCTTY)

def query_col():
    """Send DSR to the terminal, read CPR response, return column (1-based)."""
    os.write(tty_fd, b'\x1b[6n')
    resp = b''
    while True:
        ch = os.read(tty_fd, 1)
        resp += ch
        if ch == b'R':
            break
    parts = resp[resp.index(ord('[')) + 1:-1].split(b';')
    return int(parts[1])


tests = [
    (b'\xe2\x9c\x85',                      2, 'BMP emoji U+2705 (width-2)'),
    (b'\xf0\x9f\xa4\x96',                  2, 'SMP emoji U+1F916'),
    (b'\xf0\x9f\x9f\xa2',                  2, 'SMP emoji U+1F7E2'),
    (b'\xf0\x9f\x94\x81',                  2, 'SMP emoji U+1F501'),
    (b'\xf0\x9f\x86\x98',                  2, 'SMP emoji U+1F198'),
    (b'A',                                  1, 'ASCII A (width-1 control)'),
]

results = []
for char_bytes, expected_width, label in tests:
    os.write(tty_fd, b'\x1b[1G\x1b[2K')   # cursor to col 1, clear line
    os.write(tty_fd, char_bytes)
    col = query_col()
    results.append((label, col, expected_width))

# Clear test line and print results below
os.write(tty_fd, b'\x1b[1G\x1b[2K')

os.close(tty_fd)

print('SMP width measurement results:')
print('-' * 60)
for label, col, expected_width in results:
    expected_col = 1 + expected_width
    status = 'ok' if col == expected_col else f'WRONG (off by {col - expected_col})'
    print(f'  {label}')
    print(f'    cursor at col {col}, expected {expected_col}  [{status}]')
print()
