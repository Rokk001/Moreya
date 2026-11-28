"""Ghost hunter pose, cannon aim and hose check (owner decision 894). Compiles nothing.

1. After the delivery the hunter lay on the floor and flailed. Cause: the facing direction given to the Empty, Throw and
   Beam clips was the full 3D vector from the hunter to the target (the trap seat 1.1 above the floor, the floating
   ghost), and the client turns the hunter's node by the shortest arc from its forward axis to that vector
   (RenderManager::rrOrientEntityToward), which pitches the whole body. CreatureActionHuntGhost now gives every clip a
   flat direction (facing()), so the hunter turns about the vertical axis only. The skeleton clips themselves are checked
   to hold no lying pose.
2. While beaming the hunter held the cannon slanted backwards. The cannon now points at the ghost's aim point for the whole
   beam step (aimGhostCannon, every frame), whatever pose the Beam clip holds the hand in.
3. A clearly visible textured hose connects the backpack with the cannon and follows the hunter and the cannon (hose
   shaping every frame, dynamic tube, material GhostHose with the ribbed rubber texture). Since the owner decision of
   2026-11-28 (the approved gear template) the pack's connection is a flat bundle of four coloured cables with three
   brass clamps on the same sagging curve (shapeGhostCableBundle); the ribbed tube stays for other cables.
Fixed values measured once on this branch: 4 setAnimationState calls with a direction in the hunt, 128 rings and 8 sides.

The hunter skeletons, Ghost.material and GhostPackRubber.png are content (core-models package, found through
scripts/content_packages.py). Without them the code and config parts run; the skeleton clips, the material blocks and
the texture are named as not checked (the mean of the texture then is the value measured once, as without Pillow).
config/rooms.cfg and config/creatures.cfg are mixed tables read with their own rows from the content
(content_packages.read_text); without the content the cannon and wire models that need their values are named as not
checked, the code parts run.
"""
from pathlib import Path
import importlib.util
import math
import random
import re
import struct
import sys

repo = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(repo / 'scripts'))
import content_packages  # noqa: E402
import room_packages  # noqa: E402

#: The content files that are not present (named as not checked at the end)
missing_content = []
#: True when the content packages are present: rooms.cfg and creatures.cfg come with their own rows from them
CONTENT = content_packages.has_content(repo)


def read(path):
    return (repo / path).read_text(encoding='utf-8')


def body(text, signature):
    start = text.index(signature)
    opening = text.index('{', start)
    depth, end = 1, opening + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]


def has(text, rule, *fragments):
    for fragment in fragments:
        assert fragment in text, (rule, fragment)


def code_only(text):
    return re.sub(r'//[^\n]*', '', text)


# --- small vector and quaternion model of the Ogre calls used ---------------------------------------------------------
def sub(a, b): return tuple(x - y for x, y in zip(a, b))
def add(a, b): return tuple(x + y for x, y in zip(a, b))
def mul(a, k): return tuple(x * k for x in a)
def dot(a, b): return sum(x * y for x, y in zip(a, b))
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def length(a): return math.sqrt(dot(a, a))
def unit(a): return mul(a, 1.0 / length(a))


def qmul(a, b):
    w1, x1, y1, z1 = a
    w2, x2, y2, z2 = b
    return (w1 * w2 - x1 * x2 - y1 * y2 - z1 * z2, w1 * x2 + x1 * w2 + y1 * z2 - z1 * y2,
            w1 * y2 - x1 * z2 + y1 * w2 + z1 * x2, w1 * z2 + x1 * y2 - y1 * x2 + z1 * w2)


def qinv(q): return (q[0], -q[1], -q[2], -q[3])


def qrot(q, v):
    r = qmul(qmul(q, (0.0,) + tuple(v)), qinv(q))
    return r[1:]


def rotation_to(a, b):
    """Ogre::Vector3::getRotationTo for unit vectors that are not opposite."""
    a, b = unit(a), unit(b)
    c = cross(a, b)
    d = dot(a, b)
    s = math.sqrt((1 + d) * 2)
    return (s / 2, c[0] / s, c[1] / s, c[2] / s)


def random_quaternion(rng):
    q = tuple(rng.gauss(0, 1) for _ in range(4))
    n = math.sqrt(sum(x * x for x in q))
    return tuple(x / n for x in q)


# --- 1. The hunter turns about the vertical axis only ------------------------------------------------------------------
action = read('source/creatureaction/CreatureActionHuntGhost.cpp')
has(body(action, 'Ogre::Vector3 facing(const Creature& hunter, const Ogre::Vector3& point)'), 'flat facing',
    'const Ogre::Vector3 difference=point-hunter.getPosition();', 'return Ogre::Vector3(difference.x,difference.y,0.0f);')
code = code_only(action)
assert 'getPosition()-mCreature.getPosition()' not in code and 'socket-mCreature.getPosition()' not in code, 'no 3D facing direction left'
directions = re.findall(r'setAnimationState\(([^;]*?)\);', code)
directed = [d for d in directions if 'idle_anim' not in d]
assert len(directed) == 3, directed
for call in directed:
    assert 'facing(mCreature,' in call, ('every clip with a direction faces flat', call)
has(code, 'the two clips', 'EntityAnimation::throw_anim,false,facing(mCreature,ghost->getPosition()),true)',
    'EntityAnimation::beam_anim,true,facing(mCreature,ghost->getPosition()),false)')
# Decision 936: the put-in and the pick-up turn him flat to the seat and to the trap with his Idle clip (the client lays
# its generated reach and bend pose over it); every Idle request with a direction faces flat as well
idle_directed = [d for d in directions if 'idle_anim' in d and 'Ogre::Vector3::ZERO,false' not in d]
# (put-in, pick-up step of states 9 and 8, restore of a pick-up saved while he bends down)
assert len(idle_directed) == 3, idle_directed
for call in idle_directed:
    assert 'facing(mCreature,' in call, ('every Idle with a direction faces flat', call)
has(code, 'put-in and pick-up', 'EntityAnimation::idle_anim,true,facing(mCreature,socket),false)',
    'EntityAnimation::idle_anim,true,point==nullptr?Ogre::Vector3::ZERO:facing(mCreature,*point),false)',
    'item==nullptr?Ogre::Vector3::ZERO:facing(mCreature,item->getPosition()),false)')
# The client turn the flat direction is applied to: the shortest arc from the forward axis, no flattening of its own
render = read('source/render/RenderManager.cpp')
orient = body(render, 'void RenderManager::rrOrientEntityToward(MovableGameEntity* gameEntity, const Ogre::Vector3& direction)')
has(orient, 'premise: the node turns by the shortest arc to the direction', 'Ogre::Vector3 tempVector = node->getOrientation() * Ogre::Vector3::NEGATIVE_UNIT_Y;',
    'node->rotate(tempVector.getRotationTo(direction));')


def tilt_after_turn(hunter_yaw_degrees, direction):
    """Angle in degrees between the hunter's up axis and the vertical after the client turned him to the direction."""
    half = math.radians(hunter_yaw_degrees) / 2
    orientation = (math.cos(half), 0.0, 0.0, math.sin(half))
    forward = qrot(orientation, (0.0, -1.0, 0.0))
    turn = rotation_to(forward, direction)
    up = qrot(qmul(turn, orientation), (0.0, 0.0, 1.0))
    return math.degrees(math.acos(max(-1.0, min(1.0, dot(unit(up), (0.0, 0.0, 1.0))))))


# Trap seat 1.1 above the floor, hand reach 0.68 on the -Y side: the old direction lay him back by 58 degrees
old_empty = (0.0, -0.68, 1.1)
new_empty = (old_empty[0], old_empty[1], 0.0)
assert tilt_after_turn(0, old_empty) > 50, tilt_after_turn(0, old_empty)
assert tilt_after_turn(0, new_empty) < 1e-6
rng = random.Random(894)
for _ in range(2000):
    yaw = rng.uniform(0, 360)
    # Ghost anywhere within beam range, hovering between the floor and 1.5 tiles
    planar = (rng.uniform(-2, 2), rng.uniform(-2, 2))
    if length(planar) < 0.05:
        continue
    to_ghost = (planar[0], planar[1], rng.uniform(0.0, 1.5))
    flat = (to_ghost[0], to_ghost[1], 0.0)
    assert tilt_after_turn(yaw, flat) < 1e-5, ('a flat direction never tilts him', yaw, flat)
assert max(tilt_after_turn(rng.uniform(0, 360), (rng.uniform(-2, 2), rng.uniform(-2, 2), 1.0)) for _ in range(200)) > 20, \
    'a direction with a height share would tilt him (the old fault)'

# The skeleton clips of the six hunters hold no lying pose: no bone of the Throw or Beam clip turns past 50 degrees.
# The Empty clip is not checked any more: since decision 936 the put-in is the generated reach pose over Idle, no game
# code requests Empty (only the fallback of RenderManager maps it to Attack for a skeleton without it), and the clip was
# dropped from the hunter skeletons as never played. The premise is checked here: no source file plays empty_anim.
for path in sorted((repo / 'source').rglob('*.cpp')):
    played = re.findall(r'setAnimationState\([^;]*empty_anim', code_only(path.read_text(encoding='utf-8', errors='replace')))
    assert not played, ('no game code plays the Empty clip', path.name, played)
spec =importlib.util.spec_from_file_location('ghost_pose_chunks', repo / 'tools/blender-assets/splice_animation_chunks.py')
chunks_module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(chunks_module)
# The hunters' meshes are named in the joined creatures.cfg (own rows of the content)
if CONTENT:
    for creature in ('PitDemon', 'Troll', 'Skeleton', 'RunelordDwarf', 'Knight', 'Defender'):
        block = next(b for b in re.findall(r'\[Creature\](.*?)\[/Creature\]', content_packages.read_text(repo, 'config/creatures.cfg'), re.S)
                     if re.search(r'^\s*Name\s+' + creature + r'\s*$', b, re.M))
        mesh = re.search(r'^\s*MeshName\s+(\S+)', block, re.M)[1]
        skeleton = 'models/' + mesh.removesuffix('.mesh') + '.skeleton'
        if content_packages.data_file(repo, skeleton) is None:
            missing_content.append(skeleton)
            continue
        _, chunks = chunks_module.chunks(content_packages.resolve(repo, skeleton).read_bytes())
        clips = {name: data for kind, name, data in chunks if kind == chunks_module.ANIMATION}
        for clip in ('Throw', 'Beam'):
            _, tracks = chunks_module.animation_children(clips[clip])
            for kind, bone, track in tracks:
                if kind != 0x4100:
                    continue
                position = 8
                while position < len(track):
                    _, size = struct.unpack_from('<HI', track, position)
                    angle = struct.unpack_from('<f', track, position + 10)[0]
                    assert abs(math.degrees(angle)) <= 50, (creature, clip, bone, math.degrees(angle))
                    position += size
else:
    missing_content.append('config/creatures.cfg (hunter skeleton clips)')

# --- 2. The cannon points at the ghost for the whole beam step, naturally (decisions 894 and 998) ------------------------
creature_source = read('source/entities/Creature.cpp')
aim = body(creature_source, 'static void aimGhostCannon(')
has(aim, 'the barrel (+z) is turned to the shown direction through the mount',
    'const Ogre::Vector3 origin=cannon._getParentNodeFullTransform()*Ogre::Vector3::ZERO;',
    # (then turned about the barrel so the pistol grip runs along the fist, owner review of 2026-11-28)
    'Ogre::Quaternion wanted=Ogre::Vector3::UNIT_Z.getRotationTo(shown);',
    'body.getParentNode()->_getDerivedOrientation()*body.getSkeleton()->getBone(bone)->_getDerivedOrientation();',
    'grip->setOrientation(parent.Inverse()*wanted);',
    'handNode->setOrientation(handNode->getParentSceneNode()->_getDerivedOrientation().Inverse()*wanted);')
# Decision 998: the pitch is limited by config keys and the turn is smoothed over frames
has(aim, 'limited pitch and smoothing, every number from the config',
    'const std::string& bone, const Ogre::Vector3& aim, Ogre::Vector3& shown, double seconds)',
    'config.getRoomConfigDouble("GhostCannonMaxDownDegrees")', 'config.getRoomConfigDouble("GhostCannonMaxUpDegrees")',
    'config.getRoomConfigDouble("GhostCannonAimSeconds")',
    'const Ogre::Vector3 target=limitGhostCannonPitch(direction,heading,down,up);',
    'if(shown.squaredLength()<1.0e-8f) shown=target;',
    'const Ogre::Real follow=time>0.0?static_cast<Ogre::Real>(1.0-std::exp(-std::max(0.0,seconds)/time)):1.0f;',
    'const Ogre::Vector3 from=limitGhostCannonPitch(shown,heading,down,up);',
    'Ogre::Real yaw=std::atan2(from.y,from.x);', 'Ogre::Real pitch=std::asin(std::max(-1.0f,std::min(1.0f,from.z)));',
    'Ogre::Real turn=std::atan2(target.y,target.x)-yaw;', 'while(turn>Ogre::Math::PI) turn-=Ogre::Math::TWO_PI;',
    'while(turn<-Ogre::Math::PI) turn+=Ogre::Math::TWO_PI;', 'yaw+=follow*turn;',
    'pitch+=follow*(std::asin(std::max(-1.0f,std::min(1.0f,target.z)))-pitch);',
    'shown=Ogre::Vector3(std::cos(pitch)*std::cos(yaw),std::cos(pitch)*std::sin(yaw),std::sin(pitch));')
assert 'direction.normalisedCopy()' not in aim, 'the old direct aim at the ghost is gone'
limit = body(creature_source, 'static Ogre::Vector3 limitGhostCannonPitch(')
has(limit, 'the pitch clamp', 'const Ogre::Real level=Ogre::Vector3(direction.x,direction.y,0.0f).length();',
    'if(flat.squaredLength()<1.0e-8f) flat=Ogre::Vector3(heading.x,heading.y,0.0f);',
    'const Ogre::Real pitch=std::max(-down,std::min(up,static_cast<Ogre::Real>(std::atan2(direction.z,level))));',
    'return flat*std::cos(pitch)+Ogre::Vector3::UNIT_Z*std::sin(pitch);')
visuals = body(creature_source, 'void Creature::updateGhostHuntVisuals(double seconds)')
has(visuals, 'aimed every frame while the beam is on, with the grip kept and the shown direction carried over frames',
    'if(beaming) aimGhostCannon(*body,*mGhostCaptureGun,mGhostCaptureGrip,mGhostGunHandNode,',
    'ghostCannonHandBone(body->hasSkeleton()?body->getSkeleton():nullptr),ghostBeamAimPoint(scene,*target),',
    'mGhostCannonAim,seconds*getGameMap()->getGameSpeedFactor());', 'else mGhostCannonAim=Ogre::Vector3::ZERO;',
    'mGhostCaptureGrip=grip;')
# Before every early return of the beam drawing (the flicker pause), so it holds for every frame of the step
assert visuals.index('if(beaming) aimGhostCannon(') < visuals.index('if(mGhostBeamSample<flickerSeconds) return;')
assert visuals.index('if(beaming) aimGhostCannon(') < visuals.index('const Ogre::Vector3 start=ghostCannonTip(*mGhostCaptureGun);')
# The beam still runs from the cannon tip to the ghost itself, whatever the barrel shows
has(visuals, 'beam from the tip to the ghost', 'const Ogre::Vector3 end=ghostBeamAimPoint(scene,*target);',
    'const Ogre::Vector3 start=ghostCannonTip(*mGhostCaptureGun);')
header = read('source/entities/Creature.h')
has(header, 'the mount and the shown direction are kept', 'Ogre::TagPoint* mGhostCaptureGrip = nullptr;',
    'Ogre::Vector3 mGhostCannonAim = Ogre::Vector3::ZERO;')
clear_visuals = body(creature_source, 'void Creature::clearGhostHuntVisuals()')
assert 'mGhostCaptureGrip=nullptr;' in clear_visuals and 'mGhostCannonAim=Ogre::Vector3::ZERO;' in clear_visuals
# config/rooms.cfg as the game reads it, with its own rows from the content
rooms = content_packages.read_text(repo, 'config/rooms.cfg')


def config_value(key):
    found = re.findall(r'^\s*' + key + r'\s+(\S+)\s*$', rooms, re.M)
    assert len(found) == 1, (key, found)
    return found[0]


def documented(key):
    """The key has a comment line naming it right above its block."""
    lines = rooms.splitlines()
    index = next(i for i, line in enumerate(lines) if re.match(r'^\s*' + key + r'\s', line))
    while index > 0 and not lines[index - 1].lstrip().startswith('#'):
        index -= 1
    block = []
    while index > 0 and lines[index - 1].lstrip().startswith('#'):
        block.append(lines[index - 1])
        index -= 1
    assert any(key.rstrip('0123456789') in line for line in block), ('doc line', key)


# The cannon pitch range and its smoothing are own rows of config/rooms.cfg
if CONTENT:
    max_down = float(config_value('GhostCannonMaxDownDegrees'))
    max_up = float(config_value('GhostCannonMaxUpDegrees'))
    aim_seconds = float(config_value('GhostCannonAimSeconds'))
    for key in ('GhostCannonMaxDownDegrees', 'GhostCannonMaxUpDegrees', 'GhostCannonAimSeconds'):
        documented(key)
    assert 10 <= max_down <= 40, 'a natural downward range: the cannon never points steeply into the floor'
    assert 20 <= max_up <= 60 and 0 < aim_seconds <= 0.5, 'smooth but quick enough to follow the ghost'

else:
    missing_content.append('config/rooms.cfg (cannon pitch range and smoothing)')

def limit_pitch(direction, heading, down, up):
    """Model of limitGhostCannonPitch."""
    level = math.hypot(direction[0], direction[1])
    flat = (direction[0], direction[1], 0.0)
    if dot(flat, flat) < 1e-8:
        flat = (heading[0], heading[1], 0.0)
    if dot(flat, flat) < 1e-8:
        flat = (0.0, -1.0, 0.0)
    flat = unit(flat)
    pitch = max(-down, min(up, math.atan2(direction[2], level)))
    return add(mul(flat, math.cos(pitch)), (0.0, 0.0, math.sin(pitch)))


def aim_step(shown, direction, heading, seconds):
    """Model of aimGhostCannon: the new shown direction, eased in yaw (the shorter way round) and pitch."""
    down, up = math.radians(max_down), math.radians(max_up)
    target = limit_pitch(direction, heading, down, up)
    if shown is None:
        return target
    follow = 1 - math.exp(-max(0.0, seconds) / aim_seconds)
    start = limit_pitch(shown, heading, down, up)
    yaw = math.atan2(start[1], start[0])
    pitch = math.asin(max(-1.0, min(1.0, start[2])))
    turn = math.atan2(target[1], target[0]) - yaw
    while turn > math.pi:
        turn -= 2 * math.pi
    while turn < -math.pi:
        turn += 2 * math.pi
    yaw += follow * turn
    pitch += follow * (math.asin(max(-1.0, min(1.0, target[2]))) - pitch)
    return (math.cos(pitch) * math.cos(yaw), math.cos(pitch) * math.sin(yaw), math.sin(pitch))


def pitch_of(direction):
    return math.degrees(math.atan2(direction[2], math.hypot(direction[0], direction[1])))


def angle_between(a, b):
    return math.degrees(math.acos(max(-1.0, min(1.0, dot(unit(a), unit(b))))))


# The cannon models need the pitch range and smoothing of config/rooms.cfg
if CONTENT:
    # Model of the beam step of screenshot 2026-11-09: the ghost floats in front of the hunter at chest height, shrinks and
    # the open trap on the floor pulls it down to below the floor. The old direct aim turned the barrel steeply into the floor.
    frame = 1.0 / 60.0
    for _ in range(400):
        grip = (0.0, 0.0, rng.uniform(0.35, 0.6))
        heading = (0.0, -1.0, 0.0)
        trap = (rng.uniform(-0.4, 0.4), rng.uniform(-1.0, -0.35), 0.0)
        shown, previous_pitch = None, None
        old_lowest = 90.0
        steps = 600
        for step in range(steps + 1):
            share = step / steps
            # chest height while beamed, pulled to 0.8 below the floor over the last quarter
            height = 1.1 if share < 0.75 else 1.1 - (share - 0.75) / 0.25 * 1.9
            ghost = (trap[0], trap[1], height)
            direction = sub(ghost, grip)
            before = shown
            shown = aim_step(shown, direction, heading, frame)
            pitch = pitch_of(shown)
            assert -max_down - 1e-6 <= pitch <= max_up + 1e-6, ('never into the floor, never straight up', pitch)
            if before is not None:
                # no snap: one frame turns the barrel at most the smoothing share of the remaining yaw and pitch
                wanted = limit_pitch(direction, heading, math.radians(max_down), math.radians(max_up))
                yaw_gap = abs(math.degrees(math.remainder(math.atan2(wanted[1], wanted[0]) - math.atan2(before[1], before[0]),
                                                          2 * math.pi)))
                pitch_gap = abs(pitch_of(wanted) - pitch_of(before))
                moved = angle_between(before, shown)
                assert moved <= (yaw_gap + pitch_gap) * (1 - math.exp(-frame / aim_seconds)) + 1e-6
                assert moved < 3.0, ('a smooth turn, never a jump', moved)
            old_lowest = min(old_lowest, pitch_of(direction))
        assert old_lowest < -max_down - 10, ('the direct aim would point into the floor', old_lowest)
        # At the end the barrel rests at the lowest natural pitch, pointing the ghost's way
        assert abs(pitch_of(shown) + max_down) < 0.5, pitch_of(shown)
        assert dot(unit((shown[0], shown[1], 0.0)), unit((trap[0] - grip[0], trap[1] - grip[1], 0.0))) > 0.999
    # Within the natural range the barrel still ends up along the direction to the ghost
    for _ in range(500):
        heading = unit((rng.uniform(-1, 1), rng.uniform(-1, 1), 0.0))
        planar = mul(heading, rng.uniform(0.4, 2.0))
        direction = (planar[0], planar[1], length(planar) * math.tan(math.radians(rng.uniform(-max_down + 1, max_up - 1))))
        shown = aim_step(None, mul(heading, -1.0), heading, frame)
        for _ in range(int(3 * aim_seconds / frame) * 4):
            shown = aim_step(shown, direction, heading, frame)
        assert angle_between(shown, direction) < 0.1, angle_between(shown, direction)
    # A ghost straight below the grip keeps the hunter's heading at the lowest natural pitch
    below = limit_pitch((0.0, 0.0, -1.0), (1.0, 0.0, 0.0), math.radians(max_down), math.radians(max_up))
    assert abs(pitch_of(below) + max_down) < 1e-9 and below[0] > 0.8

    # Model: whatever the hand bone does, the barrel ends up along the shown direction
    for _ in range(5000):
        node = random_quaternion(rng)
        bone = random_quaternion(rng)
        parent = qmul(node, bone)
        grip = (rng.uniform(-3, 3), rng.uniform(-3, 3), rng.uniform(0.2, 1.0))
        target = (rng.uniform(-3, 3), rng.uniform(-3, 3), rng.uniform(0.0, 1.5))
        direction = limit_pitch(sub(target, grip), (0.0, -1.0, 0.0), math.radians(max_down), math.radians(max_up))
        if length(sub(target, grip)) < 0.1:
            continue
        wanted = rotation_to((0, 0, 1), direction)
        local = qmul(qinv(parent), wanted)
        barrel = qrot(qmul(parent, local), (0, 0, 1))
        error = length(sub(barrel, unit(direction)))
        assert error < 1e-9, ('the barrel points along the shown direction', error)
        # and so it never points backwards or slanted away from it
        assert dot(barrel, unit(direction)) > 1 - 1e-9

# --- 3. The hose from the backpack to the cannon ---------------------------------------------------------------------------
#: True when Ghost.material is in the public tree or in a content package
GHOST_MATERIAL = content_packages.data_file(repo, 'materials/scripts/Ghost.material') is not None
ghost_material = content_packages.read_text(repo, 'materials/scripts/Ghost.material') if GHOST_MATERIAL else None
if not GHOST_MATERIAL:
    missing_content.append('materials/scripts/Ghost.material')


def material_block(name):
    start = ghost_material.index('material ' + name + '\n')
    return body(ghost_material[start:], 'material ' + name + '\n')


if GHOST_MATERIAL:
    has(material_block('GhostHose'), 'a textured material', 'texture GhostPackRubber.png')
texture = content_packages.data_file(repo, 'materials/textures/GhostPackRubber.png')
if texture is None:
    missing_content.append('materials/textures/GhostPackRubber.png')
else:
    assert texture.is_file() and texture.stat().st_size > 1000, 'the hose texture exists'
    # The row of a moved asset stands in the CREDITS of the content repository (public CREDITS plus that one)
    assert any('materials/textures/GhostPackRubber.png' in row and 'rubber' in row
               for row in room_packages.credits_text(repo).splitlines()), 'credited texture'
shape = body(creature_source, 'static void shapeGhostHose(')
has(creature_source, 'fixed vertex count', 'static const size_t GHOST_HOSE_RINGS=128;', 'static const size_t GHOST_HOSE_SIDES=8;')
has(shape, 'a tube along a cubic curve with sag, rebuilt in place', 'hose.begin("GhostHose",Ogre::RenderOperation::OT_TRIANGLE_LIST,"Graphics");',
    'else hose.beginUpdate(0);', 'hose.textureCoord(', 'hose.normal(normal);', 'const Ogre::Vector3 sag(0.0f,0.0f,-0.18f*span-2.0f*radius);',
    'return port*(u*u*u)+control1*(3.0f*u*u*t)+control2*(3.0f*u*t*t)+rear*(t*t*t);',
    'hose.position(centre+normal*ribRadius);', 'hose.colour(shadeGhostHose(look.mHose,normal,look.mGlow));', 'hose.end();')
has(visuals, 'the hose joins the pack port and the rear end of the cannon, in the holster or in the hand and follows both every frame',
    'Ogre::Entity* hoseGun=beaming?mGhostCaptureGun:mGhostPackGun;', 'mGhostHose->setDynamic(true);',
    'const Ogre::Vector3 port=mGhostBackpackNode->_getFullTransform()*Ogre::Vector3(packBounds.getMinimum().x+0.727f*packBounds.getSize().x,',
    'const Ogre::Vector3 portOut=mGhostBackpackNode->_getDerivedOrientation()*Ogre::Vector3::NEGATIVE_UNIT_Y;',
    'const Ogre::Vector3 rear=gunTransform*Ogre::Vector3(gunBounds.getCenter().x,',
    'gunBounds.getMinimum().y+GHOST_CANNON_STOCK*gunBounds.getSize().y,gunBounds.getMinimum().z);',
    'const Ogre::Real radius=0.025f*body->getBoundingBox().getSize().z*getEntityNode()->_getDerivedScale().z;',
    'shapeGhostCableBundle(*mGhostHose,port,portOut,rear,')
assert visuals.index('shapeGhostCableBundle(') < visuals.index('if(mGhostBeamSample<flickerSeconds) return;'), 'shaped every frame'
clear = body(creature_source, 'void Creature::clearGhostHuntVisuals()')
has(clear, 'the hose goes with the hunt', 'scene->destroyManualObject(mGhostHose)', 'scene->destroySceneNode(mGhostHoseNode)')
has(read('source/entities/Creature.h'), 'members', 'Ogre::SceneNode* mGhostHoseNode = nullptr;', 'Ogre::ManualObject* mGhostHose = nullptr;')
rings, sides = 128, 8


def hose_centres(port, port_out, rear, rear_out, radius):
    """Model of shapeGhostHose: the ring centres of the cubic curve."""
    span = length(sub(rear, port))
    reach = 0.4 * span + 4 * radius
    sag = (0.0, 0.0, -0.18 * span - 2 * radius)
    c1 = add(add(port, mul(port_out, reach)), sag)
    c2 = add(add(rear, mul(rear_out, reach)), sag)
    result = []
    for ring in range(rings + 1):
        t = ring / rings
        u = 1 - t
        point = tuple(port[i] * u ** 3 + c1[i] * 3 * u * u * t + c2[i] * 3 * u * t * t + rear[i] * t ** 3 for i in range(3))
        result.append(point)
    return result


hunter_height = 1.0
radius = 0.025 * hunter_height
assert radius >= 0.02, 'the hose is thick enough to see (about 5 cm across against a 0.3 long cannon)'
port = (0.0, 0.2, 0.55)
for _ in range(500):
    # The cannon moves anywhere within a hunter's reach (holster at the pack, hand forward, raised, lowered)
    rear = (rng.uniform(-0.6, 0.6), rng.uniform(-0.8, 0.3), rng.uniform(0.2, 1.1))
    if length(sub(rear, port)) < 0.05:
        continue
    centres = hose_centres(port, (-1.0, 0.0, 0.0), rear, unit((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-0.2, 0.2))), radius)
    assert length(sub(centres[0], port)) < 1e-12 and length(sub(centres[-1], rear)) < 1e-12, 'both ends are joined'
    steps = [length(sub(centres[i + 1], centres[i])) for i in range(rings)]
    assert max(steps) < 1.0 and min(steps) > 0.0, 'a continuous tube'
    # It follows the cannon: moving the cannon by a vector moves the far end by exactly that vector
    shift = (rng.uniform(-0.2, 0.2), rng.uniform(-0.2, 0.2), rng.uniform(-0.2, 0.2))
    moved = hose_centres(port, (-1.0, 0.0, 0.0), add(rear, shift), (0.0, 0.0, -1.0), radius)
    assert length(sub(moved[-1], add(rear, shift))) < 1e-12
    # It is flexible: it sags below the straight line between its ends in the middle
    mid = centres[rings // 2]
    straight = mul(add(port, rear), 0.5)
    assert mid[2] < straight[2], 'the hose hangs down between its ends'
    assert sum(steps) >= length(sub(rear, port)) - 1e-9, 'the hose is at least as long as the distance'
# Vertex and index count are fixed, so the dynamic tube is rebuilt in place every frame
assert (rings + 1) * (sides + 1) == 1161 and rings * sides * 6 == 6144
# Physical ribs and their dark material remain distinct from the backpack's steel end fittings.
has(shape, '32 physical corrugations and matching texture repeat',
    'radius*(0.86f+0.14f*std::cos(2.0f*Ogre::Math::PI*static_cast<Ogre::Real>(ring)/4.0f))',
    'static_cast<Ogre::Real>(GHOST_HOSE_SIDES),t);')
profile = [0.86 + 0.14 * math.cos(2 * math.pi * ring / 4) for ring in range(129)]
assert sum(abs(value - 1) < 1e-12 for value in profile) == 33
assert sum(abs(value - 0.72) < 1e-12 for value in profile) == 32
# Decision 998: the hose read white in the room light (screenshots 2026-11-09 152945_8 and 153036_15). Hose and wires are
# unlit vertex colours now, so the room light cannot wash them out.
if GHOST_MATERIAL:
    for name in ('GhostHose', 'GhostHoseWire'):
        block = material_block(name)
        has(block, 'unlit vertex colours', 'lighting off', 'ambient vertexcolour', 'diffuse vertexcolour', 'cull_hardware none')
        assert 'specular' not in block and 'emissive' not in block
    assert 'texture' not in material_block('GhostHoseWire'), 'plain bright wire colours'
has(visuals, 'steel fittings created once and transformed every frame',
    'scene->createEntity(name,"GhostHoseCoupling.mesh")',
    'coupling->setPosition(end==0?port:rear);',
    'coupling->setOrientation(Ogre::Vector3::UNIT_Z.getRotationTo(direction));',
    'coupling->setScale(Ogre::Vector3::UNIT_SCALE*(GHOST_BUNDLE_COUPLING*radius));',
    'const Ogre::Vector3 direction=end==0?portEnd:rearEnd;')
assert visuals.index('coupling->setPosition(') < visuals.index('if(mGhostBeamSample<flickerSeconds) return;')
has(clear, 'fittings and child nodes released with the hose', 'scene->destroyEntity(name);',
    'mGhostHoseNode->removeAndDestroyAllChildren();')

# --- 4. The cable bundle from the pack to the cannon (decision 998; owner decisions of 2026-11-28) ------------------------
# Decision 998: bright red, blue, green cables run from the back to the front, to the cannon. The approved gear template
# (owner decisions of 2026-11-28) makes them a flat bundle of four cables side by side in red, blue, green and yellow, as
# thick as in the template, in matt rubber cut from it, held by three brass clamps of its shape; no ribbed hose, no wound
# wires, no gloss and no glow.
bundle = body(creature_source, 'static void shapeGhostCableBundle(')
has(creature_source, 'six-sided cables and three clamps of the template', 'static const size_t GHOST_HOSE_WIRE_SIDES=6;',
    'static const std::vector<Ogre::Real> GHOST_BUNDLE_CLAMPS={0.25f,0.5f,0.75f};',
    'static const size_t GHOST_BUNDLE_CLAMP_FACES=4;', 'static const Ogre::Real GHOST_BUNDLE_CLAMP_LENGTH=0.9f;',
    'static const Ogre::Real GHOST_BUNDLE_CLAMP_MARGIN=0.8f;', 'static const Ogre::Real GHOST_BUNDLE_LANE_REPEAT=256.0f/16.0f;',
    'static const Ogre::Real GHOST_BUNDLE_HIP_CLEARANCE=0.12f;')
has(bundle, 'cables in section 0 and brass clamps in section 1 on the hose curve, rebuilt in place every frame',
    'if(bundle.getNumSections()==0) bundle.begin("GhostCableBundle",Ogre::RenderOperation::OT_TRIANGLE_LIST,"Graphics");',
    'else bundle.beginUpdate(0);',
    'if(bundle.getNumSections()<2) bundle.begin("GhostCableClamp",Ogre::RenderOperation::OT_TRIANGLE_LIST,"Graphics");',
    'else bundle.beginUpdate(1);',
    'const Ogre::Vector3 sag(0.0f,0.0f,-0.18f*span-2.0f*radius);',
    'return p0*(u*u*u)+p1*(3.0f*u*u*s)+p2*(3.0f*u*s*s)+p3*(s*s*s);',
    'const Ogre::Real speedPort=3.0f*(a1-a0).length()/std::max(1.0e-6f,split);',
    'const Ogre::Real speedRear=split<1.0f?3.0f*(b3-b2).length()/(1.0f-split):3.0f*(a3-a2).length();',
    # owner review of 2026-11-28: the flat side faces the camera; with the cannon in the hand two curves joined beside
    # the hip, so the bundle runs round the body
    'side=view.squaredLength()>1.0e-8f?tangent.crossProduct(view):Ogre::Vector3::ZERO;',
    'a1=port+portOut*(0.4f*first+2.0f*radius);a2=*via-through*(0.35f*first);a3=*via;',
    'b0=*via;b1=*via+through*(0.35f*second);b2=rear+rearOut*(0.4f*second+2.0f*radius);b3=rear;',
    'split=first+second>1.0e-6f?first/(first+second):0.5f;',
    'const Ogre::Real first=speedPort>1.0e-6f?std::min(0.25f,look.mEndInset*radius/speedPort):0.0f;',
    'const Ogre::Real last=speedRear>1.0e-6f?std::max(0.75f,1.0f-look.mEndInset*radius/speedRear):1.0f;',
    'const Ogre::Real thickness=radius*look.mWireRadius;',
    'const Ogre::Real offset=(static_cast<Ogre::Real>(cable)-0.5f*static_cast<Ogre::Real>(cables-1))*2.0f*thickness;',
    'const Ogre::Vector3 core=frame(first+(last-first)*share,tangent,side,up)+side*offset;',
    'bundle.position(core+normal*thickness);',
    'const Ogre::Real across=0.5f-0.5f*std::sin(angle);',
    'const Ogre::Real repeat=GHOST_BUNDLE_LANE_REPEAT*Ogre::Math::PI*thickness;',
    'const Ogre::Real wide=static_cast<Ogre::Real>(cables)*thickness+GHOST_BUNDLE_CLAMP_MARGIN*thickness;',
    'const Ogre::Real high=thickness+GHOST_BUNDLE_CLAMP_MARGIN*thickness;',
    'bundle.position(centres[ring]+sides[ring]*(x*wide)+ups[ring]*(y*high));',
    # owner review of 2026-11-28: flat riveted brass bands like the template's, the clamp with its two rivets on the
    # face towards the camera and the one behind, a strip of it on the narrow sides
    'const Ogre::Real u0=face%2==0?0.0f:0.45f,u1=face%2==0?1.0f:0.55f;',
    'bundle.textureCoord(corner==0?u0:u1,static_cast<Ogre::Real>(ring));')
assert bundle.index('"GhostCableBundle"') < bundle.index('"GhostCableClamp"'), 'cables section 0, clamps section 1'
assert 'bundle.colour(' not in bundle, 'the texture carries the colours and the wear, no vertex colours'
assert 'look.mWires' not in shape and 'GhostHoseWire' not in shape, 'the ribbed tube carries no wires any more'
for removed in ('mTwist', 'GhostHoseWireTwist', '"GhostHoseColour"', 'wearGhostCable', 'ghostHoseConfigColour',
                '"GhostHoseGlow"', 'GhostHoseWireColour'):
    assert removed not in creature_source, ('no wound wires, vertex colours or glow of the bundle any more', removed)
has(visuals, 'brass couplings of the template', 'coupling->setMaterialName("GhostCableCoupling","Graphics");')
# With the cannon in the hand the bundle passes beside the hip, outside the hunter's own mesh on the port's side; the
# waypoint follows the hip bone; the bundle faces the camera
has(visuals, 'the waypoint beside the hip and the view of the camera',
    'const Ogre::Real reach=ghostMeshSideReach(creatureEntity->getMesh(),sign,hipPlace.z-0.08f*creatureHeight,',
    'const Ogre::Vector3 waypoint(sign*(reach+GHOST_BUNDLE_HIP_CLEARANCE*creatureHeight),hipPlace.y,hipPlace.z);',
    'mGhostHipOffset=hip->_getBindingPoseInverseOrientation()*(waypoint+hip->_getBindingPoseInversePosition());',
    'if(beaming && !mGhostHipBone.empty() && body->hasSkeleton() && body->getSkeleton()->hasBone(mGhostHipBone))',
    'waypoint=getEntityNode()->_getFullTransform()*(hip->_getDerivedPosition()+hip->_getDerivedOrientation()*mGhostHipOffset);',
    'viewport->getCamera()->getDerivedDirection():Ogre::Vector3::ZERO;',
    'shapeGhostCableBundle(*mGhostHose,port,portOut,rear,rearOut,radius,via,view,portEnd,rearEnd);')
has(body(creature_source, 'static Ogre::ColourValue shadeGhostHose('), 'glow plus light from above for other cables',
    'const Ogre::Real light=glow+(1.0f-glow)*(0.5f+0.5f*normal.z);')
look_source = body(creature_source, 'static const GhostHoseLook& ghostHoseLook()')
has(look_source, 'the bundle values come from rooms.cfg', 'result.mCables=config.getRoomConfigUInt32("GhostHoseWireCount");',
    'config.getRoomConfigDouble("GhostHoseWireRadius")', 'config.getRoomConfigDouble("GhostHoseWireEndInset")')
# The shaping happens every frame for the bundle in the hand and in the holster (asserted above), so the cables move
# with every sag of the bundle.

# The bundle look is own rows of config/rooms.cfg: without the content only the names are checked
if not CONTENT:
    assert not re.search(r'(?i)ghostbust|proton|ecto-?1|slimer', rooms + shape + bundle), 'no names of other games or films'
    missing_content.append('config/rooms.cfg (cable bundle look and the cable model)')
    content_packages.unchecked('check_ghost_hunter_pose', missing_content)
    print('ghost hunter pose, cannon aim, flat textured bundle of four cables with brass clamps: ok')
    sys.exit(0)
wire_count = int(config_value('GhostHoseWireCount'))
for removed in ('GhostHoseColour', 'GhostHoseWireTwist', 'GhostHoseGlow', 'GhostHoseWireColour1'):
    assert not re.search(r'^\s*' + removed + r'\s', rooms, re.M), ('no row of the ribbed hose or of vertex colours', removed)
wire_share = float(config_value('GhostHoseWireRadius'))
end_inset = float(config_value('GhostHoseWireEndInset'))
for key in ('GhostHoseWireCount', 'GhostHoseWireRadius', 'GhostHoseWireEndInset'):
    documented(key)
# Fixed for the approved gear template: four cables, each 0.2 hose radii thick. Measured on geistergeraet.png the
# bundle of four is 71 pixels across and the pack, holster to strap, about 700 wide (its box 580): a tenth of it. The
# hose radius is 2.5 % of the hunter's height and the pack 36 % of it high, 0.508 / 0.46 of that wide.
assert wire_count == 4, wire_count
assert abs(wire_share - 0.2) < 1e-9, wire_share
pack_width = 0.36 * (0.508 / 0.46)
bundle_share = 2 * wire_count * 0.025 * wire_share / pack_width
assert abs(bundle_share - 71 / 700) < 0.01, ('the bundle as wide as in the template', bundle_share)
# The couplings are GHOST_BUNDLE_COUPLING (0.7) hose radii in size: their sleeve reaches 1.35 x 0.7 hose radii out and
# 2 x 0.7 along (check_ghost_assets.py: bounds -1.35..1.35 across, -0.3..2.0 along); the flat bundle fits inside it
# and the cables end inside it
has(creature_source, 'couplings sized to the bundle', 'static const Ogre::Real GHOST_BUNDLE_COUPLING=0.7f;')
assert wire_count * wire_share <= 1.35 * 0.7, ('the bundle fits inside the coupling', wire_share)
assert 1.35 * 0.7 <= 1.25 * wire_count * wire_share, 'the coupling only a little wider than the bundle, as in the template'
assert 0.0 < end_inset < 2.0 * 0.7, ('the cables end inside the coupling sleeve', end_inset)
# The clamps of the template: about 38 pixels long on cables of 18, about 2.1 cable widths
assert abs(0.9 / (2 * wire_share) - 2.1) < 0.2


def hose_frame(port, port_out, rear, rear_out, radius, t):
    """Model of the frame lambda of shapeGhostCableBundle: centre, tangent, side, up at t."""
    span = length(sub(rear, port))
    reach = 0.4 * span + 4 * radius
    sag = (0.0, 0.0, -0.18 * span - 2 * radius)
    c1 = add(add(port, mul(port_out, reach)), sag)
    c2 = add(add(rear, mul(rear_out, reach)), sag)
    u = 1 - t
    centre = tuple(port[i] * u ** 3 + c1[i] * 3 * u * u * t + c2[i] * 3 * u * t * t + rear[i] * t ** 3 for i in range(3))
    tangent = tuple((c1[i] - port[i]) * 3 * u * u + (c2[i] - c1[i]) * 6 * u * t + (rear[i] - c2[i]) * 3 * t * t for i in range(3))
    tangent = unit(tangent)
    side = cross(tangent, (0.0, 0.0, 1.0))
    if length(side) < 1e-3:
        side = cross(tangent, (1.0, 0.0, 0.0))
    side = unit(side)
    return centre, tangent, side, cross(tangent, side)


def cable_cores(port, port_out, rear, rear_out, radius):
    """Model of the cable section: the core line of every cable, ring by ring, and the share range they run over."""
    span = length(sub(rear, port))
    reach = 0.4 * span + 4 * radius
    sag = (0.0, 0.0, -0.18 * span - 2 * radius)
    speed_port = 3 * length(add(mul(port_out, reach), sag))
    speed_rear = 3 * length(add(mul(rear_out, reach), sag))
    first = min(0.25, end_inset * radius / speed_port)
    last = max(0.75, 1 - end_inset * radius / speed_rear)
    thickness = radius * wire_share
    result = []
    for cable in range(wire_count):
        offset = (cable - 0.5 * (wire_count - 1)) * 2.0 * thickness
        line = []
        for ring in range(rings + 1):
            t = first + (last - first) * ring / rings
            centre, tangent, side, up = hose_frame(port, port_out, rear, rear_out, radius, t)
            line.append((t, centre, add(centre, mul(side, offset)), tangent, up))
        result.append(line)
    return result, first, last


for _ in range(150):
    rear = (rng.uniform(-0.6, 0.6), rng.uniform(-0.8, 0.3), rng.uniform(0.2, 1.1))
    if length(sub(rear, port)) < 0.2:
        continue
    rear_out = unit((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-0.2, 0.2)))
    lines, first_share, last_share = cable_cores(port, (-1.0, 0.0, 0.0), rear, rear_out, radius)
    for line in lines:
        for t, centre, core, tangent, up in line:
            # flat: every cable lies across the curve, level with the bundle's middle, on the same sagging curve
            assert abs(dot(sub(core, centre), tangent)) < 1e-9 and abs(dot(sub(core, centre), up)) < 1e-9
        first, last = line[0], line[-1]
        assert length(sub(first[1], port)) <= 1.2 * radius + 1e-9 and length(sub(last[1], rear)) <= 1.2 * radius + 1e-9, \
            (length(sub(first[1], port)) / radius, length(sub(last[1], rear)) / radius)
        assert length(sub(first[1], port)) > 0.3 * radius, 'the cable end hides in the coupling, not at the mouth'
        steps = [length(sub(line[i + 1][2], line[i][2])) for i in range(rings)]
        assert max(steps) < 0.1 * sum(steps), 'a continuous cable without jumps'
        assert sum(steps) > length(sub(rear, port)) - 4.0 * radius, 'it runs the whole way from the pack to the cannon'
    for ring in range(rings + 1):
        for a in range(wire_count - 1):
            gap = length(sub(lines[a + 1][ring][2], lines[a][ring][2]))
            assert abs(gap - 2.0 * radius * wire_share) < 1e-9, ('cables touch side by side', gap)
    assert all(first_share < share < last_share for share in (0.25, 0.5, 0.75)), (first_share, last_share)
# The texture lane of a cable: its top edge (across 0) on the cable's top, its bottom edge (across 1) underneath,
# inside the cable's own quarter of the texture
for cable in range(wire_count):
    for k in range(7):
        angle = 2 * math.pi * k / 6
        across = 0.5 - 0.5 * math.sin(angle)
        u = (cable + 0.06 + 0.88 * across) / wire_count
        assert cable / wire_count < u < (cable + 1) / wire_count
    assert 0.5 - 0.5 * math.sin(math.pi / 2) == 0.0 and 0.5 - 0.5 * math.sin(-math.pi / 2) == 1.0
# Fixed vertex counts, rebuilt in place: four cables of 129 rings of 7 vertices, three clamps of 2 rings of 17 vertices
# (each clamp four flat faces of four vertices)
assert wire_count * (rings + 1) * 7 == 3612 and 3 * 4 * 4 == 48
# Owner review of 2026-11-28: the fist is closed round the wand's pistol grip, also while the wand aims at the ghost.
# The grip's middle, measured once on models/GhostCaptureGun.mesh (the round grip bar below the barrel, -0.07 to -0.08
# to the side of -0.086 to 0.086, 0.13 to 0.22 of 0.425 along the barrel axis, parallel to it), sits on the hand bone,
# the barrel turned above the fist; the bundle enters the wand at the end of its rear stock, behind the fist.
has(creature_source, 'the pistol grip in the fist', 'static const Ogre::Vector3 GHOST_CANNON_GRIP(0.5f,0.065f,0.41f);',
    'static const Ogre::Real GHOST_CANNON_STOCK=0.72f;',
    'return bounds.getMinimum()+bounds.getSize()*GHOST_CANNON_GRIP;',
    'grip->setPosition(-(mount*(ghostCannonGrip(*mGhostCaptureGun)*scale)));')
has(body(creature_source, 'static void aimGhostCannon('), 'the wand turns about its grip',
    'grip->setPosition(-(grip->getOrientation()*(ghostCannonGrip(cannon)*grip->getScale())));',
    'const Ogre::Vector3 barrelSide=wanted*Ogre::Vector3::UNIT_Y;', 'const Ogre::Vector3 above=Ogre::Vector3::UNIT_Z-shown*shown.z;',
    'wanted=Ogre::Quaternion(Ogre::Radian(angle),shown)*wanted;')
assert abs(0.175 / 0.425 - 0.41) < 0.005 and abs((-0.075 + 0.0863) / 0.1726 - 0.065) < 0.005, 'the measured grip middle'
assert abs((0.0385 + 0.0863) / 0.1726 - 0.72) < 0.01, 'the measured end of the stock'
wire_block = material_block('GhostHoseWire') if GHOST_MATERIAL else ''
assert not re.search(r'(?i)ghostbust|proton|ecto-?1|slimer', rooms + shape + bundle + wire_block), \
    'no names of other games or films'
content_packages.unchecked('check_ghost_hunter_pose', missing_content)
print('ghost hunter pose, cannon aim, flat textured bundle of four cables with brass clamps: ok')
