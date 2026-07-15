#ifndef RC8_TERM_H
#define RC8_TERM_H

#include "runtime.h"

bool term_host_open(Host *host);   /* false if stdin isn't a tty */
void term_host_close(Host *host);

#endif
