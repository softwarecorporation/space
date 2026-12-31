#![no_std]

use miniz_oxide::inflate::{decompress_slice_iter_to_slice, TINFLStatus};

pub fn decode(input: &[u8]) -> u32 {
    let expected = b"Space!Space!Space!Space!Space!Space!";
    let mut output = [0; 36];
    match decompress_slice_iter_to_slice(&mut output, core::iter::once(input), false, false) {
        Ok(n) if n == expected.len() && &output == expected => n as u32,
        Err(TINFLStatus::Failed) => 0,
        _ => u32::MAX,
    }
}
