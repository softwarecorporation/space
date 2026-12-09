# NSString uppercase

This SDK-linked client exercises `uppercaseString` on literal, appended and
split-and-trimmed strings. The guest Foundation implementation supports
U+0000 through U+007F (Basic Latin), up to 4095 bytes. It maps `a`–`z` to
`A`–`Z`, including letters after embedded NULs, and preserves every other
supported scalar. Unsupported input stops the activation instead of returning
a partially cased string. This is not general Unicode or localized casing.

`bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory` reproduces the
fixture. `scripts/check-foreign-syscalls.sh` checks success, refusal and a
fresh successful activation in one VM.
