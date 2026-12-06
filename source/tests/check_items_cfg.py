"""Validate the equipment catalogue, its group and family paths, prices and actual creature weapon compatibility.

The catalogue config/items.cfg lives in a content package (found through scripts/content_packages.py); without the
content the check names the catalogue as not checked and passes."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
import content_packages  # noqa: E402
KINDS = {"Damage%", "MaxHP%", "CritChance", "Defense%", "AttackRating%", "DefenseRating%",
         "MoveSpeed%", "Avoid", "Cooldown%", "DamageAttribute", "Life", "Mana", "ManaCost%",
         "Wakefulness%", "Dig%", "Claim%", "Carry%", "MaxMana%"}
# Path lines per (Group, Path), counted once on the branch feature/weapon-items-content (drop items plan section 11):
# the head, armour, boots, ring and shield lines of the path plus one creature weapon item per creature that has the
# path among its four skill trees.
PATH_COUNTS = {
    ("tank", "Ironclad"): 13, ("tank", "Evader"): 13, ("tank", "Regenerator"): 13,
    ("healer", "Renewer"): 8, ("healer", "Mender"): 8, ("healer", "Warder"): 8,
    ("supporter", "Empowerer"): 6, ("supporter", "Binder"): 6, ("supporter", "Blighter"): 6,
    ("warrior", "Slayer"): 9, ("warrior", "Ravager"): 9, ("warrior", "Reaver"): 9,
    ("skirmisher", "Assassin"): 11, ("skirmisher", "Venomist"): 11, ("skirmisher", "Whirlwind"): 11,
    ("marksman", "Sharpshooter"): 7, ("marksman", "Poisoner"): 7, ("marksman", "Barrager"): 7,
    ("mage", "Pyromancer"): 8, ("mage", "Sparkcaller"): 8, ("mage", "Witherer"): 8,
    ("worker", "Delving"): 6, ("worker", "Claiming"): 6, ("worker", "Survival"): 6,
    ("family", "Arcane"): 7, ("family", "Demon"): 5, ("family", "Greenskin"): 9, ("family", "Dwarf"): 7,
    ("family", "Elf"): 6, ("family", "Human"): 12, ("family", "Undead"): 8, ("family", "Dragonkin"): 6,
    ("family", "Workfolk"): 6, ("family", "Beastkin"): 7, ("family", "Stonekin"): 6, ("family", "Vermin"): 5,
    ("family", "Bloodbound"): 6,
}
# Shield lines whose WeaponClass no creature of their group or family spawns with (counted once on the branch
# feature/drop-items-roster): none, the lines that named a class their path does not carry moved to paths that carry it.
UNWEARABLE = set()
# PoorEquipment of the shield lines (counted once on feature/weapon-items-content): the own shield of the creature
# family of the Path; none for the tank trees and the Human family, which more than one own shield fits
SHIELD_POOR_EQUIPMENT = {"BLK_B_Shield": "none", "BLK_C_Shield": "OrcShield", "DWF_Shield": "DwarfWarriorShield",
                         "DMN_Shield": "none", "HUM_Shield": "none", "WLD_Shield": "none"}
# The creature weapon items (drop items plan section 11): creatures.cfg class -> (WeaponClass of its own weapon,
# PoorEquipment, its four skill trees). The weapon classes follow plan 11.3 question 1; PoorEquipment is the creature's
# own weapon (plan 11.7), under the equipment names of the creature weapons work.
CREATURE_WEAPONS = {
    "Orc": ("axe", "BasicAxeOrc", ("Ironclad", "Evader", "Regenerator", "Greenskin")),
    "Troll": ("club", "Club", ("Ironclad", "Evader", "Regenerator", "Greenskin")),
    "PitDemon": ("spear", "Trident", ("Ironclad", "Evader", "Regenerator", "Demon")),
    "DwarfWarrior": ("hammer", "BasicHammerDwarfWarrior", ("Ironclad", "Evader", "Regenerator", "Dwarf")),
    "Knight": ("sword", "KnightSword", ("Ironclad", "Evader", "Regenerator", "Human")),
    "Paladin": ("club", "PaladinMace", ("Ironclad", "Evader", "Regenerator", "Human")),
    "CrystalGolem": ("hammer", "CrystalGolemHammer", ("Ironclad", "Evader", "Regenerator", "Stonekin")),
    "Cyclops": ("club", "CyclopsClub", ("Ironclad", "Evader", "Regenerator", "Stonekin")),
    "Cultist": ("dagger", "RitualDagger", ("Mender", "Renewer", "Warder", "Bloodbound")),
    "Vampire": ("dagger", "VampireDagger", ("Mender", "Renewer", "Warder", "Bloodbound")),
    "Priestess": ("staff", "PriestessStaff", ("Mender", "Renewer", "Warder", "Human")),
    "Monk": ("staff", "MonkStaff", ("Mender", "Renewer", "Warder", "Human")),
    "Butcher": ("axe", "ButcherCleaver", ("Slayer", "Reaver", "Ravager", "Greenskin")),
    "Skeleton": ("sword", "SkeletonSword", ("Slayer", "Reaver", "Ravager", "Undead")),
    "Defender": ("sword", "DefenderHalberd", ("Slayer", "Reaver", "Ravager", "Human")),
    "Dragon": ("fist", "DragonClaws", ("Slayer", "Reaver", "Ravager", "Dragonkin")),
    "Minotaur": ("axe", "MinotaurAxe", ("Slayer", "Reaver", "Ravager", "Beastkin")),
    "Goblin": ("dagger", "KnifeGoblin", ("Assassin", "Venomist", "Whirlwind", "Greenskin")),
    "Ghoul": ("club", "GhoulClub", ("Assassin", "Venomist", "Whirlwind", "Undead")),
    "CaveHornet": ("fist", "CaveHornetSting", ("Assassin", "Venomist", "Whirlwind", "Vermin")),
    "Adventurer": ("sword", "AdventurerSword", ("Assassin", "Venomist", "Whirlwind", "Human")),
    "Hunter": ("spear", "HunterSpear", ("Assassin", "Venomist", "Whirlwind", "Human")),
    "DarkElf": ("dagger", "DarkElfDagger", ("Assassin", "Venomist", "Whirlwind", "Elf")),
    "Werewolf": ("fist", "WerewolfClaws", ("Assassin", "Venomist", "Whirlwind", "Beastkin")),
    "Elf": ("bow", "ElfBow", ("Sharpshooter", "Poisoner", "Barrager", "Elf")),
    "Gnoll": ("spear", "GnollJavelin", ("Sharpshooter", "Poisoner", "Barrager", "Beastkin")),
    "Gnome": ("bomb", "GnomeHandBomb", ("Sharpshooter", "Poisoner", "Barrager", "Arcane")),
    "Banshee": ("staff", "BansheeLantern", ("Pyromancer", "Sparkcaller", "Witherer", "Undead")),
    "Witch": ("staff", "WitchStaff", ("Pyromancer", "Sparkcaller", "Witherer", "Arcane")),
    "Lich": ("staff", "StaffLich", ("Pyromancer", "Sparkcaller", "Witherer", "Undead")),
    "Wizard": ("staff", "WizardStaff", ("Pyromancer", "Sparkcaller", "Witherer", "Arcane")),
    "LizardMan": ("staff", "LizardManStaff", ("Empowerer", "Binder", "Blighter", "Dragonkin")),
    "RunelordDwarf": ("hammer", "RunelordHammer", ("Empowerer", "Binder", "Blighter", "Dwarf")),
    "Ziv": ("tool", "ZivPick", ("Delving", "Claiming", "Survival", "Workfolk")),
    "DwarfWorker": ("tool", "Pickaxe", ("Delving", "Claiming", "Survival", "Workfolk")),
}
# The creature advantage per skill group (plan 11.3b)
CREATURE_BONUS = {"tank": "MaxHP% 5", "healer": "MaxMana% 5", "supporter": "MaxMana% 5", "warrior": "Damage% 5",
                  "skirmisher": "Avoid 5", "marksman": "CritChance 5", "mage": "Damage% 5", "worker": "Dig% 5"}
# The skill each skill tree advantage strengthens (plan 11.3b, creatureSkills.cfg ids) and its percent per quality
TREE_SKILLS = {
    "Ironclad": "TNK_A1", "Evader": "TNK_B3", "Regenerator": "TNK_C1", "Greenskin": "GRN_2", "Demon": "DMN_1",
    "Dwarf": "DWF_3", "Human": "HUM_2", "Stonekin": "STN_1", "Mender": "HLR_A1", "Renewer": "HLR_B1",
    "Warder": "HLR_C1", "Bloodbound": "BLD_2", "Slayer": "WAR_A3", "Reaver": "WAR_B1", "Ravager": "WAR_C1",
    "Undead": "UND_1", "Dragonkin": "DRK_1", "Beastkin": "BST_3", "Assassin": "SKR_A3", "Venomist": "SKR_B1",
    "Whirlwind": "SKR_C1", "Vermin": "VRM_1", "Elf": "ELF_3", "Sharpshooter": "MRK_A3", "Poisoner": "MRK_B1",
    "Barrager": "MRK_C3", "Arcane": "ARC_3", "Pyromancer": "MAG_C1", "Sparkcaller": "MAG_A1", "Witherer": "MAG_B1",
    "Empowerer": "SUP_A1", "Binder": "SUP_C2", "Blighter": "SUP_B2", "Delving": "WRK_A1", "Claiming": "WRK_B1",
    "Survival": "WRK_C3", "Workfolk": "WKF_2",
}
TREE_PERCENT = {"Common": 10, "Rare": 20, "Epic": 30}


def read(name):
    """Read a repository input (the public file, else the file of a content package) without discarding its Unicode
    display names."""
    return content_packages.read_text(ROOT, name)


def blocks(text, tag):
    """Return complete tagged blocks after removing configuration comments."""
    text = re.sub(r"#[^\n]*", "", text)
    return re.findall(r"\[" + tag + r"\]([\s\S]*?)\[/" + tag + r"\]", text)


def values(block, key):
    """Return each complete value line for a possibly repeated configuration key."""
    return re.findall(r"^\s*" + re.escape(key) + r"[ \t]+([^\r\n]+)", block, re.M)


def value(block, key):
    """Require one occurrence of a scalar configuration field."""
    found = values(block, key)
    assert len(found) == 1, (key, found)
    return found[0].strip()


def check_creature_weapon(item, creatures, equipment, skill_paths):
    """Assert that a creature weapon item belongs to one roster creature and one of its skill trees, carries the
    creature advantage of its group and the skill tree advantage of its tree in every quality; return (creature, path)."""
    item_id, path = value(item, "Id"), value(item, "Path")
    creature = value(item, "Creature")
    assert creature in CREATURE_WEAPONS and creature in creatures, (item_id, creature)
    weapon_class, poor_equipment, trees = CREATURE_WEAPONS[creature]
    assert path in trees, (item_id, path)
    assert value(item, "WeaponClass") == weapon_class, item_id
    assert value(item, "PoorEquipment") == poor_equipment, item_id
    assert poor_equipment in equipment, (item_id, poor_equipment)
    assert value(equipment[poor_equipment], "WeaponType") == weapon_class, item_id
    # A creature that spawns with a weapon spawns with one of its own weapon class
    for hand in ("WeaponSpawnR", "WeaponSpawnL"):
        for spawned in values(creatures[creature], hand):
            spawned = spawned.strip()
            if spawned in equipment and value(equipment[spawned], "WeaponType") != "shield":
                assert value(equipment[spawned], "WeaponType") == weapon_class, (item_id, spawned)
    group = value(creatures[creature], "SkillGroup")
    assert " ".join(value(item, "CreatureBonus").split()) == CREATURE_BONUS[group], item_id
    assert value(item, "Group") == ("family" if path not in skill_paths[group] else group), item_id
    for quality in blocks(item, "Quality"):
        name = value(quality, "Name")
        assert value(quality, "TreeBonus").split() == [TREE_SKILLS[path], str(TREE_PERCENT[name])], (item_id, name)
    return creature, path


def main():
    """Assert every prescribed catalogue count, path, quality, range, price, weapon class and creature weapon item (the
    catalogue is named as not checked when the content is not present)."""
    if content_packages.data_file(ROOT, "config/items.cfg") is None:
        content_packages.unchecked("check_items_cfg", ["config/items.cfg"])
        return
    items = blocks(read("config/items.cfg"), "Item")
    assert len(items) == 299, "expected five Poor, 154 body and shield path lines and 140 creature weapon items"
    equipment = {value(block, "Name"): block for block in blocks(read("config/equipments.cfg"), "Equipment")}
    creature_blocks = blocks(read("config/creatures.cfg"), "Creature")
    creatures = {value(block, "Name"): block for block in creature_blocks}
    effects_source = read("source/entities/ItemEffects.cpp")
    effect_table = effects_source.split("EFFECT_IDS[]", 1)[1].split("};", 1)[0]
    effects = set(re.findall(r'"([^"]+)"', effect_table))
    group_paths, family_paths = set(), {}
    for skill in blocks(read("config/creatureSkills.cfg"), "Skill"):
        if values(skill, "Group"):
            group_paths.add((value(skill, "Group"), value(skill, "Path")))
        else:
            family_paths[value(skill, "Family")] = value(skill, "Path")
    skill_paths = {}
    for group, path in group_paths:
        skill_paths.setdefault(group, set()).add(path)
    # The four skill trees of every roster creature: the three paths of its group and the path of its family
    for creature, (weapon_class, poor_equipment, trees) in CREATURE_WEAPONS.items():
        block = creatures[creature]
        expected = skill_paths[value(block, "SkillGroup")] | {family_paths[value(block, "SkillFamily")]}
        assert set(trees) == expected, (creature, sorted(expected))
    path_counts, unwearable, creature_items = {}, set(), set()
    skill_ids = {value(skill, "Id") for skill in blocks(read("config/creatureSkills.cfg"), "Skill")}
    identifiers, displays, poor, paths = set(), set(), [], []
    for item in items:
        item_id = value(item, "Id")
        assert item_id not in identifiers, item_id
        identifiers.add(item_id)
        qualities = {value(block, "Name"): block for block in blocks(item, "Quality")}
        if value(item, "Path") == "none":
            poor.append(item_id)
            assert set(qualities) == {"Poor"}, item_id
        else:
            paths.append(item_id)
            assert set(qualities) == {"Common", "Rare", "Epic"}, item_id
            owner = (value(item, "Group"), value(item, "Path"))
            assert owner in group_paths or (owner[0] == "family" and owner[1] in family_paths.values()), (item_id, owner)
            path_counts[owner] = path_counts.get(owner, 0) + 1
        representative = value(item, "PoorEquipment")
        if representative != "none":
            assert representative in equipment, (item_id, representative)
        slot, weapon_class = value(item, "Slot"), value(item, "WeaponClass")
        # Every weapon item is a creature weapon item; no other line names a creature
        assert bool(values(item, "Creature")) == (slot == "weapon"), item_id
        if slot == "weapon":
            owner_tree = check_creature_weapon(item, creatures, equipment, skill_paths)
            assert owner_tree not in creature_items, owner_tree
            creature_items.add(owner_tree)
        else:
            assert not values(item, "CreatureBonus"), item_id
            assert all(not values(block, "TreeBonus") for block in qualities.values()), item_id
        if slot == "shield" and value(item, "Path") != "none":
            eligible = []
            for creature in creature_blocks:
                group = value(creature, "SkillGroup")
                family = value(creature, "SkillFamily")
                if not (family_paths.get(family) == value(item, "Path") if value(item, "Group") == "family"
                        else group == value(item, "Group")):
                    continue
                for hand in ("WeaponSpawnR", "WeaponSpawnL"):
                    for spawned in values(creature, hand):
                        if spawned in equipment:
                            eligible.append(value(equipment[spawned], "WeaponType"))
            if weapon_class not in eligible:
                unwearable.add(item_id)
            # A shield line names the own shield of its creature family or none where no single own shield fits
            # (plan DROP-ITEMS-ROSTER 11.7)
            assert representative == SHIELD_POOR_EQUIPMENT[item_id], (item_id, representative)
            if representative != "none":
                assert value(equipment[representative], "WeaponType") == weapon_class, item_id
        for quality, block in qualities.items():
            display = value(block, "Display")
            if quality != "Poor":
                assert display.casefold() not in displays, display
                displays.add(display.casefold())
            minimum = {"Poor": 1, "Common": 1, "Rare": 10, "Epic": 20}[quality]
            assert int(value(block, "LevelMin")) == minimum, (item_id, quality)
            counts = tuple(map(int, value(block, "BonusCount").split()))
            assert counts == {"Poor": (0, 0), "Common": (1, 1), "Rare": (2, 3), "Epic": (4, 5)}[quality], item_id
            bonuses = values(block, "Bonus")
            assert len(bonuses) >= counts[1], (item_id, quality)
            for bonus in bonuses:
                kind, low, high = bonus.split()
                assert kind in KINDS and float(low) <= float(high), (item_id, bonus)
            # A skill tree advantage strengthens an existing skill of creatureSkills.cfg by a positive percent
            for tree_bonus in values(block, "TreeBonus"):
                skill_id, percent = tree_bonus.split()
                assert quality != "Poor" and skill_id in skill_ids and float(percent) > 0, (item_id, tree_bonus)
            actual_effects = values(block, "Effect")
            assert len(actual_effects) == {"Poor": 0, "Common": 0, "Rare": 1, "Epic": 2}[quality], item_id
            assert all(effect.split()[0] in effects for effect in actual_effects), item_id
            price = tuple(map(float, value(block, "Price").split()))
            assert price == {"Poor": (20,), "Common": (100,), "Rare": (300, 100), "Epic": (1500, 250)}[quality], item_id
    assert len(poor) == 5 and len(paths) == 294 and len(displays) == 882
    assert set(poor) == {"POOR_Head", "POOR_Armour", "POOR_Boots", "POOR_Ring", "POOR_Shield"}
    assert path_counts == PATH_COUNTS, sorted(set(path_counts.items()) ^ set(PATH_COUNTS.items()))
    assert unwearable == UNWEARABLE, sorted(unwearable ^ UNWEARABLE)
    # One creature weapon item per roster creature and skill tree: 35 creatures x 4 trees
    expected_items = {(creature, tree) for creature, entry in CREATURE_WEAPONS.items() for tree in entry[2]}
    assert len(CREATURE_WEAPONS) == 35 and creature_items == expected_items and len(creature_items) == 140, \
        sorted(creature_items ^ expected_items)
    print("equipment catalogue: 299 lines, 882 distinct path displays, %d group/family paths, %d unwearable shield lines,"
          " 140 creature weapon items of 35 creatures, ranges/effects/prices/weapons passed"
          % (len(PATH_COUNTS), len(UNWEARABLE)))


if __name__ == "__main__":
    main()
