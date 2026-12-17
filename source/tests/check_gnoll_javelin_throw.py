"""Check the thrown javelin of the Gnoll: the key ThrownJavelin, the javelin missile that stays in the hand on the server
for its hold turns and hits after the release, the hand that shows the javelin only from the grip to the release, and,
with content present, the Gnoll row.

A small cl probe runs the hand, release and flight rules on the real static methods of MissileJavelin."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts'))
import content_packages  # noqa: E402

CHECK = 'check_gnoll_javelin_throw'
repo = Path(__file__).resolve().parents[2]

# Fixed expected values, counted once on this branch
# The Gnoll attack clip Attack1 lasts 3 s (72 frames at 24 per second); the hand takes the javelin from the quiver at
# frame 16 (share 16/72 = 0.2222) and lets it go at frame 54 (share 0.75). A clip second passes in one turn at the
# normal speed, so the release comes 2.25 turns after the attack starts; the server keeps the javelin 3 turns in the
# hand, so the hit comes after the release.
GNOLL_ROW = 'ThrownJavelin\tGnollJavelinThrown\tGnollJavelin\t0.2222\t0.75\t3'
GRIP_SHARE = 0.2222
RELEASE_SHARE = 0.75
HOLD_TURNS = 3
CLIP_TURNS = 3.0
MIN_FLIGHT_TURNS = 0.15
HAND_BONE = 'Weapon_R'
# The Gnoll's MissileLaunch row: range 7 tiles, speed 3 tiles per turn, mesh GnollJavelinThrown
GNOLL_RANGE = 7
GNOLL_SPEED = 3
MISSILE_TYPES = ['oneHit', 'boulder', 'blast', 'stone', 'skillBomb', 'thrownJavelin']
DEFINITION_MEMBERS = ['mThrownJavelinMesh', 'mThrownJavelinMaterial', 'mThrownJavelinGrip', 'mThrownJavelinRelease',
                      'mThrownJavelinHoldTurns']

failures = []


def check(ok, what):
    if not ok:
        failures.append(what)
        print('FAIL: ' + what)


def read(path):
    return (repo / path).read_text(encoding='utf-8').replace('\r\n', '\n')


def function(text, signature, rename=None):
    """The definition that starts with signature, up to the first closing brace in column 0."""
    start = text.index(signature)
    body = text[start:text.index('\n}\n', start) + 3]
    if rename is not None:
        body = body.replace(rename[0], rename[1])
    return body


# --- CreatureDefinition: parse, write, packet, copy -------------------------------------------------------------
definition_h = read('source/entities/CreatureDefinition.h')
definition = read('source/entities/CreatureDefinition.cpp')
for member in DEFINITION_MEMBERS:
    check(len(re.findall(r'^    (?:std::string|double|uint32_t) %s;$' % member, definition_h, re.M)) == 1,
          'member %s declared once' % member)
    check(definition.count('%s(def.%s)' % (member, member)) == 1, 'copy constructor copies %s' % member)
    check(definition.count('os << c->%s;' % member) == 1, 'packet writes %s' % member)
    check(definition.count('is >> c->%s;' % member) == 1, 'packet reads %s' % member)
check('inline bool throwsJavelin() const { return !mThrownJavelinMesh.empty(); }' in definition_h,
      'throwsJavelin is true exactly when the mesh is set')
packet_out = definition.split('ODPacket& operator<<(ODPacket& os, const CreatureDefinition* c)', 1)[1].split('\n}\n', 1)[0]
packet_in = definition.split('ODPacket& operator>>(ODPacket& is, CreatureDefinition* c)', 1)[1].split('\n}\n', 1)[0]
order_out = [line.strip()[len('os << c->'):-1] for line in packet_out.split('\n') if line.strip().startswith('os << c->')]
order_in = [line.strip()[len('is >> c->'):-1] for line in packet_in.split('\n') if line.strip().startswith('is >> c->')]
for order, what in ((order_out, 'writes'), (order_in, 'reads')):
    start = order.index('mBowArrowLength')
    check(order[start + 1:start + 1 + len(DEFINITION_MEMBERS)] == DEFINITION_MEMBERS,
          'the packet %s the javelin values right after the bow values' % what)
check('nextParam == "ThrownJavelin"' in definition and
      '>> creatureDef->mThrownJavelinHoldTurns;' in definition, 'the key ThrownJavelin is read')
check('file << "    ThrownJavelin\\t"' in definition, 'the key ThrownJavelin is written')

# --- Missile type, factory and source list -----------------------------------------------------------------------
missile_h = read('source/entities/MissileObject.h')
enum_text = missile_h.split('enum class MissileObjectType\n{', 1)[1].split('};', 1)[0]
enum_names = [line.strip().rstrip(',') for line in enum_text.split('\n')
              if line.strip() and not line.strip().startswith('//')]
check(enum_names == MISSILE_TYPES, 'missile types %s, the javelin appended last' % MISSILE_TYPES)
missile = read('source/entities/MissileObject.cpp')
check(missile.count('case MissileObjectType::thrownJavelin:') == 2, 'stream and packet branch for the javelin')
check('obj = MissileJavelin::getMissileJavelinFromStream(gameMap, is);' in missile and
      'obj = MissileJavelin::getMissileJavelinFromPacket(gameMap, is);' in missile, 'branches create the javelin')
check('    ${SRC}/entities/MissileBomb.cpp\n    ${SRC}/entities/MissileJavelin.cpp\n' in read('CMakeLists.txt'),
      'MissileJavelin.cpp in the source list next to MissileBomb.cpp')

# --- The launch skill creates the javelin --------------------------------------------------------------------------
launch = read('source/creatureskill/CreatureSkillMissileLaunch.cpp')
create = function(launch, 'MissileOneHit* CreatureSkillMissileLaunch::createMissile(')
check('definition->throwsJavelin() && (definition->getThrownJavelinMesh() == mMissileMesh)' in create,
      'only the shot with the javelin mesh of a type with ThrownJavelin is a javelin')
check('sLaunchingExtraTargets ? std::string() :' in create, 'an extra shot leaves the javelin of the hand alone')
check(create.count('new MissileJavelin(') == 1 and create.count('new MissileOneHit(') == 1,
      'one javelin branch, every other shot stays a one hit missile')
check('class MissileJavelin: public MissileOneHit' in read('source/entities/MissileJavelin.h'),
      'the javelin hurts like a one hit missile')

# --- Server: hold, thrower, aim; client: hand, release, flight ----------------------------------------------------
javelin = read('source/entities/MissileJavelin.cpp')
upkeep = function(javelin, 'void MissileJavelin::doUpkeep(')
check('if(mHoldTurns > 0)' in upkeep and '--mHoldTurns;' in upkeep, 'the javelin stays in the hand for the hold turns')
check('!thrower->isAlive() || !thrower->getIsOnMap()' in upkeep and 'deleteYourself();' in upkeep,
      'a thrower that falls or leaves the map before the throw throws nothing')
check('if(!mAimed)' in upkeep and 'setDirection(direction);' in upkeep, 'the javelin is aimed once when the hold ends')
check(upkeep.rstrip().endswith('MissileOneHit::doUpkeep();\n}'), 'then it flies and hurts like every one hit missile')
client = function(javelin, 'void MissileJavelin::update(')
check('MissileOneHit::update(timeSinceLastFrame);' in client.split('if(getIsOnServerMap())', 1)[1][:120],
      'the server moves the javelin like every missile')
check('showHand(handShownAt(clipShare, mClipStarted, mGripShare, mReleaseShare));' in client,
      'the hand follows the grip and the release of the attack clip')
check('returnHand();' in client and '(clipShare < mLastClipShare)' in client,
      'the hand gets its javelin back when the attack clip is over or starts again')
mesh = function(javelin, 'void MissileJavelin::createMeshLocal(')
check('rrSetEntityNodeVisible(*this, false);' in mesh and 'sHandHolders[mThrowerName] = this;' in mesh,
      'the flying javelin is hidden until the release and the last javelin holds the hand')
release = function(javelin, 'void MissileJavelin::release(')
check('rrGetCreatureBonePosition(*thrower, HAND_BONE, *this, mReleasePosition);' in release and
      'rrSetEntityNodeVisible(*this, true);' in release, 'the javelin leaves the hand bone at the release')
check('const std::string MissileJavelin::HAND_BONE = "%s";' % HAND_BONE in javelin, 'the javelin is held at ' + HAND_BONE)
check('const double MissileJavelin::MIN_FLIGHT_TURNS = %s;' % MIN_FLIGHT_TURNS in javelin,
      'the flight takes at least %s turns' % MIN_FLIGHT_TURNS)
destroy = function(javelin, 'void MissileJavelin::destroyMeshLocal(')
check('returnHand();' in destroy, 'a removed javelin gives the hand back')

# --- Probe of the hand, release and flight rules --------------------------------------------------------------------
methods = ''.join(function(javelin, signature, ('MissileJavelin::', 'ProbeJavelin::')) for signature in (
    'bool MissileJavelin::handShownAt(', 'bool MissileJavelin::releasedAt(', 'double MissileJavelin::flightSeconds('))
probe = r'''#include <algorithm>
#include <cmath>
#include <iostream>
static int checks=0,failures=0;
static void check(bool ok,const char* what){++checks;if(!ok){++failures;std::cout<<"PROBE FAIL: "<<what<<'\n';}}
struct ProbeJavelin{
 static const double MIN_FLIGHT_TURNS;
 static bool handShownAt(double clipShare, bool clipStarted, double gripShare, double releaseShare);
 static bool releasedAt(double clipShare, bool clipStarted, double releaseShare, double seconds, double holdTurns, double turnSeconds);
 static double flightSeconds(double releaseSeconds, double holdTurns, double distance, double speed, double turnSeconds);
};
const double ProbeJavelin::MIN_FLIGHT_TURNS=@MINFLIGHT@;
METHODS
int main(){
 const double grip=@GRIP@,release=@RELEASE@,hold=@HOLD@,turn=1.0,speed=@SPEED@;
 check(ProbeJavelin::handShownAt(-1.0,false,grip,release),"without an attack clip the hand holds its javelin");
 check(!ProbeJavelin::handShownAt(0.0,true,grip,release)&&!ProbeJavelin::handShownAt(grip-0.001,true,grip,release),"before the grip the hand is empty");
 check(ProbeJavelin::handShownAt(grip,true,grip,release)&&ProbeJavelin::handShownAt(release-0.001,true,grip,release),"from the grip to the release the hand holds the javelin");
 check(!ProbeJavelin::handShownAt(release,true,grip,release)&&!ProbeJavelin::handShownAt(1.0,true,grip,release),"after the release the hand is empty");
 check(!ProbeJavelin::handShownAt(0.9,false,grip,release),"the end of the attack clip before shows no javelin");
 check(!ProbeJavelin::releasedAt(release-0.001,true,release,0.0,hold,turn)&&ProbeJavelin::releasedAt(release,true,release,0.0,hold,turn),"the javelin leaves the hand at the release of the clip");
 check(!ProbeJavelin::releasedAt(0.9,false,release,0.0,hold,turn),"the attack clip before does not release the javelin");
 const double latest=(hold-@MINFLIGHT@)*turn;
 check(!ProbeJavelin::releasedAt(-1.0,false,release,latest-0.001,hold,turn)&&ProbeJavelin::releasedAt(-1.0,false,release,latest,hold,turn),"without the clip the javelin leaves the hand at the latest release");
 const double clipRelease=release*@CLIPTURNS@*turn;
 check(clipRelease<latest,"at the normal clip speed the release of the clip comes before the latest release");
 check(std::fabs(ProbeJavelin::flightSeconds(clipRelease,hold,2.0,speed,turn)-(hold*turn-clipRelease))<1e-9,"a target within one speed is hit when the hold ends");
 check(std::fabs(ProbeJavelin::flightSeconds(clipRelease,hold,5.0,speed,turn)-((hold+1.0)*turn-clipRelease))<1e-9,"a target further away is hit one turn later per speed of tiles");
 check(std::fabs(ProbeJavelin::flightSeconds(latest+0.1,hold,0.5,speed,turn)-@MINFLIGHT@*turn)<1e-9,"the flight takes at least its minimum");
 for(double distance=0.0;distance<=@RANGE@;distance+=0.25)
  check(clipRelease+ProbeJavelin::flightSeconds(clipRelease,hold,distance,speed,turn)>=hold*turn,"the javelin reaches the target not before the server lets it hit");
 std::cout<<"CHECKS="<<checks<<" FAILURES="<<failures<<'\n';return failures?1:0;
}
'''.replace('METHODS', methods)
probe = probe.replace('@GRIP@', repr(GRIP_SHARE)).replace('@RELEASE@', repr(RELEASE_SHARE))
probe = probe.replace('@HOLD@', '%d.0' % HOLD_TURNS).replace('@SPEED@', '%d.0' % GNOLL_SPEED)
probe = probe.replace('@MINFLIGHT@', repr(MIN_FLIGHT_TURNS)).replace('@CLIPTURNS@', repr(CLIP_TURNS))
probe = probe.replace('@RANGE@', '%d.0' % GNOLL_RANGE)


def phase(name, seconds):
    print('ODP_TEST_PHASE {"name":"%s","seconds":%.3f}' % (name, seconds))


with tempfile.TemporaryDirectory(prefix='odp-gnoll-javelin-') as directory:
    work = Path(directory)
    (work / 'probe.cpp').write_text(probe, encoding='utf-8')
    started = time.monotonic()
    compiled = subprocess.run(['cl', '/nologo', '/EHsc', '/MD', 'probe.cpp', '/Feprobe.exe'], cwd=work,
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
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

# --- Content: the Gnoll row and its MissileLaunch row -------------------------------------------------------------
if not content_packages.has_content(repo):
    content_packages.unchecked(CHECK, ['Gnoll row ThrownJavelin', 'Gnoll MissileLaunch row'])
else:
    own = content_packages.data_file(repo, 'config/creatures.own.cfg')
    own_text = Path(own).read_text(encoding='utf-8').replace('\r\n', '\n')
    rows = [line.strip() for line in own_text.split('\n') if line.strip().startswith('ThrownJavelin')]
    check(rows == [GNOLL_ROW], 'exactly one creature row ThrownJavelin in the content, %r' % GNOLL_ROW)
    gnoll = own_text.split('    Name\tGnoll\n', 1)[1].split('[/CreatureSkills]', 1)[0]
    check(('    ' + GNOLL_ROW) in gnoll.split('\n'), 'the row is in the Gnoll block')
    launch_rows = [line.split() for line in gnoll.split('\n') if line.strip().startswith('MissileLaunch')]
    check(len(launch_rows) == 1 and launch_rows[0][6] == 'GnollJavelinThrown' and
          launch_rows[0][3] == str(GNOLL_RANGE) and launch_rows[0][8] == str(GNOLL_SPEED),
          'the Gnoll throws GnollJavelinThrown over %d tiles at %d tiles per turn' % (GNOLL_RANGE, GNOLL_SPEED))

if failures:
    print('%s: %d failure(s)' % (CHECK, len(failures)))
    sys.exit(1)
print('%s: ok' % CHECK)
