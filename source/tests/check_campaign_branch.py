"""Static checks that the campaign has no branches any more (formerly T09A/T09B and T18A/T18B).

The campaign is one straight sequence of story levels in 6 wings: every story level
needs all story levels before it, no level is an optional sister of another, and the
former branch maps Mirewatch and Dunmarrow are no longer listed. Run from any directory.
It does not start a game. The levels come from the wing packages (scripts/campaign_packages.py); the kept
maps of the former branches belong to the content packages and are checked when they are present. The map of
Moreya (gui/campaign/campaign-world.json) is a file of the content packages (scripts/content_packages.py); without
content its part is named as not checked.
"""
from pathlib import Path
import json
import re
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "scripts"))
import campaign_packages  # noqa: E402
import content_packages  # noqa: E402
campaign_cpp = (root / "source/game/Campaign.cpp").read_text(encoding="utf-8")
campaign_h = (root / "source/game/Campaign.h").read_text(encoding="utf-8")
mode = (root / "source/modes/MenuModeCampaign.cpp").read_text(encoding="utf-8")
# The Package.cfg texts of all wing packages in campaign order
definition = campaign_packages.definition_text(root)
# The map of Moreya from the public tree or a content package, None without content
world_file = content_packages.data_file(root, "gui/campaign/campaign-world.json")
world = json.loads(world_file.read_text(encoding="utf-8")) if world_file else None
failures = []


def check(condition, message):
    """Collects a failure message when the condition does not hold."""
    if not condition:
        failures.append(message)


entries = []
for block in definition.split("[Level]")[1:]:
    fields = dict(re.findall(r"^(\w+)=(.*)$", block, re.M))
    entries.append(fields)
files = [f.get("File", "") for f in entries]

# No level names a branch sister or a province any more
check(not any("Branch" in f for f in entries), "no level may have a Branch setting")
check(not any("Province" in f for f in entries), "no level may have a Province setting")
check(not re.search(r"^Branch=", definition, re.M), "a Package.cfg must not have Branch settings")
has_content = campaign_packages.has_content(root)
# The maps of each former branch pair: the dropped one is never listed again; the kept one was an old story level of
# wings 2 to 6, which are designed new and have no package yet, so it is listed only while such a package exists
for kept, dropped in (("campaign/Saltmere.level", "campaign/Dunmarrow.level"),
                      ("campaign/Goldspire.level", "campaign/Mirewatch.level")):
    check(dropped not in files, dropped + " must be dropped from the campaign")
    if kept in files:
        check("Bonus" not in entries[files.index(kept)], kept + " must not be a bonus level")

# The loader no longer reads Branch and the progression has no sister rule
check('key == "Branch"' not in campaign_cpp, "the reader must not know Branch any more")
check("findBranchSisterNoLock" not in campaign_cpp and "findBranchSisterNoLock" not in campaign_h,
      "the branch sister lookup must be gone")
check("mBranch" not in campaign_cpp and "mBranch" not in campaign_h, "levels must not carry a branch sister")
unlocked = campaign_cpp[campaign_cpp.index("bool Campaign::isUnlockedNoLock"):campaign_cpp.index("bool Campaign::isUnlocked(")]
check("if(mCompleted[i] || mLevels[i].mBonus)" in unlocked and "ownSister" not in unlocked,
      "every story level before a story level must be completed")
current = campaign_cpp[campaign_cpp.index("size_t Campaign::getCurrentLevelNoLock"):campaign_cpp.index("size_t Campaign::getCurrentLevel()")]
check("if(!mCompleted[i] && !mLevels[i].mBonus)" in current and "sister" not in current,
      "the current level must be the first story level not completed")

# The map of Moreya has replaced the old world map: one straight line of 18 level caves in 6 wings, the story levels
# of the definition in their order (a wing without package keeps its caves locked), and its progress counts each
# defeated story level
if world is not None:
    story = [level for wing in world["wings"] for level in wing["levels"]]
    check("provinces" not in world, "the world map must not list provinces any more")
    check(len(story) == 18, "the map of Moreya must list 18 level caves")
    # The caves of a wing show the story levels of its package in their order: every package has 3 of them
    for wing in world["wings"]:
        number = str(wing["wing"])
        # The tutorial of wing 1 (Tutorial=1) is no story level and has no cave
        package_story = [entry for entry in entries if entry.get("Wing") == number and "Bonus" not in entry
                         and entry.get("Tutorial") != "1"]
        check(len(package_story) in (0, len(wing["levels"])),
              "the package of wing %s must have one story level per cave, without a branch" % number)
else:
    check(not content_packages.has_content(root), "gui/campaign/campaign-world.json is missing although the content is present")
    content_packages.unchecked("campaign branch", ["gui/campaign/campaign-world.json"])
check("mCaveStates[i] == CampaignCaveState::defeated" in mode and "++levelsDefeated;" in mode,
      "progress must count each defeated story level")
check("++levelTotal;" in mode and "levelsDefeated * PERCENT_FULL / levelTotal" in mode,
      "progress total must be the number of level caves")

if failures:
    print("\n".join(failures))
    sys.exit(1)
print("campaign branch checks passed")
