#![no_std]

use core::hash::Hasher;
use hash32::{Hasher as _, Murmur3Hasher};

pub fn murmur3(bytes: &[u8]) -> u32 {
    let mut hasher = Murmur3Hasher::default();
    hasher.write(bytes);
    hasher.finish32()
}
