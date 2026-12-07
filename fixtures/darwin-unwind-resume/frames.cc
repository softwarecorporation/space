// No C++ library: Clang supplies both landing pads, LSDA and the resume call.
extern "C" [[noreturn]] void raise_probe();
extern "C" void record(char) noexcept;

struct Guard {
    ~Guard() { record('C'); }
};

extern "C" __attribute__((noinline)) void inner() {
    Guard guard;
    raise_probe();
}

extern "C" __attribute__((noinline)) void outer() {
    try {
        inner();
    } catch (...) {
        record('K');
    }
}
