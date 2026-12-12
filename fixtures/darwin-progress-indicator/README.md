# Detached AppKit indicators and boxes

`progress-indicator.macho check` constructs two `NSProgressIndicator` objects
through the macOS 10.12 SDK. It checks their runtime class and superclass,
changes one indicator's style and frame, and checks both receivers after each
write. It also creates two `NSBox` views, checks their `NSView` superclass
and default primary type, and verifies independent separator and custom
types after changing a frame. Both Space AppKit builds print
`NSProgressIndicator: PASS`. The check does not open a window.

On Space, `darwinrun progress animate` repeats those checks and sends
`startAnimation:`. The personality gate requires the guest to exit 127 at that
send. `invalid-box` assigns type 5, outside the SDK range 0–4, and must also
exit 127. A fresh `check` must still succeed.

`bash rebuild.sh /path/to/MacOSX10.12.sdk /path/to/output` rebuilds with
Clang/LLD 19 and compares the result with the checked-in executable (SHA-256
`60dfa76a5825b5fe8d670e33a9a38c5338c6b718a72430be5b83e18f80cc9b93`).
