#ifndef RC8_ASM_H
#define RC8_ASM_H

#include "cart.h"

/* Assemble .rvm text into a cart. On failure returns false and puts a
 * "line N: message" diagnostic in err. Caller owns the cart on success. */
bool asm_assemble(const char *src, Cart *cart, char *err, int errlen);

#endif
