# JavaScriptCore adapter

- Keep hosted ROM generation separate from the freestanding MicroQuickJS guest. Put writable engine state in the activation's private zeroed region, not the shared RX image.
- Use the [pinned build and Linux x86-64 image check](README.md) with `MQUICKJS_DIR`. The direct export calls do not test Space loader permissions.
