# rc-lang reference

The RC-8 scripting language: Lua's model wearing C's syntax. Small,
imperative, no surprises.

## The cartridge contract

A cart defines up to three nullary functions; the runtime calls them:

```
fn init()   { }  // once, at boot
fn update() { }  // every tick (30 or 60 per second, __meta__ picks)
fn draw()   { }  // every tick, after update
```

## Values

`nil`, booleans, numbers (16.16 fixed-point, -32768..32767.99998),
strings (immutable), tables. `nil` and `false` are falsy; everything
else, including 0, is truthy.

## Variables

Assignment to an undeclared name creates a global. `let` declares a
local, scoped to its block. Function parameters are locals.

```
score = 0;            // global
let speed = 1.5;      // local, fixed-point literal
```

## Tables

One structure for arrays and records. Arrays are 0-based; `t[len(t)] = v`
appends. `t.x` is sugar for `t["x"]`.

```
let p = {};           // empty
let xs = {1, 2, 3};   // array part
p.x = 64;             // field = string key
xs[len(xs)] = 4;      // append
```

## Statements

```
if (cond) { } else if (cond) { } else { }
while (cond) { }
for (let i = 0; i < 10; i = i + 1) { }   // sugar for init+while+step
return expr;   // or bare return;
break;
```

Braces are mandatory, semicolons end simple statements, `//` comments.

## Operators

Loosest to tightest: `||` `&&` | `==` `!=` | `<` `<=` `>` `>=` |
`+` `-` | `*` `/` `%` | unary `-` `!`. Logical operators short-circuit
and return an operand (Lua-style): `x || default` works. `%` is floored
(wraps negatives), `/` by zero traps.

## Functions

Top level only, called by name, fixed arity (checked at compile time).
Definition order does not matter. Falling off the end returns `nil`.

```
fn dist(ax, ay, bx, by) {
  return sqrt((ax-bx)*(ax-bx) + (ay-by)*(ay-by));
}
```

## Console API

See `vm/syscalls.h` for the full numbered table. By group:

- **screen** `cls([c])` `pset(x,y,[c])` `pget(x,y)` `rect/rectfill(x0,y0,x1,y1,[c])`
  `line(x0,y0,x1,y1,[c])` `circ/circfill(x,y,r,[c])` `camera([x,y])`
  `clip([x,y,w,h])` `color(c)`
- **sprites/map** `spr(n,x,y,[fh,fv])` `fset/fget` `map(cx,cy,sx,sy,cw,ch)`
  `mget/mset`
- **text** `print(v,[x,y,c])` — no position means the cursor, which advances
- **input** `btn(i)` `btnp(i)` — 0..5 = left right up down A B
- **memory** `peek(a)` `poke(a,v)` `memcpy(d,s,n)` `memset(d,v,n)` — see
  spec/memmap.md
- **math** `flr` `abs` `min` `max` `mid` `sin` `cos` (turns, PICO-8 sign)
  `sqrt` `rnd([n])` `time()`
- **other** `len(t)` (an opcode, not a syscall), `debug(...)` to host stderr

Omitted color arguments use the current pen. Every call returns one value
(possibly `nil`).

## What v1 leaves out, deliberately

Closures and first-class functions (`CLOSURE` is reserved in the ISA),
string concatenation, key-value table literals, `continue`, and a garbage
collector — tables live until the cart stops, capped at 4096.
