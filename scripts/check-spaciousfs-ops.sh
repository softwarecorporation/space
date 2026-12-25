#!/usr/bin/env bash
"exec" "python3" "$0" "$@"
"""Exercise SpaciousFS CRUD, pread/pwrite, inline/multi-block files, directory
tombstones, rename, rmdir, stat, and NVMe sync/remount persistence against a
bounded RAM-only NVMe fixture.

Translates the production components/storage/fs2-*.in functions mechanically to C.
This validates SpaciousFS source logic rapidly on the host; QEMU NVMe/dir gates
validate full native lowering and hardware I/O.
"""
from importlib.machinery import SourceFileLoader
from importlib.util import module_from_spec, spec_from_loader
from pathlib import Path
import os
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent
sys.dont_write_bytecode = True
loader = SourceFileLoader("spaciousfs_fixture", str(ROOT / "scripts/check-spaciousfs-init.sh"))
spec = spec_from_loader(loader.name, loader)
base = module_from_spec(spec)
loader.exec_module(base)


def translate_ext(text: str) -> str:
    # Handle `else if ... {`, `while true {`, and string literals in serial calls.
    text = re.sub(r"//[^\n]*", "", text)
    # Replace hyphenated identifiers outside double-quoted strings.
    parts = re.split(r'("[^"]*")', text)
    for i in range(0, len(parts), 2):
        parts[i] = re.sub(
            r"\b[A-Za-z][A-Za-z0-9]*(?:-[A-Za-z][A-Za-z0-9]*)+\b",
            lambda m: m[0].replace("-", "_"),
            parts[i],
        )
    text = "".join(parts)
    output = []
    for line in text.splitlines():
        line = line.strip()
        if not line:
            continue
        if line.startswith("fn "):
            match = re.fullmatch(r"fn (\w+)\(([^)]*)\) -> (Int|void) \{", line)
            if not match:
                raise ValueError(f"unsupported declaration: {line}")
            params = re.sub(r"(\w+): Int", r"int64_t \1", match[2]) or "void"
            output.append(f"{'int64_t' if match[3] == 'Int' else 'void'} {match[1]}({params}) {{")
        elif line.startswith("const "):
            output.append("static const int64_t " + line[6:] + ";")
        elif line.startswith("var "):
            output.append("static " + re.sub(r"(\w+): Int", r"int64_t \1", line[4:]) + ";")
        elif line.startswith("let "):
            output.append("int64_t " + line[4:] + ";")
        elif line.startswith("} else if "):
            match = re.fullmatch(r"\} else if (.+) \{", line)
            if not match:
                raise ValueError(f"unsupported else-if: {line}")
            output.append(f"}} else if ({match[1]}) {{")
        elif line.startswith("if ") or line.startswith("while "):
            match = re.fullmatch(r"(if|while) (.+) \{", line)
            if match:
                cond = "1" if match[2] == "true" else match[2]
                output.append(f"{match[1]} ({cond}) {{")
            else:
                match = re.fullmatch(r"if (.+) \{ (return(?: .+)?|break) \}", line)
                if not match:
                    raise ValueError(f"unsupported condition: {line}")
                output.append(f"if ({match[1]}) {{ {match[2]}; }}")
        elif line in ("}", "} else {"):
            output.append(line)
        elif line.startswith("} else { ") and line.endswith(" }"):
            output.append(line[:-2] + "; }")
        elif line in ("return", "break"):
            output.append(line + ";")
        else:
            output.append(line + ";")
    return "\n".join(output)


layout = (ROOT / "components/storage/fs2-layout.in").read_text()
block = (ROOT / "components/storage/fs2-block.in").read_text()
inode = (ROOT / "components/storage/fs2-inode.in").read_text()
dir_src = (ROOT / "components/storage/fs2-dir.in").read_text()
path_src = (ROOT / "components/storage/fs2-path.in").read_text()
file_src = (ROOT / "components/storage/fs2-file.in").read_text()
leases = (ROOT / "components/file-range-leases.in").read_text()

selected = []
for src, names in (
    (leases, ("fs-range-copy", "fs-range-release-file")),
    (block, (
        "sf-cache-init", "sf-cache-lookup", "sf-cache-find-empty", "sf-cache-install",
        "sf-bno-in-range", "sf-read-block", "sf-write-block", "sf-zero-block",
        "sf-bitmap-byte", "sf-mark-used", "sf-mark-free", "sf-block-used",
        "sf-alloc-block", "sf-free-block",
    )),
    (inode, (
        "sf-inode-addr", "sf-inode-is-inline", "sf-read-inode", "sf-write-inode",
        "sf-inode-block", "sf-set-inode-block", "sf-trim-blocks",
    )),
    (dir_src, ("sf-dir-name-len", "sf-dir-find", "sf-dir-add", "sf-dir-is-empty", "sf-dir-remove")),
    (path_src, ("sf-path-name-valid", "sf-last-slash", "sf-copy-name", "sf-lookup-path", "sf-normalize-path", "sf-lookup-parent")),
    (file_src, (
        "sf-mutation-scratch", "fs-metadata-utc-layout-valid", "fs-metadata-format",
        "spaciousfs-init", "sf-do-format", "spaciousfs-format", "spaciousfs-format-mem-disk",
        "spaciousfs-create", "spaciousfs-read", "spaciousfs-pread", "sf-promote-inline",
        "sf-write-range", "spaciousfs-pwrite", "spaciousfs-write", "spaciousfs-delete", "spaciousfs-mkdir",
        "spaciousfs-rmdir", "spaciousfs-rename", "spaciousfs-stat", "spaciousfs-list",
        "sf-flush-bitmap", "spaciousfs-sync",
    )),
):
    selected.extend(base.function(src, name) for name in names)

declarations = "\n".join(
    line for src in (layout, block, dir_src, path_src, file_src, leases, base.clock)
    for line in src.splitlines()
    if line.startswith(("const ", "var "))
)
translated = [translate_ext(part) for part in selected]
prototypes = "\n".join(part.split("{", 1)[0].strip() + ";" for part in translated)

c_source = r'''
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(test) do { if (!(test)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)
static unsigned char heap[8 * 1024 * 1024], disk[32 * 1024 * 1024];
static size_t heap_next;
static int failures, fail_write;
static int64_t fail_read_lba = -1;
static int64_t nvme_ready, ticks = 100;
static char serial_out[16384];
static size_t serial_len;
static int64_t alloc(int64_t n) { if (n < 0 || heap_next + (size_t)n > sizeof(heap)) abort(); int64_t p = (intptr_t)(heap + heap_next); heap_next += ((size_t)n + 15) & ~(size_t)15; return p; }
static int64_t frame_alloc(void) { return alloc(4096); }
static int64_t load8(int64_t p) { return *(uint8_t *)(intptr_t)p; }
static int64_t load32(int64_t p) { uint32_t v; memcpy(&v, (void *)(intptr_t)p, 4); return v; }
static int64_t load64(int64_t p) { int64_t v; memcpy(&v, (void *)(intptr_t)p, 8); return v; }
static void store8(int64_t p, int64_t v) { *(uint8_t *)(intptr_t)p = (uint8_t)v; }
static void store32(int64_t p, int64_t v) { uint32_t b = (uint32_t)v; memcpy((void *)(intptr_t)p, &b, 4); }
static void store64(int64_t p, int64_t v) { memcpy((void *)(intptr_t)p, &v, 8); }
static void mem_fill64(int64_t dst, int64_t val, int64_t count) { for (int64_t i = 0; i < count; i++) store64(dst + i * 8, val); }
static void mem_copy64(int64_t dst, int64_t src, int64_t count) { memcpy((void *)(intptr_t)dst, (const void *)(intptr_t)src, (size_t)count * 8); }
static int64_t nvme_read(int64_t lba, int64_t count, int64_t buf) { if (lba == fail_read_lba) return -1; if (lba < 0 || count != 8 || (size_t)((lba + count) * 512) > sizeof(disk)) abort(); memcpy((void *)(intptr_t)buf, disk + lba * 512, (size_t)(count * 512)); return 0; }
static int64_t nvme_write(int64_t lba, int64_t count, int64_t buf) { if (fail_write) return -1; if (lba < 0 || count != 8 || (size_t)((lba + count) * 512) > sizeof(disk)) abort(); memcpy(disk + lba * 512, (void *)(intptr_t)buf, (size_t)(count * 512)); return 0; }
static void serial_put(int64_t port, int64_t ch) { (void)port; if (serial_len + 1 < sizeof(serial_out)) { serial_out[serial_len++] = (char)ch; serial_out[serial_len] = 0; } }
static void serial_write_cstr(int64_t port, const char *s) { while (*s) serial_put(port, (unsigned char)*s++); }
static void serial_nl(int64_t port) { serial_put(port, '\n'); }
static void serial_write_dec_wide(int64_t port, int64_t v) { char b[32]; snprintf(b, sizeof(b), "%lld", (long long)v); serial_write_cstr(port, b); }
static void serial_write_hex(int64_t port, int64_t v) { char b[32]; snprintf(b, sizeof(b), "%llx", (unsigned long long)v); serial_write_cstr(port, b); }
'''
c_source += translate_ext(declarations) + "\n" + prototypes + "\n"
c_source += r'''
// This host model has a synchronous disk and only the version-1 tick source.
static int64_t nvme_flush(void) { return fail_write ? -1 : 0; }
static int64_t fs_metadata_time(void) {
  if (!sf_disk_ready || !sf_super || load32(sf_super + SF_SB_VERSION) != SF_VERSION) return -1;
  return ticks;
}
'''
c_source += "\n".join(translated)
c_source += r'''
static void reset_ram(int present) {
  memset(heap, 0, sizeof(heap)); heap_next = 0;
  sf_super = sf_bitmap = sf_inodes = sf_block_buf = sf_initialized = sf_disk_ready = sf_mem_disk = 0;
  sf_cache_buf = sf_cache_meta = sf_nvme_buf = 0;
  sf_lookup_workspace = sf_parent_workspace = sf_mutation_workspace = sf_dir_remove_workspace = 0;
  fs_range_table = fs_range_stage = fs_range_count = 0;
  nvme_ready = present;
}
static int64_t cstr(const char *s) { return (int64_t)(intptr_t)s; }
static int used_data(void) {
  int used = 0;
  for (int64_t b = load64(sf_super + SF_SB_DATA_START); b < load64(sf_super + SF_SB_TOTAL_BLOCKS); b++)
    used += sf_block_used(b);
  return used;
}
static void remount(void) {
  spaciousfs_sync();
  reset_ram(1);
  spaciousfs_init();
  CHECK(sf_disk_ready == 1);
}

int main(void) {
  static unsigned char wbuf[12288], rbuf[12288];
  static unsigned char st[128];

  // 1. Format NVMe disk and verify inline file CRUD + stat
  memset(disk, 0, sizeof(disk));
  reset_ram(1);
  spaciousfs_init();
  CHECK(sf_disk_ready == 0);
  CHECK(spaciousfs_format() == 0);
  CHECK(sf_disk_ready == 1);

  const char *inline_msg = "short inline payload";
  CHECK(spaciousfs_write(cstr("/inline.txt"), cstr(inline_msg), (int64_t)strlen(inline_msg)) == 0);
  memset(rbuf, 0, sizeof(rbuf));
  CHECK(spaciousfs_read(cstr("/inline.txt"), (int64_t)(intptr_t)rbuf, sizeof(rbuf)) == (int64_t)strlen(inline_msg));
  CHECK(memcmp(rbuf, inline_msg, strlen(inline_msg)) == 0);
  CHECK(spaciousfs_stat(cstr("/inline.txt"), (int64_t)(intptr_t)st) == 0);
  CHECK(load32((int64_t)(intptr_t)st + SF_ST_TYPE) == SF_TYPE_FILE);
  CHECK(load64((int64_t)(intptr_t)st + SF_ST_SIZE) == (int64_t)strlen(inline_msg));

  // 2. Inline-to-block promotion + multi-block (9000 bytes > 2 blocks) write/read
  for (int i = 0; i < 9000; i++) wbuf[i] = (unsigned char)((i * 31 + 7) & 0xFF);
  CHECK(spaciousfs_write(cstr("/inline.txt"), (int64_t)(intptr_t)wbuf, 9000) == 0);
  memset(rbuf, 0, sizeof(rbuf));
  CHECK(spaciousfs_read(cstr("/inline.txt"), (int64_t)(intptr_t)rbuf, sizeof(rbuf)) == 9000);
  CHECK(memcmp(rbuf, wbuf, 9000) == 0);
  // Ensure block 0 (superblock) was never clobbered by multi-block allocation.
  CHECK(load32((int64_t)(intptr_t)disk) == SF_MAGIC);

  // 3. Inline-to-block promotion via pwrite + pread/pwrite across block boundary
  CHECK(spaciousfs_write(cstr("/grow.txt"), cstr("seed-inline"), 11) == 0);
  const char *tail = "promoted-beyond-64-bytes-payload-1234567890-abcdefghijklmnopqrstuvwxyz!";
  CHECK(spaciousfs_pwrite(cstr("/grow.txt"), cstr(tail), (int64_t)strlen(tail), 11) == (int64_t)strlen(tail));
  memset(rbuf, 0, sizeof(rbuf));
  CHECK(spaciousfs_read(cstr("/grow.txt"), (int64_t)(intptr_t)rbuf, sizeof(rbuf)) == 11 + (int64_t)strlen(tail));
  CHECK(memcmp(rbuf, "seed-inline", 11) == 0);
  CHECK(memcmp(rbuf + 11, tail, strlen(tail)) == 0);

  const char *patch = "PATCH-ACROSS-BLOCK-BOUNDARY!";
  int64_t plen = (int64_t)strlen(patch);
  CHECK(spaciousfs_pwrite(cstr("/inline.txt"), cstr(patch), plen, 4088) == plen);
  memcpy(wbuf + 4088, patch, (size_t)plen);
  memset(rbuf, 0, sizeof(rbuf));
  CHECK(spaciousfs_pread(cstr("/inline.txt"), (int64_t)(intptr_t)rbuf, plen, 4088) == plen);
  CHECK(memcmp(rbuf, patch, (size_t)plen) == 0);
  CHECK(spaciousfs_pread(cstr("/inline.txt"), (int64_t)(intptr_t)rbuf, 32, 9000) == 0);
  CHECK(spaciousfs_pread(cstr("/inline.txt"), (int64_t)(intptr_t)rbuf, 32, -1) == -1);
  CHECK(spaciousfs_pwrite(cstr("/inline.txt"), cstr(patch), plen, -1) == -1);
  memset(rbuf, 0, sizeof(rbuf));
  CHECK(spaciousfs_read(cstr("/inline.txt"), (int64_t)(intptr_t)rbuf, sizeof(rbuf)) == 9000);
  CHECK(memcmp(rbuf, wbuf, 9000) == 0);

  // 4. Directory tombstone survival in spaciousfs-list (regression test)
  CHECK(spaciousfs_mkdir(cstr("/box")) > 0);
  CHECK(spaciousfs_write(cstr("/box/first"), cstr("111"), 3) == 0);
  CHECK(spaciousfs_write(cstr("/box/second"), cstr("2222"), 4) == 0);
  CHECK(spaciousfs_write(cstr("/box/third"), cstr("33333"), 5) == 0);
  CHECK(spaciousfs_stat(cstr("/box/first"), (intptr_t)st) == 0);
  CHECK(load64((intptr_t)st + SF_ST_MOUNT) == sf_mount_id && sf_mount_id > 0);
  CHECK(load64((intptr_t)st + SF_ST_INODE) == sf_lookup_path(cstr("/box/first")) + 1);
  fs_range_table = alloc(FS_RANGE_BYTES);
  fs_range_count = 1;
  store64(fs_range_table + 8, load64((intptr_t)st + SF_ST_MOUNT));
  store64(fs_range_table + 16, load64((intptr_t)st + SF_ST_INODE));
  CHECK(spaciousfs_delete(cstr("/box/first")) == 0);
  CHECK(fs_range_count == 0);
  serial_len = 0; serial_out[0] = 0;
  spaciousfs_list(cstr("/box"), 0);
  CHECK(strstr(serial_out, "first") == NULL);
  CHECK(strstr(serial_out, "second") != NULL);
  CHECK(strstr(serial_out, "third") != NULL);

  // 5. rmdir rejects non-empty dir; rename works and rejects conflicts
  CHECK(spaciousfs_rmdir(cstr("/box")) == -1);
  CHECK(spaciousfs_mkdir(cstr("/dest")) > 0);
  CHECK(spaciousfs_rename(cstr("/box/second"), cstr("/dest/moved")) == 0);
  CHECK(spaciousfs_rename(cstr("/box/third"), cstr("/dest/moved")) == -1);
  CHECK(spaciousfs_rename(cstr("/box/missing"), cstr("/dest/x")) == -1);
  CHECK(spaciousfs_delete(cstr("/box/third")) == 0);
  CHECK(spaciousfs_rmdir(cstr("/box")) == 0);

  // 6. Sync + full NVMe remount preserves multi-block and renamed files
  spaciousfs_sync();
  reset_ram(1);
  spaciousfs_init();
  CHECK(sf_disk_ready == 1);
  memset(rbuf, 0, sizeof(rbuf));
  CHECK(spaciousfs_read(cstr("/inline.txt"), (int64_t)(intptr_t)rbuf, sizeof(rbuf)) == 9000);
  CHECK(memcmp(rbuf, wbuf, 9000) == 0);
  memset(rbuf, 0, sizeof(rbuf));
  CHECK(spaciousfs_read(cstr("/dest/moved"), (int64_t)(intptr_t)rbuf, sizeof(rbuf)) == 4);
  CHECK(memcmp(rbuf, "2222", 4) == 0);
  CHECK(sf_lookup_path(cstr("/box")) < 0);

  // V1 stores 24 name bytes. A longer component must never alias that prefix.
  #define FULL "abcdefghijklmnopqrstuvwx"
  #define NESTED "/" FULL "/" FULL
  CHECK(spaciousfs_create(cstr(FULL "y"), SF_TYPE_FILE) == -1);
  CHECK(sf_lookup_path(cstr("/" FULL)) == -1);
  int64_t dir = spaciousfs_mkdir(cstr("/" FULL));
  CHECK(dir > 0);
  CHECK(spaciousfs_create(cstr("/" FULL "y/file"), SF_TYPE_FILE) == -1);
  CHECK(spaciousfs_create(cstr(NESTED "y"), SF_TYPE_FILE) == -1);
  CHECK(sf_lookup_path(cstr(NESTED)) == -1);
  int64_t file = spaciousfs_create(cstr("/source"), SF_TYPE_FILE);
  CHECK(file > 0);
  CHECK(spaciousfs_rename(cstr("/source"), cstr(NESTED "y")) == -1);
  CHECK(sf_lookup_path(cstr("/source")) == file);
  CHECK(spaciousfs_rename(cstr("/source"), cstr(NESTED)) == 0);
  CHECK(sf_lookup_path(cstr(NESTED)) == file);
  CHECK(sf_lookup_path(cstr("/" FULL "y/" FULL)) == -1);
  CHECK(sf_lookup_path(cstr(NESTED "y")) == -1);
  CHECK(spaciousfs_create(cstr(NESTED "y"), SF_TYPE_FILE) == -1);
  CHECK(spaciousfs_rename(cstr(NESTED "y"), cstr("/other")) == -1);
  CHECK(spaciousfs_delete(cstr(NESTED "y")) == -1);
  CHECK(sf_dir_add(dir, cstr(FULL "y"), file, SF_TYPE_FILE) == -1);

  // A corrupt length must not extend the name into the next entry's inode.
  int64_t names_block = sf_inode_block(dir, 0);
  sf_read_block(names_block, sf_block_buf);
  CHECK(load8(sf_block_buf + 4) == 24);
  store8(sf_block_buf + 4, 25);
  store8(sf_block_buf + SF_DIR_ENTRY_SIZE, 'y');
  sf_write_block(names_block, sf_block_buf);
  CHECK(sf_dir_find(dir, cstr(FULL "y"), (intptr_t)st) == -1);
  CHECK(sf_lookup_path(cstr(NESTED)) == -1);
  serial_len = 0;
  spaciousfs_list(cstr("/" FULL), 0);
  CHECK(serial_len == 0);
  sf_read_block(names_block, sf_block_buf);
  store8(sf_block_buf + 4, 24);
  store32(sf_block_buf + SF_DIR_ENTRY_SIZE, load32(sf_super + SF_SB_INODE_COUNT));
  store8(sf_block_buf + SF_DIR_ENTRY_SIZE + 4, 1);
  store8(sf_block_buf + SF_DIR_ENTRY_SIZE + SF_DIR_ENTRY_HEAD, 'x');
  sf_write_block(names_block, sf_block_buf);
  serial_len = 0;
  spaciousfs_list(cstr("/" FULL), 0);
  CHECK(strstr(serial_out, FULL) != NULL && strstr(serial_out, "  x  size=") == NULL);
  sf_read_block(names_block, sf_block_buf);
  store32(sf_block_buf + SF_DIR_ENTRY_SIZE, 0);
  sf_write_block(names_block, sf_block_buf);
  CHECK(sf_lookup_path(cstr(NESTED)) == file);
  CHECK(spaciousfs_delete(cstr(NESTED)) == 0);
  CHECK(sf_lookup_path(cstr(NESTED)) == -1);
  CHECK(spaciousfs_rmdir(cstr("/" FULL)) == 0);
  #undef NESTED
  #undef FULL

  // Replacement shrinks the mapping, including a retained indirect table.
  static unsigned char large[16 * 4096], readback[sizeof(large)];
  memset(large, 0x5a, sizeof(large));
  int64_t path = cstr("/replace"), src = (intptr_t)large, dst = (intptr_t)readback;
  int64_t direct = SF_INODE_DIRECT * SF_BLOCK_SIZE;
  int64_t limit = direct + SF_INODE_INDIRECT_COUNT * SF_BLOCK_SIZE;
  int baseline = used_data();
  CHECK(spaciousfs_write(path, src, -1) == -1);
  CHECK(spaciousfs_write(path, src, limit + 1) == -1);
  CHECK(spaciousfs_pwrite(path, src, 1, limit) == -1);
  CHECK(spaciousfs_pwrite(path, src, INT64_MAX, 1) == -1);
  CHECK(sf_lookup_path(path) == -1);
  CHECK(spaciousfs_write(path, src, sizeof(large)) == 0);
  CHECK(used_data() == baseline + 17);
  CHECK(spaciousfs_write(path, src, direct + 1) == 0);
  remount();
  CHECK(used_data() == baseline + SF_INODE_DIRECT + 2);
  CHECK(sf_inode_block(sf_lookup_path(path), SF_INODE_DIRECT + 1) == 0);
  CHECK(spaciousfs_read(path, dst, sizeof(readback)) == direct + 1);
  CHECK(memcmp(large, readback, direct + 1) == 0);
  CHECK(spaciousfs_write(path, src, 4100) == 0);
  CHECK(used_data() == baseline + 2);
  CHECK(spaciousfs_pwrite(path, cstr("A"), 1, 0) == 1);
  CHECK(spaciousfs_pwrite(path, 0, 0, 9000) == 0);
  remount();
  CHECK(spaciousfs_read(path, dst, sizeof(readback)) == 4100);
  CHECK(readback[0] == 'A' && memcmp(large + 1, readback + 1, 4099) == 0);
  CHECK(load64(sf_inode_addr(sf_lookup_path(path)) + SF_IN_INDIRECT) == 0);
  CHECK(sf_inode_block(sf_lookup_path(path), 2) == 0);
  CHECK(spaciousfs_pwrite(path, cstr("B"), 1, 9000) == 1);
  CHECK(spaciousfs_read(path, dst, sizeof(readback)) == 9001);
  for (int i = 4100; i < 9000; i++) CHECK(readback[i] == 0);
  CHECK(readback[9000] == 'B');
  CHECK(spaciousfs_write(path, cstr("ok"), 2) == 0);
  CHECK(used_data() == baseline);
  CHECK(spaciousfs_read(path, dst, sizeof(readback)) == 2 && memcmp(readback, "ok", 2) == 0);
  CHECK(spaciousfs_write(path, src, sizeof(large)) == 0);
  CHECK(spaciousfs_write(path, 0, 0) == 0);
  remount();
  CHECK(used_data() == baseline);
  CHECK(spaciousfs_read(path, dst, sizeof(readback)) == 0);

  // One spare block cannot cover both the next data block and its table.
  memset(disk, 0, sizeof(disk));
  reset_ram(1);
  spaciousfs_init();
  CHECK(sf_do_format(2, 256) == -1);
  CHECK(sf_do_format(34, 256) == 0);
  CHECK(spaciousfs_write(path, src, direct) == 0);
  memset(large, 0xaa, sizeof(large));
  CHECK(spaciousfs_write(path, src, direct + 1) == -1);
  remount();
  CHECK(used_data() == 1 + SF_INODE_DIRECT);
  CHECK(spaciousfs_read(path, dst, sizeof(readback)) == direct);
  memset(large, 0x5a, sizeof(large));
  CHECK(memcmp(readback, large, direct) == 0);
  fail_write = 1;
  CHECK(spaciousfs_pwrite(path, cstr("X"), 1, 0) == -1);
  CHECK(sf_disk_ready == 0);
  fail_write = 0;
  fail_read_lba = load64(sf_super + SF_SB_BITMAP_START) * SF_SECTORS_PER_BLOCK;
  reset_ram(1);
  spaciousfs_init();
  CHECK(sf_disk_ready == 0);
  fail_read_lba = load64(sf_super + SF_SB_INODE_TABLE_START) * SF_SECTORS_PER_BLOCK;
  reset_ram(1);
  spaciousfs_init();
  CHECK(sf_disk_ready == 0);

  if (failures) { fprintf(stderr, "FAIL: %d SpaciousFS ops assertions\n", failures); return 1; }
  puts("PASS: SpaciousFS CRUD, positional writes, shrink/reclaim, ENOSPC, listing, rename/rmdir and NVMe remount verified");
  return 0;
}
'''

if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="space-spaciousfs-ops-") as temp:
        path = Path(temp)
        (path / "fixture.c").write_text(c_source)
        subprocess.run([
            os.environ.get("CC", "cc"), "-std=c11", "-O0",
            "-Werror=implicit-function-declaration",
            str(path / "fixture.c"), "-o", str(path / "fixture"),
        ], check=True)
        subprocess.run([str(path / "fixture")], check=True)
