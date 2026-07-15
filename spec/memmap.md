# Memory map — 32 KB cartridge RAM

The whole console state a cart can touch lives in one 32 KB linear address
space, `0x0000–0x7FFF`. `peek`/`poke`/`memcpy`/`memset` operate on it
directly; the PPU scans the screen region every frame, so drawing is just
writing bytes. VM stack, globals, and table heap live outside this space —
cart RAM is data, not the machine's working memory.

| Range | Size | Purpose |
|-------|------|---------|
| `0x0000–0x1FFF` | 8 KB | Sprite sheet, 128×128 @ 4bpp |
| `0x2000–0x3FFF` | 8 KB | Tile map, 128×64, 1 byte per cell |
| `0x4000–0x40FF` | 256 B | Sprite flags, 1 byte per sprite |
| `0x4100–0x41FF` | 256 B | SFX table (reserved, v2) |
| `0x4200–0x43FF` | 512 B | Music patterns (reserved, v2) |
| `0x4400–0x447F` | 128 B | Draw state (see below) |
| `0x4480–0x44FF` | 128 B | Input state |
| `0x4500–0x5FFF` | ~6.75 KB | General-purpose cart RAM |
| `0x6000–0x7FFF` | 8 KB | Screen framebuffer, 128×128 @ 4bpp |

The screen at `0x6000` is a deliberate PICO-8 homage. General RAM is tight;
that is the constraint, not a bug.

## Pixel encoding

4bpp regions pack two pixels per byte: low nibble is the left pixel, high
nibble is the right. Row stride for a 128-wide region is 64 bytes. Pixel
(x, y) of the screen lives at `0x6000 + y*64 + x/2`.

## Draw state (`0x4400`)

| Offset | Size | Field |
|--------|------|-------|
| +0x00 | 1 | pen color (0–15) |
| +0x01 | 1 | print cursor x |
| +0x02 | 1 | print cursor y |
| +0x04 | 2 | camera x (i16) |
| +0x06 | 2 | camera y (i16) |
| +0x08 | 4 | clip rect x, y, w, h (u8 each) |

## Input state (`0x4480`)

| Offset | Size | Field |
|--------|------|-------|
| +0x00 | 1 | player 0 buttons held, bits 0–5 = L R U D A B |
| +0x01 | 1 | player 0 buttons pressed this frame |
| +0x02 | 1 | player 1 buttons held (reserved) |
| +0x03 | 1 | player 1 pressed (reserved) |

`btn(i)` and `btnp(i)` are sugar over these bytes.

## Palette

16 fixed colors, indices 0–15, PICO-8-style. The palette itself is ROM, not
in the address space; carts pick colors by index only.
