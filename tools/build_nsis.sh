#!/bin/bash
# ---------------------------------------------------------------------------
#  Builds a Linux-native makensis (NSIS 3.06.1) so that AzanYar-Setup.exe can
#  be produced without a Windows machine or Wine.
#
#  Results:
#    tools/nsis/bin/makensis                  the compiler
#    tools/nsis/share/nsis/...                Include / Stubs / Plugins / Contrib
#    tools/nsis/share/nsis/Contrib/UIs/*.exe  the Modern UI dialog templates
#
#  build.sh picks the binary up automatically.  Everything is built from source
#  because the official NSIS binaries are not downloadable from this sandbox.
#
#  requirements: g++/make, curl + tar, python3.  NSIS itself is a SCons project,
#  so a throw-away virtualenv with scons (and ziglang) is created in $WORK.
# ---------------------------------------------------------------------------
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT="$PWD"
WORK="${WORK:-/tmp/nsis-build}"
VERSION="${NSIS_VERSION:-v3061}"
ZLIB_VERSION="${ZLIB_VERSION:-v1.3.1}"

mkdir -p "$WORK"
cd "$WORK"

# ---- toolchain: scons + zig -------------------------------------------------
VENV="$WORK/venv"
if [ ! -x "$VENV/bin/python" ]; then
    echo "==> creating $VENV"
    python3 -m venv "$VENV"
fi
"$VENV/bin/pip" -q install --upgrade pip >/dev/null 2>&1 || true
"$VENV/bin/pip" -q install scons >/dev/null
if ! "$VENV/bin/python" -c 'import ziglang' 2>/dev/null; then
    "$VENV/bin/pip" -q install ziglang >/dev/null
fi
SCONS="$VENV/bin/scons"
ZIG="$("$VENV/bin/python" -c 'import ziglang, os; print(os.path.join(os.path.dirname(ziglang.__file__), "zig"))')"

# ---- zlib (makensis links against it) ---------------------------------------
if [ ! -f "$WORK/zlib/lib/libz.a" ]; then
    echo "==> building zlib $ZLIB_VERSION"
    curl -sSL -o zlib.tar.gz "https://codeload.github.com/madler/zlib/tar.gz/refs/tags/$ZLIB_VERSION"
    rm -rf zlib-src && mkdir zlib-src
    tar xzf zlib.tar.gz -C zlib-src --strip-components=1
    ( cd zlib-src && ./configure --prefix="$WORK/zlib" >/dev/null && make -j"$(nproc)" >/dev/null \
        && make install >/dev/null )
fi

# ---- NSIS sources -----------------------------------------------------------
if [ ! -d nsis-src ]; then
    echo "==> fetching NSIS $VERSION"
    curl -sSL -o nsis.tar.gz "https://codeload.github.com/nsis-dev/nsis/tar.gz/refs/tags/$VERSION"
    mkdir nsis-src
    tar xzf nsis.tar.gz -C nsis-src --strip-components=1
fi
cd nsis-src
# the 2020 SConscripts still use the Python 2 dict API
python3 - <<'PY'
import re, pathlib
p = pathlib.Path('Contrib/ExDLL/SConscript')
s = p.read_text()
s2 = re.sub(r"env\.has_key\('(\w+)'\)", r"'\1' in env", s)
if s2 != s:
    p.write_text(s2)
    print('patched Contrib/ExDLL/SConscript for Python 3')
PY

echo "==> building makensis (stubs, plugins, utils and docs are skipped)"
# SKIPMISC takes out the Windows-only helper dlls (AdvSplash, ExDLL, ...); they
# are not needed to produce our installer and need a mingw cross compiler.
"$SCONS" -j"$(nproc)" makensis \
    SKIPMISC=all SKIPPLUGINS=all SKIPPLUGINSAPI=all SKIPPEDPLUGINS=all \
    SKIPSTUBS=all SKIPUTILS=all SKIPDOC=all \
    APPEND_CPPPATH="$WORK/zlib/include" APPEND_LIBPATH="$WORK/zlib/lib" >/dev/null

mkdir -p "$ROOT/tools/nsis/bin" "$ROOT/tools/nsis/share/nsis"
cp build/urelease/makensis/makensis "$ROOT/tools/nsis/bin/"
cp COPYING "$ROOT/tools/nsis/COPYING"
# headers and the contrib tree are plain files; the Windows stubs themselves
# cannot be produced without a mingw cross compiler, so the ones already in the
# tree are kept (makensis only needs *-unicode and *-ansi for x86).
# Copy the source tree *over* the committed one (never delete first): the
# committed tree carries the prebuilt files that cannot be produced here, such
# as the plugin dlls and the Contrib/nsDialogs headers.
if [ -d Include ]; then
    rm -rf "$ROOT/tools/nsis/share/nsis/Include"
    cp -r Include "$ROOT/tools/nsis/share/nsis/"
fi
for d in Contrib Menu; do
    [ -d "$d" ] || continue
    cp -r "$d/." "$ROOT/tools/nsis/share/nsis/$d/"
done
# the plugin dlls are prebuilt binaries that only ship in the Windows package
# (nsDialogs.nsh and friends live in Contrib, which was copied above)
if [ -d Plugins ]; then cp -r Plugins "$ROOT/tools/nsis/share/nsis/"; fi
cp nsisconf.nsh "$ROOT/tools/nsis/share/nsis/"
if ! ls "$ROOT/tools/nsis/share/nsis/Stubs"/*-unicode >/dev/null 2>&1; then
    echo "!! the unicode stubs are missing from tools/nsis/share/nsis/Stubs" >&2
    echo "   (they are committed to the repository; restore them with git checkout)" >&2
    exit 1
fi

# ---- Modern UI dialog templates --------------------------------------------
# MUI2 needs the pre-compiled dialog templates (Contrib/UIs/*.exe).  They are
# ordinary Win32 resources, so they are rebuilt here from the .rc sources with
# zig's resource compiler.  zig rc has no <windows.h>, hence the tiny converter.
echo "==> building the Modern UI templates"
UIS="$ROOT/tools/nsis/share/nsis/Contrib/UIs"
"$VENV/bin/python" - "$UIS" "$ROOT/build" <<'PY'
import re, sys, pathlib
uis, outdir = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
outdir.mkdir(parents=True, exist_ok=True)

# style constants used by the templates (values from winuser.h / commctrl.h)
styles = {
    'WS_POPUP': 0x80000000, 'WS_CHILD': 0x40000000, 'WS_MINIMIZEBOX': 0x20000,
    'WS_MAXIMIZEBOX': 0x10000, 'WS_VISIBLE': 0x10000000, 'WS_CLIPSIBLINGS': 0x4000000,
    'WS_BORDER': 0x800000, 'WS_DLGFRAME': 0x400000, 'WS_VSCROLL': 0x200000,
    'WS_HSCROLL': 0x100000, 'WS_SYSMENU': 0x80000, 'WS_THICKFRAME': 0x40000,
    'WS_GROUP': 0x20000, 'WS_TABSTOP': 0x10000, 'WS_CAPTION': 0xC00000,
    'WS_DISABLED': 0x8000000,
    'DS_FIXEDSYS': 0x8, 'DS_CONTROL': 0x400, 'DS_CENTER': 0x800, 'DS_MODALFRAME': 0x80,
    'DS_SETFONT': 0x40, 'DS_SHELLFONT': 0x48,
    'ES_AUTOHSCROLL': 0x80, 'ES_READONLY': 0x800, 'ES_MULTILINE': 0x4,
    'ES_WANTRETURN': 0x1000,
    'BS_AUTOCHECKBOX': 0x3, 'BS_AUTORADIOBUTTON': 0x9, 'BS_GROUPBOX': 0x7,
    'CBS_DROPDOWNLIST': 0x3, 'SS_BLACKRECT': 0x4, 'SS_ETCHEDHORZ': 0x10,
    'SS_NOPREFIX': 0x80, 'SS_LEFTNOWORDWRAP': 0xC, 'SS_BITMAP': 0xE,
    'LVS_REPORT': 0x1, 'LVS_SINGLESEL': 0x4, 'LVS_NOCOLUMNHEADER': 0x40,
    'LVS_SHOWSELALWAYS': 0x8, 'TVS_HASBUTTONS': 0x1, 'TVS_HASLINES': 0x2,
    'TVS_LINESATROOT': 0x4, 'TVS_DISABLEDRAGDROP': 0x10,
}
literal = {'RICHEDIT_CLASS': '"RichEdit20A"', 'LANG_ENGLISH': '0x9', 'SUBLANG_ENGLISH_US': '0x1'}

header = (uis / 'resource.h').read_text(encoding='latin-1')
ids = dict(re.findall(r'#define\s+(ID\w+)\s+(-?\d+)', header))

for name in ('modern', 'modern_headerbmp', 'modern_headerbmpr'):
    src = (uis / (name + '.rc')).read_text(encoding='latin-1')
    for k in sorted(literal, key=len, reverse=True):
        src = re.sub(r'\b%s\b' % k, literal[k], src)
    for k in sorted(styles, key=len, reverse=True):
        src = re.sub(r'\b%s\b' % k, str(styles[k]), src)
    src = re.sub(r'\b(ID\w+)\b', lambda m: ids.get(m.group(1), m.group(1)), src)
    src = src.replace('#include "resource.h"', '')
    src = src.replace('LANGUAGE LANG_ENGLISH, SUBLANG_ENGLISH_US', 'LANGUAGE 0x9, 0x1')
    (outdir / (name + '.rc')).write_text(src, encoding='latin-1')
PY

printf 'int main(){return 0;}\n' > "$ROOT/build/ui-stub.cpp"
for name in modern modern_headerbmp modern_headerbmpr; do
    "$ZIG" rc "$ROOT/build/$name.rc" "$ROOT/build/$name.res"
    "$ZIG" c++ -target x86_64-windows-gnu -o "$UIS/$name.exe" \
        "$ROOT/build/ui-stub.cpp" "$ROOT/build/$name.res" -Wl,--subsystem,windows
done

echo "==> done: tools/nsis/bin/makensis"
NSISDIR="$ROOT/tools/nsis/share/nsis" "$ROOT/tools/nsis/bin/makensis" -VERSION
