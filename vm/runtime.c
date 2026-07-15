#include "runtime.h"
#include "ppu.h"
#include "sys.h"
#include "fx.h"
#include <time.h>

static double now_s(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static void sleep_until(double t) {
    double dt = t - now_s();
    if (dt <= 0) return;
    struct timespec ts = {(time_t)dt, (long)((dt - (time_t)dt) * 1e9)};
    nanosleep(&ts, NULL);
}

bool runtime_run(VM *vm, const Cart *cart, Host *host, int max_frames) {
    vm_init(vm, cart);
    sys_register_all(vm);
    ppu_reset(vm);
    fx_srand(0x2C82A9B5u); /* fixed seed: same cart, same run, everywhere */

    if (cart->fn_init >= 0 && !vm_call(vm, cart->fn_init, 0, NULL, NULL))
        return false;

    int fps = cart->fps ? cart->fps : 30;
    double tick = 1.0 / fps, next = now_s() + tick;
    uint8_t prev_held = 0;

    while (!vm->halted && !vm->trapped) {
        if (max_frames > 0 && vm->frame >= (uint32_t)max_frames) break;

        uint8_t held = 0;
        if (host && host->poll && !host->poll(host, &held)) break;
        vm->ram[MEM_INPUT + 0] = held;
        vm->ram[MEM_INPUT + 1] = held & (uint8_t)~prev_held; /* pressed this frame */
        prev_held = held;

        if (cart->fn_update >= 0 && !vm_call(vm, cart->fn_update, 0, NULL, NULL))
            return false;
        if (cart->fn_draw >= 0 && !vm_call(vm, cart->fn_draw, 0, NULL, NULL))
            return false;

        if (host && host->present) host->present(host, vm);
        vm->frame++;

        if (host) { /* headless runs (tests) don't pace themselves */
            sleep_until(next);
            next += tick;
            if (next < now_s()) next = now_s() + tick; /* don't spiral after a stall */
        }

        if (cart->fn_update < 0 && cart->fn_draw < 0) break; /* nothing to tick */
    }
    return !vm->trapped;
}
