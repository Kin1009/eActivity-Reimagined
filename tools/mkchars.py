#!/usr/bin/env python3
"""Which character people write is which of CASIO's, and the ones CASIO has not (V200CHARS): tools/mkchars.py
Writes cgos/src/chars_map.h (cudb_parse.c: Unicode -> the character shown, what it is called in a search, which accent joins which
letter), cgos/src/chars_vi.h (osfont.c: Vietnamese's letters) and cgos/src/chars_own.h (osfont.c: our own characters, E8 21 to E8 FF). CASIO has no character that starts with E8.
Nothing of a font is in here: ours are drawn below; an accented letter CASIO lacks is CASIO's letter, read from the calculator when
it is drawn, with one of our accents on it. --list: every character shown, one a line."""
import os, re, sys, unicodedata as ud
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE + '/../cgos/tools')
import vichars                          # V200VI: Vietnamese's letters, E9 80 on
OUT = HERE + '/../cgos/src/'
M = {}                                  # code point -> code (0x41, 0xe541) or text of up to 3 bytes (bytes)


def put(chars, page, first=None):
    for i, c in enumerate(chars):
        if c != ' ': M[ord(c)] = page << 8 | first + i


# --- CASIO's (looked at one by one: the pages of the menu font) ---------------------------------------------------------
LATIN = 'ÀÁÂÃÄÅÆÇÈÉÊËÌÍÎÏÐÑÒÓÔÕÖØÙÚÛÜÝÞ ŸĂĄĆČŒĎĘĚŁŃŇŐŘŚŠŤŮŰŹŻŽ'
put(LATIN, 0xe5, 1)
put(LATIN.lower().replace('þ ', 'þß'), 0xe6, 1)
GREEK = 'ΑΒΓΔΕΖΗΘΙΚΛΜΝΞΟΠΡ ΣΤΥΦΧΨΩ'.replace(' ', '')
for i, c in enumerate(GREEK):
    j = i + (i > 17)                    # (E5 52 is empty: the final sigma's place)
    M[ord(c)] = 0xe540 + j
    M[ord(c.lower())] = 0xe640 + j
M[ord('ς')] = 0xe652
CYR = 'АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭ ЮЯЄ'
put(CYR, 0xe5, 0x60)
put(CYR.lower(), 0xe6, 0x60)
put('¡¿€ƒ⋯‘’“”¢£¤¥§©ª¬®º«»▫ ·   ⁉‼☆', 0xe5, 0x90)
put('±∓⁰¹²³⁴⁵⁶⁷⁸⁹ ⁺⁻', 0xe5, 0xbe)
put('₀₁₂₃₄₅₆₇₈₉ ₊₋ˣₙ', 0xe5, 0xd0)
put('♠♣♥♦    ⇦⇨⇧⇩☜☞☝☟①②③④⑤⑥     ⑦⑧⑨', 0xe5, 0xe0)
put('←→↑↓↔↕↖↗↘↙◀▶▲▼▸▷※  ○●□■◇◆☑· △▽✖◁≒≈≡≢≅ ∝∬∮∂ ∫∡∈∋⊆⊇⊂⊃∪∩∉∌⊈⊉⊄⊅∅∃∟∨∧∀⊕⊖⊗⊘⊥⇔∥∦⫽∇∴∵′″', 0xe6, 0x90)
for c, k in {'°': 0x8c, '×': 0xa9, '÷': 0xb9, '≤': 0x10, '≥': 0x12, '≠': 0x11, '⇒': 0x13, '√': 0x86, '∞': 0x7f53, '∠': 0x7f54, 'ŷ': 0xcc}.items(): M[ord(c)] = k
# (letters with a line or a hat over them that Unicode has as two: 1 to 4 stand for the pair, in chars_join)
PAIRS = {1: 0xc2, 2: 0xc3, 3: 0xcb, 4: 0x7fc7}
M.update(PAIRS)

# --- the same thing written another way ------------------------------------------------------------------------------
SAME = {'µ': 'μ', '∆': 'Δ', '∑': 'Σ', '∏': 'Π', 'Ω': 'Ω', 'ϕ': 'φ', 'ϑ': 'θ', 'ϵ': 'ε', 'ϱ': 'ρ', 'ɛ': 'ε', 'ß': 'ß', 'ẞ': 'ß',
        '≪': '«', '≫': '»', '•': '·', '∙': '·', '⋅': '·', '▪': '·', '‧': '·', '⩽': '≤', '⩾': '≥', '≦': '≤', '≧': '≥', '⟶': '→', '➔': '→', '➜': '→',
        '➝': '→', '➞': '→', '⟵': '←', '⟷': '↔', '⟹': '⇒', '⟺': '⇔', '⇑': '⇧', '⇓': '⇩', '‖': '∥', '⟂': '⊥', '⌀': '∅', '⦰': '∅', '√': '√',
        '⇀': '→', '►': '▶', '➤': '▶', '◄': '◀', '‣': '▸', '➢': '▷', '⚫': '●', '⚪': '○', '⬤': '●', '◯': '○', '☐': '□', '⬜': '□', '⬛': '■', '✅': '☑', '☒': '✖',
        '♡': '♥', '❤': '♥', '♤': '♠', '♧': '♣', '♢': '♦', '✕': '✖', 'ʼ': '’', 'ʹ': '′', '´': '′', '˚': '°', 'ᵝ': 'β', 'ᵞ': 'γ', 'ᵟ': 'δ', 'ᶿ': 'θ',
        'ᵩ': 'φ', 'ᵦ': 'β', 'ᵧ': 'γ', 'ᵨ': 'ρ', 'ᵪ': 'χ', 'Є': 'Є', '∊': '∈', '∍': '∋', '\uf0b7': '·', '\uf0a7': '·', '\uf0fc': '✓', '\uf0e0': '→', '\uf0d8': '▷'}      # (the last: Word's bullets, in its Symbol fonts)
# ASCII for what looks the same (V1INST) and for what is several letters in one sign
TEXT = {' ': ' ', ' ': ' ', ' ': ' ', ' ': ' ', ' ': ' ', ' ': ' ', ' ': ' ', ' ': ' ', ' ': ' ', ' ': ' ', ' ': ' ', ' ': ' ', ' ': ' ', '　': ' ',
        '‐': '-', '‑': '-', '‒': '-', '–': '-', '−': '-', '‚': ',', '‛': '’', '„': '”', '‟': '“', '‹': '<', '›': '>', '⁄': '/', '∕': '/', '∣': '|', '¦': '|',
        '∖': '\\', '∗': '*', '∶': ':', '∼': '~', '˜': '~', '¨': '"', '¸': ',', 'ˆ': '^', '≔': ':=', '⁇': '??', '‴': "'''", '⁃': '-', '➕': '+', '➖': '-', '➗': '÷',
        'ﬀ': 'ff', 'ﬁ': 'fi', 'ﬂ': 'fl', 'ﬃ': 'ffi', 'ﬄ': 'ffl', 'ﬅ': 'st', 'ﬆ': 'st', 'Ĳ': 'IJ', 'ĳ': 'ij', 'ŉ': '’n', 'ſ': 's', 'ĸ': 'к', 'Ŀ': 'L·', 'ŀ': 'l·',
        '№': 'No', '℃': '°C', '℉': '°F', '⅟': '1/', '℮': 'e', 'ℎ': 'h', 'Å': 'Å', 'K': 'K', 'ℯ': 'e', 'ℊ': 'g', 'ℴ': 'o', 'І': 'I', 'і': 'i', 'Ї': 'Ï', 'ї': 'ï', 'Ј': 'J', 'ј': 'j',
        'Ѕ': 'S', 'ѕ': 's', 'ɑ': 'α', 'ʻ': '‘', 'Ǆ': 'DŽ', 'ǆ': 'dž', 'Ǉ': 'LJ', 'ǉ': 'lj', 'Ǌ': 'NJ', 'ǌ': 'nj', '㎏': 'kg', '㎝': 'cm', '㎜': 'mm', '㎞': 'km', '℀': 'a/c'}
for a, b in zip('ᴬᴮᴰᴱᴳᴴᴵᴶᴷᴸᴹᴺᴼᴾᴿᵁ', 'ABDEGHIJKLMNOPRU'): TEXT[a] = b

# --- ours: pictures ----------------------------------------------------------------------------------------------------
SMALL = {                               # letters up and down: 7 rows (Casio's own small n), 9 with what stands up, 2 more under the line
'a': (2, '.####. ....## .##### ##..## ##..## ##..## .#####'), 'b': (0, '##.... ##.... #####. ##..## ##..## ##..## ##..## ##..## #####.'),
'c': (2, '.####. ##..## ##.... ##.... ##.... ##..## .####.'), 'd': (0, '....## ....## .##### ##..## ##..## ##..## ##..## ##..## .#####'),
'e': (2, '.####. ##..## ##..## ###### ##.... ##..## .####.'), 'f': (0, '..### .##.. .##.. ##### .##.. .##.. .##.. .##.. .##..'),
'g': (2, '.##### ##..## ##..## ##..## ##..## ##..## .##### ....## #####.'), 'h': (0, '##.... ##.... #####. ##..## ##..## ##..## ##..## ##..## ##..##'),
'i': (0, '## .. ## ## ## ## ## ## ##'), 'j': (0, '..## .... ..## ..## ..## ..## ..## ..## ..## ..## ###.'),
'k': (0, '##.... ##.... ##..## ##.##. ####.. ###... ####.. ##.##. ##..##'), 'l': (0, '##. ##. ##. ##. ##. ##. ##. ##. .##'),
'm': (2, '#########. ##..##..## ##..##..## ##..##..## ##..##..## ##..##..## ##..##..##'), 'n': (2, '#####. ##..## ##..## ##..## ##..## ##..## ##..##'),
'o': (2, '.####. ##..## ##..## ##..## ##..## ##..## .####.'), 'p': (2, '#####. ##..## ##..## ##..## ##..## ##..## #####. ##.... ##....'),
'r': (2, '##.## ####. ##... ##... ##... ##... ##...'), 's': (2, '.##### ##.... ##.... .####. ....## ....## #####.'),
't': (0, '.##.. .##.. ##### .##.. .##.. .##.. .##.. .##.. ..###'), 'u': (2, '##..## ##..## ##..## ##..## ##..## ##..## .#####'),
'v': (2, '##..## ##..## ##..## ##..## .####. .####. ..##..'), 'w': (2, '##..##..## ##..##..## ##..##..## ##..##..## ##..##..## .########. ..##..##..'),
'x': (2, '##..## ##..## .####. ..##.. .####. ##..## ##..##'), 'y': (2, '##..## ##..## ##..## ##..## ##..## ##..## .##### ....## #####.'),
'z': (2, '###### ....## ...##. ..##.. .##... ##.... ######'), '(': (0, '..## .##. ##.. ##.. ##.. ##.. ##.. .##. ..##'),
')': (0, '##.. .##. ..## ..## ..## ..## ..## .##. ##..'), '=': (3, '###### ###### ...... ###### ######'), 'T': (0, '###### ###### ..##.. ..##.. ..##.. ..##.. ..##.. ..##.. ..##..')}
UP = dict(zip('ᵃᵇᶜᵈᵉᶠᵍʰⁱʲᵏˡᵐⁿᵒᵖʳˢᵗᵘᵛʷʸᶻ⁽⁾⁼ᵀ', 'abcdefghijklmnoprstuvwyz()=T'))
DOWN = dict(zip('ₐₑₕᵢⱼₖₗₘₒₚᵣₛₜᵤᵥₓ₍₎₌', 'aehijklmoprstuvx()='))
DIGIT = ['.###. ##.## ##.## ##.## ##.## ##.## .###.', '.##. ###. .##. .##. .##. .##. ####', '####. ...## ...## .###. ##... ##... #####', '####. ...## ...## .###. ...## ...## ####.',
         '##.## ##.## ##.## ##### ...## ...## ...##', '##### ##... ##... ####. ...## ...## ####.', '.###. ##... ##... ####. ##.## ##.## .###.',
         '##### ...## ...## ..##. ..##. .##.. .##..', '.###. ##.## ##.## .###. ##.## ##.## .###.', '.###. ##.## ##.## .#### ...## ...## .###.']
FRAC = {'½': '1/2', '⅓': '1/3', '⅔': '2/3', '¼': '1/4', '¾': '3/4', '⅕': '1/5', '⅖': '2/5', '⅗': '3/5', '⅘': '4/5', '⅙': '1/6', '⅚': '5/6', '⅐': '1/7', '⅛': '1/8', '⅜': '3/8',
        '⅝': '5/8', '⅞': '7/8', '⅑': '1/9', '⅒': '1/10'}
D1, D2 = '##.##...##', '##.##.....'
PIC = {                                 # the first row, the rows
'⇌': (3, '.......##... ........##.. .........##. ############ ############ ............ ############ ############ .##......... ..##........ ...##.......'),
'ℝ': (1, '########. ######### ##.##..## ##.##..## ##.##..## ##.##.### ########. #######.. ##.####.. ##.##.##. ##.##.##. ##.##..## ##.##..##'),
'ℙ': (1, '########. ######### ##.##..## ##.##..## ##.##..## ##.##.### ########. #######.. ##.##.... ##.##.... ##.##.... ##.##.... ##.##....'),
'ℤ': (1, '######### ######### ....##.## ....##.## ...##.##. ...##.##. ..##.##.. ..##.##.. .##.##... .##.##... ##.##.... ######### #########'),
'ℕ': (1, '#####....## ######...## ##.###...## ##.####..## ##.##.##.## ##.##.##.## ##.##..#### ##.##..#### ##.##...### ##.##...### ##.##....## ##.##....## ##.##....##'),
'ℚ': (1, '..######.. .########. ##.##..### ' + (D1 + ' ') * 7 + '##.##..### .########. ..######.. ......###. .......###'),
'ℂ': (1, '..######.. .########. ##.##..### ' + D1 + ' ' + (D2 + ' ') * 5 + D1 + ' ##.##..### .########. ..######..'),
'⟨': (0, '....## ....## ...##. ...##. ..##.. ..##.. .##... .##... ##.... .##... .##... ..##.. ..##.. ...##. ...##. ....## ....##'),
'⟩': (0, '##.... ##.... .##... .##... ..##.. ..##.. ...##. ...##. ....## ...##. ...##. ..##.. ..##.. .##... .##... ##.... ##....'),
'⌊': (1, '##... ' * 14 + '##### #####'), '⌋': (1, '...## ' * 14 + '##### #####'), '⌈': (1, '##### ##### ' + '##... ' * 14), '⌉': (1, '##### ##### ' + '...## ' * 14),
'ℓ': (1, '...###. ..##.## ..##.## ..##.## ..##.## ..##.## ..####. ..###.. ..##... .###... ####... ..##.## ...###.'),
'✓': (3, '.........## ........### .......###. ......###.. ##...###... ###.###.... .#####..... ..###...... ...#.......'),
'✗': (3, '##......## ###....### .###..###. ..######.. ...####... ...####... ..######.. .###..###. ###....### ##......##'),
'‰': (1, '.###...##......... #####..##......... ##.##.##.......... ##.##.##.......... #####.##.......... .###.##........... .....##........... ....##..###...###. ....##.#####.##### ...##..##.##.##.## ...##..##.##.##.## ..##...#####.##### ..##....###...###.'),
'∘': (6, '.####. ##..## ##..## ##..## .####.'),
'★': (2, '.....#..... .....#..... ....###.... ....###.... ########### .#########. ..#######.. ...#####... ..#######.. ..###.###.. .##.....##. .#.......#.'),
'†': (1, '..##.. ..##.. ..##.. ###### ###### ' + '..##.. ' * 8), '‡': (1, '..##.. ..##.. ###### ###### ..##.. ..##.. ..##.. ..##.. ..##.. ###### ###### ..##.. ..##..'),
'¶': (1, '.######## #####.##. #####.##. #####.##. #####.##. .####.##. ...##.##. ...##.##. ...##.##. ...##.##. ...##.##. ...##.##. ...##.##.'),
'™': (1, '######.##...## ..##...###.### ..##...####### ..##...##.#.## ..##...##...## ..##...##...##'),
'—': (7, '############ ############'), '¯': (1, '###### ######'), '≃': (4, '.###...## ######### ##...###. ......... ......... ######### #########'),
'…': (11, '###..###..### ###..###..### ###..###..###'), '♀': (1, '.######. ########' + ' ##....##' * 4 + ' ########' + ' .######. ...##... ...##... ######## ######## ...##... ...##...'),
'♂': (1, '.....###### .....###### ........### .......#### ......##.## .#####...## #######..## ##...##.... ##...##.... ##...##.... ##...##.... #######.... .#####.....'),
'⋮': (3, '## ## .. .. ## ## .. .. ## ##'), '⟦': (1, '###### ###### ' + '##.##. ' * 12 + '###### ######')}
del PIC['⟦']
# accents: (rows for a capital or a letter that stands up: its top two rows; rows for a small one, from which row)
MARK = {'macron': ('###### ######', 2, '###### ######'), 'circumflex': ('.###. ##.##', 1, '..##.. .####. ##..##'), 'breve': ('##..## .####.', 2, '##...## .#####.'),
        'caron': ('##.## .###.', 1, '##..## .####. ..##..'), 'dot': ('## ##', 2, '## ##'), 'acute': ('..### .##..', 1, '..## .##. ##..'), 'grave': ('###.. ..##.', 1, '##.. .##. ..##'),
        'tilde': ('###.## ##.###', 2, '###.## ##.###'), 'diaeresis': ('##.## ##.##', 2, '##.## ##.##')}
UNDER = {'cedilla': (14, '..## #### ###.'), 'comma': (15, '.## .## ##.'), 'ogonek': (14, '##.. #### .###'), 'ddot': (15, '## ##')}
CH = {0x304: 'macron', 0x302: 'circumflex', 0x306: 'breve', 0x30c: 'caron', 0x307: 'dot', 0x301: 'acute', 0x300: 'grave', 0x303: 'tilde', 0x308: 'diaeresis', 0x327: 'cedilla', 0x326: 'comma', 0x328: 'ogonek'}
SQUEEZE, DOTLESS, MIRROR = 1, 2, 4      # the letter two rows shorter; its rows from the 5th on; left and right changed over
marks = []                              # (rows,) each once


def mark(art):
    r = art.split()
    if r not in marks: marks.append(r)
    return marks.index(r)


OWN = []                                # (character, kind, ...)
for c, l in UP.items(): OWN.append((c, 'P', 1 + SMALL[l][0], SMALL[l][1].split(), l))
for c, l in DOWN.items(): OWN.append((c, 'P', 5 + SMALL[l][0], SMALL[l][1].split(), l))
for c, f in FRAC.items():
    n, d = ([DIGIT[int(x)].split() for x in p] for p in f.split('/'))
    num, den = ([' '.join(x[r] for x in p).replace(' ', '.') for r in range(7)] for p in (n, d))
    w = max(len(num[0]), len(den[0])) + 2
    OWN.append((c, 'P', 0, [x.center(w, '.') for x in num] + ['.' * w, '#' * w, '.' * w] + [x.center(w, '.') for x in den], f))
SAID = {'⇌': '', '✓': 'tick', '✗': 'cross', '∘': '', '★': 'star', '—': ' ', '¯': '', '™': 'tm', 'ℓ': 'l', '‰': '', '⋮': '', '…': '...', '♀': 'female', '♂': 'male'}
for c, (r, art) in PIC.items(): OWN.append((c, 'P', r, art.split(), SAID.get(c, ud.normalize('NFKD', c).lower() if c in 'ℝℤℕℚℂℙ' else '')))
# CASIO's letter with an accent of ours: (what, base code, how, mark, its row, its column or None: the middle)
TALL = 'bdfhklt'


def accented(c, base, name, how=0):
    code = M.get(ord(base), ord(base)) if ord(base) > 126 else ord(base)
    if name in UNDER:
        if base == 'g': return OWN.append((c, 'C', code, how, mark('.## ##. ##.'), 1, None))
        r, art = UNDER[name]
        return OWN.append((c, 'C', code, how, mark(art), r, None if name != 'ogonek' else -1))
    cap, r, small = MARK[name]
    if base.isupper() or base in TALL: OWN.append((c, 'C', code, how | SQUEEZE, mark(cap), 0, None))
    else: OWN.append((c, 'C', code, how | (DOTLESS if base in 'ij' else 0), mark(small), r, None))


LETTERS = [chr(u) for u in range(0x100, 0x180)] + list('ǍǎǏǐǑǒǓǔǦǧȘșȚțẀẁẂẃẄẅỲỳẼẽỸỹЎў')
for c in LETTERS:
    d = ud.normalize('NFD', c)
    if ord(c) in M or c in SAME or c in TEXT or len(d) != 2: continue
    name = CH[ord(d[1])]
    if name == 'cedilla' and d[0] not in 'SsTt': name = 'comma'
    if c in 'Ľľ': OWN.append((c, 'C', ord(d[0]), 0, mark('.## .## ##.'), 1, 7 if c == 'ľ' else 6)); continue
    accented(c, d[0], name)
OWN += [('ı', 'C', 0xe60e, DOTLESS, mark('.'), 0, 0), ('ħ', 'C', ord('h'), 0, mark('###### ######'), 2, 0), ('Ħ', 'C', ord('H'), 0, mark('########## ##########'), 3, 0),
        ('ŧ', 'C', ord('t'), 0, mark('###### ######'), 8, 1), ('Ŧ', 'C', ord('T'), 0, mark('###### ######'), 7, 2),
        ('ŋ', 'C', ord('n'), 0, mark('...## ##### ####.'), 14, 4), ('Ŋ', 'C', ord('N'), 0, mark('...## ##### ####.'), 14, 4),
        ('ґ', 'C', 0xe663, 0, mark('## ##'), 3, 7), ('Ґ', 'C', 0xe563, SQUEEZE, mark('## ## ##'), 0, 7),
        ('∛', 'C', 0x86, 0, mark('###. ..## .##. ..## ..## ###.'), 1, 1), ('∜', 'C', 0x86, 0, mark('##.## ##.## ##### ...## ...##'), 1, 1),
        ('⇐', 'C', 0x13, MIRROR, mark('.'), 0, 0), ('↦', 'C', 0xe691, 0, mark('## ## ## ## ##'), 5, 1)]
SAME.update({'\u25e6': '∘', '⦁': '·', '❖': '◆', '◼': '■', '◾': '■', '◻': '□', '◽': '□', '◊': '◇', 'ℏ': 'ħ', '✔': '✓', '✘': '✗', '❌': '✗', '⭐': '★', '⇄': '⇌', '⇆': '⇌', '⇋': '⇌', '⟸': '⇐', '―': '—', '〈': '⟨', '〉': '⟩', '〈': '⟨', '〉': '⟩'})
assert len(OWN) <= 0xff - 0x21 + 1, len(OWN)
for i, o in enumerate(OWN): M[ord(o[0])] = 0xe821 + i


def code_bytes(k): return bytes([k >> 8, k & 255]) if k > 255 else bytes([k])


for a, b in SAME.items():
    if a != b: M[ord(a)] = M[ord(b)]
for a, b in TEXT.items():
    if a == b: continue
    t = b''.join(code_bytes(M[ord(x)] if ord(x) > 126 else ord(x)) for x in b)
    assert len(t) <= 3, a
    M[ord(a)] = t if len(b) > 1 else (ord(b) if ord(b) < 127 else M[ord(b)])
M[0x233] = 0xc3
for c, code in vichars.CODE.items(): M[ord(c)] = code[0] << 8 | code[1]
# an accented letter that nobody has: with those of its accents that there is a letter for (Vietnamese, Greek with accents ...), as
# when they are written apart
real = dict(M)
# the ohm, kelvin and angstrom of their own, L in script, II and 10 in one character
for u in [*range(0x2070, 0x20a0), *range(0x2100, 0x2150), *range(0x2160, 0x2180), *range(0x2460, 0x2500)]:
    t = ud.normalize('NFKC', chr(u))
    if u in M or t == chr(u): continue
    if len(t) == 1 and ord(t) in real: M[u] = real[ord(t)]
    elif t.isascii() and len(t) <= 3: M[u] = ord(t) if len(t) == 1 else t.encode()
# tables and trees drawn with lines
for u in range(0x2500, 0x2580):
    n = ud.name(chr(u))
    across, up = re.search(r'\b(HORIZONTAL|LEFT|RIGHT)\b', n), re.search(r'\b(VERTICAL|UP|DOWN)\b', n)
    if across or up: M[u] = ord('+' if across and up else '-' if across else '|')
for u in [*range(0x180, 0x250), *range(0x370, 0x530), *range(0x1e00, 0x2000)]:
    if u in M: continue
    c, *marks_ = ud.normalize('NFD', chr(u))
    if ord(c) == u or not (ord(c) in real or c.isascii() and (c.isalpha() or not marks_)): continue
    for m in marks_:
        d = ud.normalize('NFC', c + m)
        if len(d) == 1 and ord(d) in real: c = d
    M[u] = real.get(ord(c), ord(c))

# --- what a search calls them ---------------------------------------------------------------------------------------
GNAME = 'alpha beta gamma delta epsilon zeta eta theta iota kappa lambda mu nu xi omicron pi rho sigma sigma tau upsilon phi chi psi omega'.split()
said = {0x86: 'sqrt', 0x90: 'x', 0x7f53: 'infinity', 0xe594: '...', 0xc2: 'x', 0xc3: 'y', 0xcb: 'x', 0xcc: 'y', 0x7fc7: 'p', 0xe595: '', 0xe596: '', 0xe597: '"', 0xe598: '"', 0xe5a3: '"', 0xe5a4: '"',
        0xe6dd: '', 0xe6de: '"', 0xe5be: '+-'}
for i, g in enumerate(GNAME): said[0xe540 + i] = said[0xe640 + i] = g
SPECIAL = {'Æ': 'ae', 'Œ': 'oe', 'Ø': 'o', 'Ł': 'l', 'Ð': 'd', 'Þ': 'th', 'ß': 'ss', 'ħ': 'h', 'Ħ': 'h', 'ı': 'i', 'ŧ': 't', 'Ŧ': 't', 'ŋ': 'ng', 'Ŋ': 'ng'}
for u, k in M.items():
    if u < 5 or not isinstance(k, int) or k < 256 or k in said: continue
    c = chr(u)
    if any(a != b and ord(a) == u for a, b in [*SAME.items(), *TEXT.items()]): continue
    s = SPECIAL.get(c) or SPECIAL.get(c.upper()) or ''.join(x for x in ud.normalize('NFKD', c) if not ud.combining(x)).lower().replace('⁄', '/')
    if s and s.isascii(): said[k] = s
    elif 0xe560 <= k <= 0xe582: said[k] = code_bytes(k + 0x100)          # (a small letter for a capital)
for o in OWN:
    k = M[ord(o[0])]
    if o[1] == 'P': said[k] = o[4]
    elif o[0] in '⇐↦': said[k] = ''
    elif o[0] in '∛∜': said[k] = 'root'
    elif o[0] in 'ўґЎҐ': said[k] = code_bytes(M[ord('у' if o[0] in 'ўЎ' else 'г')])

for c, plain, _, _ in vichars.letters(): said[M[ord(c)]] = plain.lower()

# --- pairs: a letter and the accent written after it ------------------------------------------------------------------
join = {}
for u in M:
    if u < 5 or u > 0xffff: continue
    d = ud.decomposition(chr(u)).split()
    if len(d) == 2 and '<' not in d[0] and ud.combining(chr(int(d[1], 16))): join[int(d[0], 16), int(d[1], 16)] = u
for m in (0x304, 0x305): join[ord('x'), m] = 1; join[ord('y'), m] = join.get((ord('y'), m), 2)
join[ord('y'), 0x304] = 2
join[ord('x'), 0x302] = 3
join[ord('p'), 0x302] = 4
join = {(a, m): u for (a, m), u in join.items() if M[u] != M.get(a, a)}      # (the accent is not to be seen: as with no pair)
# marks that stand on the character before them: never a character of their own
rng = []
for u in range(0x300, 0x10000):
    if ud.category(chr(u)) in ('Mn', 'Me', 'Mc') or 0x200b <= u <= 0x200f or 0x202a <= u <= 0x202e or 0x2060 <= u <= 0x2064 or u == 0xfeff or 0x1160 <= u <= 0x11ff:
        if rng and rng[-1][0] + rng[-1][1] + 1 == u and rng[-1][1] < 255: rng[-1][1] += 1
        else: rng.append([u, 0])


def lines(items, per): return ''.join('    ' + ' '.join(items[i:i + per]) + '\n' for i in range(0, len(items), per))


multi = sorted({v for v in M.values() if isinstance(v, bytes)})
HEAD = '/* Generated by tools/mkchars.py: change it there. V200CHARS */\n'


def cstr(b): return '"' + ''.join(chr(x) if 32 <= x < 127 and chr(x) not in '"\\?' else '\\%03o' % x for x in b) + '"'


def main():
    names, blob, at = sorted(said), b'', {}
    for k in names:
        s = said[k] if isinstance(said[k], bytes) else said[k].encode()
        assert len(s) <= 8, (hex(k), s)
        if s not in at: at[s] = len(blob); blob += s + b'\0'
    val = lambda s: s if isinstance(s, bytes) else s.encode()
    f = HEAD + '/* code point, CASIO\'s character (F000 + n: the text char_text[n]); 1 to 4: a letter and a line or hat over it */\n'
    f += 'static struct { uint16_t u, c; } const char_map[] = {\n' + lines(['{ 0x%x, 0x%x },' % (u, v if isinstance(v, int) else 0xf000 + multi.index(v)) for u, v in sorted(M.items())], 8) + '};\n'
    f += 'static char const char_text[][4] = {\n' + lines([cstr(b) + ',' for b in multi], 12) + '};\n'
    f += '/* a character\'s words in a search: where in char_words */\nstatic struct { uint16_t c, at; } const char_said[] = {\n' + lines(['{ 0x%x, %d },' % (k, at[val(said[k])]) for k in names], 10) + '};\n'
    f += 'static char const char_words[] =\n' + ''.join('    ' + cstr(blob[i:i + 100]) + '\n' for i in range(0, len(blob), 100)) + '    ;\n'
    f += '/* a letter, the accent after it, the two in one */\nstatic struct { uint16_t a, m, u; } const char_join[] = {\n' + lines(['{ 0x%x, 0x%x, 0x%x },' % (a, m, u) for (a, m), u in sorted(join.items())], 6) + '};\n'
    f += '/* accents and signs that belong to the character before them: the first, how many more */\nstatic struct { uint16_t u; uint8_t more; } const char_marks[] = {\n' + lines(['{ 0x%x, %d },' % tuple(r) for r in rng], 10) + '};\n'
    open(OUT + 'chars_map.h', 'w').write(f)
    # the pictures: the width, the first row, the rows; a row's bits from the left, 16 of them (24: ‰)
    pics, first, bits = [], [], []
    def rows(art): return [int(r.replace('.', '0').replace('#', '1'), 2) << (32 - len(r)) >> 8 for r in art]
    for o in OWN:
        if o[1] == 'P':
            r = rows(o[3])
            pics.append((len(o[3][0]), o[2], len(r), len(bits)))
            bits += r
    o2 = HEAD + '/* what of the letter is changed */\nenum { OWN_SQUEEZE = 1, OWN_DOTLESS = 2, OWN_MIRROR = 4 };\n#define OWN_FIRST 0x21\n#define OWN_PICS %d\n#define OWN_ALL %d\n' % (len(pics), len(OWN))
    assert [o[1] for o in OWN] == ['P'] * len(pics) + ['C'] * (len(OWN) - len(pics))
    o2 += '/* E8 21 on: drawn: columns, first row, rows, where in own_bits (three bytes a row) */\nstatic struct { uint8_t w, y, n; uint16_t at; } const own_pic[OWN_PICS] = {\n' + lines(['{ %d, %d, %d, %d },' % p for p in pics], 8) + '};\n'
    o2 += 'static uint8_t const own_bits[] = {\n' + lines(['%d,%d,%d,' % (b >> 16, b >> 8 & 255, b & 255) for b in bits], 14) + '};\n'
    o2 += "/* and CASIO's letter with a mark of ours on it: x -1: in its middle, -2: right of it */\nstatic struct { uint16_t base; uint8_t how, mark, y; int8_t x; } const own_letter[OWN_ALL - OWN_PICS] = {\n"
    o2 += lines(['{ 0x%x, %d, %d, %d, %d },' % (o[2], o[3], o[4], o[5], -1 if o[6] is None else -2 if o[6] == -1 else o[6]) for o in OWN if o[1] == 'C'], 8) + '};\n'
    o2 += '/* columns, rows, their bits */\nstatic struct { uint8_t w, n; uint16_t bits[6]; } const own_mark[] = {\n'
    o2 += lines(['{ %d, %d, { %s } },' % (len(m[0]), len(m), ', '.join(hex(b >> 8) for b in rows(m))) for m in marks], 3) + '};\n'
    open(OUT + 'chars_own.h', 'w').write(o2)
    v = HEAD + '/* V200VI: Vietnamese\'s letters CASIO has not, E9 80 on (cgos/tools/vichars.py): the plain letter, the modifier (1 circumflex,\n   2 breve, 3 horn, 4 bar) and the tone (1 grave, 2 acute, 3 hook, 4 tilde, 5 dot below) */\n'
    v += '#define VI_LEAD 0x%x\n#define VI_FIRST 0x80\n#define VI_ALL %d\n' % (vichars.LEAD, len(vichars.CODE))
    v += 'static struct { char base; uint8_t mod, tone; } const vi_letter[VI_ALL] = {\n' + lines(["{ '%s', %d, %d }," % x[1:] for x in vichars.letters()], 8) + '};\n'
    open(OUT + 'chars_vi.h', 'w').write(v)
    print('%d characters, %d of ours (%d drawn, %d letters with an accent), %d in a search, %d pairs, %d ranges of marks' % (len(M) - 4, len(OWN), len(pics), len(OWN) - len(pics), len(said), len(join), len(rng)))


if __name__ == '__main__':
    if '--list' in sys.argv:
        for u, v in sorted(M.items()):
            if u > 4: print('%04X %s %s %s' % (u, chr(u), hex(v) if isinstance(v, int) else v, ud.name(chr(u), '')))
    else: main()
