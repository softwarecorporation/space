# Detached AppKit progress indicators

`progress-indicator.macho check` constructs two `NSProgressIndicator` objects
through the macOS 10.12 SDK. It checks their runtime class and superclass,
changes one indicator's style and frame, and checks both receivers after each
write. The same executable prints `NSProgressIndicator: PASS` on Space and
macOS. Neither run opens a window.

On Space, `darwinrun progress animate` repeats those checks and sends
`startAnimation:`. The personality gate requires the guest to exit 127 at that
send and a fresh `check` to succeed. Animation is unsupported, not a no-op.

`bash rebuild.sh /path/to/MacOSX10.12.sdk /path/to/output` rebuilds with
Clang/LLD 19 and compares the result with the checked-in executable (SHA-256
`2a5ffecb47edf083efab60044a310e26bd122f01d96ff9b2eb6444ab9edb97d4`).
