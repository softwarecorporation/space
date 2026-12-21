#!/usr/bin/env bash
# Prove the live launcher follows a template edit, not a matching hard-coded fill.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cp -R "$root"/{boot,components,kernel,protocol,scripts,services,ui,assets} "$work/"
cd "$work"
template=ui/shell/launcher/launcher-row.crepus
sed 's/bg-\[#e4e4e7\]/bg-[#a6e3cf]/' "$root/$template" > "$template"
if python3 scripts/crepus_view.py --check "$template" > drift.log 2>&1; then
  echo 'expected stale launcher View IR after changing the selected fill' >&2
  exit 1
fi
grep -qF 'launcher-row.generated.in is stale' drift.log || { cat drift.log >&2; exit 1; }
python3 scripts/crepus_view.py "$template"
python3 scripts/crepus_view.py --check "$template"
# Count work only in the disposable image. The host compares the cold, reopened
# and keyboard-updated panels after the compositor clears the old pixels.
bar=components/display/display-commandbar.in
sed 's/^fn comp-render-launcher()/fn paint-launcher()/' "$root/$bar" > "$bar"
cat >> "$bar" <<'EOF'

fn comp-render-launcher() -> void {
  let cache = view-cache()
  let layouts = load64(cache + VIEW-LAYOUTS)
  let measures = load64(cache + VIEW-MEASURES)
  let hits = load64(cache + VIEW-REUSES)
  paint-launcher()
  if comp-launcher-len == 0 {
    serial-write-cstr(0x3F8, "scene work: ")
    serial-write-dec-wide(0x3F8, load64(cache + VIEW-LAYOUTS) - layouts)
    serial-write-cstr(0x3F8, " ")
    serial-write-dec-wide(0x3F8, load64(cache + VIEW-MEASURES) - measures)
    serial-write-cstr(0x3F8, " ")
    serial-write-dec-wide(0x3F8, load64(cache + VIEW-REUSES) - hits)
    serial-nl(0x3F8)
  }
  return
}
EOF
unset KERNEL_BIN
trap 'cat "$work/launcher/compile.log" >&2' ERR
python3 scripts/check-desktop-launcher.py --in "${IN:?set IN to the absolute compiler path}" \
  --selected-fill a6e3cf --build-dir "$work/launcher" --check-scenes
