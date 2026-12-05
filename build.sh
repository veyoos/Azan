#!/bin/bash
# ---------------------------------------------------------------------------
#  اذان‌یار (AzanYar) build script
#
#  Cross-compiles the native Win32/C++/GDI+ application with Zig (which ships a
#  self contained MinGW-w64 toolchain), packs the resources with zig rc and
#  finally produces the single file installer AzanYar-Setup.exe with NSIS.
#
#  Requirements:
#     pip install ziglang            -> zig compiler
#     NSIS 3.x (makensis)            -> apt install nsis  (or tools/build_nsis.sh)
#     pip install pillow arabic-reshaper python-bidi   -> optional UI previews
#
#  Usage:
#     ./build.sh              full build (app + installer)
#     ./build.sh app          only build build/app/AzanYar.exe
#     ./build.sh installer    only rebuild the installer from build/app
#     ./build.sh preview      render the UI of every page to preview/*.png
# ---------------------------------------------------------------------------
set -euo pipefail
cd "$(dirname "$0")"

ZIG="${ZIG:-zig}"
PYICON="python3"
if ! command -v "$ZIG" >/dev/null 2>&1; then
    # zig may live in a virtualenv or in the ziglang pip package
    for cand in /tmp/venv/bin/python3 /tmp/zigvenv/bin/python3 python3; do
        if p=$("$cand" -c 'import ziglang, os; print(os.path.join(os.path.dirname(ziglang.__file__), "zig"))' 2>/dev/null); then
            ZIG="$p"; break
        fi
    done
fi
if ! command -v "$ZIG" >/dev/null 2>&1 && [ ! -x "$ZIG" ]; then
    echo "error: zig not found (pip install ziglang, or export ZIG=/path/to/zig)" >&2
    exit 1
fi

TARGET="${1:-all}"
OUT=build
OBJ=$OUT/obj
APP=$OUT/app
mkdir -p "$OBJ" "$APP/assets/azan" "$APP/assets/fonts"

build_app() {
    echo "==> generating data tables"
    # icons are derived from one master image (app/assets/icon-master.png);
    # skipped when pillow is not installed, the generated files are committed
    if [ -f app/assets/icon-master.png ]; then
        "$PYICON" -c 'import PIL' 2>/dev/null && "$PYICON" tools/gen_icons.py >/dev/null || true
    fi
    # the interface icon sheet is derived from the uploaded artwork in
    # app/assets/icons; the generated sheet is committed, so this is a no-op
    # when pillow is missing
    "$PYICON" -c 'import PIL' 2>/dev/null && "$PYICON" tools/gen_icon_sheet.py >/dev/null || true
    python3 tools/gen_occasions.py
    # the generated form tables are committed; fontTools is only needed to regen
    if [ -f app/assets/fonts/BYekan-Azan.ttf ] && python3 -c 'import fontTools' 2>/dev/null; then
        python3 tools/gen_arabic_forms.py
    else
        echo "    (fontTools not installed - keeping the committed gen_arabic_forms.h)"
    fi

    echo "==> compiling resources"
    # the .rc is UTF-8 without a BOM (/c forces that code page); run it from the
    # resource folder so the image paths stay short
    ( cd app/res && "$ZIG" rc /c 65001 app.rc "../../$OBJ/app.res" )

    echo "==> compiling sources"
    SRC="app/src/util.cpp app/src/dates.cpp app/src/prayer.cpp app/src/occasions.cpp
         app/src/textshaper.cpp app/src/theme.cpp app/src/ui.cpp app/src/audio.cpp
         app/src/contacts.cpp app/src/shell.cpp app/src/screen_home.cpp
         app/src/screen_calendar.cpp app/src/screen_contacts.cpp app/src/screen_azan.cpp
         app/src/screen_settings.cpp app/src/screen_about.cpp app/src/reminder.cpp
         app/src/main.cpp"
    FLAGS="-target x86_64-windows-gnu -std=c++17 -O2 -ffunction-sections -fdata-sections
           -fno-exceptions -fno-rtti -DUNICODE -D_UNICODE"
    OBJS=""
    for f in $SRC; do
        o="$OBJ/$(basename "${f%.cpp}").o"
        "$ZIG" c++ $FLAGS -c -o "$o" "$f"
        OBJS="$OBJS $o"
    done

    echo "==> linking"
    "$ZIG" c++ -target x86_64-windows-gnu -O2 -o "$OBJ/AzanYar.exe" $OBJS "$OBJ/app.res" \
        -lgdiplus -lgdi32 -luser32 -lshell32 -lole32 -loleaut32 -lcomdlg32 -lcomctl32 \
        -ladvapi32 -lwinmm -luuid -ldwmapi -lshlwapi \
        -Wl,--subsystem,windows -Wl,--gc-sections \
        -municode -static
    mv -f "$OBJ/AzanYar.exe" "$APP/AzanYar.exe"
    rm -f "$APP/AzanYar.pdb"

    echo "==> copying assets"
    cp app/assets/fonts/BYekan-Azan.ttf "$APP/assets/fonts/" 2>/dev/null || true
    cp app/assets/icons/icon.png "$APP/assets/" 2>/dev/null || true
    cp app/assets/azan/*.mp3 "$APP/assets/azan/"
    cp installer/license-fa.txt "$APP/" 2>/dev/null || true
    cp "installer/راهنما.txt" "$APP/" 2>/dev/null || true
    cp LICENSE-THIRD-PARTY.txt "$APP/" 2>/dev/null || true
    printf 'AzanYar 1.0.7\r\nAuthor: Moien Farzan\r\nOffline Windows application.\r\n' > "$APP/version.txt"
}

build_installer() {
    echo "==> building the installer"
    if ! command -v makensis >/dev/null 2>&1; then
        export PATH="$PWD/tools/nsis/bin:$PATH"
        export NSISDIR="$PWD/tools/nsis/share/nsis"
    fi
    # makensis crashes on non-ASCII file names unless a UTF-8 locale is active
    LC_ALL=C.UTF-8 makensis -V2 installer/AzanYar.nsi
    ls -la AzanYar-Setup.exe
}

build_preview() {
    echo "==> building the preview harness (Linux, GDI+ recorder)"
    g++ -std=c++17 -O1 -DAZAN_PREVIEW -I DevTools/preview/shim -I app/src \
        -o build/preview_dev DevTools/preview/main.cpp DevTools/preview/stubs.cpp \
        app/src/util.cpp app/src/dates.cpp app/src/prayer.cpp app/src/occasions.cpp \
        app/src/textshaper.cpp app/src/theme.cpp app/src/ui.cpp app/src/contacts.cpp \
        app/src/shell.cpp app/src/screen_home.cpp app/src/screen_calendar.cpp \
        app/src/screen_contacts.cpp app/src/screen_azan.cpp app/src/screen_settings.cpp \
        app/src/screen_about.cpp app/src/reminder.cpp
    mkdir -p preview
    # the rasteriser needs pillow; look for an interpreter that has it
    PY=""
    for cand in python3 /tmp/venv/bin/python3 /tmp/zigvenv/bin/python python; do
        if "$cand" -c 'import PIL' 2>/dev/null; then PY="$cand"; break; fi
    done
    if [ -z "$PY" ]; then
        echo "pillow is required for the preview: pip install pillow" >&2
        exit 1
    fi
    for page in 0 1 2 3 4 5; do
        for mode in light dark; do
            ./build/preview_dev $page $mode 1240 820 > "/tmp/frame_${page}_${mode}.json"
            "$PY" DevTools/preview/render.py "/tmp/frame_${page}_${mode}.json" \
                "preview/page${page}_${mode}.png" >/dev/null
        done
    done
    ls preview/
}

build_tests() {
    echo "==> logic tests"
    mkdir -p build
    g++ -std=c++17 -O1 -I tests/shim -I app/src -o build/logic_test tests/logic_test.cpp \
        app/src/util.cpp app/src/dates.cpp app/src/prayer.cpp app/src/occasions.cpp \
        app/src/textshaper.cpp
    ./build/logic_test
    # every visible character must exist in the bundled font
    PY_TXT=$(command -v python3)
    if "$PY_TXT" -c 'import fontTools' 2>/dev/null; then
        "$PY_TXT" tools/check_text.py
    elif [ -x /tmp/venv/bin/python ] && /tmp/venv/bin/python -c 'import fontTools' 2>/dev/null; then
        /tmp/venv/bin/python tools/check_text.py
    else
        echo "    (fontTools not installed - skipping the text check)"
    fi
}

case "$TARGET" in
    app)       build_app ;;
    tests)     build_tests ;;
    installer) build_installer ;;
    preview)   build_preview ;;
    all|*)     build_app; build_installer ;;
esac

echo
echo "done."
