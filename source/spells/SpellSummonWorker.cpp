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

#include "spells/SpellSummonWorker.h"

#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/GameEntityType.h"
#include "entities/Tile.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "modes/InputCommand.h"
#include "modes/InputManager.h"
#include "network/ODClient.h"
#include "spells/SpellType.h"
#include "spells/SpellManager.h"
#include "utils/ConfigManager.h"
#include "game/SkillManager.h"
#include "game/SkillType.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/Translation.h"

#include <algorithm>

const std::string SpellSummonWorkerName = "summonWorker";
const std::string SpellSummonWorkerNameKey = "spell.summonworker.name";
const std::string SpellSummonWorkerCooldownKey = "SummonWorkerCooldown";
const SpellType SpellSummonWorker::mSpellType = SpellType::summonWorker;
//! Turns the arrival look stays on a worker that was just summoned
static const int32_t ARRIVAL_EFFECT_TURNS = 5;

namespace
{
class SpellSummonWorkerFactory : public SpellFactory
{
    SpellType getSpellType() const override
    { return SpellSummonWorker::mSpellType; }

    const std::string& getName() const override
    { return SpellSummonWorkerName; }

    const std::string& getCooldownKey() const override
    { return SpellSummonWorkerCooldownKey; }

    //! \brief The name shown to the player, in the chosen language.
    std::string getNameReadable() const override
    { return Translation::tr(SpellSummonWorkerNameKey); }

    virtual void checkSpellCast(GameMap* gameMap, const InputManager& inputManager, InputCommand& inputCommand) const override
    { SpellSummonWorker::checkSpellCast(gameMap, inputManager, inputCommand); }

    virtual bool castSpell(GameMap* gameMap, Player* player, ODPacket& packet) const override
    { return SpellSummonWorker::castSpell(gameMap, player, packet); }

    Spell* getSpellFromStream(GameMap* gameMap, std::istream &is) const override
    { return SpellSummonWorker::getSpellFromStream(gameMap, is); }

    Spell* getSpellFromPacket(GameMap* gameMap, ODPacket &is) const override
    { return SpellSummonWorker::getSpellFromPacket(gameMap, is); }
};

// Register the factory
static SpellRegister reg(new SpellSummonWorkerFactory);

//! \brief How many workers the seat is taken to own when the next one is priced.
//! Seat::getNumCreaturesWorkers() is only recomputed once per turn, in GameMap::doTurn(), so it
//! does not know about the workers summoned since, and the price of a worker grows with every
//! worker already owned: casting several times within one turn used to buy every worker at the
//! price of the first. Counting the living workers on the map sees those workers straight away,
//! but it can also miss one, hence the larger of the two counts.
//! \param gameMap The game map holding the creatures.
//! \param seat The seat whose workers are counted.
//! \return The number of workers to base the price on.
int32_t getNbWorkersForSeat(GameMap* gameMap, const Seat* seat)
{
    int32_t nbWorkers = 0;
    for(const Creature* creature : gameMap->getCreatures())
    {
        if(creature->getSeat() != seat)
            continue;
        if(!creature->isAlive())
            continue;
        if(!creature->getDefinition()->isWorker())
            continue;

        ++nbWorkers;
    }

    return std::max(nbWorkers, static_cast<int32_t>(seat->getNumCreaturesWorkers()));
}
}

//! \brief Checks on the client if the worker can be paid; the price follows the summon worker research.
void SpellSummonWorker::checkSpellCast(GameMap* gameMap, const InputManager& inputManager, InputCommand& inputCommand)
{
    Player* player = gameMap->getLocalPlayer();
    int32_t playerMana = static_cast<int32_t>(player->getSeat()->getMana());

    std::vector<GameEntity*> targets;
    gameMap->playerSelects(targets, inputManager.mXPos, inputManager.mYPos, inputManager.mLStartDragX,
        inputManager.mLStartDragY, SelectionTileAllowed::groundClaimedAllied, SelectionEntityWanted::tiles, player);

    if(targets.empty())
    {
        inputCommand.unselectAllTiles();
        inputCommand.displayText(Ogre::ColourValue::Red, Translation::tr("spell.hint.summon_on_claimed_ground"));
        return;
    }

    int32_t nbWorkers = getNbWorkersForSeat(gameMap, player->getSeat());
    int32_t basePrice = static_cast<int32_t>(std::round(SkillManager::getResearchValue(
        player->getSeat(), SkillType::spellSummonWorker,
        ConfigManager::getSingleton().getSpellConfigInt32("SummonWorkerBasePrice"), ResearchEffect::Price)));

    int32_t priceTotal = 0;

    std::vector<Tile*> tiles;
    for(GameEntity* target : targets)
    {
        if(target->getObjectType() != GameEntityType::tile)
        {
            static bool logMsg = false;
            if(!logMsg)
            {
                logMsg = true;
                OD_LOG_ERR("Wrong target name=" + target->getName() + ", type=" + Helper::toString(static_cast<int32_t>(target->getObjectType())));
            }
            continue;
        }

        Tile* tile = static_cast<Tile*>(target);
        int32_t newPrice = priceTotal + getWorkerPrice(basePrice, nbWorkers);
        if(newPrice > playerMana)
                break;

        tiles.push_back(tile);
        priceTotal = newPrice;
        ++nbWorkers;
    }

    if(tiles.empty())
    {
        inputCommand.unselectAllTiles();
        inputCommand.displayText(Ogre::ColourValue::Red, Translation::tr("spell.hint.not_enough_mana", {{"text", formatCastSpell(SpellType::summonWorker, getNextWorkerPriceForPlayer(gameMap, player))}}));
        playNotEnoughManaLine(inputManager);
        return;
    }
    inputCommand.displayText(Ogre::ColourValue::White, formatCastSpell(SpellType::summonWorker, priceTotal));

    if(inputManager.mCommandState != InputCommandState::validated)
    {
        inputCommand.selectTiles(tiles);
        return;
    }

    inputCommand.unselectAllTiles();

    ClientNotification *clientNotification = SpellManager::createSpellClientNotification(SpellType::summonWorker);
    uint32_t nbTiles = tiles.size();
    clientNotification->mPacket << nbTiles;
    for(Tile* tile : tiles)
        gameMap->tileToPacket(clientNotification->mPacket, tile);

    ODClient::getSingleton().queueClientNotification(clientNotification);
}

bool SpellSummonWorker::castSpell(GameMap* gameMap, Player* player, ODPacket& packet)
{
    uint32_t nbTiles;
    OD_ASSERT_TRUE(packet >> nbTiles);
    std::vector<Tile*> tiles;
    while(nbTiles > 0)
    {
        --nbTiles;
        Tile* tile = gameMap->tileFromPacket(packet);
        if(tile == nullptr)
            return false;

        tiles.push_back(tile);
    }

    if(tiles.empty())
        return false;

    return summonWorkersOnTiles(gameMap, player, tiles);
}

//! \brief Summons workers on the tiles; the price follows the summon worker research.
bool SpellSummonWorker::summonWorkersOnTiles(GameMap* gameMap, Player* player, const std::vector<Tile*>& tiles)
{
    // Creates a creature from the first worker class found for the given faction.
    const CreatureDefinition* classToSpawn = player->getSeat()->getWorkerClassToSpawn();

    if (classToSpawn == nullptr)
    {
        OD_LOG_ERR("No worker creature definition, class=nullptr, player=" + player->getNick());
        return false;
    }

    int32_t nbWorkers = getNbWorkersForSeat(gameMap, player->getSeat());
    int32_t basePrice = static_cast<int32_t>(std::round(SkillManager::getResearchValue(
        player->getSeat(), SkillType::spellSummonWorker,
        ConfigManager::getSingleton().getSpellConfigInt32("SummonWorkerBasePrice"), ResearchEffect::Price)));

    int32_t playerMana = static_cast<int32_t>(player->getSeat()->getMana());
    int32_t priceTotal = 0;

    std::vector<Tile*> tilesSummon;
    for(Tile* tile : tiles)
    {
        int32_t newPrice = priceTotal + getWorkerPrice(basePrice, nbWorkers);
        if(newPrice > playerMana)
                break;

        tilesSummon.push_back(tile);
        priceTotal = newPrice;
        ++nbWorkers;
    }

    if(!player->getSeat()->takeMana(priceTotal))
        return false;

    for(Tile* tile : tilesSummon)
    {
        Creature* newCreature = new Creature(gameMap, classToSpawn, player->getSeat());
        OD_LOG_INF("Spawning a creature class=" + classToSpawn->getClassName()
            + ", name=" + newCreature->getName() + ", seatId=" + Helper::toString(player->getSeat()->getId()));

        newCreature->addToGameMap();
        Ogre::Vector3 spawnPosition(static_cast<Ogre::Real>(tile->getX()),
                                    static_cast<Ogre::Real>(tile->getY()),
                                    static_cast<Ogre::Real>(0.0));
        newCreature->addParticleEffect("SummonWorker", 3);
        newCreature->addParticleEffect("SpellCreatureArrival", ARRIVAL_EFFECT_TURNS);
        newCreature->createMesh();
        newCreature->setPosition(spawnPosition);
        player->getSeat()->notifyCreatureArrival(classToSpawn->getClassName());
        fireSpellEffect(*tile, "Summon", "SummonWorkerCast", gameMap, player->getSeat());
    }

    return true;
}

//! \brief The price of the next worker of the player, with the summon worker research.
int32_t SpellSummonWorker::getNextWorkerPriceForPlayer(GameMap* gameMap, Player* player)
{
    int32_t nbWorkers = getNbWorkersForSeat(gameMap, player->getSeat());
    int32_t basePrice = static_cast<int32_t>(std::round(SkillManager::getResearchValue(
        player->getSeat(), SkillType::spellSummonWorker,
        ConfigManager::getSingleton().getSpellConfigInt32("SummonWorkerBasePrice"), ResearchEffect::Price)));

    return getWorkerPrice(basePrice, nbWorkers);
}

int32_t SpellSummonWorker::getWorkerPrice(int32_t basePrice, int32_t nbWorkers)
{
    // The dungeon heart supplies the first workers. Summoning below that count costs the base
    // price, each worker above it costs one more base price than the one before.
    int32_t nbHeartWorkers = ConfigManager::getSingleton().getSpellConfigInt32("SummonWorkerNbHeart");
    return basePrice * std::max(1, nbWorkers - nbHeartWorkers + 1);
}

Spell* SpellSummonWorker::getSpellFromStream(GameMap* gameMap, std::istream &is)
{
    OD_LOG_ERR("SpellSummonWorker cannot be read from stream");
    return nullptr;
}

Spell* SpellSummonWorker::getSpellFromPacket(GameMap* gameMap, ODPacket &is)
{
    OD_LOG_ERR("SpellSummonWorker cannot be read from packet");
    return nullptr;
}
