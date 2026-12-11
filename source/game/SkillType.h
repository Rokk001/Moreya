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

#ifndef SKILLTYPE_H
#define SKILLTYPE_H

#include <cstdint>
#include <vector>
#include <string>

class ODPacket;

enum class SkillType
{
    nullSkillType,

    // Rooms
    roomArena,
    roomBridgeStone,
    roomBridgeWooden,
    roomCasino,
    roomCrypt,
    roomDormitory,
    roomHatchery,
    roomLibrary,
    roomPrison,
    roomTrainingHall,
    roomTreasury,
    roomTorture,
    roomWorkshop,

    // Traps
    trapBoulder,
    trapCannon,
    trapDoorWooden,
    trapSpike,

    // Spells
    spellCallToWar,
    spellCreatureDefense,
    spellCreatureExplosion,
    spellCreatureHaste,
    spellCreatureHeal,
    spellCreatureSlow,
    spellCreatureStrength,
    spellCreatureWeak,
    spellSummonWorker,
    spellEyeEvil,
    spellCreateGold,

    // Stronger doors. Added after the other entries to keep saved skill ids valid
    trapDoorIronbound,
    trapDoorSteel,
    trapDoorBarricade,

    // Added later, kept after the older entries so existing values do not change
    trapAlarm,

    // Added later, appended so that existing saves stay valid
    roomGuardRoom,

    // Added later, appended so that existing saves stay valid
    roomTemple,

    // Added later, kept after the older entries so existing values do not change
    trapFear,
    trapGas,
    trapLightning,
    trapFireburst,
    spellLightning,
    spellTremor,
    trapWatchBanner,
    trapDoorSecret,
    trapDoorRuned,
    spellDefector,
    spellHexenHen,
    spellInferno,
    spellPossess,
    trapTrigger,
    trapFreeze,
    spellSummonChampion,

    // Keeper skills: they change the keeper (creature limit, dungeon heart, mana) and have no room, trap or spell
    keeperDominion,
    keeperHeartFortitude,
    keeperHeartMending,
    keeperManaFlow,

    // Added later, appended so that existing saves stay valid
    roomToilet,
    roomMerchant,
    roomHerbGarden,
    roomAlchemyLab,
    trapFineTools,
    trapMasterTools,
    spellSunthornCultivation,

    // Added later, appended so that existing saves stay valid
    roomTavern,
    tavernBeer,
    roomInfirmary,
    roomGhostRoom,
    roomSpa,

    // Added later, appended so that existing saves stay valid: the six keeper spells of the spells review
    spellCurse,
    spellBlessing,
    spellInvisibility,
    spellPlague,
    spellBreakWall,
    spellRevealEnemy,

    // Added later, appended so that existing saves stay valid: the places of every own portal (portal rule); level 1
    // comes with the first claimed portal, levels 2 and 3 are researched
    roomPortal,

    // This should be the last
    countSkill
};

ODPacket& operator<<(ODPacket& os, const SkillType& type);
ODPacket& operator>>(ODPacket& is, SkillType& type);
std::ostream& operator<<(std::ostream& os, const SkillType& type);
std::istream& operator>>(std::istream& is, SkillType& type);

namespace Skills
{
    //! \brief The skill name as used in level files.
    std::string toString(SkillType type);

    //! \brief The skill type from its string representation.
    SkillType fromString(const std::string& type);

    //! \brief The skill name as seen in game events.
    std::string skillTypeToPlayerVisibleString(SkillType type);

    //! \brief The skill name as a text reference (key research.<type id in lowercase>.name, the player-visible string as
    //! fallback) for the texts that the server sends to the clients.
    std::string skillTypeToReference(SkillType type);

    //! \brief True for the skills that cannot be researched. A seat only gets them as a reward
    //! (the Summon champion spell comes with the completed campaign Heartstone).
    bool isRewardSkill(SkillType type);
}

#endif // SKILLTYPE_H
