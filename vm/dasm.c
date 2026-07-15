/* Disassembler: prints a cart's code with function entry markers and
 * resolved jump targets, so hand-authored and compiled carts can be
 * inspected with the same tool. */
#include "dasm.h"
#include "opcodes.h"

void dasm_print(const Cart *cart, FILE *out) {
    fprintf(out, "; fps=%d consts=%d funcs=%d entry init=%d update=%d draw=%d\n",
            cart->fps, cart->nconsts, cart->nfuncs,
            cart->fn_init, cart->fn_update, cart->fn_draw);
    for (int i = 0; i < cart->nconsts; i++) {
        Value c = cart->consts[i];
        if (c.tag == T_STR)
            fprintf(out, "; const %d: \"%s\"\n", i, cart->strings[c.v]);
        else
            fprintf(out, "; const %d: %g\n", i, c.v / 65536.0);
    }
    uint32_t pc = 0;
    while (pc < cart->codelen) {
        for (int i = 0; i < cart->nfuncs; i++)
            if (cart->funcs[i].offset == pc)
                fprintf(out, "func_%d:  ; args=%d locals=%d\n",
                        i, cart->funcs[i].nargs, cart->funcs[i].nlocals);
        uint8_t op = cart->code[pc];
        if (op >= OP_COUNT) {
            fprintf(out, "  %04x  db %02x  ; bad opcode\n", pc, op);
            pc++;
            continue;
        }
        fprintf(out, "  %04x  %-9s", pc, op_names[op]);
        uint32_t opos = pc + 1;
        pc += 1 + op_widths[op];
        if (pc > cart->codelen) { fprintf(out, " <truncated>\n"); break; }
        switch (op) {
        case OP_GETL: case OP_SETL:
            fprintf(out, " %d", cart->code[opos]);
            break;
        case OP_PUSHI: case OP_PUSHK: case OP_GETG: case OP_SETG: {
            uint16_t v = (uint16_t)(cart->code[opos] | (cart->code[opos+1] << 8));
            fprintf(out, op == OP_PUSHI ? " %d" : " %u", op == OP_PUSHI ? (int16_t)v : v);
            break;
        }
        case OP_JMP: case OP_JMPF: case OP_JMPT: {
            int16_t off = (int16_t)(cart->code[opos] | (cart->code[opos+1] << 8));
            fprintf(out, " %+d  ; -> %04x", off, pc + off);
            break;
        }
        case OP_CALL:
            fprintf(out, " func_%d %d",
                    cart->code[opos] | (cart->code[opos+1] << 8), cart->code[opos+2]);
            break;
        case OP_SYSCALL:
            fprintf(out, " %d %d", cart->code[opos], cart->code[opos+1]);
            break;
        default: break;
        }
        fprintf(out, "\n");
    }
}
