use base64::{engine::general_purpose::STANDARD, Engine};

fn main() {
    for input in ["", "Uw==", "U3A=", "U3Bh", "AP8A", "U!Bh", "Uw=", "Ux=="] {
        let mut result = [0; 4];
        match STANDARD.decode_slice(input, &mut result[1..]) {
            Ok(n) => result[0] = n as u8,
            Err(_) => result.fill(0xff),
        }
        println!("base64: {input} -> {:016x}", u32::from_be_bytes(result));
    }
}
