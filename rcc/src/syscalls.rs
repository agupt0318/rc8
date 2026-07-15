//! The console API surface: name -> (syscall id, arity range).
//! Ids mirror vm/syscalls.h exactly; that table is append-only.

pub struct Sys {
    pub name: &'static str,
    pub id: u8,
    pub min_args: u8,
    pub max_args: u8,
}

pub const SYSCALLS: &[Sys] = &[
    Sys { name: "cls",      id: 0,  min_args: 0, max_args: 1 },
    Sys { name: "pset",     id: 1,  min_args: 2, max_args: 3 },
    Sys { name: "pget",     id: 2,  min_args: 2, max_args: 2 },
    Sys { name: "rect",     id: 3,  min_args: 4, max_args: 5 },
    Sys { name: "rectfill", id: 4,  min_args: 4, max_args: 5 },
    Sys { name: "line",     id: 5,  min_args: 4, max_args: 5 },
    Sys { name: "circ",     id: 6,  min_args: 3, max_args: 4 },
    Sys { name: "circfill", id: 7,  min_args: 3, max_args: 4 },
    Sys { name: "spr",      id: 8,  min_args: 3, max_args: 5 },
    Sys { name: "fset",     id: 9,  min_args: 2, max_args: 2 },
    Sys { name: "fget",     id: 10, min_args: 1, max_args: 1 },
    Sys { name: "map",      id: 11, min_args: 0, max_args: 6 },
    Sys { name: "mget",     id: 12, min_args: 2, max_args: 2 },
    Sys { name: "mset",     id: 13, min_args: 3, max_args: 3 },
    Sys { name: "print",    id: 14, min_args: 1, max_args: 4 },
    Sys { name: "btn",      id: 15, min_args: 1, max_args: 1 },
    Sys { name: "btnp",     id: 16, min_args: 1, max_args: 1 },
    Sys { name: "peek",     id: 17, min_args: 1, max_args: 1 },
    Sys { name: "poke",     id: 18, min_args: 2, max_args: 2 },
    Sys { name: "memcpy",   id: 19, min_args: 3, max_args: 3 },
    Sys { name: "memset",   id: 20, min_args: 3, max_args: 3 },
    Sys { name: "flr",      id: 21, min_args: 1, max_args: 1 },
    Sys { name: "abs",      id: 22, min_args: 1, max_args: 1 },
    Sys { name: "min",      id: 23, min_args: 2, max_args: 2 },
    Sys { name: "max",      id: 24, min_args: 2, max_args: 2 },
    Sys { name: "mid",      id: 25, min_args: 3, max_args: 3 },
    Sys { name: "sin",      id: 26, min_args: 1, max_args: 1 },
    Sys { name: "cos",      id: 27, min_args: 1, max_args: 1 },
    Sys { name: "sqrt",     id: 28, min_args: 1, max_args: 1 },
    Sys { name: "rnd",      id: 29, min_args: 0, max_args: 1 },
    Sys { name: "time",     id: 30, min_args: 0, max_args: 0 },
    Sys { name: "camera",   id: 31, min_args: 0, max_args: 2 },
    Sys { name: "clip",     id: 32, min_args: 0, max_args: 4 },
    Sys { name: "color",    id: 33, min_args: 1, max_args: 1 },
    Sys { name: "debug",    id: 34, min_args: 1, max_args: 8 },
];

pub fn lookup(name: &str) -> Option<&'static Sys> {
    SYSCALLS.iter().find(|s| s.name == name)
}
