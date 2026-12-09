# CoreServices UTI string globals

In [`-[SUHost icon]`](https://github.com/sparkle-project/Sparkle/blob/945968a0ef19fb9ea87a0864468a67890ee233d7/Sparkle/SUHost.m#L169-L174),
Sparkle falls back to `kUTTypeApplication` for the main bundle and `kUTTypeBundle`
otherwise. The release's x86_64 code selects a GOT entry, loads the pointer from
the exported variable and calls `objc_retain` before `iconForFileType:`. Neither
symbol is a function or a query about the file. The macOS 10.12 SDK's
`UTCoreTypes.h` gives their values as `com.apple.application` and `com.apple.bundle`;
the former is **not** `com.apple.application-bundle`.

The [SDK client](types.m) retains each global with CoreFoundation and Objective-C,
releases each owning reference, and checks the string's NSString length, UTF-8
bytes, and CF conversion with a too-short and an exact buffer. It independently
checks that `FSPathMakeRef` resolves the selected file but not an omitted sibling.
It does not classify either path or ask for an icon. `worker.macho` repeats the
same checks on a dispatch worker; an inline callback cannot pass its handoff.

From the repository root, rebuild both binaries with Clang/LLD 19.1.7:

```sh
work=.amp/in/orb-backup
bash fixtures/darwin-uti/rebuild.sh "$work/apple-cli/apple-sdks/MacOSX10.12.sdk" "$work/uti-sparkle/rebuild"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/uti-sparkle/rebuild/worker.macho"
```

The rebuild checks the `__got` binds to CoreServices (ordinal 2 here, 14 in
Sparkle), then compares the entire executables byte-for-byte. The foreign syscall
gate boots `types.macho` twice and refuses a CoreFoundation image lacking `UTI1`.
With `EXPAT_DIR` set it also boots `worker.macho` with worker-capable XML
Foundation and checks refusal with the six-export CoreServices profile or a
mismatched marker. The six-export `CSV1` profile still serves FSRef-only workers.
