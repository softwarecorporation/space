fn main() {
    let bytes = [7, 11, 24].map(u64::to_le_bytes);
    println!("{}", adler2::adler32_slice(bytes.as_flattened()));
}
