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
    *out = fixed ? (int32_t)((uint32_t)v << 16) : (int32_t)v;
    return true;
}

static char *next_tok(char **p);

static bool add_const(Asm *a, Value v) {
    Cart *c = a->cart;
    c->consts = realloc(c->consts, ((size_t)c->nconsts + 1) * sizeof(Value));
    c->consts[c->nconsts++] = v;
    return true;
}

static bool directive(Asm *a, const char *tok, char **p) {
    Cart *c = a->cart;
    if (strcmp(tok, ".fps") == 0) {
        char *n = next_tok(p);
        int32_t v;
        if (!n || !parse_num(n, &v, false)) return false;
        c->fps = (uint8_t)v;
        return true;
    }
    if (strcmp(tok, ".const") == 0) {
        char *n = next_tok(p);
        if (!n) return false;
        if (n[0] == '"') {
            n[strlen(n) - 1] = 0; /* strip closing quote */
            c->strings = realloc(c->strings, ((size_t)c->nstrings + 1) * sizeof(char *));
            c->strings[c->nstrings] = strdup(n + 1);
            return add_const(a, v_str(c->nstrings++));
        }
        int32_t v;
        if (!parse_num(n, &v, true)) return false;
        return add_const(a, v_num(v));
    }
    if (strcmp(tok, ".func") == 0) {
        char *name = next_tok(p), *na = next_tok(p), *nl = next_tok(p);
        int32_t nargs, nlocals;
        if (!name || !na || !nl || c->nfuncs >= MAXSYM ||
            !parse_num(na, &nargs, false) || !parse_num(nl, &nlocals, false))
            return false;
        snprintf(a->names[c->nfuncs], 32, "%s", name);
        c->funcs = realloc(c->funcs, ((size_t)c->nfuncs + 1) * sizeof(FuncInfo));
        c->funcs[c->nfuncs++] = (FuncInfo){c->codelen, (uint8_t)nargs, (uint8_t)nlocals};
        return true;
    }
    if (strcmp(tok, ".entry") == 0) {
        char *which = next_tok(p), *name = next_tok(p);
        int fi = name ? find_func(a, name) : -1;
        if (!which || fi < 0) return false;
        if (strcmp(which, "init") == 0) c->fn_init = fi;
        else if (strcmp(which, "update") == 0) c->fn_update = fi;
        else if (strcmp(which, "draw") == 0) c->fn_draw = fi;
        else return false;
        return true;
    }
    return false;
}

static bool instruction(Asm *a, int op, char **p) {
    emit8(a, (uint8_t)op);
    int width = op_widths[op];
    if (width == 0) return true;
    char *o1 = next_tok(p);
    if (!o1) return false;
    if (op == OP_JMP || op == OP_JMPF || op == OP_JMPT) {
        if (a->nfixups >= MAXSYM) return false;
        snprintf(a->fixups[a->nfixups].name, 32, "%s", o1);
        a->fixups[a->nfixups++].addr = a->cart->codelen;
        emit16(a, 0);
        return true;
    }
    if (op == OP_CALL) {
        int fi = find_func(a, o1);
        char *argc = next_tok(p);
        int32_t n;
        if (fi < 0 || !argc || !parse_num(argc, &n, false)) return false;
        emit16(a, (uint16_t)fi);
        emit8(a, (uint8_t)n);
        return true;
    }
    int32_t v;
    if (!parse_num(o1, &v, false)) return false;
    if (width == 1) { emit8(a, (uint8_t)v); return true; }
    if (op == OP_SYSCALL) {
        char *argc = next_tok(p);
        int32_t n;
        if (!argc || !parse_num(argc, &n, false)) return false;
        emit8(a, (uint8_t)v);
        emit8(a, (uint8_t)n);
        return true;
    }
    emit16(a, (uint16_t)v);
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

bool asm_assemble(const char *src, Cart *cart, char *err, int errlen) {
    Asm a = {0};
    a.cart = cart;
    memset(cart, 0, sizeof *cart);
    cart->fps = 30;
    cart->fn_init = cart->fn_update = cart->fn_draw = -1;

    char *copy = strdup(src), *save = copy;
    for (char *line = strtok_r(copy, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        a.line++;
        char *p = line, *tok;
        while ((tok = next_tok(&p)) != NULL) {
            size_t n = strlen(tok);
            if (tok[n - 1] == ':') { /* label */
                tok[n - 1] = 0;
                if (a.nlabels >= MAXSYM) goto fail;
                snprintf(a.labels[a.nlabels].name, 32, "%s", tok);
                a.labels[a.nlabels++].addr = cart->codelen;
                continue;
            }
            if (tok[0] == '.') {
                if (!directive(&a, tok, &p)) goto fail;
            } else {
                int op = find_op(tok);
                if (op < 0 || !instruction(&a, op, &p)) goto fail;
            }
            break; /* one directive or instruction per line */
        }
    }
    for (int i = 0; i < a.nfixups; i++) { /* patch label refs: offset from next insn */
        int li = find_sym(a.labels, a.nlabels, a.fixups[i].name);
        if (li < 0) {
            snprintf(err, errlen, "unknown label '%s'", a.fixups[i].name);
            free(copy);
            return false;
        }
        int32_t off = (int32_t)a.labels[li].addr - ((int32_t)a.fixups[i].addr + 2);
        cart->code[a.fixups[i].addr] = (uint8_t)(off & 0xff);
        cart->code[a.fixups[i].addr + 1] = (uint8_t)((off >> 8) & 0xff);
    }
    if (cart->nfuncs == 0) {
        snprintf(err, errlen, "cart has no .func");
        free(copy);
        return false;
    }
    free(copy);
    return true;
fail:
    snprintf(err, errlen, "line %d: syntax error", a.line);
    free(copy);
    return false;
}
