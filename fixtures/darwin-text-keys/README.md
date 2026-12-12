# AppKit text keys, pasteboard types and image names

Spectacle 1.2's `SpectacleShortcutRecorder.m` sets four entries in the
dictionary used by `_drawString:inRect:`. The 10.12 SDK declares the four
`NSString *` globals in `AppKit/NSAttributedString.h`; their string values
are not their exported symbol names. The [GNUstep AppKit constant definitions](https://github.com/gnustep/libs-gui/blob/095d3922f92e89acd5aa79d612dd6da91ff1cbcc/Source/externs.m)
independently give all four byte strings, including `NSColor` for
`NSForegroundColorAttributeName`.

Sloth 2.9 also imports two `NSString *` globals from `AppKit/NSPasteboard.h`.
Their legacy values are [NSFilenamesPboardType](https://christiantietze.de/posts/2021/11/nstextview-image-file-pasteboard/)
and [NSStringPboardType](https://christiantietze.de/posts/2022/09/nstextview-plain-text-pasteboard-string-not-included/),
not `public.file-url` and `public.utf8-plain-text`. AppKit owns each read-only
pointer slot and its immutable string for the lifetime of the provider mapping.
Reading a slot does not transfer ownership. These names provide neither an
`NSPasteboard` implementation nor access to a clipboard.

Sloth also imports six `NSImageName` constants from `AppKit/NSImage.h`.
Reading the corresponding NSStrings on macOS gave `NSActionTemplate`,
`NSCaution`, `NSFolder`, `NSNetwork`, `NSPreferencesGeneral` and
`NSSmartBadgeTemplate`. These constants identify images. They do not load
or draw system artwork.

`bash rebuild.sh "$SDK" "$OUT"` builds an SDK client with no Foundation load
command. Package its Mach-O with libSystem, libobjc, AppKit and Foundation,
then run `darwinrun keys` twice. Each launch must print `NSFont`, `NSColor`,
`NSParagraphStyle`, `NSShadow`, then `AppKit text keys: PASS`, and exit 0.
It checks the twelve slots and values are distinct, exercises NSString retain,
copy, release and UTF-8 access, and uses separately constructed equal strings
to look up and remove keys from a real mutable dictionary. Without Foundation,
these strong imports must be refused before entry. No font, color, shadow,
paragraph layout or text drawing implementation is exercised.
