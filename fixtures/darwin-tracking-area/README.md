# Recorder badge tracking

Spectacle registers a badge rectangle with `NSTrackingMouseEnteredAndExited |
NSTrackingActiveWhenFirstResponder | NSTrackingEnabledDuringMouseDrag`. This
x86_64 SDK client tests the area as a value and the view as the owner of a
registration. The callback owner is assigned. The area retains the original
user-info dictionary; copying the area takes a snapshot of that dictionary.
The installing view retains the area until removal or teardown.
`trackingAreas` returns an immutable NSArray snapshot. Registration never
retains the view or changes its existing instance layout.

The Space subset accepts concrete `NSTrackingArea` objects for first-responder
enter/exit tracking, with or without the drag flag. Each area has at most one
installing view, with at most 32 areas per view (the Foundation snapshot
capacity). Duplicate registration, removal from another view, and broader
activation modes refuse the activation. No event dispatcher is implemented
here. In particular, a caller-created legacy enter/exit event still has nil
`trackingArea`, even when its `userData` happens to point to the registered
area. No owner is messaged and no surface, seat or first-responder grant is
created by installing an area.

On Intel macOS or Apple silicon with Rosetta, run the comparison modes from
this directory:

```sh
for mode in values registration teardown legacy; do
  arch -x86_64 ./client.macho "$mode" || exit $?
done
```

`denied`, `wrong-view`, `duplicate` and `active-always` are Space-only. The
first probes denied screen, surface and seat access; the others must exit 127.
Rebuild with `bash rebuild.sh /path/to/MacOSX10.12.sdk out`.
