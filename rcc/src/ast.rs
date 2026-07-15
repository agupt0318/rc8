//! AST. Every node keeps its span so the emitter can point errors
//! (unknown name, wrong arity) at real source locations.

use crate::diag::Span;

#[derive(Debug, Clone, Copy, PartialEq)]
pub enum BinOp { Add, Sub, Mul, Div, Mod, Eq, Ne, Lt, Le, Gt, Ge, And, Or }

#[derive(Debug, Clone, Copy, PartialEq)]
pub enum UnOp { Neg, Not }

#[derive(Debug)]
pub struct Expr {
    pub kind: ExprKind,
    pub span: Span,
}

#[derive(Debug)]
pub enum ExprKind {
    Num(i32), // 16.16
    Str(String),
    Bool(bool),
    Nil,
    Name(String),
    Unary(UnOp, Box<Expr>),
    Binary(BinOp, Box<Expr>, Box<Expr>),
    Call(String, Vec<Expr>), // direct calls only in v1
    Index(Box<Expr>, Box<Expr>), // t[k]; t.x sugars to Index(t, "x")
    Table(Vec<Expr>), // {a, b, c}: array-part literal
}

#[derive(Debug)]
pub enum Stmt {
    Let(String, Expr, Span),
    Assign(Expr, Expr), // lhs is Name or Index
    If(Vec<(Expr, Vec<Stmt>)>, Option<Vec<Stmt>>),
    While(Expr, Vec<Stmt>),
    Return(Option<Expr>, Span),
    Break(Span),
    Block(Vec<Stmt>),
    Expr(Expr),
}

#[derive(Debug)]
pub struct FnDecl {
    pub name: String,
    pub params: Vec<String>,
    pub body: Vec<Stmt>,
    pub span: Span,
}

#[derive(Debug)]
pub struct Program {
    pub fns: Vec<FnDecl>,
}
