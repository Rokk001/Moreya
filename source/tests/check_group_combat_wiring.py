#!/usr/bin/env python3
"""Non-compiling check of the wiring of the group combat: the permanent groups of every faction in every mode (combat
system G1 and K-D1, replacing the forming against a raid of raid plan R1 G1, FQ 9 and G8), workers and the Shadow Lord in
no group, AI keepers, fixed templates of raid members, saving and loading (modes, alarm runners, chosen leaders and the
alarm state of the groups), config keys V1/C5. The [GroupCombat] block also holds the aggro values of every creature
(combat system V1; their rules are checked by check_aggro_rules.py); the rules of the permanent groups are checked by
check_combat_groups.py.

A Python model written from the rules computes fixed scenarios (who is a group member, the round trip of a running
group fight through the [CombatGroups] section) and the C++ sources are checked for the statements that implement them:
CombatGroupManager, Creature, GameMap, MapHandler, the level script and config/global.cfg. Nothing is compiled and the
game is not started; the integration build compiles and runs the code.

Usage: python -I source/tests/check_group_combat_wiring.py
Exit 0 and "group combat wiring ok" when every item holds.
"""
import os
import re
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import content_packages  # noqa: E402

#: True when the content packages are present: config/global.cfg is a mixed table whose own rows come from them
CONTENT = content_packages.has_content(ROOT)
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


MANAGER = read("source/game/CombatGroupManager.cpp")
CREATURE = read("source/entities/Creature.cpp")
GAME_MAP = read("source/gamemap/GameMap.cpp")
MAP_HANDLER = read("source/gamemap/MapHandler.cpp")
SCRIPT = read("source/gamemap/LevelScript.cpp")
SCRIPT_H = read("source/gamemap/LevelScript.h")
RUNNER = read("source/gamemap/LevelScriptRunner.cpp")
#: config/global.cfg as the game reads it, with its own rows from the content
GLOBAL_CFG = content_packages.read_text(ROOT, "config/global.cfg")
CONFIG_MANAGER = read("source/utils/ConfigManager.cpp")
CMAKE = read("CMakeLists.txt")

# ------------------------------------------------------------------------------------------------ V1 / C5 config
# The keys of the [GroupCombat] block counted once for this branch: value and whether the simulation still sets it.
# The tank aggro keys GroupAggroAdjacentTiles and GroupAggroMemorySeconds are gone with the tank aggro (raid plan G5,
# replaced by the aggro list of every creature); the forming and dissolving distances GroupFormingDistance and
# GroupDissolveDistance are gone with the groups that formed against a raid (replaced by the permanent groups, combat
# system G1). GroupAlarmGatherMaxSeconds and GroupNeutralDistance are first estimates of the campaign world
# simulation (K4); the Aggro keys are the aggro list's values (first estimates, the switch shares the owner's), read by
# Creature; AggroFightEndSeconds also ends the search of a group after an alarm.
EXPECTED_KEYS = {
    "GroupRetreatHealthShare": ("0.5", False),
    "GroupRetreatMaxSeconds": ("30", False),
    "GroupRetreatCooldownSeconds": ("30", False),
    "GroupGatherRadius": ("3", False),
    "GroupAlarmGatherMaxSeconds": ("30", False),
    "GroupNeutralDistance": ("5", False),
    "GroupFormationRowSpacing": ("1", False),
    "GroupFormationRowWidth": ("6", False),
    "GroupFormationTolerance": ("2", False),
    "GroupTankSkillGroups": ("tank", False),
    "GroupHealerSkillGroups": ("healer", False),
    "GroupSupporterSkillGroups": ("supporter", False),
    "GroupRangedSkillGroups": ("marksman mage", False),
    "AggroPerDamage": ("1", False),
    "AggroPerHeal": ("0.5", False),
    "AggroCriticalFactor": ("2", False),
    "AggroTauntBonus": ("1000", False),
    "AggroPerAction": ("10", False),
    "AggroSwitchShareMelee": ("1.1", False),
    "AggroSwitchShareRanged": ("1.3", False),
    "AggroFightEndSeconds": ("10", False),
}
PLACEHOLDER = "PLACEHOLDER: set by simulation R3"
#: The keys whose documentation line marks them as first estimates of the campaign world simulation (K4)
K4_ESTIMATES = {"GroupAlarmGatherMaxSeconds", "GroupNeutralDistance", "AggroPerDamage", "AggroPerHeal",
                "AggroCriticalFactor", "AggroTauntBonus", "AggroPerAction", "AggroFightEndSeconds"}
K4_MARK = "Set by the campaign world simulation (K4); first estimate"

if CONTENT:
    block = GLOBAL_CFG.split("[GroupCombat]")[1].split("[/GroupCombat]")[0]
    values = {}
    for line in block.splitlines():
        words = line.split("#")[0].split()
        if words:
            values[words[0]] = " ".join(words[1:])
    check(values == {key: value for key, (value, _) in EXPECTED_KEYS.items()}, "V1: [GroupCombat] keys " + repr(values))
    documentation = GLOBAL_CFG.split("[GroupCombat]")[0]
    for key, (_, placeholder) in EXPECTED_KEYS.items():
        lines = [line for line in documentation.splitlines() if re.match(r"#\s+" + key + r"\s", line)]
        check(len(lines) == 1, "V1: one documentation line for " + key)
        if lines:
            check((PLACEHOLDER in lines[0]) == placeholder, "V1: placeholder mark of " + key)
            check((K4_MARK in lines[0]) == (key in K4_ESTIMATES), "V1: first estimate mark of " + key)
else:
    # Without the content the [GroupCombat] rows are not there: the models run with the expected values
    values = {key: value for key, (value, _) in EXPECTED_KEYS.items()}
    content_packages.unchecked("check_group_combat_wiring", ["V1 keys and documentation of the [GroupCombat] block "
                                                             "of config/global.cfg"])

read_keys = set(re.findall(r'groupConfig\("(\w+)"\)', MANAGER)) | \
    set(re.findall(r'getGroupCombatConfigWords\("(\w+)"\)', MANAGER)) | \
    set(re.findall(r'getGroupCombatConfigDouble\("(\w+)"\)', CREATURE))
check(read_keys == set(EXPECTED_KEYS), "V1: the code reads exactly the configured keys " + repr(sorted(read_keys)))
# No fixed number in the code of the manager: only 0, 1, -1 (no value) and 17 (digits of a saved double); the group
# size and the places of 1-1-3 are named constants of CombatGroupRules
CODE_ONLY = re.sub(r'"[^"\n]*"', '""', re.sub(r"//[^\n]*", "", re.sub(r"/\*.*?\*/", "", MANAGER, flags=re.S)))
numbers = set(re.findall(r"(?<![\w.])(\d+(?:\.\d+)?)(?![\w.])", CODE_ONLY))
check(numbers <= {"0", "1", "0.0", "1.0", "17"}, "C5: fixed numbers in CombatGroupManager.cpp " + repr(numbers))
check('nextParam == "[GroupCombat]"' in function(CONFIG_MANAGER, "bool ConfigManager::loadGlobalConfig("),
      "V1: global.cfg reads the [GroupCombat] block")
for source in ("game/CombatGroupManager.cpp", "game/CombatGroupRules.cpp", "creatureaction/CreatureActionGroupFollow.cpp",
               "creatureaction/CreatureActionGroupRetreat.cpp"):
    check("${SRC}/" + source in CMAKE, "the build lists " + source)

# ------------------------------------------------------------------------------------------------ G1 members


def is_keeper_seat(seat):
    """Model of CombatGroupManager::isKeeperSeat: not the neutral seat 0 and not a hero seat."""
    return seat["id"] != 0 and seat["faction"] != "Hero"


def can_be_member(creature, seats):
    """Model of CombatGroupManager::isGroupFighter with canStayInKeeperGroup / canStayInOtherGroup: every living
    fighter of every seat, no worker and no Shadow Lord; a keeper's creature in the hand stays a member, a hero or
    neutral creature only on the map."""
    if creature["worker"] or creature["champion"] or not creature["alive"] or creature["raid"]:
        return False
    return is_keeper_seat(seats[creature["seat"]]) or creature["on_map"]


SEATS = {
    0: {"id": 0, "faction": "Rogue", "team": 0, "player": ""},
    1: {"id": 1, "faction": "Keeper", "team": 1, "player": "Human"},
    2: {"id": 2, "faction": "Keeper", "team": 2, "player": "AI"},
    3: {"id": 3, "faction": "Hero", "team": 3, "player": "AI"},
}


def creature(seat, worker=False, champion=False, on_map=True):
    """A creature of the scenarios."""
    return {"seat": seat, "worker": worker, "champion": champion, "alive": True, "raid": False, "on_map": on_map}


check(can_be_member(creature(1), SEATS), "G1: a keeper's fighter is in a group without any raid (K-D1)")
check(can_be_member(creature(2), SEATS), "G1/C4: the fighters of an AI keeper are in groups too")
check(can_be_member(creature(3), SEATS), "H2: heroes are in groups")
check(can_be_member(creature(0), SEATS), "N1: neutral creatures are in groups")
check(not can_be_member(creature(1, worker=True), SEATS), "G1: workers are never group members")
check(not can_be_member(creature(1, champion=True), SEATS), "K-D18: the Shadow Lord is in no group")
check(can_be_member(creature(1, on_map=False), SEATS), "G1: a keeper's creature in the hand stays in its group")

stay = function(MANAGER, "bool CombatGroupManager::canStayInKeeperGroup(")
check("isGroupFighter(creature)" in stay and "return false;" in stay and "isInHand" not in stay and
      "isPossessed" not in stay, "G1/A10: no worker and no Shadow Lord; the hand and the possession keep the member")
fighter = function(MANAGER, "bool CombatGroupManager::isGroupFighter(")
check("isWorker()" in fighter and "isChampion()" in fighter, "G1/K-D18: workers and the Shadow Lord are no fighters")
other = function(MANAGER, "bool CombatGroupManager::canStayInOtherGroup(")
check("isGroupFighter(creature)" in other and "isKeeperSeat(creature->getSeat())" not in other and
      "isKeeperSeat(creature.getSeat())" in other, "H2/N1: heroes and neutral creatures of their own seat")
active = function(MANAGER, "bool CombatGroupManager::isActiveRaidMember(")
check("isGroupFighter(creature)" in active, "G1: no worker and no Shadow Lord in a raid group")
keeper_seat = function(MANAGER, "bool CombatGroupManager::isKeeperSeat(")
check('getFaction() != "Hero"' in keeper_seat and "isRogueSeat()" in keeper_seat, "G1: keeper seats")
keeper_groups = function(MANAGER, "void CombatGroupManager::updateKeeperGroups(")
for body, name in ((keeper_groups, "updateKeeperGroups"), (stay, "canStayInKeeperGroup"), (keeper_seat, "isKeeperSeat")):
    check("getIsHuman" not in body and "getPlayer" not in body, "C4: " + name + " treats AI and human keepers alike")
for removed in ("removeEndedGroups", "GroupFormingDistance", "GroupDissolveDistance", "formingSquared"):
    check(removed not in MANAGER, "G1 (K-D1) replaces the forming and dissolving against a raid: no " + removed)

# ------------------------------------------------------------------------------------------------ every mode
update = function(MANAGER, "void CombatGroupManager::update()")
check(re.search(r"\{\s*if\(isEmpty\(\)\)\s*return;", update) is None, "K-D1: the groups are updated in every mode")
check("raid[it->second.mRaidGroupId].push_back(creature);" in update, "G10: the raid comes only from the registry")
for call in ("removeLeavers(byName, raid);", "updateRaidGroups(raid);", "updateKeeperGroups(creatures);",
             "updateOtherGroups(creatures);", "updateAlarmRunners(creatures, byName);"):
    check(call in update, "G1: the update runs " + call)
# The manager gives no aggro and no target: the aggro list of every creature works in and out of groups
check("notifyAttacked" not in MANAGER and "getFightTarget" not in MANAGER, "C8: no aggro and no target from the groups")
check("mMembersInFight.find(creatureName) != mMembersInFight.end()" in
      function(MANAGER, "bool CombatGroupManager::isInFight("), "a creature is in a group fight only by its group")
handle_group = function(CREATURE, "void Creature::handleCombatGroup()")
check(handle_group.index("isInGatheredGroup(getName())") < handle_group.index("CreatureActionGroupFollow"),
      "G7/G8: a member of a keeper's group that has not gathered keeps its actions (does its work)")
export_body = function(MANAGER, "void CombatGroupManager::exportToStream(")
check("if(!hasRegistry && (!isGameSave || isEmpty()))" in export_body,
      "C8: a level file without raid writes no [CombatGroups] section; a saved game writes the running groups")
misc = function(GAME_MAP, "unsigned long int GameMap::doMiscUpkeep(")
server = misc[misc.index("if(isServerGameMap())\n    {\n        for(Seat* seat : mSeats)"):]
check("mCombatGroups->update();" in server[:server.index("ge->doUpkeep()")], "the server updates the groups per turn")
for folder in ("levels/skirmish", "levels/multiplayer"):
    directory = os.path.join(ROOT, folder)
    for name in sorted(os.listdir(directory)):
        if not name.endswith(".level"):
            continue
        with open(os.path.join(directory, name), encoding="utf-8", errors="replace") as handle:
            text = handle.read()
        check("[CombatGroups]" not in text and "raidmember" not in text and "raidleader" not in text,
              "C8: " + folder + "/" + name + " has no raid and no saved groups (the groups form when the game runs)")
# ------------------------------------------------------------------------------------------------ fixed templates
apply = function(MANAGER, "void CombatGroupManager::applyFixedTemplates(")
check("getSkillTemplateName() == it->second.mTemplate" in apply and "setFixedSkillTemplate(it->second.mTemplate)" in apply,
      "FQ8: raid members get their fixed template")
fixed = function(CREATURE, "bool Creature::setFixedSkillTemplate(")
check("tree.getTemplates(group)" in fixed and "templates[i]->mName == templateName" in fixed and
      "CreatureSkillTree::resetBuild(" in fixed, "FQ8: the fixed template is the named template of the skill group")
respec = function(CREATURE, "void Creature::upkeepSkillTree()")
check("hasFixedSkillTemplate(getName())" in respec, "FQ8: the reset window cannot change a fixed template")
choice = function(CREATURE, "void Creature::updateSkillPoints()")
check("chooseTemplate" in choice and "getCombatGroups" not in choice, "FQ8: keeper creatures keep choosing themselves")
parse = function(SCRIPT, "bool parseAction(")
check('type == "raidmember"' in parse and 'type == "raidleader"' in parse, "the script reads raidmember and raidleader")
check('(t[3] == "-") ? std::string() : t[3]' in parse, "raidmember - means no fixed template")
write = function(SCRIPT, "void writeAction(")
check('os << "raidmember\\t"' in write and 'os << "raidleader\\t"' in write, "the script writes both actions")
run = function(RUNNER, "void runAction(")
check("registerRaidMember(name, static_cast<uint32_t>(action.mNumber), action.mText)" in run and
      "resolveCreatureNames(gameMap, script, action.mCreatureNames)" in run, "raidmember accepts names and parties")
check("setRaidLeader(static_cast<uint32_t>(action.mNumber), action.mText)" in run, "raidleader names the leader")
check("Action  raidmember" in SCRIPT_H and "Action  raidleader" in SCRIPT_H, "the script format documents both")


def resolve_template(group_templates, name):
    """Model of the template lookup of Creature::setFixedSkillTemplate: the position of the name in its group."""
    return group_templates.index(name) if name in group_templates else -1


check(resolve_template(["Berserker", "Guardian", "Warlord"], "Guardian") == 1, "FQ8: Guardian is template 1")
check(resolve_template(["Marksman", "Hunter", "Skirmisher"], "Guardian") == -1, "FQ8: a foreign template is refused")

# ------------------------------------------------------------------------------------------------ C3 save and load
export = function(MANAGER, "void CombatGroupManager::exportToStream(")
load = function(MANAGER, "bool CombatGroupManager::importFromStream(")


def written_fields(statement):
    """The member names a writer statement writes, in order (a mapping keeps the name of the member)."""
    fields = []
    for part in statement.split("<<")[1:]:
        match = re.search(r"\b(?:group|it->second)\.m(\w+)", part)
        if match:
            fields.append(match.group(1))
        elif re.search(r"\bit->first\b", part):
            fields.append("Key")
    return fields


def read_fields(statement, names):
    """The member names a reader statement reads, in order; local variables are mapped with names."""
    fields = []
    for part in statement.split(">>")[1:]:
        token = part.strip().split()[0].rstrip(")")
        match = re.match(r"(?:group|entry)\.m(\w+)", token)
        fields.append(match.group(1) if match else names.get(token, token))
    return fields


group_writer = export[export.index('os << "Group\\t"'):]
group_writer = group_writer[:group_writer.index(";")]
group_reader = load[load.index("line >> group.mId"):]
group_reader = group_reader[:group_reader.index("))")]
written = written_fields(group_writer)
read_back = read_fields(group_reader, {"isRaid": "IsRaid", "leader": "Leader", "target": "Target",
                                       "retreating": "Retreating", "nbMembers": "Members"})
check(written == read_back, "C3: the Group line is read in the order it is written " + repr((written, read_back)))
check(written == ["Id", "IsRaid", "SeatId", "RaidGroupId", "Leader", "Target", "FacingX", "FacingY", "LastLeaderX",
                  "LastLeaderY", "Retreating", "RetreatX", "RetreatY", "RetreatSeconds", "RetreatCooldown", "Members"],
      "C3: every state of a group is saved " + repr(written))
# K2: the chosen leader and the alarm follow the members, so that the Group lines of older saves still load
alarm_writer = export[export.index('os << "\\t" << nameOrDash(group.mChosenLeader)'):]
alarm_writer = alarm_writer[:alarm_writer.index(";")]
alarm_reader = load[load.index("line >> alarm >> group.mGatherX"):]
alarm_reader = alarm_reader[:alarm_reader.index("))")]
alarm_written = written_fields(alarm_writer.replace("static_cast<uint32_t>(group.mAlarm)", "group.mAlarm"))
alarm_read = ["ChosenLeader"] + read_fields(alarm_reader, {"alarm": "Alarm"})
check(alarm_written == alarm_read == ["ChosenLeader", "Alarm", "GatherX", "GatherY", "SearchX", "SearchY",
                                      "AlarmSeconds", "AlarmQuietSeconds"],
      "C3/K2: the alarm fields of the Group line are read in the order they are written " +
      repr((alarm_written, alarm_read)))
check("if(line >> chosenLeader)" in load and "group.mChosenLeader = dashToEmpty(chosenLeader);" in load and
      "group.mAlarm = static_cast<GroupAlarm>(alarm);" in load and
      "alarm > static_cast<uint32_t>(GroupAlarm::searching)" in load,
      "C3/K2: the alarm fields are optional, an unknown alarm refuses the line")
for writer, reader in (('os << "Mode\\t" << seatId << "\\t" << MODE_MANUAL', "line >> seatId >> mode"),
                       ('os << "AlarmRunner\\t" << it->first << "\\t" << it->second.mName',
                        "line >> seatId >> runner.mName >> runner.mRoomX >> runner.mRoomY >> runner.mEnemyX >> "
                        "runner.mEnemyY")):
    check(writer in export and reader in load, "C3/K2: line written and read alike: " + reader)
check(export.index("if(isGameSave)") < export.index('"Mode\\t"') and
      export.index("if(isGameSave)") < export.index('"AlarmRunner\\t"'),
      "C3/K2: the modes and the alarm runners are written in saved games only")
for assignment in ("group.mIsRaid = (isRaid != 0);", "group.mRetreating = (retreating != 0);",
                   "group.mLeader = dashToEmpty(leader);", "group.mTarget = dashToEmpty(target);",
                   "group.mMembers.push_back(member);"):
    check(assignment in load, "C3: the reader restores " + assignment)
for writer, reader in (('os << "RaidGroup\\t" << it->first << "\\t" << nameOrDash(it->second)', "line >> raidGroupId >> leader"),
                       ('os << "RaidMember\\t" << it->first << "\\t" << it->second.mRaidGroupId << "\\t" << nameOrDash(it->second.mTemplate)',
                        "line >> name >> raidGroupId >> templateName"),
                       ('os << "NextGroupId\\t" << mNextGroupId', "line >> nextId")):
    check(writer in export and reader in load, "C3: line written and read alike: " + reader)
# The Aggro lines of the tank aggro are no longer written; an older save that has them still loads and drops them
check('"Aggro' not in export and 'if(token == "Aggro")' in load and "line >> name >> tank >> turnsLeft" in load,
      "C3: the Aggro lines of older saves are read and dropped")
check("if(isGameSave)" in export and export.index("RaidMember") < export.index("if(isGameSave)"),
      "C3: the raid registry is level data, the running state is written in saved games")
check("os.precision(17)" in export, "C3: the numbers are saved with all their digits")
# MapHandler: written last, read last and optional, so that older levels and saves load as before
writer = function(MAP_HANDLER, "bool writeGameMapToFile(")
check(writer.index("[/RelationshipState]") < writer.index("getCombatGroups().exportToStream(levelFile, isGameSave)")
      < writer.index("SafeSave::closeWritten(levelFile)"), "C3: the section is written after the relationship state")
reader = function(MAP_HANDLER, "bool readGameMapFromFile(")
optional = reader[reader.index('if(nextParam == "[RelationshipState]")'):]
check(optional.index("if(!(levelFile >> nextParam))") < optional.index('if(nextParam == "[CombatGroups]")'),
      "C3: the reader looks for the optional section after the relationship state")
check("getCombatGroups().importFromStream(levelFile)" in optional, "C3: the section is read by the manager")
check("mCombatGroups->clear();" in function(GAME_MAP, "bool GameMap::loadLevel("), "C3: a new load starts empty")
check("def read_combat_groups(s):" in read("source/tests/check_save_games_load.py"),
      "C3: the saved game model reads the section")


def export_model(state, older=False):
    """Model of exportToStream for a saved game; older=True writes the lines of a save before K2 (no modes, no
    alarm runners, Group lines without the alarm fields)."""
    lines = ["[CombatGroups]"]
    for raid_id, leader in sorted(state["leaders"].items()):
        lines.append("RaidGroup\t%d\t%s" % (raid_id, leader or "-"))
    for name, (raid_id, template) in sorted(state["members"].items()):
        lines.append("RaidMember\t%s\t%d\t%s" % (name, raid_id, template or "-"))
    lines.append("NextGroupId\t%d" % state["next"])
    if not older:
        for seat in sorted(state["manual"]):
            lines.append("Mode\t%d\tmanual" % seat)
        for seat, runner in sorted(state["runners"].items()):
            lines.append("\t".join(["AlarmRunner", str(seat), runner[0]] + [str(value) for value in runner[1:]]))
    for g in state["groups"]:
        fields = ["Group", str(g["id"]), "1" if g["raid"] else "0", str(g["seat"]), str(g["raidGroup"]),
                  g["leader"] or "-", g["target"] or "-", repr(g["facing"][0]), repr(g["facing"][1]),
                  str(g["last"][0]), str(g["last"][1]), "1" if g["retreating"] else "0",
                  str(g["retreat"][0]), str(g["retreat"][1]), repr(g["seconds"]), repr(g["cooldown"]),
                  str(len(g["members"]))] + g["members"]
        if not older:
            fields += [g["chosen"] or "-", str(g["alarm"]), str(g["gather"][0]), str(g["gather"][1]),
                       str(g["search"][0]), str(g["search"][1]), repr(g["alarmSeconds"]), repr(g["quietSeconds"])]
        lines.append("\t".join(fields))
    lines.append("[/CombatGroups]")
    return "\n".join(lines) + "\n"


def import_model(text):
    """Model of importFromStream: the Aggro lines of older saves are read and dropped; a Group line without the alarm
    fields gets no chosen leader and no alarm."""
    state = {"leaders": {}, "members": {}, "next": 1, "manual": set(), "runners": {}, "groups": []}
    for line in text.splitlines()[1:]:
        f = line.split()
        if f[0] == "[/CombatGroups]":
            return state
        if f[0] == "RaidGroup":
            if f[2] != "-":
                state["leaders"][int(f[1])] = f[2]
        elif f[0] == "RaidMember":
            state["members"][f[1]] = (int(f[2]), "" if f[3] == "-" else f[3])
        elif f[0] == "NextGroupId":
            state["next"] = max(state["next"], int(f[1]))
        elif f[0] == "Mode":
            if f[2] not in ("manual", "automatic"):
                raise AssertionError("invalid Mode line")
            if f[2] == "manual":
                state["manual"].add(int(f[1]))
        elif f[0] == "AlarmRunner":
            state["runners"][int(f[1])] = (f[2], int(f[3]), int(f[4]), int(f[5]), int(f[6]))
        elif f[0] == "Group":
            count = int(f[16])
            group = {"id": int(f[1]), "raid": f[2] != "0", "seat": int(f[3]), "raidGroup": int(f[4]),
                     "leader": "" if f[5] == "-" else f[5], "target": "" if f[6] == "-" else f[6],
                     "facing": (float(f[7]), float(f[8])), "last": (int(f[9]), int(f[10])),
                     "retreating": f[11] != "0", "retreat": (int(f[12]), int(f[13])),
                     "seconds": float(f[14]), "cooldown": float(f[15]), "members": f[17:17 + count],
                     "chosen": "", "alarm": 0, "gather": (0, 0), "search": (0, 0), "alarmSeconds": 0.0,
                     "quietSeconds": 0.0}
            alarm = f[17 + count:]
            if alarm:
                if len(alarm) != 8 or int(alarm[1]) > 2:
                    raise AssertionError("invalid alarm fields")
                group.update({"chosen": "" if alarm[0] == "-" else alarm[0], "alarm": int(alarm[1]),
                              "gather": (int(alarm[2]), int(alarm[3])), "search": (int(alarm[4]), int(alarm[5])),
                              "alarmSeconds": float(alarm[6]), "quietSeconds": float(alarm[7])})
            state["groups"].append(group)
        elif f[0] == "Aggro":
            if len(f) != 4:
                raise AssertionError("invalid Aggro line")
    raise AssertionError("no end tag")


# A running group fight: a group of five of the raid group 1 with its leader and a fixed template, the keeper's
# group retreating, a second keeper's group searching after a guard room alarm with the leader the keeper chose in
# manual mode, the alarm runner of keeper 2
RUNNING = {
    "leaders": {1: "Castellan"},
    "members": {"Castellan": (1, "Guardian"), "Knight7": (1, ""), "Priest2": (1, "Healer")},
    "next": 4,
    "manual": {1},
    "runners": {2: ("Imp5", 12, 7, 20, 9)},
    "groups": [
        {"id": 1, "raid": True, "seat": 4, "raidGroup": 1, "leader": "Castellan", "target": "Troll3",
         "facing": (-0.7071067811865476, 0.7071067811865476), "last": (40, 12), "retreating": False, "retreat": (0, 0),
         "seconds": 0.0, "cooldown": 12.857142857142858, "members": ["Castellan", "Knight7", "Priest2"],
         "chosen": "", "alarm": 0, "gather": (0, 0), "search": (0, 0), "alarmSeconds": 0.0, "quietSeconds": 0.0},
        {"id": 2, "raid": False, "seat": 1, "raidGroup": 0, "leader": "Troll3", "target": "", "facing": (1.0, 0.0),
         "last": (30, 20), "retreating": True, "retreat": (22, 20), "seconds": 3.5714285714285716, "cooldown": 0.0,
         "members": ["Orc4", "Troll3", "Wizard9"], "chosen": "", "alarm": 0, "gather": (0, 0), "search": (0, 0),
         "alarmSeconds": 0.0, "quietSeconds": 0.0},
        {"id": 3, "raid": False, "seat": 1, "raidGroup": 0, "leader": "Ogre1", "target": "", "facing": (0.0, 1.0),
         "last": (14, 8), "retreating": False, "retreat": (0, 0), "seconds": 0.0, "cooldown": 0.0,
         "members": ["Ogre1", "Shaman2"], "chosen": "Ogre1", "alarm": 2, "gather": (12, 7), "search": (20, 9),
         "alarmSeconds": 4.2857142857142856, "quietSeconds": 1.4285714285714286},
    ],
}
check(import_model(export_model(RUNNING)) == RUNNING, "C3: a running group fight is saved and loaded one to one")
OLDER = export_model(RUNNING).replace("[/CombatGroups]", "Aggro\tOrc4\tCastellan\t6\n[/CombatGroups]")
check(import_model(OLDER) == RUNNING, "C3: an older save with an Aggro line loads and drops it")
# A save written before K2: no modes, no runners, Group lines without the alarm fields: every group loads without
# chosen leader and without alarm, every seat in automatic mode
BEFORE_K2 = import_model(export_model(RUNNING, older=True))
check(BEFORE_K2["manual"] == set() and BEFORE_K2["runners"] == {} and
      [(g["id"], g["members"], g["chosen"], g["alarm"]) for g in BEFORE_K2["groups"]] ==
      [(1, ["Castellan", "Knight7", "Priest2"], "", 0), (2, ["Orc4", "Troll3", "Wizard9"], "", 0),
       (3, ["Ogre1", "Shaman2"], "", 0)], "C3/K2: a save before K2 loads without modes and alarms")

elapsed = time.perf_counter() - START
print('ODP_TEST_PHASE {"name":"wiring","seconds":%.3f}' % elapsed)
if FAILURES:
    for failure in FAILURES:
        print("FAIL: " + failure)
    sys.exit(1)
print("group combat wiring ok")
