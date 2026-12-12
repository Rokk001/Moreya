#!/usr/bin/env python3
"""Non-compiling check of the rooms, research and start conditions of the five wing 1 levels (wing 1 plan D1-D3, E2;
it replaces the rules WR1-WR3, WR5-WR7 of the former wing 1 rooms plan, whose maps are gone).

1. D2: for each level the skills the keeper (seat 1) has from the start, can research and may never use equal the
   fixed rows. The start skills are the [SkillDone] entries of the seat plus the free level one entries of
   config/skills.cfg that the level neither forbids ([SkillNotAllowed]) nor withholds ([SkillNotFree]); a forbidden
   skill is listed in [SkillNotAllowed]; every other skill can be researched. All skills of SkillType count (rooms,
   traps, doors, spells, keeper skills) except Summon champion, which the campaign code gives from wing 4 on. No room
   can be researched in wing 1 (the rooms of a level are given at its start); each level withholds exactly its fixed
   free level one entries (Summon Ziv in level 2, where it is researched).
2. The free level one entries stay free everywhere else: no level file outside levels/campaign/wing1 and the wing 1
   package has a [SkillNotFree] section (skirmish and multiplayer levels unchanged), and the Tavern stays in
   [FreeLevelOne] of config/skills.cfg.
3. The engine applies [SkillNotFree] (static wiring): the free level one start skips a withheld entry, its level 1 costs
   the full research points (Seat::getSkillCost in the research, the research tooltip and the AI order), the seat
   reads and writes the section in level and save files and sends it to the clients. The behaviour (no free start,
   full cost, save and load) is run by the compiled probe of source/tests/check_research_progression.py.
4. D1, D3, E2: every level starts with the heart only (no other room of the keeper), the 4 Zivs and no other keeper
   creature, 0 gold, 0 mined gold and 0 mana; its [Info] block sets the highest research level 1 and no keeper creature
   limit (the portal rule replaced the fixed limit of a level: the places of the portals count).
5. The neutral start portal of every level is the fixed 3x3 room (the Rat Warren adds its second neutral portal in the
   closed east chamber, the fixed second 3x3 room, guarded by Gnomes), and no creature or trap of another seat stands
   on the open tiles joined to the heart and the start portal.
6. Every room a trigger condition of a level waits for can be built by the keeper there or stands on the map as a
   neutral room he claims (the portal), no condition waits for a keeper trap or door, a goal door is destroyed by
   creatures (trapgone), and the bonus level keeps its fixed gold tiles to mine.
   The goals, raids and marked tiles of the sketches are checked by source/tests/check_wing1_campaign_levels.py, the
   sealing of the start by scripts/check-campaign-opening.py and the keeper rooms of the raid levels by
   source/tests/check_raid_maps.py.

All expected values are fixed (here, and the per-level rows of the wing 1 levels in checks/wing1_rooms.json of the
content repository) and were counted once on feature/wing1-campaign-levels (a7ed454b); nothing is derived from the files
under test. The game is not started and nothing is compiled.

The wing 1 levels lie in the wing package and the other levels in the content packages (scripts/campaign_packages.py,
scripts/content_packages.py); without the content the engine items run on the public levels and the wing 1 levels are
named as not checked.

Usage: python -I source/tests/check_wing1_rooms.py
Exit 0 and "wing 1 rooms ok" when every item holds.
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

LEVELS = ("Tutorial", "MoldPit", "DrownedLarder", "RatWarren", "ForgottenPit")
KEEPER = 1

# The 23 rooms of the research tree (room skills of SkillType)
ROOMS = ("roomAlchemyLab", "roomArena", "roomBridgeStone", "roomBridgeWooden", "roomCasino", "roomCrypt",
         "roomDormitory", "roomGhostRoom", "roomGuardRoom", "roomHatchery", "roomHerbGarden", "roomInfirmary",
         "roomLibrary", "roomMerchant", "roomPrison", "roomSpa", "roomTavern", "roomTemple", "roomToilet",
         "roomTorture", "roomTrainingHall", "roomTreasury", "roomWorkshop")
# The skills of SkillType (73 without nullSkillType and the counter countSkill; 72 before the research Portal) that a
# level decides on: all but Summon champion, which the campaign code gives with all Heartstone shards from wing 4 on
# (check_summon_champion.py), and the research Portal, whose level 1 the game gives with the first claimed portal and
# whose levels 2 and 3 the research level cap 1 of wing 1 refuses (the portal rule, check_portal_creature_limit.py)
SKILL_COUNT = 73
CAMPAIGN_SKILLS = ("spellSummonChampion", "roomPortal")
# The research Portal is a skill of the Rooms tab but no room that can be built
PORTAL_SKILL = "roomPortal"
# The Tavern stays a free level one entry of config/skills.cfg (skirmish and multiplayer unchanged)
FREE_TAVERN = "roomTavern"
# The keeper's start in every wing 1 level (D1): 4 Zivs, nothing else; no gold, no mined gold, no mana
WORKER_CLASS = "DefaultWorker"
WORKERS = 4
ROOM_TEMPLE = 1
ROOM_PORTAL = 4

# The fixed per-level rows of the wing 1 levels (D2 start and researchable skills and the withheld free level one
# entries, E2 keeper creature limit, D3 highest research level, the neutral portal tiles and the gold tiles of the bonus
# level) are content: they lie in checks/wing1_rooms.json of the content repository (scripts/campaign_packages.py:
# content_data), with the values counted once on feature/wing1-campaign-levels; None without content.
WING1_ROWS = campaign_packages.content_data(ROOT, "wing1_rooms")
if WING1_ROWS is not None:
    START_SKILLS = {name: tuple(skills) for name, skills in WING1_ROWS["start_skills"].items()}
    RESEARCH_SKILLS = {name: tuple(skills) for name, skills in WING1_ROWS["research_skills"].items()}
    WITHHELD = {name: tuple(skills) for name, skills in WING1_ROWS["withheld"].items()}
    RESEARCH_LEVEL_CAP = WING1_ROWS["research_level_cap"]
    PORTALS = {name: tuple(tuple(tile) for tile in tiles) for name, tiles in WING1_ROWS["portal"].items()}
    # The second portal to conquer (wing 2 plan C1, Rat Warren), counted once on feature/wing2-campaign-levels
    SECOND_PORTALS = {name: tuple(tuple(tile) for tile in tiles)
                      for name, tiles in WING1_ROWS.get("second_portal", {}).items()}
    BONUS_LEVEL = WING1_ROWS["bonus_level"]
    BONUS_GOLD_TILES = WING1_ROWS["bonus_gold_tiles"]

TILE_DIRT = 1
TILE_GOLD = 2
TILE_GEM = 6
NEIGHBOURS = ((1, 0), (-1, 0), (0, 1), (0, -1))


def check(condition, message):
    """Records the message as a failure when the condition does not hold."""
    if not condition:
        FAILURES.append(message)


def read(relative):
    """Returns the text of a file of the repository with Unix line ends; a mixed table of config/ comes joined with its
    own rows of the content (scripts/content_packages.py)."""
    return content_packages.read_text(ROOT, relative).replace("\r\n", "\n")


def wing1_level(name):
    """Returns the path of a wing 1 level in its wing package (or in the public tree), or None without the content."""
    path = campaign_packages.level_path(ROOT, name)
    return str(path) if os.path.isfile(str(path)) else None


def block(text, name):
    """Returns the body of the first section [name] ... [/name] of the text, or None."""
    found = re.search(r"^\[%s\]\n(.*?)^\[/%s\]" % (name, name), text, re.S | re.M)
    return found.group(1) if found else None


def keeper_seat(text):
    """Returns the [Seat] body of the keeper seat."""
    for body in re.findall(r"^\[Seat\]\n(.*?)^\[/Seat\]", block(text, "Seats") or "", re.S | re.M):
        if re.search(r"^seatId\t%d$" % KEEPER, body, re.M):
            return body
    return ""


def seat_list(seat, name):
    """Returns the entries of the section [name] of a seat body (empty when the seat has none)."""
    body = block(seat, name)
    return body.split() if body is not None else []


def tiles(text):
    """Returns {(x, y): (type, fullness, owner or None)} of the listed tiles."""
    result = {}
    for line in (block(text, "Tiles") or "").split("\n"):
        fields = line.split("#", 1)[0].split()
        if len(fields) >= 4:
            result[int(fields[0]), int(fields[1])] = (int(fields[2]), float(fields[3]),
                                                      int(fields[4]) if len(fields) > 4 else None)
    return result


def rooms(text):
    """Returns the rooms of the level as (type, name, seat, [tiles])."""
    result = []
    for body in re.findall(r"^\[Room\]\n(.*?)^\[/Room\]", block(text, "Rooms") or "", re.S | re.M):
        lines = [line.split() for line in body.split("\n") if line.strip() and not line.startswith("#")]
        kind, name, seat, count = int(lines[0][0]), lines[0][1], int(lines[0][2]), int(lines[0][3])
        result.append((kind, name, seat, [(int(fields[0]), int(fields[1])) for fields in lines[1:count + 1]]))
    return result


def creatures(text):
    """Returns the creatures in [Creatures] as (seat, class name, tile)."""
    result = []
    for line in (block(text, "Creatures") or "").split("\n"):
        fields = line.split("#", 1)[0].split()
        if len(fields) >= 7:
            result.append((int(fields[0]), fields[6], (int(round(float(fields[3]))), int(round(float(fields[4]))))))
    return result


def trap_tiles(text, seat):
    """Returns the tiles of the traps and doors in [Traps] that do not belong to the given seat."""
    result = []
    for body in re.findall(r"^\[Trap\]\n(.*?)^\[/Trap\]", block(text, "Traps") or "", re.S | re.M):
        lines = [line.split() for line in body.split("\n") if line.strip()]
        if int(lines[0][2]) != seat:
            result.extend((int(fields[0]), int(fields[1])) for fields in lines[1:int(lines[0][3]) + 1])
    return result


def conditions(text):
    """Returns the fields of every Cond line of the triggers."""
    return [line.split("\t") for line in (block(text, "Triggers") or "").split("\n") if line.startswith("Cond\t")]


def skill_names():
    """Returns the skills of SkillType that a level decides on (without nullSkillType, the counter countSkill and the
    campaign skills)."""
    header = read("source/game/SkillType.h")
    body = header[header.index("enum class SkillType"):]
    body = body[:body.index("};")]
    names = [name for name in re.findall(r"^\s*(\w+),?\s*$", body, re.M) if name not in ("nullSkillType", "countSkill")]
    check(len(names) == SKILL_COUNT, "SkillType must hold %d skills, found %d" % (SKILL_COUNT, len(names)))
    return [name for name in names if name not in CAMPAIGN_SKILLS]


def check_skills(name, text, free, skills):
    """Item 1 (D2) for one level; returns the rooms the keeper can build there."""
    seat = keeper_seat(text)
    done = set(seat_list(seat, "SkillDone"))
    forbidden = set(seat_list(seat, "SkillNotAllowed"))
    withheld = set(seat_list(seat, "SkillNotFree"))
    check(sorted(withheld) == sorted(WITHHELD[name]), name + ": the level must withhold exactly %s, found %s"
          % (sorted(WITHHELD[name]), sorted(withheld)))
    start = set(skill for skill in skills if skill in done or (skill in free and skill not in forbidden and
                                                               skill not in withheld))
    forbidden_skills = set(skill for skill in skills if skill in forbidden)
    research = set(skills) - start - forbidden_skills
    check(sorted(start) == sorted(START_SKILLS[name]), name + ": start skills %s, expected %s"
          % (sorted(start), sorted(START_SKILLS[name])))
    check(sorted(research) == sorted(RESEARCH_SKILLS[name]), name + ": researchable skills %s, expected %s"
          % (sorted(research), sorted(RESEARCH_SKILLS[name])))
    check(not (research & set(ROOMS)), name + ": no room can be researched in wing 1, found %s"
          % sorted(research & set(ROOMS)))
    expected_forbidden = set(skills) - set(START_SKILLS[name]) - set(RESEARCH_SKILLS[name])
    check(forbidden_skills == expected_forbidden, name + ": forbidden skills %s, expected %s"
          % (sorted(forbidden_skills), sorted(expected_forbidden)))
    check(not (done & forbidden) and not (withheld & done) and not (withheld & forbidden),
          name + ": a skill is both given and forbidden or withheld")
    check(set(CAMPAIGN_SKILLS).isdisjoint(done | forbidden | withheld),
          name + ": Summon champion and the research Portal are left to the game code")
    return set(room for room in ROOMS if room in start)


def check_start(name, text):
    """Item 4 (D1, D3, E2) for one level."""
    seat = keeper_seat(text)
    for key in ("gold", "goldMined", "mana"):
        value = re.search(r"^%s\t(\S+)$" % key, seat, re.M)
        check(value is not None and value.group(1) == "0", name + ": the keeper must start with %s 0" % key)
    keeper_rooms = [(kind, room) for kind, room, seat_id, _ in rooms(text) if seat_id == KEEPER]
    check(keeper_rooms == [(ROOM_TEMPLE, "DungeonTemple1")],
          name + ": the keeper must own no room besides the dungeon heart at the start, found %s" % keeper_rooms)
    own = [class_name for seat_id, class_name, _ in creatures(text) if seat_id == KEEPER]
    check(own == [WORKER_CLASS] * WORKERS, name + ": the keeper must start with exactly %d Zivs, found %s"
          % (WORKERS, own))
    info = block(text, "Info") or ""
    # The portal rule: no fixed creature limit of the level, the places of the portals count
    check(re.search(r"^CreatureLimit\t", info, re.M) is None,
          name + ": the level must not set a keeper creature limit (the portal rule)")
    cap = re.search(r"^ResearchLevelCap\t(\S+)$", info, re.M)
    check(cap is not None and cap.group(1) == str(RESEARCH_LEVEL_CAP),
          name + ": the highest research level must be %d" % RESEARCH_LEVEL_CAP)


def check_portal(name, text):
    """Item 5 for one level: the fixed neutral portals and no foreign creature or trap on the open tiles joined to the
    heart and the start portal (the guarded second portal lies in a closed chamber)."""
    portals = [(room, seat, fields) for kind, room, seat, fields in rooms(text) if kind == ROOM_PORTAL]
    expected = [("Portal1", 0, sorted(PORTALS[name]))]
    if name in SECOND_PORTALS:
        expected.append(("Portal2", 0, sorted(SECOND_PORTALS[name])))
    check([(room, seat, sorted(fields)) for room, seat, fields in portals] == expected,
          name + ": the neutral portals must be the fixed 3x3 rooms, found %s" % portals)
    listed = tiles(text)
    room_tiles = set(tile for _, _, _, fields in rooms(text) for tile in fields)
    start = set(tile for kind, room, seat, fields in rooms(text)
                if (kind == ROOM_TEMPLE or (kind == ROOM_PORTAL and room == "Portal1")) and seat in (KEEPER, 0)
                for tile in fields)

    def open_tile(tile):
        """A tile the workers walk on without digging: a room tile or dug dirt, gold or gem."""
        if tile in room_tiles:
            return True
        kind, fullness, _ = listed.get(tile, (TILE_DIRT, 100.0, None))
        return kind in (TILE_DIRT, TILE_GOLD, TILE_GEM) and fullness == 0.0

    joined = set(start)
    queue = list(start)
    while queue:
        tile = queue.pop(0)
        for dx, dy in NEIGHBOURS:
            other = (tile[0] + dx, tile[1] + dy)
            if other not in joined and open_tile(other):
                joined.add(other)
                queue.append(other)
    enemies = [tile for seat, _, tile in creatures(text) if seat != KEEPER and tile in joined]
    check(not enemies, name + ": creatures of another seat stand on the open tiles of heart and portal: %s" % enemies)
    traps = [tile for tile in trap_tiles(text, KEEPER) if tile in joined]
    check(not traps, name + ": traps of another seat lie on the open tiles of heart and portal: %s" % traps)


def check_winnable(name, text, built):
    """Item 6 for one level; built is the set of rooms the keeper can build there."""
    # Neutral rooms of the map (the portal) are claimed by the keeper; a condition may wait for them as well
    neutral = set(re.sub(r"\d+$", "", room) for _, room, seat, _ in rooms(text) if seat == 0)
    for fields in conditions(text):
        if fields[1] == "room" and fields[2] == str(KEEPER):
            check("room" + fields[3] in built or fields[3] in neutral, name + ": a trigger waits for the room %s that "
                  "the keeper can neither build nor claim" % fields[3])
        check(fields[1] not in ("trap", "traps"), name + ": a trigger waits for a keeper trap or door")
        if fields[1] == "trapgone":
            owners = [seat for body in re.findall(r"^\[Trap\]\n(.*?)^\[/Trap\]", block(text, "Traps") or "",
                                                  re.S | re.M) for _, trap, seat in [body.split()[:3]]
                      if trap == fields[2]]
            check(len(owners) == 1 and owners[0] != str(KEEPER), name + ": the goal door %s must be a door of "
                  "another seat that creatures destroy" % fields[2])
    if name == BONUS_LEVEL:
        gold = [tile for tile, (kind, fullness, _) in tiles(text).items() if kind == TILE_GOLD and fullness > 0.0]
        check(len(gold) == BONUS_GOLD_TILES, "%s: %d gold tiles, expected %d" % (name, len(gold), BONUS_GOLD_TILES))


def check_engine():
    """Items 2 and 3: the free level one entries stay free elsewhere and the engine applies [SkillNotFree]."""
    # [FreeLevelOne] is an own row block of config/skills.cfg (content package core-config)
    if content_packages.has_content(ROOT):
        skills = read("config/skills.cfg")
        free = block(skills, "FreeLevelOne").split()
        check(FREE_TAVERN in free, "the Tavern must stay a free level one entry of config/skills.cfg")
    else:
        free = []
        content_packages.unchecked("check_wing1_rooms", ["[FreeLevelOne] of config/skills.cfg"])
    # The levels/ folder of the public tree and of every content package (the wing 1 package lies outside of them)
    for levels in content_packages.data_folders(ROOT, "levels"):
        for folder, _, names in os.walk(str(levels)):
            for file_name in names:
                path = os.path.join(folder, file_name)
                if not file_name.endswith(".level") or os.path.dirname(path) == os.path.join(str(levels), "campaign",
                                                                                             "wing1"):
                    continue
                with open(path, encoding="utf-8", errors="replace") as handle:
                    check("[SkillNotFree]" not in handle.read(), content_packages.relative_path(ROOT, path) +
                          ": only the wing 1 levels withhold a free level one entry")
    seat = read("source/game/Seat.cpp")
    check("!skill->isFreeLevelOne() || isSkillNotAllowed(type) || isSkillNotFree(type)" in seat,
          "the free level one start must skip a withheld entry")
    check('str == "[SkillNotFree]"' in seat and 'os << "[SkillNotFree]"' in seat and 'os << "[/SkillNotFree]"' in seat,
          "the seat must read and write [SkillNotFree] in level and save files")
    check(seat.count("getSkillCost(") >= 3 and "skill->getNeededSkillPoints(level, isSkillNotFree(type))" in seat,
          "the research must pay the full level 1 cost of a withheld entry")
    check("mCurrentSkill->getNeededSkillPoints(" not in seat, "the research must use Seat::getSkillCost")
    seat_data = read("source/game/SeatData.cpp")
    check(seat_data.count("mSkillNotFree") >= 3, "the withheld entries must be sent to the clients")
    check("seat.getSkillCost(left," in read("source/ai/AiResearch.cpp"), "the AI must order research by its real cost")
    check("localPlayerSeat->getSkillCost(resType, level + 1)" in read("source/modes/GameMode.cpp"),
          "the research tooltip must show the real cost")
    probe = read("source/tests/check_research_progression.py")
    check("a withheld free level one entry is not given at the start" in probe and
          "the withheld list survives a save and load" in probe,
          "the compiled research probe must run the withheld entry and its save and load")
    return free


def main():
    """Runs every item of the check and prints the result."""
    room_skills = [skill for skill in re.findall(r"^\s*(room[A-Z]\w*),", read("source/game/SkillType.h"), re.M)
                   if skill != PORTAL_SKILL]
    check(sorted(room_skills) == sorted(ROOMS), "the room skills changed: %s" % sorted(room_skills))
    skills = skill_names()
    free = check_engine()
    missing = [name for name in LEVELS if wing1_level(name) is None or WING1_ROWS is None]
    check(not missing or not content_packages.has_content(ROOT), "wing 1 levels or rows missing although the content "
          "is present: %s" % missing)
    content_packages.unchecked("check_wing1_rooms", ["wing 1 level " + name for name in missing])
    if WING1_ROWS is not None:
        check(sorted(START_SKILLS) == sorted(RESEARCH_SKILLS) == sorted(WITHHELD) ==
              sorted(PORTALS) == sorted(LEVELS), "the rows of checks/wing1_rooms.json must name the %d levels"
              % len(LEVELS))
    for name in LEVELS:
        if name in missing:
            continue
        with open(wing1_level(name), encoding="utf-8") as handle:
            text = handle.read().replace("\r\n", "\n")
        built = check_skills(name, text, free, skills)
        check_start(name, text)
        check_portal(name, text)
        check_winnable(name, text, built)
    print('ODP_TEST_PHASE {"name":"check","seconds":%.3f}' % (time.perf_counter() - START))
    for failure in FAILURES:
        print("FAIL " + failure)
    if FAILURES:
        print("wing 1 rooms: %d failures" % len(FAILURES))
        return 1
    print("wing 1 rooms ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
