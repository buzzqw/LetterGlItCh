#!/usr/bin/env bash
# Costruisce .deb, .rpm e .run in dist/.
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"

mkdir -p dist
./packaging/build-deb.sh
./packaging/build-rpm.sh
./make-run.sh

echo
echo "Artifact in dist/:"
ls -lh dist/
