"""Keeper lines of the own keeper voice: every moment speaks, no constant talk, no voice selection.

Probe part: runs source/tests/test_KeeperLines.cpp without Boost.Test (a tiny stand-in for the macros it uses, like
check_voice_language.py), compiled with sound/KeeperLines.cpp and game/RaidRules.cpp; no game build and no sound
library is needed. The test cases check the rules against constant talk (no line twice at once, the repeat pauses, the
full queue that keeps danger and end lines), the one line of a situation that triggers several moments at once (the
moments travel joined as one family, one line is chosen among the lines of all of them, the gate is asked without
remembering) and the warning before the Moreya gate opens (once before every raid group, not without a countdown).

Static part, always:
  * source/sound/KeeperLines.h declares exactly the families of MOMENTS ("Keeper/<family>"), and every family is used
    by the game code outside KeeperLines.cpp;
  * the game sends EXPECTED_KEEPER_LINE_SITES keeper lines with GameMap::fireKeeperLine (each with the repeat pause of
    the server), the client queues keeper lines through the gate and plays interface sounds at once;
  * one situation that triggers several moments at once says one line: the game sends them with
    GameMap::fireKeeperLines (EXPECTED_COMBINED_SITES call sites, the starved prisoner who rises as a skeleton among
    them), joined as one family, and the client chooses one line among the lines of those moments that the gate takes;
  * scripted campaign objectives speak GoalMet and GoalFailed, the raid warns KeeperLines::RAID_WARNING_SECONDS = 10
    seconds before the gate opens;
  * the game data holds no keeper recording (no "Keeper" folder below sounds/Relative) and no voice "KeeperGroan";
  * the settings have no keeper voice: no KeeperVoice in the settings layout, the settings window, the config and
    the default user config.
With the content present:
  * the language packages of KEEPER_LANGUAGES (lang-de, lang-en, lang-ru, lang-fr, lang-pl, lang-it, lang-es,
    lang-pt-br, lang-zh-hans, lang-zh-hant, lang-ja, lang-ko, lang-tr, lang-hr, lang-cs, lang-uk) hold, for every
    family, exactly the files <moment>_1.ogg to
    <moment>_<count>.ogg of MOMENTS below sounds/Relative/Default/Keeper/<family>/ and no other recording (the
    recordings of the campaign texts below the folders of CAMPAIGN_FOLDERS are not keeper moments and not counted);
    lang-zh-hans and lang-zh-hant hold the same Mandarin recordings, byte for byte (the voice lookup goes from the
    chosen language straight to English);
  * every language of the game (source/tests/game_languages.py) is one of KEEPER_LANGUAGES, so the keeper speaks
    every language of the game;
  * the CREDITS of the content repository has one row per family and language, marked "AI-generated with ElevenLabs"
    and "All rights reserved";
  * the overview table KEEPER-LINES.md next to the English files names every file exactly once with the German and
    English text and their state, then a text and a state column for every language of TABLE_LANGUAGES in that
    order (one Mandarin Chinese column for zh-Hans and zh-Hant; the columns are named Russian, French, Polish,
    Italian, Spanish, Brazilian Portuguese, Mandarin Chinese, Japanese, Korean, Turkish, Croatian, Czech and
    Ukrainian, each followed by its state column), every state "approved", and no file that does not
    exist.

Fixed expected values, counted once for this branch: the 60 moments K01 to K60 with their families and line counts
(3 lines per moment, 4 for the ten moments that had a voice line before: 190 per language, in German, English,
Russian, French, Polish, Italian, Spanish, Brazilian Portuguese, Mandarin Chinese (zh-Hans and zh-Hant),
Japanese, Korean, Turkish, Croatian, Czech and Ukrainian), EXPECTED_CASES test cases
with 0 failures, EXPECTED_KEEPER_LINE_SITES calls of fireKeeperLine, EXPECTED_COMBINED_SITES calls of
fireKeeperLines.

Usage (from the repository root): python source/tests/check_keeper_lines.py
"""
from pathlib import Path
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts'))
import content_packages  # noqa: E402
sys.path.insert(0, str(ROOT / 'source/tests'))
import game_languages  # noqa: E402
import campaign_packages  # noqa: E402

START = time.monotonic()
EXPECTED_CASES = 9
EXPECTED_KEEPER_LINE_SITES = 41
EXPECTED_COMBINED_SITES = 2
#: The languages with their own keeper recordings: every language of the game
KEEPER_LANGUAGES = ('de', 'en', 'ru', 'fr', 'pl', 'it', 'es', 'pt-BR', 'zh-Hans', 'zh-Hant', 'ja',
                    'ko', 'tr', 'hr', 'cs', 'uk')
#: Languages that hold the same recordings as another language: (language, language with the same files)
SHARED_RECORDINGS = (('zh-Hant', 'zh-Hans'),)
#: The languages with a text and a state column in the overview table after German and English, in column order
#: (zh-Hans stands for the Mandarin recordings of zh-Hans and zh-Hant; the columns of ko, tr, hr, cs and uk are named
#: Korean, Turkish, Croatian, Czech and Ukrainian)
TABLE_LANGUAGES = ('ru', 'fr', 'pl', 'it', 'es', 'pt-BR', 'zh-Hans', 'ja', 'ko', 'tr', 'hr', 'cs', 'uk')
#: The moments of the keeper: (moment, family, number of lines)
MOMENTS = (
    ('K01', 'HeartCritical', 3), ('K02', 'HeartUnderAttack', 3), ('K03', 'WeAreUnderAttack', 4),
    ('K04', 'AllyUnderAttack', 3), ('K05', 'HeroesComing', 3), ('K06', 'RaidGateOpensSoon', 3),
    ('K07', 'RaidArrives', 3), ('K08', 'RaidLeaderFlees', 3), ('K09', 'RaidLeaderEscaped', 3),
    ('K10', 'RaidPlunder', 3), ('K11', 'Jailbreak', 3), ('K12', 'CreatureRampaging', 3),
    ('K13', 'CreatureNew', 4), ('K14', 'CreatureGhost', 3), ('K15', 'PrisonerSkeleton', 3),
    ('K16', 'LichAwakes', 3), ('K17', 'GhostBoxBurst', 3), ('K18', 'TortureRevealed', 3),
    ('K19', 'TortureConverted', 3), ('K20', 'PrisonerStarved', 3), ('K21', 'CreatureUnhappy', 3),
    ('K22', 'CreatureFurious', 3), ('K23', 'CreatureUncontrolled', 3), ('K24', 'CreatureLeaving', 3),
    ('K25', 'CasinoWin', 3), ('K26', 'CreatureNoBed', 4), ('K27', 'CreatureNoFood', 4),
    ('K28', 'HatcheryEmpty', 3), ('K29', 'TreasuryFull', 3), ('K30', 'PrisonFull', 3),
    ('K31', 'CryptFull', 3), ('K32', 'ResearchNothing', 3), ('K33', 'WorkshopMissing', 3),
    ('K34', 'TavernMissing', 3), ('K35', 'InfirmaryNoMana', 3), ('K36', 'NotEnoughGold', 3),
    ('K37', 'NotEnoughMana', 3), ('K38', 'NoZiv', 3), ('K39', 'ZivsVanished', 3), ('K40', 'NewRoom', 3),
    ('K41', 'NewSpell', 3), ('K42', 'NewTrap', 3), ('K43', 'EnemyHeartDestroyed', 3), ('K44', 'GoalMet', 4),
    ('K45', 'GoalFailed', 4), ('K46', 'LevelStart', 3), ('K47', 'TimeUp', 3), ('K48', 'Victory', 4),
    ('K49', 'Defeat', 4), ('K50', 'Lost', 4), ('K51', 'AllyDefeated', 4), ('K52', 'TrainingNoGold', 3),
    ('K53', 'AlchemyIdle', 3), ('K54', 'TempleGift', 3), ('K55', 'SpaTooSmall', 3),
    ('K56', 'CreatureRelieved', 3), ('K57', 'ToiletQueue', 3), ('K58', 'MerchantEpicBought', 3),
    ('K59', 'MerchantEpicFound', 3), ('K60', 'ArenaTooSmall', 3),
)
EXPECTED_MOMENTS = 60
EXPECTED_LINES_PER_LANGUAGE = 190
KEEPER_FOLDER = 'sounds/Relative/Default/Keeper'
#: The folders of the campaign recordings in a language package (sound/CampaignVoice.h): keeper voice and narrator
CAMPAIGN_FOLDERS = (KEEPER_FOLDER + '/Campaign/', 'sounds/Relative/Narrator/Campaign/')
TABLE_NAME = 'KEEPER-LINES.md'

boost_shim = r'''
#include <functional>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

struct ShimCase {std::string name; std::function<void()> body;};
inline std::vector<ShimCase>& shimCases() {static std::vector<ShimCase> cases; return cases;}
inline int& shimFailures() {static int failures = 0; return failures;}
struct ShimRegister
{
    ShimRegister(const std::string& name, std::function<void()> body)
    { shimCases().push_back(ShimCase{name, body}); }
};
struct ShimAbort {};

#define BOOST_AUTO_TEST_CASE(name) \
    static void name(); \
    static ShimRegister shimRegister_##name(#name, name); \
    static void name()
#define SHIM_CHECK(cond, text, fatal) \
    do { if(!(cond)) { ++shimFailures(); std::cout << "FAIL " << __LINE__ << ": " << text << "\n"; \
         if(fatal) throw ShimAbort(); } } while(0)
#define BOOST_CHECK(cond) SHIM_CHECK((cond), #cond, false)
#define BOOST_REQUIRE(cond) SHIM_CHECK((cond), #cond, true)
#define BOOST_CHECK_EQUAL(a, b) SHIM_CHECK((a) == (b), #a " == " #b, false)
#define BOOST_REQUIRE_EQUAL(a, b) SHIM_CHECK((a) == (b), #a " == " #b, true)
'''

main_source = r'''
#include "BoostTestTargetConfig.h"
int main()
{
    for(const ShimCase& c : shimCases())
    {
        try { c.body(); }
        catch(const ShimAbort&) {}
    }
    std::cout << shimCases().size() << " cases, " << shimFailures() << " failures\n";
    return shimFailures() == 0 ? 0 : 1;
}
'''

errors = []


def check(condition, message):
    """Records the message when the condition does not hold."""
    if not condition:
        errors.append(message)


def phase(name, started):
    """Prints a phase measurement of this check (monotonic clock)."""
    print('ODP_TEST_PHASE {"name":"%s","seconds":%.3f}' % (name, time.monotonic() - started))


def read(path):
    """The text of a repository file."""
    return (ROOT / path).read_text(encoding='utf-8', errors='replace')


def find_vcvars():
    """Returns vcvars64.bat of the installed Visual Studio Build Tools (18 or 2022), or None."""
    bases = [os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)'),
             os.environ.get('ProgramFiles', r'C:\Program Files')]
    for base in bases:
        for version in ('18', '2022'):
            for edition in ('BuildTools', 'Community', 'Professional', 'Enterprise'):
                path = Path(base) / 'Microsoft Visual Studio' / version / edition / 'VC/Auxiliary/Build/vcvars64.bat'
                if path.exists():
                    return path
    return None


def run_test_cases():
    """Compiles and runs the test cases; returns their exit code and output."""
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        (tmp / 'BoostTestTargetConfig.h').write_text(boost_shim)
        (tmp / 'main.cpp').write_text(main_source)
        sources = [ROOT / 'source/sound/KeeperLines.cpp', ROOT / 'source/game/RaidRules.cpp',
                   ROOT / 'source/tests/test_KeeperLines.cpp', tmp / 'main.cpp']
        exe = tmp / 'keeper_lines_check.exe'
        compiler = shutil.which('g++') or shutil.which('clang++')
        if compiler:
            command = [compiler, '-std=c++11', '-o', str(exe), '-I' + str(tmp), '-I' + str(ROOT / 'source')] + [
                str(s) for s in sources]
            subprocess.run(command, check=True)
        else:
            vcvars = find_vcvars()
            assert shutil.which('cl') is not None or vcvars is not None, 'no C++ compiler found (cl or vcvars64.bat)'
            prefix = '' if shutil.which('cl') else 'call "%s" >nul 2>&1 && ' % vcvars
            flags = '/nologo /EHsc /MD /Fe"%s" /Fo"%s/" /I"%s" /I"%s"' % (exe, tmp.as_posix(), tmp, ROOT / 'source')
            line = prefix + 'cl ' + flags + ' ' + ' '.join('"%s"' % s for s in sources)
            subprocess.run(line, shell=True, check=True, stdout=subprocess.DEVNULL)
        result = subprocess.run([str(exe)], capture_output=True, text=True)
        return result.returncode, result.stdout


def body(source, signature):
    """A complete brace-delimited function starting at its signature."""
    start = source.index(signature)
    depth = 0
    for index in range(source.index('{', start), len(source)):
        depth += (source[index] == '{') - (source[index] == '}')
        if depth == 0:
            return source[start:index + 1]
    return source[start:]


def check_probe():
    """The test cases of test_KeeperLines.cpp."""
    started = time.monotonic()
    code, output = run_test_cases()
    print(output.strip())
    check(code == 0 and ('%d cases, 0 failures' % EXPECTED_CASES) in output,
          'test cases: expected %d cases with 0 failures' % EXPECTED_CASES)
    phase('probe', started)


def check_static():
    """The families, their call sites, the queue, the special triggers and the removed voice selection."""
    started = time.monotonic()
    check(len(MOMENTS) == EXPECTED_MOMENTS, 'MOMENTS lists %d moments' % EXPECTED_MOMENTS)
    check(sum(count for _, _, count in MOMENTS) == EXPECTED_LINES_PER_LANGUAGE,
          'MOMENTS lists %d lines per language' % EXPECTED_LINES_PER_LANGUAGE)
    header = read('source/sound/KeeperLines.h')
    declared = re.findall(r'const std::string (\w+) = "Keeper/(\w+)";', header)
    check(all(name == folder for name, folder in declared), 'every family constant names its own folder')
    check(sorted(name for name, _ in declared) == sorted(family for _, family, _ in MOMENTS),
          'KeeperLines.h declares exactly the families of MOMENTS')
    check('namespace SoundRelativeKeeperStatements' not in read('source/sound/SoundEffectsManager.h'),
          'the families are declared only in KeeperLines.h')

    uses = set()
    keeper_sites = 0
    combined_sites = 0
    for path in (ROOT / 'source').rglob('*.cpp'):
        if 'tests' in path.parts or path.name == 'KeeperLines.cpp':
            continue
        text = path.read_text(encoding='utf-8', errors='replace')
        uses.update(re.findall(r'SoundRelativeKeeperStatements::(\w+)', text))
        keeper_sites += len(re.findall(r'\bfireKeeperLine\(', text.replace('void GameMap::fireKeeperLine(', '')))
        combined_sites += len(re.findall(r'\bfireKeeperLines\(', text.replace('void GameMap::fireKeeperLines(', '')))
    for _, family, _ in MOMENTS:
        check(family in uses, 'the family %s is played by the game' % family)
    check(keeper_sites == EXPECTED_KEEPER_LINE_SITES,
          'fireKeeperLine: %d call sites, expected %d' % (keeper_sites, EXPECTED_KEEPER_LINE_SITES))
    check(combined_sites == EXPECTED_COMBINED_SITES,
          'fireKeeperLines: %d call sites, expected %d' % (combined_sites, EXPECTED_COMBINED_SITES))

    game_map = read('source/gamemap/GameMap.cpp')
    fire = body(game_map, 'void GameMap::fireKeeperLine(')
    check('isServerGameMap()' in fire and 'player->takeKeeperLineTurn(family, getTurnNumber())' in fire
          and 'fireRelativeSound(seats, family);' in fire, 'fireKeeperLine sends from the server with the repeat pause')
    combined = body(game_map, 'void GameMap::fireKeeperLines(')
    check('isServerGameMap()' in combined and 'player->takeKeeperLineTurn(family, getTurnNumber())' in combined
          and 'fireRelativeSound(seats, KeeperLines::joinMoments(dueFamilies));' in combined,
          'fireKeeperLines sends the due moments of one situation joined, from the server with the repeat pause')
    prison = body(read('source/rooms/RoomPrison.cpp'), 'void RoomPrison::doUpkeep(')
    check('keeperMoments.push_back(SoundRelativeKeeperStatements::PrisonerStarved);' in prison
          and 'keeperMoments.push_back(SoundRelativeKeeperStatements::PrisonerSkeleton);' in prison
          and 'fireKeeperLines(getSeat()->getPlayer(), keeperMoments);' in prison
          and 'fireKeeperLine(' not in prison,
          'the starved prisoner who rises as a skeleton says one line of both moments')
    turn = body(read('source/game/Player.cpp'), 'bool Player::takeKeeperLineTurn(')
    check('KeeperLines::getRepeatPauseSeconds(family)' in turn, 'the server pause is the repeat pause of the family')

    manager = read('source/sound/SoundEffectsManager.cpp')
    play = body(manager, 'void SoundEffectsManager::playRelativeSound(')
    check('KeeperLines::isKeeperLine(chosenFamily)' in play
          and 'mKeeperLineGate.accept(chosenFamily, queuedFamilies)' in play,
          'playRelativeSound queues keeper lines through the gate')
    check(play.index('KeeperLines::isKeeperLine(chosenFamily)') < play.index('mRelativeSoundQueue.push_back'),
          'interface sounds play at once, before the keeper line queue')
    check('KeeperLines::splitMoments(familyOrMoments)' in play and 'KeeperLines::chooseLine(lineCounts,' in play
          and 'mKeeperLineGate.isOpen(family, queuedFamilies)' in play,
          'playRelativeSound chooses one line among the lines of the moments of one situation that the gate takes')
    check('Config::KEEPERVOICE' not in play and 'ConfigManager::DEFAULT_KEEPER_VOICE' in play,
          'the voice is always the default voice')
    listener = body(manager, 'void SoundEffectsManager::updateListener(')
    check('mKeeperLineGate.advance(' in listener and 'mRelativeSoundQueue[0].second->play();' in listener,
          'the next keeper line starts only when the line before it ended')

    script = body(read('source/gamemap/LevelScriptRunner.cpp'), 'void runAction(')
    objective = script[script.index('case LevelScriptActionType::objectiveState:'):]
    objective = objective[:objective.index('break;')]
    check('SoundRelativeKeeperStatements::GoalMet' in objective and 'SoundRelativeKeeperStatements::GoalFailed'
          in objective, 'scripted objectives speak GoalMet and GoalFailed')
    raid = read('source/game/RaidManager.cpp')
    check('const double KeeperLines::RAID_WARNING_SECONDS = 10.0;' in read('source/sound/KeeperLines.cpp'),
          'the raid warns ten seconds before the gate opens')
    schedule = body(raid, 'void RaidManager::advanceSchedule(')
    check('RaidRules::warningDue(mSchedule, seconds, KeeperLines::RAID_WARNING_SECONDS)' in schedule
          and 'SoundRelativeKeeperStatements::RaidGateOpensSoon' in schedule, 'the warning plays the gate line')
    check('mOpenByKeeper' in body(read('source/game/RaidRules.cpp'), 'bool warningDue('),
          'no warning without a countdown (Easy and Medium)')

    # The interface sounds of the voices Default and Old moved to the content package core-sounds, so the game data
    # holds no recording below sounds/Relative any more (the folder itself is gone)
    relative = ROOT / 'sounds/Relative'
    check(not any(path.name == 'Keeper' for path in relative.rglob('*') if path.is_dir()),
          'the game data holds no keeper recordings')
    check(not any(path.is_file() for path in relative.rglob('*')),
          'the game data holds no recording below sounds/Relative (the interface sounds are in core-sounds)')

    for path in ('gui/WindowSettings.layout', 'source/modes/SettingsWindow.cpp', 'source/utils/ConfigManager.cpp',
                 'source/utils/ConfigManager.h', 'global_config/config.cfg'):
        check('KeeperVoice' not in read(path) and 'KEEPERVOICE' not in read(path), path + ' has no keeper voice')
    phase('static', started)


def check_content():
    """The recordings of the language packages, their CREDITS rows and the overview table."""
    started = time.monotonic()
    found = content_packages.packages(ROOT)
    if any(game_languages.package_name(language) not in found for language in KEEPER_LANGUAGES):
        content_packages.unchecked('check_keeper_lines', ['keeper recordings, CREDITS rows and overview table'])
        return
    expected_files = set()
    for language in game_languages.codes():
        check(language in KEEPER_LANGUAGES, '%s has keeper recordings (KEEPER_LANGUAGES)' % language)
    for language, original in SHARED_RECORDINGS:
        shared = Path(found[game_languages.package_name(language)])
        source = Path(found[game_languages.package_name(original)])
        names = ['%s/%s/%s_%d.ogg' % (KEEPER_FOLDER, family, moment, index)
                 for moment, family, count in MOMENTS for index in range(1, count + 1)]
        same = all((shared / name).is_file() and (source / name).is_file()
                   and (shared / name).read_bytes() == (source / name).read_bytes() for name in names)
        check(same, '%s holds the same keeper recordings as %s' % (game_languages.package_name(language),
                                                                    game_languages.package_name(original)))
    for language in KEEPER_LANGUAGES:
        package = Path(found[game_languages.package_name(language)])
        # The recordings of the campaign texts (sound/CampaignVoice.h) are their own families below the campaign
        # folders and not lines of the keeper moments
        recordings = sorted(name for name in (path.relative_to(package).as_posix()
                                              for path in (package / 'sounds').rglob('*.ogg'))
                            if not name.startswith(CAMPAIGN_FOLDERS))
        wanted = sorted('%s/%s/%s_%d.ogg' % (KEEPER_FOLDER, family, moment, index)
                        for moment, family, count in MOMENTS for index in range(1, count + 1))
        check(recordings == wanted, '%s: %d recordings, expected the %d files of MOMENTS'
              % (game_languages.package_name(language), len(recordings), len(wanted)))
        expected_files.update(Path(name).name for name in wanted)

    credits_path = Path(campaign_packages.content_folder(ROOT)).parent / 'CREDITS'
    credits = credits_path.read_text(encoding='utf-8') if credits_path.is_file() else ''
    check(credits != '', 'the CREDITS of the content repository is found')
    for language in KEEPER_LANGUAGES:
        section = credits[credits.find('packages/%s/ (' % game_languages.package_name(language)):]
        for moment, family, _ in MOMENTS:
            row = re.search(r'^%s/%s/%s_\*\.ogg\s+(.*)$' % (re.escape(KEEPER_FOLDER), family, moment), section, re.M)
            check(row is not None and 'AI-generated with ElevenLabs' in row.group(1)
                  and 'All rights reserved' in row.group(1),
                  'CREDITS: the row of %s (%s) is marked AI-generated with ElevenLabs, all rights reserved'
                  % (moment, language))

    table_path = Path(found['lang-en']) / KEEPER_FOLDER / TABLE_NAME
    check(table_path.is_file(), 'the overview table lies next to the English keeper files')
    if table_path.is_file():
        # Columns: file, German, English, state, then text and state of every language of TABLE_LANGUAGES
        columns = 4 + 2 * len(TABLE_LANGUAGES)
        rows = [[cell.strip() for cell in line.strip()[1:-1].split('|')]
                for line in table_path.read_text(encoding='utf-8').splitlines()
                if re.match(r'^\| K\d\d_\d\.ogg \|', line)]
        check(all(len(row) == columns for row in rows),
              'every row of the overview table has %d columns (German, English and %d further languages)'
              % (columns, len(TABLE_LANGUAGES)))
        rows = [row for row in rows if len(row) == columns]
        names = [row[0] for row in rows]
        check(sorted(names) == sorted(expected_files) and len(names) == len(set(names)),
              'the overview table names every keeper file exactly once (%d rows)' % len(names))
        check(all(row[index] == 'approved' for row in rows for index in range(3, columns, 2)),
              'every line of the overview table is approved in every language')
        check(all(row[index] for row in rows for index in [1, 2] + list(range(4, columns, 2))),
              'every row has the text of every language')
    phase('content', started)


check_probe()
check_static()
check_content()
for error in errors:
    print('FAIL: ' + error)
phase('total', START)
if errors:
    sys.exit(1)
print('OK: %d moments, %d lines per language, %d test cases, %d keeper line sites, %d combined sites' % (
    EXPECTED_MOMENTS, EXPECTED_LINES_PER_LANGUAGE, EXPECTED_CASES, EXPECTED_KEEPER_LINE_SITES,
    EXPECTED_COMBINED_SITES))
