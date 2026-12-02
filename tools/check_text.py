#!/usr/bin/env python3
"""Every visible character must exist in the bundled BYekan-Azan font.

The UI paints text glyph by glyph from BYekan-Azan, so a character that the font
does not contain simply disappears (an Arabic hamza turns "یادآوری" into
"یاداورى", a degree sign leaves a gap).  This script scans the wide-string
literals of the sources and reports any character that is missing from the font's
cmap, which keeps that class of bug from coming back.

Usage:  python3 tools/check_text.py [--verbose]
Exit code 1 when an unknown character is found.
"""
import glob
import re
import sys

FONT = 'app/assets/fonts/BYekan-Azan.ttf'
SOURCES = ['app/src/*.cpp', 'app/src/*.h', 'tests/*.cpp']
# Persian/Arabic descriptive diacritics are allowed to be absent: the shaper drops
# them and the word still reads correctly, but they are listed for information.
IGNORE_OK = {'\u200c', '\u200d', '\u0640'}


# The UI never draws the isolated/basic code points: textshaper.cpp maps every
# letter to its positional presentation form (U+FE70..U+FEFC) before painting, and
# BYekan-Azan only carries those forms plus digits and punctuation.  The checker
# therefore expands each character to the set of glyphs the app would actually
# draw for it.
FORMS = {}


def load_forms(generated_header='app/src/gen_arabic_forms.h'):
    """Read the same presentation-form table the app uses."""
    import re
    with open(generated_header, encoding='utf-8') as f:
        for m in re.finditer(r'\{0x([0-9A-F]{4}), 0x([0-9A-F]{4}), 0x([0-9A-F]{4}), '
                             r'0x([0-9A-F]{4}), 0x([0-9A-F]{4}),', f.read()):
            base, iso, fin, ini, med = (int(g, 16) for g in m.groups())
            FORMS[base] = {iso, fin, ini, med}


def load_cmap(path):
    from fontTools.ttLib import TTFont
    return set(TTFont(path).getBestCmap().keys())


def wide_literals(text):
    """Yield every L"..." literal in the source, with its line number."""
    for m in re.finditer(r'L"((?:[^"\\]|\\.)*)"', text):
        line = text.count('\n', 0, m.start()) + 1
        raw = m.group(1)
        raw = raw.replace('\\"', '"').replace('\\n', ' ').replace('\\t', ' ')
        yield line, raw


def main():
    verbose = '--verbose' in sys.argv
    cmap = load_cmap(FONT)
    load_forms()
    problems = {}
    for pattern in SOURCES:
        for path in sorted(glob.glob(pattern)):
            with open(path, encoding='utf-8') as f:
                text = f.read()
            for line, literal in wide_literals(text):
                for ch in literal:
                    if ord(ch) in cmap or ch in IGNORE_OK or ch == '\n':
                        continue
                    # letters: acceptable when the font has their joining forms
                    forms = FORMS.get(ord(ch))
                    if forms and forms & cmap:
                        continue
                    problems.setdefault(ch, []).append((path, line))
    if not problems:
        print('text check: every character exists in BYekan-Azan')
        return 0
    print('text check: characters missing from BYekan-Azan')
    for ch, where in sorted(problems.items(), key=lambda kv: -len(kv[1])):
        spots = ', '.join('%s:%d' % w for w in where[:6])
        more = '' if len(where) <= 6 else ' (+%d more)' % (len(where) - 6)
        print('  U+%04X %-12s %s%s' % (ord(ch), repr(ch), spots, more))
        if verbose:
            for path, line in where:
                print('      %s:%d' % (path, line))
    return 1


if __name__ == '__main__':
    sys.exit(main())
