# Bounded native SCI validation

`components/sci-validate.in` implements an allocation-free byte-format validator.
The caller must supply an independently trusted readable extent; the size field
inside an image is not evidence that its backing memory exists. Boot discovery
now validates against the trusted boot-table extent before returning an image.
Known boot images are checked again before runtime lifecycle allocation; file
ingestion checks the actual bytes read. Supervisor-only tests may still use the
legacy raw-address staging helpers: those require trusted valid backing and do
not independently establish a readable extent.

The bounded profile admits SCI v1/v2 images up to 2 MiB, with aligned virtual
image ranges below 4 GiB. V2 checks both 16-byte record tables in
[export-before-import order](../sci-schema.md#v2-image-layout) when both are nonempty,
bounded nonempty NUL-terminated names (255 bytes), export offsets into the payload,
and five-byte `call rel32` import patches wholly inside the payload. Import patch
sites cannot overlap. Counts are limited to 4096 exports and 512 imports; every
read is preceded by extent checks. Validation allocates and modifies nothing.

This is structural validation, not native code protection. The format does not
identify executable instruction boundaries or separate code and data sections.
The validator cannot authenticate code, prove arbitrary instruction safety, or
turn trusted CPL0 SCI applications into isolated processes. Capability/name
binding, displacement range, provider lifetime and optional GUI profile admission
remain separate loader responsibilities.

Native CI runs 65 format cases plus the seven SCI files from the successful
dynamic-module boot in each of the default, lean and harden compiler profiles.
To check a different image, pass its path after `--artifacts`:

```sh
python3 scripts/check-sci-validation.py --in /path/to/in \
  --out /tmp/sci-validation --artifacts /path/to/compiled.sci
```

On macOS arm64, `--bootstrap` also runs the same cases on QEMU's AArch64
`virt` machine. Install the Xcode command line tools. Put `python3` and
the tools for both guests on `PATH`:

- The x86 check assembles the boot trampoline with `nasm` and boots the
  images in `qemu-system-x86_64`.
- The ARM check uses `clang`, `ld.lld` and `qemu-system-aarch64`.

Set `INAUGURATION_DIR` to an Inauguration checkout with the native bootstrap
gate and `IN` to its source-built CLI. Export both variables.
From the Space root, run:

```sh
export BUILD_DIR="$(mktemp -d)"
IN_BIN="$IN" bash "$INAUGURATION_DIR/scripts/check-native-bootstrap.sh" --out "$BUILD_DIR/compiler"
bash scripts/check-dynamic-modules.sh
python3 scripts/check-sci-validation.py --in "$IN" --bootstrap "$BUILD_DIR/compiler" \
  --out "$BUILD_DIR/validation" --artifacts "$BUILD_DIR"/{dynmod,consumer,data-consumer,appapi,libspace,user-echo,user-hello}.sci
```

The stage-three `.in` compiler reads the unmodified validator plus a driver
with no toolchain on its search path. The guest reads the bytes with native
loads and prints one decision per case to the serial port. The host checks
the exact sequence and final newline, and records the compiler and kernel
hashes in `validation/report.json`. This checks the validator's decisions,
not execution of x86 payloads on ARM. The three JIT runs still check every
load against the trusted extent. The x86 boot below checks guest execution.

`/tmp/space-sci-validation-first/report.json` records the exact tested source,
compiler and real compiled artifacts, including readable calculator/editor
images. Guarded loads independently detect reads outside the supplied extent.
Cases include truncated headers, negative and excessive counts, arithmetic/range
limits, overlapping tables and import patches, empty/unterminated/oversized
names, invalid opcodes, metadata-target exports and valid zero-table images.
The paired order cases cover adjacent tables and tables with an eight-byte
gap. A single empty table can still bound the payload: the suite checks
whether its offset cuts through an export target or an import instruction.
All three profiles return the expected acceptance result without an out-of-extent
read. This first result is an owning-function proof. Subsequent actual loader
integration is recorded below.

`bash scripts/check-dynamic-modules.sh` boots a compiler-emitted provider and
two consumers in QEMU. The provider prints `0xd9` and `runapp calc` returns `0xda`.
`runapp sysinfo` uses the [cross-page data consumer](../components/guests/dyn-data-consumer.in)
to check non-overlapping and overlapping copies, both comparison directions
and an imported byte fold. Its two printed folds differ after one byte changes.
Their XOR is the command result, `0x88c9071d9`.
The order test moves both intact tables and updates their offsets in the packed
provider, preserving grants, names, targets and call sites. Before the order
check, this image also returned `0xda`. Boot discovery now skips the provider,
the consumer reports `DENIED unresolved import dyn-mod-entry` before entry,
and the shell still accepts `halt`. This tests the native boot path, not the
legacy raw-address helpers.

All five denial boots must reach the shell and acknowledge `halt` without
starting the provider or either consumer. The unresolved-service image has no
consumers. In the other four images, `runapp calc` and `runapp sysinfo` must
report their respective missing imports (`dyn-mod-entry` and `dyn-mod-fold-bytes`)
and return `0xffffffffffffffff`. A bad entry, bad magic or reversed tables
must also prevent `SCI: loading dynmod`.

Set `QEMU_STARTUP_TIMEOUT` to change the host's 300-second wait for QEMU's
pidfile. After startup each boot has 40 seconds to reach the shell, and each
command has 10 seconds to produce its response.

`bash scripts/check-user-sci.sh` boots the same x86 kernel and two user
images twice. With `libspace`, `hello` and `uecho` must bind two and three
calls respectively, print their output, call `sys_exit` and return `0x4849`
and `0x4543` to the shell. Without the library, each command must report
`DENIED unresolved import` before mapping a domain. Both sessions must
acknowledge `halt` and exit QEMU. The transcripts are `serial.log` and
`no-library.log` in `BUILD_DIR`. Its reclaim check then repeats a refused
import, a denied in-guest request and a linked return 80 times on the last
domain and grant, and requires the same graph, heap and resource readings.

`python3 scripts/check-sci-negative.py --in "$IN"` checks the same refusal
against the loader's allocation counters. A packed image must leave the heap,
domains, capabilities and component registry unchanged. The trusted raw-address
case still checks cleanup after a failed bind.

`runtime-image-view.in` looks up extent by the exact boot image address; it does
not retain a mutable "last size" when multiple images are live. The file edges
use their actual read count and compare the complete file header against any
previously sampled header before constructing a process. Shared library
registration refuses importing images: registering exports alone does not bind
dependencies or establish their initialization/lifetime.

`runtime-link-validation.in` resolves all imports and verifies signed rel32
displacements before the first patch or provider mapping. Owned allocator
overrides participate in that same target calculation. Both runtime components
and user guests from the boot table preflight imports before creating any
component, capability or domain. File execution checks the bytes it read before
the same loader runs. Existing
unresolved-symbol diagnostics are preserved. The independent binding model
passes all three compiler profiles, including exact signed limits, one-byte
overflow, unresolved later imports, null/negative targets and allocator overrides:
`/tmp/space-sci-bindings-valid-range/report.json`.

`/workspace/local-evidence/space-sci-admission-fourth/report.json` boots actual
production admission and runs fourteen malformed structure cases, two binding
denials, an importing-provider denial and a truncated-file denial. Each refuses
without changing lifecycle resource counters or free-list head. Valid sysinfo
runs before and after the denials, with an independent host xorshift result.
Source comes from the separately recorded438-file SCI integration snapshot;
it excludes concurrent CPU/counter/personality work. Earlier harness attempts
are preserved: the first used the runtime handoff offset in a file, and the
next selected an interactive app or assumed its return value. These were harness
errors; the final gate uses the packager's0xF00 handoff and the actual sysinfo ABI.

Actual regression proofs include151 normal/136 emitted-abort ephemeral
activations in `/workspace/local-evidence/space-native-lifecycle-checked-images-v2`,
retained ownership in `/workspace/local-evidence/space-native-retained-checked-images`,
and the readable standard GUI in `/workspace/local-evidence/space-standard-gui-checked-images`.
The earlier lifecycle run rejected its expected serial diagnostic after preflight
moved earlier; the production diagnostic was restored and the unchanged gate now
passes. These results do not establish protected native execution or validate
arbitrary legacy raw-address staging callers.
