#![no_std]

use miniz_oxide::inflate::decompress_slice_iter_to_slice;

// For this fixed message, reserve zero for a bad trailer and MAX for all other errors.
pub fn verify(stream: &[u8]) -> u32 {
    if stream.len() < 7 {
        return u32::MAX;
    }
    let (cmf, flg) = (stream[0], stream[1]);
    if cmf & 15 != 8 || cmf >> 4 > 7 || flg & 32 != 0 || u16::from_be_bytes([cmf, flg]) % 31 != 0 {
        return u32::MAX;
    }
    let (deflate, trailer) = stream[2..].split_at(stream.len() - 6);
    let original = b"Space!Space!Space!Space!Space!Space!";
    let mut output = [0; 36];
    let size = decompress_slice_iter_to_slice(&mut output, core::iter::once(deflate), false, false);
    if size != Ok(original.len()) || &output != original {
        return u32::MAX;
    }
    let checksum = adler2::adler32_slice(&output);
    if checksum.to_be_bytes() != trailer {
        return 0;
    }
    checksum
}
