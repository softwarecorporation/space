# NSNotificationCenter selector delivery

`check` requires two calls to `+defaultCenter` to return the same non-nil
center, distinct from a freshly initialized center. It installs four selector
registrations on two instances of the client's `FeedObserver` subclass:

| Center | Observer / selector | Name filter | Sender filter |
| --- | --- | --- | --- |
| Default | first / `receive:` | `FeedUpdated` | first |
| Default | first / `record:` | any | second |
| Default | second / `receive:` | `FeedUpdated` | any |
| Private | second / `record:` | `FeedUpdated` | first |

Each post expects a specific set of callbacks before it returns. The client
rejects missing, duplicate or unexpected deliveries without requiring a
particular order. Inside each callback it checks the notification's name
bytes, sender identity and either nil `userInfo` or its posted `revision`
value. Selective removal must preserve the first observer's other registration;
removing the second observer from the default center must leave its private
registration live. The private center then delivers the same post to `record:`
and the zero-argument `refresh` selector. Neither runs after removal.

## macOS and Space results

* `check`: the included binary printed `NSNotificationCenter: PASS` and exited
  **0** on both macOS 27.2 and Space under QEMU.
* `unsupported`: `write` emits the first line below before registering a block
  observer. macOS returned a token; the client removed it, printed the second
  line and exited **90**. Space printed only the first line and stopped the
  guest with exit **127**.

  ```text
  NSNotificationCenter: sending addObserverForName:object:queue:usingBlock:
  NSNotificationCenter: block registration returned
  ```

* Missing, extra or unknown arguments: no stdout, exit **64**.

Every output line above ends in LF.

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [macOS 10.12 SDK](../darwin-appkit/README.md#rebuild-and-inspect),
revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repository root:

```sh
sdk=.amp/in/orb-backup/apple-cli/apple-sdks/MacOSX10.12.sdk
out=.amp/in/orb-backup/notification-center/fixture/rebuild
bash fixtures/darwin-notification-center/rebuild.sh "$sdk" "$out"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$out/notification-center.macho"
sha256sum "$out/notification-center.macho"
```

The script compares its output byte-for-byte with the included 19,192-byte
x86_64 PIE, SHA-256 `60d806145e18f51fa359eb563c148b86307ffc7c401d2b6be8207b25fe471566`.

| Ordinal | Dependency | Imported symbols |
| --- | --- | --- |
| 1 | libobjc | `_objc_msgSend`, `_OBJC_CLASS_$_NSObject`, `_OBJC_METACLASS_$_NSObject`, `__objc_empty_cache` |
| 2 | Foundation | `_OBJC_CLASS_$_NSNotificationCenter` |
| 3 | CoreFoundation | `_OBJC_CLASS_$_NSDictionary`, `___CFConstantStringClassReference` |
| 4 | libSystem | `__NSConcreteGlobalBlock`, `dyld_stub_binder`, `_strcmp`, `_puts`, `_write` |
