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
