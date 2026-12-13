"""Check of the game code of the wing 1 campaign (plan W1-P1, J1-J9).

The level script parser and writer of the new conditions and actions are run by check_level_script.py
(test_LevelScript.cpp). This check runs the Boost cases of the rules that need no game map
(test_CampaignLevelRules.cpp: the portal rule of the creature limit, research level cap, random loot bags, unowned
traps;
test_CampaignVoice.cpp: the recording families of the campaign texts) with a stand-in for the Boost.Test
macros, and checks that the pieces that need the running game are connected, so a missing hook is found
without playing:

  J1  Tutorial=1 of a wing package, the skip of the campaign table and of the tutorial window
  J2  the tutorial window (top centre, the window of the in-game UI sheet, no step counter, Continue, skip,
      green tick, glowing HUD button, arrow over a tile, height fitted to the wrapped text, camera not blocked)
      and its network message in both directions
  J3  the inputs of the client (camera moved, zoomed, turned, build menu) and the hooks of ate, lootbag,
      trapfired on the server
  J4  the portal rule replaced CreatureLimit of the [Info] block: an older line is read and ignored, never written;
      the portals stop at the places of the own portals and at the absolute limit (check_portal_creature_limit.py
      checks the rest of the portal rule)
  J5  ResearchLevelCap of the [Info] block refuses research above it, on the server and in the client tree
  J6  the hidden stone counts in the third story level of a wing
  J7  RandomCommon of a campaign level rolls a Common weapon or armour line for the level's creature types
  J8  narrator for story and end texts, keeper voice for steps and hints, silent without a recording
  J9  traps of a seat without player (no keeper) aim at keeper creatures

The fixed expected values (9 Boost cases of 00-CampaignLevelRules since the portal rule replaced the one case of the
creature limit of a level with six cases, 4 before; 1 of 00-CampaignVoice) were counted once.
"""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile

repo = Path(__file__).resolve().parents[2]
failures = []

#: Boost cases of the rule tests, counted once (test_CampaignLevelRules.cpp, test_CampaignVoice.cpp)
RULE_CASES = 9
VOICE_CASES = 1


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


run_boost('campaign_level_rules', ['source/tests/test_CampaignLevelRules.cpp', 'source/game/CampaignLevelRules.cpp'],
          RULE_CASES)
run_boost('campaign_voice', ['source/tests/test_CampaignVoice.cpp', 'source/sound/CampaignVoice.cpp'], VOICE_CASES)

# J1 tutorial and J6 stone in the third story level
campaign_h = read('source/game/Campaign.h')
campaign = read('source/game/Campaign.cpp')
check('else if(key == "Tutorial")' in campaign and 'bool mTutorial;' in campaign_h, 'J1: Tutorial=1 is not read')
check('bool skipTutorial();' in campaign_h and 'size_t findTutorialLevel() const;' in campaign_h,
      'J1: the campaign cannot find or skip the tutorial')
in_wing = function(campaign, 'size_t Campaign::findLevelInWing(')
check('mLevels[i].mTutorial' in in_wing, 'J1: the tutorial must not take a story cave of its wing')
check('static const size_t STONE_LEVEL_ORDER = 2;' in campaign_h, 'J6: the stone lies in the third story level')
discover = function(campaign, 'bool Campaign::discoverBonusLevel(')
check('findStoryLevelOfWingNoLock(wing, STONE_LEVEL_ORDER) != mPlayedLevel' in discover,
      'J6: discover counts only in the third story level of the wing')
world = read('source/game/CampaignWorld.cpp')
check('get_child_optional("tutorial")' in world and 'return campaign.findTutorialLevel();' in world,
      'J1: the optional tutorial cave of the campaign map is not read')
menu = read('source/modes/MenuModeCampaign.cpp')
check('fillTutorialButtons();' in function(menu, 'void MenuModeCampaign::activate(') and
      'Campaign::getSingleton().skipTutorial()' in function(menu, 'bool MenuModeCampaign::skipTutorialPressed('),
      'J1: the campaign table has no tutorial skip')

# J2 tutorial window and its messages
window = read('source/render/TutorialWindow.cpp')
for needle in ('"OD/SheetWindow"', '"OD/MenuTextButton"', 'mode.game.tutorial.continue', 'mode.game.tutorial.skip',
               'mode.game.tutorial.hint', 'TICK_IMAGE = "GoalStatus/Reached"',
               'bar->setProperty("ImageColours", colour);', 'const std::string colour = glowColour(mAnimationTime);',
               'projectToScreen(camera', 'CEGUI::UDim(0.5f, -WINDOW_WIDTH / 2.0f), CEGUI::UDim(0.0f, WINDOW_TOP)'):
    check(needle in window, 'J2: the tutorial window lacks ' + needle)
# The glowing frame is a gold tinted white picture: the dark brown frame pictures of the skin tinted gold stayed
# nearly black, so the button of a step did not glow
check('"FrameColours", glowColour(' not in window and 'texture.loadFromMemory(&white[0]' in
      function(window, 'bool TutorialWindow::loadGlowImage('),
      'J2: the glowing frame must be the gold tinted white picture, not the tinted frame of the skin')
# A step that asks for the build panel counts it as opened when the panel is already open (it starts open)
check('reportTutorialInput("menu:build")' in function(read('source/modes/GameMode.cpp'),
      'void GameMode::setTutorialWindow('),
      'J3: a build panel that is already open does not complete the step that asks for it')
# The area to mark: drawn in the world over its tiles while the step is shown, never caught by a scene query
area = function(window, 'void TutorialWindow::updateArea(')
check('!mShown.mArea' in area and 'mShown.mDone' in area and 'hideArea();' in area and
      'setQueryFlags(0)' in area and 'addAreaShape(*marking' in area and 'addAreaShape(*shadow' in area,
      'J2: the tutorial window does not draw the area to mark')
check('updateArea(gameMap);' in function(window, 'void TutorialWindow::update(') and
      'hideArea();' in function(window, 'void TutorialWindow::close(') and
      'destroyArea();' in function(window, 'TutorialWindow::~TutorialWindow('),
      'J2: the area to mark is not shown, hidden and removed with the window')
# The tutorial is no slide show: the window shows no step number and no step count
check('mode.game.tutorial.step' not in window and 'mTotal' not in window,
      'J2: the tutorial window must not show a step counter')
check('Translation::countWrappedLines(text, textWidth, measure)' in function(window, 'void TutorialWindow::fitToText(')
      and 'fitToText(text, ' in function(window, 'void TutorialWindow::applyState('),
      'J2: the tutorial window does not fit its height to the wrapped text')
check('mWindow->setUserString(Gui::ALLOW_CAMERA_INPUT, "true");' in window and
      'child->getUserString(Gui::ALLOW_CAMERA_INPUT) == "true"' in
      function(read('source/modes/GameEditorModeBase.cpp'), 'bool GameEditorModeBase::cameraInputBlocked('),
      'J3: the open tutorial window blocks the camera keys it asks for')
server_names = read('source/network/ServerNotification.h')
client_names = read('source/network/ClientNotification.h')
check('    possessionSkillBar,\n' in server_names and 'tutorialWindow\n};' in server_names,
      'J2: tutorialWindow must be appended after possessionSkillBar')
check('    askCombatGroupEdit,\n' in client_names and 'askTutorialInput\n};' in client_names,
      'J3: askTutorialInput must be appended after askCombatGroupEdit')
check('LAST_CLIENT_NOTIFICATION_TYPE = ClientNotificationType::askTutorialInput;' in read('source/network/ServerGuards.h'),
      'J3: the server guard must accept askTutorialInput')
runner = read('source/gamemap/LevelScriptRunner.cpp')
send = function(runner, 'void sendTutorialWindows(')
client = read('source/network/ODClient.cpp')
receive = client[client.index('case ServerNotificationType::tutorialWindow:'):]
fields = ['mShown', 'mStep', 'mTotal', 'mDone', 'mContinue', 'mHintId', 'mVoice', 'mText', 'mGlow', 'mArrow',
          'mArrowX', 'mArrowY', 'mArea', 'mAreaX1', 'mAreaY1', 'mAreaX2', 'mAreaY2']
check(' << '.join('state.' + f for f in fields) in send.replace('\n            << ', ' << ').replace('\n        << ', ' << '),
      'J2: the server writes the tutorial window in another order')
check(' >> '.join('state.' + f for f in fields) in receive[:900].replace('\n                >> ', ' >> '),
      'J2: the client reads the tutorial window in another order')
check('sendTutorialWindows(gameMap, script);' in function(runner, 'void LevelScriptRunner::doTurn('),
      'J2: changed tutorial windows are not sent')
server = read('source/network/ODServer.cpp')
tutorial_case = server[server.index('case ClientNotificationType::askTutorialInput:'):]
tutorial_case = tutorial_case[:tutorial_case.index('break;\n        }')]
check('LevelScript::isPlayerInputEvent(inputEvent)' in tutorial_case and 'recordSeatEvent(' in tutorial_case,
      'J3: the server must count only known inputs of the own seat')

# J3 inputs of the client and hooks of the server
game = read('source/modes/GameMode.cpp')
controls = function(game, 'void GameMode::updateCameraControls(')
for needle in ('reportTutorialInput("camera:moved")', 'reportTutorialInput("camera:zoomed")',
               'reportTutorialInput("camera:turned")'):
    check(needle in controls, 'J3: the camera keys do not report ' + needle)
check('reportTutorialInput("camera:zoomed")' in function(game, 'void GameMode::handleMouseWheel('),
      'J3: the mouse wheel does not report a zoom')
check('reportTutorialInput("menu:build")' in function(game, 'bool GameMode::toggleControlPanel('),
      'J3: opening the build panel is not reported')
check('sendTutorialInput("continue:" + stepOrHint)' in function(game, 'void GameMode::onTutorialContinue('),
      'J2: the Continue button is not reported')
check('campaign.skipTutorial();' in function(game, 'void GameMode::onTutorialSkip('),
      'J1: the skip button of the tutorial window does not skip')
eat = read('source/creatureaction/CreatureActionEatChicken.cpp')
check('script.recordEvent(creature.getName(), "ate");' in eat and 'recordSeatEvent(creature.getSeat()->getId(), "ate");' in eat,
      'J3: a meal is not counted')
trap = function(read('source/traps/Trap.cpp'), 'bool Trap::fireTile(')
check('recordSeatEvent(getSeat()->getId(), "trapfired")' in trap, 'J3: a trap shot is not counted')
bag = read('source/entities/ItemBagEntity.cpp')
check('notifyTakenBy(carrier->getSeat());' in bag, 'J3: a bag carried by a worker is not found')
check('notifyTakenBy(getSeat());' in function(read('source/game/Player.cpp'), 'void Player::pickUpEntity('),
      'J3: a bag taken with the hand is not found')
check('target->notifyTakenBy(creature.getSeat());' in read('source/creatureaction/CreatureActionPickupItem.cpp'),
      'J3: a bag taken by a creature is not found')

# J4 and J5 level limits
map_handler = read('source/gamemap/MapHandler.cpp')
check('param = "ResearchLevelCap\\t";' in map_handler and '"ResearchLevelCap\\t" << gameMap.' in map_handler,
      'J5: ResearchLevelCap of the [Info] block is not read and written')
# The portal rule: an older CreatureLimit line is read and ignored, never written
check('param = "CreatureLimit\\t";' in map_handler and '"CreatureLimit\\t" << gameMap.' not in map_handler,
      'J4: the removed CreatureLimit of the [Info] block is not read and ignored')
limit = function(read('source/gamemap/GameMap.cpp'), 'uint32_t GameMap::getMaxNumberCreatures(')
check('CampaignLevelRules::portalCreatureLimit(getPortalPlaces(seat), dominionBonus' in limit,
      'J4: the creature limit does not follow the portals')
check('CampaignLevelRules::portalMaySpawn(portalCreatures, portalLimit, numCreatures,' in read('source/rooms/RoomPortal.cpp'),
      'J4: the portal does not stop at the portal limit and the absolute limit')
seat = read('source/game/Seat.cpp')
check('CampaignLevelRules::isResearchLevelAllowed(level, mGameMap->getResearchLevelCap())' in
      function(seat, 'const char* Seat::getResearchGateFailure('), 'J5: research above the cap is not refused')
check('packet << gameMap->getResearchLevelCap();' in server and 'gameMap->setResearchLevelCap(researchLevelCap);' in client,
      'J5: the client does not get the research level cap')

# J7 random loot bags of a campaign level
check('getGameMap()->rollLevelLootItem()' in bag and 'Campaign::getSingleton().isActive()' in bag,
      'J7: RandomCommon of a campaign level is not rolled for the level')
roll = function(read('source/gamemap/GameMap.cpp'), 'std::unique_ptr<ItemInstance> GameMap::rollLevelLootItem(')
check('CampaignLevelRules::lootBagLines(lines, types)' in roll and 'Quality::common' in roll,
      'J7: the loot bag roll does not use the rules of the level')

# J8 voices
check('playNarratorLine(CampaignVoice::getNarratorFamily(campaignLevel.mBriefing))' in
      function(menu, 'void MenuModeCampaign::showBriefing('), 'J8: the story window has no narrator')
check('playNarratorLine(mResultVoice)' in function(menu, 'void MenuModeCampaign::showDebriefing(') and
      'CampaignVoice::getNarratorFamily(level.mDebriefing)' in menu, 'J8: the end text has no narrator')
check('stopNarratorLine()' in function(menu, 'void MenuModeCampaign::hideBriefing('), 'J8: the narrator does not stop')
check('playKeeperVoiceLine(family)' in function(window, 'void TutorialWindow::applyState('),
      'J8: the tutorial steps and hints have no keeper voice')
sound = read('source/sound/SoundEffectsManager.cpp')
# Every recording, the campaign recordings too, is only listed at the start and decoded when it is played
startup = ''.join(function(sound, signature) for signature in (
    'SoundEffectsManager::SoundEffectsManager()', 'void SoundEffectsManager::readSounds(',
    'void SoundEffectsManager::collectRelativeSounds()'))
check('getGameSound(' not in startup and 'loadFamilySound(' not in startup
      and 'loadFamilySound(' in function(sound, 'bool SoundEffectsManager::playNarratorLine(')
      and 'loadFamilySound(' in function(sound, 'void SoundEffectsManager::playRelativeSound('),
      'J8: campaign recordings must load only when played')

# J9 traps of no keeper
visible = function(read('source/gamemap/GameMap.cpp'), 'std::vector<GameEntity*> GameMap::getVisibleCreatures(')
check('if(seat->getPlayer() == nullptr)' in visible and 'TrapTargetRules::isEnemyTarget(' in visible,
      'J9: a trap of a seat without player reads a missing player')

if failures:
    for failure in failures:
        print('FAIL ' + failure)
    sys.exit(1)
print('wing 1 campaign code: ok')
