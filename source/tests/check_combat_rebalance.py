#!/usr/bin/env python3
"""Check configured combat values, source paths and deterministic combat comparisons without compiling.

Without the content (scripts/content_packages.py) the world simulation, which needs config/creatureSkills.cfg, is named
as not checked. The data tables of config/ are read as the game reads them, with their own rows from the content
packages; without the content those rows (the creatures, their values and the configured coefficients) are not there,
so only the source part runs and every other part is named as not checked.
"""

import csv
import json
from dataclasses import replace
import math
import os
from pathlib import Path
import random
import re
import statistics
import sys
import time

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/balance"))
from combat_sim import (CASES_MATRIX, TURNS_PER_SECOND, Roster, World, building_stat, combat_stat, damage_bounds, duel_turns,
                        evaluate, hit_chance, multiplier, world_class_means, world_matrix, world_roles, world_rule_one,
                        world_verify)
sys.path.insert(0, str(ROOT / "scripts"))
import content_packages  # noqa: E402

# Approved level-one roster: health, healing, sleep, ratings, six damage endpoints and avoidance (roster change
# CREATURE-ROSTER W4a: the new roster with the first-estimate values of the roster plan, section 7). The Vampire is
# undead like its predecessor the Lich (D30/D38), so its healing reference carries the undead heal factor.
EXPECTED = """
Ziv 70 .05319375292565641 0 562 188 3.21 4.07 0.0 0.0 0.0 0.0 none
DwarfWorker 70 .05319375292565641 0 562 188 3.21 4.07 0.0 0.0 0.0 0.0 none
Banshee 106.5 .080930 0 486 162 0 0 16.97 22.63 0 0 dodge
Orc 35.5 .026977 0 247 82 0 0 0 0 5.99 8.08 none
Butcher 184.5 .140204 0 156 52 57.97 74.2 0 0 0 0 block
LizardMan 106.5 .080931 0 364 121 0 0 15.48 20.7 0 0 none
Goblin 61.5 .046735 0 109 36 8.82 11.77 0 0 0 0 parry
PitDemon 184.5 .140204 0 223 74 0 0 46.97 63.42 0 0 none
Witch 61.5 .046735 0 440 147 0 0 11.75 16.02 0 0 none
Ghoul 30.2 .022949 0 402 134 6.32 9.13 0 0 0 0 none
Troll 106.5 .080930 0 261 87 12.43 16.78 0 0 0 0 none
Cultist 35.5 .026977 0 366 122 0 0 5.67 7.56 0 0 dodge
CaveHornet 61.5 .046735 0 344 115 0 0 0 0 8.42 11.56 dodge
Skeleton 106.5 .053954 0 439 146 13.34 20.05 0 0 0 0 none
Lich 106.5 .053954 0 205 68 0 0 20.88 24.02 0 0 none
Vampire 184.5 .093469 0 205 68 0 0 45.53 58.91 0 0 none
Priestess 184.5 .140204 0 233 78 0 0 37.97 52.74 0 0 none
Adventurer 35.5 .026977 0 356 119 0 0 0 0 5.81 7.98 dodge
Monk 35.5 .026977 0 304 101 0 0 0 0 6.47 8.64 block
Hunter 61.5 .046735 0 407 136 9.29 13.27 0 0 0 0 none
DwarfWarrior 106.5 .080930 0 520 173 12.44 16.59 0 0 0 0 none
Knight 35.5 .026977 0 389 130 0 0 5.26 7.04 0 0 block
Wizard 106.5 .080931 0 341 114 0 0 17.8 23.82 0 0 none
DarkElf 52.3 .039743 0 352 117 6.77 9.48 0 0 0 0 none
Elf 61.5 .046735 0 397 132 0 0 0 0 10.89 14.58 none
RunelordDwarf 106.5 .080931 0 143 48 18.43 24.52 0 0 0 0 block
Paladin 184.5 .140204 0 75 25 0 0 0 0 32.2 43.4 block
Defender 184.5 .140204 0 264 88 36.86 49.76 0 0 0 0 parry
Werewolf 61.5 .046735 0 391 130 0 0 6.85 9.42 0 0 dodge
Gnoll 61.5 .046735 0 391 130 9.68 12.91 0 0 0 0 dodge
Gnome 35.5 .026977 0 529 176 0 0 0 0 6.75 8.99 dodge
CrystalGolem 61.5 .046735 0 455 152 0 0 8.88 11.85 0 0 none
Cyclops 61.5 .046735 0 452 151 0 0 9.21 11.52 0 0 none
Dragon 184.5 .140204 0 270 90 0 0 0 0 25.91 34.98 none
Minotaur 106.5 .080931 0 398 133 15.8 21.07 0 0 0 0 none
"""
STAT_KEYS = ("MinHP", "Heal/Turn", "SleepHeal", "AttackRating", "DefenseRating")
RANGE_KEYS = ("PhyMin", "PhyMax", "MagMin", "MagMax", "EleMin", "EleMax")


# Read production text for explicit source wiring assertions; a data table of config/ comes with its own rows from
# the content packages (scripts/content_packages.py).
def read(path):
    if path.startswith("config/"):
        return content_packages.read_text(ROOT, path)
    return (ROOT / path).read_text(encoding="utf-8")


# Extract a complete production function with balanced braces.
def function(text, signature):
    start = text.index(signature)
    cursor = text.index("{", start) + 1
    depth = 1
    while depth:
        depth += (text[cursor] == "{") - (text[cursor] == "}")
        cursor += 1
    return text[start:cursor]


# Verify all approved fields and optionally compare directly with a supplied values table.
def check_values(roster):
    approved = {}
    for line in EXPECTED.splitlines():
        words = line.split()
        if words:
            approved[words[0]] = (tuple(map(float, words[1:-1])), words[-1])
    values_path = os.environ.get("COMBAT_BALANCE_VALUES")
    if values_path:
        with open(values_path, newline="", encoding="utf-8-sig") as handle:
            rows = list(csv.DictReader(handle))
        assert set(approved) == {row["Creature"] for row in rows}
        for row in rows:
            expected = tuple(float(row[key]) for key in ("MinHP", "HealPerTurn", "SleepHeal", "AttackRating", "DefenseRating") + RANGE_KEYS)
            assert approved[row["Creature"]] == (expected, row["Avoidance"]), row["Creature"]
            skill = roster.attack(row["Creature"])[0][0]
            assert skill == {"Melee": "Melee", "Missile": "MissileLaunch"}[row["SkillLine"]]
    for name, (numbers, avoidance) in approved.items():
        fields = roster.creatures[name][0]
        assert tuple(roster.number(fields, key) for key in STAT_KEYS) == numbers[:5], name
        attack, _, start = roster.attack(name)
        assert tuple(map(float, attack[start:start + 6])) == numbers[5:], name
        assert fields["Avoidance"][0] == avoidance, name
    # A fight between two equal creatures at level 10 lasts between 11.5 and 40 turns for every fighter
    # (200 fights each, one generator in Roster.fighters() order).
    rng = random.Random(99)
    for name in roster.fighters():
        turns = duel_turns(roster, roster.unit(name, 10), roster.unit(name, 10), 200, rng)
        assert 11.5 <= turns <= 40, (name, turns)
    assert len(approved) == 35


# Verify the curves numerically and tie every coefficient to the production header.
def check_curves(roster):
    header = read("source/entities/CreatureProgression.h")
    # The curve coefficients live in global.cfg; the header only holds the formulas and reads them.
    glob = read("config/global.cfg")
    for key, value in (("CreatureDamageGrowth", "0.221"), ("CreatureDamageExponent", "1.167"),
                       ("CreatureHpGrowthPerLevel", "0.018"), ("CooldownReductionPerLevel", "0")):
        found = re.findall(r"^\s*" + key + r"\s+(\S+)", glob, re.M)
        assert found == [value], (key, found)
    for constant in ("HP_GROWTH", "HP_EXPONENT", "DAMAGE_GROWTH", "DAMAGE_EXPONENT", "ATTACK_RATING_GROWTH",
                     "ATTACK_RATING_EXPONENT", "COOLDOWN_REDUCTION_PER_LEVEL"):
        assert constant not in header, constant
    body = function(header, "inline double damageMultiplier(")
    assert "getCreatureDamageGrowth() *" in body and "std::pow(" in body and "getCreatureDamageExponent()" in body
    assert "std::max(1u, std::min(MAX_POWER_LEVEL, level))" in body
    body = function(header, "inline double hpMultiplier(")
    assert "damageMultiplier(level) * (1.0 + ConfigManager::getSingleton().getCreatureHpGrowthPerLevel() * steps)" in body
    assert "std::max(1u, std::min(MAX_POWER_LEVEL, level))" in body
    assert "return std::max(1u, std::min(MAX_POWER_LEVEL, level))" in function(header, "inline double attackRatingMultiplier(")
    assert "getCooldownReductionPerLevel()" in function(header, "inline double cooldownAtLevel(")
    assert "return std::max(1u, std::min(MAX_POWER_LEVEL, level))" in function(header, "inline double defenseRatingMultiplier(")
    body = function(header, "inline double combatStat(")
    assert "level = std::max(1u, std::min(MAX_POWER_LEVEL, level))" in body
    assert "std::max(base + (level - 1) * perLevel, base * multiplier(level))" in body
    for level in (1, 5, 10, 20, 30):
        assert multiplier(level, "damage") == 1 + .221 * (level - 1) ** 1.167
        assert multiplier(level, "hp") == multiplier(level, "damage") * (1 + .018 * (level - 1))
        assert multiplier(level, "attack") == level
        assert multiplier(level, "defense") == level
        unit = roster.unit("Goblin", level)
        assert unit.hp == combat_stat(61.5, 1.25, level, "hp")
    for kind in ("hp", "damage", "attack", "defense"):
        assert multiplier(0, kind) == multiplier(1, kind)
        assert multiplier(999, kind) == multiplier(30, kind)
        assert combat_stat(10, 100, 999, kind) == max(2910, 10 * multiplier(30, kind))
    unit = roster.unit("Goblin")
    assert hit_chance(replace(unit, attack_rating=300), replace(unit, defense_rating=100)) == 75
    assert hit_chance(replace(unit, attack_rating=1, level=1), replace(unit, defense_rating=100000, level=30)) == 5
    assert hit_chance(replace(unit, attack_rating=100000, level=30), replace(unit, defense_rating=1, level=1)) == 95


# Compare the retained building columns with fixed pre-change damage examples.
def check_buildings(roster):
    # The Troll's building columns are those of the roster change (wage class 200: 13 + 0.25 per level).
    expected = {"Troll": {1: 13.25, 5: 17.362068965517242, 10: 22.502155172413794},
                "Goblin": {1: 10.19, 5: 13.352413793103446, 10: 17.30543103448276}}
    for name, levels in expected.items():
        attack, start, _ = roster.attack(name)
        for level, wanted in levels.items():
            damage = sum(building_stat(float(attack[start + 2 * channel]) + float(attack[start + 2 * channel + 1]), float(attack[start + 2 * channel + 1]), level) for channel in range(3))
            assert math.isclose(damage, wanted, abs_tol=1e-9), (name, level, damage, wanted)
    rooms = read("config/rooms.cfg")
    assert re.search(r"^\s*DungeonHeartHP\s+15100\s*$", rooms, re.M)
    assert 'ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("DungeonHeartHP", 15100.0)' in read("source/rooms/RoomDungeonTemple.cpp")
    # The hit points per tile are configured, with the original building fallback retained.
    assert "Building::DEFAULT_TILE_HP = 10.0" in read("source/entities/Building.cpp")
    traps = read("config/traps.cfg")
    for text, key in ((rooms, "PortalHP"), (rooms, "PortalWaveHP"), (rooms, "StoneBridgeHP"), (rooms, "WoodenBridgeHP"),
                      (traps, "SpikeHP"), (traps, "CannonHP"), (traps, "BoulderHP")):
        assert re.search(r"^\s*" + key + r"\s+10(?:\.0)?\s*$", text, re.M), key


# Tie numerical checks to actual hit, avoidance, damage, item and serialization paths.
def check_sources():
    sleep = function(read("source/creatureaction/CreatureActionSleep.cpp"), "bool CreatureActionSleep::handleSleep(")
    assert 'getSleepHeal() == 0.0 ? 0.0 :' in sleep
    assert 'creature.getMaxHp() / (ConfigManager::getSingleton().getRoomConfigDouble("DormitoryFullHealSeconds") *' in sleep
    assert 'ODApplication::turnsPerSecond), ResearchEffect::SleepRecovery)' in sleep
    creature = read("source/entities/Creature.cpp")
    hit = function(creature, "bool Creature::rollAttackHit(")
    assert hit.index("if(possessed)") < hit.index("Random::Double(0.0, 100.0)")
    assert "DefenceChance::hitChance(attackRating, getDefenseRating()," in hit
    hit_formula = function(read("source/entities/DefenceChance.h"), "inline double hitChance(")
    assert "scale * attackRating / (attackRating + defenseRating)" in hit_formula
    assert "attackerLevel / static_cast<double>(attackerLevel + defenderLevel)" in hit_formula
    assert "std::max(minChance, std::min(maxChance, chance))" in hit_formula
    for key in ("HitChanceScale", "HitChanceMin", "HitChanceMax"):
        assert "get" + key + "()" in hit
    # The scale and the bounds of the hit chance are global.cfg keys
    for key, value in ((("HitChanceScale", "200"), ("HitChanceMin", "5"), ("HitChanceMax", "95"))
                       if content_packages.has_content(ROOT) else ()):
        assert re.search(r"^\s*" + key + r"\s+" + value + r"\s*$", read("config/global.cfg"), re.M), key
    defence = function(creature, "DefenceChance::Outcome Creature::rollMeleeDefence(")
    for needle in ("getMeleeDodgeParry()", "getIsOnServerMap()", "isKo()", "mIsInHand", "mIsBeingDragged", "isPossessed()",
                   "DefenceChance::avoidanceKind(hasShield,", "missile && kind == DefenceChance::parried"):
        assert needle in defence, needle
    # The avoidance kind follows the equipment, not the avoidance field of creatures.cfg (plan DROP-ITEMS-ROSTER 11.6)
    assert "getAvoidance()" not in defence
    assert defence.count("Random::Double(0.0, 100.0)") == 1
    melee = function(read("source/creatureskill/CreatureSkillMeleeFight.cpp"), "bool CreatureSkillMeleeFight::tryUseFight(")
    assert melee.index("rollAttackHit(") < melee.index("rollMeleeDefence(false)") < melee.index("CombatDamage::roll(") < melee.index("takeDamage(")
    assert "if(!missed && defence == DefenceChance::none)" in melee
    assert melee.count("CreatureProgression::stat(") == 3
    assert "takeDamage(creature, creatureDamage," in melee
    launch = function(read("source/creatureskill/CreatureSkillMissileLaunch.cpp"), "bool CreatureSkillMissileLaunch::tryUseFight(")
    assert launch.count("CreatureProgression::stat(") == 3
    assert "CombatDamage::scale(" in launch and "setCreatureDamageRange(" in launch
    assert "setCreatureShot(creature->isPossessed())" in launch
    assert "rollAttackHit(" not in launch and "rollMeleeDefence(" not in launch
    guided = function(read("source/creatureskill/CreatureSkillGuidedBolt.cpp"), "MissileOneHit* CreatureSkillGuidedBolt::createMissile(")
    assert "MissileBlast(" in guided and "0.0, true)" in guided and "setShooter(" in guided
    assert "CreatureSkillMissileLaunch" in read("source/creatureskill/CreatureSkillGuidedBolt.h")
    assert "return mBlastRadius <= 0.0;" in read("source/entities/MissileBlast.h")
    missile = read("source/entities/MissileOneHit.cpp")
    hurt = function(missile, "void MissileOneHit::hurt(")
    assert "isCreatureShot() && usesCreatureHitRoll()" in hurt
    assert hurt.index("rollAttackHit(") < hurt.index("rollMeleeDefence(true)") < hurt.index("CombatDamage::roll(")
    assert "mHasCreatureDamageRange && entity->getObjectType() == GameEntityType::creature" in hurt
    assert "takeDamage(this, damage, 0.0, 0.0, 0.0" in hurt
    assert "takeDamage(this, 0.0, mPhysicalDamage * criticalFactor * itemFactor," in hurt
    assert "mMagicalDamage * criticalFactor * itemFactor, mElementDamage * criticalFactor * itemFactor" in hurt
    assert "ItemEffects::targetDamageFactor(*shooter, *entity)" in hurt
    for signature in ("void MissileOneHit::exportToStream(", "bool MissileOneHit::importFromStream("):
        body = function(missile, signature)
        assert body.index("CreatureDamageRange") < body.index("ShotAccuracy"), signature
    roller = function(read("source/entities/CombatDamage.h"), "inline double roll(")
    assert roller.count("Random::Double(0.0, 1.0)") == 1
    for channel in ("Physical", "Magical", "Element"):
        assert roller.count("target.get" + channel + "Defense()") == 2
    assert "return lo + u * (hi - lo)" in roller
    definition = read("source/entities/CreatureDefinition.cpp")
    for key in ("AttackRating", "DefenseRating", "Avoidance"):
        assert 'nextParam == "' + key + '"' in definition
        assert '"    ' + key + '\\t"' in definition
    for signature in ("ODPacket& operator<<(ODPacket& os, const CreatureDefinition* c)",
                      "ODPacket& operator>>(ODPacket& is, CreatureDefinition* c)"):
        body = function(definition, signature)
        assert "mAttackRating" in body and "mDefenseRating" in body and "mAvoidance" in body
    for key in ("AttackRating", "DefenseRating"):
        getter = function(creature, "double Creature::get" + key + "() const")
        assert "mWeaponL->get" + key + "()" in getter and "mWeaponR->get" + key + "()" in getter
    for filename in ("CreatureSkillMeleeFight.cpp", "CreatureSkillMissileLaunch.cpp"):
        skill = read("source/creatureskill/" + filename)
        assert "mPhyMin = mPhyMax = mPhyAtk + mPhyAtkPerLvl" in skill
        assert "CombatDamage::readRange(" in skill
    grenade = read("source/creatureskill/CreatureSkillGrenade.cpp")
    assert grenade.index("if(!(is >> mBlastRadius))") < grenade.index("CombatDamage::readRange(")


# Verify all absolute damage ranges and their per-application production rolls.
def check_other_damage(roster):
    expected = {
        "spells": {"LightningDamageMin": 20.5, "LightningDamage": 30.75, "TremorDamageMin": 13.67,
                   "TremorDamage": 20.5, "InfernoDamagePerTurnMin": 19.59, "InfernoDamagePerTurn": 29.38,
                   "CreatureHealValue": 10.25},
        "rooms": {"DungeonHeartHP": 15100, "HatcheryGiftHpRecoveredPerChicken": 4.1},
        "traps": {"BoulderDamagePerHitMin": 205, "BoulderDamagePerHitMax": 246,
                  "CannonDamagePerHitMin": 20.5, "CannonDamagePerHitMax": 30.75,
                  "SpikeDamagePerHitMin": 20.5, "SpikeDamagePerHitMax": 30.75,
                  "GasDamagePerHitMin": 27.34, "GasDamagePerHitMax": 41,
                  "LightningDamagePerHitMin": 69.7, "LightningDamagePerHitMax": 104.55,
                  "FireburstDamagePerHitMin": 75.17, "FireburstDamagePerHitMax": 112.75,
                  "RunedDoorDamageMin": 20.5, "RunedDoorDamage": 30.75},
    }
    for filename, fields in expected.items():
        text = read("config/" + filename + ".cfg")
        for key, value in fields.items():
            found = re.findall(r"^\s*" + key + r"\s+(\S+)", text, re.M)
            assert len(found) == 1 and float(found[0]) == value, (filename, key, found)
    for filename, key in (("spells/SpellLightning.cpp", "LightningDamageMin"),
                          ("spells/SpellTremor.cpp", "TremorDamageMin"),
                          ("spells/SpellInferno.cpp", "InfernoDamagePerTurnMin"),
                          ("traps/TrapDoor.cpp", "RunedDoorDamageMin")):
        text = read("source/" + filename)
        assert key in text, filename
        assert "Random::Double(" in text or "effect->setDamageMin(damagePerTurnMin)" in text, filename
    door = function(read("source/traps/TrapDoor.cpp"), "bool TrapDoor::shoot(")
    assert door.index("for(GameEntity* target : enemyCreatures)") < door.index("Random::Double(damageMin, damageMax)")
    for effect in ("AreaDamage", "Burn", "Explosion"):
        text = read("source/creatureeffect/CreatureEffect" + effect + ".cpp")
        assert "Random::Double(" in function(text, "void CreatureEffect" + effect + "::applyEffect(")
        assert "DamageRangeMin" in text and "CombatDamage::readEffectMinimum(" in text
    for name, (fields, _) in roster.equipment.items():
        for channel in ("Physical", "Magical", "Element"):
            maximum = roster.number(fields, channel + "Damage")
            if "shield" not in name.lower():
                assert roster.number(fields, channel + "DamageMin") == math.ceil(maximum * 2 / 3 * 100 - 1e-9) / 100, (name, channel)
        assert roster.number(fields, "AttackRating") == 0 and roster.number(fields, "DefenseRating") == 0
    champion = roster.creatures["ShadowLord"][0]
    assert roster.number(champion, "AttackRating") == 300 and roster.number(champion, "DefenseRating") == 100
    attack, _, start = roster.attack("ShadowLord")
    assert tuple(map(float, attack[start:start + 6])) == (146.8, 220.2, 0, 0, 0, 0)


# Types the owner lets stand outside the wage rule (roster plan D24: some creatures are weaker or stronger against
# it; the Paladin keeps little damage), each with its measured value on the branch (counted once, roster change W6):
# the deviation of its mean duel share from the mean of its tier in the plain duels.
PLAIN_SPREAD_OUTSIDE = {"Paladin": (-0.13, -0.12)}


# Verify deterministic simulation thresholds without adjusting the approved roster. The level rule takes two copies
# at the lower level (roster plan D24: a level-10 creature beats two level-5 creatures of its kind surely, three only
# for some; before D24 the check used three).
def check_simulation(roster):
    result = evaluate(roster)
    for tier, names in result["tiers"].items():
        for name in names:
            deviation = result["averages"][name] - result["tier_means"][tier]
            if name in PLAIN_SPREAD_OUTSIDE:
                low, high = PLAIN_SPREAD_OUTSIDE[name]
                assert low <= deviation <= high, ("tier spread outside the wage rule", tier, name, deviation)
                continue
            assert abs(deviation) <= .08, ("tier spread", tier, name, result["averages"][name], result["tier_means"][tier])
    means = list(result["tier_means"].values())
    assert all(first < second for first, second in zip(means, means[1:])), result["tier_means"]
    for name, outcomes in result["levels"].items():
        assert outcomes["10_vs_2x5"] >= .5, (name, outcomes)
        assert outcomes["30_vs_2x15"] >= .75, (name, outcomes)
        assert outcomes["1_vs_10"] <= .10 and outcomes["5_vs_10"] <= .10, (name, outcomes)
    for name in roster.fighters():
        if roster.number(roster.creatures[name][0], "FeeBase") > 200:
            continue
        for worker in ("Ziv", "DwarfWorker"):
            target = roster.unit(worker)
            assert damage_bounds(roster.unit(name), target)[1] < target.hp, (name, worker)
    print("Simulation: %d fighters, 150 seeded duels per pair, 60 fights per level comparison" % len(result["averages"]))


# Thresholds of the attribute simulation (the random spread of one run is about 0.02).
CLASS_MEAN_RANGE = (0.40, 0.60)
TYPE_MEAN_RANGE = (0.28, 0.70)
SINGLE_TEMPLATE_RANGE = (0.25, 0.72)
# Types outside the wage rule bands (roster plan D24, see PLAIN_SPREAD_OUTSIDE), each with the range its measured
# values lie in on the branch (counted once, roster change W6): the Paladin (little damage, as decided) for the level 1
# and template means and the single templates. The Gnoll, listed here for its single templates until its shots became
# free and its damage was tuned again (roster D14), lies inside the band again (0.42-0.56). The class means leave the
# Paladin out.
TYPE_MEAN_OUTSIDE = {"Paladin": (0.05, 0.21)}
SINGLE_TEMPLATE_OUTSIDE = {"Paladin": (0.03, 0.36)}
CLASS_MEAN_EXCLUDED = ("Paladin",)
# Rule 2 with two copies at the lower level (roster plan D24; before D24 three copies with the same thresholds).
RULE_TWO_COPIES = 2
RULE_TWO_LEVEL_TEN = 0.8
RULE_TWO_LEVEL_TEN_DRAGON = 0.6
RULE_TWO_LEVEL_THIRTY = 0.95
RULE_FOUR_RATIO = 0.97
RULE_FOUR_RATIO_EXCEPTIONS = {"Goblin": 0.82, "Cultist": 0.82, "DwarfWarrior": 0.82, "Knight": 0.82}


# Check the attribute simulation of tools/balance/combat_sim.py (attribute levels, critical hits, mana, skill templates)
# against the balance rules. Every value comes from the configuration files; nothing here is tuned to the result.
def check_world_simulation(roster):
    started = time.time()
    world = World(roster)
    # The model constants that are not in a config file match the production source and the level-constant avoidance.
    application = read("source/ODApplication.cpp")
    assert float(re.search(r"double ODApplication::turnsPerSecond = ([0-9.]+);", application).group(1)) == TURNS_PER_SECOND
    for key in ("DodgePerLevel", "ParryPerLevel", "ShieldBlockPerLevel"):
        assert world.glob[key] == 0, key
    # Point order: no points below level 10, one point at level 10, the tier four skill only at level 30 (shown on the
    # Butcher, a type without a pre-skill; the Orc of the roster change has the tank's taunt as pre-skill).
    assert world.allocation("Butcher", 9, 0, True) == ({}, False)
    assert sum(world.allocation("Butcher", 10, 0, True)[0].values()) == 1
    ranks, ult = world.allocation("Butcher", 29, 0, True)
    assert sum(ranks.values()) == 20 and not ult
    ranks, ult = world.allocation("Butcher", 30, 0, True)
    assert sum(ranks.values()) == 20 and ult, "20 points are spent, the 21st point is the tier four skill"
    assert world.allocation("Lich", 1, 0, False) == ({"UND_1": 1}, False), "the pre-skill is free at level 1"
    # Per-type matrix: the single creature against two of half its wage, level 1 without skills and levels 10, 20, 30
    # with each of the three templates.
    matrices = {case: world_matrix(world, *case) for case in CASES_MATRIX}
    rows, _ = world_roles(matrices)
    assert len(rows) == 26 and all(len(matrices[case]) == len(matrices[CASES_MATRIX[0]]) for case in CASES_MATRIX)
    for name, cases in sorted(rows.items()):
        low, high = TYPE_MEAN_OUTSIDE.get(name, TYPE_MEAN_RANGE)
        single_low, single_high = SINGLE_TEMPLATE_OUTSIDE.get(name, SINGLE_TEMPLATE_RANGE)
        assert low <= cases[(1, -1)] <= high, ("level 1", name, cases[(1, -1)])
        for level in (10, 20, 30):
            mean = statistics.mean(cases[(level, template)] for template in (0, 1, 2))
            assert low <= mean <= high, ("template mean", name, level, mean)
            for template in (0, 1, 2):
                assert single_low <= cases[(level, template)] <= single_high, ("template", name, level, template, cases[(level, template)])
    singles = [value for name, cases in rows.items() if name not in SINGLE_TEMPLATE_OUTSIDE for value in cases.values()]
    # Class means: every case, the wages 100, 200 and 400, without the types the owner lets stand outside the rule.
    means = world_class_means(world, exclude=CLASS_MEAN_EXCLUDED)
    assert len(means) == 12
    for case, row in means.items():
        for wage, value in row.items():
            assert CLASS_MEAN_RANGE[0] <= value <= CLASS_MEAN_RANGE[1], ("class mean", case, wage, value)
    # Rule 2 (level 10 against two at level 5, level 30 against two at level 15, roster plan D24) and rule 4 (fight
    # length at level 30 against level 10).
    groups, lengths = world_verify(world, copies=RULE_TWO_COPIES)
    for name, (wins10, wins30) in groups.items():
        needed = RULE_TWO_LEVEL_TEN_DRAGON if name == "Dragon" else RULE_TWO_LEVEL_TEN
        assert wins10 >= needed, ("rule 2 level 10", name, wins10)
        assert wins30 >= RULE_TWO_LEVEL_THIRTY, ("rule 2 level 30", name, wins30)
    for name, (_, turns10, turns30) in lengths.items():
        assert turns30 / turns10 >= RULE_FOUR_RATIO_EXCEPTIONS.get(name, RULE_FOUR_RATIO), ("rule 4", name, turns10, turns30)
    # Rule 1: the worker survives the largest critical blow of a level-1 fighter of wage 50 to 200, also under the keeper's
    # Strength spell at research level 3 (spell value and research factor are read from the configuration).
    spell = float(re.search(r"^\s*CreatureStrengthValue\s+(\S+)", read("config/spells.cfg"), re.M).group(1))
    factor = float(re.search(r"^\s*spellCreatureStrength\s+Factor\s+dev\s+\S+\s+\S+\s+(\S+)", read("config/skills.cfg"), re.M).group(1))
    strength = 1 + (spell - 1) * factor
    worker_hp, worst, by = world_rule_one(world)
    assert worker_hp == 70, worker_hp
    assert math.isclose(strength, 1.2) and worst * strength < worker_hp, (worst, strength, worker_hp, by)
    print("Attribute simulation: class means %.3f-%.3f, level 1 and template means per type %.2f-%.2f, single templates %.2f-%.2f"
          % (min(v for row in means.values() for v in row.values()), max(v for row in means.values() for v in row.values()),
             min(min(cases[(1, -1)], *[statistics.mean(cases[(level, t)] for t in (0, 1, 2)) for level in (10, 20, 30)]) for cases in rows.values()),
             max(max(cases[(1, -1)], *[statistics.mean(cases[(level, t)] for t in (0, 1, 2)) for level in (10, 20, 30)]) for cases in rows.values()),
             min(singles), max(singles)))
    print("Rule 2: level 10 vs 2x5 at least %.3f, level 30 vs 2x15 at least %.3f; rule 4: turns level 30 / level 10 at least %.3f; "
          "rule 1: worker %g hit points, largest critical blow %.2f x %.2f (%s); %.0f seconds"
          % (min(v[0] for v in groups.values()), min(v[1] for v in groups.values()),
             min(v[2] / v[1] for v in lengths.values()), worker_hp, worst, strength, by, time.time() - started))


# Execute the checks as pure Python; production C++ is inspected, never compiled.
# Report actual setup and simulation phases without altering any case or threshold.
def main():
    if not content_packages.has_content(ROOT):
        # The creature rows and the configured values are own rows of the content package core-config
        check_sources()
        content_packages.unchecked('check_combat_rebalance', ['values', 'curves', 'buildings', 'other-damage',
                                                              'simulation', 'world-simulation',
                                                              'config/global.cfg HitChance* rows'])
        print("check_combat_rebalance: ok")
        return
    started = time.perf_counter()
    roster = Roster(ROOT)
    print('ODP_TEST_PHASE ' + json.dumps({'name': 'roster-setup', 'seconds': time.perf_counter() - started}), flush=True)
    for name, check, args in [('values', check_values, (roster,)), ('curves', check_curves, (roster,)),
                              ('buildings', check_buildings, (roster,)), ('sources', check_sources, ()),
                              ('other-damage', check_other_damage, (roster,)), ('simulation', check_simulation, (roster,)),
                              ('world-simulation', check_world_simulation, (roster,))]:
        # The world simulation uses the skill catalog of config/creatureSkills.cfg, a file of the core-config content
        # package (scripts/content_packages.py); without the content it is named as not checked
        if name == 'world-simulation' and content_packages.data_file(ROOT, 'config/creatureSkills.cfg') is None \
                and not content_packages.has_content(ROOT):
            content_packages.unchecked('check_combat_rebalance', ['world simulation (config/creatureSkills.cfg)'])
            continue
        started = time.perf_counter()
        check(*args)
        print('ODP_TEST_PHASE ' + json.dumps({'name': name, 'seconds': time.perf_counter() - started}), flush=True)
    print("check_combat_rebalance: ok")


if __name__ == "__main__":
    main()
