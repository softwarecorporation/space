"""Validate and relocate a freestanding Inuit renderer for the Space guest."""

import hashlib
import json
from pathlib import Path
import struct


_BASE = 0x200000
_MAX_SIZE = 2 * 1024 * 1024
_FIXUP = struct.Struct("<Qq")
_ENTRIES = ("inuit_render", "inuit_export_scene", "inuit_paint", "inuit_render_cached",
            "inuit_controls", "inuit_focus_next")


def _object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"duplicate Inuit manifest key: {key}")
        result[key] = value
    return result


def _integer(section, key):
    value = section.get(key)
    if type(value) is not int:
        raise ValueError(f"expected an integer for {key}")
    return value


def _read_verified(directory, section, size):
    name = section.get("file")
    if not isinstance(name, str) or not name or Path(name).name != name or name == "..":
        raise ValueError(f"invalid Inuit file name: {name!r}")
    path = directory / name
    if path.is_symlink() or not path.is_file():
        raise ValueError(f"expected a regular file: {path}")
    with path.open("rb") as stream:
        data = stream.read(size + 1)
    if len(data) != size:
        raise ValueError(f"wrong size for {name}: expected {size} bytes")
    if hashlib.sha256(data).hexdigest() != section.get("sha256"):
        raise ValueError(f"SHA-256 mismatch for {name}")
    return data


def load_payload(manifest: Path) -> tuple[bytes, dict[str, int]]:
    """Return the relocated image and the guest entry offsets, not addresses."""
    spec = json.loads(manifest.read_bytes(), object_pairs_hook=_object)
    if not isinstance(spec, dict) or spec.get("format") != "inuit payload 1":
        raise ValueError("expected inuit payload 1")
    if spec.get("target") != "x86_64-unknown-none":
        raise ValueError("expected x86_64-unknown-none target")
    for key in ("inauguration", "scene", "entry", "fixups"):
        if not isinstance(spec.get(key), dict):
            raise ValueError(f"expected an object for {key}")
    if spec["inauguration"].get("way") != "inauguration":
        raise ValueError("expected an Inauguration payload")
    for key in ("symbols_from_outside", "writable_bytes_at_run"):
        if _integer(spec, key) != 0:
            raise ValueError(f"expected zero {key}")
    scene = spec["scene"]
    if _integer(scene, "plain") != 1 or _integer(scene, "record_bytes") != 64:
        raise ValueError("expected plain scene 1 with 64-byte records")

    size = _integer(spec, "size")
    if not 0 < size <= _MAX_SIZE:
        raise ValueError("Inuit payload must be nonempty and at most 2 MiB")
    entries = {}
    for name in _ENTRIES:
        offset = _integer(spec["entry"], name)
        if not 0 <= offset < size:
            raise ValueError(f"entry outside Inuit payload: {name}")
        entries[name] = offset

    fixups = spec["fixups"]
    count = _integer(fixups, "count")
    if not 0 <= count <= size // 8:
        raise ValueError("invalid Inuit fixup count")
    image = bytearray(_read_verified(manifest.parent, spec, size))
    table = _read_verified(manifest.parent, fixups, count * _FIXUP.size)
    seen = set()
    for offset, addend in _FIXUP.iter_unpack(table):
        if offset % 8 or offset + 8 > size or offset in seen:
            raise ValueError(f"invalid or duplicate Inuit fixup offset: {offset}")
        if not 0 <= addend < size:
            raise ValueError(f"Inuit fixup addend outside payload: {addend}")
        seen.add(offset)
        struct.pack_into("<Q", image, offset, _BASE + addend)
    return bytes(image), entries
