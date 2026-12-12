# Selected application metadata

`scripts/check-foreign-syscalls.sh` runs the x86-64 SDK client as `Reader.app`.
`MDItemCreateWithURL` accepts the default allocator and existing read-only
package nodes. It snapshots whether a directory is the application root by
matching the loader's executable path against that exact directory followed
by `/Contents/MacOS/` and a single basename. URL directory hints do not
determine the answer. The item owns no file descriptor, URL or host index.

`MDItemCopyAttributes` accepts up to six string keys. Only the application
root has a known content type (`com.apple.application-bundle`). As specified
in `MDItem.h`, unavailable or unrequested attributes are omitted from the
returned dictionary. No extension-based type inference is attempted. The
dictionary supports CF type, retain, release and value lookup, not Objective-C
dictionary messaging. CoreFoundation's MDI1 contract recognizes the two
immortal strings, the item and the independent immutable dictionary.

The client releases the input array and item before lookup, then retains the
value across dictionary release. It repeats the query 80 times, more than
the 64 guest CF slots. It checks equal strings from separate sources, unknown
and unrequested keys, a selected file and directory, an omitted sibling and
an HTTPS URL. A second boot removes the selected file. Missing MDI1 or CSV6
markers must prevent entry, rather than failing inside the client.

Rebuild with Clang/LLD 19 and the [macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check):

```sh
b=.amp/in/orb-backup
bash fixtures/darwin-mditem/rebuild.sh "$b/apple-cli/apple-sdks/MacOSX10.12.sdk" "$b/md-run/fixture"
llvm-objdump-19 --macho --bind --lazy-bind "$b/md-run/fixture/metadata.macho"
```
