"""Call the actual RX image on Linux x86_64. This does not exercise Space's loader."""
import ctypes as C
import math
import os
import struct
import sys

base = 0x5000C000
state = 0x60012000
libc = C.CDLL(None, use_errno=True)
ptr = C.c_void_p
out = C.POINTER(ptr)
libc.mmap.argtypes = [ptr, C.c_size_t, C.c_int, C.c_int, C.c_int, C.c_long]
libc.mmap.restype = ptr


def map_at(address, size, prot, flags, fd):
    # MAP_FIXED_NOREPLACE: never overwrite an existing host mapping.
    if libc.mmap(address, size, prot, flags | 0x100000, fd, 0) != address:
        raise OSError(C.get_errno(), f"cannot map {address:#x}")


with open(sys.argv[1], "rb") as image:
    blob = image.read()
    assert os.uname().machine == "x86_64" and sys.platform == "linux"
    assert 4096 < len(blob) <= 256 * 1024 and len(blob) % 4096 == 0
    magic, reserved, count = struct.unpack_from("<8sII", blob)
    assert magic == b"SPDYLIB1" and reserved == 0 and 7 <= count <= (4096 - 16) // 8
    map_at(base, len(blob), 5, 2, image.fileno())  # file-backed RX, private
map_at(state, 256 * 1024, 3, 0x22, -1)  # anonymous RW, NX, private

symbols = {}
for i in range(count):
    name, target = struct.unpack_from("<II", blob, 16 + 8 * i)
    assert name < 4096
    symbol = blob[name:blob.index(0, name, 4096)].decode()
    symbols[symbol] = base + target


def bind(name, ret, *args):
    target = symbols["_" + name]
    assert base <= target < base + 4096
    return C.CFUNCTYPE(ret, *args)(target)


create = bind("JSGlobalContextCreate", ptr, ptr)
release = bind("JSGlobalContextRelease", None, ptr)
string = bind("JSStringCreateWithUTF8CString", ptr, C.c_char_p)
drop = bind("JSStringRelease", None, ptr)
evaluate = bind("JSEvaluateScript", ptr, ptr, ptr, ptr, ptr, C.c_int, out)
number = bind("JSValueToNumber", C.c_double, ptr, ptr, out)
is_number = bind("JSValueIsNumber", C.c_bool, ptr, ptr)

assert not create(1)
script_buf = C.create_string_buffer(b"var n = 19; n + 1")
saved = string(script_buf)
script_buf.value = b"throw 99"
assert saved
ctx = create(None)
assert ctx and not create(None)
exc = ptr()


def run(text, *, want_throw=False):
    exc.value = None
    ref = string(text.encode())
    assert ref
    result = evaluate(ctx, ref, None, None, 1, C.byref(exc))
    drop(ref)
    assert bool(exc.value) == want_throw and bool(result) != want_throw, text
    return exc.value if want_throw else result


val = evaluate(ctx, saved, None, None, 0, C.byref(exc))
assert is_number(ctx, val) and number(ctx, val, None) == 20
assert number(ctx, run("this === globalThis ? 1 : 0"), None) == 1
receiver = run("({x:45})")
get_x = string(b"this.x")
assert number(ctx, evaluate(ctx, get_x, receiver, None, 1, None), None) == 45
drop(get_x)
precise = run("n + 1 / 7")
assert number(ctx, precise, None) == 19 + 1 / 7
assert number(ctx, run("throw n + 3", want_throw=True), None) == 22
assert not is_number(ctx, run("var ;", want_throw=True))
assert number(ctx, run("Math.sqrt(81) + Math.floor(1.9)"), None) == 10
text = run("'40.25'")
assert not is_number(ctx, text) and number(ctx, text, None) == 40.25
obj = run("({valueOf:function(){throw 89;}})")
assert not is_number(ctx, obj) and math.isnan(number(ctx, obj, C.byref(exc)))
assert exc.value and number(ctx, exc, None) == 89
run("for(var i=0; i<10000; i++) { var a = [i, i+1, 'iteration'+i]; } n")
assert number(ctx, precise, None) == 19 + 1 / 7  # survived heap compaction
assert not evaluate(ctx, saved, 1, None, 1, C.byref(exc)) and exc.value

assert not string(b"x" * 8192)
strings = [string(b"x") for _ in range(7)]
assert all(strings) and not string(b"full")
for value in strings:
    drop(value)
while evaluate(ctx, saved, None, None, 1, C.byref(exc)):
    pass
assert exc.value and not is_number(ctx, exc)
release(ctx)
ctx = create(None)
run("n", want_throw=True)  # no globals leaked into the new context
assert number(ctx, evaluate(ctx, saved, None, None, -1, None), None) == 20
drop(saved)
release(ctx)
print("PASS: all seven exports, copied strings, persistent globals, GC roots, exceptions, conversion, limits and context reset")
