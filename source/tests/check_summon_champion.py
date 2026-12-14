"""Check the Summon champion spell and the champion creature.

The spell costs 108,000 mana and the champion then costs 2,250 mana per second after a free period of
price / drain = 48 seconds. The champion is the only creature that cannot be hurt. The spell is not
researchable, the complete campaign Heartstone unlocks it.

The spell values, the creature definition and the two layouts are own rows of the content packages core-config and
core-gui, the icon atlas lies whole in a content package (scripts/content_packages.py); without the content they are
named as not checked and the code is checked."""
from pathlib import Path
import re
import sys
import xml.etree.ElementTree as ET

repo = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(repo / "scripts"))
import content_packages  # noqa: E402

#: True when the content packages are present (the tables and layouts come with their own rows)
WITH_CONTENT = content_packages.has_content(repo)


def read(path):
    """The text of a repository file or game data file; a mixed table or interface file comes with its own rows."""
    return content_packages.read_text(repo, path)


# Spell values and the free period derived from them
if WITH_CONTENT:
    spells = read("config/spells.cfg")
    section = spells[spells.rindex("[Spells]"):spells.rindex("[/Spells]")]
    values = dict(re.findall(r"^\s+(\w+)\s+([\d.]+)\s*$", section, re.M))
    price = float(values["SummonChampionPrice"])
    drain = float(values["SummonChampionDrainPerSecond"])
    assert (price, drain) == (108000.0, 2250.0), "price and drain per second"
    assert price / drain == 48.0, "free period of 48 seconds"
    assert values["SummonChampionCooldown"] == "840"

    # The creature definition
    creatures = read("config/creatures.cfg")
    blocks = re.findall(r"^\[Creature\]\n(.*?)^\[/Creature\]", creatures, re.M | re.S)
    champions = [b for b in blocks if re.search(r"^\s+Champion\s+1\s*$", b, re.M)]
    assert len(champions) == 1, "exactly one creature definition is the champion"
    champion = champions[0]
    assert re.search(r"^\s+Name\s+ShadowLord\s*$", champion, re.M), "the spell looks the class up by this name"
    for key in ("WakefulnessLost/Turn", "HungerGrowth/Turn", "FeeBase"):
        assert re.search(rf"^\s+{re.escape(key)}\s+0\s*$", champion, re.M), f"the champion has no {key}"
    assert "Melee" in champion and "AttackEnemy" in champion
    assert "FleeWhenWeak" not in champion and "LeaveDungeonWhenFurious" not in champion, "the champion never runs away"
faction = read("config/factions.cfg")
assert "ShadowLord" not in faction, "no portal attracts the champion"

# The definition carries the flag through every path
definition = read("source/entities/CreatureDefinition.cpp")
for text in ("mChampion(def.mChampion)", "os << c->mChampion;", "is >> c->mChampion;",
             'nextParam == "Champion"', '"    Champion\\t"'):
    assert text in definition, text

# The champion rules
creature = read("source/entities/Creature.cpp")
damage = creature[creature.index("double Creature::takeDamage("):]
damage = damage[:damage.index("physicalDamage = std::max")]
assert "isChampion()" in damage and "return 0.0;" in damage, "no damage"
assert "handleChampionUpkeep()" in creature and "handleChampionIdle()" in creature
assert "SummonChampionPrice" in creature and "SummonChampionDrainPerSecond" in creature
assert "price / drainPerSecond" in creature, "free period is price divided by drain"
slap = creature[creature.index("void Creature::slap()"):]
assert "isChampion()" in slap[:slap.index("CreatureEffectSlap")], "a slap sends the champion away"
pickup = creature[creature.index("A creature controlled by a player cannot be picked up"):]
assert "isChampion()" in pickup[:200], "no pickup"
for spell in ("SpellPossess", "SpellDefector", "SpellHexenHen"):
    assert "isChampion()" in read(f"source/spells/{spell}.cpp"), f"{spell} skips the champion"

# The spell, the reward skill and the unlock
cast = read("source/spells/SpellSummonChampion.cpp")
assert "hasChampion(gameMap, player->getSeat())" in cast, "one champion per seat"
assert "takeMana(price)" in cast
assert "summonChampion" in read("source/spells/SpellType.h")
skill_type = read("source/game/SkillType.cpp")
assert "isRewardSkill" in skill_type and "spellSummonChampion" in skill_type
manager = read("source/game/SkillManager.cpp")
assert manager.count("isRewardSkill") >= 2, "random and all-done research skip the reward skill"
assert "isRewardSkill" in read("source/game/Seat.cpp"), "the server refuses to queue it"
server = read("source/network/ODServer.cpp")
assert "isLevelChampionAvailable()" in server and "SkillType::spellSummonChampion" in server, "the saved or current Heartstone unlocks it"
assert "SkillType::spellSummonChampion, championAvailable, championAvailable" in server, "loading applies both available and unavailable champion states"
campaign_state = read("source/game/Campaign.cpp")
assert "return mSavedChampionAvailable;" in campaign_state and "return isChampionAvailableNoLock(mPlayedLevel);" in campaign_state
assert "return mLevels[index].mChampion;" in campaign_state, "only in the levels with Champion=1"
# The Package.cfg texts of the wing packages; Summon champion comes with the third shard in wing 3 level 3 and is offered
# from there on (wing 3 plan C6): wing 3 level 3 and the wing 3 bonus level; wings 4 to 6 are designed new and have no
# package yet (counted once on feature/wing3-levels; without content no level offers it)
sys.path.insert(0, str(repo / "scripts"))
import campaign_packages  # noqa: E402
definition = campaign_packages.definition_text(repo)
champion_levels = [re.search(r"^File=(\S+)$", block, re.M).group(1)
                   for block in definition.replace("\r", "").split("\n[Level]\n")[1:] if "\nChampion=1\n" in block]
assert champion_levels == (["campaign/CryptOfTears.level", "campaign/SealedCrypt.level"] if WITH_CONTENT else []), \
    "Summon champion from wing 3 level 3 on, found %s" % champion_levels

# The buttons exist in both windows, the tree node stays hidden
if WITH_CONTENT:
    spells_tab = ET.ElementTree(ET.fromstring(content_packages.read_text(repo, "gui/WindowTabSpells.layout"))).find('.//Window[@name="SummonChampionButton"]')
    assert spells_tab is not None
    tree = ET.ElementTree(ET.fromstring(content_packages.read_text(repo, "gui/WindowSkillTree.layout"))).find('.//Window[@name="SummonChampionButton"]')
    assert tree.find('Property[@name="Visible"]').get("value") == "False", "no tree node for a reward"
    spells_page = ET.ElementTree(ET.fromstring(content_packages.read_text(repo, "gui/WindowSkillTree.layout"))).find('.//Window[@name="Spells"]')
    assert spells_page.find('.//Window[@name="SummonChampionButton"]') is not None, "the hidden node stands in the Spells page"
assert 'new SkillDefSpell(TREE_PREFIX_SPELLS, "SummonChampionButton"' in manager, "its path prefix is the Spells tab"
# The icon atlas lies in a content package (found through scripts/content_packages.py)
if content_packages.data_file(repo, "gui/ODIcons.imageset") is None:
    content_packages.unchecked("check_summon_champion", ["gui/ODIcons.imageset"])
else:
    assert 'name="SummonChampionButton"' in content_packages.read_text(repo, "gui/ODIcons.imageset")
assert '"SummonChampionButton"' in read("source/render/Gui.cpp")
if not WITH_CONTENT:
    content_packages.unchecked("check_summon_champion", ["spell values, champion definition and buttons (own rows "
                                                         "of config/spells.cfg, config/creatures.cfg and the gui files)"])
print("summon champion checks passed")
