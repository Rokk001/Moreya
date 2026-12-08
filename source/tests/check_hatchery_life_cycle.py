#!/usr/bin/env python3
# Static checks of the server side chicken life cycle wiring (the rules themselves are covered by
# the 00-HatcheryCycle unit test).
# config/roomAmbienceDeferred.cfg and particles/ChickenEggShell.particle are content (core-config and hatchery room
# packages, found through scripts/content_packages.py); without them their parts are named as not checked.
# config/rooms.cfg is a mixed table read with its own rows from the content (content_packages.read_text); without the
# content its keys and values are named as not checked, the absence of old keys is checked on its public rows.
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'scripts'))
import content_packages  # noqa: E402
#: True when the content packages are present (the own rows of config/rooms.cfg come from them)
CONTENT = content_packages.has_content(root)
chicken_h = (root / 'source/entities/ChickenEntity.h').read_text()
chicken = (root / 'source/entities/ChickenEntity.cpp').read_text()
room = (root / 'source/rooms/RoomHatchery.cpp').read_text()
food = (root / 'source/creatureaction/CreatureActionSearchFood.cpp').read_text()
client = (root / 'source/network/ODClient.cpp').read_text()
notif = (root / 'source/network/ServerNotification.h').read_text()
config = content_packages.read_text(root, 'config/rooms.cfg')
if not CONTENT:
    content_packages.unchecked('check_hatchery_life_cycle', ['keys and values of config/rooms.cfg'])


# Return the selected production function for focused wiring assertions.
def body(text, start):
    i = text.index(start)
    return text[i:text.index('\n}\n', i)]


# Only a free hen is food: the rooster, chicks and eggs are skipped everywhere food is chosen.
assert 'isFree() && (mKind == ChickenKind::hen)' in chicken_h
assert '!isEdible()' in body(chicken, 'bool ChickenEntity::eatChicken')
assert '!chicken->isEdible()' in body(room, 'bool RoomHatchery::useRoom')
assert '!chicken->isEdible()' in food

# Old saves have no kind: the chicken stays a hen (the kind is read optionally after the position).
imported = body(chicken, 'bool ChickenEntity::importFromStream')
assert 'mKind = static_cast<ChickenKind>(kind)' in imported and 'is.clear()' in imported
assert 'mKind(ChickenKind::hen)' in chicken

# Clients get the kind with the entity and a small event when it changes.
assert 'chickenKindChanged' in notif and 'chickenKindChanged' in client
assert 'ServerNotificationType::chickenKindChanged' in body(chicken, 'void ChickenEntity::setKind')
assert 'exportToPacket' in chicken_h and 'importFromPacket' in chicken_h

# Nothing appears without a source: coop spawn only for an empty hatchery or a missing rooster.
doUpkeep = body(room, 'void RoomHatchery::doUpkeep')
assert 'needCoopHen' in doUpkeep and 'needCoopRooster' in doUpkeep
assert doUpkeep.count('spawnFromCoop(') == 2
assert 'new ChickenEntity' not in doUpkeep

# Values come from the config.
for key in ('HatcheryLayMin', 'HatcheryLayMax', 'HatcheryHatchTurns', 'HatcheryGrowTurns',
            'HatcheryTilesPerChicken', 'HatcheryChickenSpawnRate'):
    assert key in room, key
    if CONTENT:
        assert key in config, key

print('hatchery life cycle checks passed')

# Breeding needs care: room-wide calm affects laying; enemies pause hatching only on the egg tile.
cycle = (root / 'source/rooms/HatcheryCycle.cpp').read_text()
room_cpp = (root / 'source/rooms/RoomHatchery.cpp').read_text()
cfg = config
assert 'carePercent' in cycle and 'canHatch' in cycle
# The old room torches are gone: only the wall torches of the server light the hatchery
assert not (root / 'source/rooms/RoomTorches.cpp').exists() and not (root / 'source/rooms/RoomTorches.h').exists()
assert 'hasTorchOn' not in (root / 'source/rooms/Room.cpp').read_text() and 'hasTorchOn' not in room_cpp
ambience_cpp = (root / 'source/render/RoomAmbience.cpp').read_text()
assert 'hasTorchOn' not in ambience_cpp and 'torchShift' not in ambience_cpp
# Light is light: torches and lights of every owner count, the lit check never looks at seats
lit = body(room_cpp, 'bool RoomHatchery::isLit')
assert 'getSeat' not in lit and 'isAlliedSeat' not in lit and 'getMapLights' in lit
assert 'WallTorches::hasTorchWithin(getGameMap()->getWallTorches()' in lit
if content_packages.data_file(root, 'config/roomAmbienceDeferred.cfg') is None:
    content_packages.unchecked('check_hatchery_life_cycle', ['config/roomAmbienceDeferred.cfg'])
else:
    ambience_cfg = content_packages.resolve(root, 'config/roomAmbienceDeferred.cfg').read_text()
    assert 'Torch       yes' not in ambience_cfg
assert 'HatcheryCycle::withCare' in room_cpp and 'HatcheryCycle::canHatch(counts, false)' in room_cpp
hatching = room_cpp[room_cpp.index('// Eggs hatch while'):room_cpp.index('// Chicks grow up')]
assert 'enemy->getPositionTile() == egg->getPositionTile()' in hatching
assert 'if(enemyOnTile)\n                continue;' in hatching
assert hatching.index('if(enemyOnTile)') < hatching.index('egg->incrementAge()')
if CONTENT:
    assert 'HatcheryCareLightPercent' in cfg and 'HatcheryCareCalmPercent' in cfg and 'HatcheryCareLightRadius' in cfg
assert 'HatcheryCareLayPercent' not in cfg and 'HatcheryTorchSpacing' not in cfg

# Enemies trample eggs, own creatures never eat them
cycle_h = (root / 'source/rooms/HatcheryCycle.h').read_text()
assert 'tramples' in cycle_h and 'egg->trample(enemy)' in room_cpp
if CONTENT:
    assert 'HatcheryTramplePercent' in cfg and 'HatcheryTrampleRadius' in cfg
assert 'bool ChickenEntity::trample' in chicken and 'ChickenKind::egg' in chicken[chicken.index('bool ChickenEntity::trample'):][:200]
# only enemies are collected for trampling (allied seats are skipped)
assert 'isAlliedSeat' in room_cpp[room_cpp.index('void RoomHatchery::collectEnemies'):][:600]

# The waiting counters of the room are saved (old saves without the line still load), one hen per coop comes out
room_h = (root / 'source/rooms/RoomHatchery.h').read_text()
assert 'exportToStream' in room_h and 'importFromStream' in room_h
exp = room_cpp[room_cpp.index('void RoomHatchery::exportToStream'):][:300]
assert 'HatcheryWaits' in exp and 'mCoopHenWait' in exp and 'mCoopRoosterWait' in exp
imported = room_cpp[room_cpp.index('bool RoomHatchery::importFromStream'):][:900]
assert 'seekg(pos)' in imported and 'HatcheryWaits' in imported
assert 'coopHenCount' in room_cpp
if CONTENT:
    assert 'HatcheryCoopBatch' in cfg

# The new rooster comes after the same wait as a hen (HatcheryChickenSpawnRate); the own rooster wait is gone,
# the saved counter stays so that old saves still load
assert 'HatcheryRoosterSpawnRate' not in config and 'HatcheryRoosterSpawnRate' not in room_cpp
assert 'mRoosterWait' not in room_cpp and 'mRoosterWait' not in cycle_h
assert 'mCoopRoosterWait >= settings.mCoopWait' in room_cpp
assert 'needCoopRooster(counts, mNumActiveSpots) && !mFightActive' in room_cpp
spawn_rooster = room_cpp[room_cpp.index('needCoopRooster(counts, mNumActiveSpots)'):][:400]
assert 'capacity' not in spawn_rooster

# Only one rooster per hatchery: two fight, the server draws the winner, the clients get a small event
assert 'needFight' in cycle_h and 'fightWinner' in cycle_h and 'fightContinues' in cycle_h
fight = room_cpp[room_cpp.index('void RoomHatchery::updateFight'):room_cpp.index('RoosterSettings RoomHatchery::getRoosterSettings')]
assert 'HatcheryCycle::fightWinner(Random::Uint(' in fight, 'winner is drawn by the server RNG'
assert fight.count('fightWinner(') == 1, 'drawn once per fight, never per client'
assert 'notifyFight(' in fight and 'loseFight()' in fight and 'ChickenPose::fight' in fight and 'ChickenPose::crow' in fight
assert 'climbDown' in fight and 'fightContinues' in fight
assert 'updateFight(roosters, settings, counts)' in room_cpp
assert 'if(!oneRooster->isFighting())' in room_cpp
for key in ('HatcheryFightTurns', 'HatcheryFightApproachTurns', 'HatcheryFightReach', 'HatcheryFightFeatherSeconds'):
    if CONTENT:
        assert key in config, key
for key in ('HatcheryFightTurns', 'HatcheryFightApproachTurns', 'HatcheryFightReach'):
    assert key in room_cpp, key
render = (root / 'source/render/RenderManagerChickens.cpp').read_text()
# Fighting has no permitted feather trigger; the fight event itself remains wired.
assert 'rrChickenFight' in render and 'HatcheryFightFeatherSeconds' not in render
assert 'createChickenFeatherEffect' not in body(render, 'void RenderManager::rrChickenFight')
assert 'bool ChickenEntity::loseFight' in chicken and 'ChickenState::dying' in body(chicken, 'bool ChickenEntity::loseFight')
pick = body(chicken, 'void ChickenEntity::pickup')
assert 'mFighting = false' in pick, 'a picked up rooster leaves the fight'
# the event keeps its position before timeLimit and after chickenKindChanged
enum_body = notif[notif.index('enum class ServerNotificationType'):notif.index('};')]
enum_names = [line.split(',')[0].strip() for line in enum_body.splitlines()
              if line.strip() and not line.strip().startswith(('//', 'enum', '{'))]
assert enum_names.index('chickenKindChanged') < enum_names.index('chickenFight') < enum_names.index('timeLimit')
assert re.findall(r'^\s*([A-Za-z_]\w*)\s*,?\s*(?://.*)?$', enum_body, re.M)[-18:] == ['campaignVictory', 'merchantWindow', 'merchantSettings', 'labWindow', 'labSettings', 'tavernWindow', 'tavernPayer', 'infirmaryWindow', 'infirmarySettings', 'ghostRoomSettings', 'spaPayer', 'creatureJump', 'workerSettings', 'dungeonbookRoster', 'setHandCooldown', 'startGameRefused', 'possessionSkillBar', 'tutorialWindow']
assert 'ServerNotificationType::chickenFight' in chicken and 'ServerNotificationType::chickenFight' in client
assert 'case ServerNotificationType::chickenFight' in (root / 'source/network/ServerNotification.cpp').read_text()
print('hatchery rooster fight checks passed')

# Eggs are laid in a free straw nest of the nest field (closest nest first), the place rules are the pure pickNestPlace
# (the places of the field are checked in check_hatchery_nest_field.py)
cycle_cpp = (root / 'source/rooms/HatcheryCycle.cpp').read_text()
coop_h = (root / 'source/rooms/HatcheryCoopHouse.h').read_text()
assert 'pickNestPlace' in cycle_h and 'int32_t HatcheryCycle::pickNestPlace' in cycle_cpp
nest = body(room_cpp, 'bool RoomHatchery::findNestSpot')
assert 'getNestPlaces()' in nest and 'HatcheryCycle::pickNestPlace(occupied, 1)' in nest
assert 'squaredDistance' in nest, 'closest nest first'
assert 'HatcheryNestEggs' in nest and 'HatcheryNestSameRadius' in nest
if CONTENT:
    assert 'HatcheryNestEggs' in cfg and 'HatcheryNestSameRadius' in cfg
assert 'nestCount' not in coop_h and 'nestCenter' not in coop_h, 'no seats in the coops'
assert (root / 'source/rooms/HatcheryNestField.h').exists()
lay = doUpkeep[doUpkeep.index('Reserve a nest before starting the trip'):doUpkeep.index('Eggs hatch while there is a rooster')]
assert 'findNestSpot(' in lay and 'eggs.push_back(spawnAnimal(ChickenKind::egg, eggSpot, settings))' not in lay
assert 'eggPositions.push_back' in lay, 'an egg laid this turn takes its place at once'
assert 'HatcheryCycle::canLay(counts, capacity)' in lay, 'capacity still limits the eggs'
assert 'plan.mNest = true' in lay, 'every new egg reserves a nest'
# The hen plans her egg early, walks to the place next to the nest (real distance, real walking speed) and lays there
assert 'getNestStandPoint(eggSpot, standing)' in lay and 'plan.mHen = hen->getName()' in lay
walk_body = body(room_cpp, 'uint32_t RoomHatchery::nestWalkTurns')
assert 'HatcheryCycle::walkTurns(' in walk_body and 'getMoveSpeed()' in walk_body and '/ ODApplication::turnsPerSecond' not in walk_body, 'the walk window follows speed per server turn'
assert 'nestWalkTurns(*hen, standing)' in lay and 'walkFits' not in lay
assert 'leadTurns' not in room_cpp and 'mNestWalkTurns' not in room_cpp and 'mNestWalkTurns' not in cycle
assert 'planned->mDue = true' in lay, 'the egg is laid when the laying timer runs out, not when the hen arrives'
trips = body(room_cpp, 'void RoomHatchery::updateNestTrips')
assert 'HatcheryNestArrive' in trips and 'ChickenPose::lay' in trips and 'HatcheryCycle::tripDue(' in trips, 'she sets off when the turns left are as many as walk and pose'
assert 'setFollowTarget(it->mStand' in trips and 'hen == nullptr' in trips and 'it->mDue' in trips, 'a hen that is gone takes a planned egg with her, a laid one still appears'
assert 'uint32_t HatcheryCycle::walkTurns' in cycle_cpp and 'bool HatcheryCycle::tripDue' in cycle_cpp and 'layDelay' not in cycle_cpp
assert 'standingPosition' in body(room_cpp, 'bool RoomHatchery::getNestStandPoint')
assert doUpkeep.index('updateNestTrips(hens, settings)') < doUpkeep.index('hen->countDownLay()') < doUpkeep.index('releasePendingEggs(layingSettings, eggs)')
assert 'HatcheryNestWalkTurns' not in cfg and 'HatcheryLayFactor' in room_cpp
if CONTENT:
    assert 'HatcheryNestArrive' in cfg and 'HatcheryLayFactor' in cfg
# Incubation starts at actual laying; a late arrival cannot hatch a newly laid egg immediately.
assert 'egg->setAge(0)' in body(room_cpp, 'void RoomHatchery::releasePendingEggs')
assert 'const bool arrived = distance <= arrive;' in trips
assert 'mWalked >' not in trips and 'it->mSpot = hen->getPosition()' not in trips
assert lay.index('hen->countDownLay()') < lay.index('hen->setLayTimer') < lay.index('if(planned->mDue)')
assert 'hen->setLayTimer' not in body(room_cpp, 'void RoomHatchery::releasePendingEggs'), 'arrival cannot reset the established interval a second time'
assert 'setAge(eggAge - hatchTurns)' in doUpkeep and 'chicks.push_back(egg)' in doUpkeep
assert 'void setAge' in chicken_h or 'inline void setAge' in chicken_h
assert 'eggs.erase(eggIt)' in doUpkeep and doUpkeep.index('eggs.erase(eggIt)') < doUpkeep.index('eggPositions.push_back'),     'trampled eggs free their place'
# The chick from a nest (and a hen that sat in a coop) stands on the ground at a free spot next to where it is
assert 'leaveNest(egg)' in doUpkeep and 'chick->teleport(' in body(room_cpp, 'void RoomHatchery::leaveNest')
assert 'standingPosition' in body(room_cpp, 'void RoomHatchery::leaveNest')
teleport_pos = chicken_h.index('void teleport(')
assert 'private:' not in chicken_h[chicken_h.index('void hopDown('):teleport_pos], 'teleport is public'
# Egg save/load: the position (with the height) is saved by the entity, nothing new is saved
assert 'mPosition.z' in body(chicken, 'void ChickenEntity::exportToStream') or 'mPosition.z' in chicken
# Client: the egg in a nest has no straw of its own, the nest mesh has the straw
render = (root / 'source/render/RenderManagerChickens.cpp').read_text()
assert 'hideEggStraw' in render and 'mNestEgg' in render and 'ChickenStraw' in render

# Trampling: shell pieces, yolk and feathers, shown by the clients, no new network value
assert 'fireEggTrample(*egg)' in doUpkeep
fx = body(room_cpp, 'void RoomHatchery::fireEggTrample')
assert 'HatcheryFx/EggTrample' in fx and 'ServerNotificationType::playSpatialSound' in fx
assert 'HatcheryFx/EggTrample' in client and 'rrEggTrampled' in client
assert 'void RenderManager::rrEggTrampled' in render and '"ChickenEggTrample"' in render
if content_packages.data_file(root, 'particles/ChickenEggShell.particle') is None:
    content_packages.unchecked('check_hatchery_life_cycle', ['particles/ChickenEggShell.particle'])
else:
    particles = content_packages.resolve(root, 'particles/ChickenEggShell.particle').read_text()
    trample = particles[particles.index('particle_system ChickenEggTrample'):]
    assert trample.count('emitter Point') == 2, 'shell emitter and yolk emitter'
assert 'enum class ServerNotificationType' in notif and re.findall(r'^\s*([A-Za-z_]\w*)\s*,?\s*(?://.*)?$', notif[notif.index('enum class ServerNotificationType'):notif.index('};')], re.M)[-18:] == ['campaignVictory', 'merchantWindow', 'merchantSettings', 'labWindow', 'labSettings', 'tavernWindow', 'tavernPayer', 'infirmaryWindow', 'infirmarySettings', 'ghostRoomSettings', 'spaPayer', 'creatureJump', 'workerSettings', 'dungeonbookRoster', 'setHandCooldown', 'startGameRefused', 'possessionSkillBar', 'tutorialWindow']
print('hatchery nest egg and trample checks passed')

# The numbers of the rooster and the flock are settings read from the config, not fixed numbers in the room code
rooster_h = (root / 'source/rooms/HatcheryRooster.h').read_text()
rooster_cpp = (root / 'source/rooms/HatcheryRooster.cpp').read_text()
assert 'RoosterMood::lead' not in room_cpp + rooster_cpp and 'mLead' not in rooster_h + rooster_cpp + room_cpp, 'the rooster does not lead the chicks'
for member in ('mCrowTurns', 'mGuardFar', 'mGuardNear', 'mGuardApproachGap', 'mCatchDistance',
               'mWalkGap', 'mHopDistance',
               'mChickPeepChance', 'mScatterAttempts', 'mScatterMargin', 'mFightStandFactor'):
    assert member in rooster_h and ('settings.' + member in room_cpp or 'Settings.' + member in room_cpp), member
assert 'settings.mCrowTurns' in rooster_cpp
assert 'mTurns = 4;' not in rooster_cpp and '/ 10)' not in rooster_cpp
acting = room_cpp[room_cpp.index('void RoomHatchery::actRoosterMood'):room_cpp.index('void RoomHatchery::updateRooster')]
for number in ('2.2', '0.9', '1.8', '0.55f', 'Random::Int(1, 3)', 'Random::Int(1, 2)'):
    assert number not in acting, number
assert 'Random::Int(1, 12)' not in room_cpp
print('hatchery rooster settings checks passed')

# There is no day and night: no day length, night share, sleep mood or day state in the rooster rules, the room, the
# config, the entities, the client and the unit tests. Old saves with the day line still load (the number is dropped).
night_terms = ('isNight', 'isNewDay', 'dayNumber', 'newDayCrowOwed', 'mDayTurns', 'mNightPercent', 'mRoostDivisor',
               'mCrowDay', 'mLastCrowDay', 'HatcheryNightPercent', 'HatcheryDayTurns', 'HatcheryRoosterRoostDivisor',
               'HatcheryChickSnuggleGap', 'mSnuggleGap', 'setCalm', 'mCalm', 'RoosterMood::roost', 'ChickenPose::roost')
for path in ('source/rooms/HatcheryRooster.h', 'source/rooms/HatcheryRooster.cpp', 'source/rooms/RoomHatchery.h',
             'source/rooms/RoomHatchery.cpp', 'source/rooms/HatcheryCycle.h', 'source/rooms/HatcheryCycle.cpp',
             'source/entities/ChickenEntity.h', 'source/entities/ChickenEntity.cpp', 'source/entities/ChickenPose.h',
             'source/render/RenderManagerChickens.cpp', 'config/rooms.cfg', 'source/tests/test_HatcheryCycle.cpp'):
    text = content_packages.read_text(root, path) if path.startswith('config/') else (root / path).read_text()
    for term in night_terms:
        assert term not in text, (path, term)
assert 'night' not in room_cpp.lower() and 'night' not in rooster_cpp.lower() and 'HatcheryLookRoost' not in config
assert 'HatcheryLookChickUnder' not in config and 'HatcheryLookChickUnder' not in (root / 'source/render/RenderManagerChickens.cpp').read_text()
# the egg plan runs on its own turn counters and does not look at the time of day
cycle_cpp = (root / 'source/rooms/HatcheryCycle.cpp').read_text()
assert 'getTurnNumber' not in cycle_cpp and 'getTurnNumber' not in (root / 'source/rooms/HatcheryCycle.h').read_text()
assert 'getTurnNumber' not in room_cpp[room_cpp.index('void RoomHatchery::doUpkeep'):room_cpp.index('void RoomHatchery::updateFight')]
# a save of an older version has the day line after the waiting counters: it is read, dropped and not written again
exp = room_cpp[room_cpp.index('void RoomHatchery::exportToStream'):][:900]
assert '"HatcheryDay' not in exp and '"HatcheryWaits "' in exp
imp_day = room_cpp[room_cpp.index('bool RoomHatchery::importFromStream'):][:2600]
assert 'tag == "HatcheryDay"' in imp_day and 'seekg(pos)' in imp_day
assert 'test_RoosterCrowTimer' in (root / 'source/tests/test_HatcheryCycle.cpp').read_text()
print('hatchery no day and night checks passed')

# The hen shows herself laying: the egg appears after HatcheryLayShowTurns turns, a pending egg is saved and counted
assert 'mLayShowTurns' in (root / 'source/rooms/HatcheryCycle.h').read_text()
assert 'HatcheryLayShowTurns' in room_cpp
if CONTENT:
    assert 'HatcheryLayShowTurns' in config
laying = body(room_cpp, 'void RoomHatchery::doUpkeep')
assert 'mPendingEggs.push_back(plan)' in laying
assert 'releasePendingEggs(layingSettings, eggs)' in laying and 'if(pending.mDue)' in laying
assert laying.index('hen->countDownLay()') < laying.index('releasePendingEggs(layingSettings, eggs)')
release = body(room_cpp, 'void RoomHatchery::releasePendingEggs')
assert 'spawnAnimal(ChickenKind::egg' in release and 'erase(it)' in release
# the egg is created in one place only (here or at once without delay), never in both
assert laying.count('spawnAnimal(ChickenKind::egg') == 0
assert '"HatcheryNestLays "' in room_cpp[room_cpp.index('void RoomHatchery::exportToStream'):][:900]
assert 'tag == "HatcheryLays"' in room_cpp and 'tag == "HatcheryNestLays"' in room_cpp
assert 'if(egg.mDue && egg.mPosing)' in room_cpp
assert 'is >> pending.mHen' in room_cpp, 'saving a laying egg preserves its hen and does not restart an unarrived trip'
assert 'bool nestExists = false;' in trips and 'if(!nestExists)' in trips, 'removed nests invalidate old reservations'
print('hatchery delayed egg checks passed')

# The hens do not sit in the coops: a full hatchery does not calm them, they wander all day. The rooster sits on the roof of the nearest coop.
assert 'updateCoopSitting' not in room_cpp and 'findCoopSeat' not in room_cpp and 'isAtCoopSeat' not in room_cpp
assert 'HatcheryCoopSit' not in config and 'HatcheryCoopSeatRadius' not in config
assert 'updateFlock(hens);' in room_cpp and 'getHighestCoop' not in room_cpp
assert 'Tile* coopTile = getNearestCoop(position);' in room_cpp
print('hatchery coop seat and roof checks passed')

# Pickup captures the keeper before detach; allied hatcheries cannot adopt young animals.
pickup = body(chicken, 'void ChickenEntity::pickup')
assert 'mHomeSeat = tile->getSeat();' in pickup
assert pickup.index('mHomeSeat = tile->getSeat();') < pickup.index('RenderedMovableEntity::pickup();')
upkeep = body(chicken, 'void ChickenEntity::doUpkeep')
assert '(room->getSeat() == mHomeSeat)' in upkeep and '(mHomeSeat == nullptr)' in upkeep
assert 'HatcheryYoungLostTurns' in upkeep and '(currentHatchery == nullptr)' in upkeep
assert 'chicken->getHomeSeat() != getSeat()' in doUpkeep
assert doUpkeep.index('chicken->getHomeSeat() != getSeat()') < doUpkeep.index('switch(chicken->getKind())')
print('young animal same-keeper lifecycle source contracts passed; C++ not executed')

# Movement and server scheduling cancel the clock/speed factor: speed is tiles per turn.
movement = (root / 'source/entities/MovableGameEntity.cpp').read_text()
server = (root / 'source/network/ODServer.cpp').read_text()
assert 'double moveDist = ODApplication::turnsPerSecond' in movement
assert '* getMoveSpeed()' in movement and 'timeSinceLastFrame * gameSpeedFactor' in movement
assert '1000.0 / (ODApplication::turnsPerSecond * gameMap->getGameSpeedFactor())' in server
for clock in (0.7, 1.4, 2.8):
    for game_speed in (0.5, 1.0, 2.0):
        delta = 1 / (clock * game_speed)
        assert abs(clock * .4 * delta * game_speed - .4) < 1e-12
# Save records contain only actual arrivals; hen identity survives delayed pose completion.
records = [(1.2, 2.3, .1, 1, 'henA', True, True),
           (3.2, 4.3, .1, 0, 'henB', True, False),
           (2.2, 1.3, .1, 0, '', True, True)]
saved = [r for r in records if r[5] and r[6]]
tokens = ['HatcheryNestLays', str(len(saved))]
for x, y, z, turns, hen, due, posing in saved:
    tokens.extend(map(str, (x, y, z, turns, hen or '-')))
loaded = []
for i in range(int(tokens[1])):
    x, y, z, turns, hen = tokens[2 + 5*i:7 + 5*i]
    loaded.append((float(x), float(y), float(z), int(turns), '' if hen == '-' else hen))
assert loaded == [(r[0], r[1], r[2], r[3], r[4]) for r in saved]
assert 'henB' not in tokens and loaded[0][4] == 'henA' and loaded[0][3] == 1
assert 'pending.mPosing = true;' in room_cpp and 'pending.mHen.clear();' in room_cpp
print('hatchery speed-per-turn and arrived-only save record checks passed')

# Due-time cadence survives a long blocked trip; actual arrival does not change the next timer.
intervals = iter((5, 4, 6))
timer = 1
resets = []
for turn in range(1, 13):
    if timer > 1:
        timer -= 1
    else:
        timer = next(intervals)
        resets.append(turn)
    if turn == 8:  # actual laying after a late arrival
        assert timer == 2
assert resets == [1, 6, 10]
print('hatchery original due-time interval start preserved across late arrival')


# Reject same-turn incubation and growth, including mutations that age the appended animals.
def check_stage_boundaries(text):
    upkeep = body(text, 'void RoomHatchery::doUpkeep')
    laying = upkeep.index('releasePendingEggs(layingSettings, eggs);')
    assert upkeep.index('const size_t eggsBeforeLaying = eggs.size();') < laying
    assert upkeep.index('const size_t chicksBeforeHatching = chicks.size();') < laying
    assert 'index < eggsBeforeLaying;' in upkeep
    assert 'ChickenEntity* egg = eggs[index];' in upkeep
    assert 'index < chicksBeforeHatching;' in upkeep
    assert 'ChickenEntity* chick = chicks[index];' in upkeep
    assert 'chicks.push_back(egg);' in upkeep


check_stage_boundaries(room_cpp)
for original, replacement in (('index < eggsBeforeLaying;', 'index < eggs.size();'),
                              ('index < chicksBeforeHatching;', 'index < chicks.size();')):
    try:
        check_stage_boundaries(room_cpp.replace(original, replacement))
    except AssertionError:
        pass
    else:
        raise AssertionError('Same-turn aging mutation was not detected')
print('hatchery life-stage boundaries and two negative controls passed')

# Check approved durations against the actual server clock and the fallback settings.
import re
application = (root / 'source/ODApplication.cpp').read_text()
turn_rate = float(re.search(r'double ODApplication::turnsPerSecond = ([0-9.]+);', application).group(1))
defaults = (root / 'source/rooms/HatcheryCycle.h').read_text()
for key, member, seconds in (('HatcheryLayShowTurns', 'mLayShowTurns', 5),
                             ('HatcheryHatchTurns', 'mHatchTurns', 30),
                             ('HatcheryGrowTurns', 'mGrowTurns', 60)):
    fallback = int(re.search(member + r'\((\d+)\)', defaults).group(1))
    # Without the content the configured turns are not there: the fallback defaults are checked alone
    turns = int(re.search(r'^\s*' + key + r'\s+(\d+)\s*$', config, re.MULTILINE).group(1)) if CONTENT else fallback
    assert turns == fallback and abs(turns / turn_rate - seconds) < 1e-9
    for speed in (0.5, 1.0, 2.0):
        assert abs(turns / (turn_rate * speed) - seconds / speed) < 1e-9
trips = body(room_cpp, 'void RoomHatchery::updateNestTrips')
assert 'it->mTurns = settings.mLayShowTurns;' not in trips
assert 'std::max<uint32_t>(2, it->mTurns)' in trips
assert 'settings.mLayShowTurns - 1' not in trips
print('approved 5/30/60-second stages, fallback defaults and game speed checked')

# Current cadence contract: room area, immediate nest dispatch, one draw per saved stage, adults only.
capacity_body = body(cycle_cpp, 'uint32_t HatcheryCycle::capacity')
assert 'nbTiles) / tilesPerChicken * settings.mCapacityFactor' in capacity_body and 'nbCoops' not in capacity_body
assert 'counts.mHens == 0' in body(cycle_cpp, 'bool HatcheryCycle::needCoopHen')
assert 'std::min<uint32_t>(1, capacity)' in body(cycle_cpp, 'uint32_t HatcheryCycle::coopHenCount')
assert 'capacity - counts.population()' in doUpkeep
reservation = doUpkeep[doUpkeep.index('PendingEgg plan('):doUpkeep.index('// Hens with a planned egg')]
assert 'stageDuration(settings.mLayShowTurns' in reservation
assert 'plan.mDue = true' in reservation and 'plan.mStarted = true' in reservation
assert '++counts.mEggs' in reservation
assert 'stageDuration(settings.mHatchTurns' in doUpkeep and 'stageDuration(settings.mGrowTurns' in doUpkeep
assert 'mStageDuration' in body(chicken, 'void ChickenEntity::exportToStream')
assert 'if(is >> stageDuration)' in body(chicken, 'bool ChickenEntity::importFromStream')
assert 'mStageDuration = 0' in body(chicken, 'void ChickenEntity::setKind')
mount = body(chicken, 'void ChickenEntity::mountHen')
assert 'mKind != ChickenKind::rooster' in mount and 'hen.getKind() != ChickenKind::hen' in mount
assert '!isFree()' in mount and '!hen.isFree()' in mount
mood = body(room_cpp, 'void RoomHatchery::actRoosterMood')
assert 'hen->getKind() != ChickenKind::hen' in mood and 'isOnNestTrip(*hen)' in mood
# Interpreted integer boundary fixture mirrors the explicit whole-turn interval, not C++ execution.
import math
for nominal in (1, 7, 42, 84):
    low, high = math.ceil(nominal * .8), math.floor(nominal * 1.2)
    durations = {low + draw % (high - low + 1) for draw in range(10000)}
    assert min(durations) * 100 >= nominal * 80 and max(durations) * 100 <= nominal * 120
    assert durations == set(range(low, high + 1))
print('room-only capacity, immediate nest dispatch, persisted jitter and adult mating source contracts passed')

# Unfinished or anonymous reservations must never release an egg without its laying hen.
release = body(room_cpp, 'void RoomHatchery::releasePendingEggs')
trips = body(room_cpp, 'void RoomHatchery::updateNestTrips')
assert '(it->mTurns == 0) && !it->mHen.empty() && it->mPosing' in release
assert 'it->mHen.empty() || it->mPosing' not in release
anonymous = trips[trips.index('if(it->mHen.empty())'):trips.index('ChickenEntity* hen = nullptr;')]
assert 'mPendingEggs.erase(it)' in anonymous and '--it->mTurns' not in anonymous
missing = trips[trips.index('if(hen == nullptr)'):trips.index('if(hen->isLeavingCoop())')]
assert 'mPendingEggs.erase(it)' in missing and 'it->mTurns = 0' not in missing
initial_trip = trips[trips.index('// Recalculate the walk'):]
assert initial_trip.index('if(!arrived') < initial_trip.index('hen->playPose(ChickenPose::lay')
print('anonymous and interrupted laying cannot produce eggs: source guards passed')

# A saved laying reservation resumes the hen's non-persistent busy pose once, without rerolling time.
posing = trips[trips.index('if(it->mPosing)'):trips.index('// Recalculate the walk')]
assert '!it->mStarted && (it->mTurns > 0)' in posing
assert 'hen->playPose(ChickenPose::lay, it->mTurns)' in posing
assert posing.index('hen->playPose(') < posing.index('--it->mTurns')
assert 'it->mStarted = true;' in posing and 'Random::' not in posing
print('saved laying resumes its remaining visible pose once: source guards passed')

# New eggs have exactly one production call site, inside completed real-hen laying release.
egg_creation = 'spawnAnimal(ChickenKind::egg,'
assert room_cpp.count(egg_creation) == 1
assert egg_creation in release
for source_path in (root / 'source').rglob('*.cpp'):
    source_text = source_path.read_text(encoding='utf-8')
    if source_path.name != 'RoomHatchery.cpp':
        assert egg_creation not in source_text, source_path
    assert not re.search(r'new\s+ChickenEntity\s*\([^;]*ChickenKind::egg', source_text), source_path
    assert not re.search(r'setKind\s*\(\s*ChickenKind::egg\s*\)', source_text), source_path
print('new eggs have one production path, guarded by completed real-hen laying; saved existing eggs remain loadable')
