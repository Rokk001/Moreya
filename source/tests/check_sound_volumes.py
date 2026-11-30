"""Volume sliders of the audio settings: five sliders, every sound in exactly one group, settings change no sound.

Probe part: runs source/tests/test_SoundVolumes.cpp without Boost.Test (a tiny stand-in for the macros it uses, like
check_keeper_lines.py), compiled with sound/SoundVolumes.cpp and sound/KeeperLines.cpp; no game build and no sound
library is needed. The test cases check the group rule (every spatial family below "Rooms/" - every room, the dungeon
heart, the room loops and the torches - is a room sound, every other spatial family an effect; the keeper lines
"Keeper/..." go by the keeper voice, the interface sounds by the effects), the limits of a slider value and that the
groups keep their own volumes.

Static part, always:
  * the Audio tab has the five sliders overall, music, keeper voice, room sounds and effects (0 to 100) with their
    texts, the settings window applies and saves each of them under its own config key, the overall slider sets the
    volume of the listener and the four others their group (no slider sets all audio except the overall one);
  * the sound manager gives every spatial sound and loop the factor of its spatial group, every relative sound the
    factor of its relative group, and the music player multiplies its fade volume by the music factor;
  * the setting of the room ambience changes no sound: the effects of the kind sound and the sound of a visual effect
    run in every mode, the update and the trap notifications are not stopped by the mode off, the wall torches keep
    their crackling with the mode off;
  * the setting of the creature reactions changes no sound: the worker sounds, the sounds of the hit results (hit,
    dodge, miss, parry, shield block, critical hit) and the sounds of the reaction events (Sound in the config) do not
    depend on the mode; the workers and the events are followed with the setting off, where trigger plays the sound
    of the event and shows nothing; with the setting reduced or off the combat reactions still follow the drawing and
    sheathing of the weapons (blows, alarms, hurts and the tick of tickSounds) and play the WeaponDraw and
    WeaponSheathe sounds at that moment without any visual reaction;
  * Game/BuildRoom and Game/BuildTrap play once per build action: no tile fires them, EXPECTED_BUILD_SOUND_SITES calls
    of GameMap::fireBuildSound (setting up a room, the tiles of a room that change hands, repairing a room, setting up
    a trap).
With the content present:
  * the joined settings layout holds the five sliders and their texts, the texts of the four new sliders and of the
    music slider are in German and English, with the labels Gesamt, Musik, Keeper-Stimme, Raumgeräusche, Effekte;
  * the dungeon heart has its sounds below "Rooms/Heart" (a room sound) and no room package has a spatial family
    outside "Rooms/".

Fixed expected values, counted once for this branch: EXPECTED_CASES test cases with 0 failures, the five sliders of
SLIDERS, EXPECTED_BUILD_SOUND_SITES calls of fireBuildSound.

Usage (from the repository root): python source/tests/check_sound_volumes.py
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

START = time.monotonic()
EXPECTED_CASES = 5
EXPECTED_BUILD_SOUND_SITES = 4
#: The sliders of the Audio tab: (slider, text, config key constant, language key, German label, English label)
SLIDERS = (
    ('MasterSlider', 'MasterText', 'MASTER_VOLUME', 'mode.settings.volume_overall', 'Gesamt', 'Overall'),
    ('MusicSlider', 'MusicText', 'MUSIC_VOLUME', 'mode.settings.music', 'Musik', 'Music'),
    ('KeeperLinesSlider', 'KeeperLinesText', 'KEEPER_LINES_VOLUME', 'mode.settings.volume_keeper', 'Keeper-Stimme',
     'Keeper voice'),
    ('RoomSoundsSlider', 'RoomSoundsText', 'ROOM_SOUNDS_VOLUME', 'mode.settings.volume_rooms', 'Raumgeräusche',
     'Room sounds'),
    ('EffectsSlider', 'EffectsText', 'EFFECTS_VOLUME', 'mode.settings.volume_effects', 'Effekte', 'Effects'),
)
LAYOUT = 'gui/WindowSettings.layout'
LAYOUT_KEY = 'layout.window_settings.settings_window.main_tab_control.audio.audio_sp.'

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


def run_test_cases():
    """Compiles and runs the test cases; returns their exit code and output."""
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        (tmp / 'BoostTestTargetConfig.h').write_text(boost_shim)
        (tmp / 'main.cpp').write_text(main_source)
        sources = [ROOT / 'source/sound/SoundVolumes.cpp', ROOT / 'source/sound/KeeperLines.cpp',
                   ROOT / 'source/tests/test_SoundVolumes.cpp', tmp / 'main.cpp']
        exe = tmp / 'sound_volumes_check.exe'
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


def check_probe():
    """The test cases of test_SoundVolumes.cpp."""
    started = time.monotonic()
    code, output = run_test_cases()
    print(output.strip())
    check(code == 0 and ('%d cases, 0 failures' % EXPECTED_CASES) in output,
          'test cases: expected %d cases with 0 failures' % EXPECTED_CASES)
    phase('probe', started)


def check_settings():
    """The five sliders: layout, settings window and config keys."""
    layout = read(LAYOUT)
    for slider, text, _, _, _, _ in SLIDERS[:1] + SLIDERS[2:]:
        check(re.search(r'<Window type="OD/SettingsSlider" name="%s" >' % slider, layout) is not None,
              '%s has the slider %s' % (LAYOUT, slider))
        check(re.search(r'<Window type="OD/StaticText" name="%s" >' % text, layout) is not None,
              '%s has the text %s' % (LAYOUT, text))
    check(layout.count('<Property name="MaximumValue" value="100" />') >= 4,
          'the four sliders of the public layout reach 100')

    window = read('source/modes/SettingsWindow.cpp')
    sliders = re.search(r'VOLUME_SLIDERS\[NB_VOLUME_SLIDERS\] = \{([^}]*)\}', window)
    texts = re.search(r'VOLUME_TEXTS\[NB_VOLUME_SLIDERS\] = \{([^}]*)\}', window)
    keys = re.search(r'VOLUME_TEXT_KEYS\[NB_VOLUME_SLIDERS\] = \{([^}]*)\}', window)
    check(sliders is not None and re.findall(r'"(\w+)"', sliders.group(1)) == [s[0] for s in SLIDERS],
          'SettingsWindow.cpp names the five sliders in order')
    check(texts is not None and re.findall(r'"(\w+)"', texts.group(1)) == [s[1] for s in SLIDERS],
          'SettingsWindow.cpp names the five slider texts in order')
    check(keys is not None and re.findall(r'"([\w.]+)"', keys.group(1)) == [s[3] for s in SLIDERS],
          'SettingsWindow.cpp names the five language keys in order')
    check('static const uint32_t NB_VOLUME_SLIDERS = 5;' in window, 'the Audio tab has five volume sliders')
    config_key = body(window, 'static const std::string& getVolumeConfigKey(')
    for index, (_, _, constant, _, _, _) in enumerate(SLIDERS):
        if index == 0:
            check('return Config::%s;' % constant in config_key.split('default:')[1], 'slider 0 saves %s' % constant)
        else:
            check(re.search(r'case %d:\s*return Config::%s;' % (index, constant), config_key) is not None,
                  'slider %d saves %s' % (index, constant))
    group = body(window, 'static SoundVolumes::Group getVolumeGroup(')
    for index, name in ((1, 'music'), (2, 'keeperLines'), (3, 'roomSounds')):
        check(re.search(r'case %d:\s*return SoundVolumes::Group::%s;' % (index, name), group) is not None,
              'slider %d sets the group %s' % (index, name))
    check('return SoundVolumes::Group::effects;' in group.split('default:')[1], 'slider 4 sets the group effects')
    value = body(window, 'void SettingsWindow::setVolumeValue(')
    check('sf::Listener::setGlobalVolume(volume);' in value and value.count('setGlobalVolume') == 1
          and 'if(index == MASTER_VOLUME_SLIDER)' in value, 'only the overall slider sets the listener volume')
    check('SoundVolumes::setPercent(getVolumeGroup(index), volume);' in value
          and 'SoundEffectsManager::getSingleton().applyVolumes();' in value
          and 'MusicPlayer::getSingleton().applyVolume();' in value,
          'the group sliders set their group and the playing sounds and music follow at once')
    check(window.count('setGlobalVolume') == 1, 'no other place of the settings window sets all audio')
    save = body(window, 'bool SettingsWindow::saveConfig(')
    check('config.setAudioValue(getVolumeConfigKey(i), Helper::toString(volumeSlider->getCurrentValue()));' in save,
          'every slider is saved under its own config key')
    init = body(window, 'void SettingsWindow::initConfig(')
    check('volumeStrs[MASTER_VOLUME_SLIDER] = volumeStrs[1];' in init,
          'a config from before the volume groups takes its "Music Volume" as the overall volume')
    config = read('source/utils/ConfigManager.h')
    for _, _, constant, _, _, _ in SLIDERS:
        check(re.search(r'const std::string %s = "[\w ]+";' % constant, config) is not None,
              'ConfigManager.h declares %s' % constant)


def check_sound_code():
    """The groups in the sound manager and the music player."""
    manager = read('source/sound/SoundEffectsManager.cpp')
    spatial = body(manager, 'void SoundEffectsManager::playSpatialSound(')
    check('SoundVolumes::getSpatialGroup(family)' in spatial, 'spatial sounds go by their spatial group')
    loop = body(manager, 'uint32_t SoundEffectsManager::startSpatialLoop(')
    check('SoundVolumes::getSpatialGroup(family)' in loop and 'mSpatialLoopGroups[handle] = group;' in loop,
          'loops go by their spatial group')
    relative = body(manager, 'void SoundEffectsManager::playRelativeSound(')
    check('SoundVolumes::getRelativeGroup(chosenFamily)' in relative, 'relative sounds go by their relative group')
    listener = body(manager, 'void SoundEffectsManager::updateListener(')
    check('SoundVolumes::Group::keeperLines' in listener, 'a queued keeper line starts with the keeper voice volume')
    apply_body = body(manager, 'void SoundEffectsManager::applyVolumes(')
    check('&SoundVolumes::getSpatialGroup' in apply_body and '&SoundVolumes::getRelativeGroup' in apply_body,
          'applyVolumes covers the spatial and the relative sounds')
    groups = read('source/sound/SoundVolumes.cpp')
    check('ROOM_SOUNDS_PREFIX' in body(groups, 'SoundVolumes::Group SoundVolumes::getSpatialGroup(')
          and 'const std::string ROOM_SOUNDS_PREFIX = "Rooms/";' in read('source/sound/SoundVolumes.h'),
          'the room sounds are the families below "Rooms/"')
    music = read('source/sound/MusicPlayer.cpp')
    check('SoundVolumes::getFactor(SoundVolumes::Group::music)' in body(music, 'void ODMusic::setFadeVolume(')
          and 'mMusic.getVolume()' not in music, 'the music takes its fade volume times the music slider')
    check('${SRC}/sound/SoundVolumes.cpp' in read('CMakeLists.txt'), 'the game builds SoundVolumes.cpp')
    check('test_SoundVolumes.cpp' in read('source/tests/CMakeLists.txt'), 'the Boost test of the groups is registered')


def check_settings_change_no_sound():
    """Room ambience and creature reactions change only visual effects."""
    ambience = read('source/render/RoomAmbience.cpp')
    usable = body(ambience, 'bool RoomAmbience::isEffectUsable(')
    check(usable.index('AmbienceKind::sound') < usable.index('Mode::off'), 'a sound effect runs in every mode')
    check('effect.mKind != AmbienceKind::sound' in body(ambience, 'double RoomAmbience::getDistanceLimit('),
          'a sound is heard at the distance of the mode full')
    update = body(ambience, 'void RoomAmbience::update(')
    check('return;' not in update and 'updatePendingSounds();' in update and 'scan();' in update,
          'the update runs the sounds also with the mode off')
    check('WallTorchView::Mode::off' in update, 'the torches are told the mode off (they keep their crackling)')
    trigger = body(ambience, 'uint32_t RoomAmbience::triggerEvent(')
    check('mMode == Mode::off) ||' not in trigger and '(mMode == Mode::full) && (SoundEffectsManager' not in trigger,
          'the sounds of an event do not wait for a mode')
    check('hasEffectSound' in trigger and 'playSpatialSound(effect.mSound,' in trigger,
          'the sound of a visual effect plays also when the mode leaves out the effect')
    trap = body(ambience, 'void RoomAmbience::notifyTrapEffect(')
    check(not re.search(r'if\(mMode == Mode::off\)\s*return;', trap), 'trap and door events sound with the mode off')
    torch = read('source/render/WallTorchView.cpp')
    torch_update = body(torch, 'void WallTorchView::update(')
    check('Mode::off' not in torch_update, 'the wall torches are not stopped by the mode off')
    check('audible' in body(torch, 'void WallTorchView::refresh('), 'the crackling goes to the torches in view')

    workers = read('source/render/WorkerReactions.cpp')
    check('Mode::full)' not in body(workers, 'bool WorkerReactions::show(')
          and 'playEventSound(reactions, creature, eventName);' in body(workers, 'bool WorkerReactions::show('),
          'the worker sounds do not depend on the setting of the creature reactions')
    check('Mode' not in body(workers, 'bool WorkerReactions::isActive('), 'the workers are followed in every mode')
    check(not re.search(r'Mode::full\)\)\s*WorkerExtras::playSound', workers), 'no worker sound waits for the mode full')
    reactions = read('source/render/CreatureReactions.cpp')
    for signature in ('void CreatureReactions::noteAnimation(', 'void CreatureReactions::noteParticleEffect(',
                      'void CreatureReactions::noteCosmeticEvent(', 'void CreatureReactions::noteHandPicked(',
                      'void CreatureReactions::noteSlapped('):
        function = body(reactions, signature)
        check('(mMode == Mode::off) || !mConfigLoaded' not in function and 'WorkerReactions::' in function,
              '%s follows the workers also with the setting off' % signature)
    cosmetic = body(reactions, 'void CreatureReactions::noteCosmeticEvent(')
    check('CreatureWeaponVisuals::noteCosmeticEvent(*this, event)' in cosmetic and 'Mode::off' not in cosmetic,
          'hit results reach the hit sounds when off')
    weapons = read('source/render/CreatureWeaponVisuals.cpp')
    inactive = body(weapons, 'bool CreatureWeaponVisuals::noteCosmeticEvent(')
    check('playCriticalSound(' in inactive and 'playHitSound(' in inactive and 'rememberShotKind(event);' in inactive,
          'the hit and critical hit sounds play in every mode of the creature reactions')
    trigger = body(reactions, 'bool CreatureReactions::trigger(')
    check('Mode::off) ||' not in trigger and 'playEventSound(creature, *event, forced);' in trigger
          and trigger.index('playEventSound(creature, *event, forced);') < trigger.index('if(mMode == Mode::off)'),
          'the sound of a reaction event plays before the setting off stops the visual reaction')
    check(len(re.findall(r'\(mMode == Mode::off\) \|\|', reactions)) == 0
          and 'mMode != Mode::off' not in reactions,
          'no event of the creature reactions is left out with the setting off (trigger plays its sound)')

    # Drawing and sheathing the weapons: the sounds are heard in every mode, only the models wait for the mode full
    combat = read('source/render/CreatureCombatReactions.cpp')
    update = body(combat, 'void CreatureCombatReactions::update(')
    inactive_update = update[:update.index('return;')]
    check('if(!isActive(reactions))' in inactive_update and 'tickSounds(reactions);' in inactive_update,
          'the drawing and sheathing sounds are followed with the creature reactions reduced or off')
    for signature, name in (('void CreatureCombatReactions::noteAttack(', 'attacker'),
                            ('void CreatureCombatReactions::noteAlarm(', 'creature')):
        check(re.search(r'if\(!isActive\(reactions\)\)\s*\{[^{}]*noteFightSound\(reactions, %s, true\);[^{}]*return;'
                        % name, body(combat, signature)) is not None,
              '%s draws the weapon with its sound when the creature reactions are reduced or off' % signature)
    health = body(combat, 'void CreatureCombatReactions::noteHealth(')
    check('noteFightSound(reactions, creature, false);' in health and 'scheduleHit(' in health
          and health.index('noteFightSound(reactions, creature, false);') < health.index('scheduleHit('),
          'a hurt creature is remembered for the weapon sounds when the creature reactions are reduced or off')
    ticks = body(combat, 'void CreatureCombatReactions::tickSounds(')
    check(ticks.count('playWeaponSound(reactions, creature, "WeaponDraw", true);') == 1
          and ticks.count('playWeaponSound(reactions, creature, "WeaponSheathe", false);') == 1,
          'tickSounds plays the WeaponDraw and WeaponSheathe sounds at the moment of drawing and sheathing')
    weapon_sound = body(combat, 'void CreatureCombatReactions::playWeaponSound(')
    check('reactions.playEventSound(creature, *event, forced);' in weapon_sound,
          'playWeaponSound plays the sound of the reaction event')
    for function in (ticks, weapon_sound, body(combat, 'void CreatureCombatReactions::noteFightSound(')):
        check(not any(part in function for part in ('Mode::', 'isActive(', 'setSheathed(', 'applyVisibility(',
                                                    'setWeaponsVisible(', 'trigger(', 'show(')),
              'the weapon sounds of the reduced and off modes wait for no mode and show nothing: %s'
              % function.split('(')[0])


def check_build_sounds():
    """Game/BuildRoom and Game/BuildTrap once per build action."""
    tile = read('source/entities/Tile.cpp')
    covering = body(tile, 'void Tile::setCoveringBuilding(')
    check('fireTileSound' not in covering, 'a tile that gets a room or trap plays no build sound')
    sites = 0
    for path in (ROOT / 'source').rglob('*.cpp'):
        if 'tests' in path.parts:
            continue
        text = path.read_text(encoding='utf-8', errors='replace')
        sites += len(re.findall(r'\bfireBuildSound\(', text.replace('void GameMap::fireBuildSound(', '')))
    check(sites == EXPECTED_BUILD_SOUND_SITES,
          'fireBuildSound: %d call sites, expected %d' % (sites, EXPECTED_BUILD_SOUND_SITES))
    check('fireBuildSound(tiles, ROOM_BUILD_SOUND);' in body(read('source/rooms/Room.cpp'), 'void Room::setupRoom(')
          and 'fireBuildSound(tiles, TRAP_BUILD_SOUND);' in body(read('source/traps/Trap.cpp'), 'void Trap::setupTrap('),
          'building a room or a trap plays the build sound once')
    fire = body(read('source/gamemap/GameMap.cpp'), 'void GameMap::fireBuildSound(')
    check('isServerGameMap()' in fire and 'served.count(seat) != 0' in fire,
          'the server sends one build sound per seat for the whole action')


def check_content():
    """The joined layout, the texts in both languages and the folders of the room sounds."""
    found = content_packages.packages(ROOT)
    if 'lang-de' not in found or 'lang-en' not in found or 'core-gui' not in found:
        content_packages.unchecked('check_sound_volumes', ['joined settings layout, slider texts, room sound folders'])
        return
    layout = content_packages.read_text(ROOT, LAYOUT)
    for slider, text, _, _, _, _ in SLIDERS:
        check('<Window type="OD/SettingsSlider" name="%s" >' % slider in layout, 'the joined layout has %s' % slider)
        check('<Window type="OD/StaticText" name="%s" >' % text in layout, 'the joined layout has %s' % text)
    check(layout.count('<Property name="MaximumValue" value="100" />') == 5, 'the five sliders reach 100')
    for language, label_index in (('de', 4), ('en', 5)):
        texts = content_packages.language_texts(ROOT, language)
        for slider in SLIDERS:
            check(texts.get(slider[3]) == slider[label_index] + ': {value}%',
                  '%s: %s is "%s: {value}%%"' % (language, slider[3], slider[label_index]))
            layout_key = LAYOUT_KEY + re.sub(r'(?<!^)(?=[A-Z])', '_', slider[1][:-4]).lower() + '_text.text'
            check(texts.get(layout_key) == slider[label_index] + ':', '%s: %s is "%s:"' % (
                language, layout_key, slider[label_index]))
    heart = [folder for folder in content_packages.data_folders(ROOT, 'sounds/Spatial/Rooms/Heart')]
    check(heart != [], 'the dungeon heart has its sounds below Rooms/Heart (room sounds)')
    for name, folder in sorted(found.items()):
        if not name.startswith('room-'):
            continue
        spatial = Path(folder) / 'sounds' / 'Spatial'
        if spatial.is_dir():
            outside = [path.name for path in spatial.iterdir() if path.is_dir() and path.name != 'Rooms']
            check(outside == [], '%s: every spatial sound lies below Rooms/ (%s)' % (name, ', '.join(outside)))


started = time.monotonic()
check_probe()
static_started = time.monotonic()
check_settings()
check_sound_code()
check_settings_change_no_sound()
check_build_sounds()
phase('static', static_started)
content_started = time.monotonic()
check_content()
phase('content', content_started)
for error in errors:
    print('FAIL: ' + error)
phase('total', START)
if errors:
    sys.exit(1)
print('OK: %d test cases, %d sliders, %d build sound sites' % (EXPECTED_CASES, len(SLIDERS),
                                                                 EXPECTED_BUILD_SOUND_SITES))
