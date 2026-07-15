//! Hand-written lexer. Numbers become 16.16 fixed-point at lex time.

use crate::diag::{Error, Result, Span};

#[derive(Debug, Clone, PartialEq)]
pub enum Tok {
    // literals and names
    Num(i32), // 16.16
    Str(String),
    Ident(String),
    // keywords
    Fn, Let, If, Else, While, For, Return, Break, True, False, Nil,
    // punctuation
    LParen, RParen, LBrace, RBrace, LBracket, RBracket,
    Comma, Semi, Dot,
    // operators
    Assign, Plus, Minus, Star, Slash, Percent,
    Eq, Ne, Lt, Le, Gt, Ge, AndAnd, OrOr, Bang,
    Eof,
}

#[derive(Debug, Clone)]
pub struct Token {
    pub tok: Tok,
    pub span: Span,
}

pub fn lex(src: &str) -> Result<Vec<Token>> {
    let b = src.as_bytes();
    let mut out = Vec::new();
    let mut i = 0;
    while i < b.len() {
        let start = i;
        let c = b[i];
        match c {
            b' ' | b'\t' | b'\r' | b'\n' => { i += 1; continue; }
            b'/' if i + 1 < b.len() && b[i + 1] == b'/' => {
                while i < b.len() && b[i] != b'\n' { i += 1; }
                continue;
            }
            b'0'..=b'9' => {
                while i < b.len() && (b[i].is_ascii_digit() || b[i] == b'.') { i += 1; }
                let text = &src[start..i];
                let val: f64 = text.parse().map_err(|_| {
                    Error::new(Span::new(start, i), format!("bad number literal '{text}'"))
                })?;
                if !(-32768.0..32768.0).contains(&val) {
                    return Err(Error::new(Span::new(start, i),
                        "number out of the 16.16 range (-32768..32768)"));
                }
                out.push(Token { tok: Tok::Num((val * 65536.0) as i32), span: Span::new(start, i) });
                continue;
            }
            b'a'..=b'z' | b'A'..=b'Z' | b'_' => {
                while i < b.len() && (b[i].is_ascii_alphanumeric() || b[i] == b'_') { i += 1; }
                let word = &src[start..i];
                let tok = match word {
                    "fn" => Tok::Fn, "let" => Tok::Let, "if" => Tok::If,
                    "else" => Tok::Else, "while" => Tok::While, "for" => Tok::For,
                    "return" => Tok::Return, "break" => Tok::Break,
                    "true" => Tok::True, "false" => Tok::False, "nil" => Tok::Nil,
                    _ => Tok::Ident(word.to_string()),
                };
                out.push(Token { tok, span: Span::new(start, i) });
                continue;
            }
            b'"' => {
                i += 1;
                let mut s = String::new();
                while i < b.len() && b[i] != b'"' {
                    if b[i] == b'\n' {
                        return Err(Error::new(Span::new(start, i), "unterminated string"));
                    }
                    s.push(b[i] as char);
                    i += 1;
                }
                if i >= b.len() {
                    return Err(Error::new(Span::new(start, i), "unterminated string"));
                }
                i += 1;
                out.push(Token { tok: Tok::Str(s), span: Span::new(start, i) });
                continue;
            }
            _ => {}
        }
        let two = if i + 1 < b.len() { &src[i..i + 2] } else { "" };
        let (tok, len) = match two {
            "==" => (Tok::Eq, 2), "!=" => (Tok::Ne, 2), "<=" => (Tok::Le, 2),
            ">=" => (Tok::Ge, 2), "&&" => (Tok::AndAnd, 2), "||" => (Tok::OrOr, 2),
            _ => match c {
                b'(' => (Tok::LParen, 1), b')' => (Tok::RParen, 1),
                b'{' => (Tok::LBrace, 1), b'}' => (Tok::RBrace, 1),
                b'[' => (Tok::LBracket, 1), b']' => (Tok::RBracket, 1),
                b',' => (Tok::Comma, 1), b';' => (Tok::Semi, 1), b'.' => (Tok::Dot, 1),
                b'=' => (Tok::Assign, 1), b'+' => (Tok::Plus, 1), b'-' => (Tok::Minus, 1),
                b'*' => (Tok::Star, 1), b'/' => (Tok::Slash, 1), b'%' => (Tok::Percent, 1),
                b'<' => (Tok::Lt, 1), b'>' => (Tok::Gt, 1), b'!' => (Tok::Bang, 1),
                _ => return Err(Error::new(Span::new(start, start + 1),
                        format!("unexpected character '{}'", c as char))),
            },
        };
        i += len;
        out.push(Token { tok, span: Span::new(start, i) });
    }
    out.push(Token { tok: Tok::Eof, span: Span::new(b.len(), b.len()) });
    Ok(out)
}
