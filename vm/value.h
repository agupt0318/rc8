/* RVM value model: 64-bit tagged slots, 16.16 fixed-point numbers. */
#ifndef RC8_VALUE_H
#define RC8_VALUE_H

#include <stdint.h>
#include <stdbool.h>

typedef enum {
    T_NIL = 0,
    T_BOOL,
    T_NUM,   /* 16.16 signed fixed-point */
    T_STR,   /* constant-pool index */
    T_TAB,   /* heap handle */
} Tag;

typedef struct {
    uint8_t tag;
    int32_t v;
} Value;

typedef int32_t fx; /* 16.16 fixed-point */

#define FX_ONE   0x10000
#define FX_HALF  0x8000

/* shift via unsigned: left-shifting a negative int is UB in C */
static inline fx fx_from_int(int32_t i)  { return (fx)((uint32_t)i << 16); }
static inline int32_t fx_floor(fx a)     { return a >> 16; }
static inline fx fx_mul(fx a, fx b)      { return (fx)(((int64_t)a * b) >> 16); }
static inline fx fx_div(fx a, fx b)      { return (fx)(((int64_t)a << 16) / b); }
static inline fx fx_abs(fx a)            { return a < 0 ? -a : a; }

static inline Value v_nil(void)      { return (Value){T_NIL, 0}; }
static inline Value v_bool(bool b)   { return (Value){T_BOOL, b ? 1 : 0}; }
static inline Value v_num(fx n)      { return (Value){T_NUM, n}; }
static inline Value v_int(int32_t i) { return (Value){T_NUM, (int32_t)((uint32_t)i << 16)}; }
static inline Value v_str(int32_t k) { return (Value){T_STR, k}; }
static inline Value v_tab(int32_t h) { return (Value){T_TAB, h}; }

/* nil and false are falsy; everything else, including 0, is truthy */
static inline bool v_truthy(Value a) {
    return !(a.tag == T_NIL || (a.tag == T_BOOL && a.v == 0));
}

static inline bool v_raweq(Value a, Value b) {
    if (a.tag != b.tag) return false;
    if (a.tag == T_NIL) return true;
    return a.v == b.v;
}

#endif
