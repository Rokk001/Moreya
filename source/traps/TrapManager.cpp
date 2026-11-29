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

#include "traps/TrapManager.h"

#include "entities/Tile.h"
#include "game/Player.h"
#include "game/Skill.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "modes/InputCommand.h"
#include "modes/InputManager.h"
#include "network/ClientNotification.h"
#include "network/ODClient.h"
#include "network/ODServer.h"
#include "network/ServerNotification.h"
#include "traps/Trap.h"
#include "traps/TrapType.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/Translation.h"
#include "sound/SoundEvents.h"

static const std::string EMPTY_STRING;

namespace
{
    static std::vector<const TrapFactory*>& getFactories()
    {
        static std::vector<const TrapFactory*> factory(static_cast<uint32_t>(TrapType::nbTraps), nullptr);
        return factory;
    }
}

std::string TrapFactory::formatBuildTrap(TrapType type, uint32_t price) const
{
    return Translation::tr("trap.hint.build", {{"name", TrapManager::getTrapReadableName(type)}, {"price", Helper::toString(price)}});
}

//! \brief Shows the tiles and the price of the trap the player drags; a click on a place where nothing can be built
//! plays the sound of an invalid placement, a click without enough gold the error sound of the gold.
void TrapFactory::checkBuildTrapDefault(GameMap* gameMap, TrapType type, const InputManager& inputManager, InputCommand& inputCommand) const
{
    Player* player = gameMap->getLocalPlayer();
    int32_t pricePerTarget = TrapManager::costPerTile(type);
    int32_t playerGold = static_cast<int32_t>(player->getSeat()->getGold());
    std::vector<Tile*> buildableTiles = gameMap->getBuildableTilesForPlayerInArea(inputManager.mXPos,
        inputManager.mYPos, inputManager.mLStartDragX, inputManager.mLStartDragY, player);

    if(inputManager.mCommandState != InputCommandState::validated)
        inputCommand.selectTiles(buildableTiles);

    if(buildableTiles.empty())
    {
        Tile* hoveredTile = gameMap->getTile(inputManager.mXPos, inputManager.mYPos);
        inputCommand.displayTileBuildFailure(hoveredTile, player->getSeat());
        if(hoveredTile != nullptr)
            inputCommand.displayPointerText(Ogre::ColourValue::Red, Helper::toString(pricePerTarget));
        if(inputManager.mCommandState == InputCommandState::validated)
            SoundEvents::playInterface(SoundInterface::PlacementInvalid);
        return;
    }

    int32_t priceTotal = static_cast<int32_t>(buildableTiles.size()) * pricePerTarget;
    if(playerGold < priceTotal)
    {
        std::string txt = formatBuildTrap(type, priceTotal);
        inputCommand.displayText(Ogre::ColourValue::Red, Translation::tr("trap.hint.not_enough_gold", {{"text", txt}}));
        inputCommand.displayPointerText(Ogre::ColourValue::Red, Helper::toString(priceTotal));
        if(inputManager.mCommandState == InputCommandState::validated)
            SoundEvents::playInterface(SoundInterface::NoGold);
        return;
    }

    std::string txt = formatBuildTrap(type, priceTotal);
    inputCommand.displayText(Ogre::ColourValue::White, txt);
    inputCommand.displayPointerText(Ogre::ColourValue::Red, Helper::toString(priceTotal));

    if(inputManager.mCommandState != InputCommandState::validated)
        return;

    ClientNotification *clientNotification = TrapManager::createTrapClientNotification(type);
    uint32_t nbTiles = buildableTiles.size();
    clientNotification->mPacket << nbTiles;
    
    for(Tile* tile : buildableTiles)
        gameMap->tileToPacket(clientNotification->mPacket, tile);

    ODClient::getSingleton().queueClientNotification(clientNotification);
}

bool TrapFactory::getTrapTilesDefault(std::vector<Tile*>& tiles, GameMap* gameMap, Player* player, ODPacket& packet) const
{
    uint32_t nbTiles;
    OD_ASSERT_TRUE(packet >> nbTiles);

    while(nbTiles > 0)
    {
        --nbTiles;
        Tile* tile = gameMap->tileFromPacket(packet);
        if(tile == nullptr)
        {
            OD_LOG_ERR("unexpected null tile");
            return false;
        }

        if(!tile->isBuildableUpon(player->getSeat()))
        {
            OD_LOG_ERR("tile=" + Tile::displayAsString(tile) + ", seatId=" + Helper::toString(player->getSeat()->getId()));
            continue;
        }

        tiles.push_back(tile);
    }

    return true;
}

bool TrapFactory::buildTrapDefault(GameMap* gameMap, Trap* trap, Seat* seat, const std::vector<Tile*>& tiles) const
{
    if(tiles.empty())
        return false;

    trap->setupTrap(gameMap->nextUniqueNameTrap(trap->getType()), seat, tiles);
    trap->addToGameMap(gameMap);
    trap->createMesh();

    // if((seat->getPlayer() != nullptr) &&
    //    (seat->getPlayer()->getIsHuman()))
    // {
        // We notify the clients with vision of the changed tiles. Note that we need
        // to calculate per seat since they could have vision on different parts of the building
        std::map<Seat*,std::vector<Tile*>> tilesPerSeat;
        const std::vector<Seat*>& seats = gameMap->getSeats();
        for(Seat* tmpSeat : seats)
        {
            if(tmpSeat->getPlayer() == nullptr)
                continue;
            if(!tmpSeat->getPlayer()->getIsHuman())
                continue;

            for(Tile* tile : tiles)
            {
                if(!tmpSeat->hasVisionOnTile(tile))
                    continue;

                tile->changeNotifiedForSeat(tmpSeat);
                tilesPerSeat[tmpSeat].push_back(tile);
            }
        }

        for(const std::pair<Seat* const,std::vector<Tile*>>& p : tilesPerSeat)
        {
            uint32_t nbTiles = p.second.size();
            ServerNotification serverNotification(
                ServerNotificationType::refreshTiles, p.first->getPlayer());
            serverNotification.mPacket << nbTiles;
            serverNotification.mPacket << gameMap->getNodeType();    
            
            for(Tile* tile : p.second)
            {
                gameMap->tileToPacket(serverNotification.mPacket, tile);
                p.first->updateTileStateForSeat(tile, false);
                tile->exportToPacketForUpdate(serverNotification.mPacket, p.first);
            }
            ODServer::getSingleton().sendAsyncMsg(serverNotification);
        }
    // }

    trap->updateActiveSpots(gameMap);

    return true;
}

void TrapFactory::checkBuildTrapDefaultEditor(GameMap* gameMap, TrapType type, const InputManager& inputManager, InputCommand& inputCommand) const
{
    std::string txt = TrapManager::getTrapReadableName(type);
    inputCommand.displayText(Ogre::ColourValue::White, txt);
    if(inputManager.mCommandState == InputCommandState::infoOnly)
    {
        inputCommand.selectSquaredTiles(inputManager.mXPos, inputManager.mYPos, inputManager.mXPos,
            inputManager.mYPos);
        return;
    }

    std::vector<Tile*> tiles = gameMap->rectangularRegion(inputManager.mXPos,
        inputManager.mYPos, inputManager.mLStartDragX, inputManager.mLStartDragY);

    std::vector<Tile*> buildableTiles;
    for(Tile* tile : tiles)
    {
        // We accept any tile if there is no building
        if(tile->getIsBuilding())
            continue;

        buildableTiles.push_back(tile);
    }
    if(inputManager.mCommandState == InputCommandState::building)
    {
        inputCommand.selectTiles(buildableTiles);
        return;
    }

    ClientNotification *clientNotification = TrapManager::createTrapClientNotificationEditor(type);
    uint32_t nbTiles = buildableTiles.size();
    int32_t seatId = inputManager.mSeatIdSelected;
    clientNotification->mPacket << seatId;
    clientNotification->mPacket << nbTiles;
        
    for(Tile* tile : buildableTiles)
        gameMap->tileToPacket(clientNotification->mPacket, tile);

    ODClient::getSingleton().queueClientNotification(clientNotification);
}

//! \brief Builds the trap of an editor request on its tiles. All tiles are read before one is changed, so a request
//! with a tile outside the map changes nothing; the trap is deleted whenever it is not added to the map.
bool TrapFactory::buildTrapDefaultEditor(GameMap* gameMap, Trap* trap, ODPacket& packet) const
{
    int32_t seatId;
    OD_ASSERT_TRUE(packet >> seatId);
    Seat* seatTrap = gameMap->getSeatById(seatId);
    if(seatTrap == nullptr)
    {
        OD_LOG_ERR("seatId=" + Helper::toString(seatId));
        delete trap;
        return false;
    }

    std::vector<Tile*> packetTiles;
    uint32_t nbTiles;
    OD_ASSERT_TRUE(packet >> nbTiles);

    while(nbTiles > 0)
    {
        --nbTiles;
        Tile* tile = gameMap->tileFromPacket(packet);
        if(tile == nullptr)
        {
            OD_LOG_ERR("unexpected null tile");
            delete trap;
            return false;
        }
        packetTiles.push_back(tile);
    }

    std::vector<Tile*> tiles;
    for(Tile* tile : packetTiles)
    {
        // If the tile is not buildable, we change it
        if(tile->getCoveringBuilding() != nullptr)
        {
            OD_LOG_ERR("tile=" + Tile::displayAsString(tile) + ", seatId=" + Helper::toString(seatId));
            continue;
        }

        tiles.push_back(tile);
        if((tile->getType() != TileType::gold) &&
           (tile->getType() != TileType::dirt))
        {
            tile->setType(TileType::dirt);
        }
        tile->setFullness(0.0);
        tile->claimTile(seatTrap);
        tile->computeTileVisual();
    }


    // Without a free tile the trap is not added to the map
    if(!buildTrapDefault(gameMap, trap, seatTrap, tiles))
    {
        delete trap;
        return false;
    }
    return true;
}

void TrapManager::registerFactory(const TrapFactory* factory)
{
    std::vector<const TrapFactory*>& factories = getFactories();
    uint32_t index = static_cast<uint32_t>(factory->getTrapType());
    if(index >= factories.size())
    {
        OD_LOG_ERR("type=" + Helper::toString(index) + ", factories.size=" + Helper::toString(factories.size()));
        return;
    }

    factories[index] = factory;
}

void TrapManager::unregisterFactory(const TrapFactory* factory)
{
    std::vector<const TrapFactory*>& factories = getFactories();
    std::vector<const TrapFactory*>::iterator it = std::find(factories.begin(), factories.end(), factory);
    if(it == factories.end())
    {
        OD_LOG_ERR("Trying to unregister unknown factory=" + factory->getName());
        return;
    }
    factories.erase(it);
}

Trap* TrapManager::load(GameMap* gameMap, std::istream& is)
{
    if(!is.good())
        return nullptr;

    std::vector<const TrapFactory*>& factories = getFactories();
    std::string nextParam;
    OD_ASSERT_TRUE(is >> nextParam);
    const TrapFactory* factoryToUse = nullptr;
    for(const TrapFactory* factory : factories)
    {
        if(factory == nullptr)
            continue;

        if(factory->getName().compare(nextParam) != 0)
            continue;

        factoryToUse = factory;
        break;
    }

    if(factoryToUse == nullptr)
    {
        OD_LOG_ERR("Unknown Trap type=" + nextParam);
        return nullptr;
    }

    Trap* trap = factoryToUse->getTrapFromStream(gameMap, is);
    if(!trap->importFromStream(is))
    {
        OD_LOG_ERR("Couldn't load creature Trap type=" + nextParam);
        delete trap;
        return nullptr;
    }

    return trap;
}

void TrapManager::dispose(const Trap* trap)
{
    delete trap;
}

void TrapManager::write(const Trap& trap, std::ostream& os)
{
    os << trap.getName();
    trap.exportToStream(os);
}

void TrapManager::checkBuildTrap(GameMap* gameMap, TrapType type, const InputManager& inputManager, InputCommand& inputCommand)
{
    std::vector<const TrapFactory*>& factories = getFactories();
    uint32_t index = static_cast<uint32_t>(type);
    if(index >= factories.size())
    {
        OD_LOG_ERR("type=" + Helper::toString(index) + ", factories.size=" + Helper::toString(factories.size()));
        return;
    }

    const TrapFactory& factory = *factories[index];
    factory.checkBuildTrap(gameMap, inputManager, inputCommand);
}

bool TrapManager::buildTrap(GameMap* gameMap, TrapType type, Player* player, ODPacket& packet)
{
    std::vector<const TrapFactory*>& factories = getFactories();
    uint32_t index = static_cast<uint32_t>(type);
    if(index >= factories.size())
    {
        OD_LOG_ERR("type=" + Helper::toString(index) + ", factories.size=" + Helper::toString(factories.size()));
        return false;
    }

    const TrapFactory& factory = *factories[index];
    return factory.buildTrap(gameMap, player, packet);
}

void TrapManager::checkBuildTrapEditor(GameMap* gameMap, TrapType type, const InputManager& inputManager, InputCommand& inputCommand)
{
    std::vector<const TrapFactory*>& factories = getFactories();
    uint32_t index = static_cast<uint32_t>(type);
    if(index >= factories.size())
    {
        OD_LOG_ERR("type=" + Helper::toString(index) + ", factories.size=" + Helper::toString(factories.size()));
        return;
    }

    const TrapFactory& factory = *factories[index];
    factory.checkBuildTrapEditor(gameMap, inputManager, inputCommand);
}

//! \brief Builds a trap the editor placed; a type outside the factories or without a factory builds nothing and
//! returns false.
bool TrapManager::buildTrapEditor(GameMap* gameMap, TrapType type, ODPacket& packet)
{
    std::vector<const TrapFactory*>& factories = getFactories();
    uint32_t index = static_cast<uint32_t>(type);
    if(index >= factories.size())
    {
        OD_LOG_ERR("type=" + Helper::toString(index) + ", factories.size=" + Helper::toString(factories.size()));
        return false;
    }

    // A type without a registered factory has nothing to build
    if(factories[index] == nullptr)
    {
        OD_LOG_ERR("no trap factory for type=" + Helper::toString(index));
        return false;
    }

    const TrapFactory& factory = *factories[index];
    return factory.buildTrapEditor(gameMap, packet);
}

bool TrapManager::buildTrapOnTiles(GameMap* gameMap, TrapType type, Player* player, const std::vector<Tile*>& tiles, bool noFee =false)
{
    return buildTrapOnTiles(gameMap, type, player->getSeat(), tiles, noFee);
}

bool TrapManager::buildTrapOnTiles(GameMap* gameMap, TrapType type, Seat* seatPtr, const std::vector<Tile*>& tiles, bool noFee =false)
{
    std::vector<const TrapFactory*>& factories = getFactories();
    uint32_t index = static_cast<uint32_t>(type);
    if(index >= factories.size())
    {
        OD_LOG_ERR("type=" + Helper::toString(index) + ", factories.size=" + Helper::toString(factories.size()));
        return false;
    }

    const TrapFactory& factory = *factories[index];
    return factory.buildTrapOnTiles(gameMap, seatPtr, tiles, noFee);
}

//! \brief Reads a trap of a saved game; a trap that could not be read gives no trap.
Trap* TrapManager::getTrapFromStream(GameMap* gameMap, std::istream& is)
{
    TrapType type;
    if(!(is >> type))
        return nullptr;

    std::vector<const TrapFactory*>& factories = getFactories();
    uint32_t index = static_cast<uint32_t>(type);
    if(index >= factories.size())
    {
        OD_LOG_ERR("type=" + Helper::toString(index) + ", factories.size=" + Helper::toString(factories.size()));
        return nullptr;
    }

    if(factories[index] == nullptr)
    {
        OD_LOG_ERR("no trap factory for type=" + Helper::toString(index));
        return nullptr;
    }

    const TrapFactory& factory = *factories[index];
    Trap* trap = factory.getTrapFromStream(gameMap, is);
    if((trap != nullptr) && trap->hasImportFailed())
    {
        // A trap that could not be read has no seat or tiles to be added to the map with
        OD_LOG_ERR("Could not read the trap " + trap->getName() + " of type=" + Helper::toString(index));
        delete trap;
        return nullptr;
    }
    return trap;
}

const std::string& TrapManager::getTrapNameFromTrapType(TrapType type)
{
    std::vector<const TrapFactory*>& factories = getFactories();
    uint32_t index = static_cast<uint32_t>(type);
    if(index >= factories.size())
    {
        OD_LOG_ERR("type=" + Helper::toString(index) + ", factories.size=" + Helper::toString(factories.size()));
        return EMPTY_STRING;
    }

    const TrapFactory& factory = *factories[index];
    return factory.getName();
}

std::string TrapManager::getTrapReadableName(TrapType type)
{
    std::vector<const TrapFactory*>& factories = getFactories();
    uint32_t index = static_cast<uint32_t>(type);
    if(index >= factories.size())
    {
        OD_LOG_ERR("type=" + Helper::toString(index) + ", factories.size=" + Helper::toString(factories.size()));
        return EMPTY_STRING;
    }

    const TrapFactory& factory = *factories[index];
    return factory.getNameReadable();
}

TrapType TrapManager::getTrapTypeFromTrapName(const std::string& name)
{
    std::vector<const TrapFactory*>& factories = getFactories();
    for(const TrapFactory* factory : factories)
    {
        if(factory == nullptr)
            continue;
        if(factory->getName().compare(name) != 0)
            continue;

        return factory->getTrapType();
    }

    OD_LOG_ERR("Cannot find Trap name=" + name);
    return TrapType::nullTrapType;
}

void TrapManager::checkSellTrapTiles(GameMap* gameMap, const InputManager& inputManager, InputCommand& inputCommand)
{
    std::vector<Tile*> tiles = gameMap->rectangularRegion(inputManager.mXPos,
        inputManager.mYPos, inputManager.mLStartDragX, inputManager.mLStartDragY);
    checkSellTrapTiles(gameMap, inputManager, inputCommand, tiles);
}

//! \brief Shows the price of the traps the player would sell; a confirmed sale is sent with the sound of the coins
//! that come back.
void TrapManager::checkSellTrapTiles(GameMap* gameMap, const InputManager& inputManager, InputCommand& inputCommand,
    const std::vector<Tile*>& tiles)
{
    Player* player = gameMap->getLocalPlayer();
    std::vector<Tile*> sellTiles;
    uint32_t priceTotal = 0;
    for(Tile* tile : tiles)
    {
        if(!tile->getIsTrap())
            continue;

        if(tile->getSeat() != player->getSeat())
            continue;

        sellTiles.push_back(tile);
        priceTotal += tile->getRefundPriceTrap();
    }

    if(sellTiles.empty())
    {
        inputCommand.unselectAllTiles();
        inputCommand.displayText(Ogre::ColourValue::Red, Translation::tr("trap.hint.select_trap_to_sell"));
        return;
    }

    inputCommand.displayText(Ogre::ColourValue::White, formatSellTrap(priceTotal));

    if(inputManager.mCommandState != InputCommandState::validated)
    {
        inputCommand.selectTiles(sellTiles);
        return;
    }

    inputCommand.unselectAllTiles();

    ClientNotification *clientNotification = new ClientNotification(
        ClientNotificationType::askSellTrapTiles);
    uint32_t nbTiles = sellTiles.size();
    clientNotification->mPacket << nbTiles;
    // clientNotification->mPacket << gameMap->getNodeType();    
    for(Tile* tile : sellTiles)
        gameMap->tileToPacket(clientNotification->mPacket, tile);

    // The coins come back
    SoundEvents::playInterface(SoundInterface::SellConfirm);
    ODClient::getSingleton().queueClientNotification(clientNotification);
}

//! \brief Sells selected trap tiles for their configured refund share.
void TrapManager::sellTrapTiles(GameMap* gameMap, Seat* seatSell, ODPacket& packet)
{
    uint32_t nbTiles;
    OD_ASSERT_TRUE(packet >> nbTiles);
    int32_t price = 0;
    std::set<Trap*> traps;
    std::vector<Tile*> tiles;
    while(nbTiles > 0)
    {
        --nbTiles;
        Tile* tile = gameMap->tileFromPacket(packet);
        if(tile == nullptr)
        {
            OD_LOG_ERR("tile=" + Tile::displayAsString(tile));
            continue;
        }
        Trap* trap = tile->getCoveringTrap();
        if(trap == nullptr)
            continue;

        if(!trap->canSeatSellBuilding(seatSell))
            continue;

        if(!trap->removeCoveredTile(tile))
        {
            OD_LOG_ERR("trap=" + trap->getName() + ", tile=" + Tile::displayAsString(tile) + ", seatId=" + Helper::toString(seatSell->getId()));
            continue;
        }

        price += static_cast<int32_t>(costPerTile(trap->getType()) * ConfigManager::getSingleton().getTrapConfigDoubleOrDefault("TrapSellRefundShare", 0.5));
        tiles.push_back(tile);
        traps.insert(trap);
    }

    gameMap->addGoldToSeat(price, seatSell->getId());

    // We notify the clients with vision of the changed tiles. Note that we need
    // to calculate per seat since the could have vision on different parts of the building
    std::map<Seat*,std::vector<Tile*>> tilesPerSeat;
    const std::vector<Seat*>& seats = gameMap->getSeats();
    for(Seat* seat : seats)
    {
        if(seat->getPlayer() == nullptr)
            continue;
        if(!seat->getPlayer()->getIsHuman())
            continue;

        for(Tile* tile : tiles)
        {
            if(!seat->hasVisionOnTile(tile))
                continue;

            tile->changeNotifiedForSeat(seat);
            tilesPerSeat[seat].push_back(tile);
        }
    }

    for(const std::pair<Seat* const,std::vector<Tile*>>& p : tilesPerSeat)
    {
        uint32_t nbTiles = p.second.size();
        ServerNotification serverNotification(
            ServerNotificationType::refreshTiles, p.first->getPlayer());
        serverNotification.mPacket << nbTiles;
        serverNotification.mPacket << gameMap->getNodeType();  
        
        for(Tile* tile : p.second)
        {
            gameMap->tileToPacket(serverNotification.mPacket, tile);
            p.first->updateTileStateForSeat(tile, false);
            tile->exportToPacketForUpdate(serverNotification.mPacket, p.first);
        }
        ODServer::getSingleton().sendAsyncMsg(serverNotification);
    }

    // We update active spots of each impacted traps
    for(Trap* trap : traps)
        trap->updateActiveSpots();
}

//! \brief The cursor text of a sale: the gold the keeper gets back, in the chosen language.
std::string TrapManager::formatSellTrap(int price)
{
    return Translation::tr("ui.cursor.sell_gold", {{"gold", Helper::toString(price)}});
}

//! \brief Removes the room or trap tiles the editor selects, with the erase sound of the editor.
void TrapManager::checkSellTrapTilesEditor(GameMap* gameMap, const InputManager& inputManager, InputCommand& inputCommand)
{
    if(inputManager.mCommandState == InputCommandState::infoOnly)
    {
        inputCommand.displayText(Ogre::ColourValue::White, Translation::tr("trap.hint.remove_tiles"));
        inputCommand.selectSquaredTiles(inputManager.mXPos, inputManager.mYPos, inputManager.mXPos, inputManager.mYPos);
        return;
    }

    std::vector<Tile*> sellTiles;
    std::vector<Tile*> tiles = gameMap->rectangularRegion(inputManager.mXPos,
        inputManager.mYPos, inputManager.mLStartDragX, inputManager.mLStartDragY);
    for(Tile* tile : tiles)
    {
        if(!tile->getIsTrap())
            continue;

        sellTiles.push_back(tile);
    }

    if(inputManager.mCommandState == InputCommandState::building)
    {
        inputCommand.selectTiles(sellTiles);
        inputCommand.displayText(Ogre::ColourValue::White, Translation::tr("trap.hint.remove_tiles"));
        return;
    }

    inputCommand.unselectAllTiles();

    ClientNotification *clientNotification = new ClientNotification(
        ClientNotificationType::editorAskDestroyTrapTiles);
    uint32_t nbTiles = sellTiles.size();
    clientNotification->mPacket << nbTiles;
    
    for(Tile* tile : sellTiles)
        gameMap->tileToPacket(clientNotification->mPacket, tile);

    SoundEvents::playInterface(SoundInterface::EditorErase);
    ODClient::getSingleton().queueClientNotification(clientNotification);
}

void TrapManager::sellTrapTilesEditor(GameMap* gameMap, ODPacket& packet)
{
    uint32_t nbTiles;
    OD_ASSERT_TRUE(packet >> nbTiles);
    std::set<Trap*> traps;
    std::vector<Tile*> tiles;
    while(nbTiles > 0)
    {
        --nbTiles;
        Tile* tile = gameMap->tileFromPacket(packet);
        if(tile == nullptr)
        {
            OD_LOG_ERR("tile=" + Tile::displayAsString(tile));
            continue;
        }
        Trap* trap = tile->getCoveringTrap();
        if(trap == nullptr)
            continue;

        if(!trap->removeCoveredTile(tile))
        {
            OD_LOG_ERR("trap=" + trap->getName() + ", tile=" + Tile::displayAsString(tile));
            continue;
        }

        tiles.push_back(tile);
        traps.insert(trap);
    }

    // We notify the clients with vision of the changed tiles. Note that we need
    // to calculate per seat since the could have vision on different parts of the building
    std::map<Seat*,std::vector<Tile*>> tilesPerSeat;
    const std::vector<Seat*>& seats = gameMap->getSeats();
    for(Seat* seat : seats)
    {
        if(seat->getPlayer() == nullptr)
            continue;
        if(!seat->getPlayer()->getIsHuman())
            continue;

        for(Tile* tile : tiles)
        {
            if(!seat->hasVisionOnTile(tile))
                continue;

            tile->changeNotifiedForSeat(seat);
            tilesPerSeat[seat].push_back(tile);
        }
    }

    for(const std::pair<Seat* const,std::vector<Tile*>>& p : tilesPerSeat)
    {
        uint32_t nbTiles = p.second.size();
        ServerNotification serverNotification(
            ServerNotificationType::refreshTiles, p.first->getPlayer());
        serverNotification.mPacket << nbTiles;
        serverNotification.mPacket << gameMap->getNodeType();   
        
        for(Tile* tile : p.second)
        {
            gameMap->tileToPacket(serverNotification.mPacket, tile);
            p.first->updateTileStateForSeat(tile, false);
            tile->exportToPacketForUpdate(serverNotification.mPacket, p.first);
        }
        ODServer::getSingleton().sendAsyncMsg(serverNotification);
    }

    // We update active spots of each impacted Traps
    for(Trap* trap : traps)
        trap->updateActiveSpots();
}

int TrapManager::costPerTile(TrapType type)
{
    std::vector<const TrapFactory*>& factories = getFactories();
    uint32_t index = static_cast<uint32_t>(type);
    if(index >= factories.size())
    {
        OD_LOG_ERR("type=" + Helper::toString(index) + ", factories.size=" + Helper::toString(factories.size()));
        return 0;
    }

    const TrapFactory& factory = *factories[index];
    return factory.getCostPerTile();
}

const std::string& TrapManager::getMeshFromTrapType(TrapType type)
{
    std::vector<const TrapFactory*>& factories = getFactories();
    uint32_t index = static_cast<uint32_t>(type);
    if(index >= factories.size())
    {
        OD_LOG_ERR("type=" + Helper::toString(index) + ", factories.size=" + Helper::toString(factories.size()));
        return EMPTY_STRING;
    }

    const TrapFactory& factory = *factories[index];
    return factory.getMeshName();
}

ClientNotification* TrapManager::createTrapClientNotification(TrapType type)
{
    ClientNotification *clientNotification = new ClientNotification(ClientNotificationType::askBuildTrap);
    clientNotification->mPacket << type;
    return clientNotification;
}

ClientNotification* TrapManager::createTrapClientNotificationEditor(TrapType type)
{
    ClientNotification *clientNotification = new ClientNotification(ClientNotificationType::editorAskBuildTrap);
    clientNotification->mPacket << type;
    return clientNotification;
}

int32_t TrapManager::getNeededWorkshopPointsPerTrap(TrapType trapType)
{
    switch(trapType)
    {
        case TrapType::nullTrapType:
            return 0;
        case TrapType::cannon:
            return ConfigManager::getSingleton().getTrapConfigInt32("CannonWorkshopPointsPerTile");
        case TrapType::spike:
            return ConfigManager::getSingleton().getTrapConfigInt32("SpikeWorkshopPointsPerTile");
        case TrapType::boulder:
            return ConfigManager::getSingleton().getTrapConfigInt32("BoulderWorkshopPointsPerTile");
        case TrapType::fear:
            return ConfigManager::getSingleton().getTrapConfigInt32("FearWorkshopPointsPerTile");
        case TrapType::gas:
            return ConfigManager::getSingleton().getTrapConfigInt32("GasWorkshopPointsPerTile");
        case TrapType::lightning:
            return ConfigManager::getSingleton().getTrapConfigInt32("LightningWorkshopPointsPerTile");
        case TrapType::fireburst:
            return ConfigManager::getSingleton().getTrapConfigInt32("FireburstWorkshopPointsPerTile");
        case TrapType::freeze:
            return ConfigManager::getSingleton().getTrapConfigInt32("FreezeWorkshopPointsPerTile");
        case TrapType::watchBanner:
            return ConfigManager::getSingleton().getTrapConfigInt32("WatchBannerWorkshopPointsPerTile");
        case TrapType::doorWooden:
            return ConfigManager::getSingleton().getTrapConfigInt32("WoodenDoorPointsPerTile");
        case TrapType::doorIronbound:
            return ConfigManager::getSingleton().getTrapConfigInt32("IronboundDoorPointsPerTile");
        case TrapType::doorSteel:
            return ConfigManager::getSingleton().getTrapConfigInt32("SteelDoorPointsPerTile");
        case TrapType::doorBarricade:
            return ConfigManager::getSingleton().getTrapConfigInt32("BarricadeDoorPointsPerTile");
        case TrapType::alarm:
            return ConfigManager::getSingleton().getTrapConfigInt32("AlarmWorkshopPointsPerTile");
        case TrapType::doorSecret:
            return ConfigManager::getSingleton().getTrapConfigInt32("SecretDoorPointsPerTile");
        case TrapType::doorRuned:
            return ConfigManager::getSingleton().getTrapConfigInt32("RunedDoorPointsPerTile");
        case TrapType::trigger:
            return ConfigManager::getSingleton().getTrapConfigInt32("TriggerWorkshopPointsPerTile");
        default:
            OD_LOG_ERR("Asked for wrong trap type=" + getTrapNameFromTrapType(trapType));
            break;
    }
    // We shouldn't go here
    return 0;
}
