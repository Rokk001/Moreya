"""Own music: the 20 tracks of the content package core-sounds, their pools and where each one plays.

Probe part: compiles a small probe of source/sound/MusicRules.h (header only, no game build, no sound library) and
checks its rules against fixed expected values: the pool of a file name, the pool a level entry plays (an old track
name plays the pool), the music of a running level (boss before raid before battle before calm), which level music
loops one track, the threat of a keeper and the random choice of the next track (never the track that just played).

Static part, always:
  * the code repository holds no music file (music/ is gone) and its CREDITS no row of the three old tracks; the
    resource group Music still lists the folder music/, which the content packages have;
  * MusicPlayer opens every track through ContentPackages::resolveFile, builds the pools with MusicRules::getPoolName
    and has its own random generator (the music changes no random number of the game);
  * the menu track plays at the start-up (ODApplication), in the editor (EditorMode) and in every menu that played it
    before; the campaign end message plays the campaign end jingle; the level starts its music with startLevelMusic;
  * the client passes the fight (playerFighting / playerNoMoreFighting), the threat (appended to timeLimit), the
    victory and defeat jingles (levelStatistics) and the victory jingle of a mastered sandbox realm on to the player;
  * the server appends the threat of every human keeper to timeLimit: heroes at its heart (updateSeatHeartDefense
    with SandboxMode::isHeroSeat) or a raid group in the level (RaidManager::isRaidGroupInLevel);
  * every level of the code repository has the entries "Music calm" and "FightMusic battle", and the editor gives
    a new map the same pools.
With the content present:
  * packages/core-sounds/music/ holds exactly the files of TRACKS, each a stereo 44.1 kHz Ogg Vorbis file;
  * the CREDITS of the content repository has one row per file, marked "AI-generated with ElevenLabs" and "All rights
    reserved", and no row of the old tracks;
  * the config value MainMenuMusic names menu.ogg, and every level of the content packages has the entries
    "Music calm" and "FightMusic battle".

Fixed expected values, counted once for this branch: the 20 files of TRACKS, EXPECTED_PROBE_CHECKS probe checks with
0 failures, EXPECTED_CODE_LEVELS levels in the code repository and EXPECTED_CONTENT_LEVELS in the content packages.

Usage (from the repository root): python source/tests/check_own_music.py
"""
from pathlib import Path
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts'))
import content_packages  # noqa: E402
import campaign_packages  # noqa: E402

START = time.monotonic()
#: The music files of the content package core-sounds (below music/)
TRACKS = ('menu.ogg', 'calm-1.ogg', 'calm-2.ogg', 'calm-3.ogg', 'calm-4.ogg', 'calm-5.ogg', 'calm-6.ogg',
          'battle-1.ogg', 'battle-2.ogg', 'battle-3.ogg', 'battle-4.ogg', 'battle-5.ogg', 'battle-6.ogg',
          'boss-1.ogg', 'boss-2.ogg', 'raid.ogg', 'victory.ogg', 'defeat.ogg', 'campaign-end.ogg', 'credits.ogg')
EXPECTED_TRACKS = 20
OLD_TRACKS = ('MainTheme_pZi.ogg', 'Searching_yd.ogg', 'TheDarkAmulet_MP.ogg')
EXPECTED_PROBE_CHECKS = 46
# 14 level files in the code repository, counted once after the 19 maps of the first game were deleted
EXPECTED_CODE_LEVELS = 14
EXPECTED_CONTENT_LEVELS = 44
MUSIC_PACKAGE = 'core-sounds'

probe_source = r'''
#include "sound/MusicRules.h"
#include <iostream>
#include <set>

static int checks = 0;
static int failures = 0;

//! \brief Counts one check and reports it when it fails.
static void expect(bool condition, const char* text)
{
    ++checks;
    if(!condition)
    {
        ++failures;
        std::cout << "FAIL: " << text << "\n";
    }
}

int main()
{
    using namespace MusicRules;
    expect(getPoolName("calm-3.ogg") == "calm", "calm-3.ogg is in pool calm");
    expect(getPoolName("battle-6.ogg") == "battle", "battle-6.ogg is in pool battle");
    expect(getPoolName("boss-1.ogg") == "boss", "boss-1.ogg is in pool boss");
    expect(getPoolName("battle-12.ogg") == "battle", "a number of two digits");
    expect(getPoolName("menu.ogg") == "menu", "menu.ogg is its own pool");
    expect(getPoolName("campaign-end.ogg") == "campaign-end", "a dash without a number stays");
    expect(getPoolName("credits.ogg") == "credits", "credits.ogg is its own pool");
    expect(getPoolName("x-.ogg") == "x-", "a dash at the end stays");
    expect(getPoolName("-1.ogg") == "-1", "a dash at the start stays");
    expect(getPoolName("noext") == "noext", "a name without extension");
    expect(getPoolName("Searching_yd.ogg") == "Searching_yd", "an old track is its own pool");

    expect(getLevelMusic("Searching_yd.ogg", false, CALM_POOL) == "calm", "an old calm track plays the calm pool");
    expect(getLevelMusic("TheDarkAmulet_MP.ogg", false, BATTLE_POOL) == "battle", "an old battle track plays battle");
    expect(getLevelMusic("", true, BATTLE_POOL) == "battle", "an empty entry plays the pool");
    expect(getLevelMusic("calm", true, CALM_POOL) == "calm", "a pool entry stays");
    expect(getLevelMusic("calm-2.ogg", true, CALM_POOL) == "calm-2.ogg", "a known track entry stays");

    expect(chooseLevelMusic("calm", "battle", false, Threat::none) == "calm", "no fight: calm");
    expect(chooseLevelMusic("calm", "battle", true, Threat::none) == "battle", "fight: battle");
    expect(chooseLevelMusic("calm", "battle", false, Threat::raid) == "raid", "raid without fight");
    expect(chooseLevelMusic("calm", "battle", true, Threat::raid) == "raid", "raid wins over the fight");
    expect(chooseLevelMusic("calm", "battle", false, Threat::boss) == "boss", "heroes at the heart");
    expect(chooseLevelMusic("calm", "battle", true, Threat::boss) == "boss", "boss wins over the fight");

    expect(!isLoopedLevelMusic(Threat::none), "calm and battle go track after track");
    expect(isLoopedLevelMusic(Threat::raid), "the raid track loops");
    expect(isLoopedLevelMusic(Threat::boss), "the boss track loops");

    expect(getThreat(false, false) == Threat::none, "no threat");
    expect(getThreat(false, true) == Threat::raid, "a raid group in the level");
    expect(getThreat(true, false) == Threat::boss, "heroes at the heart");
    expect(getThreat(true, true) == Threat::boss, "heroes at the heart win over the raid");

    expect(toThreat(0) == Threat::none, "0 is none");
    expect(toThreat(1) == Threat::raid, "1 is raid");
    expect(toThreat(2) == Threat::boss, "2 is boss");
    expect(toThreat(7) == Threat::none, "an unknown number is none");
    expect(toThreat(-1) == Threat::none, "a negative number is none");

    expect(pickTrackIndex(0, 0, 3) == 0, "an empty pool gives 0");
    expect(pickTrackIndex(1, 0, 5) == 0, "one track plays again");
    expect(pickTrackIndex(2, 0, 9) == 1, "two tracks after the first: the second");
    expect(pickTrackIndex(2, 1, 4) == 0, "two tracks after the second: the first");
    std::set<std::size_t> afterThird;
    bool neverThird = true;
    for(uint32_t value = 0; value < 60; ++value)
    {
        const std::size_t index = pickTrackIndex(6, 2, value);
        neverThird = neverThird && (index != 2) && (index < 6);
        afterThird.insert(index);
    }
    expect(neverThird, "six tracks: never the one that just played");
    expect(afterThird.size() == 5, "six tracks: every other track can follow");
    std::set<std::size_t> first;
    for(uint32_t value = 0; value < 60; ++value)
        first.insert(pickTrackIndex(6, 6, value));
    expect(first.size() == 6, "the first track of six: any of them");
    expect(pickTrackIndex(6, 6, 13) == 1, "no track to avoid: value modulo count");
    expect(pickTrackIndex(6, 2, 2) == 3, "after the third: the value skips it");
    expect(pickTrackIndex(6, 2, 1) == 1, "after the third: a value below it stays");

    expect(CALM_POOL == "calm" && BATTLE_POOL == "battle" && BOSS_POOL == "boss" && RAID_POOL == "raid",
           "the pool names of the level music");
    expect(VICTORY_JINGLE == "victory" && DEFEAT_JINGLE == "defeat" && CAMPAIGN_END_JINGLE == "campaign-end"
           && CREDITS_TRACK == "credits", "the names of the jingles and the credits track");

    std::cout << checks << " checks, " << failures << " failures\n";
    return failures == 0 ? 0 : 1;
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


def body(source, signature):
    """A complete brace-delimited function starting at its signature."""
    start = source.index(signature)
    depth = 0
    for index in range(source.index('{', start), len(source)):
        depth += (source[index] == '{') - (source[index] == '}')
        if depth == 0:
            return source[start:index + 1]
    return source[start:]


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


def run_probe():
    """Compiles and runs the probe of MusicRules.h; returns its exit code and output."""
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        source = tmp / 'music_rules_probe.cpp'
        source.write_text(probe_source)
        exe = tmp / 'music_rules_probe.exe'
        compiler = shutil.which('g++') or shutil.which('clang++')
        if compiler:
            subprocess.run([compiler, '-std=c++11', '-o', str(exe), '-I' + str(ROOT / 'source'), str(source)],
                           check=True)
        else:
            vcvars = find_vcvars()
            assert shutil.which('cl') is not None or vcvars is not None, 'no C++ compiler found (cl or vcvars64.bat)'
            prefix = '' if shutil.which('cl') else 'call "%s" >nul 2>&1 && ' % vcvars
            flags = '/nologo /EHsc /MD /Fe"%s" /Fo"%s/" /I"%s"' % (exe, tmp.as_posix(), ROOT / 'source')
            subprocess.run(prefix + 'cl ' + flags + ' "%s"' % source, shell=True, check=True,
                           stdout=subprocess.DEVNULL)
        result = subprocess.run([str(exe)], capture_output=True, text=True)
        return result.returncode, result.stdout


def check_probe():
    """The rules of MusicRules.h."""
    started = time.monotonic()
    code, output = run_probe()
    print(output.strip())
    check(code == 0 and ('%d checks, 0 failures' % EXPECTED_PROBE_CHECKS) in output,
          'probe: expected %d checks with 0 failures' % EXPECTED_PROBE_CHECKS)
    phase('probe', started)


def level_music(text):
    """The values of the Music and FightMusic entries of a level text."""
    music = re.findall(r'^Music\t(\S*)\s*$', text, re.M)
    fight = re.findall(r'^FightMusic\t(\S*)\s*$', text, re.M)
    return music, fight


def check_levels(paths, expected, where):
    """Every level has exactly the entries Music calm and FightMusic battle."""
    check(len(paths) == expected, '%s: expected %d level files, found %d' % (where, expected, len(paths)))
    for path in paths:
        text = path.read_text(encoding='utf-8', errors='replace')
        music, fight = level_music(text)
        check(music == ['calm'] and fight == ['battle'],
              '%s: %s has the music entries %s / %s instead of calm / battle' % (where, path.name, music, fight))


def check_code():
    """The code side: no music file, the loading from the packages, every place that plays music."""
    started = time.monotonic()
    music_dir = ROOT / 'music'
    check(not music_dir.exists() or not any(p.is_file() for p in music_dir.rglob('*')),
          'the code repository holds no music file (music/)')
    credits = read('CREDITS')
    for name in OLD_TRACKS:
        check(name not in credits, 'the CREDITS of the code repository has no row of %s' % name)
    resources = read('cmake/config/resources.cfg.in')
    check(re.search(r'^\[Music\]\s*\nFileSystem=music\s*$', resources, re.M) is not None,
          'the resource group Music lists the folder music/ (found in the content packages)')

    rules = read('source/sound/MusicRules.h')
    check('namespace MusicRules' in rules and '#include "' not in rules, 'MusicRules.h is header only without game includes')
    player = read('source/sound/MusicPlayer.cpp')
    constructor = body(player, 'MusicPlayer::MusicPlayer(')
    check('ContentPackages::resolveFile(musicFilesPath + trackName)' in constructor,
          'MusicPlayer opens every track through ContentPackages::resolveFile')
    check('MusicRules::getPoolName(it->first)' in constructor, 'MusicPlayer builds the pools from the file names')
    check('std::mt19937 mRandom;' in read('source/sound/MusicPlayer.h') and 'Random::' not in player,
          'MusicPlayer has its own random generator and does not use the random numbers of the game')
    check('onTrackEnded();' in body(player, 'void MusicPlayer::update('), 'the end of a track is handled in update')
    check('ODMusic::hasEnded() const' in player and 'mMusic.setLooping(looping);' in player,
          'a track that does not loop reports its end')
    for name in ('play', 'stop'):
        check('mLevelActive = false;' in body(player, 'void MusicPlayer::%s(' % name),
              'MusicPlayer::%s ends the music of the level' % name)

    menu = 'getMainMenuMusic()'
    application = read('source/ODApplication.cpp')
    check(re.search(r'MusicPlayer musicPlayer\([^;]*\);\s*\n\s*//[^\n]*\n\s*musicPlayer\.play\(configManager\.'
                    + re.escape(menu) + r'\);', application) is not None,
          'the menu track plays from the start-up screen on')
    editor = read('source/modes/EditorMode.cpp')
    check('MusicPlayer::getSingleton().play(ConfigManager::getSingleton().getMainMenuMusic());' in editor
          and 'MusicPlayer::getSingleton().stop();' not in editor, 'the editor plays the menu track')
    for mode in ('MenuModeMain', 'MenuModeSkirmish', 'MenuModeConfigureSeats', 'MenuModeLoad', 'MenuModeReplay',
                 'MenuModeMultiplayerClient', 'MenuModeMultiplayerServer', 'MenuModeMasterServerJoin',
                 'MenuModeEditorLoad', 'MenuModeEditorNew', 'MenuModeCampaign'):
        check('MusicPlayer::getSingleton().play(ConfigManager::getSingleton().getMainMenuMusic());'
              in read('source/modes/%s.cpp' % mode), '%s plays the menu track' % mode)
    campaign = body(read('source/modes/MenuModeCampaign.cpp'), 'void MenuModeCampaign::activate()')
    check('MusicPlayer::getSingleton().playOnce(MusicRules::CAMPAIGN_END_JINGLE);' in campaign
          and campaign.index('isPlayedLevelCampaignEnd()') < campaign.index('playOnce('),
          'the campaign end message plays the campaign end jingle')
    for source in ('source/modes/EditorMode.cpp', 'source/modes/MenuModeEditorNew.cpp'):
        text = read(source)
        check('setLevelMusicFile(MusicRules::CALM_POOL);' in text and
              'setLevelFightMusicFile(MusicRules::BATTLE_POOL);' in text,
              '%s gives a new map the calm and battle pools' % source)
    game_mode = read('source/modes/GameMode.cpp')
    check('MusicPlayer::getSingleton().startLevelMusic(mGameMap->getLevelMusicFile(),' in game_mode,
          'the game mode starts the music of the level')

    client = read('source/network/ODClient.cpp')
    fighting = client[client.index('case ServerNotificationType::playerFighting:'):]
    fighting = fighting[:fighting.index('case ServerNotificationType::setEntityOpacity:')]
    check('setLevelFighting(true);' in fighting and 'setLevelFighting(false);' in fighting,
          'the client passes the fight on')
    time_limit = client[client.index('case ServerNotificationType::timeLimit:'):]
    time_limit = time_limit[:time_limit.index('break;\n        }')]
    check(time_limit.rfind('endOfPacket()') > time_limit.index('mRaidWaitsForKeeper = (waits != 0);')
          and 'setLevelThreat(MusicRules::toThreat(musicThreat));' in time_limit,
          'the client reads the threat at the end of timeLimit (older packets end before it)')
    statistics = client[client.index('case ServerNotificationType::levelStatistics:'):]
    statistics = statistics[:statistics.index('case ServerNotificationType::campaignVictory:')]
    check('playLevelJingle(MusicRules::VICTORY_JINGLE);' in statistics
          and 'playLevelEndJingle(MusicRules::DEFEAT_JINGLE);' in statistics,
          'the client plays the victory and the defeat jingle at the end of the level')
    sandbox = client[client.index('case ServerNotificationType::sandboxRealmComplete:'):]
    sandbox = sandbox[:sandbox.index('break;')]
    check('playLevelJingle(MusicRules::VICTORY_JINGLE);' in sandbox,
          'a mastered sandbox realm plays the victory jingle')
    accepted = client[client.index('case ServerNotificationType::clientAccepted:'):]
    check('MusicPlayer::getSingleton().resetLevelMusic();' in accepted[:accepted.index('break;')],
          'a new game forgets the music state of the last one')

    game_map = read('source/gamemap/GameMap.cpp')
    send = body(game_map, 'void GameMap::sendTimeLimit(int32_t remainingSeconds)')
    check('mRaid->isRaidGroupInLevel()' in send and 'getHeartAttackedByHeroes()' in send
          and send.index('mPacket << mRaidWaitsToSend;') < send.index('mPacket << musicThreat;')
          and 'setMusicThreatSent(musicThreat);' in send and '!musicThreatChanged' in send,
          'the server appends the threat of every human keeper to timeLimit and sends it when it changes')
    defence = body(game_map, 'void GameMap::updateSeatHeartDefense(Seat* seat)')
    check('SandboxMode::isHeroSeat(creature->getSeat())' in defence
          and defence.count('mHeartAttackedByHeroes') == 2, 'the heart defence notes heroes at the heart')
    raid = read('source/game/RaidManager.cpp')
    check('bool RaidManager::isRaidGroupInLevel() const' in raid and 'isStanding(*name)' in
          body(raid, 'bool RaidManager::isRaidGroupInLevel() const'), 'the raid tells whether a raid group is in the level')

    levels = sorted(p for p in (ROOT / 'levels').rglob('*.level')) + sorted(
        (ROOT / 'source/tests/fixtures').rglob('*.level'))
    levels = [p for p in levels if level_music(p.read_text(encoding='utf-8', errors='replace')) != ([], [])]
    check_levels(levels, EXPECTED_CODE_LEVELS, 'code repository')
    phase('code', started)


def vorbis_format(path):
    """(channels, rate) of the first Vorbis identification header of an Ogg file, or None."""
    data = path.read_bytes()[:4096]
    start = data.find(b'\x01vorbis')
    if not data.startswith(b'OggS') or start < 0 or len(data) < start + 16:
        return None
    channels = data[start + 11]
    rate = struct.unpack('<I', data[start + 12:start + 16])[0]
    return channels, rate


def check_content():
    """The content side: the files, their format, their CREDITS rows, the menu track and the levels."""
    started = time.monotonic()
    roots = dict((Path(r).name, Path(r)) for r in content_packages.package_roots(ROOT))
    package = roots.get(MUSIC_PACKAGE)
    check(package is not None, 'the content package %s is found' % MUSIC_PACKAGE)
    if package is None:
        return
    folder = package / 'music'
    names = sorted(p.name for p in folder.iterdir()) if folder.is_dir() else []
    check(len(TRACKS) == EXPECTED_TRACKS and names == sorted(TRACKS),
          'core-sounds/music holds exactly the %d tracks: %s' % (EXPECTED_TRACKS, names))
    for name in TRACKS:
        path = folder / name
        if path.is_file():
            check(vorbis_format(path) == (2, 44100), '%s is a stereo 44.1 kHz Ogg Vorbis file' % name)

    credits_path = Path(campaign_packages.content_folder(ROOT)).parent / 'CREDITS'
    credits = credits_path.read_text(encoding='utf-8') if credits_path.is_file() else ''
    check(credits != '', 'the CREDITS of the content repository is found')
    for name in TRACKS:
        rows = [line for line in credits.splitlines() if line.startswith('music/%s ' % name)]
        check(len(rows) == 1 and 'AI-generated with ElevenLabs' in rows[0] and 'All rights reserved' in rows[0],
              'the content CREDITS has one own row for music/%s' % name)
    for name in OLD_TRACKS:
        check(name not in credits, 'the content CREDITS has no row of %s' % name)

    config = content_packages.read_text(ROOT, 'config/global.own.cfg')
    check(re.findall(r'^\s*MainMenuMusic\t(\S+)\s*$', config, re.M) == ['menu.ogg'],
          'MainMenuMusic names menu.ogg')
    # Every package of the content repository: the content packages and the wing packages of the campaign
    levels = [p for p in sorted(credits_path.parent.joinpath('packages').rglob('*.level'))
              if level_music(p.read_text(encoding='utf-8', errors='replace')) != ([], [])]
    check_levels(levels, EXPECTED_CONTENT_LEVELS, 'content packages')
    phase('content', started)


def main():
    """Runs the parts of the check and prints the result."""
    check_probe()
    check_code()
    if content_packages.has_content(ROOT):
        check_content()
    else:
        content_packages.unchecked('check_own_music', ['music files, CREDITS rows, MainMenuMusic, content levels'])
    for message in errors:
        print('FAIL: ' + message)
    print('check_own_music: %s (%.1f s)' % ('ok' if not errors else '%d problems' % len(errors),
                                             time.monotonic() - START))
    return 1 if errors else 0


if __name__ == '__main__':
    sys.exit(main())
