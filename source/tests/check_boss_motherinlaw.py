"""Check the boss of wing 2 (die Schwiegermutter, class MotherInLaw) and the boss room (wing 2 plan J3, G1-G3).

The creature definition and the rolling pin are own rows of the content package core-config (config/creatures.cfg and
config/equipments.cfg); without the content they are named as not checked and the code is checked. The values are the
first estimates of the plan, counted once on this branch: level 10 comes from the level file; the base values of the
Orc with 5 times its health (MinHP 35.5 x 5 = 177.5, HP/Level 1 x 5 = 5) and 2 times its strike (the Melee line of the
Orc with EleAtk 8 x 2, EleAtkPerLvl 0.15 x 2, EleMin 5.99 x 2, EleMax 8.08 x 2); the abilities cost the keeper 3000, 6600
and 6750 mana with cooldowns of 28, 35 and 42 turns (20, 25 and 30 s at 1.4 turns per second)."""
from pathlib import Path
import re
import sys

repo = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(repo / "scripts"))
import content_packages  # noqa: E402

#: True when the content packages are present (the tables come with their own rows)
WITH_CONTENT = content_packages.has_content(repo)


def read(path):
    """The text of a repository file or game data file; a mixed table comes with its own rows."""
    return content_packages.read_text(repo, path)


def block_of(table, name):
    """The [Creature] or [Equipment] block with the given Name line."""
    for block in re.findall(r"^\[(?:Creature|Equipment)\]\n(.*?)^\[/(?:Creature|Equipment)\]", table, re.M | re.S):
        if re.search(rf"^\s+Name\s+{re.escape(name)}\s*$", block, re.M):
            return block
    raise AssertionError(f"no block named {name}")


def value(block, key):
    """The values of the first line of the block that starts with the key."""
    match = re.search(rf"^\s+{re.escape(key)}\s+(.+?)\s*$", block, re.M)
    assert match is not None, f"no line {key}"
    return match.group(1).split()


if WITH_CONTENT:
    creatures = read("config/creatures.cfg").replace("\r\n", "\n")
    orc = block_of(creatures, "Orc")
    boss = block_of(creatures, "MotherInLaw")
    assert value(boss, "Boss") == ["1"], "the boss flag"
    assert value(boss, "CreatureJob") == ["Fighter"]
    assert value(boss, "MeshName") == ["MotherInLaw.mesh"]
    assert value(boss, "FallbackMeshName") == ["Orc.mesh"], "the Orc model while the boss model is not delivered"
    # today's flame effect at her mouth: the Mouth bone of her model sits in front of her mouth (plan G5)
    assert value(boss, "MouthEffect") == ["Flame", "Mouth"], "today's flame effect at her mouth"
    assert value(boss, "Abilities") == ["remedy", "glare", "dragon", "monologue"], "the four ability names"
    assert value(boss, "WeaponSpawnR") == ["RollingPin"], "one weapon, the rolling pin"
    assert "WeaponSpawnL" not in boss, "the other hand stays free"

    # The base values of the Orc, 5 times its health
    assert float(value(boss, "MinHP")[0]) == float(value(orc, "MinHP")[0]) * 5 == 177.5
    assert float(value(boss, "HP/Level")[0]) == float(value(orc, "HP/Level")[0]) * 5 == 5.0
    for key in ("GroundMoveSpeed", "PhysicalDefense", "PhysicalDef/Level", "MagicalDefense", "MagicalDef/Level",
                "ElementDefense", "ElementDef/Level", "AttackRating", "DefenseRating", "Strength", "Dexterity", "Life",
                "StrengthPerLevel", "DexterityPerLevel", "LifePerLevel", "PossessManaCost"):
        assert value(boss, key) == value(orc, key), f"{key} of the Orc"

    # 2 times the strike of the Orc, with the cooldown of a normal strike
    orc_melee = [float(v) for v in value(orc, "Melee")]
    boss_melee = [float(v) for v in value(boss, "Melee")]
    assert boss_melee[:3] == orc_melee[:3] == [2.0, 1.0, 1.0], "cooldown, warmup and level of the strike"
    assert [round(b, 6) for b in boss_melee[3:]] == [round(o * 2, 6) for o in orc_melee[3:]], "double strike damage"
    assert boss_melee[3:] == [0.0, 0.0, 0.0, 0.0, 16.0, 0.3, 0.0, 0.0, 0.0, 0.0, 11.98, 16.16]

    # The abilities: cooldown in turns, warmup, keeper mana, level, then their values
    assert [float(v) for v in value(boss, "BossGlare")] == [28, 1, 3000, 1, 4, 8, 0.7, 0.7], "reproachful look"
    assert [float(v) for v in value(boss, "BossFireCone")] == [35, 1, 6600, 1, 4, 90, 5, 0.5, 2], "house dragon"
    assert [float(v) for v in value(boss, "BossMonologue")] == [42, 1, 6750, 1, 4, 6], "endless monologue"
    skills = boss[boss.index("[CreatureSkills]"):boss.index("[/CreatureSkills]")]
    lines = [line.split()[0] for line in skills.splitlines()[1:] if line.strip() and not line.strip().startswith("#")]
    assert lines == ["Melee", "BossGlare", "BossFireCone", "BossMonologue"], "one strike and three abilities, nothing else"

    # No needs and no skill tree: she stands in place of the heart
    for key in ("WakefulnessLost/Turn", "HungerGrowth/Turn", "UrgeGrowth/Turn", "ThirstGrowth/Turn", "FeeBase",
                "FeePerLevel"):
        assert value(boss, key) == ["0"], f"no {key}"
    for key in ("SkillGroup", "SkillFamily", "PreSkill", "TierFourSkill"):
        assert value(boss, key) == ["none"], f"no {key}"
    assert "[MoodModifiers]" not in boss, "no mood"
    behaviours = boss[boss.index("[CreatureBehaviours]"):boss.index("[/CreatureBehaviours]")]
    assert "AttackEnemy" in behaviours and "Flee" not in behaviours and "Leave" not in behaviours, "she never runs away"

    # The rolling pin: a one-handed club with the strike cooldown of the Orc axe
    equipments = read("config/equipments.cfg").replace("\r\n", "\n")
    pin = block_of(equipments, "RollingPin")
    assert value(pin, "MeshName") == ["RollingPin.mesh"]
    assert value(pin, "WeaponType") == ["club"] and value(pin, "Hands") == ["1"]
    assert value(pin, "CooldownNbTurns") == value(block_of(equipments, "BasicAxeOrc"), "CooldownNbTurns") == ["2"]

    # No portal brings her
    assert "MotherInLaw" not in read("config/factions.cfg")
else:
    content_packages.unchecked("check_boss_motherinlaw", ["boss definition and rolling pin (own rows of "
                                                          "config/creatures.cfg and config/equipments.cfg)"])

# The definition carries the new keys through every path
definition = read("source/entities/CreatureDefinition.cpp")
for text in ("mBoss(def.mBoss)", "os << c->mBoss;", "is >> c->mBoss;", 'nextParam == "Boss"',
             'nextParam == "FallbackMeshName"', 'nextParam == "MouthEffect"', 'nextParam == "Abilities"',
             '"    Boss\\t"', '"    FallbackMeshName\\t"', '"    MouthEffect\\t"', '"    Abilities\\t"'):
    assert text in definition, text
assert "CreatureDefinition::setMeshExistsCheck" in read("source/ODApplication.cpp"), "the fallback model is chosen"

# The boss rules in the game
creature = read("source/entities/Creature.cpp")
move = creature[creature.index("double Creature::getMoveSpeed(Tile* tile) const"):]
move = move[:move.index("\n}\n")]
assert "getBoundBossRoom(bossRoom)" in move and "BossRules::mayEnterTile" in move, "confined in its automatic fight and possessed"
pickup = creature[creature.index("A creature controlled by a player cannot be picked up"):]
assert "isBoss()" in pickup[:400], "never held in the hand"
slap = creature[creature.index("bool Creature::canSlap(Seat* seat)"):]
slap = slap[:slap.index("\n}\n")]
assert "mDefinition->isBoss()" in slap, "the keeper's hand never slaps her"
has_mana = creature[creature.index("bool Creature::hasManaFor(const CreatureSkill& skill) const"):]
assert "BossRules::keeperCanPay(getSeat()->getMana()" in has_mana[:400], "the keeper mana gates the abilities"
pay_mana = creature[creature.index("void Creature::payManaFor(const CreatureSkill& skill)"):]
assert "getSeat()->takeMana(cost)" in pay_mana[:800], "the keeper pays the abilities"
assert creature.count("isSilenced()") >= 3, "the monologue silences support skills, fight skills and possession"
assert "handleBossIdle()" in creature

# She stays at level 10 (owner decision 2026-12-12): no experience, no level from a gift or a soul crystal
receive = creature[creature.index("void Creature::receiveExp(double experience)"):]
assert "BossRules::gainsExperience(mDefinition->isBoss())" in receive[:600], "no experience"
level_up = creature[creature.index("void Creature::checkLevelUp()"):]
assert "BossRules::gainsExperience(mDefinition->isBoss())" in level_up[:300], "no level from experience"
assert "BossRules::levelAfterRaise(mDefinition->isBoss(), getLevel(), 1, MAX_LEVEL)" in read(
    "source/entities/CreatureEquipmentAI.cpp"), "no level from a soul crystal"
assert "BossRules::levelAfterRaise(creature->getDefinition()->isBoss()" in read(
    "source/giftboxes/GiftBoxBonus.cpp"), "no level from a level-up gift"

skills = read("source/creatureskill/CreatureSkillBoss.cpp")
for name in ("BossGlare", "BossFireCone", "BossMonologue"):
    assert f'"{name}"' in skills, name
assert "CreatureEffectGuilt" in skills and "CreatureEffectMonologue" in skills and "KIND_BURN" in skills

heart = read("source/rooms/RoomDungeonTemple.cpp")
attack = heart[heart.index("bool RoomDungeonTemple::canAttackHeart"):]
assert "!isHiddenByBoss()" in attack[:400], "the hidden heart cannot be attacked"
assert "BossRules::heartFalls(mBossSeen, livingBosses)" in heart, "the level is lost with the boss"
assert "hidden ? 0.0f : 1.0f" in heart, "the hidden heart is not shown"
assert "temple->getShownHealth()" in read("source/network/ODServer.cpp"), "her health in place of the heart's"

cmake = read("source/tests/CMakeLists.txt")
assert "add_boost_test(00-BossRules" in cmake and "test_BossRules.cpp" in cmake
print("boss motherinlaw checks passed")
