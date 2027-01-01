# Space Component Image Schema

`SCI` is the native Space component artifact. ELF, PE, Mach-O, and WASM may exist as compiler internals or compatibility-personality payloads, but they are not the native Space loading contract.

## Compiler / packager / runtime authority boundary

Inauguration emits generic code and component metadata. Space owns its concrete
capability names, grant masks, boot graph, provider policy and native SCI profile.
The packager must validate and translate declarations into that profile without
widening authority; the loader validates the actual executable manifest and
available provider bindings before entry. Sidecar metadata alone does not prove
runtime enforcement. Do not put Space-specific capability translation into the
compiler or infer authority from a resolved symbol.

For example, the bounded SCI display producer's packaging validates named memory
and display rights before translating compiler ordinals into Space's mask. Its
shared page is granted and adopted through trusted loader provenance, not a
client-supplied physical pointer. See [compositor/client ownership](docs/compositor-client-split.md).
This is a bounded implemented path, not a claim that all SCI metadata fields or
all desktop services already have equivalent enforcement.

Shared code executes with the caller's authority. The current flat symbol
registry and component-level grants do not establish per-symbol rights or make
privileged kernel exports safe to call from arbitrary guests. Keep kernel-linked
CPL0 and user SCI CPL3 behavior distinct; see [architecture](architecture.md).
Any change to this boundary requires matching generic emitter and Space
packager/loader tests, including malformed-image, missing-import and denied-grant
cases. Source/module separation does not by itself create isolated services.

## Version 0 Fields

The Inauguration compiler emits component metadata as a JSON sidecar
(`<artifact>.component-metadata.json`) alongside compiled freestanding objects.

| Metadata Key | SCI Equivalent | Source |
|---|---|---|
| `component` | Component identity (`package/name`) | `Decl::Component` + package |
| `target` | Target triple/architecture | `Decl::Component.target` |
| `entry` | Entry function name | Compile `--entry` flag |
| `code_sections` | `.text` segment descriptor | Compiler lowering output |
| `data_sections` | Initialized data segment | Struct initializers |
| `imports` | Required service interfaces | `Decl::Component.imports` |
| `exports` | Provided service interfaces | `Decl::Component.exports` |
| `capabilities_required` | Capabilities the loader must grant | `Decl::Component.capabilities` |
| `capabilities_exported` | Capabilities this component may delegate | Derived from `capabilities` |
| `object_schemas` | Struct/object type definitions | `Decl::Struct` from module |
| `memory` | Stack, heap, static data requirements | Compiler default / profile |
| `checkpoint` | Checkpoint eligibility policy | `Decl::Component.checkpoint` |
| `deterministic` | Deterministic execution requirement | `Decl::Component.deterministic` |
| `provenance` | Compiler version and build metadata | `CARGO_PKG_VERSION` + source hash |

## Dynamic linking (SCI v2)

The compiler emits dynamically linked images: every `--emit sci` artifact
carries an export table and an import table in its manifest, so components
bind to shared libraries at load time instead of embedding copies of shared
code.

### v2 image layout

Magic `0x5343490000000002`, 64-byte manifest:

| Offset | Field |
|---|---|
| 0 | magic (v2) |
| 8 | required capabilities mask |
| 16 | entry = virtual base of the code section |
| 24 | image size (manifest + code + data + tables + strings) |
| 32 | export count |
| 40 | export table offset (from image start) |
| 48 | import count |
| 56 | import table offset |

Sections in order: manifest (64 B), code, pad, data, export table, import
table, name strings. When both tables are nonempty, the import table must
start at or after the end of the export table. The bounded loader rejects
reversed tables even if their records are otherwise valid and disjoint.
An empty table may use offset zero or an offset from 64 through the image
size. The first nonzero table offset ends the payload, even when the table
is empty. The payload must contain at least one byte.
Each table entry is 16 bytes:

- **Export**: `[name image offset][code offset]` — the exported symbol's
  absolute address is `entry + code offset`.
- **Import**: `[name image offset][call site offset]` — the site identifies
  the `E8` opcode of `call rel32` at image offset `64 + site`. The compiler
  emits four zero displacement bytes after it. The loader checks the opcode
  but accepts an already bound displacement when relaunching a packed image.

Table and name offsets are relative to the image start. Export code and import
site offsets are relative to the code start. Names end in NUL in the trailing
string block.

### Binding contract

The Space loader (`components/runtime/sci-loader.in`) is the binder:

1. **Registration** — a shared-library SCI (boot-image kind `BOOT-IMAGE-LIB`,
   e.g. `components/guests/libspace.in`) is registered at boot via
   `sci-register-library`. After checking capabilities, the loader resolves
   every import against kernel exports and earlier shared libraries only.
   Importing libraries require a bounded boot record. They cannot import
   `malloc`, `calloc`, `realloc` or `free`: a shared call site is bound once
   and cannot select the calling activation's allocator. Owned components
   still bind these calls to their own allocator. A refusal leaves both the
   registry and the image unchanged.
   Only after preflight can the loader publish exports and bind the library's
   calls. No domain is needed at registration.
2. **Import resolution** — when a component whose import count is nonzero is
   loaded, `sci-bind-imports` resolves every imported name against the
   registry and patches the component's `call rel32` displacements with
   `target - (entry + site + 5)`. The library's text pages are mapped
   read-only into the importing component's domain at each library's fixed
   base (`libspace` at `0x3F000000`, `appapi` at `0x3E000000`, standard-only
   `libinflate` at `0x3D000000`, `libbase64` at `0x3C000000`, `libcalc` at `0x3B000000`,
   `libchain` at `0x3A000000` and `libgeneric` at `0x39000000`), so the bound calls execute shared
   text in the caller's domain with the caller's capabilities.
3. **Deny rule** — a component with an import that has no registered provider
   is denied before its entry point runs (`an import has no granted provider`).
4. **Table bounds** — symbol tables are untrusted image data. The loader
   denies an image unless each table lies inside `[64, image_size)`, each
   name offset starts inside the image, contains at most 255 non-NUL bytes,
   and is NUL-terminated before `image_size`; each export code offset is below
   `image_size - 64`. An import's entire five-byte call must precede the
   earliest nonempty symbol table or referenced name in the image, as required
   by the section order above. The binder validates and resolves all import
   records before mapping providers or patching any displacement. A binding
   refusal leaves the image unmodified (`scripts/check-sci-import-bounds.py`).
   Export registration can still fail after successful binding.

v1 images (magic `0x5343490000000001`, 32-byte manifest, no symbol tables)
keep loading unchanged; they are statically self-contained.

### Explicit Space GUI canvas profile

The readable native GUI slice adds a Space-owned optional64-byte trailer to
SCI v2, after the compiler's code/data/tables/strings. The manifest image-size
field includes the trailer; existing table offsets and generic v2 format stay
unchanged. `pack-gui-sci.py` emits it only for exact named `GuiWindowCalc` and
`GuiWindowEditor` metadata declaring `GuiDisplay(present, window)`. Their exact
Space grant masks remain20 and52. Existing tiny `GuiCalc`/`GuiEditor` and other
display clients keep their one-page profile and receive no trailer implicitly.

The eight little-endian64-bit fields are magic `0x5350414345434E56`, version1,
maximum width768, maximum height384, BGRA stride3072, bytes1179648, flags1,
reserved0. Constants live in `protocol/gui-canvas.in`. The loader extension is
owned by the runtime; it must validate the exact bounded profile, retained mode
and granted memory/display rights before allocating or mapping. Individual
physical pages are ledger-owned and may be noncontiguous; the server receives
an owned contiguous virtual view, while the client sees its fixed granted pixel
window. See the [readable GUI plan](docs/plans/2026-10-24-readable-native-gui.md)
for implementation and acceptance status; packaging alone is not execution proof.

### Kernel exports and chained modules (dynamic nanokernel)

The nanokernel itself is a dynamic-link provider. The boot emitter
(`in compile --emit boot`) appends a **kernel export table** to the boot
image and records its absolute virtual address in the boot header field
`[40..48]` (zero when absent). Table layout: `[count(8)]`, then entries
`[name offset(8, relative to table start)][code offset(8)]`, followed by a
NUL-terminated name string block. A symbol's absolute address is
`KERNEL-CODE-BASE + code offset`.

Boot layout requirement: when code and exports outgrow the legacy 2 MiB
writable-data address, the boot emitter must place initialized data on the
next free 4 KiB boundary. The addresses in native code and in the boot
header (`[64..72]` address, `[72..80]` byte length) must agree. Smaller
images keep their existing layout. This concerns boot images only.

At boot `dyn-register-kernel-exports` reads header field `[40..48]` and
registers every kernel symbol into the same registry the library loader
uses. The loader reserves the boot kernel's export count plus 4096 entries
for shared libraries and later modules. A provider whose exports do not all
fit is refused without publishing a partial table. Registry entries are
**provider records**:

```
[name][fn virtual address][provider phys][provider virt base][provider size][library mapping list]
```

Each library's exports share a list of the library and all its transitive
library dependencies, one registry index per image. Every importing domain
maps that list RX at the original linked bases. Kernel and module rows have
no list. Modules cannot supply a shared library's imports.

Before publishing a library or binding a component, the loader checks the
importer's pages against all direct and transitive providers and checks the
providers against each other. Their ranges round up to 4 KiB pages. Repeated
imports may share an identical mapping, including a common dependency reached
through two libraries. Different images may use the same linked base only if
they never need to be mapped together.

Before allocating a domain, runtime components and Volume also check the
importer and all its providers against the heap and shared page. Components
that request both memory and display reserve one pixel page or the full
canvas, according to their activation profile. Library registration and
serial guests do not reserve these runtime data pages.

Provider activation profiles register their complete export tables, so binding
composes: a module loaded later may import from earlier providers, shared
libraries, or the kernel. Ordinary synchronous ephemeral activation and explicit
retained mode2 clients publish no flat exports; their private owned images may
be reclaimed, so an unowned global provider address cannot outlive them.
`sci-bind-imports` maps each non-kernel
provider's image pages RX into the importing domain at the provider's fixed
virtual base before patching call sites; kernel-provider entries carry zero
provider fields (kernel text is already present in every kernel-clone
domain).

`scripts/check-sci-negative.py` checks both preflight denial and cleanup
after allocation. It also exercises a one-shot `sci-load` guest whose packed
image outlives its domain and private grant. With the registry full, a distinct
provider fails before entry, but the original packed image can relaunch using
its existing records. The resume and seat harnesses check revoked authority
for retained clients separately.

A *dynamic module* is a component that imports most of its behavior and is
loaded at boot by boot-image kind (e.g. `BOOT-IMAGE-DYN-MOD`, kind 8;
`components/guests/dyn-mod.in`). A module importing an unregistered symbol is
denied (`SCI: DENIED unresolved import ...`) and boot continues — see
`scripts/check-dynamic-modules.sh`.

That gate packs a separate [consumer](components/guests/dyn-consumer.in) in
the test image's calculator slot. `runapp calc` calls the boot module's
`dyn-mod-entry` and returns its result plus one (`0xda`). Before returning,
the consumer calls the same provider's `dyn-mod-fold(acc, byte)` twice. Each
call returns `acc * 33 + byte`. Starting with `0x100000001`, the consumer folds
`0x41` into the seed and `0x62` into the first result. The gate checks both
printed values (`0x2100000062`, `0x44100000d04`) so swapped arguments, a stale
return or truncation to 32 bits cannot pass. The consumer explicitly
imports `libspace` because the loader maps a module's own image without
following the module's imports. Rejecting the boot module's grants leaves its
export unavailable: the same consumer fails before entry and the shell
still accepts `halt`. This tests binding in the caller's domain, not CPL3
isolation or a change to the shipped calculator.

The same gate uses the serial sysinfo slot (kind 19) for a second
[consumer](components/guests/dyn-data-consumer.in). It calls `appapi` to
locate its heap, the kernel to move and compare 12 bytes across page edges,
the boot module to fold them, and `libspace` to print the two results.
The copy must preserve both guard bytes and the fold, including when the
ranges overlap. Flipping bits in byte five must change the fold from
`0x1befd195863acf80` to `0x1befd19d0aaabe59`. The test image alone uses
this slot for the consumer.

### Desktop window images

`standard.bin` packs Calculator (kind 54, base `0x6D000000`), Base Converter
(kind 55, base `0x6E000000`), Clocks (kind 56, base `0x6F000000`),
Calendar (kind 57, base `0x6C000000`), Reader (kind 58, base `0x6B000000`),
Component Graph (kind 59, base `0x6A000000`), Hex Inspector (kind 60, base `0x69000000`),
System Monitor (kind 61, base `0x68000000`), Tasks (kind 62, base `0x67000000`),
Settings (kind 63, base `0x66000000`), Terminal (kind 64, base `0x65000000`),
Files (kind 65, base `0x64000000`) and Text Editor (kind 66, base `0x63000000`)
separately from desktop kind 49. The [packager](scripts/pack-spdp-sci.py)
checks the component, entry and named operations before translating compiler
mask 3 to memory and display rights (20). The [window loader](components/runtime/window.in)
requires SCI v2, entry at base + 64, valid tables, zero imports, exact rights
and matching realm grants. Each lazy load uses a separate `domain-create-user`
tree, RX code and private RW/NX data and stack. `domain-enter-syscall-user`
allows only return through the window trap. See the [surface contract](docs/compositor-client-split.md#native-sci-window-clients).

### Preinstalled dynamic apps

Preinstalled SCI v2 dynamic apps share the same loader and APP-API v1
(`appapi`, kind 14) / `libspace` (kind 7) binding path across boot records
9–13, 15–19, 49 (`app-desktop.sci`, linked at `0x6C000000` on `standard.bin`),
and 50–53 (`app-grep`, `app-wc`, `app-tree`, `app-diff`). Each record is an
ordinary SCI v2 binary validated and bound at load time before entry.

The [serial shell](components/shell/shell-common.in) walks packed records in
pack order for both `apps` and `runapp`. It reads the unique export at code
offset zero (`app-<command>-entry`) from a bounded SCI v2 export table.
Space policy pairs each permitted boot kind with its entry symbol and exact
ordinal mask (1 for serial, 3 for serial and storage). A missing image, an
unknown pair or a different mask cannot reach activation. Desktop client
kinds 54–66 are outside this ABI. The symbol identifies an interface,
not a signed binary. Discovery does not bind imports: the loader still checks
the grant ceiling and resolves providers before entry.

`bash scripts/check-image-variants.sh` repacks the same minimal kernel with
`wc` before `grep` and invalid neighbors. Only `wc grep` should appear, and
both must read a file after the shell refuses the other requests.

Boot record 46 is one unmodified static x86-64 ELF executable, not SCI.
The flags must be zero. Only the [Linux console and terminal profiles](docs/personalities.md#linux-console-boot-profile)
interpret it. The packer checks the ELF identity, type and machine. The
personality checks the program headers against the record extent and maps
private copies. The record conveys no capabilities or native exports.

The [Windows terminal profile](docs/personalities.md#windows-terminal-boot-profile)
requires one PE32+ executable (47) and one 4096-byte `WCON0003` Win64
adapter page (48). Both have zero flags and neither is SCI. The packer
checks the DOS signature and adapter size and tag. The personality validates
the PE layout and imports before entry. The adapter runs as guest code with
the same authority as the executable. Its tag identifies an ABI, not trust.

Boot records 20–45 are **not SCI**. They carry a selected Mach-O executable
(20), the Darwin libSystem provider (21), and optional CoreGraphics (22),
ApplicationServices (28), Carbon (30), CoreServices
(31), QuartzCore (33) and IOKit (35) pages. Those optional libraries are each one
4096-byte `SPDYLIB1` page.

Record 45 selects an optional CPU translator for a dynamically linked ARMv6
executable in record 20. Its first eight bytes are `SPARMv1` and a NUL; the
remaining bytes are an x86_64 Mach-O executable subject to native Darwin
loader checks. It receives a copy of record 20, not a pointer to it. Native
x86_64 launches do not use this record. See the [execution contract](docs/personalities.md#crossing-a-cpu-boundary-without-a-guest-os).

LibSystem's startup code and export directory map RX at `0x50000000`.
In a two- or three-page record, the first export row names `__DefaultRuneLocale`
(NUL-terminated after the directory) and its target is the exact file offset
of the last page: 4096 or 8192. In the three-page format, the intervening
code page maps RX at `0x50122000`; function exports still point inside the
header, not at arbitrary offsets in that page.
Records with 4–16 pages carry `SYS2` at header offset 4088 followed by `GCD2`.
Only these libSystem records may declare up to 160 primary exports. Older
libSystem headers retain the 128-row limit. The locale name must still follow
the complete directory in the first page. The packager and loader both reject
a 161-row directory before startup.
Their 2–14 intervening code pages map RX at `0x50173000`, after libobjc's
count page and clear of the unwinder. The first export still locates the last
page by file offset. Both loader and packager reject a size/marker mismatch.
The last page begins with `RuneMagA` and maps user-readable, non-writable
and non-executable at `0x50121000`. The bound address is the 3208-byte x86_64
Darwin locale object itself. No other export may alias that target. A legacy
one-page provider still serves its original exports. Both the packer and the
loader reject a marked header without the body or a body without the header.

Libobjc (24) keeps its `SPDYLIB1` header and exports at `0x50003000`.
The little-endian u32 feature mask at offset 4092 determines the record size.
With bits 12 and 13 clear, the record is exactly 4096 bytes. With only bit 12
of this pair set, the record is 8192 bytes; its second page maps RX at
`0x50120000`. With both bits set, the u32 at offset 4088 must equal the
record length (3–16 whole pages). Its body maps RX at `0x50163000`, after
the unwind reservation. Bit 13 without bit 12 is invalid. The body has no
import ordinal or selection bit. The sized provider keeps per-instance
reference counts on a separate launch-private RW/NX page at `0x50172000`;
legacy providers do not acquire that mapping. No export resolves to it.
On an AppKit activation, sized libobjc with feature bit 16 can keep instances
separate from the 4 KiB metadata page. Each selected Foundation and
CoreFoundation must advertise `INS1` (offsets `0x60c` and `0x984`). This
maps 16 KiB at `0x60800000`, followed by a page of counts. If libobjc also
sets bit 18 and every selected Foundation and CoreFoundation advertises
`INS2` (offsets `0x608` and `0xc76` respectively), the loader maps 48 KiB
of instances followed by 12 KiB of counts. The counts end at `0x6080f000`
exclusive, the beginning of GHP1 metadata. All of these pages are private RW/NX.

The loader publishes two u32s in the read-only launch page: the instance base
at offset 4040, and the exclusive end (first count) at 4032. One u32 count
corresponds to each 16-byte instance slot. A zero base selects the original
4 KiB layout. A split base and a zero end denote an older INS1 loader: newer
providers use `base + 16384`. INS1-only providers never receive the larger
layout. Each launch starts with cleared storage; neither the first 32 bytes
of the split arena nor the counts are syscall buffers.
Bit 14 requires bit 13 and advertises atomic root reference counts, serialized
runtime registration and stack-local Objective-C lookup on the GCD2 worker.
`OWR1` at header offset `0xfd0` identifies the private observer operation at
`0xfd4`. Foundation uses it to load a counted observer retained or detect its
disposal before delivery. This does not admit Foundation on a worker.
The ARC weak-storage exports use the same root counts and method-writer lock.
Unlike observer tokens, their records identify guest pointer cells to zero
before `dealloc`. The list head occupies private count-page space after the
observer table, and the records use the existing object arena. No new mapping
or capability is required; the loader resolves each named export separately.
With bit 14 and `PRV1` at `0xfc8`, the private entry at `0xfd9` accepts an
owned object or nil. An active autorelease pool takes ownership and the call
returns nil. Without a pool it replaces the context's single outstanding
return and gives the previous reference back to the provider to release.
This entry is not a Mach-O export and does not change explicit autorelease.

Each execution context has its own 16 nested frames and 128 inline deferred
releases. On activations with the negotiated `GHP1` heap, current libobjc
can queue up to 1,024 per context, subject to available guest malloc space.
Beyond 128 it allocates linked chunks of 32 entries as needed. Popping drains
only entries above that frame's mark, newest first; each empty chunk is freed
before invoking the release that might enqueue another object. The depth,
token checks and unpooled return slot do not change. The [SDK control](fixtures/darwin-arc-ownership/graphical-pools.m)
checks nested main and worker drains, reentry, capacity and heap reclamation.

Foundation (23) keeps its primary directory and
export targets in the page at `0x50002000`. Class and metaclass imports require
libobjc; C-only rectangle clients do not. Bytes 4092–4095 distinguish layouts:
`FND2` requires exactly two pages; `FND3` requires 2–17 pages and the u32 at
4088 must equal the record length in bytes. Without either marker the record
must contain only the original page. For both split formats, the body maps RX
at `0x500e0000` after the CoreFoundation reservation. All 16 body pages fit
before AppKit at `0x500f0000`; the separate header consumes no body space.
For a 17-page record, any selected CoreFoundation must advertise `FBR1` at
its header offset `0x914`: its array classifier accepts the full Foundation
body range. Records of 16 pages or fewer do not require this feature. `FND3` also permits
Objective-C metadata and method implementations there. The loader writes the
mapped body start and exclusive end as two u32s at launch-page offsets 4064
and 4068. If libobjc is selected, its feature mask must include bit 2 (`4`)
to read this range. The body has no separate import ordinal, selection bit or grant.
`FRC1` at Foundation header offset `0x920` is an optional provider-to-provider
record, not a loader grant. The u64 guest pointer at `0x928` names an immutable
instance method list for the `NSObject` category. The u32 at `0x924`, zero in
original records, optionally names the class-method list by absolute guest VA.
FRC1-aware libobjc consults the corresponding list only on root class or
metaclass lookup with Foundation selected, using its normal list bounds and
executable IMP checks. Instance-only readers ignore the new word. A zero class
list means no class category methods; an absent record means neither list.
The primary export table must fit before the pinned NSString class at offset
`0x1b8`; the header can also store symbol names between them. An optional
`FEX1`, `FEX2` or `FEX3` tag at `0x3d0` in an `FND3`
header adds a directory for metaclass imports only. The next two little-endian
u32s give its file offset and number of ordinary eight-byte export rows.
It starts on an eight-byte boundary and contains at least one entry. In
`FEX1` and `FEX2` it fits between the primary rows and offset 4088 (exclusive).
`FEX3` places the entire directory in the file body (offset 4096 or later),
freeing header space for ordinary class identities. Both tables together
hold at most 128 entries. Class rows stay primary for libobjc's runtime lookup.
`FEX1` name offsets address the header only. `FEX2` and `FEX3` allow metaclass names in
the extra directory to address the entire contiguous **file**, not guest virtual
memory. The loader and packager check the `_OBJC_METACLASS_$_` prefix, a
nonempty class name terminated within 256 bytes, and room for an aligned
40-byte target in the header. Primary names still address the header only.
In plain Foundation, `FWP1` at offset 988 requires `FND3` and either `FEX2`
or `FEX3`. Current plain builds use `FEX3` so the main operation queue's
class and metaclass fit in the first page. Older loaders reject this combination.
XML Foundation exports the same class with its metaclass in the RX body,
without a separate metaclass import. Both variants use `STR1` for `NSFileType`,
`NSLocalizedDescriptionKey` and `NSAssertionHandlerKey`.
The worker marker allows binding the global dispatch queue only when the mapped libraries are
libSystem (`GCD2`), Foundation and libobjc (feature bits 0–14 and `OWR1`).
An implicitly mapped library also counts. Older plain images lack `FWP1`;
XML images use this field for their parser dependency instead. XML Foundation
opts in separately with `FXW1` at offset 1972. This requires `FND3`, `FEX3`
and `XFD2`, and requires the same graph plus a worker-capable XML parser
(`XML2` with `XMW1`). Optional mappings are the 12-export QuartzCore (33) page
with `QCW1` at offset 4092, the sized `CFR2` CoreFoundation (29) image with
`CFW1` at offset 4080, and the sized libz (38) and CommonCrypto (42) images
with `SUM1` at offset 4092. Security (39) may join this graph with `SCW1`
at offset 4092 and its full RX byte length at offset 4088 (at least two pages).
Its existing dependencies bring in CoreFoundation, Foundation and libobjc.
ApplicationServices (28) and CoreGraphics (22) may join the XML graph with
`AXW1` and `CGV1` respectively at offset 4092. Both operate on process-local
values; this grants no accessibility or window access. The same graph accepts
a sized `BZR1` decoder (36) or `XAR1` archive reader (37). The readers use
their existing private workspaces; neither adds write access to the bundle.
Carbon (30) and CoreServices (31) can join the XML graph with their `EVT1` through `EVT4`
and `CSV1` through `CSV4` headers respectively. Events remain process-local; `FSRef` lookup
still uses the read-only package namespace. Each mapped provider must
independently qualify, including CoreGraphics or CommonCrypto when
mapped only as a re-export.
CoreFoundation also requires `PRV1` libobjc for context-owned defaults returns. These revisions
add no writable pages. Without `FXW1`, an `XFD2` image remains single-context.

AppKit (27) keeps its export table and exported classes at `0x50004000`.
`AKT2` or `AKT3` at header offset 4060 selects a split image: the u32 at 4056 must equal
the complete 2–17 page record length. Without the marker, only the historical
single page is valid. The body maps RX at `0x500f0000` and ends at or before
the XML base `0x50100000` (exclusive). `AKT4` keeps the size field and
`AKT3` alert contract but places the RX body after Carbon at `0x50182000`,
even for small builds. The record spans 2–39 pages including the header,
leaving one of the 40 main-only text slots for WebKit. The body ends at or
before `0x501a8000` (exclusive). `STR1` pointers and
`ACX1` class metadata must match the revision's body address. The separate
instance page remains RW/NX. Libobjc feature bit 5 (`32`) permits reads of method
metadata and IMPs inside the mapped AppKit body. The two u32s at launch-page
offsets 4056 and 4060 give its start and exclusive end, zero if absent.
An optional `CAR1` at AppKit header offset 4052 requests packaged libz (38)
for named catalog images. This dependency gets no client import ordinal. A
missing codec or inflate export prevents the catalog image from presenting;
ordinary windows do not require it.

`AKT3` adds `_NSBeep` (SDK: `void NSBeep(void)`). Its no-argument private trap
`0x3000113` requests one fixed system alert. Binding the symbol grants nothing.
The full x86 PC shell may lend `SystemAlert(play)` to the main context for a
single `darwinrun --alert [--modal|--surface] prog` activation. Without the
loan the trap returns `EACCES` and the speaker stays silent. A busy backend
returns `EBUSY`; neither error is an AppKit return value. The synchronous
kernel-linked driver idles on IRQ0 for 12 ticks with PIT channel 2 sounding,
then disconnects it for at least four ticks before returning. No guest schedules a timer,
chooses a frequency or accesses an I/O port. No audio server or user-selected
alert sound is implemented. See [the device test](fixtures/darwin-beep/).

Split Foundation and AppKit images can begin their RX body with `STR1` and
a u32 byte length for immutable NSString exports. Each 8-byte-aligned row
contains three u64s (slot pointing to the immediately following object, NSString
class at `0x500021b8`, pointer to the inline value), two u16 byte lengths, then
the NUL-terminated `_NS…` symbol and value. Lengths exclude NUL. The packager
and loader check the bounds and pointers; binding returns the slot in the
owning framework only when Foundation supplies that class. Old images without
the table still load. A notification name does not register an event source.

CoreFoundation (29) uses 1–16 contiguous RX pages at `0x500d0000` (bit 7).
Legacy records keep Objective-C metadata and method entry points in the header.
`CFR2` at offset 4092 permits metadata and methods in the body. The u32 at
4088 must equal the complete 2–16 page record length. The loader publishes
the mapped body start and exclusive end at launch-page offsets 4048 and 4052;
if libobjc is selected, it must advertise bit 6 (`64`). Export targets still
bind in the header. No additional page or grant is implied by the marker.
CoreFoundation's direct `_OBJC_EHTYPE_$_NSException` export binds only when
the selected libobjc has feature bit 12 and the selected Foundation exports
`_OBJC_CLASS_$_NSException` at `0x50002e10`. The descriptor refers to that
class and libobjc's type-info address point at `0x50003f70`. Foundation does
not re-export the descriptor.

JavaScriptCore (32) uses the same `SPDYLIB1` header and may contain up to
256 KiB of page-aligned RX code and constants starting at `0x5000c000`.
The libbz2 read provider (36) uses at most 64 KiB at `0x5004e000` (bit 15).
The libxar provider (37) uses at most 256 KiB at `0x5005e000` (bit 16).
The libz provider (38) uses at most 64 KiB at `0x5009e000` (bit 17).
Its checksum and inflate code has no writable static state. Each stream owns
its own history and allocator; earlier libz records export checksums only.
The Security provider (39) uses at most 64 KiB at `0x500ae000` (bit 18).
It uses the existing CoreFoundation pool for transforms, data and empty
authorization references and item sets. The latter two are not CF objects.
Static-code and designated-requirement references are CF objects in the same
pool (tags `0x53435331` and `0x53525131`). Each owns one child reference at
slot offset 16, or null for unsigned code. Security checks that CoreFoundation
recognizes the slot before publishing it. Reading requirement metadata via a
guest file URL is not evidence of signature validity or kind 34 provenance.
Foundation and libobjc support its string constants. None of these mappings
grants access to keys, caller identity or privileged operations.
The SystemConfiguration key provider (40) has one RX page at `0x500be000`
(bit 19). It requires Foundation and libobjc. Its six immutable NSStrings
occupy 16 bytes each starting at `0x500bef80`; CoreFoundation recognizes
those object starts only when bit 19 is set. Its four key constructors support
the default allocator only and open no configuration store.
WebKit (41) maps one RX page at `0x500bf000` (bit 20). Its WebView class
inherits from AppKit's NSView (`0x50004400`, metaclass at `+40`) and calls
AppKit's `initWithFrame:` implementation (`0x50004800`). Both providers use
libobjc's existing guest allocator. This maps no display or network resource.
ApplicationServices (28) re-exports CoreGraphics (22). When 28 is selected
and 22 is packaged, the loader looks up unresolved ApplicationServices imports
in 22's header. Missing 22 still permits AXValue-only clients; it cannot
supply a CoreGraphics import. Neither this re-export nor reading a window
level grants access to a window or the compositor.
The macOS 10.12 SDK exports the NSArray, NSMutableArray, NSDictionary,
NSMutableDictionary, NSException, NSInvocation and NSMethodSignature classes
and metaclasses at the CoreFoundation ordinal.
Space implements them in Foundation (23). The invocation and signature imports
require libobjc feature bit 7 (`128`) for instance-method signature lookup.
The `NSNotificationCenter` class at the Foundation ordinal also needs bit 7:
registration checks that the observer selector takes one object and returns void.
At `0x50003fe0` that runtime exposes a guest-only lookup taking a class and
selector. It returns the matched method's checked type string or NULL for a
miss. Foundation uses it before dispatch; it does not receive an IMP or gain
authority to call a different domain.
When CoreFoundation and libobjc are selected, the loader maps a valid packaged
23 without assigning it an import ordinal. Only those class and metaclass symbols
use this fallback, so runtime lookup and both ordinals agree on each class's identity.
Without 23 the imports fail. C-only CoreFoundation does not require either
Objective-C provider.
CoreFoundation also exports `NSObject` in the SDK. Its class and metaclass
resolve to the selected libobjc root; CoreFoundation does not create another.
Conversely, the SDK exports `NSNumber` in Foundation, not CoreFoundation.
With libobjc feature bit 9 (`512`), Foundation can use a packaged CoreFoundation
implementation even if the client does not directly link CoreFoundation. The
implicit provider gets no ordinal. A missing implementation, missing feature
bit, or `NSNumber` class import at the CoreFoundation ordinal refuses binding.
Foundation's `NSProcessInfo` requires the `_getpid` export in libSystem and
libobjc feature bit 10 (`1024`). That bit adds `+instancesRespondToSelector:`
to the root class. It searches the receiving class's instance methods and its
superclasses without invoking the method. An absent method returns `NO`;
querying support for `operatingSystemVersion` does not invent a macOS version.
Sparkle binds `NSLayoutConstraint` in AppKit; a macOS 10.12 SDK client binds
it in Foundation. A missing Foundation class or metaclass export may resolve
to the already selected AppKit provider (27) for `NSLayoutConstraint`,
`NSAttributedString`, `NSHost`, `NSRegularExpression`, `NSTextCheckingResult`,
`NSScanner` and `NSSortDescriptor`. No extra provider is selected. These bindings do not grant
display or window authority.
CommonCrypto (42, bit 21) maps up to 64 KiB RX at `0x500c0000` when packaged.
The SDK re-exports `/usr/lib/system/libcommonCrypto.dylib` from libSystem.
After a miss in libSystem, the loader checks this provider's export table using
the same exact-name rules. Other library ordinals do not get this fallback.
Absent or invalid CommonCrypto records cannot supply an address. The three
incremental SHA-1 calls use only the caller's context, input, output and stack;
they require neither Security.framework nor an additional writable mapping.

Darwin libunwind (44, bit 23) is an optional 2–64 page RX provider at
`0x50123000`. Its `SPDYLIB1` header stores the exact file size at 4088 and
`UNW1` or `UNW2` at 4092. Its header exports jump to guest code in the remaining pages.
It requires libSystem's `__dyld_find_unwind_sections` export. Imports may name
`/usr/lib/system/libunwind.dylib` directly or resolve `__Unwind_*` through
libSystem's SDK re-export. Unwinding needs neither a writable library page
nor a Space service. For a fixed-base executable, a nonlazy `INDIRECT_SYMBOL_LOCAL`
slot can point to its own personality routine: the target must lie in an image
segment other than `__LINKEDIT`. The slot does not resolve an external name.
In both executable and framework nonlazy pointer tables, `INDIRECT_SYMBOL_ABS`
can mark a null slot. It remains zero, contributes no import, and does not
satisfy coverage for any named symbol. Lazy slots cannot use this exception.

`UNW2` also contains the guest Objective-C exception routines. Only a libobjc
ordinal can select those directory entries, and only with the bit-12 matcher
and libSystem heap functions present. An import from libunwind or libSystem
does not select them. For a compiler-emitted Objective-C type descriptor,
regular bind permits `_objc_ehtype_vtable + 16` at the pinned libobjc address
point; it does not allow offsets into arbitrary exports. The language runtime
keeps main's catch-stack head at `0x6000fff0`, above the bounded argument
strings and below `errno`. An `EHW1` marker at offset 4084 identifies an
unwinder that also handles a GCD2 worker: the worker's `___error` address
selects a separate head at `0x61010ff8` in the cleared queue page. Exception
records use the existing libSystem heap; neither library needs writable text.

Foundation's optional marker at offset 988 selects a private XML parser
(43, bit 22). `XFD1` requires `XML1` with the sole export `_space_xml_parse_v1`;
`XFD2` requires `XML2` with `_space_xml_parse_v2`. Neither has a Mach-O
install name or import ordinal. The parser is a 2–32 page `SPDYLIB1` image
with its exact byte size at offset 4088 and its version tag at 4092. The
packer refuses mismatched pairs. It allows an omitted parser, but a marked
Foundation cannot enter without the matching parser. The parser maps RX at
`0x50100000`. Its 256 KiB private heap maps RW/NX at `0x60652000`
and is zeroed at entry and exit; selecting XML alone does not allocate the
JSC, bzip2 or XAR workspaces below it. Foundation passes the parser bytes
already read in the guest, not a URL, descriptor or resource grant. The two
images execute in the same guest domain. With no `XFD` marker, record 43 is unused.

`XML2` with `XMW1` at offset 4084 serializes calls to Expat inside its sole
entry point. The first 16 bytes of its existing private heap are reserved for
the parser lock. Callers own their input and output buffers. No Objective-C
method or file operation runs under this lock. An unmarked `XML2` still
supports the same tree ABI on main. The marker covers only the parser, not
Foundation or any other provider in the process.

The loader checks each provider's extent against the end of kernel data, other boot records
and the boot record table. Primary export names fit in the first page. Export targets
are offsets into that page for guest code or immutable data, except for the
libSystem locale and the private data slots described below. Only the Darwin personality consumes these records. It
binds imports by install name and library ordinal; they do not participate
in SCI symbol resolution or confer capabilities.

Kind 34 is an optional **raw Mach-O dylib**, not an `SPDYLIB1` provider. It is
generated from one macOS bundle dependency, at most 512 KiB; callers cannot
supply it by kind number. The guest validates its record extent and install
name. Its fourth u64 describes the packaged bytes:

- `0` (default): the loader requires an unsigned framework, with no `LC_CODE_SIGNATURE`.
- `1`: on macOS, `pack-sci-image.py --verify-developer-id` snapshots the app and
  uses `/usr/bin/codesign` to verify its Developer ID Application signature and
  nested code. The selected framework version and executable must also satisfy
  that requirement and match the code-directory hash sealed by the outer app.
  The loader requires exactly one `LC_CODE_SIGNATURE`, with a nonempty range
  ending at EOF. The shared `__LINKEDIT` checks enforce bounds and disjointness.

Other values and mismatches refuse launch. This is provenance from a **trusted
boot image**, not a signature on the boot image or a guest trust service. If a
party can replace that image, they can replace the kernel too. The check does
not attest notarization, convey entitlements or add any Space capability.
The executable, resources and dylib come from the same snapshot. No signature
bytes are changed, mapped as code or used as data pointers.

The supported x86_64 image has a page-aligned, fully file-backed
`__TEXT` extent containing all load commands, `__text`, and optionally call
stubs, their helper, regular data, C strings or numeric literals. Text maps
RX at `0x51000000` even when the linker specifies RWX as its maximum;
callable exports must be inside `__text`. Each six-byte x86_64 indirect jump
must address a lazy pointer with the same indirect symbol. The pointer starts
in the stub helper and is bound to a guest provider before entry.

The one data-export case is a named Objective-C class or metaclass. Its
export-trie address must match the checked framework class list or `isa` and
the corresponding metadata name. The main executable may take that address
in a nonlazy pointer slot, or a class in `__objc_classrefs`. A lazy pointer
or declared call stub cannot consume a class data export. This does not
grant access to other framework data or change page permissions.

Like the main executable, the dylib uses the classic rebase, regular bind and
lazy bind streams. Its segment ordinals start at `__TEXT`, its library ordinals
are local, and rebased pointers target guest addresses, never loader memory.
The inspector checks each symbol's string index and the `LC_DYSYMTAB` ranges.
STABS debugging records belong only in the local range. Their values are
metadata, not addresses to resolve. The binder uses the inspected undefined
range for up to 512 imports per image. A weak reference to a present symbol
binds its normal address in the named provider. One strong nlist entry can
serve both a strong bind and a weak, zero-addend regular bind at its matching
nonlazy indirect slot. The latter does not satisfy the required strong bind.
Otherwise `N_WEAK_REF` and `WEAK_IMPORT` must agree. An absent weak symbol from a
selected system library can bind to null only through a regular, zero-addend
bind to its own nonlazy indirect slot. Each such slot needs a matching bind;
a prefilled zero is insufficient. Strong misses, failed bundled export
lookups, mismatched flags and incomplete binds refuse launch before entry.
Weak dylib loading and weak-definition coalescing remain unsupported.
An optional `__DATA_CONST,__got` maps RO/NX. The optional `__DATA` segment
maps RW/NX and can contain nonlazy pointers (`__got` or `__nl_symbol_ptr`),
lazy pointers, and regular `__data`, `__const` and `__cfstring` sections.
The last holds 32-byte x86_64 records on an eight-byte boundary. The classic
binder resolves their class imports and slides their backing pointers in guest
memory; the kernel does not interpret the records as native objects. A classic rebase
in `__const` adjusts the pointer to the guest address; the section name does
not change its segment's permissions. Nonlazy pointers must be zero in the
file and resolve to their declared provider; an absolute null marker has no
import and must remain zero. Both segments use private frames copied and
bound on each launch and freed on refusal or exit. The final `__LINKEDIT`
segment maps RO/NX in private frames. Only its declared file bytes are copied;
the final page is zero-padded. It cannot be a relocation target.
Neither the original file nor the provider is patched,
and loading the library adds no grants or global exports.

For static x86_64 Objective-C classes the dylib's `__DATA` may also hold
regular `__objc_data` and `__objc_const`, `__objc_selrefs` (literal pointers
with `NO_DEAD_STRIP`), `__objc_classlist` and one `__objc_nlclslist` (both
regular with `NO_DEAD_STRIP`). Pointer lists are eight-byte aligned and
contain whole pointers; each class list is limited to 256 entries. Regular
`__objc_imageinfo` must be eight bytes, version zero, with no flags except
optionally `0x40`.

`__objc_classrefs` and `__objc_superrefs` each accept up to 256 aligned
x86_64 pointers with `NO_DEAD_STRIP` (`0x10000000`). The existing binder
resolves imported classes using the framework's provider ordinals and
slides local references to guest addresses. Neither list requests startup.
Regular `__objc_ivar` holds eight-byte-aligned offset words read by guest
code; the loader does not lay out instances. `__DATA,__bss` (`S_ZEROFILL`)
must have file offset zero and zero bytes throughout its padded extent in
the segment. It uses the same per-launch RW/NX frames as the other data.

Guest libobjc reads the rebased class list on lookup. A framework non-lazy
list requires a selected kind 24 with a nonzero startup offset at header +8.
After binding, the domain enters that guest startup with the guest VA of the
inspected `section_64` in RDI and the normal launch stack. At CPL3, libobjc
collects up to 256 distinct classes including ancestors (depth ≤64), then
calls each defining class's own `+load` once, superclass first. It hands the
original stack to kind 21's normal startup. No initializer runs in the kernel.

One `__DATA,__objc_catlist` with flags `0x10000000` and exactly one aligned
pointer is supported. It requires kind 24's startup and feature bit 0 in its
u32 at provider offset 4092 (zero in older builds). The u32 at launch-page
offset 4072 is the guest VA of the category pointer slot, zero if absent.
For a category without a non-lazy class list, libobjc enters with RDI zero.
It checks the rebased category record and bound target before class hooks or
main. On a message send it checks the live record and searches the category
before base methods at the target class or metaclass. Nothing writes the
target's method table. Class `+load` lookup still reads only base methods.
Category protocol adoption, non-lazy categories, property reflection,
`+initialize` and dyld constructors are outside this contract.

The framework's `__DATA,__objc_protolist` and `__objc_protorefs` may each
contain at most 256 aligned x86_64 pointers, as regular sections (flags 0)
or final coalesced sections with `NO_DEAD_STRIP` (`0x1000000b`). This does
not permit weak binding. Classic rebases give literal references their guest
identity. Guest libobjc searches static lists in the executable and framework
for `objc_getProtocol`, and checks registered identity for `protocol_getName`.
There is no new kernel registry, protocol realization, method reflection or
coalescing of duplicate definitions across images.

The packager generates kind 25 from kind 20; it is not a user library.
Its aligned 4096-byte page contains `executable_path=` followed by an absolute
UTF-8 guest path (up to 1024 bytes including NUL) and zero padding. For a
standalone Mach-O the path is `/<filename>`; for bundles it is under
`/Applications/<bundle-name>/`, with `Contents/MacOS/` only for the macOS
layout. The x86_64 personality copies the path into a read-only/NX launch
page at `0x4ffff000`. Its last u64 is the loader's bitmap of mapped RX
library headers. For each set bit, the u32 at `3840 + 4 * index` in that page
is the mapped guest header address. libobjc uses this directory for class
discovery and metadata reads; provider body pages are not class headers.
The u32 at offset 4076 is independent of the provider bitmap: zero when no
bundled dylib is selected, or its guest Mach header address. Guest libobjc
uses the immutable segment commands and the dylib slide to bound receiver
and name reads. Guest libSystem uses this same field for unwind lookup and
add-image callbacks. The executable has slide zero; the bundled dylib's
preferred `__TEXT` address is zero, so its slide equals its mapped header
address. The provider bitmap does not describe additional Mach-O images.
The dylib can read its own symbol and indirect-symbol tables in `__LINKEDIT`.
Neither that segment nor `__DATA_CONST` with `SG_READ_ONLY` has final write permission. No loader pointer, new
mapping or authority is conveyed by this field.
Indices 0–12, except index 7, use `0x50000000 + index * 4096`: bits 0–4
correspond to kinds 21, 22, 23, 24, 27; bit 6 selects kind 28. Bit 7 selects
the CoreFoundation header at `0x500d0000`; `0x50007000` is unmapped. Bits 9
and 11 select kinds 30 and 31 respectively. Bit 12 selects the JavaScriptCore header,
not its additional interpreter pages. Bits 5, 8 and 10 are always clear.
Bit 13 selects QuartzCore at `0x5004c000`, beyond the entire JavaScriptCore
reservation even if that provider is absent. QuartzCore requires Foundation
for NSString and libobjc for allocation/dispatch. The loader maps these two
guest providers before entry; a dependency gets an ordinal only in the image
that declares it. Bit 14 selects IOKit at `0x5004d000`. Its queue functions
use the caller's memory. Loading it does not map a device or create a port.
Kind 35 permits a dispatch worker when the header lists exactly three queue
exports followed by `IOQ1` at offset 40. One producer publishes entries by
advancing the tail; one consumer advances the head after copying the data.
An unmarked page remains usable by single-context clients.
The preceding u64 at offset 4080 holds the activation's stack guard when
imported. Only kind 21's `___stack_chk_guard` may use the reserved export
target `0xfffffff0` (16 bytes before the provider). The loader fills the word
on the first guard lookup from either the executable or its bundled dylib.
Both bind the same address. If RDRAND cannot supply a nonzero word, the
lookup fails. Teardown clears the word, including after a failed bind.
Neither the guard nor the RX bitmap is supplied by the boot record.
A package without kind 25 has an empty Apple vector and no reported path.
Foundation's main bundle reads the same launch page for `executablePath`;
the bundle and its path string are immutable user objects on the Foundation
page. Their superclass is libobjc's existing `NSObject`. The 40-byte class
and metaclass at libobjc offsets `0x6e0` and `0x708` are stable references
between guest libraries, not kernel exports or SCI capabilities. The libobjc
entry at offset `0xff0` sends messages for other guest framework methods;
it uses the same dispatch as the public `objc_msgSend` export.

For a selected bundle identifier, Foundation checks two private RX records:
`IDCLASS1` at CoreFoundation body offset 56 precedes the concrete NSString
class at offset 64; `RRC1` at libobjc header offset `0xe00` precedes the
immutable object's method list at `0xe08`. That list uses the runtime's root
retain/release IMPs; identity copy returns an additional owned reference.
Without either record Foundation uses the previous launch-lifetime string.
These records add no import, resource grant, ownership exemption or mapping.

Kind 24 feature bit 1 at offset 4092 advertises both the checked class-name
entry at `0xfe8` and the shared object-page layout for name strings. The entry
returns image-lifetime bytes only for a registered class with a read-only name.
The Foundation `NSThread` class and metaclass also require bit 1: a slot at
the top of the same private page owns the activation's main-thread object.
Worker-aware Foundation reserves queue-page offset `0xff0` for a separate
worker object. Both contexts identify main by the same object, even when
the worker requests it first. This slot alone does not authorize a worker.
Without this bit the thread imports, `_NSStringFromClass` and
`_NSStringFromSelector` do not bind. Other imports keep their own requirements.
AppKit's NSView and NSApplication inherit through NSResponder from libobjc's
NSObject; selecting AppKit requires libobjc even without an explicit libobjc
load command. This implicit dependency has no import ordinal. Selecting
libobjc also maps a private RW/NX object page at
`0x50005000`. Only kind 27's `_NSApp` may use export target `0x1018`,
which denotes the pointer slot at offset 24 in that page. It does not alias
the singleton at offset 0, its delegate at 8, or the two u32 cursors at 16
and 20. Ordinary objects grow up from 32; Foundation's 16-byte name strings
grow down from 4096. Zero means the initial cursor on either side; neither
allocator may cross the other. The personality clears the page on return. Apart from this
slot, CoreFoundation's version initializer, and libSystem's stderr initializer, stack guard
and immutable locale, out-of-header-page export targets do not resolve.
AppKit's four trailing pointer slots start at `0xfe0`. In order, they point
to immutable NSStrings for the workspace will-power-off notification, recycle
operation, did-become-active notification and will-terminate notification.
If AppKit is selected, the loader maps a valid packaged Foundation
provider (kind 23) for their class. Without it these slots do not resolve;
binding AppKit classes and `NSApp` does not itself require Foundation. This
implicit mapping does not give Foundation an import ordinal. `NSAlert` inherits
from NSObject and uses two pointer fields in the existing object arena. Its
initializer requires Foundation for the default empty NSString and refuses
without it. Its text setters send `copy` to the input and `release` to the
previous value. NSObject dispatches `copyWithZone:` with a null zone; immutable
Foundation strings and compiler literals have launch lifetime, while copies
of owned CF strings acquire a counted pool reference. This needs no new
page, IPC or presentation authority.

The shared defaults controller checks for `PCH1` at CoreFoundation offset
`0x660` before using the listener setter at `0x658`. The callback observes
only changes to this activation's current application preferences. It runs
after the store releases its lock and grants no access to system preferences.

AppKit's regular-weight tabular-digit NSFont stores its point size in the
same object arena. Finite nonpositive sizes select 13 points. Glyph advances
use an immutable table extracted at build time from `assets/fonts/SpaceSans.ttf`;
only the ten digit widths change, to match the widest digit. An unsupported
weight, nonfinite size or out-of-range glyph stops the guest. Font measurement
requires neither a host font service nor a compositor surface.
NSDictionary and NSMutableDictionary instances share the guest object allocator
and store copied string keys and retained values in a libSystem heap table.
Replacing an entry retains the new value before releasing the old one, even
when both are the same object. Final release drops the remaining keys and values
and frees the table; the object arena is reclaimed at activation teardown.
Mutable dictionaries hold up to 16 distinct keys. There is no CFDictionary bridge.
NSError uses the same object arena. Each instance holds a signed LP64 code,
a copied domain and copied user info (an empty dictionary for nil). These
guest objects live until teardown; an NSError is not a kernel error or a new
exception mechanism.
NSException also lives in the guest arena. It copies the name and reason and
retains user info; nil reason or user info remains nil. Raising one ends the
activation after a bounded diagnostic, without creating a kernel trap or handler.
NSFileHandle borrows standard descriptors 0, 1 and 2 and opens read handles
through the existing Darwin `open` gate. The object owns that descriptor until
`closeFile`, final release or activation teardown; a repeated close does nothing.
Closing a borrowed stream or asking a closed handle for its descriptor stops
the guest. Only the stdin singleton reports descriptor zero. Borrowed standard
streams are not closed on release. Unlaunched `NSTask` instances default to
these three handles. Assigning a pipe or handle retains the object in guest
memory; it does not remap a descriptor or grant authority to another process.
`launch` uses the [synchronous helper trap](#mac-helper-execution) only with
null input and error handles and an output pipe. The task publishes its
termination status after closing the writer. A failed launch exits 127.
`NSPipe` exposes two such handles, one per endpoint. Its class import requires
a libSystem provider exporting `_pipe`; packaging Foundation alone does not
supply a pipe. `writeData:` uses the same descriptor that a C client sees via
`fileDescriptor`. Creating a pipe neither starts a process nor grants access
to a Space file, channel, or another activation's descriptors.
NSFileManager's default instance holds no file state. Its existence and
writability queries use the guest's existing `access` call with `F_OK` and
`W_OK`, respectively. A query neither opens a descriptor nor grants access;
subsequent file operations still check the current name and permissions.
Foundation likewise maps a valid packaged libobjc for its `_NSLog` export.
Without libobjc, binding `_NSLog` fails before entry; the Foundation geometry
functions still work. Logging uses the existing capability-checked stderr write.
Selecting either ApplicationServices or CoreFoundation maps a separate private
RW/NX page at `0x50008000`. An AX application reference uses one slot, with
its pid at offset 16. Binding its constructor requires the `AXE1` marker at
CoreFoundation offset 4084 so CF retain, release and type queries recognize it.
Current cooperating providers store a signed 32-bit count at slot offset 0:
zero is free, −1 is reserved for construction or teardown, and a positive
count is live. The word at page offset 4 serializes reservations. A final
release keeps the slot reserved until child and resource cleanup finishes.
The reference grants no access to the named process. The 64 slots also hold AXValue, bridged data objects,
CFArray, dates, file URLs, file read streams, UUIDs, owned ASCII strings, Security digest transforms
and empty Authorization Services objects. Owned strings, data, streams and dates expose
their isa at slot offset 16. Libobjc accepts such receivers only with bit 7
set and the corresponding live tag at the slot boundary. CFData and NSData
share one reference, count and byte copy. At offset 24 the slot holds up to
32 bytes inline, or a pointer to a longer copy in libSystem's existing private
heap. The final release frees that allocation. The digest input limit remains
32 bytes independently of the data object's length.
NSData and NSMutableData class and metaclass imports bind in CoreFoundation
and require libobjc feature bit 3 (`8`). C-only CFData still needs no Objective-C
provider. NSMutableData uses the same slot and heap. `mutableBytes` borrows
the object's storage; reacquire it after appending bytes. Heap growth needs
space for both buffers until the copy finishes. If allocation fails, the
append stops the guest rather than truncating its data. `copyWithZone:` on a
mutable object returns an independent immutable NSData.
The NSURL class and metaclass in CoreFoundation require libobjc feature bit 8
(`256`). An HTTP(S) URL has an isa at slot offset 16 and holds a reference to
its immutable absolute string. This representation shares `CFURLGetTypeID()`
with file URLs but uses a separate live tag (`0x48555231`); it is not an FSRef
and cannot supply a file path. Constructing the URL does not resolve a name,
open a connection or grant network access.
The NSDate class and metaclass likewise bind in CoreFoundation with libobjc
feature bit 4 (`16`). CFDateCreate and NSDate's explicit-date factory share
a double at slot offset 24 (seconds since 2001-01-01 UTC); distant dates are
immortal objects in the RX header. Creating these values grants no clock access.
NSInputStream and CFReadStream use the same live slot (`0x52445331`), owned
path, descriptor, stream status and saved POSIX error. Creating a file stream
does not open the path. Opening and reading use the ordinary guest file checks;
final release closes any remaining descriptor and frees the path.
The guest values confer no rights;
the loader clears the page on return.
Kind 29's `kCFBooleanTrue` and `kCFBooleanFalse` exports are pointer variables
in its RX page. Each points to a distinct immortal object on the same page;
neither allocation nor a writable mapping is required for the constants.
`numberWithBool:` returns these objects. Integral −16 through 127 can use
immutable provider objects. Other numbers store the exact signed, unsigned or
binary64 scalar in a CF slot (`0x4e554d31`) or a private NSNumber subclass
(24 bytes, rounded to 32 by libobjc). The 48 KiB graphical profile prefers
the instance arena so boxing numbers does not consume slots needed for CFData
or preference bindings. The 16 KiB profile tries a CF slot first. CF and
Objective-C use the same root reference count for an arena object.
Final release destroys the instance; libobjc does not recycle root addresses
within an activation. If neither storage form is available the factory returns nil.

This fallback requires libobjc's `RRC1` immutable ownership methods, `PRV1`
deferred returns and Foundation's `NBR1` at header offset `0x4fc`. With that
combination public factories defer their initial +1, whether slot- or
arena-backed. Foundation JSON instead consumes kind 29's `NUMBOX01` Create
entry (marker at body offset `0x88`, function pointer at `0x90`), and balances
that owner after collection insertion. Older combinations keep the slot-only
factory behavior; `INS1` and `FBR1` keep their existing meanings. No new
mapping or grant accompanies a number.
The `NSURLIsAliasFileKey` and `NSURLIsDirectoryKey` variables and their
`kCFURL` counterparts also bind in kind 29. Each NS/CF pair shares one slot
pointing to an immutable 32-byte CF constant string, not to a Boolean. Looking
up either resource property on a selected file URL returns the Boolean object.
Pending preferences share the existing 64-slot pool. Each internal entry
references two immutable image literals (key and application ID) and owns
one retain on its value. An entry is not a CF object. Removal frees the slot;
activation teardown clears all entries without writing to a host store.
Carbon owns a separate RW/NX page at `0x5000a000` for guest-created event
values. It is cleared on return and grants no access to Space input events.
Kind 21's `___stderrp` encodes a target of `0x10000 + offset`, where
`offset` addresses an aligned 32-byte initializer after the export directory
in the header page. Its first u64 must be `0x6000ff08`. Before entry the
binder copies those bytes to `0x6000ff00` and binds **that slot**, not the
header. The slot and its 152-byte x86_64 `FILE` fit above the argument strings
and below the exception and errno slots. The cleared stack supplies the rest
of the object. LibSystem sets the SDK flags at offset 16 to unbuffered/write
and the descriptor at offset 18 to 2; writes still require the serial grant.
Kind 21 exports `__dispatch_main_q` as an opaque identity in its immutable
header. Earlier main-only providers keep their eight pending Block references
in the cleared stack tail at `0x6000ffa0`. The `GCD2` tag at header offset
4092 selects a cleared private RW/NX page at `0x61010000` for both eight-slot
queues and the worker's errno. Binding `_dispatch_get_global_queue` requires
this version. Bit-14 libobjc is optional; when present it can also use a
kind-44 unwinder marked both `UNW2` and `EHW1`. Each supported combination
also permits kind 22 with `CGV1` at offset 4092: its rectangle and level
queries use immutable tables and caller-owned results. Kinds 38 (libz) and
42 (CommonCrypto) can participate independently with `SUM1` at offset 4092:
their checksum functions keep mutable state in registers, on the caller's
stack or in its digest context. A marked checksum record has at least two pages
and its u32 at offset 4088 must match the record length. Kind 39 (`SCW1`)
uses the same size check. Within the XML Foundation graph its transform
groups share CoreFoundation's slot lock; execution consumes the group once
before reading the stream or verifying a signature. Kind 35 can participate
with the `IOQ1` queue ABI described above. Kind 31 (CoreServices) permits a
worker when six exports are followed by `CSV1` at offset 64, eight by
`CSV2` at offset 80, thirteen by `CSV3` at offset 120, or seventeen by `CSV4`
at offset 152. The two `CSV2` exports are immutable `CFStringRef` slots
for the application and bundle UTIs. Binding them requires CoreFoundation's
`UTI1` marker at offset `0x664`; the original six need no such marker. The
session-list exports require `LSL1` at CoreFoundation offset `0x98c`. `CSV4`
adds the virtual append position and the failure paths for insert, remove and
resolve; it does not issue item references or bind a session writer.
CoreFoundation owns the list's reference count and the immutable array named by
the pointer at `0x990`. A snapshot grants no session-start authority. Layout lookup
uses caller-owned buffers, and file references resolve through the same package
namespace on either thread. Kind 30 (Carbon) permits a worker with seven exports
and `EVT1` at offset 72, eight and `EVT2` at offset 80, fourteen and `EVT3`
at offset 128, or eighteen and `EVT4` at offset 160. `EVT4` adds a guest keyboard
type and three main-only calls that manage shortcut mode requests. The requests
never change the Space seat. The six `EVT3` target and handler calls operate only on main;
worker calls return null targets or `paramErr`. The eighth export
returns a caller-owned array of guest symbolic shortcuts through the selected
CoreFoundation. It grants no seat access. The seven event functions serialize access
to the slot generations, retain counts and parameter data using the last byte
of Carbon's existing private page. Unmarked versions still serve single-context
clients. Kind 36 permits a worker with `BZR1` at offset 4092, a record of at
least two pages, and its full RX size at offset 4088. Two independent decoders
share its existing 4 MiB workspace. Kind 37 uses the same size contract with
`XAR1` at offset 4092. Its two read-only archive handles share the existing
2 MiB parser workspace but own separate file tables and borrowed strings.
Unmarked XAR remains main-only. Kind 32 uses the same size contract with
`JSC1` or `JSC2` at offset 4092. `JSC1` permits a worker only without
libobjc. `JSC2` also supports worker-capable libobjc: the two contexts share
one JavaScript engine, atomically publish wrapper objects, and keep the engine
alive while a caller retains a result. Every other mapped provider still
has to support workers independently.
The executable and its validated bundled framework share this test, including
providers mapped as re-exports without an import ordinal. A successful
bind adds a separate 64 KiB RW/NX user stack immediately below the queue
page. Only the approved image can wake the second context, at a libSystem
body address. Both stacks and the queue page are cleared on termination.
Guest libobjc, AppKit and Foundation use the byte at queue-page offset `0x100`
to serialize object reservations and interned-name publication at opposite
ends of the same arena. They release it before calling any object method.
Libobjc serializes method writers at offset `0x101` and property/protocol
writers at `0x102`. Readers see complete records after publication.
Older, single-context libSystem images require no lock or queue page.
Guest libobjc uses `[0x6000fd40, 0x6000fe00)` for six method changes, after
the longest permitted startup pointer vector and before the argument strings.
Each 32-byte row holds the target class, selector, type string and IMP; zero
class means unused. A replacement for an image method stores its aligned
method address plus one in the class field and its new IMP in the final word.
The method handle and encoding stay in the image. These are guest pointers,
not loader exports. Registration and replacement do not change an image's
class records, permissions or capabilities.
The guest word at `0x6000fd30` points to the newest registered property or is
zero. Each record in libobjc's private object arena owns the previous pointer,
class pointer, two-pointer property and its two NUL-terminated strings. It
shares the allocation limit and activation lifetime of guest objects.
The adjacent word at `0x6000fd38` heads the list of protocol adoptions in
the same arena. Each adoption stores the previous record, class and protocol.
Copied lists of protocol pointers use the caller's libSystem heap instead.
The 64 KiB launch stack still ends at `0x60010000` (exclusive). The following
4096-byte RW/NX page is libSystem's private heap, not additional stack space
or a boot record. A 256-byte allocation map leaves 3840 bytes for 16-byte
aligned allocations, including copied C Blocks. The personality clears the
heap with the stack on teardown and before entry. Allocation does not extend
the address space or grant access to any host object.

Kind 21's private `ALN1` tag at header offset `0xfe4` identifies the
Unicode scalar membership entry at `0xfe8` (u32 scalar to int predicate).
Foundation refuses a lookup requiring the table if the tag is missing.
This entry does not change the C locale or add a dyld export.

Kind 21 may request a second pool with `HEP1` at header offset 4084. This
layout requires `SYS2` and `GCD2`; unknown `HEP` versions are refused. Only
after mapping the activation's existing RW/NX queue page does the loader
write the pool's payload VA (`0x61010300`, u32) at path-page offset 4044.
An absent request or acknowledgment leaves the original 3840-byte limit.
Within the queue page, offsets `[0x200,0x280)` describe 128 additional
16-byte units (one length byte at each run start); the full
payload is `[0x300,0xb00)`. LibSystem owns these ranges and uses its primary
pool lock for both. No allocation spans pools; exhaustion still sets `ENOMEM`.
LibSystem reserves `[0xb00,0xc00)` for main's borrowed account, numeric ID
and service lookup results, and `[0xc00,0xd00)` for the worker's. User and
group labels are separate because callers can hold both at once. A service
query may replace the same context's previous service result.
Before calling main, libSystem saves the argument count, byte count (both u32)
and up to 256 bytes of NUL-terminated argument strings in `[0xd00,0xe08)`.
This guest-writable snapshot serves `KERN_PROCARGS` and `KERN_PROCARGS2` only.
It cannot select an image or identify an authorized process. The executable
path comes from the separate read-only launch page.
The queue, worker errno, ObjC/metadata locks, thread slot and catch head keep
their existing offsets. The normal queue-page teardown clears the entire pool.
Libobjc may read a heap Block's `isa` or a C class name within the acknowledged
payload, not treat the whole queue page as a message receiver.

`GHP1` at kind 21 offset 4080 requests a third pool. It requires `HEP1`;
the packager and loader reject other `GHP` versions. The launch must select
AppKit and libobjc with bit 17 (recognizes Block and class-name storage in this
pool). If CoreFoundation is selected, `GHP1` at its offset `0x980` confirms
that its dictionary-pair reader recognizes the payload. Packaging AppKit alone
does not qualify. This negotiation is independent of instance-arena placement.

After binding and before entry, the loader maps nine zeroed private RW/NX
frames at `[0x6080f000,0x60818000)`, beyond the instance and counts pages.
It publishes the payload base `0x60810000` (u32) at path-page offset 4036;
zero means absent. The first page is allocator metadata, never a syscall
buffer. Current libSystem uses `[0x6080f000,0x60810000)` for 2,048 little-endian
16-bit descriptors, one per 16-byte payload unit. At a run's first unit the
descriptor holds its length in units (1–2,048); interior and free units hold
zero. First-fit scans skip live runs; free accepts only an aligned live start.
Earlier libSystem used 128 one-byte descriptors and 256-byte units. No other
provider consumes this private map, and each activation starts with cleared
pages, so both layouts use the same `GHP1` negotiation. The existing libSystem lock covers all three
pools, in original-pool-first order; no run crosses pools. The new maximum
single run is 32 KiB. Guest syscall buffers in the eight payload pages use
the launch's frame slots, not a contiguous physical alias. At teardown the
loader clears the acknowledgment, unmaps the pages and returns their frames.
No window, input, file or other authority is conferred by this mapping.

The next private RW/NX page (`0x60011000`) belongs to CoreFoundation. Kind 29's
`_kCFCoreFoundationVersionNumber` uses `0x10000 + offset` for an aligned eight-byte
initializer wholly inside the header after its export directory. The binder copies
the double into the first eight bytes of this private page and binds the guest address.
The current provider reports 1348.28, the framework version in its macOS 10.12 SDK
profile. Its converted UTF-8 representations of immutable `__cfstring` literals
start at byte eight; older providers without this export use byte zero. The page is allocated
and cleared with the heap. CoreFoundation returns pointers into this page;
guest code may use them until this activation ends. The literal objects and
their original code units remain in the Mach-O's own segments. Kind 29's
literal class inherits from kind 23's `NSString` class and metaclass at
page offsets `0x1b8` and `0x1e0`. No new boot record or grant is involved.

Selecting JavaScriptCore also maps a private 256 KiB RW/NX block at
`0x60012000` for interpreter state, GC roots and source strings. The loader
clears this state between activations. It is not executable, and mapping the
interpreter gives its scripts no Space object, syscall or additional grant.

Selecting libbz2 extends the activation's contiguous private allocation past
that block, with a 4 MiB RW/NX workspace beginning at `0x60052000`. This
workspace is cleared on entry and exit; it does not grow the libSystem heap.
Selecting libxar extends that allocation through a 2 MiB RW/NX parser workspace
at `0x60452000`. Each archive can retain 32 verified payloads of up to 4 KiB
there. Extraction opens the caller's destination through guest libSystem;
selecting either library does not grant writable file access.

For a Mac bundle, kind 26 carries the immutable files selected at packaging.
If `NSMainNibFile` is declared, its nonempty `.nib` is first (look in
`Contents/Resources`, then `Contents/Resources/Base.lproj`). Each repeatable
`--bundle-resource PATH` selects one more regular file relative to Resources.
For a Mac `.app`, `--bundle-executable-file` also copies the kind 20 bytes
into one read-only `SPBFILE1` at the kind 25 executable path. It rejects a
redirected executable and counts against the same 64-file and 2 MiB limits.
The path alone grants no read access. This selection adds no helper role.
For a main-nib bundle the final entry contains the exact `Contents/Info.plist`
bytes used to select that nib, at the bundle's guest manifest path. Both
entries count toward the same limits. Older nib-only records remain readable,
but do not expose a manifest. No directory scan or ambient host filesystem
access is implied. Omit kind 26 if no files are selected.

For flat iPhone bundles each `--bundle-resource PATH` is relative to the
selected `.app` root and appears at `/Applications/<bundle>.app/PATH` in the
same kind 26 record. No nib or other file is included implicitly. Redirected
paths, the executable and `Info.plist` are not flat resource selections.

For a flat ARM bundle, `--bundle-helper PATH` selects a readable file that
the current ARM translator may also consider for child replacement. It accepts
a top-level leaf or `Guest/bin/sh`. A path cannot have both roles. The normal
file cursor (`0x3000104`) includes both roles. The helper cursor (`0x3000106`)
counts only helper rows and is available only during translated ARM execution.
The translator still checks the child context, the exact path, image layout,
size and imports before replacement. This is translator policy, not hardware
isolation from the translator itself. Use the matching translator build:
older builds that searched the file cursor do not enforce the distinction.
Neither role enables native x86_64 `execve` or a host filesystem lookup.

<a id="mac-helper-execution"></a>
For an x86_64 Mac bundle, `--bundle-helper` grants execution of a direct
file under `Contents/Resources`. Verified packaging refuses this option.
The linked Darwin trap `0x3000117` takes a path, a live pipe writer and a
NUL-terminated argv vector. It requires an exact `SPBEXEC1` or `SPBINFO1` row and the
static single-page Mach-O profile. Up to 32 strings including argv[0] must
fit in 1,760 bytes including terminators. The trap returns the low eight
bits of the exit status, or an errno with carry set (including `EIO` on
child fault). Neither the ARM translator nor the child has this trap.

`--darwin-lsof IMAGE` selects an external, operator-trusted x86_64 helper
at `/usr/sbin/lsof` with role `SPBINFO1`. Developer ID verification covers
the app and framework, never this system helper. The role alone grants
child trap `0x3000118` for the duration of that synchronous call. `edi=0`
returns the suspended launcher's PID and executable path. Descriptors 3–4
and 13–14 return the open mode (0 read, 1 write, 2 both) and last recorded
path. `rsi` must address 1,024 writable bytes on the child stack. Names
include NUL. Missing or unsupported slots return `EBADF`, invalid buffers
`EFAULT`, ordinary executable helpers `EACCES`. No PID argument, file
contents, handles, host data or other activation is accessible.

`--framework-info` opts in to one additional kind 26 file: the physical
`Contents/Frameworks/F.framework/Versions/V/Resources/Info.plist` beside the
selected `Versions/V/F` executable. A missing or redirected manifest or
framework path is refused. The default does not include this file. A kind 34
verification flag alone never makes it readable. Verified packaging, when
requested, reads it from the same macOS-verified snapshot and selected
framework version; no new signature or provenance field is introduced.

In the paired guest providers, CoreFoundation exposes the identifier reader
at `0x1020` after `BNDLID01` and the keyed lookup at `0x1030` after `BNDLKV01`
(offsets from the CoreFoundation base). Foundation checks each tag before
calling its reader. An identifier-only provider cannot serve a keyed lookup.
The full-dictionary reader has tag `BNDLDI01` at `0x1098` and its entry at
`0x10a0`. Like the other readers, it opens only the selected manifest through
the guest file namespace. Its returned dictionary owns its keys and values.

The record contains 1–64 consecutive entries. The ordinary boot-record limit
of 2 MiB covers all headers, paths and payloads together, with no inter-entry
or trailing padding. Each entry starts with an eight-byte role (`SPBFILE1`
for data, `SPBEXEC1` for execution or `SPBINFO1` for execution with parent
metadata), two little-endian u32 lengths, the absolute UTF-8 guest path (first
length, including NUL, at most 1024 bytes), then file contents (second
length, zero or more bytes fitting in the remaining record). Paths are unique absolute file names with no empty,
`.` or `..` components. `/tmp` and its descendants are reserved for private
scratch storage and rejected in this record. A file cannot also be another entry's directory. The
Darwin personality validates the entire sequence before entry. Read-only opens
match files by exact name. `access` can query those files and their ancestor
directories without allocating a descriptor; it cannot list directories,
execute file contents or authorize a write. The record is neither a guest
mapping nor a VFS mount.

Linked Darwin `chdir` stores an activation-local path prefix. After a successful
change, relative paths use that prefix before the normal guest lookup and
permission checks. The combined path, including NUL, must fit in 1024 bytes.
Absolute paths ignore the prefix. Launch and teardown reset it to `/`.
The linked `getcwd` trap checks the destination length and writable guest
mapping before copying the terminated path. Allocation belongs to libSystem.

The linked Darwin `statfs` adapter reports the sealed namespace as read-only,
counting selected payload bytes and distinct guest files and directories. On
`/tmp`, one allocation block is one file slot. An unlinked but open file
continues to occupy its slot. Neither query returns host volume information.

`-[NSBundle pathForResource:ofType:]` looks up exact, top-level names under
the main macOS bundle's `Contents/Resources`. It derives the directory from
the loader's executable path, not `argv[0]`, and checks existence through
the same guest `access` call. Nil or empty type uses the name as supplied.
Returned strings have launch lifetime. The method does not enumerate files,
search localizations, resolve framework bundles or add packaged resources.

## Example

```json
{
  "component": "space.kernel/KernelRoot",
  "target": "x86_64-unknown-none",
  "entry": "start",
  "code_sections": [
    { "name": ".text", "offset": 0, "size": 0, "flags": "rx" }
  ],
  "data_sections": [],
  "imports": [],
  "exports": [
    { "name": "boot", "interface": "BootEntry" }
  ],
  "capabilities_required": [
    { "name": "serial", "capability_type": "DebugConsole", "args": ["write"] },
    { "name": "memory", "capability_type": "PhysicalMemory", "args": ["discover", "map"] },
    { "name": "tables", "capability_type": "PageTables", "args": ["create", "activate"] },
    { "name": "traps", "capability_type": "TrapTable", "args": ["install"] },
    { "name": "caps", "capability_type": "CapabilityTable", "args": ["create_root", "mint_kernel"] }
  ],
  "capabilities_exported": [],
  "object_schemas": [
    {
      "name": "KernelState",
      "fields": [
        { "name": "root_table_id", "type": "Int", "offset": 0, "size": 8 },
        { "name": "realm_id", "type": "Int", "offset": 8, "size": 8 },
        { "name": "cpu_ready", "type": "Bool", "offset": 16, "size": 8 }
      ],
      "size": 24,
      "align": 8
    }
  ],
  "memory": { "stack": 16384, "heap": 0, "static_data": 0 },
  "checkpoint": "none",
  "deterministic": true,
  "provenance": {
    "compiler": "inauguration",
    "compiler_version": "0.2.0",
    "source_hash": ""
  }
}
```

## Loader Rule

The loader rejects an SCI when its self-declared required bitmask is not a
subset of the load-path grant mask (`SCI-GUEST-GRANTS` for packed/file guest
SCI; display/input/volume use their own constants). Packed `boot-image-find`
also bounds physical address and size.

On x86_64, `SPBOOTX1` at trampoline offset `0xF08` tells the packager that
the kernel can reserve the whole package. It writes the exclusive physical
end of the record table to Multiboot `load_end_addr`; the heap starts no
earlier than the next page boundary. The pointer at `0xF00` must identify a
page-aligned table ending exactly there. Up to 64 records may occupy disjoint,
page-aligned starts between initialized kernel data and the table, in physical
address order. Each record is 32 bytes to 2 MiB. A bare kernel has no packed
table. Kernels without the marker retain the packager's 3 MiB physical ceiling.

That deny path is metadata. Kernel-linked components (personalities, runtime
components) run at CPL0 on a cloned 4 GiB identity map, so they can still
issue `inb`/`outb` and touch kernel-mapped memory. SCI guests loaded through
`sci-load`/`sci-load-file` instead get an exclusive `domain-create-user` page
table and enter at CPL3 via `domain-enter-user`, with no identity clone.
Syscall `cap-check` gates serial and channel syscalls; for kernel-linked code
it is a contract, not a hardware boundary.

`sci-load` owns a one-shot activation. After returning to kernel CR3 it
releases the entry stack, exit stub, startup data and exclusive page tables.
It restores the previous realm edge and releases the component record and
private grant. `domain-destroy-user` returns the owned domain slot for reuse
without lowering the domain table's high-water mark. Binding or export refusal
releases the resources acquired so far. This synchronous, serial-only path can
return its unpublished tail grant slot. Object IDs keep increasing. Image
bytes and provider records outlive the activation so later imports still work.

`scripts/check-user-sci.sh` leaves one domain and one grant available in QEMU.
It alternates missing imports, denied CPL3 channel requests and linked
guest returns for 80 rounds, comparing checkpoints, counts and heap space
after warmup. It then fills both tables and checks refusal. This does not
reap `sci-load-file` process records or release caller-owned image storage.

Shell `runapp` apps load through `sci-load-runtime-component`, which uses
`domain-create()`: they run at CPL0 on the cloned identity map, not on the
CPL3 guest path. Their grant mask is a constant chosen by the shell for the
app name, and the minted capability holds the manifest's own declared bits.
Bound kernel imports are called directly at CPL0 with no per-call capability
check, so an app's grant is enforced only where it uses `int 0x80` syscalls.
Per-import authority (denying a bind to a kernel export the grant does not
cover) is not implemented.

The sidecar JSON still records:

- a capability is used by code but absent from `capabilities_required`
- an import has no granted provider
- the target does not match the boot image target
- unsafe/native sections request more authority than the realm policy allows
- checkpoint or determinism metadata conflicts with the component placement

## Compiler Milestone Status

| Milestone | Status |
|---|---|
| Component declaration parsing | ✅ Complete |
| Component metadata sidecar | ✅ Complete |
| Freestanding x86_64 ELF object | ✅ Complete |
| Real x86_64 function body lowering | ✅ Complete |
| Metadata + code in same artifact | ✅ Complete |
| Boot image enters `.in`-compiled `kernel_entry` in long mode under QEMU | ✅ Complete |
| Loader accepts a binary SCI manifest capability mask before entry | ✅ Complete |
| Loader deny-policy enforcement | bitmask vs grant constant; not isolation |

## Future Version Fields

Future SCI versions may add:

- `isolation`: required protection domain and unsafe/native restrictions
- `scheduling`: priority, latency class, CPU affinity
- `migration`: migration eligibility and policy
- `snapshot`: snapshot eligibility and policy
- `channels`: typed channel endpoint declarations
- `graph`: dependency and execution graph edges
- `compat`: compatibility personality requirements
- `gpu`: GPU/compute requirements and limits

The optional Space boot-image kind25 (`BOOT-IMAGE-RUNTIME-SELFTEST`) carries an
explicit native SCI diagnostic in runtime-component test images. The diagnostic
hub runs it through owned transient admission and checks status42, preserving
the loader regression without creating/overwriting a persistent `test.sci`.
This trusted native SCI check is distinct from protected CPL3 application proof;
ordinary distributable images do not gain that asset or a new application action.
