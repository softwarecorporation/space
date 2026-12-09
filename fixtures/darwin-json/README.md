# Foundation JSON data methods

`client.macho` is a thin x86_64 macOS 10.12 SDK executable. Run these modes on Intel macOS or Apple silicon with Rosetta:

```sh
for mode in authored roundtrip encodings numbers malformed; do
  ./fixtures/darwin-json/client.macho "$mode" || exit "$?"
done
```

Each mode should print `Foundation JSON: PASS` and exit 0. `authored` builds a mutable array and literal dictionary, writes pretty JSON, then reads it back. `roundtrip` reads nested values, enumerates the returned array, checks a quoted key and a length-delimited string containing NUL, tab, newline, backslash, quote, slash and a surrogate pair, then repeats the checks for compact and pretty output. `encodings` reads non-ASCII UTF-16 and UTF-32 in both byte orders with and without BOMs. `numbers` distinguishes boolean tokens from numbers and checks integer and floating-point round trips. `malformed` checks a Cocoa 3840 error, description and CFError bridge, and repeats each failure without an error pointer.

On Space run `darwinrun json MODE` with this executable as boot record 20. The additional `space-limits` mode checks refusal of an over-capacity collection, excessive depth, a reference cycle, a non-finite number and a root fragment. It also checks UTF-32LE with a BOM: Space reads it, but macOS 27.2 returned nil for that input. The common `encodings` mode covers the other seven byte-order and BOM combinations. Do not run `space-limits` as a macOS compatibility check: Apple's writer may raise an invalid-argument exception; Space returns nil with an optional NSError.

Rebuild and compare the fixture with Clang/LLD 19 and the pinned SDK:

```sh
b=.amp/in/orb-backup
bash fixtures/darwin-json/rebuild.sh "$b/apple-cli/apple-sdks/MacOSX10.12.sdk" "$b/json-rebuilt"
```

The provider implements the two data selectors only, with reading options `0` and writing options `0` or `NSJSONWritingPrettyPrinted`. Input and output are bounded by the existing CFData heap (3,840 bytes), eight container levels, available guest allocations and sixteen parsed members per container. CF booleans and null are the shared singletons. Fractional numbers use finite binary64; output uses its exact decimal value, not a shortest-decimal formatter. Duplicate object keys follow the existing immutable dictionary constructor (first equal key wins). The fixture does not test filesystem storage or launch any application.
