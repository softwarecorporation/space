# Detached NSLayoutConstraint checks

[layout-constraint.m](layout-constraint.m) uses public AppKit declarations from
the macOS 10.12 SDK. It exercises the constraint factory used by Sparkle,
without loading Sparkle or running a layout pass. Two independent views start
with different frames. The client asks for `left.top == right.bottom + 8` and
`right.top == left.bottom + 12`, both with multiplier 1. It checks the two
object identities, endpoints, attributes, relations, multipliers, constants,
default priorities (1000), and inactive states. After each edit to the first
constraint (constant 8.5, then −3.25, then priority 750.5), it checks every
property of both constraints again. Neither view's frame may change.

## Run

On macOS, run `./layout-constraint.macho check` and `./layout-constraint.macho install`
from this directory on an x86_64-capable Mac. On Space, select the same executable
and pass `check` or `install` as its sole argument. Expected client stdout below;
every displayed line ends with LF.

`check` on either system, exit **0**:

```text
NSLayoutConstraint: PASS
```

`install` on macOS, exit **0**:

```text
NSLayoutConstraint: testing addConstraint:
NSLayoutConstraint: addConstraint: returned
NSLayoutConstraint: installed and removed width: PASS
```

`install` on Space, expected guest refusal, exit **127**:

```text
NSLayoutConstraint: testing addConstraint:
```

`install` first runs the detached checks. It creates a third, inactive constraint
`left.width == 41.75` with no second item, `NSLayoutAttributeNotAnAttribute`
as the second attribute and multiplier 1. `left` is a valid installation target
for its own width. The first marker precedes `[left addConstraint:width]`; the
next marker follows its return, before any further message send. On macOS the
constraint must then be active, and removing it from `left` must deactivate it.
On Space, require the first marker, no second marker and exit 127; a failure in
setup or at a later send does not count. No client path returns 127.

Missing, extra or unknown arguments produce no output and exit 64. Other exits:
1 invalid views or initial frames; 2 invalid constraint identities; 3 incorrect
initial properties; 4–6 incorrect properties after the respective edits; 7 a
changed frame; 8 output failed; 9 invalid or initially active width constraint;
10 inactive after installation; 11 still active after removal.

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [pinned SDK](../darwin-appkit/README.md#rebuild-and-inspect).
From the repository root:

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/layout-constraint/fixture/rebuilt
bash fixtures/darwin-layout-constraint/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/layout-constraint.macho"
```

The script compares the rebuilt PIE byte-for-byte with the included executable
(17,872 bytes; SHA-256 `7d9ddc4476cfb638d1e96bddcfd1f8ec5257a7e636df117cdc9144ad08d89350`).
The SDK link binds `NSView` to AppKit (ordinal 1) and `NSLayoutConstraint` to
Foundation (ordinal 2), unlike Sparkle's AppKit bind. Libobjc (ordinal 3)
provides `objc_msgSend` and `objc_msgSend_stret`; libSystem (ordinal 4) provides
`puts`, `strcmp` and `dyld_stub_binder`. No bind record is rewritten and no
framework implementation is included.
