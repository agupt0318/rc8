//! .rc8c binary writer. Byte-for-byte the format vm/cart.c reads.

use crate::emit::{Const, Output};

const TAG_NUM: u8 = 2;
const TAG_STR: u8 = 3;

fn w16(out: &mut Vec<u8>, v: u16) {
    out.extend_from_slice(&v.to_le_bytes());
}

fn w32(out: &mut Vec<u8>, v: u32) {
    out.extend_from_slice(&v.to_le_bytes());
}

pub fn write(o: &Output, fps: u8, vram: &[u8]) -> Vec<u8> {
    let mut out = Vec::new();
    out.extend_from_slice(b"RC8C");
    out.push(1); // version
    out.push(fps);

    w16(&mut out, o.consts.len() as u16);
    for c in &o.consts {
        match c {
            Const::Num(n) => {
                out.push(TAG_NUM);
                w32(&mut out, *n as u32);
            }
            Const::Str(s) => {
                out.push(TAG_STR);
                w16(&mut out, s.len() as u16);
                out.extend_from_slice(s.as_bytes());
            }
        }
    }

    w16(&mut out, o.funcs.len() as u16);
    for f in &o.funcs {
        w32(&mut out, f.offset);
        out.push(f.nargs);
        out.push(f.nlocals);
    }
    w16(&mut out, o.fn_init as u16);
    w16(&mut out, o.fn_update as u16);
    w16(&mut out, o.fn_draw as u16);

    w32(&mut out, o.code.len() as u32);
    out.extend_from_slice(&o.code);

    // trim trailing zeros; an all-zero image writes nothing
    let vlen = vram.iter().rposition(|&b| b != 0).map_or(0, |i| i + 1);
    w32(&mut out, vlen as u32);
    out.extend_from_slice(&vram[..vlen]);
    out
}
