#![no_std]

extern "C" {
    #[link_name = "tagged-report"]
    fn tagged_report(input: *const u8, count: i64) -> i64;
}

pub fn run(_input: &[u8]) -> u32 {
    let inputs: [&[u8]; 7] = [
        b"b64:Uw==\0",
        b"b64:U3A=\0",
        b"b64:U3Bh\0",
        b"b64:AP8A\0",
        b"b64:U!Bh\0",
        b"bad:Uw==\0",
        b"b64:Uw=\0",
    ];
    for text in inputs {
        // The reporter prints a C string but decodes only the bytes before NUL.
        let status = unsafe { tagged_report(text.as_ptr(), (text.len() - 1) as i64) };
        if status != 0 {
            return 1;
        }
    }
    0
}
