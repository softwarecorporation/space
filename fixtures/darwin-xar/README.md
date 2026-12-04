# Read-only Darwin XAR probe

`read.macho` imports eight functions from the macOS 10.12 SDK's
`/usr/lib/libxar.1.dylib`: open/close, iterator new/free, file first/next,
`xar_get_path` and `xar_prop_get`. Its only other dependency is libSystem.
It reads the table of contents (TOC); it does not extract payloads, check
signatures or run archived code.

## Build and package

From the repository root, use Debian Clang/LLD 19.1.7 and the
[pinned SDK](../darwin-cli/README.md#rebuild-and-check). The SDK is a build
input only. The rebuild compares the executable byte-for-byte with the fixture
(SHA-256 `120de06bf37a98f44e80d46294216f1ffb89297dd073f5fce7f62fb05097f69e`).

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
--bundle-resource BadTOC.xar`. Do not package `Absent.xar`.

`Good.xar` contains `Greeting` (21 bytes). `Pair.xar` also contains `Reply`
(4 bytes). Both are ordinary unsigned v1 archives with fixed names, contents
and mode, no host timestamps and a SHA-1 checksum of their zlib-compressed
TOC. `BadTOC.xar` is a copy of `Good.xar` with only the low bit of the first
stored TOC digest byte flipped. With zlib 1.3.1, `cmp -l Good.xar BadTOC.xar`
reports a single difference at byte 337 (1-based). `bsdtar -tvf` lists both
valid fixtures and reports `Sumcheck error` for the damaged one.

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
