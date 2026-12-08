# Read-only Darwin XAR probe

`read.macho` imports twelve functions from the macOS 10.12 SDK's
`/usr/lib/libxar.1.dylib`: open/close, iterator new/free, file first/next,
`xar_get_path`, `xar_prop_get`, `xar_subdoc_first`, `xar_subdoc_next`,
`xar_subdoc_name` and `xar_subdoc_prop_get`. Its only other dependency is libSystem.
It reads the table of contents (TOC); it does not extract payloads, check
signatures or run archived code. The four subdoc calls follow the read loop in
[Sparkle](https://github.com/sparkle-project/Sparkle/blob/945968a0ef19fb9ea87a0864468a67890ee233d7/Sparkle/SUBinaryDeltaApply.m#L48-L82),
but the probe reads ordinary catalog metadata, not a software update.

## Build and package

From the repository root, use Debian Clang/LLD 19.1.7 and the
[pinned SDK](../darwin-cli/README.md#rebuild-and-check). The SDK is a build
input only. The rebuild compares the executable byte-for-byte with the fixture
(13,576 bytes; SHA-256 `f034fa42f9e312e58525efe8c97918706667f5d14255efe751d3bbe9c5ddcd6e`).

```bash
fixture=fixtures/darwin-xar
work=$PWD/.amp/in/orb-backup/xar-fixture
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
bash "$fixture/rebuild.sh" "$sdk" "$work/build"
llvm-objdump-19 --macho --section-headers --dylibs-used --bind --rebase --lazy-bind "$work/build/read.macho"
bundle=$work/Reader.app
mkdir -p "$bundle/Contents/MacOS"
cp "$fixture/read.macho" "$bundle/Contents/MacOS/Reader"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Reader</string></dict></plist>' > "$bundle/Contents/Info.plist"
python3 "$fixture/resources.py" "$bundle/Contents/Resources"
```

Package `Reader.app` as `xar`, with the guest providers for libSystem and
libxar and `--bundle-resource Good.xar --bundle-resource Pair.xar
--bundle-resource BadTOC.xar --bundle-resource Metadata.xar
--bundle-resource Nested.xar`. Do not package `Absent.xar`.

`Good.xar` contains `Greeting` (21 bytes). `Pair.xar` also contains `Reply`
(4 bytes). Both are ordinary unsigned v1 archives with fixed names, contents
and mode, no host timestamps and a SHA-1 checksum of their zlib-compressed
TOC. `BadTOC.xar` is a copy of `Good.xar` with only the low bit of the first
stored TOC digest byte flipped. With zlib 1.3.1, `cmp -l Good.xar BadTOC.xar`
reports a single difference at byte 337 (1-based). `bsdtar -tvf` lists both
valid fixtures and reports `Sumcheck error` for the damaged one.

`Metadata.xar` adds two named subdocs to `Pair.xar`. Following Apple's
[archive writer](https://github.com/apple-oss-distributions/xar/blob/3efbc308e3699a4ab8258fd769f5853bae91a2dc/xar/lib/archive.c#L1682-L1695)
and [subdoc writer](https://github.com/apple-oss-distributions/xar/blob/3efbc308e3699a4ab8258fd769f5853bae91a2dc/xar/lib/subdoc.c#L160-L173),
each `<subdoc subdoc_name="…">` is a direct child of `<xar>`, before `<toc>`.
`Nested.xar` changes only the shape of one property, from `<year>2026</year>`
to `<year><number>2026</number></year>`, then regenerates the compressed TOC,
lengths and digest. Both archives list the same two files with `bsdtar -tvf`.
Refusing nested properties is a limit of the Space provider, not a XAR format rule.

| zlib 1.3.1 resource | SHA-256 |
| --- | --- |
| `Metadata.xar` | `f6b2a89998e6da73a5699903f9d1de6247fe50370e80d047ed7aa6be1ff9ab8c` |
| `Nested.xar` | `5bf1df4f2630210efcf7b45c880a6ef11daa3b9a30acc3450654bd6f08252af4` |

## Expected guest commands

```text
space> darwinrun xar one /Applications/Reader.app/Contents/Resources/Good.xar
xar Greeting twice
darwin: process exit 0
space> darwinrun xar pair /Applications/Reader.app/Contents/Resources/Pair.xar
xar Greeting and Reply twice
darwin: process exit 0
space> darwinrun xar bad /Applications/Reader.app/Contents/Resources/BadTOC.xar
xar bad digest refused
darwin: process exit 0
space> darwinrun xar missing /Applications/Reader.app/Contents/Resources/Absent.xar
xar missing refused
darwin: process exit 0
```

Each valid run opens the archive, enumerates the exact set of paths (neither
duplicates nor extra entries, in either order), checks the `name`, `type` and
`data/size` strings for each, frees the caller-owned path, frees the iterator
and closes the archive. It repeats the entire operation in the same process.
`bad` requires a readable `xar!` header before it tests `xar_open == NULL`;
`missing` requires `open` to fail with `ENOENT` before the same libxar check.
No undocumented libxar errno for a digest mismatch is assumed.

Crossed controls below must print **no probe success line**:

```text
space> darwinrun xar one /Applications/Reader.app/Contents/Resources/BadTOC.xar
darwin: process exit 2
space> darwinrun xar one /Applications/Reader.app/Contents/Resources/Pair.xar
darwin: process exit 4
space> darwinrun xar pair /Applications/Reader.app/Contents/Resources/Good.xar
darwin: process exit 6
space> darwinrun xar bad /Applications/Reader.app/Contents/Resources/Absent.xar
darwin: process exit 8
space> darwinrun xar bad /Applications/Reader.app/Contents/Resources/Good.xar
darwin: process exit 9
```

## Subdoc run and relaunch

Use the `run_linked` helper and provider variables from `scripts/check-foreign-syscalls.sh`:

```bash
resources=/Applications/Reader.app/Contents/Resources
run_linked xar-subdocs "$bundle" "darwinrun xar subdocs $resources/Metadata.xar\ndarwinrun xar nested $resources/Nested.xar\ndarwinrun xar subdocs $resources/Metadata.xar\ndarwinrun xar subdocs $resources/Pair.xar\ndarwinrun xar nested $resources/Metadata.xar\n" \
  "$libsystem" "37:$BUILD_DIR/xar.bin" --bundle-resource Metadata.xar --bundle-resource Nested.xar --bundle-resource Pair.xar
```

Each `subdocs` launch opens twice. Both times it requires exactly `catalog` and
`edition` (either order), checks both values of `title`, and confirms `year`
and `language` are visible only on their own subdoc. A missing property must
return −1 **and** clear the previous value, as in upstream
[`xar_prop_get`](https://github.com/apple-oss-distributions/xar/blob/3efbc308e3699a4ab8258fd769f5853bae91a2dc/xar/lib/filetree.c#L660-L670).
Names and property values are borrowed. The same open handle must still support
ordinary file iteration. `nested` requires a readable XAR header before checking
refusal. The two crossed commands must not print a success line: `Pair.xar` has
the right files but no subdocs, and the provider must accept `Metadata.xar`.

Expected `grep -E '^xar |^darwin: process exit' "$SERIAL_LOG"` output:

```text
xar catalog and edition, Greeting and Reply twice
darwin: process exit 0
xar nested subdoc refused
darwin: process exit 0
xar catalog and edition, Greeting and Reply twice
darwin: process exit 0
darwin: process exit 11
darwin: process exit 9
```

## Two archives on separate dispatch threads

`worker-read.macho Good.xar Metadata.xar` takes two resource paths, in that
order, without a mode argument. Main opens `Good.xar`. A global-queue worker
opens `Metadata.xar`, reads the first file and subdoc, and signals main. Main
checks that its archive has just `Greeting` (size `21`) and no subdocs, then
closes it. Only then does the worker recheck its borrowed file name and size
and subdoc name and title, look up another property on the held subdoc, and
finish both enumerations. It requires exactly `Greeting` and `Reply` and
exactly `catalog` and `edition`, without assuming iteration order. The only
success output is `xar worker archives: PASS` followed by a newline. Swapping
the paths or supplying `Pair.xar` instead of `Metadata.xar` must fail without
printing that line.

Rebuild from the repository root with the same SDK and tools as `read.macho`:

```bash
fixture=fixtures/darwin-xar
work=$PWD/.amp/in/orb-backup/xar-worker-fixture
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
bash "$fixture/rebuild-worker-read.sh" "$sdk" "$work/build"
```

The script compares the rebuilt x86_64 Mach-O with the fixture (13,680 bytes;
SHA-256 `d0957f47b0da5dcccc4fc1d034dade6c97406316a19946b562d24b3b552733e7`).
It links only libxar and libSystem; the handshakes are lock-free C11 atomics.
