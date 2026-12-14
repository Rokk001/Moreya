#!/usr/bin/env python3
"""Static check of the texts of wing 3 (wing 3 campaign plan B1, B2, E4, H1, H2, H3); compiles nothing, starts no game.

The wing 3 texts are 94 keys of the language packages of the content: 21 in texts/campaign.txt (title, story text, end
text, guild, leader and origin of the three story levels, and title, story text and end text of the bonus level), 64
in texts/levels-wing3.txt (the 27 hints, the [Info] Description of the four level files, the 21 goals and the 12 raid
messages) and 9 in texts/creatures.txt (the boss, der Erblasser, and name and one-line description of his four
abilities). The key list of the content repository (checks/wing3_texts.json, explained in docs/WING3-TEXT-KEYS.md) is
the list the wing 3 package, its level files and the game code use. Checked:
  - the key list is exactly the fixed list built from the constants below (94 keys: 21 + 64 + 9);
  - every key has a text in the named file of every language of the game (game_languages.LANGUAGES, 16 languages), no
    key is given twice in a language, no text is empty or has a line break or a placeholder;
  - the German texts of campaign.txt and levels-wing3.txt (without the level descriptions) are the master texts; their
    sha256 is the fixed value GERMAN_DIGEST;
  - every other language has its own version: no text of another language equals the German text, and no text of a
    third language equals the English text;
  - every goal fits the goal list: at most GOAL_LENGTH characters in every language;
  - the renamed wing 2 titles (plan B2): the titles of W2 L2 and L3 are the fixed place names of B2_TITLES in every
    language, and no language shows its band name as the title any more.

Calls (from the repository root):
  python -I source/tests/check_wing3_texts.py

Exit 0 and "wing 3 texts ok" when every item holds. Without the content packages the check names the language
packages as not checked.
"""
import hashlib
import json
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
#: Level parts of the keys of the four wing 3 levels, in campaign order (L1, L2, L3, bonus)
LEVELS = ('ossuary', 'wailingchamber', 'cryptoftears', 'sealedcrypt')
#: Package.cfg fields of each level: title, story and end text for all; guild, its leader and its origin for the story
#: levels (one leader per guild, as wing 1: the Warden key of Package.cfg names the guildleader key)
STORY_FIELDS = ('title', 'briefing', 'debriefing', 'guild', 'guildleader', 'guildorigin')
CAMPAIGN_FIELDS = {
    'ossuary': STORY_FIELDS,
    'wailingchamber': STORY_FIELDS,
    'cryptoftears': STORY_FIELDS,
    'sealedcrypt': ('title', 'briefing', 'debriefing'),
}
#: Hints per level (27 in all; the bonus level has none): one per new room, creature, research, the portal guards and
#: the chest (L1), the ectoplasm theft (L2), the boss and his takeover, the shard and the stone (L3)
HINTS = {'ossuary': 11, 'wailingchamber': 7, 'cryptoftears': 9}
#: Goals per level (21 in all): the name part of the keys level.<level>.objective.<level>-<name>, main goals first
GOALS = {
    'ossuary': ('main-rooms', 'main-skeleton', 'main-raid', 'extra-chests', 'extra-gold', 'extra-research'),
    'wailingchamber': ('main-ghostroom', 'main-raid', 'extra-ectoplasm', 'extra-chests', 'extra-gold'),
    'cryptoftears': ('main-torture', 'main-raid', 'extra-shard', 'extra-stone', 'extra-chests', 'extra-gold'),
    'sealedcrypt': ('main-chests', 'extra-guards', 'extra-gold', 'extra-time'),
}
#: Raid messages per story level (12 in all): one minute left, the guild comes, the leader flees, the guild is defeated
RAID_MESSAGES = {'ossuary': 4, 'wailingchamber': 4, 'cryptoftears': 4}
#: The boss of wing 3 (texts/creatures.txt)
BOSS_KEYS = ('creature.testator.name',)
#: His four abilities (texts/creatures.txt, creature.testator.ability.<ability>.name and .description): Enterbt!,
#: Letzter Wille, Tote Hand, Erbstreit
ABILITIES = ('disinherit', 'lastwill', 'deadhand', 'feud')
#: Keys per language file, counted once on feature/wing3-texts (94 in all)
EXPECTED_KEYS = {'campaign.txt': 21, 'levels-wing3.txt': 64, 'creatures.txt': 9}
#: Language files of the master texts, which the German digest covers
DESIGN_FILES = ('campaign.txt', 'levels-wing3.txt')
#: Kind of the keys of DESIGN_FILES that are no master texts (the level descriptions), left out of the German digest
NOT_DESIGN_KIND = '.description'
#: Longest goal text in characters, so that every goal fits the goal list
GOAL_LENGTH = 60
#: sha256 of the German texts of DESIGN_FILES (without NOT_DESIGN_KIND) as "<key>=<text>" lines sorted by key, each
#: closed by a line feed (counted once on feature/wing3-texts of the content repository: the start and end texts, titles,
#: names, goals, hints and raid messages written from the wing 3 design)
GERMAN_DIGEST = 'dc2fd32a52d6b4b4f2ffbaaa0c2259fd8250653a6b9aa41211e630d17e19c3ac'
#: The key list of the content repository
KEY_LIST = 'checks/wing3_texts.json'
#: Plan B2: the wing 2 titles of L2 and L3 are places of the Blood Mines, no longer band names (Mario, 2026-12-14).
#: language -> (title of W2 L2, title of W2 L3), counted once on feature/wing3-texts
B2_KEYS = ('campaign.plasteredpoets.title', 'campaign.circusflatbroke.title')
B2_BANDS = ('campaign.plasteredpoets.guild', 'campaign.circusflatbroke.guild')
B2_TITLES = {
    'de': ('Der Schlackeschacht', 'Die Blutader'),
    'en': ('The Slag Shaft', 'The Blood Vein'),
    'cs': ('Strusková šachta', 'Krvavá žíla'),
    'es': ('El Pozo de la Escoria', 'La Veta de Sangre'),
    'fr': ('Le Puits aux scories', 'La Veine de sang'),
    'hr': ('Okno troske', 'Krvava žila'),
    'it': ('Il Pozzo delle Scorie', 'La Vena di Sangue'),
    'ja': ('鉱滓の縦坑', '血の鉱脈'),
    'ko': ('광재 갱도', '피의 광맥'),
    'pl': ('Żużlowy Szyb', 'Krwawa Żyła'),
    'pt-BR': ('O Poço da Escória', 'O Veio de Sangue'),
    'ru': ('Шлаковая шахта', 'Кровавая жила'),
    'tr': ('Cüruf Kuyusu', 'Kan Damarı'),
    'uk': ('Шлакова шахта', 'Кривава жила'),
    'zh-Hans': ('矿渣竖井', '血之矿脉'),
    'zh-Hant': ('爐渣豎井', '血之礦脈'),
}

errors = []


def fixed_keys():
    """The fixed key list per language file, built from the constants of this check."""
    campaign = ['campaign.%s.%s' % (level, field) for level in LEVELS for field in CAMPAIGN_FIELDS[level]]
    levels = []
    for level in LEVELS:
        levels += ['level.%s.hint.%02d' % (level, number) for number in range(1, HINTS.get(level, 0) + 1)]
    levels += ['level.%s.description' % level for level in LEVELS]
    for level in LEVELS:
        levels += ['level.%s.objective.%s-%s' % (level, level, name) for name in GOALS.get(level, ())]
    for level in LEVELS:
        levels += ['level.%s.message.%02d' % (level, number) for number in range(1, RAID_MESSAGES.get(level, 0) + 1)]
    boss = list(BOSS_KEYS)
    for ability in ABILITIES:
        boss += ['creature.testator.ability.%s.name' % ability, 'creature.testator.ability.%s.description' % ability]
    return {'campaign.txt': campaign, 'levels-wing3.txt': levels, 'creatures.txt': boss}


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


def campaign_texts(folder, code):
    """The texts of texts/campaign.txt of the language <code>: {key: text}."""
    path = Path(folder) / game_languages.package_name(code) / 'texts' / 'campaign.txt'
    if not path.is_file():
        errors.append('%s: texts/campaign.txt is missing' % code)
        return {}
    return parse_texts(path, {})


def check_languages(folder, wanted):
    """Every key in every language, not empty, without line break or placeholder, its own version per language,
    goals that fit the goal list."""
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
            if '{' in text or '}' in text:
                errors.append('%s text has a placeholder: %s' % (code, key))
            if '.objective.' in key and len(text) > GOAL_LENGTH:
                errors.append('%s goal is longer than %d characters: %s' % (code, GOAL_LENGTH, key))
    german = all_texts.get('de', {})
    english = all_texts.get('en', {})
    for code, texts in sorted(all_texts.items()):
        for key, text in sorted(texts.items()):
            if code != 'de' and german.get(key) == text:
                errors.append('%s text equals the German text: %s' % (code, key))
            if code not in ('de', 'en') and english.get(key) == text:
                errors.append('%s text equals the English text: %s' % (code, key))
    design = sorted(key for key in german if wanted[key] in DESIGN_FILES and not key.endswith(NOT_DESIGN_KIND))
    digest = hashlib.sha256(''.join('%s=%s\n' % (key, german[key]) for key in design).encode('utf-8'))
    if digest.hexdigest() != GERMAN_DIGEST:
        errors.append('the German texts differ from the master texts (sha256 %s)' % digest.hexdigest())


def check_wing2_titles(folder):
    """Plan B2: the titles of W2 L2 and L3 are the fixed place names in every language and no longer the band name."""
    codes = game_languages.codes()
    if sorted(B2_TITLES) != sorted(codes):
        errors.append('B2_TITLES holds the languages %s, the game has %s' % (sorted(B2_TITLES), sorted(codes)))
    for code in codes:
        texts = campaign_texts(folder, code)
        for key, band_key, title in zip(B2_KEYS, B2_BANDS, B2_TITLES.get(code, ('', ''))):
            if texts.get(key) != title:
                errors.append('%s: %s is %r, expected %r' % (code, key, texts.get(key), title))
            if texts.get(key) and texts.get(key) == texts.get(band_key):
                errors.append('%s: %s still shows the band name' % (code, key))


def main():
    """Runs the check and prints the result."""
    expected = fixed_keys()
    counts = {name: len(keys) for name, keys in expected.items()}
    if counts != EXPECTED_KEYS:
        errors.append('the fixed key list has %s keys, expected %s' % (counts, EXPECTED_KEYS))
    if not content_packages.has_content(repo):
        content_packages.unchecked('check_wing3_texts', ['language packages and %s of the content' % KEY_LIST])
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
        check_wing2_titles(folder)
    print('ODP_TEST_PHASE {"name":"total","seconds":%.3f}' % (time.monotonic() - START))
    for error in errors:
        print('FAIL ' + error)
    if errors:
        return 1
    print('wing 3 texts ok: %d keys in %d languages, wing 2 titles L2 and L3 renamed in %d languages'
          % (sum(EXPECTED_KEYS.values()), EXPECTED_LANGUAGES, len(B2_TITLES)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
