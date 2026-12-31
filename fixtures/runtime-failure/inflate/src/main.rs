use miniz_oxide::inflate::{decompress_slice_iter_to_slice, TINFLStatus};
use std::io::{self, Write};

fn main() -> io::Result<()> {
    let mut input = *b"\x0b.HLNU\x0c\xc6K\x02\x00";
    let mut output = [0; 64];
    let n = decompress_slice_iter_to_slice(&mut output, input.chunks(5), false, false)
        .expect("valid raw DEFLATE stream");
    io::stdout().write_all(&output[..n])?;
    input[0] |= 4;
    assert_eq!(
        decompress_slice_iter_to_slice(&mut output, input.chunks(5), false, false),
        Err(TINFLStatus::Failed)
    );
    Ok(())
}
