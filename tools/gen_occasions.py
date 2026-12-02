#!/usr/bin/env python3
"""Generate app/src/gen_occasions.h — مناسبت‌های تقویم (شمسی و قمری).

The event data comes from the `persiancal/cal-events` database, a structured
collection of Iranian calendar events (Jalali, Hijri and Gregorian).  Its wording
is aligned with the Persian calendar sites (bahesab.ir / time.ir), and the script
below normalises it so that every character can actually be drawn by the bundled
BYekan-Azan font.

Both kinds of occasion repeat on a fixed day of their own calendar, so the whole
1206..1450 Jalali range is covered without storing a per-year row:

  * Jalali occasions are keyed by (month, day) of the solar year.
  * Hijri occasions are keyed by (month, day) of the lunar year; the app converts
    today's Jalali date to Hijri and looks the day up, which is how the movable
    feasts (Ramadan, Ashura, …) land on the right solar day for any year.

A handful of rule-based occasions (روز جهانی قدس, اربعین, …) are still handled in
occasions.cpp.

usage: python3 tools/gen_occasions.py [path-to-cal-events-checkout]
"""
import os
import re
import subprocess
import sys

REPO = 'https://github.com/persiancal/cal-events.git'
CACHE = '/tmp/cal-events'

# jalali/hijri event key -> the wording used by the Persian calendars.  The keys
# without an entry keep their database title.
TITLE = {
    'nowruz_begin': 'آغاز نوروز',
    'nowruz': 'عید نوروز',
    'islamic_republic_day': 'روز جمهوری اسلامی ایران',
    'nature_day': 'روز طبیعت',
    'oil_nationalization': 'روز ملی شدن صنعت نفت ایران',
    'islamic_revolution_victory': 'پیروزی انقلاب اسلامی ایران',
    'ashura': 'عاشورای حسینی',
    'tasua': 'تاسوعای حسینی',
    'ashura_night': 'شب عاشورا',
    'arbaeen': 'اربعین حسینی',
    'eid_al_fitr': 'عید سعید فطر',
    'eid_al_adha': 'عید سعید قربان',
    'eid_al_ghadir': 'عید سعید غدیر خم',
    'prophet_death': 'رحلت حضرت رسول اکرم (ص)',
    'imam_ali_death': 'شهادت حضرت علی (ع)',
    'imam_hasan_death': 'شهادت امام حسن مجتبی (ع)',
    'imam_reza_death': 'شهادت امام رضا (ع)',
    'fatemeh_death': 'شهادت حضرت فاطمه زهرا (س)',
    'imam_sadeq_death': 'شهادت امام جعفر صادق (ع)',
    'imam_kazem_death': 'شهادت امام موسی کاظم (ع)',
    'imam_javad_death': 'شهادت امام محمد تقی (ع)',
    'imam_askari_death': 'شهادت امام حسن عسکری (ع)',
    'imam_ali_birthday': 'ولادت امام علی (ع)',
    'imam_hasan_birthday': 'ولادت امام حسن مجتبی (ع)',
    'imam_hossein_birthday': 'ولادت امام حسین (ع)',
    'abbas_birthday': 'ولادت حضرت ابوالفضل العباس (ع)',
    'imam_sajjad_birthday': 'ولادت امام زین العابدین (ع)',
    'imam_baqer_birthday': 'ولادت امام محمد باقر (ع)',
    'imam_sadeq_birthday': 'ولادت امام جعفر صادق (ع)',
    'imam_kazem_birthday': 'ولادت امام موسی کاظم (ع)',
    'imam_reza_birthday': 'ولادت امام رضا (ع)',
    'imam_javad_birthday': 'ولادت امام محمد تقی (ع)',
    'imam_hadi_birthday': 'ولادت امام علی النقی الهادی (ع)',
    'imam_askari_birthday': 'ولادت امام حسن عسکری (ع)',
    'mahdi_birthday': 'ولادت حضرت قائم (عج)',
    'prophet_birthday': 'ولادت حضرت رسول اکرم (ص)',
    'prophet_baatha': 'مبعث حضرت رسول اکرم (ص)',
    'masoumeh_birthday': 'ولادت حضرت معصومه (س)',
    'masoumeh_death': 'وفات حضرت معصومه (س)',
    'zeynab_birthday': 'ولادت حضرت زینب (س)',
    'zeynab_death': 'وفات حضرت زینب (س)',
    'khadijeh_death': 'وفات حضرت خدیجه (س)',
    'father_day': 'روز پدر',
    'mother_day': 'روز مادر',
    'woman_day': 'روز زن',
    'teacher_day': 'روز معلم',
    'student_day': 'روز دانشجو',
    'army_day': 'روز ارتش جمهوری اسلامی ایران',
    'nurse_day': 'روز پرستار',
    'hafez_day': 'بزرگداشت حافظ',
    'saadi_day': 'بزرگداشت سعدی',
    'ferdowsi_day': 'بزرگداشت حکیم ابوالقاسم فردوسی',
    'khayyam_day': 'بزرگداشت حکیم عمر خیام',
    'molavi_day': 'بزرگداشت مولوی',
    'attar_day': 'بزرگداشت عطار نیشابوری',
    'ibn_sina_day': 'بزرگداشت ابوعلی سینا و روز پزشک',
    'kharazmi_day': 'بزرگداشت خوارزمی',
    'yazd_day': 'روز یزد',
    'kerman_day': 'روز کرمان',
    'isfahan_day': 'روز اصفهان',
    'shiraz_day': 'روز شیراز',
    'qom_day': 'روز قم',
}

# spellings the bundled font does not carry (its cmap has no U+0654, U+066B,
# U+066C) plus a few Arabic-letter variants that Persian writes differently.
REPLACE = [
    ('\u0654', ''),          # hamza above
    ('\u0655', ''),          # hamza below
    ('\u0670', ''),          # superscript alef
    ('\u0653', ''),          # maddah above
    ('\u064e', ''), ('\u064f', ''), ('\u0650', ''), ('\u0651', ''), ('\u0652', ''),
    ('\u066b', '/'),         # arabic decimal separator
    ('\u066c', '،'),         # arabic thousands separator
    ('\u064a', '\u06cc'),    # arabic yeh  -> persian yeh
    ('\u0643', '\u06a9'),    # arabic kaf  -> persian kaf
    ('\u06c0', '\u0647'),    # heh with yeh above
    ('\u0649', '\u06cc'),
    ('علیه‌السلام', ''),
    ('علیه السلام', ''),
    ('سلام‌الله‌علیها', ''),
    ('سلام الله علیها', ''),
    ('(عج)', '(عج)'),
    ('صلی الله علیه و آله', ''),
    ('صلی الله علیه وآله', ''),
    ('صلي الله عليه و آله', ''),
    ('\u200f', ''),
    ('\u200e', ''),
    ('\u202a', ''),
    ('\u202b', ''),
    ('\u202c', ''),
]


BLESSING = re.compile(
    r'\s*ص\s*ل\s*ی\s*\u200c?\s*ا\s*ل\s*ل\s*ه\s*ع\s*ل\s*ی\s*ه\s*و?\s*'
    r'(?:آ\s*ل\s*ه|ا\s*ل\s*ه|آ\s*ل|آله)\s*')


def normalise(text):
    text = (text or '').strip()
    for a, b in REPLACE:
        text = text.replace(a, b)
    text = BLESSING.sub(' ', text)
    text = ' '.join(text.split())
    return text.strip(' -–—،')


def c_string(text):
    out = []
    for ch in text:
        o = ord(ch)
        if ch == '\\':
            out.append('\\\\')
        elif ch == '"':
            out.append('\\"')
        elif ch == '\u200c':
            out.append('\\u200c')
        elif o < 128:
            out.append(ch)
        elif o < 0x80:
            out.append(ch)
        elif ch == '\u200c':
            out.append('\\u200c')
        elif ch.isprintable() and not ch.isspace():
            out.append(ch)             # keep Persian readable in the generated file
        else:
            out.append('\\u%04x' % o)
    return '"' + ''.join(out) + '"'


def ensure_repo(extra):
    if extra and os.path.isdir(extra):
        return extra
    if os.path.isdir(os.path.join(CACHE, 'jalali')):
        return CACHE
    print('==> fetching the event database')
    subprocess.check_call(['git', 'clone', '--depth', '1', REPO, CACHE])
    return CACHE


def load(repo, kind):
    import glob
    import yaml
    rows = {}
    for path in sorted(glob.glob(os.path.join(repo, kind, '*.yml'))):
        with open(path, encoding='utf-8') as f:
            data = yaml.safe_load(f) or {}
        for ev in data.get('events', []):
            month, day = ev.get('month'), ev.get('day')
            if not month or not day or not (1 <= month <= 12):
                continue
            key = ev.get('partial_key') or ''
            title = normalise(TITLE.get(key) or (ev.get('title') or {}).get('fa_IR', ''))
            if not title or len(title) < 3:
                continue
            holiday = 1 if ev.get('holiday') else 0
            # the national lists on the calendar sites (bahesab.ir / time.ir) do
            # not carry the pre-Islamic festival days
            calendars = ev.get('calendar') or []
            if isinstance(calendars, str):
                calendars = [calendars]
            if any('Ancient' in str(c) for c in calendars):
                continue
            slot = (int(month), int(day))
            known = rows.get(slot, {})
            if title in known:
                known[title] = max(known[title], holiday)
            else:
                known[title] = holiday
            rows[slot] = known
    return rows


def emit(name, rows, struct_name, out):
    out.write('%s %s[] = {\n' % ('static const FixedOccasion', struct_name))
    for (month, day) in sorted(rows):
        for title, holiday in rows[(month, day)].items():
            out.write('  {%2d, %2d, L%s, %d},   // %s\n'
                      % (month, day, c_string(title), holiday, name))
    out.write('};\n')


def main():
    repo = ensure_repo(sys.argv[1] if len(sys.argv) > 1 else None)
    solar = load(repo, 'jalali')
    lunar = load(repo, 'hijri')

    lines = []
    buf = []

    class Sink:
        def write(self, s):
            buf.append(s)

    sink = Sink()
    sink.write('// Generated by tools/gen_occasions.py - do not edit.\n')
    sink.write('// Data: persiancal/cal-events (Jalali + Hijri events, Iranian calendar).\n')
    sink.write('#pragma once\n#include <cstdint>\n\n')
    sink.write('struct FixedOccasion { uint8_t month, day; const wchar_t* title; '
               'uint8_t holiday; };\n\n')
    sink.write('// مناسبت‌های تقویم هجری شمسی (هر سال در همان روز)\n')
    emit('solar', solar, 'kSolarOccasions', sink)
    sink.write('static const int kSolarOccasionCount = '
               '(int)(sizeof(kSolarOccasions) / sizeof(kSolarOccasions[0]));\n\n')
    sink.write('// مناسبت‌های تقویم هجری قمری (هر سال قمری در همان روز)\n')
    emit('lunar', lunar, 'kHijriOccasions', sink)
    sink.write('static const int kHijriOccasionCount = '
               '(int)(sizeof(kHijriOccasions) / sizeof(kHijriOccasions[0]));\n')

    with open('app/src/gen_occasions.h', 'w', encoding='utf-8') as f:
        f.write(''.join(buf))
    print('occasions: %d solar slots, %d lunar slots -> app/src/gen_occasions.h'
          % (len(solar), len(lunar)))


if __name__ == '__main__':
    main()
