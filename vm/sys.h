#ifndef RC8_SYS_H
#define RC8_SYS_H

#include "vm.h"

/* Register every console API syscall on the machine. */
void sys_register_all(VM *vm);

/* Format a value the way print()/debug() show it. */
void sys_format_value(VM *vm, Value v, char *buf, int buflen);

#endif
