#!/usr/bin/env python3
"""Non-compiling check of the wing 2 campaign (The Blood Mines): the three story levels and the bonus level.

For the wing package of wing 2 and each of its four level files the check asserts, against the fixed values of
checks/wing2_campaign_levels.json of the content repository (the sketches and tables of the wing 2 design, counted
once):

1. The wing package lists exactly the four levels in campaign order after wing 1; only level 2 carries Shard=1, only
   the bonus level carries Bonus=1 with its Unlock qualities, and the story levels name their band with both leaders
   (Warden, GuildLeader, GuildFirstLeader), the fixed number of groups, group size and kind, banner and portrait.
2. Every map has the size of its sketch and every marked tile of the sketch: rock and impenetrable rock, earth, open
   floor and gold tiles; the dungeon heart (5x5 heart room of the keeper around the centre of the sketched heart, with
   the fixed number of sketch tiles that its ring covers) or, in level 3, the 5x5 boss room as claimed floor of the
   keeper with its BossRoom line and the 5x5 heart room of the keeper on exactly its tiles (boss room variant A: the
   game hides that heart behind the boss); one neutral portal room per sketched portal, the start portal first at
   the fixed distance from the sketched heart or boss room; the raid gate room of the raid seat; the chests (item gift
   boxes with one random Common item, owned by the keeper; the hidden chest with no open floor beside it), the herb
   bundles (herb and count per sketch letter), the neutral Gnomes (level and the guard order of the portal guards),
   the old traps and doors of seat 0 by kind (locked old door, boulder, spike and gas trap), the Heartstone shard and
   the hidden stone (created on their tiles and brought home: to the heart, in level 3 to the boss room) and the fixed
   regions.
3. The keeper starts with 0 gold, 0 mana and exactly 4 Zivs and, in level 3, the boss (class, level and tile of the
   fixed values, standing in the boss room) and no other creature of his own; the entries done from
   the start and the researchable ones are the fixed lists, every other skill of source/game/SkillType.h is forbidden
   (the research Portal, which the game gives with the first claimed portal, is no decision of the level); no entry
   is withheld; the [Info] block names the research level cap 2 and no creature limit (the portal rule).
4. The band: gate tile and rotation, raid seat 2 against keeper seat 1, the countdown, the interval, the escape share,
   the two raid groups with their leaders and the members of each group (class, level, name, template); the bonus
   level has no [Raid] section and no raid seat.
5. The goal lists (main and optional goal IDs), the tutorial hints by number, the six band messages of a story level,
   the shard action only in level 2, the discovery of the bonus level only in level 3, the time goal of the bonus
   level.

Nothing is derived from the files under test; the game is not started and nothing is compiled. Without the content
the check names the wing 2 campaign as not checked.

Usage: python -I source/tests/check_wing2_campaign_levels.py
Exit 0 and "wing 2 campaign levels ok" when every item holds.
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

ROCK, DIRT, GOLD = 3, 1, 2
ROOM_HEART, ROOM_PORTAL, ROOM_GATE = 1, 4, 10
KEEPER, RAID_SEAT, NEUTRAL = 1, 2, 0
ITEM_BOX = "13"
#: Sketch mark of the old traps and doors -> trap type of the level file (source/traps/TrapType.h): locked wooden
#: door, boulder trap, spike trap, gas trap
OLD_TRAP_KINDS = {"D": 4, "O": 3, "F": 2, "Y": 10}
#: Sketch letter of a herb bundle -> herb of config/potions.cfg
HERB_MARKS = {"b": "Bloodroot", "e": "Ironfern", "m": "Moonlily"}
#: Skills that are no research entry of a level and are left out of the forbidden list: the Heartstone reward and the
#: research Portal, whose level 1 the game gives with the first claimed portal (the portal rule)
NOT_RESEARCH = ("nullSkillType", "countSkill", "spellSummonChampion", "roomPortal")
NEIGHBOURS = ((1, 0), (-1, 0), (0, 1), (0, -1))
OPEN_MARKS = "_PTHMXKSNDOFY" + "".join(HERB_MARKS)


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


def blocks_of(tiles):
    """Returns the 4-connected blocks of the tiles, each sorted, the blocks sorted."""
    left = set(tiles)
    found = []
    while left:
        stack = [left.pop()]
        group = []
        while stack:
            tile = stack.pop()
            group.append(tile)
            for dx, dy in NEIGHBOURS:
                other = (tile[0] + dx, tile[1] + dy)
                if other in left:
                    left.remove(other)
                    stack.append(other)
        found.append(sorted(group))
    return sorted(found)


def gap(first, second):
    """Returns the number of tiles between two blocks along the axis that separates them (0 when they touch)."""
    fx = [t[0] for t in first]
    fy = [t[1] for t in first]
    sx = [t[0] for t in second]
    sy = [t[1] for t in second]
    dx = max(min(sx) - max(fx), min(fx) - max(sx), 0)
    dy = max(min(sy) - max(fy), min(fy) - max(sy), 0)
    return max(dx, dy) - 1 if max(dx, dy) > 0 else 0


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
    """Item 1: the entries of the wing 2 package and the campaign order (wing 2 after wing 1)."""
    expected = data["package"]
    packages = campaign_packages.packages(ROOT)
    found = [package for package in packages if package[1] == 2]
    check(len(found) == 1, "wing 2: exactly one wing package expected, found %d" % len(found))
    wings = [package[1] for package in packages]
    check(1 in wings and wings.index(2) > wings.index(1) if 2 in wings else False,
          "wing 2: its package follows the package of wing 1 in the campaign order, found wings %s" % wings)
    if not found:
        return {}
    path = found[0][0]
    with open(os.path.join(str(path), "Package.cfg"), encoding="utf-8") as handle:
        entries = campaign_packages.parse_entries(handle.read())
    files = [entry.get("File") for entry in entries]
    check(files == expected["files"], "wing 2 package: levels %s, expected %s" % (files, expected["files"]))
    for entry in entries:
        name = entry.get("File")
        check(entry.get("Wing") == "2", "%s: Wing=2 expected" % name)
        check(entry.get("Tutorial") is None, "%s: no tutorial in wing 2" % name)
        check((entry.get("Shard") == "1") == (name in expected["shard"]), "%s: Shard flag" % name)
        check((entry.get("Bonus") == "1") == (name in expected["bonus"]), "%s: Bonus flag" % name)
        check(entry.get("Unlock") == expected["bonus"].get(name), "%s: Unlock %r" % (name, entry.get("Unlock")))
        band = expected["bands"].get(name)
        shown = None
        if entry.get("Guild"):
            shown = [int(entry.get("GuildGroups", "0")), int(entry.get("GuildSize", "0")), entry.get("GuildKind"),
                     entry.get("GuildBanner"), entry.get("GuildPortrait")]
            for field in ("Warden", "GuildLeader", "GuildFirstLeader", "GuildOrigin"):
                check(bool(entry.get(field)), "%s: %s expected" % (name, field))
        check(shown == band, "%s: band %s, expected %s" % (name, shown, band))
        for image in (shown or [])[3:]:
            check(os.path.isfile(os.path.join(str(path), *image.split("/"))), "%s: image %s missing" % (name, image))
        check(bool(entry.get("Title")) and bool(entry.get("Briefing")) and bool(entry.get("Debriefing")),
              "%s: title, story text and end text expected" % name)
        check(entry.get("Preview") == expected["previews"].get(name), "%s: preview %r, expected %r"
              % (name, entry.get("Preview"), expected["previews"].get(name)))
    return {entry.get("File"): os.path.join(str(path), entry.get("File").split("/")[-1]) for entry in entries}


def read_tiles(text):
    """Returns {(x, y): (type, fullness, seat or None)} of the [Tiles] section."""
    tiles = {}
    for fields in lines_of(block(text, "Tiles")):
        if len(fields) >= 4 and fields[0].isdigit():
            tiles[int(fields[0]), int(fields[1])] = (int(fields[2]), float(fields[3]),
                                                     int(fields[4]) if len(fields) > 4 else None)
    return tiles


def check_tiles(name, level, text):
    """Item 2: map size, every marked tile of the sketch and the rooms."""
    sketch = sketch_tiles(level["map"])
    width, height = len(level["map"][0]), len(level["map"])
    size = re.search(r"^(\d+) # MapSizeX\n(\d+) # MapSizeY", text, re.M)
    check(size is not None and (int(size.group(1)), int(size.group(2))) == (width, height),
          "%s: map size, expected %dx%d" % (name, width, height))
    tiles = read_tiles(text)
    check(len(tiles) == width * height, "%s: %d tiles listed, expected %d" % (name, len(tiles), width * height))
    home = set()
    if marked(sketch, "H"):
        hx, hy = middle(marked(sketch, "H"))
        home = {(x, y) for x in range(hx - 2, hx + 3) for y in range(hy - 2, hy + 3)}
        ring_cover = sum(1 for tile in home if sketch.get(tile) not in ("H", ".", "_"))
        check(ring_cover == level["heart_ring_sketch_tiles"], "%s: the heart ring covers %d sketch tiles, expected %d"
              % (name, ring_cover, level["heart_ring_sketch_tiles"]))
    boss = set(marked(sketch, "M"))
    check(len(boss) == (25 if level["boss_room"] else 0), "%s: boss room of the sketch" % name)
    check(bool(home) != bool(boss), "%s: either a heart or a boss room" % name)
    gate = set(marked(sketch, "T"))
    wrong = []
    for tile, ch in sorted(sketch.items()):
        got = tiles.get(tile)
        if got is None:
            continue
        kind, full, seat = got
        if tile in home or tile in boss:
            ok = (kind, full, seat) == (DIRT, 0, KEEPER)
        elif ch == "T":
            ok = (kind, full, seat) == (DIRT, 0, RAID_SEAT)
        elif ch in "RI":
            ok = kind == ROCK
        elif ch == ".":
            ok = (kind, full) == (DIRT, 100)
        elif ch == "G":
            ok = (kind, full) == (GOLD, 100)
        elif ch in OPEN_MARKS:
            ok = (kind, full, seat) == (DIRT, 0, None)
        else:
            ok = False
        if not ok:
            wrong.append((tile, ch, got))
    check(not wrong, "%s: %d tiles differ from the sketch, first %s" % (name, len(wrong), wrong[:3]))
    check(sum(1 for t in tiles.values() if t[0] == GOLD) == level["gold_tiles"],
          "%s: gold tiles, expected %d" % (name, level["gold_tiles"]))
    rooms = []
    for body in re.findall(r"^\[Room\]\n(.*?)^\[/Room\]", block(text, "Rooms") or "", re.S | re.M):
        rows = lines_of(body)
        header = rows[0]
        count = int(header[3])
        rooms.append((int(header[0]), int(header[2]), sorted((int(r[0]), int(r[1])) for r in rows[1:1 + count])))
    portals = blocks_of(marked(sketch, "P"))
    check(len(portals) == level["portals"], "%s: %d portals in the sketch, expected %d"
          % (name, len(portals), level["portals"]))
    expected_rooms = [(ROOM_PORTAL, NEUTRAL, portal) for portal in portals]
    if home:
        expected_rooms.append((ROOM_HEART, KEEPER, sorted(home)))
    if boss:
        # Boss room variant A: the heart room of the keeper covers exactly the boss room, the game hides it
        expected_rooms.append((ROOM_HEART, KEEPER, sorted(boss)))
    if gate:
        expected_rooms.append((ROOM_GATE, RAID_SEAT, sorted(gate)))
    check(sorted(rooms) == sorted(expected_rooms), "%s: rooms %s differ from heart, portals and gate of the sketch"
          % (name, [(r[0], r[1], len(r[2])) for r in rooms]))
    found_portals = [r[2] for r in rooms if r[0] == ROOM_PORTAL]
    if found_portals:
        # measured from the sketched heart (H) or boss room (M), as the design names the distance
        centre = marked(sketch, "H") or sorted(boss)
        gaps = [gap(portal, centre) for portal in found_portals]
        check(gaps[0] == level["start_portal_gap"] and all(g > gaps[0] for g in gaps[1:]),
              "%s: the start portal (first portal room) lies %d tiles from the sketched heart or boss room, "
              "expected %d, "
              "the other portals farther, found %s" % (name, gaps[0], level["start_portal_gap"], gaps))
    return sketch, tiles


def check_entities(name, level, text, sketch, tiles):
    """Item 2: chests, herb bundles, Gnomes and old traps on their tiles; item 3: the keeper creatures."""
    boxes = lines_of(block(text, "GiftBoxEntity"))
    chest_tiles = sorted((int(float(b[4])), int(float(b[5]))) for b in boxes)
    check(chest_tiles == marked(sketch, "X"),
          "%s: chests on %s, expected %s" % (name, chest_tiles, marked(sketch, "X")))
    check(all(b[0] == ITEM_BOX and b[1] == str(KEEPER) and b[-1] == "RandomCommon" for b in boxes),
          "%s: every chest is an item gift box of the keeper and holds RandomCommon" % name)
    check(lines_of(block(text, "ItemBags")) == [], "%s: no loot bags in wing 2 (chests instead)" % name)
    hidden = [tuple(t) for t in level["hidden_chests"]]
    for tile in hidden:
        closed = all(tiles.get((tile[0] + dx, tile[1] + dy), (0, 0, None))[1] > 0 for dx, dy in NEIGHBOURS)
        check(tile in chest_tiles and closed, "%s: the hidden chest on %s lies in the earth with no open tile beside it"
              % (name, tile))
    herbs = sorted((int(float(h[3])), int(float(h[4])), h[8], int(h[9])) for h in lines_of(block(text, "HerbBundles")))
    wanted = sorted((t[0], t[1], HERB_MARKS[ch], level["herb_counts"][ch])
                    for ch in HERB_MARKS for t in marked(sketch, ch))
    check(herbs == wanted, "%s: herb bundles %s, expected %s" % (name, herbs, wanted))
    totals = Counter()
    for herb in herbs:
        totals[herb[2]] += herb[3]
    check(dict(totals) == level["herb_totals"],
          "%s: herbs %s, expected %s" % (name, dict(totals), level["herb_totals"]))
    creatures = lines_of(block(text, "Creatures"))
    keeper = [c for c in creatures if c[0] == str(KEEPER)]
    workers = [c for c in keeper if c[6] in ("DefaultWorker", "Ziv")]
    check(len(workers) == 4, "%s: the keeper starts with exactly 4 Zivs, found %s" % (name, [c[6] for c in keeper]))
    # The bosses of the keeper: class, level and tile of the fixed values, each one standing in the boss room
    bosses = sorted([c[6], int(c[7]), int(c[3]), int(c[4])] for c in keeper if c not in workers)
    check(bosses == sorted(level["bosses"]), "%s: the bosses of the keeper %s, expected %s"
          % (name, bosses, level["bosses"]))
    boss_room = set(marked(sketch, "M"))
    check(all((b[2], b[3]) in boss_room for b in bosses), "%s: every boss stands in the boss room" % name)
    gnomes = [c for c in creatures if c[0] == str(NEUTRAL) and c[6] == "Gnome"]
    neutral = sorted((int(c[3]), int(c[4])) for c in gnomes)
    check(neutral == marked(sketch, "N"), "%s: Gnomes on %s, expected %s" % (name, neutral, marked(sketch, "N")))
    check(all(c[7] == str(level["gnome_level"]) for c in gnomes),
          "%s: Gnomes of level %d" % (name, level["gnome_level"]))
    check(len(creatures) == 4 + len(level["bosses"]) + len(gnomes),
          "%s: no creature besides the Zivs, the bosses and the Gnomes" % name)
    trigs = triggers(text)
    guarded = sorted(n for a in all_actions(trigs, "order") if a[1:4] == ["guard", "-1", "-"] for n in a[4:])
    portal_tiles = set(marked(sketch, "P"))
    guards = sorted(c[1] for c in gnomes
                    if any((int(c[3]) + dx, int(c[4]) + dy) in portal_tiles for dx, dy in NEIGHBOURS))
    check(len(guards) == level["portal_guards"] and guarded == guards,
          "%s: %d portal guards %s with the order guard, found %s" % (name, level["portal_guards"], guards, guarded))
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
    check(entries("SkillNotFree") == [], "%s: withheld %s" % (name, entries("SkillNotFree")))
    forbidden = sorted(s for s in skills if s not in level["done"] and s not in level["researchable"])
    check(entries("SkillNotAllowed") == forbidden, "%s: forbidden entries differ: missing %s, extra %s" % (
        name, sorted(set(forbidden) - set(entries("SkillNotAllowed"))),
        sorted(set(entries("SkillNotAllowed")) - set(forbidden))))
    check(entries("SkillPending") == [], "%s: no research queued at the start" % name)
    info = dict(r[:2] for r in lines_of(block(text, "Info")) if len(r) >= 2)
    check(info.get("CreatureLimit") is None, "%s: creature limit %s, expected none (the portal rule)"
          % (name, info.get("CreatureLimit")))
    check(info.get("ResearchLevelCap") == "2",
          "%s: research level cap %s, expected 2" % (name, info.get("ResearchLevelCap")))


def check_raid(name, level, text):
    """Item 4: the band of a story level, or none."""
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
    for field in ("Countdown", "Interval", "EscapeShare"):
        check(first.get(field) == [str(expected[field.lower()])], "%s: %s %s, expected %s"
              % (name, field, first.get(field), expected[field.lower()]))
    groups = [r[1:] for r in rows if r[0] == "Group"]
    check(groups == [[str(i), leader] for i, leader in enumerate(expected["leaders"], 1)],
          "%s: raid groups %s, expected the leaders %s" % (name, groups, expected["leaders"]))
    for index, members in enumerate(expected["members"], 1):
        found = Counter((r[2], int(r[3]), r[4], r[5]) for r in rows if r[0] == "Member" and r[1] == str(index))
        wanted = Counter(tuple(m) for m in members)
        check(found == wanted, "%s: members of group %d %s, expected %s" % (name, index, sorted(found.items()),
                                                                          sorted(wanted.items())))
    check(not [r for r in rows if r[0] == "Member" and int(r[1]) > len(expected["members"])],
          "%s: members of an unknown group" % name)


def check_script(name, level, text, sketch, bonus_file):
    """Items 2 and 5: regions, goal lists, hints, band messages, shard, stone, bonus discovery, boss room, time goal."""
    trigs = triggers(text)
    key = name.lower()
    main = [a[2] for a in all_actions(trigs, "mainobjectiveid")]
    extra = [a[2] for a in all_actions(trigs, "optionalobjectiveid")]
    check(main == ["%s-main-%s" % (key, g) for g in level["main_goals"]], "%s: main goals %s" % (name, main))
    check(extra == ["%s-extra-%s" % (key, g) for g in level["optional_goals"]], "%s: optional goals %s" % (name, extra))
    script = lines_of(block(text, "Triggers"))
    regions = {r[1]: [int(v) for v in r[2:6]] for r in script if r[0] == "Region"}
    check(regions == level["regions"], "%s: regions %s, expected %s" % (name, regions, level["regions"]))
    boss_lines = [[int(v) for v in r[1:6]] for r in script if r[0] == "BossRoom"]
    boss = marked(sketch, "M")
    if boss:
        xs = [t[0] for t in boss]
        ys = [t[1] for t in boss]
        check(boss_lines == [[KEEPER, min(xs), min(ys), max(xs), max(ys)]], "%s: BossRoom line %s" % (name, boss_lines))
    else:
        check(boss_lines == [], "%s: no BossRoom line" % name)
    hints = sorted(a[2] for a in all_actions(trigs, "tutorialhint"))
    check(hints == level["hints"], "%s: hints %s, expected %s" % (name, hints, level["hints"]))
    closed = sorted(a[2] for a in all_actions(trigs, "tutorialhintclose"))
    check(closed == level["hints"], "%s: every hint closes once, found %s" % (name, closed))
    messages = sorted(a[2] for a in all_actions(trigs, "message"))
    check(messages == ["@level.%s.message.%02d" % (level["text_key"], i) for i in range(1, level["messages"] + 1)],
          "%s: band messages %s" % (name, messages))
    creates = all_actions(trigs, "stonecreate")
    for ch, identity in (("K", level["shard"]), ("S", level["stone"])):
        tiles = marked(sketch, ch)
        if identity is None:
            check(not tiles, "%s: no %s expected" % (name, ch))
            continue
        made = [(int(a[1]), int(a[2])) for a in creates if a[3] == identity and a[4:] == [str(KEEPER), "home"]]
        check(len(tiles) == 1 and made == tiles, "%s: %s created on %s and sent home, expected %s"
              % (name, identity, made, tiles))
        home = [actions for conds, actions in trigs.values() if ["deliveredstone", identity] in conds]
        check(len(home) == 1, "%s: one trigger for %s brought home" % (name, identity))
        if home and ch == "K":
            check(["shard"] in home[0], "%s: the shard brought home counts as the shard of the wing" % name)
        if home and ch == "S":
            check(["discover", bonus_file] in home[0], "%s: the stone brought home reveals the bonus level" % name)
    check(len(creates) == (1 if level["shard"] else 0) + (1 if level["stone"] else 0), "%s: stone creations" % name)
    check(len(all_actions(trigs, "shard")) == (1 if level["shard"] else 0), "%s: shard actions" % name)
    discover = [a[1] for a in all_actions(trigs, "discover")]
    check(discover == ([level["discover"]] if level["discover"] else []), "%s: discover %s" % (name, discover))
    check(len(all_actions(trigs, "win")) == 1, "%s: one victory trigger" % name)
    check(not all_actions(trigs, "portal"), "%s: the portals stay on" % name)
    if "time_limit_goal" in level:
        check(any(["time", str(level["time_limit_goal"])] in conds for conds, _ in trigs.values()),
              "%s: the time goal ends at %d seconds" % (name, level["time_limit_goal"]))
    for trigger, conditions in level.get("conditions", {}).items():
        found = trigs.get(trigger, ([], []))[0]
        check(found == conditions, "%s: trigger %s conditions %s, expected %s" % (name, trigger, found, conditions))


def main():
    """Runs every item of the check and prints the result."""
    data = campaign_packages.content_data(ROOT, "wing2_campaign_levels")
    if data is None:
        content_packages.unchecked("check_wing2_campaign_levels", ["wing 2 campaign"])
        print("wing 2 campaign levels ok (not checked: no content)")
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
        sketch, tiles = check_tiles(name, level, text)
        check_entities(name, level, text, sketch, tiles)
        check_seat(name, level, text, skills)
        check_raid(name, level, text)
        check_script(name, level, text, sketch, bonus_file)
    print('ODP_TEST_PHASE {"name":"check","seconds":%.3f}' % (time.perf_counter() - START))
    for failure in FAILURES:
        print("FAIL " + failure)
    if FAILURES:
        print("wing 2 campaign levels: %d failures" % len(FAILURES))
        return 1
    print("wing 2 campaign levels ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
