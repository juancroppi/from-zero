# Memory Map and I/O

| Range | Region | Access |
|---|---|---|
| 0x0000-0x7BFF | General RAM | R W X |
| 0x7C00-0x7FFF | Stack (1 KB) | R W X |
| 0x8000-0xBFFF | Program and data (16 KB) | R W X |
| 0xC000-0xCFFF | Expansion RAM (4 KB) | R W X |
| 0xD000-0xEFFF | Reserved | none |
| 0xF000-0xF07F | Framebuffer | R W |
| 0xF080-0xF08B | Memory-mapped I/O (port n at 0xF080+n) | R W |
| 0xF08C-0xFEFF | Reserved | none |
| 0xFF00-0xFFFF | System ROM | R |

Indexed addresses are computed as base + index and do not wrap.

## System ROM

- 0xFF00: identification string, zero-terminated
- 0xFF40: bit masks 0x01..0x80
- 0xFF48: bit masks 0x80..0x01
- 0xFF50: the characters `0123456789ABCDEF`

## Framebuffer

32x32 monochrome pixels, 4 bytes per row. Pixel (x, y) is bit `7 - x%8` of byte `0xF000 + y*4 + x/4`.

## I/O ports

| Port | Name | IN | OUT |
|---|---|---|---|
| 0 | TEXT | Last character written | Append character to the terminal |
| 1 | KEY | Pop next key, or 0 | Inject a key into the buffer |
| 2 | LED | LED pattern | Set LEDs (bit 7 leftmost) |
| 3 | DISP | Last command | 0 clear, 1 invert, 2 fill; other values fault |
| 4 | KEYS | Buffered key count | Discard buffered keys |
| 5 | PLOTX | X | Set X (masked to 0-31) |
| 6 | PLOTY | Y | Set Y (masked to 0-31) |
| 7 | PLOT | Pixel at (X, Y) | 0 clears, nonzero sets |
| 8 | RAND | Next pseudo-random byte | Reseed (0 restores the default seed) |
| 9 | TIMER | Setting | Interrupt every n*64 cycles, 0 off |
| 10 | VECL | Vector low byte | Set vector low byte |
| 11 | VECH | Vector high byte | Set vector high byte |

The terminal treats 10 as newline, 8 as backspace, ignores 13, and shows other non-printable bytes as `.`. It keeps the most recent 4-8 KB.

The keyboard buffer holds 32 keys. Special codes: Enter 13, Backspace 8, Up 0x11, Down 0x12, Left 0x13, Right 0x14.

RAND is a 16-bit Galois LFSR (polynomial 0xB400, seed 0xACE1) advanced eight steps per read.
