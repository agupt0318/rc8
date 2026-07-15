/* Runtime: owns the fixed-timestep loop and the cartridge callback
 * contract (init once, then update+draw every tick). A Host supplies
 * input and presents the finished frame; a NULL host runs headless. */
#ifndef RC8_RUNTIME_H
#define RC8_RUNTIME_H

#include "vm.h"

typedef struct Host Host;
struct Host {
    /* fill in held-button bits (L R U D A B = bits 0-5); false = quit */
    bool (*poll)(Host *host, uint8_t *held);
    /* the frame is done; render vm->ram screen region however you like */
    void (*present)(Host *host, VM *vm);
    void *ud;
};

/* Run a cart. max_frames > 0 stops after that many ticks (for tests);
 * 0 means run until HALT, trap, or the host quits. Returns false on trap
 * with the message in vm->err; vm is the caller's so it can inspect RAM. */
bool runtime_run(VM *vm, const Cart *cart, Host *host, int max_frames);

#endif
