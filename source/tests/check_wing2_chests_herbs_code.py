"""Check of the game code of the wing 2 chests and herb thefts (plan W2-P1, J2 and J7, and the chest conditions of J5).

The level script parser and writer of the conditions "chest seen" and "chest cracked" (name, any, all) and the saved
opened chests are run by check_level_script.py (test_LevelScript.cpp, case chest_conditions_fire_and_are_saved). This
check runs the Boost cases of the rules that need no game map with a stand-in for the Boost.Test macros
(test_ChestRules.cpp: Rare only with Fine Tools, Epic only with Master Tools, a Common chest of a campaign level holds a
Common item of a creature type of the level and differs between plays; test_RaidHerbLoot.cpp: a hero picks up a herb
bundle, carries it off through the gate, drops it when he falls, saved games keep it), and checks that the pieces that
need the running game are connected, so a missing hook is found without playing:

  J2  a chest of the level file (an item gift box) is a level chest, the keeper's hand takes it and puts it into the
      Workshop, a Ziv carries it there as before and leaves it there, the Workshop opens it with the tool gates of
      ChestRules, a RandomCommon chest of a campaign level rolls GameMap::rollLevelLootItem (the wing 1 loot bag roll)
  J5  an opened level chest is counted for the level script; the runner evaluates chest seen and chest cracked
  J7  raid members steal herb bundles in doLoot, drop them when they fall, carry them off through the gate and the
      raid saves them; keeper workers still carry herb bundles to their own Alchemy Lab

The fixed expected values (2 Boost cases of 00-ChestRules, 2 of 00-RaidHerbLoot) were counted once when the check was
written.
"""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile
import time

repo = Path(__file__).resolve().parents[2]
failures = []

#: Boost cases of the rule tests, counted once (test_ChestRules.cpp, test_RaidHerbLoot.cpp)
CHEST_CASES = 2
HERB_CASES = 2


def read(relative):
    """The text of a file of the repository."""
    return (repo / relative).read_text(encoding='utf-8')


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


SHIM = r'''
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


def compiler_prefix():
    """The command prefix that makes cl available, None when no compiler is found."""
    if shutil.which('cl'):
        return ''
    base = os.environ.get('OD_VS_PATH') or r'C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools'
    vcvars = Path(base) / 'VC' / 'Auxiliary' / 'Build' / 'vcvars64.bat'
    if vcvars.exists():
        return 'call "%s" >nul 2>nul && ' % vcvars
    return None


def phase(name, seconds):
    """Writes one phase measurement for the profiled check wrapper."""
    print('ODP_TEST_PHASE {"name":"%s","seconds":%.3f}' % (name, seconds))


def run_boost(name, sources, expected_cases):
    """Compiles the Boost test file with its sources against the stand-in and runs it."""
    gxx = shutil.which('g++') or shutil.which('clang++')
    prefix = None if gxx else compiler_prefix()
    if not gxx and prefix is None:
        print('SKIP %s: no C++ compiler found' % name)
        return
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        (tmp / 'BoostTestTargetConfig.h').write_text(SHIM)
        (tmp / 'main.cpp').write_text(MAIN)
        exe = tmp / (name + '.exe')
        files = [str(repo / s) for s in sources] + [str(tmp / 'main.cpp')]
        start = time.monotonic()
        if gxx:
            build = subprocess.run([gxx, '-std=c++11', '-o', str(exe), '-I' + str(tmp), '-I' + str(repo / 'source')]
                                   + files)
        else:
            line = prefix + 'cl /nologo /EHsc /Fe"%s" /Fo"%s/" /I"%s" /I"%s" %s' % (
                exe, tmp.as_posix(), tmp, repo / 'source', ' '.join('"%s"' % f for f in files))
            build = subprocess.run(line, shell=True)
        phase(name + ' compile', time.monotonic() - start)
        if build.returncode != 0:
            failures.append('%s: the Boost cases do not compile' % name)
            return
        start = time.monotonic()
        result = subprocess.run([str(exe)], capture_output=True, text=True)
        phase(name + ' run', time.monotonic() - start)
        print(result.stdout.strip())
        check(result.returncode == 0, '%s: a Boost case fails' % name)
        check(result.stdout.strip().endswith('%d cases, 0 failures' % expected_cases),
              '%s: expected %d Boost cases' % (name, expected_cases))


run_boost('chest_rules', ['source/tests/test_ChestRules.cpp', 'source/giftboxes/ChestRules.cpp',
                          'source/game/CampaignLevelRules.cpp'], CHEST_CASES)
run_boost('raid_herb_loot', ['source/tests/test_RaidHerbLoot.cpp', 'source/game/RaidHerbLoot.cpp'], HERB_CASES)

# The new sources belong to the game and to the Boost tests
cmake = read('CMakeLists.txt')
check('${SRC}/giftboxes/ChestRules.cpp' in cmake and '${SRC}/game/RaidHerbLoot.cpp' in cmake,
      'the chest rules and the raid herb loot are not built into the game')
tests_cmake = read('source/tests/CMakeLists.txt')
check('add_boost_test(00-ChestRules' in tests_cmake and 'add_boost_test(00-RaidHerbLoot' in tests_cmake,
      'the Boost tests 00-ChestRules and 00-RaidHerbLoot are not registered')

# J2 chests: level chest, hand, carry, opening, roll
box = read('source/giftboxes/GiftBoxItem.cpp')
check('ChestRules::canOpen(getItemQuality(), seat.isSkillDone(SkillType::trapFineTools),' in
      function(box, 'bool GiftBoxItem::canCrack(') and
      'seat.isSkillDone(SkillType::trapMasterTools)' in function(box, 'bool GiftBoxItem::canCrack('),
      'J2: the Workshop does not open chests with the tool gates of ChestRules')
crack = function(box, 'std::unique_ptr<ItemInstance> GiftBoxItem::crack(')
check('ChestRules::rollsForLevelCreatures(mRandomQuality, campaignLevel)' in crack and
      'getGameMap()->rollLevelLootItem()' in crack and 'Campaign::getSingleton().isActive()' in crack,
      'J2: a RandomCommon chest of a campaign level is not rolled for the creature types of the level')
check('ItemDrops::resolve(*getGameMap(), mRandomQuality)' in crack,
      'J2: chests outside the campaign lost the roll of the item catalogue')
pickup = function(box, 'bool GiftBoxItem::tryPickup(')
check('seat->hasVisionOnTile(tile)' in pickup and 'room->getSeat() == seat' in pickup,
      'J2: the keeper hand does not take a chest he sees')
check('seat->hasVisionOnTile(tile)' in function(box, 'bool GiftBoxItem::tryDrop('),
      'J2: the keeper hand does not put a chest on ground he sees')
carry = function(box, 'EntityCarryType GiftBoxItem::getEntityCarryType(')
check('storage->getType() == RoomType::workshop' in carry and 'EntityCarryType::giftBox' in carry,
      'J2: a Ziv does not carry a chest to the Workshop and leave it there')
load = function(box, 'bool GiftBoxItem::importFromStream(')
check('mLevelChest = true;' in load and 'getSavedTurnNumber() == 0' in load and 'LEVEL_CHEST_TOKEN' in load,
      'J2: a box of the level file is not a level chest')
check('stream << LEVEL_CHEST_TOKEN' in function(box, 'void GiftBoxItem::exportToStream('),
      'J2: a saved game forgets which chests belong to the level')
workshop = function(read('source/rooms/RoomWorkshop.cpp'), 'void RoomWorkshop::doUpkeep()')
check('mCrackBox->isLevelChest()' in workshop and
      'getLevelScript().observeChestCracked(getSeat()->getId(), mCrackBox->getName())' in workshop,
      'J5: a chest opened at the Workshop is not counted for the level script')
check(workshop.index('observeChestCracked') < workshop.index('mCrackBox->deleteYourself();'),
      'J5: the chest must be counted before it is deleted')

# J5 chest conditions in the runner
runner = read('source/gamemap/LevelScriptRunner.cpp')
met = function(runner, 'bool isConditionMet(GameMap& gameMap, const LevelScript& script, const LevelScriptCondition& cond)')
check('case LevelScriptConditionType::chestSeen:\n            return isChestSeen(gameMap, cond);' in met,
      'J5: chest seen is not evaluated')
check('script.areAllChestsCracked(cond.mSeatId, countUnopenedLevelChests(gameMap))' in met and
      'script.isChestCracked(cond.mSeatId, cond.mName)' in met, 'J5: chest cracked is not evaluated')
seen = function(runner, 'bool isChestSeen(')
check('GiftBoxType::item' in seen and 'seat->hasVisionOnTile(tile)' in seen and '!tile->isFullTile()' in seen,
      'J5: chest seen must ask for a chest on open ground the seat sees')
check('isLevelChest()' in function(runner, 'uint32_t countUnopenedLevelChests('),
      'J5: chest cracked all must count the unopened chests of the level file')

# J7 herb thefts of the raid
manager = read('source/game/RaidManager.cpp')
loot = function(manager, 'bool RaidManager::doLoot(Creature& creature)')
# Wing 3 lets a member without a herb bundle to steal take the keeper's ectoplasm after it (doStealEctoplasm)
check(loot.count('return doStealHerbs(creature, myTile) || doStealEctoplasm(creature, myTile);') == 2,
      'J7: the members do not steal herb bundles')
steal = function(manager, 'bool RaidManager::doStealHerbs(')
check('GameEntityType::herbBundleEntity' in steal and 'mHerbLoot.take(name, herb, count' in steal and
      'bundleHere->deleteYourself();' in steal and 'recordEvent(name, "steals")' in steal and
      'LevelScriptRunner::walkToNearestTile(creature, herbTiles)' in steal,
      'J7: a member does not take a herb bundle or walk to it')
check('dropHerbsOfFallen();' in function(manager, 'void RaidManager::update()'),
      'J7: the herb bundles of fallen members are not dropped')
drop = function(manager, 'void RaidManager::dropHerbsOfFallen()')
check('mHerbLoot.release(name)' in drop and 'new HerbBundleEntity(&mGameMap, held.mHerb, held.mCount)' in drop,
      'J7: a fallen member does not drop its herb bundle')
check('mHerbLoot.carryOff(name)' in function(manager, 'void RaidManager::escapeMember(') and
      'mHerbLoot.carryOff(leader.getName())' in function(manager, 'void RaidManager::escape(RaidGroupData& group'),
      'J7: herbs are not carried off through the gate')
check('mHerbLoot.exportToStream(os);' in function(manager, 'void RaidManager::exportToStream(') and
      'mHerbLoot.importBundleLine(rest)' in function(manager, 'bool RaidManager::importFromStream('),
      'J7: a saved game loses the herbs the members hold')
check('mHerbLoot.clear();' in function(manager, 'void RaidManager::clear()'), 'J7: a new level keeps old herb loot')
bundle = function(read('source/entities/HerbBundleEntity.cpp'), 'EntityCarryType HerbBundleEntity::getEntityCarryType(')
check('carrier->getDefinition()->isWorker()' in bundle and 'EntityCarryType::herbBundle' in bundle,
      'J7: keeper workers no longer carry herb bundles to their Alchemy Lab')

if failures:
    for failure in failures:
        print('FAIL ' + failure)
    sys.exit(1)
print('wing 2 chests and herbs code: ok')
