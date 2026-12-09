# System alert: device and activation test

Spectacle 1.2's `SpectacleWindowPositionManager` calls `NSBeep()` in its
failure-feedback block. The 10.12 SDK (`AppKit/NSGraphics.h`) declares a void
function, not an audio device or a stream. This fixture calls that import in
its own CPL3 executable. It does not run Spectacle's window manager.

Build Space with the source-built Inauguration compiler and build its guest
libraries with `scripts/darwin-providers.sh`. With Clang/LLD 19 and the macOS
10.12 SDK available, run:

```sh
bash fixtures/darwin-beep/check.sh "$SDK" "$KERNEL_BIN" "$PROVIDERS" "$OUT"
```

The test boots QEMU's PC machine with its speaker connected to the WAV
backend, then requests alerts with and without the `--alert` loan in the same
domain. It checks a pair of consecutive alerts, direct trap denial on a GCD
worker despite a main-context loan, and denial after normal exit and after a
guest fault. The denied probe requires carry set and errno `EACCES`; it does
not interpret the SDK's void result as success.

`speaker.wav` contains QEMU's PCM output. The test counts its audible samples
and measures the square wave's frequency. Some QEMU backends omit idle time
instead of writing zero samples. Independently, the test reads the emulated
speaker's enable and gate bits with QMP throughout each request. It requires
`off → on → off → on → off` for the pair and uninterrupted `off` for the denied
launches. Neither the guest nor the monitor programs the device for the test;
only the kernel-linked driver writes it.
