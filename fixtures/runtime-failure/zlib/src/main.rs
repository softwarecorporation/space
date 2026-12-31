use miniz_oxide::{deflate::compress_to_vec_zlib, inflate::decompress_to_vec_zlib};
use std::io::{self, Write};

fn main() -> io::Result<()> {
    let original = b"Space!".repeat(6);
    let stream = compress_to_vec_zlib(&original, 6);
    assert_eq!(decompress_to_vec_zlib(&stream).unwrap(), original);
    assert!(stream.ends_with(&adler2::adler32_slice(&original).to_be_bytes()));
    io::stdout().write_all(&stream)
}
