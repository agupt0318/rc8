CC      = clang
CFLAGS  = -std=c11 -Wall -Wextra -O2
VM_SRC  = $(wildcard vm/*.c)
VM_OBJ  = $(VM_SRC:.c=.o)

vm/rc8: $(VM_OBJ)
	$(CC) $(CFLAGS) -o $@ $(VM_OBJ)

vm/%.o: vm/%.c
	$(CC) $(CFLAGS) -c $< -o $@

.PHONY: rcc
rcc:
	cd rcc && cargo build --release -q

.PHONY: clean test
clean:
	rm -f vm/*.o vm/rc8 carts/*.rc8c

test: vm/rc8 rcc
	./vm/rc8 asm carts/m0.rvm carts/m0.rc8c
	./vm/rc8 run carts/m0.rc8c --frames 1
	./vm/rc8 asm carts/m2.rvm carts/m2.rc8c
	./vm/rc8 run carts/m2.rc8c --frames 30
	./rcc/target/release/rcc carts/hello.rc8 -o carts/hello.rc8c
	./vm/rc8 run carts/hello.rc8c --frames 30
	./rcc/target/release/rcc carts/apitest.rc8 -o carts/apitest.rc8c
	./vm/rc8 run carts/apitest.rc8c --frames 1
