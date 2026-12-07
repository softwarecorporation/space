# Darwin default rune locale

Run the checked-in x86_64 executable against the Mac's own libSystem. On Apple silicon this requires Rosetta. From this directory:

```sh
arch -x86_64 ./rune-locale.macho >native.txt && diff -u expected.txt native.txt
```

The client prints its observed fingerprint **before** checking the tables. `expected.txt` is an independent prediction from [Apple's Libc initializer](https://github.com/apple-oss-distributions/Libc/blob/337e89574a59b5259d3c953a425bbd3bb2ffff04/locale/FreeBSD/table.c#L47), not output copied from Space. A matching native transcript and zero exit confirm the prediction for that Mac.

The 64-bit FNV-1a input is 3,136 bytes from the imported 3,208-byte SDK `_RuneLocale`, in declaration order: both complete character arrays (including trailing zeros), the invalid rune, all three 256-entry tables, the three extension range counts, variable length and character-class count. Integers use x86_64 little-endian representation. Pointers and compiler padding are excluded. The test does not call or dereference any locale callbacks or extended ranges.

For every byte the client also checks SDK `isdigit` and `isxdigit` inlines, then independently derives the full expected classification word (including the hex digit value) and both case mappings. High bytes must have zero classification and identity maps. Status 2 means a classification/value mismatch, 3 or 4 a lower/upper map mismatch, 5 a header predicate mismatch, and 1 an output failure. A metadata-only mismatch changes the fingerprint even if the byte checks pass: compare the **whole output**, not just the exit status.

Rebuild in the orb, from the repository root:

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-rune-locale/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/rune-locale"
```

The rebuild verifies exact binary identity, the sole library (`/usr/lib/libSystem.B.dylib`), and the imports: `__DefaultRuneLocale` through its GOT slot, `_puts` for output, and `dyld_stub_binder`. No ctype function, locale helper, or `_CurrentRuneLocale` needs to resolve.
