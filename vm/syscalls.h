/* The console API: numbered SYSCALL table. IDs are frozen — carts compiled
 * today must run on every future RVM. Append only, never renumber. */
#ifndef RC8_SYSCALLS_H
#define RC8_SYSCALLS_H

enum {
    /* screen */
    SYS_CLS      = 0,   /* cls([c]) */
    SYS_PSET     = 1,   /* pset(x, y, [c]) */
    SYS_PGET     = 2,   /* pget(x, y) -> c */
    SYS_RECT     = 3,   /* rect(x0, y0, x1, y1, [c]) */
    SYS_RECTFILL = 4,   /* rectfill(x0, y0, x1, y1, [c]) */
    SYS_LINE     = 5,   /* line(x0, y0, x1, y1, [c]) */
    SYS_CIRC     = 6,   /* circ(x, y, r, [c]) */
    SYS_CIRCFILL = 7,   /* circfill(x, y, r, [c]) */
    /* sprites and map */
    SYS_SPR      = 8,   /* spr(n, x, y, [fliph, flipv]) */
    SYS_FSET     = 9,   /* fset(n, flags) */
    SYS_FGET     = 10,  /* fget(n) -> flags */
    SYS_MAP      = 11,  /* map(cx, cy, sx, sy, cw, ch) */
    SYS_MGET     = 12,  /* mget(cx, cy) -> tile */
    SYS_MSET     = 13,  /* mset(cx, cy, tile) */
    /* text */
    SYS_PRINT    = 14,  /* print(v, [x, y, c]) */
    /* input */
    SYS_BTN      = 15,  /* btn(i) -> held */
    SYS_BTNP     = 16,  /* btnp(i) -> pressed this frame */
    /* memory */
    SYS_PEEK     = 17,  /* peek(addr) -> byte */
    SYS_POKE     = 18,  /* poke(addr, byte) */
    SYS_MEMCPY   = 19,  /* memcpy(dst, src, len) */
    SYS_MEMSET   = 20,  /* memset(dst, byte, len) */
    /* math */
    SYS_FLR      = 21,  /* flr(x) */
    SYS_ABS      = 22,
    SYS_MIN      = 23,
    SYS_MAX      = 24,
    SYS_MID      = 25,  /* mid(a, b, c): middle of three, i.e. clamp */
    SYS_SIN      = 26,  /* sin(turns), PICO-8 sign convention */
    SYS_COS      = 27,
    SYS_SQRT     = 28,
    SYS_RND      = 29,  /* rnd(n) -> [0, n) */
    /* misc */
    SYS_TIME     = 30,  /* time() -> seconds since cart boot (frames/fps) */
    SYS_CAMERA   = 31,  /* camera([x, y]) */
    SYS_CLIP     = 32,  /* clip([x, y, w, h]) */
    SYS_COLOR    = 33,  /* color(c): set pen */
    SYS_DEBUG    = 34,  /* debug(v): print v + newline to host stdout */
    SYS_MAX_ID
};

#endif
