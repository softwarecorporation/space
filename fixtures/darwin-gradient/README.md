# Shortcut recorder gradients

Spectacle 1.2 creates two-stop `NSGradient` values when drawing its shortcut recorder. This macOS 10.12 SDK executable checks the values independently of drawing. It keeps each gradient alive past its colors' autorelease pool, reads each stop through the SDK's optional output pointers, and compares asymmetric device RGB samples with macOS. Interpolation weights RGB by alpha; two transparent stops give a transparent black interior. At either end the sample preserves the stop's original color model.

The same x86_64 executable runs on macOS and in the Space Darwin personality. The Space-only `draw` and `bad-index` activations must exit 127 before returning to the caller. The fixture does not require a display grant, implement calibrated-color profile conversion, or present a window.

Rebuild with `bash fixtures/darwin-gradient/rebuild.sh /path/to/MacOSX10.12.sdk out`. The recipe compares the binary byte-for-byte. `scripts/check-foreign-syscalls.sh` runs the positive client again after both refusals.
