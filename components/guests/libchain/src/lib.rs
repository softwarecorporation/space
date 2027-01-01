#![no_std]

/// Decode Base64 text that encodes one 32-bit integer: four bytes in big-endian
/// order, written as eight characters ending in `==`. The wrapper calls the
/// decoder crate for each half. `u32::MAX` reports text of any other shape,
/// so that value cannot be told apart from an error.
// Keep the wrapper a function of its own, so that the call to the decoder
// crate starts here and can be found in the library the compiler builds.
#[inline(never)]
pub fn decode_u32(text: &[u8]) -> u32 {
    if text.len() != 8 {
        return u32::MAX;
    }
    let first = quantum::decode(&text[..4]);
    let second = quantum::decode(&text[4..]);
    let [first_len, a, b, c] = first.to_be_bytes();
    let [second_len, d, _, _] = second.to_be_bytes();
    if first == u32::MAX || second == u32::MAX || first_len != 3 || second_len != 1 {
        return u32::MAX;
    }
    u32::from_be_bytes([a, b, c, d])
}
