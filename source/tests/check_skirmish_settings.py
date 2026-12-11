"""Static checks of the skirmish Game settings (layout, seat page code and the packet layout).

Run from any directory. It does not start a game.

gui/MenuConfigureSeats.layout and config/rooms.cfg are read with their own rows of the content packages (core-gui,
core-config; scripts/content_packages.py); without the content the layout and the reward weights are named as not
checked and the code is checked.
"""
from pathlib import Path
import re
import sys
from pathlib import Path as _LangPath
sys.path.insert(0, str(_LangPath(__file__).resolve().parent))
from language_texts import english  # noqa: E402
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "scripts"))
import content_packages  # noqa: E402

#: True when the content packages are present (the layout and the table come with their own rows)
WITH_CONTENT = content_packages.has_content(root)
if WITH_CONTENT:
    layout = ET.fromstring(content_packages.read_text(root, "gui/MenuConfigureSeats.layout"))
mode = (root / "source/modes/MenuModeConfigureSeats.cpp").read_text(encoding="utf-8")
server = (root / "source/network/ODServer.cpp").read_text(encoding="utf-8")
failures = []


def check(condition, message):
    """Records a failure when the condition does not hold."""
    if not condition:
        failures.append(message)


if WITH_CONTENT:
    windows = {w.get("name"): w for w in layout.iter("Window")}


    def area(name):
        """Returns the four (scale, offset) pairs of the Area property of a layout window."""
        value = windows[name].find("Property[@name='Area']").get("value")
        numbers = [float(n) for n in re.findall(r"-?\d+(?:\.\d+)?", value)]
        # {{sx,ox},{sy,oy},{sx,ox},{sy,oy}}
        return [(numbers[i], numbers[i + 1]) for i in range(0, 8, 2)]


    # Every window the seat page code looks up exists in the layout
    for constant in re.findall(r'const std::string (?:COMBOBOX|SPINNER)_\w+ = "(\w+)";', mode):
        if constant.startswith("ComboPlayer") or constant.startswith("ComboTeam"):
            continue
        check(constant in windows, "missing in layout: " + constant)
    for name in ["GameSettingsWindow", "SettingsTabs", "General", "Creatures", "Rooms", "Spells", "Traps", "Doors",
                 "CreaturesSP", "RoomsSP", "SpellsSP", "TrapsSP", "DoorsSP", "CloseSettingsButton",
                 "GameSettingsButton", "BackButton", "LaunchGameButton"]:
        check(name in windows, "missing in layout: " + name)

    # The three buttons of the seat page do not overlap (the drop-down lists of the settings are in their own window)
    buttons = sorted((area(n)[0][1], area(n)[2][1], n) for n in ["BackButton", "GameSettingsButton", "LaunchGameButton"])
    for first, second in zip(buttons, buttons[1:]):
        check(first[1] <= second[0], first[2] + " overlaps " + second[2])
    check("ComboMaxCreatures" not in windows and "TextGoldDensity" in windows, "settings must be in the settings window")
    # The portal rule: the creature limit follows the portals, the lobby has no max creatures setting
    check("SpinMaxCreatures" not in windows and "TextMaxCreatures" not in windows, "the max creatures setting is gone")
check("Default (" not in mode, "the max creatures choices must be sorted, not a list that starts with Default")

# The order of the values in the packet is the same on the server and on the client
for text, label in ((server, "server"), (mode, "client")):
    check("MaxCreaturesSetting" not in text and "maxCreaturesSetting" not in text and "SPINNER_MAX_CREATURES" not in text,
          label + " still sends or reads the removed max creatures setting")
write_order = ["getGoldDensityPercent", "getManaRegenerationPercent", "getGameSpeedPercent",
               "getGameDurationMinutes", "getIsFOWActivated", "getHeartDestroyedReward", "getCreatureClassLimit",
               "SkirmishSkillStates"]
positions = [server.index(token, server.index("void ODServer::fireSeatConfigurationRefresh")) for token in write_order]
check(positions == sorted(positions), "ODServer::fireSeatConfigurationRefresh writes the settings in another order")
read_order = ["goldDensityPercent", "manaRegenerationPercent", "gameSpeedPercent",
              "gameDurationMinutes", "fogOfWar", "heartDestroyedReward", "nbCreatureLimits", "nbSkillStates"]
for source, start, label in [(server, "case ClientNotificationType::seatConfigurationRefresh", "server read"),
                             (mode, "void MenuModeConfigureSeats::refreshSeatConfiguration", "client read")]:
    base = source.index(start)
    reads = [source.index(">> " + token, base) for token in read_order]
    check(reads == sorted(reads), label + " reads the settings in another order")
send = mode[mode.index("void MenuModeConfigureSeats::fireSeatConfigurationToServer"):]
send_tokens = ["COMBOBOX_GOLD_DENSITY", "COMBOBOX_MANA_REGENERATION", "SPINNER_GAME_SPEED",
               "SPINNER_GAME_DURATION", "COMBOBOX_FOG_OF_WAR", "COMBOBOX_HEART_DESTROYED", "nbCreatureLimits",
               "nbSkillStates"]
sends = [send.index(token) for token in send_tokens]
check(sends == sorted(sends), "the client sends the settings in another order")

# The new availability state is appended after the existing ones, the limit and speed bounds are unchanged
header = (root / "source/gamemap/GameMap.h").read_text(encoding="utf-8")
states = re.search(r"enum class SkirmishItemState[^{]*\{([^}]*)\}", header).group(1)
names = [re.sub(r"//.*", "", n).strip() for n in states.split(",")]
names = [n for n in names if n]
check(names[:3] == ["notAvailable", "availableAtStart", "needsResearch"], "item state order changed")
check("SKIRMISH_CREATURE_LIMIT_NONE = 32" in header, "creature limit range is 0 to 32")
gamemap = (root / "source/gamemap/GameMap.cpp").read_text(encoding="utf-8")
check("SKIRMISH_SPEED_MIN = 25" in header and "SKIRMISH_SPEED_MAX = 400" in header, "game speed range is 25 to 400 percent")
check("std::max<uint32_t>(gameSpeedPercent, SKIRMISH_SPEED_MIN), SKIRMISH_SPEED_MAX" in gamemap, "game speed is not limited to its range")

# When the game time runs out every seat with a player loses (no winner), through the shared defeat path
duration = gamemap[gamemap.index("void GameMap::checkGameDuration"):]
duration = duration[:duration.index("\nvoid GameMap::")]
check('"msg.time.level"' in duration, "the time-out message is gone")
check("getPlayer()->notifyTimeUp()" in duration, "checkGameDuration does not defeat the seats")
check(duration.index('"msg.time.level"') < duration.index("notifyTimeUp"), "the message must come before the defeat")
player = (root / "source/game/Player.cpp").read_text(encoding="utf-8")
time_up = player[player.index("void Player::notifyTimeUp"):]
time_up = time_up[:time_up.index("\nvoid Player::")]
check("if(mHasLost)" in time_up and "mHasLost = true" in time_up, "notifyTimeUp must lose only once")
check("notifyDefeat(true)" in time_up, "notifyTimeUp must use the shared defeat part")
check("mConquerorSeatId" not in time_up and "addMana" not in time_up, "notifyTimeUp must not touch the conqueror mana")
check("notifyDefeat(hasTeamLost)" in player, "the heart loss must use the shared defeat part")
# The unknown heart position (-1) is the default and the client defeat sequence handles it
check("mDefeatHeartTileX(-1)" in player and "mDefeatHeartTileY(-1)" in player, "heart tile default is not -1")
check("isHeartKnown()" in (root / "source/modes/GameMode.cpp").read_text(encoding="utf-8"),
      "the defeat sequence must handle an unknown heart")

# The destroyed heart reward of the skirmish setting: captions, specials around the heart, rooms and land
check('Translation::tr("mode.menu.seats.reward_mana"), GameMap::SKIRMISH_HEART_REWARD_MANA' in mode
      and 'Translation::tr("mode.menu.seats.reward_specials"), GameMap::SKIRMISH_HEART_REWARD_SPECIALS' in mode
      and 'Translation::tr("mode.menu.seats.reward_rooms"), GameMap::SKIRMISH_HEART_REWARD_ROOMS_AND_LAND' in mode
      and english('mode.menu.seats.reward_mana') == 'Gain mana'
      and english('mode.menu.seats.reward_specials') == 'Gain mana and specials'
      and english('mode.menu.seats.reward_rooms') == 'Gain mana, rooms and land',
      "the heart reward captions changed")
# The three rewards are named; their values stay 0, 1 and 2 (they travel in the settings packet)
check("SKIRMISH_HEART_REWARD_MANA = 0;" in header and "SKIRMISH_HEART_REWARD_SPECIALS = 1;" in header
      and "SKIRMISH_HEART_REWARD_ROOMS_AND_LAND = 2;" in header, "heart reward range is 0 to 2")
temple = (root / "source/rooms/RoomDungeonTemple.cpp").read_text(encoding="utf-8")
reward_code = temple[temple.index("void placeHeartRewardSpecials"):temple.index("class DungeonHeartObject")]
check("revealMapPermanently" not in reward_code and "addSkill" not in reward_code,
      "the reward must not reveal the map or give researched rooms")
check("HEART_REWARD_SPECIAL_DISTANCE = 2" in temple, "the specials lie 2 tiles from the heart centre")
check("HEART_REWARD_NB_SPECIALS = 4;" in temple, "four special objects are expected")
offsets = re.search(r"offsetX\[HEART_REWARD_NB_SPECIALS\] = \{([^}]*)\}.*?offsetY\[HEART_REWARD_NB_SPECIALS\] = \{([^}]*)\}", reward_code, re.S)
check(offsets is not None and len(offsets.group(1).split(",")) == 4 and len(offsets.group(2).split(",")) == 4,
      "four special objects (north, east, south, west) are expected")
check("setSeat(winnerSeat)" in reward_code, "the specials belong to the winner")
check("if(reward == GameMap::SKIRMISH_HEART_REWARD_SPECIALS)" in reward_code
      and "else if(reward >= GameMap::SKIRMISH_HEART_REWARD_ROOMS_AND_LAND)" in reward_code,
      "specials only for value 1, rooms and land only for value 2")
check("candidate->getType() == RoomType::dungeonTemple" in reward_code, "the dungeon heart must stay with its owner")
check("claimForSeat(winnerSeat, tile," in reward_code, "rooms must change hands through the room's own claim")
check("getCoveringBuilding() != nullptr" in reward_code and "claimTile(winnerSeat)" in reward_code,
      "the remaining land of the loser must become the winner's")
check("loserSeat->getMana()" in reward_code and "addManaToSeat(-mana, loserSeat->getId())" in reward_code,
      "the winner takes all mana of the loser")
# The random pool holds only types the gift box code can apply
pool = re.search(r"HEART_REWARD_SPECIALS\[\] =\s*\{(.*?)\n\s*\};", temple, re.S).group(1)
# The weights come from the room config; the code default of each key must match the shipped value
rooms_cfg = content_packages.read_text(root, "config/rooms.cfg")
entries = re.findall(r'GiftBoxType::\w+, static_cast<int>\(ConfigManager::getSingleton\(\)\.getRoomConfigDoubleOrDefault\("(\w+)", ([\d.]+)\)\) \}', pool)
weights = []
if WITH_CONTENT:
    for key, default in entries:
        shipped = re.search(r"^\s*" + key + r"\s+([\d.]+)\s*$", rooms_cfg, re.M)
        check(shipped is not None and float(shipped.group(1)) == float(default), key + " default must match rooms.cfg")
        weights.append(int(float(shipped.group(1))) if shipped is not None else 0)
    check(len(weights) == 12 and sum(weights) == 100 and min(weights) >= 1, "the reward weights must add up to 100")
    check(all(w > 0 for w in weights), "every special of the reward pool needs a positive weight")
# The reward is given when the heart dies, before the heart is announced as dead
take_damage = temple[temple.index("double RoomDungeonTemple::takeHeartDamage"):]
check("giveDestroyedHeartReward(" in take_damage, "the heart reward is not given when the heart is destroyed")
check(take_damage.index("giveDestroyedHeartReward(") < take_damage.index("fireEntityDead();"),
      "the heart reward must be given before the heart is announced as dead")
check("pickHeartRewardSpecial()" in temple, "the specials are drawn by weight")
bonus = (root / "source/giftboxes/GiftBoxBonus.cpp").read_text(encoding="utf-8")
for entry in re.findall(r"GiftBoxType::(\w+)", pool):
    check("case GiftBoxType::" + entry + ":" in bonus, "no gift box effect for the special " + entry)

check(len(re.findall(r"GiftBoxType::(\w+)", pool)) == 12 and len(set(re.findall(r"GiftBoxType::(\w+)", pool))) == 12,
      "the reward pool must hold the twelve specials")
entity = (root / "source/entities/GiftBoxEntity.cpp").read_text(encoding="utf-8")
for entry in re.findall(r"GiftBoxType::(\w+)", pool):
    check("case GiftBoxType::" + entry + ":" in entity, "a level cannot load the special " + entry)
check("removeAnnoyance" in bonus and "makeUnhappy()" in bonus and "claimTile(seat)" in bonus
      and "unclaimTile()" in bonus and "stun(nbTurns)" in bonus and "setLevel(ConfigManager::getSingleton().getSpellConfigUInt32(\"SummonWorkerUpgradedLevel\"))" in bonus,
      "the new special effects must call the creature and tile functions")
mood = (root / "source/creaturemood/CreatureMoodManager.cpp").read_text(encoding="utf-8")
creature_cpp = (root / "source/entities/Creature.cpp").read_text(encoding="utf-8")
check("getSpecialMood" not in mood and "mSpecialMood" not in creature_cpp,
      "the special mood is gone: the specials change the stored mood")
check(re.search(r"void Creature::removeAnnoyance\(\)\s*\{[^}]*setStoredMood\(ConfigManager::getSingleton\(\)\.getCreatureBaseMood\(\)\)", creature_cpp) is not None
      and re.search(r"void Creature::makeUnhappy\(\)\s*\{[^}]*applyMoodEvent\(config\.getRoomConfigDouble\(\"MakeUnhappyMoodJump\"\)", creature_cpp) is not None,
      "the special mood effects must act on the stored mood")
check("mMoodPoints = getEffectiveMood();" in creature_cpp, "the stored mood must count in the mood points")

if not WITH_CONTENT:
    content_packages.unchecked("check_skirmish_settings", ["seat page layout (own rows of gui/MenuConfigureSeats.layout)",
                                                           "heart reward weights (own rows of config/rooms.cfg)"])
if failures:
    print("\n".join(failures))
    sys.exit(1)
print("skirmish settings checks passed")
