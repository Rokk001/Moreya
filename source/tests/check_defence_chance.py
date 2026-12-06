"""Creature accuracy and one configured avoidance: table values, one-roll ordering, shield requirements,
melee and missile wiring, hitResult results and existing client compatibility.
Pure Python wiring check, compiles nothing. With --probe it compiles source/entities/DefenceChance.h with cl and
checks the same table in C++ (not part of the normal run). config/creatureReactions.cfg lies in the content package
core-config (scripts/content_packages.py); without the content its reactions are named as not checked."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'scripts'))
import content_packages  # noqa: E402


# Read production inputs without modifying their config or source (game data of the public tree or a content package).
def read(path):
    return content_packages.read_text(root, path)


# The values of the data tables (global.cfg, creatures.cfg, equipments.cfg) are own rows of the content package
# core-config; without the content they are named as not checked and the code is checked alone
HAS_VALUES = content_packages.has_content(root)
if not HAS_VALUES:
    content_packages.unchecked('check_defence_chance', ['config/global.cfg hit and avoidance values',
                                                        'config/creatures.cfg Goblin', 'config/equipments.cfg KnifeGoblin'])


# Extract a function for checks of the actual runtime path.
def function_body(source, signature):
    start = source.index(signature)
    end = source.index('\n}\n', start)
    return source[start:end]


# ---------------------------------------------------------------------------------------------------------------
# The rules, mirrored from DefenceChance.h (percent)
# Mirror the configured dodge or shield block growth.
def dodge_chance(level, base, per_level, maximum):
    return max(0.0, min(maximum, base + per_level * level))


# A parry-capable carried weapon supplies its own values.
def parry_chance(level, has_weapon, base, per_level, maximum):
    if not has_weapon:
        return 0.0
    return max(0.0, min(maximum, base + per_level * level))


# Exactly one configured kind is resolved by exactly one random draw.
def decide(kind, chance, roll):
    return kind if roll < chance else 'none'


# Mirror the real rating and level-ratio hit formula.
def hit_chance(attack, defense, attacker_level, defender_level):
    return max(5.0, min(95.0, 200.0 * attack / (attack + defense) * attacker_level / (attacker_level + defender_level)))


DODGE = (3.0, 0.5, 15.0)
PARRY = (3.0, 0.5, 15.0)
SHIELD = (6.0, 1.0, 25.0)

# level: (dodge, parry with weapon, independent shield block)
TABLE = {
    1: (3.5, 3.5, 7.0),
    10: (8.0, 8.0, 16.0),
    24: (15.0, 15.0, 25.0),
    100: (15.0, 15.0, 25.0),
}

for level, (dodge, parry, shield) in TABLE.items():
    assert abs(dodge_chance(level, *DODGE) - dodge) < 1e-9, (level, 'dodge')
    assert abs(parry_chance(level, True, *PARRY) - parry) < 1e-9, (level, 'parry')
    assert abs(dodge_chance(level, *SHIELD) - shield) < 1e-9, (level, 'shield block')
    assert parry_chance(level, False, *PARRY) == 0.0, (level, 'no weapon')

# One selected kind can avoid a landed hit; chance boundaries use a strict comparison.
for kind in ('dodged', 'parried', 'shieldBlocked'):
    assert decide(kind, 10.0, 5.0) == kind
    assert decide(kind, 10.0, 10.0) == 'none'
    assert decide(kind, 0.0, 0.0) == 'none'
assert hit_chance(300.0, 100.0, 1, 1) == 75.0
assert hit_chance(1.0, 100000.0, 1, 30) == 5.0
assert hit_chance(100000.0, 1.0, 30, 1) == 95.0

# ---------------------------------------------------------------------------------------------------------------
# DefenceChance.h: no game includes except the configuration that holds the hit chance keys, the same formulas and
# one-kind resolution
header = read('source/entities/DefenceChance.h')
includes = re.findall(r'#include\s+[<"]([^>"]+)[>"]', header)
assert sorted(includes) == ['algorithm', 'cstdint', 'string'], includes
assert 'inline double dodgeChance(uint32_t level, double base, double perLevel, double max)' in header
assert 'std::max(0.0, std::min(max, base + perLevel * static_cast<double>(level)))' in header
assert 'std::max(0.0, std::min(max, base + perLevel * static_cast<double>(level)))' in header
parry_body = function_body(header, 'inline double parryChance(')
assert 'if(!hasWeapon)' in parry_body and 'return 0.0;' in parry_body
assert 'hasShield' not in parry_body, 'shield block must not replace weapon parry'
decide_body = function_body(header, 'inline Outcome decide(')
assert 'return roll < chance ? kind : none;' in decide_body
hit = function_body(header, 'inline double hitChance(')
assert 'scale * attackRating / (attackRating + defenseRating)' in hit
assert 'attackerLevel / static_cast<double>(attackerLevel + defenderLevel)' in hit
assert 'std::max(minChance, std::min(maxChance, chance))' in hit
assert 'ConfigManager' not in hit
# The scale and the bounds are global.cfg keys
for key, value in (('HitChanceScale', '200'), ('HitChanceMin', '5'), ('HitChanceMax', '95')):
    assert not HAS_VALUES or re.search(r'^\s*' + key + r'\s+' + value + r'\s*$', read('config/global.cfg'), re.M), key

# Client reactions and server avoidance both use the configured equipment type.
client_kinds = function_body(read('source/render/CreatureCombatReactions.cpp'), 'std::string weaponKind(')
assert 'getWeaponType()' in client_kinds and 'getMeshName()' not in client_kinds
for keyword in ('shield', 'sword', 'axe', 'dagger', 'club', 'mace', 'hammer', 'spear'):
    assert '"' + keyword + '"' in header, keyword
# The weapon types of the roster without parry; the former types scepter, polearm, orb, throwing, javelin and claw
# are gone (plan DROP-ITEMS-ROSTER 11.7)
for excluded in ('bow', 'staff', 'tool', 'fist', 'bomb', 'scepter', 'polearm', 'orb', 'throwing', 'javelin', 'claw'):
    assert '"' + excluded + '"' not in function_body(header, 'inline bool isParryWeaponType('), excluded

# ---------------------------------------------------------------------------------------------------------------
# Configuration: global.cfg with the values of the order, ConfigManager reads them with limits
global_cfg = read('config/global.cfg')
config_cpp = read('source/utils/ConfigManager.cpp')
config_h = read('source/utils/ConfigManager.h')
KEYS = (('DodgeBase', '10.5', 'mDodgeBase(10.5)', 100), ('DodgePerLevel', '0', 'mDodgePerLevel(0.0)', 10),
        ('DodgeMax', '15', 'mDodgeMax(15.0)', 100), ('ParryBase', '10.5', 'mParryBase(10.5)', 100),
        ('ParryPerLevel', '0', 'mParryPerLevel(0.0)', 10), ('ParryMax', '15', 'mParryMax(15.0)', 100),
        ('ShieldBlockBase', '21', 'mShieldBlockBase(21.0)', 100), ('ShieldBlockPerLevel', '0', 'mShieldBlockPerLevel(0.0)', 10),
        ('ShieldBlockMax', '25', 'mShieldBlockMax(25.0)', 100))
assert not HAS_VALUES or re.search(r'^# .*\n(?:# .*\n)?\s+MeleeDodgeParry\t1\s*$', global_cfg, re.M), 'MeleeDodgeParry'
assert 'nextParam == "MeleeDodgeParry"' in config_cpp and 'mMeleeDodgeParry(true)' in config_cpp
assert 'inline bool getMeleeDodgeParry() const' in config_h
for key, value, member, limit in KEYS:
    assert not HAS_VALUES or re.search(r'^\s+' + key + r'\t' + re.escape(value) + r'\s*$', global_cfg, re.M), key
    assert 'nextParam == "' + key + '"' in config_cpp and member in config_cpp, key
    limit_name = 'ChanceMax' if limit == 100 else 'ChancePerLevelMax'
    assert 'std::max(ChanceMin, std::min(%s, m%s))' % (limit_name, key) in config_h, key
    assert 'inline double get' + key + '() const' in config_h, key

# ---------------------------------------------------------------------------------------------------------------
# Server: hit first, one configured avoidance second, then damage; attack timing stays outside these rolls.
creature = read('source/entities/Creature.cpp')
creature_h = read('source/entities/Creature.h')
melee = read('source/creatureskill/CreatureSkillMeleeFight.cpp')
launch = read('source/creatureskill/CreatureSkillMissileLaunch.cpp')
one_hit = read('source/entities/MissileOneHit.cpp')
roll = function_body(creature, 'DefenceChance::Outcome Creature::rollMeleeDefence(bool missile) const')
for needle in ('getMeleeDodgeParry()', 'getIsOnServerMap()', 'isAlive()', 'isKo()', 'mIsInHand', 'mIsBeingDragged',
               'isPossessed()', 'DefenceChance::isShieldType(type)', 'DefenceChance::isParryWeaponType(type)',
               'DefenceChance::dodgeChance(', 'DefenceChance::parryChance(', 'DefenceChance::decide(',
               'Random::Double(0.0, 100.0)', 'getDodgeBase()', 'getDodgePerLevel()', 'getDodgeMax()', 'getParryBase()',
               'getParryPerLevel()', 'getParryMax()', 'getShieldBlockBase()', 'getShieldBlockPerLevel()',
               'getShieldBlockMax()', 'getLevel()'):
    assert needle in roll, needle
# One roll only; the equipment decides the kind (plan DROP-ITEMS-ROSTER 11.6): a shield blocks, a parry weapon parries,
# every other creature dodges, and a parry cannot stop a missile
assert roll.count('Random::Double(0.0, 100.0)') == 1
assert 'getAvoidance()' not in roll and 'CreatureDefinition::Avoidance::' not in roll
assert 'DefenceChance::avoidanceKind(hasShield,' in roll and 'missile && kind == DefenceChance::parried' in roll
kind_body = function_body(header, 'inline Outcome avoidanceKind(')
assert kind_body.index('return shieldBlocked;') < kind_body.index('return parried;') < kind_body.index('return dodged;')
assert roll.index('getMeleeDodgeParry()') < roll.index('Random::Double')
for forbidden in ('takeDamage', 'mHp', 'setAnimation', 'mCooldown', 'mWarmup'):
    assert forbidden not in roll, forbidden
assert 'DefenceChance::Outcome rollMeleeDefence(bool missile = false) const;' in creature_h
assert '#include "entities/DefenceChance.h"' in creature_h

body = function_body(melee, 'bool CreatureSkillMeleeFight::tryUseFight(')
assert 'rollMeleeDefence(false)' in body
# Before the damage is calculated; with a defence the blow has no damage but takeDamage still runs
assert body.index('rollAttackHit(') < body.index('rollMeleeDefence(false)') < body.index('takeDamage(')
assert 'if(!missed)' in body and 'if(missed || defence != DefenceChance::none)' in body
assert 'phyAtk = 0.0;' in body and 'magAtk = 0.0;' in body and 'eleAtk = 0.0;' in body
assert body.index('phyAtk = 0.0;') < body.index('takeDamage(')
assert body.index('takeDamage(') < body.index('fireHitDefended(') < body.index('CosmeticEventType::meleeResult')
# Only creatures can defend (the check is inside the creature branch), the attack timing is outside this function
assert body.index('getObjectType() == GameEntityType::creature') < body.index('rollAttackHit(')
accuracy = function_body(creature, 'bool Creature::rollAttackHit(')
assert accuracy.index('if(possessed)') < accuracy.index('Random::Double(0.0, 100.0)')
assert 'DefenceChance::hitChance(attackRating, getDefenseRating(),' in accuracy
for key in ('HitChanceScale', 'HitChanceMin', 'HitChanceMax'):
    assert 'get' + key + '()' in accuracy
use_attack = function_body(creature, 'void Creature::useAttack(')
assert 'skillData.mWarmup += skillData.mSkill->getWarmupNbTurns();' in use_attack
assert 'skillData.mCooldown += getAppliedCooldownNbTurns(*skillData.mSkill);' in use_attack
# The older kind still follows for old clients: no damage means "blocked" for them
assert 'event.mValue = (damageDone <= 0.0) ? 2 :' in body
# Only single-target creature shots roll; traps and area blasts bypass accuracy and avoidance.
missile_hurt = function_body(one_hit, 'void MissileOneHit::hurt(')
assert 'isCreatureShot() && usesCreatureHitRoll()' in missile_hurt
assert missile_hurt.index('rollAttackHit(') < missile_hurt.index('rollMeleeDefence(true)') < missile_hurt.index('takeDamage(')
assert 'isPossessedShot()' in missile_hurt and 'mShotAttackRating' in missile_hurt and 'mShotAttackerLevel' in missile_hurt
assert 'bool usesCreatureHitRoll() const override { return mBlastRadius <= 0.0; }' in read('source/entities/MissileBlast.h')
assert 'setCreatureShot(creature->isPossessed())' in launch
assert 'setShooter(creature->getName(), targetName)' in read('source/creatureskill/CreatureSkillGuidedBolt.cpp')
assert 'ShotAccuracy' in function_body(one_hit, 'void MissileOneHit::exportToStream(')
assert 'ShotAccuracy' in function_body(one_hit, 'bool MissileOneHit::importFromStream(')
assert 'rollMeleeDefence' not in read('source/entities/MissileObject.cpp')

fire = function_body(creature, 'void Creature::fireHitDefended(')
for needle in ('getHitEvents()', 'CosmeticEventType::hitResult', 'CosmeticHitResult::parried', 'CosmeticHitResult::dodged',
               'CosmeticHitResult::shieldBlocked', 'event.mText = missile ? "missile" : "melee";',
               'event.mValue2 = 0;', 'fireCosmeticEvent(event, false)'):
    assert needle in fire, needle
for forbidden in ('takeDamage', 'mHp', 'setAnimation'):
    assert forbidden not in fire, forbidden

# ---------------------------------------------------------------------------------------------------------------
# Network: the kind stays hitResult = 17; shield block appends a result behind all existing results.
event_h = read('source/network/CosmeticEvent.h')
event_cpp = read('source/network/CosmeticEvent.cpp')
results = re.findall(r'^\s+(\w+) = (\d+),?\s*$', event_h.split('enum class CosmeticHitResult')[1].split('};')[0], re.M)
assert results == [('hit', '0'), ('glanced', '1'), ('blocked', '2'), ('missed', '3'), ('dodged', '4'), ('parried', '5'),
                   ('shieldBlocked', '6'), ('critical', '7')], results
assert 'hitResult = 17' in event_h and 'casinoResult = 15' in event_h and 'keeperWealth = 16' in event_h
known = function_body(event_cpp, 'bool CosmeticEvent::isKnownType() const')
assert 'CosmeticEventType::hitResult' in known
assert 'CosmeticEventType::casinoResult' in known and 'CosmeticEventType::keeperWealth' in known
# An old client skips the unknown result values (default branch of noteHitResult) and reads the older kind
visuals = read('source/render/CreatureWeaponVisuals.cpp')
handler = function_body(visuals, 'void noteHitResult(')
assert 'default:\n            // A result this client does not know' in handler
# Nothing about it in the saved game
for path in ('source/entities/Creature.cpp',):
    text = read(path)
    for stream_function in ('void Creature::exportToStream', 'bool Creature::importFromStream'):
        stream_body = function_body(text, stream_function)
        assert 'Defence' not in stream_body and 'dodge' not in stream_body.lower() and 'parr' not in stream_body.lower()

# ---------------------------------------------------------------------------------------------------------------
# Client: only from the hitResult, nothing is guessed
for result_name, defender, attacker in (('dodged', 'BlowDodged', 'BlowMissed'), ('parried', 'BlowParried', 'BlowDeflected'),
                                        ('shieldBlocked', 'BlowParried', 'BlowDeflected')):
    case = handler[handler.index('case static_cast<int32_t>(CosmeticHitResult::' + result_name + ')'):]
    case = case[:case.index('break;')]
    assert 'queueReaction(reactions, target->getName(), "' + defender + '"' in case, result_name
    assert 'queueReaction(reactions, attacker->getName(), "' + attacker + '"' in case, result_name
    assert 'sSoftened[event.mObject] = now;' in case, result_name
missed_case = handler[handler.index('case static_cast<int32_t>(CosmeticHitResult::missed)'):]
missed_case = missed_case[:missed_case.index('break;')]
assert 'attacker->getName(), "BlowMissed"' in missed_case and 'target->getName()' not in missed_case
# The reactions lie in the content package core-config
if not content_packages.has_content(root):
    content_packages.unchecked('check_defence_chance', ['config/creatureReactions.cfg blow reactions'])
else:
    reactions_cfg = read('config/creatureReactions.cfg')
    for name in ('BlowDodged', 'BlowMissed', 'BlowParried', 'BlowDeflected'):
        match = re.search(r'\[Event\]\s*\n\s+Name\s+' + name + r'\s*\n(.*?)\[/Event\]', reactions_cfg, re.S)
        assert match, name
        variants = match.group(1).count('[Variant]')
        assert variants >= (3 if name == 'BlowDodged' else 2), (name, variants)
    assert 'ReactionSparks' in re.search(r'Name\s+BlowParried\s*\n(.*?)\[/Event\]', reactions_cfg, re.S).group(1)

    # The parrying defender raises its weapon with an own clip where the skeleton has one; the sparks and the small movement stay as
    # the fall back for the creatures without it
    parried = re.search(r'Name\s+BlowParried\s*\n(.*?)\[/Event\]', reactions_cfg, re.S).group(1)
    assert parried.count('Clip    WeaponParry') == parried.count('[Variant]') >= 2
    assert 'Motion' in parried and 'Effect  ReactionSparks' in parried
# The skeletons of the creature figures lie in the content package creatures: without the content they are named as not
# checked
absent_skeletons = []
for skeleton in ('Adventurer', 'Cultist', 'DwarfWarrior', 'Gnome', 'Goblin', 'Knight', 'Monk', 'Orc', 'RunelordDwarf'):
    skeleton_file = content_packages.data_file(root, 'models/' + skeleton + '.skeleton')
    if skeleton_file is None and not content_packages.has_content(root):
        absent_skeletons.append('models/' + skeleton + '.skeleton')
        continue
    data = content_packages.resolve(root, 'models/' + skeleton + '.skeleton').read_bytes()
    assert b'WeaponParry' in data and b'Idle' in data and b'Attack1' in data, skeleton
content_packages.unchecked('check_defence_chance', absent_skeletons)

# The Goblin's own knife KnifeGoblin (in the right hand since 2026-12-01) is explicitly a dagger.
# Mirror the explicit server type set to verify its configured parry chance.
def mirror_is_parry_weapon(weapon_type):
    return weapon_type in ('sword', 'axe', 'dagger', 'club', 'mace', 'hammer', 'spear')


if HAS_VALUES:
    creatures_cfg = read('config/creatures.cfg')
    goblin = re.search(r'\[Creature\]\s*\n\s+Name\s+Goblin\s*\n(.*?)\[/Creature\]', creatures_cfg, re.S).group(1)
    assert re.search(r'^\s+WeaponSpawnR\s+KnifeGoblin\s*$', goblin, re.M)
    assert not re.search(r'^\s+WeaponSpawnL\s+(?!none)\S+', goblin, re.M)
    equipment = re.search(r'\[Equipment\]\s*\n\s+Name\s+KnifeGoblin\s*\n(.*?)\[/Equipment\]', read('config/equipments.cfg'), re.S).group(1)
    knife_mesh = re.search(r'MeshName\s+(\S+)', equipment).group(1)
    # the knife is its own mesh, attached to the Goblin's weapon bone
    assert knife_mesh == 'KnifeGoblin.mesh'
    assert re.search(r'WeaponType\s+dagger', equipment)
    assert b'GoblinKnife' not in content_packages.resolve(root, 'models/Goblin.mesh').read_bytes()
assert mirror_is_parry_weapon('dagger')
# no shield, so the parry chance is the weapon one: level 1 and level 10 as in the table above
assert abs(parry_chance(1, mirror_is_parry_weapon('dagger'), *PARRY) - 3.5) < 1e-9
assert abs(parry_chance(10, mirror_is_parry_weapon('dagger'), *PARRY) - 8.0) < 1e-9
for stat in (('PhysicalDefense', 'MagicalDefense', 'ElementDefense') if HAS_VALUES else ()):
    assert re.search(r'^\s+' + stat + r'\s+0\s*$', equipment, re.M), stat


# Generate the optional integrator-only production-header probe with the same typed avoidance table.
def probe_source():
    cases = []
    for level, (dodge, parry, shield) in TABLE.items():
        cases.append('    check(near(DefenceChance::dodgeChance(%d, 3.0, 0.5, 15.0), %r), "dodge level %d");' % (level, dodge, level))
        cases.append('    check(near(DefenceChance::parryChance(%d, true, 3.0, 0.5, 15.0), %r), "parry level %d");'
                     % (level, parry, level))
        cases.append('    check(near(DefenceChance::dodgeChance(%d, 6.0, 1.0, 25.0), %r), "shield level %d");'
                     % (level, shield, level))
        cases.append('    check(DefenceChance::parryChance(%d, false, 3.0, 0.5, 15.0) == 0.0, "no weapon level %d");'
                     % (level, level))
    return '''#include "entities/DefenceChance.h"
#include <cmath>
#include <iostream>

static int checks = 0;
static int failures = 0;

// Check one production-header result and count failures.
static void check(bool ok, const char* what)
{
    ++checks;
    if(!ok)
    {
        ++failures;
        std::cout << "FAIL: " << what << '\\n';
    }
}

// Compare computed chances with their expected values.
static bool near(double a, double b)
{
    return std::fabs(a - b) < 1e-9;
}

// Run the production-header chance and equipment cases.
int main()
{
''' + '\n'.join(cases) + '''
    check(DefenceChance::decide(DefenceChance::dodged, 10.0, 5.0) == DefenceChance::dodged, "selected dodge");
    check(DefenceChance::decide(DefenceChance::parried, 10.0, 5.0) == DefenceChance::parried, "selected parry");
    check(DefenceChance::decide(DefenceChance::shieldBlocked, 10.0, 5.0) == DefenceChance::shieldBlocked, "selected block");
    check(DefenceChance::decide(DefenceChance::dodged, 10.0, 10.0) == DefenceChance::none, "boundary lands");
    check(near(DefenceChance::hitChance(300.0, 100.0, 1, 1, 200.0, 5.0, 95.0), 75.0), "same-level hit chance");
    check(near(DefenceChance::hitChance(1.0, 100000.0, 1, 30, 200.0, 5.0, 95.0), 5.0), "minimum hit chance");
    check(near(DefenceChance::hitChance(100000.0, 1.0, 30, 1, 200.0, 5.0, 95.0), 95.0), "maximum hit chance");
    check(near(DefenceChance::hitChance(300.0, 100.0, 1, 1, 100.0, 10.0, 90.0), 37.5), "supplied hit scale");
    check(near(DefenceChance::hitChance(1.0, 100000.0, 1, 30, 200.0, 12.0, 90.0), 12.0), "supplied minimum hit chance");
    check(near(DefenceChance::hitChance(100000.0, 1.0, 30, 1, 200.0, 5.0, 80.0), 80.0), "supplied maximum hit chance");
    check(DefenceChance::isShieldType("shield") && !DefenceChance::isParryWeaponType("shield"), "shield");
    check(!DefenceChance::isParryWeaponType("bow") && !DefenceChance::isParryWeaponType("staff"), "bow and staff");
    check(DefenceChance::isParryWeaponType("sword") && DefenceChance::isParryWeaponType("axe"), "sword and axe");
    check(DefenceChance::isParryWeaponType("mace") && !DefenceChance::isParryWeaponType("fist") &&
        !DefenceChance::isParryWeaponType("bomb"), "mace parries, fist and bomb do not");
    // The avoidance kind follows the equipment: shield blocks (also with a parry weapon), a parry weapon parries
    check(DefenceChance::avoidanceKind(true, true) == DefenceChance::shieldBlocked, "shield blocks");
    check(DefenceChance::avoidanceKind(false, true) == DefenceChance::parried, "parry weapon parries");
    check(DefenceChance::avoidanceKind(false, false) == DefenceChance::dodged, "no shield, no parry weapon dodges");
    std::cout << "CHECKS=" << checks << " FAILURES=" << failures << '\\n';
    return failures ? 1 : 0;
}
'''


if '--probe' in sys.argv:
    with tempfile.TemporaryDirectory(prefix='odp-defence-') as directory:
        work = Path(directory)
        (work / 'probe.cpp').write_text(probe_source())
        subprocess.run(['cl', '/nologo', '/EHsc', '/MD', '/std:c++17', f'/I{root / "source"}', 'probe.cpp', '/Feprobe.exe'],
                       cwd=work, check=True)
        subprocess.run([str(work / 'probe.exe')], cwd=work, check=True)

print('check_defence_chance: ok')
