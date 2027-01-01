fn main() {
    for (case, label) in ["u8 then i64", "i64 then u8"].iter().enumerate() {
        let trace = generic::generic_trace(case as i64, 2, 4);
        println!("generic: {label} -> {trace}");
    }
}
