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

fn compile(_src: &str) -> diag::Result<Vec<u8>> {
    // pipeline lands over the next commits: lex -> parse -> emit -> pack
    Err(diag::Error::new(diag::Span::new(0, 0), "compiler not wired up yet"))
}
