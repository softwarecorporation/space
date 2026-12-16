# Shared text primitives

- Keep decoding and counting independent of framebuffer and app state. `text-count.in` serves both `app-wc` and the SCI desktop. `text-utf8.in` also feeds the display text path.
- For decoding changes check malformed sequences, fallback glyphs and byte boundaries with `scripts/check-display-output-text.py`. For counts compare the saved document with `runapp wc notes.txt` in `scripts/check-desktop-shells.py`.
