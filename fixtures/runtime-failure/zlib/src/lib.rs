#![no_std]

#[cfg(test)]
extern crate std;

use miniz_oxide::inflate::core::{
    decompress, inflate_flags::TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF, DecompressorOxide,
};
use miniz_oxide::inflate::TINFLStatus;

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
    // The inflater stops at the final block and leaves later bytes unread, so
    // a complete stream of the right length may still hide bytes before the trailer.
    let mut decompressor = DecompressorOxide::new();
    let (status, consumed, written) = decompress(
        &mut decompressor,
        deflate,
        &mut output,
        0,
        TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF,
    );
    if status != TINFLStatus::Done
        || consumed != deflate.len()
        || written != original.len()
        || &output != original
    {
        return u32::MAX;
    }
    let checksum = adler2::adler32_slice(&output);
    if checksum.to_be_bytes() != trailer {
        return 0;
    }
    checksum
}

#[cfg(test)]
mod tests {
    use super::verify;

    // The host oracle's stream for six copies of `Space!`.
    const STREAM: [u8; 17] = [
        0x78, 0x9c, 0x0b, 0x2e, 0x48, 0x4c, 0x4e, 0x55, 0x0c, 0xc6, 0x4b, 0x02, 0x00, 0xe7, 0x12,
        0x0c, 0x4f,
    ];

    fn with_bytes_before_trailer(stream: &[u8], extra: &[u8]) -> std::vec::Vec<u8> {
        let (data, trailer) = stream.split_at(stream.len() - 4);
        let mut padded = std::vec::Vec::from(data);
        padded.extend_from_slice(extra);
        padded.extend_from_slice(trailer);
        padded
    }

    #[test]
    fn accepts_the_unmodified_stream() {
        assert_eq!(verify(&STREAM), 3_876_719_695);
    }

    #[test]
    fn rejects_bytes_between_the_final_block_and_the_trailer() {
        for extra in [&b"\0"[..], b"\0\0\0\0", b"\0\0\xff\xff"] {
            let padded = with_bytes_before_trailer(&STREAM, extra);
            assert_eq!(
                verify(&padded),
                u32::MAX,
                "accepted {extra:?} before the trailer"
            );
        }
    }
}
