# XML parser

- Treat `tree.h` as a shared binary layout with [Foundation](../darwin-foundation.c). Match the `parse.c` offset assertions and `_space_xml_parse_v2` export when changing the layout.
- Build with `EXPAT_DIR` via `scripts/build-darwin-xml.sh`. Run `python3 services/darwin-xml/check-worker.py out/xml.bin` on the built x86-64 image to exercise concurrent parsing without Foundation's lock.
