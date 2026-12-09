"""Exercise trusted Security and CF provider binaries together on x86-64 Linux."""
import ctypes as c
import hashlib
import mmap
from pathlib import Path
import struct
import sys


P, L, U, B = c.c_void_p, c.c_long, c.c_ulong, c.c_uint8
map_at = c.CDLL(None).mmap
map_at.argtypes = P, c.c_size_t, c.c_int, c.c_int, c.c_int, L
map_at.restype = P


def map_image(path, base, limit):
    with open(path, "rb") as f:
        image = f.read()
        assert 0 < len(image) <= limit and len(image) % 4096 == 0
        assert map_at(base, len(image), mmap.PROT_READ | mmap.PROT_EXEC,
                      mmap.MAP_PRIVATE, f.fileno(), 0) == base
    return image


def load(path, base, limit):
    image = map_image(path, base, limit)
    magic, version, count = struct.unpack_from("<8sII", image)
    end = 16 + 8 * count
    assert magic == b"SPDYLIB1" and version == 0 and end <= 4096
    exports = {}
    for name, target in struct.iter_unpack("<II", image[16:end]):
        assert end <= name < 4096
        symbol = image[name:image.index(b"\0", name, 4096)].decode()
        if base == 0x500d0000 and symbol == "_kCFCoreFoundationVersionNumber":
            target -= 0x10000  # initializer; this host harness does not launch an app
            assert target % 8 == 0 and end <= target <= 4096 - 8
        assert end <= target < 4096
        exports[symbol] = base + target
    assert len(exports) == count
    return exports


security = load(sys.argv[1], 0x500ae000, 65536)
cf = load(sys.argv[2], 0x500d0000, 65536)
assert map_at(0x50008000, 4096, mmap.PROT_READ | mmap.PROT_WRITE,
              mmap.MAP_PRIVATE | mmap.MAP_ANONYMOUS, -1, 0) == 0x50008000
assert security.keys() == {"_SecDigestTransformCreate", "_SecDigestTransformGetTypeID",
                           "_SecTransformSetAttribute", "_SecTransformExecute",
                           "_SecVerifyTransformCreate",
                           "_SecTransformCreateGroupTransform", "_SecTransformConnectTransforms",
                           "_SecTransformCreateReadTransformWithReadStream", "_kSecTransformOutputAttributeName",
                           "_kSecDigestSHA1", "_kSecTransformInputAttributeName",
                           "_AuthorizationCreate", "_AuthorizationCopyRights", "_AuthorizationFree",
                           "_AuthorizationFreeItemSet", "_AuthorizationExecuteWithPrivileges",
                           "_SecStaticCodeCreateWithPath", "_SecStaticCodeGetTypeID",
                           "_SecStaticCodeCheckValidityWithErrors",
                           "_SecCodeCopyDesignatedRequirement", "_SecRequirementGetTypeID", "_SecRequirementCopyData",
                           "_SecRequirementCopyString",
                           "_SecCodeCopySigningInformation", "_kSecCodeInfoIdentifier", "_kSecCodeInfoMainExecutable", "_kSecCodeInfoUnique",
                           "_SecItemImport", "_SecItemExport", "_SecKeyGetTypeID", "_SecKeyGetBlockSize"}


def constant(name, literal):
    obj = P.from_address(security[name]).value
    assert 0x500ae000 <= obj <= 0x500af000 - 16
    isa, data = (P * 2).from_address(obj)
    assert isa == 0x500021b8 and 0x500ae000 <= data <= 0x500af000 - len(literal) - 1
    assert c.string_at(data, len(literal) + 1) == literal + b"\0"
    return obj


sha1 = constant("_kSecDigestSHA1", b"SHA1 Digest")
key = constant("_kSecTransformInputAttributeName", b"INPUT")
constant("_kSecTransformOutputAttributeName", b"OUTPUT")
constant("_kSecCodeInfoIdentifier", b"identifier")
constant("_kSecCodeInfoMainExecutable", b"main-executable")
constant("_kSecCodeInfoUnique", b"unique")
create = c.CFUNCTYPE(P, P, L, P)(security["_SecDigestTransformCreate"])
tag = c.CFUNCTYPE(U)(security["_SecDigestTransformGetTypeID"])()
assign = c.CFUNCTYPE(B, P, P, P, P)(security["_SecTransformSetAttribute"])
execute = c.CFUNCTYPE(P, P, P)(security["_SecTransformExecute"])
data = c.CFUNCTYPE(P, P, P, L)(cf["_CFDataCreate"])
length = c.CFUNCTYPE(L, P)(cf["_CFDataGetLength"])
bytes_ptr = c.CFUNCTYPE(P, P)(cf["_CFDataGetBytePtr"])
type_id = c.CFUNCTYPE(U, P)(cf["_CFGetTypeID"])
data_tag = c.CFUNCTYPE(U)(cf["_CFDataGetTypeID"])()
retain = c.CFUNCTYPE(P, P)(cf["_CFRetain"])
release = c.CFUNCTYPE(None, P)(cf["_CFRelease"])

assert tag == 0x53445431 and tag != data_tag
# CF alone has no heap provider. With libSystem, the same 33-byte value
# is valid immutable data but is not an accepted digest input.
rw = mmap.PROT_READ | mmap.PROT_WRITE
anon = mmap.MAP_PRIVATE | mmap.MAP_ANONYMOUS
assert map_at(0x4ffff000, 4096, rw, anon, -1, 0) == 0x4ffff000
payload = bytes(range(33))
assert not data(None, payload, len(payload))
if len(sys.argv) == 4:
    # These heap calls need only libSystem's header/code, not its split data page.
    with open(sys.argv[3], 'rb') as lib:
        assert map_at(0x50000000, 4096, mmap.PROT_READ | mmap.PROT_EXEC,
                      mmap.MAP_PRIVATE, lib.fileno(), 0) == 0x50000000
    assert map_at(0x60010000, 4096, rw, anon, -1, 0) == 0x60010000
    U.from_address(0x4ffffff8).value = 1
    oversized = data(None, payload, len(payload))
    t = create(sha1, 20, None)
    assert oversized and t and length(oversized) == len(payload)
    assert not assign(t, key, oversized, None) and not execute(t, None)
    release(oversized)
    release(t)

error = P(0x1234)
for alg, n, err in [(None, 0, None), (key, 20, None), (sha1, -1, None), (sha1, 19, None),
                    (sha1, 1 << 32, None), (sha1, 160, None), (sha1, 20, c.byref(error))]:
    assert not create(alg, n, err)

for n in range(33):
    payload = bytes((i * 127) % 256 for i in range(n))
    t = create(sha1, (0, 20)[n % 2], None)
    assert t and type_id(t) == tag and retain(t) == t
    release(t)
    assert not execute(t, None)  # missing input has not started the transform
    value = data(None, payload or None, n)
    assert value and assign(t, key, value, None)
    release(value)
    replacement = data(None, b"different", 9)
    assert replacement == value  # CF actually reused and overwrote the source
    for args in [(t, sha1, replacement, None), (t, key, t, None), (t, key, None, None),
                 (t, key, replacement, c.byref(error)), (replacement, key, t, None),
                 (t + 1, key, replacement, None), (t, key, value + 1, None)]:
        assert not assign(*args)
    assert not execute(t, c.byref(error))
    result = execute(t, None)
    assert result and not execute(t, None) and not assign(t, key, replacement, None)
    release(t)
    assert not execute(t, None)
    assert type_id(result) == data_tag and length(result) == 20
    assert c.string_at(bytes_ptr(result), 20) == hashlib.sha1(payload).digest()
    release(result)
    release(replacement)
assert error.value == 0x1234

# Prove the exact pool bound and no owned child reference, even on execute failure.
t = create(sha1, 20, None)
v = data(None, b"abc", 3)
assert assign(t, key, v, None)
rest = [create(sha1, 0, None) for _ in range(62)]
assert None not in rest and len(set([t, v, *rest])) == 64
assert not create(sha1, 0, None) and not execute(t, None)
release(v)
assert not execute(t, None)  # result allocation failure still consumed the attempt
release(t)
for t in rest:
    release(t)
auth = c.CFUNCTYPE(c.c_int, P, P, c.c_uint, P)(security["_AuthorizationCreate"])
copy = c.CFUNCTYPE(c.c_int, P, P, P, c.c_uint, P)(security["_AuthorizationCopyRights"])
free = c.CFUNCTYPE(c.c_int, P, c.c_uint)(security["_AuthorizationFree"])
free_set = c.CFUNCTYPE(c.c_int, P)(security["_AuthorizationFreeItemSet"])


class ItemSet(c.Structure):
    _fields_ = [("count", c.c_uint32), ("items", P)]


empty = ItemSet()
ref = P()
items = P()
assert auth(None, None, 0, c.byref(ref)) == 0 and ref.value
assert not retain(ref) and not type_id(ref)  # AuthorizationRefs are not CF objects
release(ref)
assert free(ref, 1) == -60011  # invalid flags must not consume the ref
assert copy(ref, c.byref(empty), None, 0, c.byref(items)) == 0 and items.value
assert free_set(ref) == -60001 and free(items, 0) == -60002
assert free(ref, 8) == 0  # independently owned empty set survives
result = ItemSet.from_address(items.value)
assert result.count == 0 and result.items is None
assert free_set(items) == 0 and free_set(items) == -60001
if len(sys.argv) == 4:
    der = (Path(__file__).resolve().parents[2] / 'fixtures/darwin-security/dsa-public.der').read_bytes()
    source = data(None, der, len(der))
    assert source
    item_import = c.CFUNCTYPE(c.c_int, P, P, P, P, c.c_uint, P, P, P)(security["_SecItemImport"])
    fmt, kind, out = c.c_uint(0), c.c_uint(0), P(0x1234)
    def import_key(keychain=None):
        return item_import(source, None, c.byref(fmt), c.byref(kind), 0, None, keychain, c.byref(out))

    assert import_key(1) != 0 and (fmt.value, kind.value, out.value) == (0, 0, 0x1234)
    # A key, its DER, and the owning array need three slots. Failure at any
    # allocation must leave enough space for the next import after release.
    held = [data(None, b'x', 1) for _ in range(63)]
    assert all(held)
    for _ in range(3):
        assert import_key() != 0 and (fmt.value, kind.value, out.value) == (0, 0, 0x1234)
        release(held.pop())
    for _ in range(65):
        assert import_key() == 0 and (fmt.value, kind.value) == (1, 2)
        release(out)
    for value in held: release(value)
    release(source)
assert sum(c.c_uint64.from_address(0x50008000 + i * 64).value for i in range(64)) == 0
print("Security RX + CoreFoundation RX: SHA-1 lengths 0..32, authorization lifetimes, denials and pool exhaustion passed")
