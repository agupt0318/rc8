//! Source spans and caret-underlined diagnostics.

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Span {
    pub start: usize, // byte offsets into the source
    pub end: usize,
}

impl Span {
    pub fn new(start: usize, end: usize) -> Self {
        Span { start, end }
    }
    pub fn to(self, other: Span) -> Span {
        Span { start: self.start, end: other.end }
    }
}

pub struct Error {
    pub span: Span,
    pub msg: String,
}

impl Error {
    pub fn new(span: Span, msg: impl Into<String>) -> Self {
        Error { span, msg: msg.into() }
    }

    /// Render as `path:line:col: message` plus the source line with a
    /// caret underline covering the span.
    pub fn render(&self, path: &str, src: &str) -> String {
        let start = self.span.start.min(src.len());
        let line_no = src[..start].matches('\n').count() + 1;
        let line_start = src[..start].rfind('\n').map_or(0, |i| i + 1);
        let line_end = src[start..].find('\n').map_or(src.len(), |i| start + i);
        let line = &src[line_start..line_end];
        let col = start - line_start + 1;
        let width = (self.span.end.min(line_end) - start).max(1);
        format!(
            "{path}:{line_no}:{col}: error: {msg}\n  {line}\n  {pad}{carets}",
            msg = self.msg,
            pad = " ".repeat(col - 1),
            carets = "^".repeat(width),
        )
    }
}

pub type Result<T> = std::result::Result<T, Error>;
