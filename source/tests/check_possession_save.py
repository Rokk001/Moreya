"""Static check that the running possession of an AI keeper is saved and loaded completely (no build needed).

Checks against the sources of this branch:
- the possessed creature writes a [Possession] block (seat of the AI keeper, turns of the possession, no follower: the
  group that follows it is its own combat group, saved with the combat groups, combat system A10); a human keeper's
  possession is never written (a human cannot save while possessing); no creature writes a [PossessionGroup] block
- the reader takes the block back in the same order; old saves without it load as before, and the followers and the
  [PossessionGroup] blocks of the old follow group in older saves are read and dropped
- after loading, the server binds the keeper again before the first upkeep: possessor, possessed name of the player,
  possessed action and aura; the turns go on, so the free period and the drain continue where they stopped; the AI
  keeps its saved control timer (row D05); the combat group manager sees the possession and lets the group follow
A saved line is built from the field order of the writer and read back with the field order of the reader: the
values of the fixed example must come back unchanged.
"""
from pathlib import Path
import re
import time

ROOT = Path(__file__).resolve().parents[2]
START = time.monotonic()


def read(relative):
    return (ROOT / relative).read_text(encoding="utf-8")


def function(source, signature):
    """Return the source of the function that starts with the signature (up to its closing brace)."""
    start = source.index(signature)
    end = source.index("{", start) + 1
    depth = 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


problems = []


def check(condition, message):
    if not condition:
        problems.append(message)


creature = read("source/entities/Creature.cpp")
header = read("source/entities/Creature.h")
game_map = read("source/gamemap/GameMap.cpp")
care = read("source/ai/AiCare.cpp")
manager = read("source/game/CombatGroupManager.cpp")

check('POSSESSION_SAVE_OPEN = "[Possession]";' in creature and 'POSSESSION_SAVE_CLOSE = "[/Possession]";' in creature,
      "the possession block has no fixed tags")
check('POSSESSION_GROUP_SAVE_OPEN = "[PossessionGroup]";' in creature
      and 'POSSESSION_GROUP_SAVE_CLOSE = "[/PossessionGroup]";' in creature,
      "the follow group block of older saves has no fixed tags")

# ---- the writer
export = creature[creature.index("void Creature::exportToStream(std::ostream& os) const"):]
export = export[:export.index("\n}\n")]
block = export[export.index("os << \"\\t\" << POSSESSION_SAVE_OPEN"):]
block = block[:block.index("os << \" \" << POSSESSION_SAVE_CLOSE;")]
guard = export[:export.index("os << \"\\t\" << POSSESSION_SAVE_OPEN")]
check("(mPossessor != nullptr) && !mPossessor->getIsHuman()" in guard[guard.rindex("if("):],
      "only the possession of an AI keeper is written")
writer_fields = re.findall(r"<< (mPossessor->getSeat\(\)->getId\(\)|mPossessionTurns|nbFollowers|memberName)", block)
check(writer_fields == ["mPossessor->getSeat()->getId()", "mPossessionTurns", "nbFollowers"],
      "the possession block writes %s" % writer_fields)
check("const uint32_t nbFollowers = 0;" in guard[guard.rindex("if("):] + block,
      "A10: the possession block lists no follower (the combat group follows)")
check("POSSESSION_GROUP_SAVE_OPEN" not in export, "A10: no creature writes the follow group block any more")
for removed in ("mGroupMemberNames", "mGroupLeaderName", "formPossessionGroup", "followPossessionLeader",
                "isInPossessionGroup"):
    check(removed not in creature and removed not in header, "A10: the old follow group is replaced: " + removed)

# ---- the reader
reader = creature[creature.index("bool Creature::importFromStream(std::istream& is)"):]
reader = reader[:reader.index("\n}\n")]
possession = reader[reader.index("if(appearanceToken == POSSESSION_SAVE_OPEN)"):]
possession = possession[:possession.index("continue;")]
check("is >> possessorSeatId >> possessionTurns >> nbMembers" in possession and "is >> memberName" in possession
      and "close != POSSESSION_SAVE_CLOSE" in possession, "the possession block is not read in the written order")
for target in ("mSavedPossessorSeatId = possessorSeatId;", "mPossessionTurns = possessionTurns;"):
    check(target in possession, "the reader does not keep " + target)
group_reader = reader[reader.index("if(appearanceToken == POSSESSION_GROUP_SAVE_OPEN)"):]
group_reader = group_reader[:group_reader.index("continue;")]
check("is >> leaderName >> close" in group_reader and "close != POSSESSION_GROUP_SAVE_CLOSE" in group_reader,
      "the follower block of older saves is not read")
check("int32_t                         mSavedPossessorSeatId = -1;" in header,
      "an old save without the block must keep 'no possession'")

# ---- a fixed example line goes through the writer order and the reader order unchanged
EXAMPLE = {"seat": 3, "turns": 517}
line = "[Possession] %d %d %d [/Possession]" % (EXAMPLE["seat"], EXAMPLE["turns"], 0)
# An older save: the followers of the old follow group and a follower block are read and dropped
OLDER = "[Possession] 3 517 2 Grunt12 Archer4 [/Possession] [PossessionGroup] Wizard7 [/PossessionGroup]"


def load(text):
    """Model of the reader: the seat and the turns are kept, the old followers dropped."""
    tokens = text.split()
    loaded = {}
    while tokens:
        token = tokens.pop(0)
        if token == "[Possession]":
            loaded["seat"] = int(tokens.pop(0))
            loaded["turns"] = int(tokens.pop(0))
            count = int(tokens.pop(0))
            del tokens[:count]
            check(tokens.pop(0) == "[/Possession]", "the example possession block does not close")
        elif token == "[PossessionGroup]":
            tokens.pop(0)
            check(tokens.pop(0) == "[/PossessionGroup]", "the example group block does not close")
    return loaded


check(load(line) == EXAMPLE, "the example came back as %s" % load(line))
check(load(OLDER) == EXAMPLE, "an older save with the old follow group came back as %s" % load(OLDER))

# ---- the restore after loading, before the first upkeep
create = function(game_map, "void GameMap::createAllEntities()")
server_part = create[create.index("for(Creature* creature : mCreatures) creature->restoreGhostHunt();"):]
check("creature->restoreSavedPossession();" in server_part[:server_part.index("}")],
      "the server must restore the saved possessions with the other loaded states")
restore = function(creature, "void Creature::restoreSavedPossession()")
check("player->getIsHuman()" in restore and "(seat != getSeat())" in restore,
      "only an AI keeper of the creature's seat gets its possession back")
check("mSavedPossessorSeatId = -1;" in restore, "the restore must run once")
for needle, message in (("mPossessor = player;", "the possessor"),
                        ("player->setPossessedCreatureName(getName());", "the possessed name of the keeper"),
                        ("pushAction(Utils::make_unique<CreatureActionPossessed>(*this));", "the possessed action"),
                        ("addParticleEffect(POSSESSION_AURA_SCRIPT, -1);", "the aura")):
    check(needle in restore, "the restore does not give back " + message)
check("mPossessionTurns = 0;" not in restore[restore.index("mPossessor = player;"):],
      "the turns (free period and drain) must go on after loading")
# A10: the group manager finds the possessed member at every update, so the group follows it after a load too
update = function(manager, "void CombatGroupManager::update()")
check("found->second->isPossessed()" in update and "group.mPossessed = member;" in update,
      "A10: the combat group of the possessed creature follows it")
check('lines.push_back({"draw", {"D05", "nextControl", careNumber(mNextControl - now)}});' in care,
      "the AI must keep its saved possession control timer")

print('ODP_TEST_PHASE {"name":"test","seconds":%.3f}' % (time.monotonic() - START))
if problems:
    for problem in problems:
        print("FAIL: " + problem)
    raise SystemExit(1)
print("AI keeper possession saved and restored with turns, its combat group follows: PASS (static only)")
