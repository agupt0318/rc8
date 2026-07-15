#include "vm.h"
#include "opcodes.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void vm_init(VM *vm, const Cart *cart) {
    memset(vm, 0, sizeof *vm);
    vm->cart = cart;
    if (cart->vram && cart->vramlen)
        memcpy(vm->ram, cart->vram, cart->vramlen);
}

void vm_free(VM *vm) {
    for (int i = 0; i < vm->ntables; i++) {
        free(vm->tables[i]->arr);
        free(vm->tables[i]->hash);
        free(vm->tables[i]);
    }
    free(vm->tables);
    vm->tables = NULL; vm->ntables = vm->tabcap = 0;
}

void vm_trap(VM *vm, const char *fmt, ...) {
    if (vm->trapped) return; /* keep the first trap message */
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(vm->err, sizeof vm->err, fmt, ap);
    va_end(ap);
    vm->trapped = true;
}

const char *vm_cstr(VM *vm, Value v) {
    if (v.tag != T_STR || v.v < 0 || v.v >= vm->cart->nstrings) return NULL;
    return vm->cart->strings[v.v];
}

static void push(VM *vm, Value v) {
    if (vm->sp >= STACK_MAX) { vm_trap(vm, "stack overflow"); return; }
    vm->stack[vm->sp++] = v;
}

static Value pop(VM *vm) {
    if (vm->sp <= 0) { vm_trap(vm, "stack underflow"); return v_nil(); }
    return vm->stack[--vm->sp];
}

static fx popnum(VM *vm, const char *what) {
    Value v = pop(vm);
    if (v.tag != T_NUM) { vm_trap(vm, "%s needs a number", what); return 0; }
    return v.v;
}

/* floored modulo, so mod on negatives behaves like PICO-8, not like C */
static fx fx_fmod(VM *vm, fx a, fx b) {
    if (b == 0) { vm_trap(vm, "mod by zero"); return 0; }
    int64_t r = (int64_t)a % b;
    if (r != 0 && ((r < 0) != (b < 0))) r += b;
    return (fx)r;
}

/* Run bytecode starting inside the current top frame until it returns.
 * Returns the function's result, or nil on trap/halt. */
static Value run(VM *vm) {
    const Cart *cart = vm->cart;
    const uint8_t *code = cart->code;
    int entry_fp = vm->fp;
    uint32_t pc = cart->funcs[vm->frames[vm->fp - 1].func].offset;

#define RD8()  (code[pc++])
#define RD16() (pc += 2, (uint16_t)(code[pc-2] | (code[pc-1] << 8)))
#define ARITH(name, expr) { \
        fx b = popnum(vm, name), a = popnum(vm, name); \
        push(vm, v_num(expr)); break; }
#define COMPARE(cmp) { \
        fx b = popnum(vm, "compare"), a = popnum(vm, "compare"); \
        push(vm, v_bool(a cmp b)); break; }

    while (!vm->trapped) {
        if (pc >= cart->codelen) { vm_trap(vm, "pc ran off the end of code"); break; }
        switch (code[pc++]) {
        case OP_NOP: break;
        case OP_PUSHI: push(vm, v_int((int16_t)RD16())); break;
        case OP_PUSHK: {
            uint16_t k = RD16();
            if (k >= cart->nconsts) { vm_trap(vm, "bad constant #%d", k); break; }
            push(vm, cart->consts[k]);
            break;
        }
        case OP_NIL: push(vm, v_nil()); break;
        case OP_TRUE: push(vm, v_bool(true)); break;
        case OP_FALSE: push(vm, v_bool(false)); break;
        case OP_POP: pop(vm); break;
        case OP_DUP: { Value a = pop(vm); push(vm, a); push(vm, a); break; }
        case OP_SWAP: { Value b = pop(vm), a = pop(vm); push(vm, b); push(vm, a); break; }
        case OP_ADD: ARITH("add", a + b)
        case OP_SUB: ARITH("sub", a - b)
        case OP_MUL: ARITH("mul", fx_mul(a, b))
        case OP_DIV: {
            fx b = popnum(vm, "div"), a = popnum(vm, "div");
            if (b == 0) { vm_trap(vm, "divide by zero"); break; }
            push(vm, v_num(fx_div(a, b)));
            break;
        }
        case OP_MOD: { fx b = popnum(vm, "mod"), a = popnum(vm, "mod");
                       push(vm, v_num(fx_fmod(vm, a, b))); break; }
        case OP_NEG: push(vm, v_num(-popnum(vm, "neg"))); break;
        case OP_EQ: { Value b = pop(vm), a = pop(vm); push(vm, v_bool(v_raweq(a, b))); break; }
        case OP_NE: { Value b = pop(vm), a = pop(vm); push(vm, v_bool(!v_raweq(a, b))); break; }
        case OP_LT: COMPARE(<)
        case OP_LE: COMPARE(<=)
        case OP_GT: COMPARE(>)
        case OP_GE: COMPARE(>=)
        case OP_NOT: push(vm, v_bool(!v_truthy(pop(vm)))); break;
        case OP_GETL: case OP_SETL: {
            uint8_t op = code[pc-1], slot = RD8();
            Frame *fr = &vm->frames[vm->fp - 1];
            if (slot >= cart->funcs[fr->func].nlocals) { vm_trap(vm, "bad local slot %d", slot); break; }
            if (op == OP_GETL) push(vm, vm->stack[fr->base + slot]);
            else vm->stack[fr->base + slot] = pop(vm);
            break;
        }
        case OP_GETG: case OP_SETG: {
            uint8_t op = code[pc-1];
            uint16_t g = RD16();
            if (g >= GLOBALS_MAX) { vm_trap(vm, "bad global #%d", g); break; }
            if (op == OP_GETG) push(vm, vm->globals[g]);
            else vm->globals[g] = pop(vm);
            break;
        }
        case OP_JMP: { int16_t off = (int16_t)RD16(); pc += off; break; }
        case OP_JMPF: case OP_JMPT: {
            uint8_t op = code[pc-1];
            int16_t off = (int16_t)RD16();
            if (v_truthy(pop(vm)) == (op == OP_JMPT)) pc += off;
            break;
        }
        case OP_CALL: {
            uint16_t fidx = RD16();
            uint8_t argc = RD8();
            if (fidx >= cart->nfuncs) { vm_trap(vm, "bad function #%d", fidx); break; }
            if (vm->fp >= FRAMES_MAX) { vm_trap(vm, "call stack overflow"); break; }
            const FuncInfo *fi = &cart->funcs[fidx];
            if (argc != fi->nargs) { vm_trap(vm, "function #%d wants %d args, got %d", fidx, fi->nargs, argc); break; }
            int base = vm->sp - argc;
            for (int i = argc; i < fi->nlocals && !vm->trapped; i++) push(vm, v_nil());
            vm->frames[vm->fp++] = (Frame){fidx, pc, base};
            pc = fi->offset;
            break;
        }
        case OP_RET: {
            Value r = pop(vm);
            Frame *fr = &vm->frames[--vm->fp];
            vm->sp = fr->base;
            pc = fr->retpc;
            if (vm->fp < entry_fp) return r; /* the frame vm_call created returned */
            push(vm, r);
            break;
        }
        case OP_NEWTABLE: push(vm, vm_newtable(vm)); break;
        case OP_GETIDX: {
            Value key = pop(vm);
            Table *t = vm_table(vm, pop(vm));
            if (t) push(vm, table_get(t, key));
            break;
        }
        case OP_SETIDX: {
            Value val = pop(vm), key = pop(vm);
            Table *t = vm_table(vm, pop(vm));
            if (t) table_set(vm, t, key, val);
            break;
        }
        case OP_LEN: {
            Table *t = vm_table(vm, pop(vm));
            if (t) push(vm, v_int(t->alen));
            break;
        }
        case OP_SYSCALL: {
            uint8_t id = RD8(), argc = RD8();
            if (id >= 64 || !vm->syscalls[id]) { vm_trap(vm, "bad syscall #%d", id); break; }
            if (vm->sp < argc) { vm_trap(vm, "stack underflow in syscall"); break; }
            Value r = vm->syscalls[id](vm, &vm->stack[vm->sp - argc], argc);
            vm->sp -= argc;
            push(vm, r);
            break;
        }
        case OP_HALT: vm->halted = true; return v_nil();
        default:
            vm_trap(vm, "bad opcode %02x at %04x", code[pc-1], pc - 1);
        }
        if (vm->halted) return v_nil();
    }
    return v_nil();
}

bool vm_call(VM *vm, int func_idx, int argc, const Value *args, Value *ret) {
    if (vm->trapped) return false;
    if (vm->halted) { if (ret) *ret = v_nil(); return true; }
    if (func_idx < 0 || func_idx >= vm->cart->nfuncs) {
        vm_trap(vm, "bad function index %d", func_idx);
        return false;
    }
    const FuncInfo *fi = &vm->cart->funcs[func_idx];
    if (argc != fi->nargs) {
        vm_trap(vm, "function %d wants %d args, got %d", func_idx, fi->nargs, argc);
        return false;
    }
    int base = vm->sp;
    for (int i = 0; i < argc; i++) push(vm, args[i]);
    for (int i = argc; i < fi->nlocals; i++) push(vm, v_nil());
    vm->frames[vm->fp++] = (Frame){func_idx, 0, base};
    Value r = run(vm);
    if (ret) *ret = r;
    return !vm->trapped;
}
