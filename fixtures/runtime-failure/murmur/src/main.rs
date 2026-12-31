use std::hash::Hasher;

fn main() {
    let mut hasher = hash32::Murmur3Hasher::default();
    for word in [7_u64, 11, 24] {
        hasher.write(&word.to_le_bytes());
    }
    println!("{}", hasher.finish());
}
