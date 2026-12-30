#![no_std]

use base64::{engine::general_purpose::STANDARD, Engine};

// One quantum fits a u32: length followed by three zero-padded bytes.
pub fn decode(input: &[u8]) -> u32 {
    let mut bytes = [0; 3];
    match STANDARD.decode_slice(input, &mut bytes) {
        Ok(n) => bytes
            .into_iter()
            .fold(n as u32, |word, byte| (word << 8) | u32::from(byte)),
        Err(_) => u32::MAX,
    }
}
