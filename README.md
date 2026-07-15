# RC-8

A fantasy console: a virtual 8-bit-flavored computer with a fixed hardware
spec, its own scripting language, a bytecode VM, and a terminal-native
runtime. Games are single-file cartridges.

## Hardware (fixed)

| Component | Spec |
|-----------|------|
| Display   | 128×128 pixels, 16-color fixed palette |
| Sprites   | 256 sprites, 8×8, in a 128×128 sprite sheet |
| Map       | 128×64 tiles |
| Font      | Built-in 3×5 bitmap font, ASCII 32–126 |
| Input     | 6 buttons (D-pad + A/B) |
| RAM       | 32 KB linear address space, fully peek/poke-able |
| CPU       | Custom stack-based bytecode VM (RVM) |
| Tick rate | 30 or 60 FPS fixed timestep, cart chooses |

## Layout

- `spec/` — the console datasheet: ISA, memory map, language reference
- `vm/` — the C core: RVM, PPU, runtime, assembler, terminal host
- `rcc/` — the cartridge compiler (Rust): `.rc8` source → `.rc8c` bytecode
- `carts/` — demo cartridges

## Status

Early. See `spec/` for what is frozen and `git log` for what exists.
