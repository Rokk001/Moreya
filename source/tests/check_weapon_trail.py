"""Weapon trail: a strong melee blow leaves a short bright streak along the blade tip that fades at once.

Pure source wiring check (no compiler, no game): client side and cosmetic only, started from the hit result the
server reported (never guessed), only in the option 'full', limited by a budget, values in
config/creatureReactions.cfg, removed with the creature.
The config and the material script lie in the content packages (scripts/content_packages.py); without the content
the code part is checked and the content part is named as not checked."""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'scripts'))
import content_packages  # noqa: E402


def read(path):
    """The text of a file below the repository root."""
    return (root / path).read_text(encoding='utf-8')


def content(path):
    """The text of a game data file of the public tree or of a content package, or None without the content."""
    found = content_packages.data_file(root, path)
    return None if found is None else found.read_text(encoding='utf-8')


def function_body(source, signature):
    start = source.index(signature)
    end = source.index('\n}\n', start)
    return source[start:end]


trail = read('source/render/WeaponTrail.cpp')
trail_h = read('source/render/WeaponTrail.h')
combat = read('source/render/CreatureCombatReactions.cpp')
render = read('source/render/RenderManager.cpp')
config_h = read('source/render/CreatureReactionConfig.h')
config_cpp = read('source/render/CreatureReactionConfig.cpp')
cfg = content('config/creatureReactions.cfg')
if cfg is None:
    content_packages.unchecked('check_weapon_trail', ['config/creatureReactions.cfg'])
checker = read('tools/check_creature_reactions.py')

# New files in the build, no new asset (the existing alpha-weighted additive glow material is used)
assert '${SRC}/render/WeaponTrail.cpp' in read('CMakeLists.txt')
for name in ('noteStrongBlow', 'update', 'removeCreature', 'stopAll'):
    assert re.search(r'\b' + name + r'\(', trail_h), name + ' not declared'
material = trail[trail.index('TRAIL_MATERIAL = "') + len('TRAIL_MATERIAL = "'):]
material = material[:material.index('"')]
glow = content('materials/scripts/CreatureReactions.material')
if glow is None:
    content_packages.unchecked('check_weapon_trail', ['materials/scripts/CreatureReactions.material'])
else:
    assert re.search(r'^material ' + material + r'\s*$', glow, re.M), material
    glow = glow[glow.index('material ' + material):]
    glow = glow[:glow.index('\n}\n')]
    assert 'scene_blend src_alpha one' in glow and 'depth_write off' in glow and 'diffuse vertexcolour' in glow

# Config: documented, set, read with a default and limits, accepted by the format check
keys = {'WeaponTrail': 'mWeaponTrail(DEFAULT_WEAPON_TRAIL)', 'WeaponTrailLife': 'mWeaponTrailLife(DEFAULT_WEAPON_TRAIL_LIFE)',
        'WeaponTrailWidth': 'mWeaponTrailWidth(DEFAULT_WEAPON_TRAIL_WIDTH)', 'WeaponTrailLength': 'mWeaponTrailLength(DEFAULT_WEAPON_TRAIL_LENGTH)',
        'WeaponTrailColour': 'mWeaponTrailRed(DEFAULT_WEAPON_TRAIL_RED)', 'WeaponTrailBrightness': 'mWeaponTrailBrightness(DEFAULT_WEAPON_TRAIL_BRIGHTNESS)',
        'WeaponTrailMinShare': 'mWeaponTrailMinShare(DEFAULT_WEAPON_TRAIL_MIN_SHARE)', 'WeaponTrailMax': 'mWeaponTrailMax(DEFAULT_WEAPON_TRAIL_MAX)'}
# The named defaults keep the numbers the defaults had before they got names
for constant, value in (('DEFAULT_WEAPON_TRAIL', 'true'), ('DEFAULT_WEAPON_TRAIL_LIFE', '0.25'), ('DEFAULT_WEAPON_TRAIL_WIDTH', '0.12'),
                        ('DEFAULT_WEAPON_TRAIL_LENGTH', '2.0'), ('DEFAULT_WEAPON_TRAIL_RED', '1.0'),
                        ('DEFAULT_WEAPON_TRAIL_BRIGHTNESS', '0.9'), ('DEFAULT_WEAPON_TRAIL_MIN_SHARE', '0.0'),
                        ('DEFAULT_WEAPON_TRAIL_MAX', '4')):
    assert re.search(constant + r' = ' + re.escape(value) + ';', config_cpp), constant
for key, default in keys.items():
    assert cfg is None or re.search(r'^#   ' + key + r'\s', cfg, re.M), key + ' not documented'
    assert cfg is None or re.search(r'^    ' + key + r'\s+[\d.]', cfg, re.M), key + ' not set'
    assert '"' + key + '"' in config_cpp, key + ' not read'
    assert '"' + key + '"' in checker, key + ' not allowed by the format check'
    assert default in config_cpp, key + ' has no default'
for limit in ('std::max(0.05, std::min(2.0, mWeaponTrailLife))', 'std::max(0.01, std::min(1.0, mWeaponTrailWidth))',
              'std::max(0.1, std::min(10.0, mWeaponTrailLength))', 'std::min<uint32_t>(16, mWeaponTrailMax)'):
    assert limit in config_h, limit
assert cfg is None or 'HitStrongShare' in cfg, 'the strong threshold stays HitStrongShare'
assert 'getHitStrongShare' not in trail, 'the trail does not change the strong threshold'

# The streak is only started from a strong melee hit that the server reported
note = function_body(trail, 'void noteStrongBlow(')
assert 'CreatureWeaponVisuals::getLastHit(attacker->getName(), info)' in note
assert 'return;' in note[note.index('getLastHit'):note.index('getLastHit') + 120], 'no server event: no streak'
assert '!info.mStrong || info.mMissile' in note
assert 'getWeaponTrailMinShare()' in note and 'info.mHealthPermille' in note
hook = function_body(combat, 'void CreatureCombatReactions::noteHitEvent(')
assert 'strong ? 1 : 0' in hook and 'missile ? nullptr : attacker' in hook
# The queued confirmed hit starts its streak at actual contact, including killing blows.
contact = function_body(combat, 'void CreatureCombatReactions::processHits(')
assert '!attacker->hasReachedAnimationContact(HIT_SHARE_OF_CLIP)' in contact
assert '(hit.mLevel > 0) && !hit.mAttacker.empty()' in contact
assert 'WeaponTrail::noteStrongBlow(reactions, attacker, 0.0);' in contact
assert contact.index('WeaponTrail::noteStrongBlow(') < contact.index('!target->isAlive()')
assert 'WeaponTrail::noteStrongBlow(' not in combat.replace(contact, ''), 'only a queued hit starts a streak'
# Nothing starts from a guess: no flinch chance, no meleeResult, no health step
assert 'FLINCH_CHANCE' not in trail and 'meleeResult' not in trail and 'noteHealth' not in trail

# Only in the option 'full' (isActive = full and config loaded), the config switch and the budget
assert 'CreatureWeaponVisuals::isActive(reactions)' in note and 'config.getWeaponTrail()' in note
upd = function_body(trail, 'void update(')
assert '!config.getWeaponTrail() || !CreatureWeaponVisuals::isActive(reactions)' in upd and 'stopAll();' in upd
assert 'sTrails.size() >= config.getWeaponTrailMax()' in note, 'budget'
assert 'reactions.isCreatureNearCamera(attacker)' in note, 'only creatures on the screen and near the camera'
assert 'isVisible()' in trail, 'only a shown weapon'
assert 'for(std::vector<Trail>::iterator it = sTrails.begin(); it != sTrails.end(); ++it)' in note and \
    'it->mCreature == attacker->getName()' in note, 'one streak per creature'

# The weapon: no shield, bow or staff; the tip is derived from the bounding box of the weapon model
find = function_body(trail, 'std::string findStrikingWeapon(')
for word in ('shield', 'bow', 'staff', 'bomb', 'getWeaponR()', 'getWeaponL()'):
    assert word in find, word
# The configured weapon type decides, never the mesh name (plan DROP-ITEMS-ROSTER 11.7)
assert 'getWeaponType()' in find and 'getMeshName()' not in find
# With two attack weapons the streak follows the striking hand: the left one only after a left-hand blow, else the right
assert 'RenderManager::getSingleton().isLastBlowLeftHanded(attacker)' in find
assert find.index('{"R", "L"}') < find.index('if(leftBlow)') < find.index('std::swap(weapons[0], weapons[1]);')
assert 'std::swap(hands[0], hands[1]);' in find, 'weapon and hand name swap together'
assert 'const Weapon* weapons[2] = {attacker->getWeaponR(), attacker->getWeaponL()};' in find, 'right is the default'
assert 'bool RenderManager::isLastBlowLeftHanded(' in render and 'it != mCreatureLastBlowLeft.end() && it->second' in render,     'no entry: right hand'
tip = function_body(trail, 'bool getTipPosition(')
assert 'getBoundingBox()' in tip and 'getMaximum()' in tip and 'getMinimum()' in tip and '_getDerivedPosition()' in tip

# Fades at once: the age drives the colour and the end of life removes the points; the chain is destroyed
assert 'point.mAge / life' in trail and 'trail.mPoints.front().mAge >= life' in trail
assert 'getWeaponTrailLife()' in trail and 'getWeaponTrailWidth()' in trail and 'getWeaponTrailLength()' in trail
assert 'getWeaponTrailRed()' in trail and 'getWeaponTrailBrightness()' in trail
assert 'destroyBillboardChain(trail.mChainName)' in trail and 'destroySceneNode(trail.mNodeName)' in trail

# Cleanup: with the creature, when the reactions stop, when the option is not full
assert 'WeaponTrail::removeCreature((creature != nullptr) ? creature->getName() : std::string());' in \
    function_body(render, 'void RenderManager::clearCreatureCombatEffects(')
assert 'WeaponTrail::stopAll();' in function_body(combat, 'void CreatureCombatReactions::stopAll(')
assert 'WeaponTrail::update(reactions, timeSinceLastFrame);' in function_body(combat, 'void CreatureCombatReactions::update(')
assert render.index('void RenderManager::rrDestroyCreature(') < render.index('clearCreatureCombatEffects(curCreature);')

# Client side only: no server, timing, damage, network or save
for text in (trail, trail_h):
    for forbidden in ('ServerNotification', 'ClientNotification', 'ODPacket', 'fireCreatureRefreshIfNeeded',
                      'mActivity', 'setAnimationState', 'getIsOnServerMap', 'takeDamage', 'ODPacket'):
        assert forbidden not in text, forbidden
assert not re.search(r'\bauto\b', trail), 'explicit types only'

print('check_weapon_trail: OK')
