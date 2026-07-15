# RVM Instruction Set

The RVM is a stack machine. Bytecode is a flat byte array; an instruction is
a one-byte opcode followed by zero or more little-endian operands. Operand
widths are fixed per opcode and listed below.

## Value model

A VM value is a 64-bit slot: a tag byte plus a 32-bit payload. The "32-bit
machine" fiction refers to the payload. There is no floating point and no GC
pressure from numbers.

| Tag | Payload |
|-----|---------|
| `NIL`   | — |
| `BOOL`  | 0 or 1 |
| `NUM`   | 16.16 signed fixed-point |
| `STR`   | constant-pool index (strings are immutable) |
| `TAB`   | heap handle |

Truthiness: `nil` and `false` are false; everything else (including 0) is
true.

## Instructions

Operand key: `u8`/`u16`/`i16` = unsigned/signed little-endian. Jump offsets
are relative to the address of the *next* instruction.

| Op | Operands | Effect |
|----|----------|--------|
| `NOP`      | | nothing |
| `PUSHI`    | i16 | push NUM(imm << 16) — small integer literal |
| `PUSHK`    | u16 | push constant-pool entry |
| `NIL` `TRUE` `FALSE` | | push that value |
| `POP`      | | drop top |
| `DUP`      | | duplicate top |
| `SWAP`     | | swap top two |
| `ADD SUB MUL DIV MOD NEG` | | fixed-point arithmetic; DIV/MOD by zero traps |
| `EQ NE LT LE GT GE` | | comparison, push BOOL |
| `NOT`      | | logical not (truthiness) |
| `GETL SETL` | u8 | read/write local slot in current frame |
| `GETG SETG` | u16 | read/write global slot |
| `JMP`      | i16 | unconditional relative jump |
| `JMPF`     | i16 | pop; jump if falsy |
| `JMPT`     | i16 | pop; jump if truthy |
| `CALL`     | u16, u8 | call function #u16 with u8 args |
| `RET`      | | return top of stack to caller |
| `NEWTABLE` | | push empty table |
| `GETIDX`   | | pop key, table; push table[key] (nil if absent) |
| `SETIDX`   | | pop val, key, table; table[key] = val |
| `LEN`      | | pop table; push length of its array part |
| `SYSCALL`  | u8, u8 | call console API function #u8 with u8 args; pushes one result |
| `HALT`     | | stop the machine |

`AND`/`OR` from the design sketch are compiled as short-circuit jumps
(`JMPF`/`JMPT` + `DUP`/`POP`), not opcodes.

Functions are not first-class in v1: `CALL` names its callee by index into
the cart's function table, resolved at compile time. `CLOSURE` is reserved
for v2.

## Function table

Each cart carries a function table: `(code offset u32, nargs u8, nlocals u8)`
per entry. Entry 0 is the top-level chunk. The runtime looks up `init`,
`update`, `draw` by name in an exported-names section.

## Traps

Type errors, division by zero, stack overflow (256 frames / 4096 slots), and
out-of-range memory access halt the cart with a message and source location
(when debug info is present). A trap never corrupts the host.

## Determinism

All arithmetic is integer. `sin`/`cos` are 256-entry ROM table lookups over
angles measured in turns (0..1, PICO-8 convention). `rnd` is xorshift32
seeded to a fixed value at cart boot. The same cart produces the same frames
on every host.
