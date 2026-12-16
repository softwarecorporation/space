# Guest test cases

- Keep shared case guidance outside guest payloads. Treat `.app` trees, framework paths, import ordinals and resource names as test inputs. Make destructive variants in the harness build directory.
- For checked-in clients, use the case's README and rebuild script when changing source. Review the rebuilt payload alongside its expected output and preserve deliberate malformed or denied cases.
- Match the case to its harness in `scripts/`: `check-foreign-syscalls.sh` for foreign execution, `check-darwin-macho.sh` for Mach-O checks, `check-arm1176-macho.py` for the ARM1176 runner, and `check-spdp-input.py` or `check-spdp-sci.py` for the corresponding display client. Check that optional cases ran rather than skipped.
