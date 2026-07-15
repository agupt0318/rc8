//! rcc: the RC-8 cartridge compiler. Compiles .rc8 source carts
//! (rc-lang code plus optional sprite/map/flag sections) to .rc8c
//! bytecode cartridges for the RVM.

mod diag;
mod lex;
mod ast;
mod parse;
mod emit;
mod syscalls;
mod cart;
mod srccart;

use std::process::ExitCode;

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().collect();
    let (input, output) = match args.as_slice() {
        [_, i, flag, o] if flag == "-o" => (i.clone(), o.clone()),
        [_, i] => (i.clone(), i.replace(".rc8", "") + ".rc8c"),
        _ => {
            eprintln!("usage: rcc <cart.rc8> [-o <cart.rc8c>]");
            return ExitCode::from(2);
        }
    };

    let src = match std::fs::read_to_string(&input) {
        Ok(s) => s,
        Err(e) => {
            eprintln!("rcc: cannot read {input}: {e}");
            return ExitCode::FAILURE;
        }
    };

    match compile(&src) {
        Ok(bytes) => {
            if let Err(e) = std::fs::write(&output, bytes) {
                eprintln!("rcc: cannot write {output}: {e}");
                return ExitCode::FAILURE;
            }
            ExitCode::SUCCESS
        }
        Err(err) => {
            eprintln!("{}", err.render(&input, &src));
            ExitCode::FAILURE
        }
    }
}

fn compile(src: &str) -> diag::Result<Vec<u8>> {
    let cart = srccart::parse(src)?;
    // sections shift the code; report errors in whole-file coordinates
    let adjust = |mut e: diag::Error| {
        e.span.start += cart.code_offset;
        e.span.end += cart.code_offset;
        e
    };
    let toks = lex::lex(&cart.code).map_err(adjust)?;
    let prog = parse::Parser::new(toks).program().map_err(adjust)?;
    let out = emit::Emitter::new().program(&prog).map_err(adjust)?;
    Ok(cart::write(&out, cart.fps, &cart.vram))
}
