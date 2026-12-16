"""Weapon cooldown: every weapon in equipments.cfg names the melee cooldown, the cooldown values are the decided ones,
building damage keeps the base columns, and the level formula is in place.

Static source check (no compiler, no game): the config field, its loader/writer/packet, the choice of the
weapon value for melee (larger of two, definition value without a weapon), the level formula and the recovery clock.
Run with --table to print the per creature table (weapons, damage, cooldown before/after, level 30).
Models and config/creatureSkills.cfg are found in the public tree or in the content packages
(scripts/content_packages.py); without the content a moved one is named as not checked."""
from pathlib import Path
import re
import subprocess
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))
import campaign_packages  # noqa: E402
import content_packages  # noqa: E402
#: The mixed tables of config/ come with their own rows only with the content (scripts/content_packages.py); without
#: it the values of the weapons and creatures are not checked, the code is
WITH_CONTENT = content_packages.has_content(root)
# State the damage and cooldown values are compared with (integration state before the weapon cooldown work)
BASE_COMMIT = 'cdaa5856d'


def read(path):
    """The text of a file below the repository root; a mixed table of config/ comes joined with its own rows."""
    return content_packages.read_text(root, path)


def data(path):
    """The file of a game data path in the public tree or in a content package; None (named as not checked) when
    the content is not present, while a file missing although the content is present fails the check."""
    found = content_packages.data_file(root, path)
    if found is None and not content_packages.has_content(root):
        content_packages.unchecked('check_weapon_cooldown', [path])
        return None
    assert found is not None, path + ' is missing'
    return found


def read_base(path):
    return subprocess.check_output(['git', 'show', BASE_COMMIT + ':' + path], cwd=root).decode('utf-8')


def function_body(source, signature):
    start = source.index(signature)
    end = source.index('\n}\n', start)
    return source[start:end]


# The level files: below levels/ of the public tree and of the content packages, and the level and campaign files of
# the wing and room packages (the data tables a content package moved out of config/ or materials/ are no level files).
def level_files():
    files = list((root / 'levels').rglob('*')) + content_packages.data_glob(root, 'levels', '*', True)
    for path in campaign_packages.content_files(root, ('.level', '.cfg')):
        # A file below levels/ of a content package is in the list already
        if content_packages.relative_path(root, path).split('/')[0] not in DATA_TABLE_FOLDERS + ('levels',):
            files.append(path)
    return files


#: The folders of the game data whose files are no level files (they moved from the public tree into content packages)
DATA_TABLE_FOLDERS = ('config', 'materials', 'gui', 'models', 'particles', 'sounds')


# ---------------------------------------------------------------- config parsing

# Read equipment values and explicit classification fields.
def parse_equipments(text):
    """Returns name -> dict(mesh, damage=(phys, mag, ele), cooldown or None, parry=(base, per level, max) or None)."""
    # the header comment mentions the tags too, so only the part after the opening tag is parsed
    body = text[text.rindex('[EquipmentDefinitions]'):]
    result = {}
    for block in re.findall(r'\[Equipment\](.*?)\[/Equipment\]', body, re.S):
        name = re.search(r'^\s+Name\s+(\S+)', block, re.M).group(1)
        stats = dict(re.findall(r'^\s+(\w+)\s+(\S+)\s*$', block, re.M))
        cooldown = stats.get('CooldownNbTurns')
        result[name] = {
            'mesh': stats['MeshName'],
            'type': stats.get('WeaponType', stats['MeshName'].lower()),
            'damage': (float(stats['PhysicalDamage']), float(stats['MagicalDamage']), float(stats['ElementDamage'])),
            'cooldown': None if cooldown is None else int(cooldown),
            'parry': None if 'ParryBase' not in stats else
                     (float(stats['ParryBase']), float(stats['ParryPerLevel']), float(stats['ParryMax'])),
        }
    return result


def parse_creatures(text):
    """Return held weapons, the configured avoidance and the skill fields."""
    body = text[text.rindex('[CreatureDefinitions]'):]
    result = {}
    for block in re.findall(r'\[Creature\](.*?)\[/Creature\]', body, re.S):
        name = re.search(r'^\s+Name\s+(\S+)', block, re.M).group(1)
        weapons = [w for w in re.findall(r'^\s+WeaponSpawn[LR]\s+(\S+)', block, re.M) if w != 'none']
        skills = {}
        section = re.search(r'\[CreatureSkills\](.*?)\[/CreatureSkills\]', block, re.S)
        for line in section.group(1).splitlines() if section else []:
            line = line.strip()
            if line and not line.startswith('#'):
                fields = line.split()
                skills[fields[0]] = fields[1:]
        avoidance = re.search(r'^\s+Avoidance\s+(\S+)', block, re.M)
        result[name] = {'weapons': weapons, 'skills': skills,
                        'avoidance': avoidance.group(1) if avoidance else 'none'}
    return result


ANCHORS = [1.0, 1.25, 1.5, 1.75, 2.0, 2.25, 2.5, 3.0, 4.0, 6.0]


def power_multiplier(level):
    """Mirror of CreatureProgression::powerMultiplier."""
    position = (max(1, min(30, level)) - 1) * (len(ANCHORS) - 1) / 29.0
    index = int(position)
    if index == len(ANCHORS) - 1:
        return ANCHORS[-1]
    return ANCHORS[index] + (ANCHORS[index + 1] - ANCHORS[index]) * (position - index)


def stat(base, per_level, level):
    """Mirror of CreatureProgression::stat."""
    return max(base + (max(1, level) - 1) * per_level, base * power_multiplier(level))


# Mirror of CooldownReductionPerLevel in global.cfg (0 = the same cooldown at every level).
COOLDOWN_REDUCTION_PER_LEVEL = 0.0


def cooldown_at_level(base_turns, level):
    """Mirror of CreatureProgression::cooldownAtLevel."""
    if base_turns == 0:
        return 0.0
    return max(1.0, base_turns * (1.0 - COOLDOWN_REDUCTION_PER_LEVEL * (max(1, level) - 1)))


# Skills whose damage is built from the creature skill row and the carried weapons
DAMAGE_SKILLS = ('Melee', 'MissileLaunch', 'GuidedBolt', 'Grenade')


def damage_values(creature, skill):
    """Read the six retained building-damage columns before the appended creature range."""
    fields = creature['skills'][skill]
    # Their original offsets stay fixed when creature ranges are appended after the old columns.
    start = 3 if skill == 'Melee' else 8
    tail = fields[start:start + 6]
    return [float(v) for v in tail]


def per_damage_type(creature, equipments, skill, level):
    """Damage split by type (physical, magical, elemental) at a level: creature part plus the carried weapons."""
    values = damage_values(creature, skill)
    result = []
    for i in range(3):
        result.append(stat(values[2 * i] + values[2 * i + 1], values[2 * i + 1], level))
    for weapon in creature['weapons']:
        for i in range(3):
            result[i] += equipments[weapon]['damage'][i]
    return result


# Keep the larger skill and held-weapon cooldown for melee.
def cooldown_of(creature, equipments, skill):
    """Cooldown in turns at level 1 that the game uses for the skill (weapon value for melee)."""
    base = int(creature['skills'][skill][0])
    if skill == 'Melee':
        values = [equipments[w]['cooldown'] for w in creature['weapons'] if equipments[w]['cooldown']]
        if values:
            return max(base, *values)
    return base


if WITH_CONTENT:
    equipments = parse_equipments(read('config/equipments.cfg'))
    creatures = parse_creatures(read('config/creatures.cfg'))
else:
    equipments = {}
    creatures = {}
    content_packages.unchecked('check_weapon_cooldown', ['weapon cooldowns, parry values, creature cooldowns and '
                                                         'damage (own rows of config/equipments.cfg, '
                                                         'config/creatures.cfg and config/global.cfg)',
                                                         'the combat simulator cases'])
base_equipments = parse_equipments(read_base('config/equipments.cfg'))
base_creatures = parse_creatures(read_base('config/creatures.cfg'))
# Classes the roster renamed after the base commit (ROSTER-INTERNAL-NAMES), current name: name at the base
FORMER_NAMES = {'Ziv': 'Kob' + 'old', 'DwarfWarrior': 'Dwarf' + '2', 'ShadowLord': 'Cham' + 'pion'}
for current, former in FORMER_NAMES.items():
    if former in base_creatures:
        base_creatures[current] = base_creatures.pop(former)

# ---------------------------------------------------------------- the decided values

# Weapons: cooldown in turns (shields and other non-weapons have none). The old shared weapons (ShortSword,
# BasicHammer, RustySword, BasicSword, Sabre, Longsword, Staff, Bow, Knife, DefenderWeapon, HandAxe) left the
# equipment (plan DROP-ITEMS-ROSTER 11.7)
EXPECTED_WEAPON_COOLDOWN = {
    'BasicAxe': 3,
    # the Elf's own bow, a copy of Bow (2026-11-30)
    'ElfBow': 2,
    # the T2-T4 swords and hammers were removed (no creature, level or item carried them, plan 11.7, 2026-11-30)
    # weapons that belong to the model: the pick counts as a tool (1 turn)
    'ZivPick': 1, 'Pickaxe': 1,
    'Club': 2, 'Trident': 4, 'RitualDagger': 1,
    'BasicAxeOrc': 2, 'BasicHammerDwarfWarrior': 1, 'StaffLich': 3, 'LizardManStaff': 3, 'SkeletonSword': 2,
    # look-only copies of BasicAxe and Club for the neutral Minotaurus and Zyklop (same values)
    'MinotaurAxe': 3, 'CyclopsClub': 2,
    # own entries of the heroes (look only): the cooldown of the entry each one copies
    'AdventurerSword': 2, 'KnightSword': 2, 'DarkElfDagger': 1, 'WizardStaff': 3, 'PriestessStaff': 3,
    'RunelordHammer': 1,
    # the monk's own fighting staff, a copy of Staff (2026-11-29) with 2 turns so the monk keeps striking every 2 turns
    # (owner decision 2026-11-30)
    'MonkStaff': 2,
    # own weapons of the creatures (plan 11.3, 2026-11-30), neutral until Mario decides: 1 turn for the creatures that
    # fought without a weapon (melee keeps the larger cooldown of skill and weapon), the cooldown of the replaced
    # weapon for the Goblin (Knife) and the Defender (DefenderWeapon)
    'BansheeLantern': 1, 'GhoulClub': 1, 'WitchStaff': 1, 'ButcherCleaver': 1, 'VampireDagger': 1, 'HunterSpear': 1,
    'PaladinMace': 1, 'GnollJavelin': 1, 'GnomeHandBomb': 1, 'WerewolfClaws': 1, 'CaveHornetSting': 1,
    'DragonClaws': 1, 'CrystalGolemHammer': 1, 'ShadowLordSword': 1, 'KnifeGoblin': 1, 'DefenderHalberd': 4,
    # the rolling pin of the boss of wing 2: the cooldown of a normal strike of the Orc whose values she has
    'RollingPin': 2,
    # the skull cane of the boss of wing 3: the cooldown of a normal strike as well (wing 3 plan F3, Enterbt!)
    'SkullCane': 2,
}
# Weapons without a mesh of their own and the creatures that carry them. The Goblin's knife, the Ziv's pick and the
# Defender's weapon were parts of the creature models; since 2026-11-30 they are meshes of their own on the weapon
# bones (KnifeGoblin, ZivPick, DefenderHalberd). The Knife stays in the left hand of the Dark Elf, the DefenderWeapon
# has no carrier any more (removed with the old weapons, plan 11.7)
# Since 2026-11-30 the Dark Elf holds its own DarkElfDagger in the left hand too, so no creature carries the Knife;
# the Knife and the DefenderWeapon left the equipment with the old weapons (plan 11.7), no weapon is part of a model
EXPECTED_MODEL_WEAPONS = {}
# The weapons taken out of the creature models, the model that held them and the material name of the old part
MOVED_MODEL_WEAPONS = {'KnifeGoblin': ('Goblin', b'GoblinKnife'), 'ZivPick': ('Ziv', b'ZivPickMeshy'),
                       'DefenderHalberd': ('Defender', b'DefenderWeapon')}
# Cooldown in turns at level 1 per creature skill (melee: from the weapon if one is carried)
# Roster change (CREATURE-ROSTER W4a): the new types take the cooldown of the attack line of their wage class (melee 2, wage class 400
# melee 4, ranged 3) or the larger one of their weapon; the Dark Elf fights in melee, the Gnome throws from a distance
EXPECTED_COOLDOWN = {
    ('Ziv', 'Melee'): 1, ('DwarfWorker', 'Melee'): 1, ('Orc', 'Melee'): 2,
    ('Butcher', 'Melee'): 4, ('Goblin', 'Melee'): 1, ('PitDemon', 'Melee'): 4,
    ('Ghoul', 'Melee'): 2, ('Troll', 'Melee'): 2, ('Cultist', 'Melee'): 2, ('CaveHornet', 'Melee'): 2,
    ('Skeleton', 'Melee'): 2, ('Adventurer', 'Melee'): 2,
    # the monk holds his fighting staff since 2026-11-29; it strikes every 2 turns as before (owner decision 2026-11-30)
    ('Monk', 'Melee'): 2, ('Hunter', 'Melee'): 2, ('DwarfWarrior', 'Melee'): 2, ('Knight', 'Melee'): 2,
    ('RunelordDwarf', 'Melee'): 2, ('Paladin', 'Melee'): 4, ('Defender', 'Melee'): 4, ('Werewolf', 'Melee'): 2,
    ('DarkElf', 'Melee'): 2, ('CrystalGolem', 'Melee'): 2, ('Cyclops', 'Melee'): 2, ('Dragon', 'Melee'): 4,
    ('Minotaur', 'Melee'): 3, ('ShadowLord', 'Melee'): 6,
    ('LizardMan', 'MissileLaunch'): 3, ('Lich', 'MissileLaunch'): 2, ('Wizard', 'MissileLaunch'): 3,
    ('Elf', 'MissileLaunch'): 3, ('Banshee', 'MissileLaunch'): 3, ('Witch', 'MissileLaunch'): 3,
    ('Vampire', 'MissileLaunch'): 3, ('Priestess', 'MissileLaunch'): 3, ('Gnoll', 'MissileLaunch'): 3,
    ('Gnome', 'MissileLaunch'): 3, ('Dragon', 'MissileLaunch'): 22,
}
# The GuidedBolt and Grenade lines of the marksmen are skills of the tree now (their cooldown in turns): Seeking Shot
# (tier 3 of Sharpshooter) and Blast Shot (tier 1 of Barrager)
EXPECTED_TREE_COOLDOWN = {'MRK_A3': '3', 'MRK_C1': '10'}


# Parry values (percent) per weapon: the three weapons of the unskilled model carriers parry badly, all others keep the
# values global.cfg had (3 / 0.5 / 15); shields have no parry fields
WEAK_PARRY = (5.25, 0.0, 7.5)
GLOBAL_PARRY = (10.5, 0.0, 15.0)
SHIELD_BLOCK = (6.0, 1.0, 25.0)
# (the Defender holds its own halberd, a copy of the DefenderWeapon, 2026-11-30; the DefenderWeapon left the
# equipment with the old weapons, plan 11.7)
WEAK_PARRY_WEAPONS = {'ZivPick': ['Ziv'], 'Pickaxe': ['DwarfWorker'], 'DefenderHalberd': ['Defender']}


# Columns of a creature line of a level file: class name and the left, right and carried weapon
LEVEL_CLASS_COLUMN = 6
LEVEL_WEAPON_COLUMNS = (13, 14, 16)


def held_by_carrier(line, weapon_name, carriers):
    """True when the level file line is a placed creature of one of the carrier classes that holds the weapon."""
    cells = line.split(chr(9))
    if len(cells) <= max(LEVEL_WEAPON_COLUMNS):
        return False
    return (cells[LEVEL_CLASS_COLUMN].strip() in carriers and
            weapon_name in [cells[column].strip() for column in LEVEL_WEAPON_COLUMNS])


# The avoidance follows the equipment (plan DROP-ITEMS-ROSTER 11.6): a creature parries when it carries a parry weapon
# and no shield (a shield blocks), with the largest eligible held-weapon parry chance.
def parry_of(creature, equipments, level=1):
    """A creature with a parry weapon and no shield uses the largest eligible held-weapon parry chance."""
    if any(equipments[w]['type'] == 'shield' for w in creature['weapons']):
        return 0.0
    chances = []
    for w in creature['weapons']:
        weapon_type = equipments[w]['type']
        if weapon_type not in ('sword', 'axe', 'dagger', 'club', 'mace', 'hammer', 'spear'):
            continue
        base, per_level, maximum = equipments[w].get('parry') or GLOBAL_PARRY
        chances.append(max(0.0, min(maximum, base + per_level * level)))
    return max(chances) if chances else 0.0


def parry_text(creature, equipments):
    """Describe weapon parry only for creatures that parry by their equipment."""
    if parry_of(creature, equipments) == 0.0:
        return '-'
    best = max(creature['weapons'], key=lambda w: parry_of({'weapons': [w], 'avoidance': 'parry'}, equipments, 10))
    return '%g/%g/%g' % (equipments[best].get('parry') or GLOBAL_PARRY)


def print_table():
    """Prints the per creature table and the weapons table as markdown."""
    print('| Creature skill | Weapons before -> after | Weapon damage | Skill base damage | Total damage before |'
          ' Total damage after | Cooldown before | Cooldown after | Cooldown after at level 30 |'
          ' Parry base/per level/max before -> after |')
    print('|---|---|---|---|---|---|---|---|---|---|')
    for (name, skill), after in sorted(EXPECTED_COOLDOWN.items()):
        old = base_creatures[name]
        new = creatures[name]
        weapon_damage = sum(sum(equipments[w]['damage']) for w in new['weapons'])
        base_damage = sum(damage_values(new, skill)[0::2])
        before_total = sum(per_damage_type(old, base_equipments, skill, 1))
        after_total = sum(per_damage_type(new, equipments, skill, 1))
        parry = parry_text(old, base_equipments) + ' -> ' + parry_text(new, equipments) if skill == 'Melee' else 'n/a'
        print('| %s %s | %s -> %s | %.4g | %.4g | %.4g | %.4g | %g | %g | %.4g | %s |' % (
            name, skill, '+'.join(old['weapons']) or '-', '+'.join(new['weapons']) or '-', weapon_damage, base_damage,
            before_total, after_total, cooldown_of(old, base_equipments, skill), after, cooldown_at_level(after, 30),
            parry))
    print()
    print('| Weapon | Physical | Magical | Element | Cooldown | Parry base | Parry per level | Parry max |')
    print('|---|---|---|---|---|---|---|---|')
    for name in sorted(equipments):
        item = equipments[name]
        parry = item['parry'] or ('-', '-', '-')
        print('| %s | %g | %g | %g | %s | %s | %s | %s |' % (name, item['damage'][0], item['damage'][1],
              item['damage'][2], item['cooldown'] or '-', parry[0], parry[1], parry[2]))


if '--table' in sys.argv:
    print_table()
    sys.exit(0)

# ---------------------------------------------------------------- weapon cooldown field

if WITH_CONTENT:
    weapon_names = []
    for name, item in equipments.items():
        # an item counts as a shield when its name contains "shield" in any letter case
        if 'shield' in name.lower():
            assert item['cooldown'] is None, name + ' is not a weapon and must have no cooldown field'
            assert item['damage'] == (0.0, 0.0, 0.0), name + ' deals damage, so it is not a plain shield'
            continue
        assert item['cooldown'] is not None, name + ' is a weapon and needs CooldownNbTurns'
        assert item['cooldown'] > 0, name + ' needs a positive cooldown'
        weapon_names.append(name)
    assert set(weapon_names) == set(EXPECTED_WEAPON_COOLDOWN), set(weapon_names) ^ set(EXPECTED_WEAPON_COOLDOWN)
    for name, expected in EXPECTED_WEAPON_COOLDOWN.items():
        assert equipments[name]['cooldown'] == expected, (name, equipments[name]['cooldown'], expected)

    text = read('config/equipments.cfg')
    header = text[:text.rindex('[EquipmentDefinitions]')]
    assert 'CooldownNbTurns' in header and 'larger value' in header and 'non-weapons' in header
    assert '0.75 percent' in header and '"none"' in header

    # Every creature carries what its model shows: the model weapons attach nothing, the pickaxe is the dwarf tool
    for name, carriers in EXPECTED_MODEL_WEAPONS.items():
        assert equipments[name]['mesh'] == 'none', name
        found = sorted(n for n, c in creatures.items() if name in c['weapons'])
        assert found == carriers, (name, found, carriers)
    assert equipments['Pickaxe']['mesh'] == 'DwarfPick.mesh'
    dwarf_pick = data('models/DwarfPick.mesh')
    assert dwarf_pick is None or dwarf_pick.is_file()
    assert creatures['DwarfWorker']['weapons'] == ['Pickaxe']
    # Evidence from the models: the moved weapons are meshes of their own, carried by their creature, and no longer
    # parts of the creature meshes; the ziv keeps its pick bone
    for name, (carrier, part) in MOVED_MODEL_WEAPONS.items():
        assert equipments[name]['mesh'] == name + '.mesh', name
        assert name in creatures[carrier]['weapons'], (carrier, creatures[carrier]['weapons'])
        weapon_model = data('models/' + name + '.mesh')
        assert weapon_model is None or weapon_model.is_file(), name
        model = data('models/' + carrier + '.mesh')
        assert model is None or part not in model.read_bytes(), (carrier, part)
    ziv_skeleton = data('models/Ziv.skeleton')
    assert ziv_skeleton is None or b'Pick' in ziv_skeleton.read_bytes()
    for name, item in equipments.items():
        if item['mesh'] == 'none':
            assert name in EXPECTED_MODEL_WEAPONS or name in UNCARRIED_MODEL_WEAPONS, name + ' has no mesh but is not a model weapon'
    for name in UNCARRIED_MODEL_WEAPONS:
        assert equipments[name]['mesh'] == 'none', name
        assert all(name not in c['weapons'] for c in creatures.values()), name
    # The goblin no longer carries the short sword (the knife replaces it)
    assert 'ShortSword' not in creatures['Goblin']['weapons']

    # ---------------------------------------------------------------- parry values per weapon

    for name, item in equipments.items():
        if 'shield' in name.lower():
            assert item['parry'] is None, name + ' is a shield and has no parry fields'
            continue
        expected = WEAK_PARRY if name in WEAK_PARRY_WEAPONS else GLOBAL_PARRY
        assert item['parry'] == expected, (name, item['parry'], expected)
    # The weak values belong to weapons that only one creature carries; a level file names them only as the weapon
    # of a placed creature of that class (every placed creature holds its own weapon, plan DROP-ITEMS-ROSTER 11.7)
    for weapon_name, expected_carriers in WEAK_PARRY_WEAPONS.items():
        carriers = [n for n, c in creatures.items() if weapon_name in c['weapons']]
        assert carriers == expected_carriers, (weapon_name, carriers)
        for level_file in level_files():
            if level_file.is_file() and level_file.suffix in ('.level', '.cfg', '.txt'):
                for line in level_file.read_text(encoding='utf-8', errors='ignore').splitlines():
                    if weapon_name in line:
                        assert held_by_carrier(line, weapon_name, expected_carriers), (weapon_name, level_file, line)
    # The shield values and the fallback values stay in global.cfg unchanged
    global_cfg_text = read('config/global.cfg')
    for key, value in (('ParryBase', '10.5'), ('ParryPerLevel', '0'), ('ParryMax', '15'), ('ShieldBlockBase', '21'),
                       ('ShieldBlockPerLevel', '0'), ('ShieldBlockMax', '25')):
        assert re.search(r'^\s+' + key + r'\t' + re.escape(value) + r'\s*$', global_cfg_text, re.M), key
    assert 'ParryBase' in header and 'ParryPerLevel' in header and 'ParryMax' in header and 'Shields have no parry' in header
    # The equipment decides (plan DROP-ITEMS-ROSTER 11.6): a creature with a parry weapon and no shield parries, every
    # other has no weapon parry.
    parry_types = ('sword', 'axe', 'dagger', 'club', 'mace', 'hammer', 'spear')
    for name, creature in creatures.items():
        types = [equipments[w]['type'] for w in creature['weapons']]
        for level in (1, 10, 30):
            now = parry_of(creature, equipments, level)
            if 'shield' in types or not any(t in parry_types for t in types):
                expected = 0.0
            elif any(w in WEAK_PARRY_WEAPONS for w in creature['weapons']):
                expected = max(0.0, min(7.5, 5.25 + 0.0 * level))
            elif name in base_creatures and creature['weapons'] == base_creatures[name]['weapons']:
                expected = max(0.0, min(15.0, 10.5 + 0.0 * level))
            else:
                continue
            assert abs(now - expected) < 1e-9, (name, level, now, expected)
    assert abs(parry_of(creatures['Defender'], equipments, 1) - 5.25) < 1e-9
    assert abs(parry_of(creatures['Defender'], equipments, 30) - 5.25) < 1e-9
    assert abs(parry_of(creatures['Goblin'], equipments, 1) - 10.5) < 1e-9

    # ---------------------------------------------------------------- cooldown values per creature skill

    for (name, skill), expected in EXPECTED_COOLDOWN.items():
        assert name in creatures and skill in creatures[name]['skills'], (name, skill)
        assert cooldown_of(creatures[name], equipments, skill) == expected, \
            (name, skill, cooldown_of(creatures[name], equipments, skill), expected)
    tree_file = data('config/creatureSkills.cfg')
    tree_config = None if tree_file is None else tree_file.read_text(encoding='utf-8')
    for skill_id, expected in EXPECTED_TREE_COOLDOWN.items() if tree_config is not None else ():
        tree_block = re.search(r'^Id\s+' + skill_id + r'\s*$(.*?)^\[/Skill\]', tree_config, re.M | re.S).group(1)
        assert re.search(r'^Cooldown\s+' + expected + r'\s*$', tree_block, re.M), (skill_id, expected)
    # A creature with weapons has the weapon cooldown in its melee row too, so both sources agree
    for name, creature in creatures.items():
        if creature['weapons'] and 'Melee' in creature['skills']:
            assert int(creature['skills']['Melee'][0]) == cooldown_of(creature, equipments, 'Melee'), name
    # Non-damage skills retain timing; approved healing and area ranges replace their old values.
    for name, creature in creatures.items():
        for skill, fields in creature['skills'].items():
            if skill in DAMAGE_SKILLS:
                continue
            previous = base_creatures[name]['skills'][skill]
            if skill == 'HealSelf':
                assert fields[:-1] == previous[:-1], (name, skill)
                assert abs(float(fields[-1]) - float(previous[-1]) * 2.05) < 1e-9, (name, skill)
            elif skill in ('Explosion', 'GasCloud', 'HailStorm'):
                assert fields[:4] == previous[:4], (name, skill)
                assert len(fields) == len(previous) + 1, (name, skill)
            else:
                assert fields == previous, (name, skill)

    # ---------------------------------------------------------------- retained building skill damage unchanged against the base state

    # Roster change (CREATURE-ROSTER W4a): the comparison covers the types that stayed in the roster with their wage
    # class and attack kind; the new types have first-estimate attack lines of their own, the attack lines of Orc, Troll,
    # Knight, Monk, DwarfWarrior, Cultist, CaveHornet and Elf follow their new wage class, the Dark Elf fights in melee and the
    # Gnome throws from a distance
    STAYED = {'Ziv', 'DwarfWorker', 'Orc', 'LizardMan', 'Goblin', 'PitDemon', 'Troll', 'Cultist', 'CaveHornet', 'Skeleton',
              'Lich', 'Adventurer', 'Monk', 'DwarfWarrior', 'Knight', 'Wizard', 'DarkElf', 'Elf', 'RunelordDwarf', 'Defender',
              'Gnome', 'Dragon', 'ShadowLord'}
    assert set(creatures) & set(base_creatures) == STAYED, sorted(set(creatures) & set(base_creatures))
    KEPT = STAYED - {'Orc', 'Troll', 'Knight', 'Monk', 'DwarfWarrior', 'Cultist', 'CaveHornet', 'Elf'}
    checked = 0
    for name, creature in creatures.items():
        if name not in KEPT:
            continue
        for skill in creature['skills']:
            if skill not in DAMAGE_SKILLS or skill not in base_creatures[name]['skills']:
                continue
            for level in range(1, 31):
                before = per_damage_type(base_creatures[name], base_equipments, skill, level)
                after = per_damage_type(creature, equipments, skill, level)
                assert damage_values(creature, skill) == damage_values(base_creatures[name], skill), (name, skill)
                old_items = [sum(base_equipments[w]['damage'][i] for w in base_creatures[name]['weapons']) for i in range(3)]
                new_items = [sum(equipments[w]['damage'][i] for w in creature['weapons']) for i in range(3)]
                for i, (b, a) in enumerate(zip(before, after)):
                    assert abs((a - b) - (new_items[i] - old_items[i])) < 1e-9, (name, skill, level, before, after)
                checked += 1
    # 14 unchanged attack lines at 30 levels each, counted once for the roster change
    assert checked == 420, checked

    # Weapons with damage 0 are listed: as decided on 2026-10-19 their damage stays 0 and the creature base damage
    # stays unchanged; balancing the weapon damage follows later in a separate change
    zero_damage = sorted(n for n in weapon_names if sum(equipments[n]['damage']) == 0)
    if zero_damage:
        print('note: weapon damage stays 0 as decided on 2026-10-19, balancing follows later in a separate change: '
              + ', '.join(zero_damage))

# ---------------------------------------------------------------- level formula

progression = read('source/entities/CreatureProgression.h')
assert 'COOLDOWN_REDUCTION_PER_LEVEL' not in progression
if WITH_CONTENT:
    assert re.search(r'^\s+CooldownReductionPerLevel\t0\s*$', read('config/global.cfg'), re.M)
body = function_body(progression, 'inline double cooldownAtLevel(uint32_t baseTurns, uint32_t level)')
assert '1.0 - ConfigManager::getSingleton().getCooldownReductionPerLevel() * (std::max(1u, level) - 1)' in body
assert 'std::max(1.0, baseTurns * factor)' in body
assert 'if(baseTurns == 0)' in body
assert cooldown_at_level(1, 30) == 1.0, 'never below one turn'
assert cooldown_at_level(2, 30) == 2.0
assert cooldown_at_level(6, 11) == 6.0
assert cooldown_at_level(4, 1) == 4.0
assert cooldown_at_level(22, 2) == 22.0, 'the cooldown is the same at every level'
assert cooldown_at_level(0, 30) == 0.0

# ---------------------------------------------------------------- loader, writer and packet

weapon_cpp = read('source/entities/Weapon.cpp')
weapon_h = read('source/entities/Weapon.h')
assert 'uint32_t getCooldownNbTurns() const' in weapon_h
assert weapon_h.count('mCooldownNbTurns(0)') == 2, 'both constructors initialise the cooldown'
assert 'if (nextParam == "CooldownNbTurns")' in weapon_cpp
assert 'weapon->mCooldownNbTurns = Helper::toUInt32(nextParam);' in weapon_cpp
write_body = function_body(weapon_cpp, 'void Weapon::writeWeaponDiff(')
assert '"    CooldownNbTurns\\t"' in write_body
out_body = function_body(weapon_cpp, 'ODPacket& operator <<(ODPacket& os, const Weapon *weapon)')
in_body = function_body(weapon_cpp, 'ODPacket& operator >>(ODPacket& is, Weapon *weapon)')
assert out_body.index('mElementDefense') < out_body.index('mCooldownNbTurns')
assert in_body.index('mElementDefense') < in_body.index('mCooldownNbTurns')

# Parry fields: loader, writer, packet, getters with the global fallback, and the roll that uses them
for field in ('mParryBase', 'mParryPerLevel', 'mParryMax'):
    assert weapon_h.count(field + '(-1.0)') == 2, 'both constructors mark the parry values as not set'
for field, key in (('mParryBase', 'ParryBase'), ('mParryPerLevel', 'ParryPerLevel'), ('mParryMax', 'ParryMax')):
    assert 'if (nextParam == "%s")' % key in weapon_cpp, key
    assert 'weapon->%s = Helper::toDouble(nextParam);' % field in weapon_cpp, key
    assert '"    %s\\t"' % key in write_body, key
    assert out_body.index('mCooldownNbTurns') < out_body.index(field), field
    assert in_body.index('mCooldownNbTurns') < in_body.index(field), field
for getter in ('getParryBase', 'getParryPerLevel', 'getParryMax'):
    body = function_body(weapon_cpp, 'double Weapon::%s() const' % getter)
    assert 'ConfigManager::getSingleton().%s()' % getter in body and '< 0.0' in body, getter
    assert 'double %s() const;' % getter in weapon_h, getter
parry_roll = function_body(read('source/entities/Creature.cpp'),
                           'DefenceChance::Outcome Creature::rollMeleeDefence(bool missile) const')
for needle in ('parryWeapons[i]->getParryBase()', 'parryWeapons[i]->getParryPerLevel()',
               'parryWeapons[i]->getParryMax()', 'config.getShieldBlockBase()', 'config.getShieldBlockPerLevel()',
               'config.getShieldBlockMax()', 'chance = std::max(chance, DefenceChance::parryChance(',
               'kind == DefenceChance::parried', 'missile && kind == DefenceChance::parried'):
    assert needle in parry_roll, needle
assert 'config.getParryBase()' not in parry_roll, 'the weapon values replace the global ones in the roll'

# ---------------------------------------------------------------- choice of the applied cooldown

creature = read('source/entities/Creature.cpp')
applied = function_body(creature, 'double Creature::getAppliedCooldownNbTurns(')
assert 'dynamic_cast<const CreatureSkillMeleeFight*>(&skill) != nullptr' in applied, 'only melee uses weapons'
assert 'const Weapon* weapons[2] = {mWeaponL, mWeaponR};' in applied
assert 'std::max(weaponCooldown, weapon->getCooldownNbTurns())' in applied, 'larger of two weapons'
assert 'if(weapon == nullptr)' in applied
assert 'if(weaponCooldown != 0)' in applied and 'baseCooldown = std::max(baseCooldown, weaponCooldown);' in applied, \
    'no weapon cooldown means the definition cooldown applies'
assert 'CreatureProgression::cooldownAtLevel(baseCooldown, getLevel())' in applied
scaled = function_body(creature, 'bool isLevelScaledAttack(const CreatureSkill& skill)')
for word in ('CreatureSkillMeleeFight', '"MissileLaunch"', '"GuidedBolt"', '"Grenade"'):
    assert word in scaled, word

# Both the stored cooldown and the recovery clock use the applied value, in fractions of turns
use_attack = function_body(creature, 'void Creature::useAttack(')
assert 'skillData.mCooldown += getAppliedCooldownNbTurns(*skillData.mSkill);' in use_attack
assert 'mAttackRecoveryDuration = std::max(static_cast<double>(skillData.mWarmup), skillData.mCooldown);' in use_attack
assert 'mAttackRecoveryTurns = mAttackRecoveryDuration;' in use_attack
assert 'CreatureSkillData skillData(skill, getAppliedCooldownNbTurns(*skill), 0);' in creature
creature_h = read('source/entities/Creature.h')
assert 'double mCooldown;' in creature_h and 'double mAttackRecoveryTurns = 0.0;' in creature_h
assert 'double mAttackRecoveryDuration = 0.0;' in creature_h
assert 'double getAttackRecoveryTurns() const' in creature_h and 'double getAttackRecoveryDuration() const' in creature_h
# the countdown runs only while positive and keeps the negative remainder (no clamp to zero)
assert creature.count('skillData.mCooldown -= 1.0;') == 2
assert 'std::max(0.0, skillData.mCooldown - 1.0)' not in creature
assert 'mAttackRecoveryTurns = std::max(0.0, mAttackRecoveryTurns - 1.0);' in creature
# The network carries the recovery as a real number
export_body = function_body(creature, 'void Creature::exportProgressToPacket(')
assert 'const double remaining = working ? static_cast<double>(mJobCooldown) : mAttackRecoveryTurns;' in export_body
assert 'const double duration = working ? static_cast<double>(mJobCooldownDuration) : mAttackRecoveryDuration;' in export_body
import_body = function_body(creature, 'void Creature::importProgressFromPacket(')
assert 'double remaining = 0.0;' in import_body and 'double duration = 0.0;' in import_body
# Support skills (not melee, no weapon cooldown) keep their definition cooldown
assert creature.count('skillData.mCooldown += skillData.mSkill->getCooldownNbTurns();') == 2
# The clock reads the stored duration, nothing else, and does not run past a fractional remainder
overlay = read('source/render/CreatureOverlayStatus.cpp')
assert 'const double duration = mCreature->getAttackRecoveryDuration();' in overlay
assert 'remaining * 0.999' in overlay
# A model weapon attaches nothing
render = read('source/render/RenderManager.cpp')
assert 'if(curWeapon->getMeshName() == "none")' in function_body(render, 'void RenderManager::rrCreateWeapon(')
print('check_weapon_cooldown: ok')

# Weapon-delayed melee scales every creature damage endpoint after weapon contributions,
# before target defense; ranged attacks and retained building damage do not use this factor.
melee = read('source/creatureskill/CreatureSkillMeleeFight.cpp')
body = function_body(melee, 'bool CreatureSkillMeleeFight::tryUseFight(')
assert 'static_cast<double>(weaponCooldown) / getCooldownNbTurns()' in body
assert 'weaponCooldown > getCooldownNbTurns() && getCooldownNbTurns() > 0' in body
for field in ('phyMin', 'phyMax', 'magMin', 'magMax', 'eleMin', 'eleMax'):
    assert field + ' *= timingFactor;' in body, field
assert body.index('CombatDamage::scale(') < body.index('phyMin *= timingFactor;') < body.index('CombatDamage::roll(')
for skill, weapon, expected in ((4, 2, 1.0), (2, 2, 1.0), (2, 4, 2.0), (3, 5, 5/3)):
    factor = max(1.0, weapon / skill)
    assert factor == expected
    assert abs((10 * factor) / max(skill, weapon) - 10 / skill) < 1e-9

if WITH_CONTENT:
    # Exercise the production simulator with deliberately misleading mesh names and future slow weapons.
    sys.path.insert(0, str(root / 'tools/balance'))
    from combat_sim import Roster
    roster = Roster(root)
    name = 'Goblin'
    fields = roster.creatures[name][0]
    # the Goblin's own knife (the shared Knife left the equipment, plan 11.7)
    fields['WeaponSpawnR'] = ['KnifeGoblin']
    fields['WeaponSpawnL'] = ['none']
    item = roster.equipment['KnifeGoblin'][0]
    item['WeaponType'] = ['dagger']
    item['MeshName'] = ['misleading_staff.mesh']
    item['CooldownNbTurns'] = ['1']
    normal = roster.unit(name)
    assert normal.parry > 0
    skill_turns = float(roster.attack(name)[0][1])
    item['CooldownNbTurns'] = [str(skill_turns * 3)]
    slow = roster.unit(name)
    assert slow.cooldown == skill_turns * 3
    for before, after in zip(normal.minimum + normal.maximum, slow.minimum + slow.maximum):
        assert abs(after - before * 3) < 1e-9
    item['WeaponType'] = ['tool']
    assert roster.unit(name).parry == 0
    item['WeaponType'] = ['shield']
    assert roster.unit(name).shield and roster.unit(name).parry == 0
