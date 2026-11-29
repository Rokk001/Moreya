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

#include "creatureaction/CreatureActionPossessed.h"

#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "game/SkillManager.h"
#include "game/SkillType.h"
#include "gamemap/GameMap.h"
#include "gamemap/LevelScript.h"
#include "ODApplication.h"
#include "utils/ConfigManager.h"
#include "sound/SoundEvents.h"

#include <functional>

std::function<bool()> CreatureActionPossessed::action()
{
    return std::bind(&CreatureActionPossessed::handlePossessed,
        std::ref(mCreature));
}

//! \brief Seconds of possession that the mana must still pay before the keeper hears the warning
static const double POSSESS_WARNING_SECONDS = 5.0;

//! \brief Keeps a possession going; a possessed worker handles its gold each turn; after the free seconds the mana
//! drain follows the possess research, and a warning sounds once when the mana pays only a few more seconds.
bool CreatureActionPossessed::handlePossessed(Creature& creature)
{
    if(!creature.isPossessed())
    {
        // Nobody controls the creature anymore, it goes back to its normal actions
        creature.popAction();
        return true;
    }

    // The possession ends when the creature cannot be controlled anymore
    if(!creature.isAlive() || creature.isKo() || !creature.getIsOnMap() || creature.isInPrison() ||
       (creature.getPossessor()->getSeat() != creature.getSeat()))
    {
        creature.endPossession();
        return false;
    }

    // A possessed worker stores the gold it carries and picks up the gold it walks over
    creature.possessedHandleGold();

    // The cast price covers the first seconds. After that the player pays each turn the share of
    // the drain per second of the creature type. The possession ends when the mana cannot pay
    // one second of it
    // A level that starts with a scripted possession does not charge for it
    if(creature.getGameMap()->getLevelScript().isFreePossession())
        return false;

    uint32_t turns = creature.nextPossessionTurn();
    double freeSeconds = ConfigManager::getSingleton().getSpellConfigDouble("PossessFreeSeconds");
    if(static_cast<double>(turns) <= (freeSeconds * ODApplication::turnsPerSecond))
        return false;

    double drainPerSecond = SkillManager::getResearchValue(creature.getSeat(), SkillType::spellPossess,
        creature.getDefinition()->getPossessManaCost(), ResearchEffect::ManaPerSecond);
    double drainPerTurn = drainPerSecond / ODApplication::turnsPerSecond;
    if((creature.getSeat()->getMana() < drainPerSecond) || !creature.getSeat()->takeMana(drainPerTurn))
    {
        creature.endPossession();
        return false;
    }

    // The keeper is warned once when the mana left pays only a few more seconds of the possession
    const double warningMana = drainPerSecond * POSSESS_WARNING_SECONDS;
    const double manaLeft = creature.getSeat()->getMana();
    if((manaLeft < warningMana) && ((manaLeft + drainPerTurn) >= warningMana))
        creature.getGameMap()->fireRelativeSound(std::vector<Seat*>(1, creature.getSeat()), SoundInterface::PossessManaWarning);

    return false;
}
