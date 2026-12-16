"""Static campaign structure and necessary winning-path checks; never starts a game.

This is a necessary-condition check, not a proof of combat balance or script solvability.
Sparse maps default to full dirt, as GameMap::createNewMap does. Four-way routes
allow dry ground and removable dirt/gold; full gems, rock, water, lava and foreign
claimed walls block. Existing bridges are traversable. Only terrain openings in
once triggers gated solely by elapsed time are included; other script conditions
are never presumed satisfied.

The public tree holds no wing: the 5 campaign levels of wing 1 (its tutorial included) and the 4 of wing 2 (wings 3 to 6 are designed new and have no package yet) come with the content packages
(scripts/campaign_packages.py, scripts/content_packages.py); the maps of the first game in levels/campaign/ are deleted.
Without content the level parts, the self-test and the goal inventories are named as not checked; with the content
present every level, the self-test and both goal inventories (public levels and content levels, both kept in the
content repository) are checked.
"""
import argparse
from collections import deque
import hashlib
import json
import math
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
import campaign_packages  # noqa: E402
import content_packages  # noqa: E402
GROUP_KINDS = {"mainobjectiveid", "optionalobjectiveid", "conditionalobjectiveid"}
# Reviewed goal groups: the levels of wing 1 in the content repository
# (checks/campaign_goal_groups.json); the public tree has no campaign level
GROUP_REVIEW = dict(campaign_packages.content_data(ROOT, "campaign_goal_groups") or {})
# The campaign lists 18 story levels, 6 bonus levels (6 wings of Moreya) and the tutorial of wing 1; the public tree alone
# has no wing. With the content: the 5 levels of wing 1 and the 4 each of wings 2 and 3 (counted once on
# feature/wing3-levels).
CONFIGURED_LEVELS = 13 if campaign_packages.has_content(ROOT) else 0
#: The approved wording of the message that announces a found mission stone, and its first sentence: campaign text of
#: the content (checks/campaign_playability.json of the content repository); None without content, where no level
#: with a mission stone is present
PLAYABILITY_TEXTS = campaign_packages.content_data(ROOT, "campaign_playability") or {}
DISCOVERY_MESSAGE = PLAYABILITY_TEXTS.get("discovery_message")
DISCOVERY_OPENING = PLAYABILITY_TEXTS.get("discovery_opening")
#: The goal inventory of the public levels and that of the content levels, in the content repository (the former
#: public inventory materials/campaign-goals/GOALS-INVENTORY.md moved there with the other design documents)
PUBLIC_INVENTORY = "docs/design/materials/campaign-goals/GOALS-INVENTORY.md"
CONTENT_INVENTORY = "docs/GOALS-INVENTORY.md"
# Maps dropped from the campaign and still checked like configured levels; the old dropped maps were deleted with the
# old levels of wings 2 to 6 (Mario, 2026-12-09), so none is left.
DROPPED_MAPS = ()
# Main and optional goal counts of the rebuilt wing 1, fixed by the owner's goal list of the wing 1 plan
# (owner decision 2026-12-09: these lists replace the 2-5 main and 1-3 optional range for wing 1).
# Wing 2 (owner decisions 2026-12-10 and 2026-12-11, goal tables of the wing 2 design) adds its four levels; its bonus
# level has one main goal, as the wing 1 bonus level. Wing 3 (goal table of the wing 3 plan H1, owner decision
# 2026-12-14) adds its four levels; its level 3 has four optional goals (shard, stone, chests, gold).
WING1_GOAL_COUNTS = {"Tutorial": (1, 0), "MoldPit": (2, 2), "DrownedLarder": (4, 4), "RatWarren": (3, 5),
                     "FoolsGoldShaft": (3, 3), "PlasteredPoets": (4, 3), "CircusFlatBroke": (3, 3),
                     "BuriedGallery": (1, 3),
                     "ForgottenPit": (1, 3),
                     "Ossuary": (3, 3), "WailingChamber": (2, 3), "CryptOfTears": (2, 4), "SealedCrypt": (1, 3)}
GOALS = {"KillAllEnemies", "ProtectDungeonTemple", "ProtectCreature", "ClaimNTiles", "MineNGold"}
REQUIRED = ("Info", "Seats", "Goals", "Tiles", "Rooms", "Traps", "Lights",
            "CreatureDefinitions", "EquipmentDefinitions", "Creatures", "Spells",
            "CraftedTraps", "SkillEntity", "GiftBoxEntity", "Missiles", "TreasuryObject", "Chickens")
# Reviewed goal-bearing sentences (one-based), with their actual level checks. The reviewed rows of the old levels of
# wings 2 to 6 and of the dropped maps were deleted with those levels (Mario, 2026-12-09); the rows of wing 1 come with
# the content check data (CONTENT_ROWS below).
BRIEFING_MATCH = {}
# Only existing triggers that actually satisfy each objective may change its state.
# None is an unresolved mapping, deliberately reported as an error instead of inferred at victory.
OBJECTIVE_TRIGGERS = {}
HINT_IDS = frozenset()
# Objective IDs removed on purpose; they must stay undeclared and keep their numbers free so that the remaining IDs
# keep their saved states. The removed IDs of the old levels were deleted with those levels (Mario, 2026-12-09); wing 1
# lists none.
REMOVED_OBJECTIVE_IDS = frozenset()
# All mapped alternatives have explicit approved completion criteria.
OBJECTIVE_COVERAGE_PENDING = {}

# Individually reviewed non-matches: candidate triggers, missing requirement and proposed decision.
# Candidates are never treated as completions without an explicit design decision.
OBJECTIVE_REVIEW = {}

# Fixed fingerprints of the reviewed existing conditions; never recalculated as expectations.
OBJECTIVE_CONDITIONS = {}

# The rows of the wing 1 levels (reviewed briefing sentences, objective triggers, hint
# and removed objective IDs, reviewed non-matches and condition fingerprints) are
# content: they lie in checks/campaign_playability.json of the content repository with the values fixed above for
# the other levels; without content no such level is present and they are not needed.
CONTENT_ROWS = PLAYABILITY_TEXTS
if CONTENT_ROWS:
    BRIEFING_MATCH.update({name: {int(number): text for number, text in sentences.items()}
                           for name, sentences in CONTENT_ROWS["briefing_match"].items()})
    OBJECTIVE_TRIGGERS.update({name: [None if trigger is None else tuple(trigger) for trigger in triggers]
                               for name, triggers in CONTENT_ROWS["objective_triggers"].items()})
    HINT_IDS = HINT_IDS | frozenset(CONTENT_ROWS["hint_ids"])
    REMOVED_OBJECTIVE_IDS = REMOVED_OBJECTIVE_IDS | frozenset(CONTENT_ROWS["removed_objective_ids"])
    OBJECTIVE_REVIEW.update({identity: tuple(review) for identity, review in CONTENT_ROWS["objective_review"].items()})
    OBJECTIVE_CONDITIONS.update(CONTENT_ROWS["objective_conditions"])


# Return nonempty source lines with comments removed and original line numbers retained.
def lines(text):
    return [(n, line.split("#", 1)[0].strip()) for n, line in enumerate(text.splitlines(), 1)
            if line.split("#", 1)[0].strip()]


# Extract exactly one named section without consuming unrelated nested blocks.
def section(text, name):
    depth, start, matches = 0, None, []
    for match in re.finditer(r"^\[(/?)(\w+)\][ \t]*$", text, re.M):
        closing, tag = match.groups()
        if closing:
            depth -= 1
            if depth == 0 and tag == name and start is not None:
                matches.append(text[start:match.start()])
                start = None
        else:
            if depth == 0 and tag == name:
                start = match.end()
            depth += 1
    if len(matches) != 1:
        raise ValueError("expected one [" + name + "] section")
    return matches[0]


# Validate balanced section nesting and the fixed loading order used by MapHandler.
def validate_sections(text):
    stack, top = [], []
    for number, line in lines(text):
        if not line.startswith("["):
            continue
        match = re.fullmatch(r"\[(/?)(\w+)\]", line)
        if not match:
            raise ValueError("line %d: malformed section tag" % number)
        closing, name = match.groups()
        if closing:
            if not stack or stack.pop() != name:
                raise ValueError("line %d: mismatched section %s" % (number, line))
        else:
            if not stack:
                top.append(name)
            stack.append(name)
    if stack:
        raise ValueError("unclosed sections: " + ", ".join(stack))
    # MapHandler reads the optional [ItemBags] section (the loot bags of wing 1) only right after GiftBoxEntity, and
    # after it the optional [Ghosts] and [GhostBoxes] sections (the ghosts of the wing 3 bonus crypt), in this order.
    bags = REQUIRED.index("GiftBoxEntity") + 1
    for optional in ("ItemBags", "Ghosts", "GhostBoxes"):
        if len(top) > bags and top[bags] == optional:
            top = top[:bags] + top[bags + 1:]
    if tuple(top[:len(REQUIRED)]) != REQUIRED:
        raise ValueError("sections do not follow MapHandler loading order")
    if lines(text)[0][1].split()[0] not in ("OpenDungeons_Version:0.7.1", "OpenDungeons_Version:0.7.2"):
        raise ValueError("unsupported level version")


# Load the file contract; an explicit selectable seat permits independent legacy-start analysis.
def parse_level(text, selected_seat=None):
    validate_sections(text)
    seats = {0: {"teamId": "0", "player": "Inactive"}}
    for block in re.findall(r"\[Seat\](.*?)\[/Seat\]", section(text, "Seats"), re.S):
        source_rows = [row for _, row in lines(block)]
        seat_fields = ("seatId", "teamId", "player", "faction", "startingX", "startingY",
                       "colorId", "gold", "goldMined", "mana")
        if tuple(row.split()[0] for row in source_rows[:len(seat_fields)]) != seat_fields:
            raise ValueError("seat fields do not follow Seat::importSeatFromStream order")
        if source_rows[len(seat_fields)] != "[SkillDone]":
            raise ValueError("seat lacks initial SkillDone section")
        fields = dict(line.split(None, 1) for _, line in lines(block) if not line.startswith("[") and len(line.split(None, 1)) == 2)
        required = ("seatId", "teamId", "player", "faction", "startingX", "startingY")
        if any(key not in fields for key in required):
            raise ValueError("seat lacks required fields")
        seat = int(fields["seatId"])
        if seat <= 0 or seat in seats or any(int(team) <= 0 for team in fields["teamId"].split("/")):
            raise ValueError("duplicate/invalid seat or team")
        seats[seat] = fields
        for key in ("startingX", "startingY", "colorId", "gold", "goldMined"):
            int(fields[key])
        if not math.isfinite(float(fields["mana"])):
            raise ValueError("non-finite seat mana")
    humans = [seat for seat, fields in seats.items() if fields["player"] == "Human"]
    if selected_seat is not None:
        if selected_seat not in seats or seats[selected_seat]["player"] not in ("Human", "Choice"):
            raise ValueError("analysis seat is not human-selectable")
        humans = [selected_seat]
    if len(humans) != 1:
        raise ValueError("expected exactly one human seat")
    tile_lines = lines(section(text, "Tiles"))
    width, height = int(tile_lines[0][1]), int(tile_lines[1][1])
    if width <= 0 or height <= 0:
        raise ValueError("invalid map dimensions")
    if any(not 0 <= int(fields["startingX"]) < width or not 0 <= int(fields["startingY"]) < height
           for seat, fields in seats.items() if seat != 0):
        raise ValueError("seat starting position is outside map")
    tiles = {(x, y): (1, 100.0, None) for x in range(width) for y in range(height)}
    seen = set()
    densities = {}
    for number, line in tile_lines[2:]:
        values = line.split()
        if len(values) not in (4, 5, 6):
            raise ValueError("tile requires x y type fullness [seat [density]]")
        x, y, kind = map(int, values[:3])
        fullness = float(values[3])
        if (x, y) not in tiles or (x, y) in seen or kind not in range(1, 8) or not math.isfinite(fullness) or not 0 <= fullness <= 100:
            raise ValueError("invalid or duplicate tile at %d,%d" % (x, y))
        if kind in (4, 5, 7):
            fullness = 0.0
        owner = int(values[4]) if len(values) >= 5 and (kind in (1, 7) or kind == 2 and fullness == 0) else None
        if owner == -1:
            owner = None
        if owner is not None and owner not in seats:
            raise ValueError("tile references unknown seat")
        # A gold tile can carry its density (percent) in a sixth column; the default is 100
        if len(values) == 6:
            if kind != 2 or int(values[5]) not in (50, 100, 150):
                raise ValueError("only a gold tile has a density of 50, 100 or 150 at %d,%d" % (x, y))
            densities[x, y] = int(values[5])
        tiles[x, y] = kind, fullness, owner
        seen.add((x, y))
    rooms = []
    for block in re.findall(r"\[Room\](.*?)\[/Room\]", section(text, "Rooms"), re.S):
        data = lines(block)
        kind, name, seat, count = data[0][1].split()
        kind, seat, count = int(kind), int(seat), int(count)
        if seat not in seats or kind not in range(1, 19) or count < 1 or len(data) < count + 1:
            raise ValueError("invalid room " + name)
        footprint = [tuple(map(int, row.split())) for _, row in data[1:count + 1]]
        if any(tile not in tiles for tile in footprint) or len(set(footprint)) != count:
            raise ValueError("invalid room footprint " + name)
        if kind == 4 and len(data) != count + 2:
            raise ValueError("portal lacks claimed value and capacity " + name)
        rooms.append((kind, name, seat, footprint))
    creatures = []
    for number, line in lines(section(text, "Creatures")):
        fields = line.split()
        if len(fields) < 18:
            raise ValueError("short creature row")
        seat, name = int(fields[0]), fields[1]
        tile = tuple(math.floor(float(value) + 0.5) for value in fields[3:5])
        if seat not in seats or tile not in tiles:
            raise ValueError("creature seat/position invalid: " + name)
        creatures.append((name, seat, tile))
    goals = []
    for number, line in lines(section(text, "Goals")):
        if line.startswith(("+", "-")):
            if not re.fullmatch(r"[+-]\s+\d+", line):
                raise ValueError("invalid subgoal marker")
            continue
        name, argument = line.split(None, 1)
        if name not in GOALS:
            raise ValueError("unknown goal " + name)
        if name in ("ClaimNTiles", "MineNGold") and int(argument) <= 0:
            raise ValueError("goal count must be positive")
        goals.append((name, argument))
    scripts = [(n, line.split(None, 3)) for n, line in lines(text)
               if line.startswith(("Action", "Cond"))]
    human = humans[0]
    start = int(seats[human]["startingX"]), int(seats[human]["startingY"])
    if start not in tiles:
        raise ValueError("player start is outside map")
    return dict(seats=seats, human=human, start=start, tiles=tiles, rooms=rooms,
                creatures=creatures, goals=goals, scripts=scripts, text=text, densities=densities)


GOLD_PER_SEAM_TILE = 3000


# The gold a gold tile still holds: GoldPerSeamTile x density / 100 x fullness / 100 (density 100 without a sixth column).
def tile_gold(level, tile, fullness):
    return GOLD_PER_SEAM_TILE * level["densities"].get(tile, 100) / 100.0 * fullness / 100.0


# Include only guaranteed elapsed-time openings, preserving conditional gates as blockers.
def timed_openings(level):
    tiles = dict(level["tiles"])
    for block in re.findall(r"\[Trigger\](.*?)\[/Trigger\]", level["text"], re.S):
        rows = [row.split() for _, row in lines(block)]
        conditions = [row for row in rows if row[0] == "Cond"]
        if ["Mode", "once"] not in rows or not conditions or any(
                len(row) != 3 or row[1] != "time" or not row[2].isdigit()
                for row in conditions):
            continue
        for row in rows:
            if row[:2] != ["Action", "terrain"] or len(row) != 7 or row[-1] not in ("path", "claimed"):
                continue
            x1, y1, x2, y2 = map(int, row[2:6])
            for x in range(min(x1, x2), max(x1, x2) + 1):
                for y in range(min(y1, y2), max(y1, y2) + 1):
                    if (x, y) in tiles:
                        tiles[x, y] = (1, 0.0, level["human"] if row[-1] == "claimed" else None)
    return dict(level, tiles=tiles)


# Yield only cardinal neighbours, matching the tile navigation graph.
def neighbours(tile):
    x, y = tile
    return ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1))


# Test removable ground without treating inexhaustible gem seams as removable walls.
def passable(level, tile):
    kind, fullness, owner = level["tiles"][tile]
    if any(kind_room in (12, 13) and tile in footprint for kind_room, _, _, footprint in level["rooms"]):
        return True
    if fullness == 0:
        return kind not in (4, 5)
    if kind not in (1, 2):
        return False
    return owner is None or owner == level["human"]


# Flood fill the player's potential dry walk/dig area and record its blocking frontier.
def reachable(level):
    visited, blocked = set(), set()
    queue = deque([level["start"]])
    while queue:
        tile = queue.popleft()
        if tile in visited or tile not in level["tiles"]:
            continue
        if not passable(level, tile):
            blocked.add(tile)
            continue
        visited.add(tile)
        queue.extend(neighbours(tile))
    return visited, blocked


# Check necessary structural and resource conditions without changing or excusing level data.
def check_level(level):
    errors = []
    level = timed_openings(level)
    human, seats = level["human"], level["seats"]
    names = {name for name, _ in level["goals"]}
    wins = [parts for _, parts in level["scripts"] if len(parts) >= 3 and parts[:2] == ["Action", "win"] and parts[2] == str(human)]
    # A level whose keeper has a boss room (BossRoom line of the level script, wing 2 level 3: the boss stands in place
    # of the heart; wing 3 level 3: variant shared, the heart beside the boss) needs no dungeon temple
    boss_room = re.search(r"^BossRoom\s+%d\s+\d+\s+\d+\s+\d+\s+\d+(?:\s+(?:hidden|shared))?\s*$" % human, level["text"],
                          re.M)
    if not any(kind == 1 and owner == human for kind, _, owner, _ in level["rooms"]) and not boss_room:
        errors.append("player has no dungeon temple")
    if not names - {"ProtectDungeonTemple"} and not wins:
        errors.append("no winning goal or player script win")
    # The main and optional goals of the goal list (mainobjectiveid, ...) describe the goals too (wing 2 level 3 has no
    # heart and so no ProtectDungeonTemple goal)
    if not names and not any(parts[0] == "Action" and parts[1] in ({"objective", "objectiveid"} | GROUP_KINDS)
                             and parts[2] == str(human) for _, parts in level["scripts"]):
        errors.append("no player goal description")
    for number, parts in level["scripts"]:
        if parts[:2] in (["Cond", "goal"], ["Cond", "goalmet"]):
            if len(parts) != 4 or int(parts[2]) not in seats or parts[3] not in names:
                errors.append("line %d: Cond goal references missing seat/goal" % number)
    area, frontier = reachable(level)
    if level["start"] not in area:
        errors.append("player start is blocked")
    if "KillAllEnemies" in names:
        targets = [("creature " + name, owner, [tile]) for name, owner, tile in level["creatures"]]
        targets += [("temple " + name if kind == 1 else "portal " + name, owner, footprint)
                    for kind, name, owner, footprint in level["rooms"] if kind in (1, 4)]
        for name, owner, footprint in targets:
            if seats[owner]["teamId"] == seats[human]["teamId"] or any(tile in area for tile in footprint):
                continue
            nearest = sorted(frontier, key=lambda tile: min(abs(tile[0] - target[0]) + abs(tile[1] - target[1]) for target in footprint))[:8]
            blockers = "; ".join("%d,%d(type=%d,full=%g,seat=%s)" % (*tile, *level["tiles"][tile]) for tile in nearest)
            errors.append("unreachable enemy %s seat=%d at %s; blocking frontier: %s" % (name, owner, footprint[0], blockers or "none"))
    for name, argument in level["goals"]:
        if name == "ClaimNTiles":
            count = sum(1 for tile in area if level["tiles"][tile][0] in (1, 2, 7))
            if count < int(argument):
                errors.append("only %d potentially claimable tiles for %s" % (count, argument))
        if name == "MineNGold":
            # A gold tile holds 3000 gold x density / 100 (GoldPerSeamTile); a reachable adjacent gem seam yields unlimited gold.
            gems = any(kind == 6 and fullness > 0 and any(n in area for n in neighbours(tile))
                       for tile, (kind, fullness, _) in level["tiles"].items())
            gold = sum(tile_gold(level, tile, fullness) for tile, (kind, fullness, _) in level["tiles"].items()
                       if tile in area and kind == 2)
            gold += int(seats[human].get("goldMined", "0"))
            if not gems and gold < int(argument):
                errors.append("at most %g mineable gold for %s" % (gold, argument))
    return errors


# Check that the triggers, placed creatures and mission items the raid rebuild removed on purpose stay removed.
def removed_content_errors(text, blocks, removed):
    errors = []
    for name in removed.get("triggers", []):
        if name in blocks:
            errors.append("removed trigger is still present: " + name)
    placed = {row.split()[1] for _, row in lines(section(text, "Creatures"))} if removed.get("creatures") else set()
    for name in removed.get("creatures", []):
        if name in placed:
            errors.append("removed creature still stands on the map: " + name)
    for identity in removed.get("items", []):
        if any(row.startswith(("Action\tstonecreate\t", "Action\tstonedrop\t", "Action\tstoneattach\t", "Cond\tdeliveredstone\t"))
               and identity in row.split() for rows in blocks.values() for row in rows):
            errors.append("removed mission item is still used: " + identity)
    return errors


# Check a worker-carried floor stone: it lies in its hidden discovery region, its discovery spawns no bearer for the
# keeper (no added keeper creatures) and only its exact delivery to the heart gives the reviewed reward.
def worker_stone_errors(text, blocks, identity, pickup):
    errors = []
    rows = blocks.get(pickup["discovery"], [])
    x1, y1, x2, y2 = pickup["bounds"]
    region = re.search(r"^Region\s+" + re.escape(pickup["region"]) + r"\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)", text, re.M)
    source = pickup["source"]
    if ([row for row in rows if row.startswith("Cond\t")] != ["Cond\tregion\t%d\t%s" % (pickup["seat"], pickup["region"])]
            or not region or list(map(int, region.groups())) != pickup["bounds"]
            or not (x1 <= source[0] <= x2 and y1 <= source[1] <= y2) or "Mode\tonce" not in rows):
        errors.append("worker-carried mission item must lie in its hidden discovery region: " + identity)
    if any(row.startswith("Action\tspawn\t%d\t" % pickup["seat"]) for row in rows):
        errors.append("worker-carried mission item must not spawn a bearer for the keeper: " + identity)
    delivery = blocks.get(pickup["delivery"], [])
    if ([row for row in delivery if row.startswith("Cond\t")] != ["Cond\tdeliveredstone\t" + identity]
            or "Mode\tonce" not in delivery or pickup["reward"] not in delivery
            or sum(row == pickup["reward"] for rows in blocks.values() for row in rows) != 1):
        errors.append("worker-carried mission item delivery or reward differs: " + identity)
    return errors


# The tiles of the boss room of the seat (BossRoom line of the level script, with or without its variant), empty
# without one.
def boss_room_tiles(level, seat):
    found = re.search(r"^BossRoom\s+%d\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)(?:\s+(?:hidden|shared))?\s*$" % seat,
                      level["text"], re.M)
    if not found:
        return set()
    x1, y1, x2, y2 = map(int, found.groups())
    return {(x, y) for x in range(min(x1, x2), max(x1, x2) + 1) for y in range(min(y1, y2), max(y1, y2) + 1)}


# The tile a stone sent home is delivered to: the central tile of the seat's boss room of variant A, else of its
# dungeon heart (no boss room, or the boss room of the variant shared, where the heart stands visible), as the game
# picks it (LevelScript.h, Action stonecreate ... home); None when the seat has neither.
def home_tile(level, seat):
    shared = re.search(r"^BossRoom\s+%d\s+\d+\s+\d+\s+\d+\s+\d+\s+shared\s*$" % seat, level["text"], re.M)
    heart = {tile for room in level["rooms"] if room[0] == 1 and room[2] == seat for tile in room[3]}
    tiles = (heart if shared else boss_room_tiles(level, seat)) or heart
    if not tiles:
        return None
    xs = sorted(tile[0] for tile in tiles)
    ys = sorted(tile[1] for tile in tiles)
    return xs[len(xs) // 2], ys[len(ys) // 2]


# Validate reviewed grouped goals, continuous main observers and optional completion bindings.
def grouped_goal_errors(text, level_name):
    review = GROUP_REVIEW.get(level_name, {})
    expected = review.get("goals", {})
    actual, blocks, errors = {}, {}, []
    for block in re.findall(r"\[Trigger\](.*?)\[/Trigger\]", text, re.S):
        rows = [row for _, row in lines(block)]
        name = next((row.split(None, 1)[1] for row in rows if row.startswith("Name\t")), "")
        blocks[name] = rows
        for row in rows:
            fields = row.split(None, 4)
            if len(fields) >= 2 and fields[0] == "Action" and fields[1] in GROUP_KINDS:
                if len(fields) != 5:
                    errors.append("invalid grouped objective in " + name)
                    continue
                if fields[3] in actual:
                    errors.append("duplicate grouped objective " + fields[3])
                actual[fields[3]] = fields
    if set(actual) != set(expected):
        errors.append("grouped objective set differs from reviewed matrix: " + level_name)
    errors.extend(removed_content_errors(text, blocks, review.get("removed", {})))
    if not actual and not expected:
        return errors
    # Count the visible goals for each target seat, including shared declarations.
    target_seats = {row[2] for row in actual.values() if row[2] != "-1"} or {"-1"}
    for seat in target_seats:
        visible = [row for row in actual.values() if row[2] in (seat, "-1")]
        main_count = sum(row[1] != "optionalobjectiveid" for row in visible)
        optional_count = sum(row[1] == "optionalobjectiveid" for row in visible)
        if level_name in WING1_GOAL_COUNTS:
            if (main_count, optional_count) != WING1_GOAL_COUNTS[level_name]:
                errors.append("grouped goal counts must be %d main and %d optional for seat %s"
                              % (WING1_GOAL_COUNTS[level_name] + (seat,)))
        elif not 2 <= main_count <= 5 or not 1 <= optional_count <= 3:
            errors.append("grouped goal counts must be 2-5 main and 1-3 optional for seat " + seat)
    # Room type names as the rooms register them: a constant <Room>Name, a constant ROOM_NAME (Merchant) or the static
    # name of getName() (Alchemy Lab, Herb Garden)
    room_names = {name for path in (ROOT / "source/rooms").glob("*.cpp")
                  for name in re.findall(r'const std::string (?:\w+Name|ROOM_NAME|name) = "([^"]+)"',
                                         path.read_text(encoding="utf-8"))}
    for identity, definition in expected.items():
        for condition in definition["conditions"]:
            fields = condition.split()
            if fields[1] in ("roomtiles", "roomsize", "room", "furniture") and fields[3] not in room_names:
                errors.append("unregistered room name in grouped goal: " + identity)
        fields = actual.get(identity)
        if fields != ["Action", definition["kind"], definition["seat"], identity, definition["text"]]:
            errors.append("grouped goal differs from approved definition: " + identity)
        rows = blocks.get(definition["completion"], [])
        if [row for row in rows if row.startswith("Cond\t")] != definition["conditions"]:
            errors.append("grouped completion conditions differ: " + identity)
        if "Mode\t" + definition["mode"] not in rows:
            errors.append("grouped observer mode differs: " + identity)
        if definition["kind"] != "optionalobjectiveid" and definition["mode"] != "repeat\t0":
            errors.append("main goal must reevaluate current conditions: " + identity)
        if "Action\tobjectivestate\t" + definition["seat"] + "\t" + identity + "\treached" not in rows:
            errors.append("grouped objective lacks its exact completion action: " + identity)
    for name, definition in review.get("extra_status_triggers", {}).items():
        rows = blocks.get(name, [])
        if [row for row in rows if row.startswith("Cond\t")] != definition["conditions"]:
            errors.append("grouped failure conditions differ: " + name)
        states = [row.split()[2:] for row in rows if row.startswith("Action\tobjectivestate\t")]
        if states != definition["states"]:
            errors.append("grouped failure states differ: " + name)
        if "Mode\t" + definition.get("mode", "once") not in rows:
            errors.append("grouped history/failure observer mode differs: " + name)
        for action in definition.get("actions", []):
            if action not in rows:
                errors.append("grouped history flag action differs: " + name)
    for name, definition in review.get("extra_status_triggers", {}).items():
        for condition in definition["conditions"]:
            fields = condition.split()
            if fields[1] in ("roomtiles", "roomsize", "room", "furniture") and fields[3] not in room_names:
                errors.append("unregistered room name in grouped status: " + name)
    for name, conditions in review.get("preserved_conditions", {}).items():
        if [row for row in blocks.get(name, []) if row.startswith("Cond\t")] != conditions:
            errors.append("required underlying trigger conditions differ: " + name)
    for name, actions in review.get("preserved_actions", {}).items():
        for action in actions:
            if action not in blocks.get(name, []):
                errors.append("original trial limit was changed: " + name)
    narration = review.get("victory_narration")
    if narration:
        if sum(row == narration["action"] for rows in blocks.values() for row in rows) != 1:
            errors.append("victory narration must occur exactly once after current main goals")
        names = list(blocks)
        if narration["trigger"] not in names or any(
                goal["completion"] not in names or names.index(goal["completion"]) >= names.index(narration["trigger"])
                for goal in expected.values() if goal["kind"] != "optionalobjectiveid"):
            errors.append("victory narration must follow all current main-goal observers")
    if "preserved_goals" in review and [row for _, row in lines(section(text, "Goals"))] != review["preserved_goals"]:
        errors.append("original classic goal chains were changed")
    proof = review.get("reachability", {})
    if proof:
        level = parse_level(text, proof.get("selected_seat"))
        area, _ = reachable(timed_openings(level))
        for start in proof.get("selectable_starts", []):
            candidate = parse_level(text, start["seat"])
            candidate_area, _ = reachable(timed_openings(candidate))
            gold = sum(tile_gold(candidate, tile, fullness) for tile, (kind, fullness, _) in candidate["tiles"].items()
                       if tile in candidate_area and kind == 2)
            if list(candidate["start"]) != start["position"] or gold < start["minimum_mineable_gold"]:
                errors.append("selectable starting seat lacks its original position or mining resources: " + str(start["seat"]))
            claimable = sum(candidate["tiles"][tile][0] in (1, 2, 7) for tile in candidate_area)
            if claimable < start.get("minimum_claimable_tiles", 0):
                errors.append("selectable starting seat lacks claimable ground: " + str(start["seat"]))
        # Friendly mission items start as one reachable floor object beside the original friendly spawn; worker-carried
        # floor stones (shards and bonus stones of the raid rebuild) lie in their hidden discovery region, spawn no bearer
        # for the keeper and reward only their exact delivery.
        for identity, pickup in proof.get("mission_pickups", {}).items():
            # A stone sent home (destination "home", Action stonecreate ... home) goes to the central tile of the boss
            # room of its seat, or of the seat's dungeon heart when the level has no boss room
            home = pickup["destination"] == "home"
            source = tuple(pickup["source"])
            target = home_tile(level, pickup["seat"]) if home else tuple(pickup["destination"])
            create = "Action\tstonecreate\t" + "\t".join(map(str, (*source, identity, pickup["seat"],
                                                                     *(("home",) if home else target))))
            rows = blocks.get(pickup["discovery"], [])
            all_creations = [row for block_rows in blocks.values() for row in block_rows
                             if row.startswith("Action\tstonecreate\t") and len(row.split()) >= 5 and row.split()[4] == identity]
            creation_rows = blocks.get(pickup.get("creation", pickup["discovery"]), [])
            if create not in creation_rows or all_creations != [create]:
                errors.append("friendly mission item must have one exact floor creation: " + identity)
            if pickup.get("carrier") == "worker":
                errors.extend(worker_stone_errors(text, blocks, identity, pickup))
            elif "friendly" in pickup:
                friendly = tuple(pickup["friendly_spawn"])
                spawns = [row.split() for row in rows if row.startswith("Action\tspawn\t") and
                          any("@" + pickup["friendly"] == "@" + token.rsplit("@", 1)[-1] for token in row.split()[6:] if "@" in token)]
                if len(spawns) != 1 or list(map(int, spawns[0][3:5])) != list(friendly):
                    errors.append("friendly mission spawn was moved or removed: " + identity)
                if abs(source[0] - friendly[0]) + abs(source[1] - friendly[1]) != 1:
                    errors.append("friendly mission item must lie beside its friendly creature: " + identity)
            else:
                errors.append("mission item has neither a friendly bearer nor a worker carrier: " + identity)
            for tile in (source, target):
                terrain = level["tiles"].get(tile)
                if tile not in area or terrain is None or terrain[1] != 0 or terrain[0] in (4, 5):
                    errors.append("friendly item source or destination is not reachable dry ground: " + identity)
            if (not any(room[0] == 1 and room[2] == pickup["seat"] and target in room[3] for room in level["rooms"])
                    and target not in boss_room_tiles(level, pickup["seat"])):
                errors.append("friendly mission item destination is not its own dungeon heart: " + identity)
            if DISCOVERY_MESSAGE is None or "Action\tmessage\t1\t" + DISCOVERY_MESSAGE not in rows:
                errors.append("friendly mission discovery message differs from approved wording: " + identity)
        # A delivery tile must be dry, reachable and inside the original consumer region.
        for identity, delivery in proof.get("mission_deliveries", {}).items():
            target = tuple(delivery["tile"])
            inside_receiving_area = True
            if "region" in delivery:
                x1, y1, x2, y2 = delivery["bounds"]
                region = re.search(r"^Region\s+" + re.escape(delivery["region"]) +
                                   r"\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)", text, re.M)
                if not region or list(map(int, region.groups())) != delivery["bounds"]:
                    errors.append("mission delivery region changed: " + identity)
                inside_receiving_area = x1 <= target[0] <= x2 and y1 <= target[1] <= y2
            else:
                inside_receiving_area = any(room[0] == 1 and room[2] == delivery["seat"] and target in room[3]
                                            for room in level["rooms"])
            tile = level["tiles"].get(target)
            if target not in area or tile is None or tile[1] != 0 or tile[0] in (4, 5) or not inside_receiving_area:
                errors.append("mission delivery tile is not reachable dry ground in its reviewed receiving area: " + identity)
            drops = [row.split() for rows in blocks.values() for row in rows
                     if row.startswith("Action\tstonedrop\t") and row.split()[3] == identity]
            expected_target = list(map(str, (delivery["seat"], *target)))
            if len(drops) != 1 or drops[0][4:] != expected_target:
                errors.append("mission item does not use its exact reviewed destination: " + identity)
        for name, definition in proof.get("regions", {}).items():
            match = re.search(r"^Region\s+" + re.escape(name) + r"\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)", text, re.M)
            if not match or list(map(int, match.groups())) != definition["bounds"]:
                errors.append("grouped region bounds differ: " + name)
                continue
            x1, y1, x2, y2 = definition["bounds"]
            tiles = {(x, y) for x in range(x1, x2 + 1) for y in range(y1, y2 + 1)} & area
            opened = {tile for tile in tiles if level["tiles"][tile][1] == 0 and level["tiles"][tile][0] not in (4, 5)}
            if len(tiles) < definition.get("minimum_potential_tiles", 0) or len(opened) < definition.get("minimum_open_tiles", 0):
                errors.append("insufficient reachable grouped region tiles: " + name)
        for name, definition in proof.get("crossing_bridges", {}).items():
            a, b, c, d = definition["bounds"]
            expected_tiles = {(x, y) for x in range(a, c + 1) for y in range(b, d + 1)}
            bridge = next((room for room in level["rooms"] if room[1] == definition["room"]), None)
            if bridge is None or bridge[0] not in (12, 13) or set(bridge[3]) != expected_tiles or expected_tiles - area:
                errors.append("crossing region differs from the actual reachable bridge: " + name)
            if definition.get("direction", "north") in ("north", "south"):
                banks = [{(x, y) for x in range(a, c + 1)} for y in (b - 1, d + 1)]
            else:
                banks = [{(x, y) for y in range(b, d + 1)} for x in (a - 1, c + 1)]
            for bank in banks:
                if not any(tile in area and level["tiles"][tile][0] not in (4, 5) for tile in bank):
                    errors.append("crossing has no reachable dry entry or exit bank: " + name)
        for name, target in {**proof.get("attack_targets", {}), **proof.get("initial_creatures", {})}.items():
            if (name, target["seat"], tuple(target["tile"])) not in level["creatures"]:
                errors.append("regional attack target seat or position differs: " + name)
            if "class" in target:
                row = next((row.split() for _, row in lines(section(text, "Creatures")) if row.split()[1] == name), None)
                if row is None or row[6] != target["class"]:
                    errors.append("original creature class differs: " + name)
        shooting = proof.get("shooting_route")
        if shooting:
            rows = [row.split() for _, row in lines(section(text, "Creatures"))]
            shooter = next((row for row in rows if row[1] == shooting["shooter"]), None)
            definitions = content_packages.read_text(ROOT, "config/creatures.cfg")
            definition = re.search(r"\[Creature\]\s*Name\s+" + re.escape(shooting["class"]) + r"\b(.*?)\[/Creature\]", definitions, re.S)
            skill = next((row.split() for _, row in lines(definition[1]) if row.startswith("MissileLaunch")), None)
            if (shooter is None or shooter[6] != shooting["class"] or int(shooter[7]) != shooting["level"]
                    or skill is None or int(skill[5]) > shooting["level"]
                    or float(skill[3]) + float(skill[4]) * shooting["level"] != shooting["range"]):
                errors.append("original shooter level or available projectile range differs")
            # The shooter starts in the gallery, walled off from the heart, so its shooting positions are
            # walked from the shooter's own start tile; that tile must itself be open dry ground.
            origin_tile = (int(shooter[3]), int(shooter[4])) if shooter is not None else level["start"]
            opened, queue = set(), deque([origin_tile])
            while queue:
                tile = queue.popleft()
                if tile in opened or tile not in level["tiles"] or level["tiles"][tile][1] != 0 or level["tiles"][tile][0] in (4, 5):
                    continue
                opened.add(tile)
                queue.extend(neighbours(tile))
            for target, origin in shooting["positions"]:
                distance = math.dist(target, origin)
                steps = max(1, math.ceil(distance * 4))
                ray = [(math.floor(origin[0] + (target[0] - origin[0]) * i / steps + .5),
                        math.floor(origin[1] + (target[1] - origin[1]) * i / steps + .5)) for i in range(steps + 1)]
                if (tuple(origin) not in opened or not 0 < distance <= shooting["range"]
                        or any(tile not in level["tiles"] or level["tiles"][tile][1] != 0 for tile in ray)):
                    errors.append("shooting position or open projectile ray is unavailable")

        for coordinates in proof.get("open_route_tiles", []):
            tile = tuple(coordinates)
            if tile not in area or level["tiles"][tile][1] != 0 or level["tiles"][tile][0] in (4, 5):
                errors.append("required open dry route tile is blocked: " + str(coordinates))
        for name, crossing in proof.get("crossing_paths", {}).items():
            a, b, c, d = proof["regions"][name]["bounds"]
            path = [tuple(tile) for tile in crossing["path"]]
            if (crossing["direction"] != "north" or not path or path[0][1] != d + 1 or path[-1][1] != b - 1
                    or any(not a <= x <= c or not b <= y <= d for x, y in path[1:-1])
                    or any(abs(x - u) + abs(y - v) != 1 for (x, y), (u, v) in zip(path, path[1:]))
                    or any(tile not in area or not passable(level, tile) or level["tiles"][tile][1] != 0 for tile in path)):
                errors.append("original open tunnel crossing is unavailable: " + name)
        for claim in proof.get("room_claims", []):
            room = next((r for r in level["rooms"] if r[1] == claim["name"]), None)
            a, b, c, d = claim["bounds"]
            tiles = {(x, y) for x in range(a, c + 1) for y in range(b, d + 1)}
            condition = "Cond\troomclaimed\t1\t" + "\t".join(map(str, claim["bounds"]))
            if (room is None or room[0] != claim["type"] or room[2] != claim["seat"]
                    or set(room[3]) != {tuple(t) for t in claim["tiles"]} or set(room[3]) != tiles
                    or tiles - area or condition not in expected[claim["goal"]]["conditions"]):
                errors.append("original required room footprint or ownership observer differs: " + claim["name"])
        for footprint in proof.get("footprints", []):
            expected_tiles = {(x, y) for a, b, c, e in footprint["runs"] for x in range(a, c + 1) for y in range(b, e + 1)}
            x1, y1, x2, y2 = footprint["bounds"]
            actual_tiles = {(x, y) for (x, y), (kind, fullness, _) in level["tiles"].items()
                            if x1 <= x <= x2 and y1 <= y <= y2 and fullness == 0 and kind not in (4, 5)}
            # Only the exact unclaimable Moreya gate room of the raid seat may be left out of a floor footprint.
            excluded = footprint.get("excluded_room")
            if excluded:
                gate_tiles = {tuple(tile) for tile in excluded["tiles"]}
                room = next((room for room in level["rooms"] if room[1] == excluded["name"]), None)
                if (room is None or room[0] != excluded["type"] or room[2] != excluded["seat"] or set(room[3]) != gate_tiles
                        or excluded["seat"] == level["human"] or gate_tiles & expected_tiles):
                    errors.append("excluded gate room of a floor footprint differs: " + footprint["goal"])
                actual_tiles -= gate_tiles
            # Fields dug open for the raid path were full ground in the original footprint; they are listed exactly,
            # must be open reachable dry floor and are no part of the original footprint.
            path_tiles = {tuple(tile) for tile in footprint.get("raid_path_tiles", [])}
            if path_tiles - actual_tiles or path_tiles & expected_tiles or path_tiles - area:
                errors.append("raid path fields of a floor footprint differ: " + footprint["goal"])
            actual_tiles -= path_tiles
            if actual_tiles != expected_tiles or expected_tiles - area:
                errors.append("original floor footprint differs or is unreachable: " + footprint["goal"])
            covered = set()
            for condition in expected[footprint["goal"]]["conditions"]:
                fields = condition.split()
                if fields[:2] == ["Cond", "groundclaimed"]:
                    a, b, c, e = map(int, fields[3:7])
                    covered.update((x, y) for x in range(a, c + 1) for y in range(b, e + 1))
            if covered != expected_tiles:
                errors.append("main observer does not check every original floor tile: " + footprint["goal"])
        for name, expected_trap in proof.get("required_traps", {}).items():
            found = None
            for trap in re.findall(r"\[Trap\](.*?)\[/Trap\]", section(text, "Traps"), re.S):
                rows = [row.split() for _, row in lines(trap)]
                if rows[0][1] == name:
                    count = int(rows[0][3])
                    found = {"type": int(rows[0][0]), "seat": int(rows[0][2]),
                             "tiles": [list(map(int, row[:2])) for row in rows[1:count + 1]]}
            if found != expected_trap:
                errors.append("named required gate differs from its original position: " + name)
        supply = proof.get("supply_expansion")
        if supply:
            rooms = {name: (kind, seat, set(tiles)) for kind, name, seat, tiles in level["rooms"]}
            dorm = rooms.get(supply["dormitory"], (0, 0, set()))
            hatch = rooms.get(supply["hatchery"], (0, 0, set()))
            if dorm[:2] != (2, level["human"]) or hatch[:2] != (8, level["human"]):
                errors.append("original supply rooms changed ownership or type")
            creature_rows = {row.split()[1]: row.split() for _, row in lines(section(text, "Creatures"))}
            definitions = content_packages.read_text(ROOT, "config/creatures.cfg")
            occupied_beds = set()
            for bed in supply["beds"]:
                row = creature_rows.get(bed["creature"])
                a, b, c, d = bed["bounds"]
                footprint = {(x, y) for x in range(a, c + 1) for y in range(b, d + 1)}
                if row is None or int(row[0]) != level["human"]:
                    errors.append("missing original supply resident: " + bed["creature"])
                    continue
                definition = re.search(r"\[Creature\]\s*Name\s+" + re.escape(row[6]) + r"\b(.*?)\[/Creature\]", definitions, re.S)
                dimensions = tuple(map(int, re.search(r"BedDim\s+(\d+)\s+(\d+)", definition[1]).groups()))
                if (c - a + 1, d - b + 1) not in (dimensions, dimensions[::-1]) or footprint & occupied_beds:
                    errors.append("supply bed dimensions or overlap differ: " + bed["creature"])
                occupied_beds.update(footprint)
            a, b, c, d = supply["hatchery_bounds"]
            hatch_tiles = {(x, y) for x in range(a, c + 1) for y in range(b, d + 1)}
            additions = (occupied_beds - dorm[2]) | (hatch_tiles - hatch[2])
            other_rooms = set().union(*(tiles for name, (_, _, tiles) in rooms.items()
                                      if name not in (supply["dormitory"], supply["hatchery"])))
            if len(supply["beds"]) != supply.get("resident_count", 9) or occupied_beds & hatch_tiles or additions - area or additions & other_rooms or c - a < 2 or d - b < 2:
                errors.append("supply expansion is blocked or lacks the required beds and a coop site")
            config = content_packages.read_text(ROOT, "config/rooms.cfg")
            bed_cost = int(re.search(r"^\s*DormitoryCostPerTile\s+(\d+)", config, re.M)[1])
            food_cost = int(re.search(r"^\s*HatcheryCostPerTile\s+(\d+)", config, re.M)[1])
            cost = len(occupied_beds - dorm[2]) * bed_cost + len(hatch_tiles - hatch[2]) * food_cost
            budget = supply["starting_gold"]
            income = supply.get("mining_income")
            if income:
                rows = blocks.get(income["trigger"], [])
                condition = "Cond\tmined\t" + str(level["human"]) + "\t>=\t" + str(income["amount"])
                gift = "Action\tgold\t" + str(level["human"]) + "\t" + str(income["gift"])
                if [row for row in rows if row.startswith("Cond\t")] != [condition] or gift not in rows:
                    errors.append("supply mining income source differs")
                budget += income["amount"] + income["gift"]
            if cost != supply["cost"] or cost > budget or int(level["seats"][level["human"]]["gold"]) != supply["starting_gold"]:
                errors.append("original supply expansion budget differs")
            human = next(block for block in re.findall(r"\[Seat\](.*?)\[/Seat\]", section(text, "Seats"), re.S)
                         if re.search(r"seatId\s+" + str(level["human"]) + r"\b", block))
            if not {"roomDormitory", "roomHatchery"} <= set(section(human, "SkillDone").split()):
                errors.append("supply expansion skills are unavailable")
        regional = proof.get("regional_gold")
        if regional:
            x1, y1, x2, y2 = regional["bounds"]
            available = sum(tile_gold(level, (x, y), fullness) for (x, y), (kind, fullness, _) in level["tiles"].items()
                            if (x, y) in area and x1 <= x <= x2 and y1 <= y <= y2 and kind == 2)
            if available < regional["minimum"]:
                errors.append("insufficient reachable regional mining reserve")
        setup = review.get("setup")
        if setup:
            config = content_packages.read_text(ROOT, "config/rooms.cfg")
            bed_cost = int(re.search(r"^\s*DormitoryCostPerTile\s+(\d+)", config, re.M)[1])
            food_cost = int(re.search(r"^\s*HatcheryCostPerTile\s+(\d+)", config, re.M)[1])
            cost = setup["bed_tiles"] * bed_cost + setup["hatchery_tiles"] * food_cost
            creatures = content_packages.read_text(ROOT, "config/creatures.cfg")
            creature = re.search(r"\[Creature\]\s*Name\s+" + setup["bed_class"] + r"\b(.*?)\[/Creature\]", creatures, re.S)[1]
            dimensions = list(map(int, re.search(r"BedDim\s+(\d+)\s+(\d+)", creature).groups()))
            if dimensions != setup["bed_dimensions"] or cost != setup["cost"] or int(level["seats"][level["human"]]["gold"]) != setup["starting_gold"] or cost > setup["starting_gold"]:
                errors.append("starting supply budget or bed size differs from the concrete setup proof")
            a, b, c, e = setup["hatchery_bounds"]
            site = {(x, y) for x in range(a, c + 1) for y in range(b, e + 1)} | {tuple(tile) for tile in setup["bed_positions"]}
            occupied = {tile for _, _, _, footprint in level["rooms"] for tile in footprint}
            if site - area or site & occupied or any(level["tiles"][tile][2] not in (None, level["human"]) for tile in site):
                errors.append("starting supply build site is blocked or occupied")
            human_block = next(block for block in re.findall(r"\[Seat\](.*?)\[/Seat\]", section(text, "Seats"), re.S)
                               if re.search(r"seatId\s+" + str(level["human"]) + r"\b", block))
            available = section(human_block, "SkillDone").split()
            if any(skill not in available for skill in setup["skills"]):
                errors.append("starting supply room is not unlocked")
        gold = sum(tile_gold(level, tile, fullness) for tile, (kind, fullness, _) in level["tiles"].items()
                   if tile in area and kind == 2)
        if gold < proof.get("minimum_mineable_gold", 0):
            errors.append("insufficient actual mineable gold for grouped goal")
        for name in proof.get("named_creatures", []):
            if not any(creature == name and tile in area for creature, _, tile in level["creatures"]):
                errors.append("unreachable or absent grouped target: " + name)
    return errors


# Validate explicit objective identities and only the individually mapped completion triggers.
def objective_errors(text, level_name):
    declarations, states, errors = {}, {}, []
    grouped = set()
    review = GROUP_REVIEW.get(level_name, {})
    reviewed_triggers = {item["completion"]: item["conditions"] for item in review.get("goals", {}).values()}
    reviewed_triggers.update({name: item["conditions"] for name, item in review.get("extra_status_triggers", {}).items()})
    reviewed_triggers.update(review.get("preserved_conditions", {}))
    trigger_names = set(re.findall(r"^Name\t([^\r\n]+)", section(text, "Triggers"), re.M)) if "[Triggers]" in text else set()
    region_names = set(re.findall(r"^Region\t(\S+)", text, re.M))
    conditions_to_check = []
    for block in re.findall(r"\[Trigger\](.*?)\[/Trigger\]", text, re.S):
        rows = lines(block)
        trigger = next((row.split(None, 1)[1] for _, row in rows if row.startswith("Name\t")), "")
        conditions = "\n".join(row for _, row in rows if row.startswith("Cond\t"))
        fingerprint = hashlib.sha256(conditions.encode("utf-8")).hexdigest()
        has_state = any(row.startswith("Action\tobjectivestate\t") for _, row in rows)
        if has_state or trigger.startswith("goal"):
            expected_conditions = reviewed_triggers.get(trigger)
            if expected_conditions is not None:
                if conditions.splitlines() != expected_conditions:
                    errors.append("grouped status conditions differ from reviewed conditions: " + trigger)
            elif OBJECTIVE_CONDITIONS.get(level_name + "/" + trigger) != fingerprint:
                errors.append("objective status trigger conditions differ from reviewed conditions: " + trigger)
        conditions_to_check.extend((trigger, row.split()) for _, row in rows if row.startswith("Cond\t"))
        for number, row in rows:
            fields = row.split(None, 5)
            if fields[:2] == ["Action", "objective"]:
                errors.append("legacy objective without an individual ID: " + trigger)
            elif fields[0] == "Action" and fields[1] in GROUP_KINDS | {"objectiveid"}:
                if len(fields) < 5:
                    errors.append("invalid objectiveid in " + trigger)
                    continue
                key = fields[2], fields[3]
                if key in declarations:
                    errors.append("duplicate objective ID " + fields[3])
                declarations[key] = row.split(None, 4)[4]
                if fields[1] in GROUP_KINDS:
                    grouped.add(key)
            elif fields[:2] == ["Action", "objectivestate"]:
                if len(fields) != 5 or fields[4] not in ("reached", "failed"):
                    errors.append("invalid objective state in " + trigger)
                    continue
                key = fields[2], fields[3]
                states.setdefault(key, []).append((trigger, fields[4]))
    for key in states:
        if key not in declarations:
            errors.append("status references undeclared objective " + key[1])
    for trigger, fields in conditions_to_check:
        if fields[:2] in (["Cond", "minedregion"], ["Cond", "killedin"]):
            expected_size = 6 if fields[1] == "minedregion" else 4
            if len(fields) != expected_size or fields[3] not in region_names:
                errors.append("unknown presentation region or malformed regional history in " + trigger)
        if fields[:2] == ["Cond", "attackedregion"]:
            if (len(fields) != 5 or not fields[2].isdigit() or not fields[3].isdigit()
                    or int(fields[2]) < 1 or int(fields[3]) < 1 or fields[2] == fields[3]
                    or fields[4] not in region_names):
                errors.append("invalid regional attack seat, target or region in " + trigger)
        if fields[:2] == ["Cond", "crossed"]:
            if (len(fields) not in (5, 7) or not fields[2].isdigit() or int(fields[2]) < 1
                    or fields[3] not in region_names or fields[4] not in ("north", "south", "east", "west")
                    or len(fields) == 7 and (fields[5] != "after" or fields[6] not in trigger_names)):
                errors.append("invalid crossing region, direction, seat or prerequisite in " + trigger)
        if fields[:2] == ["Cond", "trigger"]:
            if len(fields) not in (3, 4) or fields[2] not in trigger_names or len(fields) == 4 and fields[3] not in ("0", "1"):
                errors.append("unknown trigger-history reference in " + trigger)
        if fields[:2] == ["Cond", "objective"]:
            if len(fields) != 5 or fields[4] not in ("open", "reached", "failed") or not any(
                    key[1] == fields[3] and key[0] in (fields[2], "-1") for key in declarations):
                errors.append("unknown objective-state reference in " + trigger)
        if fields[:2] == ["Cond", "trapgone"]:
            traps = section(text, "Traps")
            if len(fields) != 3 or not re.search(r"^\d+\t" + re.escape(fields[2]) + r"\t", traps, re.M):
                errors.append("trapgone has no initial named trap in " + trigger)
        if fields[:2] == ["Cond", "spawncleared"]:
            source = next((block for block in re.findall(r"\[Trigger\](.*?)\[/Trigger\]", text, re.S)
                           if re.search(r"^Name\t" + re.escape(fields[2]) + r"$", block, re.M)), None) if len(fields) >= 4 else None
            actions = [row for _, row in lines(source or "") if row.startswith("Action\t")]
            index = int(fields[3]) if len(fields) >= 4 and fields[3].isdigit() else -1
            if index < 0 or index >= len(actions) or not actions[index].startswith("Action\tspawn\t"):
                errors.append("spawncleared does not reference an actual original spawn action in " + trigger)
            if len(fields) not in (4, 6) or len(fields) == 6 and (
                    fields[4] != "atheart" or not fields[5].isdigit() or int(fields[5]) <= 0):
                errors.append("invalid spawncleared death-location restriction in " + trigger)
    for key, description in declarations.items():
        if key in grouped:
            if not any(state == "reached" for _, state in states.get(key, [])):
                errors.append("grouped objective has no completing trigger: " + key[1])
            continue
        identity = re.fullmatch(re.escape(level_name.lower()) + r"-o(\d{2})", key[1])
        index = int(identity[1]) if identity else 0
        if index < 1 or key[1] in HINT_IDS | REMOVED_OBJECTIVE_IDS:
            errors.append("objective ID differs from fixed inventory: " + key[1])
        completions = {trigger for trigger, state in states.get(key, []) if state == "reached"}
        if not completions:
            errors.append("objective has no completing trigger: %s: %s" % (key[1], description))
        expected = OBJECTIVE_TRIGGERS.get(level_name, [])
        if index < 1 or index > len(expected) or completions != set(expected[index - 1] or ()):
            errors.append("objective completion differs from reviewed trigger mapping: " + key[1])
        if key[1] in OBJECTIVE_COVERAGE_PENDING:
            errors.append("objective partially covered: " + key[1] + ": " + OBJECTIVE_COVERAGE_PENDING[key[1]])
    for index in range(1, len(OBJECTIVE_TRIGGERS.get(level_name, ())) + 1):
        identity = level_name.lower() + "-o%02d" % index
        if identity not in HINT_IDS | REMOVED_OBJECTIVE_IDS and not any(key[1] == identity for key in declarations):
            errors.append("required stable objective ID is missing: " + identity)
    errors.extend(grouped_goal_errors(text, level_name))
    return errors


# Read ordered campaign entries of the wing packages without interpreting story prose as configuration syntax.
def campaign_entries(root):
    return campaign_packages.entries(root)


# Escape Markdown table separators while preserving the original story sentences.
def cell(value):
    return value.replace("|", "\\|").replace("\\n", " ").replace("\n", " ")


# Build a reproducible inventory of the level files (paths relative to base), exact goals, script conditions and story
# wording.
def inventory(root, paths, base):
    entries = {entry["File"]: entry for entry in campaign_entries(root)}
    result = ["# Campaign goal inventory", "", "Generated by source/tests/check_campaign_playability.py --write-inventory.", "",
              "This lists exact registered goals and script instructions, including the dropped maps outside Campaign.cfg.",
              "Every goal-bearing briefing sentence is reproduced verbatim. Match yes means its gameplay requirement is checked by a registered goal or script; no identifies the exact unchecked clause, including mixed sentences. Narrative context is omitted. Route/order instructions are not treated as satisfied merely because enemies are eliminated.", "",
              "Static reachability is a necessary condition, not a combat or script-solvability proof. Only once triggers whose sole conditions are elapsed time may open terrain for this analysis; flags, kills and other conditions are never assumed fulfilled.", ""]
    for path in sorted(paths, key=lambda level: level.name):
        text = campaign_packages.read_level_file(root, path)
        entry = entries.get("campaign/" + path.name)
        result += ["## " + path.stem, "", "File: `" + path.relative_to(base).as_posix() + "`" + (" (not listed in a campaign package)." if entry is None else "."), "", "| Source | Exact requirement | Match |", "| --- | --- | --- |"]
        for _, line in lines(section(text, "Goals")):
            result.append("| [Goals] | `" + cell(line) + "` | yes |")
        for number, line in lines(text):
            parts = line.split(None, 3)
            if parts[:2] == ["Action", "hint"]:
                result.append("| Advisory hint line %d | `%s` | not an objective; no state required |" % (number, cell(line)))
            elif len(parts) >= 2 and (parts[:2] in (["Action", "objective"], ["Action", "objectiveid"], ["Action", "win"], ["Cond", "goal"])):
                result.append("| Script line %d | `%s` | yes |" % (number, cell(line)))
        review = GROUP_REVIEW.get(path.stem)
        if review:
            result += ["", "### Main and optional goals", "", "| Group | Goal | Current completion conditions |", "| --- | --- | --- |"]
            for identity, definition in review["goals"].items():
                result.append("| " + ("optional" if definition["kind"] == "optionalobjectiveid" else "main") + " | `" + identity + "`: " + cell(definition["text"]) + " | `" + definition["completion"] + "`: " + cell("; ".join(definition["conditions"])) + " |")
            result += ["", "Possible route (static, not a playthrough):"] + ["- " + item for item in review["route"]] + ["", review["runtime_limit"], ""]
        trigger_conditions = {}
        for block in re.findall(r"\[Trigger\](.*?)\[/Trigger\]", text, re.S):
            rows = [row for _, row in lines(block)]
            trigger = next((row.split(None, 1)[1] for row in rows if row.startswith("Name\t")), "")
            conditions = "; ".join(row for row in rows if row.startswith("Cond\t"))
            trigger_conditions[trigger] = conditions
            for row in rows:
                if row.startswith("Action\tobjectivestate\t"):
                    result.append("| Trigger `%s` | `%s`; conditions: `%s` | yes |" % (trigger, cell(row), cell(conditions)))
        for error in objective_errors(text, path.stem):
            result.append("| Objective mapping | " + cell(error) + " | no: requires design decision |")
        for block in re.findall(r"\[Trigger\](.*?)\[/Trigger\]", text, re.S):
            for _, row in lines(block):
                fields = row.split(None, 4)
                if fields[:2] != ["Action", "objectiveid"] or len(fields) != 5:
                    continue
                review = OBJECTIVE_REVIEW.get(fields[3])
                if review is None:
                    continue
                index = int(fields[3].rsplit("-o", 1)[1])
                if OBJECTIVE_TRIGGERS[path.stem][index - 1] and fields[3] not in OBJECTIVE_COVERAGE_PENDING:
                    continue
                candidates, missing, question = review
                candidate_conditions = "; ".join(candidate + ": " + trigger_conditions.get(candidate, "no matching existing trigger")
                                                 for candidate in candidates.split(", "))
                result.append("| Open requirement `%s`: %s | Candidates/conditions: `%s`; missing: %s Proposal/question: %s | open |" %
                              (fields[3], cell(fields[4]), cell(candidate_conditions), cell(missing), cell(question)))
        if entry:
            sentences = re.split(r"(?<=[.!?])\s+", entry.get("Briefing", "").replace("\\n", " "))
            for index, match in BRIEFING_MATCH[path.stem].items():
                result.append("| Briefing | " + cell(sentences[index - 1].strip()) + " | " + match + " |")
        result.append("")
    return "\n".join(result)


# Exercise bad fixtures with fixed expectations on the levels of wing 1, with fixed synthetic additions where no level
# has the feature.
def self_test(root):
    """Exercises the checker on the levels of wing 1. The old levels of wings 2 to 6 and the dropped maps that served as
    test material were deleted with their cases (Mario, 2026-12-09); the generic cases run on MoldPit."""
    original = campaign_packages.read_level(root, "MoldPit")
    bad = parse_level(original)
    bad["scripts"].append((1, ["Cond", "goal", "1", "MissingGoal"]))
    assert any("missing seat/goal" in error for error in check_level(bad))
    bad = parse_level(original)
    bad["goals"] = [("ProtectDungeonTemple", "NULL")]
    bad["scripts"] = []
    assert "no winning goal or player script win" in check_level(bad)
    for kind in (3, 4, 5, 6):
        bad["tiles"][1, 1] = (kind, 100.0, None)
        assert not passable(bad, (1, 1)), "indestructible/liquid tile must block"
    bad["tiles"][1, 1] = (1, 100.0, 2)
    assert not passable(bad, (1, 1)), "enemy claimed wall must block"
    bad = parse_level(original)
    bad["rooms"] = [room for room in bad["rooms"] if room[0] != 1]
    assert "player has no dungeon temple" in check_level(bad)
    bad = parse_level(original)
    bad["goals"] += [("ClaimNTiles", "999999"), ("MineNGold", "999999999")]
    errors = check_level(bad)
    assert any("claimable tiles" in error for error in errors)
    assert any("mineable gold" in error for error in errors)
    for malformed in (original.replace("[/Tiles]", "[/Seats]", 1),
                      original.replace("seatId\t1", "seatId\t0", 1)):
        rejected = False
        try:
            parse_level(malformed)
        except ValueError:
            rejected = True
        assert rejected, "malformed loading input must be rejected"
    bad = parse_level(original)
    bad["tiles"][7, 5] = (3, 100.0, None)
    opening = "\n[Trigger]\nMode\tonce\nCond\ttime\t2400\nAction\tterrain\t7\t5\t7\t5\tpath\n[/Trigger]\n"
    bad["text"] += opening
    assert timed_openings(bad)["tiles"][7, 5] == (1, 0.0, None)
    bad["text"] = bad["text"].replace("Cond\ttime\t2400", "Cond\tflag\tblocked\t1")
    assert timed_openings(bad)["tiles"][7, 5] == (3, 100.0, None), "conditional gate must stay blocked"
    # The raid of MoldPit and the stone delivery goal of RatWarren must not be weakened
    for name, old, new in (
        ("MoldPit", "Cond\traid\tdefeated", "Cond\ttime\t0"),
        ("RatWarren", "Cond\tdeliveredstone\thidden-stone", "Cond\ttime\t0"),
    ):
        candidate = campaign_packages.read_level(root, name)
        assert old in candidate
        assert grouped_goal_errors(candidate.replace(old, new), name), (name, old)
    # No level keeps a regional mining history, so a fixed presentation observer for the sealed gold cave of
    # DrownedLarder is added for this test only; a missing region must be rejected.
    larder = campaign_packages.read_level(root, "DrownedLarder")
    assert larder.count("[/Triggers]") == 1 and "Region\tGoldCave\t" in larder
    cave_mined = larder.replace("[/Triggers]", "[Trigger]\nName\tcaveMined\nMode\tonce\nCond\tminedregion\t1\tGoldCave\t>=\t600\n[/Trigger]\n[/Triggers]")
    assert not objective_errors(cave_mined, "DrownedLarder"), "gold cave mining must have an exact source"
    wrong_source = cave_mined.replace("minedregion\t1\tGoldCave", "minedregion\t1\tMissingRegion")
    assert any("unknown presentation region" in error for error in objective_errors(wrong_source, "DrownedLarder"))
    # Worker-carried floor stones: hidden region, no bearer for the keeper, exact delivery and reward. The hidden stone
    # of RatWarren, which reveals the bonus level of wing 1, has no reviewed pickup proof and announces itself with a
    # tutorial hint; for this test only it gets a fixed proof from its level text (stone at 3,44 in StoneChamber
    # 2,43-4,45, delivered to the heart at 23,40) and the approved discovery message.
    assert "reachability" not in GROUP_REVIEW["RatWarren"]
    rat_stone = campaign_packages.read_level(root, "RatWarren")
    assert rat_stone.count("Cond\tregion\t1\tStoneChamber\n") == 1
    rat_stone = rat_stone.replace("Cond\tregion\t1\tStoneChamber\n",
                                  "Cond\tregion\t1\tStoneChamber\nAction\tmessage\t1\t" + DISCOVERY_MESSAGE + "\n")
    GROUP_REVIEW["RatWarren"]["reachability"] = {"mission_pickups": {"hidden-stone": {
        "carrier": "worker", "source": [3, 44], "destination": [23, 40], "seat": 1, "discovery": "stoneChamberEntered",
        "region": "StoneChamber", "bounds": [2, 43, 4, 45], "delivery": "stoneHome",
        "reward": "Action\tdiscover\tcampaign/ForgottenPit.level"}}}
    try:
        identity = "hidden-stone"
        create = "Action\tstonecreate\t3\t44\thidden-stone\t1\t23\t40"
        assert create in rat_stone
        assert not any(identity in error for error in grouped_goal_errors(rat_stone, "RatWarren")), identity
        pickup = GROUP_REVIEW["RatWarren"]["reachability"]["mission_pickups"][identity]
        for old, new, expected in (
                (create, "Action\tspawn\t1\t%d\t%d\t1\tGoblin:1@StoneBearer\n" % tuple(pickup["source"]) + create, "must not spawn a bearer"),
                (create, create + "\n" + create, "one exact floor creation"),
                ("Cond\tdeliveredstone\t" + identity, "Cond\tcarryingstone\t" + identity, "delivery or reward differs"),
                (pickup["reward"], "Action\tmessage\t1\tNo reward.", "delivery or reward differs"),
                ("Cond\tregion\t1\t" + pickup["region"] + "\n", "Cond\ttime\t0\n", "hidden discovery region"),
                ("Region\t" + pickup["region"] + "\t", "Region\t" + pickup["region"] + "Moved\t0\t0\t0\t0\nRegion\t" + pickup["region"] + "Old\t", "hidden discovery region"),
                (DISCOVERY_OPENING, "A stone lies here.", "approved wording")):
            assert old in rat_stone, old
            assert any(expected in error for error in grouped_goal_errors(rat_stone.replace(old, new), "RatWarren")), expected
        # The same stone sent home (stonecreate ... home): delivered to the central tile of the heart, 23,40
        home_stone = rat_stone.replace(create, "Action\tstonecreate\t3\t44\thidden-stone\t1\thome")
        pickup["destination"] = "home"
        assert home_tile(parse_level(home_stone), 1) == (23, 40)
        assert not any(identity in error for error in grouped_goal_errors(home_stone, "RatWarren")), identity
        assert any("one exact floor creation" in error for error in grouped_goal_errors(rat_stone, "RatWarren"))
    finally:
        GROUP_REVIEW["RatWarren"].pop("reachability")
    print("campaign playability self-test passed")


# The file of a level name (campaign or dropped map) in the public tree or a content or wing package, or None
# when it is not present (no content).
def present_level(name):
    path = campaign_packages.level_path(ROOT, name)
    return path if path.is_file() else None


# Check every configured level and fail on errors or a stale goal inventory.
def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--write-inventory", action="store_true")
    args = parser.parse_args()
    has_content = content_packages.has_content(ROOT)
    not_present = []
    if args.self_test:
        # The self-test reads the wing 1 levels of the content packages
        if present_level("MoldPit") is None and not has_content:
            content_packages.unchecked("campaign playability self-test", ["the campaign levels"])
            return 0
        self_test(ROOT)
        return 0
    # Both inventories lie in the content repository: that of the public levels (none since the maps of the first game were deleted)
    # and that of the levels of the content packages (the wings and the dropped maps), so no paid text is written into
    # the public tree; without content they are not checked
    inventories = []
    content = campaign_packages.content_repository(ROOT)
    if content is not None:
        public_levels = campaign_packages.all_level_files(ROOT, with_content=False)
        private = [entry["_path"] for entry in campaign_entries(ROOT) if not entry["_public"]]
        private += [path for path in campaign_packages.all_level_files(ROOT)
                    if path not in public_levels and path not in private]
        inventories.append((content / PUBLIC_INVENTORY, inventory(ROOT, public_levels, ROOT)))
        inventories.append((content / CONTENT_INVENTORY, inventory(ROOT, private, content)))
    else:
        not_present.append("the goal inventories")
    if args.write_inventory:
        for path, document in inventories:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(document, encoding="utf-8")
    failures = []
    entries = campaign_entries(ROOT)
    if len(entries) != CONFIGURED_LEVELS or len({entry.get("File") for entry in entries}) != CONFIGURED_LEVELS:
        failures.append("expected %d distinct configured campaign levels" % CONFIGURED_LEVELS)
    for dropped in DROPPED_MAPS:
        if "campaign/" + dropped + ".level" in {entry.get("File") for entry in entries}:
            failures.append("dropped map is still configured: " + dropped)
    # The dropped maps keep the full level checks of a configured level
    checked = entries + [{"File": "campaign/" + dropped + ".level"} for dropped in DROPPED_MAPS]
    configured_names = {Path(entry.get("File", "")).stem for entry in checked}
    for legacy_name in sorted(set(GROUP_REVIEW) - configured_names):
        legacy_path = campaign_packages.level_path(ROOT, legacy_name)
        if not legacy_path.is_file() and not has_content:
            not_present.append(legacy_path.name)
            continue
        try:
            failures.extend("campaign/" + legacy_path.name + ": " + error
                            for error in grouped_goal_errors(campaign_packages.read_level_file(ROOT, legacy_path), legacy_name))
        except (ValueError, OSError) as error:
            failures.append("campaign/" + legacy_path.name + ": " + str(error))
    for entry in checked:
        name = entry.get("File", "")
        path_level = campaign_packages.level_path(ROOT, name)
        if not path_level.is_file() and not has_content:
            not_present.append(path_level.name)
            continue
        try:
            if not path_level.is_file():
                raise ValueError("missing/invalid campaign level path")
            level = parse_level(campaign_packages.read_level_file(ROOT, path_level))
            failures.extend(name + ": " + error for error in check_level(level))
            failures.extend(name + ": " + error for error in objective_errors(level["text"], path_level.stem))
        except (ValueError, IndexError, KeyError, OSError) as error:
            failures.append(name + ": " + str(error))
    configured = {entry.get("File") for entry in checked}
    for legacy in content_packages.data_glob(ROOT, "levels/campaign", "*.level"):
        if "campaign/" + legacy.name not in configured:
            failures.extend("campaign/" + legacy.name + ": " + error
                            for error in objective_errors(campaign_packages.read_level_file(ROOT, legacy), legacy.stem))
    for path, document in inventories:
        if not path.is_file() or path.read_text(encoding="utf-8") != document:
            failures.append("goal inventory %s is missing or stale; regenerate with --write-inventory" % path)
    content_packages.unchecked("campaign playability", not_present)
    for error in failures:
        print(error)
    print("campaign playability: %d levels, %d errors" % (len(entries), len(failures)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
