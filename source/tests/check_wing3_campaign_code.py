"""Check the game code of the wing 3 campaign (wing 3 plan J1-J6).

What is checked
  J1  the boss room variant shared: the heart stands visible beside the boss and shares one pool of health with him;
      damage to the heart or to the boss lowers the pool and at zero the level is lost (Boost cases of
      test_BossRules.cpp; the wiring of RoomDungeonTemple, Creature::takeDamage and the BossRoom line)
  J2  the Erblasser (class Testator): his four abilities Enterbt! (Melee), Letzter Wille (BossFear, the Fear Trap
      effect), Tote Hand (BossSlow, the Slow effect) and Erbstreit (BossTurn, a short Defector effect) with the first
      estimates of plan F3, paid from the keeper's mana; takeover by Possess and confinement to the boss room come from
      the boss flag (Boss 1) as for the boss of wing 2 (check_boss_motherinlaw.py); a fallback model until his own
  J3  raid heroes pick up the keeper's ectoplasm, drop it when they fall and carry it off through the gate (Boost cases
      of test_RaidEctoplasmLoot.cpp; the wiring of RaidManager)
  J4  the third shard in wing 3 level 3 offers Summon champion at once in that level (the Boost case
      test_third_shard_in_wing3_level3_offers_champion_at_once of test_Campaign.cpp, compiled with the Boost and Ogre of
      CMAKE_PREFIX_PATH; the wiring of the shard action)
  J5  neutral Skeletons and ghosts come from the level file through the readers that exist ([Creatures] with seat 0
      and the guard order, [Ghosts]); the guards are recorded for the condition guards cleared
  J6  the new level-script conditions skeletons, ectoplasm pressed|stolen|carriedoff, turned and guards cleared are
      counted at their events (the Boost cases of test_LevelScript.cpp run in check_level_script.py)

The Boost cases are counted once on feature/wing3-code: test_BossRules.cpp 16, test_RaidEctoplasmLoot.cpp 2. With the
content the definition of the Erblasser and his cane are checked with the values of plan F3; without it they are named
as not checked.

Call (from the repository root): python source/tests/check_wing3_campaign_code.py
Needs cl (a vcvars environment, or Visual Studio 2026 Build Tools found by OD_VS_PATH or its default place) and
CMAKE_PREFIX_PATH with the Boost and Ogre of the build dependencies for J4.
"""
from pathlib import Path
import glob
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

repo = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(repo / 'scripts'))
import content_packages  # noqa: E402

failures = []

#: Boost cases counted once on feature/wing3-code
BOSS_CASES = 16
ECTOPLASM_CASES = 2
#: The Boost case of test_Campaign.cpp for J4
CAMPAIGN_CASE = 'test_third_shard_in_wing3_level3_offers_champion_at_once'


def read(relative):
    """The text of a file of the repository, or of a game data file joined with its own rows."""
    return content_packages.read_text(repo, relative)


def check(condition, message):
    """Records a failed condition with its message."""
    if not condition:
        failures.append(message)


def function(source, signature):
    """The body of the function that starts with the signature, braces included."""
    start = source.index(signature)
    brace = source.index('{', start)
    depth = 0
    for index in range(brace, len(source)):
        if source[index] == '{':
            depth += 1
        elif source[index] == '}':
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    raise AssertionError('unterminated ' + signature)


def phase(name, seconds):
    """Writes one phase measurement for the profiled check wrapper."""
    print('ODP_TEST_PHASE {"name":"%s","seconds":%.3f}' % (name, seconds))


SHIM = r'''
#include <cmath>
#include <functional>
#include <iostream>
#include <string>
#include <vector>
struct ShimCase {std::string name; std::function<void()> body;};
inline std::vector<ShimCase>& shimCases() {static std::vector<ShimCase> cases; return cases;}
inline int& shimFailures() {static int failures = 0; return failures;}
struct ShimRegister { ShimRegister(const std::string& name, std::function<void()> body) { shimCases().push_back(ShimCase{name, body}); } };
struct ShimAbort {};
#define BOOST_AUTO_TEST_CASE(name) static void name(); static ShimRegister shimRegister_##name(#name, name); static void name()
#define SHIM_CHECK(cond, text, fatal) do { if(!(cond)) { ++shimFailures(); std::cout << "FAIL " << __LINE__ << ": " << text << "\n"; if(fatal) throw ShimAbort(); } } while(0)
#define BOOST_CHECK(cond) SHIM_CHECK((cond), #cond, false)
#define BOOST_REQUIRE(cond) SHIM_CHECK((cond), #cond, true)
#define BOOST_CHECK_EQUAL(a, b) SHIM_CHECK((a) == (b), #a " == " #b, false)
#define BOOST_REQUIRE_EQUAL(a, b) SHIM_CHECK((a) == (b), #a " == " #b, true)
#define BOOST_CHECK_MESSAGE(cond, msg) SHIM_CHECK((cond), msg, false)
#define BOOST_CHECK_CLOSE(a, b, pct) SHIM_CHECK(std::fabs((a) - (b)) <= std::fabs(b) * (pct) / 100.0 + 1e-12, #a " ~ " #b, false)
'''

MAIN = r'''
#include "BoostTestTargetConfig.h"
int main()
{
    for(const ShimCase& c : shimCases()) { try { c.body(); } catch(const ShimAbort&) {} }
    std::cout << shimCases().size() << " cases, " << shimFailures() << " failures\n";
    return shimFailures() == 0 ? 0 : 1;
}
'''

#: Link stubs for the stand-alone Campaign test: the logging of Translation and LogManager needs them only
CAMPAIGN_STUBS = r'''
#include "render/FrameStallTrace.h"
#include "utils/Helper.h"
#include <string>
FrameStallTrace::Scope::Scope(FrameStallTrace::Phase, const char*) {}
FrameStallTrace::Scope::~Scope() {}
std::string Helper::toString(int value) { return std::to_string(value); }
'''


def compiler_prefix():
    """The command prefix that makes cl available, None when no compiler is found."""
    if shutil.which('cl'):
        return ''
    base = os.environ.get('OD_VS_PATH') or r'C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools'
    vcvars = Path(base) / 'VC' / 'Auxiliary' / 'Build' / 'vcvars64.bat'
    if vcvars.exists():
        return 'call "%s" >nul 2>nul && ' % vcvars
    return None


def run_boost(name, sources, expected_cases):
    """Compiles the Boost test file with its sources against the stand-in and runs it."""
    prefix = compiler_prefix()
    if prefix is None:
        failures.append('%s: no C++ compiler found' % name)
        return
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        (tmp / 'BoostTestTargetConfig.h').write_text(SHIM)
        (tmp / 'main.cpp').write_text(MAIN)
        exe = tmp / (name + '.exe')
        files = [str(repo / s) for s in sources] + [str(tmp / 'main.cpp')]
        start = time.monotonic()
        line = prefix + 'cl /nologo /EHsc /Fe"%s" /Fo"%s/" /I"%s" /I"%s" %s' % (
            exe, tmp.as_posix(), tmp, repo / 'source', ' '.join('"%s"' % f for f in files))
        build = subprocess.run(line, shell=True, capture_output=True, text=True)
        phase(name + ' compile', time.monotonic() - start)
        if build.returncode != 0:
            print(build.stdout[-3000:])
            failures.append('%s: the Boost cases do not compile' % name)
            return
        start = time.monotonic()
        result = subprocess.run([str(exe)], capture_output=True, text=True)
        phase(name + ' run', time.monotonic() - start)
        print(result.stdout.strip())
        check(result.returncode == 0, '%s: a Boost case fails' % name)
        check(result.stdout.strip().endswith('%d cases, 0 failures' % expected_cases),
              '%s: expected %d Boost cases' % (name, expected_cases))


def run_campaign_case():
    """Compiles test_Campaign.cpp with the header-only Boost.Test and the Ogre of CMAKE_PREFIX_PATH and runs the J4
    case."""
    prefix_path = os.environ.get('CMAKE_PREFIX_PATH')
    cl = compiler_prefix()
    if not prefix_path or cl is None:
        failures.append('J4: test_Campaign.cpp needs cl and CMAKE_PREFIX_PATH (Boost and Ogre of the build dependencies)')
        return
    deps = Path(prefix_path)
    boost = sorted(glob.glob(str(deps / 'include' / 'boost-*')))
    if not boost or not (deps / 'include' / 'OGRE').is_dir() or not (deps / 'lib' / 'OgreMain.lib').is_file():
        failures.append('J4: CMAKE_PREFIX_PATH has no Boost, Ogre headers or OgreMain.lib')
        return
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        (tmp / 'BoostTestTargetConfig.h').write_text('#include <boost/test/included/unit_test.hpp>\n')
        (tmp / 'stubs.cpp').write_text(CAMPAIGN_STUBS)
        exe = tmp / 'campaign.exe'
        sources = ['source/tests/test_Campaign.cpp', 'source/game/Campaign.cpp', 'source/game/CampaignWorld.cpp',
                   'source/utils/Translation.cpp', 'source/utils/LogManager.cpp']
        files = [str(repo / s) for s in sources] + [str(tmp / 'stubs.cpp')]
        includes = [tmp, repo / 'source', repo / 'source' / 'tests', Path(boost[-1]), deps / 'include' / 'OGRE',
                    deps / 'include']
        start = time.monotonic()
        line = cl + 'cl /nologo /EHsc /MD /std:c++17 /DOVERRIDE_BOOST_TEST_INCLUDED_WARNING /Fe"%s" /Fo"%s/" %s %s ' \
            '/link /LIBPATH:"%s" OgreMain.lib' % (exe, tmp.as_posix(), ' '.join('/I"%s"' % i for i in includes),
                                                   ' '.join('"%s"' % f for f in files), deps / 'lib')
        build = subprocess.run(line, shell=True, capture_output=True, text=True)
        phase('campaign compile', time.monotonic() - start)
        if build.returncode != 0:
            print(build.stdout[-3000:])
            failures.append('J4: test_Campaign.cpp does not compile')
            return
        environment = dict(os.environ)
        environment['PATH'] = str(deps / 'bin') + os.pathsep + environment.get('PATH', '')
        start = time.monotonic()
        result = subprocess.run([str(exe), '--run_test=' + CAMPAIGN_CASE, '--log_level=test_suite'],
                                capture_output=True, text=True, env=environment)
        phase('campaign run', time.monotonic() - start)
        output = result.stdout + result.stderr
        print(output.strip()[-600:])
        check(result.returncode == 0 and 'No errors detected' in output and CAMPAIGN_CASE in output,
              'J4: the Boost case %s fails' % CAMPAIGN_CASE)


run_boost('boss_rules', ['source/tests/test_BossRules.cpp', 'source/game/BossRules.cpp'], BOSS_CASES)
run_boost('raid_ectoplasm_loot', ['source/tests/test_RaidEctoplasmLoot.cpp', 'source/game/RaidEctoplasmLoot.cpp'],
          ECTOPLASM_CASES)
run_campaign_case()

# The new source belongs to the game and to the Boost tests
cmake = read('CMakeLists.txt')
check('${SRC}/game/RaidEctoplasmLoot.cpp' in cmake, 'J3: the raid ectoplasm loot is not built into the game')
tests_cmake = read('source/tests/CMakeLists.txt')
check('add_boost_test(00-RaidEctoplasmLoot' in tests_cmake and 'test_RaidEctoplasmLoot.cpp' in tests_cmake,
      'J3: the Boost test 00-RaidEctoplasmLoot is not registered')

# J1 the shared heart
script = read('source/gamemap/LevelScript.cpp')
check('(t[6] != "hidden") && (t[6] != "shared")' in script and 'os << "\\tshared";' in script,
      'J1: the BossRoom line does not read or write its variant shared')
heart = read('source/rooms/RoomDungeonTemple.cpp')
check('takeSharedDamage(damage, true)' in function(heart, 'double RoomDungeonTemple::takeHeartDamage('),
      'J1: a hit on the shared heart does not lower the shared pool')
check('syncSharedPool();' in function(heart, 'void RoomDungeonTemple::doUpkeep()'),
      'J1: the healing of heart and boss is not spread over the pool')
check('getSharedPool(livingBosses)' in function(heart, 'BossRules::Health RoomDungeonTemple::getShownHealth()'),
      'J1: the shared pool is not shown in place of the heart health')
check('BossRules::sharedHeartFalls(mBossSeen, livingBosses' in function(heart, 'void RoomDungeonTemple::checkBossFall()'),
      'J1: the shared heart does not fall at an empty pool or with its boss')
check('!standsInBossRoom() && ' not in heart and 'return standsInBossRoom() && !getGameMap()' in heart,
      'J1: variant A no longer hides the heart')
creature = read('source/entities/Creature.cpp')
damage = function(creature, 'double Creature::takeDamage(')
check('getSharedBossHeart()' in damage and 'sharedHeart->takeSharedDamage(totalDamage, false)' in damage,
      'J1: a hit on the boss does not lower the shared pool')
check('BossRules::Health(getHP(nullptr), getHeartMaxHP()), healths)' in heart,
      'J1: the pool does not hold the heart health plus the boss health')

# J2 the abilities of the Erblasser
skills = read('source/creatureskill/CreatureSkillBoss.cpp')
for name in ('BossFear', 'BossSlow', 'BossTurn'):
    check('"%s"' % name in skills, 'J2: the ability line %s is not registered' % name)
fear = function(skills, 'bool CreatureSkillBossFear::tryUseSupport(')
check('fleeFromTile(bossTile, fearTurns)' in fear and 'BossRules::mayScareCreature' in fear,
      'J2: Letzter Wille does not scare the heroes as the Fear Trap does')
slow = function(skills, 'bool CreatureSkillBossSlow::tryUseSupport(')
check('new CreatureEffectSpeedChange(turns, mSpeedFactor, "SpellCreatureSlow")' in slow,
      'J2: Tote Hand does not slow the heroes as the Slow spell does')
turn = function(skills, 'bool CreatureSkillBossTurn::tryUseFight(')
check('target->changeSeat(creature->getSeat())' in turn and 'new CreatureEffectDefector(' in turn,
      'J2: Erbstreit does not turn the hero with a short Defector effect')
render = read('source/render/RenderManager.cpp')
check('anim == EntityAnimation::last_will_anim' in render and 'anim == EntityAnimation::feud_anim' in render,
      'J2: the fallback model does not play its attack clip for the new abilities')
check('creature->isDefector()' in read('source/game/RaidManager.cpp') and
      '!creature->isDefector()' in read('source/game/CombatGroupManager.cpp'),
      'J2: a hero turned by Erbstreit leaves the raid for good')

if content_packages.has_content(repo):
    creatures = read('config/creatures.cfg').replace('\r\n', '\n')

    def block_of(table, name):
        """The [Creature] or [Equipment] block with the given Name line."""
        for block in re.findall(r'^\[(?:Creature|Equipment)\]\n(.*?)^\[/(?:Creature|Equipment)\]', table, re.M | re.S):
            if re.search(r'^\s+Name\s+%s\s*$' % re.escape(name), block, re.M):
                return block
        raise AssertionError('no block named ' + name)

    def value(block, key):
        """The values of the first line of the block that starts with the key."""
        match = re.search(r'^\s+%s\s+(.+?)\s*$' % re.escape(key), block, re.M)
        return match.group(1).split() if match else None

    orc = block_of(creatures, 'Orc')
    boss = block_of(creatures, 'Testator')
    check(value(boss, 'Boss') == ['1'], 'J2: the Erblasser is no boss')
    check(value(boss, 'MeshName') == ['Testator.mesh'] and value(boss, 'FallbackMeshName') == ['Orc.mesh'],
          'J2: the model of the Erblasser or its fallback')
    check(value(boss, 'Abilities') == ['disinherit', 'lastwill', 'deadhand', 'feud'], 'J2: the four ability names')
    check(value(boss, 'WeaponSpawnR') == ['SkullCane'] and value(boss, 'WeaponSpawnL') is None,
          'J2: one weapon, the skull cane in the right hand')
    check(float(value(boss, 'MinHP')[0]) == float(value(orc, 'MinHP')[0]) * 5 == 177.5 and
          float(value(boss, 'HP/Level')[0]) == float(value(orc, 'HP/Level')[0]) * 5 == 5.0,
          'J2: 5 times the health of the Orc')
    for key in ('GroundMoveSpeed', 'PhysicalDefense', 'MagicalDefense', 'ElementDefense', 'AttackRating',
                'DefenseRating', 'Strength', 'Dexterity', 'Life', 'PossessManaCost'):
        check(value(boss, key) == value(orc, key), 'J2: %s of the Orc' % key)
    orc_melee = [float(v) for v in value(orc, 'Melee')]
    boss_melee = [float(v) for v in value(boss, 'Melee')]
    check(boss_melee[:3] == orc_melee[:3] == [2.0, 1.0, 1.0] and
          [round(b, 6) for b in boss_melee[3:]] == [round(o * 2, 6) for o in orc_melee[3:]],
          'J2: Enterbt! is the strike of the Orc with double damage and the cooldown of a normal strike')
    check([float(v) for v in value(boss, 'BossFear')] == [35, 1, 5000, 1, 4, 5], 'J2: Letzter Wille')
    check([float(v) for v in value(boss, 'BossSlow')] == [28, 1, 6750, 1, 3, 8, 0.5], 'J2: Tote Hand')
    check([float(v) for v in value(boss, 'BossTurn')] == [49, 1, 8000, 1, 4, 6], 'J2: Erbstreit')
    skill_lines = boss[boss.index('[CreatureSkills]'):boss.index('[/CreatureSkills]')]
    names = [line.split()[0] for line in skill_lines.splitlines()[1:] if line.strip() and not line.strip().startswith('#')]
    check(names == ['Melee', 'BossFear', 'BossSlow', 'BossTurn'], 'J2: one strike and three abilities, nothing else')
    for key in ('WakefulnessLost/Turn', 'HungerGrowth/Turn', 'UrgeGrowth/Turn', 'ThirstGrowth/Turn', 'FeeBase',
                'FeePerLevel'):
        check(value(boss, key) == ['0'], 'J2: no %s' % key)
    behaviours = boss[boss.index('[CreatureBehaviours]'):boss.index('[/CreatureBehaviours]')]
    check('AttackEnemy' in behaviours and 'Flee' not in behaviours and 'Leave' not in behaviours,
          'J2: he never runs away')
    check('Testator' not in read('config/factions.cfg'), 'J2: no portal brings the Erblasser')
    cane = block_of(read('config/equipments.cfg').replace('\r\n', '\n'), 'SkullCane')
    check(value(cane, 'MeshName') == ['SkullCane.mesh'] and value(cane, 'WeaponType') == ['club'] and
          value(cane, 'Hands') == ['1'] and value(cane, 'CooldownNbTurns') == ['2'],
          'J2: the skull cane is a one-handed club with the cooldown of a normal strike')
else:
    content_packages.unchecked('check_wing3_campaign_code', ['the Erblasser and his skull cane (own rows of '
                                                             'config/creatures.cfg and config/equipments.cfg)'])

# J3 the ectoplasm theft
raid = read('source/game/RaidManager.cpp')
loot = function(raid, 'bool RaidManager::doLoot(')
check(loot.count('doStealEctoplasm(creature, myTile)') == 2, 'J3: the raid members do not steal ectoplasm')
steal = function(raid, 'bool RaidManager::doStealEctoplasm(')
check('GhostItem::ectoplasm' in steal and 'recordSeatEvent(seatId, "ectoplasmstolen")' in steal,
      'J3: the theft of ectoplasm is not counted for its keeper')
check('dropEctoplasmOfFallen();' in function(raid, 'void RaidManager::update()'),
      'J3: a fallen hero does not drop the ectoplasm')
check('carryOffEctoplasm(name)' in function(raid, 'void RaidManager::escapeMember(') and
      'carryOffEctoplasm(leader.getName())' in function(raid, 'void RaidManager::escape('),
      'J3: the ectoplasm of an escaping hero is not lost')
check('recordSeatEvent(piece.mSeatId, "ectoplasmcarriedoff")' in raid, 'J3: the lost ectoplasm is not counted')
check('mEctoplasmLoot.importPieceLine(rest)' in raid and 'mEctoplasmLoot.exportToStream(os);' in raid,
      'J3: the ectoplasm the heroes hold is not saved')

# J4 the third shard
runner = read('source/gamemap/LevelScriptRunner.cpp')
check('grantSummonChampion(gameMap);' in runner and 'seat->addSkill(SkillType::spellSummonChampion);' in runner,
      'J4: the last shard does not offer Summon champion at once')
campaign = function(read('source/game/Campaign.cpp'), 'bool Campaign::findShard()')
check('mSavedChampionAvailable = true;' in campaign, 'J4: a loaded game keeps Summon champion away after the last shard')

# J5 neutral Skeletons and ghosts from the level file, the guards recorded
handler = read('source/gamemap/MapHandler.cpp')
check('nextParam != "[Creatures]"' in handler and '"Ghosts", GameEntityType::ghostEntity' in handler,
      'J5: the level file reads no creatures or no ghosts')
check('script.registerGuard(name, own.mSeatId);' in function(runner, 'void giveCreatureOrder('),
      'J5: a guard order does not record the guard')

# J6 the new conditions at their events
check('recordSeatEvent(getSeat()->getId(), "prisonskeleton")' in read('source/rooms/RoomPrison.cpp'),
      'J6: a Skeleton from the Prison is not counted')
check('recordSeatEvent(seat->getId(),"ectoplasmpressed")' in read('source/rooms/RoomGhostRoom.cpp'),
      'J6: pressed ectoplasm is not counted')
torture = function(read('source/rooms/RoomTorture.cpp'), 'void RoomTorture::convertVictim(')
check('recordSeatEvent(getSeat()->getId(), "turned")' in torture and
      'recordSeatEvent(getSeat()->getId(), "turned:hero")' in torture,
      'J6: a captured creature (a hero) that changed sides is not counted')
for condition in ('prisonSkeletons', 'ectoplasmPressed', 'ectoplasmStolen', 'ectoplasmCarriedOff', 'prisonersTurned',
                  'guardsCleared'):
    check('case LevelScriptConditionType::%s:' % condition in runner, 'J6: the condition %s is not evaluated'
          % condition)
check('areGuardsCleared(gameMap, script, cond.mSeatId)' in runner, 'J6: guards cleared is not evaluated')

for failure in failures:
    print('FAIL: ' + failure)
if failures:
    sys.exit(1)
print('wing 3 campaign code checks passed')
