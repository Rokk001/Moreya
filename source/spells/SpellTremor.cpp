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

#include "spells/SpellTremor.h"
#include "utils/Random.h"

#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/GameEntityType.h"
#include "entities/Tile.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "game/SkillManager.h"
#include "game/SkillType.h"
#include "gamemap/GameMap.h"
#include "modes/InputCommand.h"
#include "modes/InputManager.h"
#include "network/ODClient.h"
#include "spells/SpellType.h"
#include "spells/SpellManager.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/Translation.h"

#include <cmath>

const std::string SpellTremorName = "tremor";
const std::string SpellTremorNameKey = "spell.tremor.name";
const std::string SpellTremorCooldownKey = "TremorCooldown";
const SpellType SpellTremor::mSpellType = SpellType::tremor;

namespace
{
class SpellTremorFactory : public SpellFactory
{
    SpellType getSpellType() const override
    { return SpellTremor::mSpellType; }

    const std::string& getName() const override
    { return SpellTremorName; }

    const std::string& getCooldownKey() const override
    { return SpellTremorCooldownKey; }

    //! \brief The name shown to the player, in the chosen language.
    std::string getNameReadable() const override
    { return Translation::tr(SpellTremorNameKey); }

    virtual void checkSpellCast(GameMap* gameMap, const InputManager& inputManager, InputCommand& inputCommand) const override
    { SpellTremor::checkSpellCast(gameMap, inputManager, inputCommand); }

    virtual bool castSpell(GameMap* gameMap, Player* player, ODPacket& packet) const override
    { return SpellTremor::castSpell(gameMap, player, packet); }

    Spell* getSpellFromStream(GameMap* gameMap, std::istream &is) const override
    { return SpellTremor::getSpellFromStream(gameMap, is); }

    Spell* getSpellFromPacket(GameMap* gameMap, ODPacket &is) const override
    { return SpellTremor::getSpellFromPacket(gameMap, is); }
};

// Register the factory
static SpellRegister reg(new SpellTremorFactory);
}

namespace
{
//! \brief Tells whether the given tile is inside the circle of the given radius around (x, y)
bool isTileInRadius(const Tile* tile, int x, int y, double radius)
{
    int dx = tile->getX() - x;
    int dy = tile->getY() - y;
    return static_cast<double>(dx * dx + dy * dy) <= (radius * radius);
}

std::vector<Tile*> getTilesInRadius(GameMap* gameMap, int x, int y, double radius)
{
    std::vector<Tile*> tiles;
    const int reach = static_cast<int>(std::floor(radius));
    for(int xx = x - reach; xx <= x + reach; ++xx)
    {
        for(int yy = y - reach; yy <= y + reach; ++yy)
        {
            Tile* tile = gameMap->getTile(xx, yy);
            if(tile == nullptr)
                continue;

            if(!isTileInRadius(tile, x, y, radius))
                continue;

            tiles.push_back(tile);
        }
    }
    return tiles;
}
}

void SpellTremor::checkSpellCast(GameMap* gameMap, const InputManager& inputManager, InputCommand& inputCommand)
{
    Player* player = gameMap->getLocalPlayer();
    int32_t price = ConfigManager::getSingleton().getSpellConfigInt32("TremorPrice");
    double radius = ConfigManager::getSingleton().getSpellConfigDouble("TremorRadiusTiles");
    int32_t playerMana = static_cast<int32_t>(player->getSeat()->getMana());

    Tile* tileSelected = gameMap->getTile(inputManager.mXPos, inputManager.mYPos);
    if(tileSelected == nullptr)
        return;

    std::vector<Tile*> tiles = getTilesInRadius(gameMap, inputManager.mXPos, inputManager.mYPos, radius);
    inputCommand.selectTiles(tiles);

    std::string txt = formatCastSpell(SpellType::tremor, price);
    if(playerMana < price)
        inputCommand.displayText(Ogre::ColourValue::Red, txt);
    else
        inputCommand.displayText(Ogre::ColourValue::White, txt);

    if(inputManager.mCommandState != InputCommandState::validated)
        return;

    inputCommand.unselectAllTiles();

    ClientNotification *clientNotification = SpellManager::createSpellClientNotification(SpellType::tremor);
    clientNotification->mPacket << inputManager.mXPos << inputManager.mYPos;
    ODClient::getSingleton().queueClientNotification(clientNotification);
}

//! \brief Casts the spell; the damage follows the tremor research.
//! Collapsing enemy walls are heard with the sound Spells/TremorDebris.
bool SpellTremor::castSpell(GameMap* gameMap, Player* player, ODPacket& packet)
{
    int x;
    int y;
    OD_ASSERT_TRUE(packet >> x >> y);

    Tile* tileTarget = gameMap->getTile(x, y);
    if(tileTarget == nullptr)
    {
        OD_LOG_ERR("x=" + Helper::toString(x) + ", y=" + Helper::toString(y));
        return false;
    }

    int32_t price = ConfigManager::getSingleton().getSpellConfigInt32("TremorPrice");
    if(!player->getSeat()->takeMana(price))
        return false;

    fireSpellEffect(*tileTarget, "Tremor", "TremorCast", gameMap, player->getSeat());

    double radius = ConfigManager::getSingleton().getSpellConfigDouble("TremorRadiusTiles");
    double damage = SkillManager::getResearchValue(player->getSeat(), SkillType::spellTremor,
        ConfigManager::getSingleton().getSpellConfigDouble("TremorDamage"), ResearchEffect::Damage);
    const double damageMin = SkillManager::getResearchValue(player->getSeat(), SkillType::spellTremor,
        ConfigManager::getSingleton().getSpellConfigDouble("TremorDamageMin"), ResearchEffect::Damage);
    double nbTurns = ConfigManager::getSingleton().getSpellConfigDouble("TremorNbTurns");

    // Enemy creatures in the area are hurt and knocked down. We copy the list because
    // a creature killed by the damage is removed from the game map.
    std::vector<Creature*> creatures = gameMap->getCreatures();
    for(Creature* creature : creatures)
    {
        if(!creature->isAlive())
            continue;

        if(creature->getSeat()->isAlliedSeat(player->getSeat()))
            continue;

        Tile* pos = creature->getPositionTile();
        if((pos == nullptr) || !isTileInRadius(pos, x, y, radius))
            continue;

        creature->takeDamage(nullptr, Random::Double(damageMin, damage),
            0.0, 0.0, 0.0, pos, false);
        creature->stun(nbTurns);
    }

    // Claimed enemy ground and walls turn back to dirt. Rooms, traps, doors and bridges are not affected.
    std::vector<Tile*> tiles = getTilesInRadius(gameMap, x, y, radius);
    bool debrisPlayed = false;
    for(Tile* tile : tiles)
    {
        if(!tile->isClaimed())
            continue;

        if(tile->getSeat()->isAlliedSeat(player->getSeat()))
            continue;

        if((tile->getCoveringBuilding() != nullptr) || tile->getHasBridge())
            continue;

        // The debris of the walls that collapse is heard once
        if(!debrisPlayed && tile->isFullTile())
        {
            fireSpellSound(*tile, "TremorDebris");
            debrisPlayed = true;
        }

        // We notify the previous owner that the tile is lost, like when it is claimed by an enemy
        tile->getSeat()->notifyTileClaimedByEnemy(tile);
        tile->unclaimTile();
    }

    return true;
}

Spell* SpellTremor::getSpellFromStream(GameMap* gameMap, std::istream &is)
{
    OD_LOG_ERR("SpellTremor cannot be read from stream");
    return nullptr;
}

Spell* SpellTremor::getSpellFromPacket(GameMap* gameMap, ODPacket &is)
{
    OD_LOG_ERR("SpellTremor cannot be read from packet");
    return nullptr;
}
