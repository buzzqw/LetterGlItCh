#!/usr/bin/env bash
#
# Costruisce il pacchetto Debian/Ubuntu in dist/.
# Richiede: build-essential, pkg-config, libcairo2-dev, libx11-dev,
#           libxext-dev, dpkg-dev.
#
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"

version=$(awk -F'"' '/^#define VERSION/ { print $2; exit }' letterglitch.c)
[ -n "$version" ] || { echo "versione non trovata in letterglitch.c" >&2; exit 1; }

command -v dpkg-deb >/dev/null 2>&1 || {
    echo "errore: dpkg-deb non trovato (installa dpkg-dev)" >&2
    exit 1
}

arch=amd64
pkg=letterglitch
stage=$(mktemp -d)
chmod 755 "$stage"
trap 'rm -rf "$stage"' EXIT

make clean >/dev/null 2>&1 || true
make letterglitch CFLAGS="-O2 -g -std=gnu17 -Wall -Wextra"

install -Dm755 letterglitch "$stage/usr/lib/xscreensaver/letterglitch"
install -d "$stage/usr/bin"
ln -s /usr/lib/xscreensaver/letterglitch "$stage/usr/bin/letterglitch"

install -Dm644 letterglitch.xml \
    "$stage/usr/share/xscreensaver/config/letterglitch.xml"

mkdir -p "$stage/usr/share/applications/screensavers"
sed 's|@BIN@|/usr/lib/xscreensaver/letterglitch|g' \
    letterglitch.desktop.in \
    > "$stage/usr/share/applications/screensavers/letterglitch.desktop"

install -Dm644 README.md "$stage/usr/share/doc/letterglitch/README.md"
install -Dm644 LICENSE "$stage/usr/share/doc/letterglitch/LICENSE"
install -Dm644 preview.png "$stage/usr/share/doc/letterglitch/preview.png"

install -d "$stage/usr/share/man/man6"
gzip -c letterglitch.6 > "$stage/usr/share/man/man6/letterglitch.6.gz"
chmod 644 "$stage/usr/share/man/man6/letterglitch.6.gz"

mkdir -p "$stage/DEBIAN"
cat > "$stage/DEBIAN/control" <<EOF
Package: $pkg
Version: $version
Section: x11
Priority: optional
Architecture: $arch
Depends: libc6 (>= 2.34), libcairo2, libx11-6, libxext6
Recommends: xscreensaver | xfce4-screensaver
Maintainer: buzzqw <azanzani@gmail.com>
Homepage: https://github.com/buzzqw/LetterGlItCh
Description: Neon letter-glitch screensaver for X11
 LetterGlItCh is a bright neon letter-glitch screensaver inspired by
 tpoe.dev. It works with xscreensaver and xfce4-screensaver and can be
 configured from xscreensaver-settings.
EOF

{
    echo "Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/"
    echo "Upstream-Name: LetterGlItCh"
    echo "Source: https://github.com/buzzqw/LetterGlItCh"
    echo
    echo "Files: *"
    echo "Copyright: 2026 buzzqw"
    echo "License: MIT"
    sed 's/^/ /' LICENSE
} > "$stage/usr/share/doc/letterglitch/copyright"

mkdir -p dist
out="dist/${pkg}_${version}_${arch}.deb"
dpkg-deb --build --root-owner-group "$stage" "$out"
echo "Creato $out"
