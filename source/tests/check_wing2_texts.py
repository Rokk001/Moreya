#!/usr/bin/env python3
"""Static check of the texts of wing 2 (wing 2 campaign plan I3, F3, B2, G3); compiles nothing, starts no game.

The wing 2 texts are 106 keys of the language packages of the content: 27 in texts/campaign.txt (title, story text and
end text of the three story levels and the bonus level, and the band, both leaders, the origin and the leader pair of
the three story levels), 64 in texts/levels-wing2.txt (the 19 hints, the [Info]
Description of the four level files, the 23 goals and the 18 band messages), 3 in texts/research.txt (name, which is
also the tooltip title, and description of the research "Portal", SkillType roomPortal, and the name of its effect line
"places per portal"), 3 in texts/modes.txt (title, portal line and sum of the portal page of the room manager) and 9 in
texts/creatures.txt (the boss, the mother-in-law, and name
and one-line description of her four abilities; they are no creature skills of config/creatureSkills.cfg, whose area
"skill." check_localization_tables_items.py keeps to the tables). The key list of the content repository
(checks/wing2_texts.json, explained in docs/WING2-TEXT-KEYS.md) is the list the wing 2 package, its level files and
the game code use. Checked:
  - the key list is exactly the fixed list built from the constants below (106 keys: 27 + 64 + 3 + 3 + 9);
  - every key has a text in the named file of every language of the game (game_languages.LANGUAGES, 16 languages), no
    key is given twice in a language, no text is empty or has a line break, and every text has exactly the
    placeholders of PLACEHOLDERS (none for every other key);
  - the German texts of campaign.txt and levels-wing2.txt (without the level descriptions) are the master texts: the
    approved story texts, end texts and hints of the wing 2 design and the texts written from it; their sha256 is the
    fixed value GERMAN_DIGEST;
  - every other language has its own version: no text of another language equals the German text, and no text of a
    third language equals the English text (except the name of the research "Portal", a word that several languages
    share);
  - wings 1 and 2 bring bands, never raids: no German or English text of these keys names a raid.

Calls (from the repository root):
  python -I source/tests/check_wing2_texts.py

Exit 0 and "wing 2 texts ok" when every item holds. Without the content packages the check names the language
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
#: Level parts of the keys of the four wing 2 levels, in campaign order (L1, L2, L3, bonus)
LEVELS = ('foolsgoldshaft', 'plasteredpoets', 'circusflatbroke', 'buriedgallery')
#: Package.cfg fields of each level: title, story and end text for all; band, the leader of the second group or troupe
#: (GuildLeader), the leader of the first (GuildFirstLeader), origin and the pair of both leaders (Warden) for the story
#: levels
STORY_FIELDS = ('title', 'briefing', 'debriefing', 'guild', 'guildleader', 'guildfirstleader', 'guildorigin', 'warden')
CAMPAIGN_FIELDS = {
    'foolsgoldshaft': STORY_FIELDS,
    'plasteredpoets': STORY_FIELDS,
    'circusflatbroke': STORY_FIELDS,
    'buriedgallery': ('title', 'briefing', 'debriefing'),
}
#: Hints per level (19 in all; the bonus level has none)
HINTS = {'foolsgoldshaft': 7, 'plasteredpoets': 6, 'circusflatbroke': 6}
#: Goals per level (23 in all): the name part of the keys level.<level>.objective.<level>-<name>, main goals first
GOALS = {
    'foolsgoldshaft': ('main-rooms', 'main-trap', 'main-raid', 'extra-chests', 'extra-gold', 'extra-evileye'),
    'plasteredpoets': ('main-lab', 'main-strength', 'main-trap', 'main-raid', 'extra-shard', 'extra-chests',
                       'extra-gold'),
    'circusflatbroke': ('main-rooms', 'main-trap', 'main-raid', 'extra-stone', 'extra-chests', 'extra-gold'),
    'buriedgallery': ('main-chests', 'extra-gnomes', 'extra-gold', 'extra-time'),
}
#: Band messages per story level (18 in all): one minute left, the first group or troupe comes, the second comes, the
#: first leader flees, the second leader flees, the band is defeated
BAND_MESSAGES = {'foolsgoldshaft': 6, 'plasteredpoets': 6, 'circusflatbroke': 6}
#: The research "Portal" (texts/research.txt): the keys the code reads for SkillType roomPortal (name, also the tooltip
#: title of its plain research entry, and description) and the name of its effect line ResearchEffect PortalPlaces
RESEARCH_KEYS = ('research.roomportal.name', 'research.roomportal.description', 'research.effect.portalplaces')
#: The portal page of the room manager (texts/modes.txt, GameMode::refreshPortalPage)
ROOM_MANAGER_KEYS = ('mode.game.room_manager.portal.title', 'mode.game.room_manager.portal.line',
                     'mode.game.room_manager.portal.sum')
#: Placeholders of the keys that have some; every other key has none
PLACEHOLDERS = {'mode.game.room_manager.portal.line': ['free', 'number', 'places', 'used'],
                'mode.game.room_manager.portal.sum': ['free', 'places', 'used']}
#: The boss of wing 2 (texts/creatures.txt)
BOSS_KEYS = ('creature.motherinlaw.name',)
#: Her four abilities (texts/creatures.txt, creature.motherinlaw.ability.<ability>.name and .description)
ABILITIES = ('remedy', 'glare', 'dragon', 'monologue')
#: Keys per language file, counted once for this branch (106 in all; 103 before the research keys followed the code,
#: SkillType roomPortal, and the effect line and the portal page of the room manager came)
EXPECTED_KEYS = {'campaign.txt': 27, 'levels-wing2.txt': 64, 'research.txt': 3, 'modes.txt': 3, 'creatures.txt': 9}
#: Language files of the master texts, which the German digest covers
DESIGN_FILES = ('campaign.txt', 'levels-wing2.txt')
#: Kind of the keys of DESIGN_FILES that are no master texts (the level descriptions), left out of the German digest
NOT_DESIGN_KIND = '.description'
#: Keys whose text may be the same in several languages (the research name "Portal")
SAME_TEXT_ALLOWED = ('research.roomportal.name',)
#: Words that name a raid, per language; wings 1 and 2 bring bands, gangs and troupes, never raids
RAID_WORDS = {'de': re.compile(r'Überfall|Raid', re.I), 'en': re.compile(r'\braids?\b', re.I)}
#: sha256 of the German texts of DESIGN_FILES (without NOT_DESIGN_KIND) as "<key>=<text>" lines sorted by key, each
#: closed by a line feed (counted once on feature/wing2-campaign-texts of the content repository: the approved start
#: and end texts of L1 to L3 and the approved hints of the wing 2 design, the bonus texts, titles, names, goals and band
#: messages written from it; counted again with the L2 hints that use the in-game name „Echsenmensch“ and the Ziv
#: plural of wing 1, Mario 2026-12-11; counted again on feature/wing2-campaign-levels with the shorter origins of the
#: poets and the circus, which fit the guild panel of the campaign map; counted again on feature/wing3-texts with the
#: titles of L2 and L3 renamed to the places Der Schlackeschacht and Die Blutader, Mario 2026-12-14)
GERMAN_DIGEST = '7dea2b6fa3a74e8adf29bb21d9c5e6aa2571ad7607cf3169826f5b39a5ba1d9f'
#: The key list of the content repository
KEY_LIST = 'checks/wing2_texts.json'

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
        levels += ['level.%s.message.%02d' % (level, number) for number in range(1, BAND_MESSAGES.get(level, 0) + 1)]
    boss = list(BOSS_KEYS)
    for ability in ABILITIES:
        boss += ['creature.motherinlaw.ability.%s.name' % ability, 'creature.motherinlaw.ability.%s.description' % ability]
    return {'campaign.txt': campaign, 'levels-wing2.txt': levels, 'research.txt': list(RESEARCH_KEYS),
            'modes.txt': list(ROOM_MANAGER_KEYS), 'creatures.txt': boss}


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
    """Every key in every language, not empty, without line break, with exactly its fixed placeholders, its own
    version per language, no raid in German or English."""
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
            if code in RAID_WORDS and RAID_WORDS[code].search(text):
                errors.append('%s text names a raid: %s' % (code, key))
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
        errors.append('the German texts differ from the master texts (sha256 %s)' % digest.hexdigest())


def main():
    """Runs the check and prints the result."""
    expected = fixed_keys()
    counts = {name: len(keys) for name, keys in expected.items()}
    if counts != EXPECTED_KEYS:
        errors.append('the fixed key list has %s keys, expected %s' % (counts, EXPECTED_KEYS))
    if not content_packages.has_content(repo):
        content_packages.unchecked('check_wing2_texts', ['language packages and %s of the content' % KEY_LIST])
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
    print('wing 2 texts ok: %d keys in %d languages' % (sum(EXPECTED_KEYS.values()), EXPECTED_LANGUAGES))
    return 0


if __name__ == '__main__':
    sys.exit(main())
