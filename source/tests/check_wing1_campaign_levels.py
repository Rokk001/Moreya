#!/usr/bin/env python3
"""Non-compiling check of the rebuilt wing 1 campaign: the tutorial, the three story levels and the bonus level.

For the wing package of wing 1 and each of its five level files the check asserts, against the fixed values of
checks/wing1_campaign_levels.json of the content repository (the sketches and tables of the wing 1 design, counted
once):

1. The wing package lists exactly the five levels in campaign order (tutorial first); only the tutorial carries
   Tutorial=1, only level 2 carries Shard=1, only the bonus level carries Bonus=1 with its Unlock qualities, and the
   story levels name their gang with the fixed number of groups, group size and kind.
2. Every map has the size of its sketch and every marked tile of the sketch: rock and impenetrable rock, earth, open
   floor, gold and water tiles; the dungeon heart (5x5 heart room of the keeper around the centre of the sketched
   heart, with the fixed number of sketch tiles that its ring covers), one neutral portal room per sketched portal
   (Rat Warren: the start portal and the second portal in the east chamber), the raid gate room of the raid seat; loot
   bags (one random Common item each, owned by the keeper), Gnomes (neutral seat 0; the Gnomes beside a portal guard it
   with the order guard at the fixed level), old traps
   and doors of seat 0 by kind (spike trap, cannon, locked wooden door), the Heartstone shard and the hidden stone (created on their tiles and brought to the heart), and the
   fixed regions (island, chambers, cave, tutorial regions, the second portal chamber).
3. The keeper starts with 0 gold, 0 mana and exactly 4 Zivs and no other creature; the entries done from the start,
   researchable ones and the free level one entries the level withholds are the fixed lists, every other skill of
   source/game/SkillType.h is forbidden (the research Portal, which the game gives with the first claimed portal, is no
   decision of the level); the [Info] block names the research level cap 1 and no creature limit (the portal rule).
4. The raid: gate tile and rotation, raid seat 2 against keeper seat 1, the countdown, the leader and the members
   (class, level, name) of the only raid group; levels without raid have no [Raid] section.
5. The goal lists (main and optional goal IDs), the shard action only in level 2, the discovery of the bonus level
   only in level 3, the time goal of the bonus level, the training goal of level 3, and the tutorial (portal off, the
   19 steps, three scripted Ghouls), and the fixed conditions of the hints that name them (Rat Warren: the second portal
   seen, Cond roomseen with the region of its chamber).

Nothing is derived from the files under test; the game is not started and nothing is compiled. Without the content
the check names the wing 1 campaign as not checked.

Usage: python -I source/tests/check_wing1_campaign_levels.py
Exit 0 and "wing 1 campaign levels ok" when every item holds.
"""
import os
import re
import sys
import time
from collections import Counter

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import campaign_packages  # noqa: E402
import content_packages  # noqa: E402

START = time.perf_counter()
FAILURES = []

ROCK, DIRT, GOLD, WATER = 3, 1, 2, 4
ROOM_HEART, ROOM_PORTAL, ROOM_GATE = 1, 4, 10
KEEPER, RAID_SEAT, NEUTRAL = 1, 2, 0
#: Sketch mark of the old traps and doors -> trap type of the level file (source/traps/TrapType.h): spike trap, cannon,
#: wooden door
OLD_TRAP_KINDS = {"F": 2, "C": 1, "D": 4}
#: Skills that are no research entry of a level and are left out of the forbidden list: the Heartstone reward and the
#: research Portal, whose level 1 the game gives with the first claimed portal (the portal rule)
NOT_RESEARCH = ("nullSkillType", "countSkill", "spellSummonChampion", "roomPortal")
NEIGHBOURS = ((1, 0), (-1, 0), (0, 1), (0, -1))


def check(condition, message):
    """Records the message as a failure when the condition does not hold."""
    if not condition:
        FAILURES.append(message)


def block(text, name):
    """Returns the body of the first section [name] ... [/name] of the text, or None."""
    found = re.search(r"^\[%s\]\n(.*?)^\[/%s\]" % (re.escape(name), re.escape(name)), text, re.S | re.M)
    return found.group(1) if found else None


def lines_of(body):
    """Returns the non-empty lines of a section body that are no comment, split at tabs."""
    return [line.split("\t") for line in (body or "").split("\n") if line.strip() and not line.startswith("#")]


def all_skills():
    """Returns the skill names of source/game/SkillType.h without the entries that are no research."""
    with open(os.path.join(ROOT, "source", "game", "SkillType.h"), encoding="utf-8") as handle:
        text = handle.read()
    body = re.search(r"enum class SkillType\s*\{(.*?)\};", text, re.S).group(1)
    names = re.findall(r"^\s*(\w+)\s*(?:=\s*\d+\s*)?,?", body, re.M)
    return [name for name in names if name not in NOT_RESEARCH]


def sketch_tiles(rows):
    """Returns {(x, y): character} of a sketch: x is the column, y counts from the bottom row (north on top)."""
    height = len(rows)
    return {(x, height - 1 - r): ch for r, row in enumerate(rows) for x, ch in enumerate(row)}


def marked(sketch, ch):
    """Returns the sorted tiles of the sketch that carry the character."""
    return sorted(tile for tile, value in sketch.items() if value == ch)


def middle(tiles):
    """Returns the middle tile of a block of tiles (the median of the columns and of the rows)."""
    xs = sorted(t[0] for t in tiles)
    ys = sorted(t[1] for t in tiles)
    return xs[len(xs) // 2], ys[len(ys) // 2]


def portal_blocks(tiles):
    """Returns the 4-connected blocks of the portal tiles of a sketch, each as a set (one portal room each)."""
    left = set(tiles)
    found = []
    while left:
        stack = [left.pop()]
        group = set()
        while stack:
            tile = stack.pop()
            group.add(tile)
            for dx, dy in NEIGHBOURS:
                other = (tile[0] + dx, tile[1] + dy)
                if other in left:
                    left.remove(other)
                    stack.append(other)
        found.append(group)
    return found


def room_key(room):
    """Sort key of a room (type, seat, tiles) whose tiles are a set."""
    return room[0], room[1], sorted(room[2])


def triggers(text):
    """Returns the triggers of the level as {name: (conditions, actions)} with the fields of each line."""
    result = {}
    for body in re.findall(r"^\[Trigger\]\n(.*?)^\[/Trigger\]", text, re.S | re.M):
        rows = lines_of(body)
        name = [r[1] for r in rows if r[0] == "Name"][0]
        result[name] = ([r[1:] for r in rows if r[0] == "Cond"], [r[1:] for r in rows if r[0] == "Action"])
    return result


def all_actions(trigs, kind):
    """Returns every action of that kind of every trigger."""
    return [a for _, actions in trigs.values() for a in actions if a[0] == kind]


def check_package(data):
    """Item 1: the entries of the wing 1 package."""
    expected = data["package"]
    found = [package for package in campaign_packages.packages(ROOT) if package[1] == 1]
    check(len(found) == 1, "wing 1: exactly one wing package expected, found %d" % len(found))
    if not found:
        return {}
    path = found[0][0]
    with open(os.path.join(str(path), "Package.cfg"), encoding="utf-8") as handle:
        entries = campaign_packages.parse_entries(handle.read())
    files = [entry.get("File") for entry in entries]
    check(files == expected["files"], "wing 1 package: levels %s, expected %s" % (files, expected["files"]))
    for entry in entries:
        name = entry.get("File")
        check(entry.get("Wing") == "1", "%s: Wing=1 expected" % name)
        check((entry.get("Tutorial") == "1") == (name in expected["tutorial"]), "%s: Tutorial flag" % name)
        check((entry.get("Shard") == "1") == (name in expected["shard"]), "%s: Shard flag" % name)
        check((entry.get("Bonus") == "1") == (name in expected["bonus"]), "%s: Bonus flag" % name)
        check(entry.get("Unlock") == expected["bonus"].get(name), "%s: Unlock %r" % (name, entry.get("Unlock")))
        guild = expected["guilds"].get(name)
        shown = ([int(entry.get("GuildGroups", "0")), int(entry.get("GuildSize", "0")), entry.get("GuildKind")]
                 if entry.get("Guild") else None)
        check(shown == guild, "%s: gang %s, expected %s" % (name, shown, guild))
        check(bool(entry.get("Title")) and bool(entry.get("Briefing")) and bool(entry.get("Debriefing")),
              "%s: title, story text and end text expected" % name)
    return {entry.get("File"): os.path.join(str(path), entry.get("File").split("/")[-1]) for entry in entries}


def check_tiles(name, level, text):
    """Item 2: map size and every marked tile of the sketch."""
    sketch = sketch_tiles(level["map"])
    width, height = len(level["map"][0]), len(level["map"])
    size = re.search(r"^(\d+) # MapSizeX\n(\d+) # MapSizeY", text, re.M)
    check(size is not None and (int(size.group(1)), int(size.group(2))) == (width, height),
          "%s: map size, expected %dx%d" % (name, width, height))
    tiles = {}
    for fields in lines_of(block(text, "Tiles")):
        if len(fields) >= 4 and fields[0].isdigit():
            tiles[int(fields[0]), int(fields[1])] = (int(fields[2]), float(fields[3]),
                                                     int(fields[4]) if len(fields) > 4 else None)
    check(len(tiles) == width * height, "%s: %d tiles listed, expected %d" % (name, len(tiles), width * height))
    hx, hy = middle(marked(sketch, "H"))
    heart = {(x, y) for x in range(hx - 2, hx + 3) for y in range(hy - 2, hy + 3)}
    ring_cover = sum(1 for tile in heart if sketch.get(tile) not in ("H", ".", "_"))
    check(ring_cover == level["heart_ring_sketch_tiles"], "%s: the heart ring covers %d sketch tiles, expected %d"
          % (name, ring_cover, level["heart_ring_sketch_tiles"]))
    gate = set(marked(sketch, "T"))
    portals = portal_blocks(marked(sketch, "P"))
    wrong = []
    for tile, ch in sorted(sketch.items()):
        got = tiles.get(tile)
        if got is None:
            continue
        kind, full, seat = got
        if tile in heart:
            ok = (kind, full, seat) == (DIRT, 0, KEEPER)
        elif ch == "T":
            ok = (kind, full, seat) == (DIRT, 0, RAID_SEAT)
        elif ch == "P":
            ok = (kind, full, seat) == (DIRT, 0, None)
        elif ch in "RI":
            ok = kind == ROCK
        elif ch == ".":
            ok = (kind, full) == (DIRT, 100)
        elif ch == "G":
            ok = (kind, full) == (GOLD, 100)
        elif ch == "W":
            ok = kind == WATER
        elif ch == "B":
            lake = sum(1 for dx, dy in NEIGHBOURS if sketch.get((tile[0] + dx, tile[1] + dy)) == "W") >= 2
            ok = kind == WATER if lake else (kind, full) == (DIRT, 0)
        else:
            ok = (kind, full) == (DIRT, 0)
        if not ok:
            wrong.append((tile, ch, got))
    check(not wrong, "%s: %d tiles differ from the sketch, first %s" % (name, len(wrong), wrong[:3]))
    rooms = []
    for body in re.findall(r"^\[Room\]\n(.*?)^\[/Room\]", block(text, "Rooms") or "", re.S | re.M):
        rows = lines_of(body)
        header = rows[0]
        count = int(header[3])
        rooms.append((int(header[0]), int(header[2]), {(int(r[0]), int(r[1])) for r in rows[1:1 + count]}))
    expected_rooms = [(ROOM_HEART, KEEPER, heart)] + [(ROOM_PORTAL, NEUTRAL, portal) for portal in portals]
    if gate:
        expected_rooms.append((ROOM_GATE, RAID_SEAT, gate))
    check(sorted(rooms, key=room_key) == sorted(expected_rooms, key=room_key),
          "%s: rooms %s differ from heart, portals and gate of the sketch"
          % (name, [(r[0], r[1], len(r[2])) for r in rooms]))
    return sketch, heart


def check_entities(name, level, text, sketch):
    """Item 2: loot bags, Gnomes and old traps on their tiles; item 3: the keeper creatures."""
    bags = lines_of(block(text, "ItemBags"))
    bag_tiles = sorted((int(float(b[3])), int(float(b[4]))) for b in bags)
    check(bag_tiles == marked(sketch, "B"), "%s: loot bags on %s, expected %s" % (name, bag_tiles, marked(sketch, "B")))
    check(all(b[0] == str(KEEPER) and b[-1] == "RandomCommon" for b in bags),
          "%s: every loot bag belongs to the keeper and holds RandomCommon" % name)
    creatures = lines_of(block(text, "Creatures"))
    keeper = [c for c in creatures if c[0] == str(KEEPER)]
    check(len(keeper) == 4 and all(c[6] in ("DefaultWorker", "Ziv") for c in keeper),
          "%s: the keeper starts with exactly 4 Zivs, found %s" % (name, [c[6] for c in keeper]))
    neutral = sorted((int(c[3]), int(c[4])) for c in creatures if c[0] == str(NEUTRAL) and c[6] == "Gnome")
    check(neutral == marked(sketch, "N"), "%s: Gnomes on %s, expected %s" % (name, neutral, marked(sketch, "N")))
    check(len(creatures) == 4 + len(neutral), "%s: no creature besides the Zivs and the Gnomes" % name)
    # The Gnomes beside a portal guard it (portal rule, owner decision 2026-12-11): the order guard at their post and
    # the fixed level of the guards
    portal_tiles = set(marked(sketch, "P"))
    guards = sorted(c for c in creatures if c[0] == str(NEUTRAL) and c[6] == "Gnome"
                    and any((int(c[3]) + dx, int(c[4]) + dy) in portal_tiles for dx, dy in NEIGHBOURS))
    guarded = sorted(n for a in all_actions(triggers(text), "order")
                     if a[1:4] == ["guard", "-1", "-"] for n in a[4:])
    check(guarded == sorted(c[1] for c in guards) and len(guards) == level.get("portal_guards", 0),
          "%s: %d portal guards with the order guard, found %s" % (name, level.get("portal_guards", 0), guarded))
    check(all(c[7] == str(level.get("portal_guard_level")) for c in guards),
          "%s: portal guards of level %s" % (name, level.get("portal_guard_level")))
    # The old traps and doors of the sketch by kind (owner decision 2026-12-09 for the bonus level): F spike trap,
    # C cannon, D locked wooden door that has to be broken
    traps = {mark: [] for mark in OLD_TRAP_KINDS}
    for body in re.findall(r"^\[Trap\]\n(.*?)^\[/Trap\]", block(text, "Traps") or "", re.S | re.M):
        rows = lines_of(body)
        check(rows[0][2] == str(NEUTRAL), "%s: trap %s belongs to no keeper (seat 0)" % (name, rows[0][1]))
        mark = next((m for m, kind in OLD_TRAP_KINDS.items() if rows[0][0] == str(kind)), None)
        check(mark is not None, "%s: trap %s has a kind the sketch does not mark (%s)" % (name, rows[0][1], rows[0][0]))
        if mark is None:
            continue
        count = int(rows[0][3])
        traps[mark] += [(int(r[0]), int(r[1])) for r in rows[1:1 + count]]
        if mark == "D":
            check(rows[1 + count:2 + count] == [["1"]], "%s: door %s is locked" % (name, rows[0][1]))
    for mark in OLD_TRAP_KINDS:
        check(sorted(traps[mark]) == marked(sketch, mark), "%s: old traps '%s' on %s, expected %s"
              % (name, mark, sorted(traps[mark]), marked(sketch, mark)))


def check_seat(name, level, text, skills):
    """Item 3: start values, skill lists, no creature limit of the level (the portal rule) and research level cap."""
    seats = re.findall(r"^\[Seat\]\n(.*?)^\[/Seat\]", block(text, "Seats") or "", re.S | re.M)
    keeper = [s for s in seats if re.search(r"^seatId\t1$", s, re.M)]
    check(len(keeper) == 1, "%s: one keeper seat expected" % name)
    if not keeper:
        return
    seat = keeper[0]
    check(re.search(r"^gold\t0$", seat, re.M) is not None, "%s: start gold 0" % name)
    check(re.search(r"^mana\t0$", seat, re.M) is not None, "%s: start mana 0" % name)

    def entries(section):
        body = block(seat, section)
        return sorted(body.split()) if body is not None else []

    check(entries("SkillDone") == sorted(level["done"]), "%s: done from the start %s" % (name, entries("SkillDone")))
    check(entries("SkillNotFree") == sorted(level["not_free"]), "%s: withheld %s" % (name, entries("SkillNotFree")))
    forbidden = sorted(s for s in skills if s not in level["done"] and s not in level["researchable"])
    check(entries("SkillNotAllowed") == forbidden, "%s: forbidden entries differ: missing %s, extra %s" % (
        name, sorted(set(forbidden) - set(entries("SkillNotAllowed"))),
        sorted(set(entries("SkillNotAllowed")) - set(forbidden))))
    check(entries("SkillPending") == [], "%s: no research queued at the start" % name)
    info = dict(r[:2] for r in lines_of(block(text, "Info")) if len(r) >= 2)
    check(info.get("CreatureLimit") is None, "%s: creature limit %s, expected none (the portal rule)"
          % (name, info.get("CreatureLimit")))
    check(info.get("ResearchLevelCap") == "1", "%s: research level cap %s, expected 1" % (name, info.get("ResearchLevelCap")))


def check_raid(name, level, text):
    """Item 4: the raid of a story level, or none."""
    raid = block(text, "Raid")
    expected = level["raid"]
    if expected is None:
        check(raid is None, "%s: no raid expected" % name)
        check(not re.search(r"^seatId\t2$", text, re.M), "%s: no raid seat expected" % name)
        return
    check(raid is not None, "%s: [Raid] section missing" % name)
    rows = lines_of(raid)
    first = {r[0]: r[1:] for r in rows}
    gate = first.get("Gate", [])
    check(gate == [str(expected["gate"][0]), str(expected["gate"][1]), str(expected["rotation"])],
          "%s: gate %s, expected %s rotation %d" % (name, gate, expected["gate"], expected["rotation"]))
    check(first.get("Seats") == [str(RAID_SEAT), str(KEEPER)], "%s: raid seat 2 against keeper 1" % name)
    check(first.get("Countdown") == [str(expected["countdown"])], "%s: countdown %s, expected %d"
          % (name, first.get("Countdown"), expected["countdown"]))
    groups = [r[1:] for r in rows if r[0] == "Group"]
    check(groups == [["1", expected["leader"]]], "%s: one raid group led by %s, found %s"
          % (name, expected["leader"], groups))
    members = Counter((r[2], int(r[3]), r[4]) for r in rows if r[0] == "Member" and r[1] == "1")
    wanted = Counter((m[0], m[1], m[2]) for m in expected["members"])
    check(members == wanted, "%s: raid members %s, expected %s" % (name, sorted(members.items()),
                                                                  sorted(wanted.items())))


def check_script(name, level, text, sketch, bonus_file):
    """Items 2 and 5: regions, goal lists, shard, stone, bonus discovery and level-specific script values."""
    trigs = triggers(text)
    key = name.lower()
    main = [a[2] for a in all_actions(trigs, "mainobjectiveid")]
    extra = [a[2] for a in all_actions(trigs, "optionalobjectiveid")]
    check(main == ["%s-main-%s" % (key, g) for g in level["main_goals"]], "%s: main goals %s" % (name, main))
    check(extra == ["%s-extra-%s" % (key, g) for g in level["optional_goals"]], "%s: optional goals %s" % (name, extra))
    regions = {r[1]: [int(v) for v in r[2:6]] for r in lines_of(block(text, "Triggers")) if r[0] == "Region"}
    for region, rect in level["regions"].items():
        check(regions.get(region) == rect, "%s: region %s %s, expected %s" % (name, region, regions.get(region), rect))
    creates = all_actions(trigs, "stonecreate")
    for ch, identity in (("K", level["shard"]), ("S", level["stone"])):
        tiles = marked(sketch, ch)
        if identity is None:
            check(not tiles, "%s: no %s expected" % (name, ch))
            continue
        made = [(int(a[1]), int(a[2])) for a in creates if a[3] == identity]
        check(len(tiles) == 1 and made == tiles, "%s: %s created on %s, expected %s" % (name, identity, made, tiles))
        home = [actions for conds, actions in trigs.values() if ["deliveredstone", identity] in conds]
        check(len(home) == 1, "%s: one trigger for %s brought to the heart" % (name, identity))
        if home and ch == "K":
            check(["shard"] in home[0], "%s: the shard brought home counts as the shard of the wing" % name)
        if home and ch == "S":
            check(["discover", bonus_file] in home[0], "%s: the stone brought home reveals the bonus level" % name)
    check(len(all_actions(trigs, "shard")) == (1 if level["shard"] else 0), "%s: shard actions" % name)
    discover = [a[1] for a in all_actions(trigs, "discover")]
    check(discover == ([level["discover"]] if level["discover"] else []), "%s: discover %s" % (name, discover))
    check(len(all_actions(trigs, "win")) >= 1, "%s: a victory trigger" % name)
    portal_off = ["portal", "1", "off"] in all_actions(trigs, "portal")
    check(portal_off == level["portal_off"], "%s: portal switched off %s" % (name, portal_off))
    ghouls = sum(1 for a in all_actions(trigs, "spawn") for c in a[5:] if c.startswith("Ghoul:"))
    check(ghouls == level["scripted_ghouls"], "%s: %d scripted Ghouls, expected %d"
          % (name, ghouls, level["scripted_ghouls"]))
    steps = sorted(int(a[2]) for a in all_actions(trigs, "tutorialstep"))
    check(steps == list(range(1, level["tutorial_steps"] + 1)), "%s: tutorial steps %s" % (name, steps))
    for trigger, conditions in level.get("hint_conditions", {}).items():
        found = trigs.get(trigger, ([], []))
        check(found[0] == conditions and any(a[0] == "tutorialhint" for a in found[1]),
              "%s: hint trigger %s with the conditions %s, found %s" % (name, trigger, conditions, found[0]))
    if "training" in level:
        conds = [c for conds, _ in trigs.values() for c in conds if c[0] == "atlevel"]
        found = sorted((c[5], int(c[4])) for c in conds if len(c) == 6 and c[2] == "4" and c[3] == ">=")
        check(found == sorted((t[0], t[1]) for t in level["training"]), "%s: training goal %s" % (name, found))
    if "time_limit_goal" in level:
        check(any(["time", str(level["time_limit_goal"])] in conds for conds, _ in trigs.values()),
              "%s: the time goal ends at %d seconds" % (name, level["time_limit_goal"]))
    if "gold_cave_ring" in level:
        x1, y1, x2, y2 = level["gold_cave_ring"]
        ring = {(x, y) for x in range(x1, x2 + 1) for y in range(y1, y2 + 1)
                if x in (x1, x2) or y in (y1, y2)}
        check(ring == set(marked(sketch, "I")), "%s: the sealed gold cave ring is the impenetrable rock of the sketch"
              % name)
        opened = set()
        for a in all_actions(trigs, "terrain"):
            if a[5] == "rock":
                ax1, ay1, ax2, ay2 = (int(v) for v in a[1:5])
                opened |= {(x, y) for x in range(min(ax1, ax2), max(ax1, ax2) + 1)
                           for y in range(min(ay1, ay2), max(ay1, ay2) + 1)}
        check(opened == ring, "%s: the first research turns exactly the cave ring into earth" % name)


def main():
    """Runs every item of the check and prints the result."""
    data = campaign_packages.content_data(ROOT, "wing1_campaign_levels")
    if data is None:
        content_packages.unchecked("check_wing1_campaign_levels", ["wing 1 campaign"])
        print("wing 1 campaign levels ok (not checked: no content)")
        return 0
    skills = all_skills()
    check(len(skills) > 60, "the skill list of source/game/SkillType.h could not be read")
    paths = check_package(data)
    bonus_file = [f for f, _ in data["package"]["bonus"].items()][0]
    for name, level in data["levels"].items():
        path = paths.get("campaign/%s.level" % name)
        if path is None or not os.path.isfile(path):
            check(False, "%s: level file missing" % name)
            continue
        with open(path, encoding="utf-8") as handle:
            text = handle.read().replace("\r\n", "\n")
        sketch, _ = check_tiles(name, level, text)
        check_entities(name, level, text, sketch)
        check_seat(name, level, text, skills)
        check_raid(name, level, text)
        check_script(name, level, text, sketch, bonus_file)
    print('ODP_TEST_PHASE {"name":"check","seconds":%.3f}' % (time.perf_counter() - START))
    for failure in FAILURES:
        print("FAIL " + failure)
    if FAILURES:
        print("wing 1 campaign levels: %d failures" % len(FAILURES))
        return 1
    print("wing 1 campaign levels ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
