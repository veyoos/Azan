# tests

`logic_test.cpp` checks the pure logic (no Win32): Jalali <-> Gregorian conversion
round-trips (1206..1450), the known year anchors (1403/1404/1405/1408), leap years,
weekday mapping, prayer times for Tehran against a reference, occasion lookups and
Arabic/Persian text shaping (presentation forms + visual order).

It compiles against the tiny Win32 shims in `tests/shim/` and runs on Linux:

```bash
g++ -std=c++17 -Itests/shim -Iapp/src -o build/logic_test tests/logic_test.cpp \
    app/src/{dates,prayer,occasions,textshaper,util}.cpp
./build/logic_test          # -> ALL TESTS PASSED (0 failures)
```

`DevTools/preview` re-uses the same source files with a *recording* GDI+
implementation: `build/preview_dev <page> <light|dark> [w] [h]` prints a JSON
display list that `DevTools/preview/render.py` rasterises with Pillow, so the real
UI can be reviewed without a Windows machine (`./build.sh preview`).
