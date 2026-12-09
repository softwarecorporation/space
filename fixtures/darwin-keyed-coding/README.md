# Foundation keyed coding

`apple.bplist` is the **unaltered 277-byte NSData** stored under `MoveToBottomHalf`
in [Spectacle 0.8.6's shipped Defaults.plist](https://github.com/eczarny/spectacle/blob/86c0c177fc2fbde252c5109675fba307f3997c7d/Resources/Property%20Lists/Defaults.plist).
Its SHA-256 is `76545f26615915645fde21999708971d696599e0f9efea48c64469ace01f000e`;
the upstream license is alongside it. It predates this implementation. It is
not a plist assembled by the test, and parsing it does not run Apple's classes.

`client.macho apple` registers an SDK-compiled guest class under the archived
`ZKHotKey` name and verifies its decoded string and integers. `guest` encodes an
independently initialized object (including a negative integer and one above
32 bits) and prints the returned NSData as hex. `check-transcript.py` decodes
those actual bytes using Python's plistlib and checks the class descriptor,
UIDs, and scalar values. `reject` checks refusals and alias removal, then
repeats a successful decode. Run the rejection mode only on Space.

To reproduce the client, run `bash rebuild.sh /path/to/MacOSX10.12.sdk out`
with Clang and LLD 19. `scripts/check-foreign-syscalls.sh` runs all three modes
for plain Foundation and, with `EXPAT_DIR` set, XML Foundation.
