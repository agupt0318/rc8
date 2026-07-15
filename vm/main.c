/* rc8 CLI: assemble, disassemble, run. `run` is headless until the PPU
 * and terminal host land; it executes the cart's init entry (or the
 * top-level chunk) with the debug syscall wired to stdout. */
#include "asm.h"
#include "dasm.h"
#include "syscalls.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)len + 1);
    if (fread(buf, 1, (size_t)len, f) != (size_t)len) { fclose(f); free(buf); return NULL; }
    buf[len] = 0;
    fclose(f);
    return buf;
}

static Value sys_debug(VM *vm, Value *args, int argc) {
    for (int i = 0; i < argc; i++) {
        Value v = args[i];
        switch (v.tag) {
        case T_NIL:  printf("nil"); break;
        case T_BOOL: printf(v.v ? "true" : "false"); break;
        case T_NUM:  printf("%g", v.v / 65536.0); break;
        case T_STR:  printf("%s", vm_cstr(vm, v)); break;
        case T_TAB:  printf("table:%d", v.v); break;
        }
        if (i + 1 < argc) printf(" ");
    }
    printf("\n");
    return v_nil();
}

static int cmd_run(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "rc8: cannot open %s\n", path); return 1; }
    Cart cart;
    char err[256];
    if (!cart_read(&cart, f, err, sizeof err)) {
        fprintf(stderr, "rc8: %s: %s\n", path, err);
        fclose(f);
        return 1;
    }
    fclose(f);
    VM vm;
    vm_init(&vm, &cart);
    vm.syscalls[SYS_DEBUG] = sys_debug;
    int entry = cart.fn_init >= 0 ? cart.fn_init : 0;
    bool ok = vm_call(&vm, entry, 0, NULL, NULL);
    if (!ok) fprintf(stderr, "rc8: trap: %s\n", vm.err);
    vm_free(&vm);
    cart_free(&cart);
    return ok ? 0 : 1;
}

int main(int argc, char **argv) {
    if (argc == 4 && strcmp(argv[1], "asm") == 0) {
        char *src = read_file(argv[2]);
        if (!src) { fprintf(stderr, "rc8: cannot read %s\n", argv[2]); return 1; }
        Cart cart;
        char err[256];
        if (!asm_assemble(src, &cart, err, sizeof err)) {
            fprintf(stderr, "rc8: %s: %s\n", argv[2], err);
            return 1;
        }
        FILE *out = fopen(argv[3], "wb");
        if (!out || !cart_write(&cart, out)) { fprintf(stderr, "rc8: cannot write %s\n", argv[3]); return 1; }
        fclose(out);
        free(src);
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "dasm") == 0) {
        FILE *f = fopen(argv[2], "rb");
        Cart cart;
        char err[256];
        if (!f || !cart_read(&cart, f, err, sizeof err)) {
            fprintf(stderr, "rc8: %s: %s\n", argv[2], f ? err : "cannot open");
            return 1;
        }
        fclose(f);
        dasm_print(&cart, stdout);
        cart_free(&cart);
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "run") == 0) return cmd_run(argv[2]);
    fprintf(stderr, "usage: rc8 asm <in.rvm> <out.rc8c> | rc8 dasm <cart.rc8c> | rc8 run <cart.rc8c>\n");
    return 2;
}
