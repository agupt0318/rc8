#include "cart.h"
#include <stdlib.h>
#include <string.h>

static void w8(FILE *f, uint8_t v)   { fputc(v, f); }
static void w16(FILE *f, uint16_t v) { w8(f, v & 0xff); w8(f, v >> 8); }
static void w32(FILE *f, uint32_t v) { w16(f, v & 0xffff); w16(f, v >> 16); }

static int r8(FILE *f)  { return fgetc(f); }
static int r16(FILE *f) { int a = r8(f), b = r8(f); return (a < 0 || b < 0) ? -1 : a | (b << 8); }
static int64_t r32(FILE *f) { int a = r16(f), b = r16(f); return (a < 0 || b < 0) ? -1 : (int64_t)(uint32_t)(a | (b << 16)); }

bool cart_write(const Cart *cart, FILE *f) {
    fwrite(CART_MAGIC, 1, 4, f);
    w8(f, CART_VERSION);
    w8(f, cart->fps);
    w16(f, (uint16_t)cart->nconsts);
    for (int i = 0; i < cart->nconsts; i++) {
        Value c = cart->consts[i];
        w8(f, c.tag);
        if (c.tag == T_STR) {
            const char *s = cart->strings[c.v];
            uint16_t len = (uint16_t)strlen(s);
            w16(f, len);
            fwrite(s, 1, len, f);
        } else {
            w32(f, (uint32_t)c.v);
        }
    }
    w16(f, (uint16_t)cart->nfuncs);
    for (int i = 0; i < cart->nfuncs; i++) {
        w32(f, cart->funcs[i].offset);
        w8(f, cart->funcs[i].nargs);
        w8(f, cart->funcs[i].nlocals);
    }
    w16(f, (uint16_t)cart->fn_init);
    w16(f, (uint16_t)cart->fn_update);
    w16(f, (uint16_t)cart->fn_draw);
    w32(f, cart->codelen);
    fwrite(cart->code, 1, cart->codelen, f);
    w32(f, cart->vramlen);
    if (cart->vramlen) fwrite(cart->vram, 1, cart->vramlen, f);
    return !ferror(f);
}

#define FAIL(msg) do { snprintf(err, errlen, "%s", msg); cart_free(cart); return false; } while (0)

bool cart_read(Cart *cart, FILE *f, char *err, int errlen) {
    memset(cart, 0, sizeof *cart);
    char magic[4];
    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, CART_MAGIC, 4) != 0)
        FAIL("not an rc8c cartridge");
    if (r8(f) != CART_VERSION) FAIL("unsupported cart version");
    cart->fps = (uint8_t)r8(f);
    if (cart->fps != 30 && cart->fps != 60) FAIL("bad tick rate");

    cart->nconsts = r16(f);
    cart->consts = calloc((size_t)cart->nconsts + 1, sizeof(Value));
    cart->strings = calloc((size_t)cart->nconsts + 1, sizeof(char *));
    for (int i = 0; i < cart->nconsts; i++) {
        int tag = r8(f);
        if (tag == T_STR) {
            int len = r16(f);
            if (len < 0) FAIL("truncated constant pool");
            char *s = malloc((size_t)len + 1);
            if (fread(s, 1, (size_t)len, f) != (size_t)len) { free(s); FAIL("truncated string"); }
            s[len] = 0;
            cart->strings[cart->nstrings] = s;
            cart->consts[i] = v_str(cart->nstrings++);
        } else if (tag == T_NUM) {
            cart->consts[i] = v_num((fx)r32(f));
        } else {
            FAIL("bad constant tag");
        }
    }

    cart->nfuncs = r16(f);
    if (cart->nfuncs < 1) FAIL("cart has no functions");
    cart->funcs = calloc((size_t)cart->nfuncs, sizeof(FuncInfo));
    for (int i = 0; i < cart->nfuncs; i++) {
        cart->funcs[i].offset = (uint32_t)r32(f);
        cart->funcs[i].nargs = (uint8_t)r8(f);
        cart->funcs[i].nlocals = (uint8_t)r8(f);
    }
    cart->fn_init = (int16_t)r16(f);
    cart->fn_update = (int16_t)r16(f);
    cart->fn_draw = (int16_t)r16(f);

    int64_t clen = r32(f);
    if (clen < 0 || clen > 1 << 20) FAIL("bad code length");
    cart->codelen = (uint32_t)clen;
    cart->code = malloc(cart->codelen ? cart->codelen : 1);
    if (fread(cart->code, 1, cart->codelen, f) != cart->codelen) FAIL("truncated code");

    int64_t vlen = r32(f);
    if (vlen < 0 || vlen > RAM_SIZE) FAIL("bad vram length");
    cart->vramlen = (uint32_t)vlen;
    if (vlen) {
        cart->vram = malloc(cart->vramlen);
        if (fread(cart->vram, 1, cart->vramlen, f) != cart->vramlen) FAIL("truncated vram");
    }
    return true;
}

void cart_free(Cart *cart) {
    for (int i = 0; i < cart->nstrings; i++) free(cart->strings[i]);
    free(cart->strings); free(cart->consts); free(cart->funcs);
    free(cart->code); free(cart->vram);
    memset(cart, 0, sizeof *cart);
}
