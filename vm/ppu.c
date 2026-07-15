#include "ppu.h"
#include <string.h>

/* the fixed 16-color palette (PICO-8's, the genre standard) */
const uint8_t ppu_palette[16][3] = {
    {0x00,0x00,0x00}, {0x1d,0x2b,0x53}, {0x7e,0x25,0x53}, {0x00,0x87,0x51},
    {0xab,0x52,0x36}, {0x5f,0x57,0x4f}, {0xc2,0xc3,0xc7}, {0xff,0xf1,0xe8},
    {0xff,0x00,0x4d}, {0xff,0xa3,0x00}, {0xff,0xec,0x27}, {0x00,0xe4,0x36},
    {0x29,0xad,0xff}, {0x83,0x76,0x9c}, {0xff,0x77,0xa8}, {0xff,0xcc,0xaa},
};

static int16_t rd16s(const uint8_t *p) { return (int16_t)(p[0] | (p[1] << 8)); }

/* 4bpp helpers: low nibble = left pixel, 64-byte row stride */
static uint8_t nib_get(const uint8_t *base, int x, int y) {
    uint8_t b = base[y * 64 + x / 2];
    return (x & 1) ? (b >> 4) : (b & 0xf);
}

static void nib_set(uint8_t *base, int x, int y, uint8_t c) {
    uint8_t *b = &base[y * 64 + x / 2];
    if (x & 1) *b = (uint8_t)((*b & 0x0f) | (c << 4));
    else       *b = (uint8_t)((*b & 0xf0) | (c & 0xf));
}

void ppu_reset(VM *vm) {
    uint8_t *ds = vm->ram + MEM_DRAW;
    memset(ds, 0, 128);
    ds[DS_PEN] = 6;
    ds[DS_CLIPW] = SCREEN_W;
    ds[DS_CLIPH] = SCREEN_H;
}

/* pen color when the cart passed no explicit color */
int ppu_pen(VM *vm, int c) {
    if (c >= 0) {
        vm->ram[MEM_DRAW + DS_PEN] = (uint8_t)(c & 0xf);
        return c & 0xf;
    }
    return vm->ram[MEM_DRAW + DS_PEN];
}

void ppu_cls(VM *vm, int c) {
    if (c < 0) c = 0;
    memset(vm->ram + MEM_SCREEN, (c & 0xf) * 0x11, 0x2000);
    vm->ram[MEM_DRAW + DS_CURX] = 0;
    vm->ram[MEM_DRAW + DS_CURY] = 0;
}

/* camera-shifted, clip-checked screen write; the one true pixel path */
void ppu_pset(VM *vm, int x, int y, int c) {
    uint8_t *ds = vm->ram + MEM_DRAW;
    x -= rd16s(ds + DS_CAMX);
    y -= rd16s(ds + DS_CAMY);
    if (x < ds[DS_CLIPX] || y < ds[DS_CLIPY]) return;
    if (x >= ds[DS_CLIPX] + ds[DS_CLIPW] || y >= ds[DS_CLIPY] + ds[DS_CLIPH]) return;
    if (x < 0 || x >= SCREEN_W || y < 0 || y >= SCREEN_H) return;
    nib_set(vm->ram + MEM_SCREEN, x, y, (uint8_t)(c & 0xf));
}

int ppu_pget(VM *vm, int x, int y) {
    if (x < 0 || x >= SCREEN_W || y < 0 || y >= SCREEN_H) return 0;
    return nib_get(vm->ram + MEM_SCREEN, x, y);
}

uint8_t ppu_sprite_pixel(VM *vm, int n, int px, int py) {
    int sx = (n % 16) * 8 + px, sy = (n / 16) * 8 + py;
    return nib_get(vm->ram + MEM_SPRITES, sx, sy);
}

void ppu_rect(VM *vm, int x0, int y0, int x1, int y1, int c, bool fill) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            if (fill || x == x0 || x == x1 || y == y0 || y == y1)
                ppu_pset(vm, x, y, c);
}

/* Bresenham, all octants */
void ppu_line(VM *vm, int x0, int y0, int x1, int y1, int c) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        ppu_pset(vm, x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

/* midpoint circle; fill draws horizontal spans between the arms */
void ppu_circ(VM *vm, int cx, int cy, int r, int c, bool fill) {
    if (r < 0) return;
    int x = r, y = 0, err = 1 - r;
    while (x >= y) {
        if (fill) {
            for (int i = cx - x; i <= cx + x; i++) { ppu_pset(vm, i, cy + y, c); ppu_pset(vm, i, cy - y, c); }
            for (int i = cx - y; i <= cx + y; i++) { ppu_pset(vm, i, cy + x, c); ppu_pset(vm, i, cy - x, c); }
        } else {
            ppu_pset(vm, cx + x, cy + y, c); ppu_pset(vm, cx - x, cy + y, c);
            ppu_pset(vm, cx + x, cy - y, c); ppu_pset(vm, cx - x, cy - y, c);
            ppu_pset(vm, cx + y, cy + x, c); ppu_pset(vm, cx - y, cy + x, c);
            ppu_pset(vm, cx + y, cy - x, c); ppu_pset(vm, cx - y, cy - x, c);
        }
        y++;
        if (err < 0) err += 2 * y + 1;
        else { x--; err += 2 * (y - x) + 1; }
    }
}

/* 8x8 sprite blit; color 0 is transparent, flips mirror the source read */
void ppu_spr(VM *vm, int n, int x, int y, bool fliph, bool flipv) {
    if (n < 0 || n > 255) return;
    for (int py = 0; py < 8; py++) {
        for (int px = 0; px < 8; px++) {
            uint8_t c = ppu_sprite_pixel(vm, n, fliph ? 7 - px : px, flipv ? 7 - py : py);
            if (c) ppu_pset(vm, x + px, y + py, c);
        }
    }
}

/* draw a cw x ch block of map cells starting at (cx,cy) to screen (sx,sy);
 * tile 0 means empty, matching the genre convention */
void ppu_map(VM *vm, int cx, int cy, int sx, int sy, int cw, int ch) {
    for (int ty = 0; ty < ch; ty++) {
        for (int tx = 0; tx < cw; tx++) {
            int mx = cx + tx, my = cy + ty;
            if (mx < 0 || mx >= MAP_W || my < 0 || my >= MAP_H) continue;
            uint8_t tile = vm->ram[MEM_MAP + my * MAP_W + mx];
            if (tile) ppu_spr(vm, tile, sx + tx * 8, sy + ty * 8, false, false);
        }
    }
}

extern const uint16_t ppu_font[95];

/* print with the built-in 3x5 font: 4px advance, 6px line height.
 * x or y < 0 means "use the cursor"; the cursor tracks to the next line. */
void ppu_print(VM *vm, const char *s, int x, int y, int c) {
    uint8_t *ds = vm->ram + MEM_DRAW;
    if (x < 0) x = ds[DS_CURX];
    if (y < 0) y = ds[DS_CURY];
    int col = ppu_pen(vm, c), cx = x;
    for (; *s; s++) {
        if (*s == '\n') { cx = x; y += 6; continue; }
        if (*s < 32 || *s > 126) continue;
        uint16_t bits = ppu_font[*s - 32];
        for (int py = 0; py < 5; py++)
            for (int px = 0; px < 3; px++)
                if (bits & (1 << (py * 3 + px)))
                    ppu_pset(vm, cx + px, y + py, col);
        cx += 4;
    }
    ds[DS_CURX] = (uint8_t)x;
    ds[DS_CURY] = (uint8_t)(y + 6);
}
