# Desktop and fixture fonts

- Preserve `Geist-OFL.txt` and the Regular, Bold, Mono bank order shared by the packer and `text-utf8.in`. `SpaceSans.ttf` supplies separate Darwin metrics, not the desktop subset.
- From the repo root, use FontTools and `python3 scripts/pack-ttf-asset.py generate` to regenerate `SpaceGeist.ttf`. Locate the tracked `font-asset-spacesans.in` before using `export-in` with the legacy `space-font-spacesans` symbol.
- Run `python3 scripts/check-ttf-font.py --in ../inauguration/in-cli/target/release/in` with the source-built compiler and confirm which executable the suite selected.
