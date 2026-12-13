/*!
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

#include "render/FrameStallTrace.h"
#include "network/ODClient.h"
#include "camera/CullingManager.h"
#include "entities/Building.h"
#include "entities/ChickenEntity.h"
#include "entities/Creature.h"
#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/EntityLoading.h"
#include "entities/GameEntityType.h"
#include "entities/MapLight.h"
#include "entities/PoolAttendantEntity.h"
#include "entities/RenderedMovableEntity.h"
#include "entities/Tile.h"
#include "entities/Weapon.h"
#include "entities/ItemDefinition.h"
#include "game/Campaign.h"
#include "game/CreatureRelationships.h"
#include "game/Player.h"
#include "game/CreaturePanelData.h"
#include "game/Seat.h"
#include "game/Skill.h"
#include "game/SkillType.h"
#include "gamemap/GameMap.h"
#include "gamemap/LevelScript.h"
#include "gamemap/DraggableTileContainer.h"
#include "modes/EditorMode.h"
#include "modes/GameMode.h"
#include "modes/PossessionBarRules.h"
#include "modes/InputCommand.h"
#include "modes/MenuModeConfigureSeats.h"
#include "modes/ModeManager.h"
#include "network/ChatEventMessage.h"
#include "network/ContentPackageCheck.h"
#include "network/CosmeticEvent.h"
#include "network/MultiplayerClientRules.h"
#include "network/ODPacket.h"
#include "network/ODServer.h"
#include "network/RelationshipPacket.h"
#include "network/ServerMode.h"
#include "network/ServerNotification.h"
#include "render/CreatureReactions.h"
#include "render/RoomAmbience.h"
#include "render/ODFrameListener.h"
#include "render/LoadingScreen.h"
#include "render/RenderManager.h"
#include "render/RoomAmbience.h"
#include "rooms/HatcheryNestField.h"
#include "rooms/RoomPackages.h"
#include "rooms/RoomPortalWave.h"
#include "social/CreaturePosts.h"
#include "social/PostLog.h"
#include "social/SocialProfileCache.h"
#include "sound/MusicPlayer.h"
#include "sound/SoundEffectsManager.h"
#include "sound/SoundEvents.h"
#include "spells/Spell.h"
#include "spells/SpellType.h"
#include "traps/Trap.h"
#include "traps/TrapType.h"
#include "traps/TrapManager.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/Translation.h"
#include "ODApplication.h"

#include <OgreSceneNode.h>

#include <boost/lexical_cast.hpp>

#include <cmath>
#include <string>

//! \brief Number of position units per tile in the place of a trampled egg that the server sends (hundredths of a tile).
static const float EGG_HUNDREDTHS_PER_TILE = 100.0f;

template<> ODClient* Ogre::Singleton<ODClient>::msSingleton = nullptr;

namespace
{
//! The room ambience events that show the end of a possession: the keeper returns, or the creature fell
static const std::string POSSESSION_END_EVENT = "SpellFxPossessEnd";
static const std::string POSSESSION_LOST_EVENT = "SpellFxPossessLost";
//! The messages shown when a possession ends (text keys of the language files), and their colours
static const std::string POSSESSION_END_TEXT = "ui.possession.end";
static const std::string POSSESSION_LOST_TEXT = "ui.possession.lost";
static const Ogre::ColourValue POSSESSION_END_COLOUR(0.75f, 0.7f, 1.0f);
static const Ogre::ColourValue POSSESSION_LOST_COLOUR(1.0f, 0.55f, 0.5f);

//! \brief Dungeonbook post for a tier change of two creatures of the local player.
void reportRelationshipPost(GameMap* gameMap, const std::string& creatureA, const std::string& creatureB,
    RelationshipTier oldTier, RelationshipTier newTier)
{
    if(!social::PostLog::getSingleton().isActive())
        return;

    Creature* a = gameMap->getCreature(creatureA);
    Creature* b = gameMap->getCreature(creatureB);
    if((a == nullptr) || (b == nullptr))
        return;

    social::SocialProfileCache& cache = social::SocialProfileCache::getSingleton();
    const std::string& classA = a->getDefinition()->getClassName();
    const std::string& classB = b->getDefinition()->getClassName();
    std::string nameA = cache.getProfile(creatureA, classA, false).getFullName();
    std::string nameB = cache.getProfile(creatureB, classB, false).getFullName();
    social::CreaturePosts::reportRelationshipChange(gameMap->getTurnNumber(), creatureA, classA, nameA,
        creatureB, classB, nameB, oldTier, newTier);
}

//! \brief Dungeonbook post for a tavern event of a creature of the local player: a drink, a won or lost slap duel, or a
//! finished lava spa bath.
//! Only the local keeper's creatures write posts (Creature::socialEvent checks it); the opponent of a duel is named by
//! the name of its profile.
//! \param gameMap The map the creatures are on.
//! \param event The cosmetic event of the kind tavernEvent.
void reportTavernPost(GameMap* gameMap, const CosmeticEvent& event)
{
    Creature* creature = gameMap->getCreature(event.mSubject);
    if(creature == nullptr)
        return;

    std::string opponentName;
    Creature* opponent = gameMap->getCreature(event.mObject);
    if(opponent != nullptr)
    {
        social::SocialProfileCache& cache = social::SocialProfileCache::getSingleton();
        opponentName = cache.getProfile(opponent->getName(), opponent->getDefinition()->getClassName(),
            opponent->getDefinition()->isWorker()).getFullName();
    }

    switch(static_cast<CosmeticTavernKind>(event.mValue))
    {
        case CosmeticTavernKind::beer:
        case CosmeticTavernKind::water:
            creature->socialEvent(social::PostCategory::Drank);
            break;
        case CosmeticTavernKind::duelWon:
            creature->socialEvent(social::PostCategory::DuelWon, opponentName);
            break;
        case CosmeticTavernKind::duelLost:
            creature->socialEvent(social::PostCategory::DuelLost, opponentName);
            break;
        case CosmeticTavernKind::relaxed:
            creature->socialEvent(social::PostCategory::Relaxed);
            break;
        default:
            break;
    }
}
}

//! \brief Requests the current worker settings from the server.
void ODClient::requestWorkerJobSettings()
{
    queueClientNotification(ClientNotificationType::askWorkerSettings, static_cast<uint32_t>(0));
}

//! \brief Sends a complete proposed worker settings record to the server.
void ODClient::sendWorkerJobSettings(const WorkerJobSettings& settings)
{
    ClientNotification* notification = new ClientNotification(ClientNotificationType::askWorkerSettings);
    notification->mPacket << static_cast<uint32_t>(1);
    SeatData::writeWorkerJobSettings(notification->mPacket, settings);
    queueClientNotification(notification);
}

//! \brief Sends askTutorialInput with the input of the keeper.
void ODClient::sendTutorialInput(const std::string& inputEvent)
{
    ClientNotification* notification = new ClientNotification(ClientNotificationType::askTutorialInput);
    notification->mPacket << inputEvent;
    queueClientNotification(notification);
}

//! \brief Sends askCombatGroupEdit setMode with the wanted mode.
void ODClient::sendCombatGroupMode(bool manual)
{
    ClientNotification* notification = new ClientNotification(ClientNotificationType::askCombatGroupEdit);
    notification->mPacket << static_cast<uint32_t>(CombatGroupOperation::setMode) << manual;
    queueClientNotification(notification);
}

//! \brief Sends askCombatGroupEdit moveMember with the creature and the target group.
void ODClient::sendCombatGroupMove(const std::string& creatureName, uint32_t groupId)
{
    ClientNotification* notification = new ClientNotification(ClientNotificationType::askCombatGroupEdit);
    notification->mPacket << static_cast<uint32_t>(CombatGroupOperation::moveMember) << creatureName << groupId;
    queueClientNotification(notification);
}

//! \brief Sends askCombatGroupEdit createGroup.
void ODClient::sendCombatGroupCreate()
{
    ClientNotification* notification = new ClientNotification(ClientNotificationType::askCombatGroupEdit);
    notification->mPacket << static_cast<uint32_t>(CombatGroupOperation::createGroup);
    queueClientNotification(notification);
}

//! \brief Sends askCombatGroupEdit removeGroup with the group.
void ODClient::sendCombatGroupRemove(uint32_t groupId)
{
    ClientNotification* notification = new ClientNotification(ClientNotificationType::askCombatGroupEdit);
    notification->mPacket << static_cast<uint32_t>(CombatGroupOperation::removeGroup) << groupId;
    queueClientNotification(notification);
}

//! \brief Sends askCombatGroupEdit setLeader with the group and the creature.
void ODClient::sendCombatGroupLeader(uint32_t groupId, const std::string& creatureName)
{
    ClientNotification* notification = new ClientNotification(ClientNotificationType::askCombatGroupEdit);
    notification->mPacket << static_cast<uint32_t>(CombatGroupOperation::setLeader) << groupId << creatureName;
    queueClientNotification(notification);
}

//! \brief Creates a client without time limit, wave countdown and raid countdown.
ODClient::ODClient() :
    ODSocketClient(),
    mIsPlayerConfig(false),
    mHasLevelStatistics(false),
    mTimeLimitSeconds(-1),
    mWaveCountdownSeconds(-1),
    mRaidCountdownSeconds(-1),
    mRaidGateClosed(false),
    mRaidWaitsForKeeper(false),
    mHasSandboxRealmComplete(false),
    mServerLost(false)
{
}

//! \brief Returns the message of a refused join once, then forgets it.
std::string ODClient::consumeRefusalMessage()
{
    std::string message = mRefusalMessage;
    mRefusalMessage.clear();
    return message;
}

ODClient::~ODClient()
{
}

float ODClient::getHeartStageFraction(int32_t seatId) const
{
    std::map<int32_t, float>::const_iterator it = mHeartStageFractions.find(seatId);
    if(it == mHeartStageFractions.end())
        return -1.0f;
    return it->second;
}

bool ODClient::isHeartStageHit(int32_t seatId) const
{
    return mHeartStageHitRemaining.find(seatId) != mHeartStageHitRemaining.end();
}

void ODClient::updateHeartStageHits(float timeSinceLastFrame)
{
    std::map<int32_t, float>::iterator it = mHeartStageHitRemaining.begin();
    while(it != mHeartStageHitRemaining.end())
    {
        it->second -= timeSinceLastFrame;
        if(it->second <= 0.0f)
            mHeartStageHitRemaining.erase(it++);
        else
            ++it;
    }
}

//! \brief Restores the presentation and reports a lost server connection. In a multiplayer game the
//! client is disconnected at once, so the closed socket is not read again every frame, and the loss is
//! kept for the frame listener, which returns to the main menu (consumeServerLost). A single player
//! game keeps the event message as before.
void ODClient::playerDisconnected()
{
    LoadingScreen::finish();
    // Asked before disconnecting: afterwards the client no longer reads from the network
    if(isMultiplayerSession())
    {
        OD_LOG_WRN("Lost the connection to the server of the multiplayer game");
        disconnect();
        mServerLost = true;
        return;
    }
    std::string message = getPlayer() ?
        Translation::tr("ui.multiplayer.player_disconnected", {{"nick", Translation::resolve(getPlayer()->getNick())}}) :
        Translation::tr("ui.multiplayer.someone_disconnected");
    // Place an event in the queue to inform the user about the disconnection.
    addEventMessage(new EventMessage(message));
    // TODO : try to reconnect to the server
}

//! \brief Asks the local server whether it hosts the game: a client on the network takes part in a
//! multiplayer game unless its server is a local single player, loaded game or editor server.
bool ODClient::isMultiplayerSession()
{
    ODServer& server = ODServer::getSingleton();
    return MultiplayerClientRules::isMultiplayerSession(getSource() == ODSource::network,
        server.isConnected(), server.getServerMode() == ServerMode::ModeGameMultiPlayer);
}

//! \brief Returns the lost server connection once, so that the menu is opened only one time.
bool ODClient::consumeServerLost()
{
    bool lost = mServerLost;
    mServerLost = false;
    return lost;
}

//! \brief Tells whether a loaded saved game already fixes the human seat, the faction and the team
//! of every seat, so that the seat configuration can be skipped. Requires exactly one human seat.
static bool areSavedGameSeatsFixed(const GameMap& gameMap)
{
    uint32_t humanSeats = 0;
    for(Seat* seat : gameMap.getSeats())
    {
        if(seat->isRogueSeat())
            continue;
        if(seat->getPlayerType() == Seat::PLAYER_TYPE_HUMAN)
            ++humanSeats;
        else if(seat->getPlayerType() != Seat::PLAYER_TYPE_AI &&
                seat->getPlayerType() != Seat::PLAYER_TYPE_INACTIVE)
            return false;
        if(seat->getAvailableTeamIds().size() != 1 ||
           seat->getFaction() == Seat::PLAYER_FACTION_CHOICE)
            return false;
    }
    return humanSeats == 1;
}

//! \brief Dispatches validated server packets to the active game or menu presentation.
//! \brief Applies a server notification to the current client state.
//! \brief Records frame-stall operation timing without changing the operation.
//! \brief The time limit message also carries the raid countdown and the state of the Moreya gate.
//! \brief The fight, the music threat and the end of the level are passed on to the music player.
bool ODClient::processMessage(ServerNotificationType cmd, ODPacket& packetReceived)
{
    const std::string notificationName = ServerNotification::typeString(cmd);
    FrameStallTrace::Scope trace(FrameStallTrace::Message, notificationName.c_str());
    ODFrameListener* frameListener = ODFrameListener::getSingletonPtr();

    GameMap* gameMap = frameListener->getClientGameMap();

    if (!gameMap)
        return false;

    OD_LOG_INF("processMessage type=" + notificationName);
    switch(cmd)
    {
        case ServerNotificationType::loadLevel:
        {
            LoadingScreen loading;
            // The map may still hold a previous session (a reconnection, or launching a
            // level twice from the same menu). createNewMap only rebuilds the tiles, so
            // without this the seats, creature classes and weapons pile up, and the
            // duplicated class names crash the editor when it fills its creatures menu.
            gameMap->clearAll();

            std::string odVersion;
            OD_ASSERT_TRUE(packetReceived >> odVersion);

            // The room packages of the server: rooms whose package only this client has are not offered
            std::vector<std::string> serverPackages;
            if(!ContentPackageCheck::readList(packetReceived, serverPackages))
            {
                OD_LOG_ERR("Could not read the room packages of the server");
                return false;
            }
            RoomPackages::setServerPackages(serverPackages);

            // Map
            int32_t mapSizeX;
            int32_t mapSizeY;
            OD_ASSERT_TRUE(packetReceived >> mapSizeX);
            OD_ASSERT_TRUE(packetReceived >> mapSizeY);
            if (!gameMap->createNewMap(mapSizeX, mapSizeY))
                return false;

            // Map infos
            std::string str;
            OD_ASSERT_TRUE(packetReceived >> mLevelFilename);
            gameMap->setLevelName(mLevelFilename);
            OD_ASSERT_TRUE(packetReceived >> str);
            gameMap->setLevelDescription(str);
            OD_ASSERT_TRUE(packetReceived >> str);
            gameMap->setLevelMusicFile(str);
            OD_ASSERT_TRUE(packetReceived >> str);
            gameMap->setLevelFightMusicFile(str);

            OD_ASSERT_TRUE(packetReceived >> str);
            if(str.empty())
                str = ConfigManager::DEFAULT_TILESET_NAME;

            gameMap->setTileSetName(str);

            bool isSandbox;
            OD_ASSERT_TRUE(packetReceived >> isSandbox);
            gameMap->setSandbox(isSandbox);

            uint32_t researchLevelCap = 0;
            OD_ASSERT_TRUE(packetReceived >> researchLevelCap);
            gameMap->setResearchLevelCap(researchLevelCap);

            int32_t nb;
            // Seats
            OD_ASSERT_TRUE(packetReceived >> nb);
            while(nb > 0)
            {
                --nb;
                Seat* seat = new Seat(gameMap);
                OD_ASSERT_TRUE(seat->importFromPacket(packetReceived));
                if(!gameMap->addSeat(seat))
                {
                    OD_LOG_ERR("Couldn't add seat id=" + Helper::toString(seat->getId()));
                    delete seat;
                }
            }

            // Creature definitions
            OD_ASSERT_TRUE(packetReceived >> nb);
            while(nb > 0)
            {
                --nb;
                CreatureDefinition* def = new CreatureDefinition();
                OD_ASSERT_TRUE(packetReceived >> def);
                gameMap->addClassDescription(def);
            }

            // Weapons
            OD_ASSERT_TRUE(packetReceived >> nb);
            while(nb > 0)
            {
                --nb;
                Weapon* def = new Weapon();
                OD_ASSERT_TRUE(packetReceived >> def);
                gameMap->addWeapon(def);
            }

            // Item definitions use their canonical block representation after the weapon list.
            uint32_t itemCount = 0;
            OD_ASSERT_TRUE(packetReceived >> itemCount);
            for(uint32_t itemIndex = 0; itemIndex < itemCount; ++itemIndex)
            {
                ItemDefinition* definition = ItemDefinition::loadFromPacket(packetReceived);
                OD_ASSERT_TRUE(definition != nullptr);
                if(definition == nullptr)
                    return false;
                gameMap->addItemDefinition(definition);
            }

            // Tiles
            // Gold
            OD_ASSERT_TRUE(packetReceived >> nb);
            while(nb > 0)
            {
                --nb;
                Tile* tile = gameMap->tileFromPacket(packetReceived);
                tile->setType(TileType::gold);
                tile->setTileVisualIfArgNotNull(TileVisual::goldFull);
            }
            // Rock
            OD_ASSERT_TRUE(packetReceived >> nb);
            while(nb > 0)
            {
                --nb;
                Tile* tile = gameMap->tileFromPacket(packetReceived);
                tile->setType(TileType::rock);
                tile->setTileVisualIfArgNotNull(TileVisual::rockFull);
            }
            // Gem
            OD_ASSERT_TRUE(packetReceived >> nb);
            while(nb > 0)
            {
                --nb;
                Tile* tile = gameMap->tileFromPacket(packetReceived);
                tile->setType(TileType::gem);
                tile->setTileVisualIfArgNotNull(TileVisual::gemFull);
            }
            // Water
            OD_ASSERT_TRUE(packetReceived >> nb);
            while(nb > 0)
            {
                --nb;
                Tile* tile = gameMap->tileFromPacket(packetReceived);
                tile->setType(TileType::water);
                tile->setTileVisualIfArgNotNull(TileVisual::waterGround);
            }
            // Lava
            OD_ASSERT_TRUE(packetReceived >> nb);
            while(nb > 0)
            {
                --nb;
                Tile* tile = gameMap->tileFromPacket(packetReceived);
                tile->setType(TileType::lava);
                tile->setTileVisualIfArgNotNull(TileVisual::lavaGround);
            }
            // Mana well
            OD_ASSERT_TRUE(packetReceived >> nb);
            while(nb > 0)
            {
                --nb;
                Tile* tile = gameMap->tileFromPacket(packetReceived);
                tile->setType(TileType::manaWell);
                tile->setTileVisualIfArgNotNull(TileVisual::manaWellGround);
            }

            
            gameMap->setAllFullnessAndNeighbors();

            ODPacket packSend;
            packSend << ClientNotificationType::levelOK;
            send(packSend);
            loading.continueLoading();
            LoadingScreen::loadStepDone(LoadingScreen::LOAD_MAP_RECEIVED);
            break;
        }

        case ServerNotificationType::pickNick:
        {
            ServerMode serverMode;
            OD_ASSERT_TRUE(packetReceived >> serverMode);

            // Older servers and replays end this packet after the server mode.
            bool liveNickname = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> liveNickname);
            setSupportsLiveNickname(liveNickname);

            bool creatureMood = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> creatureMood);
            // Payload extensions start only after the server confirms this client's agreement.
            setSupportsCreatureMood(false);

            bool creatureActivity = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> creatureActivity);
            setSupportsCreatureActivity(false);

            bool creaturePanel = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> creaturePanel);
            setSupportsCreaturePanel(false);

            bool creatureProgress = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> creatureProgress);
            setSupportsCreatureProgress(false);

            bool cosmeticEvents = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> cosmeticEvents);
            setSupportsCosmeticEvents(false);

            bool dungeonbookRoster = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> dungeonbookRoster);
            setSupportsDungeonbookRoster(false);

            ODPacket packSend;
            const std::string& nick = gameMap->getLocalPlayerNick();
            packSend << ClientNotificationType::setNick << nick;
            if(liveNickname || creatureMood || creatureActivity || creaturePanel || creatureProgress || cosmeticEvents || dungeonbookRoster)
                packSend << liveNickname;
            if(creatureMood || creatureActivity || creaturePanel || creatureProgress || cosmeticEvents || dungeonbookRoster)
                packSend << creatureMood;
            if(creatureActivity || creaturePanel || creatureProgress || cosmeticEvents || dungeonbookRoster)
                packSend << creatureActivity;
            if(creaturePanel || creatureProgress || cosmeticEvents || dungeonbookRoster)
                packSend << creaturePanel;
            if(creatureProgress || cosmeticEvents || dungeonbookRoster)
                packSend << creatureProgress;
            if(cosmeticEvents || dungeonbookRoster)
                packSend << cosmeticEvents;
            if(dungeonbookRoster)
                packSend << dungeonbookRoster;
            send(packSend);

            // We can proceed to configure seat level
            switch(serverMode)
            {
                case ServerMode::ModeGameSinglePlayer:
                case ServerMode::ModeGameMultiPlayer:
                    frameListener->getModeManager()->requestMode(AbstractModeManager::MENU_CONFIGURE_SEATS);
                    break;
                case ServerMode::ModeGameLoaded:
                {
                    // A saved skirmish already fixes its human side, faction and team.
                    if(getSource() != ODSource::file && areSavedGameSeatsFixed(*gameMap))
                    {
                        ODPacket ready;
                        ready << ClientNotificationType::readyForSeatConfiguration;
                        send(ready);
                        ODPacket start;
                        start << ClientNotificationType::seatConfigurationSet;
                        send(start);
                    }
                    else
                        frameListener->getModeManager()->requestMode(AbstractModeManager::MENU_CONFIGURE_SEATS);
                    break;
                }
                case ServerMode::ModeEditor:
                    break;
                default:
                    OD_LOG_ERR("Unknown server mode=" + Helper::toString(static_cast<int32_t>(serverMode)));
                    break;
            }
            // If we are watching a replay, we force stopping the processing loop to
            // allow changing mode (because there is no synchronization as there is no server)
            if(getSource() == ODSource::file)
                return false;
            break;
        }

        case ServerNotificationType::playerConfigChange:
        {
            if(frameListener->getModeManager()->getCurrentModeType() != ModeManager::ModeType::MENU_CONFIGURE_SEATS)
                break;

            MenuModeConfigureSeats* mode = static_cast<MenuModeConfigureSeats*>(frameListener->getModeManager()->getCurrentMode());
            mode->activatePlayerConfig();
            break;
        }

        case ServerNotificationType::seatConfigurationRefresh:
        {
            if(frameListener->getModeManager()->getCurrentModeType() != ModeManager::ModeType::MENU_CONFIGURE_SEATS)
                break;

            MenuModeConfigureSeats* mode = static_cast<MenuModeConfigureSeats*>(frameListener->getModeManager()->getCurrentMode());
            mode->refreshSeatConfiguration(packetReceived);
            break;
        }

        case ServerNotificationType::startGameRefused:
        {
            // The server answers a start request it does not carry out with the reason
            int32_t reasonValue = -1;
            if(!(packetReceived >> reasonValue))
            {
                OD_LOG_ERR("Could not read the reason of the refused start");
                break;
            }
            OD_LOG_INF("The server refused to start the game, reason=" + Helper::toString(reasonValue));
            if(frameListener->getModeManager()->getCurrentModeType() != ModeManager::ModeType::MENU_CONFIGURE_SEATS)
                break;

            MenuModeConfigureSeats* mode = static_cast<MenuModeConfigureSeats*>(frameListener->getModeManager()->getCurrentMode());
            mode->showStartRefused(reasonValue);
            break;
        }

       
        case ServerNotificationType::addPlayers:
        {
            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::MENU_LOAD_SAVEDGAME)
                break;
            if(frameListener->getModeManager()->getCurrentModeType() != ModeManager::ModeType::MENU_CONFIGURE_SEATS)
            {
                OD_LOG_ERR("Wrong mode " + Helper::toString(frameListener->getModeManager()->getCurrentModeType()));
                break;
            }

            MenuModeConfigureSeats* mode = static_cast<MenuModeConfigureSeats*>(frameListener->getModeManager()->getCurrentMode());
            uint32_t nbPlayers;
            OD_ASSERT_TRUE(packetReceived >> nbPlayers);
            for(uint32_t i = 0; i < nbPlayers; ++i)
            {
                std::string nick;
                int32_t id;
                OD_ASSERT_TRUE(packetReceived >> nick >> id);
                mode->addPlayer(nick, id);
                addEventMessage(new EventMessage(Translation::tr("ui.multiplayer.player_connected",
                    {{"nick", Translation::resolve(nick)}})));
            }
            break;
        }

        case ServerNotificationType::playerNickChanged:
        {
            int32_t playerId;
            std::string nickname;
            OD_ASSERT_TRUE(packetReceived >> playerId >> nickname);
            for(Player* player : gameMap->getPlayers())
            {
                if(player->getId() != playerId)
                    continue;
                player->setNick(nickname);
                if(player == getPlayer())
                    gameMap->setLocalPlayerNick(nickname);
                break;
            }
            break;
        }

        case ServerNotificationType::removePlayers:
        {
            if(frameListener->getModeManager()->getCurrentModeType() != ModeManager::ModeType::MENU_CONFIGURE_SEATS)
            {
                OD_LOG_ERR("Wrong mode " + Helper::toString(frameListener->getModeManager()->getCurrentModeType()));
                break;
            }

            MenuModeConfigureSeats* mode = static_cast<MenuModeConfigureSeats*>(frameListener->getModeManager()->getCurrentMode());
            uint32_t nbPlayers;
            OD_ASSERT_TRUE(packetReceived >> nbPlayers);
            for(uint32_t i = 0; i < nbPlayers; ++i)
            {
                int32_t id;
                OD_ASSERT_TRUE(packetReceived >> id);
                mode->removePlayer(id);
            }
            break;
        }

        case ServerNotificationType::clientAccepted:
        {
            int32_t nbPlayers;
            OD_ASSERT_TRUE(packetReceived >> ODApplication::turnsPerSecond);
            mHasLevelStatistics = false;
            mLevelStatistics = LevelStatistics();
            mTimeLimitSeconds = -1;
            mWaveCountdownSeconds = -1;
            mRaidCountdownSeconds = -1;
            mRaidGateClosed = false;
            mRaidWaitsForKeeper = false;
            mHeartBadge = HeartHealthRing::BadgeState();
            mHeartStageFractions.clear();
            mHeartStageHitRemaining.clear();
            mSandboxStatus = SandboxStatus();
            mHasSandboxRealmComplete = false;
            // The music of the new game starts without the fight, the threat and the end of the last one
            MusicPlayer::getSingleton().resetLevelMusic();

            OD_ASSERT_TRUE(packetReceived >> nbPlayers);
            for(int i = 0; i < nbPlayers; ++i)
            {
                std::string nick;
                int32_t playerId;
                int32_t seatId;
                int32_t teamId;
                OD_ASSERT_TRUE(packetReceived >> nick >> playerId >> seatId >> teamId);
                Player *tempPlayer = new Player(gameMap, playerId);
                tempPlayer->setNick(nick);
                gameMap->addPlayer(tempPlayer);

                Seat* seat = gameMap->getSeatById(seatId);
                if(seat == nullptr)
                {
                    OD_LOG_ERR("unexpected null seat id=" + Helper::toString(seatId));
                    break;
                }
                seat->setPlayer(tempPlayer);
                seat->setTeamId(teamId);
            }
            break;
        }

        case ServerNotificationType::clientRejected:
        {
            LoadingScreen::finish();
            // A join refused for missing room packages names them: the client stops and the frame listener returns
            // to the multiplayer menu with the message
            std::vector<std::string> missingPackages;
            if(ContentPackageCheck::readList(packetReceived, missingPackages) && !missingPackages.empty())
            {
                mRefusalMessage = Translation::tr("ui.multiplayer.missing_packages",
                    {{"packages", ContentPackageCheck::joinNames(missingPackages)}});
                OD_LOG_WRN("The server refused the join: " + ContentPackageCheck::missingMessage(missingPackages));
                disconnect();
                mServerLost = true;
                break;
            }
            // If should be in seat configuration. If we are rejected, we regress mode
            ModeManager::ModeType modeType = frameListener->getModeManager()->getCurrentModeType();
            if(modeType != ModeManager::ModeType::MENU_CONFIGURE_SEATS)
            {
                OD_LOG_ERR("Wrong mode type=" + Helper::toString(static_cast<int>(modeType)));
                break;
            }

            MenuModeConfigureSeats* mode = static_cast<MenuModeConfigureSeats*>(frameListener->getModeManager()->getCurrentMode());
            mode->goBack();
            break;
        }

        case ServerNotificationType::startGameMode:
        {
            LoadingScreen loading;
            int seatId;
            OD_ASSERT_TRUE(packetReceived >> seatId);
            const std::vector<Player*>& players = gameMap->getPlayers();
            for(Player* player : players)
            {
                if(player->getSeat()->getId() == seatId)
                {
                    setPlayer(player);
                    gameMap->setLocalPlayer(player);
                }
            }

            ServerMode serverMode;
            OD_ASSERT_TRUE(packetReceived >> serverMode);

            // Replays also need the per-client agreement, not just the server's offer.
            bool creatureMood = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> creatureMood);
            setSupportsCreatureMood(creatureMood);

            bool creatureActivity = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> creatureActivity);
            setSupportsCreatureActivity(creatureActivity);

            bool creaturePanel = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> creaturePanel);
            setSupportsCreaturePanel(creaturePanel);

            bool creatureProgress = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> creatureProgress);
            setSupportsCreatureProgress(creatureProgress);

            gameMap->setRelationshipsEnabled(readRelationshipsFlag(packetReceived));

            // Older servers end the packet here; without the agreement no cosmetic event ever arrives
            bool cosmeticEvents = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> cosmeticEvents);
            setSupportsCosmeticEvents(cosmeticEvents);

            bool dungeonbookRoster = false;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> dungeonbookRoster);
            setSupportsDungeonbookRoster(dungeonbookRoster);

            // Now that the we have received all needed information, we can launch the requested mode
            OD_LOG_INF("Starting game map");
            resetGameClock();
            gameMap->setGamePaused(false);
            // Create ogre entities for the tiles, rooms, and creatures
            gameMap->createAllEntities();
            LoadingScreen::loadStepDone(LoadingScreen::LOAD_ENTITIES_CREATED);

            switch(serverMode)
            {
                case ServerMode::ModeGameSinglePlayer:
                case ServerMode::ModeGameMultiPlayer:
                case ServerMode::ModeGameLoaded:
                    frameListener->getModeManager()->requestMode(AbstractModeManager::GAME);
                    // The loading screen stays until the mode manager has switched (it ends it, see
                    // ModeManager::checkModeChange): the mode changes only in the next frame, and ending it here showed the
                    // "Please configure map" dialog again for about 2 s while the game mode was built
                    loading.continueLoading();
                    break;
                case ServerMode::ModeEditor:
                    frameListener->getModeManager()->requestMode(AbstractModeManager::EDITOR);
                    loading.continueLoading();
                    break;
                default:
                    OD_LOG_ERR("Unknown server mode=" + Helper::toString(static_cast<int32_t>(serverMode)));
            }
            LoadingScreen::loadStepDone(LoadingScreen::LOAD_MODE_REQUESTED);

            Seat* tempSeat = gameMap->getSeatById(seatId);
            if(tempSeat == nullptr)
            {
                OD_LOG_ERR("seatId=" + Helper::toString(seatId));
                return true;
            }

            // We reset the renderer
            ODFrameListener::getSingleton().initGameRenderer();

            // Move camera to starting position
            Ogre::Real startX = static_cast<Ogre::Real>(tempSeat->mStartingX);
            Ogre::Real startY = static_cast<Ogre::Real>(tempSeat->mStartingY);
            // We make the temple appear in the center of the game view
            startY = startY - 7.0f;
            // Bound check
            if (startY <= 0.0)
                startY = 0.0;

            frameListener->resetCamera(Ogre::Vector3(startX, startY, MAX_CAMERA_Z));
            LoadingScreen::loadStepDone(LoadingScreen::LOAD_RENDERER_READY);
            // If we are watching a replay, we force stopping the processing loop to
            // allow changing mode (because there is no synchronization as there is no server)
            if(getSource() == ODSource::file)
                return false;
            break;
        }

        case ServerNotificationType::chat:
        {
            int32_t seatId;
            std::string playerNick;
            std::string chatMsg;
            OD_ASSERT_TRUE(packetReceived >> playerNick >> chatMsg >> seatId);
            Seat* seat = gameMap->getSeatById(seatId);
            ChatMessage chat(playerNick, chatMsg, seat);
            frameListener->getModeManager()->getCurrentMode()->receiveChat(chat);
            // A message of another player is announced with a blip (the own one has the sound of the sending)
            if((gameMap->getLocalPlayer() == nullptr) || (seat != gameMap->getLocalPlayer()->getSeat()))
                SoundEvents::playInterface(SoundInterface::ChatReceived);
            break;
        }

        case ServerNotificationType::chatServer:
        {
            std::string evtMsg;
            EventShortNoticeType type;
            OD_ASSERT_TRUE(packetReceived >> evtMsg >> type);
            playNoticeSound(evtMsg, type);
            // The server sends a text reference (a plain text of an older game stays as it is): each client shows it
            // in its own language
            const bool isReferenceText = Translation::isReference(evtMsg);
            evtMsg = Translation::resolve(evtMsg);
            // A creature notice carries the creature identity after the text: put the profile name of the
            // creature card in front of it. No creature lookup, the creature may already be gone. The text of a
            // reference starts without the space that a plain text of an older game has.
            if(!packetReceived.endOfPacket())
            {
                std::string creatureName;
                std::string className;
                bool worker = false;
                OD_ASSERT_TRUE(packetReceived >> creatureName >> className >> worker);
                evtMsg = social::SocialProfileCache::getSingleton().getProfile(
                    creatureName, className, worker).getFullName() + (isReferenceText ? " " : "") + evtMsg;
            }
            addEventMessage(new EventMessage(evtMsg, type));
            break;
        }

        case ServerNotificationType::newMap:
        {
            gameMap->clearAll();
            break;
        }

        case ServerNotificationType::addClass:
        {
            CreatureDefinition *tempClass = new CreatureDefinition;
            OD_ASSERT_TRUE(packetReceived >> tempClass);
            gameMap->addClassDescription(tempClass);
            break;
        }

        case ServerNotificationType::addEntity:
        {

            NodeType nt;
            GameMap* gameMapPointer;
            packetReceived >> nt;
            if(nt == NodeType::MTILES_NODE)
                gameMapPointer = gameMap;
            else
                gameMapPointer = (dynamic_cast<EditorMode*>(frameListener->getModeManager()->getCurrentMode())->draggableTileContainer);

            GameEntity* entity = Entities::getGameEntityFromPacket(gameMapPointer, packetReceived);
            if(entity == nullptr)
            {
                OD_LOG_ERR("addEntity: Entity is NULL");
                break;
            }
            entity->addToGameMap(gameMapPointer);
            entity->createMesh(nt);
            entity->restoreEntityState();
            entity->setPosition( entity->getPosition(), gameMapPointer);

            // Replacement metadata is present only for a building-object mesh tier switch.
            // Both meshes are handled in this notification, so no frame can see an empty tile.
            if(!packetReceived.endOfPacket())
            {
                GameEntityType previousType;
                std::string previousName;
                OD_ASSERT_TRUE(packetReceived >> previousType >> previousName);
                GameEntity* previous = gameMapPointer->getEntityFromTypeAndName(previousType, previousName);
                if(previous != nullptr)
                {
                    if(CreatureReactions::getSingletonPtr() != nullptr)
                        CreatureReactions::getSingleton().noteEntityRemoved(previous);
                    previous->removeEntityFromPositionTile(gameMapPointer);
                    previous->removeFromGameMap(gameMapPointer);
                    previous->deleteYourself(gameMapPointer, nt);
                }
                RenderManager::getSingleton().rrFinishBuildingObjectReplacement(
                    static_cast<RenderedMovableEntity*>(entity));
            }

            if(entity->getObjectType() == GameEntityType::creature)
                static_cast<Creature*>(entity)->socialCreatureAdded();

            if((nt == NodeType::MTILES_NODE) && (CreatureReactions::getSingletonPtr() != nullptr))
                CreatureReactions::getSingleton().noteEntityAdded(entity);

            break;
        }

        case ServerNotificationType::removeEntity:
        {
            GameEntityType entityType;
            std::string entityName;
            NodeType nt;
            OD_ASSERT_TRUE(packetReceived >> entityType >> entityName);
            packetReceived >> nt;
            GameMap* gameMapPointer;
            if(nt == NodeType::MTILES_NODE)
                gameMapPointer = gameMap;
            else
                gameMapPointer = (dynamic_cast<EditorMode*>(frameListener->getModeManager()->getCurrentMode())->draggableTileContainer);
            
            GameEntity* entity = gameMapPointer->getEntityFromTypeAndName(entityType, entityName);
            if(entity == nullptr)
            {
                OD_LOG_ERR("entityType=" + Helper::toString(static_cast<int32_t>(entityType)) + ", entityName=" + entityName);
                break;
            }

            if(entity->getObjectType() == GameEntityType::creature)
                static_cast<Creature*>(entity)->socialCreatureRemoved();

            // A redeemed worker can be in the local player's hand: remove it and detach its
            // scene node, which is still parented to the hand while it is held
            Player* localPlayer = gameMapPointer->getLocalPlayer();
            if(localPlayer != nullptr)
                localPlayer->removeEntityFromHand(entity);
            Ogre::SceneNode* entityNode = entity->getEntityNode();
            if(entityNode != nullptr && entityNode->getParentSceneNode() != nullptr)
                entityNode->getParentSceneNode()->removeChild(entityNode);

            if(CreatureReactions::getSingletonPtr() != nullptr)
                CreatureReactions::getSingleton().noteEntityRemoved(entity);

            entity->removeEntityFromPositionTile(gameMapPointer);
            entity->removeFromGameMap(gameMapPointer);
            entity->deleteYourself(gameMapPointer,nt);
            break;
        }

        case ServerNotificationType::turnStarted:
        {
            int64_t turnNum;
            OD_ASSERT_TRUE(packetReceived >> turnNum);
            OD_LOG_INF("Client (" + getPlayer()->getNick() + ") received turnStarted="
                + boost::lexical_cast<std::string>(turnNum));

            // The first turn is not always 0: a saved game goes on from the turn it was
            // saved at. Until it arrives, the map is at turn -1.
            bool isFirstTurn = (gameMap->getTurnNumber() == -1);
            gameMap->clientUpKeep(turnNum);
            // TODO maybe we should call clientUpKeep also for draggableTileContainer
            
            // We acknowledge the new turn to the server so that he knows we are
            // ready for next one
            ODPacket packSend;
            packSend << ClientNotificationType::ackNewTurn << turnNum;
            send(packSend);

            // For the first turn, we stop processing events because we want the gamemap to
            // be initialized
            if(isFirstTurn)
                return false;

            break;
        }

        case ServerNotificationType::animatedObjectSetWalkPath:
        {
            std::string objName;
            std::string walkAnim;
            std::string endAnim;
            bool walkDistortion;
            bool loopEndAnim;
            bool playIdleWhenAnimationEnds;
            uint32_t nbDest;
            OD_ASSERT_TRUE(packetReceived >> walkDistortion >> objName >> walkAnim >> endAnim);
            OD_ASSERT_TRUE(packetReceived >> loopEndAnim >> playIdleWhenAnimationEnds >> nbDest);

            MovableGameEntity *tempAnimatedObject = gameMap->getAnimatedObject(objName);
            if(tempAnimatedObject == nullptr)
            {
                OD_LOG_ERR("objName=" + objName);
                break;
            }

            std::vector<Ogre::Vector2> path;
                        
            while(nbDest > 0)
            {
                --nbDest;
                Ogre::Vector2 dest;
                OD_ASSERT_TRUE(packetReceived >> dest);
                if(walkDistortion)
                    tempAnimatedObject->correctEntityMovePosition(dest);
                path.push_back(dest);
            }
            
            tempAnimatedObject->setWalkPath(walkAnim, endAnim, loopEndAnim, playIdleWhenAnimationEnds, path,walkDistortion);
            break;
        }

        case ServerNotificationType::entityPickedUp:
        {
            int seatId;
            GameEntityType entityType;
            std::string entityName;
            OD_ASSERT_TRUE(packetReceived >> seatId >> entityType >> entityName);
            Player *tempPlayer = gameMap->getPlayerBySeatId(seatId);
            if(tempPlayer == nullptr)
            {
                OD_LOG_ERR("seatId=" + Helper::toString(seatId));
                break;
            }

            GameEntity* entity = gameMap->getEntityFromTypeAndName(entityType, entityName);
            if(entity == nullptr)
            {
                OD_LOG_ERR("entityType=" + Helper::toString(static_cast<int32_t>(entityType)) + ", entityName=" + entityName);
                break;
            }

            tempPlayer->pickUpEntity(entity);
            if(entity->getObjectType() == GameEntityType::creature)
                static_cast<Creature*>(entity)->socialEvent(social::PostCategory::PickedUp);
            break;
        }

        case ServerNotificationType::entityDropped:
        {
            int seatId;
            OD_ASSERT_TRUE(packetReceived >> seatId);
            if (gameMap->getLocalPlayer()->getSeat()->getId() != seatId)
            {
                OD_LOG_ERR("seatId=" + Helper::toString(seatId));
                break;
            }

            Tile* tile = gameMap->tileFromPacket(packetReceived);
            if(tile == nullptr)
                break;

            unsigned int index = 0;
            // A reply may arrive after another local rotation or pickup.
            if(!packetReceived.endOfPacket())
            {
                int32_t entityType = 0;
                std::string entityName;
                if(!(packetReceived >> entityType >> entityName))
                {
                    OD_LOG_ERR("Incomplete dropped entity identity");
                    break;
                }
                index = gameMap->getLocalPlayer()->getHandIndex(
                    static_cast<GameEntityType>(entityType), entityName);
            }
            gameMap->getLocalPlayer()->dropHand(tile, index);
            break;
        }
        case ServerNotificationType::entityTeleported:
        {
            std::string objName;
            Ogre::Vector3 dest;
            
            OD_ASSERT_TRUE(packetReceived >> objName >> dest);
            MovableGameEntity *obj = gameMap->getAnimatedObject(objName);
            if(obj == nullptr)
            {
                OD_LOG_ERR("Server told us to teleport unknown entity name=" + objName);
                break;
            }
            obj->setPosition(dest);
            
            break;
        }
        case ServerNotificationType::entitySlapped:
        {
            RenderManager::getSingleton().entitySlapped();
            break;
        }

        case ServerNotificationType::setObjectAnimationState:
        {
            std::string objName;
            std::string animState;
            bool loop;
            bool playIdleWhenAnimationEnds;
            bool shouldSetWalkDirection;
            OD_ASSERT_TRUE(packetReceived >> objName >> animState
                >> loop >> playIdleWhenAnimationEnds >> shouldSetWalkDirection);
            MovableGameEntity *obj = gameMap->getAnimatedObject(objName);
            if (obj == nullptr)
            {
                OD_LOG_ERR("objName=" + objName + ", state=" + animState);
                break;
            }

            if(shouldSetWalkDirection)
            {
                Ogre::Vector3 walkDirection;
                OD_ASSERT_TRUE(packetReceived >> walkDirection);
                obj->setWalkDirection(walkDirection);
            }

            // The playing time of the whole clip in game seconds that the server chose (0: the normal or configured rate)
            double clipSeconds = 0.0;
            OD_ASSERT_TRUE(packetReceived >> clipSeconds);
            obj->setTimedAnimationState(animState, clipSeconds, loop, Ogre::Vector3::ZERO, playIdleWhenAnimationEnds);
            break;
        }

        case ServerNotificationType::refreshPlayerSeat:
        {
            std::string goalsString;
            OD_ASSERT_TRUE(getPlayer()->getSeat()->importFromPacketForUpdate(packetReceived));
            OD_ASSERT_TRUE(packetReceived >> goalsString);

            refreshMainUI(goalsString);
            break;
        }

        case ServerNotificationType::creaturePanel:
        {
            CreaturePanelData data;
            if(!supportsCreaturePanel() || !importCreaturePanelData(packetReceived, data))
            {
                OD_LOG_ERR("Invalid creature panel snapshot");
                return false;
            }
            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::GAME)
                static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode())->refreshCreaturePanel(data);
            break;
        }

        case ServerNotificationType::trapProductionQueue:
        {
            TrapProductionData data;
            if(!importTrapProductionData(packetReceived, data))
            {
                OD_LOG_ERR("Invalid trap production snapshot");
                return false;
            }
            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::GAME)
                static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode())->refreshTrapProductionQueue(data);
            break;
        }

        case ServerNotificationType::playerDefeated:
        {
            // -1 is "unknown", which is what a packet that is too short leaves behind
            int32_t conquerorSeatId = -1;
            int32_t heartTileX = -1;
            int32_t heartTileY = -1;
            OD_ASSERT_TRUE(packetReceived >> conquerorSeatId >> heartTileX >> heartTileY);
            // Ignored when the client is not in the game mode (menu, editor, replay)
            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::GAME)
                static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode())->startDefeatSequence(conquerorSeatId, heartTileX, heartTileY);
            break;
        }

        case ServerNotificationType::levelStatistics:
        {
            LevelStatistics statistics;
            int32_t seatCount = 0;
            OD_ASSERT_TRUE(packetReceived >> statistics.mElapsedSeconds >> statistics.mLevelWon >> seatCount);
            for(int32_t i = 0; i < seatCount; ++i)
            {
                LevelStatisticsSeat seatStatistics;
                OD_ASSERT_TRUE(packetReceived >> seatStatistics.mSeatId >> seatStatistics.mKeepersDefeated
                    >> seatStatistics.mCreaturesKilled >> seatStatistics.mHeroesDestroyed
                    >> seatStatistics.mRoomsCaptured >> seatStatistics.mItemsMade
                    >> seatStatistics.mCreaturesConverted);
                statistics.mSeats.push_back(seatStatistics);
            }
            // Ignored when the client is not in the game mode (menu, editor, replay)
            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::GAME)
            {
                mLevelStatistics = statistics;
                mHasLevelStatistics = true;
                // The jingle of the end of the level: the victory jingle (the level music follows it while the keeper
                // stays) or the defeat jingle (no music follows)
                if(statistics.mLevelWon)
                    MusicPlayer::getSingleton().playLevelJingle(MusicRules::VICTORY_JINGLE);
                else
                    MusicPlayer::getSingleton().playLevelEndJingle(MusicRules::DEFEAT_JINGLE);
                // A won campaign level shows its numbers in the campaign menu
                if(statistics.mLevelWon && (gameMap->getLocalPlayer() != nullptr)
                   && (gameMap->getLocalPlayer()->getSeat() != nullptr))
                {
                    Campaign::getSingleton().setLevelSummary(
                        debriefingSeatSummary(statistics, gameMap->getLocalPlayer()->getSeat()->getId()));
                }
            }
            break;
        }

        case ServerNotificationType::campaignVictory:
        {
            std::string goalsDisplay;
            OD_ASSERT_TRUE(packetReceived >> goalsDisplay);
            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::GAME)
                static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode())->showCampaignVictory(goalsDisplay);
            break;
        }

        case ServerNotificationType::timeLimit:
        {
            OD_ASSERT_TRUE(packetReceived >> mTimeLimitSeconds);
            OD_ASSERT_TRUE(packetReceived >> mWaveCountdownSeconds);
            // The countdown of the raid and the state of the gate follow (a recorded packet of an older game ends
            // before them: no raid is shown then)
            mRaidCountdownSeconds = -1;
            mRaidGateClosed = false;
            mRaidWaitsForKeeper = false;
            if(!packetReceived.endOfPacket())
            {
                int32_t gateClosed = 0;
                OD_ASSERT_TRUE(packetReceived >> mRaidCountdownSeconds >> gateClosed);
                mRaidGateClosed = (gateClosed != 0);
                // Whether a raid group waits for the player follows since the campaign difficulties (older recorded
                // packets end before it)
                if(!packetReceived.endOfPacket())
                {
                    int32_t waits = 0;
                    OD_ASSERT_TRUE(packetReceived >> waits);
                    mRaidWaitsForKeeper = (waits != 0);
                }
            }
            // The threat of the music of this keeper follows since the own music (older recorded packets end before
            // it: no threat)
            int32_t musicThreat = static_cast<int32_t>(MusicRules::Threat::none);
            if(!packetReceived.endOfPacket())
            {
                OD_ASSERT_TRUE(packetReceived >> musicThreat);
            }
            MusicPlayer::getSingleton().setLevelThreat(MusicRules::toThreat(musicThreat));
            break;
        }

        case ServerNotificationType::relationshipTier:
        {
            std::string creatureA;
            std::string creatureB;
            int32_t tier;
            bool replay;
            OD_ASSERT_TRUE(readRelationshipTier(packetReceived, creatureA, creatureB, tier, replay));
            CreatureRelationships* relationships = gameMap->getCreatureRelationships();
            if((relationships != nullptr) && (tier >= static_cast<int32_t>(RelationshipTier::nemesis))
                && (tier <= static_cast<int32_t>(RelationshipTier::lovers)))
            {
                RelationshipTier oldTier = relationships->tierOf(creatureA, creatureB, true);
                relationships->setTier(creatureA, creatureB, static_cast<RelationshipTier>(tier));
                if(!replay)
                {
                    reportRelationshipPost(gameMap, creatureA, creatureB, oldTier, static_cast<RelationshipTier>(tier));
                    if(CreatureReactions::getSingletonPtr() != nullptr)
                    {
                        CreatureReactions::getSingleton().noteRelationshipTier(gameMap->getCreature(creatureA),
                            gameMap->getCreature(creatureB), oldTier, static_cast<RelationshipTier>(tier));
                    }
                }
            }
            break;
        }

        case ServerNotificationType::cosmeticEvent:
        {
            CosmeticEvent event;
            if(!(packetReceived >> event))
            {
                OD_LOG_ERR("Truncated cosmetic event");
                break;
            }

            // Only shown when the agreement was made. A kind that a newer server knows is skipped: every
            // kind has the same layout, so nothing is lost in the packet.
            if(!supportsCosmeticEvents() || !event.isKnownType())
                break;

            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME &&
               event.is(CosmeticEventType::chickenFlee) && (RoomAmbience::getSingletonPtr() != nullptr))
            {
                // The chicken really hops: feathers, dust and a cluck where it was
                RoomAmbience::getSingleton().triggerEvent("ChickenFlee", event.mPosition, false);
            }

            if(event.is(CosmeticEventType::attackTurn))
            {
                // The creature turns to its target before the blow that follows at once: the turn is announced
                // for it (the animation message of the blow uses it)
                RenderManager::getSingleton().rrNoteAttackTurn(event.mSubject, event.mPosition);
                break;
            }

            if(event.is(CosmeticEventType::heartHealthStage))
            {
                // The coarse health of a heart that this keeper sees; only the beat of that heart follows it
                int32_t stages = Helper::toInt(event.mText);
                float previous = getHeartStageFraction(event.mValue);
                float fraction = HeartHealthRing::stageFraction(event.mValue2, stages);
                mHeartStageFractions[event.mValue] = fraction;
                if(HeartHealthRing::isStageHit(previous, fraction))
                    mHeartStageHitRemaining[event.mValue] = HeartHealthRing::ATTACK_GLOW_SECONDS;
                break;
            }

            if(event.is(CosmeticEventType::hatcheryGrain))
            {
                // How much grain is left on the floor of a hatchery: the grain decals follow it
                if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME &&
                   (RoomAmbience::getSingletonPtr() != nullptr))
                {
                    RoomAmbience::getSingleton().notifyHatcheryGrain(event.mObject, event.mValue, event.mValue2, event.mText);
                }
                break;
            }

            if(event.is(CosmeticEventType::tileDirt))
            {
                // The dirt stages of the floor tiles and rooms in sight: the dirt decals and the room texts follow them
                if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME &&
                   (RoomAmbience::getSingletonPtr() != nullptr))
                {
                    RoomAmbience::getSingleton().notifyTileDirt(event.mText);
                }
                break;
            }

            if(event.is(CosmeticEventType::moodPost))
            {
                // A lasting mood problem started or ended, or an upset creature wishes for a pleasure room: the post
                // is written here, nothing else follows
                Creature* postCreature = gameMap->getCreature(event.mSubject);
                if(postCreature != nullptr)
                    postCreature->socialMoodPost(event.mValue, event.mValue2);
                break;
            }

            if(event.is(CosmeticEventType::tavernEvent))
            {
                // A drink, a slap duel or a vomit in or around a tavern: the post is written here, the thought bubble
                // follows in CreatureReactions::noteCosmeticEvent below
                reportTavernPost(gameMap, event);
            }

            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME &&
               event.is(CosmeticEventType::keeperWealth) && (RenderManager::getSingletonPtr() != nullptr))
            {
                // The heart or portal of a rich keeper is in view: the gold dust above it (tier only, no gold)
                RenderManager::getSingleton().noteKeeperWealth(event.mObject, event.mValue, event.mValue2);
            }

            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME &&
               event.is(CosmeticEventType::casinoResult) && (RoomAmbience::getSingletonPtr() != nullptr))
            {
                // A game of the casino ended: the coins at the winner, the grey smoke and the groan at the loser
                Ogre::Vector3 loserPosition = event.mPosition;
                Creature* loser = gameMap->getCreature(event.mObject);
                if(loser != nullptr)
                    loserPosition = loser->getPosition();

                RoomAmbience::getSingleton().triggerEvent("CasinoWin", event.mPosition, false, "casinoRoom");
                RoomAmbience::getSingleton().triggerEvent("CasinoLoss", loserPosition, false, "casinoRoom");
            }
            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME &&
               event.is(CosmeticEventType::cauldronBang) && RoomAmbience::getSingletonPtr() != nullptr)
                RoomAmbience::getSingleton().triggerEvent("CauldronBang", event.mPosition, false, "alchemyLabRoom");

            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME &&
               CreatureReactions::getSingletonPtr() != nullptr)
            {
                CreatureReactions::getSingleton().noteCosmeticEvent(event);
            }
            break;
        }

        case ServerNotificationType::seatTeam:
        {
            int32_t seatId = -1;
            int32_t teamId = -1;
            OD_ASSERT_TRUE(packetReceived >> seatId >> teamId);
            Seat* seat = gameMap->getSeatById(seatId);
            if(seat != nullptr)
                seat->setTeamId(teamId);

            break;
        }

        case ServerNotificationType::sandboxStatus:
        {
            SandboxStatus status;
            uint32_t nbBonuses;
            OD_ASSERT_TRUE(packetReceived >> status.mScore >> status.mTarget >> status.mNextRoom
                >> status.mSecondsLeft >> nbBonuses);
            for(uint32_t i = 0; i < nbBonuses; ++i)
            {
                SandboxBonusStatus bonus;
                OD_ASSERT_TRUE(packetReceived >> bonus.mText >> bonus.mPoints >> bonus.mAwarded);
                status.mBonuses.push_back(bonus);
            }
            status.mIsReceived = true;
            mSandboxStatus = status;
            break;
        }

        case ServerNotificationType::sandboxRealmComplete:
        {
            OD_ASSERT_TRUE(packetReceived >> mSandboxRealmId >> mSandboxNextLevel >> mSandboxRealmText);
            mHasSandboxRealmComplete = true;
            // The realm is mastered: the victory jingle, then the level music goes on (the keeper may stay)
            MusicPlayer::getSingleton().playLevelJingle(MusicRules::VICTORY_JINGLE);
            break;
        }

        case ServerNotificationType::heartHealth:
        {
            // The values of a full, undamaged heart with unknown points, for a packet that is too short
            float healthFraction = 1.0f;
            bool underAttack = false;
            double heartHP = -1.0;
            double heartMaxHP = -1.0;
            OD_ASSERT_TRUE(packetReceived >> healthFraction >> underAttack >> heartHP >> heartMaxHP);
            mHeartBadge.receive(healthFraction, underAttack);
            mHeartBadge.setPoints(heartHP, heartMaxHP);
            break;
        }

        case ServerNotificationType::entitiesRefresh:
        {
            uint32_t nbEntities;
            GameEntityType entityType;
            std::string entityName;
            OD_ASSERT_TRUE(packetReceived >> nbEntities);
            while(nbEntities > 0)
            {
                --nbEntities;
                OD_ASSERT_TRUE(packetReceived >> entityType);
                OD_ASSERT_TRUE(packetReceived >> entityName);
                GameEntity* entity = gameMap->getEntityFromTypeAndName(entityType, entityName);
                if(entity == nullptr)
                {
                    OD_LOG_ERR("entityType=" + Helper::toString(static_cast<int32_t>(entityType)) + ", entityName=" + entityName);
                    break;
                }

                entity->updateFromPacket(packetReceived);
            }
            break;
        }

        case ServerNotificationType::orientEntity:
        {            
            std::string entityName;
            Ogre::Vector3 vv;

            
            OD_ASSERT_TRUE(packetReceived >> entityName);
            OD_ASSERT_TRUE(packetReceived >> vv);            

            MovableGameEntity* entity = gameMap->getRenderedMovableEntity(entityName);
            if(entity == nullptr)
            {
                // The entity can already be gone on the client when the order arrives (for example a trap rebuilt in the meantime)
                OD_LOG_WRN("MovableGameEntity pointer equal to nullptr: entityName=" + entityName);
                break;
            }

            
            RenderManager::getSingleton().rrOrientEntityToward(entity,vv);
            

            break;            
        }
        
        case ServerNotificationType::playerFighting:
        {
            int32_t playerFightingId;
            OD_ASSERT_TRUE(packetReceived >> playerFightingId);
            if(getPlayer()->getId() == playerFightingId)
            {
                addEventMessage(new EventMessage(Translation::tr("ui.attack.you"), EventShortNoticeType::majorGameEvent));
            }
            else
            {
                addEventMessage(new EventMessage(Translation::tr("ui.attack.ally"), EventShortNoticeType::majorGameEvent));
            }

            // The battle pool of the level (FightMusic) plays; an empty entry plays the battle pool too
            MusicPlayer::getSingleton().setLevelFighting(true);
            break;
        }

        case ServerNotificationType::playerNoMoreFighting:
        {
            MusicPlayer::getSingleton().setLevelFighting(false);
            break;
        }

        case ServerNotificationType::setEntityOpacity:
        {
            std::string entityName;
            float opacity;
            OD_ASSERT_TRUE(packetReceived >> entityName >> opacity);

            RenderedMovableEntity* entity = gameMap->getRenderedMovableEntity(entityName);
            if(entity == nullptr)
            {
                OD_LOG_ERR("entityName=" + entityName);
                break;
            }

            entity->setMeshOpacity(opacity);
            break;
        }

        case ServerNotificationType::playSpatialSound:
        {
            std::string family;
            int xPos = 0;
            int yPos = 0;
            OD_ASSERT_TRUE(packetReceived >> family >> xPos >> yPos);
            if(family == (Spell::SPELL_EFFECT_PREFIX + Spell::HAND_CAST_EFFECT_NAME))
            {
                // The server accepted a spell of this keeper: the hand throws a spark (cosmetic)
                Ogre::Vector3 handPosition;
                if((RoomAmbience::getSingletonPtr() != nullptr) && (RenderManager::getSingletonPtr() != nullptr) &&
                   RenderManager::getSingleton().getKeeperHandPosition(handPosition))
                    RoomAmbience::getSingleton().noteHandCast(handPosition);
                break;
            }
            if(family.compare(0, Spell::SPELL_EFFECT_PREFIX.size(), Spell::SPELL_EFFECT_PREFIX) == 0)
            {
                // Cosmetic spell effect, no sound belongs to it
                RoomAmbience* ambience = RoomAmbience::getSingletonPtr();
                if(ambience != nullptr)
                {
                    Ogre::Vector3 position(static_cast<Ogre::Real>(xPos), static_cast<Ogre::Real>(yPos), 0.0f);
                    ambience->triggerEvent("SpellFx" + family.substr(Spell::SPELL_EFFECT_PREFIX.size()), position, false,
                        std::string(), true);
                }
                break;
            }
            if(family == "HatcheryFx/EggTrample")
            {
                // Cosmetic effect of a trampled egg, no sound belongs to it. The numbers are the place of the egg
                // in hundredths of a tile.
                RenderManager::getSingleton().rrEggTrampled(Ogre::Vector3(
                    static_cast<Ogre::Real>(xPos) / EGG_HUNDREDTHS_PER_TILE, static_cast<Ogre::Real>(yPos) / EGG_HUNDREDTHS_PER_TILE, 0.0f));
                break;
            }
            SoundEffectsManager::getSingleton().playSpatialSound(family, xPos, yPos);
            if(family == "Rooms/Treasury/DepositGold")
                RenderManager::getSingleton().rrTreasuryDeposit(gameMap, xPos, yPos);
            break;
        }

        case ServerNotificationType::playRelativeSound:
        {
            std::string family;
            OD_ASSERT_TRUE(packetReceived >> family);
            SoundEffectsManager::getSingleton().playRelativeSound(family);
            break;
        }

        case ServerNotificationType::notifyCreatureInfo:
        {
            std::string name;
            std::string infos;
            // The old creature window that asked for these statistics is gone (the Dungeonbook shows a creature's
            // values from its roster), so a server that still sends them is read and ignored
            OD_ASSERT_TRUE(packetReceived >> name >> infos);
            break;
        }


        case ServerNotificationType::notifyTileInfo:
        {
            int xx, yy;
            std::string infos;
            OD_ASSERT_TRUE(packetReceived >> xx >> yy >> infos);
            Tile* tile = gameMap->getTile(xx,yy);
            if(tile == nullptr)
            {
                OD_LOG_ERR("name=" + Helper::toString(xx) + " " + Helper::toString(yy));
                break;
            }

            tile->updateStatsWindow(infos);
            break;
       } 
        
        case ServerNotificationType::refreshCreatureVisDebug:
        {
            std::string name;
            bool isDebugVisibleTilesActive;
            OD_ASSERT_TRUE(packetReceived >> name >> isDebugVisibleTilesActive);
            Creature* creature = gameMap->getCreature(name);
            if(creature == nullptr)
            {
                OD_LOG_ERR("name=" + name);
                break;
            }

            if(!isDebugVisibleTilesActive)
            {
                creature->destroyVisualDebugEntities();
                break;
            }

            uint32_t nbTiles;
            OD_ASSERT_TRUE(packetReceived >> nbTiles);
            std::vector<Tile*> tiles;
            while(nbTiles > 0)
            {
                --nbTiles;
                Tile* tile = gameMap->tileFromPacket(packetReceived);
                if(tile == nullptr)
                    continue;

                tiles.push_back(tile);
            }
            creature->refreshVisualDebugEntities(tiles);
            break;
        }

        case ServerNotificationType::refreshSeatVisDebug:
        {
            int seatId;
            bool isDebugVisibleTilesActive;
            OD_ASSERT_TRUE(packetReceived >> seatId >> isDebugVisibleTilesActive);
            Seat* seat = gameMap->getSeatById(seatId);
            if(seat == nullptr)
            {
                OD_LOG_ERR("seatId=" + Helper::toString(seatId));
                break;
            }

            if(!isDebugVisibleTilesActive)
            {
                seat->stopVisualDebugEntities();
                break;
            }

            uint32_t nbTiles;
            OD_ASSERT_TRUE(packetReceived >> nbTiles);
            std::vector<Tile*> tiles;
            while(nbTiles > 0)
            {
                --nbTiles;
                Tile* tile = gameMap->tileFromPacket(packetReceived);
                if(tile == nullptr)
                    continue;

                tiles.push_back(tile);
            }
            seat->refreshVisualDebugEntities(tiles);
            break;
        }


        case ServerNotificationType::restoreEverVisitedTiles:
        {
            uint32_t nbTiles;
            uint32_t xx;
            uint32_t yy;
            OD_ASSERT_TRUE(packetReceived >> nbTiles);
            while(nbTiles > 0)
            {
                --nbTiles;
                OD_ASSERT_TRUE(packetReceived >> xx >> yy );
                gameMap->getTile(xx,yy)->setEverVisible(true);
            }
            break;
        }

        
        case ServerNotificationType::refreshVisibleTiles:
        {
            uint32_t nbTiles;
            NodeType nt;
            OD_ASSERT_TRUE(packetReceived >> nt);
            GameMap* gameMapPointer;
            if(nt == NodeType::MTILES_NODE)
                gameMapPointer = gameMap;
            else if( frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::EDITOR)
                gameMapPointer = (dynamic_cast<EditorMode*>(frameListener->getModeManager()->getCurrentMode())->draggableTileContainer) ;
            else
                gameMapPointer = nullptr;

            if(gameMapPointer !=nullptr)
            {
                // Tiles we gained vision
                OD_ASSERT_TRUE(packetReceived >> nbTiles);
                while(nbTiles > 0)
                {
                    --nbTiles;
                    Tile* tile = gameMapPointer->tileFromPacket(packetReceived);
                    if(tile == nullptr)
                        continue;

                    tile->setLocalPlayerHasVision(true);
                    tile->refreshMesh(nt,gameMapPointer);
                }
                // Tiles we lost vision
                OD_ASSERT_TRUE(packetReceived >> nbTiles);
                while(nbTiles > 0)
                {
                    --nbTiles;
                    Tile* tile = gameMapPointer->tileFromPacket(packetReceived);
                    if(tile == nullptr)
                        continue;

                    tile->setLocalPlayerHasVision(false);
                    tile->refreshMesh(nt,gameMapPointer);
                }
                // Optional tail of the main map update: delayed enemy fog changes
                if(nt == NodeType::MTILES_NODE && !packetReceived.endOfPacket())
                {
                    uint32_t count;
                    OD_ASSERT_TRUE(packetReceived >> count);
                    while(count-- > 0)
                    {
                        Tile* tile = gameMap->tileFromPacket(packetReceived);
                        bool fogged;
                        OD_ASSERT_TRUE(packetReceived >> fogged);
                        if(tile == nullptr)
                            continue;
                        tile->setEnemyTerritoryFog(fogged);
                        tile->refreshMesh(NodeType::MTILES_NODE, gameMap);
                    }
                }
            }
            break;
        }

        case ServerNotificationType::refreshTiles:
        {
            uint32_t nbTiles;
            // OD_LOG_INF("nbTiles:");
;
            NodeType nt;
            OD_ASSERT_TRUE(packetReceived >> nbTiles);
            OD_ASSERT_TRUE(packetReceived >> nt);
            GameMap* gameMapPointer = (nt == NodeType::MTILES_NODE) ? gameMap : (dynamic_cast<EditorMode*>(frameListener->getModeManager()->getCurrentMode())->draggableTileContainer) ;
            std::vector<Tile*> tiles;
	    // OD_LOG_INF(Helper::toString(nbTiles));
            while(nbTiles > 0)
            {
                --nbTiles;
                Tile* gameTile = gameMapPointer->tileFromPacket(packetReceived);
                if(gameTile == nullptr)
                    continue;

                gameTile->updateFromPacket(packetReceived);
                // OD_LOG_INF("this time I pulled");
                // OD_LOG_INF(Helper::toString(gameTile->getX()));
                // OD_LOG_INF(Helper::toString(gameTile->getY()));
                tiles.push_back(gameTile);
            }
            // OD_LOG_INF("now refreshing the bordering tiles of ....");
            gameMapPointer->refreshBorderingTilesOf(tiles, nt);
	    // OD_LOG_INF("refreshing the bordering tiles of ... ended");
            break;
        }

        case ServerNotificationType::roomConstructionEffect:
        {
            uint32_t nbTiles;
            OD_ASSERT_TRUE(packetReceived >> nbTiles);
            std::vector<Tile*> tiles;
            while(nbTiles > 0)
            {
                --nbTiles;
                Tile* tile = gameMap->tileFromPacket(packetReceived);
                if(tile != nullptr)
                    tiles.push_back(tile);
            }

            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME)
                RenderManager::getSingleton().rrCreateRoomConstructionEffect(tiles);
            break;
        }

        case ServerNotificationType::trapEffect:
        {
            // Cosmetic only: tells the room ambience what the trap or door on the tile just did
            int32_t effectKind = 0;
            int32_t tileX = 0;
            int32_t tileY = 0;
            std::string typeName;
            float fraction = 1.0f;
            OD_ASSERT_TRUE(packetReceived >> effectKind >> tileX >> tileY >> typeName >> fraction);
            if((RoomAmbience::getSingletonPtr() != nullptr) &&
               (frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME))
            {
                RoomAmbience::getSingleton().notifyTrapEffect(effectKind, tileX, tileY, typeName, fraction);
            }
            break;
        }

        case ServerNotificationType::wallTorches:
        {
            gameMap->updateWallTorchesFromPacket(packetReceived);
            break;
        }

        case ServerNotificationType::creatureChickenFeeding:
        {
            std::string creatureName;
            std::string chickenName;
            Ogre::Vector3 chickenPosition;
            OD_ASSERT_TRUE(packetReceived >> creatureName >> chickenName >> chickenPosition);
            Creature* creature = gameMap->getCreature(creatureName);
            if(creature != nullptr)
                creature->socialEvent(social::PostCategory::Eat);
            if(creature != nullptr &&
               frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME)
            {
                RenderManager::getSingleton().rrSetFeedingChicken(creature,
                    gameMap->getAnimatedObject(chickenName), chickenPosition);
                // The crunch and the gulp of the meal
                SoundEvents::playAtCreature("Game/EatChicken", *creature);
                if(CreatureReactions::getSingletonPtr() != nullptr)
                    CreatureReactions::getSingleton().noteChickenFeeding(creature, chickenName);
            }
            break;
        }

        case ServerNotificationType::chickenMount:
        {
            std::string roosterName;
            std::string henName;
            OD_ASSERT_TRUE(packetReceived >> roosterName >> henName);
            GameEntity* rooster = gameMap->getEntityFromTypeAndName(GameEntityType::chickenEntity, roosterName);
            GameEntity* hen = gameMap->getEntityFromTypeAndName(GameEntityType::chickenEntity, henName);
            if((rooster != nullptr) && (rooster->getObjectType() == GameEntityType::chickenEntity))
            {
                static_cast<ChickenEntity*>(rooster)->setMountHenFromServer(henName);
                if((hen != nullptr) && (hen->getObjectType() == GameEntityType::chickenEntity))
                    RenderManager::getSingleton().rrChickenMount(static_cast<ChickenEntity*>(rooster), static_cast<ChickenEntity*>(hen));
            }
            break;
        }
        case ServerNotificationType::chickenRoofFlight:
        {
            std::string name;
            Ogre::Vector3 from(Ogre::Vector3::ZERO);
            Ogre::Vector3 to(Ogre::Vector3::ZERO);
            uint32_t turns = 0;
            Ogre::Real elapsed = 0.0f;
            OD_ASSERT_TRUE(packetReceived >> name >> from >> to >> turns >> elapsed);
            GameEntity* entity = gameMap->getEntityFromTypeAndName(GameEntityType::chickenEntity, name);
            if((entity != nullptr) && (entity->getObjectType() == GameEntityType::chickenEntity))
                static_cast<ChickenEntity*>(entity)->startRoofFlightFromServer(from, to, turns, elapsed);
            break;
        }
        case ServerNotificationType::creatureJump:
        {
            std::string creatureName;
            Ogre::Vector3 from(Ogre::Vector3::ZERO);
            Ogre::Vector3 to(Ogre::Vector3::ZERO);
            uint32_t turns = 0;
            Ogre::Real elapsed = 0.0f;
            OD_ASSERT_TRUE(packetReceived >> creatureName >> from >> to >> turns >> elapsed);
            // The message carries the jump of a creature or of the pool attendant, told apart by the name
            Creature* creature = gameMap->getCreature(creatureName);
            if(creature != nullptr)
            {
                creature->startJumpFromServer(from, to, turns, elapsed);
                break;
            }
            GameEntity* attendant = gameMap->getEntityFromTypeAndName(GameEntityType::poolAttendantEntity, creatureName);
            if((attendant != nullptr) && (attendant->getObjectType() == GameEntityType::poolAttendantEntity))
                static_cast<PoolAttendantEntity*>(attendant)->startJumpFromServer(from, to, turns, elapsed);
            break;
        }
        case ServerNotificationType::chickenKindChanged:
        {
            std::string chickenName;
            uint32_t kind;
            OD_ASSERT_TRUE(packetReceived >> chickenName >> kind);
            GameEntity* entity = gameMap->getEntityFromTypeAndName(GameEntityType::chickenEntity, chickenName);
            if((entity != nullptr) && (entity->getObjectType() == GameEntityType::chickenEntity) &&
               (kind <= static_cast<uint32_t>(ChickenKind::egg)))
            {
                static_cast<ChickenEntity*>(entity)->setKindFromServer(static_cast<ChickenKind>(kind));
            }
            break;
        }

        case ServerNotificationType::hatcheryNests:
        {
            std::string roomName;
            uint32_t count;
            OD_ASSERT_TRUE(packetReceived >> roomName >> count);
            std::vector<HatcheryNestField::Place> places;
            for(uint32_t i = 0; i < count; ++i)
            {
                float x;
                float y;
                float angle;
                OD_ASSERT_TRUE(packetReceived >> x >> y >> angle);
                places.push_back(HatcheryNestField::Place(x, y, angle));
            }
            uint32_t featherCount;
            OD_ASSERT_TRUE(packetReceived >> featherCount);
            std::vector<HatcheryNestField::Place> feathers;
            for(uint32_t i = 0; i < featherCount; ++i)
            {
                float x;
                float y;
                float angle;
                OD_ASSERT_TRUE(packetReceived >> x >> y >> angle);
                feathers.push_back(HatcheryNestField::Place(x, y, angle));
            }
            RenderManager::getSingleton().rrSetHatcheryNests(roomName, places, feathers);
            break;
        }

        case ServerNotificationType::chickenFight:
        {
            std::string firstName;
            std::string secondName;
            uint32_t phase;
            OD_ASSERT_TRUE(packetReceived >> firstName >> secondName >> phase);
            GameEntity* first = gameMap->getEntityFromTypeAndName(GameEntityType::chickenEntity, firstName);
            GameEntity* second = gameMap->getEntityFromTypeAndName(GameEntityType::chickenEntity, secondName);
            if((first != nullptr) && (second != nullptr) &&
               (first->getObjectType() == GameEntityType::chickenEntity) &&
               (second->getObjectType() == GameEntityType::chickenEntity))
            {
                RenderManager::getSingleton().rrChickenFight(static_cast<ChickenEntity*>(first),
                    static_cast<ChickenEntity*>(second), phase);
            }
            break;
        }

        case ServerNotificationType::creatureAppearance:
        {
            std::string creatureName;
            std::string appearanceToken;
            OD_ASSERT_TRUE(packetReceived >> creatureName >> appearanceToken);
            Creature* creature = gameMap->getCreature(creatureName);
            CreatureAppearance appearance;
            if(creature != nullptr && CreatureAppearanceLogic::fromToken(appearanceToken, appearance))
                creature->setAppearanceFromServer(appearance);
            break;
        }

        case ServerNotificationType::creatureCombatImpact:
        {
            std::string creatureName;
            bool weaponClash;
            bool bodyDamage;
            Ogre::Vector3 attackerPosition;
            OD_ASSERT_TRUE(packetReceived >> creatureName >> weaponClash
                >> bodyDamage >> attackerPosition);
            Creature* creature = gameMap->getCreature(creatureName);
            if(creature != nullptr &&
               frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME)
            {
                RenderManager::getSingleton().rrCreateCreatureCombatImpact(
                    creature, weaponClash, bodyDamage, attackerPosition);
                // Two weapons meet: the steel rings (the flesh of a hit has its sound with the hit result)
                if(weaponClash)
                    SoundEvents::playAtCreature("Combat/WeaponClash", *creature);
            }
            break;
        }
        
        case ServerNotificationType::revealTiles:
        {
            if(frameListener->getModeManager()->getCurrentModeType() != ModeManager::ModeType::EDITOR)
            {
                OD_LOG_ERR("Wrong mode " + Helper::toString(frameListener->getModeManager()->getCurrentModeType()));
                break;
            }
            DraggableTileContainer* draggableTileContainer = (dynamic_cast<EditorMode*>(frameListener->getModeManager()->getCurrentMode())->draggableTileContainer);
        
            if(draggableTileContainer!=nullptr)
            {
                uint32_t nbTiles;
                OD_ASSERT_TRUE(packetReceived >> nbTiles);
                std::vector<Tile*> tiles;
                TileType tileType;
                TileVisual tileVisual;
                double tileFullness;
                int seatId;
                uint32_t goldDensity = Tile::GOLD_DENSITY_DEFAULT;
                Seat* seatPtr;
                while(nbTiles > 0)
                {

                    --nbTiles;
                    Tile* gameTile = draggableTileContainer->tileFromPacket(packetReceived);
                    OD_ASSERT_TRUE( packetReceived >> tileType >> tileFullness >> seatId >> tileVisual >> goldDensity );
                    if(gameTile == nullptr)
                        continue;                    
                    if(seatId != -1)
                        seatPtr = gameMap->getSeatById(seatId);
                    else
                        seatPtr = nullptr;
                
                    // xx = xx - draggableTileContainer->getPosition().x;
                    // yy = yy - draggableTileContainer->getPosition().y;
                    gameTile->setType(tileType);
                    gameTile->setGoldDensity(goldDensity);
                    gameTile->setFullness(tileFullness);
                    gameTile->setSeat(seatPtr);
                    gameTile->setTileVisualIfArgNotNull(tileVisual);
                }
                draggableTileContainer->refreshTilesBlock(0, 0, draggableTileContainer->getMapSizeX(), draggableTileContainer->getMapSizeY() , NodeType::MDTC_NODE);
            }
            
            break;
        }
        
        case ServerNotificationType::revealTraps:
        {
            if(frameListener->getModeManager()->getCurrentModeType() != ModeManager::ModeType::EDITOR)
            {
                OD_LOG_ERR("Wrong mode " + Helper::toString(frameListener->getModeManager()->getCurrentModeType()));
                break;
            }
            DraggableTileContainer* draggableTileContainer = (dynamic_cast<EditorMode*>(frameListener->getModeManager()->getCurrentMode())->draggableTileContainer);
            if(draggableTileContainer!=nullptr)
            {
                uint32_t nbTraps;
                OD_ASSERT_TRUE(packetReceived >> nbTraps);
                std::vector<Tile*> tiles;
                TrapType trapType;
                std::string name;
                int seatId;
                Seat* seatPtr;
                uint32_t xx, yy;
                uint32_t nbCoveredTiles;
                bool isActivated;
                while(nbTraps > 0)
                {             
                    --nbTraps;
                    OD_ASSERT_TRUE(packetReceived >> trapType );
                    OD_ASSERT_TRUE(packetReceived >> name );
                    OD_ASSERT_TRUE(packetReceived >> seatId );
                    OD_ASSERT_TRUE(packetReceived >> nbCoveredTiles );
                    std::vector<Tile*> affectedTiles;
                    std::vector<bool> isActivatedVector;
                    while(nbCoveredTiles > 0)
                    {
                        --nbCoveredTiles;
                        OD_ASSERT_TRUE(packetReceived >> xx );
                        OD_ASSERT_TRUE(packetReceived >> yy );                             
                        OD_ASSERT_TRUE(packetReceived >> isActivated );
                        xx = xx - draggableTileContainer->getPosition().x;
                        yy = yy - draggableTileContainer->getPosition().y;
                        affectedTiles.push_back(draggableTileContainer->getTile(xx,yy));
                        isActivatedVector.push_back(isActivated);
                    }
                    if(seatId != -1)
                        seatPtr = gameMap->getSeatById(seatId);
                    else
                        seatPtr = nullptr;
                    OD_ASSERT_TRUE(seatPtr != nullptr);
                    TrapManager::buildTrapOnTiles(draggableTileContainer, trapType, seatPtr, affectedTiles , true);
                    // deactivate traps which 'mirror' trap was also deactivated 
                    for(long unsigned int ii = 0 ; ii < affectedTiles.size() ; ++ii)
                        if(!isActivatedVector[ii])
                            affectedTiles[ii]->getCoveringTrap()->deactivate(affectedTiles[ii]);
                }                                
            }
            break;
        }
        case ServerNotificationType::pingCreateAllEntities:
        {
            DraggableTileContainer* draggableTileContainer = (dynamic_cast<EditorMode*>(frameListener->getModeManager()->getCurrentMode())->draggableTileContainer);
            draggableTileContainer->createAllEntities();
            break;
        }
        case ServerNotificationType::pingCreateDraggableTileContainer:
        {
            int sizeX, sizeY, posX, posY, TileMarkerMinX, TileMarkerMinY, TileMarkerMaxX,TileMarkerMaxY;
            OD_ASSERT_TRUE(packetReceived >> sizeX );
            OD_ASSERT_TRUE(packetReceived >> sizeY );
            OD_ASSERT_TRUE(packetReceived >> posX );
            OD_ASSERT_TRUE(packetReceived >> posY );
            OD_ASSERT_TRUE(packetReceived >> TileMarkerMinX);
            OD_ASSERT_TRUE(packetReceived >> TileMarkerMinY);
            OD_ASSERT_TRUE(packetReceived >> TileMarkerMaxX);
            OD_ASSERT_TRUE(packetReceived >> TileMarkerMaxY);
                        
                        


            
            DraggableTileContainer*& draggableTileContainer =  (dynamic_cast<EditorMode*>(frameListener->getModeManager()->getCurrentMode())->draggableTileContainer);
            if(draggableTileContainer==nullptr)
            {
                // we create another Gamemap which will be visible and hover over the orignal
                draggableTileContainer = new DraggableTileContainer(false);

                draggableTileContainer->allocateMapMemory(sizeX,sizeY);

                draggableTileContainer->setTileSetName("");
                for (int jj = 0; jj < draggableTileContainer->getMapSizeY(); ++jj)
                {
                    for (int ii = 0; ii < draggableTileContainer->getMapSizeX(); ++ii)
                    {
                        Tile* tile = new Tile(draggableTileContainer, ii, jj);
                        tile->setParentSceneNode( dynamic_cast<Ogre::SceneNode*>(RenderManager::getSingletonPtr()->getSceneManager()->getRootSceneNode()->getChild("Draggable_scene_node")));
                        std::stringstream tileName("");
                        tileName << Tile::TILE_PREFIX << tile->getX() << "_" << tile->getY();
                        tile->setName(tileName.str());
                        // Maybe we should also setup the tile's position, however this
                        // doesn't have a smallest influence on how draggableTileContainer work
                        draggableTileContainer->addTile(tile);
                    }
                }

                draggableTileContainer->setPosition(Ogre::Vector2(posX,posY));
                for(Seat* ss : gameMap->getSeats())
                    draggableTileContainer->addSeat(ss);
                
                //TODO: make this hack less ugly -- allow somehow on draggableTileContainer show up,
                // despite the enabled culling ....
                
                dynamic_cast<EditorMode*>(frameListener->getModeManager()->getCurrentMode())->mMainCullingManager->showAllTiles(draggableTileContainer) ;
                
                // query server what is the content of tiles we hover over in orginal map
                // only server side has the relevant info 
                ClientNotification* notif2 = new ClientNotification(ClientNotificationType::editorAskRevealTiles);
                notif2->mPacket << static_cast<unsigned int> ( TileMarkerMinX)
                                << static_cast<unsigned int> ( TileMarkerMinY);

                ODClient::getSingleton().queueClientNotification(notif2);

                // the same way we query for traps in the orginal map
                // again, only server side has relevant info
                ClientNotification* notif3 = new ClientNotification(ClientNotificationType::editorAskRevealTraps);
                notif3->mPacket << static_cast<unsigned int> ( TileMarkerMinX)
                                << static_cast<unsigned int> ( TileMarkerMinY)
                                << static_cast<unsigned int> ( TileMarkerMaxX)
                                << static_cast<unsigned int> ( TileMarkerMaxY);
                ODClient::getSingleton().queueClientNotification(notif3);
        
                ClientNotification* notif4 = new ClientNotification(ClientNotificationType::editorAskRevealRooms);
                notif4->mPacket << static_cast<unsigned int> ( TileMarkerMinX)
                                << static_cast<unsigned int> ( TileMarkerMinY)
                                << static_cast<unsigned int> ( TileMarkerMaxX)
                                << static_cast<unsigned int> ( TileMarkerMaxY);
                ODClient::getSingleton().queueClientNotification(notif4);

                ClientNotification* notif5 = new ClientNotification(ClientNotificationType::createAllEntities);
                ODClient::getSingleton().queueClientNotification(notif5);  
                
                
            }
            break;
        }

        case ServerNotificationType::pingDeleteDraggableTileContainer:
        {
            DraggableTileContainer*& draggableTileContainer =  (dynamic_cast<EditorMode*>(frameListener->getModeManager()->getCurrentMode())->draggableTileContainer);
            if(draggableTileContainer!=nullptr)
            {
                delete draggableTileContainer;
                draggableTileContainer=nullptr;
            }            
            break;
        }

        
        case ServerNotificationType::pingEditorAskSetRoundedPositionDraggableTileContainer:
        {
            Ogre::Real posX, posY, offsetX, offsetY;
            OD_ASSERT_TRUE(packetReceived >> posX );
            OD_ASSERT_TRUE(packetReceived >> posY );
            OD_ASSERT_TRUE(packetReceived >> offsetX );
            OD_ASSERT_TRUE(packetReceived >> offsetY );
            DraggableTileContainer*& draggableTileContainer =  (dynamic_cast<EditorMode*>(frameListener->getModeManager()->getCurrentMode())->draggableTileContainer);            
            // The block can be deleted while this answer is on its way
            if(draggableTileContainer == nullptr)
                break;
            draggableTileContainer->setRoundedPosition(Ogre::Vector2(posX, posY), Ogre::Vector2(offsetX, offsetY));

            break;
        }
        case ServerNotificationType::markTiles:
        {
            bool digSet;
            uint32_t nbTiles;
            OD_ASSERT_TRUE(packetReceived >> digSet >> nbTiles);

            // Marking and unmarking for digging sound different
            SoundEffectsManager::getSingleton().playRelativeSound(digSet ? SoundRelativeInterface::PickSelector :
                SoundInterface::DigUnmark);

            Player* player = getPlayer();
            while(nbTiles > 0)
            {
                --nbTiles;
                Tile* tile = gameMap->tileFromPacket(packetReceived);
                if(tile == nullptr)
                    continue;

                tile->setMarkedForDigging(digSet, player);
                tile->refreshMesh();
            }
            break;
        }

        case ServerNotificationType::markEdgePlaces:
        {
            bool digSet;
            uint32_t nbPlaces;
            OD_ASSERT_TRUE(packetReceived >> digSet >> nbPlaces);

            SoundEffectsManager::getSingleton().playRelativeSound(digSet ? SoundRelativeInterface::PickSelector :
                SoundInterface::DigUnmark);

            Seat* seat = getPlayer()->getSeat();
            while(nbPlaces > 0)
            {
                --nbPlaces;
                int x;
                int y;
                OD_ASSERT_TRUE(packetReceived >> x >> y);
                seat->setEdgePlaceMarked(x, y, digSet);
            }
            RenderManager::getSingleton().rrRefreshEdgeMarks(seat->getEdgeDigMarks(), *gameMap);
            break;
        }

        case ServerNotificationType::carryEntity:
        {
            std::string carrierName;
            GameEntityType entityType;
            std::string carriedName;
            OD_ASSERT_TRUE(packetReceived >> carrierName >> entityType >> carriedName);
            Creature* carrier = gameMap->getCreature(carrierName);
            if(carrier == nullptr)
            {
                OD_LOG_ERR("carrierName=" + carrierName);
                break;
            }

            GameEntity* carried = gameMap->getEntityFromTypeAndName(entityType, carriedName);
            if(carried == nullptr)
            {
                OD_LOG_ERR("entityType=" + Helper::toString(static_cast<int32_t>(entityType)) + ", carriedName=" + carriedName);
                break;
            }

            carried->removeEntityFromPositionTile();

            carrier->setClientCarrying(true);
            RenderManager::getSingleton().rrCarryEntity(carrier, carried);

            if(CreatureReactions::getSingletonPtr() != nullptr)
                CreatureReactions::getSingleton().noteCarry(carrier, carried);
            break;
        }

        case ServerNotificationType::releaseCarriedEntity:
        {
            std::string carrierName;
            GameEntityType entityType;
            std::string carriedName;
            Ogre::Vector3 pos;
            OD_ASSERT_TRUE(packetReceived >> carrierName >> entityType >> carriedName >> pos);
            Creature* carrier = gameMap->getCreature(carrierName);
            if(carrier == nullptr)
            {
                OD_LOG_ERR("carrierName=" + carrierName);
                break;
            }

            GameEntity* carried = gameMap->getEntityFromTypeAndName(entityType, carriedName);
            if(carried == nullptr)
            {
                OD_LOG_ERR("entityType=" + Helper::toString(static_cast<int32_t>(entityType)) + ", carriedName=" + carriedName);
                break;
            }

            carrier->setClientCarrying(false);
            RenderManager::getSingleton().rrReleaseCarriedEntity(carrier, carried);
            carried->setPosition(pos);

            if(CreatureReactions::getSingletonPtr() != nullptr)
                CreatureReactions::getSingleton().noteRelease(carrier, carried);
            break;
        }

        case ServerNotificationType::skillTree:
        {
            uint32_t nbItems;
            OD_ASSERT_TRUE(packetReceived >> nbItems);
            std::vector<SkillType> skills;
            while(nbItems > 0)
            {
                nbItems--;
                SkillType skill;
                OD_ASSERT_TRUE(packetReceived >> skill);
                skills.push_back(skill);
            }

            getPlayer()->getSeat()->setSkillTree(skills);
            break;
        }

        case ServerNotificationType::skillsDone:
        {
            uint32_t nbItems;
            OD_ASSERT_TRUE(packetReceived >> nbItems);
            std::vector<SkillType> skills;
            std::map<SkillType, uint32_t> levels;
            if(nbItems >= static_cast<uint32_t>(SkillType::countSkill))
                return false;
            while(nbItems > 0)
            {
                nbItems--;
                SkillType skill;
                uint32_t level;
                if(!(packetReceived >> skill >> level) || skill <= SkillType::nullSkillType ||
                   skill >= SkillType::countSkill || level < 1 || level > 3 || levels.count(skill) != 0)
                    return false;
                skills.push_back(skill);
                levels[skill] = level;
            }

            getPlayer()->getSeat()->setSkillsDone(skills);
            getPlayer()->getSeat()->setResearchLevels(levels);
            break;
        }

        case ServerNotificationType::playerEvents:
        {
            uint32_t nbItems;
            OD_ASSERT_TRUE(packetReceived >> nbItems);
            std::vector<PlayerEvent*> events;
            while(nbItems > 0)
            {
                nbItems--;
                PlayerEvent* event = PlayerEvent::getPlayerEventFromPacket(gameMap, packetReceived);
                if(event == nullptr)
                {
                    OD_LOG_ERR("Error while reading PlayerEvent from packet");
                    continue;
                }
                events.push_back(event);
            }

            getPlayer()->updateEvents(events);
            break;
        }
        case ServerNotificationType::setSpellCooldown:
        {
            SpellType spellType;
            uint32_t cooldown;
            OD_ASSERT_TRUE(packetReceived >> spellType >> cooldown);
            getPlayer()->setSpellCooldownTurns(spellType, cooldown);
            break;
        }
        case ServerNotificationType::setHandCooldown:
        {
            // The hand cooldown of a campaign level, shown at the hand (HL2)
            double seconds = 0.0;
            OD_ASSERT_TRUE(packetReceived >> seconds);
            getPlayer()->setHandCooldownSeconds(seconds);
            break;
        }
        case ServerNotificationType::setPlayerSettings:
        {
            bool koCreatures;
            OD_ASSERT_TRUE(packetReceived >> koCreatures);
            getPlayer()->getSeat()->setPlayerSettings(koCreatures);
            break;
        }
        case ServerNotificationType::displayText:
        {
            if(frameListener->getModeManager()->getCurrentModeType() != ModeManager::ModeType::EDITOR
                && frameListener->getModeManager()->getCurrentModeType() != ModeManager::ModeType::GAME)
            {
                OD_LOG_ERR("Wrong mode " + Helper::toString(frameListener->getModeManager()->getCurrentModeType()));
                break;
            }
            std::string text;
            OD_ASSERT_TRUE(packetReceived >> text);
            // The server sends a text reference; each client shows it in its own language
            text = Translation::resolve(text);
            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME )
            {
                GameMode* gm = static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode());
                gm->displayText(Ogre::ColourValue::Red,text);
            }
            else if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::EDITOR)
            {
                EditorMode* em = static_cast<EditorMode*>(frameListener->getModeManager()->getCurrentMode());
                em->displayText(Ogre::ColourValue::Red,text);

            }

            break;

        }

        case ServerNotificationType::merchantWindow:
        case ServerNotificationType::merchantSettings:
        {
            if(frameListener->getModeManager()->getCurrentModeType() != ModeManager::ModeType::GAME) break;
            GameMode* mode = static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode());
            if(cmd == ServerNotificationType::merchantWindow) mode->receiveMerchantWindow(packetReceived);
            else
            {
                int32_t margin = 0;
                std::string allocation;
                if(packetReceived >> margin >> allocation) mode->setMerchantSettingsShown(margin, allocation);
            }
            break;
        }
        case ServerNotificationType::labSettings:
        {
            int32_t mode;
            OD_ASSERT_TRUE(packetReceived >> mode);
            if(mode < 0 || mode > 2)
                break;
            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME)
                static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode())->setLabModeShown(mode);
            break;
        }
        case ServerNotificationType::labWindow:
        {
            LabWindowData data;
            uint32_t herbCount, cauldronCount;
            OD_ASSERT_TRUE(packetReceived >> data.mMode >> herbCount);
            for(uint32_t index = 0; index < herbCount; ++index)
            {
                std::string herb;
                uint32_t count;
                OD_ASSERT_TRUE(packetReceived >> herb >> count);
                data.mHerbs[herb] = count;
            }
            OD_ASSERT_TRUE(packetReceived >> cauldronCount);
            for(uint32_t index = 0; index < cauldronCount; ++index)
            {
                LabCauldronRow row;
                OD_ASSERT_TRUE(packetReceived >> row.mPotion >> row.mBrewer >> row.mRemaining);
                data.mCauldrons.push_back(row);
            }
            if(data.mMode >= 0 && data.mMode <= 2 &&
               frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME)
                static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode())->setLabWindowData(data);
            break;
        }
        case ServerNotificationType::workerSettings:
        {
            WorkerJobSettings settings;
            if(!SeatData::readWorkerJobSettings(packetReceived, settings) || !validWorkerJobSettings(settings))
                return false;
            if(getPlayer() != nullptr && getPlayer()->getSeat() != nullptr)
                getPlayer()->getSeat()->setWorkerJobSettings(settings);
            break;
        }

        case ServerNotificationType::dungeonbookRoster:
        {
            if(!supportsDungeonbookRoster())
                return false;
            uint32_t count = 0;
            if(!(packetReceived >> count))
                return false;
            std::vector<social::DungeonbookEntry> entries;
            for(uint32_t i = 0; i < count; ++i)
            {
                social::DungeonbookEntry entry;
                if(!(packetReceived >> entry.name >> entry.className >> entry.keeper >> entry.appearance >> entry.stats
                     >> entry.level >> entry.strength >> entry.dexterity >> entry.life >> entry.mana
                     >> entry.skills >> entry.equipment >> entry.path >> entry.critical >> entry.attackRating >> entry.defenseRating
                     >> entry.physicalDefense >> entry.magicalDefense >> entry.elementDefense
                     >> entry.worker >> entry.champion >> entry.unhappy))
                    return false;
                entries.push_back(entry);
            }
            social::PostLog::getSingleton().setDungeonbookRoster(entries);
            break;
        }

        case ServerNotificationType::infirmaryWindow:
        case ServerNotificationType::infirmarySettings:
        {
            if(frameListener->getModeManager()->getCurrentModeType() != ModeManager::ModeType::GAME)
                break;
            GameMode* gameMode = static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode());
            gameMode->receiveInfirmaryWindow(packetReceived, cmd == ServerNotificationType::infirmaryWindow);
            break;
        }

        case ServerNotificationType::ghostRoomSettings:
        {
            int32_t xx = 0;
            int32_t yy = 0;
            uint32_t product = 0;
            bool revive = true;
            if(!(packetReceived >> xx >> yy >> product >> revive))
                break;
            if(frameListener->getModeManager()->getCurrentModeType() != ModeManager::GAME)
                break;
            GameMode* gameMode = static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode());
            gameMode->setGhostRoomSettingsShown(xx, yy, product, revive);
            break;
        }

        case ServerNotificationType::casinoPayout:
        {
            if(frameListener->getModeManager()->getCurrentModeType() != ModeManager::ModeType::GAME)
            {
                OD_LOG_ERR("Wrong mode " + Helper::toString(frameListener->getModeManager()->getCurrentModeType()));
                break;
            }
            int xx;
            int yy;
            uint32_t level;
            OD_ASSERT_TRUE(packetReceived >> xx >> yy >> level);

            GameMode* gameMode = static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode());
            gameMode->setCasinoPayoutShown(xx, yy, level);
            break;
        }

        case ServerNotificationType::tavernWindow:
        {
            if(frameListener->getModeManager()->getCurrentModeType() != ModeManager::ModeType::GAME)
            {
                OD_LOG_ERR("Wrong mode " + Helper::toString(frameListener->getModeManager()->getCurrentModeType()));
                break;
            }
            int xx = 0;
            int yy = 0;
            uint32_t payer = 0;
            bool beerResearched = false;
            double beerPrice = 0.0;
            OD_ASSERT_TRUE(packetReceived >> xx >> yy >> payer >> beerResearched >> beerPrice);

            bool hasMinimumBlock = true;
            if(!packetReceived.endOfPacket())
                OD_ASSERT_TRUE(packetReceived >> hasMinimumBlock);
            GameMode* gameMode = static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode());
            gameMode->setTavernWindowShown(xx, yy, payer, beerResearched, beerPrice, hasMinimumBlock);
            break;
        }

        case ServerNotificationType::tavernPayer:
        {
            if(frameListener->getModeManager()->getCurrentModeType() != ModeManager::ModeType::GAME)
            {
                OD_LOG_ERR("Wrong mode " + Helper::toString(frameListener->getModeManager()->getCurrentModeType()));
                break;
            }
            int xx = 0;
            int yy = 0;
            uint32_t payer = 0;
            OD_ASSERT_TRUE(packetReceived >> xx >> yy >> payer);

            GameMode* gameMode = static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode());
            gameMode->setTavernPayerShown(xx, yy, payer);
            break;
        }

        case ServerNotificationType::spaPayer:
        {
            if(frameListener->getModeManager()->getCurrentModeType() != ModeManager::ModeType::GAME)
            {
                OD_LOG_ERR("Wrong mode " + Helper::toString(frameListener->getModeManager()->getCurrentModeType()));
                break;
            }
            int xx = 0;
            int yy = 0;
            uint32_t payer = 0;
            double bathPrice = 0.0;
            OD_ASSERT_TRUE(packetReceived >> xx >> yy >> payer >> bathPrice);

            GameMode* gameMode = static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode());
            gameMode->setSpaWindowShown(xx, yy, payer, bathPrice);
            break;
        }

        case ServerNotificationType::editorPortalWaveData:
        {
            if(frameListener->getModeManager()->getCurrentModeType() != ModeManager::ModeType::EDITOR)
            {
                OD_LOG_ERR("Wrong mode " + Helper::toString(frameListener->getModeManager()->getCurrentModeType()));
                break;
            }
            std::string roomName;
            RoomPortalWaveConfig config;
            OD_ASSERT_TRUE(packetReceived >> roomName >> config);

            EditorMode* editorMode = static_cast<EditorMode*>(frameListener->getModeManager()->getCurrentMode());
            editorMode->showPortalWaveWindow(roomName, config);
            break;
        }

        case ServerNotificationType::possessionStart:
        {
            std::string creatureName;
            OD_ASSERT_TRUE(packetReceived >> creatureName);
            getPlayer()->setPossessedCreatureName(creatureName);
            frameListener->getCameraManager()->startPossession(creatureName);
            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME)
            {
                GameMode* gm = static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode());
                gm->notifyPossessionStarted();
            }
            break;
        }

        case ServerNotificationType::editorRegionData:
        {
            if(frameListener->getModeManager()->getCurrentModeType() != ModeManager::ModeType::EDITOR)
            {
                OD_LOG_ERR("Wrong mode " + Helper::toString(frameListener->getModeManager()->getCurrentModeType()));
                break;
            }
            uint32_t nbRegions = 0;
            if(!(packetReceived >> nbRegions))
            {
                OD_LOG_ERR("Truncated editorRegionData packet");
                break;
            }

            std::vector<LevelScriptRegion> regions;
            bool isComplete = true;
            for(uint32_t i = 0; i < nbRegions; ++i)
            {
                LevelScriptRegion region;
                if(!(packetReceived >> region.mName >> region.mX1 >> region.mY1 >> region.mX2 >> region.mY2))
                {
                    isComplete = false;
                    break;
                }
                regions.push_back(region);
            }
            if(!isComplete)
            {
                OD_LOG_ERR("Truncated editorRegionData packet");
                break;
            }

            EditorMode* editorMode = static_cast<EditorMode*>(frameListener->getModeManager()->getCurrentMode());
            editorMode->setRegions(regions);
            break;
        }

        case ServerNotificationType::possessionEnd:
        {
            // The creature the keeper returns from loses its aura and shows a short flash of light where it
            // stands. A creature that fell (the server says so: dead, knocked out or gone) shows another effect
            bool creatureLost = false;
            OD_ASSERT_TRUE(packetReceived >> creatureLost);
            Creature* possessed = gameMap->getCreature(getPlayer()->getPossessedCreatureName());
            RoomAmbience* ambience = RoomAmbience::getSingletonPtr();
            if(possessed != nullptr)
                possessed->endParticleEffectsByScript(Creature::POSSESSION_AURA_SCRIPT);
            if((possessed != nullptr) && possessed->getIsOnMap() && (ambience != nullptr))
            {
                Ogre::Vector3 position(static_cast<Ogre::Real>(possessed->getPosition().x),
                    static_cast<Ogre::Real>(possessed->getPosition().y), 0.0f);
                ambience->triggerEvent(creatureLost ? POSSESSION_LOST_EVENT : POSSESSION_END_EVENT, position, false,
                    std::string(), true);
            }
            getPlayer()->setPossessedCreatureName(std::string());
            frameListener->getCameraManager()->stopPossession();
            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME)
            {
                GameMode* gm = static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode());
                gm->notifyPossessionEnded();
                if(creatureLost)
                    gm->displayText(POSSESSION_LOST_COLOUR, Translation::tr(POSSESSION_LOST_TEXT));
                else
                    gm->displayText(POSSESSION_END_COLOUR, Translation::tr(POSSESSION_END_TEXT));
            }
            break;
        }

        case ServerNotificationType::possessionSkillBar:
        {
            // The skill bar of the possession view: per skill key its icon, its recovery and whether it can be used
            uint32_t count = 0;
            if(!(packetReceived >> count) || (count > PossessionBarRules::MAX_SLOTS))
            {
                OD_LOG_ERR("Invalid possessionSkillBar packet");
                break;
            }

            std::vector<PossessionBarRules::Slot> slots;
            bool isComplete = true;
            for(uint32_t index = 0; index < count; ++index)
            {
                PossessionBarRules::Slot slot;
                if(!(packetReceived >> slot.mIcon >> slot.mRemaining >> slot.mDuration >> slot.mUsable) ||
                   !std::isfinite(slot.mRemaining) || !std::isfinite(slot.mDuration) || (slot.mRemaining < 0.0) ||
                   (slot.mDuration < 0.0))
                {
                    isComplete = false;
                    break;
                }
                slots.push_back(slot);
            }
            if(!isComplete)
            {
                OD_LOG_ERR("Invalid possessionSkillBar packet");
                break;
            }

            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME)
            {
                GameMode* gm = static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode());
                gm->setPossessionSkillBar(slots);
            }
            break;
        }

        case ServerNotificationType::tutorialWindow:
        {
            // The tutorial window of the keeper: a step or a hint, its glowing HUD button, the arrow over a tile and
            // the tile area to mark
            LevelScriptTutorialState state;
            if(!(packetReceived >> state.mShown >> state.mStep >> state.mTotal >> state.mDone >> state.mContinue >> state.mHintId
                >> state.mVoice >> state.mText >> state.mGlow >> state.mArrow >> state.mArrowX >> state.mArrowY >> state.mArea
                >> state.mAreaX1 >> state.mAreaY1 >> state.mAreaX2 >> state.mAreaY2))
            {
                OD_LOG_ERR("Invalid tutorialWindow packet");
                break;
            }
            if(frameListener->getModeManager()->getCurrentModeType() == ModeManager::ModeType::GAME)
            {
                GameMode* gm = static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode());
                gm->setTutorialWindow(state);
            }
            break;
        }

        default:
        {
            OD_LOG_ERR("Unknown server command:"
                + Helper::toString(static_cast<int>(cmd)));
            break;
        }
    }

    return true;
}

void ODClient::processClientNotifications()
{
    while (isConnected())
    {
        // Wait until a message is place in the queue

        // Test whether there is something left to deal with
        if (mClientNotificationQueue.empty())
            break;

        ClientNotification* event = mClientNotificationQueue.front();
        mClientNotificationQueue.pop_front();

        if (!event)
            continue;

        switch (event->mType)
        {
            // If there are specific things to do before sending, it can be done here
            default:
                send(event->mPacket);
                break;
        }
        delete event;
    }
}

//! \brief Plays the interface sound of a notice of the server (the text reference before it is resolved): a finished
//! save, the hidden stone that opens a bonus chamber, a found heartstone shard, a critical notice (the heart in danger, a
//! raid) or the chime of an important event; other notices are silent.
void ODClient::playNoticeSound(const std::string& reference, EventShortNoticeType type)
{
    if((reference.compare(0, 15, "@msg.map.saved|") == 0) || (reference.compare(0, 14, "@msg.map.copy|") == 0))
        SoundEvents::playInterface(SoundInterface::SaveDone);
    else if(reference == "@msg.script.hiddenland")
        SoundEvents::playInterface(SoundInterface::HiddenStoneOpens);
    else if(reference == "@msg.script.shard")
        SoundEvents::playInterface(SoundInterface::HeartstoneShard);
    else if((reference.compare(0, 20, "@msg.skill.available") == 0) || (reference.compare(0, 16, "@msg.skill.level") == 0))
        SoundEvents::playInterface(SoundInterface::ResearchFinished);
    else if((reference.compare(0, 19, "@msg.heart.critical") == 0) || (reference.compare(0, 10, "@msg.raid.") == 0))
        SoundEvents::playInterface(SoundInterface::CriticalPopup);
    else if((type == EventShortNoticeType::majorGameEvent) || (type == EventShortNoticeType::aboutObjectives))
        SoundEvents::playInterface(SoundInterface::EventPopup);
}

void ODClient::addEventMessage(EventMessage* event)
{
    ODFrameListener* frameListener = ODFrameListener::getSingletonPtr();
    switch(frameListener->getModeManager()->getCurrentModeType())
    {
        case AbstractModeManager::GAME:
        case AbstractModeManager::EDITOR:
        {
            GameEditorModeBase* gm = static_cast<GameEditorModeBase*>(frameListener->getModeManager()->getCurrentMode());
            gm->receiveEventShortNotice(event);
            break;
        }
        // Note: Later, we can handle other modes here.
        default:
            delete event;
            break;
    }
}

void ODClient::refreshMainUI(const std::string& goalsString)
{
    ODFrameListener* frameListener = ODFrameListener::getSingletonPtr();
    if (frameListener->getModeManager()->getCurrentModeType() == AbstractModeManager::GAME)
    {
        GameMode* gm = static_cast<GameMode*>(frameListener->getModeManager()->getCurrentMode());
        gm->refreshPlayerGoals(goalsString);
        gm->refreshMainUI();
    }
    // Note: Later, we can handle other modes here if necessary.
}

//! \brief Presents a loading frame before connecting and keeps it through the map handshake. The hello names the room
//! packages of this client, and the limit of a previous server's room packages is removed.
bool ODClient::connect(const std::string& host, const int port, uint32_t timeout, const std::string& outputReplayFilename)
{
    mIsPlayerConfig = false;
    // Start the server socket listener as well as the server socket thread
    if (ODClient::getSingleton().isConnected())
    {
        OD_LOG_INF("Couldn't try to connect: The client is already connected");
        return false;
    }

    LoadingScreen loading;
    // The rooms of the previous server no longer limit the rooms until this server sends its room packages
    RoomPackages::clearServerPackages();
    mRefusalMessage.clear();
    if(!ODSocketClient::connect(host, port, timeout, outputReplayFilename))
        return false;
    LoadingScreen::loadStepDone(LoadingScreen::LOAD_CONNECTED);

    // Send a hello request to start the conversation with the server; it names the room packages of this client
    ODPacket packSend;
    packSend << ClientNotificationType::hello
        << std::string("OpenDungeons V ") + ODApplication::VERSION + NetworkProtocol::WIRE_SCHEMA_SUFFIX;
    ContentPackageCheck::writeList(packSend, RoomPackages::getAvailablePackageNames());
    send(packSend);
    loading.continueLoading();

    return true;
}

//! \brief Starts a replay; the replayed loadLevel sets the room packages of the recorded server again.
bool ODClient::replay(const std::string& filename)
{
    mIsPlayerConfig = false;
    RoomPackages::clearServerPackages();
    // Start the server socket listener as well as the server socket thread
    if (ODClient::getSingleton().isConnected())
    {
        OD_LOG_INF("Couldn't try to launch replay: The client is already connected");
        return false;
    }

    if(!ODSocketClient::replay(filename))
        return false;

    return true;
}

void ODClient::queueClientNotification(ClientNotification* n)
{
    mClientNotificationQueue.push_back(n);
}

void ODClient::requestNicknameChange(const std::string& nickname)
{
    if(getSource() != ODSource::network || getPlayer() == nullptr || getPlayer()->getNick() == nickname)
        return;
    if(!supportsLiveNickname())
    {
        OD_LOG_WRN("The connected server does not support changing the current player's nickname.");
        return;
    }
    queueClientNotification(ClientNotificationType::changeNick, nickname);
}

//! \brief Restores the normal presentation and disconnects from the server or replay. The room packages of that server
//! no longer limit the rooms.
void ODClient::disconnect(bool keepReplay)
{
    LoadingScreen::finish();
    ODSocketClient::disconnect(keepReplay);
    RoomPackages::clearServerPackages();
    while(!mClientNotificationQueue.empty())
    {
        delete mClientNotificationQueue.front();
        mClientNotificationQueue.pop_front();
    }

    mIsPlayerConfig = false;
}

void ODClient::notifyExit()
{
    disconnect();
}
