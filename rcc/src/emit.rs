//! Bytecode emitter: AST -> RVM code, constant pool, function table.

use crate::ast::*;
use crate::diag::{Error, Result, Span};
use crate::syscalls;
use std::collections::HashMap;

// opcode bytes; order mirrors vm/opcodes.h's X-macro exactly
pub mod op {
    pub const PUSHI: u8 = 1;  pub const PUSHK: u8 = 2;  pub const NIL: u8 = 3;
    pub const TRUE: u8 = 4;   pub const FALSE: u8 = 5;  pub const POP: u8 = 6;
    pub const DUP: u8 = 7;
    pub const ADD: u8 = 9;    pub const SUB: u8 = 10;   pub const MUL: u8 = 11;
    pub const DIV: u8 = 12;   pub const MOD: u8 = 13;   pub const NEG: u8 = 14;
    pub const EQ: u8 = 15;    pub const NE: u8 = 16;    pub const LT: u8 = 17;
    pub const LE: u8 = 18;    pub const GT: u8 = 19;    pub const GE: u8 = 20;
    pub const NOT: u8 = 21;   pub const GETL: u8 = 22;  pub const SETL: u8 = 23;
    pub const GETG: u8 = 24;  pub const SETG: u8 = 25;  pub const JMP: u8 = 26;
    pub const JMPF: u8 = 27;  pub const JMPT: u8 = 28;  pub const CALL: u8 = 29;
    pub const RET: u8 = 30;   pub const NEWTABLE: u8 = 31;
    pub const GETIDX: u8 = 32; pub const SETIDX: u8 = 33; pub const LEN: u8 = 34;
    pub const SYSCALL: u8 = 35;
}

#[derive(Debug, Clone, PartialEq)]
pub enum Const {
    Num(i32),
    Str(String),
}

pub struct FuncOut {
    pub offset: u32,
    pub nargs: u8,
    pub nlocals: u8,
}

pub struct Output {
    pub code: Vec<u8>,
    pub consts: Vec<Const>,
    pub funcs: Vec<FuncOut>,
    pub fn_init: i16,
    pub fn_update: i16,
    pub fn_draw: i16,
}

pub struct Emitter {
    code: Vec<u8>,
    consts: Vec<Const>,
    globals: HashMap<String, u16>,
    fn_ids: HashMap<String, (u16, u8)>, // name -> (index, nargs)
    // per-function state
    scopes: Vec<Vec<(String, u8)>>,
    next_slot: u8,
    max_slot: u8,
    breaks: Vec<Vec<usize>>, // patch sites per enclosing loop
}

impl Emitter {
    pub fn new() -> Self {
        Emitter {
            code: Vec::new(),
            consts: Vec::new(),
            globals: HashMap::new(),
            fn_ids: HashMap::new(),
            scopes: Vec::new(),
            next_slot: 0,
            max_slot: 0,
            breaks: Vec::new(),
        }
    }

    fn emit(&mut self, b: u8) {
        self.code.push(b);
    }

    fn emit16(&mut self, v: u16) {
        self.code.push((v & 0xff) as u8);
        self.code.push((v >> 8) as u8);
    }

    /// emit a jump with a placeholder offset; returns the patch site
    fn jump(&mut self, opcode: u8) -> usize {
        self.emit(opcode);
        let site = self.code.len();
        self.emit16(0);
        site
    }

    /// point the jump at `site` to the current end of code
    fn patch(&mut self, site: usize) {
        let off = self.code.len() as i32 - (site as i32 + 2);
        self.code[site] = (off & 0xff) as u8;
        self.code[site + 1] = ((off >> 8) & 0xff) as u8;
    }

    fn konst(&mut self, c: Const) -> u16 {
        if let Some(i) = self.consts.iter().position(|x| *x == c) {
            return i as u16;
        }
        self.consts.push(c);
        (self.consts.len() - 1) as u16
    }

    fn lookup_local(&self, name: &str) -> Option<u8> {
        for scope in self.scopes.iter().rev() {
            for (n, slot) in scope.iter().rev() {
                if n == name {
                    return Some(*slot);
                }
            }
        }
        None
    }

    fn global(&mut self, name: &str, span: Span) -> Result<u16> {
        if let Some(&g) = self.globals.get(name) {
            return Ok(g);
        }
        let g = self.globals.len() as u16;
        if g >= 1024 {
            return Err(Error::new(span, "too many globals (max 1024)"));
        }
        self.globals.insert(name.to_string(), g);
        Ok(g)
    }

    fn expr(&mut self, e: &Expr) -> Result<()> {
        match &e.kind {
            ExprKind::Num(n) => {
                if n & 0xffff == 0 && (-32768..=32767).contains(&(n >> 16)) {
                    self.emit(op::PUSHI);
                    self.emit16((n >> 16) as u16);
                } else {
                    let k = self.konst(Const::Num(*n));
                    self.emit(op::PUSHK);
                    self.emit16(k);
                }
            }
            ExprKind::Str(s) => {
                let k = self.konst(Const::Str(s.clone()));
                self.emit(op::PUSHK);
                self.emit16(k);
            }
            ExprKind::Bool(b) => self.emit(if *b { op::TRUE } else { op::FALSE }),
            ExprKind::Nil => self.emit(op::NIL),
            ExprKind::Name(name) => {
                if let Some(slot) = self.lookup_local(name) {
                    self.emit(op::GETL);
                    self.emit(slot);
                } else {
                    let g = self.global(name, e.span)?;
                    self.emit(op::GETG);
                    self.emit16(g);
                }
            }
            ExprKind::Unary(op_, inner) => {
                self.expr(inner)?;
                self.emit(match op_ { UnOp::Neg => op::NEG, UnOp::Not => op::NOT });
            }
            ExprKind::Binary(BinOp::And, a, b) => {
                self.expr(a)?;
                self.emit(op::DUP);
                let site = self.jump(op::JMPF);
                self.emit(op::POP);
                self.expr(b)?;
                self.patch(site);
            }
            ExprKind::Binary(BinOp::Or, a, b) => {
                self.expr(a)?;
                self.emit(op::DUP);
                let site = self.jump(op::JMPT);
                self.emit(op::POP);
                self.expr(b)?;
                self.patch(site);
            }
            ExprKind::Binary(op_, a, b) => {
                self.expr(a)?;
                self.expr(b)?;
                self.emit(match op_ {
                    BinOp::Add => op::ADD, BinOp::Sub => op::SUB, BinOp::Mul => op::MUL,
                    BinOp::Div => op::DIV, BinOp::Mod => op::MOD, BinOp::Eq => op::EQ,
                    BinOp::Ne => op::NE, BinOp::Lt => op::LT, BinOp::Le => op::LE,
                    BinOp::Gt => op::GT, BinOp::Ge => op::GE,
                    BinOp::And | BinOp::Or => unreachable!(),
                });
            }
            ExprKind::Index(t, k) => {
                self.expr(t)?;
                self.expr(k)?;
                self.emit(op::GETIDX);
            }
            ExprKind::Table(items) => {
                self.emit(op::NEWTABLE);
                for (i, item) in items.iter().enumerate() {
                    self.emit(op::DUP);
                    self.emit(op::PUSHI);
                    self.emit16(i as u16);
                    self.expr(item)?;
                    self.emit(op::SETIDX);
                }
            }
            ExprKind::Call(name, args) => self.call(name, args, e.span)?,
        }
        Ok(())
    }

    fn call(&mut self, name: &str, args: &[Expr], span: Span) -> Result<()> {
        // len() is an opcode, not a syscall
        if name == "len" {
            if args.len() != 1 {
                return Err(Error::new(span, "len() takes exactly 1 argument"));
            }
            self.expr(&args[0])?;
            self.emit(op::LEN);
            return Ok(());
        }
        if let Some(sys) = syscalls::lookup(name) {
            if args.len() < sys.min_args as usize || args.len() > sys.max_args as usize {
                return Err(Error::new(span, format!(
                    "{name}() takes {}..{} arguments, got {}",
                    sys.min_args, sys.max_args, args.len())));
            }
            for a in args {
                self.expr(a)?;
            }
            self.emit(op::SYSCALL);
            self.emit(sys.id);
            self.emit(args.len() as u8);
            return Ok(());
        }
        if let Some(&(idx, nargs)) = self.fn_ids.get(name) {
            if args.len() != nargs as usize {
                return Err(Error::new(span, format!(
                    "{name}() takes {nargs} arguments, got {}", args.len())));
            }
            for a in args {
                self.expr(a)?;
            }
            self.emit(op::CALL);
            self.emit16(idx);
            self.emit(nargs);
            return Ok(());
        }
        Err(Error::new(span, format!("unknown function '{name}'")))
    }
}

impl Emitter {
    fn stmt(&mut self, s: &Stmt) -> Result<()> {
        match s {
            Stmt::Let(name, e, span) => {
                self.expr(e)?;
                if self.next_slot == u8::MAX {
                    return Err(Error::new(*span, "too many locals (max 255)"));
                }
                let slot = self.next_slot;
                self.next_slot += 1;
                self.max_slot = self.max_slot.max(self.next_slot);
                self.scopes.last_mut().unwrap().push((name.clone(), slot));
                self.emit(op::SETL);
                self.emit(slot);
            }
            Stmt::Assign(lhs, rhs) => match &lhs.kind {
                ExprKind::Name(name) => {
                    self.expr(rhs)?;
                    if let Some(slot) = self.lookup_local(name) {
                        self.emit(op::SETL);
                        self.emit(slot);
                    } else {
                        let g = self.global(name, lhs.span)?;
                        self.emit(op::SETG);
                        self.emit16(g);
                    }
                }
                ExprKind::Index(t, k) => {
                    self.expr(t)?;
                    self.expr(k)?;
                    self.expr(rhs)?;
                    self.emit(op::SETIDX);
                }
                _ => unreachable!("parser rejects other assign targets"),
            },
            Stmt::If(arms, els) => {
                let mut end_sites = Vec::new();
                for (i, (cond, body)) in arms.iter().enumerate() {
                    self.expr(cond)?;
                    let skip = self.jump(op::JMPF);
                    self.block(body)?;
                    let last_arm = i == arms.len() - 1 && els.is_none();
                    if !last_arm {
                        end_sites.push(self.jump(op::JMP));
                    }
                    self.patch(skip);
                }
                if let Some(body) = els {
                    self.block(body)?;
                }
                for site in end_sites {
                    self.patch(site);
                }
            }
            Stmt::While(cond, body) => {
                let top = self.code.len();
                self.expr(cond)?;
                let exit = self.jump(op::JMPF);
                self.breaks.push(Vec::new());
                self.block(body)?;
                // backward jump to the loop head
                let site = self.jump(op::JMP);
                let off = top as i32 - (site as i32 + 2);
                self.code[site] = (off & 0xff) as u8;
                self.code[site + 1] = ((off >> 8) & 0xff) as u8;
                self.patch(exit);
                for b in self.breaks.pop().unwrap() {
                    self.patch(b);
                }
            }
            Stmt::Break(span) => {
                if self.breaks.is_empty() {
                    return Err(Error::new(*span, "break outside a loop"));
                }
                let site = self.jump(op::JMP);
                self.breaks.last_mut().unwrap().push(site);
            }
            Stmt::Return(e, _) => {
                match e {
                    Some(e) => self.expr(e)?,
                    None => self.emit(op::NIL),
                }
                self.emit(op::RET);
            }
            Stmt::Block(body) => self.block(body)?,
            Stmt::Expr(e) => {
                self.expr(e)?;
                self.emit(op::POP); // every expression leaves one value
            }
        }
        Ok(())
    }

    /// a lexical scope: locals declared inside free their slots on exit
    fn block(&mut self, body: &[Stmt]) -> Result<()> {
        self.scopes.push(Vec::new());
        for s in body {
            self.stmt(s)?;
        }
        let dropped = self.scopes.pop().unwrap();
        self.next_slot -= dropped.len() as u8;
        Ok(())
    }

    fn function(&mut self, f: &FnDecl) -> Result<FuncOut> {
        let offset = self.code.len() as u32;
        self.scopes.clear();
        self.scopes.push(f.params.iter().enumerate()
            .map(|(i, p)| (p.clone(), i as u8)).collect());
        self.next_slot = f.params.len() as u8;
        self.max_slot = self.next_slot;
        self.block(&f.body)?;
        self.emit(op::NIL); // falling off the end returns nil
        self.emit(op::RET);
        Ok(FuncOut { offset, nargs: f.params.len() as u8, nlocals: self.max_slot })
    }

    pub fn program(mut self, prog: &Program) -> Result<Output> {
        // collect signatures first so call order never matters
        for (i, f) in prog.fns.iter().enumerate() {
            if self.fn_ids.contains_key(&f.name) {
                return Err(Error::new(f.span, format!("function '{}' defined twice", f.name)));
            }
            if syscalls::lookup(&f.name).is_some() || f.name == "len" {
                return Err(Error::new(f.span,
                    format!("'{}' is a built-in and cannot be redefined", f.name)));
            }
            self.fn_ids.insert(f.name.clone(), (i as u16, f.params.len() as u8));
        }
        let mut funcs = Vec::new();
        for f in prog.fns.iter() {
            funcs.push(self.function(f)?);
        }
        let entry = |name: &str, want_args: u8| -> Result<i16> {
            match prog.fns.iter().position(|f| f.name == name) {
                Some(i) if prog.fns[i].params.len() as u8 == want_args => Ok(i as i16),
                Some(i) => Err(Error::new(prog.fns[i].span,
                    format!("{name}() must take no arguments"))),
                None => Ok(-1),
            }
        };
        Ok(Output {
            code: self.code,
            consts: self.consts,
            funcs,
            fn_init: entry("init", 0)?,
            fn_update: entry("update", 0)?,
            fn_draw: entry("draw", 0)?,
        })
    }
}
