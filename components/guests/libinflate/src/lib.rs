#![no_std]

use miniz_oxide::inflate::{decompress_slice_iter_to_slice, TINFLStatus};

// The SCI binding borrows immutable bytes and returns one u32. Reinflate the
// small message for each word so the shared RX provider never stores state.
pub fn word(request: &[u8]) -> u32 {
    let Some((&selector, stream)) = request.split_last() else {
        return u32::MAX;
    };
    let mut text = [0; 36];
    match decompress_slice_iter_to_slice(&mut text, core::iter::once(stream), true, false) {
        Ok(36) => match selector {
            0 => adler2::adler32_slice(&text),
            1..=9 => u32::from_le_bytes(text.as_chunks::<4>().0[usize::from(selector - 1)]),
            _ => u32::MAX,
        },
        Err(TINFLStatus::Adler32Mismatch) => 0,
        _ => u32::MAX,
    }
}
