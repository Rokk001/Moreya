#!/usr/bin/env python3
"""Non-compiling check of the aggro of every creature and of the critical heals, damage over time and blasts
(combat system: A1-A12 aggro lists and target choice, CR1-CR4 critical rules).

Every rule is checked twice: a Python model written from the rule computes fixed scenarios whose expected results are
written in this file, and the C++ source of source/game/AggroRules.cpp and of the engine side (Creature, the fight
action, the skills and effects that heal, deal damage over time or throw a blast, the missiles) is checked for the
statements that implement the same rule. Nothing is compiled and the game is not started; the integration build
compiles and runs the code.

Usage: python -I source/tests/check_aggro_rules.py
Exit 0 and "aggro rules ok" when every item holds.

config/global.cfg ([GroupCombat] block) and config/creatureSkills.cfg are content (core-config package, found through
scripts/content_packages.py); without them the value checks of those tables are named as not checked and the models
run with the expected values.
"""
import os
import random
import re
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import content_packages  # noqa: E402

START = time.perf_counter()
FAILURES = []


def read(relative):
    """Returns the text of a file of the repository."""
    with open(os.path.join(ROOT, relative), encoding="utf-8") as handle:
        return handle.read()


def function(source, signature):
    """Returns the body of the function that starts with the signature (up to its closing brace)."""
    start = source.index(signature)
    brace = source.index("{", start)
    depth = 0
    for position in range(brace, len(source)):
        if source[position] == "{":
            depth += 1
        elif source[position] == "}":
            depth -= 1
            if depth == 0:
                return source[start:position + 1]
    raise AssertionError("no end of " + signature)


def check(condition, message):
    """Records a failed item."""
    if not condition:
        FAILURES.append(message)


RULES = read("source/game/AggroRules.cpp")
RULES_H = read("source/game/AggroRules.h")
CREATURE = read("source/entities/Creature.cpp")
CREATURE_H = read("source/entities/Creature.h")
MANAGER = read("source/game/CombatGroupManager.cpp")
FIGHT = read("source/creatureaction/CreatureActionFight.cpp")
MELEE = read("source/creatureskill/CreatureSkillMeleeFight.cpp")
MISSILE = read("source/entities/MissileOneHit.cpp")
BLAST = read("source/entities/MissileBlast.cpp")
DOT = read("source/creatureeffect/CreatureEffectDamageOverTime.cpp")
BLEED = read("source/creatureeffect/CreatureEffectBleed.cpp")
AREA = read("source/creatureeffect/CreatureEffectAreaDamage.cpp")
EXPLOSION_EFFECT = read("source/creatureeffect/CreatureEffectExplosion.cpp")
HEAL_EFFECT = read("source/creatureeffect/CreatureEffectHeal.cpp")
HOT_EFFECT = read("source/creatureeffect/CreatureEffectHealOverTime.cpp")
TAUNT = read("source/creatureskill/CreatureSkillTaunt.cpp")
FLURRY = read("source/creatureskill/CreatureSkillFlurry.cpp")
WHIRLWIND = read("source/creatureskill/CreatureSkillWhirlwind.cpp")
SPELL_HEAL = read("source/spells/SpellCreatureHeal.cpp")
CMAKE = read("CMakeLists.txt")
#: True when the content packages are present: config/global.cfg is a mixed table whose own rows come from them
CONTENT = content_packages.has_content(ROOT)
GLOBAL_CFG = content_packages.read_text(ROOT, "config/global.cfg")
SKILLS_CFG = (content_packages.read_text(ROOT, "config/creatureSkills.cfg")
              if content_packages.data_file(ROOT, "config/creatureSkills.cfg") else None)

# ------------------------------------------------------------------------------------------------ values
# The aggro keys of the [GroupCombat] block counted once for this branch: value and the mark of its documentation line
# (the switch shares are the owner's, every other value is a first estimate of the campaign world simulation)
SIMULATION = "Set by the campaign world simulation (K4)"
OWNER = "Owner decision"
EXPECTED_AGGRO_KEYS = {
    "AggroPerDamage": ("1", SIMULATION),
    "AggroPerHeal": ("0.5", SIMULATION),
    "AggroCriticalFactor": ("2", SIMULATION),
    "AggroTauntBonus": ("1000", SIMULATION),
    "AggroPerAction": ("10", SIMULATION),
    "AggroSwitchShareMelee": ("1.1", OWNER),
    "AggroSwitchShareRanged": ("1.3", OWNER),
    "AggroFightEndSeconds": ("10", SIMULATION),
}
if CONTENT:
    block = GLOBAL_CFG.split("[GroupCombat]")[1].split("[/GroupCombat]")[0]
    values = {}
    for line in block.splitlines():
        words = line.split("#")[0].split()
        if words and words[0].startswith("Aggro"):
            values[words[0]] = " ".join(words[1:])
    check(values == {key: value for key, (value, _) in EXPECTED_AGGRO_KEYS.items()},
          "V1: aggro keys of the [GroupCombat] block " + repr(values))
    documentation = GLOBAL_CFG.split("[GroupCombat]")[0]
    for key, (_, mark) in EXPECTED_AGGRO_KEYS.items():
        lines = [line for line in documentation.splitlines() if re.match(r"#\s+" + key + r"\s", line)]
        check(len(lines) == 1 and mark in lines[0], "V1: one documentation line for " + key + " marked " + mark)
else:
    values = {key: value for key, (value, _) in EXPECTED_AGGRO_KEYS.items()}
    content_packages.unchecked("check_aggro_rules", ["V1 aggro keys of the [GroupCombat] block of config/global.cfg"])
read_keys = set(re.findall(r'getGroupCombatConfigDouble\("(Aggro\w+)"\)', CREATURE))
check(read_keys == set(EXPECTED_AGGRO_KEYS), "V1: Creature reads exactly the aggro keys " + repr(sorted(read_keys)))
check("${SRC}/game/AggroRules.cpp" in CMAKE, "the build lists game/AggroRules.cpp")
SETTINGS = {
    "per_damage": float(values["AggroPerDamage"]), "per_heal": float(values["AggroPerHeal"]),
    "critical": float(values["AggroCriticalFactor"]), "taunt": float(values["AggroTauntBonus"]),
    "per_action": float(values["AggroPerAction"]), "melee": float(values["AggroSwitchShareMelee"]),
    "ranged": float(values["AggroSwitchShareRanged"]), "fight_end": float(values["AggroFightEndSeconds"]),
}
# The switch shares are fixed by the owner: 110 % in melee, 130 % at range
check(SETTINGS["melee"] == 1.1 and SETTINGS["ranged"] == 1.3, "A7: switch shares 110 % and 130 %")


# ------------------------------------------------------------------------------------------------ models of the rules
def damage_aggro(damage, critical):
    """Model of AggroRules::damageAggro."""
    if damage <= 0:
        return 0.0
    return damage * SETTINGS["per_damage"] * (SETTINGS["critical"] if critical else 1.0)


def heal_aggro(healed, critical):
    """Model of AggroRules::healAggro."""
    if healed <= 0:
        return 0.0
    return healed * SETTINGS["per_heal"] * (SETTINGS["critical"] if critical else 1.0)


def action_aggro(critical):
    """Model of AggroRules::actionAggro."""
    return SETTINGS["per_action"] * (SETTINGS["critical"] if critical else 1.0)


def taunt_aggro(own, highest):
    """Model of AggroRules::tauntAggro."""
    return max(own, highest) + SETTINGS["taunt"]


def target_order(entries, current, share):
    """Model of AggroRules::targetOrder on (name, aggro) tuples: highest aggro first, then the name; the current
    target first while no other entry exceeds share times its aggro."""
    order = sorted((e for e in entries if e[1] > 0), key=lambda e: (-e[1], e[0]))
    names = [e[0] for e in order]
    if current in names:
        current_aggro = dict(order)[current]
        if not (order[0][0] != current and order[0][1] > current_aggro * share):
            names.remove(current)
            names.insert(0, current)
    return names


def choose_target(entries, current, ranged, reachable, nearest):
    """Model of Creature::searchBestTargetInList after the forced targets: the first reachable enemy of the aggro
    order, else (no aggro or none reachable) the nearest reachable enemy."""
    share = SETTINGS["ranged"] if ranged else SETTINGS["melee"]
    for name in target_order(entries, current, share):
        if name in reachable:
            return name
    return nearest


# ------------------------------------------------------------------------------------------------ A1 / A2 / A3 lists
class Fighter:
    """A creature of the model fight with its aggro list."""

    def __init__(self, name, side, role):
        self.name, self.side, self.role, self.aggro, self.ko = name, side, role, {}, False

    def add(self, source, amount):
        """Model of Creature::addAggro: only enemies, only living sources, only amounts above 0."""
        if amount > 0 and source.side != self.side and not source.ko and not self.ko:
            self.aggro[source.name] = self.aggro.get(source.name, 0.0) + amount


def fight_of_two_groups():
    """A fight of two groups of five: every damage dealer and tank hits one enemy, every healer heals its tank."""
    red = [Fighter("R" + str(i), "red", role) for i, role in enumerate(["tank", "healer", "melee", "melee", "ranged"])]
    blue = [Fighter("B" + str(i), "blue", role) for i, role in enumerate(["tank", "healer", "melee", "melee", "ranged"])]
    for own, enemies in ((red, blue), (blue, red)):
        for index, fighter in enumerate(own):
            if fighter.role == "healer":
                # A3: the heal on its tank: the healer is put on the list of every enemy in the fight
                for enemy in enemies:
                    enemy.add(fighter, heal_aggro(40.0, False))
            else:
                target = enemies[index % len(enemies)]
                target.add(fighter, damage_aggro(25.0, False))
                # every enemy sees every fighter: the hit enemy fights back, the others keep their own lists
    return red + blue


fighters = fight_of_two_groups()
check(all(f.aggro and all(v > 0 for v in f.aggro.values()) for f in fighters),
      "A1: after a fight of two groups every fighter has a list with values")
healers = [f for f in fighters if f.role == "healer"]
for healer in healers:
    enemies = [f for f in fighters if f.side != healer.side]
    check(all(healer.name in e.aggro for e in enemies), "A3: the healer " + healer.name + " is on every enemy's list")
check(damage_aggro(200.0, False) == 2 * damage_aggro(100.0, False), "A2: twice the damage gives twice the aggro")
check(damage_aggro(0.0, False) == 0.0 and heal_aggro(0.0, False) == 0.0, "A2/A3: nothing done, no aggro")
check(damage_aggro(100.0, False) == 100.0, "A2: 100 damage gives 100 aggro (AggroPerDamage 1)")
check(heal_aggro(100.0, False) == 50.0, "A3: 100 healed gives 50 aggro (AggroPerHeal 0.5)")

rules_damage = function(RULES, "double damageAggro(")
check("damage * settings.mPerDamage * criticalFactor(critical, settings)" in rules_damage, "A2: damage x AggroPerDamage")
check("healed * settings.mPerHeal * criticalFactor(critical, settings)" in function(RULES, "double healAggro("),
      "A3: healed x AggroPerHeal")
check("std::map<std::string, double> mAggroList;" in CREATURE_H, "A1: every creature keeps its aggro list")
add_aggro = function(CREATURE, "void Creature::addAggro(")
check("isAlliedSeat(source.getSeat())" in add_aggro and "source.isKo()" in add_aggro and
      "mAggroList[source.getName()] += amount;" in add_aggro, "A1: only enemies add aggro, by name")
take_damage = function(CREATURE, "double Creature::takeDamage(")
check("addAggro(*aggroSource, AggroRules::damageAggro(damageDone, criticalHit, getAggroSettings()))" in take_damage,
      "A2: the damage done adds the damage aggro of the attacker")
check("aggroShot->getShooterName()" in take_damage, "A2: a missile counts for its shooter")
heal_from = function(CREATURE, "double Creature::healFromCreature(")
check("caster->addAggroOnEnemiesInFight(*this, AggroRules::healAggro(healed, critical, getAggroSettings()))" in heal_from,
      "A3: a heal adds the heal aggro of the caster on the lists of the enemies in the fight")
in_fight = function(CREATURE, "std::vector<Creature*> Creature::getEnemiesInFight(")
check("groups.getGroupOf(getName())" in in_fight and "groups.getGroupOf(ally.getName())" in in_fight and
      in_fight.count("sideNames.insert(") == 4, "A3: the side of the caster is the caster, the ally and their groups")
check("onSideLists.count(creature->getName()) > 0" in in_fight and "seenBySide.count(creature) > 0" in in_fight and
      "sideNames.count(creature->getAggroTargetName()) > 0" in in_fight and
      "(it->second > 0.0) && (sideNames.count(it->first) > 0)" in in_fight and "sideEntities.count(*it) > 0" in in_fight,
      "A3: an enemy is in the fight when it is engaged with any creature of the side (list, target, sight)")


def enemies_in_fight(caster, ally, groups, enemies):
    """Model of Creature::getEnemiesInFight: the side is the caster, the ally and the members of their groups; an
    enemy is in the fight when it has a side creature on its list or as target, sees one, is seen by one, or is on the
    list of one. groups: name -> members; enemies: name -> (list, target, sees, seen_by)."""
    side = {caster, ally}
    for name in (caster, ally):
        side |= set(groups.get(name, []))
    found = []
    for name in sorted(enemies):
        aggro_list, target, sees, seen_by = enemies[name]
        if (any(entry in side and value > 0 for entry, value in aggro_list.items()) or target in side or
                sees & side or seen_by & side):
            found.append(name)
    return found


# The healer heals the rogue; the orc fights the tank of the healer's group and sees neither healer nor rogue, the
# goblin is seen by the archer of the group, the troll fights another group, the bat has only the rogue on its list
GROUP = ["Tank", "Healer", "Rogue", "Archer", "Mage"]
FIGHT = {"Orc": ({"Tank": 300.0}, "Tank", set(), set()), "Goblin": ({}, "", set(), {"Archer"}),
         "Troll": ({"Other": 50.0}, "Other", {"Other"}, set()), "Bat": ({"Rogue": 5.0}, "", set(), set())}
check(enemies_in_fight("Healer", "Rogue", {m: GROUP for m in GROUP}, FIGHT) == ["Bat", "Goblin", "Orc"],
      "A3: a heal reaches every enemy engaged with the group (Orc by the tank, Goblin by the archer's sight)")
check(enemies_in_fight("Healer", "Rogue", {}, FIGHT) == ["Bat"],
      "A3: without groups only the enemies of the caster and the ally")
heal_allies = read("source/creatureskill/CreatureSkillDrainHealAllies.cpp")
check("ally->healFromCreature(creature, share, true);" in heal_allies and "->heal(" not in heal_allies,
      "A3/CR1: the ally heal of DRAIN_HEAL_ALLIES goes through the heal path with heal aggro")
# Shields and strengthenings: the protected ally is noted, its enemies get the action aggro too
support_body = function(CREATURE, "void Creature::addSupportActionAggro()")
check("getEnemiesInFight(*this)" in support_body and "getEnemiesInFight(*ally)" in support_body and
      "mSupportActionAllies.clear();" in support_body and "enemy->addAggro(*this, amount);" in support_body,
      "A3: a support cast gives the action aggro once to the enemies of the caster and of every protected ally")
for name in ("void Creature::giveSkillShield(", "void Creature::giveSkillHealOverTime("):
    check("noteSupportActionAlly(target);" in function(CREATURE, name), "A3: " + name.split("::")[1] + " notes the ally")
NOTED = {"source/creatureskill/CreatureSkillBuffAllyDefense.cpp": "creature->noteSupportActionAlly(*target);",
         "source/creatureskill/CreatureSkillAuraAlly.cpp": "creature->noteSupportActionAlly(*ally);",
         "source/creatureskill/CreatureSkillAuraAllyDefense.cpp": "creature->noteSupportActionAlly(*ally);"}
for path, statement in NOTED.items():
    check(read(path).count(statement) == 1, "A3: " + path + " notes every strengthened ally")
for path in ("source/creatureskill/CreatureSkillHealAlly.cpp", "source/creatureskill/CreatureSkillHealArea.cpp",
             "source/creatureskill/CreatureSkillHealInstant.cpp"):
    text = read(path)
    check("healFromCreature(creature, " in text and "->heal(" not in text, "A3/CR1: " + path + " heals by the caster")
check("effect->setCasterName(creature->getName());" in read("source/creatureskill/CreatureSkillHealSelf.cpp"),
      "A3/CR1: the self heal names its caster")
check("creature.healFromCreature(caster, mEffectValue * getTurnFraction(), true);" in HEAL_EFFECT,
      "A3/CR1: the heal effect heals by its caster")
check(HOT_EFFECT.count("creature.healFromCreature(caster, ") == 2 and "creature.heal(" not in HOT_EFFECT,
      "A3/CR1: the heal over time heals by its caster (burst and tick)")
support_hook = "addSupportActionAggro();"
check(CREATURE.count(support_hook) == 2, "A3/A4: both uses of a support skill add the action aggro")
upkeep = function(CREATURE, "void Creature::doUpkeep()")
check(upkeep.index("tryUseSupport(*getGameMap(), this)") < upkeep.index(support_hook),
      "A3/A4: the action aggro follows a used support skill")

# ------------------------------------------------------------------------------------------------ A4 taunt and tank
# Right after a taunt the tank leads the list even against a damage dealer with clearly more damage
enemy = Fighter("Orc", "blue", "melee")
tank = Fighter("Knight", "red", "tank")
rogue = Fighter("Rogue", "red", "melee")
enemy.add(tank, damage_aggro(100.0, False))
enemy.add(rogue, damage_aggro(5000.0, False))
own = enemy.aggro["Knight"]
enemy.add(tank, taunt_aggro(own, max(enemy.aggro.values())) - own)
check(enemy.aggro["Knight"] == 6000.0 and enemy.aggro["Rogue"] == 5000.0, "A4: taunt values " + repr(enemy.aggro))
check(choose_target(list(enemy.aggro.items()), "Rogue", False, {"Knight", "Rogue"}, "Rogue") == "Knight",
      "A4: right after the taunt the tank leads the taunted enemy's list")
check("return std::max(ownAggro, highestAggro) + settings.mTauntBonus;" in function(RULES, "double tauntAggro("),
      "A4: the taunt puts AggroTauntBonus on top of the highest aggro")
check("enemy->addTauntAggro(*creature);" in TAUNT and "new CreatureEffectTaunt(" in TAUNT,
      "A4: the taunt keeps its effect and adds the taunt aggro")
# Every tank skill action finds an aggro entry: support skills (defence boost, self heal, shields) by the action
# aggro, the block, parry and dodge by the action aggro on the attacker's list, the counter blow and the damage
# thrown back by the damage aggro
rules_skill = function(CREATURE, "double Creature::applySkillDamageRules(")
check("mSkillBlockedHit = true;" in rules_skill and "source->addActionAggro(*this);" in rules_skill,
      "A4: a block adds the aggro of the tank on the attacker's list")
check("source->takeDamage(this, reflected" in rules_skill, "A4: damage thrown back is damage of the tank")
check("creature->addActionAggro(*target);" in MELEE and "defence != DefenceChance::none" in MELEE,
      "A4: a dodge, parry or shield block adds the defender's aggro on the attacker's list")
check("defendedShooter->addActionAggro(*target);" in MISSILE, "A4: an avoided shot adds the defender's aggro")
check(action_aggro(False) == 10.0, "A4: an action without amount gives AggroPerAction")
check("melee->tryUseFight(" in function(CREATURE, "void Creature::skillMeleeBlow("),
      "A4: the counter blow is a melee blow (damage aggro)")
# Every combat skill without damage is an action with aggro on the list of each enemy it affects (K-D19)
ACTION_SKILLS = {"Weak": ("target->addActionAggro(*creature);", 1), "Slow": ("target->addActionAggro(*creature);", 1),
                 "Hold": ("target->addActionAggro(*creature);", 1), "Mark": ("target->addActionAggro(*creature);", 1),
                 "Freeze": ("attackedCreature->addActionAggro(*creature);", 1)}
for kind, (statement, count) in ACTION_SKILLS.items():
    body = function(read("source/creatureskill/CreatureSkill" + kind + ".cpp"), "::tryUseFight(")
    check(body.count(statement) == count and "addCreatureEffect(" in body[:body.index(statement)],
          "A4: " + kind + " adds the action aggro to every enemy it affects")
whirl = function(WHIRLWIND, "::tryUseFight(")
check(whirl.count("addActionAggro(*creature);") == 2 and
      whirl.index("attackedCreature->addActionAggro(*creature);") < whirl.index("attackedCreature->loseSkillFightTarget();")
      and whirl.index("enemy->addActionAggro(*creature);") < whirl.index("enemy->loseSkillFightTarget();"),
      "A4/A9: every pushed enemy gets the action aggro before LOSE_TARGET drops its current target")
check('healFromCreature(this, getMaxHp() * getSkillPropertyValue("REGEN", 0, 0.0) / 100.0, true);' in upkeep and
      'heal(getMaxHp() * getSkillPropertyValue("REGEN"' not in upkeep.replace("healFromCreature(this, ", ""),
      "A4/CR1: the REGEN self heal of the tank generates heal aggro and can be critical")
# A Weak on 3 enemies (SPREAD) puts AggroPerAction on each of the 3 lists
weak_targets = [Fighter(name, "blue", "melee") for name in ("Orc", "Troll", "Goblin")]
mage = Fighter("Mage", "red", "ranged")
for weak_target in weak_targets:
    weak_target.add(mage, action_aggro(False))
check([t.aggro for t in weak_targets] == [{"Mage": 10.0}] * 3, "A4: a Weak with SPREAD gives 10 aggro on 3 lists")
# No general tank factor: the role is not read by the aggro amounts
for name in ("double damageAggro(", "double healAggro(", "double actionAggro("):
    check("Role" not in function(RULES, name), "A4: no tank factor in " + name)

# ------------------------------------------------------------------------------------------------ A5 critical
check(damage_aggro(100.0, True) > damage_aggro(100.0, False) and heal_aggro(100.0, True) > heal_aggro(100.0, False)
      and action_aggro(True) > action_aggro(False), "A5: a critical action generates clearly more aggro")
check(damage_aggro(100.0, True) == 200.0, "A5: a critical hit of 100 gives 200 aggro (AggroCriticalFactor 2)")
check("return critical ? settings.mCriticalFactor : 1.0;" in RULES, "A5: the critical factor")
check("const bool criticalHit = mIncomingCritical;" in take_damage and "mIncomingCritical = false;" in take_damage,
      "A5: takeDamage consumes the critical mark")
for text, name in ((MELEE, "melee blow"), (MISSILE, "shot and blast"), (AREA, "area damage"), (DOT, "damage over time"),
                   (BLEED, "bleeding"), (EXPLOSION_EFFECT, "explosion")):
    check("markIncomingCritical();" in text, "A5: a critical " + name + " is marked")

# ------------------------------------------------------------------------------------------------ A6 / A7 / A8 target
# An enemy group attacks the creature with the most aggro, also when it is not the healer
entries = [("Priest", 300.0), ("Knight", 900.0), ("Archer", 450.0)]
check(choose_target(entries, "", False, {"Priest", "Knight", "Archer"}, "Archer") == "Knight",
      "A6: the creature with the most aggro is attacked, not the healer")
# At first contact (no aggro) the nearest enemy is attacked, never the healer first
check(choose_target([], "", False, {"Priest", "Knight"}, "Knight") == "Knight", "A6: first contact: the nearest")
# A7: the switch thresholds
for share, ranged in ((1.10, False), (1.30, True)):
    below = round((share - 0.01) * 100.0, 6)
    above = round((share + 0.01) * 100.0, 6)
    keep = choose_target([("Current", 100.0), ("Other", below)], "Current", ranged, {"Current", "Other"}, "Current")
    switch = choose_target([("Current", 100.0), ("Other", above)], "Current", ranged, {"Current", "Other"}, "Current")
    check(keep == "Current", "A7: at %d %% the attacker keeps its target" % round(below))
    check(switch == "Other", "A7: at %d %% the attacker switches" % round(above))
# A8: the archer behind lava has the most aggro: the melee enemy attacks the next one; with a bridge it walks there
lava = [("Archer", 800.0), ("Knight", 500.0)]
check(choose_target(lava, "", False, {"Knight"}, "Knight") == "Knight", "A8: unreachable top: the next on the list")
check(choose_target(lava, "", False, {"Archer", "Knight"}, "Knight") == "Archer", "A8: with a bridge: the archer")

order_body = function(RULES, "std::vector<size_t> targetOrder(")
check("entries[best].mAggro > entries[current].mAggro * switchShare" in order_body,
      "A7: another enemy must exceed the switch share of the current target's aggro")
check("std::sort(order.begin(), order.end(), ByAggro(entries));" in order_body, "A6: highest aggro first")
check("return rangedAttacker ? settings.mSwitchShareRanged : settings.mSwitchShareMelee;" in RULES,
      "A7: ranged and melee share")
check("(role == CombatGroupRules::Role::ranged) || (role == CombatGroupRules::Role::healer)" in RULES,
      "A7: ranged fighters, casters and healers switch at range")
search = function(CREATURE, "bool Creature::searchBestTargetInList(")
check(search.index("getTaunter()") < search.index("AggroRules::targetOrder(") < search.index("closestDist"),
      "A6: taunt and mark first, then the aggro list, then the nearest enemy")
check("getFocusSeatId()" in search, "A6: the curse mark (FOCUS_TARGET) still forces the target of the allies")
check("if(!found || (entityFound != entities[index]))\n                continue;" in search,
      "A8: an enemy that cannot be reached is skipped for the next one")
check("getThreat" not in search and "getTargetDistanceFactor" not in CREATURE and "threatFactor" not in search,
      "A6: no threat (HP x level) and no combat class weighting in the target choice")
check("getTargetThreatFactor" not in read("source/utils/ConfigManager.h") and
      "getSupportTargetDistanceFactor" not in read("source/utils/ConfigManager.h"),
      "A6: the weighting keys of the target choice are gone")
check("getFightTarget" not in FIGHT and "groupTargets" not in FIGHT, "A6: no shared group target in the fight action")
check("chooseSharedTarget" not in MANAGER and "chooseAggroTank" not in MANAGER and "notifyAttacked" not in MANAGER,
      "A6: the manager chooses no shared target and no tank aggro")
check("pathExists(this, myTile, tile)" in search, "A8: an attack position must be reachable by a path")
check("isRangedAttacker()" in search, "A7: the switch share follows melee or range")

# ------------------------------------------------------------------------------------------------ A9 reset


def fight_end(seconds_without_enemy):
    """Model of AggroRules::fightEnded."""
    return seconds_without_enemy >= SETTINGS["fight_end"]


check(not fight_end(SETTINGS["fight_end"] - 0.1) and fight_end(SETTINGS["fight_end"]), "A9: end of a fight")
# Knocked out: 0 on every list
knocked = Fighter("Knight", "red", "tank")
lists = [Fighter("Orc", "blue", "melee"), Fighter("Troll", "blue", "tank")]
for other in lists:
    other.add(knocked, 300.0)
    other.add(rogue, 100.0)
for other in lists:
    other.aggro.pop(knocked.name, None)
check(all("Knight" not in other.aggro and other.aggro["Rogue"] == 100.0 for other in lists),
      "A9: a knocked out creature is 0 on every list, the others stay")
# Repel rank 5: only the current target drops to 0
orc = {"Knight": 600.0, "Rogue": 250.0}
current = "Knight"
orc.pop(current)
check(orc == {"Rogue": 250.0}, "A9: after Repel rank 5 the current target is 0, the others unchanged")
check("removeFromAggroLists();" in take_damage and "(isKo() || !isAlive())" in take_damage,
      "A9: knocked out or dead: 0 on every list")
check("creature->mAggroList.erase(getName());" in function(CREATURE, "void Creature::removeFromAggroLists()"),
      "A9: the entry is erased on every list")
upkeep_aggro = function(CREATURE, "void Creature::upkeepAggro()")
check("AggroRules::fightEnded(mAggroQuietSeconds, getAggroSettings())" in upkeep_aggro and
      "clearAggroList();" in upkeep_aggro and "isInFight(getName())" in upkeep_aggro,
      "A9: all lists 0 when no enemy was in sight of the creature or its group for AggroFightEndSeconds")
check("mAggroList" not in upkeep_aggro.replace("mAggroList.empty()", ""), "A9: no decay over time")
check(upkeep.index("upkeepAggro();") > 0, "A9: the fight end is checked every turn")
lose = function(CREATURE, "void Creature::loseSkillFightTarget()")
check("mAggroList.erase(mAggroTargetName);" in lose, "A9: LOSE_TARGET drops the current target to 0")
check(WHIRLWIND.count("loseSkillFightTarget();") == 2, "A9: Repel throws back and the enemies lose their target")
if SKILLS_CFG is not None:
    lose_blocks = [b for b in re.findall(r"^\[Skill\]\s*$(.*?)^\[/Skill\]", SKILLS_CFG, re.M | re.S)
                   if re.search(r"^Rank\d\s+.*\bLOSE_TARGET\b", b, re.M)]
    check(len(lose_blocks) == 1 and re.search(r"^Kind\s+WHIRLWIND\s*$", lose_blocks[0], re.M) and
          re.search(r"^Rank5\s+.*\bLOSE_TARGET\b", lose_blocks[0], re.M),
          "A9: LOSE_TARGET is only Repel (WHIRLWIND) at rank 5")
# Saved with the creature, so that a fight goes on after a load
check('AGGRO_SAVE_OPEN = "[Aggro]"' in CREATURE and "if(appearanceToken == AGGRO_SAVE_OPEN)" in CREATURE,
      "A9: the aggro list is saved and loaded")


def export_aggro(target, quiet, entries_by_name):
    """Model of the [Aggro] block of Creature::exportToStream."""
    words = ["[Aggro]", target or "-", repr(quiet), str(len(entries_by_name))]
    for name in sorted(entries_by_name):
        words += [name, repr(entries_by_name[name])]
    return " ".join(words + ["[/Aggro]"])


def import_aggro(text):
    """Model of the [Aggro] block of Creature::importFromStream."""
    words = text.split()
    count = int(words[3])
    entries_by_name = {words[4 + 2 * i]: float(words[5 + 2 * i]) for i in range(count)}
    assert words[4 + 2 * count] == "[/Aggro]"
    return ("" if words[1] == "-" else words[1]), float(words[2]), entries_by_name


SAVED = ("Knight", 2.5, {"Knight": 6000.0, "Rogue": 5000.0})
check(import_aggro(export_aggro(*SAVED)) == SAVED, "A9: the aggro list is saved and loaded one to one")

# ------------------------------------------------------------------------------------------------ A10 / A11 / A12
check("if(!mSearchingForcedTarget && getIsOnServerMap() && !isPossessed() && !mAggroList.empty())" in search,
      "A10: a possessed creature attacks whom the keeper chooses, not by its aggro list")
check("isPossessed" not in take_damage[take_damage.index("The damage adds aggro"):take_damage.index("A blow or shot")],
      "A10: the possessed creature still generates aggro")
check("setCasterName" not in SPELL_HEAL and "healFromCreature" not in SPELL_HEAL,
      "A11: a keeper heal spell names no caster and generates no aggro")
check("const Creature* aggroSource = creatureAttacking;" in take_damage,
      "A11: only a creature (or its missile) generates aggro, not a trap, a spell or a room")
for name in ("Trap", "Spell", "Room"):
    check(name not in add_aggro, "A11: addAggro knows no " + name)
for word in ("isKeeperSeat", "getFaction", "Raid", "isRogueSeat", "GameMode", "Skirmish", "Multiplayer"):
    check(word not in add_aggro and word not in search[:search.index("GameEntity* entityFlee")],
          "A12: the aggro does not depend on " + word)
# A12: the same rules for every faction and mode in the model
for faction in ("keeper", "hero", "neutral"):
    for mode in ("campaign", "skirmish", "multiplayer"):
        a = Fighter("A", faction, "melee")
        b = Fighter("B", "enemy of " + faction, "melee")
        a.add(b, damage_aggro(10.0, False))
        check(a.aggro == {"B": 10.0}, "A12: aggro for " + faction + " in " + mode)

# ------------------------------------------------------------------------------------------------ CR1 - CR4 critical
# CR1: over many casts a caster with a critical chance heals critically; the multiplier is CritDamageMultiplier
generator = random.Random(20261206)
chance = 20.0
heals = [100.0 * (2.0 if generator.uniform(0.0, 100.0) < chance else 1.0) for _ in range(500)]
check(any(h == 200.0 for h in heals) and any(h == 100.0 for h in heals), "CR1: critical heals over many casts")
check("critical = caster->rollCritical();" in heal_from and "getCritDamageMultiplier()" in heal_from,
      "CR1: a heal rolls the critical chance of the caster and uses the critical multiplier")
# CR1: the drain heals, the ally heal of DRAIN_HEAL_ALLIES, REGEN and the heal on break of a shield can be critical;
# the damage of DRAIN and DRAIN_HEAL_ALLIES rolls the critical chance like every other damage (a block is not critical)
DRAIN = read("source/creatureskill/CreatureSkillDrain.cpp")
check("creature->healFromCreature(creature, damageDone, true);" in DRAIN and "creature->heal(" not in DRAIN,
      "CR1: the drain heal of the caster can be critical")
for text, target, path in ((DRAIN, "attackedCreature", "Drain"), (heal_allies, "target", "DrainHealAllies")):
    body = function(text, "::tryUseFight(")
    check("bool critical = creature->rollCritical();" in body and "drained *= ItemEffects::criticalMultiplier(*creature);"
          in body and target + "->markIncomingCritical();" in body and
          body.index(target + "->markIncomingCritical();") < body.index(target + "->takeDamage(") <
          body.index("if(" + target + "->consumeSkillBlocked())") and
          target + "->fireCriticalSpell(creature->getName());" in body,
          "CR1/A5: the damage of " + path + " can be critical (aggro, block, display)")
SHIELD = read("source/creatureeffect/CreatureEffectShield.cpp")
check("creature.healFromCreature(caster, mHealOnBreak, true);" in SHIELD and "creature.heal(" not in SHIELD,
      "CR1: the heal on break of a shield is a heal of its caster")
check('os << "\\tCaster\\t" << mCasterName;' in SHIELD and 'readOptionalMarker(is, "Caster")' in SHIELD,
      "CR1: the caster of a shield is saved (optional for older saves)")
check("shield->setCasterName(getName());" in function(CREATURE, "void Creature::giveSkillShield("),
      "CR1: the shield names its caster")
# CR2: a block stops the whole hit and is never critical
check("if(target->consumeSkillBlocked())\n            critical = false;" in MELEE, "CR2: a blocked blow is not critical")
check("consumeSkillBlocked())\n        critical = false;" in MISSILE, "CR2: a blocked shot is not critical")
check("return 0.0;" in rules_skill[rules_skill.index("mSkillBlockedHit = true;"):], "CR2: the block stops the hit")
melee_body = function(MELEE, "bool CreatureSkillMeleeFight::tryUseFight(")
check(melee_body.index("defence == DefenceChance::none") < melee_body.index("critical = creature->rollCritical() ||"),
      "CR2: a blow is critical only when it was not avoided")
# CR3: Hiebhagel (Flurry) can crit only from rank 5; its bleeding follows the blows
check("const bool canCrit = hasProperty(\"CAN_CRIT\");" in FLURRY and "bleed->setCanCrit(canCrit);" in FLURRY,
      "CR3: the bleeding of a Flurry follows CAN_CRIT")
check("mCanCrit && (attacker != nullptr)" in DOT and "mCanCrit = !readOptionalMarker(is, \"NoCrit\");" in DOT,
      "CR3: a damage over time without critical stays without (saved)")
check("if(mSkillCriticalBlocked)\n        return false;" in function(CREATURE, "bool Creature::rollCritical()"),
      "CR3: a blow that cannot be critical never rolls")
if SKILLS_CFG is not None:
    flurry = [b for b in re.findall(r"^\[Skill\]\s*$(.*?)^\[/Skill\]", SKILLS_CFG, re.M | re.S)
              if re.search(r"^Id\s+SKR_C3\s*$", b, re.M)]
    check(len(flurry) == 1 and re.search(r"^Kind\s+FLURRY\s*$", flurry[0], re.M) and
          re.search(r"^Rank5\s+CAN_CRIT\s*$", flurry[0], re.M) and
          not re.search(r"^Rank[13]\s+.*CAN_CRIT", flurry[0], re.M),
          "CR3: Hiebhagel (SKR_C3) can crit only from rank 5")


def flurry_crit(rank, roll):
    """Model of the Flurry blow: CAN_CRIT from rank 5, then the critical roll."""
    return rank >= 5 and roll


check(not any(flurry_crit(4, True) for _ in range(10)) and flurry_crit(5, True), "CR3: rank 4 never, rank 5 can")
# CR4: damage over time ticks and the blast can be critical by the same rule as other damage
check("attacker->rollCritical()" in DOT and "ItemEffects::criticalMultiplier(*attacker)" in DOT,
      "CR4: a damage over time tick can be critical")
check("attacker->rollCritical()" in BLEED and "ItemEffects::criticalMultiplier(*attacker)" in BLEED,
      "CR4: a bleeding tick can be critical")
hurt = function(MISSILE, "void MissileOneHit::hurt(")
check("CombatDamage::rollCriticalChance(mShotCritChance)" in hurt and "fireCriticalSpell(mShooterName)" in hurt,
      "CR4: every hit of a blast rolls the critical chance of the shooter and shows a critical hit")
check("hurt(creatureTile, creature);" in function(BLAST, "void MissileBlast::explode("),
      "CR4: the blast hurts every creature with the hit of the shot")
generator = random.Random(4)
ticks = [generator.uniform(0.0, 100.0) < chance for _ in range(500)]
check(any(ticks) and not all(ticks), "CR4: critical ticks and blasts over many hits")
if SKILLS_CFG is None:
    content_packages.unchecked("check_aggro_rules", ["config/creatureSkills.cfg (Repel and Hiebhagel rank rules)"])

elapsed = time.perf_counter() - START
print('ODP_TEST_PHASE {"name":"rules","seconds":%.3f}' % elapsed)
if FAILURES:
    for failure in FAILURES:
        print("FAIL: " + failure)
    sys.exit(1)
print("aggro rules ok")
