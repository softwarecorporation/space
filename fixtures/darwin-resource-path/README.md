# Main-bundle resource lookup

`resource-path.macho {atlas|cover} [absolute-resources-directory]` calls
`-[NSBundle pathForResource:ofType:]` on the main bundle. Its executable name
inside the bundle is `Reader`. It never uses `argv[0]` to locate resources.
The optional directory is an independent expectation, not a lookup input.

Both images expose `Credits.txt`. The `atlas` image also exposes `Atlas.bin`;
the `cover` image exposes `Cover.map` instead. The client checks the selected
file by name plus type, then by full filename with nil and empty extensions.
It looks up `Credits.txt`, the omitted sibling, a nonexistent basename, and
the selected basename with the wrong extension. Only after those lookups does
it ask all four successful NSString results for their values again. It opens
the two distinct paths and compares all eight bytes and EOF for each file.
It also decodes `Credits.txt` through NSString, checks the exact C-string
capacity including the terminator, and distinguishes invalid UTF-8 in the
binary resource from an absent file using Cocoa's error domain and codes.

## Run the same binary on macOS

On Intel macOS or Apple silicon with Rosetta:

```sh
bash fixtures/darwin-resource-path/check-native.sh
```

The script creates two disposable `Reader.app` bundles, stages only the
selected files in each, runs the copied executable directly, and passes its
physical `Contents/Resources` path as the second argument. Nothing is
installed in `/Applications`. Each bundle runs the matching mode, the wrong
mode (exit 2), then the matching mode again. Expect four `NSBundle resource
paths: PASS` lines and script exit 0.

## Space regression gate

Run `IN=/path/to/source-built/in bash scripts/check-foreign-syscalls.sh`.
Both siblings are present on the packaging host. Each `Reader.app` image
gets `--bundle-resource Credits.txt` and **one** of `--bundle-resource
Atlas.bin` or `--bundle-resource Cover.map`. For `Atlas.bin` the guest runs
`darwinrun alias atlas`, `darwinrun alias cover`, `darwinrun again atlas`;
for `Cover.map` the modes are reversed. Both transcripts require exits 0, 2,
0 and a return to the shell. A pass marker is required on each exit 0.

Client exits: 1 = no main bundle; 2–4 = selected path from split, nil or
empty extension; 5 = credits path; 6–8 = omitted, unknown or mismatched
lookup returned an object; 9 = an earlier result changed; 10–11 = selected
or credits bytes/EOF/read/close; 12 = output error; 13 = text contents or
capacity; 14–15 = invalid or missing file error; 64 = usage.

The SDK client's `plist` modes send `initWithContentsOfFile:` to an allocated
NSDictionary. Two images select the same `Settings.plist` path with opposite
Boolean values and different ordered strings. Both register the dictionary
with NSUserDefaults and release it; the registered Boolean and non-nil empty
array must remain readable. A retained array must survive the dictionary's
release, and a retained string must survive the array's release. Other images omit
the file, truncate the closing tag, or repeat a key. All require nil, not a
partial dictionary. `recycle` loads and releases twelve dictionaries in one
process, exceeding the CF string pool's capacity in total without exhausting
it or the object arena for empty arrays. The gate stages only synthetic data.

`list.macho DIRECTORY EXTENSION COUNT CHECKSUM` exercises the plural instance
method. `-` means nil. The client retains the returned array across pool drain,
fast-enumerates it, opens each absolute path, and reads it to EOF. Its checksum
is the unsigned 32-bit sum of per-file FNV-1a hashes of the UTF-8 path, a zero
byte and the contents. One retained string must survive release of the array.
The gate varies directory and extension and checks exact membership, alternate
case, nested and similarly named directories, unselected files, no matches,
and attempts to escape. It runs under plain and XML Foundation.

## Rebuild and inspect

From the repository root, with Clang and LLD 19 and the macOS 10.12 SDK:

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-resource-path/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/resource-path-rebuilt"
llvm-nm-19 -um "$work/resource-path-rebuilt/resource-path.macho"
```

The script compares the rebuilt executable byte-for-byte against the fixture.
