"""Static checks of the campaign structure of Moreya; compiles nothing and never starts a game.

The campaign is read from its wing packages (scripts/campaign_packages.py): the public tree holds no wing, wings 1
to 3 come from the content repository with their fixed rows (in its check data); wings 4 to 6 are designed new and
have no package yet, so they must be missing (the campaign map shows them locked); without the content repository the
code is checked alone, wings 1 to 6 must be missing and the data parts that need the packages or the dropped maps
(scripts/content_packages.py) are named as not checked.

Each wing package lists exactly the 3 story levels of its wing in the fixed order and its bonus level, the package of
wing 1 also the tutorial (Tutorial=1, before the first story level of wing 1, no story level); the
Heartstone shards of wings 1 and 2 lie in their level 2, the third in level 3 of wing 3; Summon champion comes with
all shards from the level of the third shard on (wing 3 level 3, the wing 3 bonus level and every later level);
the first completion of a bonus level unlocks 1 Epic, 1 Rare and 1 Common item that the merchant of
every later level sells once; every level starts fresh. The runtime rules themselves are covered by
the Boost test 00-Campaign (test_Campaign.cpp); this check pins the data and the wiring.

Campaign texts: every entry has a title, a briefing and a debriefing; no title names an old province or
trial; every story briefing names its guild, leader, origin and raid size and its Warden key names the
leader; bonus briefings and debriefings name the item unlock; the bonus briefing of a later wing says that no raid
comes, the bonus briefing of wings 1 and 2 says that no band comes, and no title, briefing or debriefing of wings 1 and
2 names a raid (they bring bands, gangs and troupes, never raids; from wing 3 on guilds come and texts may say raid);
no campaign text and no scripted message of the 24 levels calls the Ziv a worker or names a removed warden, wave, wagon,
kept minion, Heartstone fragment or reputation.
"""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
import campaign_packages  # noqa: E402
import content_packages  # noqa: E402

# Fixed expected structure: (file, wing, title, bonus, shard, tutorial); Summon champion from the level of the last
# shard on (wing 3 level 3, wing 3 plan C6) in campaign order, every bonus level unlocks one Epic, one Rare and one
# Common item. The public tree holds no wing: the rows of wings 1 to 3 (the tutorial of wing 1 included) come from the
# content repository (checks/campaign_wings.json); a row of five fields is no tutorial.
EXPECTED = []
UNLOCK = "Epic Rare Common"
DROPPED = ("Dunmarrow", "Mirewatch", "Wolfscar", "Thornreach", "Stormhaven", "Silverdeep", "Ebonrook")
# Fixed raid of every story level: (file, Warden key, leaders, guild, origin, raid size) as the briefing names them;
# the raids of wing 1 come from the content repository
RAIDS = []
# The content rows; without content packages wings 1 to 6 must be missing and the public tree has no level
CONTENT = campaign_packages.content_data(ROOT, "campaign_wings")
if CONTENT is not None:
    EXPECTED += [tuple(row) + ((False,) if len(row) == 5 else ()) for row in CONTENT["expected"]]
    RAIDS += [(row[0], row[1], tuple(row[2]), row[3], row[4], row[5]) for row in CONTENT["raids"]]
else:
    content_packages.unchecked("campaign wings", ["the structure and raid rows of the wings"])
# Counts of the whole campaign (wings 1 to 3, counted once on feature/wing3-levels), and of the public tree alone
# (no wing)
STORY_LEVELS, BONUS_LEVELS, SHARDS, TUTORIALS = (9, 3, 3, 1) if CONTENT is not None else (0, 0, 0, 0)
WINGS = "123" if CONTENT is not None else ""
# Index of the first level that offers Summon champion: the level of the third and last shard of the structure rows;
# with fewer shards no level offers it
SHARD_ROWS = [index for index, row in enumerate(EXPECTED) if row[4]]
CHAMPION_FROM = SHARD_ROWS[2] if len(SHARD_ROWS) == 3 else len(EXPECTED)
# Names of the old provinces and trials that no level title may carry any more
OLD_TITLE_NAMES = ("Brackenford", "Coldwell", "Ravensledge", "Mossgate", "Tinmoor", "Greywater", "Highcairn", "Lanternhill",
                   "Saltmere", "Hollin Fen", "HollinFen", "Cinderhollow", "Ashcombe", "Ironbridge", "Bellwick", "Goldspire",
                   "Kingsfall", "Varn's Crossing", "VarnsCrossing", "Wraithwood", "Hollowmark", "Dunmarrow", "Mirewatch",
                   "Wolfscar", "Thornreach", "Stormhaven", "Silverdeep", "Ebonrook", "Crowshot Gallery", "Skittle Cavern",
                   "Swarm Night", "Boulder Course", "Twisting Halls")
# Words that no campaign text and no scripted message may use any more: the worker is a Ziv; wardens, waves,
# wagons, the kept minion, Heartstone fragments and reputation are gone from the campaign
WORKER_WORD = re.compile(r"\bworkers?\b", re.I)
REMOVED_WORDS = re.compile(r"\b(wardens?|waves?|wagons?|fragments?|reputation|keepminion|reeve|Osric|Tobin)\b", re.I)
BONUS_UNLOCK_TEXT = "one Epic, one Rare and one Common item"
# Wings that bring bands, gangs and troupes and never raids: their texts never name a raid, and their bonus briefing
# says that no band comes (BAND_BONUS_TEXT) instead of NO_RAID_TEXT
BAND_WINGS = ("1", "2")
BAND_BONUS_TEXT = "No band"
NO_RAID_TEXT = "No raid"
RAID_WORD = re.compile(r"\braids?\b", re.I)

failures = []


def check(condition, message):
    """Collects a failure message when the condition does not hold."""
    if not condition:
        failures.append(message)


def read(path):
    """Reads a repository file as text."""
    return (ROOT / path).read_text(encoding="utf-8")


def body(source, signature):
    """Extracts a complete brace-delimited function starting at its signature."""
    start = source.index(signature)
    opening = source.index("{", start)
    depth = 1
    end = opening + 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


# The Package.cfg texts of all wing packages in campaign order
definition = campaign_packages.definition_text(ROOT)
check(CONTENT is not None or campaign_packages.missing_wings(ROOT) == [1, 2, 3, 4, 5, 6],
      "without content packages wings 1 to 6 must be missing")
check(CONTENT is None or campaign_packages.missing_wings(ROOT) == [4, 5, 6],
      "wings 4 to 6 are designed new and must have no package yet")
# Comment lines may name the section markers; only the setting lines count
settings_text = "\n".join(line for line in definition.split("\n") if not line.startswith("#"))
check(not settings_text.split("[Level]", 1)[0].strip(), "a Package.cfg has settings outside of the [Level] entries")
entries = [dict(re.findall(r"^(\w+)=(.*)$", block, re.M)) for block in settings_text.split("[Level]")[1:]]

# CS1: the story levels in the order of the structure table, one bonus level per wing and the tutorial
check(len(entries) == len(EXPECTED), "the packages must list %d levels, found %d" % (len(EXPECTED), len(entries)))
check(sum(1 for e in entries if e.get("Bonus") != "1" and e.get("Tutorial") != "1") == STORY_LEVELS,
      "there must be %d story levels" % STORY_LEVELS)
check(sum(1 for e in entries if e.get("Bonus") == "1") == BONUS_LEVELS, "there must be %d bonus levels" % BONUS_LEVELS)
check(sum(1 for e in entries if e.get("Tutorial") == "1") == TUTORIALS, "there must be %d tutorial" % TUTORIALS)
for index, (file, wing, title, bonus, shard, tutorial) in enumerate(EXPECTED):
    if index >= len(entries):
        break
    entry = entries[index]
    check(entry.get("File") == file, "level %d must be %s, found %s" % (index, file, entry.get("File")))
    check(entry.get("Wing") == wing, file + " must belong to wing " + wing)
    check(entry.get("Title") == title, file + " must be titled " + title)
    check((entry.get("Bonus") == "1") == bonus, file + (" must" if bonus else " must not") + " be a bonus level")
    check((entry.get("Shard") == "1") == shard, file + (" must" if shard else " must not") + " hide a shard")
    check((entry.get("Tutorial") == "1") == tutorial,
          file + (" must" if tutorial else " must not") + " be the tutorial")
    check(not (tutorial and (bonus or shard)), file + ": the tutorial is neither a bonus level nor hides a shard")
    champion = index >= CHAMPION_FROM
    check((entry.get("Champion") == "1") == champion, file + (" must" if champion else " must not") + " offer Summon champion")
    check(entry.get("Unlock") == (UNLOCK if bonus else None), file + (" must unlock " + UNLOCK if bonus else " must unlock nothing"))
    check(campaign_packages.level_path(ROOT, file).is_file(), file + " is missing")
    for key in ("Briefing", "Debriefing", "Preview"):
        check(bool(entry.get(key)), file + " has no " + key)
    for key in ("Province", "Branch", "Heartstone"):
        check(key not in entry, file + " must not have the former key " + key)
for wing in WINGS:
    story = [e for e in entries if e.get("Wing") == wing and e.get("Bonus") != "1" and e.get("Tutorial") != "1"]
    bonus = [e for e in entries if e.get("Wing") == wing and e.get("Bonus") == "1"]
    check(len(story) == 3 and len(bonus) == 1, "wing " + wing + " needs 3 story levels and 1 bonus level")

# MAP6: the dropped maps are no longer listed; their files were deleted with the old levels of wings 2 to 6 (Mario,
# 2026-12-09) and must not come back
for name in DROPPED:
    check("campaign/" + name + ".level" not in [e.get("File") for e in entries], name + " must be dropped")
    check(content_packages.data_file(ROOT, "levels/campaign/" + name + ".level") is None,
          name + ".level was deleted and must not come back")

# CS3, CS6: the champion and unlock keys are documented in the file
if definition.strip() or CONTENT is not None:
    for key in ("Wing", "Bonus", "Shard", "Champion", "Unlock"):
        check(re.search(r"^# " + key + " ", definition, re.M) is not None, key + " needs a documentation line")
else:
    content_packages.unchecked("campaign wings", ["the documentation lines of the Package.cfg files"])
check(sum(1 for e in entries if e.get("Shard") == "1") == SHARDS, "the Heartstone needs %d shards here" % SHARDS)

# Loader and progression: wings, shards, settings; no provinces, branches or bonus Heartstone pieces
campaign = read("source/game/Campaign.cpp")
header = read("source/game/Campaign.h")
for key in ('key == "Wing"', 'key == "Shard"', 'key == "Champion"', 'key == "Unlock"'):
    check(key in campaign, "the loader must read " + key)
for key in ('key == "Province"', 'key == "Branch"', 'key == "Heartstone"'):
    check(key not in campaign, "the loader must not read " + key)
loader = body(campaign, "void Campaign::parseLevels(")
check("if(entry.mBonus)\n        {\n            entry.mShard = false;\n            entry.mGuild = CampaignGuild();\n        }\n"
      "        else\n            entry.mUnlockQualities.clear();" in loader,
      "bonus levels must never carry a shard and story levels never unlock items")

# CS2: every level starts fresh; nothing is carried over
check("KeptMinion" not in campaign and "mKept" not in header and "mKept" not in campaign,
      "the kept minion must be gone from the campaign")
server = read("source/network/ODServer.cpp")
check("spawnKeptMinion" not in server, "no creature may come along to the next level")

# CS3: shards and the champion wing
shard = body(campaign, "bool Campaign::findShard(")
check("!mLevels[mPlayedLevel].mShard || mShardFound[mPlayedLevel]" in shard and "saveProgress();" in shard,
      "a shard counts once in its own level and is saved")
champion = body(campaign, "bool Campaign::isChampionAvailableNoLock(")
check("getHeartstonePiecesNoLock() != total" in champion and "return mLevels[index].mChampion;" in champion,
      "Summon champion needs all shards and a level with Champion=1")
script_header = read("source/gamemap/LevelScript.h")
check("Action  shard " in script_header and "Heartstone shard brought home" in script_header,
      "the shard action and its recipe must be documented in LevelScript.h")

# CS4, CS5: discovery in the third story level of the wing (wing 1 plan A2, J6); bonus levels have no raid
discover = body(campaign, "bool Campaign::discoverBonusLevel(")
check("findStoryLevelOfWingNoLock(wing, STONE_LEVEL_ORDER) != mPlayedLevel" in discover,
      "a bonus level is found only in the third story level of its wing")
check("bool isPlayedLevelBonus() const;" in header and "Bonus levels have no raid." in header,
      "the raid hook for bonus levels must exist")

# CS6: only the first completion of a bonus level unlocks, from the catalogue, never twice at one quality
won = body(campaign, "bool Campaign::completePlayedLevel(")
check("bool firstBonusCompletion = played.mBonus && !mCompleted[mPlayedLevel];" in won,
      "only the first completion of a bonus level unlocks")
check("!isItemUnlockedNoLock(quality, itemId)" in won, "an item line is unlocked once per quality")
check("for(const std::string& quality : played.mUnlockQualities)" in won, "the bonus level's Unlock qualities count")
game_map = read("source/gamemap/GameMap.cpp")
victory = body(game_map, "void GameMap::addWinningSeat(")
check("onLevelWon(campaignUnlockCandidates(*this), &drawCampaignUnlock)" in victory,
      "the victory draws the unlocked items from the item catalogue")
candidates = body(game_map, "std::map<std::string, std::vector<std::string> > campaignUnlockCandidates(")
check("getItemDefinitions()" in candidates and "Quality::common, Quality::rare, Quality::epic" in candidates,
      "candidates are the Common, Rare and Epic lines of config/items.cfg")

# CS7: the merchant of every later level sells each unlocked item once; the queue starts fresh with every map
queue = server.index("unlockedItems = Campaign::getSingleton().getUnlockedItems();")
check("if(mServerMode != ServerMode::ModeGameLoaded)" in server[queue - 120:queue],
      "unlocked items are queued only when a level starts fresh")
check("gameMap->addCampaignMerchantGood(seat->getId(), quality, unlocked.mItemId);" in server,
      "each unlocked item is queued for the human keeper's merchant")
stock = body(game_map, "void GameMap::stockCampaignMerchantGoods(")
check("room.addGoods(item, table)" in stock and "it = mCampaignMerchantGoods.erase(it);" in stock,
      "a sold-in item leaves the queue, so it is offered once per map")
check(stock.index("room.addGoods(item, table)") < stock.rindex("it = mCampaignMerchantGoods.erase(it);"),
      "the item leaves the queue only after it was put on a table")
# An Epic may exist several times in a map (plan DROP-ITEMS-ROSTER 11.3f): an unlocked Epic waits for no other one
check("isEpicRegistered" not in stock, "an unlocked Epic is sold although another one of its line exists")
check("mCampaignMerchantGoods.clear();" in body(game_map, "void GameMap::clearItemDefinitions("),
      "a new map starts with an empty merchant queue")
check("getGameMap()->stockCampaignMerchantGoods(*this);" in body(read("source/rooms/RoomMerchant.cpp"),
      "void RoomMerchant::doUpkeep("), "the merchant takes the waiting items on its upkeep")

# CS8: progress and saves keep shards, discoveries and unlocked items; old progress files load
export = body(campaign, "void Campaign::exportProgress(")
for token in ('"Version "', '"Completed"', '"Discovered"', '"Shards"', '"Unlocked "', '"Difficulty "', '"Finished"'):
    check(token in export, "the progress must write " + token)
progress = body(campaign, "bool Campaign::importProgress(")
check('keyword == "Unlocked"' in progress and '(keyword != "Shards")' in progress and "if(!versioned)" in progress,
      "the progress must read shards and unlocked items and keep older files readable")
handler = read("source/gamemap/MapHandler.cpp")
check("gameMap.exportCampaignMerchantInfo(levelFile);" in handler and
      "gameMap.importCampaignMerchantInfoLine(nextParam)" in handler,
      "a saved game keeps the unlocked items that still wait for the merchant")

# TX1-TX4: titles, briefings, debriefings and the scripted messages of the 24 levels
raids = {raid[0]: raid for raid in RAIDS}
check(len(raids) == STORY_LEVELS, "every story level needs its fixed raid")
for entry in entries:
    file = entry.get("File", "")
    texts = [entry.get(key, "") for key in ("Title", "Briefing", "Debriefing")]
    check(all(texts), file + " needs a title, a briefing and a debriefing")
    title, briefing, debriefing = texts
    for name in OLD_TITLE_NAMES:
        check(name.lower() not in title.lower(), file + " must not be titled after the old province or trial " + name)
    for text in texts:
        check(WORKER_WORD.search(text) is None, file + " calls the Ziv a worker: " + text[:60])
        check(entry.get("Wing") not in BAND_WINGS or RAID_WORD.search(text) is None,
              file + " names a raid, but wings 1 and 2 bring bands: " + text[:60])
        found = REMOVED_WORDS.search(text)
        check(found is None, file + " still names " + (found.group(0) if found else "") + ": " + text[:60])
    if entry.get("Bonus") == "1":
        check("Warden" not in entry, file + " is a bonus level without a raid and needs no Warden key")
        if entry.get("Wing") in BAND_WINGS:
            check(BAND_BONUS_TEXT in briefing, file + " must tell that no band comes")
        else:
            check(NO_RAID_TEXT in briefing, file + " must tell that no raid comes")
        check(BONUS_UNLOCK_TEXT in briefing and BONUS_UNLOCK_TEXT in debriefing,
              file + " must name the unlock of " + BONUS_UNLOCK_TEXT)
        check("Heartstone" not in briefing + debriefing, file + " carries no Heartstone shard")
        continue
    raid = raids.get(file)
    if raid is None:
        continue
    _, warden, leaders, guild, origin, size = raid
    check(entry.get("Warden") == warden, file + " must name its raid leader in the Warden key: " + warden)
    for part in leaders + (guild, origin, "Moreya gate"):
        check(part in briefing, file + " briefing must name " + part)
    check(size in briefing.lower(), file + " briefing must name the raid size " + size)
for file, *_ in EXPECTED:
    lines = campaign_packages.read_level(ROOT, file).replace("\r", "").split("\n")
    for number, line in enumerate(lines, 1):
        if not line.startswith(("Action\tmessage\t", "Action\thint\t", "Action\ttutorialhint\t",
                                "Action\ttutorialstep\t")):
            continue
        check(WORKER_WORD.search(line) is None, "%s:%d calls the Ziv a worker" % (file, number))
        found = REMOVED_WORDS.search(line)
        check(found is None, "%s:%d still names %s" % (file, number, found.group(0) if found else ""))
        if file in raids:
            check("dawn" not in line.lower(), "%s:%d still names the dawn of the old waves" % (file, number))

if failures:
    print("\n".join(failures))
    sys.exit(1)
print("campaign wing structure: %d levels (%d story, %d bonus, %d tutorial), %d shards: PASS" % (
    len(entries), STORY_LEVELS, BONUS_LEVELS, TUTORIALS, SHARDS))
