/* rc8 CLI: assemble, disassemble, run (interactive in the terminal,
 * or headless with --frames/--ppm for scripted verification). */
#include "asm.h"
#include "dasm.h"
#include "ppu.h"
#include "runtime.h"
#include "term.h"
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

static void write_ppm(VM *vm, const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "rc8: cannot write %s\n", path); return; }
    fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
    for (int y = 0; y < SCREEN_H; y++)
        for (int x = 0; x < SCREEN_W; x++)
            fwrite(ppu_palette[ppu_pget(vm, x, y)], 1, 3, f);
    fclose(f);
}

static int cmd_run(const char *path, int frames, const char *ppm) {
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

    static VM vm; /* too big for the stack */
    Host host = {0};
    bool interactive = frames == 0;
    if (interactive && !term_host_open(&host)) {
        fprintf(stderr, "rc8: stdin is not a terminal (use --frames N to run headless)\n");
        cart_free(&cart);
        return 1;
    }
    bool ok = runtime_run(&vm, &cart, interactive ? &host : NULL, frames);
    if (interactive) term_host_close(&host);
    if (!ok) fprintf(stderr, "rc8: trap: %s\n", vm.err);
    else if (ppm) write_ppm(&vm, ppm);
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
    if (argc >= 3 && strcmp(argv[1], "run") == 0) {
        int frames = 0;
        const char *ppm = NULL;
        for (int i = 3; i < argc - 1; i++) {
            if (strcmp(argv[i], "--frames") == 0) frames = atoi(argv[++i]);
            else if (strcmp(argv[i], "--ppm") == 0) ppm = argv[++i];
        }
        return cmd_run(argv[2], frames, ppm);
    }
    fprintf(stderr, "usage: rc8 asm <in.rvm> <out.rc8c> | rc8 dasm <cart.rc8c>\n"
                    "       rc8 run <cart.rc8c> [--frames N] [--ppm out.ppm]\n");
    return 2;
}
