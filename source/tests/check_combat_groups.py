#!/usr/bin/env python3
"""Non-compiling check of the permanent groups of five of the combat system (package K2: G1-G11 with G7a, H1, H2, N1,
the group part of A10, K-D18, K-D20, K-D23, K-D24, T1).

Every rule is checked twice: a Python model written from the rule computes fixed scenarios whose expected results are
written in this file (counted once for this branch), and the C++ sources (CombatGroupRules, CombatGroupManager,
Creature, the group actions, the alarm trap, the raid, the seat data and the network messages) are checked for the
statements that implement the same rule. Nothing is compiled and the game is not started; the integration build
compiles and runs the code, the game tests of the plan (alarm trap, guard room, possession, hero portal) run there.

Usage: python -I source/tests/check_combat_groups.py
Exit 0 and "combat groups ok" when every item holds.
"""
import math
import os
import re
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import content_packages  # noqa: E402

START = time.perf_counter()
FAILURES = []


def read(relative):
    """Returns the text of a file of the repository."""
    with open(os.path.join(ROOT, relative), encoding="utf-8") as handle:
        return handle.read()


def function(source, signature):
    """Returns the body of the function that starts with the signature (up to its closing brace)."""
    start = source.index(signature)
    brace = source.index("{", start)
    depth = 0
    for position in range(brace, len(source)):
        if source[position] == "{":
            depth += 1
        elif source[position] == "}":
            depth -= 1
            if depth == 0:
                return source[start:position + 1]
    raise AssertionError("no end of " + signature)


def check(condition, message):
    """Records a failed item."""
    if not condition:
        FAILURES.append(message)


RULES = read("source/game/CombatGroupRules.cpp")
RULES_H = read("source/game/CombatGroupRules.h")
MANAGER = read("source/game/CombatGroupManager.cpp")
MANAGER_H = read("source/game/CombatGroupManager.h")
VIEW_H = read("source/game/CombatGroupView.h")
CREATURE = read("source/entities/Creature.cpp")
FOLLOW = read("source/creatureaction/CreatureActionGroupFollow.cpp")
RETREAT = read("source/creatureaction/CreatureActionGroupRetreat.cpp")
CHICKEN = read("source/creatureaction/CreatureActionEatChicken.cpp")
ALARM = read("source/traps/TrapAlarm.cpp")
RAID = read("source/game/RaidManager.cpp")
SEAT_DATA = read("source/game/SeatData.cpp")
SEAT_DATA_H = read("source/game/SeatData.h")
SERVER = read("source/network/ODServer.cpp")
CLIENT = read("source/network/ODClient.cpp")
NOTIFICATION_H = read("source/network/ClientNotification.h")
GUARDS = read("source/network/ServerGuards.h")
HAND_LIMIT = read("source/game/HandLimitRules.cpp") + read("source/game/HandLimitRules.h")
#: True when the content packages are present: config/global.cfg is a mixed table whose own rows come from them
CONTENT = content_packages.has_content(ROOT)
GLOBAL_CFG = content_packages.read_text(ROOT, "config/global.cfg")
SPELLS_CFG = content_packages.read_text(ROOT, "config/spells.cfg") if CONTENT else ""

TANK, MELEE, SUPPORTER, RANGED, HEALER = "tank", "melee", "supporter", "ranged", "healer"
GROUP_SIZE, TANK_PLACES, HEALER_PLACES, DAMAGE_PLACES = 5, 1, 1, 3


def place_of(role):
    """Model of CombatGroupRules::placeOf: tanks and healers their own place, every other role a damage place."""
    return role if role in (TANK, HEALER) else "damage"


def stronger_key(candidate):
    """Sort key of the strength order: higher level, then more experience, then the first name."""
    name, _, level, experience = candidate
    return (-level, -experience, name)


def assign_groups(candidates):
    """Model of CombatGroupRules::assignGroups on (name, role, level, experience) tuples."""
    pools = {TANK: [], HEALER: [], "damage": []}
    for candidate in candidates:
        pools[place_of(candidate[1])].append(candidate)
    for pool in pools.values():
        pool.sort(key=stronger_key)
    groups = []
    while any(pools.values()):
        group = []
        for place, count in ((TANK, TANK_PLACES), (HEALER, HEALER_PLACES), ("damage", DAMAGE_PLACES)):
            for _ in range(count):
                if pools[place]:
                    group.append(pools[place].pop(0)[0])
        while len(group) < GROUP_SIZE:
            for place in ("damage", HEALER, TANK):
                if pools[place]:
                    group.append(pools[place].pop(0)[0])
                    break
            else:
                break
        groups.append(group)
    return groups


def missing_places(roles):
    """Model of CombatGroupRules::missingPlaces: the places below 1-1-3, tank first, then healer, then damage."""
    places = [place_of(role) for role in roles]
    return ([TANK] * max(0, TANK_PLACES - places.count(TANK)) +
            [HEALER] * max(0, HEALER_PLACES - places.count(HEALER)) +
            ["damage"] * max(0, DAMAGE_PLACES - places.count("damage")))


def match_groups(wanted, existing):
    """Model of CombatGroupRules::matchGroups: most shared members first, then the first unused group."""
    result = [-1] * len(wanted)
    used = [False] * len(existing)
    for i, group in enumerate(wanted):
        best, best_shared = -1, 0
        for j, other in enumerate(existing):
            shared = len([name for name in group if name in other])
            if not used[j] and shared > best_shared:
                best, best_shared = j, shared
        if best >= 0:
            result[i] = best
            used[best] = True
    for i in range(len(wanted)):
        if result[i] < 0 and False in used:
            result[i] = used.index(False)
            used[result[i]] = True
    return result


def cluster_by_distance(positions, distance):
    """Model of CombatGroupRules::clusterByDistance: chains of creatures at most distance tiles apart."""
    cluster_of = [-1] * len(positions)
    clusters = []
    for start in range(len(positions)):
        if cluster_of[start] >= 0:
            continue
        cluster_of[start] = len(clusters)
        open_list, cluster = [start], []
        while open_list:
            current = open_list.pop()
            cluster.append(current)
            for other in range(len(positions)):
                if cluster_of[other] < 0 and math.dist(positions[current], positions[other]) <= distance:
                    cluster_of[other] = len(clusters)
                    open_list.append(other)
        clusters.append(sorted(cluster))
    return clusters


def fighter(name, role, level, experience=0.0):
    """A fighter of the scenarios."""
    return (name, role, level, experience)


# ------------------------------------------------------------------------------------------------ G2 / G3 / K-D23
SEVEN = [fighter("T1", TANK, 9), fighter("T2", TANK, 3), fighter("H1", HEALER, 7), fighter("M1", MELEE, 8),
         fighter("R1", RANGED, 6), fighter("S1", SUPPORTER, 5), fighter("M2", MELEE, 2)]
check(assign_groups(SEVEN) == [["T1", "H1", "M1", "R1", "S1"], ["T2", "M2"]],
      "G3: 7 fighters give a group of 5 (1-1-3, the supporter on a damage place) and one of 2")
NO_HEALER = [fighter("T1", TANK, 5)] + [fighter("D%d" % i, MELEE, 10 - i) for i in range(1, 9)]
groups = assign_groups(NO_HEALER)
check([len(group) for group in groups] == [5, 4], "G3/K-D23: 1 tank, no healer, 8 damage dealers give groups of 5 and 4")
check(groups[0] == ["T1", "D1", "D2", "D3", "D4"], "K-D23: the free healer place is filled with a damage dealer")
check(missing_places([TANK, MELEE, MELEE, MELEE, MELEE]) == [HEALER], "K-D23: the window shows 'healer missing'")
check(missing_places([MELEE] * 4) == [TANK, HEALER], "K-D23: the second group misses tank and healer")
check(missing_places([TANK, HEALER, MELEE, SUPPORTER, RANGED]) == [], "G2: a 1-1-3 group misses nothing")
check(missing_places([TANK, HEALER]) == ["damage"] * 3, "G2: an incomplete group misses its damage places")
check(max(len(group) for group in assign_groups(
    [fighter("F%02d" % i, [TANK, HEALER, MELEE][i % 3], i) for i in range(23)])) == GROUP_SIZE,
    "G2: no group has more than five members")
# Without tank and without healer (neutral creatures): five damage dealers fill each group
check(assign_groups([fighter("N%d" % i, MELEE, 1) for i in range(1, 8)]) ==
      [["N1", "N2", "N3", "N4", "N5"], ["N6", "N7"]], "N1: neutral creatures without healer form groups of five")

check("const uint32_t GROUP_SIZE = 5;" in RULES_H and "const uint32_t TANK_PLACES = 1;" in RULES_H and
      "const uint32_t HEALER_PLACES = 1;" in RULES_H and "const uint32_t DAMAGE_PLACES = 3;" in RULES_H,
      "G2: the group of five is 1-1-3 (K-D12)")
place_body = function(RULES, "Place placeOf(")
check("return Place::tank;" in place_body and "return Place::healer;" in place_body and
      "return Place::damage;" in place_body, "G2: a supporter takes a damage place")
assign_body = function(RULES, "std::vector<std::vector<std::string> > assignGroups(")
check(assign_body.index("TANK_PLACES") < assign_body.index("HEALER_PLACES") < assign_body.index("DAMAGE_PLACES"),
      "G2: tank, healer, then three damage places")
fill = assign_body[assign_body.index("while(group.size() < GROUP_SIZE)"):]
check(fill.index("takeStrongest(damage, group)") < fill.index("takeStrongest(healers, group)") <
      fill.index("takeStrongest(tanks, group)"), "K-D23: free places are filled with damage dealers, healers, tanks")
check("std::sort(tanks.begin(), tanks.end(), strongerThan);" in assign_body, "G4: the strongest first")
stronger = function(RULES, "bool strongerThan(")
check(stronger.index("mLevel") < stronger.index("mExperience") < stronger.index("mName"),
      "G4: strength is level, then experience, then the name")

# ------------------------------------------------------------------------------------------------ G4 automatic mode
# The owner's example: a level-30 healer and three level-30 damage dealers get the level-30 tank, not the level-5 tank
MARIO = [fighter("Tank5", TANK, 5), fighter("Tank30", TANK, 30), fighter("Heal30", HEALER, 30),
         fighter("Dps30a", MELEE, 30), fighter("Dps30b", RANGED, 30), fighter("Dps30c", SUPPORTER, 30)]
check(assign_groups(MARIO) == [["Tank30", "Heal30", "Dps30a", "Dps30b", "Dps30c"], ["Tank5"]],
      "G4: the level-5 tank of a level-30 group is swapped for the level-30 tank")
# A level up moves members: the level-5 tank reaches level 31 and leads the strongest group
LEVELLED = [fighter("Tank5", TANK, 31)] + MARIO[1:]
check(assign_groups(LEVELLED)[0][0] == "Tank5", "G4: members move when levels change")
# The groups keep their ids where they continue: wanted groups take the existing group they share most members with
check(match_groups([["A", "B"], ["C"], ["X"]], [["C", "D"], ["B"]]) == [1, 0, -1], "G4: groups keep their ids")
check(match_groups([["X"]], [["Y"]]) == [0], "G4: a group without shared member continues the first unused group")
keeper = function(MANAGER, "void CombatGroupManager::updateKeeperGroups(")
check("if(isManualMode(it->first))\n            continue;" in keeper, "G5: the game changes no group in manual mode")
check("if(!isInGatheredGroup(creature->getName()))" in keeper and "!isGathered(group)" in keeper,
      "G4/G7: a gathered group keeps its members until it returns to work")
check("assignPool(it->first, false, 0," in keeper, "G4: automatic mode assigns the fighters at every update")
pool = function(MANAGER, "void CombatGroupManager::assignPool(")
check("CombatGroupRules::assignGroups(candidates)" in pool and "CombatGroupRules::matchGroups(wanted, existing)" in pool,
      "G4: the pool is assigned by the rules and the groups keep their ids")
candidate = function(MANAGER, "CombatGroupRules::AssignCandidate CombatGroupManager::candidateOf(")
check("getRole(creature)" in candidate and "creature.getLevel()" in candidate and "creature.getExp()" in candidate,
      "G4: role, level and experience decide the assignment")

# ------------------------------------------------------------------------------------------------ G5 manual mode


def manual_update(groups, alive, arrivals):
    """Model of the manual mode: only fallen members leave their group, arrivals stay unassigned, levels change
    nothing."""
    kept = [[name for name in group if name in alive] for group in groups]
    members = {name for group in kept for name in group}
    unassigned = sorted(name for name in list(alive) + arrivals if name not in members)
    return kept, unassigned


MANUAL = [["Ogre1", "Wizard2"], ["Troll3"]]
check(manual_update(MANUAL, {"Ogre1", "Wizard2", "Troll3"}, ["Imp9"]) == (MANUAL, ["Imp9"]),
      "G5: manual groups stay unchanged after level-ups and arrivals, the new creature stays unassigned")
leavers = function(MANAGER, "void CombatGroupManager::removeLeavers(")
check("!(keeperGroup && isManualMode(group.mSeatId))" in leavers,
      "G5: an empty group the keeper made in manual mode stays")
for name in ("bool CombatGroupManager::moveMember(", "uint32_t CombatGroupManager::createGroup(",
             "bool CombatGroupManager::removeGroup(", "bool CombatGroupManager::setChosenLeader("):
    check("isManualMode(seatId)" in function(MANAGER, name), "W4: " + name.split("::")[1] + " only in manual mode")
move = function(MANAGER, "bool CombatGroupManager::moveMember(")
check("target->mMembers.size() >= CombatGroupRules::GROUP_SIZE" in move, "G2/W4: a full group takes nobody")
check("canStayInKeeperGroup(*creature, seatId)" in move and "target->mSeatId != seatId" in move,
      "W4: only own fighters into own groups")
mode = function(MANAGER, "bool CombatGroupManager::setManualMode(")
check("isKeeperSeat(mGameMap.getSeatById(seatId))" in mode and "group.mChosenLeader.clear();" in mode,
      "W3: the mode belongs to a keeper's seat; automatic mode drops the chosen leaders")

# ------------------------------------------------------------------------------------------------ G6 leader


def choose_leader(candidates, named):
    """Model of CombatGroupRules::chooseLeader on (name, level, experience) tuples."""
    for index, candidate in enumerate(candidates):
        if named and candidate[0] == named:
            return index
    return min(range(len(candidates)), key=lambda i: (-candidates[i][1], -candidates[i][2], candidates[i][0]))


GROUP = [("Ogre1", 12, 3.0), ("Wizard2", 15, 0.0), ("Troll3", 9, 9.0)]
check(GROUP[choose_leader(GROUP, "")][0] == "Wizard2", "G6: the highest level leads")
check(GROUP[choose_leader(GROUP, "Troll3")][0] == "Troll3", "G6: in manual mode the keeper's leader leads")
update_group = function(MANAGER, "void CombatGroupManager::updateGroup(")
check("namedLeader = getRaidLeaderName(group.mRaidGroupId);" in update_group and
      "else if(isKeeperGroup(group) && isManualMode(group.mSeatId))\n        namedLeader = group.mChosenLeader;"
      in update_group, "G6/G10: the named raid leader, else in manual mode the keeper's leader")
chosen = function(MANAGER, "bool CombatGroupManager::setChosenLeader(")
check("group->mMembers.end()" in chosen, "G6: only a member can be named leader")

# ------------------------------------------------------------------------------------------------ G7 / G7a alarm
FIGHT_END = 10.0
GATHER_MAX = 30.0
if CONTENT:
    block = GLOBAL_CFG.split("[GroupCombat]")[1].split("[/GroupCombat]")[0]
    config = {}
    for line in block.splitlines():
        words = line.split("#")[0].split()
        if words:
            config[words[0]] = words[1:]
    check(config.get("AggroFightEndSeconds") == ["10"] and config.get("GroupAlarmGatherMaxSeconds") == ["30"] and
          config.get("GroupNeutralDistance") == ["5"], "V1: the alarm and grouping values of the [GroupCombat] block")
    check("PossessGroupSize" not in SPELLS_CFG and "PossessGroupRadiusTiles" not in SPELLS_CFG,
          "A10: the size and radius of the old follow group are gone from config/spells.cfg")
else:
    content_packages.unchecked("check_combat_groups", ["V1 values of the [GroupCombat] block of config/global.cfg",
                                                       "A10 keys of config/spells.cfg"])


def raise_alarm(groups, guard_room, search):
    """Model of CombatGroupManager::raiseAlarm for the keeper's groups of one seat."""
    for group in groups:
        group["search"] = search
        if guard_room is None and group["alarm"] != "none":
            continue
        group["alarm"] = "gathering"
        group["gather"] = guard_room if guard_room is not None else group["leader_tile"]
    return groups


def gathering_done(arrived, present, seconds):
    """Model of the end of the gathering (CombatGroupRules::retreatFinished with GroupAlarmGatherMaxSeconds)."""
    return seconds >= GATHER_MAX or arrived >= present


def search_ended(leader_arrived, quiet_seconds):
    """Model of CombatGroupRules::alarmSearchEnded with AggroFightEndSeconds."""
    return leader_arrived and quiet_seconds >= FIGHT_END


TRAP = raise_alarm([{"alarm": "none", "leader_tile": (4, 4)}, {"alarm": "searching", "leader_tile": (9, 9),
                                                               "gather": (1, 1)}], None, (20, 20))
check([(group["alarm"], group["gather"], group["search"]) for group in TRAP] ==
      [("gathering", (4, 4), (20, 20)), ("searching", (1, 1), (20, 20))],
      "G7: an alarm trap gathers every group at its leader; a searching group searches the new place")
GUARD = raise_alarm([{"alarm": "none", "leader_tile": (4, 4)}, {"alarm": "searching", "leader_tile": (9, 9)}],
                    (12, 7), (20, 9))
check([(group["alarm"], group["gather"]) for group in GUARD] == [("gathering", (12, 7)), ("gathering", (12, 7))],
      "G7a: after a guard room alarm every group runs to that guard room")
check(not gathering_done(3, 4, GATHER_MAX - 1) and gathering_done(4, 4, 1) and gathering_done(0, 4, GATHER_MAX),
      "G7: the group sets out when all arrived or after GroupAlarmGatherMaxSeconds")
check(not search_ended(True, FIGHT_END - 1) and search_ended(True, FIGHT_END) and not search_ended(False, 99),
      "G7: back to work at the place of the alarm after the end-of-fight time without enemy")
alarm_rule = function(RULES, "bool alarmSearchEnded(")
check("leaderArrived && (quietSeconds >= fightEndSeconds)" in alarm_rule, "G7: the end of the search")
check("raiseAlarm(getSeat()->getId(), nullptr, *tile);" in function(ALARM, "bool TrapAlarm::shoot("),
      "G7a (1): an enemy at an alarm trap raises the alarm, the groups gather at their leaders")
raise_body = function(MANAGER, "void CombatGroupManager::raiseAlarm(")
check("if(!isKeeperSeat(mGameMap.getSeatById(seatId)))" in raise_body and "group.mMembers.empty()" in raise_body and
      "!isKeeperGroup(group)" in raise_body, "G7: only the keeper's groups of the seat gather (unassigned do not)")
check('mAlarmCooldowns[seatId] = groupConfig("AggroFightEndSeconds");' in raise_body,
      "G7a: after an alarm the seat chooses no new runner for the end-of-fight time")
runners = function(MANAGER, "void CombatGroupManager::updateAlarmRunners(")
check("getRoomsByType(RoomType::guardRoom)" in runners and "if(guardTiles.empty())\n        return;" in runners,
      "G7a: without a guard room no runner, so meeting an enemy alarms nobody")
check("visibleEnemyCreatures(*creature)" in runners and "nearerGuardRoom" in runners and
      "mGameMap.pathExists(creature, tile, choice.mTile)" in runners,
      "G7a (2): an own creature that meets enemies runs to the nearest guard room it can reach")
check("isAtGatheringTile(*creature, *room)" in runners and "raiseAlarm(it->first, room," in runners,
      "G7a: the runner raises the alarm in the guard room, the groups gather there")
check("busy.insert(group.mSeatId);" in runners and "isChampion()" in runners,
      "G7a: one runner per keeper, none during an alarm; the Shadow Lord does not run")
handle = function(CREATURE, "void Creature::handleCombatGroup()")
check(handle.index("groups.isAlarmRunner(getName())") < handle.index("isInGatheredGroup(getName())") and
      "CreatureActionGroupRetreat" in handle[:handle.index("isInGatheredGroup(getName())")],
      "G7a: the runner drops its work and fight and runs")
check("getCombatGroups().isAlarmRunner(getName())" in function(CREATURE, "void Creature::decidePrioritaryAction()"),
      "G7a: the runner starts no fight and no flight on its way")
check("getRetreatTile(creature)" in RETREAT and "it->second.mRoomX" in
      function(MANAGER, "Tile* CombatGroupManager::getRetreatTile("), "G7a: the runner walks to its guard room")
check("getLeaderDestination(creature)" in FOLLOW and "group->mAlarm != GroupAlarm::searching" in
      function(MANAGER, "Tile* CombatGroupManager::getLeaderDestination("),
      "G7: after gathering the leader leads the group to the place of the alarm")
check("mPlaces[member->getName()] = std::make_pair(gatheringTile->getX(), gatheringTile->getY());" in update_group,
      "G7: while gathering every member walks to the gathering tile")

# ------------------------------------------------------------------------------------------------ G8 / G9 gathered


def is_gathered(kind, alarm, possessed):
    """Model of CombatGroupManager::isGathered."""
    return kind != "keeper" or alarm != "none" or possessed


check(is_gathered("raid", "none", False) and is_gathered("hero", "none", False) and is_gathered("neutral", "none", False),
      "G8/H2/N1: raid, hero and neutral groups always act as groups")
check(not is_gathered("keeper", "none", False), "G7: a keeper's group without alarm lets its members work")
check(is_gathered("keeper", "searching", False) and is_gathered("keeper", "none", True),
      "G7/A10: a keeper's group gathers after an alarm and around its possessed member")
gathered = function(MANAGER, "bool CombatGroupManager::isGathered(")
check("if(!isKeeperGroup(group))\n        return true;" in gathered and
      "(group.mAlarm != GroupAlarm::none) || !group.mPossessed.empty()" in gathered, "G8: the gathered groups")
check("if(!isGathered(group))" in update_group and update_group.index("if(!isGathered(group))") <
      update_group.index("CombatGroupRules::shouldRetreat("), "G9: retreat and formation only for a gathered group")
check("!getGameMap()->getCombatGroups().isInGatheredGroup(getName())" in
      function(CREATURE, "bool Creature::mayFleeOnItsOwn() const"), "G9: no individual flight inside a gathered group")
keep = function(MANAGER, "bool CombatGroupManager::shouldKeepFormation(")
check("!isGathered(*group)" in keep and "return group->mLeader != creature.getName();" in keep,
      "G8/G9: the raid, hero and neutral leaders follow their orders, the members keep the formation")

# ------------------------------------------------------------------------------------------------ A10 possession
check("formPossessionGroup" not in CREATURE and "followPossessionLeader" not in CREATURE,
      "A10: the old follow group of the creatures near the possessed one is replaced")
check("if(possessed != nullptr)\n        leader = possessed;" in update_group,
      "A10: the own group follows the possessed creature")
check("if(group->mPossessed == creature.getName())\n        return false;" in keep,
      "A10: the keeper moves the possessed creature, its group follows")
check("isPossessed()" not in function(MANAGER, "bool CombatGroupManager::canStayInKeeperGroup("),
      "A10: the possessed creature stays in its group")
check("followsPossessed(creature)" in CHICKEN, "A10: a follower of the possessed creature takes no gift chicken")

# ------------------------------------------------------------------------------------------------ G10 / K-D24 raid


def raid_groups(tanks, healers, damage):
    """The raid of K-D15: as many tanks and healers as groups of five, the rest damage dealers."""
    fighters = ([fighter("T%02d" % i, TANK, 20) for i in range(tanks)] +
                [fighter("H%02d" % i, HEALER, 20) for i in range(healers)] +
                [fighter("D%02d" % i, MELEE, 20) for i in range(damage)])
    roles = {name: role for name, role, _, _ in fighters}
    return [[place_of(roles[name]) for name in group] for group in assign_groups(fighters)]


for size, groups_of_five in ((10, 2), (25, 5), (40, 8)):
    split = raid_groups(groups_of_five, groups_of_five, size - 2 * groups_of_five)
    check(len(split) == groups_of_five and all(sorted(group) == ["damage"] * 3 + [HEALER, TANK] for group in split),
          "G10: a raid of %d is %d groups of five, each 1-1-3" % (size, groups_of_five))
raid_update = function(MANAGER, "void CombatGroupManager::updateRaidGroups(")
check("assignPool(seatId, true, it->first," in raid_update and
      "group.mMembers.size() >= CombatGroupRules::GROUP_SIZE" in raid_update,
      "G10: a raid group is split into groups of five; complete groups stay")
leaders = function(RAID, "void RaidManager::updateLeaders()")
check("for(const std::string& member : group.mSpawned)" in leaders and
      "RaidRules::leaderShouldFlee(others, fallen, share)" in leaders and "group.mFollowers.push_back(member);" in leaders,
      "G10/K-D24: the leader flees when the whole raid has fallen, every member still standing follows him")
check("setRaidMemberDetached(name, true);" in leaders, "K-D24: the fleeing raid leaves its groups of five")

# ------------------------------------------------------------------------------------------------ H1 / N1 near groups
NEAR = 5.0
WAVE = [(10.0, 10.0)] * 10
check(cluster_by_distance(WAVE, NEAR) == [list(range(10))], "H1: a hero wave on the portal is one cluster")
WAVE_ROLES = [TANK, TANK, HEALER, HEALER] + [MELEE] * 6
wave_groups = assign_groups([fighter("W%d" % i, role, 4) for i, role in enumerate(WAVE_ROLES)])
check([sorted(place_of(WAVE_ROLES[int(name[1:])]) for name in group) for group in wave_groups] ==
      [["damage"] * 3 + [HEALER, TANK]] * 2, "H1: a wave of 2 tanks, 2 healers and 6 fighters comes as two 1-1-3 groups")
NEUTRAL = [(0.0, 0.0), (20.0, 0.0), (4.0, 3.0), (8.0, 6.0), (24.0, 0.0)]
check(cluster_by_distance(NEUTRAL, NEAR) == [[0, 2, 3], [1, 4]], "N1: neutral creatures near each other form groups")
other_update = function(MANAGER, "void CombatGroupManager::updateOtherGroups(")
check('groupConfig("GroupNeutralDistance")' in other_update and
      "CombatGroupRules::clusterByDistance(positions, distance)" in other_update and
      "isKeeperSeat(creature->getSeat())" in other_update, "H1/N1: heroes and neutral creatures group by distance")
check("group.mMembers.size() >= CombatGroupRules::GROUP_SIZE" in other_update,
      "H1/N1: new creatures fill the incomplete groups of their side first")


def form_other_groups(arrivals, existing, wave_of, distance):
    """Model of CombatGroupManager::updateOtherGroups for one hero seat: arrivals are (name, role, position); existing
    groups are (members, wave); the heroes of a wave are assigned with the incomplete groups of the same wave only,
    the others by distance with the incomplete groups of no wave; a group whose wave (or no wave) has no arrival stays
    as it is. Returns the groups as (members, wave)."""
    roles = {name: role for name, role, _ in arrivals}
    positions = {name: position for name, _, position in arrivals}
    for members, _ in existing:
        for name, role, position in members:
            roles[name], positions[name] = role, position
    waves = sorted(set(wave_of[name] for name, _, _ in arrivals if name in wave_of))
    assigned = set(waves) | ({0} if any(name not in wave_of for name, _, _ in arrivals) else set())
    result = [(sorted(n for n, _, _ in members), wave) for members, wave in existing
              if len(members) >= GROUP_SIZE or wave not in assigned]
    for wave in waves:
        pool = [name for name, _, _ in arrivals if wave_of.get(name) == wave]
        for members, group_wave in existing:
            if group_wave == wave and len(members) < GROUP_SIZE:
                pool += [n for n, _, _ in members]
        for group in assign_groups([fighter(name, roles[name], 4) for name in pool]):
            result.append((sorted(group), wave))
    pool = [name for name, _, _ in arrivals if name not in wave_of]
    if not pool:
        return sorted(result)
    for members, group_wave in existing:
        if group_wave == 0 and len(members) < GROUP_SIZE:
            pool += [n for n, _, _ in members]
    for cluster in cluster_by_distance([positions[name] for name in pool], distance):
        for group in assign_groups([fighter(pool[index], roles[pool[index]], 4) for index in cluster]):
            result.append((sorted(group), 0))
    return sorted(result)


# Two waves of the same portal (one tile) and a hero of the level next to it: wave 1 brings 1 tank, 1 healer and
# 5 fighters, wave 2 three fighters; the incomplete group of wave 1 takes nobody of wave 2 or of the level
PORTAL = (10.0, 10.0)
WAVE_ONE = [("A_T", TANK, PORTAL), ("A_H", HEALER, PORTAL)] + [("A_M%d" % i, MELEE, PORTAL) for i in range(5)]
WAVE_TWO = [("B_M%d" % i, MELEE, PORTAL) for i in range(3)]
LEVEL_HERO = [("L_M0", MELEE, (11.0, 10.0))]
WAVES = {name: 1 for name, _, _ in WAVE_ONE}
WAVES.update({name: 2 for name, _, _ in WAVE_TWO})
check(form_other_groups(WAVE_ONE + WAVE_TWO + LEVEL_HERO, [], WAVES, NEAR) ==
      [(["A_H", "A_M0", "A_M1", "A_M2", "A_T"], 1), (["A_M3", "A_M4"], 1), (["B_M0", "B_M1", "B_M2"], 2),
       (["L_M0"], 0)], "H1: every wave forms its own groups of five 1-1-3, not mixed by distance")
# A later wave at the same portal does not fill the incomplete group of an earlier wave
LATER = [("C_T", TANK, PORTAL), ("C_M0", MELEE, PORTAL)]
check(form_other_groups(LATER, [([("A_M3", MELEE, PORTAL), ("A_M4", MELEE, PORTAL)], 1)], {"C_T": 3, "C_M0": 3}, NEAR)
      == [(["A_M3", "A_M4"], 1), (["C_M0", "C_T"], 3)], "H1: a later wave does not join an earlier wave's group")
# Neutral creatures keep grouping by distance (N1): the old example
check(form_other_groups([("N%d" % i, MELEE, position) for i, position in enumerate(NEUTRAL)], [], {}, NEAR) ==
      [(["N0", "N2", "N3"], 0), (["N1", "N4"], 0)], "N1: neutral creatures still group by distance")
check("std::map<std::pair<int32_t, uint32_t>, std::vector<Creature*> > waves;" in other_update and
      "!creature->getSeat()->isRogueSeat()" in other_update and
      "(group.mWaveId != waveId)" in other_update and "(group.mWaveId != 0)" in other_update and
      "reused, waveId);" in other_update and "assignPool(it->first, false, 0, clusters, reused, 0);" in other_update,
      "H1/N1: hero waves form their own groups; neutral creatures and heroes without wave group by distance")
check("mWaveOf.erase(entry)" in other_update, "H1: the wave entry is dropped once the hero is grouped or gone")
check("group.mWaveId = waveId;" in function(MANAGER, "size_t CombatGroupManager::addGroup("),
      "H1: a new group keeps the wave it was formed of")
register = function(MANAGER, "void CombatGroupManager::registerWave(")
check("const uint32_t waveId = mNextWaveId++;" in register and "mWaveOf[name] = waveId;" in register,
      "H1: one id per registered wave")
check(read("source/rooms/RoomPortalWave.cpp").count("getCombatGroups().registerWave(waveNames);") == 1,
      "H1: a portal wave is registered as one wave")
check(read("source/gamemap/LevelScriptRunner.cpp").count("gameMap.getCombatGroups().registerWave(waveNames);") == 1,
      "H1: a script spawn action is registered as one wave")
save_writer = function(MANAGER, "void CombatGroupManager::exportToStream(")
save_reader = function(MANAGER, "bool CombatGroupManager::importFromStream(")
check('os << "\\t" << group.mWaveId;' in save_writer and "if(line >> waveId)" in save_reader and
      "mNextWaveId = group.mWaveId + 1;" in save_reader and "AlarmQuietSeconds WaveId" in MANAGER,
      "H1: the wave of a group is saved after the alarm fields (optional for older saves)")

# ------------------------------------------------------------------------------------------------ G11 hand limit
check("CombatGroup" not in HAND_LIMIT and "HandLimit" not in MANAGER, "G11: the hand limit rules stay as they are")

# ------------------------------------------------------------------------------------------------ K3 interface
view = function(MANAGER, "CombatGroupsView CombatGroupManager::buildView(")
check("CombatGroupRules::missingPlaces(roles)" in view and "view.mUnassigned.push_back(memberView(*creature));" in view
      and "view.mManual = isManualMode(seatId);" in view, "W2: the client gets groups, missing places and unassigned")
member_view = function(MANAGER, "CombatGroupMemberView CombatGroupManager::memberView(")
for field in ("mName", "mClassName", "mRole", "mLevel", "mHp", "mMaxHp"):
    check("view." + field + " =" in member_view and field in VIEW_H, "W2: the member view has " + field)
check("seat->setCombatGroupsView(gameMap->getCombatGroups().buildView(*seat));" in SERVER,
      "K2: the server sends the groups of the seat with its regular update")
check("writeCombatGroupsView(os, mCombatGroupsView);" in function(SEAT_DATA, "void SeatData::exportToPacketForUpdate(")
      and "readCombatGroupsView(is, groupsView)" in function(SEAT_DATA, "bool SeatData::importFromPacketForUpdate("),
      "K2: the seat update carries the group view")
check("CombatGroupsView mCombatGroupsView;" in SEAT_DATA_H, "K2: the client keeps the group view of its seat")
operations = NOTIFICATION_H.split("enum class CombatGroupOperation")[1].split("};")[0]
check(re.findall(r"^\s*(\w+),?\s*$", operations, re.M) == ["setMode", "moveMember", "createGroup", "removeGroup",
                                                             "setLeader"], "W3/W4: the operations of the window")
server_case = SERVER[SERVER.index("case ClientNotificationType::askCombatGroupEdit:"):]
server_case = server_case[:server_case.index("case ClientNotificationType::askCreatureInfos:")]
for call in ("groups.setManualMode(seatId, manual);", "groups.moveMember(seatId, creatureName, groupId);",
             "groups.createGroup(seatId);", "groups.removeGroup(seatId, groupId);",
             "groups.setChosenLeader(seatId, groupId, creatureName);"):
    check(call in server_case, "W3/W4: the server runs " + call)
check("clientSocket->getPlayer()->getSeat()->getId()" in server_case and server_case.count("endOfPacket()") == 5,
      "W4: commands only for the own seat and only complete messages")
for sender in ("sendCombatGroupMode", "sendCombatGroupMove", "sendCombatGroupCreate", "sendCombatGroupRemove",
               "sendCombatGroupLeader"):
    check("void ODClient::" + sender + "(" in CLIENT, "K3: the client can send " + sender)
check("LAST_CLIENT_NOTIFICATION_TYPE = ClientNotificationType::askCombatGroupEdit;" in GUARDS,
      "the server accepts the new message")

elapsed = time.perf_counter() - START
print('ODP_TEST_PHASE {"name":"rules","seconds":%.3f}' % elapsed)
if FAILURES:
    for failure in FAILURES:
        print("FAIL: " + failure)
    sys.exit(1)
print("combat groups ok")
