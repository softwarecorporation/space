# Darwin unwind section lookup

`UnwindProbe.app` calls [`_dyld_find_unwind_sections`](https://github.com/apple-oss-distributions/dyld/blob/main/include/mach-o/dyld_priv.h), the dyld SPI that libunwind uses to locate an image's unwind tables. The executable links through the macOS 10.12 SDK's `libSystem.tbd`. This fixture tests table discovery, not stack unwinding.

| Input address | Expected result |
| --- | --- |
| `main` | True; executable header, `__eh_frame`, and `__unwind_info` |
| `framework_pc` | True; framework header and `__unwind_info`; null DWARF pointer and zero length |
| Stack byte | False; the caller does not inspect the output fields |

The framework returns its own function address and linker-defined `_mh_dylib_header`, not the address of the executable's import stub. The executable uses `_mh_execute_header` for its own image. For each image, the client checks that the PC lies in `__TEXT,__text`, then compares all five SPI output fields with the image's Mach-O header and section records. Each expected address is `section.addr + (loaded_header - __TEXT.vmaddr)`. The framework must have a nonzero slide. Neither the source nor the expected output assumes a Space load address.

## Run on a Mac

Keep the app bundle intact. From this directory, run:

```sh
arch -x86_64 ./UnwindProbe.app/Contents/MacOS/UnwindProbe >native.txt && diff -u expected.txt native.txt
```

Apple silicon requires Rosetta. Exit status 1 identifies a main-image mismatch, 2 a framework mismatch, 3 an unexpected match for the stack address, and 4 an output error. The client prints its PASS line only after the three lookups agree.

## Rebuild and inspect in the orb

Use Debian Clang and LLD 19.1.7 and the [pinned macOS 10.12 SDK](../darwin-cli/README.md#rebuild-and-check). From the repository root:

```sh
work=.amp/in/orb-backup/apple-cli
bash fixtures/darwin-unwind-sections/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/unwind-client"
app=$work/unwind-client/UnwindProbe.app/Contents
llvm-objdump-19 --macho --section-headers --lazy-bind --rpaths "$app/MacOS/UnwindProbe"
llvm-objdump-19 --macho --section-headers --exports-trie "$app/Frameworks/UnwindSite.framework/Versions/A/UnwindSite"
```

The rebuild checks the dependencies, exact imports, and libSystem binding, then byte-compares both linked files with the fixture. The framework has no imports. Its Clang flag `-femit-dwarf-unwind=no-compact-unwind` omits redundant DWARF for its compact-encodable function, so the missing-section check uses a real linked image.
