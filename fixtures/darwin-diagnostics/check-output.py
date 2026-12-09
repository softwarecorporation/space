"""Check the SDK client's raw serial transcript, including control bytes."""

import hashlib
from pathlib import Path
import sys


def normal(name):
    prefix = name + b": "
    return b"\n".join([
        b"close %d: Bad file descriptor", b"Bad file descriptor", b"Undefined error: 0",
        prefix + b"unpack fil -7 000A 42 ! %: Resource temporarily unavailable",
        prefix + b"Attribute not found", prefix + b": Operation not supported on socket",
        b"negative: Unknown error: -2147483648", prefix + b"future: Unknown error: 107",
        prefix, prefix, prefix + b"control: \\a\\b\t\n\\v\\f\\r\\001\\033\\037\x7f",
        prefix + b"cut", prefix + b"heap:" + 129 * b"0" + b"1", b"darwin: process exit 0", b""
    ])


boot, first, all_errors, refused, second, halt = Path(sys.argv[1]).read_bytes().split(b"space> ")
assert first == b"darwinrun /opt/First\n" + normal(b"First")
command, payload = all_errors.split(b"\n", 1)
assert command == b"darwinrun /opt/First all" and payload.endswith(b"darwin: process exit 0\n")
messages = payload.removesuffix(b"darwin: process exit 0\n")
# SHA-256 of Sierra Libc-1158.1.2/gen/errlst.c messages, in order, each followed by LF.
assert hashlib.sha256(messages).hexdigest() == "8f2148738e7e522d416aed3f770027c9c105637999baf697130eabde37e5bfba"
assert refused == b"darwinrun /opt/First unsupported\nFirst: darwin: process exit 127\n"
assert second == b"darwinrun /another/Second\n" + normal(b"Second")
assert halt == b"halt\n  halting on request\n"
