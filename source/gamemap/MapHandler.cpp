/*
 *  Copyright (C) 2011-2016  OpenDungeons Team
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "gamemap/MapHandler.h"

#include "gamemap/LevelScript.h"
#include "gamemap/ScriptEntry.h"

#include "creaturemood/CreatureMoodManager.h"
#include "eventsystem/CreatureMoved.h"
#include "game/CampaignPackages.h"
#include "game/CombatGroupManager.h"
#include "game/RaidManager.h"
#include "game/CreatureRelationships.h"
#include "gamemap/GameMap.h"
#include "game/Seat.h"
#include "goals/Goal.h"
#include "goals/GoalLoading.h"
#include "entities/ChickenEntity.h"
#include "entities/GhostEntity.h"
#include "entities/GhostBoxEntity.h"
#include "entities/CraftedTrap.h"
#include "entities/DirtPileEntity.h"
#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/EntityLoading.h"
#include "entities/GameEntity.h"
#include "entities/GameEntityType.h"
#include "entities/GiftBoxEntity.h"
#include "entities/MapLight.h"
#include "entities/MissileObject.h"
#include "entities/SkillEntity.h"
#include "entities/Tile.h"
#include "entities/TileLava.h"
#include "entities/TreasuryObject.h"
#include "entities/Weapon.h"
#include "modes/GameEditorModeConsole.h"
#include "rooms/Room.h"
#include "rooms/RoomManager.h"
#include "rooms/RoomPackages.h"
#include "spells/Spell.h"
#include "traps/Trap.h"
#include "traps/TrapManager.h"
#include "utils/ContentPackages.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LevelText.h"
#include "utils/LogManager.h"
#include "utils/ResourceManager.h"
#include "utils/SafeSave.h"
#include "utils/Translation.h"
#include "gamemap/OfficialLevelChecksums.h"

#include "ODApplication.h"

#include <boost/filesystem.hpp>

#include <algorithm>
#include <cctype>
#include <iostream>
#include <sstream>
#include <vector>
#include <fstream>
#include <string>

namespace MapHandler {

//! \brief Loads the campaign from its wing packages and its progress for both save browsing and direct saved-game
//! server starts.
bool loadCampaignProgress()
{
    ResourceManager& resources = ResourceManager::getSingleton();
    Campaign& campaign = Campaign::getSingleton();
    if(!CampaignPackages::loadCampaign(campaign, resources.getGameDataPath()))
    {
        campaign.stopCampaign();
        return false;
    }
    const std::string progressPath = resources.getUserDataPath() + "campaign.progress";
    campaign.setProgressPath(progressPath);
    std::ifstream progress(progressPath.c_str());
    if(progress.is_open())
        campaign.importProgress(progress);
    else
    {
        std::istringstream empty;
        campaign.importProgress(empty);
    }
    return true;
}

namespace {
//! \brief The reason of the last failed level load, shown in the menu: a text reference (Translation::makeReference),
//! which the menu shows in the chosen language with Translation::resolve.
std::string lastLoadError;

//! \brief Remembers a load failure (a text reference) and writes its exact cause to the log.
void setLoadError(const std::string& message)
{
    lastLoadError = message;
    OD_LOG_ERR("Level load failed: " + message);
}

//! \brief Largest side of a map that a level or a saved game may declare.
const int MAX_MAP_SIDE = 4096;

//! \brief Largest seat id (and number of seats) a level or a saved game may declare. The shipped levels use at most
//! 8; 64 leaves room for any real level and keeps the per-tile seat pool small (65 bits per tile).
const int MAX_SEAT_ID = 64;

//! \brief Reads a whole number out of a text; false if the text is empty or has anything else than the number.
bool parseWholeNumber(const std::string& text, int& value)
{
    std::istringstream stream(text);
    stream >> value;
    if(stream.fail())
        return false;

    stream >> std::ws;
    return stream.eof();
}

//! \brief Checks that a tile line has what Tile::loadFromLine reads: x and y inside of the map, a known type and,
//! except for water, lava and mana wells, the fullness. On failure the reason is returned in the text (a text
//! reference).
bool isValidTileLine(const std::string& line, int mapSizeX, int mapSizeY, std::string& reason)
{
    std::vector<std::string> elems = Helper::split(line, '\t');
    int x = 0;
    int y = 0;
    int type = 0;
    if(elems.size() < 3 || !parseWholeNumber(elems[0], x) || !parseWholeNumber(elems[1], y) ||
       !parseWholeNumber(elems[2], type))
    {
        reason = Translation::makeReference("ui.load.tile.format");
        return false;
    }

    if(x < 0 || y < 0 || x >= mapSizeX || y >= mapSizeY)
    {
        reason = Translation::makeReference("ui.load.tile.outside");
        return false;
    }

    if(type < 0 || type >= static_cast<int>(TileType::countTileType))
    {
        reason = Translation::makeReference("ui.load.tile.type");
        return false;
    }

    const TileType tileType = static_cast<TileType>(type);
    const bool ignoresFullness = (tileType == TileType::water) || (tileType == TileType::lava) ||
        (tileType == TileType::manaWell);
    if(!ignoresFullness && elems.size() < 4)
    {
        reason = Translation::makeReference("ui.load.tile.fullness");
        return false;
    }

    return true;
}
} // namespace

//! \brief Tells whether a file version header can be loaded, ignoring the build number of the writing version.
bool isSupportedVersionHeader(const std::string& header)
{
    if(header == ODApplication::VERSIONSTRING)
        return true;
    const char* releases[] = {"OpenDungeons_Version:0.7.1", "OpenDungeons_Version:0.7.2", "OpenDungeons_Version:0.7.3",
                              "OpenDungeons_Version:0.7.4"};
    for(const char* release : releases)
    {
        const std::string base(release);
        if(header == base)
            return true;
        // A build number follows as ".<digits>"
        if(header.size() > base.size() + 1 && header.compare(0, base.size(), base) == 0 && header[base.size()] == '.'
           && header.find_first_not_of("0123456789", base.size() + 1) == std::string::npos)
            return true;
    }
    return false;
}

//! \brief Returns the exact reason why the last level load failed.
const std::string& getLastLoadError()
{
    return lastLoadError;
}

namespace {
//! \brief Key of the hidden option in the [Game] part of the user config file; no menu shows it.
const std::string EDIT_OFFICIAL_LEVELS_KEY = "EditOfficialLevels";

//! \brief Line of the [Info] block that marks a file written with the current creature roster; a file without it was
//! written before, and its creatures are mapped by the side of their seat when they are read.
const std::string CREATURE_ROSTER_INFO_KEY = "CreatureRoster\t";
//! \brief The creature roster this game writes. A file with a lower number (or without the line) is older.
const int CREATURE_ROSTER_VERSION = 1;

//! \brief The folder of the game data that holds the shipped level folders.
std::string getGameLevelsRoot()
{
    return ResourceManager::getSingleton().getGameDataPath() + "levels";
}

//! \brief The shipped level folder that holds the file: the levels folder of the game data or of the content package
//! the file lies in; the levels folder of the game data for a file of neither.
std::string getGameLevelsRootOf(const std::string& fileName)
{
    const std::vector<std::string> roots = ContentPackages::getDataFolders(getGameLevelsRoot());
    for(const std::string& root : roots)
    {
        std::string key;
        if(OfficialLevels::getOfficialKey(fileName, root, key))
            return root;
    }
    return getGameLevelsRoot();
}

//! \brief The file name of a path for messages.
std::string getShownFileName(const std::string& fileName)
{
    return boost::filesystem::path(fileName).filename().string();
}
} // namespace

//! \brief Accepts the two level extensions.
bool isLevelFileExtension(const std::string& extension)
{
    return (extension == LEVEL_EXTENSION) || (extension == USER_MAP_EXTENSION);
}

//! \brief Tells whether a file is a shipped level that only the checks use and no list of the game offers. The level
//! may lie in the game data or in a content package (getGameLevelsRootOf).
bool isHiddenFixtureLevelPath(const std::string& fileName)
{
    std::string key;
    if(!OfficialLevels::getOfficialKey(fileName, getGameLevelsRootOf(fileName), key))
        return false;
    return OfficialLevels::isHiddenFixtureKey(key);
}

//! \brief Lists the files of both level extensions of a folder; for a folder of the game data also the same folder of
//! every content package (the shipped levels lie in the content packages). Shipped fixtures of the checks are left
//! out. False when none of the folders exists.
bool fillLevelFilesList(const std::string& path, std::vector<std::string>& listFiles)
{
    bool listed = false;
    for(const std::string& folder : ContentPackages::getDataFolders(path))
    {
        if(!Helper::fillFilesList(folder, listFiles, LEVEL_EXTENSION))
            continue;
        Helper::fillFilesList(folder, listFiles, USER_MAP_EXTENSION);
        listed = true;
    }
    std::vector<std::string>::iterator it = listFiles.begin();
    while(it != listFiles.end())
    {
        if(isHiddenFixtureLevelPath(*it))
            it = listFiles.erase(it);
        else
            ++it;
    }
    return listed;
}

//! \brief Tests the path against the shipped level folders of the game data.
bool isOfficialLevelPath(const std::string& fileName)
{
    std::string key;
    return OfficialLevels::getOfficialKey(fileName, getGameLevelsRootOf(fileName), key);
}

//! \brief Reads the hidden option; it is off when missing.
bool isEditOfficialLevelsEnabled()
{
    if(ConfigManager::getSingletonPtr() == nullptr)
        return false;
    std::string value = ConfigManager::getSingleton().getGameValue(EDIT_OFFICIAL_LEVELS_KEY, "0", false);
    Helper::trim(value);
    for(std::string::iterator it = value.begin(); it != value.end(); ++it)
        *it = static_cast<char>(std::tolower(static_cast<unsigned char>(*it)));
    return (value == "1") || (value == "true") || (value == "on") || (value == "yes");
}

//! \brief Rejects a changed shipped level with a message for the player (a text reference, which the menus show with
//! Translation::resolve).
bool checkOfficialLevel(const std::string& fileName, bool multiplayer, std::string& message)
{
    message.clear();
    const OfficialLevels::Verdict verdict = OfficialLevels::verifyLevelFile(fileName, getGameLevelsRootOf(fileName),
        OfficialLevelChecksums::ENTRIES, OfficialLevelChecksums::ENTRY_COUNT);
    if(OfficialLevels::mayLoad(verdict, multiplayer))
    {
#ifdef OD_DEVELOPER_MODE
        if(verdict == OfficialLevels::Verdict::Modified)
            OD_LOG_WRN("Developer mode: loading the changed shipped level " + fileName);
#endif
        return true;
    }

    message = Translation::makeReference("ui.load.official.changed", {{"file", getShownFileName(fileName)}});
    OD_LOG_ERR("Rejected the changed shipped level " + fileName);
    return false;
}

//! \brief Refuses shipped levels in the editor without the hidden option, and changed shipped levels; the message is
//! a text reference.
bool checkEditorMayOpen(const std::string& fileName, std::string& message)
{
    message.clear();
    if(!OfficialLevels::mayEditorOpen(isOfficialLevelPath(fileName), isEditOfficialLevelsEnabled()))
    {
        message = Translation::makeReference("ui.load.official.editor", {{"file", getShownFileName(fileName)}});
        OD_LOG_WRN("The editor refused the shipped level " + fileName);
        return false;
    }
    return checkOfficialLevel(fileName, false, message);
}

//! \brief Resolves an editor save target with the shipped and the user level folders of the game.
OfficialLevels::EditorSaveTarget resolveEditorSaveTarget(const std::string& target, bool saveAs,
    bool editOfficialLevels)
{
    ResourceManager& resources = ResourceManager::getSingleton();
    return OfficialLevels::resolveEditorSaveTarget(target, saveAs, getGameLevelsRootOf(target), editOfficialLevels,
        resources.getUserLevelPathSkirmish(), resources.getUserLevelPathMultiplayer());
}

//! \brief Loads map state and reports the failing section, retaining optional legacy sections. The optional
//! [CombatGroups] section (raid registry and running combat groups) and the optional [Raid] section (gate, countdown
//! and raid groups) come last. A shipped level is first compared with the checksum compiled into the game. The
//! creatures and ghosts of a file without the CreatureRoster line of the [Info] block are read as those of an older
//! roster. The [Info] block of a campaign level may set its highest research level (ResearchLevelCap); the line of the
//! removed keeper creature limit (CreatureLimit) of older files is read and ignored (the portal rule).
bool readGameMapFromFile(const std::string& fileName, GameMap& gameMap, bool strictOfficialCheck)
{
    lastLoadError.clear();
    // A changed shipped level is rejected before anything of it is read
    std::string officialRejection;
    if(!checkOfficialLevel(fileName, strictOfficialCheck, officialRejection))
    {
        setLoadError(officialRejection);
        return false;
    }
    std::stringstream levelFile;
    if(!Helper::readFile(fileName, levelFile,true))
    {
        setLoadError(Translation::makeReference("ui.load.read_failed", {{"file", fileName}}));
        return false;
    }
    
    std::string nextParam;
    int mapSizeX;
    int mapSizeY;
    int numberOfSeats;
    int highestSeatId;

    getXandYandSeatsNumber(levelFile,mapSizeX,mapSizeY,numberOfSeats,highestSeatId);
    // A missing, negative or absurd map size must end in a message, never in a huge or negative allocation
    if((mapSizeX <= 0) || (mapSizeY <= 0) || (mapSizeX > MAX_MAP_SIDE) || (mapSizeY > MAX_MAP_SIDE))
    {
        setLoadError(Translation::makeReference("ui.load.map_size", {{"max", Helper::toString(MAX_MAP_SIDE)},
            {"x", Helper::toString(mapSizeX)}, {"y", Helper::toString(mapSizeY)}, {"file", fileName}}));
        return false;
    }
    // The pool below has a slot per seat id: a huge id or seat count must end in a message, never in a huge
    // allocation or an overflow
    if((highestSeatId > MAX_SEAT_ID) || (numberOfSeats > MAX_SEAT_ID))
    {
        setLoadError(Translation::makeReference("ui.load.seat_limit", {{"max", Helper::toString(MAX_SEAT_ID)},
            {"id", Helper::toString(highestSeatId)}, {"seats", Helper::toString(numberOfSeats)}, {"file", fileName}}));
        return false;
    }
    const int scannedMapSizeX = mapSizeX;
    const int scannedMapSizeY = mapSizeY;
    levelFile.clear();               // Clear any eof or fail flags
    levelFile.seekg(0, std::ios::beg);  // Move read position to beginning
    // The pool is indexed by the seat id, so a level whose seat ids have gaps (1, 2, 5) needs a slot for the
    // highest id, not only one per seat
    const int everVisitedSeatSlots = std::max(numberOfSeats, highestSeatId) + 1;
    gameMap.initializeEverVisitedFlagTilesPools(mapSizeX,mapSizeY,everVisitedSeatSlots);  // mind that the mId = 0 is always reserved and is not a valid Seat number, instead mId = 0 is for rogue ( enemy to all ) creatures
    // Read in the version number from the level file

    // std::vector CreatureMoved::alreadyVisited also depends on map Size : 
    CreatureMoved::alreadyVisited.assign(mapSizeX*mapSizeY, false);
    GameEditorModeConsole::scriptRegister.clear();
    gameMap.clearScriptEntries();
    /// int CreatureMoved::GAME_MAP_WIDTH also depends on map Size:
    CreatureMoved::GAME_MAP_WIDTH = mapSizeX;
    
    levelFile >> nextParam;
    if (!isSupportedVersionHeader(nextParam))
    {
        setLoadError(Translation::makeReference("ui.load.version", {{"version", nextParam},
            {"game", ODApplication::VERSION}, {"file", fileName}}));
        return false;
    }

    levelFile >> nextParam;
    if (nextParam != "[Info]")
    {
        setLoadError(Translation::makeReference("ui.load.expected_info", {{"found", nextParam}, {"file", fileName}}));
        return false;
    }

    // By default, we use the default tileSet
    gameMap.setTileSetName("");

    // Files without a Relationships line (levels, saves of older versions) get the relationships
    // option switched on with an empty table. The server overrides this for levels and the editor.
    gameMap.setRelationshipsEnabled(true);

    // Files without a CreatureRoster line were written before the current creature roster
    bool oldRosterFile = true;
    gameMap.setLoadingOldRosterCreatures(false);

    // Read in the seats from the level file
    while (true)
    {
        if(!levelFile.good())
        {
            setLoadError(Translation::makeReference("ui.load.stream_end", {{"section", "[Info]"}, {"file", fileName}}));
            return false;
        }
        // Information can contain spaces. We need to use std::getline to get content
        std::getline(levelFile, nextParam);
        std::string param;
        if (nextParam == "[/Info]")
        {
            break;
        }

        param = "Name\t";
        if (nextParam.compare(0, param.size(), param) == 0)
        {
            gameMap.setLevelName(nextParam.substr(param.size()));
            continue;
        }

        param = "Description\t";
        if (nextParam.compare(0, param.size(), param) == 0)
        {
            gameMap.setLevelDescription(nextParam.substr(param.size()));
            continue;
        }

        param = "Music\t";
        if (nextParam.compare(0, param.size(), param) == 0)
        {
            std::string musicFile = nextParam.substr(param.size());
            gameMap.setLevelMusicFile(musicFile);
            OD_LOG_INF("Level Music: " + musicFile);
            continue;
        }

        param = "FightMusic\t";
        if (nextParam.compare(0, param.size(), param) == 0)
        {
            std::string musicFile = nextParam.substr(param.size());
            gameMap.setLevelFightMusicFile(nextParam.substr(param.size()));
            OD_LOG_INF("Level Fight Music: " + musicFile);
            continue;
        }

        param = "TileSet\t";
        if (nextParam.compare(0, param.size(), param) == 0)
        {
            std::string tileSet = nextParam.substr(param.size());
            gameMap.setTileSetName(tileSet);
            OD_LOG_INF("TileSet: " + tileSet);
            continue;
        }

        param = "TurnNumber\t";
        if (nextParam.compare(0, param.size(), param) == 0)
        {
            int64_t turnNumber = Helper::toInt(nextParam.substr(param.size()));
            gameMap.setSavedTurnNumber(turnNumber);
            OD_LOG_INF("Saved at turn: " + Helper::toString(turnNumber));
            continue;
        }

        param = "Sandbox\t";
        if (nextParam.compare(0, param.size(), param) == 0)
        {
            gameMap.setSandbox(nextParam.substr(param.size()) == "1");
            continue;
        }

        // A campaign level sets its highest research level (CampaignLevelRules). The keeper creature limit of a level
        // left with the portal rule: an older level or saved game may still carry its line, which is read and ignored
        param = "CreatureLimit\t";
        if (nextParam.compare(0, param.size(), param) == 0)
        {
            OD_LOG_INF("Ignored the removed creature limit of the level: " + nextParam.substr(param.size()));
            continue;
        }

        param = "ResearchLevelCap\t";
        if (nextParam.compare(0, param.size(), param) == 0)
        {
            gameMap.setResearchLevelCap(static_cast<uint32_t>(std::max(0, Helper::toInt(nextParam.substr(param.size())))));
            continue;
        }
        param = "Relationships\t";
        if (nextParam.compare(0, param.size(), param) == 0)
        {
            gameMap.setRelationshipsEnabled(nextParam.substr(param.size()) != "Off");
            continue;
        }

        if (nextParam.compare(0, CREATURE_ROSTER_INFO_KEY.size(), CREATURE_ROSTER_INFO_KEY) == 0)
        {
            oldRosterFile = Helper::toInt(nextParam.substr(CREATURE_ROSTER_INFO_KEY.size())) < CREATURE_ROSTER_VERSION;
            continue;
        }
        if(gameMap.getSandboxMode().importInfoLine(nextParam))
            continue;
        // Campaign items unlocked by bonus levels that wait for a merchant table in a saved game
        if(gameMap.importCampaignMerchantInfoLine(nextParam))
            continue;
    }

    levelFile >> nextParam;
    
    if (nextParam != "[Seats]")
    {
        setLoadError(Translation::makeReference("ui.load.expected_found", {{"section", "[Seats]"},
            {"found", nextParam}, {"file", fileName}}));
        return false;
    }

    // Read in the seats from the level file
    while (true)
    {
        if(!levelFile.good())
        {
            setLoadError(Translation::makeReference("ui.load.stream_end", {{"section", "[Seats]"},
                {"file", fileName}}));
            return false;
        }

        levelFile >> nextParam;
        if (nextParam == "[/Seats]")
            break;

        if (nextParam != "[Seat]")
        {
            setLoadError(Translation::makeReference("ui.load.seat_tag", {{"found", nextParam}, {"file", fileName}}));
            return false;
        }

        Seat* tempSeat = new Seat(&gameMap);
        if(!tempSeat->importSeatFromStream(levelFile))
        {
            setLoadError(Translation::makeReference("ui.load.seat_data", {{"id", Helper::toString(tempSeat->getId())},
                {"file", fileName}}));
            delete tempSeat;
            return false;
        }

        if(!gameMap.addSeat(tempSeat))
        {
            OD_LOG_WRN("Couldn't add seat id="
                + Helper::toString(tempSeat->getId()));
            delete tempSeat;
        }
    }

    // Read in the goals that are shared by all players, the first player to complete all these goals is the winner.
    levelFile >> nextParam;
    if (nextParam != "[Goals]")
    {
        setLoadError(Translation::makeReference("ui.load.expected_found", {{"section", "[Goals]"},
            {"found", nextParam}, {"file", fileName}}));
        return false;
    }

    while(true)
    {
        if(!levelFile.good())
        {
            setLoadError(Translation::makeReference("ui.load.stream_end", {{"section", "[Goals]"},
                {"file", fileName}}));
            return false;
        }

        levelFile >> nextParam;
        if (nextParam == "[/Goals]")
            break;

        std::unique_ptr<Goal> tempGoal = Goals::loadGoalFromStream(nextParam, levelFile);

        if (tempGoal.get() != nullptr)
            gameMap.addGoalForAllSeats(std::move(tempGoal));
    }

    levelFile >> nextParam;
    if (nextParam != "[Tiles]")
    {
        setLoadError(Translation::makeReference("ui.load.expected_found", {{"section", "[Tiles]"},
            {"found", nextParam}, {"file", fileName}}));
        return false;
    }

    // Load the map size on next two lines

    if(!(levelFile >> mapSizeX >> mapSizeY) || (mapSizeX != scannedMapSizeX) || (mapSizeY != scannedMapSizeY))
    {
        setLoadError(Translation::makeReference("ui.load.map_size_unread", {{"file", fileName}}));
        return false;
    }

    if (!gameMap.createNewMap(mapSizeX, mapSizeY))
    {
        setLoadError(Translation::makeReference("ui.load.create_map", {{"x", Helper::toString(mapSizeX)},
            {"y", Helper::toString(mapSizeY)}, {"file", fileName}}));
        return false;
    }




    
    // Read in the map tiles from disk
    gameMap.disableFloodFill();
    gameMap.setProperPositions();
    while (true)
    {
        if(!levelFile.good())
        {
            setLoadError(Translation::makeReference("ui.load.eof", {{"file", fileName}}));
            return false;
        }

        levelFile >> nextParam;
        if (nextParam == "[/Tiles]")
            break;

        // Get all the params together in order to prepare for the new parsing function
        std::string entire_line = nextParam;
        std::getline(levelFile, nextParam);
        entire_line += nextParam;

        std::string tileProblem;
        if(!isValidTileLine(entire_line, mapSizeX, mapSizeY, tileProblem))
        {
            setLoadError(Translation::makeReference("ui.load.tile_line", {{"line", entire_line.substr(0, 60)},
                {"problem", tileProblem}, {"file", fileName}}));
            return false;
        }

        TileType tt = Tile::getTileTypeFromLine(entire_line);

        Tile* tile;
        if(tt == TileType::lava)
            tile = new TileLava(&gameMap);

        else
            tile =  new Tile(&gameMap, true);

 
        
 
        Tile::loadFromLine(entire_line, tile);

        gameMap.addTile(tile);
    }

    gameMap.setAllFullnessAndNeighbors();

    // Read in the rooms
    levelFile >> nextParam;
    if (nextParam != "[Rooms]")
    {
        setLoadError(Translation::makeReference("ui.load.start_format", {{"section", "Rooms"}, {"found", nextParam},
            {"file", fileName}}));
        return false;
    }

    while(true)
    {
        if(!levelFile.good())
        {
            setLoadError(Translation::makeReference("ui.load.eof", {{"file", fileName}}));
            return false;
        }

        levelFile >> nextParam;
        if (nextParam == "[/Rooms]")
            break;

        if (gameMap.isServerGameMap() && (nextParam != "[Room]"))
        {
            setLoadError(Translation::makeReference("ui.load.expected_got", {{"section", "[Room]"},
                {"found", nextParam}, {"file", fileName}}));
            return false;
        }

        if(!gameMap.isServerGameMap())
            continue;

        Room* tempRoom = RoomManager::getRoomFromStream(&gameMap, levelFile);
        if(tempRoom == nullptr)
        {
            setLoadError(Translation::makeReference("ui.load.null_room", {{"file", fileName}}));
            return false;
        }

        // A room whose room package is missing is left out: its tiles stay claimed ground of its seat
        // (see RoomPackages). The level still loads.
        const bool roomAvailable = RoomPackages::isRoomAvailable(tempRoom->getType());
        if(roomAvailable)
            tempRoom->addToGameMap();
        else
        {
            OD_LOG_WRN("Room " + tempRoom->getName() + " is left out: the package of room "
                + RoomPackages::getPackageRoomName(tempRoom->getType()) + " is missing, its tiles stay claimed ground"
                + ", file=" + fileName);
            RoomManager::discardUnaddedRoom(tempRoom);
        }

        levelFile >> nextParam;
        if (nextParam != "[/Room]")
        {
            setLoadError(Translation::makeReference("ui.load.expected_got", {{"section", "[/Room]"},
                {"found", nextParam}, {"file", fileName}}));
            return false;
        }
    }

    // Read in the traps
    levelFile >> nextParam;
    if (nextParam != "[Traps]")
    {
        setLoadError(Translation::makeReference("ui.load.start_format", {{"section", "Traps"}, {"found", nextParam},
            {"file", fileName}}));
        return false;
    }

    while(true)
    {
        if(!levelFile.good())
        {
            setLoadError(Translation::makeReference("ui.load.eof", {{"file", fileName}}));
            return false;
        }

        levelFile >> nextParam;
        if (nextParam == "[/Traps]")
            break;

        if (nextParam != "[Trap]")
        {
            setLoadError(Translation::makeReference("ui.load.expected_got", {{"section", "[Trap]"},
                {"found", nextParam}, {"file", fileName}}));
            return false;
        }

        Trap* tempTrap = TrapManager::getTrapFromStream(&gameMap, levelFile);
        if(tempTrap == nullptr)
        {
            setLoadError(Translation::makeReference("ui.load.null_trap", {{"file", fileName}}));
            return false;
        }

        tempTrap->addToGameMap();

        levelFile >> nextParam;
        if (nextParam != "[/Trap]")
        {
            setLoadError(Translation::makeReference("ui.load.expected_got", {{"section", "[/Trap]"},
                {"found", nextParam}, {"file", fileName}}));
            return false;
        }
    }
    
    // Computer the tiles visuals
    for(int ii = 0; ii < mapSizeX; ++ii)
        for(int jj = 0; jj < mapSizeY; ++jj)
        {
            Tile* visualTile = gameMap.getTile(ii,jj);
            if(visualTile != nullptr)
                visualTile->computeTileVisual();
        }

    
    // Read in the lights
    levelFile >> nextParam;
    if (nextParam != "[Lights]")
    {
        setLoadError(Translation::makeReference("ui.load.start_format", {{"section", "Lights"}, {"found", nextParam},
            {"file", fileName}}));
        return false;
    }

    while(true)
    {
        if(!levelFile.good())
        {
            setLoadError(Translation::makeReference("ui.load.stream_end", {{"section", "[Lights]"},
                {"file", fileName}}));
            return false;
        }

        levelFile >> nextParam;
        if (nextParam == "[/Lights]")
            break;

        std::string entire_line = nextParam;
        std::getline(levelFile, nextParam);
        entire_line += nextParam;

        std::stringstream ss(entire_line);
        MapLight* tempLight = MapLight::getMapLightFromStream(&gameMap, ss);
        if(tempLight == nullptr)
        {
            setLoadError(Translation::makeReference("ui.load.null_light", {{"file", fileName}}));
            return false;
        }
        tempLight->setName(gameMap.nextUniqueNameMapLight());
        tempLight->addToGameMap();
    }

    levelFile >> nextParam;
    if (nextParam == "[CreatureDefinitions]")
    {
        while(levelFile.good())
        {
            levelFile >> nextParam;
            if (nextParam == "[/CreatureDefinitions]")
                break;

            if (nextParam == "[/Creature]")
                continue;

            // Seek the [Creature] tag
            if (nextParam != "[Creature]")
            {
                setLoadError(Translation::makeReference("ui.load.start_format", {{"section", "Creature"},
                    {"found", nextParam}, {"file", fileName}}));
                return false;
            }

            levelFile >> nextParam;
            if (nextParam == "Name")
            {
                levelFile >> nextParam;
                CreatureDefinition* def = gameMap.getClassDescriptionForTuning(nextParam);
                if (def == nullptr)
                {
                    setLoadError(Translation::makeReference("ui.load.definition_format", {{"section", "Creature"},
                        {"name", nextParam}, {"file", fileName}}));
                    return false;
                }
                if(!CreatureDefinition::update(def, levelFile, ConfigManager::getSingleton().getCreatureDefinitions()))
                {
                    setLoadError(Translation::makeReference("ui.load.definition_data",
                        {{"section", "CreatureDefinitions"}, {"name", nextParam}, {"file", fileName}}));
                    return false;
                }
            }
        }

        levelFile >> nextParam;
    }

    if (nextParam == "[EquipmentDefinitions]")
    {
        while(levelFile.good())
        {
            levelFile >> nextParam;
            if (nextParam == "[/EquipmentDefinitions]")
                break;

            if (nextParam == "[/Equipment]")
                continue;

            if (nextParam != "[Equipment]")
            {
                setLoadError(Translation::makeReference("ui.load.start_format", {{"section", "Weapon"},
                    {"found", nextParam}, {"file", fileName}}));
                return false;
            }

            levelFile >> nextParam;
            if (nextParam == "Name")
            {
                levelFile >> nextParam;
                Weapon* def = gameMap.getWeaponForTuning(nextParam);
                if (def == nullptr)
                {
                    setLoadError(Translation::makeReference("ui.load.definition_format", {{"section", "Weapon"},
                        {"name", nextParam}, {"file", fileName}}));
                    return false;
                }
                if(!Weapon::update(def, levelFile))
                {
                    setLoadError(Translation::makeReference("ui.load.definition_data",
                        {{"section", "EquipmentDefinitions"}, {"name", nextParam}, {"file", fileName}}));
                    return false;
                }
            }
        }

        levelFile >> nextParam;
    }

    // Read in the actual creatures themselves
    if (nextParam != "[Creatures]")
    {
        setLoadError(Translation::makeReference("ui.load.start_format", {{"section", "Creatures"},
            {"found", nextParam}, {"file", fileName}}));
        return false;
    }

    uint32_t nbCreatures = 0;
    // The creatures of an older file are also mapped by the side of their seat (Creature::importFromStream)
    gameMap.setLoadingOldRosterCreatures(oldRosterFile);
    while(true)
    {
        if(!levelFile.good())
        {
            gameMap.setLoadingOldRosterCreatures(false);
            setLoadError(Translation::makeReference("ui.load.stream_end", {{"section", "[Creatures]"},
                {"file", fileName}}));
            return false;
        }

        levelFile >> nextParam;
        if (nextParam == "[/Creatures]")
            break;

        std::string entire_line = nextParam;
        std::getline(levelFile, nextParam);
        entire_line += nextParam;

        std::stringstream ss(entire_line);
        Creature* tempCreature = Creature::getCreatureFromStream(&gameMap, ss);
        if(tempCreature == nullptr)
        {
            gameMap.setLoadingOldRosterCreatures(false);
            setLoadError(Translation::makeReference("ui.load.creature", {{"number", Helper::toString(nbCreatures + 1)},
                {"line", entire_line.substr(0, 120)}, {"file", fileName}}));
            return false;
        }

        tempCreature->addToGameMap();
        ++nbCreatures;
    }
    gameMap.setLoadingOldRosterCreatures(false);
    OD_LOG_INF("Loaded " + Helper::toString(nbCreatures) + " creatures in level");

    if(!readGameEntity(gameMap, "Spells", GameEntityType::spell, levelFile))
    {
        setLoadError(Translation::makeReference("ui.load.section", {{"section", "Spells"}, {"file", fileName}}));
        return false;
    }

    if(!readGameEntity(gameMap, "CraftedTraps", GameEntityType::craftedTrap, levelFile))
    {
        setLoadError(Translation::makeReference("ui.load.section", {{"section", "CraftedTraps"}, {"file", fileName}}));
        return false;
    }

    if(!readGameEntity(gameMap, "SkillEntity", GameEntityType::skillEntity, levelFile))
    {
        setLoadError(Translation::makeReference("ui.load.section", {{"section", "SkillEntity"}, {"file", fileName}}));
        return false;
    }

    if(!readGameEntity(gameMap, "GiftBoxEntity", GameEntityType::giftBoxEntity, levelFile))
    {
        setLoadError(Translation::makeReference("ui.load.section", {{"section", "GiftBoxEntity"}, {"file", fileName}}));
        return false;
    }

    // Item bags are optional in older maps and saves.
    const std::streampos itemBagPosition = levelFile.tellg();
    levelFile >> nextParam;
    levelFile.seekg(itemBagPosition);
    if(nextParam == "[ItemBags]" && !readGameEntity(gameMap, "ItemBags", GameEntityType::itemBagEntity, levelFile))
    {
        setLoadError(Translation::makeReference("ui.load.section", {{"section", "ItemBags"}, {"file", fileName}}));
        return false;
    }
    // Ghosts are absent from legacy maps; leave the next section untouched.
    const std::streampos ghostPosition = levelFile.tellg();
    if(levelFile >> nextParam)
    {
        levelFile.seekg(ghostPosition);
        // The ghosts of an older file are mapped by the side of their seat like its creatures (GhostEntity)
        gameMap.setLoadingOldRosterCreatures(oldRosterFile);
        const bool ghostsRead = (nextParam != "[Ghosts]") ||
            readGameEntity(gameMap, "Ghosts", GameEntityType::ghostEntity, levelFile);
        gameMap.setLoadingOldRosterCreatures(false);
        if(!ghostsRead)
        {
            setLoadError(Translation::makeReference("ui.load.section", {{"section", "Ghosts"}, {"file", fileName}}));
            return false;
        }
    }
    else
    {
        levelFile.clear();
        levelFile.seekg(ghostPosition);
    }
    // Closed capture boxes follow ghosts; legacy maps have neither section.
    const std::streampos boxPosition = levelFile.tellg();
    if(levelFile >> nextParam)
    {
        levelFile.seekg(boxPosition);
        if(nextParam == "[GhostBoxes]" && !readGameEntity(gameMap, "GhostBoxes", GameEntityType::ghostBoxEntity, levelFile))
        {
            setLoadError(Translation::makeReference("ui.load.section", {{"section", "GhostBoxes"},
                {"file", fileName}}));
            return false;
        }
    }
    else
    {
        levelFile.clear();
        levelFile.seekg(boxPosition);
    }
    if(!readDirtSections(gameMap, levelFile))
    {
        setLoadError(Translation::makeReference("ui.load.section_dirt", {{"file", fileName}}));
        return false;
    }

    if(!readGameEntity(gameMap, "Missiles", GameEntityType::missileObject, levelFile))
    {
        setLoadError(Translation::makeReference("ui.load.section", {{"section", "Missiles"}, {"file", fileName}}));
        return false;
    }

    if(!readGameEntity(gameMap, "TreasuryObject", GameEntityType::treasuryObject, levelFile))
    {
        setLoadError(Translation::makeReference("ui.load.section", {{"section", "TreasuryObject"},
            {"file", fileName}}));
        return false;
    }

    if(!readGameEntity(gameMap, "Chickens", GameEntityType::chickenEntity, levelFile))
    {
        setLoadError(Translation::makeReference("ui.load.section", {{"section", "Chickens"}, {"file", fileName}}));
        return false;
    }
    
    levelFile >> nextParam;

    if(nextParam == "[HerbBundles]")
    {
        while(true)
        {
            levelFile >> nextParam;
            if(!levelFile.good())
            {
                setLoadError(Translation::makeReference("ui.load.stream_end", {{"section", "[HerbBundles]"},
                    {"file", fileName}}));
                return false;
            }
            if(nextParam == "[/HerbBundles]")
                break;
            std::string remainder;
            std::getline(levelFile, remainder);
            std::stringstream bundleLine(nextParam + remainder);
            GameEntity* bundle = Entities::getGameEntityFromStream(&gameMap, GameEntityType::herbBundleEntity, bundleLine);
            if(bundle == nullptr)
            {
                setLoadError(Translation::makeReference("ui.load.herb_entry", {{"entry", nextParam + remainder},
                    {"file", fileName}}));
                return false;
            }
            // Herb bundles take their mesh from the herb garden package; without it they are left out
            if(!RoomPackages::isRoomAvailable(RoomType::herbGarden))
            {
                OD_LOG_WRN("Herb bundle left out: the package of room HerbGarden is missing, file=" + fileName);
                delete bundle;
                continue;
            }
            bundle->addToGameMap();
        }
        levelFile >> nextParam;
    }
    if(nextParam == "[Scripts]")
    {
        while(true)
        {
            if(!levelFile.good())
            {
                setLoadError(Translation::makeReference("ui.load.stream_end", {{"section", "[Scripts]"},
                    {"file", fileName}}));
                return false;
            }

            levelFile >> nextParam;
            if (nextParam == "[/Scripts]")
                break;

            std::string entire_line = nextParam;
            std::getline(levelFile, nextParam);
            entire_line += nextParam;

            std::stringstream script_body;
            std::string actionName;
            std::string scriptName;
            std::vector<int> auxVector;
            // A comment line or a line without a script file is no entry
            if(!ScriptEntry::parse(entire_line, actionName, scriptName, auxVector))
                continue;
            if(!Helper::readFile( ResourceManager::getSingleton().getGameScriptsPath() +  scriptName,script_body,false))
                OD_LOG_ERR("COULD NOT READ THE FILE " + scriptName);

            GameEditorModeConsole::scriptRegister[actionName].insert(make_pair(auxVector, script_body.str())); // std::make_pair(auxF,  script_body.str()));
            // The entry is kept so that writeGameMapToFile writes the section again
            gameMap.addScriptEntry(ScriptEntry::format(actionName, scriptName, auxVector));

        }

        levelFile >> nextParam;
    }

    // Optional level triggers and their state. Older levels do not have this section.
    if(nextParam == "[Triggers]")
    {
        if(!gameMap.getLevelScript().importFromStream(levelFile))
        {
            setLoadError(Translation::makeReference("ui.load.section", {{"section", "Triggers"}, {"file", fileName}}));
            return false;
        }

        if(!(levelFile >> nextParam))
            nextParam.clear();
    }

    // Optional creature relationships of a saved game. Only written when the option is on.
    if(nextParam == "[Relationships]")
    {
        // When the option is off the section is read and dropped
        CreatureRelationships dropped;
        CreatureRelationships* relationships = gameMap.getCreatureRelationships();
        if(relationships == nullptr)
            relationships = &dropped;

        // A resumed saved game continues at its saved turn; the map itself is still at turn -1 while loading
        int64_t relationshipTurn = (gameMap.getSavedTurnNumber() > 0) ? gameMap.getSavedTurnNumber() : gameMap.getTurnNumber();
        if(!relationships->readFromStream(levelFile, relationshipTurn))
        {
            setLoadError(Translation::makeReference("ui.load.section", {{"section", "Relationships"},
                {"file", fileName}}));
            return false;
        }

        if(!(levelFile >> nextParam))
            nextParam.clear();
    }

    // Optional relationship state of the creatures (grief, rage, brawl). Only written when the option is on
    // and there is something to save; read and dropped when the option is off.
    if(nextParam == "[RelationshipState]")
    {
        std::vector<RelationshipCreatureState> states;
        if(!readRelationshipCreatureStates(levelFile, states))
        {
            setLoadError(Translation::makeReference("ui.load.section", {{"section", "RelationshipState"},
                {"file", fileName}}));
            return false;
        }

        // The creature definitions are not set up yet while the level is read: the states are applied by
        // GameMap::createAllEntities, so that every saved relationship of an existing creature is kept.
        gameMap.setPendingRelationshipStates(states);

        // The optional combat groups follow
        if(!(levelFile >> nextParam))
            nextParam.clear();
    }

    // Optional raid registry (level data and saved games) and running combat groups (saved games). Older levels and
    // saves do not have this section.
    if(nextParam == "[CombatGroups]")
    {
        if(!gameMap.getCombatGroups().importFromStream(levelFile))
        {
            setLoadError(Translation::makeReference("ui.load.section", {{"section", "CombatGroups"},
                {"file", fileName}}));
            return false;
        }

        // The optional raid follows
        if(!(levelFile >> nextParam))
            nextParam.clear();
    }

    // Optional raid: the Moreya gate, the countdown and the raid groups (level data), with their running state in
    // saved games. Older levels and saves, and every level without a raid, do not have this section.
    if(nextParam == "[Raid]")
    {
        if(!gameMap.getRaid().importFromStream(levelFile))
        {
            setLoadError(Translation::makeReference("ui.load.section", {{"section", "Raid"}, {"file", fileName}}));
            return false;
        }
    }


    return true;
}

//! \brief Section tag that opens the dirt of the tiles in a level or saved game.
static const std::string DIRT_SECTION_OPEN = "[Dirt]";
//! \brief Section tag that closes the dirt of the tiles.
static const std::string DIRT_SECTION_CLOSE = "[/Dirt]";
//! \brief Section tag that opens the piles and blood stains.
static const std::string DIRT_PILES_SECTION_OPEN = "[DirtPiles]";
//! \brief Section tag that closes the piles and blood stains.
static const std::string DIRT_PILES_SECTION_CLOSE = "[/DirtPiles]";

//! \brief Reads the lines "x y dirt" of an opened [Dirt] section up to its end tag.
static bool readDirtTileLines(GameMap& gameMap, std::stringstream& levelFile)
{
    std::string token;
    while(levelFile >> token)
    {
        if(token == DIRT_SECTION_CLOSE)
            return true;

        int x = Helper::toInt(token);
        int y = 0;
        double dirt = 0.0;
        if(!(levelFile >> y >> dirt))
            return false;

        Tile* tile = gameMap.getTile(x, y);
        if(tile == nullptr)
        {
            OD_LOG_WRN("Dirt for an unknown tile x=" + Helper::toString(x) + ", y=" + Helper::toString(y));
            continue;
        }

        tile->setDirt(dirt);
    }

    return false;
}

//! \brief Reads the lines of an opened [DirtPiles] section up to its end tag.
static bool readDirtPileLines(GameMap& gameMap, std::stringstream& levelFile)
{
    std::string token;
    while(levelFile >> token)
    {
        if(token == DIRT_PILES_SECTION_CLOSE)
            return true;

        std::string line = token;
        std::string rest;
        std::getline(levelFile, rest);
        line += rest;

        std::stringstream lineStream(line);
        if(!DirtPileEntity::importFromSaveStream(&gameMap, lineStream))
        {
            OD_LOG_WRN("Invalid dirt pile line=" + line);
            return false;
        }
    }

    return false;
}

bool readDirtSections(GameMap& gameMap, std::stringstream& levelFile)
{
    // Both sections are optional and come in this order. A tag that is not ours is put back for the next reader.
    std::string tag;
    std::streampos before = levelFile.tellg();
    if(levelFile >> tag)
    {
        if(tag == DIRT_SECTION_OPEN)
        {
            if(!readDirtTileLines(gameMap, levelFile))
                return false;

            before = levelFile.tellg();
            if(!(levelFile >> tag))
                tag.clear();
        }

        if(tag == DIRT_PILES_SECTION_OPEN)
        {
            if(!readDirtPileLines(gameMap, levelFile))
                return false;

            return true;
        }
    }

    // Not a dirt section: go back to the start of the tag that was read
    levelFile.clear();
    levelFile.seekg(before);
    return true;
}

//! \brief Loads an entity section and converts legacy research books into their owner's points.
bool readGameEntity(GameMap& gameMap, const std::string& item, GameEntityType type, std::stringstream& levelFile)
{
    std::string nextParam;
    levelFile >> nextParam;
    if (nextParam != "[" + item + "]")
        return false;

    uint32_t nbEntity = 0;
    while(true)
    {
        if(!levelFile.good())
            return false;

        levelFile >> nextParam;
        if (nextParam == "[/" + item + "]")
            break;

        std::string entire_line = nextParam;
        std::getline(levelFile, nextParam);
        entire_line += nextParam;

        std::stringstream ss(entire_line);
        GameEntity* entity = Entities::getGameEntityFromStream(&gameMap, type, ss);
        if(entity == nullptr)
        {
            OD_LOG_ERR("unexpected null entity type=" + Helper::toString(static_cast<uint32_t>(type)) + " in " + item
                + ", line=" + entire_line.substr(0, 120));
            return false;
        }

        if(type == GameEntityType::skillEntity)
        {
            SkillEntity* legacyBook = static_cast<SkillEntity*>(entity);
            if(legacyBook->getSeat() == nullptr)
            {
                OD_LOG_ERR("Legacy research book has no valid owner");
                delete legacyBook;
                return false;
            }
            legacyBook->getSeat()->addSkillPoints(legacyBook->getSkillPoints());
            delete legacyBook;
        }
        else if((type == GameEntityType::ghostBoxEntity) && !RoomPackages::isRoomAvailable(RoomType::ghostRoom))
        {
            // Capture boxes take their mesh from the ghost room package; without it they are left out
            OD_LOG_WRN("Ghost box left out in " + item + ": the package of room GhostRoom is missing");
            delete entity;
            continue;
        }
        else
            entity->addToGameMap();
        ++nbEntity;
    }
    OD_LOG_INF("Loaded " + Helper::toString(nbEntity) + " " + item + " in level");

    return true;
}

//! \brief Writes the [Dirt] section (one line x y dirt for every tile with dirt) and the [DirtPiles] section (one line
//! for every pile or blood stain). A section without entries is left out.
static void writeDirtSections(std::ostream& levelFile, GameMap& gameMap)
{
    std::stringstream dirtLines;
    for(int xx = 0; xx < gameMap.getMapSizeX(); ++xx)
    {
        for(int yy = 0; yy < gameMap.getMapSizeY(); ++yy)
        {
            Tile* tile = gameMap.getTile(xx, yy);
            if((tile != nullptr) && (tile->getDirt() > 0.0))
                dirtLines << xx << "\t" << yy << "\t" << tile->getDirt() << "\n";
        }
    }
    if(dirtLines.tellp() > 0)
    {
        levelFile << "\n" << DIRT_SECTION_OPEN << "\n";
        levelFile << "# x y dirt" << "\n";
        levelFile << dirtLines.str();
        levelFile << DIRT_SECTION_CLOSE << std::endl;
    }

    std::stringstream pileLines;
    const std::vector<RenderedMovableEntity*>& rendereds = gameMap.getRenderedMovableEntities();
    for(RenderedMovableEntity* rendered : rendereds)
    {
        if(rendered->getObjectType() != GameEntityType::dirtPileEntity)
            continue;

        static_cast<DirtPileEntity*>(rendered)->exportToSaveStream(pileLines);
        pileLines << "\n";
    }
    if(pileLines.tellp() > 0)
    {
        levelFile << "\n" << DIRT_PILES_SECTION_OPEN << "\n";
        levelFile << "# kind creatureClass x y dirtLeft ageTurns" << "\n";
        levelFile << pileLines.str();
        levelFile << DIRT_PILES_SECTION_CLOSE << std::endl;
    }
}

//! \brief Saves the map with item bags after gift boxes and the existing remaining sections.
//! \brief Campaign games also record their running context, separately from user progress.
//! \brief The raid registry and, in a saved game, the running combat groups are written last ([CombatGroups]),
//! followed by the raid with, in a saved game, its running state ([Raid]).
//! \brief Returns true only when the file was closed without an error, the flush of the last buffer included.
//! \brief The [Info] block names the creature roster the file is written with (CreatureRoster) and keeps the creature
//! limit and the research level cap of a campaign level.
bool writeGameMapToFile(const std::string& fileName, GameMap& gameMap)
{
    std::ofstream levelFile(fileName.c_str(), std::ifstream::out);

    // This is better than checking for .bad(), as it checks every error flags.
    if (!levelFile.good()) {
        OD_LOG_WRN("Couldn't open file for writing: " + fileName);
        return false;
    }

    // Write the identifier string and the version number
    levelFile << ODApplication::VERSIONSTRING
            << "  # The version of OpenDungeons which created this file (for compatibility reasons).\n";

    // Write map info
    levelFile << "\n[Info]\n";
    levelFile << "Name\t" << (gameMap.getLevelName().empty() ? "No name" : gameMap.getLevelName()) << std::endl;
    if (!gameMap.getLevelDescription().empty())
        levelFile << "Description\t" << gameMap.getLevelDescription() << std::endl;
    if (!gameMap.getLevelMusicFile().empty())
        levelFile << "Music\t" << gameMap.getLevelMusicFile() << std::endl;
    if (!gameMap.getLevelFightMusicFile().empty())
        levelFile << "FightMusic\t" << gameMap.getLevelFightMusicFile() << std::endl;
    if(!gameMap.getTileSetName().empty())
        levelFile << "TileSet\t" << gameMap.getTileSetName() << std::endl;
    if(gameMap.isSandbox())
    {
        levelFile << "Sandbox\t1" << std::endl;
        gameMap.getSandboxMode().exportInfo(levelFile);
    }
    // The highest research level of a campaign level stays with its saved games (the keeper creature limit of a level
    // left with the portal rule and is no longer written)
    if(gameMap.getResearchLevelCap() > 0)
        levelFile << "ResearchLevelCap\t" << gameMap.getResearchLevelCap() << std::endl;
    // Levels and saved games are written with the current creature roster
    levelFile << CREATURE_ROSTER_INFO_KEY << CREATURE_ROSTER_VERSION << std::endl;

    // Only saved games record the option, levels written by the editor do not
    bool isGameSave = gameMap.isServerGameMap() && !gameMap.isInEditorMode();
    if(isGameSave)
    {
        Campaign::getSingleton().getSaveState().exportInfo(levelFile);
        gameMap.exportCampaignMerchantInfo(levelFile);
        levelFile << "Relationships\t" << (gameMap.isRelationshipsEnabled() ? "On" : "Off") << std::endl;
        // A saved game goes on from its current turn when it is loaded again. Levels written
        // by the editor have to start from the beginning, so they carry no turn.
        levelFile << "TurnNumber\t" << gameMap.getTurnNumber() << std::endl;
    }

    levelFile << "[/Info]" << std::endl;

    // Write out the seats to the file
    levelFile << "\n[Seats]\n";
    const std::vector<Seat*> seats = gameMap.getSeats();
    for (Seat* seat : seats)
    {
        // We don't save rogue seat
        if(seat->isRogueSeat())
            continue;

        levelFile << "[Seat]" << std::endl;
        seat->exportSeatToStream(levelFile);
        levelFile << "[/Seat]" << std::endl;
    }
    levelFile << "[/Seats]" << std::endl;

    // Write out the goals shared by all players to the file.
    levelFile << "\n[Goals]\n";
    levelFile << "# " << Goal::getFormat() << "\n";
    for (const std::unique_ptr<Goal>& goal : gameMap.getGoalsForAllSeats())
    {
        levelFile << *goal.get();
    }
    levelFile << "[/Goals]" << std::endl;

    levelFile << "\n[Tiles]\n";
    int mapSizeX = gameMap.getMapSizeX();
    int mapSizeY = gameMap.getMapSizeY();
    levelFile << "# Map Size" << std::endl;
    levelFile << mapSizeX << " # MapSizeX" << std::endl;
    levelFile << mapSizeY << " # MapSizeY" << std::endl;

    // Write out the tiles to the file
    levelFile << "# " << Tile::getFormat() << "\n";

    for(int ii = 0; ii < mapSizeX; ++ii)
    {
        for(int jj = 0; jj < mapSizeY; ++jj)
        {
            Tile* tile = gameMap.getTile(ii, jj);
            if (tile == nullptr)
                continue;

            // Don't save standard tiles as they're auto filled in at load time.
            if (!tile->isClaimed() && tile->getType() == TileType::dirt && tile->getFullness() >= 100.0)
                continue;

            Tile::exportToStream(tile, levelFile);
            levelFile << std::endl;
        }
    }
    levelFile << "[/Tiles]" << std::endl;

    std::vector<Room*> rooms = gameMap.getRooms();
    std::sort(rooms.begin(), rooms.end(), Room::sortForMapSave);

    // Write out the rooms to the file
    levelFile << "\n[Rooms]\n";
    levelFile << "# " << Room::getRoomStreamFormat() << "\n";
    for (Room* room : rooms)
    {
        // Rooms with 0 tiles are removed during upkeep. In editor mode, we don't use upkeep so there might be some rooms with
        // 0 tiles (if a room has been erased for example). For this reason, we don't save rooms with 0 tiles
        if((gameMap.isInEditorMode()) && (room->numCoveredTiles() <= 0))
            continue;

        levelFile << "[Room]" << std::endl;
        GameEntity::exportToStream(room, levelFile);
        levelFile << "[/Room]" << std::endl;
    }
    levelFile << "[/Rooms]" << std::endl;

    std::vector<Trap*> traps = gameMap.getTraps();
    // Gameplay saves retain the order used to schedule workshop production.
    if(gameMap.isInEditorMode())
        std::sort(traps.begin(), traps.end(), Trap::sortForMapSave);

    // Write out the traps to the file
    levelFile << "\n[Traps]\n";
    levelFile << "# " << Trap::getTrapStreamFormat() << "\n";
    for (Trap* trap : traps)
    {
        // In editor mode, we don't use upkeep so there might be some traps with
        // 0 tiles (if a trap has been erased for example). For this reason, we don't save traps with 0 tiles
        if(gameMap.isInEditorMode() && trap->numCoveredTiles() <= 0)
            continue;

        levelFile << "[Trap]" << std::endl;
        GameEntity::exportToStream(trap, levelFile);
        levelFile << "[/Trap]" << std::endl;
    }
    levelFile << "[/Traps]" << std::endl;

    // Write out the lights to the file.
    levelFile << "\n[Lights]\n";
    levelFile << "# " << MapLight::getMapLightStreamFormat() << "\n";
    for (MapLight* mapLight : gameMap.getMapLights())
    {
        GameEntity::exportToStream(mapLight, levelFile);
        levelFile << std::endl;
    }
    levelFile << "[/Lights]" << std::endl;

    levelFile << std::endl << "[CreatureDefinitions]" << std::endl;
    gameMap.saveLevelClassDescriptions(levelFile);
    levelFile << "[/CreatureDefinitions]" << std::endl;

    levelFile << std::endl << "[EquipmentDefinitions]" << std::endl;
    gameMap.saveLevelEquipments(levelFile);
    levelFile << "[/EquipmentDefinitions]" << std::endl;

    // Write out the individual creatures to the file
    levelFile << "\n[Creatures]\n";
    levelFile << "# " << Creature::getCreatureStreamFormat() << "\n";
    for (Creature* creature : gameMap.getCreatures())
    {
        GameEntity::exportToStream(creature, levelFile);
        levelFile << std::endl;
    }
    levelFile << "[/Creatures]" << std::endl;

    // Write out the RenderedMovableEntities that need to
    const std::vector<RenderedMovableEntity*>& rendereds = gameMap.getRenderedMovableEntities();
    levelFile << "\n[Spells]\n";
    levelFile << "# " << Spell::getSpellStreamFormat() << "\n";
    for (Spell* spell : gameMap.getSpells())
    {
        GameEntity::exportToStream(spell, levelFile);
        levelFile << std::endl;
    }
    levelFile << "[/Spells]" << std::endl;

    levelFile << "\n[CraftedTraps]\n";
    levelFile << "# " << CraftedTrap::getCraftedTrapStreamFormat() << "\n";
    for (RenderedMovableEntity* rendered : rendereds)
    {
        if(rendered->getObjectType() != GameEntityType::craftedTrap)
            continue;

        GameEntity::exportToStream(rendered, levelFile);
        levelFile << std::endl;
    }
    levelFile << "[/CraftedTraps]" << std::endl;

    levelFile << "\n[SkillEntity]\n";
    levelFile << "# " << SkillEntity::getSkillEntityStreamFormat() << "\n";
    for (RenderedMovableEntity* rendered : rendereds)
    {
        if(rendered->getObjectType() != GameEntityType::skillEntity)
            continue;

        GameEntity::exportToStream(rendered, levelFile);
        levelFile << std::endl;
    }
    levelFile << "[/SkillEntity]" << std::endl;

    levelFile << "\n[GiftBoxEntity]\n";
    levelFile << "# " << GiftBoxEntity::getGiftBoxEntityStreamFormat() << "\n";
    for (RenderedMovableEntity* rendered : rendereds)
    {
        if(rendered->getObjectType() != GameEntityType::giftBoxEntity)
            continue;

        GameEntity::exportToStream(rendered, levelFile);
        levelFile << std::endl;
    }
    levelFile << "[/GiftBoxEntity]" << std::endl;

    levelFile << "\n[ItemBags]\n";
    levelFile << "# SeatId Name MeshName PosX PosY PosZ opacity rotationAngle ItemInstanceLine\n";
    for(RenderedMovableEntity* rendered : rendereds)
    {
        if(rendered->getObjectType() != GameEntityType::itemBagEntity)
            continue;
        GameEntity::exportToStream(rendered, levelFile);
        levelFile << '\n';
    }
    levelFile << "[/ItemBags]\n";
    levelFile << "\n[Ghosts]\n";
    levelFile << "# SeatId Name ClassName CreatureName PosX PosY Level LifeLeft State AssignedHunter\n";
    for(RenderedMovableEntity* rendered : rendereds)
    {
        if(rendered->getObjectType() != GameEntityType::ghostEntity)
            continue;
        GameEntity::exportToStream(rendered, levelFile);
        levelFile << '\n';
    }
    levelFile << "[/Ghosts]\n";
    levelFile << "\n[GhostBoxes]\n";
    levelFile << "# Name PosX PosY OpenTurns NbGhosts (GhostName)*\n";
    for(RenderedMovableEntity* rendered : rendereds)
    {
        if(rendered->getObjectType() != GameEntityType::ghostBoxEntity)
            continue;
        GameEntity::exportToStream(rendered, levelFile);
        levelFile << '\n';
    }
    levelFile << "[/GhostBoxes]\n";
    writeDirtSections(levelFile, gameMap);

    levelFile << "\n[Missiles]\n";
    levelFile << "# " << MissileObject::getMissileObjectStreamFormat() << "\n";
    for (RenderedMovableEntity* rendered : rendereds)
    {
        if(rendered->getObjectType() != GameEntityType::missileObject)
            continue;

        GameEntity::exportToStream(rendered, levelFile);
        levelFile << std::endl;
    }
    levelFile << "[/Missiles]" << std::endl;

    levelFile << "\n[TreasuryObject]\n";
    levelFile << "# " << TreasuryObject::getTreasuryObjectStreamFormat() << "\n";
    for (RenderedMovableEntity* rendered : rendereds)
    {
        if(rendered->getObjectType() != GameEntityType::treasuryObject)
            continue;

        GameEntity::exportToStream(rendered, levelFile);
        levelFile << std::endl;
    }
    levelFile << "[/TreasuryObject]" << std::endl;

    levelFile << "\n[Chickens]\n";
    levelFile << "# " << ChickenEntity::getChickenEntityStreamFormat() << "\n";
    for (RenderedMovableEntity* rendered : rendereds)
    {
        if(rendered->getObjectType() != GameEntityType::chickenEntity)
            continue;

        GameEntity::exportToStream(rendered, levelFile);
        levelFile << std::endl;
    }
    levelFile << "[/Chickens]" << std::endl;
    levelFile << "\n[HerbBundles]\n";
    for(RenderedMovableEntity* rendered : rendereds)
        if(rendered->getObjectType() == GameEntityType::herbBundleEntity)
        {
            GameEntity::exportToStream(rendered, levelFile);
            levelFile << "\n";
        }
    levelFile << "[/HerbBundles]\n";

    // The [Scripts] section the level was loaded with is written again, in the form the loader reads
    if(!gameMap.getScriptEntries().empty())
    {
        levelFile << "\n[Scripts]\n";
        levelFile << "# EventName ScriptFile Trigger\n";
        for(const std::string& scriptEntry : gameMap.getScriptEntries())
            levelFile << scriptEntry << "\n";
        levelFile << "[/Scripts]\n";
    }

    if(!gameMap.getLevelScript().isEmpty())
    {
        levelFile << "\n";
        // The time limit and the countdowns are written as they are in memory: a saved game goes on from
        // its saved turn (TurnNumber in [Info]) and a level of the editor starts again at turn 0, so the
        // turn counter is the one they were set against in both cases and nothing is subtracted
        gameMap.getLevelScript().exportToStream(levelFile);
    }

    if(isGameSave && gameMap.isRelationshipsEnabled())
    {
        levelFile << "\n[Relationships]\n";
        gameMap.getCreatureRelationships()->writeToStream(levelFile, gameMap.getTurnNumber());
        levelFile << "[/Relationships]" << std::endl;

        std::vector<RelationshipCreatureState> states;
        const std::vector<Creature*>& creatures = gameMap.getCreatures();
        for(size_t i = 0; i < creatures.size(); ++i)
        {
            RelationshipCreatureState state;
            if(creatures[i]->getRelationshipState(state))
                states.push_back(state);
        }

        if(!states.empty())
        {
            levelFile << "\n[RelationshipState]\n";
            writeRelationshipCreatureStates(levelFile, states);
            levelFile << "[/RelationshipState]" << std::endl;
        }
    }

    // The raid registry and the running combat groups (nothing is written without a raid)
    gameMap.getCombatGroups().exportToStream(levelFile, isGameSave);

    // The raid of the level and, in a saved game, its running state (nothing is written without a raid)
    gameMap.getRaid().exportToStream(levelFile, isGameSave);

    // close() flushes the last buffer: a write error there shows only in the stream state after the close
    if (!SafeSave::closeWritten(levelFile)) {
        OD_LOG_WRN("Unexpected failure on file: " + fileName);
        return false;
    }

    return true;
}

//! \brief Lists supported level formats independently of the executable build suffix.
//! \brief Exposes optional campaign save metadata without changing campaign activity. The name and description of
//! the level are returned in the chosen language when the file holds language text references ("@<key>"); the lines of
//! the seats and the map size come from the language files.
bool getMapInfo(const std::string& fileName, LevelInfo& levelInfo)
{
    levelInfo = LevelInfo();
    // Prepare an invalid level reference
    std::stringstream levelFile;
    if(!Helper::readFile(fileName, levelFile,true))
        return false;

    std::string nextParam;
    // Read in the version number from the level file
    levelFile >> nextParam;
    if (!isSupportedVersionHeader(nextParam))
        return false;

    levelFile >> nextParam;
    if (nextParam != "[Info]")
        return false;

    std::stringstream mapInfo;

    // Read in the seats from the level file
    while (true)
    {
        if(!levelFile.good())
            return false;
        // Information can contain spaces. We need to use std::getline to get content
        std::getline(levelFile, nextParam);
        std::string param;
        if (nextParam == "[/Info]")
        {
            break;
        }

        if(levelInfo.mCampaignSave.importInfoLine(nextParam))
            continue;

        param = "Name\t";
        if (nextParam.compare(0, param.size(), param) == 0)
        {
            // The name may be a reference to a language text ("@level.<level>.name")
            levelInfo.mLevelName = LevelText::display(nextParam.substr(param.size()));
            mapInfo << levelInfo.mLevelName << std::endl << std::endl;
            continue;
        }

        param = "Description\t";
        if (nextParam.compare(0, param.size(), param) == 0)
        {
            // The description may be a reference to a language text ("@level.<level>.description")
            mapInfo << LevelText::display(nextParam.substr(param.size())) << std::endl << std::endl;
            continue;
        }

        if (nextParam == "Sandbox\t1")
        {
            levelInfo.mIsSandbox = true;
            continue;
        }

        param = "SandboxRealm\t";
        if (nextParam.compare(0, param.size(), param) == 0)
        {
            levelInfo.mSandboxRealm = nextParam.substr(param.size());
            continue;
        }

        param = "SandboxNext\t";
        if (nextParam.compare(0, param.size(), param) == 0)
        {
            levelInfo.mSandboxNext = nextParam.substr(param.size());
            continue;
        }

    }

    levelFile >> nextParam;
    if (nextParam != "[Seats]")
    {
        levelInfo.mLevelDescription = mapInfo.str();
        return true;
    }

    // Read in the seats from the level file
    int playerSeatNumber = 0;
    int AISeatNumber = 0;
    int seatConfigurable = 0;
    while (true)
    {
        if(!levelFile.good())
            return false;

        levelFile >> nextParam;
        if (nextParam == "[/Seats]")
            break;

        if (nextParam != "[Seat]")
            return false;

        while(true)
        {
            std::string line;
            std::getline(levelFile, line);
            std::stringstream ss(line);
            ss >> nextParam;
            if(nextParam == "[/Seat]")
                break;

            if(nextParam != "player")
                continue;

            // We get the player type
            ss >> nextParam;
            if (nextParam == Seat::PLAYER_TYPE_HUMAN)
                ++playerSeatNumber;
            else if (nextParam == Seat::PLAYER_TYPE_CHOICE)
                ++seatConfigurable;
            else if (nextParam == Seat::PLAYER_TYPE_AI)
                ++AISeatNumber;
        }
    }

    if (playerSeatNumber > 0 || AISeatNumber > 0)
    {
        std::string str;

        if (playerSeatNumber > 0)
            str += Translation::tr("ui.level.info.players", {{"count", Helper::toString(playerSeatNumber)}});
        if (AISeatNumber > 0)
        {
            if(!str.empty())
                str += " / ";

            str += Translation::tr("ui.level.info.ai", {{"count", Helper::toString(AISeatNumber)}});
        }
        if (seatConfigurable > 0)
        {
            if(!str.empty())
                str += " / ";

            str += Translation::tr("ui.level.info.configurable", {{"count", Helper::toString(seatConfigurable)}});
        }

        mapInfo << str << std::endl << std::endl;
    }

    // Read in the goals that are shared by all players, the first player to complete all these goals is the winner.
    levelFile >> nextParam;
    if (nextParam != "[Goals]")
    {
        levelInfo.mLevelDescription = mapInfo.str();
        return true;
    }

    while(true)
    {
        if(!levelFile.good())
            return false;

        levelFile >> nextParam;
        if (nextParam == "[/Goals]")
            break;
    }

    levelFile >> nextParam;
    if (nextParam != "[Tiles]")
    {
        levelInfo.mLevelDescription = mapInfo.str();
        return true;
    }

    // Load the map size on next two lines
    int mapSizeX = 0;
    int mapSizeY = 0;
    levelFile >> mapSizeX;
    levelFile >> mapSizeY;

    mapInfo << Translation::tr("ui.level.info.size", {{"x", Helper::toString(mapSizeX)}, {"y", Helper::toString(mapSizeY)}})
        << std::endl << std::endl;

    levelInfo.mLevelDescription = mapInfo.str();
    return true;
}

//! \brief Finds the map size of the last [Tiles] section, counts the seats and finds the highest seat id (0 without
//! seats); a size that is no number stays -1.
void getXandYandSeatsNumber(std::stringstream& ss,int& xx, int& yy, int& numberOfSeats, int& highestSeatId)
{
    numberOfSeats = 0;
    highestSeatId = 0;
    xx = -1;
    yy = -1;
    std::string nextParam;
    while(true)
    {
        if(!ss.good())
            break;
        ss >> nextParam;
        if (nextParam == "[Seat]")
        {
            numberOfSeats++;
            // The seat id follows the tag; a value that is no number reads as 0 and is left to the seat reader,
            // which refuses it, and a value too large for an int reads as the largest int, which the caller refuses
            std::string idParam;
            int seatId = 0;
            if((ss >> idParam) && (idParam == "seatId"))
            {
                if(!(ss >> seatId))
                    ss.clear();
                if(seatId > highestSeatId)
                    highestSeatId = seatId;
            }
        }
        else if (nextParam == "[Tiles]")
        {
        
            // A size that is not a number must stay invalid, the caller refuses it
            if(!(ss >> xx))
                xx = -1;
            if(!(ss >> yy))
                yy = -1;
        
        }
    }
    OD_ASSERT_TRUE_MSG( xx > 0 && yy > 0 , "Couldn't find mapSizeX and mapSizeY" );
}

} // Namespace MapHandler
