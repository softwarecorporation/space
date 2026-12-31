//! Host reference for the `unpack` guest: the guest's two provider crates, built
//! for the host and driven the same way.

use std::env;

// The inputs and order of `components/guests/user-unpack.in`.
const CASES: [&str; 9] = [
    "eJwLLkhMTlUMxksCAOcSDE8=",
    "eJyzL0hMTlUMxksCAORCDDs=",
    "eJwLLkhMTlUMxks!AOcSDE8=",
    "eJwLLkhMTlUMxksCAOcSDE8",
    "eJwLLkhMTlUMxksCAOcSDE9=",
    "eZwLLkhMTlUMxksCAOcSDE8=",
    "eJwLLkhMTlUMxksCAOcSDF8=",
    "eJwLLkhMTlUMxksCAOcS",
    "eJwLLkhMTlUMxkcCANrDDC4=",
];

fn unpack(input: &[u8]) -> String {
    // The inflate binding always passes 18 bytes, so start from zeros as the guest does.
    let mut request = [0u8; 18];
    let mut size = 0;
    for quantum in input.chunks(4) {
        let word = quantum::decode(quantum);
        if word == u32::MAX {
            return "bad base64".to_owned();
        }
        let [len, b0, b1, b2] = word.to_be_bytes();
        let bytes = [b0, b1, b2];
        request[size..size + usize::from(len)].copy_from_slice(&bytes[..usize::from(len)]);
        size += usize::from(len);
    }
    // Selector 0 asks for the Adler-32 of the decoded text.
    request[size] = 0;
    let checksum = inflate::word(&request);
    match checksum {
        u32::MAX => "bad stream".to_owned(),
        0 => "trailer mismatch".to_owned(),
        _ => {
            // Selectors 1 through 9 return the decoded text four bytes at a time.
            let mut text = [0u8; 36];
            for (index, word) in text.chunks_exact_mut(4).enumerate() {
                request[size] = index as u8 + 1;
                word.copy_from_slice(&inflate::word(&request).to_le_bytes());
            }
            format!("adler32={checksum} text={}", String::from_utf8_lossy(&text))
        }
    }
}

fn main() {
    let args: Vec<String> = env::args().skip(1).collect();
    // Without arguments run the guest's case list; otherwise the given inputs.
    let inputs: Vec<&str> = if args.is_empty() {
        CASES.to_vec()
    } else {
        args.iter().map(String::as_str).collect()
    };
    for input in inputs {
        println!("unpack: {input} -> {}", unpack(input.as_bytes()));
    }
}
