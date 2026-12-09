# Allocating and registering a guest class pair

`class-pair.macho` is an x86-64 macOS 10.12 SDK client of libobjc and
libSystem. It does not link Foundation. It creates a subclass of a compiler-
emitted class, a subclass of that new class, and an independent root class.

The ordinary run checks distinct class and metaclass identities, their isa and
superclass chains, inherited instance size and ivar-backed methods, and a
metaclass override that leaves its parent unchanged. It changes the caller's
name buffer after allocation and writes different values into all 17 requested
indexed bytes on each header. It adds methods, a property, and a protocol
before registration. Name lookup and subclassing must not expose the pending
class, but registration must publish the very same identities. Static names,
pending names, published names, metaclass parents, overflow-sized requests,
arena exhaustion and registry exhaustion must all be refused without leaving
a second class discoverable.

## Run on Space

Build the boot kernel with `IN=$PWD/../inauguration/in-cli/target/release/in`
and `scripts/select-kernel.sh`. Supply boot records `20:class-pair.macho`,
`21:libsystem.bin` and `24:libobjc.bin` to `scripts/pack-sci-image.py`, using
the providers from `scripts/darwin-providers.sh`. Use QEMU CPU
`Nehalem,+rdrand`: the SDK client imports `___stack_chk_guard` and requires
the existing guest random-word provider. Run these commands in one boot:

| Space shell command | Guest output | Process exit |
| --- | --- | ---: |
| `darwinrun pair` | `class pair: PASS` | 0 |
| `darwinrun pair early` | none | 127 |
| `darwinrun pair early-meta` | none | 127 |
| `darwinrun pair bad-register` | none | 127 |
| `darwinrun pair twice` | none | 127 |
| `darwinrun pair` | `class pair: PASS` | 0 |

The refused cases attempt a message to a pending class or metaclass,
registration of a metaclass, and a second registration. The last run must
recover all eight slots, including after an earlier activation exited during
registration. The older libobjc provider refuses this executable before entry.

Rebuild and compare the checked-in Mach-O with Clang/LLD 19 and the
[pinned SDK](../darwin-cli/README.md#rebuild-and-check):

```sh
bash fixtures/darwin-class-pair/rebuild.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk \
  .amp/in/orb-backup/class-pair-rebuild
```

## Runtime boundary

Eight 16-byte registry slots occupy the last 128 bytes of the existing private
libobjc count page. A single upward reservation in the object arena owns both
class records, their RO-layout metadata, indexed bytes, and the copied name
(at most 255 non-NUL bytes). These are RW/NX guest bytes. The metadata writer
lock serializes reservation and registration; readers see initialized pairs
through a release-published class pointer with a registration bit. Method
edits use the existing six-row overlay and existing instruction-section check.
No name lookup returns an unregistered pair. No new mapping or grant is needed.

Records are activation-lifetime. This does not implement `objc_disposeClassPair`,
new ivar definitions, Swift class layout, or `+initialize` scheduling. Separate
SDK clients exercise [caller-supplied class storage](../darwin-inplace-class-pair/)
and [instance construction](../darwin-construct-instance/). An
allocation import binding in signed Sparkle does not mean Spectacle launches.
