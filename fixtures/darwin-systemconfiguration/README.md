# SystemConfiguration dynamic store keys

Launch `keys.macho` twice with no arguments in the same Space session. Each
launch must print `SystemConfiguration keys: PASS` followed by LF, write
nothing to stderr, and exit 0. The client builds keys, not a connection to
`configd`: it does not read the host's computer name, console user, or proxies.

The client checks `objc_lookUpClass("NSString")` (failure exit 1) and creates
all four keys before reading any of them. For each key it checks that
`CFRetain` returns the same pointer, releases the Create reference, checks
`-[NSString length]` and every byte of `-[NSString UTF8String]` including the
terminating NUL, then releases the retain. It makes the same checks on the
two borrowed domain constants, releasing only its own retain. Exit 8 means
`puts` failed. A nonzero exit in the following table identifies the value
that failed a check.

| Exit | SDK symbol | Expected bytes, excluding NUL |
| ---: | --- | --- |
| 2 | [`SCDynamicStoreKeyCreateComputerName`](https://github.com/apple-oss-distributions/configd/blob/696eabfb5bee7f51570ca993e78a5c1280b3265d/SystemConfiguration.fproj/SCDHostName.c#L107-L114) | `Setup:/System` |
| 3 | [`SCDynamicStoreKeyCreateConsoleUser`](https://github.com/apple-oss-distributions/configd/blob/696eabfb5bee7f51570ca993e78a5c1280b3265d/SystemConfiguration.fproj/SCDConsoleUser.c#L70-L78) | `State:/Users/ConsoleUser` |
| 4 | [`SCDynamicStoreKeyCreateHostNames`](https://github.com/apple-oss-distributions/configd/blob/696eabfb5bee7f51570ca993e78a5c1280b3265d/SystemConfiguration.fproj/SCDHostName.c#L396-L404) | `Setup:/Network/HostNames` |
| 5 | [`SCDynamicStoreKeyCreateProxies`](https://github.com/apple-oss-distributions/configd/blob/696eabfb5bee7f51570ca993e78a5c1280b3265d/SystemConfiguration.fproj/SCProxies.c#L42-L48), via [network global entity](https://github.com/apple-oss-distributions/configd/blob/696eabfb5bee7f51570ca993e78a5c1280b3265d/SystemConfiguration.fproj/SCDKeys.c#L66-L78) | `State:/Network/Global/Proxies` |
| 6 | `kSCDynamicStoreDomainState` | `State:` |
| 7 | `kSCDynamicStoreDomainSetup` | `Setup:` |

The links above use Apple's `configd-888.30.2`, the version named by the
10.12 SDK's link stub. Its [schema constants](https://github.com/apple-oss-distributions/configd/blob/696eabfb5bee7f51570ca993e78a5c1280b3265d/SystemConfiguration.fproj/SCSchemaDefinitions.c)
supply the components and both domain prefixes. The SDK [documents the domain
strings](https://github.com/phracker/MacOSX-SDKs/blob/041600eda65c6a668f66cb7d56b7d1da3e8bcc93/MacOSX10.12.sdk/System/Library/Frameworks/SystemConfiguration.framework/Versions/A/Headers/SCSchemaDefinitions.h#L397-L398)
and [declares the Create ownership rules](https://github.com/phracker/MacOSX-SDKs/blob/041600eda65c6a668f66cb7d56b7d1da3e8bcc93/MacOSX10.12.sdk/System/Library/Frameworks/SystemConfiguration.framework/Versions/A/Headers/SCDynamicStoreKey.h#L174-L260).

## Rebuild and inspect

Use Clang/LLD 19.1.7 and the [existing sparse macOS 10.12 SDK checkout](../darwin-appkit/README.md#rebuild-and-inspect) at revision `041600eda65c6a668f66cb7d56b7d1da3e8bcc93`. From the repo root:

```bash
work=.amp/in/orb-backup/apple-cli
git -C "$work/apple-sdks" sparse-checkout add MacOSX10.12.sdk/System/Library/Frameworks/SystemConfiguration.framework
bash fixtures/darwin-systemconfiguration/rebuild.sh "$work/apple-sdks/MacOSX10.12.sdk" "$work/sc-keys"
llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$work/sc-keys/keys.macho"
```

The rebuild compares the x86_64 PIE byte-for-byte with the fixture (13,424
bytes). SHA-256: `b6172ea601ba9609b519b97699d457755cc90c62909f9f89c381ad3f695f04b5`
for `keys.m`, `4fc245bda2ea1c675bf20cc4a26c4003d31ce4eabbf095e10bbcd896c3c789c7` for `keys.macho`.

| Ordinal | Direct load command | Bound symbols |
| ---: | --- | --- |
| 1 | `/System/Library/Frameworks/SystemConfiguration.framework/Versions/A/SystemConfiguration` | `_kSCDynamicStoreDomainSetup`, `_kSCDynamicStoreDomainState` (GOT); `_SCDynamicStoreKeyCreateComputerName`, `_SCDynamicStoreKeyCreateConsoleUser`, `_SCDynamicStoreKeyCreateHostNames`, `_SCDynamicStoreKeyCreateProxies` (lazy) |
| 2 | `/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation` | `_CFRelease`, `_CFRetain` (lazy) |
| 3 | `/usr/lib/libSystem.B.dylib` | `dyld_stub_binder` (GOT); `_puts` (lazy) |
| 4 | `/usr/lib/libobjc.A.dylib` | `_objc_msgSend` (GOT); `_objc_lookUpClass` (lazy) |

`NSString.h` supplies the method signatures only. There is no direct Foundation
load command or NSString class-symbol import, so directly loading Foundation
cannot mask a missing transitive provider in the relaunch test.
