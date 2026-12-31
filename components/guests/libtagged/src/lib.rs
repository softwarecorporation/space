#![no_std]

// Accept one tagged quantum. An invalid tag must never reach the decoder.
pub fn offset(text: &[u8]) -> u32 {
    match text {
        [b'b', b'6', b'4', b':', _, _, _, _] => 4,
        _ => u32::MAX,
    }
}
