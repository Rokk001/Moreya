#!/usr/bin/env python3
"""Pure check (nothing compiled, nothing started): the optional key WalkClipRate of config/creatures.cfg is parsed,
copied, streamed and dumped like LowHealthWalkSpeedFactor, limited to 0.2 - 8.0, applied only to the client clip speed
of the walk state (Walk, WalkHurt, CarryWalk), never to the move speed, divided by the creature scale, and set for every type that has feet on the ground."""
import re
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'scripts'))
import content_packages  # noqa: E402

#: The mixed tables of config/ come with their own rows only with the content (scripts/content_packages.py)
WITH_CONTENT = content_packages.has_content(root)

# Returns the text of a repository file; a mixed table of config/ comes joined with its own rows of the content.
def read(path):
    return content_packages.read_text(root, path).replace('\r\n', '\n')

definition = read('source/entities/CreatureDefinition.cpp')
definition_h = read('source/entities/CreatureDefinition.h')
creature = read('source/entities/Creature.cpp')
creatures_cfg = read('config/creatures.cfg')

# Definition: default 1, copy, stream (same place after the low health factor, same order for out and in), parse, dump
assert 'mWalkClipRate (1.0)' in definition and 'mWalkClipRate(def.mWalkClipRate)' in definition
assert definition.index('os << c->mLowHealthWalkSpeedFactor;') < definition.index('os << c->mWalkClipRate;') < definition.index('os << c->mXPTable') \
    if 'os << c->mXPTable' in definition else True
assert definition.index('is >> c->mLowHealthWalkSpeedFactor;') < definition.index('is >> c->mWalkClipRate;')
assert 'nextParam == "WalkClipRate"' in definition and 'creatureDef->mWalkClipRate = Helper::toDouble(nextParam);' in definition
assert '"    WalkClipRate' in definition and 'mWalkClipRate != 1.0' in definition
assert 'std::max(WALK_CLIP_RATE_MIN, std::min(WALK_CLIP_RATE_MAX, mWalkClipRate))' in definition_h and '#include <algorithm>' in definition_h
assert 'static const double WALK_CLIP_RATE_MIN = 0.2;' in definition_h
assert 'static const double WALK_CLIP_RATE_MAX = 8.0;' in definition_h

# Applied only to the client clip speed of the walk state, not to the move speed
pose = creature[creature.index('double Creature::getClientPoseSpeedFactor'):creature.index('double Creature::getPhysicalDefense')]
assert '(getAnimationStateName() == EntityAnimation::walk_anim)' in pose and 'getWalkClipRate()' in pose
assert 'clipRate / getLevelScale()' in pose and '0.02' not in pose
# The scale: 1 at level 1, linear to 1 + CreatureLevelGrowthMax at MAX_LEVEL, the value read from global.cfg (default 0.10, limits 0 - 1)
scale_fn = creature[creature.index('double Creature::getLevelScale() const'):][:400]
assert 'getCreatureLevelGrowthMax() * levelSteps / static_cast<double>(MAX_LEVEL - 1u)' in scale_fn and 'std::max(1u, std::min(MAX_LEVEL, getLevel())) - 1u' in scale_fn
config_h = read('source/utils/ConfigManager.h')
config_cpp = read('source/utils/ConfigManager.cpp')
assert 'std::max(0.0, std::min(1.0, mCreatureLevelGrowthMax))' in config_h and 'mCreatureLevelGrowthMax(0.10)' in config_cpp
assert 'nextParam == "CreatureLevelGrowthMax"' in config_cpp
if WITH_CONTENT:
    assert re.search(r'^\s+CreatureLevelGrowthMax\s+0\.10\s*$', read('config/global.cfg'), re.M)
assert 'static const uint32_t MAX_LEVEL = 30;' in definition_h
assert '0.02' not in read('source/gamemap/RoomObjectNavigation.cpp') and '0.02' not in read('source/render/RenderManager.cpp').split('void RenderManager::rrScaleCreature')[1][:400]
assert '//! \\brief Speed factor of the walk clips' in definition_h and '//! \\brief Optional (WalkClipRate)' in definition_h
assert 'getWalkClipRate' not in creature[:creature.index('double Creature::getClientPoseSpeedFactor')]
assert 'getWalkClipRate' not in read('source/entities/MovableGameEntity.cpp')

# Config: documented, the key is only in creature blocks, every value inside the limits and the computed types set
if WITH_CONTENT:
    assert re.search(r'^# WalkClipRate\s', creatures_cfg, re.M)
    rates = {}
    for match in re.finditer(r'\[Creature\](.*?)\[/Creature\]', creatures_cfg, re.S):
        body = match.group(1)
        name = re.search(r'^\s*Name\s+(\S+)', body, re.M)
        rate = re.search(r'^\s*WalkClipRate\s+(\S+)', body, re.M)
        if name and rate:
            rates[name.group(1)] = float(rate.group(1))
    for name, value in rates.items():
        assert 0.2 <= value <= 8.0, (name, value)
    # Roster change (CREATURE-ROSTER W4a): the fliers and blobs left the roster; every new type has an explicit rate 1 until its model is measured
    no_feet = ('CaveHornet',)  # fliers: no planted foot, rate 1
    names = [m.group(1) for m in re.finditer(r'\[Creature\].*?^\s*Name\s+(\S+)', creatures_cfg, re.S | re.M)]
    # 36 types of the roster and the bosses of wing 2 (MotherInLaw) and wing 3 (Testator)
    assert len(names) == 38, len(names)
    for name in names:
        assert (name in rates) != (name in no_feet), name
# WalkHurtClipRate: own optional key for the clip WalkHurt only, fallback WalkClipRate, same limits, streamed right after WalkClipRate
assert 'mWalkHurtClipRate (-1.0)' in definition and 'mWalkHurtClipRate(def.mWalkHurtClipRate)' in definition
assert definition.index('os << c->mWalkClipRate;') < definition.index('os << c->mWalkHurtClipRate;')
assert definition.index('os << c->mWalkHurtClipRate;') < definition.index('os << c->mXPTable')
assert definition.index('is >> c->mWalkClipRate;') < definition.index('is >> c->mWalkHurtClipRate;')
assert 'nextParam == "WalkHurtClipRate"' in definition and 'creatureDef->mWalkHurtClipRate = Helper::toDouble(nextParam);' in definition
assert '"    WalkHurtClipRate' in definition and 'mWalkHurtClipRate >= 0.0' in definition
hurt_getter = definition_h[definition_h.index('getWalkHurtClipRate ()'):]
hurt_getter = hurt_getter[:hurt_getter.index('}') + 1]
assert 'if(mWalkHurtClipRate < 0.0)' in hurt_getter and 'return getWalkClipRate();' in hurt_getter
assert 'std::max(WALK_CLIP_RATE_MIN, std::min(WALK_CLIP_RATE_MAX, mWalkHurtClipRate))' in hurt_getter
BS = chr(92)
assert '//! ' + BS + 'brief Optional (WalkHurtClipRate)' in definition_h and '//! ' + BS + 'brief Speed factor of the WalkHurt clip' in definition_h
# no control character in the header (a backspace once replaced a backslash)
assert chr(8) not in definition_h
# Applied only while the clip WalkHurt plays (follows the playing clip), Walk and CarryWalk keep WalkClipRate
assert 'getAnimationName() == EntityAnimation::walk_hurt_anim' in pose
assert 'playsHurtClip ? mDefinition->getWalkHurtClipRate() : mDefinition->getWalkClipRate()' in pose
assert 'getWalkHurtClipRate' not in creature[:creature.index('double Creature::getClientPoseSpeedFactor')]
assert 'getWalkHurtClipRate' not in read('source/entities/MovableGameEntity.cpp')
# Header documentation of the cfg: key, limits and fallback chain; a value is optional and, when set, inside the limits
if WITH_CONTENT:
    assert re.search(r'^# WalkHurtClipRate\s', creatures_cfg, re.M)
    header = creatures_cfg[creatures_cfg.index('# WalkHurtClipRate'):][:900]
    assert '0.2 - 8.0' in header and 'Fallback chain' in header and 'else WalkClipRate' in header
    for match in re.finditer(r'\[Creature\](.*?)\[/Creature\]', creatures_cfg, re.S):
        hurt_rate = re.search(r'^\s*WalkHurtClipRate\s+(\S+)', match.group(1), re.M)
        if hurt_rate:
            assert 0.2 <= float(hurt_rate.group(1)) <= 8.0
if not WITH_CONTENT:
    content_packages.unchecked('check_walk_clip_rate', ['WalkClipRate and WalkHurtClipRate rows (own rows of '
                                                        'config/creatures.cfg)', 'CreatureLevelGrowthMax of config/global.cfg'])
print('check_walk_clip_rate: ok')
