# NSAppleScript without a scripting component

The SDK client checks two source-initialized objects, an explicit copy, a missing file, and an existing file in the guest's selected bundle resources. It releases the original CF string and script before reading the copies. A compile or execute attempt must fail, leave `isCompiled` false, and return no event descriptor. The URL initializer consumes its receiver on failure; messaging that nil result is the path used by Spectacle's Accessibility preferences action.

`Foundation.framework/Headers/NSAppleScript.h` specifies an autoreleased **NSDictionary**, not an NSError. Its keys are optional. `NSAppleScriptErrorMessage` contains an NSString and `NSAppleScriptErrorNumber`, when present, contains an NSNumber. `CarbonCore.framework/Headers/MacErrors.h` defines `fnfErr` (−43, file not found) and `errOSACantOpenComponent` (−1762, cannot connect to the scripting system). Space uses the former only for guest `ENOENT`; the latter describes the missing component, not a syntax error or a refusal by a Settings process. The provider doesn't parse the file, launch Settings, send an Apple event, or run host commands. Without the NSNumber provider, its diagnostic has a message only.

The test checks the CF types and codes, a retained error after its pool drains, both NULL and prefilled out pointers, and 256 ARC writebacks with separate pool drains. The small object arena would run out if each failure allocated a dictionary. Error dictionaries are immutable and cached within one activation; distinct script instances do not share source state.

Rebuild with Clang and LLD 19 and the macOS 10.12 SDK:

```sh
b=.amp/in/orb-backup
out=$b/applescript-fixture
bash fixtures/darwin-applescript/rebuild.sh "$b/apple-cli/apple-sdks/MacOSX10.12.sdk" "$out"
```

Put `client.macho` in a test `.app`, select an existing `Settings.scpt` using `--bundle-resource Settings.scpt`, and run `darwinrun probe /Applications/Probe.app/Contents/Resources/Settings.scpt`. Include libSystem, Foundation, libobjc and CoreFoundation; add the XML provider when using XML Foundation. The input may be any regular file: Space is testing lookup and lack of a scripting component, not interpretation of the bytes. The focused run used Spectacle's original compiled resource under that shorter guest filename. Success prints `NSAppleScript: independent source, missing file and unavailable component PASS` and exits 0.
