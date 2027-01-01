#![no_std]

struct Pair {
    a: u8,
    b: i64,
}

struct Trace {
    digits: i64,
}

fn generic_record<T>(trace: &mut Trace, digit: i64, value: T) -> T {
    trace.digits = trace.digits * 10 + digit;
    value
}

/// The first two digits record call order; the last two read back a then b.
pub fn generic_trace(reverse: i64, digit_a: i64, digit_b: i64) -> i64 {
    let mut trace = Trace { digits: 0 };
    if reverse == 0 {
        let pair = Pair {
            a: generic_record(&mut trace, digit_a, 3u8),
            b: generic_record(&mut trace, digit_b, 7i64),
        };
        return trace.digits * 100 + pair.a as i64 * 10 + pair.b;
    }
    let pair = Pair {
        b: generic_record(&mut trace, digit_b, 7i64),
        a: generic_record(&mut trace, digit_a, 3u8),
    };
    trace.digits * 100 + pair.a as i64 * 10 + pair.b
}
