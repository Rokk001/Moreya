"""Static armament config, asset, skeleton and production-source checks; compiles nothing.

Models, skeletons, materials and textures are found in the public tree or the content packages
(scripts/content_packages.py), their CREDITS rows in the public CREDITS or in the CREDITS of the content repository;
without the content the files that lie in a package and their rows are named as not checked."""
from pathlib import Path
import re
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts'))
import campaign_packages  # noqa: E402
import content_packages  # noqa: E402
import private_tools  # noqa: E402
# Roster change (CREATURE-ROSTER W4a): the equipment column of the roster plan (sections 2-4) with the equipment that exists today;
# the weapons still missing (mace, spear, cleaver, bombs, throwing spears) are an open item of the content split
ASSIGNMENTS = {
    'Troll': 'Club', 'PitDemon': 'Trident', 'Cultist': 'RitualDagger', 'Adventurer': 'AdventurerSword',
    'Skeleton': 'SkeletonSword', 'Wizard': 'WizardStaff', 'Lich': 'StaffLich', 'LizardMan': 'LizardManStaff',
    'RunelordDwarf': 'RunelordHammer', 'Priestess': 'PriestessStaff', 'Cyclops': 'CyclopsClub', 'Minotaur': 'MinotaurAxe',
    'Monk': 'MonkStaff',
}
# The Cyclops and the Minotaur carry their own look-only copies of Club and BasicAxe since 2026-11-30 (same values)
UNCHANGED = {
    'Ziv': ('ZivPick', 'none'), 'DwarfWorker': ('Pickaxe', 'none'),
    'Knight': ('KnightSword', 'KnightShield'), 'Orc': ('BasicAxeOrc', 'OrcShield'),
    'DwarfWarrior': ('BasicHammerDwarfWarrior', 'DwarfWarriorShield'),
    # the Dark Elf holds its own dagger in both hands, the Elf its own bow (2026-11-30)
    'DarkElf': ('DarkElfDagger', 'DarkElfDagger'), 'Elf': ('none', 'ElfBow'),
    # Own weapons taken out of the creature meshes onto the weapon bones (plan 11.3, 2026-11-30): the Goblin's knife
    # sits in the right hand (the Goblin is right-handed, 2026-12-01), the Paladin's mace beside his shield, the
    # Defender's halberd replaces the Guard Blade
    'Goblin': ('KnifeGoblin', 'none'), 'Paladin': ('PaladinMace', 'PaladinShield'),
    'Defender': ('DefenderHalberd', 'none'),
}
# The creatures that fought without a weapon and now hold their own weapon in the right hand (plan 11.3, 2026-11-30)
OWN_WEAPONS = {
    'Banshee': 'BansheeLantern', 'Ghoul': 'GhoulClub', 'Witch': 'WitchStaff', 'Butcher': 'ButcherCleaver',
    'Vampire': 'VampireDagger', 'Hunter': 'HunterSpear', 'Gnoll': 'GnollJavelin', 'Gnome': 'GnomeHandBomb',
    'Werewolf': 'WerewolfClaws', 'CaveHornet': 'CaveHornetSting', 'Dragon': 'DragonClaws',
    'CrystalGolem': 'CrystalGolemHammer', 'ShadowLord': 'ShadowLordSword',
}
# Type and hands of each own weapon (plan 11.3 question 1; hands follow the model until Mario decides them)
OWN_WEAPON_TYPES = {
    'BansheeLantern': ('staff', 1), 'GhoulClub': ('club', 1), 'WitchStaff': ('staff', 2), 'ButcherCleaver': ('axe', 1),
    'VampireDagger': ('dagger', 1), 'HunterSpear': ('spear', 2), 'PaladinMace': ('club', 1),
    'GnollJavelin': ('spear', 1), 'GnomeHandBomb': ('bomb', 1), 'WerewolfClaws': ('fist', 1),
    'KnifeGoblin': ('dagger', 1), 'CaveHornetSting': ('fist', 1), 'DragonClaws': ('fist', 1),
    'CrystalGolemHammer': ('hammer', 2), 'ShadowLordSword': ('sword', 2), 'DefenderHalberd': ('sword', 2),
}
# The own weapons that replace a weapon the creature held are copies of it (same values)
OWN_WEAPON_COPIES = {'KnifeGoblin': 'Knife', 'DefenderHalberd': 'DefenderWeapon'}
# Own entries of the heroes (look only) -> the entry each one copies, so a hero with an own weapon model carries the
# values of today; the Dark Elf holds the DarkElfDagger in both hands since 2026-11-30 (the left one on its mirrored
# weapon bone Weapon_L), the Elf the ElfBow, the model the shared Bow entry showed before
HERO_COPIES = {
    'AdventurerSword': 'BasicSword', 'KnightSword': 'RustySword', 'KnightShield': 'RustyShield',
    'PaladinShield': 'RustyShield', 'DwarfWarriorShield': 'RustyShield', 'DarkElfDagger': 'Knife', 'ElfBow': 'Bow',
    'WizardStaff': 'Staff', 'PriestessStaff': 'Staff', 'RunelordHammer': 'BasicHammer',
}
TYPES = {
    'sword': (('SkeletonSword', 'AdventurerSword', 'KnightSword'), 1),
    'dagger': (('RitualDagger', 'DarkElfDagger'), 1),
    'axe': (('BasicAxe', 'MinotaurAxe'), 2),
    'staff': (('StaffLich', 'LizardManStaff', 'WizardStaff', 'PriestessStaff', 'MonkStaff'), 2),
    'bow': (('ElfBow',), 2),
    # Picks are two-handed (owner decision 2026-12-01): ZivPick and Pickaxe are held with both hands
    'tool': (('ZivPick', 'Pickaxe'), 2), 'club': (('Club', 'CyclopsClub'), 1), 'spear': (('Trident',), 2),
}
EXPECTED_TYPES = {name: (kind, hands) for kind, (names, hands) in TYPES.items() for name in names}
# BasicShield and the T2-T4 hammers, swords and shields were removed (no creature, level or item carried them, plan
# 11.7, 2026-11-30), and with them the other old shared weapons and shields, Knife and Bow (REMOVED below)
EXPECTED_TYPES.update({name: ('hammer', 1) for name in ('BasicHammerDwarfWarrior', 'RunelordHammer')})
EXPECTED_TYPES.update(OWN_WEAPON_TYPES)
# The orc's own axe is a look-only copy of the one-handed HandAxe (2026-11-28)
EXPECTED_TYPES['BasicAxeOrc'] = ('axe', 1)
# The rolling pin of the boss of wing 2 (MotherInLaw), a one-handed club
EXPECTED_TYPES['RollingPin'] = ('club', 1)
# The skull cane of the boss of wing 3 (Testator), a one-handed club
EXPECTED_TYPES['SkullCane'] = ('club', 1)
# The Wizard holds his staff in the right hand only (owner decision 2026-12-13)
EXPECTED_TYPES['WizardStaff'] = ('staff', 1)
# The Priestess holds her staff in the right hand only (owner decision 2026-12-14)
EXPECTED_TYPES['PriestessStaff'] = ('staff', 1)
EXPECTED_TYPES.update({name: ('shield', 1) for name in ('OrcShield', 'KnightShield', 'PaladinShield',
                                                  'DwarfWarriorShield')})
# The skeleton file of each armed creature class (the skeleton of its MeshName in creatures.cfg) and the bone that holds its Weapon_R mount: the right hand bone RightHand of the 24-bone humanoid rig of
# the content package creatures, the same for all thirteen figures (the monk's fighting staff, 2026-11-29)
PARENTS = {
    'Orc': ('Orc', 'RightHand'), 'Troll': ('Troll', 'RightHand'), 'Cultist': ('Cultist', 'RightHand'),
    'Gnome': ('Gnome', 'RightHand'), 'Adventurer': ('Adventurer', 'RightHand'),
    'DwarfWarrior': ('DwarfWarrior', 'RightHand'), 'Wizard': ('Wizard', 'RightHand'),
    'LizardMan': ('Lizardman', 'RightHand'), 'Skeleton': ('skeleton', 'RightHand'),
    'Lich': ('lich', 'RightHand'), 'PitDemon': ('PitDemon', 'RightHand'), 'Monk': ('Monk', 'RightHand'),
    # The creatures with their own weapon on the weapon bone (2026-11-30); the sting of the Cave Hornet sits on its
    # abdomen bone abd3, the Banshee and the Dragon have the hand bones of their own rigs
    'Banshee': ('Banshee', 'hand.R'), 'Ghoul': ('Ghoul', 'RightHand'), 'Witch': ('Witch', 'RightHand'),
    'Butcher': ('Butcher', 'RightHand'), 'Vampire': ('Vampire', 'RightHand'), 'Hunter': ('Hunter', 'RightHand'),
    'Paladin': ('Paladin', 'RightHand'), 'Gnoll': ('Gnoll', 'RightHand'), 'Werewolf': ('Werewolf', 'RightHand'),
    'CaveHornet': ('CaveHornet', 'abd3'), 'Dragon': ('Dragon', 'hand.R'),
    'CrystalGolem': ('CrystalGolem', 'RightHand'), 'ShadowLord': ('ShadowLord', 'RightHand'),
    'Defender': ('Defender', 'RightHand'), 'Goblin': ('Goblin', 'RightHand'),
}
# The skeleton and parent bone of the Weapon_L mount of a creature whose own weapon sits in the left hand
PARENTS_L = {'DarkElf': ('DarkElf', 'LeftHand')}
NEW_WEAPONS = {'HandAxe': 2, 'Club': 2, 'Trident': 4, 'RitualDagger': 1}
# The entries of NEW_WEAPONS that are still equipment: the shared HandAxe left the equipment with the other old shared
# weapons (plan DROP-ITEMS-ROSTER 11.7); its model stays the source of the orc's axe
NEW_WEAPON_ENTRIES = ('Club', 'Trident', 'RitualDagger')
# The old shared weapons and shields that left the equipment (plan DROP-ITEMS-ROSTER 11.7)
REMOVED = ('RustySword', 'Longsword', 'RustyShield', 'Roundshield', 'BasicShield', 'BasicHammer', 'BasicSword',
           'Staff', 'Sabre', 'ShortSword', 'DefenderWeapon', 'HandAxe', 'Knife', 'Bow') + tuple(
    'T%d%s' % (tier, kind) for tier in (2, 3, 4) for kind in ('HammerGood', 'SwordGood', 'ShieldGood', 'ShieldEvil'))
# The values of the removed entries that own weapons were copied from, taken once from equipments.cfg on
# feature/weapon-items-content before the removal: those copies keep exactly these values (every field but Name,
# DisplayName and MeshName; the fields not named here were 0)
FORMER_VALUES = {
    'RustySword': {'WeaponType': 'sword', 'Hands': '1', 'PhysicalDamage': '0.2', 'PhysicalDamageMin': '0.14',
                   'CooldownNbTurns': '2', 'ParryBase': '10.5', 'ParryMax': '15'},
    'BasicSword': {'WeaponType': 'sword', 'Hands': '1', 'PhysicalDamage': '0', 'PhysicalDamageMin': '0',
                   'CooldownNbTurns': '2', 'ParryBase': '10.5', 'ParryMax': '15'},
    'Staff': {'WeaponType': 'staff', 'Hands': '2', 'PhysicalDamage': '0', 'PhysicalDamageMin': '0',
              'CooldownNbTurns': '3', 'ParryBase': '10.5', 'ParryMax': '15'},
    'BasicHammer': {'WeaponType': 'hammer', 'Hands': '1', 'PhysicalDamage': '0', 'PhysicalDamageMin': '0',
                    'CooldownNbTurns': '1', 'ParryBase': '10.5', 'ParryMax': '15'},
    'HandAxe': {'WeaponType': 'axe', 'Hands': '1', 'PhysicalDamage': '0', 'PhysicalDamageMin': '0',
                'CooldownNbTurns': '2', 'ParryBase': '10.5', 'ParryMax': '15'},
    'DefenderWeapon': {'WeaponType': 'sword', 'Hands': '2', 'PhysicalDamage': '0', 'PhysicalDamageMin': '0',
                       'CooldownNbTurns': '4', 'ParryBase': '5.25', 'ParryMax': '7.5'},
    'Knife': {'WeaponType': 'dagger', 'Hands': '1', 'PhysicalDamage': '0', 'PhysicalDamageMin': '0',
              'CooldownNbTurns': '1', 'ParryBase': '10.5', 'ParryMax': '15'},
    'Bow': {'WeaponType': 'bow', 'Hands': '2', 'PhysicalDamage': '0.2', 'PhysicalDamageMin': '0.14',
            'CooldownNbTurns': '2', 'ParryBase': '10.5', 'ParryMax': '15'},
    'RustyShield': {'WeaponType': 'shield', 'Hands': '1', 'PhysicalDamage': '0', 'PhysicalDefense': '0.2'},
}
# The fields with the value 0 of a weapon and of a shield of FORMER_VALUES (a shield had no damage minimum, cooldown
# or parry fields)
FORMER_ZERO_WEAPON = ('MagicalDamage', 'MagicalDamageMin', 'ElementDamage', 'ElementDamageMin', 'ParryPerLevel',
                      'PhysicalDefense', 'MagicalDefense', 'ElementDefense', 'AttackRating', 'DefenseRating')
FORMER_ZERO_SHIELD = ('MagicalDamage', 'ElementDamage', 'MagicalDefense', 'ElementDefense', 'AttackRating',
                      'DefenseRating')


def reference_values(equipment, original):
    """The values a copy of the entry original must have, without DisplayName: the entry itself while it is
    equipment, else its former values of FORMER_VALUES with its Name and MeshName."""
    if original in equipment:
        values = dict(equipment[original])
        values.pop('DisplayName', None)
        return values
    values = dict(FORMER_VALUES[original], Name=original, MeshName=original + '.mesh')
    zero = FORMER_ZERO_SHIELD if values['WeaponType'] == 'shield' else FORMER_ZERO_WEAPON
    values.update({field: '0' for field in zero})
    return values
# The material each of these weapon models names: the shared surface, or the own material of the approved Meshy
# weapon of its keeper creature that replaced the primitive model (club, trident, ritual dagger, 2026-11-27)
WEAPON_MATERIALS = {'HandAxe': 'ArmamentWeapons', 'Club': 'ClubMeshy', 'Trident': 'TridentMeshy',
                    'RitualDagger': 'RitualDaggerMeshy'}


# Read a tracked production input without invoking any asset tools; a data table of config/ comes with its own rows
# from the content packages, as the game reads it.
def read(path):
    if path.startswith('config/'):
        return content_packages.read_text(ROOT, path)
    return (ROOT / path).read_text(encoding='utf-8')


# The file of a game data path in the public tree or a content package; None only when the content is not present.
def data(path):
    found = content_packages.data_file(ROOT, path)
    if found is None and content_packages.has_content(ROOT):
        return ROOT / path  # the content is present, so a missing file fails
    return found


# Parse named equipment or creature definitions, ignoring comments and nested skill rows.
def definitions(text, tag):
    text = text[text.rindex('[' + tag + 'Definitions]'):]
    result = {}
    for block in re.findall(r'\[' + tag + r'\](.*?)\[/' + tag + r'\]', text, re.S):
        fields = dict(re.findall(r'^\s+(\w+)\s+([^\s#]+)\s*$', block, re.M))
        assert fields['Name'] not in result, fields['Name']
        result[fields['Name']] = fields
    return result


# Extract a source function with balanced braces so nested blocks remain covered.
def body(source, signature):
    start = source.index('{', source.index(signature))
    depth = 1
    end = start + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start + 1:end - 1]


# Read Ogre bone and hierarchy chunks directly; string bytes are outside their recorded sizes.
def skeleton_bones(path):
    data = path.read_bytes()
    assert struct.unpack_from('<H', data)[0] == 0x1000, path
    offset = data.index(b'\n') + 1
    bones, parents = {}, {}
    while offset < len(data):
        kind, size = struct.unpack_from('<HI', data, offset)
        assert size >= 6, (path, offset)
        if kind == 0x2000:
            end = data.index(b'\n', offset + 6)
            name = data[offset + 6:end].decode('utf-8')
            handle = struct.unpack_from('<H', data, end + 1)[0]
            assert handle not in bones, (path, handle)
            bones[handle] = (name, struct.unpack_from('<7f', data, end + 3))
            offset += size + end - (offset + 6) + 1
        elif kind == 0x3000:
            child, parent = struct.unpack_from('<HH', data, offset + 6)
            assert child not in parents, (path, child)
            parents[child] = parent
            offset += size
        elif kind == 0x1010:
            offset += size
        else:
            assert kind in (0x4000, 0x5000), (path, hex(kind))
            break
    return bones, parents


# Check exact metadata, damage- and defence-free assigned weapons and otherwise matching scaled copies.
def check_equipment(equipment):
    assert set(equipment) == set(EXPECTED_TYPES), set(equipment) ^ set(EXPECTED_TYPES)
    for name, (kind, hands) in EXPECTED_TYPES.items():
        assert equipment[name].get('WeaponType') == kind, (name, 'WeaponType')
        assert equipment[name].get('Hands') == str(hands), (name, 'Hands')
    for name in REMOVED:
        assert name not in equipment, ('old shared equipment left', name)
    for name in NEW_WEAPON_ENTRIES:
        cooldown = NEW_WEAPONS[name]
        item = equipment[name]
        assert item['MeshName'] == name + '.mesh', name
        assert int(item['CooldownNbTurns']) == cooldown, name
        for field in ('PhysicalDamage', 'MagicalDamage', 'ElementDamage', 'PhysicalDefense',
                      'MagicalDefense', 'ElementDefense', 'PhysicalDamageMin', 'MagicalDamageMin',
                      'ElementDamageMin', 'AttackRating', 'DefenseRating'):
            assert float(item.get(field, '0')) == 0, (name, field)
        assert tuple(float(item[key]) for key in ('ParryBase', 'ParryPerLevel', 'ParryMax')) == (10.5, 0, 15), name
    for name in ('BasicAxe', 'BasicAxeOrc', 'BasicHammerDwarfWarrior', 'StaffLich', 'LizardManStaff',
                 'SkeletonSword', 'MonkStaff'):
        for field in ('PhysicalDamage', 'PhysicalDamageMin', 'MagicalDamage', 'MagicalDamageMin',
                      'ElementDamage', 'ElementDamageMin', 'PhysicalDefense', 'MagicalDefense', 'ElementDefense'):
            assert float(equipment[name][field]) == 0, (name, field)
    # The copies differ from their originals (or the former values of a removed original) only in Name, MeshName
    # and the name the player reads (DisplayName, plan INGAME-QS-11 K6), which every equipment has; the monk's staff
    # also strikes every 2 turns instead of the 3 of Staff, so the monk keeps his melee rhythm (owner decision
    # 2026-11-30)
    OWN_COOLDOWN = {'MonkStaff': '2'}
    for name, original in (('BasicAxeOrc', 'HandAxe'), ('BasicHammerDwarfWarrior', 'BasicHammer'), ('StaffLich', 'Staff'),
                           ('MinotaurAxe', 'BasicAxe'), ('CyclopsClub', 'Club'),
                           ('LizardManStaff', 'Staff'), ('SkeletonSword', 'BasicSword'), ('MonkStaff', 'Staff'),
                           ('OrcShield', 'RustyShield')):
        expected = dict(reference_values(equipment, original), Name=name, MeshName=name + '.mesh')
        if name in OWN_COOLDOWN:
            expected['CooldownNbTurns'] = OWN_COOLDOWN[name]
        copy = dict(equipment[name])
        copy.pop('DisplayName', None)
        assert copy == expected, (name, copy, expected)
    # A creature that fought without a weapon keeps its fight with its own weapon (combat values neutral until
    # Mario decides them, plan 11.3f): no damage and no defence, cooldown 1 (melee keeps the larger cooldown of skill
    # and weapon) and the usual parry values (none of these creatures parries)
    for name in OWN_WEAPON_TYPES:
        if name in OWN_WEAPON_COPIES:
            continue
        item = equipment[name]
        assert item['MeshName'] == name + '.mesh', name
        for field in ('PhysicalDamage', 'PhysicalDamageMin', 'MagicalDamage', 'MagicalDamageMin', 'ElementDamage',
                      'ElementDamageMin', 'PhysicalDefense', 'MagicalDefense', 'ElementDefense', 'AttackRating',
                      'DefenseRating'):
            assert float(item[field]) == 0, (name, field)
        assert int(item['CooldownNbTurns']) == 1, name
        assert tuple(float(item[key]) for key in ('ParryBase', 'ParryPerLevel', 'ParryMax')) == (10.5, 0, 15), name
    # A hero copy keeps the values of its original except a hand count the owner set for it (EXPECTED_TYPES)
    for name, original in list(HERO_COPIES.items()) + list(OWN_WEAPON_COPIES.items()):
        expected = dict(reference_values(equipment, original), Name=name, MeshName=name + '.mesh')
        if name in ('WizardStaff', 'PriestessStaff'):
            expected['Hands'] = str(EXPECTED_TYPES[name][1])
        copy = dict(equipment[name])
        copy.pop('DisplayName', None)
        assert copy == expected, (name, copy, expected)
    display_names = re.findall(r'^\[Equipment\]\s*\n\s+Name\s+\S+\s*\n\s+DisplayName\s+\S',
                               read('config/equipments.cfg'), re.M)
    assert len(display_names) == len(equipment), ('every equipment has a DisplayName', len(display_names),
                                                  len(equipment))


# Check all requested assignments and reject any occupied second hand beside a two-handed item.
def check_creatures(creatures, equipment):
    for name, weapon in ASSIGNMENTS.items():
        assert creatures[name].get('WeaponSpawnR') == weapon, name
        assert creatures[name].get('WeaponSpawnL', 'none') == 'none', name
    for name, expected in UNCHANGED.items():
        assert tuple(creatures[name].get('WeaponSpawn' + hand, 'none') for hand in ('R', 'L')) == expected, name
    for name, weapon in OWN_WEAPONS.items():
        held = tuple(creatures[name].get('WeaponSpawn' + hand, 'none') for hand in ('R', 'L'))
        assert held == (weapon, 'none'), name
    for name, creature in creatures.items():
        held = [creature.get('WeaponSpawn' + hand, 'none') for hand in ('R', 'L')]
        for weapon in held:
            if weapon != 'none':
                assert weapon in equipment, (name, weapon)
                assert equipment[weapon]['Hands'] != '2' or held.count('none') == 1, (name, held)
    for name, (filename, parent_name) in PARENTS.items():
        skeleton = data('models/' + filename + '.skeleton')
        if skeleton is None:
            content_packages.unchecked('check_creature_armament', ['models/' + filename + '.skeleton mount'])
            continue
        bones, parents = skeleton_bones(skeleton)
        mounts = [handle for handle, (bone_name, _) in bones.items() if bone_name == 'Weapon_R']
        assert len(mounts) == 1, name
        assert bones[parents[mounts[0]]][0] == parent_name, (name, parent_name)
    for name, (filename, parent_name) in PARENTS_L.items():
        skeleton = data('models/' + filename + '.skeleton')
        if skeleton is None:
            content_packages.unchecked('check_creature_armament', ['models/' + filename + '.skeleton mount L'])
            continue
        bones, parents = skeleton_bones(skeleton)
        mounts = [handle for handle, (bone_name, _) in bones.items() if bone_name == 'Weapon_L']
        assert len(mounts) == 1, name
        assert bones[parents[mounts[0]]][0] == parent_name, (name, parent_name)


# Require every delivered asset/tool and its explicit credit row, plus the shared material binding.
def check_assets():
    paths = ['models/' + name + '.mesh' for name in NEW_WEAPONS]
    paths += ['models/' + name + '.mesh' for name in ('BasicAxeOrc', 'BasicHammerDwarfWarrior', 'StaffLich')]
    paths += ['models/' + name + '.mesh' for name in HERO_COPIES]
    paths += ['models/' + name + '.mesh' for name in OWN_WEAPON_TYPES]
    paths += ['materials/scripts/' + name + '.material' for name in OWN_WEAPON_TYPES]
    paths += ['models/' + name + '.skeleton' for name in ('StaffLich', 'skeleton', 'lich', 'PitDemon')]
    paths += ['materials/scripts/ArmamentWeapons.material', 'materials/textures/ArmamentWeaponsSurface.png',
              'source/tests/check_creature_armament.py']
    # The asset tools are private (scripts/private_tools.py): present in the private tools folder when it is there
    tools = ['tools/gen_armament_weapons.py', 'tools/gen_scaled_weapons.py', 'tools/add_weapon_bones.py',
             'tools/blender-assets/armament_blend.py', 'tools/blender-assets/armament_preview.py']
    assert not private_tools.missing(ROOT, 'check_creature_armament', tools), 'Missing private tool'
    # The rows of the files of the content packages lie in the CREDITS of the content repository
    credits = read('CREDITS')
    content = campaign_packages.content_repository(ROOT)
    if content is not None and (content / 'CREDITS').is_file():
        credits += '\n' + (content / 'CREDITS').read_text(encoding='utf-8')
    absent = []
    for path in paths:
        if data(path) is None:
            absent.append(path)  # a file of a content package and its row are not checked without the content
            continue
        assert data(path).is_file(), path
        # Code and text files of the public tree (tools, checks, material scripts) are covered by the header of the
        # public CREDITS; every asset file needs its own row
        public_text = path.endswith(('.py', '.material')) and (ROOT / path).is_file()
        assert public_text or re.search(r'^' + re.escape(path) + r'\s+', credits, re.M), 'Missing credit: ' + path
    if absent:
        content_packages.unchecked('check_creature_armament', absent)
        return
    material = data('materials/scripts/ArmamentWeapons.material').read_text(encoding='utf-8')
    assert re.search(r'^material\s+ArmamentWeapons\s*$', material, re.M)
    assert re.search(r'\btexture\s+ArmamentWeaponsSurface\.png\b', material)
    texture = data('materials/textures/ArmamentWeaponsSurface.png').read_bytes()
    assert texture[:8] == b'\x89PNG\r\n\x1a\n' and struct.unpack('>II', texture[16:24]) == (64, 64)
    for name in NEW_WEAPONS:
        assert WEAPON_MATERIALS[name].encode('ascii') in data('models/' + name + '.mesh').read_bytes(), name
    # Since the Lich grip (2026-12-11) the lich staff and its quality copies are static meshes set in the space of the
    # lich's weapon bone Weapon_R, like every other held weapon; they link no skeleton any more
    for name in ('StaffLich', 'StaffLich_common', 'StaffLich_rare', 'StaffLich_epic'):
        staff = data('models/' + name + '.mesh')
        assert staff is not None and staff.is_file(), name
        assert b'.skeleton' not in staff.read_bytes(), name


# Check actual client/server type mappings, serialization and the creature-only timing compensation path.
def check_source():
    weapon = read('source/entities/Weapon.cpp')
    for field in ('WeaponType', 'Hands'):
        assert 'nextParam == "' + field + '"' in weapon
        assert 'file << "    ' + field + '\\t"' in weapon
        assert 'os << weapon->m' + field + ';' in weapon
        assert 'is >> weapon->m' + field in weapon
    writer = body(weapon, 'void Weapon::writeWeaponDiff(')
    assert re.search(r'def1->mWeaponType != def2->mWeaponType\s*\|\|\s*'
                     r'def1->getWeaponType\(\) != def2->getWeaponType\(\)', writer), \
        'Explicit type overrides must survive a changed mesh on an inherited legacy definition'
    fallback = body(weapon, 'std::string Weapon::getWeaponType() const')
    # The configured WeaponType decides, never the mesh name (plan DROP-ITEMS-ROSTER 11.7)
    assert 'return mWeaponType;' in fallback and 'mesh' not in fallback.lower()
    for name in ('source/render/WeaponTrail.cpp', 'source/render/CreatureWeaponVisuals.cpp'):
        assert 'getMeshName()).find(' not in read(name) and 'mesh.find("' not in read(name), name
    reaction = body(read('source/render/CreatureCombatReactions.cpp'), 'std::string weaponKind(')
    assert 'weapon->getWeaponType()' in reaction and 'getMeshName' not in reaction
    actual = {}
    for condition, kind in re.findall(r'if\((.*?)\)\s*return "(\w+)";', reaction):
        for name in re.findall(r'type == "(\w+)"', condition):
            actual[name] = kind
    # The weapon types of the roster (plan DROP-ITEMS-ROSTER 11.3 and 11.7)
    expected = {'axe': 'Axe', 'shield': 'Shield', 'bow': 'Bow', 'bomb': 'Bomb',
                'club': 'Hammer', 'mace': 'Hammer', 'hammer': 'Hammer', 'spear': 'Spear',
                'dagger': 'Dagger', 'fist': 'Dagger', 'staff': 'Staff'}
    assert actual == expected, (actual, expected)
    assert reaction.rstrip().endswith('return "Sword";')
    defence = read('source/entities/DefenceChance.h')
    assert body(defence, 'inline bool isShieldType(').strip() == 'return type == "shield";'
    parry = body(defence, 'inline bool isParryWeaponType(')
    assert set(re.findall(r'type == "(\w+)"', parry)) == {
        'sword', 'axe', 'dagger', 'club', 'mace', 'hammer', 'spear'}
    creature = read('source/entities/Creature.cpp')
    assert 'const std::string type = weapons[i]->getWeaponType();' in creature
    assert 'DefenceChance::isShieldType(type)' in creature
    assert 'DefenceChance::isParryWeaponType(type)' in creature
    melee = read('source/creatureskill/CreatureSkillMeleeFight.cpp')
    timing = melee[melee.index('uint32_t weaponCooldown = 0;'):melee.index('creatureDamage = CombatDamage::roll')]
    assert 'std::max(weaponCooldown, weapon->getCooldownNbTurns())' in timing
    assert 'weaponCooldown > getCooldownNbTurns() && getCooldownNbTurns() > 0' in timing
    assert 'static_cast<double>(weaponCooldown) / getCooldownNbTurns() : 1.0' in timing
    for channel in ('phyMin', 'phyMax', 'magMin', 'magMax', 'eleMin', 'eleMax'):
        assert channel + ' *= timingFactor;' in timing, channel
    assert melee.rfind('if(attackedObject->getObjectType() == GameEntityType::creature)', 0,
                       melee.index('uint32_t weaponCooldown = 0;')) >= 0
    cooldown = body(creature, 'double Creature::getAppliedCooldownNbTurns(')
    assert 'baseCooldown = std::max(baseCooldown, weaponCooldown);' in cooldown


# Run all static checks with clear failures while leaving build and runtime verification separate.
def main():
    # The equipment and creature rows are own rows of the content package core-config; without the content the
    # assignments, types and hands are named as not checked
    if content_packages.has_content(ROOT):
        equipment = definitions(read('config/equipments.cfg'), 'Equipment')
        creatures = definitions(read('config/creatures.cfg'), 'Creature')
        check_equipment(equipment)
        check_creatures(creatures, equipment)
    else:
        content_packages.unchecked('check_creature_armament', ['config/equipments.cfg and config/creatures.cfg rows'])
    check_assets()
    check_source()
    print('PASS: creature armament assignments, types, hands, skeleton mounts, assets, credits and source wiring')


if __name__ == '__main__':
    main()
