//! Recursive-descent parser, precedence climbing for expressions.

use crate::ast::*;
use crate::diag::{Error, Result, Span};
use crate::lex::{Tok, Token};

pub struct Parser {
    toks: Vec<Token>,
    pos: usize,
}

impl Parser {
    pub fn new(toks: Vec<Token>) -> Self {
        Parser { toks, pos: 0 }
    }

    fn peek(&self) -> &Tok {
        &self.toks[self.pos].tok
    }

    fn span(&self) -> Span {
        self.toks[self.pos].span
    }

    fn prev_span(&self) -> Span {
        self.toks[self.pos.saturating_sub(1)].span
    }

    fn advance(&mut self) -> Tok {
        let t = self.toks[self.pos].tok.clone();
        if self.pos + 1 < self.toks.len() {
            self.pos += 1;
        }
        t
    }

    fn eat(&mut self, t: &Tok) -> bool {
        if self.peek() == t {
            self.advance();
            true
        } else {
            false
        }
    }

    fn expect(&mut self, t: &Tok, what: &str) -> Result<()> {
        if self.eat(t) {
            Ok(())
        } else {
            Err(Error::new(self.span(), format!("expected {what}")))
        }
    }

    fn ident(&mut self, what: &str) -> Result<String> {
        match self.peek().clone() {
            Tok::Ident(name) => {
                self.advance();
                Ok(name)
            }
            _ => Err(Error::new(self.span(), format!("expected {what}"))),
        }
    }

    // --- expressions ---

    pub fn expr(&mut self) -> Result<Expr> {
        self.binary(0)
    }

    /// precedence climbing; levels from loosest (||) to tightest (* / %)
    fn binary(&mut self, min_lvl: u8) -> Result<Expr> {
        let mut lhs = self.unary()?;
        loop {
            let (op, lvl) = match self.peek() {
                Tok::OrOr => (BinOp::Or, 1),
                Tok::AndAnd => (BinOp::And, 2),
                Tok::Eq => (BinOp::Eq, 3), Tok::Ne => (BinOp::Ne, 3),
                Tok::Lt => (BinOp::Lt, 4), Tok::Le => (BinOp::Le, 4),
                Tok::Gt => (BinOp::Gt, 4), Tok::Ge => (BinOp::Ge, 4),
                Tok::Plus => (BinOp::Add, 5), Tok::Minus => (BinOp::Sub, 5),
                Tok::Star => (BinOp::Mul, 6), Tok::Slash => (BinOp::Div, 6),
                Tok::Percent => (BinOp::Mod, 6),
                _ => break,
            };
            if lvl < min_lvl {
                break;
            }
            self.advance();
            let rhs = self.binary(lvl + 1)?;
            let span = lhs.span.to(rhs.span);
            lhs = Expr { kind: ExprKind::Binary(op, Box::new(lhs), Box::new(rhs)), span };
        }
        Ok(lhs)
    }

    fn unary(&mut self) -> Result<Expr> {
        let span = self.span();
        let op = match self.peek() {
            Tok::Minus => Some(UnOp::Neg),
            Tok::Bang => Some(UnOp::Not),
            _ => None,
        };
        if let Some(op) = op {
            self.advance();
            let e = self.unary()?;
            let span = span.to(e.span);
            return Ok(Expr { kind: ExprKind::Unary(op, Box::new(e)), span });
        }
        self.postfix()
    }

    /// indexing and field access chain off a primary
    fn postfix(&mut self) -> Result<Expr> {
        let mut e = self.primary()?;
        loop {
            if self.eat(&Tok::LBracket) {
                let idx = self.expr()?;
                self.expect(&Tok::RBracket, "']'")?;
                let span = e.span.to(self.prev_span());
                e = Expr { kind: ExprKind::Index(Box::new(e), Box::new(idx)), span };
            } else if self.eat(&Tok::Dot) {
                let fspan = self.span();
                let field = self.ident("field name after '.'")?;
                let key = Expr { kind: ExprKind::Str(field), span: fspan };
                let span = e.span.to(fspan);
                e = Expr { kind: ExprKind::Index(Box::new(e), Box::new(key)), span };
            } else {
                break;
            }
        }
        Ok(e)
    }

    fn primary(&mut self) -> Result<Expr> {
        let span = self.span();
        match self.advance() {
            Tok::Num(n) => Ok(Expr { kind: ExprKind::Num(n), span }),
            Tok::Str(s) => Ok(Expr { kind: ExprKind::Str(s), span }),
            Tok::True => Ok(Expr { kind: ExprKind::Bool(true), span }),
            Tok::False => Ok(Expr { kind: ExprKind::Bool(false), span }),
            Tok::Nil => Ok(Expr { kind: ExprKind::Nil, span }),
            Tok::LParen => {
                let e = self.expr()?;
                self.expect(&Tok::RParen, "')'")?;
                Ok(e)
            }
            Tok::LBrace => {
                let mut items = Vec::new();
                if !self.eat(&Tok::RBrace) {
                    loop {
                        items.push(self.expr()?);
                        if !self.eat(&Tok::Comma) {
                            break;
                        }
                    }
                    self.expect(&Tok::RBrace, "'}' to close table literal")?;
                }
                Ok(Expr { kind: ExprKind::Table(items), span: span.to(self.prev_span()) })
            }
            Tok::Ident(name) => {
                if self.eat(&Tok::LParen) {
                    let mut args = Vec::new();
                    if !self.eat(&Tok::RParen) {
                        loop {
                            args.push(self.expr()?);
                            if !self.eat(&Tok::Comma) {
                                break;
                            }
                        }
                        self.expect(&Tok::RParen, "')' to close argument list")?;
                    }
                    Ok(Expr { kind: ExprKind::Call(name, args), span: span.to(self.prev_span()) })
                } else {
                    Ok(Expr { kind: ExprKind::Name(name), span })
                }
            }
            t => Err(Error::new(span, format!("expected an expression, found {t:?}"))),
        }
    }
}
