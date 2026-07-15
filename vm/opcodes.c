#include "opcodes.h"

const char *const op_names[OP_COUNT] = {
#define OP(name, width) #name,
    OPCODE_LIST(OP)
#undef OP
};

const unsigned char op_widths[OP_COUNT] = {
#define OP(name, width) width,
    OPCODE_LIST(OP)
#undef OP
};
