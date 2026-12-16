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

#include "network/ODServer.h"
#include "render/LoadingScreen.h"

#include "gamemap/LevelScript.h"
#include "gamemap/LevelScriptRunner.h"

#include "ai/KeeperAIType.h"
#include "ai/BaseAI.h"
#include "creaturemood/CreatureMood.h"
#include "entities/Creature.h"
#include "entities/CreatureMoodValues.h"
#include "game/CreatureAppearance.h"
#include "entities/CreatureDefinition.h"
#include "entities/GameEntityType.h"
#include "entities/MapLight.h"
#include "entities/MissileBoulder.h"
#include "entities/Tile.h"
#include "entities/Weapon.h"
#include "entities/ItemDefinition.h"
#include "entities/ItemBagEntity.h"
#include "giftboxes/GiftBoxItem.h"
#include "game/ItemDrops.h"
#include "game/Campaign.h"
#include "game/CombatGroupManager.h"
#include "game/HeartHealthRing.h"
#include "giftboxes/GiftBoxBonus.h"
#include "game/Player.h"
#include "game/RaidManager.h"
#include "game/CreaturePanelData.h"
#include "game/TrapProductionData.h"
#include "game/Skill.h"
#include "game/SkillManager.h"
#include "game/SkillType.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "gamemap/DraggableTileContainer.h"
#include "gamemap/MapHandler.h"
#include "modes/ConsoleCommands.h"
#include "network/ContentPackageCheck.h"
#include "network/CosmeticEvent.h"
#include "network/ODClient.h"
#include "network/ServerGuards.h"
#include "network/ServerMode.h"
#include "network/ServerNotification.h"
#include "rooms/Room.h"
#include "rooms/RoomCasino.h"
#include "rooms/RoomInfirmary.h"
#include "rooms/RoomMerchant.h"
#include "rooms/RoomAlchemyLab.h"
#include "rooms/RoomDungeonTemple.h"
#include "rooms/RoomGhostRoom.h"
#include "rooms/RoomHatchery.h"
#include "rooms/RoomManager.h"
#include "rooms/RoomPackages.h"
#include "rooms/RoomPortalWave.h"
#include "rooms/RoomSpa.h"
#include "rooms/RoomTavern.h"
#include "rooms/RoomWorkshop.h"
#include "rooms/RoomType.h"
#include "sound/KeeperLines.h"
#include "spells/Spell.h"
#include "spells/SpellManager.h"
#include "spells/SpellType.h"
#include "traps/Trap.h"
#include "traps/TrapType.h"
#include "traps/TrapManager.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LevelFileNameInput.h"
#include "utils/LogManager.h"
#include "utils/MasterServer.h"
#include "utils/ResourceManager.h"
#include "utils/RunLevelTest.h"
#include "utils/SafeSave.h"
#include "utils/EdgePlaces.h"
#include "utils/Translation.h"
#include "ODApplication.h"

#include <SFML/Network.hpp>
#include <SFML/System.hpp>

#include <chrono>
#include <algorithm>
#include <functional>
#include <vector>

#include <boost/algorithm/string/join.hpp>
#include <boost/date_time/posix_time/posix_time.hpp>
#include <boost/filesystem.hpp>
#include <boost/lexical_cast.hpp>


//! \brief Number of tiles of a 5x5 dungeon heart (3x3 core and treasury ring)
const uint32_t HEART_TILES_PER_LEVEL = 25;
const std::string SAVEGAME_SKIRMISH_PREFIX = "SK-";
const std::string SAVEGAME_MULTIPLAYER_PREFIX = "MP-";
static const double MASTER_SERVER_UPDATE_PERIOD_MS = 30000.0;
static const int32_t MASTER_SERVER_STATUS_PENDING = 0;
static const int32_t MASTER_SERVER_STATUS_STARTED = 1;
static const int32_t MASTER_SERVER_STATUS_FINISHED = 2;

namespace
{
    //! \brief Sends a complete allied roster independent of the client's map visibility.
    void notifyDungeonbookRoster(GameMap* gameMap, Player* player)
    {
        if(player == nullptr)
            return;
        Seat* seat = player->getSeat();
        if(seat == nullptr || !player->getIsHuman())
            return;
        std::vector<Creature*> creatures;
        // Only living creatures of allied players belong in the book, including those outside vision.
        for(Creature* creature : gameMap->getCreatures())
        {
            const Seat* owner = creature->getSeat();
            if(owner != nullptr && owner->getPlayer() != nullptr && seat->isAlliedSeat(owner) && creature->isAlive())
                creatures.push_back(creature);
        }
        ServerNotification* notification = new ServerNotification(ServerNotificationType::dungeonbookRoster, player);
        notification->mPacket << static_cast<uint32_t>(creatures.size());
        for(Creature* creature : creatures)
        {
            const Seat* owner = creature->getSeat();
            const Player* keeper = owner->getPlayer();
            // A text reference (a seat without player, a computer player) is shown in the language of each client
            const std::string keeperName = keeper == nullptr ?
                Translation::makeReference("ui.player.seat", {{"seat", std::to_string(owner->getId())}}) : keeper->getNick();
            const uint32_t moodBits = creature->getOverlayMoodValue();
            const bool unhappy = (moodBits & (CreatureMoodValues::Hungry | CreatureMoodValues::Tired)) != 0 ||
                static_cast<int32_t>(creature->getMoodValue()) >= static_cast<int32_t>(CreatureMoodLevel::Upset);
            // Keep the game values but omit the developer-only debug section of the statistics text.
            std::string stats = creature->getStatsText(owner);
            const std::string debugTitle = "[font='MedievalSharp-10'][colour='FFF2C860']\nDebugging information";
            const std::string::size_type debug = stats.find(debugTitle);
            if(debug != std::string::npos)
            {
                const std::string::size_type mood = stats.find("\n" + Creature::statsLabel("mood") + ": ", debug);
                stats.erase(debug, mood == std::string::npos ? std::string::npos : mood - debug);
            }
            // Rounded to two decimals like the other values of the statistics text (owner decision 830); the labels
            // are text references that each client shows in its own language (Creature::statsLabel)
            stats += Creature::statsLabel("attack_rating") + ": " +
                Creature::formatRoundedNumber(creature->getAttackRating()) + "\n";
            stats += Creature::statsLabel("defense_rating") + ": " +
                Creature::formatRoundedNumber(creature->getDefenseRating()) + "\n";
            stats += Creature::statsLabel("damage_per_second") + ": " +
                Creature::formatRoundedNumber(creature->getRawDamagePerSecond()) + "\n";
            stats += Creature::statsLabel("sight_radius") + ": " + Helper::toString(creature->getTileSightRadius()) + "\n";
            stats += Creature::statsLabel("skill_points") + ": " + Helper::toString(creature->getSkillPointsEarned()) +
                " / " + Helper::toString(creature->getSkillPointsSpent()) + "\n";
            notification->mPacket << creature->getName() << creature->getDefinition()->getClassName() << keeperName
                << CreatureAppearanceLogic::toToken(creature->getAppearance())
                << stats << static_cast<uint32_t>(creature->getLevel())
                << creature->getStrength() << creature->getDexterity() << creature->getLife() << creature->getMana()
                << creature->getSkillListText() << creature->getEquipmentText() << creature->getSkillPathText()
                << creature->getCritChance() << creature->getAttackRating() << creature->getDefenseRating()
                << creature->getPhysicalDefense() << creature->getMagicalDefense()
                << creature->getElementDefense() << creature->getDefinition()->isWorker() << creature->getDefinition()->isChampion() << unhappy;
        }
        ODServer::getSingleton().queueServerNotification(notification);
    }

    //! \brief Collects owner-only managed rooms (the portals included, without a status dot) and aggregates their
    //! physical availability every turn.
    std::array<RoomManagerEntry, 9> countRoomManagerEntries(GameMap* gameMap, Seat* seat)
    {
        std::array<RoomManagerEntry, 9> entries = emptyRoomManagerEntries();
        for(RoomManagerEntry& entry : entries)
        {
            const std::vector<Room*> rooms = gameMap->getRoomsByTypeAndSeat(entry.type, seat);
            entry.count = static_cast<uint32_t>(rooms.size());
            bool freePlace = false;
            for(Room* room : rooms)
            {
                switch(entry.type)
                {
                    case RoomType::tavern: freePlace = static_cast<RoomTavern*>(room)->hasRoomManagerPlace() || freePlace; break;
                    case RoomType::spa: freePlace = static_cast<RoomSpa*>(room)->hasRoomManagerPlace() || freePlace; break;
                    case RoomType::infirmary: freePlace = static_cast<RoomInfirmary*>(room)->hasRoomManagerPlace() || freePlace; break;
                    case RoomType::casino: freePlace = static_cast<RoomCasino*>(room)->hasRoomManagerPlace() || freePlace; break;
                    case RoomType::alchemyLab:
                    {
                        const RoomManagerDot dot = static_cast<RoomAlchemyLab*>(room)->getRoomManagerDot();
                        if(static_cast<uint32_t>(dot) > static_cast<uint32_t>(entry.dot)) entry.dot = dot;
                        break;
                    }
                    case RoomType::workshop:
                        if(static_cast<RoomWorkshop*>(room)->getRoomManagerDot() == RoomManagerDot::red) entry.dot = RoomManagerDot::red;
                        break;
                    default: break;
                }
            }
            if(entry.type == RoomType::tavern || entry.type == RoomType::spa || entry.type == RoomType::infirmary || entry.type == RoomType::casino)
                entry.dot = freePlace ? RoomManagerDot::green : RoomManagerDot::red;
        }
        return entries;
    }

    //! \brief Sends the current patients of all owned infirmaries and their remaining healing time.
    void notifyInfirmaryWindow(GameMap* gameMap, Player* player)
    {
        Seat* seat = player->getSeat();
        if(seat == nullptr || !player->getIsHuman())
            return;
        std::vector<Creature*> patients;
        const std::vector<Room*> rooms = gameMap->getRoomsByTypeAndSeat(RoomType::infirmary, seat);
        for(Room* room : rooms)
        {
            const RoomInfirmary* infirmary = static_cast<const RoomInfirmary*>(room);
            for(const std::pair<const size_t, RoomInfirmary::PatientInfo>& patient : infirmary->getPatients())
                if(patient.second.creature != nullptr)
                    patients.push_back(patient.second.creature);
        }
        ServerNotification* notification = new ServerNotification(ServerNotificationType::infirmaryWindow, player);
        notification->mPacket << seat->getInfirmaryPayer() << seat->getInfirmaryThreshold() << seat->getInfirmaryHealOn()
            << static_cast<uint32_t>(patients.size());
        const double fullSeconds = SkillManager::getResearchValue(seat, SkillType::roomInfirmary,
            ConfigManager::getSingleton().getRoomConfigDouble("InfirmaryFullHealSeconds"), ResearchEffect::HealTime);
        double mana = seat->getMana();
        for(Creature* creature : patients)
        {
            const double maxHp = creature->getMaxHp();
            const double hpLeft = std::max(0.0, maxHp * seat->getInfirmaryThreshold() / 100.0 - creature->getHP());
            const double gain = std::min(maxHp - creature->getHP(), maxHp / (fullSeconds * ODApplication::turnsPerSecond));
            const double cost = ConfigManager::getSingleton().getRoomConfigDouble("InfirmaryManaPerWage") *
                creature->getDefinition()->getFee(creature->getLevel()) * gain / maxHp;
            const bool paused = !seat->getInfirmaryHealOn() || mana < cost;
            if(!paused)
                mana -= cost;
            const double remaining = paused ? -1.0 : fullSeconds * hpLeft / maxHp;
            notification->mPacket << creature->getName() << creature->getDefinition()->getClassName()
                << creature->getDefinition()->isWorker() << creature->getHP() << maxHp << remaining;
        }
        ODServer::getSingleton().queueServerNotification(notification);
    }

    //! \brief Returns the tavern of the player on a tile, nullptr if there is none or the tavern belongs to
    //! another seat (only the owner may look at or change a tavern).
    //! \param gameMap The server map.
    //! \param player The player that asked.
    //! \param xx The x coordinate of a tile of the tavern.
    //! \param yy The y coordinate of a tile of the tavern.
    RoomTavern* getOwnedTavern(GameMap* gameMap, Player* player, int xx, int yy)
    {
        Tile* tile = gameMap->getTile(xx, yy);
        if(tile == nullptr)
            return nullptr;

        Room* room = tile->getCoveringRoom();
        if((room == nullptr) || (room->getType() != RoomType::tavern))
            return nullptr;

        if(room->getSeat() != player->getSeat())
            return nullptr;

        return static_cast<RoomTavern*>(room);
    }

    //! \brief Returns the lava spa of the player on a tile, nullptr if there is none or the spa belongs to
    //! another seat (only the owner may look at or change a spa).
    //! \param gameMap The server map.
    //! \param player The player that asked.
    //! \param xx The x coordinate of a tile of the spa.
    //! \param yy The y coordinate of a tile of the spa.
    RoomSpa* getOwnedSpa(GameMap* gameMap, Player* player, int xx, int yy)
    {
        Tile* tile = gameMap->getTile(xx, yy);
        if(tile == nullptr)
            return nullptr;

        Room* room = tile->getCoveringRoom();
        if((room == nullptr) || (room->getType() != RoomType::spa))
            return nullptr;

        if(room->getSeat() != player->getSeat())
            return nullptr;

        return static_cast<RoomSpa*>(room);
    }

    //! \brief Tells a human player about the health of its dungeon heart when the fraction changed
    //! by at least one percentage point since the last message, when the heart is destroyed,
    //! and once when the game starts or is loaded (nothing was sent to this client yet). A drop
    //! since the last message means the heart is under attack. A change of the whole HP alone
    //! (healing) is sent at most once per second. While the bosses of the seat hide the heart (boss room variant A),
    //! their health is sent in place of the heart's (RoomDungeonTemple::getShownHealth).
    void notifyHeartHealth(GameMap* gameMap, ODSocketClient* sock, Player* player)
    {
        if(!player->getIsHuman() || player->getSeat() == nullptr)
            return;

        Room* heart = nullptr;
        for(Room* room : gameMap->getRooms())
        {
            if(room->getType() == RoomType::dungeonTemple && room->getSeat() == player->getSeat())
            {
                heart = room;
                break;
            }
        }
        if(heart == nullptr)
            return;

        RoomDungeonTemple* temple = static_cast<RoomDungeonTemple*>(heart);
        const BossRules::Health shown = temple->getShownHealth();
        const float fraction = static_cast<float>(BossRules::healthFraction(shown));
        const double heartHP = std::floor(shown.mHP);
        const float lastSent = sock->getHeartHealthSent();
        // The ring only needs a message per percentage point (or on destruction), the tooltip shows
        // the exact HP: a message that only carries a new whole HP is sent at most once per second
        const int64_t turn = gameMap->getTurnNumber();
        const bool hpDue = heartHP != sock->getHeartHPSent()
            && HeartHealthRing::isHpMessageDue(turn - sock->getHeartMessageTurn(), ODApplication::turnsPerSecond);
        if(!HeartHealthRing::shouldNotify(lastSent, fraction) && !hpDue)
            return;

        const bool underAttack = lastSent >= 0.0f && fraction < lastSent;
        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::heartHealth, player);
        serverNotification->mPacket << fraction << underAttack << heartHP << shown.mMaxHP;
        ODServer::getSingleton().queueServerNotification(serverNotification);
        sock->setHeartHealthSent(fraction);
        sock->setHeartHPSent(heartHP);
        sock->setHeartMessageTurn(turn);
    }

    //! \brief Tells a human player in which step (HeartHealthStages) the health of every dungeon heart is
    //! that it sees, so the clients can let a foreign heart beat faster when it is hurt. Own and allied
    //! hearts count as seen. A step is sent when it changes and again when the heart comes into view
    //! (the entry of a heart out of view is dropped). Cosmetic only: the exact health is never sent.
    void notifyHeartStages(GameMap* gameMap, ODSocketClient* sock, Player* player)
    {
        if(!player->getIsHuman() || player->getSeat() == nullptr || !sock->supportsCosmeticEvents()
           || !ConfigManager::getSingleton().getHeartHealthStageEvents())
            return;

        const int32_t stages = ConfigManager::getSingleton().getHeartHealthStages();
        std::map<int32_t, int32_t>& sent = sock->getHeartStagesSent();
        Seat* ownSeat = player->getSeat();
        for(Room* room : gameMap->getRooms())
        {
            if(room->getType() != RoomType::dungeonTemple || room->getSeat() == nullptr)
                continue;

            RoomDungeonTemple* temple = static_cast<RoomDungeonTemple*>(room);
            Tile* heartTile = temple->getHeartTile();
            if(heartTile == nullptr)
                continue;

            Seat* heartSeat = room->getSeat();
            const int32_t seatId = heartSeat->getId();
            const bool seen = (heartSeat == ownSeat) || ownSeat->isAlliedSeat(heartSeat)
                || ownSeat->hasVisionOnTile(heartTile);
            std::map<int32_t, int32_t>::iterator it = sent.find(seatId);
            if(!seen)
            {
                if(it != sent.end())
                    sent.erase(it);
                continue;
            }

            const int32_t stage = HeartHealthRing::healthStage(
                static_cast<float>(temple->getHeartHealthFraction()), stages);
            if((it != sent.end()) && (it->second == stage))
                continue;

            sent[seatId] = stage;
            CosmeticEvent event(CosmeticEventType::heartHealthStage);
            event.mValue = seatId;
            event.mValue2 = stage;
            event.mText = Helper::toString(stages);
            event.mPosition = Ogre::Vector3(static_cast<Ogre::Real>(heartTile->getX()),
                static_cast<Ogre::Real>(heartTile->getY()), 0.0f);
            ODServer::getSingleton().sendCosmeticEvent(player, event);
        }
    }

    //! \brief Sends a human player the grain of every hatchery that has just come into its sight (a hatchery is
    //! remembered per client while it is seen). So a newly seen hatchery shows its real grain at once, also for a keeper
    //! who joins or a game that was loaded (the remembered set of a new client is empty). Cosmetic only.
    void notifyHatcheryGrainSeen(GameMap* gameMap, ODSocketClient* sock, Player* player)
    {
        if(!player->getIsHuman() || player->getSeat() == nullptr || !sock->supportsCosmeticEvents())
            return;

        std::set<std::string>& seen = sock->getGrainSeen();
        Seat* ownSeat = player->getSeat();
        for(Room* room : gameMap->getRooms())
        {
            if(room->getType() != RoomType::hatchery)
                continue;

            RoomHatchery* hatchery = static_cast<RoomHatchery*>(room);
            std::set<std::string>::iterator it = seen.find(room->getName());
            if(!hatchery->isSeenBy(ownSeat))
            {
                if(it != seen.end())
                    seen.erase(it);
                continue;
            }

            if(it != seen.end())
                continue;

            seen.insert(room->getName());
            hatchery->sendGrainTo(player);
        }
    }

    //! \brief Tells a human player the dirt of the floor tiles and rooms it sees (cosmetic event tileDirt): what changed
    //! after DirtSyncTurns, everything in sight every DirtResyncTurns and at once for a keeper who joins, loads or gains
    //! sight. Cosmetic only.
    void notifyTileDirt(GameMap* gameMap, ODSocketClient* sock, Player* player)
    {
        if(!player->getIsHuman() || player->getSeat() == nullptr || !sock->supportsCosmeticEvents())
            return;

        TileDirtSync& sync = gameMap->getTileDirtSync();
        sync.refresh(gameMap);
        CosmeticEvent event;
        if(sync.buildEvent(gameMap, player->getSeat(), sock->getDirtSent(), event))
            ODServer::getSingleton().sendCosmeticEvent(player, event);
    }

    //! \brief Gives a creature the level the editor asked for. Levelling raises the maximum
    //! HP without healing, which is what we want in game but not here: a creature placed in
    //! a level is expected to start it in full health.
    void setEditorCreatureLevel(Creature& creature, uint32_t level)
    {
        if(level < 1)
            level = 1;

        creature.setLevel(level);
        creature.setHP(creature.getMaxHp());
    }

    //! \brief Finds the wave portal the editor is talking about. The editor names it by one of
    //! its tiles: a client has no rooms of its own, only the tiles it was told about.
    RoomPortalWave* getWavePortalOnTile(Tile* tile)
    {
        if(tile == nullptr)
            return nullptr;

        Room* room = tile->getCoveringRoom();
        if(room == nullptr)
            return nullptr;

        if(room->getType() != RoomType::portalWave)
            return nullptr;

        return static_cast<RoomPortalWave*>(room);
    }

    //! \brief One seat of a seatConfigurationRefresh message, read and checked before it is applied.
    struct SeatConfigurationEntry
    {
        //! \brief Creates an entry with nothing chosen.
        SeatConfigurationEntry() :
            mSeat(nullptr),
            mFactionIndex(-1),
            mPlayerId(-1),
            mTeamId(-1)
        {}

        Seat* mSeat;
        int32_t mFactionIndex;
        int32_t mPlayerId;
        int32_t mTeamId;
    };

    //! \brief Returns true if the socket finished the handshake and its player has a seat, i.e. it takes part in
    //! the running game or editor. Rejected sockets and sockets still in the handshake do not.
    bool isPlayingClient(ODSocketClient* client)
    {
        if(client == nullptr)
            return false;
        Player* player = client->getPlayer();
        return ServerGuards::isCommandAllowed(ServerGuards::CommandRequirement::seat, client->getState(),
            player != nullptr, (player != nullptr) && (player->getSeat() != nullptr));
    }
}

template<> ODServer* Ogre::Singleton<ODServer>::msSingleton = nullptr;

ODServer::ODServer() :
    mUniqueNumberPlayer(0),
    mServerMode(ServerMode::ModeNone),
    mServerState(ServerState::StateNone),
    mGameMap(new GameMap(true)),
    mDraggableTileContainer(nullptr),
    mSeatsConfigured(false),
    mPlayerConfig(nullptr),
    mEditOfficialLevels(false),
    mConsoleInterface(std::bind(&ODServer::printConsoleMsg, this, std::placeholders::_1)),
    mMasterServerGameStatusUpdateTime(0)
{
    ConsoleCommands::addConsoleCommands(mConsoleInterface);
}

//! \brief Joins the server thread before freeing its map, including during client startup failure.
ODServer::~ODServer()
{
    if(mThread != nullptr)
        stopServer();
    delete mGameMap;
}

//! \brief Shows the loading picture while synchronously reading the level and starting the server.
//! \brief Restores campaign save context before configuring players and their campaign effects.
//! Load tests without an explicit port listen on an OS-assigned port.
//! \brief Refuses a shipped level in the editor without the hidden option and a changed shipped level (always in
//! multiplayer).
bool ODServer::startServer(const std::string& creator, const std::string& levelFilename, ServerMode mode, bool useMasterServer,
    bool relationships)
{
    OD_LOG_INF("Asked to launch server with levelFilename=" + levelFilename);

    mSeatsConfigured = false;
    mDisconnectedPlayers.clear();
    mMasterServerGameId.clear();
    mMasterServerGameStatusUpdateTime = 0.0;
    mPlayerConfig = nullptr;

    // Start the server socket listener as well as the server socket thread
    if (isConnected())
    {
        OD_LOG_INF("Couldn't start server: The server is already connected");
        return false;
    }
    if ((ODClient::getSingletonPtr() != nullptr) &&
        ODClient::getSingleton().isConnected())
    {
        OD_LOG_INF("Couldn't start server: The client is already connected");
        return false;
    }

    // The editor opens a shipped level only with the hidden option (the editor saves follow the same option)
    mEditOfficialLevels = MapHandler::isEditOfficialLevelsEnabled();
    if(mode == ServerMode::ModeEditor)
    {
        std::string refusal;
        if(!MapHandler::checkEditorMayOpen(levelFilename, refusal))
        {
            OD_LOG_ERR("Couldn't start the editor: " + refusal);
            return false;
        }
    }

    LoadingScreen loading;

    // Read in the map. The map loading should be happen here and not in the server thread to
    // make sure it is valid before launching the server.
    mServerMode = mode;
    mServerState = ServerState::StateConfiguration;
    mUniqueNumberPlayer = 0;
    GameMap* gameMap = mGameMap;
    // A changed shipped level is always rejected in multiplayer; a developer build loads it in the other modes
    if (!gameMap->loadLevel(levelFilename, mode == ServerMode::ModeGameMultiPlayer))
    {
        mServerMode = ServerMode::ModeNone;
        mServerState = ServerState::StateNone;
        OD_LOG_ERR("Couldn't start server. The level file can't be loaded: " + levelFilename + ", cause: " + MapHandler::getLastLoadError());
        stopServer();
        return false;
    }
    LoadingScreen::loadStepDone(LoadingScreen::LOAD_LEVEL_READ);

    if(mode == ServerMode::ModeGameLoaded)
    {
        LevelInfo info;
        Campaign& campaign = Campaign::getSingleton();
        if(MapHandler::loadCampaignProgress() && MapHandler::getMapInfo(levelFilename, info))
            campaign.restoreSavedLevel(info.mCampaignSave, levelFilename);
        else
            campaign.stopCampaign();
    }

    // The relationships option comes from the game setup, a saved game brings its own setting
    if(mode == ServerMode::ModeEditor)
        gameMap->setRelationshipsEnabled(false);
    else if(mode != ServerMode::ModeGameLoaded)
        gameMap->setRelationshipsEnabled(relationships);

    // Level files must carry 5x5 hearts. Only savegames (and the editor, to fix old maps) may still
    // contain an older 3x3 heart.
    if((mode != ServerMode::ModeGameLoaded) && (mode != ServerMode::ModeEditor))
    {
        for(Room* room : gameMap->getRoomsByType(RoomType::dungeonTemple))
        {
            if(room->numCoveredTiles() == HEART_TILES_PER_LEVEL)
                continue;

            OD_LOG_ERR("Level " + levelFilename + " rejected: heart " + room->getName() + " covers "
                + Helper::toString(room->numCoveredTiles()) + " tiles, a level heart must be 5x5 ("
                + Helper::toString(HEART_TILES_PER_LEVEL) + " tiles)");
            mServerMode = ServerMode::ModeNone;
            mServerState = ServerState::StateNone;
            stopServer();
            return false;
        }
    }

    // Listen on the specified port, or let the OS choose one at bind time for load tests without an override.
    int32_t port = getNetworkPort();
    if(RunLevelTest::isActive() && ResourceManager::getSingleton().getForcedNetworkPort() == -1)
        port = sf::Socket::AnyPort;
    if (!createServer(port))
    {
        mServerMode = ServerMode::ModeNone;
        mServerState = ServerState::StateNone;
        OD_LOG_ERR("Server could not create server socket!");
        stopServer();
        return false;
    }
    LoadingScreen::loadStepDone(LoadingScreen::LOAD_SERVER_LISTENING);
    int mId = 0 ;
    for(Seat* seat : gameMap->getSeats())
    {
        // The rogue seat has no client to tell, sending to its player logged an error at every level start
        if(seat->isRogueSeat())
            continue;

        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::restoreEverVisitedTiles, seat->getPlayer());

        mId = seat->getId();
        int nbTiles = 0;
        for(int xx = 0 ; xx < gameMap->getMapSizeX(); ++xx)
            for(int yy = 0 ; yy < gameMap->getMapSizeY(); ++yy)
                if(gameMap->everVisitedFlagPool[xx][yy][mId])
                    ++nbTiles;

        serverNotification->mPacket << nbTiles;

        for(int xx = 0 ; xx < gameMap->getMapSizeX(); ++xx)
            for(int yy = 0 ; yy < gameMap->getMapSizeY(); ++yy)
                if(gameMap->everVisitedFlagPool[xx][yy][mId])
                {
                    serverNotification->mPacket << xx;
                    serverNotification->mPacket << yy;        
                }
        ODServer::getSingleton().queueServerNotification(serverNotification);


    }
    // We configure what is fixed (fixed AI, faction or team). While iterating seats, we keep in mind if there is
    // at least a human only seat. If yes, we configure all player type choosable to AI. If not, we configure all player
    // type choosable to AI except the first one.
    uint32_t nbSeatsHuman = 0;
    const std::vector<std::string>& factions = ConfigManager::getSingleton().getFactions();
    for(Seat* seat : gameMap->getSeats())
    {
        if(seat->isRogueSeat())
            continue;

        // Player faction
        if(seat->getFaction().compare(Seat::PLAYER_FACTION_CHOICE) != 0)
        {
            uint32_t cptFaction = 0;
            for(const std::string& faction : factions)
            {
                if(seat->getFaction().compare(faction) == 0)
                    break;

                ++cptFaction;
            }
            // If the faction is not found, we set it to the first defined
            if(cptFaction >= factions.size())
                cptFaction = 0;

            seat->setConfigFactionIndex(cptFaction);
        }

        // Player type
        if(seat->getPlayerType().compare(Seat::PLAYER_TYPE_INACTIVE) == 0)
            seat->setConfigPlayerId(Seat::PLAYER_TYPE_INACTIVE_ID);
        else if(seat->getPlayerType().compare(Seat::PLAYER_TYPE_AI) == 0)
        {
            // In the campaign the AI level is the difficulty chosen for the campaign
            KeeperAIType aiType = KeeperAIType::normal;
            if((mode == ServerMode::ModeGameLoaded) && Campaign::getSingleton().isActive())
                aiType = static_cast<KeeperAIType>(Campaign::getSingleton().getLevelDifficulty());
            else if(seat->getAiLevel() != KeeperAIType::nbAI)
                aiType = seat->getAiLevel();
            else if(Campaign::getSingleton().isActive())
                aiType = static_cast<KeeperAIType>(Campaign::getSingleton().getLevelDifficulty());
            seat->setConfigPlayerId(Seat::aITypeToPlayerId(aiType));
        }
        else if(seat->getPlayerType().compare(Seat::PLAYER_TYPE_HUMAN) == 0)
            ++nbSeatsHuman;

        // Player team
        const std::vector<int>& availableTeamIds = seat->getAvailableTeamIds();
        if(availableTeamIds.size() == 1)
        {
            seat->setConfigTeamId(availableTeamIds.front());
        }
    }

    if(useMasterServer)
    {
        LevelInfo info;
        if(!MapHandler::getMapInfo(levelFilename, info))
        {
            // Text references, which the join list of every client shows in its own language
            info.mLevelName = Translation::makeReference("ui.level.no_name");
            info.mLevelDescription = Translation::makeReference("ui.level.no_description");
        }

        const std::string& label = info.mLevelName;
        const std::string& descr = info.mLevelDescription;
        std::string uuid;
        if(!MasterServer::registerGame(ODApplication::VERSION, creator, port, label, descr, uuid))
        {
            OD_LOG_ERR("Could not register the game in the master server !!!");
            stopServer();
            return false;
        }

        mMasterServerGameId = uuid;
    }

    // In single player, we use a default value for seats that can be chosen
    if(mServerMode != ServerMode::ModeGameSinglePlayer)
    {
        loading.continueLoading();
        return true;
    }

    for(Seat* seat : gameMap->getSeats())
    {
        if(seat->isRogueSeat())
            continue;

        // Player faction to the first one defined
        if(seat->getFaction().compare(Seat::PLAYER_FACTION_CHOICE) == 0)
            seat->setConfigFactionIndex(0);

        // Player type to AI
        if(seat->getPlayerType().compare(Seat::PLAYER_TYPE_CHOICE) == 0)
        {
            // We set default AI value
            if(nbSeatsHuman == 0)
                ++nbSeatsHuman;
            else
                seat->setConfigPlayerId(Seat::aITypeToPlayerId(KeeperAIType::normal));
        }

        // Player team to first one available
        const std::vector<int>& availableTeamIds = seat->getAvailableTeamIds();
        if(availableTeamIds.size() > 1)
            seat->setConfigTeamId(availableTeamIds.front());
    }

    loading.continueLoading();
    return true;
}

void ODServer::queueServerNotification(ServerNotification* n)
{
    if ((n == nullptr) || (!isConnected()))
    {
        delete n;
        return;
    }
    mServerNotificationQueue.push_back(n);
}

void ODServer::sendAsyncMsg(ServerNotification& notif)
{
    sendMsg(notif.mConcernedPlayer, notif.mPacket);
}

void ODServer::sendMsg(Player* player, ODPacket& packet)
{
    if(player == nullptr)
    {
        // If player is nullptr, we send the message to every connected player
        for (ODSocketClient* client : mSockClients)
            client->send(packet);

        return;
    }

    ODSocketClient* client = getClientFromPlayer(player);
    if((client == nullptr) &&
       (std::find(mDisconnectedPlayers.begin(), mDisconnectedPlayers.end(), player) == mDisconnectedPlayers.end()))
    {
        ServerNotificationType type;
        OD_ASSERT_TRUE(packet >> type);
        OD_ASSERT_TRUE_MSG(client != nullptr, "player=" + player->getNick()
            + ", ServerNotificationType=" + ServerNotification::typeString(type));
        return;
    }

    if(client != nullptr)
        client->send(packet);
}

void ODServer::handleConsoleCommand(Player* player, GameMap* gameMap, const std::vector<std::string>& args)
{
    if(args.empty())
    {
        OD_LOG_WRN("Invalid empty console command");
        return;
    }

    if(mConsoleInterface.tryExecuteServerCommand(args, *gameMap) != Command::Result::SUCCESS)
    {
        std::string msg = "Cannot execute console command";
        for(const std::string& str : args)
        {
            msg += " " + str;
        }
        OD_LOG_WRN(msg);
        return;
    }

    // We notify all players that a console command has been executed
    ServerNotification *serverNotification = new ServerNotification(
        ServerNotificationType::chatServer, nullptr);

    const std::string msg = Translation::makeReference("msg.console.launched", {{"command", args[0]}});
    serverNotification->mPacket << msg << EventShortNoticeType::genericGameInfo;
    ODServer::getSingleton().queueServerNotification(serverNotification);
}

//! \brief Starts a synchronized turn and sends the current player and subscribed room state.
//! \brief Advances the server turn and sends each player notifications with private item data masked.
//! \brief Advances the server turn and sends updates to subscribed clients.
void ODServer::startNewTurn(double timeSinceLastTurn)
{
    GameMap* gameMap = mGameMap;
    int64_t turn = gameMap->getTurnNumber();

    // We wait until every client acknowledge the turn to start the next one. This way, we ensure
    // synchronisation is not too bad
    // A socket without a player or a seat (rejected at the seat configuration, or still in the handshake) cannot
    // acknowledge turns and does not hold the others.
    for (ODSocketClient* client : mSockClients)
    {
        if(!isPlayingClient(client))
            continue;
        if(client->getLastTurnAck() != turn)
            return;
    }

    gameMap->setTurnNumber(++turn);

    ServerNotification* serverNotification = new ServerNotification(
        ServerNotificationType::turnStarted, nullptr);
    serverNotification->mPacket << turn;
    queueServerNotification(serverNotification);

    if(mServerMode == ServerMode::ModeEditor){
        gameMap->updateVisibleEntities();
        if(mDraggableTileContainer != nullptr)
            mDraggableTileContainer->updateVisibleEntities(NodeType::MDTC_NODE);
    }
    gameMap->updateAnimations(timeSinceLastTurn);

    // We notify the clients about what they got
    for (ODSocketClient* sock : mSockClients)
    {
        // Rejected sockets and sockets still in the handshake have no player or seat to notify
        if(!isPlayingClient(sock))
            continue;
        Player* player = sock->getPlayer();
        // For now, only the player whose seat changed is notified. If we need it, we could send the event to every player
        // so that they can see how far from the goals the other players are
        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::refreshPlayerSeat, player);
        std::string goals = gameMap->getGoalsStringForPlayer(player);
        Seat* seat = player->getSeat();
        std::array<uint32_t, 6> workerCounts{{0, 0, 0, 0, 0, 0}};
        uint32_t livingWorkers = 0;
        for(Creature* worker : gameMap->getCreaturesBySeat(seat))
        {
            if(!worker->getDefinition()->isWorker()) continue;
            ++livingWorkers;
            uint32_t job = static_cast<uint32_t>(worker->getWorkerJob());
            if(job < workerCounts.size()) ++workerCounts[job];
        }
        uint64_t configuredFixed = 0;
        for(uint32_t fixed : seat->getWorkerJobSettings().fixed) configuredFixed += fixed;
        seat->setWorkerJobCounts(configuredFixed < livingWorkers ? livingWorkers - static_cast<uint32_t>(configuredFixed) : 0, workerCounts);
        seat->setRoomManagerEntries(countRoomManagerEntries(gameMap, seat));
        // The groups of the keeper go to its client with the seat update (combat system K2, shown by K3)
        seat->setCombatGroupsView(gameMap->getCombatGroups().buildView(*seat));
        seat->exportToPacketForUpdate(serverNotification->mPacket);
        serverNotification->mPacket << goals;
        ODServer::getSingleton().queueServerNotification(serverNotification);

        notifyHeartHealth(gameMap, sock, player);
        notifyHeartStages(gameMap, sock, player);
        notifyHatcheryGrainSeen(gameMap, sock, player);
        notifyTileDirt(gameMap, sock, player);
        if(sock->getDungeonbookRosterOpen())
            notifyDungeonbookRoster(gameMap, player);

        if(sock->getInfirmaryWindowOpen())
            notifyInfirmaryWindow(gameMap, player);

        // A client that joined or loaded gets the current relationship tiers once
        if(!sock->getRelationshipsSynced())
        {
            sock->setRelationshipsSynced(true);
            gameMap->sendRelationshipTiers(seat);
        }

        // A client that joined or loaded gets the whole list of wall torches again
        if(!sock->getWallTorchesSynced())
        {
            sock->setWallTorchesSynced(true);
            gameMap->resetWallTorchesSent(seat);
        }

        // A client that joined or loaded gets the nest places of the hatcheries once
        if(!sock->getNestsSynced())
        {
            sock->setNestsSynced(true);
            for(Room* room : gameMap->getRoomsByType(RoomType::hatchery))
                static_cast<RoomHatchery*>(room)->sendNestPlaces(player);
        }

        // Here, the creature list is pulled. It could be possible that the creature dies before the stat window is
        // closed. So, if we cannot find the creature, we just erase it.
        std::vector<std::string>& creatures = mCreaturesInfoWanted[sock];
        std::vector<std::string>::iterator itCreatures = creatures.begin();
        while(itCreatures != creatures.end())
        {
            std::string& name = *itCreatures;
            Creature* creature = gameMap->getCreature(name);
            if(creature == nullptr)
                itCreatures = creatures.erase(itCreatures);
            else
            {
                std::string creatureInfos = creature->getStatsText(player->getSeat());

                ServerNotification *serverNotification = new ServerNotification(
                    ServerNotificationType::notifyCreatureInfo, player);
                serverNotification->mPacket << name << creatureInfos;
                ODServer::getSingleton().queueServerNotification(serverNotification);

                ++itCreatures;
            }
        }
        std::vector<std::pair<int,int>>& tiles = mTilesInfoWanted[sock];        
        for(std::pair<int,int>& tile_pair : tiles)
        {
            Tile *tile = gameMap->getTile(tile_pair.first, tile_pair.second);
            if( tile !=nullptr)
            {
                std::string tileInfos = tile->getStatsText();
                
                ServerNotification *serverNotification = new ServerNotification(
                    ServerNotificationType::notifyTileInfo, player);
                serverNotification->mPacket << tile_pair.first <<  tile_pair.second << tileInfos;
                ODServer::getSingleton().queueServerNotification(serverNotification);                


            }
        }
    }

    gameMap->updateVisibleEntities();
    if(mDraggableTileContainer != nullptr)
        mDraggableTileContainer->updateVisibleEntities(NodeType::MDTC_NODE);    
    switch(mServerMode)
    {
        case ServerMode::ModeGameSinglePlayer:
        case ServerMode::ModeGameMultiPlayer:
        case ServerMode::ModeGameLoaded:
        {
            std::chrono::steady_clock::time_point turnStart = std::chrono::steady_clock::now();
            gameMap->doTurn(timeSinceLastTurn);
            gameMap->doPlayerAITurn(timeSinceLastTurn);
            if(RunLevelTest::isActive())
                RunLevelTest::onServerTurnTime(std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now() - turnStart).count());
            break;
        }
        case ServerMode::ModeEditor:
            // We do not update turn in editor mode to not have creatures wander
            break;
        case ServerMode::ModeNone:
            // It is not normal to have no mode selected and starting turns
            OD_LOG_ERR("Wrong none server mode");
            break;
        default:
            break;
    }

    gameMap->fireRefreshEntities();
    gameMap->processDeletionQueues();
    if(RunLevelTest::isActive())
        RunLevelTest::onServerTurn(*gameMap);
    if(mServerMode != ServerMode::ModeEditor)
    {
        for(ODSocketClient* socket : mSockClients)
        {
            if(!socket->supportsCreaturePanel())
                continue;
            Player* player = socket->getPlayer();
            if(player == nullptr)
                continue;
            CreaturePanelData data;
            for(Creature* creature : gameMap->getCreaturesBySeat(player->getSeat()))
            {
                const CreatureDefinition* definition = creature->getDefinition();
                CreaturePanelCounts& counts = data[definition->getClassName()];
                if(creature->getIsOnMap())
                    addCreaturePanelCounts(counts, creature->getActivity(),
                        creature->getMoodValue(), definition->isWorker());
            }
            ServerNotification* panel = new ServerNotification(ServerNotificationType::creaturePanel, player);
            exportCreaturePanelData(panel->mPacket, data);
            queueServerNotification(panel);
        }
    }
}

//! \brief Starts the game, restores controller state and advances synchronized turns.
void ODServer::serverThread()
{
    GameMap* gameMap = mGameMap;
    sf::Clock clock;
    bool isClientConnected = true;
    while(isConnected() && isClientConnected)
    {
        // The game speed setting changes the real time length of a turn
        double turnLengthMs = 1000.0 / (ODApplication::turnsPerSecond * gameMap->getGameSpeedFactor());
        // doTask should return after the length of 1 turn even if their are communications. When
        // it returns, we can launch next turn.
        doTask(static_cast<int32_t>(turnLengthMs));
        if(!isConnected())
            break;
        // If all the clients are disconnected during a game, we close the server
        if((mServerState == ServerState::StateGame) &&
           (mSockClients.empty()))
        {
            // Time to stop the game
            isClientConnected = false;
            continue;
        }

        if(gameMap->getTurnNumber() == -1)
        {
            // The game is not started
            if(mSeatsConfigured)
            {
                // We notify the master server that we are not waiting for players anymore
                if(!mMasterServerGameId.empty())
                {
                    mMasterServerGameStatusUpdateTime = 0.0;
                    MasterServer::updateGame(mMasterServerGameId, MASTER_SERVER_STATUS_STARTED);
                }

                launchGame();
            }
            else
            {
                // We are still waiting for players
                if(!mMasterServerGameId.empty())
                {
                    mMasterServerGameStatusUpdateTime += turnLengthMs;
                    if(mMasterServerGameStatusUpdateTime >= MASTER_SERVER_UPDATE_PERIOD_MS)
                    {
                        mMasterServerGameStatusUpdateTime = 0.0;
                        MasterServer::updateGame(mMasterServerGameId, MASTER_SERVER_STATUS_PENDING);
                    }
                }
                continue;
            }
        }

        // After starting a new turn, we should process server notifications
        // before processing client messages. Otherwise, we could have weird issues
        // like allow picking up a dead creature for example.
        // We make sure the server time is a little bit late regarding the clients to
        // make sure server is not more advanced than clients. We do that because it is better for clients
        // to wait for server. If server is in advance, he might send commands before the
        // creatures arrive at their destination. That could result in weird issues like
        // creatures going through walls.
        startNewTurn(static_cast<double>(clock.restart().asSeconds()) * 0.95 * gameMap->getGameSpeedFactor());

        processServerNotifications();
    }

    if(!mMasterServerGameId.empty())
    {
        mMasterServerGameStatusUpdateTime = 0.0;
        MasterServer::updateGame(mMasterServerGameId, MASTER_SERVER_STATUS_FINISHED);
    }
}

//! \brief Gives the tiles the seats, sets the allied seats, sends the first turn, creates the entities, restores the
//! computer keepers of a saved game and fills the starting gold (the server thread once every seat is configured, the
//! raid simulation without clients).
void ODServer::launchGame()
{
    GameMap* gameMap = mGameMap;
    // We configure the game for launching
    const std::vector<Seat*>& seats = gameMap->getSeats();
    for (int jj = 0; jj < gameMap->getMapSizeY(); ++jj)
    {
        for (int ii = 0; ii < gameMap->getMapSizeX(); ++ii)
        {
            Tile* tile = gameMap->getTile(ii,jj);
            tile->setSeats(seats);
        }
    }

    // We set allied seats
    for(Seat* seat : seats)
    {
        for(Seat* alliedSeat : seats)
        {
            if(alliedSeat == seat)
                continue;
            if(!seat->isAlliedSeat(alliedSeat))
                continue;
            seat->addAlliedSeat(alliedSeat);
        }
    }

    // Every client is connected and ready, we can launch the game
    // Send the first turn to init the map. A new level starts at turn 0, a saved
    // game goes on from the turn it was saved at.
    int64_t firstTurn = gameMap->getSavedTurnNumber();
    ServerNotification* serverNotification = new ServerNotification(
        ServerNotificationType::turnStarted, nullptr);
    serverNotification->mPacket << firstTurn;
    queueServerNotification(serverNotification);

    OD_LOG_INF("Server ready, starting game at turn " + Helper::toString(firstTurn));
    gameMap->setTurnNumber(firstTurn);
    gameMap->setGamePaused(false);

    // In editor mode, we give vision on all the gamemap tiles
    if(mServerMode == ServerMode::ModeEditor)
    {
        for (Seat* seat : gameMap->getSeats())
        {
            for (int jj = 0; jj < gameMap->getMapSizeY(); ++jj)
            {
                for (int ii = 0; ii < gameMap->getMapSizeX(); ++ii)
                {
                    gameMap->getTile(ii,jj)->notifyVision(seat);
                }
            }

            seat->sendVisibleTiles();
        }
    }

    gameMap->createAllEntities();

    // Restore AI hands after entity placement and before the first game upkeep.
    for(Seat* seat : seats)
    {
        Player* player = seat->getPlayer();
        BaseAI* ai = player == nullptr ? nullptr : gameMap->getAI(*player);
        if(ai == nullptr)
            continue;
        const std::vector<std::string> lines = seat->takeAiStateLoaded();
        if(!lines.empty() && !ai->importState(lines))
            OD_LOG_WRN("Invalid AI state; starting a fresh keeper mind");
    }

    // Fill starting gold
    for(Seat* seat : gameMap->getSeats())
    {
        if(seat->getPlayer() == nullptr)
            continue;

        if(seat->getGold() > 0)
            gameMap->addGoldToSeat(seat->getGold(), seat->getId());
    }
}

//! \brief Loads the level as startServer does, but without socket and master server, and configures the seats as the
//! seat configuration of a single player game does, without clients: the human seat gets a human player who gives no
//! orders (or a computer keeper), computer seats their computer keeper and inactive seats an inactive player.
//! The shipped level check is the one of a single player game.
int32_t ODServer::startHeadlessGame(const std::string& levelFilename, bool keeperAi, KeeperAIType campaignLevel)
{
    mSeatsConfigured = false;
    mServerMode = ServerMode::ModeGameSinglePlayer;
    mServerState = ServerState::StateConfiguration;
    mUniqueNumberPlayer = 0;
    GameMap* gameMap = mGameMap;
    // The raid simulation is a single player game: a developer build may run a changed shipped level
    if(!gameMap->loadLevel(levelFilename, false))
    {
        OD_LOG_ERR("Raid simulation: the level file can't be loaded: " + levelFilename + ", cause: "
            + MapHandler::getLastLoadError());
        mServerMode = ServerMode::ModeNone;
        mServerState = ServerState::StateNone;
        return -1;
    }
    gameMap->setRelationshipsEnabled(true);

    int32_t humanSeatId = -1;
    const std::vector<std::string>& factions = ConfigManager::getSingleton().getFactions();
    for(Seat* seat : gameMap->getSeats())
    {
        if(seat->isRogueSeat())
            continue;

        // A seat whose faction can be chosen plays the first faction, as in a single player game
        if(seat->getFaction().compare(Seat::PLAYER_FACTION_CHOICE) == 0)
            seat->setFaction(factions.front());

        const std::vector<int>& availableTeamIds = seat->getAvailableTeamIds();
        if(!availableTeamIds.empty())
            seat->setTeamId(availableTeamIds.front());

        Player* player = nullptr;
        bool computer = false;
        const std::string& type = seat->getPlayerType();
        const bool human = (type.compare(Seat::PLAYER_TYPE_HUMAN) == 0) ||
            ((type.compare(Seat::PLAYER_TYPE_CHOICE) == 0) && (humanSeatId < 0));
        if(type.compare(Seat::PLAYER_TYPE_INACTIVE) == 0)
        {
            player = new Player(gameMap, 0);
            player->setNick("Inactive AI " + Helper::toString(seat->getId()));
        }
        else if(human && (humanSeatId < 0))
        {
            humanSeatId = seat->getId();
            if(keeperAi)
            {
                // A computer keeper plays the seat, but the seat stays the human player's: the level script keeps
                // the objective states of human players only, and the goals of the level are the human player's
                player = new Player(gameMap, Seat::PLAYER_ID_HUMAN_MIN);
                player->setNick("Simulated keeper " + Helper::toString(seat->getId()));
                player->setIsHuman(true);
                mDisconnectedPlayers.push_back(player);
                computer = true;
            }
            else
            {
                player = new Player(gameMap, Seat::PLAYER_ID_HUMAN_MIN);
                player->setNick("Simulated player " + Helper::toString(seat->getId()));
                player->setIsHuman(true);
                // The simulated player has no client: what the server sends him is dropped as for a disconnected
                // player (his hand actions in the raid simulation send pickup and drop notifications)
                mDisconnectedPlayers.push_back(player);
            }
        }
        else
        {
            player = new Player(gameMap, 0);
            player->setNick("Keeper AI " + Helper::toString(seat->getId()));
            computer = true;
        }
        gameMap->addPlayer(player);
        seat->setPlayer(player);
        if(computer)
        {
            // The level's computer level, else the campaign level for the other keepers (as the campaign gives them
            // the campaign difficulty), else normal as in a single player game outside the campaign; the simulated
            // keeper of the human seat always plays at normal level
            KeeperAIType aiType = (seat->getAiLevel() != KeeperAIType::nbAI) ? seat->getAiLevel() : KeeperAIType::normal;
            if((seat->getAiLevel() == KeeperAIType::nbAI) && (campaignLevel != KeeperAIType::nbAI) &&
               (seat->getId() != humanSeatId))
                aiType = campaignLevel;
            seat->setAiLevel(aiType);
            gameMap->assignAI(*player, aiType);
        }
        seat->setMapSize(gameMap, gameMap->getMapSizeX(), gameMap->getMapSizeY());
    }

    if(humanSeatId < 0)
    {
        OD_LOG_ERR("Raid simulation: the level has no human seat: " + levelFilename);
        return -1;
    }

    mServerState = ServerState::StateGame;
    gameMap->applySkirmishSkillStates();
    for(Seat* seat : gameMap->getSeats())
        seat->initSeat();

    mSeatsConfigured = true;
    gameMap->notifySeatsConfigured();
    launchGame();
    return humanSeatId;
}

//! \brief The part of the server thread that runs a turn, with the given turn length instead of the real time.
void ODServer::runHeadlessTurn(double seconds)
{
    startNewTurn(seconds);
    processServerNotifications();
}

void ODServer::processServerNotifications()
{
    GameMap* gameMap = mGameMap;

    bool running = true;

    while (running)
    {
        // If the queue is empty, let's get out of the loop.
        if (mServerNotificationQueue.empty())
            break;

        // Take a message out of the front of the notification queue
        ServerNotification *event = mServerNotificationQueue.front();
        mServerNotificationQueue.pop_front();

        if(event == nullptr)
        {
            OD_LOG_ERR("unexpected null event");
            continue;
        }

        OD_LOG_INF("processServerNotifications type=" + ServerNotification::typeString(event->mType));
        switch (event->mType)
        {
            case ServerNotificationType::turnStarted:
                OD_LOG_INF("Server sends newturn="
                    + boost::lexical_cast<std::string>(gameMap->getTurnNumber()));
                sendMsg(event->mConcernedPlayer, event->mPacket);
                break;

            case ServerNotificationType::entityPickedUp:
                // This message should not be sent by human players (they are notified asynchronously)
                OD_ASSERT_TRUE_MSG(event->mConcernedPlayer->getIsHuman(), "nick=" + event->mConcernedPlayer->getNick());
                sendMsg(event->mConcernedPlayer, event->mPacket);
                break;

            case ServerNotificationType::entityDropped:
                // This message should not be sent by human players (they are notified asynchronously)
                OD_ASSERT_TRUE_MSG(event->mConcernedPlayer->getIsHuman(), "nick=" + event->mConcernedPlayer->getNick());
                sendMsg(event->mConcernedPlayer, event->mPacket);
                break;

            case ServerNotificationType::entitySlapped:
                // This message should not be sent by human players (they are notified asynchronously)
                OD_ASSERT_TRUE_MSG(!event->mConcernedPlayer->getIsHuman(), "nick=" + event->mConcernedPlayer->getNick());
                sendMsg(event->mConcernedPlayer, event->mPacket);
                break;

            case ServerNotificationType::exit:
                running = false;
                requestStop();
                break;

            default:
                sendMsg(event->mConcernedPlayer, event->mPacket);
                break;
        }

        delete event;
        event = nullptr;
    }
}

namespace
{
//! \brief A defeated player cannot act any more. Refuses the action and tells
//! them why - without this the game silently accepts orders (build, cast,
//! summon) from a keeper whose dungeon is gone, which reads as "maybe I can
//! still come back".
bool refuseIfDefeated(Player* player)
{
    if(!player->getHasLost())
        return false;

    ServerNotification *serverNotification = new ServerNotification(
        ServerNotificationType::chatServer, player);
    const std::string msg = Translation::makeReference("msg.defeated.noorders");
    serverNotification->mPacket << msg << EventShortNoticeType::majorGameEvent;
    ODServer::getSingleton().queueServerNotification(serverNotification);
    return true;
}

//! \brief Returns true if the tile type, fullness and seat id of an editor tile change are usable: a tile type of
//! the enum (not its count value), a finite fullness that is not negative and -1 or the id of a seat of the map.
//! A request that fails is dropped, as one bad value would otherwise be written into the tile.
bool isEditorTileChangeValid(GameMap* gameMap, TileType tileType, double tileFullness, int seatId)
{
    std::vector<int32_t> seatIds;
    for(Seat* knownSeat : gameMap->getSeats())
        seatIds.push_back(static_cast<int32_t>(knownSeat->getId()));

    return ServerGuards::isTileTypeValue(static_cast<int32_t>(tileType), static_cast<int32_t>(TileType::countTileType))
        && ServerGuards::isFullnessAllowed(tileFullness)
        && ServerGuards::isSeatIdKnown(static_cast<int32_t>(seatId), seatIds);
}
}

//! \brief Validates and handles requests received from a connected player, the early opening of the raid gate
//! included.
//! \brief Processes one client notification, including Dungeonbook subscriptions. A player who possesses a creature
//! cannot save the game. The hello of a client that lacks a room package of the server is refused with the names of
//! the missing packages. A seat configuration carries no creature limit setting (the portal rule).
bool ODServer::processClientNotifications(ODSocketClient* clientSocket)
{
    if (!clientSocket)
        return false;

    GameMap* gameMap = mGameMap;

    ODPacket packetReceived;

    ODSocketClient::ODComStatus status = clientSocket->recv(packetReceived);

    // If the client closed the connection
    if (status != ODSocketClient::ODComStatus::OK)
    {
        // If a client disconnects during seat configuration, we delete him from the list
        if(mServerState != ServerState::StateConfiguration)
            return (status != ODSocketClient::ODComStatus::Error);

        // If the client is in a state where he has been notified to the other clients,
        // we notify his deconnexion
        if(std::string("ready").compare(clientSocket->getState()) != 0)
            return (status != ODSocketClient::ODComStatus::Error);

        OD_LOG_INF("Disconnected player: " + clientSocket->getPlayer()->getNick());
        // We notify
        uint32_t nbPlayers = 1;
        ODPacket packetSend;
        packetSend << ServerNotificationType::removePlayers << nbPlayers;
        int32_t id = clientSocket->getPlayer()->getId();
        packetSend << id;
        sendMsg(nullptr, packetSend);

        ODSocketClient* otherHumanConnected = nullptr;
        for(Seat* seat : gameMap->getSeats())
        {
            if(seat->getConfigPlayerId() == id)
            {
                seat->setConfigPlayerId(-1);
                if(clientSocket->getPlayer() == mPlayerConfig)
                    mPlayerConfig = nullptr;
            }

            if(seat->getConfigPlayerId() < Seat::PLAYER_ID_HUMAN_MIN)
                continue;

            otherHumanConnected = getClientFromPlayerId(seat->getConfigPlayerId());
        }
        if((mPlayerConfig == nullptr) &&
           (otherHumanConnected != nullptr))
        {
            mPlayerConfig = otherHumanConnected->getPlayer();
            ODPacket packetSend;
            packetSend << ServerNotificationType::playerConfigChange;
            otherHumanConnected->send(packetSend);

            OD_LOG_INF("Changing game host to " + mPlayerConfig->getNick());
        }
        return (status != ODSocketClient::ODComStatus::Error);
    }

    ClientNotificationType clientCommand;
    if(!(packetReceived >> clientCommand))
    {
        OD_LOG_WRN("Ignored a client message without a valid command, state=" + clientSocket->getState());
        return true;
    }

    // Commands other than the handshake are only handled for a socket that finished the handshake and has a
    // player, and, for the commands of a running game or editor, a seat.
    Player* senderPlayer = clientSocket->getPlayer();
    const bool senderHasSeat = (senderPlayer != nullptr) && (senderPlayer->getSeat() != nullptr);
    if(!ServerGuards::isCommandAllowed(ServerGuards::commandRequirement(clientCommand), clientSocket->getState(),
        senderPlayer != nullptr, senderHasSeat))
    {
        OD_LOG_WRN("Ignored command " + ClientNotification::typeString(clientCommand)
            + " from a client in state=" + clientSocket->getState()
            + (senderPlayer == nullptr ? std::string(" without a player") : std::string(""))
            + (senderHasSeat ? std::string("") : std::string(" without a seat")));
        return true;
    }

    OD_LOG_INF("processClientNotifications type=" + ClientNotification::typeString(clientCommand));
    switch(clientCommand)
    {
        case ClientNotificationType::hello:
        {
            if(std::string("connected").compare(clientSocket->getState()) != 0)
                return false;
            std::string version;
            if(!(packetReceived >> version))
            {
                OD_LOG_WRN("Refused a client with an incomplete hello message");
                return false;
            }

            // If the version is different, we refuse the client
            if(version.compare(std::string("OpenDungeons V ") + ODApplication::VERSION + NetworkProtocol::WIRE_SCHEMA_SUFFIX) != 0)
            {
                OD_LOG_INF("Server rejected client. Application version mismatch: required= "
                    + ODApplication::VERSION + ", received=" + version);
                return false;
            }

            // The client names its room packages after the version. A client that lacks a room package of this
            // server is refused with the names of the missing packages; more packages than the server is fine.
            std::vector<std::string> clientPackages;
            if(!ContentPackageCheck::readList(packetReceived, clientPackages))
            {
                OD_LOG_WRN("Refused a client with an invalid list of room packages in its hello message");
                return false;
            }
            const std::vector<std::string> serverPackages = RoomPackages::getAvailablePackageNames();
            const std::vector<std::string> missingPackages = ContentPackageCheck::findMissing(serverPackages,
                clientPackages);
            if(!missingPackages.empty())
            {
                OD_LOG_INF("Server rejected client. " + ContentPackageCheck::missingMessage(missingPackages));
                ODPacket packetRefused;
                packetRefused << ServerNotificationType::clientRejected;
                ContentPackageCheck::writeList(packetRefused, missingPackages);
                clientSocket->send(packetRefused);
                return false;
            }

            // Tell the client to load the given map
            OD_LOG_INF("Level sent to client: " + gameMap->getLevelName());
            clientSocket->setState("loadLevel");
            int32_t mapSizeX = gameMap->getMapSizeX();
            int32_t mapSizeY = gameMap->getMapSizeY();

            ODPacket packet;
            packet << ServerNotificationType::loadLevel;
            packet << version;
            // The client offers only the packaged rooms this server can build
            ContentPackageCheck::writeList(packet, serverPackages);
            packet << mapSizeX << mapSizeY;
            // Map infos
            packet << gameMap->getLevelName();
            packet << gameMap->getLevelDescription();
            packet << gameMap->getLevelMusicFile();
            packet << gameMap->getLevelFightMusicFile();

            packet << gameMap->getTileSetName();
            packet << gameMap->isSandbox();
            // The research level cap of a campaign level, so the research tree of the client shows the same maximum
            packet << gameMap->getResearchLevelCap();

            int32_t nb;
            // Seats
            const std::vector<Seat*>& seats = gameMap->getSeats();
            nb = seats.size();
            packet << nb;
            for(Seat* seat : seats)
                seat->exportToPacket(packet);

            // Creature definitions
            nb = gameMap->numClassDescriptions();
            packet << nb;
            for(int32_t i = 0; i < nb; ++i)
            {
                const CreatureDefinition* def = gameMap->getClassDescription(i);
                packet << def;
            }

            // Weapons
            nb = gameMap->numWeapons();
            packet << nb;
            for(int32_t i = 0; i < nb; ++i)
            {
                const Weapon* def = gameMap->getWeapon(i);
                packet << def;
            }

            // Item definitions follow weapons so both peers resolve the same rolled instances.
            packet << static_cast<uint32_t>(gameMap->getItemDefinitions().size());
            for(const ItemDefinition* definition : gameMap->getItemDefinitions())
                definition->exportToPacket(packet);

            // Tiles
            std::vector<Tile*> goldTiles;
            std::vector<Tile*> rockTiles;
            std::vector<Tile*> gemTiles;
            std::vector<Tile*> waterTiles;
            std::vector<Tile*> lavaTiles;
            std::vector<Tile*> manaWellTiles;
            
            for (int xxx = 0; xxx < mapSizeX; ++xxx)
            {
                for (int yyy = 0; yyy < mapSizeY; ++yyy)
                {
                    Tile* tile = gameMap->getTile(xxx,yyy);
                    switch(tile->getType())
                    {
                        case TileType::gold:
                            goldTiles.push_back(tile);
                            break;
                        case TileType::rock:
                            rockTiles.push_back(tile);
                            break;
                        case TileType::gem:
                            gemTiles.push_back(tile);
                            break;
                        case TileType::water:
                            waterTiles.push_back(tile);
                            break;
                        case TileType::lava:
                            lavaTiles.push_back(tile);
                            break;
                        case TileType::manaWell:
                            manaWellTiles.push_back(tile);
                            break;
                            
                        default:
                            // Per default, tiles are dirt and don't need to be notified
                            break;
                    }
                }
            }

            nb = goldTiles.size();
            packet << nb;
            for(Tile* tile : goldTiles)
            {
                gameMap->tileToPacket(packet, tile);
            }

            nb = rockTiles.size();
            packet << nb;
            for(Tile* tile : rockTiles)
            {
                gameMap->tileToPacket(packet, tile);
            }

            nb = gemTiles.size();
            packet << nb;
            for(Tile* tile : gemTiles)
            {
                gameMap->tileToPacket(packet, tile);
            }
            nb = waterTiles.size();
            packet << nb;
            for(Tile* tile : waterTiles)
            {
                gameMap->tileToPacket(packet, tile);
            }
            nb = lavaTiles.size();
            packet << nb;
            for(Tile* tile : lavaTiles)
            {
                gameMap->tileToPacket(packet, tile);
            }
            nb = manaWellTiles.size();
            packet << nb;
            for(Tile* tile : manaWellTiles)
            {
                gameMap->tileToPacket(packet, tile);
            }

            
            clientSocket->send(packet);
            break;
        }

        case ClientNotificationType::levelOK:
        {
            if(std::string("loadLevel").compare(clientSocket->getState()) != 0)
                return false;

            clientSocket->setState("nick");
            // Tell the client to give us their nickname
            ODPacket packetSend;
            packetSend << ServerNotificationType::pickNick << mServerMode << true << true << true << true << true << true << true;
            clientSocket->send(packetSend);
            break;
        }

        case ClientNotificationType::setNick:
        {
            if(std::string("nick").compare(clientSocket->getState()) != 0)
                return false;

            // Pick nick
            std::string clientNick;
            if(!(packetReceived >> clientNick))
            {
                OD_LOG_WRN("Refused a client without a readable nickname");
                return false;
            }
            // The nickname has at most as many letters as the multiplayer menus allow
            clientNick = ServerGuards::truncateUtf8Letters(clientNick, ServerGuards::MAX_NICK_LETTERS);
            bool liveNickname = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> liveNickname);
            clientSocket->setSupportsLiveNickname(liveNickname);

            bool creatureMood = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> creatureMood);
            clientSocket->setSupportsCreatureMood(creatureMood);

            bool creatureActivity = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> creatureActivity);
            clientSocket->setSupportsCreatureActivity(creatureActivity);

            bool creaturePanel = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> creaturePanel);
            clientSocket->setSupportsCreaturePanel(creaturePanel);

            bool creatureProgress = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> creatureProgress);
            clientSocket->setSupportsCreatureProgress(creatureProgress);

            bool cosmeticEvents = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> cosmeticEvents);
            clientSocket->setSupportsCosmeticEvents(cosmeticEvents);

            bool dungeonbookRoster = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> dungeonbookRoster);
            clientSocket->setSupportsDungeonbookRoster(dungeonbookRoster);

            // NOTE : playerId 0 is reserved for inactive players and 1 is reserved for AI
            int32_t playerId = mUniqueNumberPlayer + Seat::PLAYER_ID_HUMAN_MIN;
            mUniqueNumberPlayer++;
            Player* curPlayer = new Player(gameMap, playerId);
            curPlayer->setNick(clientNick);
            curPlayer->setIsHuman(true);
            clientSocket->setPlayer(curPlayer);
            clientSocket->setState("ready");

            OD_LOG_INF("Player id: " + Helper::toString(playerId) + " nickname is: " + clientNick);

            if(mServerMode != ServerMode::ModeEditor)
                break;

            // On editor mode, we configure automatically seats
            mServerState = ServerState::StateGame;
            const std::vector<Seat*>& seats = gameMap->getSeats();
            if(seats.empty())
            {
                OD_LOG_ERR("unexpected empty seats in gamemap");
                break;
            }

            // By default, the first player to connect is the one allowed to configure game
            if(mPlayerConfig == nullptr)
            {
                mPlayerConfig = curPlayer;
                ODPacket packetSend;
                packetSend << ServerNotificationType::playerConfigChange;
                clientSocket->send(packetSend);
            }

            Seat* seat = seats[0];
            seat->setPlayer(curPlayer);
            //This makes sure the player is deleted on exit.
            gameMap->addPlayer(curPlayer);
            ODPacket packetSend;
            packetSend << ServerNotificationType::clientAccepted << ODApplication::turnsPerSecond;
            int32_t nbPlayers = 1;
            packetSend << nbPlayers;
            const std::string& nick = clientSocket->getPlayer()->getNick();
            int32_t id = clientSocket->getPlayer()->getId();
            int32_t seatId = seat->getId();
            int32_t teamId = 0;
            seat->setMapSize(gameMap,gameMap->getMapSizeX(), gameMap->getMapSizeY());
            packetSend << nick << id << seatId << teamId;
            clientSocket->send(packetSend);

            packetSend.clear();
            packetSend << ServerNotificationType::startGameMode << seatId << mServerMode;
            packetSend << clientSocket->supportsCreatureMood();
            packetSend << clientSocket->supportsCreatureActivity();
            packetSend << clientSocket->supportsCreaturePanel();
            packetSend << clientSocket->supportsCreatureProgress();
            packetSend << gameMap->isRelationshipsEnabled();
            packetSend << clientSocket->supportsCosmeticEvents();
            packetSend << clientSocket->supportsDungeonbookRoster();
            clientSocket->send(packetSend);
            mSeatsConfigured = true;
            break;
        }

        case ClientNotificationType::changeNick:
        {
            if(mServerState != ServerState::StateGame || !clientSocket->supportsLiveNickname()
                || clientSocket->getPlayer() == nullptr)
                break;

            std::string nickname;
            if(!(packetReceived >> nickname))
            {
                OD_LOG_WRN("Ignored changeNick without a readable nickname");
                break;
            }
            // The nickname has at most as many letters as the multiplayer menus allow
            nickname = ServerGuards::truncateUtf8Letters(nickname, ServerGuards::MAX_NICK_LETTERS);
            Player* player = clientSocket->getPlayer();
            player->setNick(nickname);
            const int32_t playerId = player->getId();
            ODPacket packetSend;
            packetSend << ServerNotificationType::playerNickChanged << playerId << nickname;
            for(ODSocketClient* client : mSockClients)
            {
                if(client->supportsLiveNickname())
                    client->send(packetSend);
            }
            break;
        }

        case ClientNotificationType::readyForSeatConfiguration:
        {
            if(std::string("ready").compare(clientSocket->getState()) != 0)
                return false;

            // Seats are only handed out while the game is configured
            if(mServerState != ServerState::StateConfiguration)
            {
                OD_LOG_WRN("Ignored readyForSeatConfiguration outside of the seat configuration from player="
                    + clientSocket->getPlayer()->getNick());
                break;
            }

            // By default, the first player to connect is the one allowed to configure game
            if(mPlayerConfig == nullptr)
            {
                mPlayerConfig = clientSocket->getPlayer();
                OD_LOG_INF("New player host: " + mPlayerConfig->getNick());
                ODPacket packetSend;
                packetSend << ServerNotificationType::playerConfigChange;
                clientSocket->send(packetSend);
            }

            ODPacket packetSend;
            OD_LOG_INF("New player: " + clientSocket->getPlayer()->getNick());
            // We notify to the newly connected player all the currently connected players (including himself).
            // Sockets still in the handshake have no player yet and are left out.
            std::vector<ODSocketClient*> clientsWithPlayer;
            for (ODSocketClient* client : mSockClients)
            {
                if((client->getPlayer() != nullptr) && (ServerGuards::STATE_READY == client->getState()))
                    clientsWithPlayer.push_back(client);
            }
            uint32_t nbPlayers = clientsWithPlayer.size();
            packetSend << ServerNotificationType::addPlayers << nbPlayers;
            for (ODSocketClient* client : clientsWithPlayer)
            {
                const std::string& nick = client->getPlayer()->getNick();
                int32_t id = client->getPlayer()->getId();
                packetSend << nick << id;
            }
            clientSocket->send(packetSend);

            // Then, we notify the newly connected client to every client
            const std::string& clientNick = clientSocket->getPlayer()->getNick();
            int32_t clientPlayerId = clientSocket->getPlayer()->getId();
            packetSend.clear();
            nbPlayers = 1;
            packetSend << ServerNotificationType::addPlayers << nbPlayers;
            packetSend << clientNick << clientPlayerId;
            for (ODSocketClient* client : mSockClients)
            {
                if(clientSocket == client)
                    continue;

                client->send(packetSend);
            }

            // Then we look for the first available human seat and assign the player there (if available)
            Seat* seatToUse = nullptr;
            // If we find an unused human only seat, we use it. If not, we take the first choosable
            for(Seat* seat : gameMap->getSeats())
            {
                if(seat->isRogueSeat())
                    continue;
                if((seat->getPlayerType().compare(Seat::PLAYER_TYPE_HUMAN) != 0) &&
                   (seat->getPlayerType().compare(Seat::PLAYER_TYPE_CHOICE) != 0))
                {
                    continue;
                }

                if(seat->getConfigPlayerId() != -1)
                    continue;

                //Suitable seat
                if(seat->getPlayerType().compare(Seat::PLAYER_TYPE_HUMAN) == 0)
                {
                    seatToUse = seat;
                    break;
                }

                if(seatToUse == nullptr)
                    seatToUse = seat;
            }

            if(seatToUse != nullptr)
            {
                OD_LOG_INF("Player: " + clientSocket->getPlayer()->getNick() + " on seat " + Helper::toString(seatToUse->getId()));
                seatToUse->setConfigPlayerId(clientSocket->getPlayer()->getId());
            }
            fireSeatConfigurationRefresh();

            break;
        }

        case ClientNotificationType::seatConfigurationRefresh:
        {
            // Only the player that configures the game may change the seats and the game settings, and only
            // while the game is configured
            if(!isSeatConfigurationSender(clientSocket))
                break;

            // The ids of the connected human players a seat may be given
            std::vector<int32_t> humanIds;
            for(ODSocketClient* client : mSockClients)
            {
                if((client->getPlayer() != nullptr) && (ServerGuards::STATE_READY == client->getState()))
                    humanIds.push_back(client->getPlayer()->getId());
            }

            // The whole message is read and checked before anything is applied, so that a message cut short
            // changes nothing
            const std::vector<std::string>& factions = ConfigManager::getSingleton().getFactions();
            std::vector<SeatConfigurationEntry> seatEntries;
            std::vector<int32_t> usedHumanIds;
            bool seatsRead = true;
            for(Seat* seat : gameMap->getSeats())
            {
                // Rogue seat do not have to be configured
                if(seat->isRogueSeat())
                    continue;

                int seatId;
                bool isSet;
                if(!(packetReceived >> seatId))
                {
                    seatsRead = false;
                    break;
                }
                if(seatId != seat->getId())
                {
                    OD_LOG_WRN("Seat configuration in a wrong order seatId=" + Helper::toString(seatId)
                        + ", seat->getId()=" + Helper::toString(seat->getId()));
                    seatsRead = false;
                    break;
                }

                SeatConfigurationEntry entry;
                entry.mSeat = seat;
                if(!(packetReceived >> isSet))
                {
                    seatsRead = false;
                    break;
                }
                int32_t factionIndex = -1;
                if(isSet)
                {
                    if(!(packetReceived >> factionIndex))
                    {
                        seatsRead = false;
                        break;
                    }
                    if(static_cast<uint32_t>(factionIndex) >= factions.size())
                        factionIndex = -1;
                }
                entry.mFactionIndex = factionIndex;

                if(!(packetReceived >> isSet))
                {
                    seatsRead = false;
                    break;
                }
                int32_t playerId = -1;
                if(isSet)
                {
                    if(!(packetReceived >> playerId))
                    {
                        seatsRead = false;
                        break;
                    }
                }
                if(!ServerGuards::isConfigPlayerIdAllowed(playerId, Seat::PLAYER_ID_HUMAN_MIN, humanIds))
                {
                    OD_LOG_WRN("Ignored unknown player id=" + Helper::toString(playerId) + " for seatId="
                        + Helper::toString(seatId));
                    playerId = -1;
                }
                else if(playerId >= Seat::PLAYER_ID_HUMAN_MIN)
                {
                    // A human player can only take one seat
                    if(std::find(usedHumanIds.begin(), usedHumanIds.end(), playerId) != usedHumanIds.end())
                    {
                        OD_LOG_WRN("Ignored player id=" + Helper::toString(playerId) + " given a second seatId="
                            + Helper::toString(seatId));
                        playerId = -1;
                    }
                    else
                        usedHumanIds.push_back(playerId);
                }
                entry.mPlayerId = playerId;

                if(!(packetReceived >> isSet))
                {
                    seatsRead = false;
                    break;
                }
                int32_t teamId = -1;
                if(isSet)
                {
                    if(!(packetReceived >> teamId))
                    {
                        seatsRead = false;
                        break;
                    }
                }
                if(!ServerGuards::isConfigTeamIdAllowed(teamId, seat->getAvailableTeamIds()))
                {
                    OD_LOG_WRN("Ignored team id=" + Helper::toString(teamId) + " not available for seatId="
                        + Helper::toString(seatId));
                    teamId = -1;
                }
                entry.mTeamId = teamId;
                seatEntries.push_back(entry);
            }
            if(!seatsRead)
            {
                OD_LOG_WRN("Ignored an incomplete seat configuration from player=" + clientSocket->getPlayer()->getNick());
                break;
            }

            // The skirmish game settings follow the seats
            uint32_t goldDensityPercent = GameMap::SKIRMISH_PERCENT_DEFAULT;
            uint32_t manaRegenerationPercent = GameMap::SKIRMISH_PERCENT_DEFAULT;
            packetReceived >> goldDensityPercent;
            packetReceived >> manaRegenerationPercent;

            uint32_t gameSpeedPercent = GameMap::SKIRMISH_SETTING_UNCHOSEN;
            uint32_t gameDurationMinutes = GameMap::SKIRMISH_SETTING_UNCHOSEN;
            uint32_t fogOfWar = GameMap::SKIRMISH_SETTING_UNCHOSEN;
            uint32_t heartDestroyedReward = GameMap::SKIRMISH_SETTING_UNCHOSEN;
            packetReceived >> gameSpeedPercent;
            packetReceived >> gameDurationMinutes;
            packetReceived >> fogOfWar;
            packetReceived >> heartDestroyedReward;

            std::vector<std::pair<std::string, uint32_t>> creatureLimits;
            uint32_t nbCreatureLimits = 0;
            packetReceived >> nbCreatureLimits;
            for(uint32_t i = 0; packetReceived && (i < nbCreatureLimits); ++i)
            {
                std::string className;
                uint32_t limit;
                if(packetReceived >> className >> limit)
                    creatureLimits.push_back(std::pair<std::string, uint32_t>(className, limit));
            }

            std::vector<std::pair<uint32_t, uint32_t>> skillStates;
            uint32_t nbSkillStates = 0;
            packetReceived >> nbSkillStates;
            for(uint32_t i = 0; packetReceived && (i < nbSkillStates); ++i)
            {
                uint32_t skillType;
                uint32_t skillState;
                if(packetReceived >> skillType >> skillState)
                    skillStates.push_back(std::pair<uint32_t, uint32_t>(skillType, skillState));
            }

            if(!packetReceived)
            {
                OD_LOG_WRN("Ignored a seat configuration with incomplete game settings from player="
                    + clientSocket->getPlayer()->getNick());
                break;
            }

            for(const SeatConfigurationEntry& entry : seatEntries)
            {
                entry.mSeat->setConfigFactionIndex(entry.mFactionIndex);
                entry.mSeat->setConfigPlayerId(entry.mPlayerId);
                entry.mSeat->setConfigTeamId(entry.mTeamId);
            }

            // A setting the page has not shown yet is not chosen: the value of the server is kept
            if(goldDensityPercent == GameMap::SKIRMISH_SETTING_UNCHOSEN)
                goldDensityPercent = gameMap->getGoldDensityPercent();
            if(manaRegenerationPercent == GameMap::SKIRMISH_SETTING_UNCHOSEN)
                manaRegenerationPercent = gameMap->getManaRegenerationPercent();
            // The creature limit has no setting: it follows the portals (the portal rule)
            gameMap->setSkirmishSettings(goldDensityPercent, manaRegenerationPercent);

            if(gameSpeedPercent == GameMap::SKIRMISH_SETTING_UNCHOSEN)
                gameSpeedPercent = gameMap->getGameSpeedPercent();
            if(gameDurationMinutes == GameMap::SKIRMISH_SETTING_UNCHOSEN)
                gameDurationMinutes = gameMap->getGameDurationMinutes();
            if(fogOfWar == GameMap::SKIRMISH_SETTING_UNCHOSEN)
                fogOfWar = gameMap->getIsFOWActivated() ? 1 : 0;
            if(heartDestroyedReward == GameMap::SKIRMISH_SETTING_UNCHOSEN)
                heartDestroyedReward = gameMap->getHeartDestroyedReward();
            gameMap->setGameRules(gameSpeedPercent, gameDurationMinutes, fogOfWar != 0, heartDestroyedReward);

            for(const std::pair<std::string, uint32_t>& creatureLimit : creatureLimits)
            {
                const std::string& className = creatureLimit.first;
                uint32_t limit = creatureLimit.second;
                if(limit != GameMap::SKIRMISH_SETTING_UNCHOSEN)
                    gameMap->setCreatureClassLimit(className, limit);
            }

            for(const std::pair<uint32_t, uint32_t>& skillTypeState : skillStates)
            {
                uint32_t skillType = skillTypeState.first;
                uint32_t skillState = skillTypeState.second;
                if(skillState > static_cast<uint32_t>(GameMap::SkirmishItemState::needsResearch))
                    continue;
                if(skillType >= static_cast<uint32_t>(SkillType::countSkill))
                    continue;

                gameMap->setSkirmishSkillState(static_cast<SkillType>(skillType),
                    static_cast<GameMap::SkirmishItemState>(skillState));
            }
            fireSeatConfigurationRefresh();
            break;
        }

        case ClientNotificationType::seatConfigurationSet:
        {
            // We change server state to make sure no new client will be accepted
            if(mServerState != ServerState::StateConfiguration)
            {
                OD_LOG_ERR("Wrong server state=" + Helper::toString(static_cast<int>(mServerState)));
                sendStartGameRefused(clientSocket, StartGameRefusal::Reason::wrongState);
                break;
            }

            // Only the player that configures the game may start it
            if(!isSeatConfigurationSender(clientSocket))
            {
                sendStartGameRefused(clientSocket, StartGameRefusal::Reason::notHost);
                break;
            }

            bool isConfigured = true;
            for(Seat* seat : gameMap->getSeats())
            {
                // Rogue seat do not have to be configured
                if(seat->isRogueSeat())
                    continue;

                int seatId = seat->getId();
                if(seat->getConfigPlayerId() == -1)
                {
                    OD_LOG_ERR("player not configured seatId=" + Helper::toString(seatId) + ", ConfigPlayerId=" + Helper::toString(seat->getConfigPlayerId()));
                    isConfigured = false;
                    break;
                }
                if(seat->getConfigTeamId() == -1)
                {
                    OD_LOG_ERR("player not configured seatId=" + Helper::toString(seatId) + ", ConfigTeamId=" + Helper::toString(seat->getConfigTeamId()));
                    isConfigured = false;
                    break;
                }
                if(seat->getConfigFactionIndex() == -1)
                {
                    OD_LOG_ERR("player not configured seatId=" + Helper::toString(seatId) + ", ConfigFactionIndex=" + Helper::toString(seat->getConfigFactionIndex()));
                    isConfigured = false;
                    break;
                }
            }

            // If configuration is not complete, we don't go further
            if(!isConfigured)
            {
                sendStartGameRefused(clientSocket, StartGameRefusal::Reason::seatsIncomplete);
                break;
            }

            mServerState = ServerState::StateGame;

            const std::vector<std::string>& factions = ConfigManager::getSingleton().getFactions();
            for(Seat* seat : gameMap->getSeats())
            {
                // Rogue seat do not have to be configured
                if(seat->isRogueSeat())
                    continue;

                seat->setFaction(factions[seat->getConfigFactionIndex()]);

                int seatId = seat->getId();
                int32_t playerId = seat->getConfigPlayerId();
                if(playerId == Seat::PLAYER_TYPE_INACTIVE_ID)
                {
                    // It is an inactive player
                    // The names of computer players are text references, which every client shows in its own language
                    Player* inactivePlayer = new Player(gameMap, 0);
                    inactivePlayer->setNick(Translation::makeReference("ui.player.inactive_ai",
                        {{"seat", Helper::toString(seatId)}}));
                    gameMap->addPlayer(inactivePlayer);
                    seat->setPlayer(inactivePlayer);
                }
                else if(playerId < Seat::PLAYER_ID_HUMAN_MIN)
                {
                    // It is an AI
                    KeeperAIType aiType = Seat::playerIdToAIType(playerId);
                    if(aiType >= KeeperAIType::nbAI)
                    {
                        OD_LOG_ERR("Wrong value for keeper seatId=" + Helper::toString(seat->getId())
                            + ", ConfigPlayerId=" + Helper::toString(playerId));

                        // Default to normal
                        aiType = KeeperAIType::normal;
                    }
                    // We set player id = 0 for AI players. ID is only used during seat configuration phase
                    // During the game, one should use the seat ID to identify a player
                    Player* aiPlayer = new Player(gameMap, 0);
                    aiPlayer->setNick(Translation::makeReference("ui.player.keeper_ai_level",
                        {{"level", Translation::makeReference("ui.ai.level." + KeeperAITypes::toString(aiType))},
                        {"seat", Helper::toString(seatId)}}));
                    gameMap->addPlayer(aiPlayer);
                    seat->setPlayer(aiPlayer);
                    seat->setAiLevel(aiType);
                    gameMap->assignAI(*aiPlayer, aiType);
                }
                else
                {
                    // Human player
                    for (ODSocketClient* client : mSockClients)
                    {
                        if((client->getState().compare("ready") == 0) &&
                           (client->getPlayer()->getId() == seat->getConfigPlayerId()))
                        {
                            seat->setPlayer(client->getPlayer());
                            gameMap->addPlayer(client->getPlayer());
                            break;
                        }
                    }
                }
                seat->setTeamId(seat->getConfigTeamId());
            }

            // Now, we can disconnect the players that were not configured
            // A socket still in the handshake has no player and is rejected as well
            std::vector<ODSocketClient*> clientsToRemove;
            for (ODSocketClient* client : mSockClients)
            {
                if((client->getPlayer() == nullptr) || (client->getPlayer()->getSeat() == nullptr))
                    clientsToRemove.push_back(client);
            }

            if(!clientsToRemove.empty())
            {
                ODPacket packetSend;
                packetSend << ServerNotificationType::clientRejected;
                // No missing room packages: these clients were left out of the seat configuration
                ContentPackageCheck::writeList(packetSend, std::vector<std::string>());
                for(ODSocketClient* client : clientsToRemove)
                {
                    Player* player = client->getPlayer();
                    if(player != nullptr)
                    {
                        OD_LOG_INF("Rejecting player id="
                            + Helper::toString(player->getId())
                            + ", nick=" + player->getNick());
                    }
                    else
                        OD_LOG_INF("Rejecting a client still in the handshake, state=" + client->getState());
                    client->setState("rejected");
                    client->send(packetSend);
                    delete player;
                    client->setPlayer(nullptr);
                }
            }

            ODPacket packetSend;
            packetSend << ServerNotificationType::clientAccepted << ODApplication::turnsPerSecond;
            const std::vector<Player*>& players = gameMap->getPlayers();
            int32_t nbPlayers = players.size();
            packetSend << nbPlayers;
            for (Player* player : players)
            {
                packetSend << player->getNick() << player->getId()
                    << player->getSeat()->getId() << player->getSeat()->getTeamId();
                player->getSeat()->setMapSize(gameMap,gameMap->getMapSizeX(), gameMap->getMapSizeY());
            }
            sendMsg(nullptr, packetSend);

            for (ODSocketClient* client : mSockClients)
            {
                if(!client->isConnected() || (client->getPlayer() == nullptr))
                    continue;

                ODPacket packetSend;
                int seatId = client->getPlayer()->getSeat()->getId();
                packetSend << ServerNotificationType::startGameMode << seatId << mServerMode;
                packetSend << client->supportsCreatureMood();
                packetSend << client->supportsCreatureActivity();
                packetSend << client->supportsCreaturePanel();
                packetSend << client->supportsCreatureProgress();
                packetSend << gameMap->isRelationshipsEnabled();
                packetSend << client->supportsCosmeticEvents();
                packetSend << client->supportsDungeonbookRoster();
                client->send(packetSend);
            }

            // The Game Settings page can change what each seat may build, cast or research
            gameMap->applySkirmishSkillStates();

            // The complete campaign Heartstone gives the keepers the Summon champion spell in the levels
            // with Champion=1 in the Package.cfg of their wing, every level from wing 3 level 3 on (a saved game keeps the availability it was saved with;
            // the last shard found during a level gives the spell at once, LevelScriptRunner grantSummonChampion).
            // The items unlocked by bonus levels are put up for sale once at the merchant of a freshly
            // started level; a saved game brings its waiting items in its Info block.
            if(Campaign::getSingleton().isActive())
            {
                const bool championAvailable = Campaign::getSingleton().isLevelChampionAvailable();
                std::vector<CampaignUnlockedItem> unlockedItems;
                if(mServerMode != ServerMode::ModeGameLoaded)
                    unlockedItems = Campaign::getSingleton().getUnlockedItems();
                for(Seat* seat : gameMap->getSeats())
                {
                    if(seat->isRogueSeat() || (seat->getPlayer() == nullptr) || !seat->getPlayer()->getIsHuman())
                        continue;

                    seat->setSkillAvailability(SkillType::spellSummonChampion, championAvailable, championAvailable);
                    for(const CampaignUnlockedItem& unlocked : unlockedItems)
                    {
                        Quality quality = Quality::poor;
                        if(!parseQuality(unlocked.mQuality, quality) || (quality == Quality::poor))
                            continue;
                        gameMap->addCampaignMerchantGood(seat->getId(), quality, unlocked.mItemId);
                    }
                }
            }

            for(Seat* seat : gameMap->getSeats())
            {
                // We initialize the seats
                seat->initSeat();
            }

            // Every campaign level starts fresh: no creature, gold or merchant stock comes along from the
            // last level won.

            mSeatsConfigured = true;
            gameMap->notifySeatsConfigured();
            break;
        }

        case ClientNotificationType::chat:
        {
            // TODO : handle chat for everybody/allies/player
            // As chat message do not interfere with GameMap, it is OK to send
            // them directly to the clients instead of queuing a ServerNotification
            // to the Server
            std::string chatMsg;
            if(!(packetReceived >> chatMsg))
            {
                OD_LOG_WRN("Ignored chat without a readable message from player=" + clientSocket->getPlayer()->getNick());
                break;
            }
            // Longer messages are cut so that one client cannot flood the others with huge packets
            if(chatMsg.size() > ServerGuards::MAX_CHAT_BYTES)
            {
                OD_LOG_WRN("Cut a chat message of " + Helper::toString(static_cast<uint32_t>(chatMsg.size()))
                    + " bytes from player=" + clientSocket->getPlayer()->getNick());
                chatMsg = ServerGuards::truncateUtf8Bytes(chatMsg, ServerGuards::MAX_CHAT_BYTES);
            }
            int32_t seatId = -1;
            if(clientSocket->getPlayer()->getSeat() != nullptr)
                seatId = clientSocket->getPlayer()->getSeat()->getId();

            ODPacket packetSend;
            const std::string& playerNick = clientSocket->getPlayer()->getNick();
            ServerNotification notif(ServerNotificationType::chat, nullptr);
            notif.mPacket << playerNick << chatMsg << seatId;
            sendAsyncMsg(notif);
            break;
        }
        
        case ClientNotificationType::askEntityPickUp:
        {
            std::string entityName;
            GameEntityType entityType;
            if(!(packetReceived >> entityType >> entityName))
            {
                OD_LOG_WRN("Ignored askEntityPickUp with an incomplete message");
                break;
            }

            Player *player = clientSocket->getPlayer();
            GameEntity* entity = gameMap->getEntityFromTypeAndName(entityType, entityName);
            if(entity == nullptr)
            {
                OD_LOG_ERR("entityType=" + Helper::toString(static_cast<int32_t>(entityType)) + ", entityName=" + entityName);
                break;
            }
            bool allowPickup = entity->tryPickup(player->getSeat());
            if(!allowPickup)
            {
                OD_LOG_INF("player=" + player->getNick()
                        + " could not pickup entity entityType="
                        + Helper::toString(static_cast<int32_t>(entityType))
                        + ", entityName=" + entityName);
                break;
            }

            player->pickUpEntity(entity);
            break;
        }

        case ClientNotificationType::askHandDrop:
        {
            Player *player = clientSocket->getPlayer();
            Tile* tile = gameMap->tileFromPacket(packetReceived);
            if(tile == nullptr)
            {
                OD_LOG_ERR("player seatId=" + Helper::toString(player->getSeat()->getId())
                    + " send wrong tile");
                break;
            }
            unsigned int index = 0;
            // Old clients identify only the tile. New clients identify the held object too.
            if(!packetReceived.endOfPacket())
            {
                int32_t entityType = 0;
                std::string entityName;
                if(!(packetReceived >> entityType >> entityName))
                {
                    OD_LOG_ERR("Incomplete hand drop identity");
                    break;
                }
                index = player->getHandIndex(static_cast<GameEntityType>(entityType), entityName);
            }
            if(!player->isDropHandPossible(tile, index))
            {
                OD_LOG_ERR("player seatId=" + Helper::toString(player->getSeat()->getId())
                    + " could not drop entity in hand on tile "
                    + Tile::displayAsString(tile));
                break;
            }
            player->dropHand(tile, index);
            break;
        }

        case ClientNotificationType::askHandDropAll:
        {
            Player* player = clientSocket->getPlayer();
            Tile* tile = gameMap->tileFromPacket(packetReceived);
            uint32_t count = 0;
            if(tile == nullptr || !(packetReceived >> count) || count <= 1 ||
               count != player->numCreaturesInHand())
            {
                OD_LOG_ERR("Invalid drop-all request");
                break;
            }

            std::vector<GameEntity*> creatures;
            bool valid = true;
            for(uint32_t i = 0; i < count; ++i)
            {
                int32_t entityType;
                std::string entityName;
                if(!(packetReceived >> entityType >> entityName) ||
                   static_cast<GameEntityType>(entityType) != GameEntityType::creature)
                {
                    valid = false;
                    break;
                }

                const unsigned int index = player->getHandIndex(
                    static_cast<GameEntityType>(entityType), entityName);
                if(index >= player->numObjectsInHand() || !player->isDropHandPossible(tile, index))
                {
                    valid = false;
                    break;
                }

                GameEntity* entity = player->getObjectsInHand()[index];
                if(std::find(creatures.begin(), creatures.end(), entity) != creatures.end())
                {
                    valid = false;
                    break;
                }
                creatures.push_back(entity);
            }

            if(!valid || !packetReceived.endOfPacket() || creatures.size() != count)
            {
                OD_LOG_ERR("Rejected drop-all request");
                break;
            }

            for(GameEntity* entity : creatures)
            {
                const unsigned int index = player->getHandIndex(
                    entity->getObjectType(), entity->getName());
                player->dropHand(tile, index);
            }
            break;
        }

        case ClientNotificationType::askPickupWorker:
        {
            Player *player = clientSocket->getPlayer();
            Creature* creature = gameMap->getWorkerToPickupBySeat(player->getSeat());
            if(creature == nullptr)
                break;

            player->pickUpEntity(creature);
            break;
        }

        case ClientNotificationType::askPickupFighter:
        {
            Player *player = clientSocket->getPlayer();
            Creature* creature = gameMap->getFighterToPickupBySeat(player->getSeat());
            if(creature == nullptr)
                break;

            player->pickUpEntity(creature);
            break;
        }

        case ClientNotificationType::askMarkTiles:
        {
            int x1, y1, x2, y2;
            bool isDigSet;
            Player* player = clientSocket->getPlayer();

            if(!(packetReceived >> x1 >> y1 >> x2 >> y2 >> isDigSet))
            {
                OD_LOG_WRN("Ignored askMarkTiles with an incomplete message");
                break;
            }
            // The rectangle may reach beyond the map edge: those places are marked like undiscovered tiles. They are
            // taken from the rectangle as sent, before it is clipped to the map; EdgePlaces bounds them to its reach.
            player->markEdgePlacesForDigging(isDigSet, EdgePlaces::inRectangle(x1, y1, x2, y2,
                gameMap->getMapSizeX(), gameMap->getMapSizeY()), true);
            // Only the part of the rectangle on the map is walked
            if(!ServerGuards::clipRectangleToMap(x1, y1, x2, y2, gameMap->getMapSizeX(), gameMap->getMapSizeY()))
                break;
            std::vector<Tile*> tiles = gameMap->rectangularRegion(x1, y1, x2, y2);
            player->markTilesForDigging(isDigSet, tiles, true);

            break;
        }

        case ClientNotificationType::askSlapEntity:
        {
            GameEntityType entityType;
            std::string entityName;
            float handX;
            float handY;
            Player* player = clientSocket->getPlayer();
            if(!(packetReceived >> entityType >> entityName >> handX >> handY))
            {
                OD_LOG_WRN("Ignored askSlapEntity with an incomplete message");
                break;
            }
            GameEntity* entity = gameMap->getEntityFromTypeAndName(entityType, entityName);
            if(entity == nullptr)
            {
                OD_LOG_WRN("entityType=" + Helper::toString(static_cast<int32_t>(entityType)) + ", entityName=" + entityName);
                break;
            }

            if(!entity->canSlap(player->getSeat()))
            {
                OD_LOG_INF("player seatId=" + Helper::toString(player->getSeat()->getId())
                    + " could not slap entity entityType="
                    + Helper::toString(static_cast<int32_t>(entityType))
                    + ", entityName=" + entityName);
                break;
            }

            // The slap limit of the level script: a slap beyond it is counted but does nothing
            if(!gameMap->getLevelScript().registerSlap(player->getSeat()->getId()))
            {
                OD_LOG_INF("player seatId=" + Helper::toString(player->getSeat()->getId()) + " is over the slap limit of the level");
                break;
            }

            OD_LOG_INF("player seatId=" + Helper::toString(player->getSeat()->getId()) + " slapped entity " + entity->getName());
            MissileBoulder* ball = (entityType == GameEntityType::missileObject) ? dynamic_cast<MissileBoulder*>(entity) : nullptr;
            if(ball != nullptr)
                ball->slapFrom(handX, handY);
            else
                entity->slap();

            ServerNotification notif(ServerNotificationType::entitySlapped, player);
            sendAsyncMsg(notif);
            break;
        }

        case ClientNotificationType::askBuildRoom:
        {
            RoomType type;

            if(!(packetReceived >> type))
            {
                OD_LOG_WRN("Ignored askBuildRoom with an incomplete message");
                break;
            }
            Player* player = clientSocket->getPlayer();
            if(refuseIfDefeated(player))
                break;

            // We check if the room is available. It is not normal to receive a message
            // asking to build an unbuildable room since the client should only display
            // available rooms
            if(!SkillManager::isRoomAvailable(type, player->getSeat()))
            {
                OD_LOG_INF("WARNING: player seatId=" + Helper::toString(player->getSeat()->getId())
                    + " asked to build a room not available: " + RoomManager::getRoomNameFromRoomType(type));
                break;
            }

            if(!RoomManager::buildRoom(gameMap, type, player, packetReceived))
            {
                OD_LOG_INF("WARNING: player seatId=" + Helper::toString(player->getSeat()->getId())
                    + " couldn't build room: " + RoomManager::getRoomNameFromRoomType(type));
                break;
            }
            break;
        }

        case ClientNotificationType::askSellRoomTiles:
        {
            Player* player = clientSocket->getPlayer();
            RoomManager::sellRoomTiles(gameMap, player, packetReceived);
            break;
        }

        case ClientNotificationType::editorAskDestroyRoomTiles:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode"
                    + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }

            RoomManager::sellRoomTilesEditor(gameMap, packetReceived);
            break;
        }

        case ClientNotificationType::askBuildTrap:
        {
            TrapType type;

            if(!(packetReceived >> type))
            {
                OD_LOG_WRN("Ignored askBuildTrap with an incomplete message");
                break;
            }
            Player* player = clientSocket->getPlayer();
            if(refuseIfDefeated(player))
                break;

            // We check if the trap is available. It is not normal to receive a message
            // asking to build an unbuildable trap since the client should only display
            // available rooms
            if(!SkillManager::isTrapAvailable(type, player->getSeat()))
            {
                OD_LOG_INF("WARNING: player seatId=" + Helper::toString(player->getSeat()->getId())
                    + " asked to build a trap not available: " + TrapManager::getTrapNameFromTrapType(type));
                break;
            }

            if(!TrapManager::buildTrap(gameMap, type, player, packetReceived))
            {
                OD_LOG_INF("WARNING: player seatId=" + Helper::toString(player->getSeat()->getId())
                    + " couldn't build trap: " + TrapManager::getTrapNameFromTrapType(type));
                break;
            }

            // If the player is human and do not own a workshop, we warn him
            if(!player->getIsHuman())
                break;

            std::vector<Room*> rooms = gameMap->getRoomsByTypeAndSeat(RoomType::workshop, player->getSeat());
            if(!rooms.empty())
                break;

            ServerNotification *serverNotification = new ServerNotification(
                ServerNotificationType::chatServer, player);

            const std::string msg = Translation::makeReference("msg.trap.workshop");
            serverNotification->mPacket << msg << EventShortNoticeType::genericGameInfo;
            ODServer::getSingleton().queueServerNotification(serverNotification);
            gameMap->fireKeeperLine(player, SoundRelativeKeeperStatements::WorkshopMissing);
            break;
        }

        case ClientNotificationType::askCastSpell:
        {
            SpellType spellType;

            if(!(packetReceived >> spellType))
            {
                OD_LOG_WRN("Ignored askCastSpell with an incomplete message");
                break;
            }
            Player* player = clientSocket->getPlayer();
            if(refuseIfDefeated(player))
                break;

            // We check if the spell is available. It is not normal to receive a message
            // asking to cast an uncastable spell since the client should only display
            // available spells
            if(!SkillManager::isSpellAvailable(spellType, player->getSeat()))
            {
                OD_LOG_WRN("player " + player->getNick()
                    + " asked to cast a spell not available: " + SpellManager::getSpellNameFromSpellType(spellType));
                break;
            }

            uint32_t cooldown = player->getSpellCooldownTurns(spellType);
            if(cooldown > 0)
            {
                OD_LOG_WRN("player " + player->getNick()
                    + " asked to cast a spell " + SpellManager::getSpellNameFromSpellType(spellType) + " before end of cooldown: "
                    + Helper::toString(cooldown));
                break;
            }

            OD_LOG_INF("Player id: " + Helper::toString(player->getSeat()->getId()) + " casts spell " + SpellManager::getSpellNameFromSpellType(spellType));

            if(!SpellManager::castSpell(gameMap, spellType, player, packetReceived))
                break;

            gameMap->getLevelScript().recordEvent("Seat" + Helper::toString(player->getSeat()->getId()),
                "cast:" + SpellManager::getSpellNameFromSpellType(spellType));

            // The keeper's hand throws a spark, only now that the spell was accepted (cosmetic, only for the caster).
            // Like the spell effects it travels as a sound family with the prefix "SpellFx/", no new notification type
            ServerNotification* handNotification = new ServerNotification(ServerNotificationType::playSpatialSound, player);
            handNotification->mPacket << (Spell::SPELL_EFFECT_PREFIX + Spell::HAND_CAST_EFFECT_NAME) << 0 << 0;
            ODServer::getSingleton().queueServerNotification(handNotification);

            uint32_t newCooldown = SpellManager::getSpellCooldown(spellType);
            player->setSpellCooldownTurns(spellType, newCooldown);
            break;
        }

        case ClientNotificationType::askPossessMove:
        {
            Ogre::Vector2 direction;
            if(!(packetReceived >> direction))
            {
                OD_LOG_WRN("Ignored askPossessMove with an incomplete message");
                break;
            }
            Player* player = clientSocket->getPlayer();
            if(!player->isPossessing())
                break;

            Creature* creature = gameMap->getCreature(player->getPossessedCreatureName());
            if(creature == nullptr || creature->getPossessor() != player)
                break;

            creature->possessedMove(direction);
            break;
        }

        case ClientNotificationType::askPossessAttack:
        {
            Ogre::Vector2 aim;
            if(!(packetReceived >> aim))
            {
                OD_LOG_WRN("Ignored askPossessAttack with an incomplete message");
                break;
            }
            Player* player = clientSocket->getPlayer();
            if(!player->isPossessing())
                break;

            Creature* creature = gameMap->getCreature(player->getPossessedCreatureName());
            if(creature == nullptr || creature->getPossessor() != player)
                break;

            creature->possessedAttack(aim);
            break;
        }

        case ClientNotificationType::askPossessSkill:
        {
            uint32_t slot;
            Ogre::Vector2 aim;
            if(!(packetReceived >> slot >> aim))
            {
                OD_LOG_WRN("Ignored askPossessSkill with an incomplete message");
                break;
            }
            Player* player = clientSocket->getPlayer();
            if(!player->isPossessing())
                break;

            Creature* creature = gameMap->getCreature(player->getPossessedCreatureName());
            if(creature == nullptr || creature->getPossessor() != player)
                break;

            creature->possessedUseSkill(slot, aim);
            // The skill bar shows the new recovery at once, not only at the next turn
            creature->sendPossessionSkillBar();
            break;
        }

        case ClientNotificationType::askPossessExit:
        {
            Player* player = clientSocket->getPlayer();
            if(!player->isPossessing())
                break;

            Creature* creature = gameMap->getCreature(player->getPossessedCreatureName());
            if(creature == nullptr || creature->getPossessor() != player)
            {
                // The creature is gone, we only have to tell the client
                player->setPossessedCreatureName(std::string());
                ServerNotification* serverNotification = new ServerNotification(
                    ServerNotificationType::possessionEnd, player);
                const bool lost = true;
                serverNotification->mPacket << lost;
                queueServerNotification(serverNotification);
                break;
            }

            creature->endPossession();
            break;
        }

        case ClientNotificationType::askSellTrapTiles:
        {
            Player* player = clientSocket->getPlayer();
            TrapManager::sellTrapTiles(gameMap, player->getSeat(), packetReceived);
            break;
        }

        case ClientNotificationType::askSandboxTakeHero:
        {
            std::string className;
            uint32_t level;
            if(!(packetReceived >> className >> level))
            {
                OD_LOG_WRN("Ignored askSandboxTakeHero with an incomplete message");
                break;
            }
            gameMap->getSandboxMode().takeHero(clientSocket->getPlayer(), className, level);
            break;
        }

        case ClientNotificationType::askSandboxInvasion:
        {
            bool continual;
            if(!(packetReceived >> continual))
            {
                OD_LOG_WRN("Ignored askSandboxInvasion with an incomplete message");
                break;
            }
            gameMap->getSandboxMode().startInvasion(clientSocket->getPlayer(), continual);
            break;
        }

        case ClientNotificationType::askSetPlayerSettings:
        {
            // The central check before the switch makes sure the player has a seat
            Seat* playerSeat = clientSocket->getPlayer()->getSeat();
            bool koCreatures;
            if(!(packetReceived >> koCreatures))
            {
                OD_LOG_WRN("Ignored askSetPlayerSettings without a readable value");
                break;
            }
            playerSeat->setPlayerSettings(koCreatures);
            break;
        }

        case ClientNotificationType::editorAskDestroyTrapTiles:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode"
                    + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }

            TrapManager::sellTrapTilesEditor(gameMap, packetReceived);
            break;
        }

        case ClientNotificationType::ackNewTurn:
        {
            int64_t turn;
            if(!(packetReceived >> turn))
            {
                OD_LOG_WRN("Ignored ackNewTurn without a readable turn");
                break;
            }
            clientSocket->setLastTurnAck(turn);
            break;
        }

        case ClientNotificationType::askDungeonbookRoster:
        {
            if(mServerState != ServerState::StateGame || !clientSocket->supportsDungeonbookRoster() ||
               clientSocket->getPlayer() == nullptr || clientSocket->getPlayer()->getSeat() == nullptr)
                return false;
            bool open = false;
            if(!(packetReceived >> open))
            {
                OD_LOG_WRN("Ignored askDungeonbookRoster with an incomplete message");
                break;
            }
            clientSocket->setDungeonbookRosterOpen(open);
            if(open)
                notifyDungeonbookRoster(gameMap, clientSocket->getPlayer());
            break;
        }

        case ClientNotificationType::askOpenRaidGate:
        {
            // Only the attacked keeper may open the gate early (RaidManager checks the seat)
            if(mServerState != ServerState::StateGame || clientSocket->getPlayer() == nullptr ||
               clientSocket->getPlayer()->getSeat() == nullptr)
                break;
            gameMap->getRaid().openGateEarly(clientSocket->getPlayer()->getSeat()->getId());
            break;
        }

        case ClientNotificationType::askTutorialInput:
        {
            // An input of the keeper for the tutorial and the campaign hints: only the known inputs of the own seat count
            std::string inputEvent;
            if(mServerState != ServerState::StateGame || clientSocket->getPlayer() == nullptr ||
               clientSocket->getPlayer()->getSeat() == nullptr || !(packetReceived >> inputEvent))
                break;
            if(!LevelScript::isPlayerInputEvent(inputEvent))
            {
                OD_LOG_WRN("Ignored askTutorialInput with the unknown input " + inputEvent);
                break;
            }
            gameMap->getLevelScript().recordSeatEvent(clientSocket->getPlayer()->getSeat()->getId(), inputEvent);
            break;
        }

        case ClientNotificationType::askCombatGroupEdit:
        {
            // A command of the group window: only for the keeper's own seat; the group manager checks the mode, the
            // creature and the group, and the groups come back with the next seat update
            if(mServerState != ServerState::StateGame || clientSocket->getPlayer() == nullptr ||
               clientSocket->getPlayer()->getSeat() == nullptr || clientSocket->getPlayer()->getHasLost())
                break;
            const int32_t seatId = clientSocket->getPlayer()->getSeat()->getId();
            CombatGroupManager& groups = gameMap->getCombatGroups();
            uint32_t operation = 0;
            if(!(packetReceived >> operation))
            {
                OD_LOG_WRN("Ignored askCombatGroupEdit without an operation");
                break;
            }
            switch(static_cast<CombatGroupOperation>(operation))
            {
                case CombatGroupOperation::setMode:
                {
                    bool manual = false;
                    if((packetReceived >> manual) && packetReceived.endOfPacket())
                        groups.setManualMode(seatId, manual);
                    else
                        OD_LOG_WRN("Ignored askCombatGroupEdit setMode with an incomplete message");
                    break;
                }
                case CombatGroupOperation::moveMember:
                {
                    std::string creatureName;
                    uint32_t groupId = 0;
                    if((packetReceived >> creatureName >> groupId) && packetReceived.endOfPacket() &&
                       ServerGuards::isNameAllowed(creatureName))
                        groups.moveMember(seatId, creatureName, groupId);
                    else
                        OD_LOG_WRN("Ignored askCombatGroupEdit moveMember with an invalid message");
                    break;
                }
                case CombatGroupOperation::createGroup:
                {
                    if(packetReceived.endOfPacket())
                        groups.createGroup(seatId);
                    else
                        OD_LOG_WRN("Ignored askCombatGroupEdit createGroup with extra data");
                    break;
                }
                case CombatGroupOperation::removeGroup:
                {
                    uint32_t groupId = 0;
                    if((packetReceived >> groupId) && packetReceived.endOfPacket())
                        groups.removeGroup(seatId, groupId);
                    else
                        OD_LOG_WRN("Ignored askCombatGroupEdit removeGroup with an incomplete message");
                    break;
                }
                case CombatGroupOperation::setLeader:
                {
                    uint32_t groupId = 0;
                    std::string creatureName;
                    if((packetReceived >> groupId >> creatureName) && packetReceived.endOfPacket() &&
                       ServerGuards::isNameAllowed(creatureName))
                        groups.setChosenLeader(seatId, groupId, creatureName);
                    else
                        OD_LOG_WRN("Ignored askCombatGroupEdit setLeader with an invalid message");
                    break;
                }
                default:
                    OD_LOG_WRN("Ignored askCombatGroupEdit with the unknown operation " + Helper::toString(operation));
                    break;
            }
            break;
        }

        case ClientNotificationType::askCreatureInfos:
        {
            std::string name;
            bool refreshEachTurn;
            if(!(packetReceived >> name >> refreshEachTurn))
            {
                OD_LOG_WRN("Ignored askCreatureInfos with an incomplete message");
                break;
            }
            std::vector<std::string>& creatures = mCreaturesInfoWanted[clientSocket];

            std::vector<std::string>::iterator it = std::find(creatures.begin(), creatures.end(), name);
            if(refreshEachTurn && (it == creatures.end()))
            {
                // The list is kept for every turn: its names and its length are bounded
                if(!ServerGuards::isNameAllowed(name) ||
                   !ServerGuards::canAddEntry(creatures.size(), ServerGuards::MAX_INFO_SUBSCRIPTIONS))
                {
                    OD_LOG_WRN("Ignored askCreatureInfos subscription, list size="
                        + Helper::toString(static_cast<uint32_t>(creatures.size())));
                    break;
                }
                creatures.push_back(name);
            }
            else if(!refreshEachTurn && (it != creatures.end()))
                creatures.erase(it);

            break;
        }

        case ClientNotificationType::askTileInfos:
        {
            int xx;
            int yy;
            bool refreshEachTurn;
            if(!(packetReceived >> xx >> yy >> refreshEachTurn))
            {
                OD_LOG_WRN("Ignored askTileInfos with an incomplete message");
                break;
            }
            std::vector<std::pair<int,int>>& tiles = mTilesInfoWanted[clientSocket];

            std::vector<std::pair<int,int>>::iterator it = std::find(tiles.begin(), tiles.end(), std::pair<int,int>(xx,yy));
            if(refreshEachTurn && (it == tiles.end()))
            {
                // The list is kept for every turn: only tiles on the map, and a bounded number of them
                if(!ServerGuards::isTileOnMap(xx, yy, gameMap->getMapSizeX(), gameMap->getMapSizeY()) ||
                   !ServerGuards::canAddEntry(tiles.size(), ServerGuards::MAX_INFO_SUBSCRIPTIONS))
                {
                    OD_LOG_WRN("Ignored askTileInfos subscription x=" + Helper::toString(xx) + ", y="
                        + Helper::toString(yy) + ", list size=" + Helper::toString(static_cast<uint32_t>(tiles.size())));
                    break;
                }
                tiles.push_back(std::pair<int,int>(xx,yy));
            }
            else if(!refreshEachTurn && (it != tiles.end()))
                tiles.erase(it);

            break;
        }

        
        case ClientNotificationType::askSaveMap:
        {
            Player* player = clientSocket->getPlayer();
            // Only the player allowed to configure the game can save games
            if(mPlayerConfig != player)
                break;

            // A player who possesses a creature cannot save the game (F5 and the options menu do nothing then)
            if(player->isPossessing())
                break;

            // We only allow to save game if launching in client+server mode
            if(ODClient::getSingletonPtr() == nullptr)
                break;
            if(!ODClient::getSingleton().isConnected())
                break;
            std::string receivedFilePath;
            std::string receivedFileLevel;
            if(!(packetReceived >> receivedFilePath))
            {
                OD_LOG_WRN("Ignored askSaveMap with an incomplete message");
                break;
            }
            if(!(packetReceived >> receivedFileLevel))
            {
                OD_LOG_WRN("Ignored askSaveMap with an incomplete message");
                break;
            }
            // In editor mode, we don't allow a player to have creatures in hand while saving map
            if((mServerMode == ServerMode::ModeEditor) &&
                (player->numObjectsInHand() > 0))
            {
                // We cannot save the map
                const std::string msg = Translation::makeReference("msg.map.handfull");
                ServerNotification notif(ServerNotificationType::chatServer, player);
                notif.mPacket << msg << EventShortNoticeType::genericGameInfo;
                sendAsyncMsg(notif);
                break;
            }
            // A save under a new name needs a file name: with an empty name the folder itself would become the
            // target, and the map would be written next to the folder under the folder's name
            if((mServerMode == ServerMode::ModeEditor) && !(receivedFilePath.empty() && receivedFileLevel.empty())
                && !LevelFileNameInput::namesFile(receivedFileLevel))
            {
                const std::string msg = Translation::makeReference("msg.map.noname");
                ServerNotification notif(ServerNotificationType::chatServer, player);
                notif.mPacket << msg << EventShortNoticeType::genericGameInfo;
                sendAsyncMsg(notif);
                break;
            }

            boost::filesystem::path levelSave;
            std::string levelSaveText;
            bool saveOk = true;
            // True when the editor save of a shipped level was turned into an own copy
            bool savedAsCopy = false;
            // Building the path can throw (a name that cannot be converted): that must not end the server thread
            try
            {
                const boost::filesystem::path levelPath(gameMap->getLevelFileName());
                std::string fileLevel = levelPath.filename().string();
                if(mServerMode == ServerMode::ModeEditor)
                {
                    const bool saveAs = !(receivedFilePath=="" && receivedFileLevel=="");
                    if(!saveAs)
                    {
                        // In editor mode, we save in the original folder (a shipped level only with the hidden
                        // option, see resolveEditorSaveTarget below)
                        levelSave = levelPath;

                        // // If the level was not a custom one, we save it as a custom one now.
                        // // Note: We don't compare for official levels path, as they may be relative and unreliable.
                        // std::string levelStr = levelSave.string();
                        // ResourceManager& resMgr = ResourceManager::getSingleton();
                        // bool skirmishLevelType = (levelStr.find("skirmish") != std::string::npos);
                        // if (skirmishLevelType) {
                        //     if (levelStr.find(resMgr.getUserLevelPathSkirmish()) == std::string::npos) {
                        //         levelSave = boost::filesystem::path(resMgr.getUserLevelPathSkirmish() + fileLevel);
                        //     }
                        // }
                        // else if (levelStr.find(resMgr.getUserLevelPathMultiplayer()) == std::string::npos) {
                        //     levelSave = boost::filesystem::path(resMgr.getUserLevelPathMultiplayer() + fileLevel);
                        // }
                    }
                    else
                    {
                        levelSave = boost::filesystem::path(receivedFilePath) /  receivedFileLevel;

                    }
                    // A shipped level is never written without the hidden option: the save becomes an own copy in
                    // the user level folder. A save under a new name gets the extension of the player maps.
                    const OfficialLevels::EditorSaveTarget saveTarget =
                        MapHandler::resolveEditorSaveTarget(levelSave.string(), saveAs, mEditOfficialLevels);
                    levelSave = boost::filesystem::path(saveTarget.mPath);
                    savedAsCopy = saveTarget.mRedirected;
                    OD_LOG_INF( levelSave.string() + '\n');
                }
                else
                {
                    // We save in the saved game folder
                    static std::locale loc(std::wcout.getloc(), new boost::posix_time::time_facet("%Y-%m-%d_%H%M%S"));

                    std::ostringstream ss;
                    ss.imbue(loc);
                    ss << boost::posix_time::second_clock::local_time() << "-";
                    switch(mServerMode)
                    {
                        case ServerMode::ModeGameSinglePlayer:
                            ss << SAVEGAME_SKIRMISH_PREFIX;
                            ss << fileLevel;
                            break;
                        case ServerMode::ModeGameMultiPlayer:
                            ss << SAVEGAME_MULTIPLAYER_PREFIX;
                            ss << fileLevel;
                            break;
                        case ServerMode::ModeGameLoaded:
                        {
                            // We look for the Skirmish or multiplayer prefix and keep it.
                            size_t indexSk = fileLevel.find(SAVEGAME_SKIRMISH_PREFIX);
                            size_t indexMp = fileLevel.find(SAVEGAME_MULTIPLAYER_PREFIX);
                            if((indexSk != std::string::npos) && (indexMp == std::string::npos))
                            {
                                // Skirmish savegame
                                ss << SAVEGAME_SKIRMISH_PREFIX;
                                ss << fileLevel.substr(indexSk + SAVEGAME_SKIRMISH_PREFIX.length());

                            }
                            else if((indexSk == std::string::npos) && (indexMp != std::string::npos))
                            {
                                // Multiplayer savegame
                                ss << SAVEGAME_MULTIPLAYER_PREFIX;
                                ss << fileLevel.substr(indexMp + SAVEGAME_MULTIPLAYER_PREFIX.length());
                            }
                            else if((indexSk != std::string::npos) && (indexMp != std::string::npos))
                            {
                                // We found both prefixes. That can happen if the name contains the other
                                // prefix. Because of filename construction, we know that the lowest is the good
                                if(indexSk < indexMp)
                                {
                                    ss << SAVEGAME_SKIRMISH_PREFIX;
                                    ss << fileLevel.substr(indexSk + SAVEGAME_SKIRMISH_PREFIX.length());
                                }
                                else
                                {
                                    ss << SAVEGAME_MULTIPLAYER_PREFIX;
                                    ss << fileLevel.substr(indexMp + SAVEGAME_MULTIPLAYER_PREFIX.length());
                                }
                            }
                            else
                            {
                                // We couldn't find any prefix. That's not normal
                                OD_LOG_ERR("fileLevel=" + fileLevel);
                                ss << fileLevel;
                            }
                            break;
                        }
                        default:
                            OD_LOG_ERR("mode=" + Helper::toString(static_cast<int>(mServerMode)));
                            ss << fileLevel;
                            break;
                    }
                    // A game played on an own map (.mmap) is saved as .level, the extension the Load menu lists
                    std::string savePath = ResourceManager::getSingleton().getSaveGamePath()
                        + OfficialLevels::toSavedGameName(ss.str());
                    levelSave = boost::filesystem::path(savePath);
                }
                levelSaveText = levelSave.string();
            }
            catch(const std::exception& e)
            {
                OD_LOG_ERR(std::string("Couldn't build the path to save the map: ") + e.what());
                saveOk = false;
            }

            // The map is written to a temp file first and replaces the old file only when it is complete; the .bak
            // is made from the complete old file. The error_code variants (in SafeSave) keep a file system error
            // (read-only folder, locked file) from ending the server thread with an exception.
            if(saveOk)
            {
                std::string saveError;
                SafeSave::Writer writer = std::bind(MapHandler::writeGameMapToFile, std::placeholders::_1, std::ref(*gameMap));
                saveOk = SafeSave::replaceFile(levelSave, writer, saveError);
                if(!saveOk)
                    OD_LOG_ERR("Couldn't save " + levelSaveText + ": " + saveError);
            }

            std::string msg = Translation::makeReference("msg.map.saved", {{"path", levelSaveText}});
            if (!saveOk)
            {
                msg = Translation::makeReference("msg.map.failed", {{"path", levelSaveText}});
            }
            else if(savedAsCopy)
            {
                // The next saves go to the copy, the shipped level stays as it is
                gameMap->setLevelFileName(levelSaveText);
                msg = Translation::makeReference("msg.map.copy", {{"path", levelSaveText}});
            }
            // We notify all the players that the game was saved successfully
            ServerNotification notif(ServerNotificationType::chatServer, nullptr);
            notif.mPacket << msg << EventShortNoticeType::genericGameInfo;
            sendAsyncMsg(notif);
            break;
        }


    case ClientNotificationType::notifyTileRevealed:
    {
        
        int xx;
        int yy;
 
        int seatId;
        if(!(packetReceived >> xx >> yy))
        {
            OD_LOG_WRN("Ignored notifyTileRevealed without readable coordinates");
            break;
        }
        seatId = clientSocket->getPlayer()->getSeat()->getId();
        // The coordinates come from the client: a tile or a seat outside of the arrays of the map must not be written to
        if((gameMap->everVisitedFlagPool == nullptr) ||
           !ServerGuards::isTileOnMap(xx, yy, gameMap->getMapSizeX(), gameMap->getMapSizeY()) ||
           !ServerGuards::isSeatIndexValid(seatId, gameMap->everVisitedFlagPool[xx][yy].size()))
        {
            OD_LOG_WRN("Ignored revealed tile x=" + Helper::toString(xx) + ", y=" + Helper::toString(yy)
                + " of seat id=" + Helper::toString(seatId));
            break;
        }
        gameMap->everVisitedFlagPool[xx][yy][seatId] = true;


        break;
    }

        
        case ClientNotificationType::createAllEntities:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode" + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            if(mDraggableTileContainer == nullptr)
            {
                OD_LOG_WRN("Ignored createAllEntities without a draggable tile container");
                break;
            }
            mDraggableTileContainer->createAllEntities();
            Player* player = clientSocket->getPlayer();
            ServerNotification *notif = new ServerNotification(ServerNotificationType::pingCreateAllEntities, player);
            ODServer::getSingleton().queueServerNotification(notif);          
            break;
        }

        case ClientNotificationType::editorAskCreateDraggableTileContainer:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode" + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }

            int sizeX;
            int sizeY;
            int posX;
            int posY;
            int TileMarkerMinX;
            int TileMarkerMinY;
            int TileMarkerMaxX;
            int TileMarkerMaxY;            
            if(!(packetReceived >> sizeX >> sizeY >> posX >> posY >> TileMarkerMinX>> TileMarkerMinY >> TileMarkerMaxX>>TileMarkerMaxY))
            {
                OD_LOG_WRN("Ignored editorAskCreateDraggableTileContainer with an incomplete message");
                break;
            }
            // The container copies a part of the map: it cannot be empty or larger than the map
            if((sizeX <= 0) || (sizeY <= 0) || (sizeX > gameMap->getMapSizeX()) || (sizeY > gameMap->getMapSizeY()))
            {
                OD_LOG_WRN("Ignored draggable tile container of size " + Helper::toString(sizeX) + "x"
                    + Helper::toString(sizeY));
                break;
            }
            if(mDraggableTileContainer==nullptr)
            {
                mDraggableTileContainer= new DraggableTileContainer(true);
                mDraggableTileContainer->createNewMap(sizeX, sizeY);
                mDraggableTileContainer->setPosition(Ogre::Vector2(posX,posY));
                for(Seat* ss : gameMap->getSeats())
                    mDraggableTileContainer->addSeat(ss);
                Player* player = clientSocket->getPlayer();
                const std::vector<Seat*>& seats = mDraggableTileContainer->getSeats();
                // TODO: from paul424 : uncomment this code section and allow
                // a proper distinction between tiles from gameMap and draggableTileContainer
                // in Seat::notifyChangedVisibleTiles()
                for (int jj = 0; jj < mDraggableTileContainer->getMapSizeY(); ++jj)
                {
                    for (int ii = 0; ii < mDraggableTileContainer->getMapSizeX(); ++ii)
                    {
                        Tile* tile = mDraggableTileContainer->getTile(ii,jj);
                        tile->setSeats(seats);
                    }
                }
                for (Seat* seat : mDraggableTileContainer->getSeats())
                {
                    seat->setMapSize( mDraggableTileContainer, mDraggableTileContainer->getMapSizeX(), mDraggableTileContainer->getMapSizeY());
                    for (int jj = 0; jj < mDraggableTileContainer->getMapSizeY(); ++jj)
                    {
                        for (int ii = 0; ii < mDraggableTileContainer->getMapSizeX(); ++ii)
                        {
                            mDraggableTileContainer->getTile(ii,jj)->notifyVision(seat, NodeType::MDTC_NODE);
                        }
                    }

                    seat->sendVisibleTiles();
                }            
                ServerNotification notif(ServerNotificationType::pingCreateDraggableTileContainer, player);
                notif.mPacket << sizeX << sizeY << posX << posY << TileMarkerMinX<< TileMarkerMinY << TileMarkerMaxX<<TileMarkerMaxY;
                sendAsyncMsg(notif);
            }
            break;
            
        }
        case ClientNotificationType::editorAskDeleteDraggableTileContainer:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode" + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            if(mDraggableTileContainer!=nullptr)
            {
                delete mDraggableTileContainer;
                mDraggableTileContainer=nullptr;  
                Player* player = clientSocket->getPlayer();
                ServerNotification* notif = new ServerNotification(ServerNotificationType::pingDeleteDraggableTileContainer, player);
                ODServer::getSingleton().queueServerNotification(notif);                                
            }      

            break;
        }
       
                
        case ClientNotificationType::editorAskSetRoundedPositionDraggableTileContainer:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode" + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }

            Ogre::Real posX;
            Ogre::Real posY;
            Ogre::Real offsetX;
            Ogre::Real offsetY;
            if(!(packetReceived >> posX >> posY >> offsetX >> offsetY))
            {
                OD_LOG_WRN("Ignored editorAskSetRoundedPositionDraggableTileContainer with an incomplete message");
                break;
            }
            if(mDraggableTileContainer!=nullptr)
            {
                mDraggableTileContainer->setRoundedPosition(Ogre::Vector2(posX, posY),Ogre::Vector2(offsetX, offsetY));
            }
            Player* player = clientSocket->getPlayer();
            ServerNotification notif(ServerNotificationType::pingEditorAskSetRoundedPositionDraggableTileContainer, player);
            notif.mPacket << posX << posY << offsetX << offsetY;
            sendAsyncMsg(notif);            
            break;
        }

        
        case ClientNotificationType::editorAskMoveDeltaDraggableTileContainer:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode" + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }

            int sizeX;
            int sizeY;
            if(!(packetReceived >> sizeX >> sizeY))
            {
                OD_LOG_WRN("Ignored editorAskMoveDeltaDraggableTileContainer with an incomplete message");
                break;
            }
            if(mDraggableTileContainer!=nullptr)
            {
                mDraggableTileContainer->moveDelta(Ogre::Vector2(sizeX, sizeY));
            }
            break;
        }
        
        case ClientNotificationType::editorAskChangeTile:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode" + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            int x1, y1;
            TileType tileType;
            double tileFullness;
            int seatId;
            uint32_t goldDensity = Tile::GOLD_DENSITY_DEFAULT;

            if(!(packetReceived >> x1 >> y1 >> tileType >> tileFullness >> seatId >> goldDensity))
            {
                OD_LOG_WRN("Ignored editorAskChangeTile with an incomplete message");
                break;
            }
            Tile* selectedTile = gameMap->getTile(x1,y1);
            // The count value is no tile type, and the fullness and the seat have to be usable
            if(!isEditorTileChangeValid(gameMap, tileType, tileFullness, seatId))
            {
                OD_LOG_WRN("Ignored editorAskChangeTile with an invalid tile type, fullness or seat");
                break;
            }
            if(selectedTile == nullptr)
            {
                OD_LOG_WRN("Ignored editorAskChangeTile outside of the map x=" + Helper::toString(x1)
                    + ", y=" + Helper::toString(y1));
                break;
            }
            Seat* seat = nullptr;
            if(seatId != -1)
                seat = gameMap->getSeatById(seatId);

            // We do not change tile where there is something
            if((selectedTile->numEntitiesInTile() > 0) &&
               ((tileFullness > 0.0) || (tileType == TileType::lava) || (tileType == TileType::water)))
                break;
            if(selectedTile->getCoveringBuilding() != nullptr)
                break;
            {            
                selectedTile->setType(tileType);
                // The density only applies to gold tiles (setType reset it for every other type)
                if(tileType == TileType::gold)
                    selectedTile->setGoldDensity(goldDensity);
                selectedTile->setFullness(tileFullness);
                if(seat != nullptr)
                    selectedTile->claimTile(seat);
                else
                    selectedTile->unclaimTile();

                selectedTile->computeTileVisual();
 
                const std::vector<Seat*>& seats = gameMap->getSeats();
                for(Seat* seat : seats)
                {
                    if(seat->getPlayer() == nullptr)
                        continue;
                    if(!seat->getPlayer()->getIsHuman())
                        continue;

                    ServerNotification notif(ServerNotificationType::refreshTiles, seat->getPlayer());
                    notif.mPacket << 1;
                    notif.mPacket << gameMap->getNodeType();
                    gameMap->tileToPacket(notif.mPacket, selectedTile);
                    seat->updateTileStateForSeat(selectedTile, true);
                    selectedTile->exportToPacketForUpdate(notif.mPacket, seat);
                
                    sendAsyncMsg(notif);
                }
            }
            break;
        }
        case ClientNotificationType::editorAskChangeTiles:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode" + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            int x1, y1, x2, y2;
            TileType tileType;
            double tileFullness;
            int seatId;
            uint32_t goldDensity = Tile::GOLD_DENSITY_DEFAULT;

            if(!(packetReceived >> x1 >> y1 >> x2 >> y2 >> tileType >> tileFullness >> seatId >> goldDensity))
            {
                OD_LOG_WRN("Ignored editorAskChangeTiles with an incomplete message");
                break;
            }
            // Only the part of the rectangle on the map is walked, the count value is no tile type, and the
            // fullness and the seat have to be usable
            if(!isEditorTileChangeValid(gameMap, tileType, tileFullness, seatId))
            {
                OD_LOG_WRN("Ignored editorAskChangeTiles with an invalid tile type, fullness or seat");
                break;
            }
            if(!ServerGuards::clipRectangleToMap(x1, y1, x2, y2, gameMap->getMapSizeX(), gameMap->getMapSizeY()))
                break;
            std::vector<Tile*> selectedTiles = gameMap->rectangularRegion(x1, y1, x2, y2);
            std::vector<Tile*> affectedTiles;
            Seat* seat = nullptr;
            if(seatId != -1)
                seat = gameMap->getSeatById(seatId);

            for(Tile* tile : selectedTiles)
            {
                // We do not change tiles where there is something
                if((tile->numEntitiesInTile() > 0) &&
                   ((tileFullness > 0.0) || (tileType == TileType::lava) || (tileType == TileType::water)))
                    continue;
                if(tile->getCoveringBuilding() != nullptr)
                    continue;

                affectedTiles.push_back(tile);
                tile->setType(tileType);
                // The density only applies to gold tiles (setType reset it for every other type)
                if(tileType == TileType::gold)
                    tile->setGoldDensity(goldDensity);
                tile->setFullness(tileFullness);
                if(seat != nullptr)
                    tile->claimTile(seat);
                else
                    tile->unclaimTile();

                tile->computeTileVisual();
            }
            if(!affectedTiles.empty())
            {
                uint32_t nbTiles = affectedTiles.size();
                const std::vector<Seat*>& seats = gameMap->getSeats();
                for(Seat* seat : seats)
                {
                    if(seat->getPlayer() == nullptr)
                        continue;
                    if(!seat->getPlayer()->getIsHuman())
                        continue;

                    ServerNotification notif(ServerNotificationType::refreshTiles, seat->getPlayer());
                    notif.mPacket << nbTiles;
                    notif.mPacket << gameMap->getNodeType();                    
                    for(Tile* tile : affectedTiles)
                    {
                        gameMap->tileToPacket(notif.mPacket, tile);
                        seat->updateTileStateForSeat(tile, false);
                        tile->exportToPacketForUpdate(notif.mPacket, seat);

                    }
                    sendAsyncMsg(notif);
                }
            }
            break;
        }

        case ClientNotificationType::editorAskCopyRoom:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode"
                    + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            if(mDraggableTileContainer == nullptr)
            {
                OD_LOG_WRN("Ignored editorAskCopyRoom without a draggable tile container");
                break;
            }
    
            for(Room* room : mDraggableTileContainer->mRooms)
            {
                ODPacket auxPacket;
                int32_t seatId =(room->getSeat() == nullptr) ? -1 : room->getSeat()->getId();
                RoomType roomType = room->getType() ;
                uint32_t nbTiles = room->getCoveredTiles().size();
                auxPacket<< seatId;
                auxPacket<< nbTiles;
                for(Tile* tile: room->getCoveredTiles())
                {           
                    // we mock up :
                    // dtc.tileToPacket(auxPacket, tile);
                    // modulo postion of draggableTileContainer
                    int32_t xx = tile->getX() + mDraggableTileContainer->getPosition().x;
                    int32_t yy = tile->getY() + mDraggableTileContainer->getPosition().y;
                    auxPacket<< xx;
                    auxPacket<< yy;            
                }
                Player* player = clientSocket->getPlayer();
                if(!RoomManager::buildRoomEditor(gameMap, roomType, auxPacket))
                {
                    OD_LOG_INF("WARNING: player seatId=" + Helper::toString((player->getSeat() == nullptr) ? -1 : player->getSeat()->getId())
                               + " couldn't build room: " + RoomManager::getRoomNameFromRoomType(roomType));
                    break;
                }
            }
            
            break;
        }

        
        case ClientNotificationType::editorAskBuildRoom:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode"
                    + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            RoomType type;

            if(!(packetReceived >> type))
            {
                OD_LOG_WRN("Ignored editorAskBuildRoom with an incomplete message");
                break;
            }

            Player* player = clientSocket->getPlayer();
            if(!RoomManager::buildRoomEditor(gameMap, type, packetReceived))
            {
                OD_LOG_INF("WARNING: player seatId=" + Helper::toString((player->getSeat() == nullptr) ? -1 : player->getSeat()->getId())
                    + " couldn't build room: " + RoomManager::getRoomNameFromRoomType(type));
                break;
            }
            break;
        }

        case ClientNotificationType::editorAskCopyTrap:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode"
                    + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }            
            if(mDraggableTileContainer == nullptr)
            {
                OD_LOG_WRN("Ignored editorAskCopyTrap without a draggable tile container");
                break;
            }
            for(Trap* trap : mDraggableTileContainer->mTraps)
            {
                ODPacket auxPacket;
                int seatId =(trap->getSeat() == nullptr) ? -1 : trap->getSeat()->getId();
                TrapType trapType = trap->getType();
                auxPacket<< seatId;
                uint32_t nt =  trap->getCoveredTiles().size();
                auxPacket<< nt;
                for(Tile* tile : trap->getCoveredTiles())
                {                          

                    std::map<Tile*, TileData*>::iterator it = trap->mTileData.find(tile);
                    if(it == trap->mTileData.end())
                    {
                        OD_LOG_ERR("building=" + trap->getName() + ", tile=" + Tile::displayAsString(tile));
                        continue;
                    }
                    TileData* tileData = it->second;
                    TrapTileData* trapTileData = static_cast<TrapTileData*>(tileData);
                    // we mock up :
                    // mDraggableTileContainer->tileToPacket(auxPacket, tile);
                    // modulo postion of mDraggableTileContainer
                    int32_t xx = tile->getX() + mDraggableTileContainer->getPosition().x;
                    int32_t yy = tile->getY() + mDraggableTileContainer->getPosition().y;
                    auxPacket<< xx;
                    auxPacket<< yy;
                    // isActive = trapTileData->isActivated();            
                    // auxPacket<< isActive;

                }        
                Player* player = clientSocket->getPlayer();
                if(!TrapManager::buildTrapEditor(gameMap, trapType, auxPacket))
                {
                    OD_LOG_INF("WARNING: player seatId=" + Helper::toString((player->getSeat() == nullptr) ? -1 : player->getSeat()->getId())
                               + " couldn't build trap: " + TrapManager::getTrapNameFromTrapType(trapType));
                    break;
                }        
            }
            break;
        }

        case ClientNotificationType::editorAskBuildTrap:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode"
                    + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            TrapType type;

            if(!(packetReceived >> type))
            {
                OD_LOG_WRN("Ignored editorAskBuildTrap with an incomplete message");
                break;
            }

            Player* player = clientSocket->getPlayer();
            if(!TrapManager::buildTrapEditor(gameMap, type, packetReceived))
            {
                OD_LOG_INF("WARNING: player seatId=" + Helper::toString((player->getSeat() == nullptr) ? -1 : player->getSeat()->getId())
                    + " couldn't build trap: " + TrapManager::getTrapNameFromTrapType(type));
                break;
            }
            break;
        }
        // TODO: make the editorAskBuildTrapWithActivation use the isActive
        // information from ODPacket stream, in that way it should be diffrent
        // editorAskBuildTrap, now those "methods" are the same 
        case ClientNotificationType::editorAskBuildTrapWithActivation:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode"
                    + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            TrapType type;

            if(!(packetReceived >> type))
            {
                OD_LOG_WRN("Ignored editorAskBuildTrapWithActivation with an incomplete message");
                break;
            }

            Player* player = clientSocket->getPlayer();
            if(!TrapManager::buildTrapEditor(gameMap, type, packetReceived))
            {
                OD_LOG_INF("WARNING: player seatId=" + Helper::toString((player->getSeat() == nullptr) ? -1 : player->getSeat()->getId())
                    + " couldn't build trap: " + TrapManager::getTrapNameFromTrapType(type));
                break;
            }
            break;
        }
        
        case ClientNotificationType::editorAskRevealTiles:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode"
                           + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            if(mDraggableTileContainer == nullptr)
            {
                OD_LOG_WRN("Ignored editorAskRevealTiles without a draggable tile container");
                break;
            }
            unsigned int x1, y1;

            unsigned int length, width;

            length = mDraggableTileContainer->getMapSizeX();
            
            width = mDraggableTileContainer->getMapSizeY();
            
            if(!(packetReceived >> x1 >> y1))
            {
                OD_LOG_WRN("Ignored editorAskRevealTiles with an incomplete message");
                break;
            }

            gameMap->copyTilesWithOffsetInto( mDraggableTileContainer, 0, 0, length, width, mDraggableTileContainer->getPosition().x, mDraggableTileContainer->getPosition().y);
            
            if( mDraggableTileContainer->getMapSizeX()!=0 && mDraggableTileContainer->getMapSizeY()!=0)
            {
                uint32_t nbTiles =  mDraggableTileContainer->getMapSizeX() * mDraggableTileContainer->getMapSizeY();
                const std::vector<Seat*>& seats = gameMap->getSeats();
                for(Seat* seat : seats)
                {
                    if(seat->getPlayer() == nullptr)
                        continue;
                    if(!seat->getPlayer()->getIsHuman())
                        continue;

                    ServerNotification notif (ServerNotificationType::revealTiles, seat->getPlayer());
                    notif.mPacket << nbTiles;
                    for(int ii =0 ; ii <  mDraggableTileContainer->getMapSizeX(); ++ii)
                        for(int jj =0 ; jj <  mDraggableTileContainer->getMapSizeY(); ++jj)
                        {
                            Tile* tile = mDraggableTileContainer->getTile(ii,jj);
                            mDraggableTileContainer->tileToPacket(notif.mPacket, tile);
                            notif.mPacket << tile->getType() << tile->getFullness() << ((tile->getSeat() == nullptr) ? -1 : tile->getSeat()->getId()) << tile->getTileVisual() << tile->getGoldDensity();
                        }
                    sendAsyncMsg(notif);
                }
            }            
            break;
        }
        case ClientNotificationType::editorAskRevealRooms:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode"
                           + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            if(mDraggableTileContainer == nullptr)
            {
                OD_LOG_WRN("Ignored editorAskRevealRooms without a draggable tile container");
                break;
            }
            unsigned int x1, y1, x2, y2;
            uint32_t nbRooms;
            if(!(packetReceived >> x1 >> y1 >> x2 >> y2))
            {
                OD_LOG_WRN("Ignored editorAskRevealRooms with an incomplete message");
                break;
            }
            std::vector<Room*> affectedRooms;

            for(Room* room : gameMap->mRooms)
            {          
                for(Tile* tile : room->getCoveredTiles())
                {
                    // We are intrested only in rooms which belong to the marked area.
                    // Mark room as affected if at least one room from room battery belongs
                    // to the marked area.
                    if(x1 <= tile->getX() &&  tile->getX() <= x2
                       && y1 <= tile->getY() &&  tile->getY() <= y2)
                    {
                        affectedRooms.push_back(room);
                        break;
                    }
                }
            }

            for(Room* room : affectedRooms)
            {
                std::vector<Tile*> affectedTiles;
                ODPacket auxPacket;
                int32_t seatId;
                seatId = (room->getSeat() == nullptr ? -1 : room->getSeat()->getId());
                auxPacket << seatId;
                for(Tile* tile : room->getCoveredTiles())
                {

                    // we are intrested only in rooms which belong to the marked area                        
                    if(x1 <= tile->getX() &&  tile->getX() <= x2
                       && y1 <= tile->getY() &&  tile->getY() <= y2)
                    {
                        affectedTiles.push_back(tile); 
                    }

                  
                }
                uint32_t nbTiles;
                nbTiles = affectedTiles.size();
                auxPacket << nbTiles;
                for(Tile* tile : affectedTiles){
                    int32_t x = tile->getX() -  mDraggableTileContainer->getPosition().x;
                    int32_t y = tile->getY() -  mDraggableTileContainer->getPosition().y;
                    auxPacket << x << y;    
                }
                if(!RoomManager::buildRoomEditor(mDraggableTileContainer, room->getType(), auxPacket))
                {
                    OD_LOG_INF("WARNING: player seatId=" + Helper::toString(seatId)
                               + " couldn't build room: " + RoomManager::getRoomNameFromRoomType(room->getType()));
                    break;
                }
            }
            break;
        }
        
        case ClientNotificationType::editorAskRevealTraps:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode"
                           + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            if(mDraggableTileContainer == nullptr)
            {
                OD_LOG_WRN("Ignored editorAskRevealTraps without a draggable tile container");
                break;
            }
            unsigned int x1, y1, x2, y2;
            if(!(packetReceived >> x1 >> y1 >> x2 >> y2))
            {
                OD_LOG_WRN("Ignored editorAskRevealTraps with an incomplete message");
                break;
            }
            std::vector<Trap*> affectedTraps;

            for(Trap* trap : gameMap->mTraps)
            {          
                for(Tile* tile : trap->getCoveredTiles())
                {
                    // We are intrested only in traps which belong to the marked area.
                    // Mark trap as affected if at least one trap from trap battery belongs
                    // to the marked area.
                    if(x1 <= tile->getX() &&  tile->getX() <= x2
                       && y1 <= tile->getY() &&  tile->getY() <= y2)
                    {
                        affectedTraps.push_back(trap);
                        break;
                    }
                }
            }

            for(Trap* trap : affectedTraps)
            {
                int32_t seatId;
                seatId = (trap->getSeat() == nullptr ? -1 : trap->getSeat()->getId());
                ODPacket auxPacket;
                auxPacket << seatId;
                uint32_t nbTiles = 0 ;
                
                for(Tile* tile : trap->getCoveredTiles())
                {

                    // we are intrested only in traps which belong to the marked area                        
                    if(x1 <= tile->getX() &&  tile->getX() <= x2
                       && y1 <= tile->getY() &&  tile->getY() <= y2)
                    {
                        nbTiles++;
                    }
                }
                
                auxPacket << nbTiles;               
                
                for(Tile* tile : trap->getCoveredTiles())
                {

                    // we are intrested only in traps which belong to the marked area                        
                    if(x1 <= tile->getX() &&  tile->getX() <= x2
                       && y1 <= tile->getY() &&  tile->getY() <= y2)
                    {
                        int32_t offset_x = tile->getX() - x1;
                        int32_t offset_y = tile->getY() - y1;
                        auxPacket << offset_x;
                        auxPacket << offset_y;
                    }

                }
                if(!TrapManager::buildTrapEditor(mDraggableTileContainer, trap->getType(), auxPacket))
                {
                    OD_LOG_INF("WARNING: player seatId=" + Helper::toString(seatId)
                               + " couldn't build trap: " + TrapManager::getTrapNameFromTrapType(trap->getType()));
                    break;
                }                                     
                
                
            }
            break;
        }
        
        
        case ClientNotificationType::editorCreateWorker:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode mode" + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            Player* player = clientSocket->getPlayer();
            int seatId;
            uint32_t level;
            if(!(packetReceived >> seatId >> level))
            {
                OD_LOG_WRN("Ignored editorCreateWorker with an incomplete message");
                break;
            }
            Seat* seatCreature = gameMap->getSeatById(seatId);
            if(seatCreature == nullptr)
            {
                OD_LOG_ERR("seatId=" + Helper::toString(seatId));
                break;
            }

            const CreatureDefinition *classToSpawn = ConfigManager::getSingleton().getCreatureDefinitionDefaultWorker();
            if(classToSpawn == nullptr)
            {
                OD_LOG_ERR("unexpected null classToSpawn for getCreatureDefinitionDefaultWorker");
                break;
            }
            Creature* newCreature = new Creature(gameMap, classToSpawn, seatCreature);
            newCreature->addToGameMap();
            newCreature->setPosition(Ogre::Vector3(0.0, 0.0, 0.0));
            setEditorCreatureLevel(*newCreature, level);
            // In editor mode, every player has vision
            for(Seat* seat : gameMap->getSeats())
            {
                if(seat->getPlayer() == nullptr)
                    continue;
                if(!seat->getPlayer()->getIsHuman())
                    continue;

                newCreature->addSeatWithVision(seat, true);
            }

            player->pickUpEntity(newCreature);
            break;
        }

        case ClientNotificationType::editorCreateFighter:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode=" + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            Player* player = clientSocket->getPlayer();
            int seatId;
            std::string className;
            uint32_t level;
            if(!(packetReceived >> seatId >> className >> level))
            {
                OD_LOG_WRN("Ignored editorCreateFighter with an incomplete message");
                break;
            }
            Seat* seatCreature = gameMap->getSeatById(seatId);
            if(seatCreature == nullptr)
            {
                OD_LOG_ERR("seatId=" + Helper::toString(seatId));
                break;
            }
            const CreatureDefinition *classToSpawn = gameMap->getClassDescription(className);
            if(classToSpawn == nullptr)
            {
                OD_LOG_ERR("Couldn't spawn creature class=" + className);
                break;
            }
            Creature* newCreature = new Creature(gameMap, classToSpawn, seatCreature);
            newCreature->addToGameMap();
            newCreature->setPosition(Ogre::Vector3(0.0, 0.0, 0.0));
            setEditorCreatureLevel(*newCreature, level);
            // In editor mode, every player has vision
            for(Seat* seat : gameMap->getSeats())
            {
                if(seat->getPlayer() == nullptr)
                    continue;
                if(!seat->getPlayer()->getIsHuman())
                    continue;

                newCreature->addSeatWithVision(seat, true);
            }

            player->pickUpEntity(newCreature);
            break;
        }

        case ClientNotificationType::editorSetCreatureLevel:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode=" + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            Player* player = clientSocket->getPlayer();
            uint32_t level;
            if(!(packetReceived >> level))
            {
                OD_LOG_WRN("Ignored editorSetCreatureLevel with an incomplete message");
                break;
            }

            // This is how the level of a creature already placed on the map is changed:
            // it is picked up, given a level and dropped again. An empty hand, or one
            // holding something that is not a creature, is not a mistake, it just means
            // the editor is only setting the level of the creatures to come.
            for(GameEntity* entity : player->getObjectsInHand())
            {
                if(entity->getObjectType() != GameEntityType::creature)
                    continue;

                setEditorCreatureLevel(*static_cast<Creature*>(entity), level);
            }
            break;
        }

        case ClientNotificationType::editorAskPortalWaveData:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode=" + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            Player* player = clientSocket->getPlayer();
            Tile* tile = gameMap->tileFromPacket(packetReceived);

            // The waves are never sent to the clients with the rest of the room, so the
            // editor has to ask for them before it can show them. The editor cannot tell
            // whether the tile holds a wave portal either, so it may ask about any tile:
            // an empty room name is the answer when there is nothing to edit there.
            std::string roomName;
            RoomPortalWaveConfig config;
            RoomPortalWave* roomPortalWave = getWavePortalOnTile(tile);
            if(roomPortalWave != nullptr)
            {
                roomName = roomPortalWave->getName();
                roomPortalWave->exportWaveConfig(config);
            }

            ServerNotification notif(ServerNotificationType::editorPortalWaveData, player);
            notif.mPacket << roomName << config;
            sendAsyncMsg(notif);
            break;
        }

        case ClientNotificationType::editorSetPortalWaveData:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode=" + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            Tile* tile = gameMap->tileFromPacket(packetReceived);
            RoomPortalWaveConfig config;
            if(!(packetReceived >> config))
            {
                OD_LOG_WRN("Ignored editorSetPortalWaveData with an incomplete message");
                break;
            }

            RoomPortalWave* roomPortalWave = getWavePortalOnTile(tile);
            if(roomPortalWave == nullptr)
            {
                OD_LOG_ERR("Editor sent waves for tile=" + Tile::displayAsString(tile)
                    + " which holds no wave portal");
                break;
            }

            // The map is saved from the server side, so this is what ends up in the level
            // file when the editor saves it.
            roomPortalWave->importWaveConfig(config);
            break;
        }

        case ClientNotificationType::editorRegionEdit:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode=" + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            Player* player = clientSocket->getPlayer();
            int32_t operation = 0;
            std::string regionName;
            int32_t x1 = 0;
            int32_t y1 = 0;
            int32_t x2 = 0;
            int32_t y2 = 0;
            if(!(packetReceived >> operation >> regionName >> x1 >> y1 >> x2 >> y2))
            {
                OD_LOG_ERR("Truncated editorRegionEdit packet");
                break;
            }

            // The markers belong to the level script, which is saved from the server side
            LevelScript& levelScript = gameMap->getLevelScript();
            if(operation == static_cast<int32_t>(EditorRegionOperation::set))
            {
                // A region needs a usable name and corners on the map, and the number of regions is bounded
                bool regionExists = false;
                for(const LevelScriptRegion& region : levelScript.getRegions())
                {
                    if(region.mName == regionName)
                        regionExists = true;
                }
                if(!ServerGuards::isRegionNameAllowed(regionName) ||
                   !ServerGuards::isTileOnMap(x1, y1, gameMap->getMapSizeX(), gameMap->getMapSizeY()) ||
                   !ServerGuards::isTileOnMap(x2, y2, gameMap->getMapSizeX(), gameMap->getMapSizeY()) ||
                   (!regionExists && !ServerGuards::canAddEntry(levelScript.getRegions().size(), ServerGuards::MAX_REGIONS)))
                {
                    OD_LOG_WRN("Ignored editor region with a name of " + Helper::toString(static_cast<uint32_t>(regionName.size()))
                        + " bytes at x1=" + Helper::toString(x1) + ", y1=" + Helper::toString(y1)
                        + ", x2=" + Helper::toString(x2) + ", y2=" + Helper::toString(y2));
                }
                else
                    levelScript.setRegion(LevelScriptRegion(regionName, x1, y1, x2, y2));
            }
            else if(operation == static_cast<int32_t>(EditorRegionOperation::remove))
                levelScript.removeRegion(regionName);

            ServerNotification notif(ServerNotificationType::editorRegionData, player);
            notif.mPacket << static_cast<uint32_t>(levelScript.getRegions().size());
            for(const LevelScriptRegion& region : levelScript.getRegions())
                notif.mPacket << region.mName << region.mX1 << region.mY1 << region.mX2 << region.mY2;

            sendAsyncMsg(notif);
            break;
        }

        case ClientNotificationType::askSetSkillTree:
        {
            Player* player = clientSocket->getPlayer();
            uint32_t nbItems;
            if(!(packetReceived >> nbItems))
            {
                OD_LOG_WRN("Ignored askSetSkillTree with an incomplete message");
                break;
            }
            if(nbItems >= static_cast<uint32_t>(SkillType::countSkill))
                return false;
            std::vector<SkillType> skills;
            bool stale = false;
            while(nbItems > 0)
            {
                nbItems--;
                SkillType skill;
                uint32_t level;
                if(!(packetReceived >> skill >> level) || skill <= SkillType::nullSkillType ||
                   skill >= SkillType::countSkill || level < 1 || level > 3)
                    return false;
                stale = stale || level != player->getSeat()->getSkillLevel(skill) + 1;
                skills.push_back(skill);
            }

            player->getSeat()->setSkillTree(stale ? player->getSeat()->getSkillPending() : skills);
            break;
        }

        case ClientNotificationType::askTrapProductionQueue:
        case ClientNotificationType::askMoveTrapProductionOrder:
        {
            Player* player = clientSocket->getPlayer();
            if(player == nullptr || player->getSeat() == nullptr || gameMap->isInEditorMode())
                break;
            Seat* seat = player->getSeat();
            if(clientCommand == ClientNotificationType::askMoveTrapProductionOrder)
            {
                std::string name;
                bool earlier;
                if(!(packetReceived >> name >> earlier))
                    return false;
                gameMap->moveTrapProductionOrder(seat, name, earlier);
            }
            TrapProductionData data;
            for(Trap* trap : gameMap->getTraps())
            {
                if(trap->getSeat() != seat || trap->getNbNeededCraftedTrap() <= 0)
                    continue;
                data.orders.push_back({trap->getName(), trap->getType(), trap->getNbNeededCraftedTrap()});
            }
            for(Room* room : gameMap->getRoomsByTypeAndSeat(RoomType::workshop, seat))
            {
                RoomWorkshop* workshop = static_cast<RoomWorkshop*>(room);
                const TrapType trapType = workshop->getCurrentProductionType();
                const int32_t required = trapType == TrapType::nullTrapType ? 0 :
                    TrapManager::getNeededWorkshopPointsPerTrap(trapType);
                data.workshops.push_back({workshop->getName(), trapType,
                    workshop->getProductionPoints(), required});
            }
            ServerNotification* reply = new ServerNotification(ServerNotificationType::trapProductionQueue, player);
            exportTrapProductionData(reply->mPacket, data);
            queueServerNotification(reply);
            break;
        }

        
        case ClientNotificationType::askUseSpecial:
        {
            Player* player = clientSocket->getPlayer();
            int32_t giftBoxTypeInt;
            if(!(packetReceived >> giftBoxTypeInt))
            {
                OD_LOG_WRN("Ignored askUseSpecial with an incomplete message");
                break;
            }
            if((giftBoxTypeInt <= static_cast<int32_t>(GiftBoxType::skill)) ||
               (giftBoxTypeInt >= static_cast<int32_t>(GiftBoxType::item)))
            {
                OD_LOG_ERR("Unexpected GiftBoxType=" + Helper::toString(giftBoxTypeInt));
                break;
            }

            // Only the owner of the special can use it, and not once defeated
            if((player->getSeat() == nullptr) || player->getHasLost())
                break;

            player->getSeat()->useStoredSpecial(static_cast<GiftBoxType>(giftBoxTypeInt));
            break;
        }

        case ClientNotificationType::askMerchantWindow:
        case ClientNotificationType::askMerchantSettings:
        case ClientNotificationType::askMerchantBuy:
        {
            Player* player = clientSocket->getPlayer();
            if(player != nullptr && mServerMode != ServerMode::ModeEditor)
                RoomMerchant::handleRequest(*gameMap, *player, clientCommand, packetReceived);
            break;
        }
        case ClientNotificationType::askLabWindow:
        {
            bool open;
            if(!(packetReceived >> open))
            {
                OD_LOG_WRN("Ignored askLabWindow with an incomplete message");
                break;
            }
            Player* player = clientSocket->getPlayer();
            if(player == nullptr || player->getSeat() == nullptr || player->getHasLost())
                break;
            if(open && gameMap->getRoomsByTypeAndSeat(RoomType::alchemyLab, player->getSeat()).empty())
                break;
            player->setLabWindowOpen(open);
            if(open)
                RoomAlchemyLab::sendWindow(*gameMap, *player);
            break;
        }
        case ClientNotificationType::askLabSetting:
        {
            int32_t mode;
            if(!(packetReceived >> mode))
            {
                OD_LOG_WRN("Ignored askLabSetting with an incomplete message");
                break;
            }
            Player* player = clientSocket->getPlayer();
            if(player == nullptr || player->getSeat() == nullptr || player->getHasLost() || mode < 0 || mode > 2 ||
               gameMap->getRoomsByTypeAndSeat(RoomType::alchemyLab, player->getSeat()).empty())
                break;
            player->getSeat()->setLabMode(mode);
            ServerNotification response(ServerNotificationType::labSettings, player);
            response.mPacket << mode;
            sendAsyncMsg(response);
            if(player->getLabWindowOpen())
                RoomAlchemyLab::sendWindow(*gameMap, *player);
            break;
        }
        case ClientNotificationType::askWorkerSettings:
        {
            Player* player = clientSocket->getPlayer();
            if(player == nullptr || player->getSeat() == nullptr || !player->getIsHuman()) break;
            Seat* seat = player->getSeat();
            uint32_t isSet = 0;
            WorkerJobSettings requested;
            bool complete = static_cast<bool>(packetReceived >> isSet);
            if(complete && isSet == 1)
            {
                complete = SeatData::readWorkerJobSettings(packetReceived, requested) && packetReceived.endOfPacket();
                if(complete && validWorkerJobSettings(requested) && !player->getHasLost())
                {
                    uint64_t total = 0;
                    bool raised = false;
                    for(size_t i = 0; i < requested.fixed.size(); ++i)
                    {
                        total += requested.fixed[i];
                        raised = raised || requested.fixed[i] > seat->getWorkerJobSettings().fixed[i];
                    }
                    uint32_t living = 0;
                    for(Creature* worker : gameMap->getCreaturesBySeat(seat))
                        if(worker->getDefinition()->isWorker()) ++living;
                    if(!raised || total <= living) seat->setWorkerJobSettings(requested);
                }
            }
            ServerNotification* response = new ServerNotification(ServerNotificationType::workerSettings, player);
            SeatData::writeWorkerJobSettings(response->mPacket, seat->getWorkerJobSettings());
            queueServerNotification(response);
            break;
        }
        case ClientNotificationType::askInfirmaryWindow:
        {
            bool open;
            if(!(packetReceived >> open))
            {
                OD_LOG_WRN("Ignored askInfirmaryWindow with an incomplete message");
                break;
            }
            Player* player = clientSocket->getPlayer();
            if(player == nullptr || player->getSeat() == nullptr || !player->getIsHuman())
                break;
            clientSocket->setInfirmaryWindowOpen(open);
            if(open)
                notifyInfirmaryWindow(gameMap, player);
            break;
        }
        case ClientNotificationType::askInfirmarySettings:
        {
            int32_t payer;
            int32_t threshold;
            bool healOn;
            if(!(packetReceived >> payer >> threshold >> healOn))
            {
                OD_LOG_WRN("Ignored askInfirmarySettings with an incomplete message");
                break;
            }
            Player* player = clientSocket->getPlayer();
            if(player == nullptr || player->getSeat() == nullptr || player->getHasLost() || !player->getIsHuman())
                break;
            Seat* seat = player->getSeat();
            const int32_t minimum = ConfigManager::getSingleton().getRoomConfigInt32("InfirmaryDischargeMinPercent");
            const int32_t maximum = ConfigManager::getSingleton().getRoomConfigInt32("InfirmaryDischargeMaxPercent");
            const int32_t step = ConfigManager::getSingleton().getRoomConfigInt32("InfirmaryDischargeStepPercent");
            if((payer != 0 && payer != 1) || threshold < minimum || threshold > maximum || (threshold - minimum) % step != 0)
                break;
            seat->setInfirmaryPayer(payer);
            seat->setInfirmaryThreshold(threshold);
            seat->setInfirmaryHealOn(healOn);
            ServerNotification* notification = new ServerNotification(ServerNotificationType::infirmarySettings, player);
            notification->mPacket << seat->getInfirmaryPayer() << seat->getInfirmaryThreshold() << seat->getInfirmaryHealOn();
            queueServerNotification(notification);
            if(clientSocket->getInfirmaryWindowOpen())
                notifyInfirmaryWindow(gameMap, player);
            break;
        }

        case ClientNotificationType::askGhostRoomSettings:
        {
            Player* player = clientSocket->getPlayer();
            if(player == nullptr || player->getSeat() == nullptr)
                break;
            int32_t xx = 0;
            int32_t yy = 0;
            uint32_t product = 0;
            bool revive = true;
            bool isSet = false;
            if(!(packetReceived >> xx >> yy >> product >> revive >> isSet))
                break;
            Tile* tile = gameMap->getTile(xx, yy);
            Room* room = tile == nullptr ? nullptr : tile->getCoveringRoom();
            if(room == nullptr || room->getType() != RoomType::ghostRoom || room->getSeat() != player->getSeat())
                break;
            Seat* seat = player->getSeat();
            // Only an unlocked apparatus can be chosen
            if(isSet && product <= static_cast<uint32_t>(GhostProduct::crystal) &&
                RoomGhostRoom::isApparatusUnlocked(*seat, static_cast<GhostProduct>(product)))
            {
                seat->setGhostProduct(static_cast<GhostProduct>(product));
                seat->setGhostRevive(revive);
            }
            ServerNotification notification(ServerNotificationType::ghostRoomSettings, player);
            notification.mPacket << xx << yy << static_cast<uint32_t>(seat->getGhostProduct()) << seat->getGhostRevive();
            sendAsyncMsg(notification);
            break;
        }

        case ClientNotificationType::askCasinoPayout:
        {
            Player* player = clientSocket->getPlayer();
            if(player == nullptr)
                break;

            int xx;
            int yy;
            uint32_t level;
            bool isSet;
            if(!(packetReceived >> xx >> yy >> level >> isSet))
            {
                OD_LOG_WRN("Ignored askCasinoPayout with an incomplete message");
                break;
            }
            Tile* tile = gameMap->getTile(xx, yy);
            if(tile == nullptr)
                break;

            Room* room = tile->getCoveringRoom();
            if((room == nullptr) || (room->getType() != RoomType::casino))
                break;

            // Only the owner of the casino can set the payout
            if(room->getSeat() != player->getSeat())
                break;

            RoomCasino* roomCasino = static_cast<RoomCasino*>(room);
            if(isSet && (level < static_cast<uint32_t>(CasinoPayout::nbValues)))
                roomCasino->setPayout(static_cast<CasinoPayout>(level));

            ServerNotification notif(ServerNotificationType::casinoPayout, player);
            notif.mPacket << xx << yy << static_cast<uint32_t>(roomCasino->getPayout());
            sendAsyncMsg(notif);
            break;
        }

        case ClientNotificationType::askTavernWindow:
        {
            Player* player = clientSocket->getPlayer();
            if(player == nullptr)
                break;

            int xx;
            int yy;
            if(!(packetReceived >> xx >> yy))
            {
                OD_LOG_WRN("Ignored askTavernWindow with an incomplete message");
                break;
            }
            RoomTavern* roomTavern = getOwnedTavern(gameMap, player, xx, yy);
            if(roomTavern == nullptr)
                break;

            ServerNotification notif(ServerNotificationType::tavernWindow, player);
            notif.mPacket << xx << yy << static_cast<uint32_t>(roomTavern->getPayer()) << roomTavern->servesBeer()
                << ConfigManager::getSingleton().getTavernConfigDouble("BeerPrice") << roomTavern->hasMinimumBlock();
            sendAsyncMsg(notif);
            break;
        }

        case ClientNotificationType::askTavernPayer:
        {
            Player* player = clientSocket->getPlayer();
            if(player == nullptr)
                break;

            int xx;
            int yy;
            uint32_t payer;
            if(!(packetReceived >> xx >> yy >> payer))
            {
                OD_LOG_WRN("Ignored askTavernPayer with an incomplete message");
                break;
            }
            RoomTavern* roomTavern = getOwnedTavern(gameMap, player, xx, yy);
            if(roomTavern == nullptr)
                break;

            // A value that is no payer is ignored; the answer tells the current one anyway
            if(payer <= static_cast<uint32_t>(TavernPayer::creature))
                roomTavern->setPayer(static_cast<TavernPayer>(payer));

            ServerNotification notif(ServerNotificationType::tavernPayer, player);
            notif.mPacket << xx << yy << static_cast<uint32_t>(roomTavern->getPayer());
            sendAsyncMsg(notif);
            break;
        }

        case ClientNotificationType::askSpaPayer:
        {
            Player* player = clientSocket->getPlayer();
            if(player == nullptr)
                break;

            int xx;
            int yy;
            uint32_t payer;
            bool isSet;
            if(!(packetReceived >> xx >> yy >> payer >> isSet))
            {
                OD_LOG_WRN("Ignored askSpaPayer with an incomplete message");
                break;
            }
            RoomSpa* roomSpa = getOwnedSpa(gameMap, player, xx, yy);
            if(roomSpa == nullptr)
                break;

            // A value that is no payer is ignored; the answer tells the current one anyway
            if(isSet && (payer <= static_cast<uint32_t>(SpaPayer::creature)))
                roomSpa->setPayer(static_cast<SpaPayer>(payer));

            ServerNotification notif(ServerNotificationType::spaPayer, player);
            notif.mPacket << xx << yy << static_cast<uint32_t>(roomSpa->getPayer())
                << ConfigManager::getSingleton().getTavernConfigDouble("BeerPrice");
            sendAsyncMsg(notif);
            break;
        }

        case ClientNotificationType::askExecuteConsoleCommand:
        {
            Player* player = clientSocket->getPlayer();
            // Console commands change the game for everybody (gold, mana, fog of war, skills, creatures). In a
            // multiplayer game only the host may run them, and only when its client runs in the server process.
            const bool multiPlayer = (mServerMode == ServerMode::ModeGameMultiPlayer);
            const bool serverHasLocalClient = (ODClient::getSingletonPtr() != nullptr);
            if(!ServerGuards::isConsoleCommandAllowed(multiPlayer, player == mPlayerConfig, serverHasLocalClient))
            {
                OD_LOG_WRN("Refused console command from player=" + player->getNick()
                    + " in a multiplayer game: only the local host may run console commands");
                break;
            }

            uint32_t nbArgs;
            std::string str;
            std::vector<std::string> args;
            if(!(packetReceived >> nbArgs))
            {
                OD_LOG_WRN("Ignored console command without an argument count from player=" + player->getNick());
                break;
            }
            bool argsRead = true;
            while(nbArgs > 0)
            {
                --nbArgs;
                if(!(packetReceived >> str))
                {
                    argsRead = false;
                    break;
                }
                args.push_back(str);
            }
            if(!argsRead)
            {
                OD_LOG_WRN("Ignored console command with missing arguments from player=" + player->getNick());
                break;
            }
            handleConsoleCommand(player, gameMap, args);
            break;
        }

        case ClientNotificationType::editorAskCreateMapLight:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode=" + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            Player* player = clientSocket->getPlayer();
            MapLight* mapLight = new MapLight(gameMap, true);
            mapLight->setName(gameMap->nextUniqueNameMapLight());
            mapLight->addToGameMap();
            mapLight->setPosition(Ogre::Vector3(0.0, 0.0, 3.75));
            // In editor mode, every player has vision
            for(Seat* seat : gameMap->getSeats())
            {
                if(seat->getPlayer() == nullptr)
                    continue;
                if(!seat->getPlayer()->getIsHuman())
                    continue;

                mapLight->addSeatWithVision(seat, true);
            }
            player->pickUpEntity(mapLight);
            break;
        }

        case ClientNotificationType::editorCreateGiftBox:
        {
            if(mServerMode != ServerMode::ModeEditor)
            {
                OD_LOG_ERR("Received editor command while wrong mode=" + Helper::toString(static_cast<int>(mServerMode)));
                break;
            }
            Player* player = clientSocket->getPlayer();
            int32_t giftBoxTypeInt;
            if(!(packetReceived >> giftBoxTypeInt))
            {
                OD_LOG_WRN("Ignored editorCreateGiftBox with an incomplete message");
                break;
            }
            GiftBoxType giftBoxType = static_cast<GiftBoxType>(giftBoxTypeInt);
            if((giftBoxType == GiftBoxType::skill) ||
               (giftBoxType < GiftBoxType::skill) ||
               (giftBoxType >= GiftBoxType::nbTypes))
            {
                OD_LOG_ERR("Unexpected GiftBoxType=" + Helper::toString(static_cast<int>(giftBoxType)));
                break;
            }

            RenderedMovableEntity* giftBox = nullptr;
            if(giftBoxType == GiftBoxType::item)
            {
                std::string content;
                bool placeBag = false;
                if(!(packetReceived >> content >> placeBag))
                    break;
                if(placeBag)
                {
                    std::unique_ptr<ItemInstance> item = ItemDrops::resolve(*gameMap, content);
                    if(item.get() == nullptr) break;
                    giftBox = new ItemBagEntity(gameMap, std::move(item));
                    giftBox->setSeat(player->getSeat());
                }
                else
                {
                    GiftBoxItem* itemBox = new GiftBoxItem(gameMap, content);
                    if(!itemBox->hasContent())
                    {
                        delete itemBox;
                        break;
                    }
                    giftBox = itemBox;
                }
            }
            else
                giftBox = new GiftBoxBonus(gameMap, "EditorGiftBox", giftBoxType,
                    GiftBoxBonus::getDefaultAmount(giftBoxType));
            giftBox->addToGameMap();
            giftBox->setPosition(Ogre::Vector3(0.0, 0.0, 0.0));
            // In editor mode, every player has vision
            for(Seat* seat : gameMap->getSeats())
            {
                if(seat->getPlayer() == nullptr)
                    continue;
                if(!seat->getPlayer()->getIsHuman())
                    continue;

                giftBox->addSeatWithVision(seat, true);
            }
            player->pickUpEntity(giftBox);
            break;
        }

        default:
        {
            OD_LOG_ERR("Unhandled command received from client:"
                + Helper::toString(static_cast<int>(clientCommand)));
        }
    }

    return true;
}

//! \brief Accepts a new client connection from the transport listener; returns nullptr if accepting fails or the
//! server state does not allow it.
ODSocketClient* ODServer::notifyNewConnection(NetListener& listener)
{
    ODSocketClient* newClient = new ODSocketClient;
    NetStatus status = listener.accept(newClient->getConnection());
    if (status != NetStatus::Done)
    {
        OD_LOG_ERR("Error while listening to socket status=" + Helper::toString(static_cast<uint32_t>(status)));
        delete newClient;
        return nullptr;
    }

    switch(mServerState)
    {
        case ServerState::StateNone:
        {
            // It is not normal to receive new connexions while not connected. We are in an unexpected state
            OD_LOG_ERR("Unexpected none server mode");
            delete newClient;
            return nullptr;
        }
        case ServerState::StateConfiguration:
        {
            newClient->setState("connected");
            return newClient;
        }
        case ServerState::StateGame:
        {
            // TODO : handle re-connexion if a client was disconnected and tries to reconnect
            OD_LOG_WRN("Received a reconnexion from a client while in game state");
            delete newClient;
            return nullptr;
        }
        default:
            OD_LOG_ERR("Unexpected server state=" + Helper::toString(static_cast<uint32_t>(mServerState)));
            break;
    }

    delete newClient;
    return nullptr;
}

bool ODServer::notifyClientMessage(ODSocketClient *clientSocket)
{
    bool ret = processClientNotifications(clientSocket);
    if(!ret)
    {
        std::string nick = clientSocket->getPlayer() ? clientSocket->getPlayer()->getNick() : std::string();
        std::string message = nick.empty() ?
                              "Client disconnected state=" + clientSocket->getState() :
                              "Client (" + nick + ") disconnected state=" + clientSocket->getState();
        OD_LOG_INF(message);
        if(std::string("ready").compare(clientSocket->getState()) == 0)
        {
            for(Player* player : mGameMap->getPlayers())
            {
                if(!player->getIsHuman())
                    continue;

                ServerNotification *serverNotification = new ServerNotification(
                    ServerNotificationType::chatServer, player);
                const std::string msg = nick.empty() ?
                                  Translation::makeReference("msg.client.disconnected") :
                                  Translation::makeReference("msg.client.disconnected.nick", {{"nick", nick}});
                serverNotification->mPacket << msg << EventShortNoticeType::genericGameInfo;
                queueServerNotification(serverNotification);
            }
        }

        if(mSeatsConfigured)
        {
            mDisconnectedPlayers.push_back(clientSocket->getPlayer());
        }
        // TODO : wait at least 1 minute if the client reconnects if deconnexion happens during game
    }
    return ret;
}

//! \brief Stops the server: no new message comes in, the pending notifications and the copy block of the editor
//! are deleted before the map of the closed level is cleared.
void ODServer::stopServer()
{
    // We start by stopping server to make sure no new message comes
    ODSocketServer::stopServer();

    mServerState = ServerState::StateNone;
    mSeatsConfigured = false;
    mDisconnectedPlayers.clear();
    mPlayerConfig = nullptr;

    // Now that the server is stopped, we can remove all pending messages
    while(!mServerNotificationQueue.empty())
    {
        delete mServerNotificationQueue.front();
        mServerNotificationQueue.pop_front();
    }
    // The copy block holds seats of the level that is closed: it goes before the map is cleared
    if(mDraggableTileContainer != nullptr)
    {
        delete mDraggableTileContainer;
        mDraggableTileContainer = nullptr;
    }
    mGameMap->clearAll();
}

const std::string& ODServer::getLevelFilename() const
{
    return mGameMap->getLevelFileName();
}

void ODServer::notifyExit()
{
    requestStop();
}

bool ODServer::supportsCreatureMood(Player* player)
{
    ODSocketClient* client = getClientFromPlayer(player);
    return client != nullptr && client->supportsCreatureMood();
}

bool ODServer::supportsCreatureActivity(Player* player)
{
    ODSocketClient* client = getClientFromPlayer(player);
    return client != nullptr && client->supportsCreatureActivity();
}

bool ODServer::supportsCreatureProgress(Player* player)
{
    ODSocketClient* client = getClientFromPlayer(player);
    return client != nullptr && client->supportsCreatureProgress();
}

bool ODServer::supportsCosmeticEvents(Player* player)
{
    ODSocketClient* client = getClientFromPlayer(player);
    return client != nullptr && client->supportsCosmeticEvents();
}

void ODServer::sendCosmeticEvent(Player* player, const CosmeticEvent& event)
{
    if(player == nullptr || !player->getIsHuman() || !supportsCosmeticEvents(player))
        return;

    ServerNotification* notification = new ServerNotification(
        ServerNotificationType::cosmeticEvent, player);
    notification->mPacket << event;
    queueServerNotification(notification);
}

ODSocketClient* ODServer::getClientFromPlayer(Player* player)
{
    for (ODSocketClient* client : mSockClients)
    {
        if(client->getPlayer() == player)
            return client;
    }

    return nullptr;
}

ODSocketClient* ODServer::getClientFromPlayerId(int32_t playerId)
{
    for (ODSocketClient* client : mSockClients)
    {
        if(client->getPlayer()->getId() == playerId)
            return client;
    }

    return nullptr;
}

//! \brief Waits (joins the server thread) until the game ends; false if the server is not launched.
bool ODServer::waitEndGame()
{
    // If the server is not launched, we don't allow to wait for end of game
    if(mServerState == ServerState::StateNone)
        return false;

    if(mThread->joinable())
        mThread->join();
    return true;
}

//! \brief Sends the seat configuration and the game settings to the clients of the lobby; the creature limit has no
//! setting (it follows the portals).
void ODServer::fireSeatConfigurationRefresh()
{
    ODPacket packetSend;
    packetSend << ServerNotificationType::seatConfigurationRefresh;
    for(Seat* seat : mGameMap->getSeats())
    {
        // Rogue seat do not have to be configured
        if(seat->isRogueSeat())
            continue;

        int seatId = seat->getId();
        packetSend << seatId;

        int32_t factionIndex = seat->getConfigFactionIndex();
        if(factionIndex == -1)
        {
            packetSend << false;
        }
        else
        {
            packetSend << true;
            packetSend << factionIndex;
        }

        int32_t playerId = seat->getConfigPlayerId();
        if(playerId == -1)
        {
            packetSend << false;
        }
        else
        {
            packetSend << true;
            packetSend << playerId;
        }

        int32_t teamId = seat->getConfigTeamId();
        if(teamId == -1)
        {
            packetSend << false;
        }
        else
        {
            packetSend << true;
            packetSend << teamId;
        }
    }
    packetSend << mGameMap->getGoldDensityPercent() << mGameMap->getManaRegenerationPercent();
    packetSend << mGameMap->getGameSpeedPercent() << mGameMap->getGameDurationMinutes()
        << static_cast<uint32_t>(mGameMap->getIsFOWActivated() ? 1 : 0) << mGameMap->getHeartDestroyedReward();

    // The limit of each fighter class
    std::vector<const CreatureDefinition*> fighterDefs;
    for(const std::pair<const std::string, CreatureDefinition*>& def : ConfigManager::getSingleton().getCreatureDefinitions())
    {
        if(!def.second->isWorker())
            fighterDefs.push_back(def.second);
    }
    uint32_t nbCreatureLimits = static_cast<uint32_t>(fighterDefs.size());
    packetSend << nbCreatureLimits;
    for(const CreatureDefinition* def : fighterDefs)
        packetSend << def->getClassName() << mGameMap->getCreatureClassLimit(def->getClassName());

    // The availability of each skill. Index 0 is nullSkillType, it is no skill
    const std::vector<GameMap::SkirmishItemState>& skillStates = mGameMap->getSkirmishSkillStates();
    uint32_t nbSkillStates = static_cast<uint32_t>(SkillType::countSkill) - 1;
    packetSend << nbSkillStates;
    for(uint32_t i = 1; i < static_cast<uint32_t>(SkillType::countSkill); ++i)
        packetSend << i << static_cast<uint32_t>(skillStates[i]);
    sendMsg(nullptr, packetSend);
}

int32_t ODServer::getNetworkPort() const
{
    int32_t port = ResourceManager::getSingleton().getForcedNetworkPort();
    if(port != -1)
        return port;

    return ConfigManager::getSingleton().getNetworkPort();
}

//! \brief Returns true if the socket may change or confirm the seat configuration: the game is configured and its
//! player is the one that configures the game. Logs a warning otherwise.
bool ODServer::isSeatConfigurationSender(ODSocketClient* clientSocket)
{
    Player* player = clientSocket->getPlayer();
    if(mServerState != ServerState::StateConfiguration)
    {
        OD_LOG_WRN("Ignored seat configuration outside of the configuration, state="
            + Helper::toString(static_cast<int>(mServerState)));
        return false;
    }
    if((player == nullptr) || (player != mPlayerConfig))
    {
        OD_LOG_WRN("Ignored seat configuration from a player that does not configure the game: "
            + (player == nullptr ? std::string("no player") : player->getNick()));
        return false;
    }
    return true;
}

//! \brief Sends startGameRefused with the reason code to the socket that asked for the start, so that its lobby
//! can tell the player at once why the game does not start.
void ODServer::sendStartGameRefused(ODSocketClient* clientSocket, StartGameRefusal::Reason reason)
{
    OD_LOG_INF("Refusing to start the game, reason=" + Helper::toString(static_cast<int32_t>(reason)));
    ODPacket packetSend;
    packetSend << ServerNotificationType::startGameRefused << static_cast<int32_t>(reason);
    clientSocket->send(packetSend);
}

void ODServer::printConsoleMsg(const std::string& text)
{
    OD_LOG_INF("Console:" + text);
}

ODPacket& operator<<(ODPacket& os, const EventShortNoticeType& type)
{
    os << static_cast<int32_t>(type);
    return os;
}

ODPacket& operator>>(ODPacket& is, EventShortNoticeType& type)
{
    int32_t tmp;
    OD_ASSERT_TRUE(is >> tmp);
    type = static_cast<EventShortNoticeType>(tmp);
    return is;
}
