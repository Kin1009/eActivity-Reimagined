"""Vietnamese letters CASIO has not, two bytes each: E9, then 80 + its place here (V200VI). Read by tools/mkchars.py (which
writes cgos/src/chars_vi.h for osfont.c) and tools/langlist.py (the language files' text)."""
import unicodedata as ud

LEAD = 0xE9
BASES = 'aăâeêioôơuưy'
TONES = ['', '\u0300', '\u0301', '\u0309', '\u0303', '\u0323']         # none, grave, acute, hook, tilde, dot below
MODS = {'': 0, '\u0302': 1, '\u0306': 2, '\u031b': 3}                  # none, circumflex, breve, horn; 4: the bar of đ
# CASIO's own, which every font but the maths one draws by itself: these stay CASIO's
CASIO = set('àáãâèéêìíòóõôùú')


def letters():
    """[(character, plain letter, modifier, tone)]"""
    out = []
    for base in BASES:
        for t, mark in enumerate(TONES):
            for up in (False, True):
                c = ud.normalize('NFC', base + mark)
                if up: c = c.upper()
                if base + mark in BASES and not mark and base in 'aeiouy': continue
                if c.lower() in CASIO: continue
                d = ud.normalize('NFD', c)
                mod = next((MODS[x] for x in d[1:] if x in MODS and x), 0)
                out.append((c, d[0], mod, t))
    out.append(('đ', 'd', 4, 0))
    out.append(('Đ', 'D', 4, 0))       # (CASIO's Ð is in some fonts only)
    assert len(out) <= 128 and all(len(c) == 1 for c, *_ in out)
    return out


CODE = {c: bytes([LEAD, 0x80 + i]) for i, (c, *_) in enumerate(letters())}
