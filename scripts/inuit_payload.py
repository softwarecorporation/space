"""Validate and relocate a freestanding Inuit renderer for the Space guest."""

import argparse
import hashlib
import json
from pathlib import Path
import struct


_BASE = 0x200000
_BOOT_BASE = 0x74000000
_PAGE = 4096
_HEADER = struct.Struct("<8Q")
_FONT = Path(__file__).resolve().parents[1] / "assets/fonts/SpaceGeist.ttf"
_FONT_SIZE = 55040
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


def load_payload(manifest: Path, *, base: int = _BASE) -> tuple[bytes, dict[str, int]]:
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
        struct.pack_into("<Q", image, offset, base + addend)
    return bytes(image), entries


def _align(size):
    return (size + _PAGE - 1) & -_PAGE


def _boot_layout(size, entry):
    if entry >= size:
        raise ValueError("Inuit render entry outside code")
    font_offset = _PAGE + _align(size)
    total = font_offset + _align(_FONT_SIZE)
    if total > _MAX_SIZE:
        raise ValueError("Inuit boot record exceeds 2 MiB")
    header = _HEADER.pack(0x494e554954303031, 1, _PAGE, size, entry, font_offset, _FONT_SIZE, _BOOT_BASE)
    return header, font_offset, total


def validate_boot_record(record):
    if not _PAGE <= len(record) <= _MAX_SIZE:
        raise ValueError("invalid Inuit boot record size")
    _, _, _, size, entry, _, _, _ = _HEADER.unpack_from(record)
    header, font_offset, total = _boot_layout(size, entry)
    if len(record) != total or record[:_HEADER.size] != header:
        raise ValueError("invalid Inuit boot descriptor or length")
    if record[font_offset:font_offset + _FONT_SIZE] != _FONT.read_bytes():
        raise ValueError("invalid Inuit SpaceGeist font")
    if (any(record[_HEADER.size:_PAGE]) or any(record[_PAGE + size:font_offset]) or
            any(record[font_offset + _FONT_SIZE:])):
        raise ValueError("nonzero Inuit boot padding")


def boot_record(manifest):
    code, entries = load_payload(manifest, base=_BOOT_BASE)
    header, font_offset, total = _boot_layout(len(code), entries["inuit_render"])
    font = _FONT.read_bytes()
    if len(font) != _FONT_SIZE:
        raise ValueError("invalid SpaceGeist font length")
    record = bytearray(total)
    record[:_HEADER.size] = header
    record[_PAGE:_PAGE + len(code)] = code
    record[font_offset:font_offset + len(font)] = font
    return record


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Build an Inuit boot record from a trusted manifest.")
    parser.add_argument("manifest", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        args.output.write_bytes(boot_record(args.manifest))
    except (ValueError, OSError) as error:
        parser.error(str(error))
