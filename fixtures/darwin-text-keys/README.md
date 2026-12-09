# AppKit's attributed-string keys

Spectacle 1.2's `SpectacleShortcutRecorder.m` sets four entries in the
dictionary used by `_drawString:inRect:`. The 10.12 SDK declares the four
`NSString *` globals in `AppKit/NSAttributedString.h`; their string values
are not their exported symbol names. The [GNUstep AppKit constant definitions](https://github.com/gnustep/libs-gui/blob/095d3922f92e89acd5aa79d612dd6da91ff1cbcc/Source/externs.m)
independently give all four byte strings, including `NSColor` for
`NSForegroundColorAttributeName`.

`bash rebuild.sh "$SDK" "$OUT"` builds an SDK client with no Foundation load
command. Package its Mach-O with libSystem, libobjc, AppKit and Foundation,
then run `darwinrun keys` twice. Each launch must print `NSFont`, `NSColor`,
`NSParagraphStyle`, `NSShadow`, then `AppKit text keys: PASS`, and exit 0.
It checks the four slots and values are distinct, exercises NSString retain,
copy, release and UTF-8 access, and uses separately constructed equal strings
to look up and remove keys from a real mutable dictionary. Without Foundation,
these strong imports must be refused before entry. No font, color, shadow,
paragraph layout or text drawing implementation is exercised.
