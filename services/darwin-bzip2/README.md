# Darwin bzip2 read provider

`scripts/build-darwin-bzip2.sh BZIP2_GIT_DIRECTORY OUTPUT.bin` builds from a
local Git repository containing bzip2 1.0.8, commit
`6a8690fc8d26c815e798c588f796eabe9d684cf0`. It uses `git archive`, not
the working tree. The flat image includes Julian Seward's upstream license.

The loader must map the image RX at `0x5004e000` (64 KiB limit) and provide
4 MiB of initially zero, private RW/NX memory at `0x60052000` per activation.
The first page exports only `_BZ2_bzReadOpen`, `_BZ2_bzRead`, and
`_BZ2_bzReadClose`. The guest adapter looks up `_fread` and `_ferror` in the
libSystem export page at `0x50000000`; the caller owns the `FILE` and closes
it separately. Reads into the provider's private input buffer must be allowed.

The unmodified upstream decoder handles block sizes 1–9, in normal and small
mode. Two readers can remain open across calls on main and the dispatch worker.
Calls serialize access to the workspace. The readers allocate from opposite
ends, so closing either frees its own allocations. A third open or a decoder
allocation exceeding the remaining space reports `BZ_MEM_ERROR`. No compression, writes, or
`BZ2_bzReadGetUnused` are exported. As in upstream `BZ_NO_STDIO` builds,
verbosity produces no diagnostics.
