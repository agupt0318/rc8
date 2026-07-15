//! .rc8 source cart sections. A cart is one text file:
//!
//! ```text
//! __meta__
//! fps 60
//! __code__
//! fn init() { ... }
//! __sprites__
//! 0088...   one 128-nibble hex row of the sprite sheet per line
//! __map__
//! 0001ff... two hex digits per cell, one map row per line
//! __flags__
//! 00ff...   two hex digits per sprite flag byte
//! ```
//!
//! A file with no section markers is all code. Sections may be partial;
//! anything unspecified is zero.

use crate::diag::{Error, Result, Span};

pub struct SrcCart {
    pub code: String,
    pub code_offset: usize, // byte offset of the code in the original file
    pub fps: u8,
    pub vram: Vec<u8>, // 0x0000..0x4500 initial image
}

const SPRITES_BASE: usize = 0x0000;
const MAP_BASE: usize = 0x2000;
const FLAGS_BASE: usize = 0x4000;
const VRAM_LEN: usize = 0x4500;

pub fn parse(src: &str) -> Result<SrcCart> {
    if !src.contains("__code__") {
        return Ok(SrcCart { code: src.to_string(), code_offset: 0, fps: 30, vram: vec![0; VRAM_LEN] });
    }

    let mut cart = SrcCart {
        code: String::new(),
        code_offset: 0,
        fps: 30,
        vram: vec![0; VRAM_LEN],
    };
    let mut section = "";
    let mut row = 0usize;
    let mut offset = 0usize;

    for line in src.split_inclusive('\n') {
        let at = offset;
        offset += line.len();
        let trimmed = line.trim_end();
        if let Some(name) = trimmed.strip_prefix("__").and_then(|s| s.strip_suffix("__")) {
            section = match name {
                "meta" | "code" | "sprites" | "map" | "flags" => name,
                _ => return Err(Error::new(Span::new(at, at + trimmed.len()),
                        format!("unknown section '__{name}__'"))),
            };
            row = 0;
            if section == "code" {
                cart.code_offset = offset;
            }
            continue;
        }
        match section {
            "meta" => {
                if let Some(v) = trimmed.strip_prefix("fps ") {
                    cart.fps = v.trim().parse().map_err(|_| Error::new(
                        Span::new(at, at + trimmed.len()), "bad fps value"))?;
                    if cart.fps != 30 && cart.fps != 60 {
                        return Err(Error::new(Span::new(at, at + trimmed.len()),
                            "fps must be 30 or 60"));
                    }
                }
            }
            "code" => cart.code.push_str(line),
            "sprites" => {
                hex_nibbles(trimmed, at, &mut cart.vram, SPRITES_BASE + row * 64, 128)?;
                row += 1;
            }
            "map" => {
                hex_bytes(trimmed, at, &mut cart.vram, MAP_BASE + row * 128, 128)?;
                row += 1;
            }
            "flags" => {
                hex_bytes(trimmed, at, &mut cart.vram, FLAGS_BASE + row * 128, 128)?;
                row += 1;
            }
            _ => {} // preamble before the first section is ignored
        }
    }
    Ok(cart)
}

fn hexval(c: u8, at: usize) -> Result<u8> {
    match c {
        b'0'..=b'9' => Ok(c - b'0'),
        b'a'..=b'f' => Ok(c - b'a' + 10),
        b'A'..=b'F' => Ok(c - b'A' + 10),
        _ => Err(Error::new(Span::new(at, at + 1), "bad hex digit")),
    }
}

/// one hex digit per pixel; low nibble of each byte is the left pixel
fn hex_nibbles(line: &str, at: usize, vram: &mut [u8], base: usize, max: usize) -> Result<()> {
    if line.is_empty() { return Ok(()); }
    for (i, &c) in line.as_bytes().iter().enumerate().take(max) {
        let v = hexval(c, at + i)?;
        let byte = &mut vram[base + i / 2];
        if i % 2 == 1 { *byte |= v << 4; } else { *byte |= v; }
    }
    Ok(())
}

/// two hex digits per byte
fn hex_bytes(line: &str, at: usize, vram: &mut [u8], base: usize, max: usize) -> Result<()> {
    let b = line.as_bytes();
    for i in 0..(b.len() / 2).min(max) {
        vram[base + i] = (hexval(b[i * 2], at + i * 2)? << 4) | hexval(b[i * 2 + 1], at + i * 2 + 1)?;
    }
    Ok(())
}
