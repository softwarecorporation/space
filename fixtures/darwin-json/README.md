# Foundation JSON data methods

`client.macho` is a thin x86_64 macOS 10.12 SDK executable. Run these modes on Intel macOS or Apple silicon with Rosetta:

```sh
for mode in authored roundtrip encodings numbers fragments malformed defaults-read defaults-write; do
  ./fixtures/darwin-json/client.macho "$mode" || exit "$?"
done
```

Each mode should print `Foundation JSON: PASS` and exit 0. `authored` builds a mutable array and literal dictionary, writes pretty JSON, then reads it back. `roundtrip` reads nested values, enumerates the returned array, checks a quoted key and a length-delimited string containing NUL, tab, newline, backslash, quote, slash and a surrogate pair, then repeats the checks for compact and pretty output. `encodings` reads non-ASCII UTF-16 and UTF-32 in both byte orders with and without BOMs. `numbers` distinguishes boolean tokens from numbers and checks integer and floating-point round trips. `malformed` checks a Cocoa 3840 error, description and CFError bridge, and repeats each failure without an error pointer.

`fragments` uses the SDK's `NSJSONReadingAllowFragments` (`1UL << 2`). As specified by `NSJSONSerialization.h`, this permits a top-level value other than an array or dictionary; it does not require one. The client checks an escaped string, integer, exponent, both booleans, null, an array and a dictionary. Without the option it expects scalar roots to fail. The parser must still consume one complete value: trailing JSON whitespace is legal, a second value or garbage is not.

On Space run `darwinrun json MODE` with this executable as boot record 20. The additional `space-limits` mode checks refusal of an over-capacity collection, excessive depth, a reference cycle, a non-finite number and a **write** root fragment. It also checks unsupported read options (including a mixed mask) and trailing NUL plus junk. It checks UTF-32LE with a BOM: Space reads it, but macOS 27.2 returned nil for that input. The common `encodings` mode covers the other seven byte-order and BOM combinations. Do not run `space-limits` as a macOS compatibility check: Apple's writer may raise an invalid-argument exception; Space returns nil with an optional NSError.

`defaults-read` parses 1,368 bytes of compact JSON and writes the graph as pretty JSON. `defaults-write` builds a mutable array of dictionaries, writes it, then decodes that output in the same activation. Both check the order, both keys and all 36 values against the 18 default pairs from [Spectacle 1.2](https://github.com/eczarny/spectacle/blob/eacf5bb6499257c83e03f51660f38106af8ee914/Spectacle/Sources/SpectacleDefaultShortcutHelpers.m). Space writes 1,693 bytes; the client does not require macOS to use the same whitespace or dictionary key order.

`defaults-file` writes the 1,368-byte compact form to a new guest `/tmp/Shortcuts.json`, closes the descriptor and discards the source rows. It reopens the file, reads its bytes into fresh storage, unlinks it, and decodes and checks all 18 pairs again. This tests the guest scratch filesystem, not persistence between activations or Spectacle's Application Support URL.

The Space-only `space-bytes` mode checks CFData creation and compact JSON output at exactly 3,840 bytes and refusal at 3,841. It also parses the full-size CFData as a whitespace-padded empty array. `space-limits` checks that parsing 33 array elements returns nil and Cocoa error 3840, then parses 32 successfully.

Rebuild and compare the fixture with Clang/LLD 19 and the pinned SDK:

```sh
b=.amp/in/orb-backup
bash fixtures/darwin-json/rebuild.sh "$b/apple-cli/apple-sdks/MacOSX10.12.sdk" "$b/json-rebuilt"
```

The provider implements the two data selectors only, with reading options `0` or `NSJSONReadingAllowFragments` and writing options `0` or `NSJSONWritingPrettyPrinted`. Unlike macOS, Space does not implement mutable-container or mutable-leaf reads; any unsupported bit returns nil and an optional NSError. Input and output are bounded by the existing CFData heap (3,840 bytes), eight container levels, available guest allocations, 32 elements per array and 16 members per parsed object. CF booleans and null are the shared singletons. Fractional numbers use finite binary64; output uses its exact decimal value, not a shortest-decimal formatter. Duplicate object keys follow the existing immutable dictionary constructor (first equal key wins). The fixture does not launch an application.
