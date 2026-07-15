/* PPU: draws into the memory-mapped screen region of cart RAM.
 * Everything here is plain byte manipulation on vm->ram, so peek/poke
 * and the draw API see exactly the same pixels. */
#ifndef RC8_PPU_H
#define RC8_PPU_H

#include "vm.h"

/* memory map regions (spec/memmap.md) */
#define MEM_SPRITES 0x0000
#define MEM_MAP     0x2000
#define MEM_FLAGS   0x4000
#define MEM_DRAW    0x4400
#define MEM_INPUT   0x4480
#define MEM_SCREEN  0x6000

/* draw state offsets within MEM_DRAW */
#define DS_PEN     0x00
#define DS_CURX    0x01
#define DS_CURY    0x02
#define DS_CAMX    0x04  /* i16 */
#define DS_CAMY    0x06  /* i16 */
#define DS_CLIPX   0x08
#define DS_CLIPY   0x09
#define DS_CLIPW   0x0a
#define DS_CLIPH   0x0b

#define SCREEN_W 128
#define SCREEN_H 128
#define MAP_W    128
#define MAP_H    64

extern const uint8_t ppu_palette[16][3]; /* RGB, for host renderers */

void ppu_reset(VM *vm);                  /* default pen/cursor/camera/clip */
int  ppu_pen(VM *vm, int c);             /* c >= 0 sets pen; returns pen */
uint8_t ppu_sprite_pixel(VM *vm, int n, int px, int py);
void ppu_cls(VM *vm, int c);
void ppu_pset(VM *vm, int x, int y, int c);
int  ppu_pget(VM *vm, int x, int y);
void ppu_rect(VM *vm, int x0, int y0, int x1, int y1, int c, bool fill);
void ppu_line(VM *vm, int x0, int y0, int x1, int y1, int c);
void ppu_circ(VM *vm, int cx, int cy, int r, int c, bool fill);
void ppu_spr(VM *vm, int n, int x, int y, bool fliph, bool flipv);
void ppu_map(VM *vm, int cx, int cy, int sx, int sy, int cw, int ch);
void ppu_print(VM *vm, const char *s, int x, int y, int c);

#endif
