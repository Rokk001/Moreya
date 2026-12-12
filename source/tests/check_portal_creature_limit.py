"""The portal rule of the creature limit, in the whole game (campaign, skirmish, multiplayer).

Without a portal a keeper holds no creature (workers not counted); every own portal gives places by the level of the
research Portal (level 1 6, level 2 7, level 3 8, for all own portals, conquered ones included); level 1 is not
researched but comes with the first claimed portal, levels 2 and 3 are researched in the Rooms tab (row 1, no parent,
200 and 400 points); only creatures that came through a portal of their keeper take a portal place; the absolute
limit (40) counts every fighter; a lost portal takes its places away and the portals bring no new creatures while the
places are full; the room manager lists the portals with their places used and free and the sum; the skirmish and
multiplayer lobby has no "max creatures" setting any more.

The rules that need no game map are the Boost cases of test_CampaignLevelRules.cpp; check_wing1_campaign_code.py
compiles and runs them. This check makes sure that those cases exist and that the game code, the config values and
the interface files are connected to them:

  config        MaxCreaturesPerSeatAbsolute 40, CreaturesPerPortal 6 (places at research level 1), no
                MaxCreaturesPerSeatDefault; the defaults of ConfigManager are the same; the research Portal costs
                100 points at level 1 (never paid), so levels 2 and 3 cost 200 and 400 with the cost factors of
                global.cfg; it is no free level one entry
  research      SkillType roomPortal (appended, saved name roomPortal, key research.roomportal.name), registered in
                the Rooms tab, row 1, without parent and without build button; level 1 refused by research, not
                counted in the tab gates; its tooltip has research.roomportal.description and the places per portal
  level 1       GameMap::grantPortalResearchLevelOne gives level 1 every upkeep once the seat holds a portal and at
                once when it conquers one
  no portal     GameMap::getMaxNumberCreatures is CampaignLevelRules::portalCreatureLimit over the own portals
  places        RoomPortal::getNbCreatureMaxIncrease is CampaignLevelRules::portalPlaces of the research level
  side change   a portal marks its creature with its seat, the count takes only creatures that take a portal place
                (Creature::takesPortalPlace), the mark is saved in the [Portal] block
  absolute      the portal stops with CampaignLevelRules::portalMaySpawn at the portal limit and the absolute limit
  lost portal   the places are those of the portals the seat holds now (getRoomsByTypeAndSeat)
  lobby         no SpinMaxCreatures/TextMaxCreatures in the code, the packets and the joined layout
  room manager  the portals are the ninth type of the room manager; the page PortalPage with Title, Lines and Sum
                (RoomManagerPortalPage.layout, imported by WindowRoomManager.layout); the seat update carries the portal creatures and the places of every portal

The fixed expected values were counted once for this branch (feature/portal-creature-limit): absolute limit 40,
places 6 at level 1, research points 100/200/400, 9 room manager types, 6 Boost cases of the portal rule.

Calls (from the repository root):
  python source/tests/check_portal_creature_limit.py      plain file checks, no compiler, no game

config/global.cfg and config/skills.cfg are read with their own rows of the content package core-config and the
layouts with those of core-gui; without the content their values are named as not checked and the code is checked.
"""
from pathlib import Path
import json
import re
import sys
import time

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'scripts'))
import content_packages  # noqa: E402

#: True when the content packages are present (the tables and layouts come with their own rows)
WITH_CONTENT = content_packages.has_content(root)
#: The absolute limit of fighters of a seat (old: 30)
ABSOLUTE_LIMIT = 40
#: The places of a portal at level 1 of the research Portal
PLACES_LEVEL_ONE = 6
#: Research points of the research Portal at level 1 (never paid), level 2 and level 3
PORTAL_POINTS = (100, 200, 400)
#: The room types of the room manager, the portals included
ROOM_MANAGER_TYPES = 9
#: The Boost cases of the portal rule in test_CampaignLevelRules.cpp
PORTAL_CASES = ('no_creature_without_a_portal', 'portal_places_by_research_level',
                'portal_research_level_one_comes_with_the_portal', 'creature_that_changed_sides_takes_no_portal_place',
                'absolute_limit_counts_every_fighter', 'lost_portal_sends_no_new_creatures')

failures = []
started = time.monotonic()


def check(condition, message):
    """Records a failed condition with its message."""
    if not condition:
        failures.append(message)


def source(relative):
    """The text of a file of the public tree."""
    return (root / relative).read_text(encoding='utf-8')


def function(text, signature):
    """The body of the function that starts with the signature, braces included."""
    start = text.index(signature)
    brace = text.index('{', start)
    depth = 0
    for index in range(brace, len(text)):
        if text[index] == '{':
            depth += 1
        elif text[index] == '}':
            depth -= 1
            if depth == 0:
                return text[start:index + 1]
    raise AssertionError('unterminated ' + signature)


def key_value(text, key):
    """The value of the first line '<key> <value>' of a config table (comments skipped), None when it is missing."""
    for line in text.splitlines():
        words = line.split()
        if len(words) >= 2 and words[0] == key:
            return words[1]
    return None


# Boost cases of the rules without game map
tests = source('source/tests/test_CampaignLevelRules.cpp')
for case in PORTAL_CASES:
    check('BOOST_AUTO_TEST_CASE(%s)' % case in tests, 'Boost case %s is missing' % case)
rules = source('source/game/CampaignLevelRules.cpp')
check('return placesLevelOne + (level - 1);' in function(rules, 'uint32_t portalPlaces('),
      'places: one more place per research level')
check('if(portalPlaces.empty())\n        return 0;' in function(rules, 'uint32_t portalCreatureLimit('),
      'no portal: a seat without a portal holds no portal creature')
check('return (portalCreatures < portalLimit) && (fighters < absoluteLimit);' in function(rules, 'bool portalMaySpawn('),
      'absolute: the portal stops at the portal limit and at the absolute limit')
check('return (level >= 2) && isResearchLevelAllowed(level, levelCap);' in function(rules, 'bool isPortalResearchLevel('),
      'level 1: only levels 2 and 3 of the research Portal are researched')
check('baseCreatureLimit' not in rules + source('source/game/CampaignLevelRules.h'),
      'the creature limit of a level is gone')

# Config: absolute limit, places, no default without a portal
config_header = source('source/utils/ConfigManager.h') + source('source/utils/ConfigManager.cpp')
check('mMaxCreaturesPerSeatAbsolute(%d)' % ABSOLUTE_LIMIT in config_header, 'absolute: default %d' % ABSOLUTE_LIMIT)
check('mCreaturesPerPortal(%d)' % PLACES_LEVEL_ONE in config_header, 'places: default %d' % PLACES_LEVEL_ONE)
for path in sorted((root / 'source').rglob('*.[ch]*')):
    text = path.read_text(encoding='utf-8', errors='replace')
    check('MaxCreaturesPerSeatDefault' not in text or path.name == 'SkillManager.cpp',
          '%s still uses the removed default limit without a portal' % path.relative_to(root))
    check('getMaxCreaturesPerSeatDefault' not in text, '%s still reads the removed default limit' % path.relative_to(root))
public_global = source('config/global.cfg')
check(key_value(public_global, 'MaxCreaturesPerSeatDefault') is None, 'global.cfg still has MaxCreaturesPerSeatDefault')
check(key_value(public_global, 'MaxCreaturesPerSeatAbsolute') == str(ABSOLUTE_LIMIT),
      'global.cfg: MaxCreaturesPerSeatAbsolute is not %d' % ABSOLUTE_LIMIT)
if WITH_CONTENT:
    joined_global = content_packages.read_text(root, 'config/global.cfg')
    check(key_value(joined_global, 'CreaturesPerPortal') == str(PLACES_LEVEL_ONE),
          'global.cfg: CreaturesPerPortal is not %d' % PLACES_LEVEL_ONE)
    skills = content_packages.read_text(root, 'config/skills.cfg')
    points = key_value(skills, 'roomPortal')
    check(points == str(PORTAL_POINTS[0]), 'skills.cfg: roomPortal is not %d' % PORTAL_POINTS[0])
    factor2 = float(key_value(joined_global, 'ResearchCostFactorLevel2') or 0)
    factor3 = float(key_value(joined_global, 'ResearchCostFactorLevel3') or 0)
    if points is not None:
        check(int(int(points) * factor2) == PORTAL_POINTS[1] and int(int(points) * factor3) == PORTAL_POINTS[2],
              'research Portal: levels 2 and 3 do not cost %d and %d' % PORTAL_POINTS[1:])
    free = re.search(r'^\[FreeLevelOne\]\s*$(.*?)^\[/FreeLevelOne\]', skills, re.M | re.S)
    check(free is not None and 'roomPortal' not in free.group(1), 'the research Portal is no free level one entry')
else:
    print('not checked: CreaturesPerPortal, the research points of roomPortal (no content packages)')

# The research Portal
skill_type = source('source/game/SkillType.h')
check(re.search(r'spellRevealEnemy,\s*\n(\s*//[^\n]*\n)*\s*roomPortal,\s*\n\s*// This should be the last\s*\n\s*countSkill',
                skill_type) is not None, 'SkillType roomPortal is not appended last (saved ids stay)')
skill_names = source('source/game/SkillType.cpp')
check('return "roomPortal";' in skill_names, 'the saved name of the research Portal is not roomPortal')
check('Translation::tr("research.roomportal.name")' in skill_names, 'the name key research.roomportal.name is missing')
manager = source('source/game/SkillManager.cpp')
constructor = function(manager, 'SkillManager::SkillManager() :')
check('skill = createSkill(mSkills, SkillType::roomPortal, NO_PARENTS);\n'
      '    def = new SkillDefPlain(TREE_PREFIX_ROOMS, "PortalButton", skill, 1);' in constructor,
      'the research Portal is not in the Rooms tab, row 1, without parent and without build button')
check('Translation::tr("research.roomportal.description")' in manager, 'the description key research.roomportal.description is missing')
description = function(manager, 'std::string SkillManager::getResearchDescription(')
check('CampaignLevelRules::portalPlaces(level, config.getCreaturesPerPortal())' in description,
      'the tooltip of the research Portal does not show the places per portal')
seat = source('source/game/Seat.cpp')
gate = function(seat, 'const char* Seat::getResearchGateFailure(')
check('(type == SkillType::roomPortal) && !CampaignLevelRules::isPortalResearchLevel(level, mGameMap->getResearchLevelCap())'
      in gate, 'level 1 of the research Portal can be researched')
check('(tabSkill == SkillType::roomPortal)' in gate, 'the research Portal counts in the tab gates of the other entries')

# Level 1 with the first claimed portal
game_map = source('source/gamemap/GameMap.cpp')
grant = function(game_map, 'void GameMap::grantPortalResearchLevelOne(')
check('seat->addSkill(SkillType::roomPortal, false);' in grant and 'RoomType::portal' in grant,
      'level 1: the seat does not get the research Portal with its first portal')
upkeep = function(game_map, 'unsigned long int GameMap::doMiscUpkeep(')
check('grantPortalResearchLevelOne(seat);' in upkeep and 'seat->mPortalPlaces = getPortalPlaces(seat);' in upkeep,
      'level 1 and the places are not updated every upkeep')
portal = source('source/rooms/RoomPortal.cpp')
check('getGameMap()->grantPortalResearchLevelOne(seat);' in function(portal, 'void RoomPortal::changeOwner('),
      'level 1: a conquered first portal does not give the research Portal at once')

# No creature without a portal, places by research level, lost portal
limit = function(game_map, 'uint32_t GameMap::getMaxNumberCreatures(')
check('CampaignLevelRules::portalCreatureLimit(getPortalPlaces(seat), dominionBonus,' in limit
      and 'getMaxCreaturesPerSeatAbsolute()' in limit, 'no portal: the limit does not follow the own portals')
check('SkillType::keeperDominion, 0.0, ResearchEffect::CreatureLimit' in limit, 'Dominion does not add its places on top')
check('getRoomsByTypeAndSeat(RoomType::portal, seat)' in function(game_map, 'std::vector<uint32_t> GameMap::getPortalPlaces('),
      'lost portal: the places are not those of the portals the seat holds')
check('CampaignLevelRules::portalPlaces(level, ConfigManager::getSingleton().getCreaturesPerPortal())' in
      function(portal, 'uint32_t RoomPortal::getNbCreatureMaxIncrease('), 'places: the portal does not follow the research')
check('mNbCreatureMaxIncrease' not in portal + source('source/rooms/RoomPortal.h'), 'the portal still keeps its own places')

# Creatures that changed sides take no portal place; the absolute limit counts all fighters
check('newCreature->setPortalSeatId(getSeat()->getId());' in function(portal, 'void RoomPortal::spawnCreature('),
      'side change: a portal does not mark its creature')
check('if(creature->takesPortalPlace())\n                ++(tempSeat->mNumCreaturesPortal);' in upkeep,
      'side change: the portal places count creatures that no own portal brought')
creature = source('source/entities/Creature.cpp')
check('CampaignLevelRules::takesPortalPlace(mPortalSeatId, getSeat()->getId())' in
      function(creature, 'bool Creature::takesPortalPlace('), 'side change: the portal seat of a creature is not compared')
check('"\\t[Portal] " << mPortalSeatId << " [/Portal]"' in function(creature, 'void Creature::exportToStream(')
      and 'appearanceToken == "[Portal]"' in function(creature, 'bool Creature::importFromStream('),
      'side change: the portal mark is not saved and loaded')
check('mPortalSeatId' not in function(creature, 'void Creature::changeSeat('),
      'side change: changing sides must not give a portal place')
spawn = function(portal, 'void RoomPortal::doUpkeep(')
check('CampaignLevelRules::portalMaySpawn(portalCreatures, portalLimit, numCreatures,\n'
      '        ConfigManager::getSingleton().getMaxCreaturesPerSeatAbsolute()))' in spawn,
      'absolute: the portal does not stop at the portal limit and the absolute limit')

# The level line CreatureLimit is read and ignored
map_handler = source('source/gamemap/MapHandler.cpp')
check('setLevelCreatureLimit' not in map_handler and 'getLevelCreatureLimit' not in map_handler,
      'the creature limit of a level is still read or written')

# The lobby without the max creatures setting
for relative in ('source/modes/MenuModeConfigureSeats.cpp', 'source/network/ODServer.cpp',
                 'source/tests/mocks/ODClientTest.cpp', 'source/gamemap/GameMap.h', 'source/gamemap/GameMap.cpp'):
    text = source(relative)
    check('SpinMaxCreatures' not in text and 'MaxCreaturesSetting' not in text and 'maxCreaturesSetting' not in text,
          'lobby: %s still has the max creatures setting' % relative)
if WITH_CONTENT:
    lobby = content_packages.read_text(root, 'gui/MenuConfigureSeats.layout')
    check('SpinMaxCreatures' not in lobby and 'TextMaxCreatures' not in lobby,
          'lobby: the layout still shows the max creatures setting')
    check('name="SpinGameSpeed"' in lobby and 'name="SpinGameDuration"' in lobby, 'lobby: the other spinners are gone')
else:
    print('not checked: the lobby layout (no content packages)')

# The room manager overview
navigation = source('source/rooms/RoomManagerNavigation.h')
check('std::array<RoomType, %d> types' % ROOM_MANAGER_TYPES in navigation and 'RoomType::workshop, RoomType::portal}}' in navigation,
      'room manager: the portals are not the last type of the room manager')
status = source('source/rooms/RoomManagerStatus.h')
check('RoomManagerEntry(RoomType::portal, RoomManagerDot::none)' in status, 'room manager: the portal entry is missing')
page = source('source/modes/GameModeRoomManager.cpp')
check('"WorkshopPage", "PortalPage"}' in page and 'TileVisual::workshopRoom, TileVisual::portalRoom}' in page,
      'room manager: the portal page is not listed')
portal_page = function(page, 'void GameMode::refreshPortalPage(')
for piece in ('CampaignLevelRules::portalPlacesUsed(places, portalCreatures)', 'CampaignLevelRules::portalFreePlaces(',
              '"mode.game.room_manager.portal.line"', '"mode.game.room_manager.portal.sum"',
              '"mode.game.room_manager.portal.title"', 'page->getChild("Lines")', 'page->getChild("Sum")'):
    check(piece in portal_page, 'room manager: the portal page lacks ' + piece)
seat_data = source('source/game/SeatData.cpp')
check('os << static_cast<int32_t>(mNumCreaturesPortal) << static_cast<uint32_t>(mPortalPlaces.size());' in
      function(seat_data, 'void SeatData::exportToPacketForUpdate(') and
      'mPortalPlaces = portalPlaces;' in function(seat_data, 'bool SeatData::importFromPacketForUpdate('),
      'room manager: the seat update does not carry the portal overview')
if WITH_CONTENT:
    layout = content_packages.read_text(root, 'gui/WindowRoomManager.layout')
    rows = re.findall(r'<Window type="DefaultWindow" name="Row(\d+)">', layout)
    check(rows == [str(index) for index in range(ROOM_MANAGER_TYPES)],
          'room manager: the layout has %d rows, expected %d' % (len(rows), ROOM_MANAGER_TYPES))
    check('filename="RoomManagerPortalPage.layout" name="PortalPageImport"' in layout,
          'room manager: the portal page is not part of the room manager window')
    portal_layout = content_packages.read_text(root, 'gui/RoomManagerPortalPage.layout')
    check('<Window type="DefaultWindow" name="PortalPage">' in portal_layout and
          all('name="%s"' % child in portal_layout for child in ('Title', 'Lines', 'Sum')),
          'room manager: the portal page with Title, Lines and Sum is missing in the layout')
    tree = content_packages.read_text(root, 'gui/WindowSkillTree.layout')
    check('name="PortalButton"' in tree and 'name="PortalButtonProgressBar"' in tree,
          'research: the tree has no button of the research Portal')
else:
    print('not checked: the room manager and research tree layouts (no content packages)')

print('ODP_TEST_PHASE ' + json.dumps({'name': 'checks', 'seconds': round(time.monotonic() - started, 3)}))
for failure in failures:
    print('FAIL ' + failure)
if failures:
    sys.exit(1)
print('portal creature limit ok')
