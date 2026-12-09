# Darwin bzip2 bundle reader

`bzip2.macho` is a thin x86_64 macOS CLI linked against the stock SDK. It
calls the three libbz2 read functions imported by Spectacle's Sparkle. It does
not run Sparkle, apply a delta, or require files from an Apple app.

## Package and run

From the repository root, make a standalone probe bundle:

```bash
fixture=fixtures/darwin-bzip2
work=$PWD/.amp/in/orb-backup/apple-cli/bzip2-test
bundle=$work/B.app
mkdir -p "$bundle/Contents/MacOS"
cp "$fixture/bzip2.macho" "$bundle/Contents/MacOS/Probe"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Probe</string></dict></plist>' > "$bundle/Contents/Info.plist"
python3 "$fixture/resources.py" "$bundle/Contents/Resources"
```

Select the bundle as the Darwin executable. Pass `--bundle-resource Valid.bz2
--bundle-resource Short.bz2 --bundle-resource BadCRC.bz2` to the packager and
supply the guest's libSystem and libbz2 implementations. Do not package SDK
libraries. In one boot, pass `(argv[0], mode, absolute_resource_path)` to the
probe. Expected guest transcript:

```text
space> darwinrun bz v /Applications/B.app/Contents/Resources/Valid.bz2
bzip2 bytes and reopen ok
darwin: process exit 0
space> darwinrun bz t /Applications/B.app/Contents/Resources/Short.bz2
bzip2 truncated rejected
darwin: process exit 0
space> darwinrun bz c /Applications/B.app/Contents/Resources/BadCRC.bz2
bzip2 corrupt rejected
darwin: process exit 0
```

The valid input decompresses to bytes `ff fe … 01 00 53`. The probe checks
each byte and the exact length (257), not just equality between two reads.
The first pass requests 31 bytes per `BZ2_bzRead`; the last call must report
`BZ_STREAM_END`. After closing and reopening the file, the probe reads the
first three **compressed** bytes with `fread` and passes them as `unused` to
`BZ2_bzReadOpen`. It checks the full output again in 23-byte chunks.

`Short.bz2` is missing its last six bytes; `BadCRC.bz2` has an altered block
CRC and an intact stream header. Modes `t` and `c` require `BZ_UNEXPECTED_EOF`
and `BZ_DATA_ERROR` respectively from `BZ2_bzRead`. No return count or bytes
are assumed valid on an error. All three cases require `BZ2_bzReadClose` to
set `BZ_OK` and `fclose` to succeed before printing. For a negative control,
run `v` on `BadCRC.bz2`: expect no probe output and exit 5. A well-formed
stream with different bytes of the same length must exit 7 in `v` mode.

## Rebuild and check

Use Debian Clang and LLD 19.1.7 and the [pinned macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check).
The SDK provides `bzlib.h`; if absent, `rebuild.sh` checks the header from the
bzip2 checkout selected by `BZIP2_DIR` (revision
`6a8690fc8d26c815e798c588f796eabe9d684cf0`). It does not compile any bzip2
implementation into the Mach-O.

```bash
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
bash "$fixture/rebuild.sh" "$sdk" "$work/build"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/build/bzip2.macho"
```

The script compares the new file to the included executable (12,896 bytes,
SHA-256 `630c7007004dc08e0308ff8077b2f7b02300e2c6c7b475d4ed99e6873afd71ea`).
The only dylibs are `/usr/lib/libbz2.1.0.dylib` (`_BZ2_bzReadOpen`,
`_BZ2_bzRead`, `_BZ2_bzReadClose`) and `/usr/lib/libSystem.B.dylib` (`_fopen`,
`_fread`, `_fclose`, `_puts`, `dyld_stub_binder`).

For a fast reference run on Linux with the libbz2 development package, use
the same source and generated files. This tests the checks, not the Darwin ABI:

```bash
cc -O2 -Wall -Wextra -Werror "$fixture/bzip2.c" -lbz2 -o "$work/host-probe"
d=$bundle/Contents/Resources
"$work/host-probe" v "$d/Valid.bz2"
"$work/host-probe" t "$d/Short.bz2"
"$work/host-probe" c "$d/BadCRC.bz2"
```

## Concurrent reader probe

`worker-bzip2.macho` takes two paths, in order: `Valid.bz2` and `Worker.bz2`.
Main decodes 31 bytes on its own `FILE` before submitting a block to the
default global dispatch queue. The worker opens the second file, decodes 31
bytes, and waits. Main then finishes and closes its stream and file before the
worker reads the remaining 490 bytes. A release/acquire handshake enforces
this order; an inline block cannot return. Both readers check every byte,
exact length, `BZ_STREAM_END`, and both closes. The level-1 stream uses the
normal decoder; the level-9 stream uses `small=1` to fit both decoders in the
4 MiB workspace. Its byte at offset `i` is `(73*i + 19) % 256`.

```bash
export BZIP2_DIR=.amp/in/orb-backup/stdio-release/bzip2
bash "$fixture/rebuild-worker-bzip2.sh" "$sdk" "$work/worker-build"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/worker-build/worker-bzip2.macho"
```

For a guest run, select this executable and package `--bundle-resource Valid.bz2
--bundle-resource Worker.bz2`. On macOS, run `worker-bzip2.macho "$d/Valid.bz2"
"$d/Worker.bz2"` directly. Success prints `bzip2 worker readers: PASS` and
exits 0; supplying `Valid.bz2` twice must exit nonzero without printing.

## Compressed XML on a Foundation worker

`xml-bzip2.macho` uses the same three libbz2 imports as Sparkle. Main reads
`Main.xml.bz2` and a dispatch worker reads `Worker.xml.bz2`. Both streams
must produce their first four bytes before either reads to `BZ_STREAM_END`.
Each closes its own stream and file and passes its decoded bytes to
`NSXMLDocument`. Both documents must be live when the XPath queries start.
Main expects `/feed/main` and the worker expects `/feed/worker`.

Append `xml` to the rebuild command above to build both clients with an SDK
that includes Foundation and libobjc. With Expat and bzip2
configured, the foreign syscall gate runs the XML client with both resources,
then passes `Main.xml.bz2` twice (exit 4: no worker node), then repeats the
successful launch. An unmarked bzip2 provider refuses the worker before entry.
The test uses only packaged files; it does not download or install an update.
