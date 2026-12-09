#!/usr/bin/env bash
# Ricostruisce il pacchetto autoestraente letterglitch-<versione>.run.
set -euo pipefail

cd "$(dirname "$0")"

ver=$(awk -F'"' '/^#define VERSION/ { print $2; exit }' letterglitch.c)
[ -n "$ver" ] || { echo "versione non trovata in letterglitch.c" >&2; exit 1; }

outdir="${OUTDIR:-dist}"
mkdir -p "$outdir"
out="$outdir/letterglitch-$ver.run"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

tar -czf "$tmp/archive.tar.gz" \
    install.sh letterglitch.c letterglitch.xml letterglitch.6 \
    letterglitch.desktop.in LICENSE Makefile README.md make-run.sh

cat > "$out" <<'HEADER'
#!/usr/bin/env bash
# Installer autoestraente di letterglitch. Opzioni: --help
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
echo "Creato $out"
