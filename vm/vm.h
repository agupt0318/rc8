/* RVM core structures: cart image, table heap, machine state. */
#ifndef RC8_VM_H
#define RC8_VM_H

#include "value.h"

#define RAM_SIZE    0x8000
#define STACK_MAX   4096
#define FRAMES_MAX  256
#define GLOBALS_MAX 1024

/* --- cartridge image (what .rc8c decodes to) --- */

typedef struct {
    uint32_t offset;   /* code offset of first instruction */
    uint8_t nargs;
    uint8_t nlocals;   /* args + locals = frame slot count */
} FuncInfo;

typedef struct {
    Value *consts;   int nconsts;   /* T_STR payloads index into strings */
    char **strings;  int nstrings;
    FuncInfo *funcs; int nfuncs;    /* entry 0 = top-level chunk */
    uint8_t *code;   uint32_t codelen;
    int fn_init, fn_update, fn_draw; /* function indices, -1 if absent */
    uint8_t fps;                     /* 30 or 60 */
    uint8_t *vram;   uint32_t vramlen; /* initial RAM image at 0x0000, may be NULL */
} Cart;

/* --- table heap --- */

typedef struct { Value key, val; } TEntry;

typedef struct {
    Value *arr;   int alen, acap;  /* array part: integer keys 0..alen-1 */
    TEntry *hash; int hlen, hcap;  /* everything else, linear scan */
} Table;

/* --- machine --- */

typedef struct {
    int func;       /* index into cart->funcs */
    uint32_t retpc;
    int base;       /* stack index of local slot 0 */
} Frame;

typedef struct VM VM;
typedef Value (*SyscallFn)(VM *vm, Value *args, int argc);

struct VM {
    const Cart *cart;
    Value stack[STACK_MAX];   int sp;
    Frame frames[FRAMES_MAX]; int fp;
    Value globals[GLOBALS_MAX];
    Table **tables; int ntables, tabcap;
    uint8_t ram[RAM_SIZE];
    SyscallFn syscalls[64];
    void *host;               /* opaque, for syscall backends */
    uint32_t frame;           /* ticks since boot; runtime advances it */
    char err[256];
    bool trapped;
    bool halted;   /* cart executed HALT: normal stop, not an error */
};

void vm_init(VM *vm, const Cart *cart);
void vm_free(VM *vm);
bool vm_call(VM *vm, int func_idx, int argc, const Value *args, Value *ret);
void vm_trap(VM *vm, const char *fmt, ...);

Table *vm_table(VM *vm, Value v);        /* NULL + trap if not a table */
Value  vm_newtable(VM *vm);
Value  table_get(Table *t, Value key);
void   table_set(VM *vm, Table *t, Value key, Value val);

const char *vm_cstr(VM *vm, Value v);    /* string payload, NULL if not T_STR */

#endif
