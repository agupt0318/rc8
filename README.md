# RC-8

A fantasy console: a virtual 8-bit-flavored computer with a fixed hardware
spec, its own scripting language (rc-lang), a bytecode VM (RVM), and a
terminal-native runtime. Games are single-file cartridges.

```
__code__
fn init()   { x = 60; y = 60; }
fn update() { if (btn(1)) { x = x + 1; } }
fn draw()   { cls(1); spr(1, x, y); }
```

## Hardware (fixed)

| Component | Spec |
|-----------|------|
| Display   | 128×128 pixels, 16-color fixed palette |
| Sprites   | 256 sprites, 8×8, in a 128×128 sprite sheet |
| Map       | 128×64 tiles |
| Font      | Built-in 3×5 bitmap font, ASCII 32–126 |
| Input     | 6 buttons (D-pad + A/B) |
| RAM       | 32 KB linear address space, fully peek/poke-able |
| CPU       | Custom stack-based bytecode VM, 16.16 fixed-point |
| Tick rate | 30 or 60 FPS fixed timestep, cart chooses |

Deterministic by construction: no floats, sin/cos are ROM tables, rnd is
seeded xorshift. The same cart produces the same frames everywhere.

## Quick start

```sh
make            # builds vm/rc8 (clang)
make rcc        # builds the compiler (cargo)
make test       # assembles + compiles + runs every cart headless

rcc/target/release/rcc carts/snake.rc8 -o snake.rc8c
vm/rc8 run snake.rc8c            # play in the terminal (arrows/WASD, z/x, q)
vm/rc8 run snake.rc8c --frames 60 --ppm out.ppm   # headless + screenshot
vm/rc8 dasm snake.rc8c           # inspect the bytecode
```

## Layout

- `spec/` — the datasheets: `isa.md`, `memmap.md`, `lang.md`
- `vm/` — C11 core: RVM interpreter, PPU, runtime loop, assembler,
  disassembler, ANSI terminal host
- `rcc/` — the compiler (Rust, no dependencies): lexer → recursive-descent
  parser → bytecode emitter, with caret-span diagnostics
- `carts/` — `hello.rc8`, `snake.rc8`, plus hand-authored `.rvm`
  bytecode carts from the early milestones

## Design notes

The console API is a single numbered SYSCALL table (append-only), so the
ISA stays at 37 opcodes while the API grows. The screen framebuffer is
memory-mapped at 0x6000 — `pset` and `poke` are two spellings of the same
store. The PPU renders into cart RAM, so any future host (SDL, WASM) is
just a present() over a 128×128 nibble buffer.

Deliberately deferred: audio (APU), closures, a GC, sprite/map editors,
and the WASM/browser build.
