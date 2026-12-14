"""Dirt, cleaning and toilet values: every key of the [Dirt] block and of the room table has the value of the design,
the per-room dirt keys are the ones the formula of tools/balance/dirt_values.py gives, the per-type factors are right
and everything is documented in the header of its config file.

Calls (from the repository root):
  python source/tests/check_dirt_values.py            plain file checks, no compiler, no game

The data tables are read as the game reads them, with their own rows from the content packages
(scripts/content_packages.py); the dirt values are own rows, so without the content the check names them as not checked.
"""
from pathlib import Path
import re
import subprocess
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'scripts'))
import content_packages  # noqa: E402


# The text of a data table as the game reads it: with its own rows from the content packages.
def read(path):
    return content_packages.read_text(root, path)


# Returns the key -> value words of the first block [tag]...[/tag] of a text (comments skipped).
def block_values(text, tag):
    match = re.search(r'^\[' + tag + r'\]\s*$(.*?)^\[/' + tag + r'\]', text, re.M | re.S)
    assert match is not None, 'block [' + tag + '] missing'
    values = {}
    for line in match.group(1).splitlines():
        words = line.split()
        if len(words) >= 2 and not words[0].startswith('#'):
            values.setdefault(words[0], words[1])
    return values


# Asserts that a comment line "# <key> " (header documentation) exists in the text.
def assert_documented(text, key, where):
    assert re.search(r'^#\s*' + re.escape(key) + r'\s', text, re.M), key + ' is not documented in the header of ' + where


if not content_packages.has_content(root):
    content_packages.unchecked('check_dirt_values', ['config/global.cfg [Dirt]', 'config/rooms.cfg dirt and toilet values',
                                                     'config/creatures.cfg dirt factors', 'config/skills.cfg roomToilet',
                                                     'tools/balance/dirt_values.py --check'])
    print('dirt values ok')
    sys.exit(0)

global_cfg = read('config/global.cfg')
rooms_cfg = read('config/rooms.cfg')
creatures_cfg = read('config/creatures.cfg')

# 1. The tool recomputes the table from the config keys and holds the file to it
result = subprocess.run([sys.executable, str(root / 'tools' / 'balance' / 'dirt_values.py'), '--check'],
                        capture_output=True, text=True, cwd=str(root))
assert result.returncode == 0, 'dirt_values.py --check failed:\n' + result.stdout + result.stderr

# 2. Every key of the [Dirt] block with the value of the design
DIRT = {
    'DirtVisibleFrom': '10', 'DirtStage2At': '33.3333', 'DirtStage3At': '66.6667', 'DirtMoodFallPerTurnStage2': '-0.0298',
    'DirtMoodFallPerTurnStage3': '-0.0595', 'DirtPileMoodFallPerTurn': '-0.0298', 'DirtCleanedMoodStage2': '25',
    'DirtCleanedMoodStage3': '50', 'DirtPileRadius': '2', 'DirtOutputStage2': '0.75', 'DirtOutputStage3': '0.5',
    'UrgeSeek': '80', 'UrgeOnTheWay': '75', 'UrgeRelieve': '100', 'UrgePerChicken': '20', 'UrgePerDrink': '15',
    # INGAME-QS-10 K25: a seat use lasts a random 10 to 30 s; UrgePerChicken is the value of the toilet plan again
    'ToiletUseTurns': '4', 'ToiletUseSecondsMin': '10', 'ToiletUseSecondsMax': '30', 'ToiletWaitRadius': '1',
    'ToiletReserveFactor': '3',
    'CleanTileFromStage': '1', 'CleanRateFactor': '1',
    'CleaningMaxTurnsPerTile': '20',
    'CombatDirtPerHit': '1.7723', 'TrailDirtPerTile': '0.1611',
    'CreatureDirtPerFightWon': '5', 'CreatureDirtPerKo': '25', 'CreatureDirtDecayPerTurn': '0.1',
    'BloodDryTurns': '168', 'DirtNoticeSeconds': '60', 'FilthyPostSeconds': '600',
    'DirtSyncTurns': '2', 'DirtResyncTurns': '60',
    'TortureDirtConvertStage2': '0.9', 'TortureDirtConvertStage3': '0.8',
}
dirt = block_values(global_cfg, 'Dirt')
for key, value in DIRT.items():
    assert dirt.get(key) == value, '[Dirt] ' + key + ' is ' + str(dirt.get(key)) + ', expected ' + value
extra = set(dirt) - set(DIRT)
assert not extra, '[Dirt] keys without a design value: ' + ', '.join(sorted(extra))
assert 'CleaningWorkerSharePercent' not in dirt
for old in ('DirtMoodStage2', 'DirtMoodStage3', 'DirtPileMood'):
    assert old not in dirt, 'the old fixed dirt mood ' + old + ' is replaced by the fall per turn keys'
assert 'CreatureDirtPerFight' not in dirt, 'the old key CreatureDirtPerFight must not come back'
# The stage thresholds split 0-100 into three equal parts and the block documents each key
assert float(dirt['DirtStage2At']) < float(dirt['DirtStage3At']) < 100.0
for key in DIRT:
    assert_documented(global_cfg, key, 'global.cfg')

# 3. The computed existing room table, the fixed infirmary treatment value and the toilet room keys
ROOM_KEYS = {
    'WorkshopDirtPerWork': '1.7723', 'ArenaDirtPerHit': '1.7723',
    'ToiletDirtPerUse': '0.5800',
    'HatcheryDirtPerHenTurn': '0.0323', 'HatcheryDirtPerMeal': '8.0769', 'TrainHallDirtPerHit': '0.8862',
    'CasinoDirtPerWork': '0.8862', 'DormitoryDirtPerSleepTurn': '0.1611',
    'GuardRoomDirtPerDuty': '1.3695',
    'LibraryDirtPerWork': '0.4430', 'TempleDirtPerPrayerTurn': '0.0806',
    'PrisonDirtPerPrisonerTurn': '0.1615',
    'TortureDirtPerSession': '1.6112',
    'InfirmaryDirtPerTreatment': '17.4',
    'TavernDirtPerDrink': '0.29', 'SpaDirtPerBath': '4.9257',
}
# Medium production 0.8077 divided by occupancy 0.557 and 7/84 treatments per turn (0.0833), rounded to one decimal.
assert round(0.8077 / (0.557 * 0.0833), 1) == float(ROOM_KEYS['InfirmaryDirtPerTreatment'])
room_values = block_values(rooms_cfg, 'Rooms')
for key, value in ROOM_KEYS.items():
    assert room_values.get(key) == value, 'rooms.cfg ' + key + ' is ' + str(room_values.get(key)) + ', expected ' + value
    assert_documented(rooms_cfg, key, 'rooms.cfg')
# Only the rooms of the table make dirt: no other DirtPer key (crypt, treasury, portals, heart, bridges have none)
other = sorted(k for k in room_values if 'DirtPer' in k and k not in ROOM_KEYS)
assert not other, 'rooms.cfg has dirt keys outside the table: ' + ', '.join(other)
assert room_values['ToiletCostPerTile'] == room_values['DormitoryCostPerTile'] == '92', 'ToiletCostPerTile must equal DormitoryCostPerTile'
assert room_values['ToiletHP'] == '50'
assert_documented(rooms_cfg, 'ToiletCostPerTile', 'rooms.cfg')
# CombatDirtPerHit is the arena value, TrailDirtPerTile the dormitory value
assert dirt['CombatDirtPerHit'] == room_values['ArenaDirtPerHit']
assert dirt['TrailDirtPerTile'] == room_values['DormitoryDirtPerSleepTurn']

# 4. Per type: UrgeGrowth/Turn = HungerGrowth/Turn (INGAME-QS-10 K25 restores the rule of the toilet plan), Cleanliness
#    and DirtFactor of the table
FACTORS = {}
for names, cleanliness, dirt_factor in [
        # Roster change (CREATURE-ROSTER W4a): every new type has the row of its predecessor (the Vampire of the Lich)
        ('Banshee Witch Ghoul CaveHornet Priestess', '0.25', '1.75'),
        # The boss of wing 2 (MotherInLaw) has the row of the Orc, whose base values she has; the boss of wing 3 (Testator)
        # the same
        ('Orc Troll Goblin PitDemon Butcher CrystalGolem Cyclops Werewolf Gnoll Minotaur LizardMan MotherInLaw Testator',
         '0.5', '1.5'),
        ('Skeleton Lich Vampire', '0.5', '0.25'),
        ('Ziv DwarfWorker Hunter DwarfWarrior RunelordDwarf Gnome Cultist Dragon Paladin ShadowLord', '1', '1'),
        ('Adventurer Monk Knight Wizard Defender', '1.5', '0.75'),
        ('Elf DarkElf', '2', '0.5')]:
    for name in names.split():
        FACTORS[name] = (cleanliness, dirt_factor)
assert len(FACTORS) == 38, len(FACTORS)
seen = set()
for block in re.findall(r'\[Creature\](.*?)\[/Creature\]', creatures_cfg, re.S):
    fields = {}
    for line in block.splitlines():
        words = line.split()
        if len(words) >= 2 and not words[0].startswith('#'):
            fields.setdefault(words[0], words[1])
    name = fields.get('Name')
    if name is None:
        continue
    assert name in FACTORS, 'creature type without a dirt row: ' + name
    seen.add(name)
    assert abs(float(fields.get('UrgeGrowth/Turn')) - float(fields['HungerGrowth/Turn'])) < 1e-9, \
        name + ': UrgeGrowth/Turn must equal HungerGrowth/Turn'
    assert (fields.get('Cleanliness'), fields.get('DirtFactor')) == FACTORS[name], \
        name + ': Cleanliness / DirtFactor ' + str((fields.get('Cleanliness'), fields.get('DirtFactor'))) + ' differ from the table'
assert seen == set(FACTORS), 'types missing in creatures.cfg: ' + ', '.join(sorted(set(FACTORS) - seen))
for key in ('UrgeGrowth/Turn', 'Cleanliness', 'DirtFactor'):
    assert_documented(creatures_cfg, key, 'creatures.cfg')

# 5. The skill cost of the toilet (tier II) is documented and set in skills.cfg
skills_cfg = read('config/skills.cfg')
assert re.search(r'^\s*roomToilet\s+250\s*$', skills_cfg, re.M), 'skills.cfg: roomToilet 250 missing'
assert_documented(skills_cfg, 'roomToilet', 'skills.cfg')

print('dirt values ok')
