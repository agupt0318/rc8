/* Table heap. Tables live for the whole cart run (no collector in v1);
 * the heap is capped so a runaway cart traps instead of eating the host. */
#include "vm.h"
#include <stdlib.h>

#define TABLES_MAX 4096

/* integer NUM key in array range [0, alen] -> slot, else -1 */
static int array_slot(const Table *t, Value key) {
    if (key.tag != T_NUM || (key.v & 0xffff) != 0) return -1;
    int32_t i = key.v >> 16;
    if (i < 0 || i > t->alen) return -1;
    return i;
}

Value vm_newtable(VM *vm) {
    if (vm->ntables >= TABLES_MAX) {
        vm_trap(vm, "out of tables (max %d)", TABLES_MAX);
        return v_nil();
    }
    if (vm->ntables == vm->tabcap) {
        vm->tabcap = vm->tabcap ? vm->tabcap * 2 : 64;
        vm->tables = realloc(vm->tables, (size_t)vm->tabcap * sizeof(Table *));
    }
    Table *t = calloc(1, sizeof(Table));
    vm->tables[vm->ntables] = t;
    return v_tab(vm->ntables++);
}

Table *vm_table(VM *vm, Value v) {
    if (v.tag != T_TAB || v.v < 0 || v.v >= vm->ntables) {
        vm_trap(vm, "expected a table");
        return NULL;
    }
    return vm->tables[v.v];
}

Value table_get(Table *t, Value key) {
    int slot = array_slot(t, key);
    if (slot >= 0) return slot < t->alen ? t->arr[slot] : v_nil();
    for (int i = 0; i < t->hlen; i++)
        if (v_raweq(t->hash[i].key, key)) return t->hash[i].val;
    return v_nil();
}

void table_set(VM *vm, Table *t, Value key, Value val) {
    if (key.tag == T_NIL) { vm_trap(vm, "table key is nil"); return; }
    int slot = array_slot(t, key);
    if (slot >= 0) {
        if (slot == t->alen) { /* append grows the array part */
            if (t->alen == t->acap) {
                t->acap = t->acap ? t->acap * 2 : 8;
                t->arr = realloc(t->arr, (size_t)t->acap * sizeof(Value));
            }
            t->alen++;
        }
        t->arr[slot] = val;
        return;
    }
    for (int i = 0; i < t->hlen; i++) {
        if (v_raweq(t->hash[i].key, key)) { t->hash[i].val = val; return; }
    }
    if (t->hlen == t->hcap) {
        t->hcap = t->hcap ? t->hcap * 2 : 8;
        t->hash = realloc(t->hash, (size_t)t->hcap * sizeof(TEntry));
    }
    t->hash[t->hlen].key = key;
    t->hash[t->hlen].val = val;
    t->hlen++;
}
