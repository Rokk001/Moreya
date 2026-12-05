"""Fonts and line breaks of the languages of the game: every character of every language is shown with a real glyph.

Static check, no compile, no game. Checked:
  * the wiring: the wide font file of Translation::WIDE_FONT_FILE and its first code point are the fixed values of
    game_languages.py; the interface uses the text parser that breaks Chinese and Japanese lines between their
    characters and switches the font files of its fonts with the language (Gui::applyLanguageFonts, at the start and
    at every change of the language); the overlay text boxes (TextRenderer, also used by the texts above the
    creatures through the font MedievalSharp) and both loading screen fonts get the characters of the languages;
  * the size of the wide font file (WIDE_FONT_SIZE_FACTOR) makes its line height (ascender to descender of the hhea
    table) at most that of the own font file and no more than 0.5 % lower;
  * the font definitions: the overlay font MedievalSharp (gui/fonts/ogrefonts.fontdef) and every interface font
    (gui/fonts/*.font with their own rows) use the own font file game_languages.OWN_FONT_FILE, whose characters the
    rule of isWideFontCodePoint assumes;
  * the line break rule of the checks (game_languages.split_line_break_pieces) gives the pieces that the test cases of
    Translation::splitLineBreakPieces (source/tests/test_Translation.cpp, test_LineBreakPieces) expect;
  * with the content: for every language of the game (game_languages.LANGUAGES) every character of its texts is in
    the character map of its font file: the characters below the wide code points in the own font file, the others in
    the wide font file of the content package core-gui; a present wide font file has its row in the CREDITS of the
    content repository and its licence file next to it.

Expected: 0 missing characters in every language, EXPECTED_WIRING wiring texts found.

Calls (from the repository root):
  python source/tests/check_language_fonts.py
"""
from pathlib import Path
import re
import sys
import time

START = time.monotonic()
repo = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(repo / 'scripts'))
import campaign_packages  # noqa: E402
import content_packages  # noqa: E402
sys.path.insert(0, str(repo / 'source/tests'))
import game_languages  # noqa: E402

#: The licence file that lies next to the wide font file
WIDE_FONT_LICENSE = 'NotoSerifCJK-LICENSE.txt'
#: (file, text) that the game code must hold, counted once for this branch
WIRING = [
    ('source/utils/Translation.cpp', 'const std::string Translation::WIDE_FONT_FILE = "%s";' % game_languages.WIDE_FONT_FILE),
    ('source/utils/Translation.cpp', 'const unsigned int Translation::WIDE_FONT_FIRST_CODE_POINT = 0x%X;'
     % game_languages.WIDE_FONT_FIRST_CODE_POINT),
    ('source/render/Gui.cpp', 'CEGUI::System::getSingleton().setDefaultCustomRenderedStringParser(&getLineBreakStringParser());'),
    ('source/utils/Translation.cpp', 'const float Translation::WIDE_FONT_SIZE_FACTOR = %sf;'
     % game_languages.WIDE_FONT_SIZE_FACTOR),
    ('source/render/Gui.cpp', 'class LineBreakStringParser : public CEGUI::BasicRenderedStringParser'),
    ('source/render/Gui.cpp', 'wide ? ownSize * Translation::WIDE_FONT_SIZE_FACTOR : ownSize'),
    ('source/render/Gui.cpp', 'mSymbolWindows[window] = window->getFont(false);'),
    ('source/render/TextRenderer.cpp',
     'wideFont->setTrueTypeSize(font->getTrueTypeSize() * Translation::WIDE_FONT_SIZE_FACTOR);'),
    ('source/render/Gui.cpp', 'Translation::splitLineBreakPieces(line);'),
    ('source/render/Gui.cpp', 'void Gui::translateAll()\n{\n    applyLanguageFonts();'),
    ('source/render/Gui.cpp', '    updateResourceScaling(renderer.getDisplaySize());\n'
     '    // The language was chosen before the interface existed; its characters may need the wide font file\n'
     '    applyLanguageFonts();'),
    ('source/render/TextRenderer.cpp', 'addCodePoints(Ogre::FontManager::getSingleton().getByName("MedievalSharp", "GUI"),\n'
     '        Translation::getLanguageCodePoints(std::string()));'),
    ('source/render/TextRenderer.cpp', 'wideFont->setSource(Translation::WIDE_FONT_FILE);'),
    ('source/modes/GameMode.cpp', 'Translation::countWrappedLines(message, availableWidth, measure);'),
    ('source/render/SocialWindow.cpp', 'return Translation::countWrappedLines(text, width, measure);'),
]
EXPECTED_WIRING = 15
#: The loading screen fonts (startup and in game) get the characters of the loading text of every language
LOADING_NEEDLE = 'TextRenderer::addCodePoints(font, Translation::getKeyCodePoints("ui.loading"));'
EXPECTED_LOADING_FONTS = 2

failures = []


def check(condition, message):
    if not condition:
        failures.append(message)


def read(relative):
    return (repo / relative).read_text(encoding='utf-8', errors='replace').replace('\r\n', '\n')


# The wiring of the game code
check(len(WIRING) == EXPECTED_WIRING, '%d wiring texts, expected %d' % (len(WIRING), EXPECTED_WIRING))
for relative, needle in WIRING:
    check(needle in read(relative), '%s: %s missing' % (relative, needle.split('\n')[0]))
check(read('source/render/LoadingScreen.cpp').count(LOADING_NEEDLE) == EXPECTED_LOADING_FONTS,
      'source/render/LoadingScreen.cpp: %d loading fonts get the characters of the languages' % EXPECTED_LOADING_FONTS)

# The font definitions use the own font file
fontdef = read('gui/fonts/ogrefonts.fontdef')
check(re.search(r'font MedievalSharp\s*\{[^}]*source\s+%s' % re.escape(game_languages.OWN_FONT_FILE), fontdef) is not None,
      'gui/fonts/ogrefonts.fontdef: MedievalSharp does not use ' + game_languages.OWN_FONT_FILE)
font_files = 0
for path in content_packages.data_glob(repo, 'gui/fonts', '*.font'):
    if Path(path).stem.endswith('.own'):
        continue
    text = content_packages.read_text(repo, 'gui/fonts/' + Path(path).name)
    for name in re.findall(r'filename="([^"]+)"', text):
        font_files += 1
        check(name == game_languages.OWN_FONT_FILE, '%s uses %s, expected %s' % (Path(path).name, name,
                                                                                  game_languages.OWN_FONT_FILE))

# The line break rule of the checks is the rule of the test cases of the game
zhong, wen, stop, open_, close = '中', '文', '。', '「', '」'
for line, pieces in ((zhong + wen + stop, [zhong, wen + stop]), (open_ + zhong + close + wen, [open_ + zhong + close, wen]),
                     ('Moreya' + zhong + wen + '!', ['Moreya', zhong, wen + '!']),
                     ('Hello world, Grüße', ['Hello world, Grüße']), ('', [''])):
    check(game_languages.split_line_break_pieces(line) == pieces, 'line break pieces of %r: %r, expected %r' % (
        line, game_languages.split_line_break_pieces(line), pieces))

# Every character of every language has a glyph in its font file
if not content_packages.has_content(repo):
    content_packages.unchecked('check_language_fonts', ['characters of the language packages'])
else:
    own_map = game_languages.character_map(repo / 'gui/fonts' / game_languages.OWN_FONT_FILE)
    wide_path = content_packages.data_file(repo, 'gui/fonts/' + game_languages.WIDE_FONT_FILE)
    wide_map = game_languages.character_map(wide_path) if wide_path is not None else None
    if wide_path is not None:
        own_height = game_languages.line_height(repo / 'gui/fonts' / game_languages.OWN_FONT_FILE)
        wide_height = game_languages.line_height(wide_path) * game_languages.WIDE_FONT_SIZE_FACTOR
        check(own_height * 0.995 <= wide_height <= own_height, 'the wide font file has the line height %.4f em at its '
              'size, the own font file %.4f em' % (wide_height, own_height))
        check((Path(wide_path).parent / WIDE_FONT_LICENSE).is_file(), 'the licence file %s lies next to %s' % (
            WIDE_FONT_LICENSE, game_languages.WIDE_FONT_FILE))
        credits_path = Path(campaign_packages.content_folder(repo)).parent / 'CREDITS'
        credits = credits_path.read_text(encoding='utf-8') if credits_path.is_file() else ''
        check(re.search(r'^gui/fonts/%s\s.*SIL OFL 1\.1' % re.escape(game_languages.WIDE_FONT_FILE), credits, re.M)
              is not None, 'the CREDITS of the content repository has the row of %s (SIL OFL 1.1)'
              % game_languages.WIDE_FONT_FILE)
    packages = content_packages.packages(repo)
    for code in game_languages.codes():
        folder = packages.get(game_languages.package_name(code))
        check(folder is not None, 'language package %s is missing' % game_languages.package_name(code))
        if folder is None:
            continue
        characters = set()
        for path in sorted((Path(folder) / 'texts').glob('*.txt')):
            for line in path.read_text(encoding='utf-8-sig').split('\n'):
                if '=' in line and not line.strip().startswith('#'):
                    characters.update(char for char in line.split('=', 1)[1].rstrip('\r') if ord(char) >= 0x20)
        characters.update(char for char in game_languages.names()[code])
        wide = sorted(char for char in characters if game_languages.is_wide_code_point(ord(char)))
        own = sorted(char for char in characters if not game_languages.is_wide_code_point(ord(char)))
        missing_own = [char for char in own if ord(char) not in own_map]
        check(not missing_own, '%s: %d characters missing in %s: %s' % (
            code, len(missing_own), game_languages.OWN_FONT_FILE, ' '.join('U+%04X' % ord(c) for c in missing_own[:20])))
        if wide:
            check(wide_map is not None, '%s: %d characters need the font file %s of core-gui, which is missing' % (
                code, len(wide), game_languages.WIDE_FONT_FILE))
            missing_wide = [char for char in wide if wide_map is not None and ord(char) not in wide_map]
            check(not missing_wide, '%s: %d characters missing in %s: %s' % (
                code, len(missing_wide), game_languages.WIDE_FONT_FILE,
                ' '.join('U+%04X' % ord(c) for c in missing_wide[:20])))
        print('%s: %d characters, %d of the wide font file' % (code, len(characters), len(wide)))

print('ODP_TEST_PHASE {"name":"total","seconds":%.3f}' % (time.monotonic() - START))
for failure in failures:
    print('FAIL: ' + failure)
if failures:
    sys.exit(1)
print('OK: %d languages, every character has a glyph; %d wiring texts, %d interface font files' % (
    len(game_languages.codes()), EXPECTED_WIRING, font_files))
