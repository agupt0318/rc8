CC      = clang
CFLAGS  = -std=c11 -Wall -Wextra -O2
VM_SRC  = $(wildcard vm/*.c)
VM_OBJ  = $(VM_SRC:.c=.o)

vm/rc8: $(VM_OBJ)
	$(CC) $(CFLAGS) -o $@ $(VM_OBJ)

vm/%.o: vm/%.c
	$(CC) $(CFLAGS) -c $< -o $@

.PHONY: clean test
clean:
	rm -f vm/*.o vm/rc8 carts/*.rc8c

test: vm/rc8
	./vm/rc8 asm carts/m0.rvm carts/m0.rc8c
	./vm/rc8 run carts/m0.rc8c --frames 1
	./vm/rc8 asm carts/m2.rvm carts/m2.rc8c
	./vm/rc8 run carts/m2.rc8c --frames 30
