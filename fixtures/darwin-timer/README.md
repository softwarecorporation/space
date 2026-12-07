# Unregistered NSTimer selector callbacks

Run the x86_64 client on macOS:

```sh
./fixtures/darwin-timer/timer.macho check
```

The interval assertions follow observations on macOS 27.2: the one-shot
timer reports zero for a requested delay of 2.5 seconds; the repeating timer
reports 7.25 seconds even after invalidation. Both zero and negative repeat
intervals become 0.0001 seconds. The client never queries `userInfo` after
invalidation: that query crashed in the macOS reference run.

The `TimerProbe` class provides its own `+retain` and `+release`. The client
fires a repeating timer, then a one-shot, then the repeating timer again.
Their callbacks check the timer and `userInfo` by identity. The one-shot
invalidates after one call; the repeating timer invalidates itself inside
its second callback. Two other timers use a zero-argument selector: one is
cancelled before its first fire; the other fires once before cancellation.
Explicitly firing any invalid timer must leave callback counts unchanged.
Success prints `NSTimer: PASS` and exits 0.

The Space gate runs `check`, `scheduled`, `check` in one boot. `scheduled`
must exit 127 after its request marker, without printing the callback marker
or returning to the client (exit 90). It is not a negative test on macOS,
where that selector schedules a real run-loop timer.

## Rebuild and inspect

```sh
bash fixtures/darwin-timer/rebuild.sh \
  .amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk \
  .amp/in/orb-backup/timer-fixture/rebuilt
llvm-objdump-19 --macho --bind fixtures/darwin-timer/timer.macho
```

The 10.12 SDK declares `NSTimer` in the Foundation headers, but its
CoreFoundation stub exports the class. Foundation re-exports CoreFoundation;
libobjc exports `NSObject`, not `NSTimer`. The link orders CoreFoundation
before Foundation, so the subclass superclass binds and the factory class
reference all name CoreFoundation; the root metaclass bind names libobjc.
The rebuild script compares the Clang/LLD 19.1.7 output with the included PIE.
