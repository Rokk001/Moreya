#!/usr/bin/env python3
"""Non-compiling check of the rebuilt campaign maps of Moreya (raid plan R5, MAP1-MAP4, MAP7, CS2-CS5, RA1, RA5, RA9).

Every story level of the wing packages must have the Moreya gate at its fixed tile (the central tile of the only hero
portal room, owned by the raid seat), a [Raid] section whose groups have the fixed sizes of the structure table, the
named leader(s) of the structure table, members with a fixed skill template each, the attacked keeper as target, a
treasury of that keeper (on the wing 1 story levels MoldPit, DrownedLarder and RatWarren: no keeper room besides the
heart, the former room tiles, if any, claimable floor, a treasury buildable from the start that the raid plunders by
room type), a main goal completed by "Cond raid defeated", exactly its fixed main goals and victory triggers, every
victory requiring "Cond raid defeated" and the reached state of every main goal (RA9), and no more creatures or spawns
for the keeper than the level had before the rebuild (wing 1: the 4 Zivs of the start conditions and no spawn).
Heartstone shards are found (brought home) in exactly DrownedLarder, PlasteredPoets and CryptOfTears; the stone to a bonus level
is found in exactly the third story level of its wing (wing 1 plan A2, J6: the campaign counts the stone only there).
Bonus levels and the tutorial of wing 1 have no raid, no shard, no discovery and no kept minion.

All expected values are fixed here from the plan's tables (structure table, guild table, table "Gate, path and
phase-1 area per story map") and from the level files before the rebuild (keeper creatures and spawns, counted once on
feature/raid-campaign-r5-d at a22f08005); nothing is derived from the files under test. The game is not started and
nothing is compiled.

Every wing level lives in a wing package of the content (scripts/campaign_packages.py); without the content the check
names the levels it could not check.

Usage: python -I source/tests/check_raid_maps.py
Exit 0 and "raid maps ok" when every item holds.
"""
import os
import re
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import campaign_packages  # noqa: E402
import content_packages  # noqa: E402
START = time.perf_counter()
FAILURES = []

# Story levels in campaign order: (map, gate tile, raid group sizes, leader of each group (None: not fixed),
# accepted names of the named leader of the last group). Wings 4 to 6 are designed new and have no package yet.
# Wing 1: the gates stand in the outer wall of the map (owner's decision of 2026-11-23, check_moreya_gate_wall.py); the
# rows of the rebuilt wing 1 are counted once on feature/wing1-campaign-levels (a7ed454b); the wing 1 gates moved one
# tile inward on 2026-12-09 (owner's approval of the gate rule for wing 1).
STORY = (
    ("MoldPit", (20, 38), (5,), (None,), ("HinnerkHumpen",)),
    ("DrownedLarder", (1, 22), (5,), (None,), ("GesineGruetze",)),
    ("RatWarren", (23, 1), (10,), (None,), ("KalleKrummbogen",)),
    # Wing 2 (member tables of the wing 2 design, counted once on feature/wing2-campaign-levels): two groups of five,
    # in level 3 two troupes of ten, each group with its own leader
    ("FoolsGoldShaft", (25, 50), (5, 5), ("GustavGoldzahn", None), ("KunoKohlenstaub",)),
    ("PlasteredPoets", (54, 28), (5, 5), ("ReimundReimlos", None), ("SelmaSonett",)),
    ("CircusFlatBroke", (28, 1), (10, 10), ("ZoraZuckerbrot", None), ("MaxManege",)),
    # Wing 3 (guild table of the wing 3 plan E1, counted once on feature/wing3-levels): one group of ten in levels 1
    # and 2, one raid of twenty-five in level 3, each with its one leader
    ("Ossuary", (1, 29), (10,), (None,), ("SigiSonde",)),
    ("WailingChamber", (58, 29), (10,), (None,), ("KarlKorn",)),
    ("CryptOfTears", (35, 1), (25,), (None,), ("ErnaErbgut",)),
)

# Bonus levels in campaign order with the story level of their wing whose hidden stone discovers them: the third story
# level of every wing (wing 1 plan A2, J6; Campaign::STONE_LEVEL_ORDER), counted from the structure table.
BONUS = (
    ("ForgottenPit", "RatWarren"),
    ("BuriedGallery", "CircusFlatBroke"),
    ("SealedCrypt", "CryptOfTears"),
)

# The tutorial of the campaign (wing 1 package, Tutorial=1): no story level, no raid, no shard, no discovery.
TUTORIALS = ("Tutorial",)

# The levels that hide a Heartstone shard: level 2 of wings 1 and 2, level 3 of wing 3 (wing 3 plan C6).
SHARD_LEVELS = ("DrownedLarder", "PlasteredPoets", "CryptOfTears")

# Keeper seat creatures in [Creatures] and creatures spawned or generated for the keeper seat by the level script,
# counted once before the rebuild; the rebuild adds none (MAP7, no extra troops for the keeper). The rebuilt wing 1
# starts with the 4 Zivs and spawns nothing for the keeper (wing 1 plan D1, counted on feature/wing1-campaign-levels).
KEEPER_BEFORE = {
    "MoldPit": (4, 0), "DrownedLarder": (4, 0), "RatWarren": (4, 0),
    # Wing 2 (start conditions of the wing 2 design): the 4 Zivs, no spawn
    "FoolsGoldShaft": (4, 0), "PlasteredPoets": (4, 0),
    # Wing 2 level 3: the 4 Zivs and the boss, the mother-in-law, in the boss room (counted on feature/wing2-boss)
    "CircusFlatBroke": (5, 0),
    # Wing 3 (start conditions of the wing 3 plan C1): the 4 Zivs, no spawn; level 3 the 4 Zivs and the boss, the
    # Testator, in the boss room (counted on feature/wing3-levels)
    "Ossuary": (4, 0), "WailingChamber": (4, 0), "CryptOfTears": (5, 0),
}

# RA9: the main goals of each story level (the kept main goals of the table "Per-map goals after the rebuild" plus
# the raid goal) and the triggers that may win it, counted once on feature/raid-campaign-r5 after the RA9 repair, the
# rebuilt wing 1 (goals of the wing 1 plan G1-goals) on feature/wing1-campaign-levels, wing 2 on
# feature/wing2-campaign-levels, wing 3 (goal table of the wing 3 plan H1) on feature/wing3-levels; wings 4 to 6 have
# no package yet: 9 levels, 26 main goals, 9 victory triggers. Every victory trigger must require "Cond raid defeated"
# and the reached state of every main goal of its level.
MAIN_GOALS = {
    "MoldPit": (("moldpit-main-rooms", "moldpit-main-raid"), ("victory",)),
    "DrownedLarder": (("drownedlarder-main-library", "drownedlarder-main-research", "drownedlarder-main-healer",
                       "drownedlarder-main-raid"), ("victory",)),
    "RatWarren": (("ratwarren-main-hall", "ratwarren-main-training", "ratwarren-main-raid"), ("victory",)),
    # Wing 2 (goal tables of the wing 2 design, counted once on feature/wing2-campaign-levels)
    "FoolsGoldShaft": (("foolsgoldshaft-main-rooms", "foolsgoldshaft-main-trap", "foolsgoldshaft-main-raid"),
                       ("victory",)),
    "PlasteredPoets": (("plasteredpoets-main-lab", "plasteredpoets-main-strength", "plasteredpoets-main-trap",
                        "plasteredpoets-main-raid"), ("victory",)),
    "CircusFlatBroke": (("circusflatbroke-main-rooms", "circusflatbroke-main-trap", "circusflatbroke-main-raid"),
                        ("victory",)),
    # Wing 3 (goal table of the wing 3 plan H1, counted once on feature/wing3-levels)
    "Ossuary": (("ossuary-main-rooms", "ossuary-main-skeleton", "ossuary-main-raid"), ("victory",)),
    "WailingChamber": (("wailingchamber-main-ghostroom", "wailingchamber-main-raid"), ("victory",)),
    "CryptOfTears": (("cryptoftears-main-torture", "cryptoftears-main-raid"), ("victory",)),
}

# Skill templates a raid member may be fixed to (fighter templates of config/creatureSkills.cfg; workers do not raid).
# The role groups of the creature roster: one template per path, named after the path.
TEMPLATES = frozenset((
    "Ironclad", "Evader", "Regenerator", "Mender", "Renewer", "Warder", "Empowerer", "Blighter", "Binder",
    "Slayer", "Reaver", "Ravager", "Assassin", "Venomist", "Whirlwind", "Sharpshooter", "Poisoner", "Barrager",
    "Sparkcaller", "Witherer", "Pyromancer",
))

# Wing 1 plan D1 (formerly wing 1 rooms plan WR9): on these story maps the keeper starts with no room besides the
# dungeon heart and builds every treasury himself; the raid plunders the treasuries he built (MAP2). Fixed per map: the
# tiles of the keeper rooms removed from the map, which are claimable floor now (dug, owned by no seat). The rebuilt
# wing 1 maps were drawn new without such rooms, so no tile is left over (counted on feature/wing1-campaign-levels).
BUILT_TREASURY_MAPS = {
    "MoldPit": (),
    "DrownedLarder": (),
    "RatWarren": (),
    # Wing 2 starts with the heart only (level 3 with the heart hidden in the boss room), no tile left over
    "FoolsGoldShaft": (),
    "PlasteredPoets": (),
    "CircusFlatBroke": (),
    # Wing 3 starts with the heart only (level 3 with the heart visible in the boss room), no tile left over
    "Ossuary": (),
    "WailingChamber": (),
    "CryptOfTears": (),
}
# Story maps whose keeper has a boss room around the dungeon heart (BossRoom line; wing 2 level 3 variant A, wing 3
# level 3 variant shared). Variant A: the keeper owns the dungeon heart in the boss room, which the game hides behind the
# boss; variant shared: the heart stands visible beside the boss and shares its health with him. Either way the keeper
# owns no other room at the start (as every other story map)
BOSS_ROOM_MAPS = ("CircusFlatBroke", "CryptOfTears")

PORTAL_WAVE_ROOM = 10
TREASURY_ROOM = 3
DUNGEON_TEMPLE_ROOM = 1
RAID_ACTIONS = ("raidmember", "raidleader", "raidopen", "raidcountdown")


def check(condition, message):
    """Records the message as a failure when the condition does not hold."""
    if not condition:
        FAILURES.append(message)


def read(relative):
    """Returns the text of a file of the repository with Unix line ends; a mixed table comes with its own rows of the
    content (scripts/content_packages.py)."""
    return content_packages.read_text(ROOT, relative).replace("\r\n", "\n")


def section(text, name):
    """Returns the body of the top-level section [name] ... [/name], or None when the level has none.

    A section of the same name nested in another section (such as the [Creatures] of the wave data inside a hero
    portal [Room]) is skipped: only a header that stands outside every other open section counts.
    """
    stack = []
    body = None
    for line in text.split("\n"):
        marker = re.fullmatch(r"\[(/?)(\w+)\]", line.split("#", 1)[0].strip())
        if body is not None and not (marker and marker.group(1) and marker.group(2) == name and stack == [name]):
            body.append(line)
        if marker is None:
            continue
        tag = marker.group(2)
        if not marker.group(1):
            if not stack and tag == name and body is None:
                body = []
            stack.append(tag)
        elif tag in stack:
            while stack.pop() != tag:
                pass
            if body is not None and not stack:
                return "\n".join(body) + "\n"
    return None


def rows(body):
    """Returns the tab or space separated fields of the non-empty, non-comment lines of a section body."""
    result = []
    for line in (body or "").split("\n"):
        line = line.split("#", 1)[0].strip()
        if line:
            result.append(line.split())
    return result


def seats(text):
    """Returns {seatId: {key: value}} of the [Seats] section."""
    result = {}
    for block in re.findall(r"\[Seat\](.*?)\[/Seat\]", section(text, "Seats") or "", re.S):
        values = {}
        for fields in rows(block):
            if len(fields) == 2 and not fields[0].startswith("["):
                values[fields[0]] = fields[1]
        if "seatId" in values:
            result[int(values["seatId"])] = values
    return result


def human_seat(text):
    """Returns the seat id of the human keeper, or None."""
    humans = [seat for seat, values in seats(text).items() if values.get("player") == "Human"]
    return humans[0] if len(humans) == 1 else None


def rooms(text):
    """Returns the rooms of the level as (type, name, seat, [tiles])."""
    result = []
    for block in re.findall(r"\[Room\](.*?)\[/Room\]", section(text, "Rooms") or "", re.S):
        lines = rows(block)
        if not lines or len(lines[0]) < 4:
            continue
        kind, name, seat, count = int(lines[0][0]), lines[0][1], int(lines[0][2]), int(lines[0][3])
        tiles = [(int(fields[0]), int(fields[1])) for fields in lines[1:count + 1]]
        result.append((kind, name, seat, tiles))
    return result


def traps(text):
    """Returns the traps of the level (doors included) as (type, name, seat, [tiles])."""
    result = []
    for block in re.findall(r"\[Trap\](.*?)\[/Trap\]", section(text, "Traps") or "", re.S):
        lines = rows(block)
        if not lines or len(lines[0]) < 4:
            continue
        kind, name, seat, count = int(lines[0][0]), lines[0][1], int(lines[0][2]), int(lines[0][3])
        tiles = [(int(fields[0]), int(fields[1])) for fields in lines[1:count + 1]]
        result.append((kind, name, seat, tiles))
    return result


def triggers(text):
    """Returns the triggers of the level as (name, [condition fields], [action fields])."""
    result = []
    for block in re.findall(r"\[Trigger\](.*?)\[/Trigger\]", section(text, "Triggers") or "", re.S):
        lines = [line.strip().split("\t") for line in block.split("\n") if line.strip()]
        name = next((fields[1] for fields in lines if fields[0] == "Name" and len(fields) > 1), "")
        conditions = [fields for fields in lines if fields[0] == "Cond"]
        actions = [fields for fields in lines if fields[0] == "Action"]
        result.append((name, conditions, actions))
    return result


def brought_home(conditions, human):
    """True when the trigger requires an item to be brought to the keeper's heart."""
    for fields in conditions:
        if len(fields) == 5 and fields[1] == "reached" and fields[3] == "heart" and fields[4] == str(human):
            return True
        if len(fields) == 3 and fields[1] == "deliveredstone":
            return True
    return False


def keeper_creatures(text, human):
    """Returns (creatures of the keeper seat in [Creatures], creatures spawned or generated for it by script)."""
    placed = sum(1 for fields in rows(section(text, "Creatures")) if fields[0] == str(human))
    spawned = 0
    for _, _, actions in triggers(text):
        for fields in actions:
            if len(fields) > 2 and fields[1] == "spawn" and fields[2] == str(human):
                spawned += sum(1 for token in fields[6:] if ":" in token)
            elif len(fields) > 2 and fields[1] == "generate" and fields[2] == str(human):
                spawned += sum(1 for token in fields[3:] if ":" in token)
    return placed, spawned


def check_raid(name, text, human, gate, sizes, fixed_leaders, leader_names):
    """Checks the gate, the [Raid] section, the groups, their leaders and members of one story level."""
    raid = section(text, "Raid")
    check(raid is not None, name + ": no [Raid] section")
    if raid is None:
        return None
    lines = rows(raid)
    gates = [fields for fields in lines if fields[0] == "Gate"]
    check(len(gates) == 1 and len(gates[0]) == 4 and (int(gates[0][1]), int(gates[0][2])) == gate,
          name + ": the Moreya gate must stand at %d,%d" % gate)
    seat_lines = [fields for fields in lines if fields[0] == "Seats"]
    raid_seat = None
    if len(seat_lines) == 1 and len(seat_lines[0]) == 3:
        raid_seat, target = int(seat_lines[0][1]), int(seat_lines[0][2])
        check(target == human, name + ": the raid must attack the human keeper's seat %d" % human)
        check(seats(text).get(raid_seat, {}).get("faction") not in (None, "Keeper"),
              name + ": the raid seat %d must be a hero seat" % raid_seat)
    else:
        check(False, name + ": the [Raid] section needs one Seats line")
    # RA1: the gate is the central tile of the only hero portal room, which belongs to the raid seat.
    portals = [room for room in rooms(text) if room[0] == PORTAL_WAVE_ROOM]
    check(len(portals) == 1, name + ": exactly one hero portal room (the gate) must remain, found %d" % len(portals))
    if len(portals) == 1:
        _, _, owner, tiles = portals[0]
        centre = (round(sum(x for x, _ in tiles) / len(tiles)), round(sum(y for _, y in tiles) / len(tiles)))
        check(owner == raid_seat and centre == gate and gate in tiles,
              name + ": the gate room must belong to the raid seat and be centred on the gate tile")
        # RA1: no other room and no trap or door stands on a tile of the gate room (a door on the gate tile hides the
        # gate room from the raid, which then comes without the gate)
        others = [other[1] for other in rooms(text) + traps(text)
                  if other[1] != portals[0][1] and set(other[3]) & set(tiles)]
        check(not others, name + ": no other building may stand on the gate room, found %s" % others)
    groups = [fields for fields in lines if fields[0] == "Group"]
    members = [fields for fields in lines if fields[0] == "Member"]
    check([len(fields) for fields in groups] == [3] * len(groups) and len(groups) == len(sizes),
          name + ": the raid needs %d group(s)" % len(sizes))
    for fields in members:
        check(len(fields) == 6, name + ": malformed Member line " + " ".join(fields))
    members = [fields for fields in members if len(fields) == 6]
    if len(groups) != len(sizes):
        return raid_seat
    for index, (fields, size, fixed) in enumerate(zip(groups, sizes, fixed_leaders)):
        group_id, leader = fields[1], fields[2]
        own = [member for member in members if member[1] == group_id]
        check(len(own) == size, name + ": raid group %s must have %d members, found %d" % (group_id, size, len(own)))
        for member in own:
            check(member[5] in TEMPLATES, name + ": raid member %s of group %s needs a fixed fighter skill template, has %s"
                  % (member[4], group_id, member[5]))
            check(member[3].isdigit() and int(member[3]) > 0, name + ": raid member level must be a positive number")
        last = index == len(groups) - 1
        expected = leader_names if last else fixed
        if expected is not None:
            check(leader in expected, name + ": raid group %s must be led by %s, found %s"
                  % (group_id, " or ".join(expected), leader))
            check(any(member[4] == leader for member in own),
                  name + ": the leader %s must be a member of raid group %s" % (leader, group_id))
        else:
            check(leader not in leader_names, name + ": the named leader comes with the last raid group, not group " + group_id)
    named = [member for member in members if member[4] in leader_names]
    check(len(named) == 1, name + ": the named leader must be exactly one raid member")
    return raid_seat


def seat_skills(text, human, block):
    """Returns the skill names of the section [block] of the seat of the human keeper."""
    for seat_block in re.findall(r"\[Seat\](.*?)\[/Seat\]", section(text, "Seats") or "", re.S):
        if re.search(r"^seatId\s+%d\s*$" % human, seat_block, re.M):
            found = re.search(r"\[%s\](.*?)\[/%s\]" % (block, block), seat_block, re.S)
            return set(found.group(1).split()) if found else set()
    return set()


def check_built_treasury(name, text, human, tiles):
    """WR9: the keeper owns no room besides the dungeon heart, the tiles of the removed keeper rooms are claimable
    floor, the keeper can build a treasury from the start, and the raid plunders the treasuries of the keeper by room
    type, so it plunders the treasuries he built (MAP2)."""
    keeper_rooms = [(kind, room) for kind, room, seat, _ in rooms(text) if seat == human]
    check(keeper_rooms == [(DUNGEON_TEMPLE_ROOM, "DungeonTemple1")],
          name + ": the keeper must own no room besides the dungeon heart at the start, found %s" % keeper_rooms)
    if name in BOSS_ROOM_MAPS:
        # Every tile of the heart lies in the boss room of the keeper (its BossRoom line, with or without its variant)
        line = re.search(r"^BossRoom\s+%d\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)(?:\s+(?:hidden|shared))?\s*$" % human,
                         text, re.M)
        heart = [room_tiles for kind, _, seat, room_tiles in rooms(text) if kind == DUNGEON_TEMPLE_ROOM and seat == human]
        inside = False
        if line is not None and heart:
            x1, y1, x2, y2 = (int(value) for value in line.groups())
            inside = all(min(x1, x2) <= x <= max(x1, x2) and min(y1, y2) <= y <= max(y1, y2) for x, y in heart[0])
        check(inside, name + ": the dungeon heart of the keeper lies in its boss room (BossRoom line)")
    listed = {}
    for fields in rows(section(text, "Tiles")):
        if len(fields) >= 4 and fields[0].isdigit() and fields[1].isdigit():
            listed[int(fields[0]), int(fields[1])] = fields[2:]
    for x, y in tiles:
        check(listed.get((x, y)) == ["1", "0"],
              name + ": the former keeper room tile %d,%d must be claimable floor (dug, no owner), found %s"
              % (x, y, listed.get((x, y))))
    room_tiles = set(tile for _, _, _, fields in rooms(text) for tile in fields)
    check(not (room_tiles & set(tiles)), name + ": a former keeper room tile still belongs to a room")
    skills = read("config/skills.cfg")
    free = skills[skills.index("[FreeLevelOne]"):skills.index("[/FreeLevelOne]")].split()
    check("roomTreasury" not in seat_skills(text, human, "SkillNotAllowed") and
          "roomTreasury" not in seat_skills(text, human, "SkillNotFree") and
          ("roomTreasury" in free or "roomTreasury" in seat_skills(text, human, "SkillDone")),
          name + ": the keeper must be able to build a treasury from the start")
    manager = read("source/game/RaidManager.cpp")
    start = manager.index("std::vector<Room*> RaidManager::plunderableRooms() const")
    plunderable = manager[start:manager.index("\n}\n", start)]
    check("RoomType::treasury" in plunderable and "mGameMap.getRoomsByType(type)" in plunderable and
          "getName()" not in plunderable,
          name + ": the raid must plunder every treasury of the keeper by its room type, the built ones included")


def check_victory(name, text, human):
    """Checks the main goal 'raid defeated' and that every victory of the keeper requires the defeated raid and the
    reached state of every main goal of the level (RA9), with the fixed main goals and victory triggers."""
    all_triggers = triggers(text)
    main_goals = {fields[3] for _, _, actions in all_triggers for fields in actions
                  if len(fields) >= 5 and fields[1] == "mainobjectiveid" and fields[2] == str(human)}
    raid_goals = set()
    for trigger, conditions, actions in all_triggers:
        if ["Cond", "raid", "defeated"] in conditions:
            raid_goals.update(fields[3] for fields in actions if len(fields) == 5 and fields[1] == "objectivestate"
                              and fields[2] == str(human) and fields[4] == "reached" and fields[3] in main_goals)
    check(bool(raid_goals), name + ": a main goal of the keeper must be reached by 'Cond raid defeated'")
    fixed_goals, fixed_victories = MAIN_GOALS[name]
    check(sorted(main_goals) == sorted(fixed_goals),
          name + ": the main goals must be exactly %s, found %s" % (", ".join(fixed_goals), ", ".join(sorted(main_goals))))
    victories = []
    for trigger, conditions, actions in all_triggers:
        if not any(len(fields) >= 3 and fields[1] == "win" for fields in actions):
            continue
        victories.append(trigger)
        check(["Cond", "raid", "defeated"] in conditions,
              name + ": the victory of trigger %s must require 'Cond raid defeated'" % trigger)
        for goal in fixed_goals:
            check(["Cond", "objective", str(human), goal, "reached"] in conditions,
                  name + ": the victory of trigger %s must require the main goal %s" % (trigger, goal))
    check(victories == list(fixed_victories),
          name + ": the victory triggers must be exactly %s, found %s" % (", ".join(fixed_victories), ", ".join(victories)))


def main():
    """Runs every item of the check and prints the result."""
    # The wing packages: all 25 levels (the tutorial included) with the content repository, none without it
    campaign = campaign_packages.definition_text(ROOT)
    configured = re.findall(r"^File=campaign/(\w+)\.level\s*$", campaign, re.M)
    story_names = campaign_packages.checked_names(ROOT, [entry[0] for entry in STORY])
    bonus_names = campaign_packages.checked_names(ROOT, [entry[0] for entry in BONUS])
    tutorial_names = campaign_packages.checked_names(ROOT, list(TUTORIALS))
    content_packages.unchecked("check_raid_maps", [entry[0] for entry in STORY + BONUS
                                                   if entry[0] not in story_names + bonus_names] +
                               [name for name in TUTORIALS if name not in tutorial_names])
    check(sorted(configured) == sorted(story_names + bonus_names + tutorial_names),
          "the packages must list exactly the story and bonus levels of the structure table and the tutorial")
    discover_expected = {first: "campaign/%s.level" % bonus for bonus, first in BONUS}

    for name, gate, sizes, fixed_leaders, leader_names in STORY:
        if name not in story_names:
            continue
        text = campaign_packages.read_level(ROOT, name).replace("\r\n", "\n")
        human = human_seat(text)
        check(human is not None, name + ": no single human keeper seat")
        if human is None:
            continue
        check_raid(name, text, human, gate, sizes, fixed_leaders, leader_names)
        if name in BUILT_TREASURY_MAPS:
            check_built_treasury(name, text, human, BUILT_TREASURY_MAPS[name])
        else:
            check(any(room[0] == TREASURY_ROOM and room[2] == human for room in rooms(text)),
                  name + ": the keeper needs a treasury the raid can plunder")
        check_victory(name, text, human)
        placed, spawned = keeper_creatures(text, human)
        before = KEEPER_BEFORE[name]
        check(placed <= before[0], name + ": %d keeper creatures placed, at most %d allowed" % (placed, before[0]))
        check(spawned <= before[1], name + ": %d keeper creatures spawned by script, at most %d allowed"
              % (spawned, before[1]))

    for name in story_names + bonus_names + tutorial_names:
        text = campaign_packages.read_level(ROOT, name).replace("\r\n", "\n")
        human = human_seat(text)
        all_triggers = triggers(text)
        shards = [(trigger, conditions) for trigger, conditions, actions in all_triggers
                  for fields in actions if fields[1:2] == ["shard"]]
        discovers = [(trigger, conditions, fields[2] if len(fields) > 2 else "") for trigger, conditions, actions
                     in all_triggers for fields in actions if fields[1:2] == ["discover"]]
        if name in SHARD_LEVELS:
            check(len(shards) > 0, name + ": the Heartstone shard is missing (Action shard)")
        else:
            check(not shards,
                  name + ": only level 2 of a wing (DrownedLarder, PlasteredPoets) hides a Heartstone shard")
        for trigger, conditions in shards:
            check(brought_home(conditions, human), name + ": the shard of trigger %s must be brought home" % trigger)
        targets = {target for _, _, target in discovers}
        if name in discover_expected:
            check(targets == {discover_expected[name]}, name + ": the hidden stone must discover exactly "
                  + discover_expected[name] + ", found " + ", ".join(sorted(targets)))
        else:
            check(not targets, name + ": only the third story level of a wing discovers a bonus level, found "
                  + ", ".join(sorted(targets)))
        for trigger, conditions, _ in discovers:
            check(brought_home(conditions, human), name + ": the stone of trigger %s must be brought home" % trigger)
        check(not any(fields[1:2] == ["keepminion"] for _, _, actions in all_triggers for fields in actions),
              name + ": nothing is carried to the next level (keepminion)")

    # Bonus levels and the tutorial have no raid
    for name in bonus_names + tutorial_names:
        text = campaign_packages.read_level(ROOT, name).replace("\r\n", "\n")
        check(section(text, "Raid") is None, name + ": a bonus level has no raid ([Raid] section)")
        groups = section(text, "CombatGroups")
        check(not any(fields[0] in ("RaidGroup", "RaidMember") for fields in rows(groups)),
              name + ": a bonus level has no raid groups")
        all_triggers = triggers(text)
        check(not any(fields[1:2] == ["raid"] for _, conditions, _ in all_triggers for fields in conditions),
              name + ": a bonus level has no raid conditions")
        check(not any(len(fields) > 1 and fields[1] in RAID_ACTIONS for _, _, actions in all_triggers for fields in actions),
              name + ": a bonus level has no raid actions")
        check(not any(room[0] == PORTAL_WAVE_ROOM for room in rooms(text)), name + ": a bonus level has no hero portal")

    seconds = time.perf_counter() - START
    print('ODP_TEST_PHASE {"name":"check","seconds":%.3f}' % seconds)
    for failure in FAILURES:
        print("FAIL " + failure)
    if FAILURES:
        print("raid maps: %d failures" % len(FAILURES))
        return 1
    print("raid maps ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
