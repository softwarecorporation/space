//! Host reference for the crate chain guest: the same wrapper crate, built
//! for the host with the decoder crate it calls, and the same texts.

const INPUTS: [&str; 10] = [
    "", "AAAAKg==", "AAAQLw==", "/8AAAA==", "AP//AA==", "U3BhAA==", "AAAAKg=", "U!BhAA==",
    "AAAAKh==", "AAAAAAAA",
];

fn report(text: &str) -> String {
    let value = chain::decode_u32(text.as_bytes());
    if value == u32::MAX {
        format!("chain: {text} -> not a 32-bit word")
    } else {
        format!("chain: {text} -> {value}")
    }
}

fn main() {
    for text in INPUTS {
        println!("{}", report(text));
    }
}
