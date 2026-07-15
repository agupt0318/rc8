/* Console API: syscall implementations binding the RVM to PPU, RAM,
 * and math. Every function tolerates missing optional args (nil). */
#include "sys.h"
#include "syscalls.h"
#include "ppu.h"
#include "fx.h"
#include <stdio.h>
#include <string.h>

/* arg helpers: absent args read as defaults, wrong types trap */
static fx fxarg(VM *vm, Value *args, int argc, int i, fx def) {
    if (i >= argc || args[i].tag == T_NIL) return def;
    if (args[i].tag != T_NUM) { vm_trap(vm, "syscall arg %d: expected number", i + 1); return def; }
    return args[i].v;
}

static int iarg(VM *vm, Value *args, int argc, int i, int def) {
    return fx_floor(fxarg(vm, args, argc, i, fx_from_int(def)));
}

static bool barg(Value *args, int argc, int i) {
    return i < argc && v_truthy(args[i]);
}

/* color args default to -1 = "use the pen" */
static int carg(VM *vm, Value *args, int argc, int i) {
    return iarg(vm, args, argc, i, -1);
}

static Value sys_cls(VM *vm, Value *args, int argc) {
    ppu_cls(vm, iarg(vm, args, argc, 0, 0));
    return v_nil();
}

static Value sys_pset(VM *vm, Value *args, int argc) {
    int c = ppu_pen(vm, carg(vm, args, argc, 2));
    ppu_pset(vm, iarg(vm, args, argc, 0, 0), iarg(vm, args, argc, 1, 0), c);
    return v_nil();
}

static Value sys_pget(VM *vm, Value *args, int argc) {
    return v_int(ppu_pget(vm, iarg(vm, args, argc, 0, 0), iarg(vm, args, argc, 1, 0)));
}

static Value sys_rect(VM *vm, Value *args, int argc)     {
    ppu_rect(vm, iarg(vm, args, argc, 0, 0), iarg(vm, args, argc, 1, 0),
             iarg(vm, args, argc, 2, 0), iarg(vm, args, argc, 3, 0),
             ppu_pen(vm, carg(vm, args, argc, 4)), false);
    return v_nil();
}

static Value sys_rectfill(VM *vm, Value *args, int argc) {
    ppu_rect(vm, iarg(vm, args, argc, 0, 0), iarg(vm, args, argc, 1, 0),
             iarg(vm, args, argc, 2, 0), iarg(vm, args, argc, 3, 0),
             ppu_pen(vm, carg(vm, args, argc, 4)), true);
    return v_nil();
}

static Value sys_line(VM *vm, Value *args, int argc) {
    ppu_line(vm, iarg(vm, args, argc, 0, 0), iarg(vm, args, argc, 1, 0),
             iarg(vm, args, argc, 2, 0), iarg(vm, args, argc, 3, 0),
             ppu_pen(vm, carg(vm, args, argc, 4)));
    return v_nil();
}

static Value sys_circ(VM *vm, Value *args, int argc) {
    ppu_circ(vm, iarg(vm, args, argc, 0, 0), iarg(vm, args, argc, 1, 0),
             iarg(vm, args, argc, 2, 4), ppu_pen(vm, carg(vm, args, argc, 3)), false);
    return v_nil();
}

static Value sys_circfill(VM *vm, Value *args, int argc) {
    ppu_circ(vm, iarg(vm, args, argc, 0, 0), iarg(vm, args, argc, 1, 0),
             iarg(vm, args, argc, 2, 4), ppu_pen(vm, carg(vm, args, argc, 3)), true);
    return v_nil();
}

static Value sys_spr(VM *vm, Value *args, int argc) {
    ppu_spr(vm, iarg(vm, args, argc, 0, 0), iarg(vm, args, argc, 1, 0),
            iarg(vm, args, argc, 2, 0), barg(args, argc, 3), barg(args, argc, 4));
    return v_nil();
}

static Value sys_map(VM *vm, Value *args, int argc) {
    ppu_map(vm, iarg(vm, args, argc, 0, 0), iarg(vm, args, argc, 1, 0),
            iarg(vm, args, argc, 2, 0), iarg(vm, args, argc, 3, 0),
            iarg(vm, args, argc, 4, 16), iarg(vm, args, argc, 5, 16));
    return v_nil();
}

static Value sys_mget(VM *vm, Value *args, int argc) {
    int cx = iarg(vm, args, argc, 0, 0), cy = iarg(vm, args, argc, 1, 0);
    if (cx < 0 || cx >= MAP_W || cy < 0 || cy >= MAP_H) return v_int(0);
    return v_int(vm->ram[MEM_MAP + cy * MAP_W + cx]);
}

static Value sys_mset(VM *vm, Value *args, int argc) {
    int cx = iarg(vm, args, argc, 0, 0), cy = iarg(vm, args, argc, 1, 0);
    if (cx >= 0 && cx < MAP_W && cy >= 0 && cy < MAP_H)
        vm->ram[MEM_MAP + cy * MAP_W + cx] = (uint8_t)iarg(vm, args, argc, 2, 0);
    return v_nil();
}

static Value sys_fset(VM *vm, Value *args, int argc) {
    int n = iarg(vm, args, argc, 0, 0);
    if (n >= 0 && n < 256) vm->ram[MEM_FLAGS + n] = (uint8_t)iarg(vm, args, argc, 1, 0);
    return v_nil();
}

static Value sys_fget(VM *vm, Value *args, int argc) {
    int n = iarg(vm, args, argc, 0, 0);
    return v_int(n >= 0 && n < 256 ? vm->ram[MEM_FLAGS + n] : 0);
}

void sys_format_value(VM *vm, Value v, char *buf, int buflen) {
    switch (v.tag) {
    case T_NIL:  snprintf(buf, buflen, "nil"); break;
    case T_BOOL: snprintf(buf, buflen, v.v ? "true" : "false"); break;
    case T_NUM:  snprintf(buf, buflen, "%.5g", v.v / 65536.0); break;
    case T_STR:  snprintf(buf, buflen, "%s", vm_cstr(vm, v)); break;
    case T_TAB:  snprintf(buf, buflen, "table:%d", v.v); break;
    }
}

static Value sys_print(VM *vm, Value *args, int argc) {
    char buf[256];
    if (argc < 1) return v_nil();
    sys_format_value(vm, args[0], buf, sizeof buf);
    ppu_print(vm, buf, iarg(vm, args, argc, 1, -1), iarg(vm, args, argc, 2, -1),
              carg(vm, args, argc, 3));
    return v_nil();
}

static Value sys_btn(VM *vm, Value *args, int argc) {
    int i = iarg(vm, args, argc, 0, 0);
    if (i < 0 || i > 5) return v_bool(false);
    return v_bool((vm->ram[MEM_INPUT + 0] >> i) & 1);
}

static Value sys_btnp(VM *vm, Value *args, int argc) {
    int i = iarg(vm, args, argc, 0, 0);
    if (i < 0 || i > 5) return v_bool(false);
    return v_bool((vm->ram[MEM_INPUT + 1] >> i) & 1);
}

static Value sys_peek(VM *vm, Value *args, int argc) {
    int a = iarg(vm, args, argc, 0, -1);
    if (a < 0 || a >= RAM_SIZE) { vm_trap(vm, "peek out of range: %04x", a); return v_nil(); }
    return v_int(vm->ram[a]);
}

static Value sys_poke(VM *vm, Value *args, int argc) {
    int a = iarg(vm, args, argc, 0, -1);
    if (a < 0 || a >= RAM_SIZE) { vm_trap(vm, "poke out of range: %04x", a); return v_nil(); }
    vm->ram[a] = (uint8_t)iarg(vm, args, argc, 1, 0);
    return v_nil();
}

static Value sys_memcpy(VM *vm, Value *args, int argc) {
    int d = iarg(vm, args, argc, 0, -1), s = iarg(vm, args, argc, 1, -1), n = iarg(vm, args, argc, 2, 0);
    if (n < 0 || d < 0 || s < 0 || d + n > RAM_SIZE || s + n > RAM_SIZE)
        { vm_trap(vm, "memcpy out of range"); return v_nil(); }
    memmove(vm->ram + d, vm->ram + s, (size_t)n);
    return v_nil();
}

static Value sys_memset(VM *vm, Value *args, int argc) {
    int d = iarg(vm, args, argc, 0, -1), b = iarg(vm, args, argc, 1, 0), n = iarg(vm, args, argc, 2, 0);
    if (n < 0 || d < 0 || d + n > RAM_SIZE) { vm_trap(vm, "memset out of range"); return v_nil(); }
    memset(vm->ram + d, b, (size_t)n);
    return v_nil();
}

static Value sys_flr(VM *vm, Value *args, int argc)  { return v_num(fxarg(vm, args, argc, 0, 0) & ~0xffff); }
static Value sys_abs(VM *vm, Value *args, int argc)  { return v_num(fx_abs(fxarg(vm, args, argc, 0, 0))); }
static Value sys_sin(VM *vm, Value *args, int argc)  { return v_num(fx_sin(fxarg(vm, args, argc, 0, 0))); }
static Value sys_cos(VM *vm, Value *args, int argc)  { return v_num(fx_cos(fxarg(vm, args, argc, 0, 0))); }
static Value sys_sqrt(VM *vm, Value *args, int argc) { return v_num(fx_sqrt(fxarg(vm, args, argc, 0, 0))); }
static Value sys_rnd(VM *vm, Value *args, int argc)  { return v_num(fx_rnd(fxarg(vm, args, argc, 0, FX_ONE))); }

static Value sys_min(VM *vm, Value *args, int argc) {
    fx a = fxarg(vm, args, argc, 0, 0), b = fxarg(vm, args, argc, 1, 0);
    return v_num(a < b ? a : b);
}

static Value sys_max(VM *vm, Value *args, int argc) {
    fx a = fxarg(vm, args, argc, 0, 0), b = fxarg(vm, args, argc, 1, 0);
    return v_num(a > b ? a : b);
}

static Value sys_mid(VM *vm, Value *args, int argc) {
    fx a = fxarg(vm, args, argc, 0, 0), b = fxarg(vm, args, argc, 1, 0), c = fxarg(vm, args, argc, 2, 0);
    fx lo = a < b ? a : b, hi = a > b ? a : b;
    if (c < lo) c = lo;
    if (c > hi) c = hi;
    return v_num(c);
}

static Value sys_time(VM *vm, Value *args, int argc) {
    (void)args; (void)argc;
    int fps = vm->cart->fps ? vm->cart->fps : 30;
    return v_num((fx)(((int64_t)vm->frame << 16) / fps));
}

static Value sys_camera(VM *vm, Value *args, int argc) {
    int x = iarg(vm, args, argc, 0, 0), y = iarg(vm, args, argc, 1, 0);
    uint8_t *ds = vm->ram + MEM_DRAW;
    ds[DS_CAMX] = (uint8_t)(x & 0xff); ds[DS_CAMX + 1] = (uint8_t)((x >> 8) & 0xff);
    ds[DS_CAMY] = (uint8_t)(y & 0xff); ds[DS_CAMY + 1] = (uint8_t)((y >> 8) & 0xff);
    return v_nil();
}

static Value sys_clip(VM *vm, Value *args, int argc) {
    uint8_t *ds = vm->ram + MEM_DRAW;
    ds[DS_CLIPX] = (uint8_t)iarg(vm, args, argc, 0, 0);
    ds[DS_CLIPY] = (uint8_t)iarg(vm, args, argc, 1, 0);
    ds[DS_CLIPW] = (uint8_t)iarg(vm, args, argc, 2, SCREEN_W);
    ds[DS_CLIPH] = (uint8_t)iarg(vm, args, argc, 3, SCREEN_H);
    return v_nil();
}

static Value sys_color(VM *vm, Value *args, int argc) {
    ppu_pen(vm, iarg(vm, args, argc, 0, 6));
    return v_nil();
}

static Value sys_debug(VM *vm, Value *args, int argc) {
    char buf[256];
    for (int i = 0; i < argc; i++) {
        sys_format_value(vm, args[i], buf, sizeof buf);
        fprintf(stderr, "%s%s", i ? " " : "", buf);
    }
    fprintf(stderr, "\n");
    return v_nil();
}

void sys_register_all(VM *vm) {
    SyscallFn *t = vm->syscalls;
    t[SYS_CLS] = sys_cls;       t[SYS_PSET] = sys_pset;     t[SYS_PGET] = sys_pget;
    t[SYS_RECT] = sys_rect;     t[SYS_RECTFILL] = sys_rectfill;
    t[SYS_LINE] = sys_line;     t[SYS_CIRC] = sys_circ;     t[SYS_CIRCFILL] = sys_circfill;
    t[SYS_SPR] = sys_spr;       t[SYS_FSET] = sys_fset;     t[SYS_FGET] = sys_fget;
    t[SYS_MAP] = sys_map;       t[SYS_MGET] = sys_mget;     t[SYS_MSET] = sys_mset;
    t[SYS_PRINT] = sys_print;   t[SYS_BTN] = sys_btn;       t[SYS_BTNP] = sys_btnp;
    t[SYS_PEEK] = sys_peek;     t[SYS_POKE] = sys_poke;
    t[SYS_MEMCPY] = sys_memcpy; t[SYS_MEMSET] = sys_memset;
    t[SYS_FLR] = sys_flr;       t[SYS_ABS] = sys_abs;       t[SYS_MIN] = sys_min;
    t[SYS_MAX] = sys_max;       t[SYS_MID] = sys_mid;       t[SYS_SIN] = sys_sin;
    t[SYS_COS] = sys_cos;       t[SYS_SQRT] = sys_sqrt;     t[SYS_RND] = sys_rnd;
    t[SYS_TIME] = sys_time;     t[SYS_CAMERA] = sys_camera; t[SYS_CLIP] = sys_clip;
    t[SYS_COLOR] = sys_color;   t[SYS_DEBUG] = sys_debug;
}
