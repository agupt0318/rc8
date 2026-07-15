/* .rc8c compiled cartridge format: header, constant pool, function table,
 * entry points, bytecode, optional initial RAM image. Little-endian. */
#ifndef RC8_CART_H
#define RC8_CART_H

#include "vm.h"
#include <stdio.h>

#define CART_MAGIC   "RC8C"
#define CART_VERSION 1

bool cart_write(const Cart *cart, FILE *f);
bool cart_read(Cart *cart, FILE *f, char *err, int errlen);
void cart_free(Cart *cart);

#endif
