"""The languages of the game for the localization checks, and the rules of the fonts and the line breaks of their texts.

LANGUAGES is the one fixed list of the language packages the game has, with the name of every language in its own
language (the LanguageName of its Package.cfg, shown in the language selector). German and English are there since the
start; every further language is listed in its line and switched on (True) by the branch that brings its language
package. The lines are kept apart by empty lines, so that the branches of several languages merge without a conflict.
A language package that is not switched on here is an error of check_localization.py.

The fonts: the interface and overlay fonts of the game use the own font file OWN_FONT_FILE (Latin, Greek, Cyrillic and
the general punctuation). The characters from WIDE_FONT_FIRST_CODE_POINT on (Chinese and Japanese) come from
WIDE_FONT_FILE, a font file of the content package core-gui (Translation::WIDE_FONT_FILE, isWideFontCodePoint).
check_language_fonts.py looks every character of every language up in the character map of its font file.

The line breaks: split_line_break_pieces() is the rule of Translation::splitLineBreakPieces (source/utils/Translation.cpp),
which the game uses for its own wrapping and for the word wrap of CEGUI: Chinese and Japanese text, which has no spaces,
may break between its characters. check_window_content_fit.py wraps the captions of the layouts with it.
"""
from pathlib import Path
import struct

#: (code, name in its own language, the package is part of the game)
LANGUAGES = [
    ('de', 'Deutsch', True),

    ('en', 'English', True),

    ('zh-Hans', '简体中文', True),

    ('zh-Hant', '繁體中文', True),

    ('ru', 'Русский', True),

    ('es', 'Español', True),

    ('fr', 'Français', True),

    ('pt-BR', 'Português (Brasil)', True),

    ('ja', '日本語', True),

    ('pl', 'Polski', True),

    ('it', 'Italiano', True),

    ('ko', '한국어', False),

    ('tr', 'Türkçe', False),

    ('hr', 'Hrvatski', False),

    ('cs', 'Čeština', False),

    ('uk', 'Українська', False),
]

#: The own font file of the game (gui/fonts of the public tree)
OWN_FONT_FILE = 'SourceSerif4-Semibold.ttf'
#: The font file of the characters the own font file lacks (gui/fonts of the content package core-gui), the same name as
#: Translation::WIDE_FONT_FILE
WIDE_FONT_FILE = 'NotoSerifCJKsc-SemiBold.otf'
#: The first code point of the wide font file, the same value as Translation::WIDE_FONT_FIRST_CODE_POINT
WIDE_FONT_FIRST_CODE_POINT = 0x2E80
#: The size of the wide font file relative to the own font it replaces, the same value as
#: Translation::WIDE_FONT_SIZE_FACTOR: the line height of the own file (1.371 em) over that of the wide file (1.437 em)
WIDE_FONT_SIZE_FACTOR = 0.954


def codes():
    """The codes of the languages of the game, in the order of LANGUAGES."""
    return [code for code, _, active in LANGUAGES if active]


def names():
    """{code: name in its own language} of the languages of the game."""
    return {code: name for code, name, active in LANGUAGES if active}


def package_name(code):
    """The folder name of the language package of a code: "lang-" and the code in lower case ("lang-zh-hans")."""
    return 'lang-' + code.lower()


def is_wide_code_point(code_point):
    """Translation::isWideFontCodePoint: a character of the wide font file."""
    return code_point >= WIDE_FONT_FIRST_CODE_POINT and (code_point < 0xFFF0 or code_point > 0xFFFF)


def is_break_anywhere(code_point):
    """Translation::isBreakAnywhere: a character of Chinese or Japanese text, a line may break before and after it."""
    return (0x2E80 <= code_point <= 0x312F or 0x3190 <= code_point <= 0x9FFF or 0xF900 <= code_point <= 0xFAFF
            or 0xFE30 <= code_point <= 0xFE4F or 0xFF00 <= code_point <= 0xFF9F or 0x20000 <= code_point <= 0x3FFFF)


#: Translation::isNoLineStart: punctuation that stays with the character before it
NO_LINE_START = set(map(ord, ')]},.:;!?%')) | {
    0x00BB, 0x2019, 0x201D, 0x2025, 0x2026, 0x203A,
    0x3001, 0x3002, 0x3005, 0x3009, 0x300B, 0x300D, 0x300F, 0x3011, 0x3015, 0x3017, 0x3019, 0x301F,
    0x3041, 0x3043, 0x3045, 0x3047, 0x3049, 0x3063, 0x3083, 0x3085, 0x3087, 0x308E, 0x3095, 0x3096,
    0x309D, 0x309E, 0x30A1, 0x30A3, 0x30A5, 0x30A7, 0x30A9, 0x30C3, 0x30E3, 0x30E5, 0x30E7, 0x30EE,
    0x30F5, 0x30F6, 0x30FB, 0x30FC, 0x30FD, 0x30FE,
    0xFF01, 0xFF05, 0xFF09, 0xFF0C, 0xFF0E, 0xFF1A, 0xFF1B, 0xFF1F, 0xFF3D, 0xFF5D, 0xFF60, 0xFF61, 0xFF63, 0xFF64}
#: Translation::isNoLineEnd: punctuation that stays with the character after it
NO_LINE_END = set(map(ord, '([{')) | {
    0x00AB, 0x2018, 0x201C, 0x2039, 0x3008, 0x300A, 0x300C, 0x300E, 0x3010, 0x3014, 0x3016, 0x3018, 0x301D,
    0xFF08, 0xFF3B, 0xFF5B, 0xFF5F, 0xFF62}
WRAP_SPACES = set(map(ord, ' \t\r'))


def split_line_break_pieces(line):
    """Translation::splitLineBreakPieces: the pieces of a line between which it may break without a space."""
    pieces = []
    start = 0
    for index in range(1, len(line)):
        before, code_point = ord(line[index - 1]), ord(line[index])
        if ((is_break_anywhere(before) or is_break_anywhere(code_point))
                and before not in WRAP_SPACES and code_point not in WRAP_SPACES
                and code_point not in NO_LINE_START and before not in NO_LINE_END):
            pieces.append(line[start:index])
            start = index
    pieces.append(line[start:])
    return pieces


def is_symbol_text(text):
    """The rule of Gui::translateWindow for a layout text that is a symbol and no language text: not empty and
    without letters (ASCII letters, the letters from U+00C0 to U+1FFF, the characters of the wide font file). Such
    a window keeps the own font file while the wide font file is used."""
    return bool(text) and not any(('A' <= char <= 'Z') or ('a' <= char <= 'z') or (0xC0 <= ord(char) < 0x2000)
                                  or is_wide_code_point(ord(char)) for char in text)


def needs_wide_font(texts):
    """Translation::needsWideFont: True when a text of {key: text} has a character of the wide font file."""
    return any(is_wide_code_point(ord(char)) for text in texts.values() for char in text)


def line_height(path):
    """The line height of a font file in em: ascender minus descender plus line gap of its hhea table, as FreeType
    gives the height of a face."""
    data = Path(path).read_bytes()
    tables = {}
    for index in range(struct.unpack_from('>H', data, 4)[0]):
        tag, _, offset, _ = struct.unpack_from('>4sIII', data, 12 + 16 * index)
        tables[tag] = offset
    units = struct.unpack_from('>H', data, tables[b'head'] + 18)[0]
    ascender, descender, gap = struct.unpack_from('>hhh', data, tables[b'hhea'] + 4)
    return (ascender - descender + gap) / float(units)


def character_map(path):
    """The code points of the Unicode character map of a TrueType or OpenType font file (cmap format 4 or 12)."""
    data = Path(path).read_bytes()
    tables = {}
    for index in range(struct.unpack_from('>H', data, 4)[0]):
        tag, _, offset, _ = struct.unpack_from('>4sIII', data, 12 + 16 * index)
        tables[tag] = offset
    base = tables[b'cmap']
    format4 = format12 = None
    for index in range(struct.unpack_from('>H', data, base + 2)[0]):
        platform, encoding, offset = struct.unpack_from('>HHI', data, base + 4 + 8 * index)
        kind = struct.unpack_from('>H', data, base + offset)[0]
        if kind == 12 and (platform, encoding) in ((3, 10), (0, 4), (0, 6)):
            format12 = base + offset
        elif kind == 4 and (platform, encoding) in ((3, 1), (0, 3), (0, 4)):
            format4 = base + offset
    code_points = set()
    if format12 is not None:
        for index in range(struct.unpack_from('>I', data, format12 + 12)[0]):
            first, last, glyph = struct.unpack_from('>III', data, format12 + 16 + 12 * index)
            code_points.update(code for code in range(first, last + 1) if glyph + code - first)
        return code_points
    assert format4 is not None, 'no Unicode character map in ' + Path(path).name
    segments = struct.unpack_from('>H', data, format4 + 6)[0] // 2
    ends = struct.unpack_from('>%dH' % segments, data, format4 + 14)
    starts = struct.unpack_from('>%dH' % segments, data, format4 + 16 + 2 * segments)
    deltas = struct.unpack_from('>%dh' % segments, data, format4 + 16 + 4 * segments)
    range_position = format4 + 16 + 6 * segments
    range_offsets = struct.unpack_from('>%dH' % segments, data, range_position)
    for i in range(segments):
        for code in range(starts[i], ends[i] + 1):
            if code == 0xFFFF:
                continue
            if range_offsets[i] == 0:
                glyph = (code + deltas[i]) & 0xFFFF
            else:
                at = range_position + 2 * i + range_offsets[i] + 2 * (code - starts[i])
                glyph = struct.unpack_from('>H', data, at)[0]
                glyph = (glyph + deltas[i]) & 0xFFFF if glyph else 0
            if glyph:
                code_points.add(code)
    return code_points
