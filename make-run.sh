#!/usr/bin/env bash
# Rebuild the self-extracting letterglitch-<version>.run package.
set -euo pipefail

cd "$(dirname "$0")"

ver=$(awk -F'"' '/^#define VERSION/ { print $2; exit }' letterglitch.c)
[ -n "$ver" ] || { echo "version not found in letterglitch.c" >&2; exit 1; }

outdir="${OUTDIR:-dist}"
mkdir -p "$outdir"
out="$outdir/letterglitch-$ver.run"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

tar -czf "$tmp/archive.tar.gz" \
    install.sh letterglitch.c letterglitch.xml letterglitch.6 \
    letterglitch.desktop.in protocols/*.xml LICENSE Makefile README.md make-run.sh

cat > "$out" <<'HEADER'
#!/usr/bin/env bash
# letterglitch self-extracting installer. Options: --help
set -euo pipefail
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
start=$(awk '/^__ARCHIVE__$/ { print NR + 1; exit }' "$0")
tail -n +"$start" "$0" | tar -xz -C "$tmp"
bash "$tmp/install.sh" "$@"
exit 0
__ARCHIVE__
HEADER

cat "$tmp/archive.tar.gz" >> "$out"
chmod +x "$out"
echo "Created $out"
