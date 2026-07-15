/* RVM opcode definitions. Single source of truth via X-macro: each entry is
 * OP(name, operand-bytes). Operand meaning per opcode is in spec/isa.md. */
#ifndef RC8_OPCODES_H
#define RC8_OPCODES_H

#define OPCODE_LIST(OP) \
    OP(NOP, 0)      \
    OP(PUSHI, 2)    \
    OP(PUSHK, 2)    \
    OP(NIL, 0)      \
    OP(TRUE, 0)     \
    OP(FALSE, 0)    \
    OP(POP, 0)      \
    OP(DUP, 0)      \
    OP(SWAP, 0)     \
    OP(ADD, 0)      \
    OP(SUB, 0)      \
    OP(MUL, 0)      \
    OP(DIV, 0)      \
    OP(MOD, 0)      \
    OP(NEG, 0)      \
    OP(EQ, 0)       \
    OP(NE, 0)       \
    OP(LT, 0)       \
    OP(LE, 0)       \
    OP(GT, 0)       \
    OP(GE, 0)       \
    OP(NOT, 0)      \
    OP(GETL, 1)     \
    OP(SETL, 1)     \
    OP(GETG, 2)     \
    OP(SETG, 2)     \
    OP(JMP, 2)      \
    OP(JMPF, 2)     \
    OP(JMPT, 2)     \
    OP(CALL, 3)     \
    OP(RET, 0)      \
    OP(NEWTABLE, 0) \
    OP(GETIDX, 0)   \
    OP(SETIDX, 0)   \
    OP(LEN, 0)      \
    OP(SYSCALL, 2)  \
    OP(HALT, 0)

typedef enum {
#define OP(name, width) OP_##name,
    OPCODE_LIST(OP)
#undef OP
    OP_COUNT
} Opcode;

extern const char *const op_names[OP_COUNT];
extern const unsigned char op_widths[OP_COUNT];

#endif
