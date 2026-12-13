#!/usr/bin/env python3
"""Static check of the texts of the rebuilt tutorial and wing 1 (wing 1 campaign plan I3, I4, F3); compiles nothing,
starts no game.

The tutorial and wing 1 texts are 105 keys of the language packages of the content: 24 in texts/campaign.txt (title,
story text and end text of the tutorial, Mold Pit, Drowned Larder, Rat Warren and The Forgotten Pit, the gang and leader
names and origins of the three story levels), 76 in texts/levels-wing1.txt (the 19 tutorial steps, the
15 hints, the [Info] Description of the five level files, the 25 goals and the 12 raid messages) and 5 in
texts/modes.txt (the interface texts of the tutorial window and of the tutorial buttons of the campaign table; the
tutorial window shows no step counter, so there is no key for one). The key
list of the content repository (checks/wing1_texts.json, explained in docs/WING1-TEXT-KEYS.md) is the list the level
package and the tutorial code use. Checked:
  - the key list is exactly the fixed list built from the constants below (105 keys: 24 + 76 + 5);
  - every key has a text in the named file of every language of the game (game_languages.LANGUAGES, 16 languages), no
    key is given twice in a language, no text is empty or has a line break, and every text has exactly the
    placeholders of PLACEHOLDERS (none for every other key);
  - the German texts of the approved design texts (texts/campaign.txt and texts/levels-wing1.txt without the level
    descriptions) are the master texts: their sha256 is the fixed value GERMAN_DIGEST;
  - every other language has its own version: no text of another language equals the German text, and no text of a
    third language equals the English text (except the name of the village, which keeps its name in Latin script).

Calls (from the repository root):
  python -I source/tests/check_wing1_texts.py

Exit 0 and "wing 1 texts ok" when every item holds. Without the content packages the check names the language
packages as not checked.
"""
import hashlib
import json
import re
import sys
import time
from pathlib import Path

repo = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(repo / 'scripts'))
import campaign_packages  # noqa: E402
import content_packages  # noqa: E402
sys.path.insert(0, str(repo / 'source/tests'))
import game_languages  # noqa: E402

START = time.monotonic()

#: Languages of the game (German, English and the 14 further languages)
EXPECTED_LANGUAGES = 16
#: Level parts of the keys of the five levels, in campaign order
LEVELS = ('tutorial', 'moldpit', 'drownedlarder', 'ratwarren', 'forgottenpit')
#: Package.cfg fields of each level: title, story and end text for all; gang, leader and origin for the story levels
#: (all three gangs come from the village; the first gives its plain name, the others add where in the village)
CAMPAIGN_FIELDS = {
    'tutorial': ('title', 'briefing', 'debriefing'),
    'moldpit': ('title', 'briefing', 'debriefing', 'guild', 'guildleader', 'guildorigin'),
    'drownedlarder': ('title', 'briefing', 'debriefing', 'guild', 'guildleader', 'guildorigin'),
    'ratwarren': ('title', 'briefing', 'debriefing', 'guild', 'guildleader', 'guildorigin'),
    'forgottenpit': ('title', 'briefing', 'debriefing'),
}
#: Tutorial steps of the tutorial table
TUTORIAL_STEPS = 19
#: Hints per level (15 in all; the fourth of the Rat Warren, "second portal seen", came with the portal rule of
#: wing 2)
HINTS = {'moldpit': 5, 'drownedlarder': 5, 'ratwarren': 4, 'forgottenpit': 1}
#: Goals per level (25 in all): the name part of the keys level.<level>.objective.<level>-<name>, main goals first
GOALS = {
    'tutorial': ('main-gnome',),
    'moldpit': ('main-rooms', 'main-raid', 'extra-gold', 'extra-bags'),
    'drownedlarder': ('main-library', 'main-research', 'main-healer', 'main-raid', 'extra-cave', 'extra-bags',
                      'extra-gold', 'extra-shard'),
    'ratwarren': ('main-hall', 'main-training', 'main-raid', 'extra-hoards', 'extra-nolosses', 'extra-gold',
                  'extra-haste', 'extra-stone'),
    'forgottenpit': ('main-bags', 'extra-gnomes', 'extra-gold', 'extra-time'),
}
#: Raid messages per story level (12 in all): one minute left, the gang comes, the leader flees, the gang is defeated
RAID_MESSAGES = {'moldpit': 4, 'drownedlarder': 4, 'ratwarren': 4}
#: Interface keys of the tutorial window and of the campaign table (texts/modes.txt)
INTERFACE_KEYS = ('mode.game.tutorial.hint', 'mode.game.tutorial.continue', 'mode.game.tutorial.skip',
                  'mode.menu.campaign.tutorial', 'mode.menu.campaign.tutorial_skip')
#: Keys per language file, counted once for this branch (105 in all since the step counter key of the tutorial window
#: was removed; 106 before that; 55 before the 6 interface keys came, 61 before the
#: 5 level descriptions came, 66 before the 25 goals and 12 raid messages came, 103 before the origins of the second and
#: third gang came, 105 before the fourth hint of the Rat Warren came)
EXPECTED_KEYS = {'campaign.txt': 24, 'levels-wing1.txt': 76, 'modes.txt': 5}
#: Placeholders of the keys that have some; every other key has none (the only one, the step counter key with step and
#: total, was removed)
PLACEHOLDERS = {}
#: Language files of the approved design texts, which the German digest covers
DESIGN_FILES = ('campaign.txt', 'levels-wing1.txt')
#: Kind of the keys of DESIGN_FILES that are no design texts (the level descriptions), left out of the German digest
NOT_DESIGN_KIND = '.description'
#: Keys whose text may be the same in several languages (the village keeps its name in Latin script)
SAME_TEXT_ALLOWED = ('campaign.moldpit.guildorigin',)
#: sha256 of the German texts of DESIGN_FILES (without NOT_DESIGN_KIND) as "<key>=<text>" lines sorted by key, each
#: closed by a line feed (counted once on feature/wing1-campaign-texts of the content repository: the approved texts
#: of the wing 1 design with the goals and raid messages approved on 2026-12-09 and the in-game names Brüterei,
#: Dungeonherz and Kreatureneile that Mario chose the same day, the origins of the second and third gang, and the
#: briefings that name gang, Moreya gate and raid size and the bonus texts that name the merchant unlock, and the L1
#: raid goal shortened to fit the goal list; counted again on feature/wing2-campaign-texts with the two sentences of the
#: portal rule added to tutorial step 9 and the fourth hint of the Rat Warren, both approved in the wing 1 design;
#: counted again on the same branch after the Mold Pit hint 1, the Rat Warren briefing and the bonus briefing say band
#: instead of raid, Mario's rule of 2026-12-10 for wings 1 and 2)
GERMAN_DIGEST = 'ae0ef9f3be2143455975bc1ae751063181c16edbedd37b43ecd36de1b2c2dad1'
#: The key list of the content repository
KEY_LIST = 'checks/wing1_texts.json'

errors = []


def fixed_keys():
    """The fixed key list per language file, built from the constants of this check."""
    campaign = ['campaign.%s.%s' % (level, field) for level in LEVELS for field in CAMPAIGN_FIELDS[level]]
    levels = ['level.tutorial.step.%02d' % number for number in range(1, TUTORIAL_STEPS + 1)]
    for level in LEVELS:
        levels += ['level.%s.hint.%02d' % (level, number) for number in range(1, HINTS.get(level, 0) + 1)]
    levels += ['level.%s.description' % level for level in LEVELS]
    for level in LEVELS:
        levels += ['level.%s.objective.%s-%s' % (level, level, name) for name in GOALS.get(level, ())]
    for level in LEVELS:
        levels += ['level.%s.message.%02d' % (level, number) for number in range(1, RAID_MESSAGES.get(level, 0) + 1)]
    return {'campaign.txt': campaign, 'levels-wing1.txt': levels, 'modes.txt': list(INTERFACE_KEYS)}


def parse_texts(path, wanted):
    """The entries "<key>=<text>" of a language file as {key: text}; comment and empty lines are skipped, a wanted key
    given twice is an error (other keys are the business of check_localization.py)."""
    entries = {}
    text = path.read_bytes().decode('utf-8').replace('\r', '')
    for number, line in enumerate(text.split('\n'), 1):
        if not line.strip() or line.strip().startswith('#'):
            continue
        if '=' not in line:
            continue
        key, value = line.split('=', 1)
        key = key.strip()
        if key in entries and key in wanted:
            errors.append('%s:%d: key %s is given twice' % (path.name, number, key))
        entries[key] = value
    return entries


def language_texts(folder, code, wanted):
    """The texts of the wanted keys of the language <code>: {key: text}; a key outside its named file or in two files
    is an error."""
    texts = {}
    seen = {}
    for path in sorted((Path(folder) / game_languages.package_name(code) / 'texts').glob('*.txt')):
        for key, value in parse_texts(path, wanted).items():
            if key in wanted:
                if key in seen:
                    errors.append('%s: key %s is in %s and %s' % (code, key, seen[key], path.name))
                seen[key] = path.name
                if wanted[key] != path.name:
                    errors.append('%s: key %s is in %s, expected in %s' % (code, key, path.name, wanted[key]))
                texts[key] = value
    return texts


def check_languages(folder, wanted):
    """Every key in every language, not empty, without line break, with exactly its fixed placeholders, its own version
    per language."""
    codes = game_languages.codes()
    if len(codes) != EXPECTED_LANGUAGES:
        errors.append('expected %d languages of the game, found %d' % (EXPECTED_LANGUAGES, len(codes)))
    all_texts = {}
    for code in codes:
        texts = language_texts(folder, code, wanted)
        all_texts[code] = texts
        for key in sorted(set(wanted) - set(texts)):
            errors.append('%s text missing: %s' % (code, key))
        for key, text in sorted(texts.items()):
            if not text.strip():
                errors.append('%s text is empty: %s' % (code, key))
            if '\\n' in text:
                errors.append('%s text has a line break: %s' % (code, key))
            found = sorted(re.findall(r'\{([^{}]*)\}', text))
            if found != PLACEHOLDERS.get(key, []) or text.count('{') != len(found) or text.count('}') != len(found):
                errors.append('%s text has the placeholders %s, expected %s: %s'
                              % (code, found, PLACEHOLDERS.get(key, []), key))
    german = all_texts.get('de', {})
    english = all_texts.get('en', {})
    for code, texts in sorted(all_texts.items()):
        for key, text in sorted(texts.items()):
            if key in SAME_TEXT_ALLOWED:
                continue
            if code != 'de' and german.get(key) == text:
                errors.append('%s text equals the German text: %s' % (code, key))
            if code not in ('de', 'en') and english.get(key) == text:
                errors.append('%s text equals the English text: %s' % (code, key))
    design = sorted(key for key in german if wanted[key] in DESIGN_FILES and not key.endswith(NOT_DESIGN_KIND))
    digest = hashlib.sha256(''.join('%s=%s\n' % (key, german[key]) for key in design).encode('utf-8'))
    if digest.hexdigest() != GERMAN_DIGEST:
        errors.append('the German texts differ from the approved master texts (sha256 %s)' % digest.hexdigest())


def main():
    """Runs the check and prints the result."""
    expected = fixed_keys()
    counts = {name: len(keys) for name, keys in expected.items()}
    if counts != EXPECTED_KEYS:
        errors.append('the fixed key list has %s keys, expected %s' % (counts, EXPECTED_KEYS))
    if not content_packages.has_content(repo):
        content_packages.unchecked('check_wing1_texts', ['language packages and %s of the content' % KEY_LIST])
    else:
        folder = campaign_packages.content_folder(repo)
        key_list_path = campaign_packages.content_repository(repo) / KEY_LIST
        if not key_list_path.is_file():
            errors.append('%s of the content is missing' % KEY_LIST)
        else:
            key_list = json.loads(key_list_path.read_text(encoding='utf-8'))
            if key_list != expected:
                errors.append('%s differs from the fixed key list of this check' % KEY_LIST)
        wanted = {key: name for name, keys in expected.items() for key in keys}
        check_languages(folder, wanted)
    print('ODP_TEST_PHASE {"name":"total","seconds":%.3f}' % (time.monotonic() - START))
    for error in errors:
        print('FAIL ' + error)
    if errors:
        return 1
    print('wing 1 texts ok: %d keys in %d languages' % (sum(EXPECTED_KEYS.values()), EXPECTED_LANGUAGES))
    return 0


if __name__ == '__main__':
    sys.exit(main())
