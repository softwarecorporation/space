# SpaciousFS

SpaciousFS is Space's native block filesystem. The rename preserves the
version 1 disk layout and magic (`0x53504146`). Existing Space volumes
need no conversion or reformatting.

## Goals

- Hierarchical directories with path lookup.
- 256-byte inodes with metadata (size, mode, timestamps, type).
- 4 KiB blocks with direct and single-indirect addressing.
- Directory entries with names of 1 to 24 bytes.
- Block allocation bitmap with free-space tracking.
- Metadata journaling for format, create, write, delete, and rename.
- Compatible with the NVMe and memdisk block path. The disk is accessed as
  512-byte sectors; on-disk structures are aligned to 4 KiB block boundaries.

## Offline snapshots

Sync the filesystem and stop all writers, including QEMU, before capturing a
raw v1 image. The host tool requires Python 3 and `cryptography`. It prompts
for a passphrase on a terminal. Keep the passphrase separately: there is no
recovery key. Each command requires a new destination path.

```sh
python3 scripts/spaciousfs-snapshot.py create disk.img backup.snp
python3 scripts/spaciousfs-snapshot.py restore backup.snp recovered.img
python3 scripts/check-spaciousfs-snapshot.py
```

The snapshot includes every block, including unused space and deleted data.
It compresses the image with zlib, then encrypts it with AES-256-GCM. The
authenticated header contains `SPAFSNP1`, a random 16-byte scrypt salt and a
random 12-byte nonce. Scrypt uses N=131072, r=8, p=1 and a UTF-8 passphrase.
Restore authenticates before decompression, checks the v1 geometry and root,
and publishes a new owner-only plaintext image. This checks the envelope,
not the consistency of every inode. The tool holds the volume in memory.

Only the archive is encrypted. Live volume encryption, transparent compression
and online snapshots would require changes to the storage path. A native
object checkpoint also needs object identities, versions, references and
restore authority. The [in-memory checkpoint](../components/core/object.in)
does not persist that graph to disk or restore a running service.

## Outside the v1 disk format

- POSIX permissions and full Unix semantics (uid/gid are stored but not
  enforced by the nanokernel).
- Hard links and symbolic links in the first version.
- Multi-device volumes and on-disk snapshot, compression or encryption metadata.

## On-disk layout

Sectors are 512 bytes. Blocks are 8 sectors = 4096 bytes. Block numbers
are sector numbers divided by 8.

| Region | Start (block) | Size |
|--------|--------------|------|
| Superblock | 0 | 1 block |
| Block bitmap | 1 | `bitmap_blocks` |
| Journal | `1 + bitmap_blocks` | `journal_blocks` |
| Inode table | `1 + bitmap_blocks + journal_blocks` | `inode_table_blocks` |
| Data area | after inode table | remainder |

### Superblock (4096 bytes)

| Offset | Size | Field |
|--------|------|-------|
| 0 | 4 | magic: `0x53504146` ("SPAF") |
| 4 | 4 | version: 1 |
| 8 | 4 | block_size: 4096 |
| 12 | 8 | total_blocks |
| 20 | 4 | inode_count |
| 24 | 8 | bitmap_start_block |
| 32 | 8 | journal_start_block |
| 40 | 8 | inode_table_start_block |
| 48 | 8 | data_start_block |
| 56 | 4 | root_inode |
| 60 | 4 | journal_sequence |
| 64 | 4 | reserved1 |
| 68 | 4 | reserved2 |
| 72 | 16 | uuid |
| 88 | 4008 | reserved (zeroed) |

### Inode (256 bytes)

| Offset | Size | Field |
|--------|------|-------|
| 0 | 4 | type (1=file, 2=dir) |
| 4 | 4 | mode |
| 8 | 4 | uid |
| 12 | 4 | gid |
| 16 | 8 | size |
| 24 | 8 | blocks_used |
| 32 | 8 | ctime |
| 40 | 8 | mtime |
| 48 | 8 | atime |
| 56 | 4 | nlink |
| 60 | 4 | reserved |
| 64 | 96 | inline file data or direct_block[12] (8 bytes each) |
| 160 | 8 | single_indirect_block |
| 168 | 8 | double_indirect_block |
| 176 | 4 | inline data flag |
| 180 | 76 | reserved |

The [inode mapper](../components/storage/fs2-inode.in) addresses 12 direct
blocks and 512 indirect blocks (524 blocks, 2,146,304 bytes). It does not
use the double-indirect field.

### Directory entry

Each data block holds 128 fixed 32-byte entries. Both the kernel and Volume
reject longer components instead of treating the first 24 bytes as a name.

| Field | Size | Notes |
|-------|------|-------|
| inode | 4 | inode number |
| name_len | 1 | length of name |
| type | 1 | 1=file, 2=dir |
| reserved | 2 | not part of the name |
| name | 24 | use the first `name_len` bytes, no terminator required |

An inode of zero marks an unused slot. Live entries can follow it.

### Journal

Each journal entry is 64 bytes:

| Offset | Size | Field |
|--------|------|-------|
| 0 | 4 | sequence |
| 4 | 4 | op (1=create, 2=write, 3=delete, 4=rename) |
| 8 | 4 | inode |
| 12 | 4 | parent_inode |
| 16 | 4 | name_len |
| 20 | 12 | name (padded, up to 12 bytes inline) |
| 32 | 8 | old_size |
| 40 | 8 | new_size |
| 48 | 8 | old_block |
| 56 | 8 | new_block |

The formatter reserves journal space. The current mount path does not
replay records, so a clean remount does not establish crash recovery.

### Volume recovery

For the 256-block SCI backing, Volume rebuilds the bitmap in memory from
reserved metadata and every inode, even those without a directory entry.
It counts direct blocks, indirect tables and their data blocks. It refuses
ambiguous ownership, missing allocation bits and nonzero journal sequences
before publishing any repair. The normal startup flush persists the rebuilt
map without changing the v1 layout.

To add a slot to an existing indirect table, Volume copies the table to a
free block. The loader writes this copy and the new data before publishing
the new size and table pointer together in the inode. Until then, the old
table still matches the old size. Only after the inode write can the loader
release the old table. Mount still rejects missing or extra slots.

Deletion clears the inode and directory entry before releasing the allocation
bit. If QEMU stops before the inode write, the file survives. After that write,
mount clears any remaining name for the free inode before another file can
reuse its number. Volume validates directory entries after checking block
ownership and refuses invalid references before flushing changes.

For rename, Volume returns the source directory block in the shared page's
argument 2 on success. The loader checks its range and writes it last. A
single-block rename changes both names together. Across blocks, a stop can
leave both names, but cannot remove the source before publishing the target.
Volume refuses a move into the source subtree.

Volume serializes moves and creates no hard links. If two entries reference
one single-link inode, mount keeps the first in parent inode and slot order.
Either name can therefore survive an unacknowledged move. Both parents must
reach root independently of that inode. Mount refuses multiple duplicates,
other link counts on duplicates and ambiguous ancestry without writing.
This rule cannot distinguish a stray second name from an interrupted move.

The [QEMU interruption check](../scripts/check-volume-interrupt.py) stops
five promotions on one disposable image after the bitmap write but before
the inode write. Each restart must restore the exact pre-write bitmap and
acknowledged bytes. A subsequent write must reuse the stranded block. The
check also interrupts deletion at the inode, directory and bitmap writes
and checks that the removed name cannot read a replacement file. Move cases
cover both parent block orders, a new destination block and a shared block.
They verify the nested payload and exact allocation map after restart, then
reuse the source name and verify both files after a second restart.
For a one-byte append to a 53,248-byte file, a test kernel drives the Volume
RPC past the shell's line limit. The stock kernel remounts the disk after
each cut. The raw image must contain the old file after the new table write
and the extended file after the inode write, with no stranded blocks.
This check does not simulate torn sectors or device cache loss.

## Runtime state

The [layout module](../components/storage/fs2-layout.in) defines the
in-memory superblock (`sf-super`), allocation bitmap (`sf-bitmap`), inode
table (`sf-inodes`) and scratch block (`sf-block-buf`).

## API

```in
fn spaciousfs-init() -> void
fn spaciousfs-format() -> Int
fn spaciousfs-sync() -> void
fn spaciousfs-list(path: Int, port: Int) -> void
fn spaciousfs-create(path: Int, is-dir: Int) -> Int
fn spaciousfs-read(path: Int, buf: Int, max: Int) -> Int
fn spaciousfs-write(path: Int, buf: Int, size: Int) -> Int
fn spaciousfs-delete(path: Int) -> Int
fn spaciousfs-rename(old-path: Int, new-path: Int) -> Int
fn spaciousfs-stat(path: Int, stat-buf: Int) -> Int
```

The [filesystem facade](../components/storage/filesystem.in) routes reads
and writes to the Volume service when ready, otherwise directly to
[SpaciousFS](../components/storage/fs2-file.in).

Direct `spaciousfs-write` replaces the entire file, including an empty file,
and releases obsolete data and indirect blocks. `spaciousfs-pwrite` preserves
the suffix on a short overwrite and zero-fills gaps. Direct growth checks free
space before modifying existing bytes. Writes still happen in place, so an I/O
failure can leave a partial update.

Volume RPC uses positional writes. A short overwrite preserves the suffix
even when the file occupies a data block and the new bytes fit inline.
The loader sends the remaining byte count in argument 2 alongside each
chunk. Before writing, Volume checks space for the pending range, including
the first indirect table and one temporary block if this or a later chunk
must replace a table. A nonempty first write creates the name only if
the parent can grow without consuming space needed for the file. Explicit
create-on-open still creates an empty file. These capacity checks do not
make a sequence of writes atomic across a device failure or restart.

Run `bash scripts/check-volume-deep-soak.sh` to fill a disposable NVMe
image, check failed first writes and overwrites after restart, then reclaim
two blocks and verify both retries and all surviving payloads on a third boot.

Run `bash scripts/check-spaciousfs-init.sh` for media preservation and
`bash scripts/check-spaciousfs-ops.sh` for file operations and remounts.
Both use host fixtures with simulated NVMe storage.
