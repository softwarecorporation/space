//! Host reference for the Rust calculator guest: the guest's calculator crate,
//! built for the host and given the same inputs.

use calculator::{evaluate, DIVIDE_BY_ZERO, OUT_OF_RANGE, SYNTAX_ERROR};

// The inputs of the lab's calculator scenario, in the guest's order.
const INPUTS: [&str; 3] = ["2+3*4", "(18-6)/4", "7/0"];

fn report(input: &str) -> String {
    match evaluate(input.as_bytes()) {
        SYNTAX_ERROR => "calc: syntax error".to_owned(),
        DIVIDE_BY_ZERO => "calc: divide by zero".to_owned(),
        OUT_OF_RANGE => "calc: out of range".to_owned(),
        value => format!("calc: {input} = {value} (0x{value:016x})"),
    }
}

fn main() {
    for input in INPUTS {
        println!("{}", report(input));
    }
}
