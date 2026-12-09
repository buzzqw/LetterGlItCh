#!/usr/bin/env bash
#
# Costruisce il pacchetto RPM in dist/.
# Richiede: gcc, make, pkgconfig, cairo-devel, libX11-devel, libXext-devel,
#           rpm-build.
#
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"

version=$(awk -F'"' '/^#define VERSION/ { print $2; exit }' letterglitch.c)
[ -n "$version" ] || { echo "versione non trovata in letterglitch.c" >&2; exit 1; }

command -v rpmbuild >/dev/null 2>&1 || {
    echo "errore: rpmbuild non trovato (installa rpm-build / rpm-tools)" >&2
    exit 1
}

top="$root/build/rpm"
rm -rf "$top"
mkdir -p "$top"/{SOURCES,SPECS,BUILD,BUILDROOT,RPMS,SRPMS}

tar -czf "$top/SOURCES/letterglitch-$version.tar.gz" \
    --transform "s,^,letterglitch-$version/," \
    --owner=0 --group=0 \
    letterglitch.c letterglitch.xml letterglitch.6 letterglitch.desktop.in \
    Makefile README.md LICENSE preview.png

rpmbuild -bb packaging/letterglitch.spec \
    --define "_topdir $top" \
    --define "optflags -O2 -g" \
    --target x86_64

mkdir -p dist
find "$top/RPMS" -name '*.rpm' -exec cp -f {} dist/ \;
echo "Creati:"
ls -1 dist/*.rpm
