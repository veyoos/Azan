#!/bin/bash
# ---------------------------------------------------------------------------
#  Builds a Linux-native makensis (NSIS 3.06.1) so that AzanYar-Setup.exe can
#  be produced without a Windows machine or Wine.
#
#  The binary ends up in tools/nsis/bin/makensis together with the Modern UI 2
#  resources in tools/nsis/share/nsis.  build.sh picks it up automatically.
#
#  requirements: g++/make, zlib development headers (or zlib built into
#  /usr/local), curl + tar.
# ---------------------------------------------------------------------------
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT="$PWD"
WORK="${WORK:-/tmp/nsis-build}"
VERSION="${NSIS_VERSION:-v3061}"

mkdir -p "$WORK"
cd "$WORK"
if [ ! -d nsis-src ]; then
    echo "==> fetching NSIS $VERSION"
    curl -L -o nsis.tar.gz "https://codeload.github.com/nsis-dev/nsis/tar.gz/refs/tags/$VERSION"
    mkdir nsis-src
    tar xzf nsis.tar.gz -C nsis-src --strip-components=1
fi

echo "==> building makensis (stubs/plugins/venv are skipped: not needed for our script)"
cd nsis-src
make -j"$(nproc)" SKIPSTUBS=all SKIPPEDPLUGINS=all SKIPUTILS=all SKIPDOC=all \
     `# the posix dirreader handles UTF-8 file names as long as the locale is UTF-8` \
     makensis

mkdir -p "$ROOT/tools/nsis/bin" "$ROOT/tools/nsis/share/nsis"
cp build/release/makensis/makensis "$ROOT/tools/nsis/bin/"
cp COPYING "$ROOT/tools/nsis/COPYING"
cp -r Include Stubs Plugins Contrib Menu nsisconf.nsh "${ROOT}/tools/nsis/share/nsis/"
cp -r Contrib/Modern\ UI\ 2 Contrib/UIs Contrib/Graphics "$ROOT/tools/nsis/share/nsis/Contrib/"

echo "==> done: tools/nsis/bin/makensis"
"$ROOT/tools/nsis/bin/makensis" -VERSION
