#!/usr/bin/env bash
# Prove the live launcher follows a template edit, not a matching hard-coded fill.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cp -R "$root"/{boot,components,kernel,protocol,scripts,services,ui,assets} "$work/"
cd "$work"
sed 's/bg-\[#e4e4e7\]/bg-[#a6e3cf]/' "$root/ui/launcher-row.crepus" > ui/launcher-row.crepus
if python3 scripts/crepus_view.py --check ui/launcher-row.crepus > drift.log 2>&1; then
  echo 'expected stale launcher View IR after changing the selected fill' >&2
  exit 1
fi
grep -qF 'launcher-row.generated.in is stale' drift.log || { cat drift.log >&2; exit 1; }
python3 scripts/crepus_view.py ui/launcher-row.crepus
python3 scripts/crepus_view.py --check ui/launcher-row.crepus
unset KERNEL_BIN
trap 'cat "$work/launcher/compile.log" >&2' ERR
python3 scripts/check-desktop-launcher.py --in "${IN:?set IN to the absolute compiler path}" \
  --selected-fill a6e3cf --build-dir "$work/launcher"
