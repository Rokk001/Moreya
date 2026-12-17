"""Check the moving bow string of the Elf: the key BowDraw, the clip hooks of the clients, the draw cycle (a shot starts
the draw clip at the release, the next arrow is drawn in the wait and held until the next shot), the string that follows
the pulling hand and snaps back, the nocked arrow, the unchanged shot of the server, the bow with its own skeleton that
plays the draw clip in step with the archer and, with content present, the Elf row, the bow meshes with their skeleton
and the bones and clip of the Elf.

A small cl probe runs the draw cycle on the real methods of BowStringVisuals."""
from pathlib import Path
import hashlib
import re
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts'))
import content_packages  # noqa: E402

CHECK = 'check_elf_bow_string'
repo = Path(__file__).resolve().parents[2]

# Fixed expected values, counted once on this branch
# SHA-256 of the bodies of the server shot on origin/main: the launch of the arrow missile and the attack that starts
# it stay exactly as they are, so hit, damage and timing are unchanged
# (counted again on 2026-11-30 after merging the branch with main: main changed the launch since, the bow string still
# leaves it as it is; counted again on 2026-12-17: the Gnoll's thrown javelin changed the launch on main, the bow that
# draws itself leaves it as it is)
MISSILE_LAUNCH_SHA256 = '0b7eab4c5f847836ebe9fbe3017abadddc7a16d6d7c39f8f379ee4c267173573'
USE_ATTACK_SHA256 = '12d7ace1ef4009db4b93bc05634c1a4c9d3909b2e7c824ccb1918598e196d876'
# The cycle constants of BowStringVisuals (game seconds and the largest draw speed)
SHOT_MEMORY = 10.0
HOLD_LIMIT = 3.0
HOLD_MARGIN = 0.15
MAX_DRAW_SPEED = 2.5
SNAP_SECONDS = 0.08
GRIP_SECONDS = 0.12
# The Elf: its row (own block of its stats), its clip Attack1 of 5 clip seconds played at 1.4 clip seconds per game
# second, and the shot interval of its arrow skill (cooldown 3 turns at 1.4 turns per second)
ELF_OWN_BLOCK = 416
BOW_DRAW_CLIP = 'Attack1'
# Measured on the Elf skeleton (Weapon_R in the frame of the bow on Weapon_L): the hand is at the quiver at frame 15
# of 120, closest to the string at frame 39, holds the full draw from frame 81 to 93 and flies off from frame 94; the
# arrow reaches from the hand at full draw over the grip with some overhang
BOW_TAKE = 0.125
BOW_GRIP = 0.325
BOW_HOLD = 0.75
BOW_RELEASE = 0.7833
BOW_ARROW_LENGTH = 0.5
ELF_ROW = 'BowDraw\t%s\t%s\t%s\t%s\t%s\t%s' % (BOW_DRAW_CLIP, BOW_TAKE, BOW_GRIP, BOW_HOLD, BOW_RELEASE,
                                                 BOW_ARROW_LENGTH)
CLIP_LENGTH = 5.0
CLIP_RATE = 1.4
SHOT_INTERVAL = 3.0 / 1.4
# The Elf's own bow ElfBow (the meshes were named Bow before 2026-11-30)
BOW_MESHES = ['ElfBow.mesh', 'ElfBow_common.mesh', 'ElfBow_rare.mesh', 'ElfBow_epic.mesh']
# Since 2026-12-17 the bow has its own skeleton with the draw clip: grip, two bones per limb, two string bones and the
# bone of the drawn arrow (counted once on the exported ElfBow.skeleton)
BOW_SKELETON = 'ElfBow.skeleton'
BOW_BONES = ('Grip', 'LimbU1', 'LimbU2', 'StringU', 'LimbL1', 'LimbL2', 'StringL', 'Arrow')

failures = []


def check(ok, what):
    if not ok:
        failures.append(what)
        print('FAIL: ' + what)


def read(path):
    return (repo / path).read_text(encoding='utf-8').replace('\r\n', '\n')


def function(text, signature):
    """The definition that starts with signature, up to the first closing brace in column 0."""
    start = text.index(signature)
    return text[start:text.index('\n}\n', start) + 3]


def sha(text):
    return hashlib.sha256(text.encode('utf-8')).hexdigest()


# --- CreatureDefinition: parse, write, packet, copy -------------------------------------------------------------
definition_h = read('source/entities/CreatureDefinition.h')
definition = read('source/entities/CreatureDefinition.cpp')
members = (('std::string', 'mBowDrawClip', '""'), ('double', 'mBowDrawTake', '0.0'), ('double', 'mBowDrawGrip', '0.0'),
           ('double', 'mBowDrawHold', '0.0'),
           ('double', 'mBowDrawRelease', '0.0'), ('double', 'mBowArrowLength', '0.0'))
for kind, member, start in members:
    check(definition_h.count('%s %s;' % (kind, member)) == 1, 'member %s declared once' % member)
    check(definition.count('%s(def.%s)' % (member, member)) == 1, 'copy constructor copies %s' % member)
    check(definition.count('os << c->%s;' % member) == 1, 'packet writes %s' % member)
    check(definition.count('is >> c->%s;' % member) == 1, 'packet reads %s' % member)
    check(definition.count('%s (%s),' % (member, start)) == 1, 'constructor starts %s with %s' % (member, start))
packet_out = definition.split('ODPacket& operator<<(ODPacket& os, const CreatureDefinition* c)', 1)[1].split('\n}\n', 1)[0]
packet_in = definition.split('ODPacket& operator>>(ODPacket& is, CreatureDefinition* c)', 1)[1].split('\n}\n', 1)[0]
order_out = [packet_out.index('os << c->%s;' % member) for kind, member, start in members]
order_in = [packet_in.index('is >> c->%s;' % member) for kind, member, start in members]
check(order_out == sorted(order_out) and order_in == sorted(order_in), 'the packet reads BowDraw as it writes it')
check('os << c->mUrgeGrowthPerTurn;\n    os << c->mBowDrawClip;' in packet_out and
      'is >> c->mUrgeGrowthPerTurn;\n    is >> c->mBowDrawClip;' in packet_in,
      'BowDraw follows UrgeGrowthPerTurn in the packet (the ThrownBomb window stays as it is)')
check('inline bool drawsBow() const { return !mBowDrawClip.empty(); }' in definition_h,
      'drawsBow is true exactly when the clip is set')
check('else if (nextParam == "BowDraw")' in definition and
      'defFile >> creatureDef->mBowDrawClip >> creatureDef->mBowDrawTake >> creatureDef->mBowDrawGrip\n'
      '                    >> creatureDef->mBowDrawHold >> creatureDef->mBowDrawRelease >> creatureDef->mBowArrowLength;'
      in definition, 'the parser reads the six values of BowDraw')
check('if(creatureDef->mBowDrawClip == "none")\n                    creatureDef->mBowDrawClip.clear();' in definition,
      'none as the clip means no draw')
check('file << "    BowDraw\\t"' in definition, 'the writer writes BowDraw')

# --- The server shot is unchanged ---------------------------------------------------------------------------------
launch = function(read('source/creatureskill/CreatureSkillMissileLaunch.cpp'), 'bool CreatureSkillMissileLaunch::tryUseFight(')
check(sha(launch) == MISSILE_LAUNCH_SHA256, 'the launch of the arrow missile is the one of origin/main')
creature = read('source/entities/Creature.cpp')
check(sha(function(creature, 'void Creature::useAttack(')) == USE_ATTACK_SHA256,
      'the attack that starts the shot is the one of origin/main')

# --- Clip hooks of the clients -------------------------------------------------------------------------------------
movable_h = read('source/entities/MovableGameEntity.h')
movable = read('source/entities/MovableGameEntity.cpp')
check('virtual void onClientClipStarted()\n    {}' in movable_h, 'the clip start hook does nothing by default')
check('virtual bool advanceClientClip(double clipSeconds, double gameSeconds)\n    { return false; }' in movable_h,
      'the clip hook leaves the clip to the entity by default')
start_clip = function(movable, 'void MovableGameEntity::startAnimationClip(')
check('RenderManager::getSingleton().rrSetObjectAnimationState(this, mPrevAnimationState, mPrevAnimationStateLoop);\n'
      '    if(!getIsOnServerMap())\n        onClientClipStarted();' in start_clip,
      'the clip start hook runs on the clients right after the clip was set')
update = function(movable, 'void MovableGameEntity::update(')
check('if(advanceClientClip(addedTime, static_cast<double>(timeSinceLastFrame) * gameSpeedFactor))' in update and
      update.index('advanceClientClip(') < update.index('getAnimationState()->hasEnded()') <
      update.index('getAnimationState()->addTime('), 'the archer runs its clip before the clip ends or advances')
creature_h = read('source/entities/Creature.h')
check('virtual void onClientClipStarted() override;' in creature_h and
      'virtual bool advanceClientClip(double clipSeconds, double gameSeconds) override;' in creature_h,
      'the creature takes both clip hooks')
check('    BowStringVisuals::clipStarted(*this);' in function(creature, 'void Creature::onClientClipStarted(') and
      'return BowStringVisuals::advanceClip(*this, clipSeconds, gameSeconds);' in
      function(creature, 'bool Creature::advanceClientClip('), 'the creature hooks call BowStringVisuals')
creature_update = function(creature, 'void Creature::update(')
check('if(!getIsOnServerMap())\n        BowStringVisuals::update(*this,' in creature_update,
      'the string and the arrow are shaped every frame on the clients')
check('    if(!getIsOnServerMap())\n        BowStringVisuals::destroy(*this);' in
      function(creature, 'void Creature::destroyMeshLocal('), 'the string and the arrow go with the creature mesh')
check(read('CMakeLists.txt').count('    ${SRC}/render/BowStringVisuals.cpp\n') == 1, 'BowStringVisuals.cpp is built')
weapon_visuals = read('source/render/CreatureWeaponVisuals.cpp')
check('if(creature->getDefinition()->drawsBow())' in weapon_visuals,
      'the timed arrow of the reactions leaves an archer with BowDraw to BowStringVisuals')

# --- BowStringVisuals ----------------------------------------------------------------------------------------------
visuals = read('source/render/BowStringVisuals.cpp')
for name, value in (('SHOT_MEMORY', SHOT_MEMORY), ('HOLD_LIMIT', HOLD_LIMIT), ('HOLD_MARGIN', HOLD_MARGIN),
                    ('MAX_DRAW_SPEED', MAX_DRAW_SPEED), ('SNAP_SECONDS', SNAP_SECONDS),
                    ('GRIP_SECONDS', GRIP_SECONDS)):
    check('const double BowStringVisuals::%s = %r;' % (name, value) in visuals, '%s is %r' % (name, value))
check('const std::string STRING_SUBMESH = "String";' in visuals, 'the string of the bow model is its submesh String')
check('const std::string ARROW_MESH = "ArrowProjectile.mesh";' in visuals, 'the nocked arrow is the flying arrow mesh')
check('const double ARROW_WIDTH_FACTOR = 1.0;' in visuals, 'the nocked arrow keeps the proportions of the mesh')
check('const std::string pullBone = (hand == "L") ? "Weapon_R" : "Weapon_L";' in visuals,
      'the weapon bone of the other hand pulls the string')
update_visuals = function(visuals, 'void BowStringVisuals::update(')
check('stringPart->setVisible(false);' in update_visuals, 'the string of the bow model is hidden')
# A bow with its own skeleton plays the draw clip in step with the archer, before any string, arrow or turn is made
own_draw = function(visuals, 'bool playsOwnDraw(')
check('if(!weapon.hasSkeleton() || !weapon.hasAnimationState(drawClip))' in own_draw and
      'share = bodyState->getTimePosition() / bodyState->getLength();' in own_draw and
      'bowState->setTimePosition(share * bowState->getLength());' in own_draw and
      'showsDrawClip(creature)' in own_draw, 'the own bow clip follows the share of the draw clip, at rest outside it')
check(update_visuals.index('playsOwnDraw(creature, *weapon, definition->getBowDrawClip())') <
      update_visuals.index('Ogre::SubEntity* stringPart = findStringPart(*weapon);'),
      'a bow that draws itself gets no drawn string, arrow or turn')
check('const Ogre::Real behind = (held - rest).dotProduct(archer.mBack);' in update_visuals and
      'held -= archer.mBack * behind;' in update_visuals, 'the string is never pushed in front of its rest line')
check('snapShare(archer.mSinceRelease)' in update_visuals, 'the released string snaps back')
check('gripShare(archer.mSinceGrip)' in update_visuals, 'the gripped string comes to the hand')
check('const double ARROW_REST_SIDE = 0.01;' in visuals, 'the arrow lies on the grip, beside it')
check('const Ogre::Real side = ((nock - rest).dotProduct(archer.mSide) < 0.0f) ? -1.0f : 1.0f;' in visuals,
      'the arrow passes the grip on the side of the pulling hand')
check('const int axis = (size.x >= size.y && size.x >= size.z) ? 0 : ((size.y >= size.z) ? 1 : 2);' in visuals,
      'the string runs along the longest side of its submesh, whatever the axes of the bow model')
check('aimShare(archer.mCycle, timing, clipLength)' in update_visuals and
      'turnOnBone(*weapon, archer, bowTurn);' in update_visuals and
      'turnOnBone(*archer.mString, archer, bowTurn);' in update_visuals,
      'the bow and its string turn upright around the grip while drawn')
orientation = function(visuals, 'Ogre::Quaternion bowOrientation(')
check('up = body.getParentSceneNode()->_getDerivedOrientation().Inverse() * up;' in orientation and
      'target.FromAxes(limb, toHand, limb.crossProduct(toHand));' in orientation,
      'at full aim the limbs stand upright and the string faces the pulling hand')
check('carriesArrow(archer.mCycle, timing, clipLength)' in update_visuals and
      'placeArrow(archer, creature, bowTurn, hand3, inHand);' in update_visuals,
      'the new arrow lies in the pulling hand from the quiver to the string')
check('turnOnBone(*it->second.mWeapon, it->second, it->second.mMountRotation);' in
      function(visuals, 'void BowStringVisuals::destroy('), 'a removed string leaves the bow on its mount')
check('archer.mArrow->setVisible(shown && (holds || carries));' in update_visuals,
      'the arrow is seen only from the quiver to the release')
started = function(visuals, 'void BowStringVisuals::clipStarted(')
check(started.index('startShot(') < started.index('state->setTimePosition('), 'a shot starts the clip at the release')
advance = function(visuals, 'bool BowStringVisuals::advanceClip(')
check('rrSetObjectAnimationState(&creature, EntityAnimation::idle_anim, true);' in advance,
      'without a new shot the archer lowers the bow into the idle clip')

# --- Probe: the draw cycle on the real methods ---------------------------------------------------------------------
methods = ''.join(function(visuals, signature) for signature in (
    'double drawSpeedFor(', 'void BowStringVisuals::startShot(', 'bool BowStringVisuals::stepCycle(',
    'bool BowStringVisuals::followsHand(', 'bool BowStringVisuals::carriesArrow(',
    'double BowStringVisuals::aimShare(', 'double BowStringVisuals::snapShare(',
    'double BowStringVisuals::gripShare('))
constants = '\n'.join(line for line in visuals.split('\n') if line.startswith('const double BowStringVisuals::'))
probe = r'''
#include "render/BowStringVisuals.h"
#include <algorithm>
#include <cmath>
#include <iostream>
static int checks=0,failures=0;
static void check(bool ok,const char* what){++checks;if(!ok){++failures;std::cout<<"FAIL: "<<what<<'\n';}}
typedef BowStringVisuals V;
CONSTANTS
METHODS
//! Runs the cycle at 60 frames per game second for the given game seconds; false when it ended
static bool run(V::Cycle& cycle,const V::Timing& timing,double seconds){
 const double frame=1.0/60.0;bool going=true;
 for(double t=0.0;t<seconds-1e-9&&going;t+=frame)going=V::stepCycle(cycle,timing,@LEN@,@RATE@*frame,frame);
 return going;}
int main(){
 V::Timing timing;timing.mTake=@TAKE@;timing.mGrip=@GRIP@;timing.mHold=@HOLD@;timing.mRelease=@RELEASE@;
 check(0.0<timing.mTake&&timing.mTake<timing.mGrip&&timing.mGrip<timing.mHold&&timing.mHold<timing.mRelease&&
  timing.mRelease<1.0,"the hand takes the arrow, grips, holds and lets go in this order within the clip");
 V::Cycle cycle;
 check(!V::stepCycle(cycle,timing,@LEN@,0.1,0.1),"without a shot there is no cycle");
 V::startShot(cycle,timing,@LEN@);
 check(cycle.mPhase==V::Phase::followThrough&&std::fabs(cycle.mClipTime-@RELEASE@*@LEN@)<1e-12,
  "a shot starts the clip where the hand lets go");
 check(!V::followsHand(cycle,timing,@LEN@),"at the shot the string is free and snaps back");
 check(cycle.mShotInterval==0.0,"the first shot knows no interval");
 const double follow=(1.0-@RELEASE@)*@LEN@/@RATE@;
 run(cycle,timing,follow-0.05);
 check(cycle.mPhase==V::Phase::followThrough,"the follow through plays to the clip end");
 run(cycle,timing,0.1);
 check(cycle.mPhase==V::Phase::draw&&cycle.mClipTime<0.2*@RATE@,"after the clip end the next arrow is drawn from the clip start");
 check(cycle.mDrawSpeed==1.0,"without a known interval the draw runs at the normal rate");
 check(!V::followsHand(cycle,timing,@LEN@),"before the grip the hand does not hold the string");
 check(!V::carriesArrow(cycle,timing,@LEN@)&&V::aimShare(cycle,timing,@LEN@)==0.0,
  "at the clip start the hand has no arrow yet and the bow is on its mount");
 run(cycle,timing,(@TAKE@*@LEN@-cycle.mClipTime)/@RATE@+0.05);
 check(V::carriesArrow(cycle,timing,@LEN@)&&!V::followsHand(cycle,timing,@LEN@),"from the take the hand carries the arrow");
 const double toGrip=@GRIP@*@LEN@/@RATE@-cycle.mClipTime/@RATE@;
 run(cycle,timing,toGrip+0.05);
 check(cycle.mPhase==V::Phase::draw&&V::followsHand(cycle,timing,@LEN@)&&!V::carriesArrow(cycle,timing,@LEN@),
  "from the grip the string follows the hand and the arrow is on it");
 check(V::aimShare(cycle,timing,@LEN@)>0.0&&V::aimShare(cycle,timing,@LEN@)<0.1,"from the grip the bow starts to turn");
 run(cycle,timing,(@HOLD@-@GRIP@)*0.5*@LEN@/@RATE@);
 check(V::aimShare(cycle,timing,@LEN@)==1.0,"halfway to the hold the bow stands upright");
 run(cycle,timing,(@HOLD@-@GRIP@)*0.5*@LEN@/@RATE@);
 check(cycle.mPhase==V::Phase::hold&&std::fabs(cycle.mClipTime-@HOLD@*@LEN@)<1e-12&&V::followsHand(cycle,timing,@LEN@)&&
  V::aimShare(cycle,timing,@LEN@)==1.0,"the string is held fully drawn with the bow upright");
 const double clipAtHold=cycle.mClipTime;run(cycle,timing,1.0);
 check(cycle.mPhase==V::Phase::hold&&cycle.mClipTime==clipAtHold,"the hold keeps the clip at full draw");
 check(!run(cycle,timing,@HOLDLIMIT@)&&cycle.mPhase==V::Phase::off,"without a new shot the archer lowers the bow");
 // Shots at the interval of the Elf: the second shot finds the string fully drawn
 V::Cycle fight;V::startShot(fight,timing,@LEN@);run(fight,timing,@INTERVAL@);
 check(fight.mPhase!=V::Phase::off,"the first interval keeps the cycle going");
 V::startShot(fight,timing,@LEN@);
 check(std::fabs(fight.mShotInterval-@INTERVAL@)<0.02,"the second shot measures the interval between the shots");
 double heldAt=-1.0;const double frame=1.0/60.0;
 for(double t=0.0;t<@INTERVAL@-1e-9;t+=frame){V::stepCycle(fight,timing,@LEN@,@RATE@*frame,frame);
  if(heldAt<0.0&&fight.mPhase==V::Phase::hold)heldAt=t+frame;}
 check(heldAt>0.0&&heldAt<=@INTERVAL@-@MARGIN@+0.02,"the next arrow is drawn and held before the next shot");
 check(fight.mDrawSpeed>1.0&&fight.mDrawSpeed<=@MAXSPEED@,"the draw runs faster to fit between the shots");
 V::startShot(fight,timing,@LEN@);
 check(fight.mPhase==V::Phase::followThrough&&!V::followsHand(fight,timing,@LEN@)&&V::aimShare(fight,timing,@LEN@)==1.0,
  "the next shot releases the held string from the upright bow");
 run(fight,timing,(1.0-@RELEASE@)*@LEN@/@RATE@-0.02);
 check(V::aimShare(fight,timing,@LEN@)<0.01,"over the follow through the bow turns back onto its mount");
 // A long wait between shots: the draw keeps its normal rate
 V::Cycle slow;slow.mSinceShot=0.0;slow.mShotInterval=0.0;V::startShot(slow,timing,@LEN@);run(slow,timing,6.0);
 V::startShot(slow,timing,@LEN@);run(slow,timing,follow+0.05);
 check(slow.mPhase==V::Phase::draw&&slow.mDrawSpeed==1.0,"a slow archer draws at the normal rate");
 check(V::snapShare(0.0)==1.0&&V::snapShare(@SNAP@)==0.0&&V::snapShare(1.0)==0.0,"the string snaps back within its time");
 check(V::snapShare(@SNAP@*0.25)>V::snapShare(@SNAP@*0.5)&&V::snapShare(@SNAP@*0.5)>V::snapShare(@SNAP@*0.75),
  "the snap runs straight back");
 check(V::gripShare(0.0)==0.0&&V::gripShare(@GRIPSECONDS@)==1.0&&V::gripShare(@GRIPSECONDS@*0.5)==0.5,
  "the gripped string comes to the hand within its time");
 std::cout<<"CHECKS="<<checks<<" FAILURES="<<failures<<'\n';return failures?1:0;
}
'''.replace('CONSTANTS', constants).replace('METHODS', methods)
for key, value in (('@LEN@', CLIP_LENGTH), ('@RATE@', CLIP_RATE), ('@TAKE@', BOW_TAKE), ('@GRIP@', BOW_GRIP),
                   ('@HOLD@', BOW_HOLD),
                   ('@RELEASE@', BOW_RELEASE), ('@HOLDLIMIT@', HOLD_LIMIT), ('@INTERVAL@', SHOT_INTERVAL),
                   ('@MARGIN@', HOLD_MARGIN), ('@MAXSPEED@', MAX_DRAW_SPEED), ('@SNAP@', SNAP_SECONDS),
                   ('@GRIPSECONDS@', GRIP_SECONDS)):
    probe = probe.replace(key, repr(value))


def phase(name, seconds):
    print('ODP_TEST_PHASE {"name":"%s","seconds":%.3f}' % (name, seconds))


with tempfile.TemporaryDirectory(prefix='odp-elf-bow-') as directory:
    work = Path(directory)
    (work / 'probe.cpp').write_text(probe, encoding='utf-8')
    started = time.monotonic()
    compiled = subprocess.run(['cl', '/nologo', '/EHsc', '/MD', '/std:c++17', '/I', str(repo / 'source'), 'probe.cpp',
                               '/Feprobe.exe'], cwd=work, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    phase('compile', time.monotonic() - started)
    if compiled.returncode != 0:
        print(compiled.stdout)
        check(False, 'the probe compiles')
    else:
        started = time.monotonic()
        ran = subprocess.run([str(work / 'probe.exe')], cwd=work, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                             text=True)
        phase('probe', time.monotonic() - started)
        print(ran.stdout.strip())
        check(ran.returncode == 0, 'the probe passes')

# --- Content: the Elf row, the bow meshes, the arrow and the Elf ---------------------------------------------------
if not content_packages.has_content(repo):
    content_packages.unchecked(CHECK, ['Elf row BowDraw', 'String submesh of the bows', 'Elf bones and clip'])
else:
    own = content_packages.data_file(repo, 'config/creatures.own.cfg')
    own_text = Path(own).read_text(encoding='utf-8').replace('\r\n', '\n')
    block = own_text.split('#@own %d\n' % ELF_OWN_BLOCK, 1)[1].split('\n#@own ', 1)[0]
    rows = [line.strip() for line in own_text.split('\n') if line.strip().startswith('BowDraw')]
    check(rows == [ELF_ROW], 'exactly one creature row BowDraw in the content, %r' % ELF_ROW)
    check(('    ' + ELF_ROW) in block.split('\n'), 'the row is in own block %d' % ELF_OWN_BLOCK)
    public_rows = read('config/creatures.cfg').split('#@own %d\n' % ELF_OWN_BLOCK, 1)[0]
    names = re.findall(r'^\s*Name\s+(\S+)', public_rows, re.M)
    check(bool(names) and names[-1] == 'Elf', 'own block %d belongs to the Elf' % ELF_OWN_BLOCK)
    roots = content_packages.packages(repo)
    if 'equipment' in roots:
        for mesh in BOW_MESHES + ['ArrowProjectile.mesh']:
            check((Path(roots['equipment']) / 'models' / mesh).is_file(), 'content file equipment/models/%s' % mesh)
        for mesh in BOW_MESHES:
            path = Path(roots['equipment']) / 'models' / mesh
            # The Elf's bow draws itself: each quality mesh links the bow skeleton that carries the draw clip
            check(path.is_file() and (BOW_SKELETON.encode('ascii') in path.read_bytes()),
                  '%s links %s' % (mesh, BOW_SKELETON))
        bow_skeleton = Path(roots['equipment']) / 'models' / BOW_SKELETON
        check(bow_skeleton.is_file(), 'content file equipment/models/%s' % BOW_SKELETON)
        if bow_skeleton.is_file():
            data = bow_skeleton.read_bytes()
            for name in BOW_BONES + (BOW_DRAW_CLIP,):
                check(name.encode('ascii') in data, '%s has %s' % (BOW_SKELETON, name))
    else:
        check(False, 'the content package equipment is there')
    if 'creatures' in roots:
        skeleton = (Path(roots['creatures']) / 'models/Elf.skeleton').read_bytes()
        for name in (b'Weapon_L', b'Weapon_R', BOW_DRAW_CLIP.encode('ascii')):
            check(name in skeleton, 'the Elf skeleton has %s' % name.decode('ascii'))

if failures:
    print('%s: %d failure(s)' % (CHECK, len(failures)))
    raise SystemExit(1)
print('%s: ok' % CHECK)
