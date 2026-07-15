/* RVM assembler: .rvm text -> Cart. Single pass with label fixups.
 * Syntax: `.fps N`, `.const <num|"str">`, `.func name nargs nlocals`,
 * `.entry init|update|draw name`, `label:`, one instruction per line,
 * `;` comments. CALL takes a function name; jumps take labels. */
#include "asm.h"
#include "opcodes.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#define MAXSYM 256

typedef struct { char name[32]; uint32_t addr; } Sym;

typedef struct {
    Cart *cart;
    uint32_t codecap;
    Sym labels[MAXSYM]; int nlabels;
    Sym fixups[MAXSYM]; int nfixups;   /* addr = operand position */
    char names[MAXSYM][32];            /* function names by index */
    char err[128]; int line;
} Asm;

static void emit8(Asm *a, uint8_t b) {
    Cart *c = a->cart;
    if (c->codelen == a->codecap) {
        a->codecap = a->codecap ? a->codecap * 2 : 256;
        c->code = realloc(c->code, a->codecap);
    }
    c->code[c->codelen++] = b;
}

static void emit16(Asm *a, uint16_t v) { emit8(a, v & 0xff); emit8(a, v >> 8); }

static int find_sym(Sym *syms, int n, const char *name) {
    for (int i = 0; i < n; i++)
        if (strcmp(syms[i].name, name) == 0) return i;
    return -1;
}

static int find_func(Asm *a, const char *name) {
    for (int i = 0; i < a->cart->nfuncs; i++)
        if (strcmp(a->names[i], name) == 0) return i;
    return -1;
}

static int find_op(const char *name) {
    for (int i = 0; i < OP_COUNT; i++)
        if (strcasecmp(op_names[i], name) == 0) return i;
    return -1;
}

/* parse "12", "-3", "0x1f", or "1.5" into 16.16 when fixed is set */
static bool parse_num(const char *s, int32_t *out, bool fixed) {
    char *end;
    if (strchr(s, '.') && fixed) {
        double d = strtod(s, &end);
        if (*end) return false;
        *out = (int32_t)(d * 65536.0);
        return true;
    }
    long v = strtol(s, &end, 0);
    if (*end || end == s) return false;
    *out = fixed ? (int32_t)(v << 16) : (int32_t)v;
    return true;
}

static char *next_tok(char **p) {
    char *s = *p;
    while (*s && isspace((unsigned char)*s)) s++;
    if (!*s || *s == ';') return NULL;
    char *tok = s;
    if (*s == '"') {
        s++;
        while (*s && *s != '"') s++;
        if (*s) s++;
    } else {
        while (*s && !isspace((unsigned char)*s) && *s != ';') s++;
    }
    if (*s) *s++ = 0;
    *p = s;
    return tok;
}
