# NSInputStream file reads

`input-stream.macho {atlas|cover} [relative]` uses `+[NSInputStream inputStreamWithFileAtPath:]` to open two independent streams for one regular file. Each reads all eight bytes, including NUL and high-bit bytes. Reads alternate between Objective-C and CoreFoundation on the same cursor, accept short reads, and require a zero-byte result at EOF. Each API observes the other's open, EOF and close status. Closing the first stream cannot disturb the second. The client balances `CFRetain` with `-release` and `-retain` with `CFRelease`; it does not query retain counts or claim to observe final deallocation.

| Argument | File | Expected hex bytes |
| --- | --- | --- |
| `atlas` | `Atlas.bin` | `41 54 00 ff 81 4c 41 53` |
| `cover` | `Cover.map` | `43 4f 92 56 45 52 00 fe` |

Closing the first stream before opening it leaves its status `NotOpen`. After `-open` succeeds, a second open through `CFReadStreamOpen` returns false. `-hasBytesAvailable` must be false before open and true after open. Reading the eighth byte does not clear availability: it becomes false after a subsequent read returns zero.

Only the requested file should be visible. The factory must return a `NotOpen` stream for the missing sibling. Its `-open` must set `NSStreamStatusError`, and `CFReadStreamGetError` must report `kCFStreamErrorDomainPOSIX` and `ENOENT` both before and after `-close`. The client does not read an unopened, failed or closed stream. Success prints `NSInputStream: PASS` and exits 0. An unavailable requested file exits 2; an unexpectedly accessible sibling or a wrong sibling error exits 3. Neither prints a client line. Invalid arguments exit 64.

## Space

Use the existing `Reader.app` bundle setup from `scripts/check-foreign-syscalls.sh`. Copy `input-stream.macho` to `Contents/MacOS/Reader`. From the repo root, generate both host-side candidates:

```sh
bash fixtures/darwin-resource-path/resources.sh "$bundle/Contents/Resources" both
```

Package the usual `"${foundation[@]}"` providers and `"29:$BUILD_DIR/corefoundation.bin"`. Select **one** resource, not both; `Credits.txt` from the generator is not needed. The client opens absolute paths under `/Applications/Reader.app/Contents/Resources`.

| Packager option | `darwinrun stream` arguments in launch order | Expected exits |
| --- | --- | --- |
| `--bundle-resource Atlas.bin` | `atlas`, `cover`, `atlas` | 0, 2, 0 |
| `--bundle-resource Cover.map` | `cover`, `atlas`, `cover` | 0, 2, 0 |

## Native macOS

From the repo root on Intel macOS or Apple silicon with Rosetta, stage only the selected file in each tree. `relative` changes the paths, not the assertions. No write to `/Applications` is required.

```sh
(
  set -eu
  client="$PWD/fixtures/darwin-input-stream/input-stream.macho"
  resources="$PWD/fixtures/darwin-resource-path/resources.sh"
  stage=$(mktemp -d); trap 'rm -rf "$stage"' EXIT
  for mode in atlas cover; do
    other=atlas; if [ "$mode" = atlas ]; then other=cover; fi
    bash "$resources" "$stage/$mode" "$mode"
    (cd "$stage/$mode"
     "$client" "$mode" relative
     rc=0; "$client" "$other" relative || rc=$?; test "$rc" -eq 2
     "$client" "$mode" relative)
  done
)
```

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [pinned macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect). The script compares its x86_64 PIE with the fixture byte-for-byte.

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/input-stream/fixture-rebuilt
bash fixtures/darwin-input-stream/rebuild.sh "$sdk" "$out"
llvm-nm-19 -um "$out/input-stream.macho"
```

The SDK binds the `NSInputStream` class reference **from CoreFoundation**, along with the constant-string class reference, `CFReadStream{GetStatus,GetError,Open,Read,Close}`, `CFRetain` and `CFRelease`. The only other imports are `objc_msgSend`, `puts`, `strcmp` and `dyld_stub_binder`. There is no POSIX file I/O fallback.
