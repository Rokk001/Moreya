"""Languages of the game (localization plan R1, R2): runs source/tests/test_Translation.cpp without Boost.Test and
checks the language packages of the content.

The test file is compiled with utils/Translation.cpp against a tiny stand-in for the Boost.Test macros it uses and for
the log singleton (like check_creature_skill_tree_view.py). The language packages are the content packages whose
Package.cfg has a line "Language=<code>"; their texts lie in texts/*.txt as "<key>=<text>" lines (UTF-8). Checked:
every language of the fixed list game_languages.LANGUAGES (German and English since the start, every further language
switched on by the branch of its package) is there with its name, and no other language package; every language has
exactly the keys of English, every text of a key has the same placeholders as the English text, no text is empty
where the English text is not (no entry falls back to English), every file is valid UTF-8 and every line follows the
rules of Translation::parseTexts.

Expected: 11 test cases, 0 failures; EXPECTED_ENTRIES entries in each language (counted once for this branch).

Calls (from the repository root):
  python source/tests/check_localization.py

Layout texts (plan R6): every Text and TooltipText value of the layouts of gui/ and of the content packages is a text
reference "@<key>" with a text in both languages, except the fixed, named exceptions below (LAYOUT_LITERALS); every
key with the prefix "layout." of the language packages is used by a layout. The fit of the German texts in their
windows is measured by check_window_content_fit.py (plan R3.2).

The language packages are found through scripts/content_packages.py; without the content the package checks are
named as not checked and the test cases still run.
"""
from pathlib import Path
import os
import re
import shutil
import subprocess
import sys
import tempfile

repo = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(repo / 'scripts'))
import content_packages  # noqa: E402
sys.path.insert(0, str(repo / 'source/tests'))
import game_languages  # noqa: E402
HAS_CONTENT = content_packages.has_content(repo)

# Test cases of test_Translation.cpp
EXPECTED_CASES = 11
# Languages of the game with their names (German and English since the start, plan D1; the further languages are
# switched on in game_languages.LANGUAGES) and entries of each language, counted once for this branch
EXPECTED_LANGUAGES = game_languages.names()
# (9464: the text of the removed keeper voice selection left both languages; 9472: the texts of the four new volume
# sliders of the Audio tab, their layout label and their value text, came to both languages; 9778 on the content main
# of 2026-12-09; 9785 with the rebuilt wing 1: 105 new campaign and level texts, 98 texts of the old wing 1 levels
# removed; 9018 after the texts of the deleted old levels of wings 2 to 6 and of the dropped maps were removed; 9017
# since the label of the removed max creatures setting of the lobby left with the portal rule; 9124 with the 103 texts
# of wing 2, the fourth hint of the Rat Warren, the research Portal under the keys of SkillType roomPortal, its effect
# line and the three texts of the portal page of the room manager: 107 texts more, counted once on the merged state;
# 9126 with the rolling pin and the Job line of the boss of wing 2, counted once on feature/wing2-boss; 9125 since the
# step counter of the tutorial window was removed with its key, counted once on fix/tutorial-window-cleanup; 9127 with
# the skull cane and the Job line of the boss of wing 3, counted once on feature/wing3-code; 9219 with the 94 texts of
# wing 3, counted once on feature/wing3-texts; 9221 with both, counted once on feature/wing3-levels)
EXPECTED_ENTRIES = 9221
# Keys of the server messages and goal texts (prefixes msg. and goal.) that the code of source/ names, counted once for
# this branch (localization plan R5): 85 messages and 20 goal texts
EXPECTED_SERVER_KEYS = 105
# Text keys of the layouts (prefix "layout.") in each language, counted once for this branch
# (630: the label of the removed keeper voice selection left the settings layout; 634: the labels of the four new
# volume sliders of the Audio tab came to the settings layout; 648: the 13 texts of the group window and the tooltip of
# its HUD button came to the layouts, combat system K3; 647: the label of the removed max creatures setting of the
# lobby left with the portal rule)
EXPECTED_LAYOUT_KEYS = 647
# The literal Text/TooltipText values with letters (two or more ASCII letters) that stay in the layouts, counted once
# for this branch and named by the three rules below. All other values are "@<key>" or have no letters.
EXPECTED_LAYOUT_LITERALS = {
    # the developer widget gallery: no code loads it, its texts are the names of the widget types
    'widget gallery': 35,
    # the placeholder of the version line; the code replaces it by the version at the start
    'version placeholder': 12,
    # a caption that is only an image tag, no words
    'image tag': 7,
}
IMAGE_TAG = re.compile(r"^\[image-size='[^']*'\]\[image='[^']*'\]$")

boost_shim = r'''
#include <functional>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

struct ShimCase {std::string name; std::function<void()> body;};
inline std::vector<ShimCase>& shimCases() {static std::vector<ShimCase> cases; return cases;}
inline int& shimFailures() {static int failures = 0; return failures;}
struct ShimRegister
{
    ShimRegister(const std::string& name, std::function<void()> body)
    { shimCases().push_back(ShimCase{name, body}); }
};
struct ShimAbort {};

#define BOOST_AUTO_TEST_CASE(name) \
    static void name(); \
    static ShimRegister shimRegister_##name(#name, name); \
    static void name()
#define SHIM_CHECK(cond, text, fatal) \
    do { if(!(cond)) { ++shimFailures(); std::cout << "FAIL " << __LINE__ << ": " << text << "\n"; \
         if(fatal) throw ShimAbort(); } } while(0)
#define BOOST_CHECK(cond) SHIM_CHECK((cond), #cond, false)
#define BOOST_REQUIRE(cond) SHIM_CHECK((cond), #cond, true)
#define BOOST_CHECK_EQUAL(a, b) SHIM_CHECK((a) == (b), #a " == " #b, false)
#define BOOST_REQUIRE_EQUAL(a, b) SHIM_CHECK((a) == (b), #a " == " #b, true)
'''

main = r'''
#include "BoostTestTargetConfig.h"
int main()
{
    for(const ShimCase& c : shimCases())
    {
        try { c.body(); }
        catch(const ShimAbort&) {}
    }
    std::cout << shimCases().size() << " cases, " << shimFailures() << " failures\n";
    return shimFailures() == 0 ? 0 : 1;
}
'''

# Translation.cpp logs through the log singleton; the include guard is taken first and the macros write to stderr.
log_shim = r'''#define LOGMANAGER_H
#include <iostream>
#include <string>
#define OD_LOG_ERR(_message) (std::cerr << (std::string("") + _message) << std::endl)
#define OD_LOG_INF(_message) ((void)0)
'''

errors = []


def find_vcvars():
    """Returns vcvars64.bat of the installed Visual Studio Build Tools (18 or 2022), or None."""
    bases = [os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)'),
             os.environ.get('ProgramFiles', r'C:\Program Files')]
    for base in bases:
        for version in ('18', '2022'):
            for edition in ('BuildTools', 'Community', 'Professional', 'Enterprise'):
                path = Path(base) / 'Microsoft Visual Studio' / version / edition / 'VC/Auxiliary/Build/vcvars64.bat'
                if path.exists():
                    return path
    return None


def run_test_cases():
    """Compiles and runs the test cases; returns their exit code and output."""
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        (tmp / 'BoostTestTargetConfig.h').write_text(boost_shim)
        (tmp / 'log_shim.h').write_text(log_shim)
        (tmp / 'main.cpp').write_text(main)
        sources = [repo / 'source/utils/Translation.cpp', repo / 'source/tests/test_Translation.cpp', tmp / 'main.cpp']
        exe = tmp / 'translation_check.exe'
        compiler = shutil.which('g++') or shutil.which('clang++')
        if compiler:
            command = [compiler, '-std=c++11', '-include', str(tmp / 'log_shim.h'), '-o', str(exe),
                       '-I' + str(tmp), '-I' + str(repo / 'source')] + [str(s) for s in sources] + [
                       '-lboost_filesystem', '-lboost_system']
            subprocess.run(command, check=True)
        else:
            vcvars = find_vcvars()
            assert shutil.which('cl') is not None or vcvars is not None, 'no C++ compiler found (cl or vcvars64.bat)'
            prefix = '' if shutil.which('cl') else 'call "%s" >nul 2>&1 && ' % vcvars
            flags = '/nologo /EHsc /MD /std:c++17 /FI"%s" /Fe"%s" /Fo"%s/" /I"%s" /I"%s"' % (
                tmp / 'log_shim.h', exe, tmp.as_posix(), tmp, repo / 'source')
            # boost::filesystem of the build dependencies (the library is linked automatically by the Boost headers)
            deps = Path(os.environ.get('OD_DEPS_ROOT') or Path.home() / 'build-deps') / 'install'
            boost_include = sorted((deps / 'include').glob('boost-*'))
            assert boost_include, 'no Boost headers in ' + str(deps / 'include')
            flags += ' /I"%s"' % boost_include[-1]
            line = (prefix + 'cl ' + flags + ' ' + ' '.join('"%s"' % s for s in sources)
                    + ' /link /LIBPATH:"%s"' % (deps / 'lib'))
            subprocess.run(line, shell=True, check=True, stdout=subprocess.DEVNULL)
        # Windows application control may block a freshly built program (WinError 4551); the runner repeats the
        # whole check, including compilation.
        result = subprocess.run([str(exe)], capture_output=True, text=True)
        return result.returncode, result.stdout


def parse_texts(text, name):
    """The entries of a text file by the rules of Translation::parseTexts; bad lines are added to errors."""
    entries = {}
    if text.startswith('\ufeff'):
        text = text[1:]
    for number, line in enumerate(text.split('\n'), 1):
        line = line.rstrip('\r')
        if not line.strip(' \t') or line.strip(' \t').startswith('#'):
            continue
        if '=' not in line:
            errors.append('%s:%d: no "=" in the line' % (name, number))
            continue
        key, value = line.split('=', 1)
        key = key.strip(' \t')
        if not key:
            errors.append('%s:%d: empty key' % (name, number))
        elif key in entries:
            errors.append('%s:%d: key %s is given twice' % (name, number, key))
        else:
            entries[key] = value
    return entries


def placeholders(text):
    """The placeholder names of a text, as Translation::getPlaceholders."""
    return sorted(set(re.findall(r'\{([^{}]*)\}', text)))


def definition_value(text, key):
    """The value of the line "<key>=" of a Package.cfg, or None."""
    for line in text.replace('\r', '').split('\n'):
        if line.startswith(key + '='):
            return line[len(key) + 1:].strip(' \t')
    return None


def language_packages():
    """{code: (name, folder)} of the found language packages."""
    languages = {}
    for root in content_packages.package_roots(repo):
        definition = (Path(root) / 'Package.cfg').read_text(encoding='utf-8', errors='replace')
        code = definition_value(definition, 'Language')
        if code:
            languages[code] = (definition_value(definition, 'LanguageName') or code, Path(root))
    return languages


code, output = run_test_cases()
print(output.strip())
if code != 0 or ('%d cases, 0 failures' % EXPECTED_CASES) not in output:
    errors.append('test cases: expected %d cases with 0 failures' % EXPECTED_CASES)

if not HAS_CONTENT:
    content_packages.unchecked('check_localization', ['language packages of the content'])
else:
    languages = language_packages()
    texts = {}
    for code_ in sorted(set(languages) - set(EXPECTED_LANGUAGES)):
        errors.append('language package %s is not in the languages of the game (game_languages.LANGUAGES)' % code_)
    for code_, name in EXPECTED_LANGUAGES.items():
        if code_ not in languages:
            errors.append('language package %s is missing' % code_)
            continue
        if languages[code_][0] != name:
            errors.append('language %s: name %r, expected %r' % (code_, languages[code_][0], name))
        entries = {}
        for path in sorted((languages[code_][1] / 'texts').glob('*.txt')):
            try:
                text = path.read_bytes().decode('utf-8')
            except UnicodeDecodeError as error:
                errors.append('%s: not UTF-8 (%s)' % (path.name, error))
                continue
            for key, value in parse_texts(text, '%s/%s' % (code_, path.name)).items():
                if key in entries:
                    errors.append('%s/%s: key %s is also in another file' % (code_, path.name, key))
                entries[key] = value
        texts[code_] = entries
        if len(entries) != EXPECTED_ENTRIES:
            errors.append('language %s: %d entries, expected %d' % (code_, len(entries), EXPECTED_ENTRIES))
    if 'en' in texts:
        for code_ in sorted(set(texts) - {'en'}):
            for key in sorted(set(texts['en']) ^ set(texts[code_])):
                errors.append('key %s is not in both %s and English' % (key, code_))
            for key in sorted(set(texts['en']) & set(texts[code_])):
                if placeholders(texts['en'][key]) != placeholders(texts[code_][key]):
                    errors.append('key %s: %s and English have different placeholders' % (key, code_))
                if not texts[code_][key].strip() and texts['en'][key].strip():
                    errors.append('key %s: the %s text is empty' % (key, code_))


def read(path):
    """The text of a repository file."""
    return (repo / path).read_text(encoding='utf-8', errors='replace')


# R5: the texts that the server sends are text references; every key of them that the code names has a text in both
# languages and no text of the prefixes msg. and goal. is unused
if HAS_CONTENT and 'en' in texts:
    named = set()
    for path in sorted((repo / 'source').rglob('*.cpp')):
        if 'tests' in path.relative_to(repo / 'source').parts:
            continue
        named.update(re.findall(r'"((?:msg|goal)\.[a-z0-9._-]+)"', path.read_text(encoding='utf-8', errors='replace')))
    if len(named) != EXPECTED_SERVER_KEYS:
        errors.append('server message keys named in source/: %d, expected %d' % (len(named), EXPECTED_SERVER_KEYS))
    for code_ in sorted(texts):
        for key in sorted(named - set(texts[code_])):
            errors.append('language %s: server message key %s has no text' % (code_, key))
        for key in sorted(k for k in texts[code_] if k.startswith(('msg.', 'goal.')) and k not in named):
            errors.append('language %s: text %s is not used by the code' % (code_, key))


# R3.1: the font of the texts above the creatures holds the German letters and the typographic quotes
fontdef = read('gui/fonts/ogrefonts.fontdef')
ranges = [tuple(int(v) for v in r.split('-')) for line in fontdef.splitlines() if line.strip().startswith('code_points')
          for r in line.split()[1:]]
for char in 'äöüÄÖÜß„“':
    if not any(low <= ord(char) <= high for low, high in ranges):
        errors.append('gui/fonts/ogrefonts.fontdef: code point of %r missing' % char)

# R2: the language is loaded and chosen at the start, applies at once and is chosen in the settings
application = read('source/ODApplication.cpp')
for needle in ('Translation::discover();', 'Translation::setLanguage(Translation::chooseLanguage(configManager.getGameValue('
               'Config::LANGUAGE', 'Translation::getSystemLanguage(), Translation::getLanguageCodes()));'):
    if needle not in application:
        errors.append('source/ODApplication.cpp: %s missing' % needle)
gui = read('source/render/Gui.cpp')
register = gui[gui.index('void Gui::registerWindow(CEGUI::Window* window)'):]
if 'translateWindow(window);' not in register[:register.index('\n}\n')]:
    errors.append('source/render/Gui.cpp: registerWindow does not show the texts of the window in the chosen language')
for needle in ('Translation::addListener(languageChanged);', 'Translation::removeListener(mLanguageListener);',
               'const std::string Gui::TEXT_KEY_PREFIX = "@";'):
    if needle not in gui:
        errors.append('source/render/Gui.cpp: %s missing' % needle)
settings = read('source/modes/SettingsWindow.cpp')
for needle in ('GameSP/LanguageCombo"', 'config.setGameValue(Config::LANGUAGE, code);', 'Translation::setLanguage(code);'):
    if needle not in settings:
        errors.append('source/modes/SettingsWindow.cpp: %s missing' % needle)
layout = read('gui/WindowSettings.layout')
for needle in ('name="LanguageCombo"', 'value="@settings.language"', 'value="@settings.language.tooltip"'):
    if needle not in layout:
        errors.append('gui/WindowSettings.layout: %s missing' % needle)

# R6: the Text and TooltipText values of every layout (public tree and content, in both spellings of a property)
LAYOUT_PROPERTY = re.compile(r'<Property name="(Text|TooltipText)"\s*(?:value="([^"]*)"\s*/>|>([^<]*)</Property>)')
layout_files = sorted(set((repo / 'gui').glob('*.layout')) | set(content_packages.data_glob(repo, 'gui', '*.layout')))
used_keys = set()
literals = {name: 0 for name in EXPECTED_LAYOUT_LITERALS}
for path in layout_files:
    layout_text = path.read_text(encoding='utf-8', errors='replace')
    for match in LAYOUT_PROPERTY.finditer(layout_text):
        value = match.group(2) if match.group(2) is not None else match.group(3)
        if value.startswith('@'):
            used_keys.add(value[1:])
            continue
        if not re.search(r'[A-Za-z]{2}', value):
            continue
        line_start = layout_text.rfind('\n', 0, match.start()) + 1
        window = re.findall(r'<Window\b[^>]*\bname="([^"]*)"', layout_text[:match.start()])
        if path.name == 'WidgetsTest.layout':
            literals['widget gallery'] += 1
        elif value.lower() == 'undefined' and window and window[-1] == 'VersionText':
            literals['version placeholder'] += 1
        elif IMAGE_TAG.match(value):
            literals['image tag'] += 1
        else:
            errors.append('%s: literal %s text %r outside the named exceptions' % (path.name, match.group(1), value))
if HAS_CONTENT:
    # the own rows of the content are scanned too; without the content only the public rows are
    for name, expected in EXPECTED_LAYOUT_LITERALS.items():
        if literals[name] != expected:
            errors.append('layout literals (%s): %d found, expected %d' % (name, literals[name], expected))

# Every text key of a layout (public tree and content) has a text in every language
if HAS_CONTENT and 'en' in texts and 'de' in texts:
    for key in sorted(used_keys):
        for code_ in sorted(texts):
            if key not in texts[code_]:
                errors.append('layout text key %s has no %s text' % (key, code_))
    layout_keys = set(key for key in texts['en'] if key.startswith('layout.'))
    if len(layout_keys) != EXPECTED_LAYOUT_KEYS:
        errors.append('layout keys: %d in the language packages, expected %d' % (len(layout_keys), EXPECTED_LAYOUT_KEYS))
    for key in sorted(layout_keys - used_keys):
        errors.append('layout text key %s is not used by any layout' % key)

for error in errors:
    print('FAIL: ' + error)
if errors:
    sys.exit(1)
print('OK: %d test cases, languages %s with %d entries each' % (
    EXPECTED_CASES, ', '.join(game_languages.codes()), EXPECTED_ENTRIES))
