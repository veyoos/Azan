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

Occasions that time.ir lists and the database does not carry are added by hand
below (Jalali ''EXTRAS'' and Hijri ''HIJRI_EXTRAS''); the official holidays of
time.ir are enforced there as well.  The monthly list of time.ir was used as the
reference for both.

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

# Extra Jalali occasions of time.ir that the database does not list.
# (month, day, title, holiday)
EXTRAS = [
    (1, 6, 'زادروز اشو زرتشت', 0),
    (1, 10, 'جشن آبانگاه', 0),
    (1, 17, 'جشن سروشگان', 0),
    (1, 19, 'جشن فروردینگان', 0),
    (1, 23, 'روز دندانپزشک', 0),
    (2, 2, 'جشن گیاه‌آوری؛ روز زمین', 0),
    (2, 9, 'روز ملی روان‌شناس و مشاور', 0),
    (2, 10, 'جشن چهلم نوروز؛ روز ملی خلیج فارس', 0),
    (2, 15, 'جشن میانه بهار؛ روز شیراز', 0),
    (2, 22, 'زادروز مریم میرزاخانی؛ روز جهانی زن در ریاضیات', 0),
    (2, 27, 'روز ارتباطات و روابط عمومی', 0),
    (3, 6, 'جشن خردادگان', 0),
    (5, 8, 'روز بزرگداشت شیخ شهاب الدین سهروردی', 0),
    (5, 10, 'جشن چله تابستان', 0),
    (5, 14, 'سالروز صدور فرمان مشروطیت', 0),
    (5, 17, 'روز خبرنگار', 0),
    (6, 2, 'روز بزرگداشت ابوعلی سینا و روز پزشک', 0),
    (6, 5, 'روز بزرگداشت محمد بن زکریای رازی و روز داروساز', 0),
    (6, 13, 'روز بزرگداشت ابوریحان بیرونی و روز ملی نجوم', 0),
    (6, 21, 'روز ملی سینما', 0),
    (6, 31, 'آغاز هفته دفاع مقدس', 0),
    (7, 8, 'روز بزرگداشت مولوی', 0),
    (7, 12, 'روز بزرگداشت حافظ', 0),
    (7, 20, 'روز بزرگداشت حضرت احمد بن موسی شاهچراغ (ع)', 0),
    (8, 1, 'روز بزرگداشت ابوالفضل بیهقی؛ روز ملی کتاب، کتابخوانی و کتابدار', 0),
    (8, 14, 'روز فرهنگ عمومی', 0),
    (8, 24, 'روز کتاب، کتابخوانی و کتابدار', 0),
    (9, 5, 'روز بزرگداشت شیخ مفید', 0),
    (9, 7, 'روز نیروی دریایی راهبردی ارتش', 0),
    (9, 10, 'روز بزرگداشت شیخ طوسی', 0),
    (9, 16, 'روز دانشجو', 0),
    (9, 27, 'روز بزرگداشت خوارزمی؛ روز فناوری اطلاعات', 0),
    (10, 5, 'روز بزرگداشت خواجه نصیرالدین طوسی و روز مهندس', 0),
    (10, 20, 'روز بزرگداشت عطار نیشابوری', 0),
    (11, 5, 'روز بزرگداشت خواجه نصیر طوسی؛ روز پاسداشت مقام مهندس', 0),
    (11, 12, 'روز بزرگداشت حکیم نظامی گنجوی', 0),
    (12, 5, 'روز بزرگداشت خواجه نصیرالدین طوسی', 0),
    (12, 25, 'روز بزرگداشت ابوعلی سینا؛ روز پاسداشت مقام معلم', 0),
    # 29 Esfand exists in every year (30 Esfand only in leap years), so the oil
    # nationalisation day must not be keyed to day 30
    (12, 29, 'روز ملی شدن صنعت نفت ایران', 1),
]

# Extra Hijri occasions / holidays that time.ir shows and the database lacks.
# (month, day, title, holiday)
HIJRI_EXTRAS = [
    (1, 9, 'تاسوعای حسینی', 1),
    (1, 10, 'عاشورای حسینی', 1),
    (2, 20, 'اربعین حسینی', 0),
    (2, 28, 'رحلت حضرت رسول اکرم (ص) و شهادت امام حسن مجتبی (ع)', 1),
    (3, 12, 'شهادت امام حسن عسکری (ع)', 0),
    (7, 27, 'مبعث حضرت رسول اکرم (ص)', 1),
    (8, 15, 'ولادت حضرت قائم (عج)', 0),
    (9, 21, 'شهادت حضرت علی (ع)', 1),
    (10, 1, 'عید سعید فطر', 1),
    (10, 25, 'شهادت امام جعفر صادق (ع)', 0),
    (12, 10, 'عید سعید قربان', 1),
    (12, 18, 'عید سعید غدیر خم', 1),
]

# official holidays of the Iranian calendar, enforced independently of the
# database flags (the calendar sites mark exactly these Gregorian-fixed days)
FIXED_HOLIDAYS = [
    (1, 1), (1, 2), (1, 3), (1, 4), (1, 12), (1, 13),
    (3, 14), (3, 15), (11, 22), (12, 29),
]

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


def add_extra(rows, extra, holiday_fixed=False):
    for month, day, title, holiday in extra:
        slot = (int(month), int(day))
        known = rows.get(slot, {})
        title = normalise(title)
        if not title:
            continue
        known[title] = max(known.get(title, 0), int(holiday))
        rows[slot] = known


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
    add_extra(solar, EXTRAS)
    add_extra(lunar, HIJRI_EXTRAS)
    # the fixed national holidays always carry the holiday flag
    for month, day in FIXED_HOLIDAYS:
        slot = (int(month), int(day))
        for title in list(solar.get(slot, {})):
            solar[slot][title] = 1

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
