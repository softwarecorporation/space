#!/usr/bin/env python3
"""Create or restore a compressed, encrypted snapshot of an offline SpaciousFS image."""

import argparse
import getpass
import os
from pathlib import Path
import stat
import struct
import tempfile
import warnings
import zlib

from cryptography.exceptions import InvalidTag
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
from cryptography.hazmat.primitives.kdf.scrypt import Scrypt


HEADER = struct.Struct('<8s16s12s')
MAGIC = b'SPAFSNP1'
SUPER = struct.Struct('<IIIQIQQQQI')
MAX_IMAGE = 65536 * 4096
# Allow for DEFLATE overhead on incompressible volumes, the header and GCM tag.
MAX_ARCHIVE = MAX_IMAGE + 1024 * 1024


def validate(image):
    if len(image) < SUPER.size:
        raise ValueError('short superblock')
    magic, version, block, total, count, bitmap, journal, table, data, root = SUPER.unpack_from(image)
    if (magic, version, block) != (0x53504146, 1, 4096):
        raise ValueError('expected a SpaciousFS v1 image')
    if not 1 <= count <= 4096 or total * block != len(image) or len(image) > MAX_IMAGE:
        raise ValueError('invalid volume size or inode count')
    if not (bitmap == 1 and journal == bitmap + (total + 32767) // 32768
            and table == journal + 2 and data == table + (count + 15) // 16
            and data < total and root < count):
        raise ValueError('unsupported volume layout')
    if struct.unpack_from('<I', image, table * block + root * 256)[0] != 2:
        raise ValueError('missing root directory')


def cipher(password, salt):
    if not password:
        raise ValueError('empty passphrase')
    return AESGCM(Scrypt(salt=salt, length=32, n=2**17, r=8, p=1).derive(password))


def create(image, password):
    validate(image)
    salt, nonce = os.urandom(16), os.urandom(12)
    header = HEADER.pack(MAGIC, salt, nonce)
    return header + cipher(password, salt).encrypt(nonce, zlib.compress(image), header)


def restore(archive, password):
    if not archive.startswith(MAGIC) or not HEADER.size + 16 <= len(archive) <= MAX_ARCHIVE:
        raise ValueError('invalid snapshot header or length')
    _, salt, nonce = HEADER.unpack_from(archive)
    packed = cipher(password, salt).decrypt(nonce, archive[HEADER.size:], archive[:HEADER.size])
    stream = zlib.decompressobj()
    image = stream.decompress(packed, MAX_IMAGE + 1)
    if not stream.eof or stream.unused_data:
        raise ValueError('invalid compressed payload')
    validate(image)
    return image


def snapshot(action, source, destination, password):
    limit = MAX_IMAGE if action == 'create' else MAX_ARCHIVE
    with source.open('rb') as file:
        before = os.fstat(file.fileno())
        if not stat.S_ISREG(before.st_mode) or before.st_size > limit:
            raise ValueError('expected a bounded regular file')
        payload = file.read(before.st_size + 1)
        if len(payload) != before.st_size or os.fstat(file.fileno()).st_mtime_ns != before.st_mtime_ns:
            raise ValueError('input changed during capture')
    result = create(payload, password) if action == 'create' else restore(payload, password)
    # Publish only complete files. link fails if the destination already exists.
    with tempfile.NamedTemporaryFile(dir=destination.parent) as output:
        output.write(result)
        output.flush()
        os.fsync(output.fileno())
        os.link(output.name, destination)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('create', 'restore'))
    parser.add_argument('source', type=Path)
    parser.add_argument('destination', type=Path, help='new file; never overwritten')
    args = parser.parse_args()
    warnings.simplefilter('error', getpass.GetPassWarning)
    try:
        secret = getpass.getpass('Snapshot passphrase: ')
        if args.action == 'create' and secret != getpass.getpass('Confirm passphrase: '):
            parser.error('passphrases differ')
        snapshot(args.action, args.source, args.destination, secret.encode())
    except InvalidTag:
        parser.error('wrong passphrase or damaged snapshot')
    except (OSError, ValueError, zlib.error, EOFError, getpass.GetPassWarning) as error:
        parser.error(str(error))
