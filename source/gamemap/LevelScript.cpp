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

#include "gamemap/LevelScript.h"

#include <algorithm>
#include <cstdlib>
#include <istream>
#include <limits>
#include <ostream>
#include <sstream>

namespace
{

//! \brief Reads a decimal number. Returns false if the text is empty or has other characters.
bool parseInt(const std::string& str, int64_t& value)
{
    if(str.empty())
        return false;

    char* end = nullptr;
    long long parsed = std::strtoll(str.c_str(), &end, 10);
    if(*end != '\0')
        return false;

    value = static_cast<int64_t>(parsed);
    return true;
}

//! \brief Reads a decimal number that fits 32 bits (as parseInt).
bool parseInt32(const std::string& str, int32_t& value)
{
    int64_t tmp = 0;
    if(!parseInt(str, tmp))
        return false;

    value = static_cast<int32_t>(tmp);
    return true;
}

//! \brief Parses a nonnegative tile or seat index without truncating values outside int32.
bool parseNonnegativeInt32(const std::string& str, int32_t& value)
{
    int64_t parsed;
    if(!parseInt(str, parsed) || parsed < 0 || parsed > std::numeric_limits<int32_t>::max())
        return false;
    value = static_cast<int32_t>(parsed);
    return true;
}

//! \brief Removes spaces, tabs and line ends from both ends of the text.
std::string trim(const std::string& str)
{
    std::string::size_type first = str.find_first_not_of(" \t\r\n");
    if(first == std::string::npos)
        return std::string();

    std::string::size_type last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, last - first + 1);
}

//! \brief Splits the line into the tokens that are separated by white space.
std::vector<std::string> split(const std::string& line)
{
    std::vector<std::string> tokens;
    std::istringstream ss(line);
    std::string token;
    while(ss >> token)
        tokens.push_back(token);

    return tokens;
}

//! \brief Returns what follows the first count tokens of the line, trimmed.
std::string restOfLine(const std::string& line, uint32_t count)
{
    std::string::size_type pos = 0;
    for(uint32_t i = 0; i < count; ++i)
    {
        pos = line.find_first_not_of(" \t", pos);
        if(pos == std::string::npos)
            return std::string();

        pos = line.find_first_of(" \t", pos);
        if(pos == std::string::npos)
            return std::string();
    }
    return trim(line.substr(pos));
}

//! \brief Reads a comparison operator into the condition. Returns false if the token is none.
bool parseOperator(const std::string& token, LevelScriptCondition& cond)
{
    if(!levelScriptParseCompare(token, cond.mCompare))
        return false;

    cond.mAtLeast = (cond.mCompare == LevelScriptCompare::atLeast);
    return true;
}

//! Reads "x,y;x,y;..." (or "-" for none) into a list of tile coordinates
bool parseWaypoints(const std::string& text, std::vector<std::pair<int32_t, int32_t> >& waypoints)
{
    waypoints.clear();
    if(text == "-")
        return true;

    std::string::size_type start = 0;
    while(start < text.size())
    {
        std::string::size_type end = text.find(';', start);
        if(end == std::string::npos)
            end = text.size();

        std::string item = text.substr(start, end - start);
        std::string::size_type comma = item.find(',');
        std::pair<int32_t, int32_t> point;
        if((comma == std::string::npos) || !parseInt32(item.substr(0, comma), point.first) ||
           !parseInt32(item.substr(comma + 1), point.second))
        {
            return false;
        }

        waypoints.push_back(point);
        start = end + 1;
    }
    return true;
}

//! \brief Writes the waypoints in the form that parseWaypoints reads.
void writeWaypoints(std::ostream& os, const std::vector<std::pair<int32_t, int32_t> >& waypoints)
{
    if(waypoints.empty())
    {
        os << "-";
        return;
    }

    for(std::size_t i = 0; i < waypoints.size(); ++i)
    {
        if(i > 0)
            os << ";";

        os << waypoints[i].first << "," << waypoints[i].second;
    }
}

//! \brief True if the text names a standing order (guard: stay at a post, added for the guards of a campaign level).
bool parseOrderJob(const std::string& job)
{
    return (job == "killplayer") || (job == "goto") || (job == "killcreatures") || (job == "wait") || (job == "stealgold") ||
        (job == "guard");
}

//! \brief Parses the saved spelling of one explicit objective state.
bool parseObjectiveState(const std::string& text, LevelScriptObjectiveState& state);

//! \brief Parses the conditions of the tutorial and of the campaign hints (defined after parseCondition).
bool parseTutorialCondition(const std::vector<std::string>& t, LevelScriptCondition& cond);

//! \brief Parses the conditions of the wing 2 goals and hints: brewed, researched, herb seen and roomseen (defined
//! after parseTutorialCondition), then those of wing 3 (parseWing3Condition). Returns false for any other type or a
//! malformed line.
bool parseCampaignCondition(const std::vector<std::string>& t, LevelScriptCondition& cond);

//! \brief Parses the conditions of the wing 3 goals and hints: skeletons, ectoplasm, turned and guards cleared (defined
//! after parseCampaignCondition). Returns false for any other type or a malformed line.
bool parseWing3Condition(const std::vector<std::string>& t, LevelScriptCondition& cond);

//! \brief Reads the destination of a worker-carried stone: the word home or two nonnegative tile coordinates.
//! \param t The tokens of the line.
//! \param first The index of the first destination token.
//! \param action Receives mX2 and mY2 (both LEVEL_SCRIPT_STONE_HOME for home).
//! \return The number of tokens read (1 or 2), 0 if the destination is malformed.
uint32_t parseStoneDestination(const std::vector<std::string>& t, uint32_t first, LevelScriptAction& action)
{
    if((first < t.size()) && (t[first] == "home"))
    {
        action.mX2 = LEVEL_SCRIPT_STONE_HOME;
        action.mY2 = LEVEL_SCRIPT_STONE_HOME;
        return 1;
    }
    if((first + 1 < t.size()) && parseNonnegativeInt32(t[first], action.mX2) &&
       parseNonnegativeInt32(t[first + 1], action.mY2))
        return 2;
    return 0;
}

//! \brief Writes the destination of a worker-carried stone as parseStoneDestination reads it.
void writeStoneDestination(std::ostream& os, const LevelScriptAction& a)
{
    if((a.mX2 == LEVEL_SCRIPT_STONE_HOME) && (a.mY2 == LEVEL_SCRIPT_STONE_HOME))
        os << "\thome";
    else
        os << "\t" << a.mX2 << "\t" << a.mY2;
}

//! \brief True if the comma list holds the word.
bool commaListHolds(const std::string& list, const std::string& word)
{
    std::string::size_type start = 0;
    while(start <= list.size())
    {
        std::string::size_type end = list.find(',', start);
        if(end == std::string::npos)
            end = list.size();
        if(list.compare(start, end - start, word) == 0 && (end - start) == word.size())
            return true;
        start = end + 1;
    }
    return false;
}

//! \brief True if the text starts with the prefix.
bool startsWith(const std::string& text, const std::string& prefix)
{
    return text.compare(0, prefix.size(), prefix) == 0;
}

//! \brief Parses the actions of the tutorial window (defined after parseAction).
bool parseTutorialAction(const std::string& line, const std::vector<std::string>& t, LevelScriptAction& action);

//! \brief Parses gameplay conditions and read-only goal presentation predicates, the raid condition and (through
//! parseTutorialCondition) the conditions of the tutorial and the campaign hints.
bool parseCondition(const std::vector<std::string>& t, LevelScriptCondition& cond)
{
    // t[0] is "Cond"
    if(t.size() < 2)
        return false;

    const std::string& type = t[1];
    if(type == "time")
    {
        cond.mType = LevelScriptConditionType::time;
        return (t.size() == 3) && parseInt(t[2], cond.mNumber);
    }
    if(type == "region")
    {
        cond.mType = LevelScriptConditionType::region;
        cond.mNumber = 1;
        int32_t corner = 0;
        if((t.size() == 4) || ((t.size() >= 6) && !parseInt32(t[3], corner)))
        {
            cond.mName = t[3];
            if(t.size() >= 6)
            {
                if(!parseOperator(t[4], cond) || !parseInt(t[5], cond.mNumber))
                    return false;
            }
            if(t.size() == 7)
                cond.mName2 = t[6];
            else if(t.size() > 7)
                return false;

            return parseInt32(t[2], cond.mSeatId);
        }
        return (t.size() == 7) &&
            parseInt32(t[2], cond.mSeatId) &&
            parseInt32(t[3], cond.mX1) &&
            parseInt32(t[4], cond.mY1) &&
            parseInt32(t[5], cond.mX2) &&
            parseInt32(t[6], cond.mY2);
    }
    if(type == "creatures")
    {
        cond.mType = LevelScriptConditionType::creatures;
        if((t.size() != 5) && (t.size() != 6))
            return false;
        if(!parseOperator(t[3], cond))
            return false;
        if(t.size() == 6)
            cond.mName2 = t[5];

        return parseInt32(t[2], cond.mSeatId) && parseInt(t[4], cond.mNumber);
    }
    if((type == "gold") || (type == "mana") || (type == "kills") || (type == "mined") ||
       (type == "happy") || (type == "angry") || (type == "lost") || (type == "pickedup") ||
       (type == "dropped") || (type == "slapped"))
    {
        if(type == "gold")
            cond.mType = LevelScriptConditionType::gold;
        else if(type == "mana")
            cond.mType = LevelScriptConditionType::mana;
        else if(type == "kills")
            cond.mType = LevelScriptConditionType::kills;
        else if(type == "mined")
            cond.mType = LevelScriptConditionType::goldMined;
        else if(type == "happy")
            cond.mType = LevelScriptConditionType::happyCreatures;
        else if(type == "angry")
            cond.mType = LevelScriptConditionType::angryCreatures;
        else if(type == "lost")
            cond.mType = LevelScriptConditionType::creaturesLost;
        else if(type == "pickedup")
            cond.mType = LevelScriptConditionType::creaturesPickedUp;
        else if(type == "dropped")
            cond.mType = LevelScriptConditionType::creaturesDropped;
        else
            cond.mType = LevelScriptConditionType::creaturesSlapped;

        if(t.size() != 5)
            return false;
        if(!parseOperator(t[3], cond))
            return false;

        return parseInt32(t[2], cond.mSeatId) && parseInt(t[4], cond.mNumber);
    }
    if(type == "atlevel")
    {
        cond.mType = LevelScriptConditionType::creaturesAtLevel;
        if((t.size() != 6) && (t.size() != 7))
            return false;
        if(!parseOperator(t[4], cond))
            return false;
        if(t.size() == 7)
            cond.mName2 = t[6];

        return parseInt32(t[2], cond.mSeatId) && parseInt32(t[3], cond.mX1) && (cond.mX1 >= 1) &&
            parseInt(t[5], cond.mNumber);
    }
    if(type == "claimed")
    {
        cond.mType = LevelScriptConditionType::claimed;
        if(t.size() != 5)
            return false;

        cond.mName = t[3];
        if(t[4] == "all")
        {
            cond.mNumber = -1;
            return parseInt32(t[2], cond.mSeatId);
        }
        return parseInt32(t[2], cond.mSeatId) && parseInt(t[4], cond.mNumber) && (cond.mNumber > 0);
    }
    if(type == "room")
    {
        cond.mType = LevelScriptConditionType::room;
        if((t.size() != 5) && (t.size() != 6))
            return false;

        cond.mName = t[3];
        if(t.size() == 6)
            return parseInt32(t[2], cond.mSeatId) && parseOperator(t[4], cond) && parseInt(t[5], cond.mNumber);

        return parseInt32(t[2], cond.mSeatId) && parseInt(t[4], cond.mNumber);
    }
    if(type == "groundconnected" || type == "roomclaimed" || type == "groundclaimed")
    {
        if(t.size() != 7 || !parseInt32(t[2], cond.mSeatId) || cond.mSeatId < 0 ||
           !parseInt32(t[3], cond.mX1) || cond.mX1 < 0 || !parseInt32(t[4], cond.mY1) || cond.mY1 < 0 ||
           !parseInt32(t[5], cond.mX2) || cond.mX2 < 0 || !parseInt32(t[6], cond.mY2) || cond.mY2 < 0)
            return false;
        cond.mType = LevelScriptConditionType::groundConnected;
        if(type == "roomclaimed")
            cond.mType = LevelScriptConditionType::roomFootprintClaimed;
        else if(type == "groundclaimed")
            cond.mType = LevelScriptConditionType::groundFootprintClaimed;
        return true;
    }
    if(type == "minedregion")
    {
        if(t.size() != 6 || !parseInt32(t[2], cond.mSeatId) || cond.mSeatId < 0 ||
           !parseOperator(t[4], cond) || !parseInt(t[5], cond.mNumber) || cond.mNumber < 0)
            return false;
        cond.mType = LevelScriptConditionType::minedInRegion;
        cond.mName = t[3];
        return true;
    }
    if(type == "killedin")
    {
        if(t.size() != 4)
            return false;
        cond.mType = LevelScriptConditionType::killedInRegion;
        cond.mName = t[2];
        cond.mName2 = t[3];
        return true;
    }
    if(type == "trapgone")
    {
        if(t.size() != 3)
            return false;
        cond.mType = LevelScriptConditionType::trapGone;
        cond.mName = t[2];
        return true;
    }
    if(type == "spawncleared")
    {
        if((t.size() != 4 && t.size() != 6) || !parseInt(t[3], cond.mNumber) || cond.mNumber < 0)
            return false;
        cond.mType = LevelScriptConditionType::spawnCleared;
        cond.mName = t[2];
        if(t.size() == 6)
            return t[4] == "atheart" && parseInt32(t[5], cond.mSeatId) && cond.mSeatId >= 0;
        return true;
    }
    if(type == "trigger")
    {
        if(t.size() != 3 && t.size() != 4)
            return false;
        cond.mType = LevelScriptConditionType::triggerFired;
        cond.mName = t[2];
        cond.mNumber = 1;
        return t.size() == 3 || (parseInt(t[3], cond.mNumber) && (cond.mNumber == 0 || cond.mNumber == 1));
    }
    if(type == "objective")
    {
        LevelScriptObjectiveState state = LevelScriptObjectiveState::open;
        if(t.size() != 5 || !parseInt32(t[2], cond.mSeatId) || cond.mSeatId < 0 ||
           !parseObjectiveState(t[4], state))
            return false;
        cond.mType = LevelScriptConditionType::objectiveState;
        cond.mName = t[3];
        cond.mNumber = static_cast<int64_t>(state);
        return true;
    }
    if(type == "creaturesatheart")
    {
        cond.mType = LevelScriptConditionType::creaturesAtHeart;
        return t.size() == 5 && parseInt32(t[2], cond.mSeatId) && cond.mSeatId >= 0 &&
            parseOperator(t[3], cond) && parseInt(t[4], cond.mNumber) && cond.mNumber >= 0;
    }
    if(type == "goal" || type == "goalmet")
    {
        cond.mType = LevelScriptConditionType::goal;
        if(type == "goalmet")
            cond.mType = LevelScriptConditionType::goalMet;
        if(t.size() != 4 && !(type == "goalmet" && t.size() == 5))
            return false;

        cond.mName = t[3];
        if(t.size() == 5)
            cond.mName2 = t[4];
        return parseInt32(t[2], cond.mSeatId);
    }
    if(type == "flag")
    {
        cond.mType = LevelScriptConditionType::flag;
        if((t.size() != 4) && (t.size() != 5))
            return false;

        cond.mName = t[2];
        cond.mCompare = LevelScriptCompare::equal;
        cond.mAtLeast = false;
        if(t.size() == 5)
        {
            if(!parseOperator(t[3], cond))
                return false;
        }
        const std::string& value = t[t.size() - 1];
        if(!value.empty() && (value[0] == '@'))
        {
            cond.mName2 = value.substr(1);
            return (t.size() == 5) && !cond.mName2.empty();
        }
        return parseInt(value, cond.mNumber);
    }
    if(type == "boulder")
    {
        cond.mType = LevelScriptConditionType::boulderInRegion;
        if(t.size() != 5)
            return false;

        cond.mName = t[2];
        return parseOperator(t[3], cond) && parseInt(t[4], cond.mNumber);
    }
    if(type == "shotkilled")
    {
        if(t.size() != 4 || !parseInt32(t[2], cond.mSeatId) || cond.mSeatId < 1)
            return false;
        cond.mType = LevelScriptConditionType::shotKilled;
        cond.mName = t[3];
        return true;
    }
    if(type == "attackedregion")
    {
        int32_t targetSeat;
        if(t.size() != 5 || !parseInt32(t[2], cond.mSeatId) || cond.mSeatId < 1 ||
           !parseInt32(t[3], targetSeat) || targetSeat < 1 || targetSeat == cond.mSeatId)
            return false;
        cond.mNumber = targetSeat;
        cond.mType = LevelScriptConditionType::attackedRegion;
        cond.mName = t[4];
        return true;
    }
    if(type == "crossed")
    {
        if((t.size() != 5 && t.size() != 7) || !parseInt32(t[2], cond.mSeatId) || cond.mSeatId < 1 ||
           (t[4] != "north" && t[4] != "south" && t[4] != "east" && t[4] != "west"))
            return false;
        cond.mType = LevelScriptConditionType::crossedRegion;
        cond.mName = t[3];
        cond.mName2 = t[4];
        if(t.size() == 7)
        {
            if(t[5] != "after")
                return false;
            cond.mAfterTrigger = t[6];
            if(cond.mAfterTrigger == "-")
                return false;
        }
        return true;
    }
    if(type == "deliveredstone")
    {
        if(t.size() != 3)
            return false;
        cond.mType = LevelScriptConditionType::deliveredStone;
        cond.mName = t[2];
        return !cond.mName.empty();
    }
    if(type == "carryingstone")
    {
        if(t.size() != 3)
            return false;
        cond.mType = LevelScriptConditionType::carryingStone;
        cond.mName = t[2];
        return !cond.mName.empty();
    }
    if(type == "possessed")
    {
        cond.mType = LevelScriptConditionType::possessedInRegion;
        if((t.size() != 4) && (t.size() != 5))
            return false;

        cond.mName = t[3];
        if(t.size() == 5)
            cond.mName2 = t[4];

        return parseInt32(t[2], cond.mSeatId);
    }
    if(type == "slabs")
    {
        cond.mType = LevelScriptConditionType::tileKinds;
        if(t.size() != 7)
            return false;

        cond.mName = t[3];
        cond.mName2 = t[4];
        return parseInt32(t[2], cond.mSeatId) && parseOperator(t[5], cond) && parseInt(t[6], cond.mNumber);
    }
    if(type == "tagged")
    {
        cond.mType = LevelScriptConditionType::tilesTagged;
        if((t.size() != 5) && (t.size() != 6))
            return false;

        cond.mName = t[3];
        if(t.size() == 5)
        {
            cond.mNumber = -1;
            return (t[4] == "all") && parseInt32(t[2], cond.mSeatId);
        }
        return parseInt32(t[2], cond.mSeatId) && parseOperator(t[4], cond) && parseInt(t[5], cond.mNumber);
    }
    if(type == "event")
    {
        cond.mType = LevelScriptConditionType::creatureEvent;
        cond.mNumber = 1;
        if((t.size() != 4) && (t.size() != 6))
            return false;

        cond.mName = t[2];
        cond.mName2 = t[3];
        if(t.size() == 6)
            return parseOperator(t[4], cond) && parseInt(t[5], cond.mNumber);

        return true;
    }
    if(type == "slaps")
    {
        cond.mType = LevelScriptConditionType::playerSlaps;
        return (t.size() == 5) && parseInt32(t[2], cond.mSeatId) && parseOperator(t[3], cond) && parseInt(t[4], cond.mNumber);
    }
    if(type == "furniture")
    {
        cond.mType = LevelScriptConditionType::roomFurniture;
        if(t.size() != 6)
            return false;

        cond.mName = t[3];
        return parseInt32(t[2], cond.mSeatId) && parseOperator(t[4], cond) && parseInt(t[5], cond.mNumber);
    }
    if(type == "breached")
    {
        cond.mType = LevelScriptConditionType::dungeonBreached;
        return (t.size() == 3) && parseInt32(t[2], cond.mSeatId);
    }
    if(type == "portal")
    {
        cond.mType = LevelScriptConditionType::portalActive;
        if((t.size() != 4) || ((t[3] != "on") && (t[3] != "off")))
            return false;

        cond.mNumber = (t[3] == "on") ? 1 : 0;
        return parseInt32(t[2], cond.mSeatId);
    }
    if(type == "alive")
    {
        cond.mType = LevelScriptConditionType::creatureAlive;
        if((t.size() != 3) && (t.size() != 4))
            return false;

        cond.mName = t[2];
        cond.mNumber = 1;
        if(t.size() == 4)
        {
            if((t[3] != "0") && (t[3] != "1"))
                return false;

            cond.mNumber = (t[3] == "1") ? 1 : 0;
        }
        return true;
    }
    if(type == "reached")
    {
        cond.mType = LevelScriptConditionType::creatureReached;
        if(t.size() != 5)
            return false;

        cond.mName = t[2];
        if(t[3] == "region")
        {
            cond.mName2 = t[4];
            return !cond.mName2.empty();
        }
        return (t[3] == "heart") && parseInt32(t[4], cond.mSeatId);
    }
    if(type == "stone")
    {
        cond.mType = LevelScriptConditionType::stoneInRegion;
        if(t.size() != 5)
            return false;

        cond.mName = t[2];
        return parseOperator(t[3], cond) && parseInt(t[4], cond.mNumber);
    }
    if(type == "defeated")
    {
        cond.mType = LevelScriptConditionType::seatDefeated;
        return (t.size() == 3) && parseInt32(t[2], cond.mSeatId);
    }
    if(type == "held")
    {
        if(t.size() != 4 || !parseInt32(t[2], cond.mSeatId) || cond.mSeatId < 1)
            return false;
        cond.mType = LevelScriptConditionType::heldCreature;
        cond.mName = t[3];
        return !cond.mName.empty();
    }
    if((type == "owns") || (type == "spell"))
    {
        cond.mType = (type == "owns") ? LevelScriptConditionType::ownsCreature : LevelScriptConditionType::spellKnown;
        if(t.size() != 4)
            return false;

        cond.mName = t[3];
        return parseInt32(t[2], cond.mSeatId);
    }
    if(type == "health")
    {
        cond.mType = LevelScriptConditionType::creatureHealth;
        if(t.size() != 5)
            return false;

        cond.mName = t[2];
        return parseOperator(t[3], cond) && parseInt(t[4], cond.mNumber);
    }
    if((type == "built") || (type == "roomtiles") || (type == "roomsize"))
    {
        if(type == "built")
            cond.mType = LevelScriptConditionType::trapsBuilt;
        else if(type == "roomtiles")
            cond.mType = LevelScriptConditionType::roomTiles;
        else
            cond.mType = LevelScriptConditionType::largestRoom;

        if(t.size() != 6)
            return false;

        cond.mName = t[3];
        return parseInt32(t[2], cond.mSeatId) && parseOperator(t[4], cond) && parseInt(t[5], cond.mNumber);
    }
    if(type == "raid")
    {
        cond.mType = LevelScriptConditionType::raidState;
        if((t.size() != 3) && (t.size() != 4))
            return false;

        cond.mName = t[2];
        if((cond.mName != "arrived") && (cond.mName != "defeated") && (cond.mName != "escaped") &&
           (cond.mName != "fleeing") && (cond.mName != "open"))
            return false;

        cond.mNumber = 0;
        if(t.size() == 4)
            return parseInt(t[3], cond.mNumber) && (cond.mNumber > 0);

        return true;
    }
    if(type == "timer")
    {
        cond.mType = LevelScriptConditionType::timer;
        if(t.size() != 5)
            return false;

        cond.mName = t[2];
        return parseOperator(t[3], cond) && parseInt(t[4], cond.mNumber);
    }
    return parseTutorialCondition(t, cond);
}

//! \brief Parses the conditions of the tutorial and of the campaign hints: camera, buildmenu, tutorialcontinue, ate,
//! lootbag, trapfired and chest (seen, cracked); the other types go to parseCampaignCondition. Returns false for an
//! unknown type or a malformed line.
bool parseTutorialCondition(const std::vector<std::string>& t, LevelScriptCondition& cond)
{
    const std::string& type = t[1];
    if(type == "camera")
    {
        cond.mType = LevelScriptConditionType::cameraUsed;
        if((t.size() != 4) || ((t[3] != "moved") && (t[3] != "zoomed") && (t[3] != "turned")))
            return false;
        cond.mName = t[3];
        return parseNonnegativeInt32(t[2], cond.mSeatId);
    }
    if(type == "buildmenu")
    {
        cond.mType = LevelScriptConditionType::menuOpened;
        cond.mName = "build";
        return (t.size() == 4) && (t[3] == "open") && parseNonnegativeInt32(t[2], cond.mSeatId);
    }
    if(type == "tutorialcontinue")
    {
        cond.mType = LevelScriptConditionType::tutorialContinued;
        if(t.size() != 4)
            return false;
        cond.mName = t[3];
        return parseNonnegativeInt32(t[2], cond.mSeatId) && LevelScript::isPlayerInputEvent("continue:" + cond.mName);
    }
    if(type == "ate")
    {
        cond.mType = LevelScriptConditionType::creaturesAte;
        if((t.size() != 5) && (t.size() != 6))
            return false;
        if(t.size() == 6)
            cond.mName2 = t[5];
        return parseNonnegativeInt32(t[2], cond.mSeatId) && parseOperator(t[3], cond) && parseInt(t[4], cond.mNumber);
    }
    if(type == "trapfired")
    {
        cond.mType = LevelScriptConditionType::trapFired;
        if((t.size() == 3) && (t[2] == "any"))
        {
            // Any trap that belongs to no keeper (the neutral seat 0) fired at least once
            cond.mName = "any";
            cond.mSeatId = 0;
            cond.mNumber = 1;
            return parseOperator(">=", cond);
        }
        return (t.size() == 5) && parseNonnegativeInt32(t[2], cond.mSeatId) && parseOperator(t[3], cond) &&
            parseInt(t[4], cond.mNumber);
    }
    if(type == "lootbag")
    {
        if((t.size() != 5) || ((t[2] != "found") && (t[2] != "seen")))
            return false;
        cond.mType = (t[2] == "found") ? LevelScriptConditionType::bagFound : LevelScriptConditionType::bagSeen;
        cond.mName = t[4];
        return parseNonnegativeInt32(t[3], cond.mSeatId);
    }
    if(type == "chest")
    {
        // "all" asks for every chest of the level file and only makes sense for cracked
        if((t.size() != 5) || ((t[2] != "cracked") && (t[2] != "seen")) || ((t[2] == "seen") && (t[4] == "all")))
            return false;
        cond.mType = (t[2] == "cracked") ? LevelScriptConditionType::chestCracked : LevelScriptConditionType::chestSeen;
        cond.mName = t[4];
        return parseNonnegativeInt32(t[3], cond.mSeatId);
    }
    return parseCampaignCondition(t, cond);
}

//! \brief Parses brewed, researched, herb seen and roomseen, the conditions of the wing 2 goals and hints; any other
//! type goes on to the conditions of wing 3 (parseWing3Condition).
bool parseCampaignCondition(const std::vector<std::string>& t, LevelScriptCondition& cond)
{
    const std::string& type = t[1];
    if(type == "brewed")
    {
        cond.mType = LevelScriptConditionType::potionsBrewed;
        if((t.size() != 5) && (t.size() != 6))
            return false;
        if(t.size() == 6)
            cond.mName2 = t[5];
        return parseNonnegativeInt32(t[2], cond.mSeatId) && parseOperator(t[3], cond) && parseInt(t[4], cond.mNumber);
    }
    if(type == "researched")
    {
        cond.mType = LevelScriptConditionType::skillsResearched;
        if(t.size() != 6)
            return false;
        cond.mName = t[3];
        return parseNonnegativeInt32(t[2], cond.mSeatId) && parseOperator(t[4], cond) && parseInt(t[5], cond.mNumber);
    }
    if(type == "herb")
    {
        cond.mType = LevelScriptConditionType::herbSeen;
        if((t.size() != 5) || (t[2] != "seen"))
            return false;
        cond.mName = t[4];
        return parseNonnegativeInt32(t[3], cond.mSeatId);
    }
    if(type == "roomseen")
    {
        cond.mType = LevelScriptConditionType::roomSeen;
        if((t.size() != 6) && (t.size() != 7))
            return false;
        cond.mName = t[3];
        if(t.size() == 7)
            cond.mName2 = t[6];
        return parseNonnegativeInt32(t[2], cond.mSeatId) && parseOperator(t[4], cond) && parseInt(t[5], cond.mNumber);
    }
    return parseWing3Condition(t, cond);
}

//! \brief Parses skeletons, ectoplasm pressed|stolen|carriedoff, turned and guards cleared, the conditions of the wing 3
//! goals and hints. The counting conditions keep the event word in mName.
bool parseWing3Condition(const std::vector<std::string>& t, LevelScriptCondition& cond)
{
    const std::string& type = t[1];
    if(type == "skeletons")
    {
        cond.mType = LevelScriptConditionType::prisonSkeletons;
        if(t.size() != 5)
            return false;
        return parseNonnegativeInt32(t[2], cond.mSeatId) && parseOperator(t[3], cond) && parseInt(t[4], cond.mNumber);
    }
    if(type == "turned")
    {
        // The optional last word hero counts only the heroes among the turned creatures
        cond.mType = LevelScriptConditionType::prisonersTurned;
        if((t.size() != 5) && !((t.size() == 6) && (t[5] == "hero")))
            return false;
        if(t.size() == 6)
            cond.mName2 = t[5];
        return parseNonnegativeInt32(t[2], cond.mSeatId) && parseOperator(t[3], cond) && parseInt(t[4], cond.mNumber);
    }
    if(type == "ectoplasm")
    {
        if(t.size() != 6)
            return false;
        if(t[2] == "pressed")
            cond.mType = LevelScriptConditionType::ectoplasmPressed;
        else if(t[2] == "stolen")
            cond.mType = LevelScriptConditionType::ectoplasmStolen;
        else if(t[2] == "carriedoff")
            cond.mType = LevelScriptConditionType::ectoplasmCarriedOff;
        else
            return false;
        cond.mName = t[2];
        return parseNonnegativeInt32(t[3], cond.mSeatId) && parseOperator(t[4], cond) && parseInt(t[5], cond.mNumber);
    }
    if(type == "guards")
    {
        cond.mType = LevelScriptConditionType::guardsCleared;
        return (t.size() == 4) && (t[2] == "cleared") && parseInt32(t[3], cond.mSeatId) && (cond.mSeatId >= -1);
    }
    return false;
}

//! \brief Parses a stream spelling of an explicit objective state.
bool parseObjectiveState(const std::string& text, LevelScriptObjectiveState& state)
{
    if(text == "open")
        state = LevelScriptObjectiveState::open;
    else if(text == "reached")
        state = LevelScriptObjectiveState::reached;
    else if(text == "failed")
        state = LevelScriptObjectiveState::failed;
    else
        return false;
    return true;
}

//! \brief Parses actions including mission door locks and the campaign shard, retaining legacy objective text and
//! ID/state variants, the raid registry actions raidmember and raidleader, and the raid actions raidopen and
//! raidcountdown, the stone actions with a tile or home as destination, and (through parseTutorialAction) the actions
//! of the tutorial window.
bool parseAction(const std::string& line, const std::vector<std::string>& t, LevelScriptAction& action)
{
    // t[0] is "Action"
    if(t.size() < 2)
        return false;

    const std::string& type = t[1];
    if(type == "objectiveid" || type == "mainobjectiveid" || type == "optionalobjectiveid" ||
       type == "conditionalobjectiveid")
    {
        if(t.size() < 5 || !parseInt32(t[2], action.mSeatId))
            return false;
        action.mType = LevelScriptActionType::objective;
        if(type == "mainobjectiveid")
            action.mObjectiveGroup = LevelScriptObjectiveGroup::main;
        else if(type == "optionalobjectiveid")
            action.mObjectiveGroup = LevelScriptObjectiveGroup::optional;
        else if(type == "conditionalobjectiveid")
            action.mObjectiveGroup = LevelScriptObjectiveGroup::conditionalMain;
        action.mObjectiveId = t[3];
        action.mText = restOfLine(line, 4);
        return !action.mObjectiveId.empty() && !action.mText.empty();
    }
    if(type == "objectivestate")
    {
        LevelScriptObjectiveState state = LevelScriptObjectiveState::open;
        if(t.size() != 5 || !parseInt32(t[2], action.mSeatId) ||
           !parseObjectiveState(t[4], state) || state == LevelScriptObjectiveState::open)
            return false;
        action.mType = LevelScriptActionType::objectiveState;
        action.mObjectiveId = t[3];
        action.mNumber = static_cast<int64_t>(state);
        return !action.mObjectiveId.empty();
    }
    if(type == "hint")
    {
        if(t.size() < 4 || !parseInt32(t[2], action.mSeatId))
            return false;
        action.mType = LevelScriptActionType::hint;
        action.mText = restOfLine(line, 3);
        return !action.mText.empty();
    }
    if((type == "message") || (type == "objective"))
    {
        action.mType = (type == "message") ? LevelScriptActionType::message : LevelScriptActionType::objective;
        if(t.size() < 4)
            return false;

        action.mText = restOfLine(line, 3);
        return parseInt32(t[2], action.mSeatId) && !action.mText.empty();
    }
    if(type == "spawn")
    {
        action.mType = LevelScriptActionType::spawn;
        if(t.size() < 7)
            return false;

        if(!parseInt32(t[2], action.mSeatId) ||
           !parseInt32(t[3], action.mX) ||
           !parseInt32(t[4], action.mY) ||
           !parseInt32(t[5], action.mTargetSeatId))
        {
            return false;
        }

        for(std::size_t i = 6; i < t.size(); ++i)
        {
            if(t[i].compare(0, 6, "party=") == 0)
            {
                action.mParty = t[i].substr(6);
                if(action.mParty.empty())
                    return false;

                continue;
            }

            std::string::size_type colon = t[i].find(':');
            if((colon == std::string::npos) || (colon == 0))
                return false;

            std::string levelText = t[i].substr(colon + 1);
            std::string creatureName;
            std::string::size_type at = levelText.find('@');
            if(at != std::string::npos)
            {
                creatureName = levelText.substr(at + 1);
                levelText = levelText.substr(0, at);
                if(creatureName.empty())
                    return false;
            }

            int64_t level = 0;
            if(!parseInt(levelText, level) || (level < 1))
                return false;

            action.mCreatures.push_back(std::pair<std::string, uint32_t>(t[i].substr(0, colon), static_cast<uint32_t>(level)));
            action.mCreatureNames.push_back(creatureName);
        }
        return true;
    }
    if(type == "gold")
    {
        action.mType = LevelScriptActionType::gold;
        return (t.size() == 4) && parseInt32(t[2], action.mSeatId) && parseInt(t[3], action.mNumber);
    }
    if(type == "setflag")
    {
        action.mType = LevelScriptActionType::setFlag;
        if(t.size() != 4)
            return false;

        action.mText = t[2];
        return parseInt(t[3], action.mNumber);
    }
    if(type == "addflag")
    {
        action.mType = LevelScriptActionType::addFlag;
        if(t.size() != 4)
            return false;

        action.mText = t[2];
        return parseInt(t[3], action.mNumber);
    }
    if((type == "win") || (type == "lose"))
    {
        action.mType = (type == "win") ? LevelScriptActionType::win : LevelScriptActionType::lose;
        return (t.size() == 3) && parseInt32(t[2], action.mSeatId);
    }
    if(type == "reveal")
    {
        action.mType = LevelScriptActionType::reveal;
        if(t.size() != 4)
            return false;

        action.mText = t[3];
        return parseInt32(t[2], action.mSeatId);
    }
    if(type == "make")
    {
        action.mType = LevelScriptActionType::make;
        if(t.size() != 4)
            return false;

        action.mText = t[3];
        return parseInt32(t[2], action.mSeatId);
    }
    if(type == "timelimit")
    {
        action.mType = LevelScriptActionType::timeLimit;
        return (t.size() == 3) && parseInt(t[2], action.mNumber) && (action.mNumber >= 0);
    }
    if(type == "countdown")
    {
        action.mType = LevelScriptActionType::countdown;
        return (t.size() == 3) && parseInt(t[2], action.mNumber) && (action.mNumber >= 0);
    }
    if(type == "wavecountdown")
    {
        action.mType = LevelScriptActionType::waveCountdown;
        return (t.size() == 3) && parseInt(t[2], action.mNumber) && (action.mNumber >= 0);
    }
    if(type == "keydoor")
    {
        action.mType = LevelScriptActionType::keyDoor;
        if(t.size() != 4 || (t[3] != "locked" && t[3] != "open"))
            return false;
        action.mText = t[2];
        action.mNumber = t[3] == "locked" ? 1 : 0;
        return true;
    }
    if(type == "terrain")
    {
        action.mType = LevelScriptActionType::alterTerrain;
        if((t.size() != 7) && (t.size() != 8))
            return false;

        action.mText = t[6];
        action.mSeatId = -1;
        return parseInt32(t[2], action.mX) && parseInt32(t[3], action.mY) &&
            parseInt32(t[4], action.mX2) && parseInt32(t[5], action.mY2) &&
            ((t.size() == 7) || parseInt32(t[7], action.mSeatId));
    }
    if(type == "portal")
    {
        action.mType = LevelScriptActionType::portalStatus;
        if((t.size() != 4) || ((t[3] != "on") && (t[3] != "off")))
            return false;

        action.mNumber = (t[3] == "on") ? 1 : 0;
        return parseInt32(t[2], action.mSeatId);
    }
    if(type == "available")
    {
        action.mType = LevelScriptActionType::creatureAvailable;
        if((t.size() != 5) || ((t[4] != "0") && (t[4] != "1")))
            return false;

        action.mText = t[3];
        action.mNumber = (t[4] == "1") ? 1 : 0;
        return parseInt32(t[2], action.mSeatId);
    }
    if(type == "golfball")
    {
        action.mType = LevelScriptActionType::golfBall;
        return (t.size() == 5) && parseInt32(t[2], action.mSeatId) && parseInt32(t[3], action.mX) &&
            parseInt32(t[4], action.mY);
    }
    if(type == "stonecreate")
    {
        // The destination is a tile or the word home (the boss room or the heart of the seat)
        action.mType = LevelScriptActionType::stoneCreate;
        if((t.size() != 4 && t.size() != 7 && t.size() != 8) || !parseInt32(t[2], action.mX) ||
           !parseInt32(t[3], action.mY))
            return false;
        if(t.size() == 4)
            return true;
        action.mText = t[4];
        return parseNonnegativeInt32(t[5], action.mSeatId) && (parseStoneDestination(t, 6, action) == t.size() - 6);
    }
    if(type == "stonedrop")
    {
        action.mType = LevelScriptActionType::stoneDrop;
        if(t.size() != 4 && t.size() != 6 && t.size() != 7)
            return false;
        action.mText = t[2];
        action.mParty = t[3];
        return t.size() == 4 || (parseNonnegativeInt32(t[4], action.mSeatId) &&
            (parseStoneDestination(t, 5, action) == t.size() - 5));
    }
    if(type == "stoneattach")
    {
        action.mType = LevelScriptActionType::stoneAttach;
        if(t.size() != 3)
            return false;

        action.mText = t[2];
        return true;
    }
    if(type == "keepminion")
    {
        action.mType = LevelScriptActionType::keepMinion;
        return (t.size() == 3) && parseInt32(t[2], action.mSeatId);
    }
    if(type == "possess")
    {
        action.mType = LevelScriptActionType::possessCreature;
        if(t.size() != 3)
            return false;

        action.mText = t[2];
        return true;
    }
    if(type == "remove")
    {
        action.mType = LevelScriptActionType::removeCreature;
        if(t.size() != 3)
            return false;

        action.mText = t[2];
        return true;
    }
    if(type == "alliance")
    {
        action.mType = LevelScriptActionType::alliance;
        if((t.size() != 5) || ((t[4] != "make") && (t[4] != "break")))
            return false;

        action.mNumber = (t[4] == "make") ? 1 : 0;
        return parseInt32(t[2], action.mSeatId) && parseInt32(t[3], action.mTargetSeatId);
    }
    if(type == "generate")
    {
        action.mType = LevelScriptActionType::generateCreature;
        if(t.size() != 4)
            return false;

        std::string::size_type colon = t[3].find(':');
        int64_t level = 0;
        if((colon == std::string::npos) || (colon == 0) || !parseInt(t[3].substr(colon + 1), level) || (level < 1))
            return false;

        action.mCreatures.push_back(std::pair<std::string, uint32_t>(t[3].substr(0, colon), static_cast<uint32_t>(level)));
        action.mCreatureNames.push_back(std::string());
        return parseInt32(t[2], action.mSeatId);
    }
    if(type == "order")
    {
        action.mType = LevelScriptActionType::creatureOrder;
        if((t.size() < 6) || !parseOrderJob(t[2]) || !parseInt32(t[3], action.mSeatId) ||
           !parseWaypoints(t[4], action.mWaypoints))
        {
            return false;
        }

        action.mText = t[2];
        for(std::size_t i = 5; i < t.size(); ++i)
            action.mCreatureNames.push_back(t[i]);

        return true;
    }
    if(type == "speed")
    {
        action.mType = LevelScriptActionType::creatureSpeed;
        if((t.size() < 4) || ((t[2] != "run") && (t[2] != "walk")))
            return false;

        action.mNumber = (t[2] == "run") ? 1 : 0;
        for(std::size_t i = 3; i < t.size(); ++i)
            action.mCreatureNames.push_back(t[i]);

        return true;
    }
    if(type == "raidmember")
    {
        action.mType = LevelScriptActionType::raidMember;
        int32_t raidGroupId = 0;
        if((t.size() < 5) || !parseInt32(t[2], raidGroupId) || (raidGroupId <= 0))
            return false;

        action.mNumber = raidGroupId;
        action.mText = (t[3] == "-") ? std::string() : t[3];
        for(std::size_t i = 4; i < t.size(); ++i)
            action.mCreatureNames.push_back(t[i]);

        return true;
    }
    if(type == "raidleader")
    {
        action.mType = LevelScriptActionType::raidLeader;
        int32_t raidGroupId = 0;
        if((t.size() != 4) || !parseInt32(t[2], raidGroupId) || (raidGroupId <= 0))
            return false;

        action.mNumber = raidGroupId;
        action.mText = t[3];
        return true;
    }
    if(type == "roomowner")
    {
        action.mType = LevelScriptActionType::roomOwner;
        return (t.size() == 5) && parseInt32(t[2], action.mX) && parseInt32(t[3], action.mY) &&
            parseInt32(t[4], action.mSeatId);
    }
    if(type == "slaplimit")
    {
        action.mType = LevelScriptActionType::slapLimit;
        return (t.size() == 3) && parseInt(t[2], action.mNumber) && (action.mNumber >= 0);
    }
    if(type == "timer")
    {
        action.mType = LevelScriptActionType::startTimer;
        if((t.size() != 3) && (t.size() != 4))
            return false;

        action.mText = t[2];
        return (t.size() == 3) || (parseInt(t[3], action.mNumber) && (action.mNumber >= 0));
    }
    if(type == "discover")
    {
        action.mType = LevelScriptActionType::discoverLevel;
        if(t.size() != 3)
            return false;

        action.mText = t[2];
        return true;
    }
    if(type == "shard")
    {
        action.mType = LevelScriptActionType::findShard;
        return t.size() == 2;
    }
    if(type == "raidopen")
    {
        action.mType = LevelScriptActionType::raidOpen;
        return t.size() == 2;
    }
    if(type == "raidcountdown")
    {
        action.mType = LevelScriptActionType::raidCountdown;
        return (t.size() == 3) && parseInt(t[2], action.mNumber) && (action.mNumber >= 0);
    }
    return parseTutorialAction(line, t, action);
}

//! \brief Reads the tile area "x1,y1,x2,y2" of the option area= (both corners included, not negative) into the action;
//! the corners may be given in any order, the action keeps the smaller coordinates in mAreaX1 and mAreaY1. Returns
//! false if the text is not four numbers or a number is negative.
bool parseTutorialArea(const std::string& text, LevelScriptAction& action)
{
    std::vector<int32_t> values;
    std::string::size_type start = 0;
    while(start <= text.size())
    {
        std::string::size_type end = text.find(',', start);
        if(end == std::string::npos)
            end = text.size();
        int32_t value = 0;
        if(!parseNonnegativeInt32(text.substr(start, end - start), value))
            return false;
        values.push_back(value);
        start = end + 1;
    }
    if(values.size() != 4)
        return false;
    action.mArea = true;
    action.mAreaX1 = std::min(values[0], values[2]);
    action.mAreaY1 = std::min(values[1], values[3]);
    action.mAreaX2 = std::max(values[0], values[2]);
    action.mAreaY2 = std::max(values[1], values[3]);
    return true;
}

//! \brief Reads the options of a tutorial step or hint (continue, arrow=x,y, area=x1,y1,x2,y2, glow=<button>, and for
//! a hint voice=<line>) from token first on, in any order, and the text after them. Returns false if the text is
//! missing or an option is malformed.
bool parseTutorialOptions(const std::string& line, const std::vector<std::string>& t, uint32_t first, bool hint,
    LevelScriptAction& action)
{
    uint32_t index = first;
    for(; index < t.size(); ++index)
    {
        const std::string& token = t[index];
        if(token == "continue")
            action.mY2 = 1;
        else if(token.compare(0, 6, "arrow=") == 0)
        {
            std::vector<std::pair<int32_t, int32_t> > tiles;
            if(!parseWaypoints(token.substr(6), tiles) || (tiles.size() != 1) || (tiles[0].first < 0) ||
               (tiles[0].second < 0))
                return false;
            action.mX2 = 1;
            action.mX = tiles[0].first;
            action.mY = tiles[0].second;
        }
        else if(token.compare(0, 5, "area=") == 0)
        {
            if(!parseTutorialArea(token.substr(5), action))
                return false;
        }
        else if(token.compare(0, 5, "glow=") == 0)
        {
            action.mGlow = token.substr(5);
            if(action.mGlow.empty())
                return false;
        }
        else if(hint && (token.compare(0, 6, "voice=") == 0))
        {
            action.mParty = token.substr(6);
            if(action.mParty.empty())
                return false;
        }
        else
            break;
    }
    if(index >= t.size())
        return false;
    action.mText = restOfLine(line, index);
    return !action.mText.empty();
}

//! \brief Parses tutorialstep, tutorialtick, tutorialhint and tutorialhintclose. Returns false for any other type or a
//! malformed line.
bool parseTutorialAction(const std::string& line, const std::vector<std::string>& t, LevelScriptAction& action)
{
    const std::string& type = t[1];
    if(type == "tutorialstep")
    {
        action.mType = LevelScriptActionType::tutorialStep;
        return (t.size() >= 5) && parseInt32(t[2], action.mSeatId) && parseInt(t[3], action.mNumber) &&
            (action.mNumber >= 1) && parseTutorialOptions(line, t, 4, false, action);
    }
    if(type == "tutorialtick")
    {
        action.mType = LevelScriptActionType::tutorialTick;
        return (t.size() == 4) && parseInt32(t[2], action.mSeatId) && parseInt(t[3], action.mNumber) &&
            (action.mNumber >= 1);
    }
    if(type == "tutorialhint")
    {
        action.mType = LevelScriptActionType::tutorialHint;
        if((t.size() < 5) || !parseInt32(t[2], action.mSeatId))
            return false;
        action.mObjectiveId = t[3];
        return LevelScript::isPlayerInputEvent("continue:" + action.mObjectiveId) &&
            parseTutorialOptions(line, t, 4, true, action);
    }
    if(type == "tutorialhintclose")
    {
        action.mType = LevelScriptActionType::tutorialHintClose;
        if(t.size() != 4)
            return false;
        action.mObjectiveId = t[3];
        return parseInt32(t[2], action.mSeatId);
    }
    return false;
}
//! \brief Writes gameplay and presentation condition syntax without changing legacy meanings, the raid condition and
//! the conditions of the tutorial and the campaign hints and goals (the chest conditions, brewed, researched, herb seen,
//! roomseen).
void writeCondition(std::ostream& os, const LevelScriptCondition& c)
{
    os << "Cond\t";
    switch(c.mType)
    {
        case LevelScriptConditionType::time:
            os << "time\t" << c.mNumber;
            break;
        case LevelScriptConditionType::region:
            if(!c.mName.empty())
            {
                os << "region\t" << c.mSeatId << "\t" << c.mName;
                if((c.mCompare != LevelScriptCompare::atLeast) || (c.mNumber != 1) || !c.mName2.empty())
                {
                    os << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
                    if(!c.mName2.empty())
                        os << "\t" << c.mName2;
                }
            }
            else
                os << "region\t" << c.mSeatId << "\t" << c.mX1 << "\t" << c.mY1 << "\t" << c.mX2 << "\t" << c.mY2;
            break;
        case LevelScriptConditionType::creatures:
            os << "creatures\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            if(!c.mName2.empty())
                os << "\t" << c.mName2;
            break;
        case LevelScriptConditionType::seatDefeated:
            os << "defeated\t" << c.mSeatId;
            break;
        case LevelScriptConditionType::playerSlaps:
            os << "slaps\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::roomFurniture:
            os << "furniture\t" << c.mSeatId << "\t" << c.mName << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::dungeonBreached:
            os << "breached\t" << c.mSeatId;
            break;
        case LevelScriptConditionType::portalActive:
            os << "portal\t" << c.mSeatId << "\t" << (c.mNumber != 0 ? "on" : "off");
            break;
        case LevelScriptConditionType::creatureAlive:
            os << "alive\t" << c.mName;
            if(c.mNumber == 0)
                os << "\t0";
            break;
        case LevelScriptConditionType::creatureReached:
            if(c.mName2.empty())
                os << "reached\t" << c.mName << "\theart\t" << c.mSeatId;
            else
                os << "reached\t" << c.mName << "\tregion\t" << c.mName2;
            break;
        case LevelScriptConditionType::shotKilled:
            os << "shotkilled\t" << c.mSeatId << "\t" << c.mName;
            break;
        case LevelScriptConditionType::attackedRegion:
            os << "attackedregion\t" << c.mSeatId << "\t" << c.mNumber << "\t" << c.mName;
            break;
        case LevelScriptConditionType::crossedRegion:
            os << "crossed\t" << c.mSeatId << "\t" << c.mName << "\t" << c.mName2;
            if(!c.mAfterTrigger.empty())
                os << "\tafter\t" << c.mAfterTrigger;
            break;
        case LevelScriptConditionType::deliveredStone:
            os << "deliveredstone\t" << c.mName;
            break;
        case LevelScriptConditionType::raidState:
            os << "raid\t" << c.mName;
            if(c.mNumber > 0)
                os << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::carryingStone:
            os << "carryingstone\t" << c.mName;
            break;
        case LevelScriptConditionType::stoneInRegion:
            os << "stone\t" << c.mName << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::boulderInRegion:
            os << "boulder\t" << c.mName << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::possessedInRegion:
            os << "possessed\t" << c.mSeatId << "\t" << c.mName;
            if(!c.mName2.empty())
                os << "\t" << c.mName2;
            break;
        case LevelScriptConditionType::tileKinds:
            os << "slabs\t" << c.mSeatId << "\t" << c.mName << "\t" << c.mName2 << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::tilesTagged:
            os << "tagged\t" << c.mSeatId << "\t" << c.mName << "\t";
            if(c.mNumber < 0)
                os << "all";
            else
                os << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::creatureEvent:
            os << "event\t" << c.mName << "\t" << c.mName2;
            if((c.mCompare != LevelScriptCompare::atLeast) || (c.mNumber != 1))
                os << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::heldCreature:
            os << "held\t" << c.mSeatId << "\t" << c.mName;
            break;
        case LevelScriptConditionType::ownsCreature:
            os << "owns\t" << c.mSeatId << "\t" << c.mName;
            break;
        case LevelScriptConditionType::spellKnown:
            os << "spell\t" << c.mSeatId << "\t" << c.mName;
            break;
        case LevelScriptConditionType::creatureHealth:
            os << "health\t" << c.mName << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::trapsBuilt:
            os << "built\t" << c.mSeatId << "\t" << c.mName << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::roomTiles:
            os << "roomtiles\t" << c.mSeatId << "\t" << c.mName << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::largestRoom:
            os << "roomsize\t" << c.mSeatId << "\t" << c.mName << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::room:
            os << "room\t" << c.mSeatId << "\t" << c.mName << "\t";
            if(c.mCompare != LevelScriptCompare::atLeast)
                os << levelScriptCompareToken(c.mCompare) << "\t";

            os << c.mNumber;
            break;
        case LevelScriptConditionType::goal:
            os << "goal\t" << c.mSeatId << "\t" << c.mName;
            break;
        case LevelScriptConditionType::goalMet:
            os << "goalmet\t" << c.mSeatId << "\t" << c.mName;
            if(!c.mName2.empty())
                os << "\t" << c.mName2;
            break;
        case LevelScriptConditionType::trapGone:
            os << "trapgone\t" << c.mName;
            break;
        case LevelScriptConditionType::groundConnected:
            os << "groundconnected\t" << c.mSeatId << "\t" << c.mX1 << "\t" << c.mY1 << "\t" << c.mX2 << "\t" << c.mY2;
            break;
        case LevelScriptConditionType::roomFootprintClaimed:
        case LevelScriptConditionType::groundFootprintClaimed:
            os << (c.mType == LevelScriptConditionType::roomFootprintClaimed ? "roomclaimed\t" : "groundclaimed\t")
               << c.mSeatId << "\t" << c.mX1 << "\t" << c.mY1 << "\t" << c.mX2 << "\t" << c.mY2;
            break;
        case LevelScriptConditionType::minedInRegion:
            os << "minedregion\t" << c.mSeatId << "\t" << c.mName << "\t"
               << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::killedInRegion:
            os << "killedin\t" << c.mName << "\t" << c.mName2;
            break;
        case LevelScriptConditionType::spawnCleared:
            os << "spawncleared\t" << c.mName << "\t" << c.mNumber;
            if(c.mSeatId >= 0)
                os << "\tatheart\t" << c.mSeatId;
            break;
        case LevelScriptConditionType::triggerFired:
            os << "trigger\t" << c.mName;
            if(c.mNumber == 0)
                os << "\t0";
            break;
        case LevelScriptConditionType::objectiveState:
            os << "objective\t" << c.mSeatId << "\t" << c.mName << "\t"
               << levelScriptObjectiveStateName(static_cast<LevelScriptObjectiveState>(c.mNumber));
            break;
        case LevelScriptConditionType::creaturesAtHeart:
            os << "creaturesatheart\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::flag:
            if((c.mCompare == LevelScriptCompare::equal) && c.mName2.empty())
            {
                os << "flag\t" << c.mName << "\t" << c.mNumber;
            }
            else
            {
                os << "flag\t" << c.mName << "\t" << levelScriptCompareToken(c.mCompare) << "\t";
                if(c.mName2.empty())
                    os << c.mNumber;
                else
                    os << "@" << c.mName2;
            }
            break;
        case LevelScriptConditionType::timer:
            os << "timer\t" << c.mName << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::gold:
            os << "gold\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::mana:
            os << "mana\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::kills:
            os << "kills\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::goldMined:
            os << "mined\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::happyCreatures:
            os << "happy\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::angryCreatures:
            os << "angry\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::creaturesAtLevel:
            os << "atlevel\t" << c.mSeatId << "\t" << c.mX1 << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            if(!c.mName2.empty())
                os << "\t" << c.mName2;
            break;
        case LevelScriptConditionType::cameraUsed:
            os << "camera\t" << c.mSeatId << "\t" << c.mName;
            break;
        case LevelScriptConditionType::menuOpened:
            os << "buildmenu\t" << c.mSeatId << "\topen";
            break;
        case LevelScriptConditionType::tutorialContinued:
            os << "tutorialcontinue\t" << c.mSeatId << "\t" << c.mName;
            break;
        case LevelScriptConditionType::creaturesAte:
            os << "ate\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            if(!c.mName2.empty())
                os << "\t" << c.mName2;
            break;
        case LevelScriptConditionType::trapFired:
            if(c.mName == "any")
                os << "trapfired\tany";
            else
                os << "trapfired\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::bagSeen:
        case LevelScriptConditionType::bagFound:
            os << "lootbag\t" << (c.mType == LevelScriptConditionType::bagFound ? "found" : "seen") << "\t"
               << c.mSeatId << "\t" << c.mName;
            break;
        case LevelScriptConditionType::chestSeen:
        case LevelScriptConditionType::chestCracked:
            os << "chest\t" << (c.mType == LevelScriptConditionType::chestCracked ? "cracked" : "seen") << "\t"
               << c.mSeatId << "\t" << c.mName;
            break;
        case LevelScriptConditionType::potionsBrewed:
            os << "brewed\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            if(!c.mName2.empty())
                os << "\t" << c.mName2;
            break;
        case LevelScriptConditionType::skillsResearched:
            os << "researched\t" << c.mSeatId << "\t" << c.mName << "\t" << levelScriptCompareToken(c.mCompare) << "\t"
               << c.mNumber;
            break;
        case LevelScriptConditionType::herbSeen:
            os << "herb\tseen\t" << c.mSeatId << "\t" << c.mName;
            break;
        case LevelScriptConditionType::roomSeen:
            os << "roomseen\t" << c.mSeatId << "\t" << c.mName << "\t" << levelScriptCompareToken(c.mCompare) << "\t"
               << c.mNumber;
            if(!c.mName2.empty())
                os << "\t" << c.mName2;
            break;
        case LevelScriptConditionType::prisonSkeletons:
            os << "skeletons\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::ectoplasmPressed:
        case LevelScriptConditionType::ectoplasmStolen:
        case LevelScriptConditionType::ectoplasmCarriedOff:
            os << "ectoplasm\t" << c.mName << "\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t"
               << c.mNumber;
            break;
        case LevelScriptConditionType::prisonersTurned:
            os << "turned\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            if(!c.mName2.empty())
                os << "\t" << c.mName2;
            break;
        case LevelScriptConditionType::guardsCleared:
            os << "guards\tcleared\t" << c.mSeatId;
            break;
        case LevelScriptConditionType::creaturesLost:
            os << "lost\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::creaturesPickedUp:
            os << "pickedup\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::creaturesDropped:
            os << "dropped\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::creaturesSlapped:
            os << "slapped\t" << c.mSeatId << "\t" << levelScriptCompareToken(c.mCompare) << "\t" << c.mNumber;
            break;
        case LevelScriptConditionType::claimed:
            os << "claimed\t" << c.mSeatId << "\t" << c.mName << "\t";
            if(c.mNumber < 0)
                os << "all";
            else
                os << c.mNumber;
            break;
    }
    os << "\n";
}

//! \brief Writes the options and the text of a tutorial step or hint in the form parseTutorialOptions reads.
void writeTutorialOptions(std::ostream& os, const LevelScriptAction& a)
{
    if(a.mY2 != 0)
        os << "\tcontinue";
    if(a.mX2 != 0)
        os << "\tarrow=" << a.mX << "," << a.mY;
    if(a.mArea)
        os << "\tarea=" << a.mAreaX1 << "," << a.mAreaY1 << "," << a.mAreaX2 << "," << a.mAreaY2;
    if(!a.mGlow.empty())
        os << "\tglow=" << a.mGlow;
    if(!a.mParty.empty())
        os << "\tvoice=" << a.mParty;
    os << "\t" << a.mText;
}

//! \brief Serializes mission door locks, the campaign shard, goal classification and actions with legacy objective
//! compatibility, the raid registry actions, the raid actions raidopen and raidcountdown, the stone actions with a tile
//! or home as destination and the tutorial window actions.
void writeAction(std::ostream& os, const LevelScriptAction& a)
{
    os << "Action\t";
    switch(a.mType)
    {
        case LevelScriptActionType::message:
            os << "message\t" << a.mSeatId << "\t" << a.mText;
            break;
        case LevelScriptActionType::hint:
            os << "hint\t" << a.mSeatId << "\t" << a.mText;
            break;
        case LevelScriptActionType::objective:
            if(a.mObjectiveId.empty())
                os << "objective\t" << a.mSeatId << "\t" << a.mText;
            else
            {
                const char* kind = "objectiveid";
                if(a.mObjectiveGroup == LevelScriptObjectiveGroup::main)
                    kind = "mainobjectiveid";
                else if(a.mObjectiveGroup == LevelScriptObjectiveGroup::optional)
                    kind = "optionalobjectiveid";
                else if(a.mObjectiveGroup == LevelScriptObjectiveGroup::conditionalMain)
                    kind = "conditionalobjectiveid";
                os << kind << "\t" << a.mSeatId << "\t" << a.mObjectiveId << "\t" << a.mText;
            }
            break;
        case LevelScriptActionType::objectiveState:
            os << "objectivestate\t" << a.mSeatId << "\t" << a.mObjectiveId << "\t"
               << levelScriptObjectiveStateName(static_cast<LevelScriptObjectiveState>(a.mNumber));
            break;
        case LevelScriptActionType::spawn:
            os << "spawn\t" << a.mSeatId << "\t" << a.mX << "\t" << a.mY << "\t" << a.mTargetSeatId;
            if(!a.mParty.empty())
                os << "\tparty=" << a.mParty;
            for(std::size_t i = 0; i < a.mCreatures.size(); ++i)
            {
                os << "\t" << a.mCreatures[i].first << ":" << a.mCreatures[i].second;
                if((i < a.mCreatureNames.size()) && !a.mCreatureNames[i].empty())
                    os << "@" << a.mCreatureNames[i];
            }
            break;
        case LevelScriptActionType::gold:
            os << "gold\t" << a.mSeatId << "\t" << a.mNumber;
            break;
        case LevelScriptActionType::setFlag:
            os << "setflag\t" << a.mText << "\t" << a.mNumber;
            break;
        case LevelScriptActionType::addFlag:
            os << "addflag\t" << a.mText << "\t" << a.mNumber;
            break;
        case LevelScriptActionType::win:
            os << "win\t" << a.mSeatId;
            break;
        case LevelScriptActionType::lose:
            os << "lose\t" << a.mSeatId;
            break;
        case LevelScriptActionType::reveal:
            os << "reveal\t" << a.mSeatId << "\t" << a.mText;
            break;
        case LevelScriptActionType::make:
            os << "make\t" << a.mSeatId << "\t" << a.mText;
            break;
        case LevelScriptActionType::timeLimit:
            os << "timelimit\t" << a.mNumber;
            break;
        case LevelScriptActionType::countdown:
            os << "countdown\t" << a.mNumber;
            break;
        case LevelScriptActionType::waveCountdown:
            os << "wavecountdown\t" << a.mNumber;
            break;
        case LevelScriptActionType::startTimer:
            os << "timer\t" << a.mText << "\t" << a.mNumber;
            break;
        case LevelScriptActionType::keyDoor:
            os << "keydoor\t" << a.mText << "\t" << (a.mNumber ? "locked" : "open");
            break;
        case LevelScriptActionType::alterTerrain:
            os << "terrain\t" << a.mX << "\t" << a.mY << "\t" << a.mX2 << "\t" << a.mY2 << "\t" << a.mText;
            if(a.mSeatId >= 0)
                os << "\t" << a.mSeatId;
            break;
        case LevelScriptActionType::portalStatus:
            os << "portal\t" << a.mSeatId << "\t" << (a.mNumber != 0 ? "on" : "off");
            break;
        case LevelScriptActionType::creatureAvailable:
            os << "available\t" << a.mSeatId << "\t" << a.mText << "\t" << (a.mNumber != 0 ? 1 : 0);
            break;
        case LevelScriptActionType::removeCreature:
            os << "remove\t" << a.mText;
            break;
        case LevelScriptActionType::possessCreature:
            os << "possess\t" << a.mText;
            break;
        case LevelScriptActionType::golfBall:
            os << "golfball\t" << a.mSeatId << "\t" << a.mX << "\t" << a.mY;
            break;
        case LevelScriptActionType::stoneCreate:
            os << "stonecreate\t" << a.mX << "\t" << a.mY;
            if(!a.mText.empty())
            {
                os << "\t" << a.mText << "\t" << a.mSeatId;
                writeStoneDestination(os, a);
            }
            break;
        case LevelScriptActionType::stoneDrop:
            os << "stonedrop\t" << a.mText << "\t" << a.mParty;
            if(a.mSeatId >= 0)
            {
                os << "\t" << a.mSeatId;
                writeStoneDestination(os, a);
            }
            break;
        case LevelScriptActionType::stoneAttach:
            os << "stoneattach\t" << a.mText;
            break;
        case LevelScriptActionType::keepMinion:
            os << "keepminion\t" << a.mSeatId;
            break;
        case LevelScriptActionType::alliance:
            os << "alliance\t" << a.mSeatId << "\t" << a.mTargetSeatId << "\t" << (a.mNumber != 0 ? "make" : "break");
            break;
        case LevelScriptActionType::generateCreature:
            os << "generate\t" << a.mSeatId << "\t";
            if(!a.mCreatures.empty())
                os << a.mCreatures[0].first << ":" << a.mCreatures[0].second;
            break;
        case LevelScriptActionType::discoverLevel:
            os << "discover\t" << a.mText;
            break;
        case LevelScriptActionType::findShard:
            os << "shard";
            break;
        case LevelScriptActionType::creatureOrder:
            os << "order\t" << a.mText << "\t" << a.mSeatId << "\t";
            writeWaypoints(os, a.mWaypoints);
            for(const std::string& name : a.mCreatureNames)
                os << "\t" << name;
            break;
        case LevelScriptActionType::creatureSpeed:
            os << "speed\t" << (a.mNumber != 0 ? "run" : "walk");
            for(const std::string& name : a.mCreatureNames)
                os << "\t" << name;
            break;
        case LevelScriptActionType::roomOwner:
            os << "roomowner\t" << a.mX << "\t" << a.mY << "\t" << a.mSeatId;
            break;
        case LevelScriptActionType::slapLimit:
            os << "slaplimit\t" << a.mNumber;
            break;
        case LevelScriptActionType::raidMember:
            os << "raidmember\t" << a.mNumber << "\t" << (a.mText.empty() ? std::string("-") : a.mText);
            for(const std::string& name : a.mCreatureNames)
                os << "\t" << name;
            break;
        case LevelScriptActionType::raidLeader:
            os << "raidleader\t" << a.mNumber << "\t" << a.mText;
            break;
        case LevelScriptActionType::raidOpen:
            os << "raidopen";
            break;
        case LevelScriptActionType::raidCountdown:
            os << "raidcountdown\t" << a.mNumber;
            break;
        case LevelScriptActionType::tutorialStep:
            os << "tutorialstep\t" << a.mSeatId << "\t" << a.mNumber;
            writeTutorialOptions(os, a);
            break;
        case LevelScriptActionType::tutorialTick:
            os << "tutorialtick\t" << a.mSeatId << "\t" << a.mNumber;
            break;
        case LevelScriptActionType::tutorialHint:
            os << "tutorialhint\t" << a.mSeatId << "\t" << a.mObjectiveId;
            writeTutorialOptions(os, a);
            break;
        case LevelScriptActionType::tutorialHintClose:
            os << "tutorialhintclose\t" << a.mSeatId << "\t" << a.mObjectiveId;
            break;
    }
    os << "\n";
}

} // namespace

const int64_t LevelScript::TIME_LIMIT_NOT_SET;
const int64_t LevelScript::TIME_LIMIT_REMOVED;
const int64_t LevelScript::COUNTDOWN_NOT_SET;

//! \brief Returns the stable text representation used by saved state and action syntax.
const char* levelScriptObjectiveStateName(LevelScriptObjectiveState state)
{
    switch(state)
    {
        case LevelScriptObjectiveState::open:
            return "open";
        case LevelScriptObjectiveState::reached:
            return "reached";
        case LevelScriptObjectiveState::failed:
            return "failed";
    }
    return "open";
}

//! \brief Checks the same required objective states that the goal list displays.
bool LevelScript::areMainObjectivesReached(int32_t seatId) const
{
    for(const LevelScriptTrigger& trigger : mTriggers)
    {
        for(const LevelScriptAction& action : trigger.mActions)
        {
            if(action.mType != LevelScriptActionType::objective ||
               (action.mSeatId != -1 && action.mSeatId != seatId))
                continue;
            const bool required = action.mObjectiveGroup == LevelScriptObjectiveGroup::main ||
                (action.mObjectiveGroup == LevelScriptObjectiveGroup::conditionalMain && trigger.mTimesFired > 0);
            if(required && getObjectiveState(seatId, action.mObjectiveId) != LevelScriptObjectiveState::reached)
                return false;
        }
    }
    return true;
}

//! \brief Detects explicit main goals, including discovery-activated goals not yet revealed.
bool LevelScript::hasMainObjectives(int32_t seatId) const
{
    for(const LevelScriptTrigger& trigger : mTriggers)
        for(const LevelScriptAction& action : trigger.mActions)
            if(action.mType == LevelScriptActionType::objective &&
               (action.mSeatId == -1 || action.mSeatId == seatId) &&
               (action.mObjectiveGroup == LevelScriptObjectiveGroup::main ||
                action.mObjectiveGroup == LevelScriptObjectiveGroup::conditionalMain))
                return true;
    return false;
}

//! \brief Rechecks main goals every turn instead of retaining an obsolete ownership or enemy-clear state.
void LevelScript::refreshMainObjectives(int32_t seatId)
{
    for(const LevelScriptTrigger& trigger : mTriggers)
    {
        for(const LevelScriptAction& action : trigger.mActions)
        {
            if(action.mType != LevelScriptActionType::objective ||
               (action.mSeatId != -1 && action.mSeatId != seatId))
                continue;
            const bool required = action.mObjectiveGroup == LevelScriptObjectiveGroup::main ||
                (action.mObjectiveGroup == LevelScriptObjectiveGroup::conditionalMain && trigger.mTimesFired > 0);
            if(required && getObjectiveState(seatId, action.mObjectiveId) != LevelScriptObjectiveState::failed)
                setObjectiveState(seatId, action.mObjectiveId, LevelScriptObjectiveState::open);
        }
    }
}

//! \brief Sets every required main goal of the seat to reached, using the same selection as areMainObjectivesReached.
void LevelScript::markMainObjectivesReached(int32_t seatId)
{
    for(const LevelScriptTrigger& trigger : mTriggers)
    {
        for(const LevelScriptAction& action : trigger.mActions)
        {
            if(action.mType != LevelScriptActionType::objective ||
               (action.mSeatId != -1 && action.mSeatId != seatId))
                continue;
            const bool required = action.mObjectiveGroup == LevelScriptObjectiveGroup::main ||
                (action.mObjectiveGroup == LevelScriptObjectiveGroup::conditionalMain && trigger.mTimesFired > 0);
            if(required)
                setObjectiveState(seatId, action.mObjectiveId, LevelScriptObjectiveState::reached);
        }
    }
}

//! \brief Persists an original victory request while required goals are incomplete.
void LevelScript::requestVictory(int32_t seatId)
{
    mVictoryRequests.insert(seatId);
}

//! \brief Reports whether the seat has an original victory request to retry.
bool LevelScript::hasVictoryRequest(int32_t seatId) const
{
    return mVictoryRequests.count(seatId) != 0;
}

//! \brief Returns the last explicit state for this seat and ID, or open when unset.
LevelScriptObjectiveState LevelScript::getObjectiveState(int32_t seatId, const std::string& id) const
{
    std::map<std::pair<int32_t, std::string>, LevelScriptObjectiveState>::const_iterator it =
        mObjectiveStates.find(std::make_pair(seatId, id));
    return it == mObjectiveStates.end() ? LevelScriptObjectiveState::open : it->second;
}

//! \brief Persists an objective state shared by presentation and any declared main-goal gate.
void LevelScript::setObjectiveState(int32_t seatId, const std::string& id, LevelScriptObjectiveState state)
{
    mObjectiveStates[std::make_pair(seatId, id)] = state;
}

//! \brief Tracks an actual spawn only when an objective condition names its source action.
void LevelScript::observeSpawn(const std::string& trigger, int64_t actionIndex, const std::string& creatureName)
{
    bool watched = false;
    for(const LevelScriptTrigger& item : mTriggers)
    {
        for(const LevelScriptCondition& cond : item.mConditions)
        {
            if(cond.mType == LevelScriptConditionType::spawnCleared && cond.mName == trigger && cond.mNumber == actionIndex)
                watched = true;
        }
    }
    if(!watched)
        return;
    LevelScriptSpawnObservation observation;
    observation.mTrigger = trigger;
    observation.mActionIndex = actionIndex;
    observation.mCreatureName = creatureName;
    mSpawnObservations.push_back(observation);
}

//! \brief Marks the latest living instance of this name without confusing a later reused name.
void LevelScript::observeSpawnDeath(const std::string& creatureName, int32_t templeSeat)
{
    for(std::vector<LevelScriptSpawnObservation>::reverse_iterator it = mSpawnObservations.rbegin();
        it != mSpawnObservations.rend(); ++it)
    {
        if(it->mCreatureName == creatureName && !it->mKilled)
        {
            it->mKilled = true;
            it->mDeathTempleSeat = templeSeat;
            return;
        }
    }
}

//! \brief Requires at least one observed instance and every actual instance to have the required death location.
bool LevelScript::areSpawnsCleared(const std::string& trigger, int64_t actionIndex, int32_t templeSeat) const
{
    bool found = false;
    for(const LevelScriptSpawnObservation& observation : mSpawnObservations)
    {
        if(observation.mTrigger != trigger || observation.mActionIndex != actionIndex)
            continue;
        found = true;
        if(!observation.mKilled || (templeSeat >= 0 && observation.mDeathTempleSeat != templeSeat))
            return false;
    }
    return found;
}

//! \brief Observes exact credited amounts only for a region explicitly named by a presentation condition.
void LevelScript::observeGoldMined(int32_t seatId, int32_t x, int32_t y, int64_t amount)
{
    if(amount <= 0)
        return;
    for(const LevelScriptTrigger& trigger : mTriggers)
    {
        for(const LevelScriptCondition& cond : trigger.mConditions)
        {
            if(cond.mType != LevelScriptConditionType::minedInRegion || cond.mSeatId != seatId)
                continue;
            const LevelScriptRegion* region = getRegion(cond.mName);
            if(region != nullptr && region->contains(x, y))
            {
                mMinedGold[seatId][std::make_pair(x, y)] += amount;
                return;
            }
        }
    }
}

//! \brief Sums actual credited mining gold inside the named region without guessing tile yield.
int64_t LevelScript::getGoldMinedInRegion(int32_t seatId, const std::string& regionName) const
{
    const LevelScriptRegion* region = getRegion(regionName);
    std::map<int32_t, std::map<std::pair<int32_t, int32_t>, int64_t> >::const_iterator seat = mMinedGold.find(seatId);
    if(region == nullptr || seat == mMinedGold.end())
        return 0;
    int64_t amount = 0;
    for(const std::pair<const std::pair<int32_t, int32_t>, int64_t>& tile : seat->second)
    {
        if(region->contains(tile.first.first, tile.first.second))
            amount += tile.second;
    }
    return amount;
}

//! \brief Records an actual death position watched by a regional condition or a physical mission-item drop.
void LevelScript::observeCreatureDeath(const std::string& creatureName, int32_t x, int32_t y)
{
    for(const LevelScriptTrigger& trigger : mTriggers)
    {
        for(const LevelScriptCondition& cond : trigger.mConditions)
        {
            if(cond.mType == LevelScriptConditionType::killedInRegion && cond.mName == creatureName)
            {
                mCreatureDeathTiles[creatureName] = std::make_pair(x, y);
                return;
            }
        }
        for(const LevelScriptAction& action : trigger.mActions)
        {
            if(action.mType == LevelScriptActionType::stoneDrop && action.mText == creatureName)
            {
                mCreatureDeathTiles[creatureName] = std::make_pair(x, y);
                return;
            }
        }
    }
}

//! \brief Retrieves only an observed real death position, including after a save/load round trip.
bool LevelScript::getCreatureDeathTile(const std::string& creatureName, int32_t& x, int32_t& y) const
{
    std::map<std::string, std::pair<int32_t, int32_t> >::const_iterator death = mCreatureDeathTiles.find(creatureName);
    if(death == mCreatureDeathTiles.end())
        return false;
    x = death->second.first;
    y = death->second.second;
    return true;
}

//! \brief Checks the actual saved death position rather than the creature's last-known live region.
bool LevelScript::wasCreatureKilledInRegion(const std::string& creatureName, const std::string& regionName) const
{
    const LevelScriptRegion* region = getRegion(regionName);
    std::map<std::string, std::pair<int32_t, int32_t> >::const_iterator death = mCreatureDeathTiles.find(creatureName);
    return region != nullptr && death != mCreatureDeathTiles.end() && region->contains(death->second.first, death->second.second);
}

//! \brief Reads legacy definitions, objective states and optional last-known stone carrier positions (and the saved
//! runtime lines such as the found bags and the opened chests).
bool LevelScript::importFromStream(std::istream& is)
{
    clear();

    LevelScriptTrigger trigger;
    bool inTrigger = false;
    std::string rawLine;
    while(std::getline(is, rawLine))
    {
        std::string line = trim(rawLine);
        if(line.empty() || (line[0] == '#'))
            continue;

        if(line == "[/Triggers]")
            return !inTrigger;

        if(line == "[Trigger]")
        {
            if(inTrigger)
                return false;

            inTrigger = true;
            trigger = LevelScriptTrigger();
            continue;
        }

        if(line == "[/Trigger]")
        {
            if(!inTrigger || trigger.mConditions.empty() || trigger.mActions.empty())
                return false;

            inTrigger = false;
            mTriggers.push_back(trigger);
            continue;
        }

        std::vector<std::string> t = split(line);
        const std::string& key = t[0];
        if(key == "MinedGold")
        {
            int32_t seatId = -1;
            int32_t x = -1;
            int32_t y = -1;
            int64_t amount = 0;
            if(inTrigger || t.size() != 5 || !parseInt32(t[1], seatId) || seatId < 0 ||
               !parseInt32(t[2], x) || x < 0 || !parseInt32(t[3], y) || y < 0 ||
               !parseInt(t[4], amount) || amount <= 0)
                return false;
            mMinedGold[seatId][std::make_pair(x, y)] += amount;
        }
        else if(key == "BagFound")
        {
            int32_t seatId = -1;
            if(inTrigger || (t.size() != 3) || !parseNonnegativeInt32(t[1], seatId))
                return false;
            mBagsFound[seatId].insert(t[2]);
        }
        else if(key == "ChestCracked")
        {
            int32_t seatId = -1;
            if(inTrigger || (t.size() != 3) || !parseNonnegativeInt32(t[1], seatId))
                return false;
            mChestsCracked[seatId].insert(t[2]);
        }
        else if(key == "Tutorial")
        {
            if(inTrigger || !importTutorialLine(line, t))
                return false;
        }
        else if(key == "TutorialArea")
        {
            if(inTrigger || !importTutorialAreaLine(t))
                return false;
        }
        else if(key == "DeathTile")
        {
            int32_t x = -1;
            int32_t y = -1;
            if(inTrigger || t.size() != 4 || !parseInt32(t[2], x) || x < 0 || !parseInt32(t[3], y) || y < 0)
                return false;
            mCreatureDeathTiles[t[1]] = std::make_pair(x, y);
        }
        else if(key == "SpawnObservation")
        {
            LevelScriptSpawnObservation observation;
            int64_t killed = 0;
            if(inTrigger || t.size() != 6 || !parseInt(t[2], observation.mActionIndex) || observation.mActionIndex < 0 ||
               !parseInt(t[4], killed) || (killed != 0 && killed != 1) || !parseInt32(t[5], observation.mDeathTempleSeat) ||
               observation.mDeathTempleSeat < -1 || (killed == 0 && observation.mDeathTempleSeat != -1))
                return false;
            observation.mTrigger = t[1];
            observation.mCreatureName = t[3];
            observation.mKilled = killed != 0;
            mSpawnObservations.push_back(observation);
        }
        else if(key == "FatalShot")
        {
            int32_t seatId;
            if(inTrigger || t.size() != 3 || !parseInt32(t[2], seatId) || seatId < 1)
                return false;
            mFatalShots[t[1]] = seatId;
        }
        else if(key == "CrossingProgress")
        {
            LevelScriptCrossingProgress progress;
            if(inTrigger || t.size() != 8 || !parseInt32(t[1], progress.mSeatId) || progress.mSeatId < 1 ||
               !parseInt32(t[6], progress.mX) || !parseInt32(t[7], progress.mY) || progress.mX < 0 || progress.mY < 0 ||
               (t[4] != "north" && t[4] != "south" && t[4] != "east" && t[4] != "west"))
                return false;
            progress.mCreature = t[2];
            progress.mRegion = t[3];
            progress.mDirection = t[4];
            progress.mAfterTrigger = t[5] == "-" ? "" : t[5];
            mCrossingProgress.push_back(progress);
        }
        else if(key == "VictoryRequest")
        {
            int32_t seatId = -1;
            if(inTrigger || t.size() != 2 || !parseInt32(t[1], seatId) || seatId < 1)
                return false;
            requestVictory(seatId);
        }
        else if(key == "ObjectiveState")
        {
            int32_t seatId = -1;
            LevelScriptObjectiveState state = LevelScriptObjectiveState::open;
            if(inTrigger || t.size() != 4 || !parseInt32(t[1], seatId) ||
               !parseObjectiveState(t[3], state))
                return false;
            setObjectiveState(seatId, t[2], state);
        }
        else if(key == "Flag")
        {
            int64_t value = 0;
            if(inTrigger || (t.size() != 3) || !parseInt(t[2], value))
                return false;

            mFlags[t[1]] = value;
        }
        else if(key == "Timer")
        {
            int64_t running = 0;
            LevelScriptTimer timer;
            if(inTrigger || (t.size() != 4) || !parseInt(t[2], running) || !parseInt(t[3], timer.mTurns))
                return false;

            timer.mRunning = (running != 0);
            mTimers[t[1]] = timer;
        }
        else if(key == "FreePossession")
        {
            if(inTrigger || (t.size() != 1))
                return false;

            mFreePossession = true;
        }
        else if(key == "PortalOff")
        {
            int32_t seatId = 0;
            if(inTrigger || (t.size() != 2) || !parseInt32(t[1], seatId))
                return false;

            mPortalOff.insert(seatId);
        }
        else if(key == "Block")
        {
            int32_t seatId = 0;
            if(inTrigger || (t.size() != 3) || !parseInt32(t[1], seatId))
                return false;

            mBlocked.insert(std::make_pair(seatId, t[2]));
        }
        else if(key == "Event")
        {
            int64_t count;
            if(inTrigger || (t.size() != 4) || !parseInt(t[3], count))
                return false;

            mEvents[std::make_pair(t[1], t[2])] = count;
        }
        else if(key == "Stone")
        {
            if(inTrigger || ((t.size() != 2) && (t.size() != 4)))
                return false;

            if(t.size() == 4)
            {
                int64_t x;
                int64_t y;
                if(!parseInt(t[2], x) || !parseInt(t[3], y) || x < 0 || y < 0 ||
                   x > std::numeric_limits<int32_t>::max() || y > std::numeric_limits<int32_t>::max())
                    return false;
                setStoneCarrierTile(t[1], static_cast<int32_t>(x), static_cast<int32_t>(y));
            }
            mStoneCarriers.insert(t[1]);
        }
        else if(key == "Member")
        {
            if(inTrigger || (t.size() != 3))
                return false;

            mPartyMembers[t[1]] = t[2];
        }
        else if(key == "TimeLimit")
        {
            if(inTrigger || (t.size() != 2) || !parseInt(t[1], mTimeLimitSeconds))
                return false;
        }
        else if(key == "Countdown")
        {
            if(inTrigger || (t.size() != 2) || !parseInt(t[1], mCountdownSeconds))
                return false;
        }
        else if(key == "WaveCountdown")
        {
            if(inTrigger || (t.size() != 2) || !parseInt(t[1], mWaveCountdownSeconds))
                return false;
        }
        else if(key == "SlapLimit")
        {
            if(inTrigger || (t.size() != 2) || !parseInt(t[1], mSlapLimit))
                return false;
        }
        else if(key == "Slaps")
        {
            int32_t seatId;
            int64_t count = 0;
            if(inTrigger || (t.size() != 3) || !parseInt32(t[1], seatId) || !parseInt(t[2], count))
                return false;

            mSlaps[seatId] = count;
        }
        else if(key == "Order")
        {
            LevelScriptOrder order;
            int64_t index = 0;
            if(inTrigger || (t.size() != 6) || !parseOrderJob(t[2]) || !parseInt32(t[3], order.mSeatId) ||
               !parseInt(t[4], index) || (index < 0) || !parseWaypoints(t[5], order.mWaypoints))
            {
                return false;
            }

            order.mJob = t[2];
            order.mIndex = static_cast<uint32_t>(index);
            mOrders[t[1]] = order;
        }
        else if(key == "Region")
        {
            LevelScriptRegion region;
            if(inTrigger || (t.size() != 6) ||
               !parseInt32(t[2], region.mX1) || !parseInt32(t[3], region.mY1) ||
               !parseInt32(t[4], region.mX2) || !parseInt32(t[5], region.mY2))
            {
                return false;
            }

            region.mName = t[1];
            setRegion(region);
        }
        else if(key == "BossRoom")
        {
            // The boss room of a seat (the hook a stone sent home and the boss of the level use); the optional last
            // word is its variant: hidden (variant A, the default) or shared (the heart stands visible beside the boss)
            int32_t seatId = 0;
            LevelScriptRegion area;
            if(inTrigger || ((t.size() != 6) && (t.size() != 7)) || !parseNonnegativeInt32(t[1], seatId) ||
               !parseNonnegativeInt32(t[2], area.mX1) || !parseNonnegativeInt32(t[3], area.mY1) ||
               !parseNonnegativeInt32(t[4], area.mX2) || !parseNonnegativeInt32(t[5], area.mY2))
            {
                return false;
            }
            if((t.size() == 7) && (t[6] != "hidden") && (t[6] != "shared"))
                return false;

            setBossRoom(seatId, area, (t.size() == 7) && (t[6] == "shared"));
        }
        else if(key == "Guard")
        {
            // A guard of the level, written by the game (condition guards cleared)
            int32_t seatId = 0;
            if(inTrigger || (t.size() != 3) || t[1].empty() || !parseInt32(t[2], seatId))
                return false;

            registerGuard(t[1], seatId);
        }
        else if(!inTrigger)
        {
            return false;
        }
        else if(key == "Name")
        {
            if(t.size() != 2)
                return false;

            trigger.mName = t[1];
        }
        else if(key == "Mode")
        {
            if((t.size() == 2) && (t[1] == "once"))
            {
                trigger.mRepeat = false;
            }
            else if((t.size() == 3) && (t[1] == "repeat") && parseInt(t[2], trigger.mCooldownSeconds))
            {
                trigger.mRepeat = true;
            }
            else
            {
                return false;
            }
        }
        else if(key == "Cond")
        {
            LevelScriptCondition cond;
            if(!parseCondition(t, cond))
                return false;

            if(cond.mType == LevelScriptConditionType::crossedRegion)
                mHasCrossingObservers = true;
            if(cond.mType == LevelScriptConditionType::shotKilled)
                mHasShotObservers = true;
            trigger.mConditions.push_back(cond);
        }
        else if(key == "Action")
        {
            LevelScriptAction action;
            if(!parseAction(line, t, action))
                return false;

            trigger.mActions.push_back(action);
        }
        else if(key == "State")
        {
            int64_t fired = 0;
            if((t.size() != 3) || !parseInt(t[1], fired) || !parseInt(t[2], trigger.mLastFiredTurn))
                return false;

            trigger.mTimesFired = static_cast<uint32_t>(fired);
        }
        else
        {
            return false;
        }
    }

    // The end tag is missing
    return false;
}

//! \brief Writes definitions, objective states and known stone drop positions for save/load round trips (and the saved
//! runtime lines such as the found bags and the opened chests).
void LevelScript::exportToStream(std::ostream& os) const
{
    os << "[Triggers]\n";
    for(const std::pair<const int32_t, std::map<std::pair<int32_t, int32_t>, int64_t> >& seat : mMinedGold)
    {
        for(const std::pair<const std::pair<int32_t, int32_t>, int64_t>& tile : seat.second)
            os << "MinedGold\t" << seat.first << "\t" << tile.first.first << "\t" << tile.first.second << "\t" << tile.second << "\n";
    }
    for(const std::pair<const std::string, std::pair<int32_t, int32_t> >& death : mCreatureDeathTiles)
        os << "DeathTile\t" << death.first << "\t" << death.second.first << "\t" << death.second.second << "\n";
    for(const LevelScriptSpawnObservation& observation : mSpawnObservations)
        os << "SpawnObservation\t" << observation.mTrigger << "\t" << observation.mActionIndex << "\t"
           << observation.mCreatureName << "\t" << (observation.mKilled ? 1 : 0) << "\t" << observation.mDeathTempleSeat << "\n";
    for(const std::pair<const std::pair<int32_t, std::string>, LevelScriptObjectiveState>& objective : mObjectiveStates)
        os << "ObjectiveState\t" << objective.first.first << "\t" << objective.first.second << "\t"
           << levelScriptObjectiveStateName(objective.second) << "\n";
    for(const std::pair<const std::string, int32_t>& shot : mFatalShots)
        os << "FatalShot\t" << shot.first << "\t" << shot.second << "\n";
    for(const LevelScriptCrossingProgress& progress : mCrossingProgress)
        os << "CrossingProgress\t" << progress.mSeatId << "\t" << progress.mCreature << "\t"
           << progress.mRegion << "\t" << progress.mDirection << "\t"
           << (progress.mAfterTrigger.empty() ? "-" : progress.mAfterTrigger) << "\t"
           << progress.mX << "\t" << progress.mY << "\n";
    for(int32_t seatId : mVictoryRequests)
        os << "VictoryRequest\t" << seatId << "\n";
    for(const std::pair<const std::string, int64_t>& flag : mFlags)
        os << "Flag\t" << flag.first << "\t" << flag.second << "\n";

    for(const std::pair<const std::string, LevelScriptTimer>& timer : mTimers)
        os << "Timer\t" << timer.first << "\t" << (timer.second.mRunning ? 1 : 0) << "\t" << timer.second.mTurns << "\n";

    if(mFreePossession)
        os << "FreePossession\n";

    for(int32_t seatId : mPortalOff)
        os << "PortalOff\t" << seatId << "\n";

    for(const std::pair<int32_t, std::string>& block : mBlocked)
        os << "Block\t" << block.first << "\t" << block.second << "\n";

    for(const std::pair<const std::pair<std::string, std::string>, int64_t>& event : mEvents)
        os << "Event\t" << event.first.first << "\t" << event.first.second << "\t" << event.second << "\n";

    for(const std::pair<const std::string, std::string>& member : mPartyMembers)
        os << "Member\t" << member.first << "\t" << member.second << "\n";

    if(mTimeLimitSeconds != TIME_LIMIT_NOT_SET)
        os << "TimeLimit\t" << mTimeLimitSeconds << "\n";

    if(mCountdownSeconds != COUNTDOWN_NOT_SET)
        os << "Countdown\t" << mCountdownSeconds << "\n";

    if(mWaveCountdownSeconds != COUNTDOWN_NOT_SET)
        os << "WaveCountdown\t" << mWaveCountdownSeconds << "\n";

    if(mSlapLimit >= 0)
        os << "SlapLimit\t" << mSlapLimit << "\n";

    for(const std::pair<const int32_t, int64_t>& slaps : mSlaps)
        os << "Slaps\t" << slaps.first << "\t" << slaps.second << "\n";

    for(const std::pair<const std::string, LevelScriptOrder>& order : mOrders)
    {
        os << "Order\t" << order.first << "\t" << order.second.mJob << "\t" << order.second.mSeatId << "\t"
           << order.second.mIndex << "\t";
        writeWaypoints(os, order.second.mWaypoints);
        os << "\n";
    }
    for(const std::string& carrier : mStoneCarriers)
    {
        os << "Stone\t" << carrier;
        int32_t x;
        int32_t y;
        if(getStoneCarrierTile(carrier, x, y))
            os << "\t" << x << "\t" << y;
        os << "\n";
    }

    for(const LevelScriptRegion& region : mRegions)
    {
        os << "Region\t" << region.mName << "\t" << region.mX1 << "\t" << region.mY1
           << "\t" << region.mX2 << "\t" << region.mY2 << "\n";
    }

    for(const std::pair<const int32_t, LevelScriptRegion>& bossRoom : mBossRooms)
    {
        os << "BossRoom\t" << bossRoom.first << "\t" << bossRoom.second.mX1 << "\t" << bossRoom.second.mY1
           << "\t" << bossRoom.second.mX2 << "\t" << bossRoom.second.mY2;
        // Variant A keeps the line of wing 2 unchanged; the variant shared names itself
        if(isBossRoomShared(bossRoom.first))
            os << "\tshared";
        os << "\n";
    }

    for(const std::pair<const std::string, int32_t>& guard : mGuards)
        os << "Guard\t" << guard.first << "\t" << guard.second << "\n";

    for(const std::pair<const int32_t, std::set<std::string> >& seat : mBagsFound)
    {
        for(const std::string& bagName : seat.second)
            os << "BagFound\t" << seat.first << "\t" << bagName << "\n";
    }

    for(const std::pair<const int32_t, std::set<std::string> >& seat : mChestsCracked)
    {
        for(const std::string& chestName : seat.second)
            os << "ChestCracked\t" << seat.first << "\t" << chestName << "\n";
    }

    for(const std::pair<const int32_t, LevelScriptTutorialState>& tutorial : mTutorialStates)
    {
        const LevelScriptTutorialState& state = tutorial.second;
        os << "Tutorial\t" << tutorial.first << "\t" << (state.mShown ? 1 : 0) << "\t" << state.mStep << "\t"
           << state.mTotal << "\t" << (state.mDone ? 1 : 0) << "\t" << (state.mContinue ? 1 : 0) << "\t" << (state.mGlow.empty() ? "-" : state.mGlow)
           << "\t" << (state.mArrow ? 1 : 0) << "\t" << state.mArrowX << "\t" << state.mArrowY << "\t"
           << (state.mHintId.empty() ? "-" : state.mHintId) << "\t" << (state.mVoice.empty() ? "-" : state.mVoice)
           << "\t" << (state.mText.empty() ? "-" : state.mText) << "\n";
        // The area to mark has its own line, so that a Tutorial line keeps the form older saves have
        if(state.mArea)
            os << "TutorialArea\t" << tutorial.first << "\t" << state.mAreaX1 << "\t" << state.mAreaY1 << "\t"
               << state.mAreaX2 << "\t" << state.mAreaY2 << "\n";
    }

    for(const LevelScriptTrigger& trigger : mTriggers)
    {
        os << "[Trigger]\n";
        os << "Name\t" << trigger.mName << "\n";
        if(trigger.mRepeat)
            os << "Mode\trepeat\t" << trigger.mCooldownSeconds << "\n";
        else
            os << "Mode\tonce\n";

        for(const LevelScriptCondition& cond : trigger.mConditions)
            writeCondition(os, cond);

        for(const LevelScriptAction& action : trigger.mActions)
            writeAction(os, action);

        if(trigger.mTimesFired > 0)
            os << "State\t" << trigger.mTimesFired << "\t" << trigger.mLastFiredTurn << "\n";

        os << "[/Trigger]\n";
    }
    os << "[/Triggers]\n";
}

//! \brief Resets definitions and all saved runtime state, including identified objectives.
void LevelScript::clear()
{
    mObjectiveStates.clear();
    mVictoryRequests.clear();
    mCrossingProgress.clear();
    mHasCrossingObservers = false;
    mHasShotObservers = false;
    mFatalShots.clear();
    mSpawnObservations.clear();
    mMinedGold.clear();
    mCreatureDeathTiles.clear();
    mTriggers.clear();
    mFlags.clear();
    mTimers.clear();
    mEvents.clear();
    mPortalOff.clear();
    mFreePossession = false;
    mBlocked.clear();
    mPartyMembers.clear();
    mWatched.clear();
    mWatchedValid = false;
    mRegions.clear();
    mBossRooms.clear();
    mSharedBossRooms.clear();
    mGuards.clear();
    mTimeLimitSeconds = TIME_LIMIT_NOT_SET;
    mCountdownSeconds = COUNTDOWN_NOT_SET;
    mWaveCountdownSeconds = COUNTDOWN_NOT_SET;
    mOrders.clear();
    mSlaps.clear();
    mSlapLimit = -1;
    mStoneCarriers.clear();
    mStoneCarrierTiles.clear();
    mBagsFound.clear();
    mChestsCracked.clear();
    mTutorialStates.clear();
    mTutorialSent.clear();
}

bool LevelScript::isBoulderHole(int32_t x, int32_t y) const
{
    for(const LevelScriptTrigger& trigger : mTriggers)
    {
        for(const LevelScriptCondition& cond : trigger.mConditions)
        {
            if(cond.mType != LevelScriptConditionType::boulderInRegion)
                continue;

            const LevelScriptRegion* region = getRegion(cond.mName);
            if((region != nullptr) && region->contains(x, y))
                return true;
        }
    }
    return false;
}

void LevelScript::addStoneCarrier(const std::string& creatureName)
{
    mStoneCarriers.insert(creatureName);
}

void LevelScript::removeStoneCarrier(const std::string& creatureName)
{
    mStoneCarriers.erase(creatureName);
    mStoneCarrierTiles.erase(creatureName);
}

void LevelScript::setStoneCarrierTile(const std::string& creatureName, int32_t x, int32_t y)
{
    mStoneCarrierTiles[creatureName] = std::make_pair(x, y);
}

bool LevelScript::getStoneCarrierTile(const std::string& creatureName, int32_t& x, int32_t& y) const
{
    std::map<std::string, std::pair<int32_t, int32_t> >::const_iterator it = mStoneCarrierTiles.find(creatureName);
    if(it == mStoneCarrierTiles.end())
        return false;

    x = it->second.first;
    y = it->second.second;
    return true;
}

void LevelScript::rebaseTimeLimit(int64_t elapsedSeconds)
{
    if(mTimeLimitSeconds >= 0)
        mTimeLimitSeconds = std::max<int64_t>(0, mTimeLimitSeconds - elapsedSeconds);

    if(mCountdownSeconds >= 0)
        mCountdownSeconds = std::max<int64_t>(0, mCountdownSeconds - elapsedSeconds);

    if(mWaveCountdownSeconds >= 0)
        mWaveCountdownSeconds = std::max<int64_t>(0, mWaveCountdownSeconds - elapsedSeconds);
}

bool LevelScriptRegion::contains(int32_t x, int32_t y) const
{
    return (x >= std::min(mX1, mX2)) && (x <= std::max(mX1, mX2)) &&
           (y >= std::min(mY1, mY2)) && (y <= std::max(mY1, mY2));
}

const LevelScriptRegion* LevelScript::getRegion(const std::string& name) const
{
    for(const LevelScriptRegion& region : mRegions)
    {
        if(region.mName == name)
            return &region;
    }
    return nullptr;
}

void LevelScript::setRegion(const LevelScriptRegion& region)
{
    for(LevelScriptRegion& other : mRegions)
    {
        if(other.mName == region.mName)
        {
            other = region;
            return;
        }
    }
    mRegions.push_back(region);
}

bool LevelScript::removeRegion(const std::string& name)
{
    for(std::vector<LevelScriptRegion>::iterator it = mRegions.begin(); it != mRegions.end(); ++it)
    {
        if(it->mName == name)
        {
            mRegions.erase(it);
            return true;
        }
    }
    return false;
}

std::string LevelScript::getRegionNameAt(int32_t x, int32_t y) const
{
    for(const LevelScriptRegion& region : mRegions)
    {
        if(region.contains(x, y))
            return region.mName;
    }
    return std::string();
}

std::string LevelScript::getFreeRegionName() const
{
    for(uint32_t number = 1; ; ++number)
    {
        std::ostringstream name;
        name << "Region" << number;
        if(getRegion(name.str()) == nullptr)
            return name.str();
    }
}

void LevelScript::setRegions(const std::vector<LevelScriptRegion>& regions)
{
    mRegions = regions;
}

//! \brief Keeps the rectangle as the boss room of the seat and remembers its variant; the name of the region is not
//! used.
void LevelScript::setBossRoom(int32_t seatId, const LevelScriptRegion& area, bool shared)
{
    LevelScriptRegion room(std::string(), area.mX1, area.mY1, area.mX2, area.mY2);
    mBossRooms[seatId] = room;
    if(shared)
        mSharedBossRooms.insert(seatId);
    else
        mSharedBossRooms.erase(seatId);
}

//! \brief Only a seat with a boss room can have the variant shared.
bool LevelScript::isBossRoomShared(int32_t seatId) const
{
    return (mBossRooms.count(seatId) != 0) && (mSharedBossRooms.count(seatId) != 0);
}

//! \brief The first guard order of a creature decides the seat it guards for.
void LevelScript::registerGuard(const std::string& creatureName, int32_t seatId)
{
    if(creatureName.empty())
        return;

    mGuards.insert(std::make_pair(creatureName, seatId));
}

//! \brief Looks the boss room of the seat up.
const LevelScriptRegion* LevelScript::getBossRoom(int32_t seatId) const
{
    std::map<int32_t, LevelScriptRegion>::const_iterator it = mBossRooms.find(seatId);
    if(it == mBossRooms.end())
        return nullptr;
    return &it->second;
}

//! \brief The boss room comes first (a level with a boss in place of the heart), then the heart; a boss room of the
//! variant shared keeps the heart visible beside the boss, so a seat that has its heart gets the stone there.
bool LevelScript::getStoneHomeTile(int32_t seatId, bool hasHeart, int32_t heartX, int32_t heartY, int32_t& x,
    int32_t& y) const
{
    const LevelScriptRegion* bossRoom = getBossRoom(seatId);
    if((bossRoom != nullptr) && !(hasHeart && isBossRoomShared(seatId)))
    {
        x = (std::min(bossRoom->mX1, bossRoom->mX2) + std::max(bossRoom->mX1, bossRoom->mX2)) / 2;
        y = (std::min(bossRoom->mY1, bossRoom->mY2) + std::max(bossRoom->mY1, bossRoom->mY2)) / 2;
        return true;
    }
    if(!hasHeart)
        return false;
    x = heartX;
    y = heartY;
    return true;
}

//! \brief Matches the trap name or its kind (trap or door) against every word of the comma list.
bool levelScriptTrapMatches(const std::string& kinds, const std::string& trapName, bool isDoor)
{
    if(kinds == "any")
        return true;
    if(commaListHolds(kinds, trapName))
        return true;
    return isDoor ? commaListHolds(kinds, "door") : commaListHolds(kinds, "trap");
}

//! \brief Sorts the skill by the prefix of its name: trapDoor doors, trap traps (without the tools of the workshop),
//! room rooms and spell spells, then matches the name or the kind against every word of the comma list.
bool levelScriptSkillMatches(const std::string& kinds, const std::string& skillName)
{
    if(skillName.empty() || (skillName == "nullSkillType"))
        return false;
    if((kinds == "any") || commaListHolds(kinds, skillName))
        return true;
    if(startsWith(skillName, "trapDoor"))
        return commaListHolds(kinds, "door");
    if(startsWith(skillName, "trap"))
        return (skillName != "trapFineTools") && (skillName != "trapMasterTools") && commaListHolds(kinds, "trap");
    if(startsWith(skillName, "room"))
        return commaListHolds(kinds, "room");
    if(startsWith(skillName, "spell"))
        return commaListHolds(kinds, "spell");
    return false;
}

int64_t LevelScript::getFlag(const std::string& name) const
{
    std::map<std::string, int64_t>::const_iterator it = mFlags.find(name);
    if(it == mFlags.end())
        return 0;

    return it->second;
}

void LevelScript::setFlag(const std::string& name, int64_t value)
{
    mFlags[name] = value;
}

int64_t LevelScript::getTimerTurns(const std::string& name) const
{
    std::map<std::string, LevelScriptTimer>::const_iterator it = mTimers.find(name);
    if(it == mTimers.end())
        return 0;

    return it->second.mTurns;
}

void LevelScript::startTimer(const std::string& name, int64_t turns)
{
    LevelScriptTimer& timer = mTimers[name];
    timer.mRunning = true;
    timer.mTurns = turns;
}

void LevelScript::advanceTimers()
{
    for(std::pair<const std::string, LevelScriptTimer>& timer : mTimers)
    {
        if(timer.second.mRunning)
            ++timer.second.mTurns;
    }
}

//! \brief Uses the current jailer for captive creatures, otherwise their converted ownership.
bool levelScriptCreatureHeld(int32_t requestedSeat, int32_t creatureSeat, int32_t prisonSeat, bool alive)
{
    return alive && requestedSeat > 0 && (prisonSeat >= 0 ? prisonSeat : creatureSeat) == requestedSeat;
}

//! \brief A guard that is dead, gone, imprisoned or won over by another seat is driven out.
bool levelScriptGuardStands(bool exists, bool alive, bool imprisoned, int32_t seatNow, int32_t guardSeat)
{
    return exists && alive && !imprisoned && (seatNow == guardSeat);
}

bool levelScriptCompare(int64_t value, LevelScriptCompare op, int64_t reference)
{
    switch(op)
    {
        case LevelScriptCompare::atLeast:
            return value >= reference;
        case LevelScriptCompare::atMost:
            return value <= reference;
        case LevelScriptCompare::equal:
            return value == reference;
        case LevelScriptCompare::notEqual:
            return value != reference;
        case LevelScriptCompare::greater:
            return value > reference;
        case LevelScriptCompare::less:
            return value < reference;
    }
    return false;
}

const char* levelScriptCompareToken(LevelScriptCompare op)
{
    switch(op)
    {
        case LevelScriptCompare::atLeast:
            return ">=";
        case LevelScriptCompare::atMost:
            return "<=";
        case LevelScriptCompare::equal:
            return "==";
        case LevelScriptCompare::notEqual:
            return "!=";
        case LevelScriptCompare::greater:
            return ">";
        case LevelScriptCompare::less:
            return "<";
    }
    return "==";
}

bool levelScriptParseCompare(const std::string& token, LevelScriptCompare& op)
{
    static const LevelScriptCompare all[] = {
        LevelScriptCompare::atLeast, LevelScriptCompare::atMost, LevelScriptCompare::equal,
        LevelScriptCompare::notEqual, LevelScriptCompare::greater, LevelScriptCompare::less};
    for(LevelScriptCompare candidate : all)
    {
        if(token == levelScriptCompareToken(candidate))
        {
            op = candidate;
            return true;
        }
    }
    return false;
}

//! \brief Counts an event for every watched tag it belongs to; creature events, crossings, regional attacks,
//! projectile kills and the seat events of the tutorial and campaign conditions (camera, menu, continued, ate,
//! trapfired, brewed) all register their tag (creature name or "Seat<n>") as watched so they are really recorded.
void LevelScript::recordEvent(const std::string& creatureName, const std::string& eventName)
{
    if(!mWatchedValid)
    {
        mWatched.clear();
        for(const LevelScriptTrigger& trigger : mTriggers)
        {
            for(const LevelScriptCondition& cond : trigger.mConditions)
            {
                if(cond.mType == LevelScriptConditionType::creatureEvent ||
                   cond.mType == LevelScriptConditionType::shotKilled)
                    mWatched.insert(cond.mName);
                else if(cond.mType == LevelScriptConditionType::crossedRegion ||
                        cond.mType == LevelScriptConditionType::attackedRegion ||
                        cond.mType == LevelScriptConditionType::cameraUsed ||
                        cond.mType == LevelScriptConditionType::menuOpened ||
                        cond.mType == LevelScriptConditionType::tutorialContinued ||
                        cond.mType == LevelScriptConditionType::creaturesAte ||
                        cond.mType == LevelScriptConditionType::trapFired ||
                        cond.mType == LevelScriptConditionType::potionsBrewed ||
                        cond.mType == LevelScriptConditionType::prisonSkeletons ||
                        cond.mType == LevelScriptConditionType::ectoplasmPressed ||
                        cond.mType == LevelScriptConditionType::ectoplasmStolen ||
                        cond.mType == LevelScriptConditionType::ectoplasmCarriedOff ||
                        cond.mType == LevelScriptConditionType::prisonersTurned)
                    mWatched.insert(seatTag(cond.mSeatId));
            }
        }
        mWatchedValid = true;
    }

    if(mWatched.empty())
        return;

    if(mWatched.count(creatureName) > 0)
        ++mEvents[std::make_pair(creatureName, eventName)];

    std::map<std::string, std::string>::const_iterator member = mPartyMembers.find(creatureName);
    if((member != mPartyMembers.end()) && (mWatched.count(member->second) > 0))
        ++mEvents[std::make_pair(member->second, eventName)];
}

int64_t LevelScript::getEventCount(const std::string& tag, const std::string& eventName) const
{
    std::map<std::pair<std::string, std::string>, int64_t>::const_iterator it =
        mEvents.find(std::make_pair(tag, eventName));
    if(it == mEvents.end())
        return 0;

    return it->second;
}

void LevelScript::addPartyMember(const std::string& party, const std::string& creatureName)
{
    mPartyMembers[creatureName] = party;
}

void LevelScript::setOrder(const std::string& creatureName, const LevelScriptOrder& order)
{
    mOrders[creatureName] = order;
}

void LevelScript::clearOrder(const std::string& creatureName)
{
    mOrders.erase(creatureName);
}

const LevelScriptOrder* LevelScript::getOrder(const std::string& creatureName) const
{
    if(mOrders.empty())
        return nullptr;

    std::map<std::string, LevelScriptOrder>::const_iterator it = mOrders.find(creatureName);
    if(it == mOrders.end())
        return nullptr;

    return &it->second;
}

void LevelScript::advanceOrder(const std::string& creatureName)
{
    std::map<std::string, LevelScriptOrder>::iterator it = mOrders.find(creatureName);
    if(it == mOrders.end())
        return;

    LevelScriptOrder& order = it->second;
    if(order.mJob != "goto")
        return;

    ++order.mIndex;
    if(order.mIndex >= order.mWaypoints.size())
    {
        // The last waypoint is reached, the creature stays there
        order.mJob = "wait";
        order.mWaypoints.clear();
        order.mIndex = 0;
    }
}

std::vector<std::string> LevelScript::getPartyMemberNames(const std::string& party) const
{
    std::vector<std::string> names;
    for(const std::pair<const std::string, std::string>& member : mPartyMembers)
    {
        if(member.second == party)
            names.push_back(member.first);
    }
    return names;
}

bool LevelScript::registerSlap(int32_t seatId)
{
    int64_t& count = mSlaps[seatId];
    ++count;
    return (mSlapLimit < 0) || (count <= mSlapLimit);
}

int64_t LevelScript::getSlaps(int32_t seatId) const
{
    std::map<int32_t, int64_t>::const_iterator it = mSlaps.find(seatId);
    if(it == mSlaps.end())
        return 0;

    return it->second;
}

void LevelScript::setPortalOff(int32_t seatId, bool off)
{
    if(off)
        mPortalOff.insert(seatId);
    else
        mPortalOff.erase(seatId);
}

bool LevelScript::isPortalOff(int32_t seatId) const
{
    return mPortalOff.count(seatId) > 0;
}

void LevelScript::setCreatureBlocked(int32_t seatId, const std::string& className, bool blocked)
{
    if(blocked)
        mBlocked.insert(std::make_pair(seatId, className));
    else
        mBlocked.erase(std::make_pair(seatId, className));
}

bool LevelScript::isCreatureBlocked(int32_t seatId, const std::string& className) const
{
    return mBlocked.count(std::make_pair(seatId, className)) > 0;
}

//! \brief Reports a completed crossing using the existing saved event history.
bool LevelScript::wasRegionCrossed(int32_t seatId, const std::string& region,
    const std::string& direction, const std::string& afterTrigger) const
{
    return getEventCount("Seat" + std::to_string(seatId),
        "crossed:" + region + ":" + direction + ":" + afterTrigger) > 0;
}

//! \brief Removes unfinished movement belonging to a creature instance before its name can be reused.
void LevelScript::clearCreatureCrossings(const std::string& creature)
{
    std::vector<LevelScriptCrossingProgress>::iterator it = mCrossingProgress.begin();
    while(it != mCrossingProgress.end())
    {
        if(it->mCreature == creature)
            it = mCrossingProgress.erase(it);
        else
            ++it;
    }
}

//! \brief Follows an actual walked path across entry, interior and opposite exit using the same creature.
void LevelScript::observeCrossingStep(const std::string& creature, int32_t seatId,
    int32_t fromX, int32_t fromY, int32_t toX, int32_t toY)
{
    if(!mHasCrossingObservers || (fromX == toX && fromY == toY))
        return;
    std::set<std::string> observed;
    for(const LevelScriptTrigger& trigger : mTriggers)
    {
        for(const LevelScriptCondition& condition : trigger.mConditions)
        {
            if(condition.mType != LevelScriptConditionType::crossedRegion || condition.mSeatId != seatId ||
               wasRegionCrossed(seatId, condition.mName, condition.mName2, condition.mAfterTrigger))
                continue;
            const std::string key = condition.mName + "\t" + condition.mName2 + "\t" + condition.mAfterTrigger;
            if(!observed.insert(key).second)
                continue;
            const LevelScriptRegion* region = getRegion(condition.mName);
            if(region == nullptr)
                continue;
            if(!condition.mAfterTrigger.empty())
            {
                std::vector<LevelScriptTrigger>::const_iterator required = mTriggers.begin();
                while(required != mTriggers.end() && required->mName != condition.mAfterTrigger)
                    ++required;
                if(required == mTriggers.end() || required->mTimesFired == 0)
                    continue;
            }
            std::vector<LevelScriptCrossingProgress>::iterator candidate = mCrossingProgress.begin();
            while(candidate != mCrossingProgress.end() &&
                  !(candidate->mCreature == creature && candidate->mSeatId == seatId &&
                    candidate->mRegion == condition.mName && candidate->mDirection == condition.mName2 &&
                    candidate->mAfterTrigger == condition.mAfterTrigger))
                ++candidate;
            if(std::abs(toX - fromX) > 1 || std::abs(toY - fromY) > 1)
            {
                if(candidate != mCrossingProgress.end())
                    mCrossingProgress.erase(candidate);
                continue;
            }
            const bool vertical = condition.mName2 == "north" || condition.mName2 == "south";
            const bool descending = condition.mName2 == "north" || condition.mName2 == "west";
            const int32_t low = vertical ? std::min(region->mY1, region->mY2) : std::min(region->mX1, region->mX2);
            const int32_t high = vertical ? std::max(region->mY1, region->mY2) : std::max(region->mX1, region->mX2);
            const int32_t before = vertical ? fromY : fromX;
            const int32_t after = vertical ? toY : toX;
            const bool inside = region->contains(toX, toY);
            if(candidate != mCrossingProgress.end())
            {
                if(candidate->mX != fromX || candidate->mY != fromY)
                {
                    mCrossingProgress.erase(candidate);
                    continue;
                }
                if(inside)
                {
                    candidate->mX = toX;
                    candidate->mY = toY;
                    continue;
                }
                if((descending && before == low && after == low - 1) ||
                   (!descending && before == high && after == high + 1))
                    recordEvent("Seat" + std::to_string(seatId),
                        "crossed:" + condition.mName + ":" + condition.mName2 + ":" + condition.mAfterTrigger);
                mCrossingProgress.erase(candidate);
            }
            else if(inside && ((descending && before == high + 1 && after == high) ||
                              (!descending && before == low - 1 && after == low)))
            {
                LevelScriptCrossingProgress progress;
                progress.mCreature = creature;
                progress.mSeatId = seatId;
                progress.mRegion = condition.mName;
                progress.mDirection = condition.mName2;
                progress.mAfterTrigger = condition.mAfterTrigger;
                progress.mX = toX;
                progress.mY = toY;
                mCrossingProgress.push_back(progress);
            }
        }
    }
}

//! \brief Uses existing saved event history for a seat-specific regional attack.
bool LevelScript::wasRegionAttacked(int32_t attackingSeat, int32_t targetSeat, const std::string& region) const
{
    return getEventCount("Seat" + std::to_string(attackingSeat),
        "attackedregion:" + std::to_string(targetSeat) + ":" + region) > 0;
}

//! \brief Observes a real positive hostile hit without substituting visits or attacks by other seats.
void LevelScript::observeRegionAttack(int32_t attackingSeat, int32_t targetSeat, int32_t x, int32_t y)
{
    for(const LevelScriptTrigger& trigger : mTriggers)
    {
        for(const LevelScriptCondition& condition : trigger.mConditions)
        {
            if(condition.mType != LevelScriptConditionType::attackedRegion || condition.mSeatId != attackingSeat ||
               condition.mNumber != targetSeat || wasRegionAttacked(attackingSeat, targetSeat, condition.mName))
                continue;
            const LevelScriptRegion* region = getRegion(condition.mName);
            if(region != nullptr && region->contains(x, y))
                recordEvent("Seat" + std::to_string(attackingSeat),
                    "attackedregion:" + std::to_string(targetSeat) + ":" + condition.mName);
        }
    }
}

//! \brief Retains only an explicitly watched target and a matching projectile seat until death.
void LevelScript::observeFatalShot(const std::string& creature, int32_t attackingSeat)
{
    clearFatalShot(creature);
    if(!mHasShotObservers || attackingSeat < 1)
        return;
    for(const LevelScriptTrigger& trigger : mTriggers)
        for(const LevelScriptCondition& condition : trigger.mConditions)
            if(condition.mType == LevelScriptConditionType::shotKilled && condition.mName == creature &&
               condition.mSeatId == attackingSeat)
            {
                mFatalShots[creature] = attackingSeat;
                return;
            }
}

//! \brief Recovery and fresh instances cannot inherit a previous lethal shot.
void LevelScript::clearFatalShot(const std::string& creature)
{
    mFatalShots.erase(creature);
}

//! \brief An actual killed event consumes its pending projectile source exactly once.
void LevelScript::completeShotKill(const std::string& creature)
{
    const std::map<std::string, int32_t>::iterator shot = mFatalShots.find(creature);
    if(shot == mFatalShots.end())
        return;
    recordEvent(creature, "shotkilled:" + std::to_string(shot->second));
    mFatalShots.erase(shot);
}

//! \brief Returns saved actual projectile death history rather than a knockout or hit count.
bool LevelScript::wasShotKilled(int32_t attackingSeat, const std::string& creature) const
{
    return getEventCount(creature, "shotkilled:" + std::to_string(attackingSeat)) > 0;
}

//! \brief Compares every field the tutorial window shows, the area to mark included.
bool LevelScriptTutorialState::operator==(const LevelScriptTutorialState& other) const
{
    return (mShown == other.mShown) && (mStep == other.mStep) && (mTotal == other.mTotal) && (mDone == other.mDone) &&
        (mContinue == other.mContinue) && (mHintId == other.mHintId) && (mVoice == other.mVoice) &&
        (mText == other.mText) && (mGlow == other.mGlow) && (mArrow == other.mArrow) &&
        (mArrowX == other.mArrowX) && (mArrowY == other.mArrowY) && (mArea == other.mArea) &&
        (mAreaX1 == other.mAreaX1) && (mAreaY1 == other.mAreaY1) && (mAreaX2 == other.mAreaX2) &&
        (mAreaY2 == other.mAreaY2);
}

//! \brief Counts the event under the tag of the seat; recordEvent drops it when no condition watches the tag.
void LevelScript::recordSeatEvent(int32_t seatId, const std::string& eventName)
{
    recordEvent(seatTag(seatId), eventName);
}

//! \brief Builds "Seat<seatId>", the tag of the cast, crossing, attack and tutorial events of a seat.
std::string LevelScript::seatTag(int32_t seatId)
{
    return "Seat" + std::to_string(seatId);
}

//! \brief Accepts only the input events a client reports for its player, so a client cannot fake other events.
bool LevelScript::isPlayerInputEvent(const std::string& eventName)
{
    if((eventName == "camera:moved") || (eventName == "camera:zoomed") || (eventName == "camera:turned"))
        return true;

    const std::string menuPrefix = "menu:";
    if(eventName.compare(0, menuPrefix.size(), menuPrefix) == 0)
    {
        const std::string name = eventName.substr(menuPrefix.size());
        if(name.empty())
            return false;
        for(char letter : name)
        {
            if((letter < 'a') || (letter > 'z'))
                return false;
        }
        return true;
    }

    const std::string continuePrefix = "continue:";
    if(eventName.compare(0, continuePrefix.size(), continuePrefix) == 0)
    {
        const std::string id = eventName.substr(continuePrefix.size());
        if(id.empty())
            return false;
        for(char letter : id)
        {
            const bool idLetter = ((letter >= 'a') && (letter <= 'z')) || ((letter >= 'A') && (letter <= 'Z')) ||
                ((letter >= '0') && (letter <= '9')) || (letter == '.') || (letter == '_') || (letter == '-');
            if(!idLetter)
                return false;
        }
        return true;
    }
    return false;
}

//! \brief Keeps the name of the bag once per seat, so a bag taken again does not count twice.
void LevelScript::observeBagFound(int32_t seatId, const std::string& bagName)
{
    if((seatId < 0) || bagName.empty())
        return;
    mBagsFound[seatId].insert(bagName);
}

//! \brief Looks the bag up among the bags the seat took; "any" asks for one of them.
bool LevelScript::isBagFound(int32_t seatId, const std::string& bagName) const
{
    std::map<int32_t, std::set<std::string> >::const_iterator seat = mBagsFound.find(seatId);
    if(seat == mBagsFound.end())
        return false;
    if(bagName == "any")
        return !seat->second.empty();
    return seat->second.count(bagName) > 0;
}

//! \brief Keeps the name of the chest once per seat; a chest is opened only once anyway.
void LevelScript::observeChestCracked(int32_t seatId, const std::string& chestName)
{
    if((seatId < 0) || chestName.empty())
        return;
    mChestsCracked[seatId].insert(chestName);
}

//! \brief Looks the chest up among the chests the Workshops of the seat opened; "any" asks for one of them.
bool LevelScript::isChestCracked(int32_t seatId, const std::string& chestName) const
{
    std::map<int32_t, std::set<std::string> >::const_iterator seat = mChestsCracked.find(seatId);
    if(seat == mChestsCracked.end())
        return false;
    if(chestName == "any")
        return !seat->second.empty();
    return seat->second.count(chestName) > 0;
}

//! \brief No chest remains, the seat opened one and no other seat opened a chest the seat did not.
bool LevelScript::areAllChestsCracked(int32_t seatId, uint32_t remainingChests) const
{
    if(remainingChests > 0)
        return false;
    std::map<int32_t, std::set<std::string> >::const_iterator seat = mChestsCracked.find(seatId);
    if((seat == mChestsCracked.end()) || seat->second.empty())
        return false;
    for(const std::pair<const int32_t, std::set<std::string> >& other : mChestsCracked)
    {
        for(const std::string& chestName : other.second)
        {
            if(seat->second.count(chestName) == 0)
                return false;
        }
    }
    return true;
}
//! \brief Returns the saved window of the seat or a closed one.
LevelScriptTutorialState LevelScript::getTutorialState(int32_t seatId) const
{
    std::map<int32_t, LevelScriptTutorialState>::const_iterator it = mTutorialStates.find(seatId);
    if(it == mTutorialStates.end())
        return LevelScriptTutorialState();
    return it->second;
}

//! \brief Stores the window; only a real change has to be sent again.
void LevelScript::setTutorialState(int32_t seatId, const LevelScriptTutorialState& state)
{
    std::map<int32_t, LevelScriptTutorialState>::iterator it = mTutorialStates.find(seatId);
    if((it != mTutorialStates.end()) && (it->second == state))
        return;
    mTutorialStates[seatId] = state;
    mTutorialSent.erase(seatId);
}

//! \brief Lists the seats with a window that their player has not got yet.
std::vector<int32_t> LevelScript::getUnsentTutorialSeats() const
{
    std::vector<int32_t> seats;
    for(const std::pair<const int32_t, LevelScriptTutorialState>& tutorial : mTutorialStates)
    {
        if(mTutorialSent.count(tutorial.first) == 0)
            seats.push_back(tutorial.first);
    }
    return seats;
}

//! \brief Remembers that the window of the seat went to its player.
void LevelScript::markTutorialSent(int32_t seatId)
{
    mTutorialSent.insert(seatId);
}

//! \brief Reads "Tutorial <seatId> <shown> <step> <total> <done> <continue> <glow|-> <arrow> <x> <y> <hintId|-> <voice|->
//! <text>"; the text is the rest of the line ("-" for none).
bool LevelScript::importTutorialLine(const std::string& line, const std::vector<std::string>& t)
{
    static const uint32_t TEXT_TOKEN = 13;
    if(t.size() <= TEXT_TOKEN)
        return false;

    int32_t seatId = -1;
    int64_t shown = 0;
    int64_t done = 0;
    int64_t continueButton = 0;
    int64_t arrow = 0;
    LevelScriptTutorialState state;
    if(!parseNonnegativeInt32(t[1], seatId) || !parseInt(t[2], shown) || !parseInt(t[3], state.mStep) ||
       !parseInt(t[4], state.mTotal) || !parseInt(t[5], done) || !parseInt(t[6], continueButton) ||
       !parseInt(t[8], arrow) || !parseNonnegativeInt32(t[9], state.mArrowX) ||
       !parseNonnegativeInt32(t[10], state.mArrowY) || ((shown != 0) && (shown != 1)) || ((done != 0) && (done != 1)) ||
       ((continueButton != 0) && (continueButton != 1)) || ((arrow != 0) && (arrow != 1)) || (state.mStep < 0) ||
       (state.mTotal < state.mStep))
        return false;

    state.mShown = (shown == 1);
    state.mDone = (done == 1);
    state.mContinue = (continueButton == 1);
    state.mArrow = (arrow == 1);
    state.mGlow = (t[7] == "-") ? std::string() : t[7];
    state.mHintId = (t[11] == "-") ? std::string() : t[11];
    state.mVoice = (t[12] == "-") ? std::string() : t[12];
    state.mText = restOfLine(line, TEXT_TOKEN);
    if(state.mText == "-")
        state.mText.clear();
    mTutorialStates[seatId] = state;
    return true;
}

//! \brief Reads "TutorialArea <seatId> <x1> <y1> <x2> <y2>" into the window of the seat that its Tutorial line set
//! before; the corners are not negative and x1 <= x2, y1 <= y2.
bool LevelScript::importTutorialAreaLine(const std::vector<std::string>& t)
{
    int32_t seatId = -1;
    int32_t x1 = 0;
    int32_t y1 = 0;
    int32_t x2 = 0;
    int32_t y2 = 0;
    if((t.size() != 6) || !parseNonnegativeInt32(t[1], seatId) || !parseNonnegativeInt32(t[2], x1) ||
       !parseNonnegativeInt32(t[3], y1) || !parseNonnegativeInt32(t[4], x2) || !parseNonnegativeInt32(t[5], y2) ||
       (x1 > x2) || (y1 > y2))
        return false;
    std::map<int32_t, LevelScriptTutorialState>::iterator it = mTutorialStates.find(seatId);
    if(it == mTutorialStates.end())
        return false;
    it->second.mArea = true;
    it->second.mAreaX1 = x1;
    it->second.mAreaY1 = y1;
    it->second.mAreaX2 = x2;
    it->second.mAreaY2 = y2;
    return true;
}