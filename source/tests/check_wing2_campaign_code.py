"""Check of the game code of the wing 2 level script (plan W2-P1, J4, J5 and J6).

The level script parser and writer of the new conditions, the BossRoom line, the home destination of the stone and
the guard order are run by check_level_script.py (test_LevelScript.cpp). This check runs the Boost case of the old
doors of no keeper (test_TrapTargetRules.cpp) with a stand-in for the Boost.Test macros and checks that the pieces that
need the running game are connected, so a missing hook is found without playing:

  J4  a stone sent home goes to the boss room of the BossRoom line, else to the central tile of the heart
  J5  the conditions brewed, researched, herb seen and roomseen are evaluated, the Alchemy Lab counts a brewed potion
      and built takes kinds and comma lists
  J6  the guard order keeps a neutral guard at its post; the gas, spike and boulder traps of a seat without player
      aim through GameMap::getVisibleCreatures (TrapTargetRules); a locked old door of no keeper holds back every
      creature of another seat and cannot be claimed

The fixed expected value (1 Boost case of 00-TrapTargetRules) was counted once when the check was written.
"""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile

repo = Path(__file__).resolve().parents[2]
failures = []

#: Boost cases of test_TrapTargetRules.cpp, counted once
DOOR_CASES = 1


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
        if gxx:
            build = subprocess.run([gxx, '-std=c++11', '-o', str(exe), '-I' + str(tmp), '-I' + str(repo / 'source')]
                                   + files)
        else:
            line = prefix + 'cl /nologo /EHsc /Fe"%s" /Fo"%s/" /I"%s" /I"%s" %s' % (
                exe, tmp.as_posix(), tmp, repo / 'source', ' '.join('"%s"' % f for f in files))
            build = subprocess.run(line, shell=True)
        if build.returncode != 0:
            failures.append('%s: the Boost cases do not compile' % name)
            return
        result = subprocess.run([str(exe)], capture_output=True, text=True)
        print(result.stdout.strip())
        check(result.returncode == 0, '%s: a Boost case fails' % name)
        check(result.stdout.strip().endswith('%d cases, 0 failures' % expected_cases),
              '%s: expected %d Boost cases' % (name, expected_cases))


run_boost('trap_target_rules', ['source/tests/test_TrapTargetRules.cpp'], DOOR_CASES)
check('add_boost_test(00-TrapTargetRules' in read('source/tests/CMakeLists.txt'),
      'J6: the Boost case of the old doors is not registered')

runner = read('source/gamemap/LevelScriptRunner.cpp')
script = read('source/gamemap/LevelScript.cpp')

# J4 the stone sent home
stone = read('source/entities/MissileStone.cpp')
delivery = function(stone, 'Tile* MissileStone::getDeliveryTile(')
check('LevelScriptRunner::getStoneHomeTile(*getGameMap(), mDeliverySeat)' in delivery,
      'J4: a stone sent home does not ask for the boss room or the heart')
check('if(!isSentHome() && (mDeliveryX < 0 || mDeliveryY < 0))' in function(stone, 'bool MissileStone::importFromStream('),
      'J4: a saved stone sent home is refused')
home = function(runner, 'Tile* LevelScriptRunner::getStoneHomeTile(')
check('RoomType::dungeonTemple' in home and 'getLevelScript().getStoneHomeTile(seatId, hasHeart, heartX, heartY, x, y)' in home,
      'J4: the home tile does not choose between the boss room and the heart')
check('else if(key == "BossRoom")' in script and 'os << "BossRoom\\t"' in script,
      'J4: the BossRoom line is not read and written')
check('configureTransport(delivery->mText, delivery->mSeatId, delivery->mX2, delivery->mY2)' in runner,
      'J4: the stone actions do not pass their destination')

# J5 the new conditions
condition = function(runner, 'bool isConditionMet(')
for kind in ('potionsBrewed', 'skillsResearched', 'herbSeen', 'roomSeen'):
    check('case LevelScriptConditionType::%s:' % kind in condition, 'J5: the condition %s is not evaluated' % kind)
    check('case LevelScriptConditionType::%s:' % kind in script, 'J5: the condition %s is not written' % kind)
check('levelScriptTrapMatches(cond.mName, TrapManager::getTrapNameFromTrapType(trap->getType()), trap->isDoor())'
      in condition, 'J5: built does not take kinds and comma lists')
lab = function(read('source/rooms/RoomAlchemyLab.cpp'), 'bool RoomAlchemyLab::useRoom(')
check('recordSeatEvent(getSeat()->getId(), "brewed")' in lab and
      'recordSeatEvent(getSeat()->getId(), "brewed:" + data.mPotion)' in lab, 'J5: a brewed potion is not counted')
watched = function(script, 'void LevelScript::recordEvent(')
check('LevelScriptConditionType::potionsBrewed' in watched, 'J5: the brewed events of a seat are never watched')

# J6 guards, old traps and old doors
order = function(runner, 'bool LevelScriptRunner::doCreatureOrder(')
check('if(current.mJob == "guard")' in order, 'J6: the guard order is not carried out')
check('(job == "guard")' in function(script, 'bool parseOrderJob('), 'J6: the guard order is not read')
visible = function(read('source/gamemap/GameMap.cpp'), 'std::vector<GameEntity*> GameMap::getVisibleCreatures(')
check('if(seat->getPlayer() == nullptr)' in visible and 'TrapTargetRules::isEnemyTarget(' in visible,
      'J6: a trap of a seat without player reads a missing player')
for trap_file, signature in (('source/traps/TrapGas.cpp', 'bool TrapGas::shoot('),
                             ('source/traps/TrapSpike.cpp', 'bool TrapSpike::shoot('),
                             ('source/traps/TrapBoulder.cpp', 'bool TrapBoulder::shoot(')):
    check('getGameMap()->getVisibleCreatures(' in function(read(trap_file), signature),
          'J6: %s does not aim through getVisibleCreatures' % signature)
check('getGameMap()->getVisibleCreatures(tileVector, getSeat(), true)' in read('source/entities/MissileObject.cpp'),
      'J6: the rolling boulder does not hit through getVisibleCreatures')
door = read('source/traps/TrapDoor.cpp')
check('TrapTargetRules::mayPassLockedDoor(getSeat()->isRogueSeat()' in function(door, 'double TrapDoor::getCreatureSpeed('),
      'J6: an old door of no keeper does not hold back the keeper creatures')
check('TrapTargetRules::isOldDoorBarrier(getSeat()->isRogueSeat(), mIsLocked)' in function(door, 'bool TrapDoor::isClaimable(')
      and 'TrapTargetRules::isOldDoorBarrier(getSeat()->isRogueSeat(), mIsLocked)' in function(door, 'void TrapDoor::claimForSeat('),
      'J6: an old door of no keeper can be claimed instead of broken')

if failures:
    for failure in failures:
        print('FAIL ' + failure)
    sys.exit(1)
print('wing 2 campaign code: ok')
