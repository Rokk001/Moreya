"""Own creature sounds: the sound categories of every creature class, their config keys, call sites and files.

What is checked
  code      the drop sound key SoundFamilyDrop is read (the former misspelt key is gone); CreatureVoice has the sixteen
            categories in a fixed order with their config names; every category except Sleep has its call site
            (fireCreatureVoice) at its event; pickup, drop, attack, death, slap and drink play the own sound of the class
            together with the shared sound (owner decision E19, fireCreatureSound); the snore loop runs on the client
            while the sleep clip is shown; the innkeeper greets new guests and laughs when a game ends
  config    with the content: every one of the 38 classes of the joined config/creatures.cfg names one family
            "<class>/<category>" for each of its categories: the 16 for the 36 roster classes, only the seven that can
            play for them for the bosses MotherInLaw (wing 2) and Testator (wing 3), and no key of the other nine for
            them
  files     with the content: every family has its fixed number of own recordings (part 3 of the audio list:
            32 per roster class, 15 for each boss, 1182 in all) and the innkeeper families 2 each, all mono 44100 Hz
            Vorbis
  credits   with the content: every file has a CREDITS row of the content repository marked
            "AI-generated with ElevenLabs" and "All rights reserved"

Call (from the repository root): python source/tests/check_creature_voice_sounds.py
No compiler and no game are needed. Without the content the config, file and credits parts are named as not checked.
"""
from pathlib import Path
import re
import struct
import sys
import time

START = time.monotonic()
root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'scripts'))
import campaign_packages  # noqa: E402
import content_packages  # noqa: E402

# The categories in the order of enum CreatureVoice and their fixed number of files per class (audio list part 3)
CATEGORIES = (('BattleCry', 2), ('AttackGrunt', 3), ('Pain', 3), ('Death', 2), ('Slapped', 3), ('PickedUp', 2),
              ('Dropped', 2), ('Happy', 2), ('Angry', 2), ('Laugh', 2), ('Idle', 2), ('Sleep', 1), ('Eat', 2),
              ('Drink', 1), ('LevelUp', 1), ('Flee', 2))
# The classes of the creature table (fixed, counted once on this branch: the 36 of the roster and the bosses of wing 2,
# MotherInLaw, and of wing 3, Testator; counted on feature/wing3-code)
CLASSES = ('Adventurer', 'Banshee', 'Butcher', 'CaveHornet', 'CrystalGolem', 'Cultist', 'Cyclops', 'DarkElf',
           'Defender', 'Dragon', 'DwarfWarrior', 'DwarfWorker', 'Elf', 'Ghoul', 'Gnoll', 'Gnome', 'Goblin', 'Hunter', 'Knight',
           'Lich', 'LizardMan', 'Minotaur', 'Monk', 'MotherInLaw', 'Orc', 'Paladin', 'PitDemon', 'Priestess', 'RunelordDwarf',
           'ShadowLord', 'Skeleton', 'Testator', 'Troll', 'Vampire', 'Werewolf', 'Witch', 'Wizard', 'Ziv')
FILES_PER_CLASS = 32
# Each boss gets only the categories that can play for it (boss voice plans R1): no pickup, drop, mood, needs, level,
# flight or slap; counted once on this branch (feature/testator-voice: 36 x 32 + 2 x 15 = 1182)
BOSS_CATEGORIES = {'MotherInLaw': ('BattleCry', 'AttackGrunt', 'Pain', 'Death', 'Laugh', 'Idle', 'Drink'),
                   'Testator': ('BattleCry', 'AttackGrunt', 'Pain', 'Death', 'Laugh', 'Idle', 'Drink')}
# Own files of each boss
BOSS_FILES = 15
CLASS_FILES = 1182
# The innkeeper families of the tavern and their fixed number of files
INNKEEPER_FAMILIES = (('Rooms/Tavern/InnkeeperGreeting', 2), ('Rooms/Tavern/InnkeeperLaugh', 2))
# The call sites of the categories with their own event: (file, text that must be in it)
CALL_SITES = (
    ('source/entities/Creature.cpp', 'fireCreatureVoice(CreatureVoice::BattleCry);'),
    ('source/entities/Creature.cpp', 'fireCreatureVoice(CreatureVoice::Pain);'),
    ('source/entities/Creature.cpp', 'creatureAttacking->fireCreatureVoice(CreatureVoice::Laugh);'),
    ('source/entities/Creature.cpp', 'fireCreatureVoice(CreatureVoice::Happy);'),
    ('source/entities/Creature.cpp', 'fireCreatureVoice(CreatureVoice::Angry);'),
    ('source/entities/Creature.cpp', 'fireCreatureVoice(CreatureVoice::Idle);'),
    ('source/entities/Creature.cpp', 'fireCreatureVoice(CreatureVoice::LevelUp);'),
    ('source/entities/Creature.cpp', 'fireCreatureVoice(CreatureVoice::Flee);'),
    ('source/entities/Creature.cpp', 'fireCreatureSound(CreatureSound::Drink);'),
    ('source/entities/CreaturePotions.cpp', 'fireCreatureVoice(CreatureVoice::Drink);'),
    ('source/creatureaction/CreatureActionEatChicken.cpp', 'creature.fireCreatureVoice(CreatureVoice::Eat);'),
)
# The shared sounds and the own category that plays with each of them in fireCreatureSound
SHARED_WITH_VOICE = (('Pickup', 'PickedUp'), ('Drop', 'Dropped'), ('Attack', 'AttackGrunt'), ('Die', 'Death'),
                     ('Slap', 'Slapped'), ('Drink', 'Drink'))

problems = []


def read(relative):
    """The text of a file of the public tree."""
    return (root / relative).read_text(encoding='utf-8')


def body(text, head):
    """The body of the C++ function that starts with head, up to the first closing brace at the start of a line."""
    start = text.index(head)
    return text[start:text.index('\n}\n', start) + 3]


def vorbis_format(path):
    """(channels, sample rate) of an Ogg Vorbis file."""
    # The identification header lies in the first page of the file
    with open(path, 'rb') as handle:
        data = handle.read(4096)
    if data[:4] != b'OggS' or b'\x01vorbis' not in data:
        return None
    at = data.index(b'\x01vorbis')
    return data[at + 11], struct.unpack('<I', data[at + 12:at + 16])[0]


# 1. Code
definition_cpp = read('source/entities/CreatureDefinition.cpp')
definition_h = read('source/entities/CreatureDefinition.h')
creature_cpp = read('source/entities/Creature.cpp')
if 'nextParam == "SoundFamilyDrop"' not in definition_cpp or 'moundFamilyDrop' in definition_cpp:
    problems.append('the drop sound key SoundFamilyDrop is not read (part 6 item 1)')
enum = definition_h[definition_h.index('enum class CreatureVoice'):]
enum = enum[:enum.index('};')]
names = re.findall(r'^\s*(\w+),', enum, re.M)
if names != [name for name, _ in CATEGORIES] + ['nbVoices'] and names != [name for name, _ in CATEGORIES]:
    problems.append('enum CreatureVoice does not list the sixteen categories in order: %s' % names)
converter = body(definition_cpp, 'std::string CreatureDefinition::creatureVoiceToString(')
for name, _ in CATEGORIES:
    if 'case CreatureVoice::%s: return "%s";' % (name, name) not in converter:
        problems.append('creatureVoiceToString misses the config name of ' + name)
if 'VOICE_KEY_PREFIX = "SoundFamily"' not in definition_cpp:
    problems.append('the config keys of the categories are not "SoundFamily<category>"')
for relative, text in CALL_SITES:
    if text not in read(relative):
        problems.append('%s misses the call %s' % (relative, text))
shared = body(creature_cpp, 'void Creature::fireCreatureSound(CreatureSound sound)')
for sound, voice in SHARED_WITH_VOICE:
    case = shared[shared.index('case CreatureSound::%s:' % sound):]
    case = case[:case.index('break;')]
    if 'voice = CreatureVoice::%s;' % voice not in case:
        problems.append('fireCreatureSound(%s) does not play the own %s sound with the shared sound' % (sound, voice))
if 'fireCreatureVoice(voice);' not in shared:
    problems.append('fireCreatureSound does not play the own sound of the class')
update = body(creature_cpp, 'void Creature::update(Ogre::Real timeSinceLastFrame)')
if 'updateSleepSound();' not in update:
    problems.append('the client update does not run the snore loop')
sleep = body(creature_cpp, 'void Creature::updateSleepSound()')
if 'EntityAnimation::sleep_anim' not in sleep or 'startSpatialLoop' not in sleep:
    problems.append('the snore loop does not follow the sleep clip')
tavern_cpp = read('source/rooms/RoomTavern.cpp')
for family, _ in INNKEEPER_FAMILIES:
    if '"%s"' % family not in tavern_cpp:
        problems.append('RoomTavern.cpp does not name ' + family)
if 'greetGuest();' not in body(tavern_cpp, 'bool RoomTavern::addCreatureUsingRoom(Creature* creature)'):
    problems.append('a guest that comes in is not greeted')
if 'playSoundAt(mCounterTile, SOUND_INNKEEPER_LAUGH);' not in body(tavern_cpp, 'void RoomTavern::concludeGame('):
    problems.append('the innkeeper does not laugh when a game ends')
print('ODP_TEST_PHASE {"name": "code", "seconds": %.3f}' % (time.monotonic() - START))

# 2. to 4. Config, files and credits (only with the content)
if not content_packages.has_content(root):
    content_packages.unchecked('check_creature_voice_sounds', ['the class rows of config/creatures.cfg',
                                                                'the own creature and innkeeper sounds', 'their CREDITS rows'])
else:
    phase = time.monotonic()
    table = content_packages.read_text(root, 'config/creatures.cfg')
    classes = {}
    for block in re.findall(r'\[Creature\](.*?)\[/Creature\]', table, re.S):
        fields = {}
        for line in block.splitlines():
            words = line.split()
            if len(words) >= 2 and not words[0].startswith('#'):
                fields.setdefault(words[0], words[1])
        if 'Name' in fields:
            classes[fields['Name']] = fields
    if tuple(sorted(classes)) != CLASSES:
        problems.append('the classes of config/creatures.cfg are not the fixed 38: %s' % sorted(classes))
    expected = []
    boss_files = 0
    for name in CLASSES:
        fields = classes.get(name, {})
        own = BOSS_CATEGORIES.get(name, tuple(category for category, _ in CATEGORIES))
        for category, count in CATEGORIES:
            value = fields.get('SoundFamily' + category)
            if category not in own:
                if value is not None:
                    problems.append('%s: SoundFamily%s is %s, but the boss has no %s sound' % (name, category, value,
                                                                                                 category))
                continue
            if value != '%s/%s' % (name, category):
                problems.append('%s: SoundFamily%s is %s, not %s/%s' % (name, category, value, name, category))
            expected += ['sounds/Spatial/Creatures/%s/%s/%02d.ogg' % (name, category, number)
                         for number in range(1, count + 1)]
            if name in BOSS_CATEGORIES:
                boss_files += count
    if len(expected) != CLASS_FILES or sum(count for _, count in CATEGORIES) != FILES_PER_CLASS or \
            boss_files != BOSS_FILES * len(BOSS_CATEGORIES):
        problems.append('the class files are not %d (32 per roster class, %d for each boss): %d' % (
            CLASS_FILES, BOSS_FILES, len(expected)))
    for boss in sorted(BOSS_CATEGORIES):
        boss_dir = content_packages.data_glob(root, 'sounds/Spatial/Creatures/' + boss, '*/*.ogg')
        if len(boss_dir) != BOSS_FILES:
            problems.append('sounds/Spatial/Creatures/%s has %d files, not %d' % (boss, len(boss_dir), BOSS_FILES))
    expected += ['sounds/Spatial/%s/%02d.ogg' % (family, number) for family, count in INNKEEPER_FAMILIES
                 for number in range(1, count + 1)]
    for family in sorted(set(p[len("sounds/Spatial/"):p.rindex("/")] for p in expected)):
        found = content_packages.data_glob(root, 'sounds/Spatial/' + family, '*.ogg')
        wanted = [p for p in expected if p.startswith('sounds/Spatial/' + family + '/')]
        if len(found) != len(wanted):
            problems.append('sounds/Spatial/%s has %d files, not %d' % (family, len(found), len(wanted)))
    for relative in expected:
        path = content_packages.data_file(root, relative)
        if path is None:
            problems.append(relative + ' is missing')
            continue
        if vorbis_format(path) != (1, 44100):
            problems.append('%s is not mono 44100 Hz Vorbis: %s' % (relative, vorbis_format(path)))
    print('ODP_TEST_PHASE {"name": "files", "seconds": %.3f}' % (time.monotonic() - phase))
    phase = time.monotonic()
    repository = campaign_packages.content_repository(root)
    credits = (repository / 'CREDITS').read_text(encoding='utf-8') if repository is not None else ''
    rows = {}
    for line in credits.splitlines():
        words = line.split()
        if words:
            rows[words[0]] = line
    for relative in expected:
        line = rows.get(relative)
        if line is None:
            problems.append('CREDITS of the content repository has no row for ' + relative)
        elif 'AI-generated with ElevenLabs' not in line or 'All rights reserved' not in line:
            problems.append('the CREDITS row of %s needs the own recording marks' % relative)
    print('ODP_TEST_PHASE {"name": "credits", "seconds": %.3f}' % (time.monotonic() - phase))

if problems:
    for problem in problems:
        print('PROBLEM: ' + problem)
    sys.exit(1)
print('creature voice sounds ok')
