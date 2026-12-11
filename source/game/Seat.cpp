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

#include "game/Seat.h"
#include "game/CampaignLevelRules.h"
#include "ODApplication.h"

#include "ai/KeeperAIType.h"
#include "ai/AiSaveFormat.h"
#include "ai/BaseAI.h"
#include "ai/AiMind.h"
#include "spells/SpellManager.h"
#include "entities/Building.h"
#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "creatureaction/CreatureActionSearchDirtToClean.h"
#include "entities/DirtPileEntity.h"
#include "entities/GameEntityType.h"
#include "entities/GiftBoxEntity.h"
#include "entities/Tile.h"
#include "game/Player.h"
#include "game/Skill.h"
#include "game/SkillManager.h"
#include "game/SkillType.h"
#include "gamemap/GameMap.h"
#include "gamemap/LevelScript.h"
#include "gamemap/DraggableTileContainer.h"
#include "giftboxes/GiftBoxBonus.h"
#include "goals/Goal.h"
#include "network/ODServer.h"
#include "network/ServerNotification.h"
#include "render/RenderManager.h"
#include "rooms/Room.h"
#include "rooms/RoomManager.h"
#include "rooms/RoomType.h"
#include "rooms/RoomTavern.h"
#include "rooms/RoomSpa.h"
#include "rooms/RoomCasino.h"
#include "sound/SoundEffectsManager.h"
#include "spawnconditions/SpawnCondition.h"
#include "traps/Trap.h"
#include "traps/TrapManager.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/NameAliases.h"
#include "utils/Random.h"
#include "utils/EdgePlaces.h"
#include "utils/Translation.h"

#include <algorithm>
#include <limits>
#include <iomanip>
#include <cmath>
#include <istream>
#include <ostream>

//! \brief Highest research level of a skill
static const int RESEARCH_LEVEL_MAX = 3;
//! \brief The research level that needs half of the entries of its tab at level 1
static const int RESEARCH_LEVEL_SECOND = 2;

const std::string Seat::PLAYER_TYPE_HUMAN = "Human";
const std::string Seat::PLAYER_TYPE_AI = "AI";
const std::string Seat::PLAYER_TYPE_INACTIVE = "Inactive";
const std::string Seat::PLAYER_TYPE_CHOICE = "Choice";
const std::string Seat::PLAYER_FACTION_CHOICE = "Choice";

const int32_t Seat::PLAYER_TYPE_INACTIVE_ID = 0;
const int32_t Seat::PLAYER_ID_HUMAN_MIN = static_cast<int32_t>(KeeperAIType::nbAI) + Seat::PLAYER_TYPE_INACTIVE_ID + 1;


TileStateNotified::TileStateNotified():
    mTileVisual(TileVisual::nullTileVisual),
    mSeatIdOwner(-1),
    mMarkedForDigging(false),
    mVisionTurnLast(false),
    mVisionTurnCurrent(false),
    mOwnCreatureSightAgeTurns(-1),
    mEnemyFogNotified(false),
    mBuilding(nullptr)
{
}


//! \brief Creates seat state with its merchant margin from the shared room settings.
Seat::Seat(GameMap* gameMap) :
    mGameMap(gameMap),
    mPlayer(nullptr),
    mTavernPayer(TavernPayer::keeper),
    mSpaPayer(SpaPayer::keeper),
    mCasinoPayout(CasinoPayout::smiles),
    mTavernPayerSet(false),
    mSpaPayerSet(false),
    mCasinoPayoutSet(false),
    mGoldMined(0),
    mAutoWorkerTimer(0.0),
    mManaShortageSeconds(0.0),
    mManaOneOffPending(0.0),
    mWorkerPopCountdown(-1.0),
    mHeartDefenceActive(false),
    mHeartDefenceHeartDamaged(false),
    mHeartAttackedByHeroes(false),
    mMusicThreatSent(0),
    mDefaultWorkerClass(nullptr),
    mTeamIndex(0),
    mIsDebuggingVision(false),
    mIsMapRevealed(false),
    mSkillPoints(0),
    mSkillPointsRemainder(0.0),
    mCurrentSkill(nullptr),
    mGuiSkillNeedsRefresh(false),
    mConfigPlayerId(-1),
    mConfigTeamId(-1),
    mConfigFactionIndex(-1),
    mKoCreatures(true)
{
    mMerchantMargin = ConfigManager::getSingleton().getRoomConfigInt32("MerchantMarginDefault");
}

//! \brief Resolves the beer default from the actual player, including seats configured as Choice.
TavernPayer Seat::getTavernPayer() const
{
    if(mTavernPayerSet)
        return mTavernPayer;
    return (getPlayer() != nullptr && !getPlayer()->getIsHuman()) ? TavernPayer::creature : TavernPayer::keeper;
}

//! \brief Changes the shared beer payer and makes it authoritative over legacy room values.
void Seat::setTavernPayer(TavernPayer payer)
{
    mTavernPayer = payer;
    mTavernPayerSet = true;
}

//! \brief Seeds the keeper from the first imported tavern, including one without a payer line.
void Seat::loadLegacyTavernPayer(TavernPayer payer)
{
    if(!mTavernPayerSet)
        setTavernPayer(payer);
}

//! \brief Resolves the bath default from the actual player, including seats configured as Choice.
SpaPayer Seat::getSpaPayer() const
{
    if(mSpaPayerSet)
        return mSpaPayer;
    return (getPlayer() != nullptr && !getPlayer()->getIsHuman()) ? SpaPayer::creature : SpaPayer::keeper;
}

//! \brief Changes the shared bath payer and makes it authoritative over legacy room values.
void Seat::setSpaPayer(SpaPayer payer)
{
    mSpaPayer = payer;
    mSpaPayerSet = true;
}

//! \brief Seeds the keeper from the first imported spa, including one without a payer line.
void Seat::loadLegacySpaPayer(SpaPayer payer)
{
    if(!mSpaPayerSet)
        setSpaPayer(payer);
}

//! \brief Returns smiles until this keeper has configured or loaded a payout.
CasinoPayout Seat::getCasinoPayout() const
{
    return mCasinoPayout;
}

//! \brief Changes the shared payout and makes it authoritative over legacy room values.
void Seat::setCasinoPayout(CasinoPayout payout)
{
    mCasinoPayout = payout;
    mCasinoPayoutSet = true;
}

//! \brief Seeds the keeper from the first imported casino, including one without a payout line.
void Seat::loadLegacyCasinoPayout(CasinoPayout payout)
{
    if(!mCasinoPayoutSet)
        setCasinoPayout(payout);
}

void Seat::addGoal(Goal* g)
{
    mUncompleteGoals.push_back(g);
}

unsigned int Seat::numUncompleteGoals()
{
    unsigned int tempUnsigned = mUncompleteGoals.size();

    return tempUnsigned;
}

Goal* Seat::getUncompleteGoal(unsigned int index)
{
    if (index >= mUncompleteGoals.size())
        return nullptr;

    return mUncompleteGoals[index];
}

void Seat::clearUncompleteGoals()
{
    mUncompleteGoals.clear();
}

void Seat::clearCompletedGoals()
{
    mCompletedGoals.clear();
}

unsigned int Seat::numCompletedGoals()
{
    return mCompletedGoals.size();
}

Goal* Seat::getCompletedGoal(unsigned int index)
{
    if (index >= mCompletedGoals.size())
        return nullptr;

    return mCompletedGoals[index];
}

unsigned int Seat::numFailedGoals()
{
    return mFailedGoals.size();
}

Goal* Seat::getFailedGoal(unsigned int index)
{
    if (index >= mFailedGoals.size())
        return nullptr;

    return mFailedGoals[index];
}

//! \brief Updates completed goal states without adding objective notifications.
unsigned int Seat::checkAllCompletedGoals()
{
    // Loop over the goals vector and move any goals that have been met to the completed goals vector.
    std::vector<Goal*>::iterator currentGoal = mCompletedGoals.begin();
    while (currentGoal != mCompletedGoals.end())
    {
        // Start by checking if this previously met goal has now been unmet.
        if ((*currentGoal)->isUnmet(*this, *mGameMap))
        {
            mUncompleteGoals.push_back(*currentGoal);

            currentGoal = mCompletedGoals.erase(currentGoal);

            //Signal that the list of goals has changed.
            mHasGoalsChanged = true;
        }
        else
        {
            // Next check to see if this previously met goal has now been failed.
            if ((*currentGoal)->isFailed(*this, *mGameMap))
            {
                mFailedGoals.push_back(*currentGoal);

                std::vector<Seat*> seats;
                seats.push_back(this);
                mGameMap->fireRelativeSound(seats, SoundRelativeKeeperStatements::GoalFailed);

                currentGoal = mCompletedGoals.erase(currentGoal);

                //Signal that the list of goals has changed.
                mHasGoalsChanged = true;
            }
            else
            {
                ++currentGoal;
            }
        }
    }

    return numCompletedGoals();
}

bool Seat::isAlliedSeat(const Seat *seat) const
{
    return getTeamId() == seat->getTeamId();
}

void Seat::recordCreatureKill(const Seat* victimSeat)
{
    if((victimSeat == nullptr) || isAlliedSeat(victimSeat))
        return;

    if(victimSeat->getFaction() == "Hero")
        ++mStatistics.mHeroesDestroyed;
    else
        ++mStatistics.mCreaturesKilled;
}

bool Seat::canOwnedCreatureBePickedUpBy(const Seat* seat) const
{
    // Note : if we want to allow players to pickup allied creatures, we can do that here.
    if(this == seat)
        return true;

    return false;
}

bool Seat::canOwnedTileBeClaimedBy(const Seat* seat) const
{
    if(getTeamId() != seat->getTeamId())
        return true;

    return false;
}

bool Seat::canOwnedCreatureUseRoomFrom(const Seat* seat) const
{
    if(this == seat)
        return true;

    return false;
}

bool Seat::canBuildingBeDestroyedBy(const Seat* seat) const
{
    if(this == seat)
        return true;

    return false;
}

void Seat::addAlliedSeat(Seat* seat)
{
    mAlliedSeats.push_back(seat);
}

void Seat::clearTilesWithVision()
{
    // AI seats keep the same vision bookkeeping as human ones (no client notification is sent for them)
    if(mPlayer == nullptr)
        return;

    for(std::pair<Tile* const ,TileStateNotified>& p: mTilesStates)
    {

        p.second.mVisionTurnLast = p.second.mVisionTurnCurrent;
        p.second.mVisionTurnCurrent = false;
        if(p.second.mOwnCreatureSightAgeTurns >= 0 &&
           p.second.mOwnCreatureSightAgeTurns < std::numeric_limits<int64_t>::max())
            ++p.second.mOwnCreatureSightAgeTurns;

    }
    for(std::pair<Tile* const ,TileStateNotified>& p: mDraggableTilesStates)
    {

        p.second.mVisionTurnLast = p.second.mVisionTurnCurrent;
        p.second.mVisionTurnCurrent = false;

    }

    
}

//! \brief Gives this seat vision on the given tiles for the given number of turns (server side).
//! \param tiles The tiles to reveal
//! \param turns For how many turns the tiles stay visible
void Seat::revealTiles(const std::vector<Tile*>& tiles, uint32_t turns)
{
    for(Tile* tile : tiles)
        mRevealedTiles.push_back(std::pair<Tile*, uint32_t>(tile, turns));
}

//! \brief Applies the vision granted by revealTiles and counts the remaining turns down.
void Seat::applyRevealedTiles()
{
    std::vector<std::pair<Tile*, uint32_t> >::iterator it = mRevealedTiles.begin();
    while(it != mRevealedTiles.end())
    {
        it->first->notifyVision(this);
        if(it->second <= 1)
            it = mRevealedTiles.erase(it);
        else
        {
            --it->second;
            ++it;
        }
    }
}

//! \brief Returns true if this seat has been notified about the given tile at least once (server side).
//! \param tile The tile to look up
bool Seat::hasSeenTile(Tile* tile)
{
    return getTileStateNotified(tile) != nullptr;
}

//! \brief Resets the own-creature sight age, excluding map reveals and allied sight.
void Seat::notifyOwnCreatureVision(Tile* tile)
{
    if(tile == nullptr || mPlayer == nullptr)
        return;
    mTilesStates[tile].mOwnCreatureSightAgeTurns = 0;
}

void Seat::notifyVisionOnTile(Tile* tile, NodeType nt)
{
    // AI seats record what they have seen too, so their knowledge of the map is limited to it
    if(mPlayer == nullptr)
        return;

    if(nt == NodeType::MTILES_NODE && !mTilesStates[tile].mVisionTurnCurrent &&
       mTilesStates[tile].mMarkedForDigging && !tile->isDiggable(this))
        mPlayer->markTilesForDigging(false, std::vector<Tile*>(1, tile), false);

    if( nt == NodeType::MTILES_NODE)
    {
        // Every first discovery starts a grace period; only own-creature sight resets it later.
        if(mTilesStates[tile].mOwnCreatureSightAgeTurns < 0)
            mTilesStates[tile].mOwnCreatureSightAgeTurns = 0;
        mTilesStates[tile].mVisionTurnCurrent =  true;
        mGameMap->everVisitedFlagPool[tile->getX()][tile->getY()][mId] = true;
    }
    else
    {
        mDraggableTilesStates[tile].mVisionTurnCurrent = true;
    }    
}


void Seat::clearVisionForGameMap(DraggableTileContainer* dtc)
{
    mDraggableTilesStates.clear();
}

void Seat::notifyTileClaimedByEnemy(Tile* tile)
{
    if(mPlayer == nullptr)
        return;
    if(!mPlayer->getIsHuman())
        return;

    std::map<Tile*,TileStateNotified>::iterator ii =  mTilesStates.find(tile);
    if(   ii != mTilesStates.end() )
    {
        // By default, we set the tile like if it was not claimed anymore
        ii->second.mSeatIdOwner = -1;
        ii->second.mTileVisual = TileVisual::dirtGround;
        ii->second.mVisionTurnCurrent = true;        

    }
    else
    {
        std::map<Tile*,TileStateNotified>::iterator jj =  mDraggableTilesStates.find(tile);
        if(   jj != mDraggableTilesStates.end() )
        {
            // By default, we set the tile like if it was not claimed anymore.
            // Through jj: ii is the end of the other map here, and writing through it was
            // reading past it.
            jj->second.mSeatIdOwner = -1;
            jj->second.mTileVisual = TileVisual::dirtGround;
            jj->second.mVisionTurnCurrent = true;
        }
        
    }   
}

const std::string Seat::getFactionFromLine(const std::string& line)
{
    const uint32_t indexFactionInLine = 3;
    std::vector<std::string> elems = Helper::split(line, '\t');
    if(elems.size() > indexFactionInLine)
        return elems[indexFactionInLine];

    OD_LOG_ERR("line=" + line);
    return std::string();
}

bool Seat::takeMana(double mana)
{
    if(mana > mMana)
        return false;

    mMana -= mana;
    mManaOneOffPending += mana;
    return true;
}

void Seat::addMana(double mana)
{
    double manaBefore = mMana;
    mMana += mana;
    if (mMana < 0.0)
        mMana = 0.0;
    // A one-off loss (possession death, conquest transfer) counts for the HUD like a spell cost
    if (mMana < manaBefore)
        mManaOneOffPending += manaBefore - mMana;
    double maxMana = ConfigManager::getSingleton().getMaxManaPerSeat();
    if (mMana > maxMana)
        mMana = maxMana;
}

bool Seat::sortForMapSave(Seat* s1, Seat* s2)
{
    return s1->mId < s2->mId;
}

void Seat::setPlayer(Player* player)
{
    if(mPlayer != nullptr)
    {
        OD_LOG_ERR("A player=" + mPlayer->getNick() + " already on seat id="
            + Helper::toString(getId()) + ", newNick=" + player->getNick());
    }

    mPlayer = player;
    player->mSeat = this;
}

//! \brief Returns this seat's last notified tile state without reading hidden current terrain.
const TileStateNotified* Seat::getKnownTileState(Tile* tile) const
{
    const std::map<Tile*, TileStateNotified>::const_iterator found = mTilesStates.find(tile);
    return found == mTilesStates.end() ? nullptr : &found->second;
}

//! \brief Returns whether this seat currently has vision on the tile.
bool Seat::hasVisionOnTile(Tile* tile)
{
    
    if(!mGameMap->isServerGameMap())
    {
        // On client side, we check only for the local player
        if(this != mGameMap->getLocalPlayer()->getSeat())
            return false;

        return tile->getLocalPlayerHasVision();
    }

    // Seats without a player have vision on every tile; AI seats see what their vision records say
    if(mPlayer == nullptr)
        return true;

    std::map<Tile*,TileStateNotified>::iterator ii =  mTilesStates.find(tile);
    if(   ii != mTilesStates.end() )
    {

        return ii->second.mVisionTurnCurrent;        

    }
    else
    {
        std::map<Tile*,TileStateNotified>::iterator jj =  mDraggableTilesStates.find(tile);
        if(   jj != mDraggableTilesStates.end() )
        {
            // Through jj: ii is the end of the other map here
            return jj->second.mVisionTurnCurrent;
        }
        
    }   

    // An AI seat has not seen an unrecorded tile when fog is enabled.
    if(!mPlayer->getIsHuman() && mGameMap->getIsFOWActivated())
        return false;

    // by default return true
    return true;
}

//! \brief Initializes a seat and restores cooldowns (spells and the hand cooldown of a campaign level), running reveals
//! and its saved tile knowledge.
void Seat::initSeat()
{
    if(getPlayer() == nullptr)
        return;

    for(const std::pair<SpellType, uint32_t>& entry : mSpellCooldownsLoaded)
        getPlayer()->setSpellCooldownTurns(entry.first, entry.second);
    mSpellCooldownsLoaded.clear();

    // The hand cooldown of a campaign level goes on with the seconds it had left
    if(mHandCooldownLoaded > 0.0)
        getPlayer()->setHandCooldownSeconds(mHandCooldownLoaded);
    mHandCooldownLoaded = 0.0;

    // A running reveal (Reveal Enemy, a tortured creature) goes on with the turns it had left
    for(const std::pair<std::pair<int, int>, uint32_t>& entry : mRevealedTilesLoaded)
    {
        Tile* tile = mGameMap->getTile(entry.first.first, entry.first.second);
        if((tile == nullptr) || (entry.second == 0))
        {
            OD_LOG_WRN("Ignored revealed tile x=" + Helper::toString(entry.first.first) + ", y=" +
                Helper::toString(entry.first.second) + " of seat id=" + Helper::toString(mId));
            continue;
        }
        mRevealedTiles.push_back(std::pair<Tile*, uint32_t>(tile, entry.second));
    }
    mRevealedTilesLoaded.clear();

    ConfigManager& config = ConfigManager::getSingleton();

    if(isRogueSeat())
    {
        std::string defaultWorkerClass = config.getRogueWorkerClass();
        mDefaultWorkerClass = mGameMap->getClassDescription(defaultWorkerClass);
        OD_ASSERT_TRUE_MSG(mDefaultWorkerClass != nullptr, "No valid default worker class for rogue seat: " + defaultWorkerClass);
        return;
    }

    // Spawn pool initialisation
    const std::vector<std::string>& pool = config.getFactionSpawnPool(mFaction);
    OD_ASSERT_TRUE_MSG(!pool.empty(), "Empty spawn pool seatId=" + Helper::toString(mId) + ", faction=" + mFaction);
    for(const std::string& defName : pool)
    {
        const CreatureDefinition* def = mGameMap->getClassDescription(defName);
        if(def == nullptr)
        {
            OD_LOG_ERR("defName=" + defName);
            continue;
        }

        mSpawnPool.push_back(std::pair<const CreatureDefinition*, bool>(def, false));
    }

    // Get the default worker class
    std::string defaultWorkerClass = config.getFactionWorkerClass(mFaction);
    mDefaultWorkerClass = mGameMap->getClassDescription(defaultWorkerClass);
    OD_ASSERT_TRUE_MSG(mDefaultWorkerClass != nullptr, "No valid default worker class for seatId=" + Helper::toString(mId) + ", faction: " + mFaction);

    // We use a temporary vector to allow the corresponding functions to check the vector validity
    // and reject its content if it is not valid
    std::vector<SkillType> skills = mSkillDone;
    // Every seat starts with the free level one skills, except in sandbox mode where the level gives what is present
    if(!mGameMap->isSandbox())
        addFreeLevelOneSkills(skills);
    mSkillDone.clear();
    setSkillsDone(skills);
    // Pending skills whose dependencies are neither done nor pending before them cannot be researched
    // (for example a level that lists a skill but not the skills it builds upon). They are left out
    // here, so that setSkillTree does not reject the whole list because of them
    std::vector<SkillType> pendingToCheck = mSkillPending;
    std::vector<SkillType> skillsDoneInTree = mSkillDone;
    skills.clear();
    bool progress = true;
    while(progress)
    {
        progress = false;
        for(std::vector<SkillType>::iterator it = pendingToCheck.begin(); it != pendingToCheck.end(); ++it)
        {
            const Skill* skill = SkillManager::getSkill(*it);
            if((skill != nullptr) && !isSkillDone(*it) && !skill->canBeSkilled(skillsDoneInTree, mSkillNotAllowed))
                continue;

            skills.push_back(*it);
            skillsDoneInTree.push_back(*it);
            pendingToCheck.erase(it);
            progress = true;
            break;
        }
    }
    for(SkillType skillType : pendingToCheck)
        OD_LOG_INF("Seat " + Helper::toString(mId) + ": pending skill " + Skills::toString(skillType) + " skipped, missing dependencies");

    mSkillPending.clear();
    setSkillTree(skills);

    // We restore the tiles if any
    if(!mTilesStateLoaded.empty())
    {
        std::vector<Tile*> tilesRefresh;
        std::vector<Tile*> tilesMark;

        for(std::pair<std::pair<int, int> const, TileStateNotified>& p : mTilesStateLoaded)
        {
            Tile* tile = mGameMap->getTile(p.first.first, p.first.second);
            if(tile == nullptr)
            {
                OD_LOG_ERR("tile=" + Tile::displayAsString(tile));
                continue;
            }

            // Legacy saves have no sight ages: give only previously discovered tiles one initial grace period.
            if(!mHasSavedOwnCreatureSightAges && (mId >= 0) &&
               (static_cast<size_t>(mId) < mGameMap->everVisitedFlagPool[tile->getX()][tile->getY()].size()) &&
               mGameMap->everVisitedFlagPool[tile->getX()][tile->getY()][mId])
                p.second.mOwnCreatureSightAgeTurns = 0;

            mTilesStates[tile].mOwnCreatureSightAgeTurns = p.second.mOwnCreatureSightAgeTurns;
            mTilesStates[tile].mSeatIdOwner = p.second.mSeatIdOwner;
            if(!getPlayer()->getIsHuman())
                mTilesStates[tile].mTileVisual = p.second.mTileVisual;

            // We check if the tile is marked
            if(p.second.mMarkedForDigging)
                tilesMark.push_back(tile);
            
            // Other tiles than goldFull, dirtFull and rockFull need to be notified to refresh
            switch(p.second.mTileVisual)
            {
                case TileVisual::nullTileVisual:
                case TileVisual::goldFull:
                case TileVisual::dirtFull:
                case TileVisual::rockFull:
                    break;
                default:
                    tilesRefresh.push_back(tile);
                    break;
            }
        }

        if(!tilesRefresh.empty() && getPlayer()->getIsHuman())
        {
            ServerNotification *serverNotification = new ServerNotification(
                ServerNotificationType::refreshTiles, getPlayer());
            uint32_t nbTiles = tilesRefresh.size();
            serverNotification->mPacket << nbTiles;
            serverNotification->mPacket << mGameMap->getNodeType();
            for(Tile* tile : tilesRefresh)
            {
                std::pair<int, int> tileCoords(tile->getX(), tile->getY());
                TileStateNotified& tileState = mTilesStateLoaded[tileCoords];

                mTilesStates[tile] = tileState;

                // Then, we export tile state to the client
                mGameMap->tileToPacket(serverNotification->mPacket, tile);
                tile->exportToPacketForUpdate(serverNotification->mPacket, this);
            }
            ODServer::getSingleton().queueServerNotification(serverNotification);
        }

        getPlayer()->markTilesForDigging(true, tilesMark, false);
    }

    // The marks beyond the map edge were restored with the saved marks; the client is told about them too
    if(getPlayer()->getIsHuman() && !mEdgeDigMarks.empty())
    {
        const std::vector<std::pair<int, int> > edgeMarks(mEdgeDigMarks.begin(), mEdgeDigMarks.end());
        getPlayer()->notifyEdgePlacesMarked(true, edgeMarks, false);
    }
    mHasSavedOwnCreatureSightAges = true;
}

void Seat::setMapSize(GameMap* gameMapPointer,int x, int y)
{
    if(mPlayer == nullptr)
        return;
    if(!mPlayer->getIsHuman())
        return;

    // By default, we know that rock (ground & full) will be set as rock full tiles,
    // gold (ground & full) will be set as gold full tiles,
    // other tiles will be set as dirt full tiles
    std::map<Tile*,TileStateNotified>& mTiles = (gameMapPointer->getNodeType() == NodeType::MTILES_NODE)? mTilesStates : mDraggableTilesStates ;
         
    
    for(int xxx = 0; xxx < x; ++xxx)
    {
        for(int yyy = 0; yyy < y; ++yyy)
        {
            Tile* tile = gameMapPointer->getTile(xxx, yyy);
            if(tile == nullptr)
                continue;

            if(tile->getType() == TileType::gold)
            {
                mTiles[tile].mTileVisual = TileVisual::goldFull;
                continue;
            }

            if(tile->getType() == TileType::rock)
            {
                mTiles[tile].mTileVisual = TileVisual::rockFull;
                continue;
            }

            mTiles[tile].mTileVisual = TileVisual::dirtFull;
        }
    }
}



//! \brief Updates pending goal states and their voice cues without objective notifications.
unsigned int Seat::checkAllGoals()
{
    // Loop over the goals vector and move any goals that have been met to the completed goals vector.
    std::vector<Goal*> goalsToAdd;
    std::vector<Goal*>::iterator currentGoal = mUncompleteGoals.begin();
    while (currentGoal != mUncompleteGoals.end())
    {
        Goal* goal = *currentGoal;
        // Start by checking if the goal has been met by this seat.
        if (goal->isMet(*this, *mGameMap))
        {
            mCompletedGoals.push_back(goal);

            // Add any subgoals upon completion to the list of outstanding goals.
            for (unsigned int i = 0; i < goal->numSuccessSubGoals(); ++i)
                goalsToAdd.push_back(goal->getSuccessSubGoal(i));

            currentGoal = mUncompleteGoals.erase(currentGoal);

            mHasGoalsChanged = true;

            // Plays the existing voice cue when an objective has been met.
            if((mGameMap->getTurnNumber() > 5) &&
               (getPlayer() != nullptr) &&
               getPlayer()->getIsHuman() &&
               !getPlayer()->getHasLost())
            {
                std::vector<Seat*> seats;
                seats.push_back(this);
                mGameMap->fireRelativeSound(seats, SoundRelativeKeeperStatements::GoalMet);
            }
        }
        else
        {
            // If the goal has not been met, check to see if it cannot be met in the future.
            if (goal->isFailed(*this, *mGameMap))
            {
                mFailedGoals.push_back(goal);

                // Add any subgoals upon completion to the list of outstanding goals.
                for (unsigned int i = 0; i < goal->numFailureSubGoals(); ++i)
                    goalsToAdd.push_back(goal->getFailureSubGoal(i));

                currentGoal = mUncompleteGoals.erase(currentGoal);
                mHasGoalsChanged = true;

                // Plays the existing voice cue when an objective has failed.
                if((mGameMap->getTurnNumber() > 5) &&
                   (getPlayer() != nullptr) &&
                   getPlayer()->getIsHuman() &&
                   !getPlayer()->getHasLost())
                {
                    std::vector<Seat*> seats;
                    seats.push_back(this);
                    mGameMap->fireRelativeSound(seats, SoundRelativeKeeperStatements::GoalFailed);
                }
            }
            else
            {
                // The goal has not been met but has also not been definitively failed, continue on to the next goal in the list.
                ++currentGoal;
            }
        }
    }

    for(std::vector<Goal*>::iterator it = goalsToAdd.begin(); it != goalsToAdd.end(); ++it)
    {
        Goal* goal = *it;
        mUncompleteGoals.push_back(goal);
    }

    return numUncompleteGoals();
}

//! \brief Updates visible tile knowledge and sends tile changes only to human players.
void Seat::notifyChangedVisibleTiles()
{
    if(mPlayer == nullptr)
        return;
    if(!mPlayer->getIsHuman())
    {
        for(const std::pair<Tile* const, TileStateNotified>& entry : mTilesStates)
            if(entry.second.mVisionTurnCurrent)
                updateTileStateForSeat(entry.first, true);
        for(const std::pair<Tile* const, TileStateNotified>& entry : mDraggableTilesStates)
            if(entry.second.mVisionTurnCurrent)
                updateTileStateForSeat(entry.first, true);
        return;
    }

    std::vector<Tile*> tilesToNotify;
    for(std::pair<Tile*, TileStateNotified> p : mTilesStates)
        {
            if(!p.second.mVisionTurnCurrent)
                continue;

            
            if(!p.first->hasChangedForSeat(this))
                continue;

            tilesToNotify.push_back(p.first);
            p.first->changeNotifiedForSeat(this);
    //     }
    // }
        }
    if(!tilesToNotify.empty())
    {
        uint32_t nbTiles = tilesToNotify.size();
        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::refreshTiles, getPlayer());
        serverNotification->mPacket << nbTiles;
        serverNotification->mPacket << NodeType::MTILES_NODE;
        for(Tile* tile : tilesToNotify)
        {
            mGameMap->tileToPacket(serverNotification->mPacket, tile);
            updateTileStateForSeat(tile, false);
            tile->exportToPacketForUpdate(serverNotification->mPacket, this);
        }
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
    tilesToNotify.clear();        
    for(std::pair<Tile*, TileStateNotified> p : mDraggableTilesStates)
        {
            if(!p.second.mVisionTurnCurrent)
                continue;

            
            if(!p.first->hasChangedForSeat(this))
                continue;

            tilesToNotify.push_back(p.first);
            p.first->changeNotifiedForSeat(this);
    //     }
    // }
        }
    if(!tilesToNotify.empty())
    {
        uint32_t nbTiles = tilesToNotify.size();
        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::refreshTiles, getPlayer());
        serverNotification->mPacket << nbTiles;
        serverNotification->mPacket << NodeType::MDTC_NODE;
        for(Tile* tile : tilesToNotify)
        {
            mGameMap->tileToPacket(serverNotification->mPacket, tile);
            updateTileStateForSeat(tile, false);
            tile->exportToPacketForUpdate(serverNotification->mPacket, this);
        }
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }


    
}

void Seat::stopVisualDebugEntities()
{
    if(mGameMap->isServerGameMap())
        return;

    mIsDebuggingVision = false;

    for (Tile* tile : mVisualDebugEntityTiles)
    {
        if (tile == nullptr)
            continue;

        RenderManager::getSingleton().rrDestroySeatVisionVisualDebug(getId(), tile);
    }
    mVisualDebugEntityTiles.clear();
}

void Seat::refreshVisualDebugEntities(const std::vector<Tile*>& tiles)
{
    if(mGameMap->isServerGameMap())
        return;

    mIsDebuggingVision = true;

    for (Tile* tile : tiles)
    {
        // We check if the visual debug is already on this tile
        if(std::find(mVisualDebugEntityTiles.begin(), mVisualDebugEntityTiles.end(), tile) != mVisualDebugEntityTiles.end())
            continue;

        RenderManager::getSingleton().rrCreateSeatVisionVisualDebug(getId(), tile);

        mVisualDebugEntityTiles.push_back(tile);
    }

    // now, we check if visual debug should be removed from a tile
    for (std::vector<Tile*>::iterator it = mVisualDebugEntityTiles.begin(); it != mVisualDebugEntityTiles.end();)
    {
        Tile* tile = *it;
        if(std::find(tiles.begin(), tiles.end(), tile) != tiles.end())
        {
            ++it;
            continue;
        }

        it = mVisualDebugEntityTiles.erase(it);

        RenderManager::getSingleton().rrDestroySeatVisionVisualDebug(getId(), tile);
    }
}

void Seat::toggleSeatVisualDebug()
{
    if(!mGameMap->isServerGameMap())
        return;

    // Visual debugging do not work for AI players (otherwise, we would have to use
    // mTilesStates for them which would be memory consuming)
    if(mPlayer == nullptr)
        return;
    if(!mPlayer->getIsHuman())
        return;

    mIsDebuggingVision = !mIsDebuggingVision;
}

void Seat::refreshSeatVisualDebug()
{
    int seatId = getId();
    if(mIsDebuggingVision)
    {
        std::vector<Tile*> tiles;
        for(std::pair<Tile* const, TileStateNotified> &p : mTilesStates)
        {
            if(!p.second.mVisionTurnCurrent)
                continue;

                
            tiles.push_back(p.first);
        }
        uint32_t nbTiles = tiles.size();
        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::refreshSeatVisDebug, nullptr);
        serverNotification->mPacket << seatId;
        serverNotification->mPacket << true;
        serverNotification->mPacket << nbTiles;
        for(Tile* tile : tiles)
        {
            mGameMap->tileToPacket(serverNotification->mPacket, tile);
        }
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
    else
    {
        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::refreshSeatVisDebug, nullptr);
        serverNotification->mPacket << seatId;
        serverNotification->mPacket << false;
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

void Seat::sendVisibleTiles()
{
    if(!mGameMap->isServerGameMap())
        return;

    if(getPlayer() == nullptr)
        return;

    if(!getPlayer()->getIsHuman())
        return;

    uint32_t nbTiles;
    ServerNotification *serverNotification = new ServerNotification(
        ServerNotificationType::refreshVisibleTiles, getPlayer());
    std::vector<Tile*> tilesVisionGained;
    std::vector<Tile*> tilesVisionLost;
    std::vector<std::pair<Tile*, bool>> fogChanges;
    
    serverNotification->mPacket << NodeType::MTILES_NODE;
        for(std::pair<Tile* const, TileStateNotified> &p : mTilesStates)
        {
            Seat* knownOwner = mGameMap->getSeatById(p.second.mSeatIdOwner);
            const bool enemyFog = knownOwner != nullptr && !knownOwner->isRogueSeat() &&
                knownOwner != this && !isAlliedSeat(knownOwner) &&
                p.second.mOwnCreatureSightAgeTurns >= static_cast<int64_t>(std::ceil(30.0 * ODApplication::turnsPerSecond));
            if(enemyFog != p.second.mEnemyFogNotified)
            {
                p.second.mEnemyFogNotified = enemyFog;
                fogChanges.push_back(std::make_pair(p.first, enemyFog));
            }

            if(p.second.mVisionTurnCurrent == p.second.mVisionTurnLast)
                continue;

            if(p.second.mVisionTurnCurrent)
            {
                // Vision gained
                tilesVisionGained.push_back(p.first);
            }
            else
            {
                // Vision lost
                tilesVisionLost.push_back(p.first);
            }
        }
    // }

    // Notify tiles we gained vision
    nbTiles = tilesVisionGained.size();
    serverNotification->mPacket << nbTiles;
    for(Tile* tile : tilesVisionGained)
    {
        mGameMap->tileToPacket(serverNotification->mPacket, tile);
    }

    // Notify tiles we lost vision
    nbTiles = tilesVisionLost.size();
    serverNotification->mPacket << nbTiles;
    for(Tile* tile : tilesVisionLost)
    {
        mGameMap->tileToPacket(serverNotification->mPacket, tile);
    }

    // Delayed enemy fog changes ride as an optional tail of the same vision update, so no new
    // notification type shifts the existing ones: count, then tile coordinates and bool fogged per tile.
    if(!fogChanges.empty())
    {
        serverNotification->mPacket << static_cast<uint32_t>(fogChanges.size());
        for(const std::pair<Tile*, bool>& change : fogChanges)
        {
            mGameMap->tileToPacket(serverNotification->mPacket, change.first);
            serverNotification->mPacket << change.second;
        }
    }
    ODServer::getSingleton().queueServerNotification(serverNotification);


    nbTiles =0;
    tilesVisionGained.clear();
    tilesVisionLost.clear();

    // do the same for mDraggableTilesStates    
    serverNotification = new ServerNotification(
        ServerNotificationType::refreshVisibleTiles, getPlayer());
    // Tiles we gained vision

    serverNotification->mPacket << NodeType::MDTC_NODE;
    
        for(std::pair<Tile* const, TileStateNotified> &p : mDraggableTilesStates)
        {
            if(p.second.mVisionTurnCurrent == p.second.mVisionTurnLast)
                continue;

            if(p.second.mVisionTurnCurrent)
            {
                // Vision gained
                tilesVisionGained.push_back(p.first);
            }
            else
            {
                // Vision lost
                tilesVisionLost.push_back(p.first);
            }
        }
    // }

    // Notify tiles we gained vision
    nbTiles = tilesVisionGained.size();
    serverNotification->mPacket << nbTiles;
    for(Tile* tile : tilesVisionGained)
    {
        mGameMap->tileToPacket(serverNotification->mPacket, tile);
    }

    // Notify tiles we lost vision
    nbTiles = tilesVisionLost.size();
    serverNotification->mPacket << nbTiles;
    for(Tile* tile : tilesVisionLost)
    {
        mGameMap->tileToPacket(serverNotification->mPacket, tile);
    }
    ODServer::getSingleton().queueServerNotification(serverNotification);
    

    
}

void Seat::computeSeatBeginTurn()
{
    if(mCurrentSkill != nullptr)
        addSkillPoints(0);
    if(mPlayer != nullptr)
    {
        std::fill(mNbRooms.begin(), mNbRooms.end(), 0);
        for(Room* room : mGameMap->getRooms())
        {
            if(room->getSeat() != this)
                continue;

            if(room->getHP(nullptr) <= 0.0)
                continue;

            uint32_t index = static_cast<uint32_t>(room->getType());
            if(index >= mNbRooms.size())
            {
                OD_LOG_ERR("wrong index=" + Helper::toString(index) + ", size=" + Helper::toString(mNbRooms.size()));
                return;
            }
            ++mNbRooms[index];
        }

        if(getNbRooms(RoomType::library) > 0)
            mHadLibrary = true;
    }
}


//! \brief Creates the rogue seat (id 0); outside the editor it gets an inactive player whose name is a text reference.
Seat* Seat::createRogueSeat(GameMap* gameMap)
{
    Seat* seat = new Seat(gameMap);
    seat->mId = 0;
    seat->mTeamId = 0;
    seat->mAvailableTeamIds.push_back(0);
    seat->mPlayerType = PLAYER_TYPE_INACTIVE;
    seat->mStartingX = 0;
    seat->mStartingY = 0;
    seat->mGold = 0;
    seat->mGoldMax = 0;
    seat->mGoldMined = 0;
    seat->mColorId = "0";
    seat->mMana = 0;

    // In editor, we do not add the player on rogue seat because that's where the human player will be since that's the
    // only seat we are sure to exist
    if(!gameMap->isInEditorMode())
    {
        Player* inactivePlayer = new Player(gameMap, 0);
        // A text reference, which every client shows in its own language
        inactivePlayer->setNick(Translation::makeReference("ui.player.inactive_rogue"));
        gameMap->addPlayer(inactivePlayer);
        seat->setPlayer(inactivePlayer);
    }

    return seat;
}


//! \brief Loads seat state, including tile knowledge, arrival history, shared room settings, running reveals and the
//! running hand cooldown of a campaign level (optional block, older saves have none). A pending entry already at the
//! research level cap of the level is dropped.
bool Seat::importSeatFromStream(std::istream& is)
{
    std::string str;
    OD_ASSERT_TRUE(is >> str);
    if(str != "seatId")
    {
        OD_LOG_INF("WARNING: expected seatId and read " + str);
        return false;
    }
    OD_ASSERT_TRUE(is >> mId);
    // 0 is the rogue seat; a negative id would index the per-seat pools of the map below their start
    if(mId <= 0)
    {
        OD_LOG_INF("WARNING: Forbidden seatId used");
        return false;
    }

    OD_ASSERT_TRUE(is >> str);
    if(str != "teamId")
    {
        OD_LOG_INF("WARNING: expected teamId and read " + str);
        return false;
    }
    OD_ASSERT_TRUE(is >> str);

    std::vector<std::string> teamIds = Helper::split(str, '/');
    for(const std::string& strTeamId : teamIds)
    {
        int teamId = Helper::toInt(strTeamId);
        if(teamId == 0)
        {
            OD_LOG_INF("WARNING: forbidden teamId in seat id=" + Helper::toString(mId));
            continue;
        }

        mAvailableTeamIds.push_back(teamId);
    }

    OD_ASSERT_TRUE(is >> str);
    if(str != "player")
    {
        OD_LOG_INF("WARNING: expected player and read " + str);
        return false;
    }
    OD_ASSERT_TRUE(is >> mPlayerType);

    mAiLevel = KeeperAITypes::readOptionalAiLevel(is, str);
    OD_ASSERT_TRUE(is);
    if(str != "faction")
    {
        OD_LOG_INF("WARNING: expected faction and read " + str);
        return false;
    }
    OD_ASSERT_TRUE(is >> mFaction);

    OD_ASSERT_TRUE(is >> str);
    if(str != "startingX")
    {
        OD_LOG_INF("WARNING: expected startingX and read " + str);
        return false;
    }
    OD_ASSERT_TRUE(is >> mStartingX);

    OD_ASSERT_TRUE(is >> str);
    if(str != "startingY")
    {
        OD_LOG_INF("WARNING: expected startingY and read " + str);
        return false;
    }
    OD_ASSERT_TRUE(is >> mStartingY);

    OD_ASSERT_TRUE(is >> str);
    if(str != "colorId")
    {
        OD_LOG_INF("WARNING: expected colorId and read " + str);
        return false;
    }
    OD_ASSERT_TRUE(is >> mColorId);

    OD_ASSERT_TRUE(is >> str);
    if(str != "gold")
    {
        OD_LOG_INF("WARNING: expected gold and read " + str);
        return false;
    }
    OD_ASSERT_TRUE(is >> mGold);

    OD_ASSERT_TRUE(is >> str);
    if(str != "goldMined")
    {
        OD_LOG_INF("WARNING: expected goldMined and read " + str);
        return false;
    }
    OD_ASSERT_TRUE(is >> mGoldMined);

    OD_ASSERT_TRUE(is >> str);
    if(str != "mana")
    {
        OD_LOG_INF("WARNING: expected mana and read " + str);
        return false;
    }
    OD_ASSERT_TRUE(is >> mMana);

    mColorValue = ConfigManager::getSingleton().getColorFromId(mColorId);

    uint32_t nbSkill = static_cast<uint32_t>(SkillType::countSkill);
    OD_ASSERT_TRUE(is >> str);
    if(str != "[SkillDone]")
    {
        OD_LOG_INF("WARNING: expected [SkillDone] and read " + str);
        return false;
    }
    while(true)
    {
        if(!(is >> str))
        {
            OD_LOG_INF("WARNING: [SkillDone] of seat id=" + Helper::toString(mId) + " has no end");
            return false;
        }
        if(str == "[/SkillDone]")
            break;

        for(uint32_t i = 0; i < nbSkill; ++i)
        {
            SkillType type = static_cast<SkillType>(i);
            if(type == SkillType::nullSkillType)
                continue;
            if(str.compare(Skills::toString(type)) != 0)
                continue;

            if(std::find(mSkillDone.begin(), mSkillDone.end(), type) != mSkillDone.end())
                break;

            // We found a valid skill
            mSkillDone.push_back(type);

            break;
        }
    }

    OD_ASSERT_TRUE(is >> str);
    // Optional seat blocks may occur in any order, including in older saves.
    while(str == "[ResearchProgress]" || str == "[HadLibrary]" || str == "[StoredSpecials]" ||
        str == "[AnnouncedCreatureClasses]" || str == "[Infirmary]" ||
        str == "[SpellCooldowns]" || str == "[Merchant]" || str == "[MerchantBalance]" || str == "[GhostRoom]" || str == "[GhostBells]" ||
        str == "[ResearchRemainder]" || str == "[WorkerJobs]" || str == "[PleasureRoomSettings]" || str == "[RevealedTiles]" ||
        str == "[HandCooldown]" || str == "[SkillNotFree]")
    {
    // Optional: the free level one skills the level withholds from the seat; older levels and saves have none
    if(str == "[SkillNotFree]")
    {
        while(true)
        {
            if(!(is >> str))
            {
                OD_LOG_INF("WARNING: [SkillNotFree] of seat id=" + Helper::toString(mId) + " has no end");
                return false;
            }
            if(str == "[/SkillNotFree]")
                break;

            const SkillType type = Skills::fromString(str);
            if(type == SkillType::nullSkillType)
                return false;
            if(std::find(mSkillNotFree.begin(), mSkillNotFree.end(), type) == mSkillNotFree.end())
                mSkillNotFree.push_back(type);
        }
        if(!(is >> str))
            return false;
        continue;
    }
    // Optional: the seconds left of the hand cooldown of a campaign level (HL1); older saves have no cooldown
    if(str == "[HandCooldown]")
    {
        double seconds = 0.0;
        if(!(is >> seconds >> str) || !std::isfinite(seconds) || (seconds < 0.0) || (str != "[/HandCooldown]") ||
           !(is >> str))
            return false;
        mHandCooldownLoaded = seconds;
        continue;
    }
    if(str == "[RevealedTiles]")
    {
        // Saved by Seat::exportSeatToStream: the number of entries, then x, y and the turns left of each
        size_t count = 0;
        if(!(is >> count))
            return false;
        while(count-- > 0)
        {
            int x = 0;
            int y = 0;
            uint32_t turns = 0;
            if(!(is >> x >> y >> turns))
                return false;
            mRevealedTilesLoaded.push_back(std::make_pair(std::make_pair(x, y), turns));
        }
        if(!(is >> str) || (str != "[/RevealedTiles]") || !(is >> str))
            return false;
        continue;
    }
    if(str == "[PleasureRoomSettings]")
    {
        uint32_t tavern = 0;
        uint32_t spa = 0;
        uint32_t casino = 0;
        if(!(is >> tavern >> spa >> casino >> str) || tavern > 1 || spa > 1 || casino > 1 ||
            str != "[/PleasureRoomSettings]")
            return false;
        setTavernPayer(static_cast<TavernPayer>(tavern));
        setSpaPayer(static_cast<SpaPayer>(spa));
        setCasinoPayout(static_cast<CasinoPayout>(casino));
        if(!(is >> str))
            return false;
        continue;
    }
    if(str == "[SpellCooldowns]")
    {
        std::vector<std::pair<std::string, uint32_t>> entries;
        if(!SaveFormat::readSpellCooldowns(is, entries)) return false;
        for(const std::pair<std::string, uint32_t>& entry : entries)
        {
            SpellType type = SpellManager::getSpellTypeFromSpellName(entry.first);
            if(type == SpellType::nullSpellType)
                OD_LOG_WRN("Unknown saved spell cooldown: " + entry.first);
            else
                mSpellCooldownsLoaded.push_back(std::make_pair(type, entry.second));
        }
        if(!(is >> str)) return false;
    }
    if(str == "[WorkerJobs]")
    {
        WorkerJobSettings settings;
        for(uint32_t& value : settings.fixed) if(!(is >> value)) return false;
        if(!(is >> settings.freeMode)) return false;
        for(uint32_t& value : settings.priority) if(!(is >> value)) return false;
        for(uint32_t& value : settings.carryOrder) if(!(is >> value)) return false;
        if(!(is >> settings.goldFirst >> str) || str != "[/WorkerJobs]" || !validWorkerJobSettings(settings)) return false;
        mWorkerJobSettings = settings;
        if(!(is >> str)) return false;
        continue;
    }
    if(str == "[ResearchRemainder]")
    {
        if(!(is >> mSkillPointsRemainder) || mSkillPointsRemainder < 0.0 || mSkillPointsRemainder >= 1.0 ||
           !(is >> str))
            return false;
        continue;

    }
    if(str == "[GhostBells]")
    {
        size_t count=0;
        if(!(is >> count)) return false;
        while(count-->0) { std::string name;if(!(is >> name)) return false;mGhostBellTargets.insert(name); }
        if(!(is >> str) || str!="[/GhostBells]" || !(is >> str)) return false;
    }
    if(str == "[GhostRoom]")
    {
        uint32_t product = 0;
        if(!(is >> mEctoplasmLevels >> product >> mGhostRevive >> str) ||
            !std::isfinite(mEctoplasmLevels) || mEctoplasmLevels < 0.0 || product > 2 ||
            str != "[/GhostRoom]" || !(is >> str)) return false;
        mGhostProduct = static_cast<GhostProduct>(product);
    }
    if(str == "[Infirmary]")
    {
        int32_t payer = 0;
        int32_t threshold = mInfirmaryThreshold;
        bool healOn = true;
        if(!(is >> payer >> threshold >> healOn >> str) || str != "[/Infirmary]")
            return false;
        setInfirmaryPayer(payer);
        setInfirmaryThreshold(threshold);
        setInfirmaryHealOn(healOn);
        if(!(is >> str))
            return false;
        continue;
    }
    if(str == "[ResearchProgress]")
    {
        uint32_t count;
        if(!(is >> mSkillPoints >> count) || mSkillPoints < 0 || count >= nbSkill)
            return false;
        for(uint32_t index = 0; index < count; ++index)
        {
            uint32_t level;
            if(!(is >> str >> level))
                return false;
            const SkillType type = Skills::fromString(str);
            if(type == SkillType::nullSkillType || !isSkillDone(type) || level < 1 || level > 3 ||
               mResearchLevels.count(type) != 0)
                return false;
            mResearchLevels[type] = level;
        }
        if(!(is >> str) || str != "[/ResearchProgress]" || !(is >> str))
            return false;
    }
    // Optional: the seat once owned a library (keeps the lost library rule after a load)
    if(str == "[HadLibrary]")
    {
        if(!(is >> mHadLibrary) || !(is >> str))
            return false;
    }
    // Optional: the special boxes the player stored, as "type amount" pairs
    if(str == "[StoredSpecials]")
    {
        uint32_t count;
        if(!(is >> count))
            return false;
        for(uint32_t index = 0; index < count; ++index)
        {
            int32_t type;
            uint32_t amount;
            if(!(is >> type >> amount) || (type <= static_cast<int32_t>(GiftBoxType::skill)) ||
               (type >= static_cast<int32_t>(GiftBoxType::item)))
            {
                return false;
            }
            addStoredSpecial(static_cast<GiftBoxType>(type), amount);
        }
        if(!(is >> str) || str != "[/StoredSpecials]" || !(is >> str))
            return false;
    }
    // Optional arrival history; older maps and saves omit this section.
    if(str == "[AnnouncedCreatureClasses]")
    {
        while(true)
        {
            if(!(is >> str))
                return false;
            if(str == "[/AnnouncedCreatureClasses]")
                break;
            const std::string className = NameAliases::resolve(str);
            if(std::find(mAnnouncedCreatureClasses.begin(), mAnnouncedCreatureClasses.end(), className) ==
               mAnnouncedCreatureClasses.end())
                mAnnouncedCreatureClasses.push_back(className);
        }
        if(!(is >> str))
            return false;
    }
    // Optional shared room settings; older saves keep the constructor defaults.
    if(str == "[Merchant]")
    {
        int32_t margin = 0;
        int32_t labMode = 0;
        std::string mode;
        if(!(is >> margin >> mode >> labMode) || margin < 0 ||
            margin > ConfigManager::getSingleton().getRoomConfigInt32("MerchantMarginMax") ||
            (mode != "fair" && mode != "profit") || labMode < 0 || labMode > 2)
            return false;
        if(!(is >> str) || str != "[/Merchant]" || !(is >> str))
            return false;
        setMerchantSettings(margin, mode);
        setLabMode(labMode);
    }
    if(str == "[MerchantBalance]")
    {
        if(!(is >> mMerchantGoldRemainder >> str) || !std::isfinite(mMerchantGoldRemainder)
            || mMerchantGoldRemainder < 0.0 || mMerchantGoldRemainder >= 1.0 || str != "[/MerchantBalance]"
            || !(is >> str)) return false;
    }
    }
    if(str != "[SkillNotAllowed]")
    {
        OD_LOG_INF("WARNING: expected [SkillNotAllowed] and read " + str);
        return false;
    }

    while(true)
    {
        if(!(is >> str))
        {
            OD_LOG_INF("WARNING: [SkillNotAllowed] of seat id=" + Helper::toString(mId) + " has no end");
            return false;
        }
        if(str == "[/SkillNotAllowed]")
            break;

        for(uint32_t i = 0; i < nbSkill; ++i)
        {
            SkillType type = static_cast<SkillType>(i);
            if(type == SkillType::nullSkillType)
                continue;
            if(str.compare(Skills::toString(type)) != 0)
                continue;

            // We do not allow a skill to be done and not allowed
            if(std::find(mSkillDone.begin(), mSkillDone.end(), type) != mSkillDone.end())
                break;
            if(std::find(mSkillNotAllowed.begin(), mSkillNotAllowed.end(), type) != mSkillNotAllowed.end())
                break;

            // We found a valid skill
            mSkillNotAllowed.push_back(type);

            break;
        }
    }

    OD_ASSERT_TRUE(is >> str);
    if(str != "[SkillPending]")
    {
        OD_LOG_INF("WARNING: expected [SkillPending] and read " + str);
        return false;
    }

    while(true)
    {
        if(!(is >> str))
        {
            OD_LOG_INF("WARNING: [SkillPending] of seat id=" + Helper::toString(mId) + " has no end");
            return false;
        }
        if(str == "[/SkillPending]")
            break;

        for(uint32_t i = 0; i < nbSkill; ++i)
        {
            SkillType type = static_cast<SkillType>(i);
            if(type == SkillType::nullSkillType)
                continue;
            if(str.compare(Skills::toString(type)) != 0)
                continue;

            // Completed unlocks can have their next upgrade queued, up to the research level cap of the level.
            if(getSkillLevel(type) >= getResearchLevelMax())
                break;
            if(Skills::isRewardSkill(type))
                break;
            if(std::find(mSkillNotAllowed.begin(), mSkillNotAllowed.end(), type) != mSkillNotAllowed.end())
                break;
            if(std::find(mSkillPending.begin(), mSkillPending.end(), type) != mSkillPending.end())
                break;

            // We found a valid skill
            mSkillPending.push_back(type);
        }
    }

    // Note: At this point, we are reading seats but the tiles may change during map load.
    // That's why we cannot keep pointers to tiles. However, map size is already set
    // so we can use it
    uint32_t nb = static_cast<uint32_t>(TileVisual::countTileVisual);
    for(uint32_t k = 0; k < nb; ++k)
    {
        TileVisual tileVisual = static_cast<TileVisual>(k);
        // Older saves may omit full terrain visuals; the reader accepts absent blocks.
        switch(tileVisual)
        {
            case TileVisual::nullTileVisual:
                continue;

            default:
                break;
        }
        int ret = readTilesVisualInitialStates(tileVisual, is);
        if(ret == 0)
            return true;
        else if(ret == -1)
            return false;
    }

    OD_ASSERT_TRUE(is >> str);
    if(str != "[markedTiles]")
    {
        OD_LOG_INF("WARNING: expected [markedTiles] and read " + str);
        return false;
    }

    while(true)
    {
        if(!(is >> str))
        {
            OD_LOG_INF("WARNING: [markedTiles] of seat id=" + Helper::toString(mId) + " has no end");
            return false;
        }
        if(str == "[/markedTiles]")
            break;

        std::pair<int, int> tilecoords;
        tilecoords.first = Helper::toInt(str);
        if(!(is >> str))
            return false;
        tilecoords.second = Helper::toInt(str);

        // A place beyond the map edge has no tile: its mark is kept apart and restored with the others
        if(EdgePlaces::isBeyondEdge(tilecoords.first, tilecoords.second, mGameMap->getMapSizeX(), mGameMap->getMapSizeY()))
        {
            setEdgePlaceMarked(tilecoords.first, tilecoords.second, true);
            continue;
        }

        TileStateNotified& tileState = mTilesStateLoaded[tilecoords];
        tileState.mMarkedForDigging = true;
    }
    
    if(!(is >> str))
        return false;
    if(str == "[EverVisitedTiles]")
    {
        while(true)
        {
            int xx;
            int yy;
            
            if(!(is >> str))
            {
                OD_LOG_INF("WARNING: [EverVisitedTiles] of seat id=" + Helper::toString(mId) + " has no end");
                return false;
            }
            if(str == "[/EverVisitedTiles]")
            {
                if(!(is >> str))
                    return false;
                break;
            }
            
            else
                xx = Helper::toInt(str);

            if(!(is >> yy))
                return false;
            // A tile or a seat outside of the arrays of the map must not be written to
            if((xx >= 0) && (yy >= 0) && (xx < mGameMap->getMapSizeX()) && (yy < mGameMap->getMapSizeY()) &&
               (mId >= 0) && (static_cast<size_t>(mId) < mGameMap->everVisitedFlagPool[xx][yy].size()))
                mGameMap->everVisitedFlagPool[xx][yy][mId] = true;
            else
                OD_LOG_WRN("Ignored ever visited tile x=" + Helper::toString(xx) + ", y=" + Helper::toString(yy)
                    + " of seat id=" + Helper::toString(mId));
        }   
    }

    
    if(str == "[OwnCreatureSightAges]")
    {
        mHasSavedOwnCreatureSightAges = true;
        while(true)
        {
            if(!(is >> str))
                return false;
            if(str == "[/OwnCreatureSightAges]")
                break;
            const int x = Helper::toInt(str);
            int y;
            int64_t age;
            if(!(is >> y >> age))
                return false;
            if(x < 0 || y < 0 || age < 0)
                return false;
            TileStateNotified& state = mTilesStateLoaded[std::make_pair(x, y)];
            if(state.mOwnCreatureSightAgeTurns >= 0)
                return false;
            state.mOwnCreatureSightAgeTurns = age;
        }
        if(!(is >> str))
            return false;
    }

    if(str == "[AIState]")
    {
        if(!SaveFormat::readBlockLines(is, "[/AIState]", mAiStateLoaded) || !(is >> str)) return false;
    }
    else if(str != "[/Seat]")
    {
        // Saves written before the AI state got its tags have the lines of the state right after the sight ages
        if(!SaveFormat::readUntaggedBlockLines(is, str, "[/Seat]", mAiStateLoaded))
            return false;
        str = "[/Seat]";
    }

    if(str != "[/Seat]")
    {
        OD_LOG_INF("WARNING: expected [/Seat] and read " + str);
        return false;
    }

    return true;
}


//! \brief Saves seat state, tile knowledge, shared room settings, announced creature classes, running reveals and the
//! running hand cooldown of a campaign level; the ectoplasm levels of the ghost room and the hand cooldown are written
//! at round-trip precision without changing the stream precision.
bool Seat::exportSeatToStream(std::ostream& os) const
{
    os << "seatId\t";
    os << mId;
    os << std::endl;
    // If the team id is set, we save it. Otherwise, we save all the available team ids
    // That way, save map will work in both editor and in game.
    os << "teamId\t";
    if(mTeamId != -1)
    {
        os << mTeamId;
    }
    else
    {
        int cpt = 0;
        for(int teamId : mAvailableTeamIds)
        {
            if(cpt > 0)
                os << "/";

            os << teamId;
            ++cpt;
        }
    }
    os << std::endl;

    // On editor, we write the original player type. If we are saving a game, we keep the assigned type
    if((mGameMap->isInEditorMode()) ||
       (getPlayer() == nullptr))
    {
        os << "player\t";
        os << mPlayerType;
        os << std::endl;
    }
    else
    {
        os << "player\t";
        if(getPlayer()->getIsHuman())
            os << PLAYER_TYPE_HUMAN;
        else
            os << PLAYER_TYPE_AI;

        os << std::endl;
        if(!getPlayer()->getIsHuman() && mAiLevel < KeeperAIType::nbAI)
            os << "aiLevel\t" << KeeperAITypes::toString(mAiLevel) << "\n";
    }

    os << "faction\t";
    os << mFaction;
    os << std::endl;

    os << "startingX\t";
    os << mStartingX;
    os << std::endl;

    os << "startingY\t";
    os << mStartingY;
    os << std::endl;

    os << "colorId\t";
    os << mColorId;
    os << std::endl;

    os << "gold\t";
    const std::streamsize goldPrecision = os.precision();
    os << std::setprecision(std::numeric_limits<double>::max_digits10) << mGold;
    os.precision(goldPrecision);
    os << std::endl;

    os << "goldMined\t";
    os << mGoldMined;
    os << std::endl;

    os << "mana\t";
    const std::streamsize manaPrecision = os.precision();
    os << std::setprecision(std::numeric_limits<double>::max_digits10) << mMana;
    os.precision(manaPrecision);
    os << std::endl;

    os << "[SkillDone]" << std::endl;
    for(SkillType type : mSkillDone)
    {
        os << Skills::toString(type) << std::endl;
    }
    os << "[/SkillDone]" << std::endl;

    // The withheld free level one skills are written only when the level has any, like the levels that list them
    if(!mSkillNotFree.empty())
    {
        os << "[SkillNotFree]" << std::endl;
        for(SkillType type : mSkillNotFree)
            os << Skills::toString(type) << std::endl;
        os << "[/SkillNotFree]" << std::endl;
    }

    os << "[ResearchProgress]\n" << mSkillPoints << "\t" << mSkillDone.size() << "\n";
    for(SkillType type : mSkillDone)
        os << Skills::toString(type) << "\t" << getSkillLevel(type) << "\n";
    os << "[/ResearchProgress]\n";
    if(mSkillPointsRemainder > 0.0)
        os << "[ResearchRemainder]\t" << std::setprecision(17) << mSkillPointsRemainder << std::defaultfloat << "\n";
    os << "[WorkerJobs]";
    for(uint32_t value : mWorkerJobSettings.fixed) os << '\t' << value;
    os << '\t' << mWorkerJobSettings.freeMode;
    for(uint32_t value : mWorkerJobSettings.priority) os << '\t' << value;
    for(uint32_t value : mWorkerJobSettings.carryOrder) os << '\t' << value;
    os << '\t' << mWorkerJobSettings.goldFirst << "\t[/WorkerJobs]\n";
    os << "[PleasureRoomSettings]\t" << static_cast<uint32_t>(getTavernPayer()) << '\t'
        << static_cast<uint32_t>(getSpaPayer()) << '\t' << static_cast<uint32_t>(getCasinoPayout())
        << "\t[/PleasureRoomSettings]\n";
    os << "[Infirmary]\t" << getInfirmaryPayer() << '\t' << mInfirmaryThreshold << '\t'
        << mInfirmaryHealOn << "\t[/Infirmary]\n";

    if(mHadLibrary)
        os << "[HadLibrary]\t1\n";

    if(!mStoredSpecialBoxes.empty())
    {
        os << "[StoredSpecials]\n" << mStoredSpecialBoxes.size() << "\n";
        for(const std::pair<int32_t, uint32_t>& special : mStoredSpecialBoxes)
            os << special.first << "\t" << special.second << "\n";
        os << "[/StoredSpecials]\n";
    }

    if(!mAnnouncedCreatureClasses.empty())
    {
        os << "[AnnouncedCreatureClasses]\n";
        for(const std::string& className : mAnnouncedCreatureClasses)
            os << className << "\n";
        os << "[/AnnouncedCreatureClasses]\n";
    }

    os << "[GhostBells] " << mGhostBellTargets.size();
    for(const std::string& name : mGhostBellTargets) os << ' ' << name;
    os << " [/GhostBells]\n";
    // The ectoplasm levels are fractional; they are written at round-trip precision so a save keeps them exactly, and the
    // precision of the stream is given back for the records that follow.
    const std::streamsize ghostPrecision = os.precision();
    os << "[GhostRoom] " << std::setprecision(std::numeric_limits<double>::max_digits10)
       << mEctoplasmLevels << ' ' << static_cast<uint32_t>(mGhostProduct)
       << ' ' << mGhostRevive << " [/GhostRoom]\n";
    os.precision(ghostPrecision);

    os << "[Merchant]\t" << mMerchantMargin << '\t' << mMerchantMode << '\t' << mLabMode << "\t[/Merchant]\n";
    os << "[MerchantBalance] " << mMerchantGoldRemainder << " [/MerchantBalance]\n";

    if(!mGameMap->isInEditorMode() && getPlayer() != nullptr)
    {
        std::vector<std::pair<std::string, uint32_t>> cooldowns;
        for(uint32_t i = 1; i < static_cast<uint32_t>(SpellType::nbSpells); ++i)
        {
            SpellType type = static_cast<SpellType>(i);
            uint32_t turns = getPlayer()->getSpellCooldownTurns(type);
            if(turns > 0) cooldowns.push_back(std::make_pair(SpellManager::getSpellNameFromSpellType(type), turns));
        }
        SaveFormat::writeSpellCooldowns(os, cooldowns);

        // The running reveals (Reveal Enemy, a tortured creature) with the turns they have left
        if(!mRevealedTiles.empty())
        {
            os << "[RevealedTiles]\n" << mRevealedTiles.size() << "\n";
            for(const std::pair<Tile*, uint32_t>& revealed : mRevealedTiles)
                os << revealed.first->getX() << "\t" << revealed.first->getY() << "\t" << revealed.second << "\n";
            os << "[/RevealedTiles]\n";
        }

        // The running hand cooldown of a campaign level (HL1) at round-trip precision; without one nothing is written
        if(getPlayer()->getHandCooldownSeconds() > 0.0)
        {
            const std::streamsize handPrecision = os.precision();
            os << "[HandCooldown]\t" << std::setprecision(std::numeric_limits<double>::max_digits10)
               << getPlayer()->getHandCooldownSeconds() << "\t[/HandCooldown]\n";
            os.precision(handPrecision);
        }
    }

    os << "[SkillNotAllowed]" << std::endl;
    for(SkillType type : mSkillNotAllowed)
    {
        os << Skills::toString(type) << std::endl;
    }
    os << "[/SkillNotAllowed]" << std::endl;

    os << "[SkillPending]" << std::endl;
    for(SkillType type : mSkillPending)
    {
        os << Skills::toString(type) << std::endl;
    }
    os << "[/SkillPending]" << std::endl;

    // In editor mode, we don't save tile states
    if(mGameMap->isInEditorMode())
        return true;

    // Tile states are saved for every player.
    if(getPlayer() == nullptr)
    {
        return true;
    }

    // We save the visible tiles last state
    uint32_t nb = static_cast<uint32_t>(TileVisual::countTileVisual);
    for(uint32_t k = 0; k < nb; ++k)
    {
        TileVisual tileVisual = static_cast<TileVisual>(k);
        // AI seats save full terrain visuals as seen, since their tile states have no map-derived defaults.
        switch(tileVisual)
        {
        case TileVisual::nullTileVisual:
            continue;
        case TileVisual::goldFull:
        case TileVisual::dirtFull:
        case TileVisual::rockFull:
            if(getPlayer()->getIsHuman())
                continue;
            break;

        default:
            break;
        }
        exportTilesVisualInitialStates(tileVisual, os);
    }

    os << "[markedTiles]" << std::endl;

    for(std::pair<Tile* const, TileStateNotified> p : mTilesStates)
    {
      
        if(!p.second.mMarkedForDigging)
            continue;

        os << p.first->getX()<< "\t" << p.first->getY() << std::endl;
    }

    // The marks beyond the map edge are saved like the others, with their coordinates outside the map
    for(const std::pair<int, int>& place : mEdgeDigMarks)
        os << place.first << "\t" << place.second << std::endl;

    os << "[/markedTiles]" << std::endl;

    os << "[EverVisitedTiles]" << std::endl;
    // The pool has one row per column of the map, so the first loop is bounded by the width.
    // Walking it up to the height read past the end of the array on any map taller than it
    // is wide, which is what saving a game on such a map used to crash on.
    for(int xx = 0 ; xx < mGameMap->getMapSizeX(); ++xx)
    {
        for(int yy = 0 ; yy < mGameMap->getMapSizeY(); ++yy)
        {
            if(mGameMap->everVisitedFlagPool[xx][yy][mId])
                os << xx << " " << yy << std::endl;
        }
    }
    os << "[/EverVisitedTiles]" << std::endl;

    os << "[OwnCreatureSightAges]\n";
    for(const std::pair<Tile* const, TileStateNotified>& entry : mTilesStates)
    {
        if(entry.second.mOwnCreatureSightAgeTurns >= 0)
            os << entry.first->getX() << "\t" << entry.first->getY() << "\t"
               << entry.second.mOwnCreatureSightAgeTurns << "\n";
    }
    os << "[/OwnCreatureSightAges]\n";
    if(!getPlayer()->getIsHuman() && mGameMap->getAI(*getPlayer()) != nullptr)
    {
        // The reader expects the lines of the AI state inside their own block
        os << "[AIState]\n";
        mGameMap->getAI(*getPlayer())->exportState(os);
        os << "[/AIState]\n";
    }

    
    return true;
}

void Seat::exportTilesVisualInitialStates(TileVisual tileVisual, std::ostream& os) const
{
    os << "[" + Tile::tileVisualToString(tileVisual) + "]" << std::endl;
        for(std::pair<Tile* const, TileStateNotified> p : mTilesStates)
        {
            if(p.second.mTileVisual != tileVisual)            
                continue;

            os << p.first->getX()<< "\t" << p.first->getY() <<  "\t" << p.second.mSeatIdOwner << std::endl;
        }
    os << "[/" + Tile::tileVisualToString(tileVisual) + "]" << std::endl;
}

bool Seat::addSkill(SkillType type, bool notify)
{
    if(std::find(mSkillDone.begin(), mSkillDone.end(), type) != mSkillDone.end())
        return false;

    std::vector<SkillType> skillDone = mSkillDone;
    skillDone.push_back(type);
    setSkillsDone(skillDone);
    std::vector<SkillType>::iterator pending = std::find(mSkillPending.begin(), mSkillPending.end(), type);
    if(pending != mSkillPending.end())
    {
        mSkillPending.erase(pending);
        setSkillTree(mSkillPending);
    }

    // Tells the player a new room/trap/spell is available.
    if(notify &&
       (getPlayer() != nullptr) &&
       getPlayer()->getIsHuman() &&
       !getPlayer()->getHasLost())
    {
        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::chatServer, getPlayer());

        const std::string msg = Translation::makeReference("msg.skill.available",
            {{"skill", Skills::skillTypeToReference(type)}});
        serverNotification->mPacket << msg << EventShortNoticeType::aboutSkills;
        ODServer::getSingleton().queueServerNotification(serverNotification);

        // The keeper names what the research brought by the tab of the research tree: a room, a spell, or a trap or door
        const SkillTab tab = SkillManager::getSkillTab(type);
        if(tab == SkillTab::rooms)
            mGameMap->fireKeeperLine(getPlayer(), SoundRelativeKeeperStatements::NewRoom);
        else if(tab == SkillTab::spells)
            mGameMap->fireKeeperLine(getPlayer(), SoundRelativeKeeperStatements::NewSpell);
        else
            mGameMap->fireKeeperLine(getPlayer(), SoundRelativeKeeperStatements::NewTrap);
    }

    return true;
}

bool Seat::isSkillNotAllowed(SkillType type) const
{
    return std::find(mSkillNotAllowed.begin(), mSkillNotAllowed.end(), type) != mSkillNotAllowed.end();
}

//! \brief Returns true if the level withholds the free level one start of the skill ([SkillNotFree])
bool Seat::isSkillNotFree(SkillType type) const
{
    return std::find(mSkillNotFree.begin(), mSkillNotFree.end(), type) != mSkillNotFree.end();
}

//! \brief Research points needed to raise the skill to the given level; a withheld free level one skill pays its
//! full level 1 cost. Returns 0 for an unknown skill.
int32_t Seat::getSkillCost(SkillType type, uint32_t level) const
{
    const Skill* skill = SkillManager::getSkill(type);
    if(skill == nullptr)
        return 0;
    return skill->getNeededSkillPoints(level, isSkillNotFree(type));
}

void Seat::setSkillAvailability(SkillType type, bool allowed, bool done)
{
    mSkillDone.erase(std::remove(mSkillDone.begin(), mSkillDone.end(), type), mSkillDone.end());
    mSkillNotAllowed.erase(std::remove(mSkillNotAllowed.begin(), mSkillNotAllowed.end(), type), mSkillNotAllowed.end());
    mSkillPending.erase(std::remove(mSkillPending.begin(), mSkillPending.end(), type), mSkillPending.end());
    if(!allowed)
        mSkillNotAllowed.push_back(type);
    else if(done)
        mSkillDone.push_back(type);
}

bool Seat::isSkillDone(SkillType type) const
{
    for(SkillType skillDone : mSkillDone)
    {
        if(skillDone == type)
            return true;
    }

    return false;
}

//! \brief The highest level research can give an entry in this level: the cap of a campaign level or 3.
uint32_t Seat::getResearchLevelMax() const
{
    return CampaignLevelRules::researchLevelMax(mGameMap->getResearchLevelCap());
}

uint32_t Seat::getSkillLevel(SkillType type) const
{
    if(!isSkillDone(type))
        return 0;
    std::map<SkillType, uint32_t>::const_iterator level = mResearchLevels.find(type);
    return level == mResearchLevels.end() ? 1 : level->second;
}

uint32_t Seat::getQueuedSkillLevel(SkillType type, const std::vector<std::pair<SkillType, int> >& queuedBefore) const
{
    uint32_t level = getSkillLevel(type);
    for(const std::pair<SkillType, int>& queued : queuedBefore)
    {
        if((queued.first == type) && (queued.second > static_cast<int>(level)))
            level = static_cast<uint32_t>(queued.second);
    }
    return level;
}

std::vector<std::pair<SkillType, int> > Seat::getQueuedLevels(const std::vector<SkillType>& queue) const
{
    std::vector<std::pair<SkillType, int> > levels;
    for(SkillType type : queue)
        levels.push_back(std::make_pair(type, static_cast<int>(getSkillLevel(type)) + 1));
    return levels;
}

//! \brief Returns the reason research is blocked, using the configured tab shares and the research level cap of the
//! level. Level 1 of the research Portal is never researched (the seat gets it with its first claimed portal) and the
//! research Portal does not count among the entries of the tab gates of the other entries.
const char* Seat::getResearchGateFailure(SkillType type, int level, const std::vector<std::pair<SkillType, int> >& queuedBefore) const
{
    static const char* const REASON_NOT_ALLOWED = "not allowed by the level";
    static const char* const REASON_PARENT_MISSING = "parent missing";
    static const char* const REASON_TAB_NEEDS_MORE = "tab needs more entries at level 1";
    static const char* const REASON_COMES_WITH_PORTAL = "level 1 comes with the first claimed portal";

    const Skill* skill = SkillManager::getSkill(type);
    // A campaign level can cap the research level (ResearchLevelCap, CampaignLevelRules)
    if((skill == nullptr) || Skills::isRewardSkill(type) || isSkillNotAllowed(type) ||
       !CampaignLevelRules::isResearchLevelAllowed(level, mGameMap->getResearchLevelCap()))
        return REASON_NOT_ALLOWED;

    // The portal rule: only levels 2 and 3 of the research Portal are researched
    if((type == SkillType::roomPortal) && !CampaignLevelRules::isPortalResearchLevel(level, mGameMap->getResearchLevelCap()))
        return REASON_COMES_WITH_PORTAL;

    // The entry has to be at the level before the asked one
    if(static_cast<int>(getQueuedSkillLevel(type, queuedBefore)) != level - 1)
        return REASON_PARENT_MISSING;

    if(level == 1)
    {
        // Every parent needs level 1; a parent the level does not allow counts as fulfilled
        for(const Skill* parent : skill->getDependencies())
        {
            if(isSkillNotAllowed(parent->getType()))
                continue;
            if(getQueuedSkillLevel(parent->getType(), queuedBefore) < 1)
                return REASON_PARENT_MISSING;
        }
        return nullptr;
    }

    // Levels 2 and 3 need a share of the allowed entries of the tab at level 1: half (rounded up) for level 2, all for level 3
    std::vector<SkillType> tabSkills;
    SkillManager::listTabSkills(SkillManager::getSkillTab(type), tabSkills);
    uint32_t nbAllowed = 0;
    uint32_t nbAtLevelOne = 0;
    for(SkillType tabSkill : tabSkills)
    {
        // The research Portal is no entry of the gate: its level 1 is not researched but comes with a portal
        if(isSkillNotAllowed(tabSkill) || (tabSkill == SkillType::roomPortal))
            continue;
        ++nbAllowed;
        if(getQueuedSkillLevel(tabSkill, queuedBefore) >= 1)
            ++nbAtLevelOne;
    }
    const uint32_t nbNeeded = static_cast<uint32_t>(std::ceil(nbAllowed *
        (level == RESEARCH_LEVEL_SECOND ? ConfigManager::getSingleton().getResearchLevel2TabShare() :
        ConfigManager::getSingleton().getResearchLevel3TabShare())));
    if(nbAtLevelOne < nbNeeded)
        return REASON_TAB_NEEDS_MORE;

    return nullptr;
}

bool Seat::canResearchLevel(SkillType type, int level, const std::vector<std::pair<SkillType, int> >& queuedBefore) const
{
    return getResearchGateFailure(type, level, queuedBefore) == nullptr;
}

void Seat::addFreeLevelOneSkills(std::vector<SkillType>& skills) const
{
    for(uint32_t index = 1; index < static_cast<uint32_t>(SkillType::countSkill); ++index)
    {
        const SkillType type = static_cast<SkillType>(index);
        const Skill* skill = SkillManager::getSkill(type);
        if((skill == nullptr) || !skill->isFreeLevelOne() || isSkillNotAllowed(type) || isSkillNotFree(type))
            continue;
        if(std::find(skills.begin(), skills.end(), type) != skills.end())
            continue;

        skills.push_back(type);
    }
}

void Seat::setResearchLevels(const std::map<SkillType, uint32_t>& levels)
{
    mResearchLevels.clear();
    for(const std::pair<const SkillType, uint32_t>& entry : levels)
    {
        if(isSkillDone(entry.first) && entry.second >= 1 && entry.second <= 3)
            mResearchLevels.insert(entry);
    }
    mGuiSkillNeedsRefresh = true;
}

void Seat::completeResearch(SkillType type)
{
    const uint32_t level = getSkillLevel(type);
    if(level == 0)
        addSkill(type);
    else if(level < 3)
    {
        mResearchLevels[type] = level + 1;
        setSkillsDone(mSkillDone);
        if(getPlayer() != nullptr && getPlayer()->getIsHuman() && !getPlayer()->getHasLost())
        {
            ServerNotification* notice = new ServerNotification(ServerNotificationType::chatServer, getPlayer());
            notice->mPacket << Translation::makeReference("msg.skill.level",
                {{"skill", Skills::skillTypeToReference(type)}, {"level", Helper::toString(level + 1)}})
                << EventShortNoticeType::aboutSkills;
            ODServer::getSingleton().queueServerNotification(notice);
        }
    }
    std::vector<SkillType>::iterator pending = std::find(mSkillPending.begin(), mSkillPending.end(), type);
    if(pending != mSkillPending.end())
        mSkillPending.erase(pending);
}

uint32_t Seat::isSkillPending(SkillType skillType) const
{
    uint32_t queueNumber = 1;
    for (SkillType pending : mSkillPending)
    {
        if (pending == skillType)
            return queueNumber;
        ++queueNumber;
    }
    return 0;
}

SkillType Seat::getFirstSkillPending() const
{
    if(mSkillPending.empty())
        return SkillType::nullSkillType;

    return mSkillPending.at(0);
}

//! \brief Deposits whole merchant proceeds and retains their fractional remainder across deals and saves.
void Seat::addMerchantGold(double amount)
{
    mMerchantGoldRemainder += amount;
    const int32_t whole = static_cast<int32_t>(std::floor(mMerchantGoldRemainder));
    mMerchantGoldRemainder -= whole;
    if(whole > 0) mGameMap->addGoldToSeat(whole, getId());
}

//! \brief Keeps the last twenty deals seat-wide, including non-potion deals in the brewing lookback.
void Seat::recordMerchantDeal(const std::string& text, const std::string& potion, bool soldToBuyer)
{
    static const size_t HISTORY_SIZE = 20;
    mMerchantHistory.push_back(text);
    mMerchantPotionHistory.push_back(std::make_pair(potion, soldToBuyer));
    while(mMerchantHistory.size() > HISTORY_SIZE) mMerchantHistory.pop_front();
    while(mMerchantPotionHistory.size() > HISTORY_SIZE) mMerchantPotionHistory.pop_front();
}

//! \brief Stores one existing special type, excluding skill books and workshop item boxes.
void Seat::addStoredSpecial(GiftBoxType type, uint32_t amount)
{
    if(type <= GiftBoxType::skill || type >= GiftBoxType::item)
        return;
    uint32_t index = static_cast<uint32_t>(type);
    mStoredSpecialBoxes.push_back(std::pair<int32_t, uint32_t>(static_cast<int32_t>(type), amount));
    if(mStoredSpecials.size() <= index)
        mStoredSpecials.resize(static_cast<uint32_t>(GiftBoxType::nbTypes), 0);

    ++mStoredSpecials[index];
    if(getPlayer() != nullptr && !getPlayer()->getIsHuman())
    {
        AiEvent event = {AiEventType::SpecialStored, nullptr, nullptr, -1,
            static_cast<double>(amount), mGameMap->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
        mGameMap->notifyAi(*getPlayer(), event);
    }
}

//! \brief Reads the amount of the next stored special without consuming it.
uint32_t Seat::getStoredSpecialAmount(GiftBoxType type) const
{
    for(const std::pair<int32_t, uint32_t>& box : mStoredSpecialBoxes)
        if(box.first == static_cast<int32_t>(type))
            return box.second;
    return 0;
}

//! \brief Uses only stored special bonuses, never workshop-only item boxes.
bool Seat::useStoredSpecial(GiftBoxType type)
{
    if(type <= GiftBoxType::skill || type >= GiftBoxType::item)
        return false;
    std::vector<std::pair<int32_t, uint32_t> >::iterator it = mStoredSpecialBoxes.begin();
    while((it != mStoredSpecialBoxes.end()) && (it->first != static_cast<int32_t>(type)))
        ++it;

    if(it == mStoredSpecialBoxes.end())
        return false;

    uint32_t amount = it->second;
    mStoredSpecialBoxes.erase(it);
    --mStoredSpecials[static_cast<uint32_t>(type)];

    // Workers and left over gold appear at the dungeon heart
    Tile* tile = nullptr;
    std::vector<Room*> hearts = mGameMap->getRoomsByTypeAndSeat(RoomType::dungeonTemple, this);
    if(!hearts.empty())
        tile = hearts[0]->getCentralTile();

    GiftBoxBonus::applyBonus(mGameMap, this, type, amount, tile);
    return true;
}

void Seat::addSkillPoints(int32_t points)
{
    // Even if we are not searching anything, we allow to bring back a skill book if
    // we find any
    mSkillPoints += points;
    if(mCurrentSkill == nullptr)
    {
        mCurrentSkillType = SkillType::nullSkillType;
        return;
    }

    while(mCurrentSkill != nullptr)
    {
        const SkillType type = mCurrentSkill->getType();
        const int32_t cost = getSkillCost(type, getSkillLevel(type) + 1);
        if(mSkillPoints < cost)
        {
            mCurrentSkillType = type;
            mCurrentSkillProgress = static_cast<float>(mSkillPoints) / static_cast<float>(cost);
            break;
        }
        mSkillPoints -= cost;
        completeResearch(type);
        setSkillTree(mSkillPending);
    }
}

//! \brief Adds fractional skill points: the whole part is added at once, the fraction is kept for the next call.
void Seat::addSkillPoints(double points)
{
    if(points < 0.0)
        return;

    mSkillPointsRemainder += points;
    const double whole = std::floor(mSkillPointsRemainder);
    mSkillPointsRemainder -= whole;
    addSkillPoints(static_cast<int32_t>(whole));
}

bool Seat::getCurrentSkillProgress(SkillType& type, float& progress) const
{
    if(mCurrentSkillType == SkillType::nullSkillType)
        return false;

    type = mCurrentSkillType;
    progress = mCurrentSkillProgress;
    return true;
}

//! \brief Selects the next research and reports an empty available research queue.
void Seat::setNextSkill(SkillType skilledType)
{
    if(!mGameMap->isServerGameMap())
        return;

    mCurrentSkill = nullptr;
    if(mSkillPending.empty())
    {
        mCurrentSkillType = SkillType::nullSkillType;

        // Notify the player that no skill is in the queue if there are still available skills
        if(SkillManager::isAllSkillsDoneForSeat(this))
            return;

        if(getPlayer() == nullptr)
            return;
        if(getNbRooms(RoomType::library) <= 0)
            return;

        getPlayer()->notifyNoSkillInQueue();
        return;
    }

    // We search for the first pending skill we don't own a corresponding SkillEntity
    SkillType skillType = SkillType::nullSkillType;
    for(SkillType pending : mSkillPending)
    {
        if(pending == skilledType)
            continue;

        skillType = pending;

        if(skillType != SkillType::nullSkillType)
            break;
    }

    if(skillType == SkillType::nullSkillType)
    {
        mCurrentSkillType = SkillType::nullSkillType;
        return;
    }

    // We have found a fitting skill. We retrieve the corresponding Skill
    // object and start working on that
    mCurrentSkill = SkillManager::getSkill(skillType);
    if(mCurrentSkill == nullptr)
    {
        mCurrentSkillType = SkillType::nullSkillType;
        return;
    }

    mCurrentSkillType = mCurrentSkill->getType();
    const int32_t cost = getSkillCost(skillType, getSkillLevel(skillType) + 1);
    mCurrentSkillProgress = cost > 0 ? std::min(1.0f, static_cast<float>(mSkillPoints) / cost) : 0.0f;
}

void Seat::setSkillsDone(const std::vector<SkillType>& skills)
{
    mSkillDone = skills;
    // Completed unlocks remain researchable until their final level.
    for(std::map<SkillType, uint32_t>::iterator it = mResearchLevels.begin(); it != mResearchLevels.end();)
    {
        if(!isSkillDone(it->first))
            it = mResearchLevels.erase(it);
        else
            ++it;
    }

    if(mGameMap->isServerGameMap())
    {
        if((getPlayer() != nullptr) && getPlayer()->getIsHuman())
        {
            // We notify the client
            ServerNotification *serverNotification = new ServerNotification(
                ServerNotificationType::skillsDone, getPlayer());

            uint32_t nbItems = mSkillDone.size();
            serverNotification->mPacket << nbItems;
            for(SkillType skill : mSkillDone)
                serverNotification->mPacket << skill << getSkillLevel(skill);

            ODServer::getSingleton().queueServerNotification(serverNotification);
        }
    }
    else
    {
        // We notify the mode that the available skills changed. This way, it will
        // be able to update the UI as needed
        mGuiSkillNeedsRefresh = true;
    }
}

//! \brief Sets the research queue; on the server every entry is checked in order (research level cap of the level,
//! parents and tab gates) and an invalid entry is dropped.
void Seat::setSkillTree(const std::vector<SkillType>& skills)
{
    if(mGameMap->isServerGameMap())
    {
        // We check each skill of the vector in order: the entries queued before count as done for the
        // following ones. An invalid entry is dropped with a warning, the valid ones are kept
        std::vector<SkillType> validSkills;
        std::vector<std::pair<SkillType, int> > queuedBefore;
        for(SkillType skillType : skills)
        {
            const int level = static_cast<int>(getSkillLevel(skillType)) + 1;
            if((level > static_cast<int>(getResearchLevelMax())) || (getQueuedSkillLevel(skillType, queuedBefore) >= static_cast<uint32_t>(level)))
            {
                OD_LOG_WRN("Skill " + Skills::toString(skillType) + " dropped from the research queue: duplicate or maximum level");
                continue;
            }

            const char* failure = getResearchGateFailure(skillType, level, queuedBefore);
            if(failure != nullptr)
            {
                OD_LOG_WRN("Skill " + Skills::toString(skillType) + " dropped from the research queue: " + failure);
                continue;
            }

            // This skill is valid. We add it in the list and we check if the next one also is
            validSkills.push_back(skillType);
            queuedBefore.push_back(std::make_pair(skillType, level));
        }

        mSkillPending = validSkills;
        if((getPlayer() != nullptr) && getPlayer()->getIsHuman())
        {
            // We notify the client
            ServerNotification *serverNotification = new ServerNotification(
                ServerNotificationType::skillTree, getPlayer());

            uint32_t nbItems = mSkillPending.size();
            serverNotification->mPacket << nbItems;
            for(SkillType skill : mSkillPending)
                serverNotification->mPacket << skill;

            ODServer::getSingleton().queueServerNotification(serverNotification);
        }

        // We start working on the skill tree
        setNextSkill(SkillType::nullSkillType);
    }
    else
    {
        // On client side, no need to check if the skill tree is allowed
        mSkillPending = skills;

        // Makes the client gui update.
        mGuiSkillNeedsRefresh = true;
    }
}

TileStateNotified* Seat::getTileStateNotified(Tile* tile)
{
    std::map<Tile*, TileStateNotified>::iterator it = mTilesStates.find(tile);
    if(it != mTilesStates.end())
        return &it->second;

    it = mDraggableTilesStates.find(tile);
    if(it != mDraggableTilesStates.end())
        return &it->second;

    return nullptr;
}

//! \brief Records a tile's visible appearance and owner for this seat.
void Seat::updateTileStateForSeat(Tile* tile, bool hideSeatId)
{
    // Looking the tile up with operator[] used to create a default state for it in the game
    // map even when it belonged to the draggable container, and the update below then went
    // to that stray entry rather than to the container's own.
    std::map<Tile*,TileStateNotified>::iterator jj =  mTilesStates.find(tile);
    if(   jj == mTilesStates.end() )
    {
        jj = mDraggableTilesStates.find(tile);
        if( jj == mDraggableTilesStates.end())
        {
            OD_LOG_ERR("Tile=" + Tile::displayAsString(tile));
            return;
        }
    }
    
    jj->second.mTileVisual = tile->getTileVisual();
    // A building that is still hidden from this seat looks like a wall to it
    if((tile->getCoveringBuilding() != nullptr) &&
       tile->getCoveringBuilding()->appearsAsWallForSeat(tile, this))
    {
        jj->second.mTileVisual = TileVisual::claimedFull;
    }

    switch(jj->second.mTileVisual)
    {
        case TileVisual::claimedFull:
        case TileVisual::claimedGround:
        case TileVisual::dungeonTempleRoom:
        case TileVisual::dormitoryRoom:
        case TileVisual::treasuryRoom:
        case TileVisual::portalRoom:
        case TileVisual::workshopRoom:
        case TileVisual::trainingHallRoom:
        case TileVisual::libraryRoom:
        case TileVisual::hatcheryRoom:
        case TileVisual::cryptRoom:
        case TileVisual::portalWaveRoom:
        case TileVisual::prisonRoom:
        case TileVisual::arenaRoom:
        case TileVisual::casinoRoom:
        case TileVisual::tortureRoom:         
        case TileVisual::guardRoom:
        case TileVisual::templeRoom:
        case TileVisual::toiletRoom:
        case TileVisual::tavernRoom:
        case TileVisual::spaRoom:
        // The ghost room owner is remembered for humans too: the ghost hunters button needs the own room tiles
        case TileVisual::ghostRoom:
        // The owner of the merchant, herb garden, alchemy laboratory and infirmary is remembered for humans too: a
        // room without owner flashes in changing colours on the minimap like an unclaimed one (decision 991)
        case TileVisual::merchantRoom:
        case TileVisual::herbGardenRoom:
        case TileVisual::alchemyLabRoom:
        case TileVisual::infirmaryRoom:
            if(tile->getSeat() == nullptr)
            {
                OD_LOG_ERR("Tile=" + Tile::displayAsString(tile));
            }
            else
            {
                jj->second.mSeatIdOwner = tile->getSeat()->getId();
            }
            break;
        case TileVisual::waterGround:
        case TileVisual::lavaGround:
            if(tile->getCoveringBuilding() != nullptr)
            {
                if(tile->getSeat() == nullptr)
                {
                    OD_LOG_ERR("Tile=" + Tile::displayAsString(tile));
                }
                else
                {
                    jj->second.mSeatIdOwner = tile->getSeat()->getId();
                }
            }
            break;
        default:
            jj->second.mSeatIdOwner = -1;
            break;
    }

    if(tile->getCoveringBuilding() == jj->second.mBuilding)
        return;

    // If we are hiding seat id, we do not notify the building about vision
    // so that it doesn't send the building seat id
    if((jj->second.mBuilding != nullptr) && !hideSeatId)
        jj->second.mBuilding->notifySeatVision(tile, this);

    if((tile->getCoveringBuilding() != nullptr) &&
        (tile->getCoveringBuilding()->isTileVisibleForSeat(tile, this)))
    {
        jj->second.mBuilding = tile->getCoveringBuilding();
        if(!hideSeatId)
            jj->second.mBuilding->notifySeatVision(tile, this);
    }
    else
    {
        jj->second.mBuilding = nullptr;
    }
}

void Seat::setVisibleBuildingOnTile(Building* building, Tile* tile)
{
    if(getPlayer() == nullptr)
        return;
    if(!getPlayer()->getIsHuman())
        return;

    TileStateNotified* tileState = getTileStateNotified(tile);
    if(tileState == nullptr)
    {
        OD_LOG_ERR("Tile=" + Tile::displayAsString(tile));
        return;
    }

    if(building == tileState->mBuilding)
        return;

    tileState->mBuilding = building;
    tileState->mSeatIdOwner = building->getSeat()->getId();
}

void Seat::exportTileToPacket(ODPacket& os, Tile* tile,
        bool hideSeatId) 
{
    if(getPlayer() == nullptr)
    {
        OD_LOG_ERR("SeatId=" + Helper::toString(getId()));
        return;
    }
    if(!getPlayer()->getIsHuman())
    {
        OD_LOG_ERR("SeatId=" + Helper::toString(getId()));
        return;
    }


    // A tile in neither map used to get a default state created for it in the game map;
    // exporting a default is kept, creating the entry is not.
    TileStateNotified defaultState;
    TileStateNotified* tileStatePtr = getTileStateNotified(tile);
    if(tileStatePtr == nullptr)
    {
        OD_LOG_ERR("Tile=" + Tile::displayAsString(tile));
        tileStatePtr = &defaultState;
    }
    TileStateNotified& tileState = *tileStatePtr;

    int tileSeatId = -1;
    // We only pass the tile seat to the client if the tile is fully claimed
    if(!hideSeatId)
    {
        switch(tileState.mTileVisual)
        {
            case TileVisual::claimedGround:
            case TileVisual::claimedFull:
            case TileVisual::dungeonTempleRoom:
            case TileVisual::dormitoryRoom:
            case TileVisual::treasuryRoom:
            case TileVisual::portalRoom:
            case TileVisual::workshopRoom:
            case TileVisual::trainingHallRoom:
            case TileVisual::libraryRoom:
            case TileVisual::hatcheryRoom:
            case TileVisual::cryptRoom:
            case TileVisual::portalWaveRoom:
            case TileVisual::prisonRoom:
            case TileVisual::arenaRoom:
            case TileVisual::casinoRoom:
            case TileVisual::tortureRoom:
            case TileVisual::guardRoom:
            case TileVisual::templeRoom:
            case TileVisual::toiletRoom:
            case TileVisual::tavernRoom:
            case TileVisual::spaRoom:
                
                tileSeatId = tileState.mSeatIdOwner;
                break;
            // The client finds the keeper's own ghost rooms by the tile owner (ghost hunters button, decision 825);
            // a state stored before the owner was remembered for humans still has -1, the own room is always known
            case TileVisual::ghostRoom:
                tileSeatId = tileState.mSeatIdOwner;
                if(tileSeatId == -1 && tile->getSeat() == this && tile->getTileVisual() == TileVisual::ghostRoom)
                    tileSeatId = getId();
                break;
            // The owner of these rooms is sent like that of the other rooms (decision 991); a state stored before the
            // owner was remembered for humans still has -1, the own room is always known
            case TileVisual::merchantRoom:
            case TileVisual::herbGardenRoom:
            case TileVisual::alchemyLabRoom:
            case TileVisual::infirmaryRoom:
                tileSeatId = tileState.mSeatIdOwner;
                if(tileSeatId == -1 && tile->getSeat() == this && tile->getTileVisual() == tileState.mTileVisual)
                    tileSeatId = getId();
                break;
            case TileVisual::waterGround:
            case TileVisual::lavaGround:
                if(tileState.mBuilding != nullptr)
                    tileSeatId = tileState.mSeatIdOwner;
                break;
            default:
                break;
        }
    }

    std::string meshName;

    if((tileState.mBuilding != nullptr) &&
       !tileState.mBuilding->getMeshName().empty())
    {
        meshName = tileState.mBuilding->getMeshName() + ".mesh";
    }
    else
    {
        // We set an empty mesh so that the client can compute the tile itself
        meshName.clear();
    }
    bool isRoom = false;
    bool isTrap = false;
    bool displayTileMesh = true;
    bool colorCustomMesh = false;
    bool hasBridge = false;

    uint32_t refundPriceRoom = 0;
    uint32_t refundPriceTrap = 0;
    if(tileState.mBuilding != nullptr)
    {
        displayTileMesh = tileState.mBuilding->displayTileMesh();
        colorCustomMesh = tileState.mBuilding->colorCustomMesh();

        if(tileState.mBuilding->getObjectType() == GameEntityType::room)
        {
            isRoom = true;
            Room* room = static_cast<Room*>(tileState.mBuilding);
            if(room->getSeat() == this)
                refundPriceRoom = (RoomManager::costPerTile(room->getType()) / 2);

            hasBridge = room->isBridge();
        }
        else if(tileState.mBuilding->getObjectType() == GameEntityType::trap)
        {
            isTrap = true;
            Trap* trap = static_cast<Trap*>(tileState.mBuilding);
            if(trap->getSeat() == this)
                refundPriceTrap = (TrapManager::costPerTile(trap->getType()) / 2);
        }
    }
    os << isRoom;
    os << isTrap;
    os << refundPriceRoom;
    os << refundPriceTrap;
    os << displayTileMesh;
    os << colorCustomMesh;
    os << hasBridge;
    os << tileSeatId;
    os << meshName;
    os << tileState.mTileVisual;

    // The gold density travels last (read in Tile::updateFromPacket). Only a gold wall the seat knows about shows it.
    uint32_t goldDensity = Tile::GOLD_DENSITY_DEFAULT;
    if(tileState.mTileVisual == TileVisual::goldFull)
        goldDensity = tile->getGoldDensity();
    os << goldDensity;
}

//! \brief Looks for a pile first (not in rooms workers never clean), then for a room that needs cleaning.
bool Seat::hasDirtToClean() const
{
    if(mGameMap == nullptr)
        return false;

    for(RenderedMovableEntity* entity : mGameMap->getRenderedMovableEntities())
    {
        if((entity == nullptr) || (entity->getObjectType() != GameEntityType::dirtPileEntity))
            continue;

        DirtPileEntity* dirtPile = static_cast<DirtPileEntity*>(entity);
        // Piles and vomit are cleaned as piles, blood dries by itself
        if(dirtPile->getKind() == DirtPileKind::blood)
            continue;

        Tile* tile = dirtPile->getPositionTile();
        if((tile != nullptr) && (tile->getSeat() == this) && CreatureActionSearchDirtToClean::isPileCleanable(*tile))
            return true;
    }

    for(Room* room : mGameMap->getRooms())
    {
        if((room->getSeat() == this) && room->needsCleaning())
            return true;
    }

    return false;
}

void Seat::notifyBuildingRemovedFromGameMap(Building* building, Tile* tile)
{
    if(getPlayer() == nullptr)
        return;
    if(!getPlayer()->getIsHuman())
        return;
    TileStateNotified* tileState = getTileStateNotified(tile);
    if(tileState == nullptr)
    {
        OD_LOG_ERR("Tile=" + Tile::displayAsString(tile));
        return;
    }
    if(tileState->mBuilding == building)
        tileState->mBuilding = nullptr;
}

void Seat::tileMarkedDiggingNotifiedToPlayer(Tile* tile, bool isDigSet)
{
    if(getPlayer() == nullptr)
        return;
    // AI seats keep the flag too (no client message), so the vision check can drop marks on tiles
    // that stopped being diggable; their state entry for a never seen tile is created here
    TileStateNotified* tileState = getPlayer()->getIsHuman() ? getTileStateNotified(tile) : &mTilesStates[tile];
    if(tileState == nullptr)
    {
        OD_LOG_ERR("Tile=" + Tile::displayAsString(tile));
        return;
    }
    tileState->mMarkedForDigging = isDigSet;
}

//! \brief Tells whether the place beyond the map edge is marked for digging by this seat.
bool Seat::isEdgePlaceMarked(int x, int y) const
{
    return mEdgeDigMarks.find(std::pair<int, int>(x, y)) != mEdgeDigMarks.end();
}

//! \brief Marks or unmarks a place beyond the map edge for digging; a place out of reach is ignored.
bool Seat::setEdgePlaceMarked(int x, int y, bool isDigSet)
{
    if(!EdgePlaces::isMarkable(x, y, mGameMap->getMapSizeX(), mGameMap->getMapSizeY()))
        return false;

    const std::pair<int, int> place(x, y);
    if(isDigSet)
        return mEdgeDigMarks.insert(place).second;

    return mEdgeDigMarks.erase(place) > 0;
}

bool Seat::isTileDiggableForClient(Tile* tile) const
{
    if(!getPlayer()->getIsHuman())
        return false;

    const TileStateNotified& tileState = mTilesStates.at(tile);
    // Handle non claimed
    switch(tileState.mTileVisual)
    {
        case TileVisual::dungeonTempleRoom:
        case TileVisual::dormitoryRoom:
        case TileVisual::treasuryRoom:
        case TileVisual::portalRoom:
        case TileVisual::workshopRoom:
        case TileVisual::trainingHallRoom:
        case TileVisual::libraryRoom:
        case TileVisual::hatcheryRoom:
        case TileVisual::cryptRoom:
        case TileVisual::portalWaveRoom:
        case TileVisual::prisonRoom:
        case TileVisual::arenaRoom:
        case TileVisual::casinoRoom:
        case TileVisual::tortureRoom:        
        case TileVisual::guardRoom:
        case TileVisual::templeRoom:
        case TileVisual::toiletRoom:
        case TileVisual::tavernRoom:
        case TileVisual::spaRoom:
        case TileVisual::claimedGround:
        case TileVisual::dirtGround:
        case TileVisual::goldGround:
        case TileVisual::lavaGround:
        case TileVisual::waterGround:
        case TileVisual::rockGround:
        case TileVisual::gemGround:
        case TileVisual::manaWellGround:
        case TileVisual::rockFull:
            return false;
        case TileVisual::goldFull:
        case TileVisual::dirtFull:
        case TileVisual::gemFull:
            return true;
        default:
            break;
    }

    // Should be claimed tile
    if(tileState.mTileVisual != TileVisual::claimedFull)
    {
        OD_LOG_ERR("mTileVisual=" + Tile::tileVisualToString(tileState.mTileVisual));
        return false;
    }

    // It is claimed. If it is by the given seat team, it can be dug
    Seat* seat = mGameMap->getSeatById(tileState.mSeatIdOwner);
    if(!canOwnedTileBeClaimedBy(seat))
        return true;

    return false;
}

//! \brief Queues every AI arrival and announces a human class only once; the history survives saves.
void Seat::notifyCreatureArrival(const std::string& creatureClassName)
{
    if(getPlayer() != nullptr && !getPlayer()->getIsHuman())
    {
        int fightersBefore = 0;
        for(Creature* creature : mGameMap->getCreaturesBySeat(this))
            if(creature->isAlive() && !creature->getDefinition()->isWorker()) ++fightersBefore;
        const CreatureDefinition* arrived = mGameMap->getClassDescription(creatureClassName);
        if(arrived != nullptr && !arrived->isWorker()) --fightersBefore;
        AiEvent event = {AiEventType::CreatureArrived, nullptr, nullptr, -1, static_cast<double>(fightersBefore),
            mGameMap->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
        mGameMap->notifyAi(*getPlayer(), event);
    }
    if((getPlayer() == nullptr) || !getPlayer()->getIsHuman() || getPlayer()->getHasLost())
        return;
    if(std::find(mAnnouncedCreatureClasses.begin(), mAnnouncedCreatureClasses.end(), creatureClassName) !=
       mAnnouncedCreatureClasses.end())
        return;

    mAnnouncedCreatureClasses.push_back(creatureClassName);
    getPlayer()->notifyNewCreatureType(creatureClassName);
    std::vector<Seat*> seats;
    seats.push_back(this);
    mGameMap->fireRelativeSound(seats, SoundRelativeKeeperStatements::CreatureNew);
}

//! \brief Selects an eligible fighter class without announcing an arrival before it exists.
const CreatureDefinition* Seat::getNextFighterClassToSpawn(const GameMap& gameMap, const ConfigManager& configManager)
{
    std::vector<std::pair<const CreatureDefinition*, int32_t> > defSpawnable;
    int32_t nbPointsTotal = 0;
    for(std::pair<const CreatureDefinition*, bool>& def : mSpawnPool)
    {
        // Only check for fighter creatures.
        if (!def.first || def.first->isWorker())
            continue;

        // A level script can keep a creature class away from this seat
        if(gameMap.getLevelScript().isCreatureBlocked(getId(), def.first->getClassName()))
            continue;

        // The skirmish settings can limit the number of creatures of one class
        const uint32_t classLimit = gameMap.getCreatureClassLimit(def.first->getClassName());
        if(classLimit < GameMap::SKIRMISH_CREATURE_LIMIT_NONE)
        {
            uint32_t nbCreaturesOfClass = 0;
            for(const Creature* creature : gameMap.getCreatures())
            {
                if((creature->getSeat() == this) && (creature->getDefinition()->getClassName() == def.first->getClassName()) && creature->isAlive())
                    ++nbCreaturesOfClass;
            }
            if(nbCreaturesOfClass >= classLimit)
                continue;
        }

        const std::vector<const SpawnCondition*>& conditions = configManager.getCreatureSpawnConditions(def.first);
        int32_t nbPointsConditions = 0;
        for(const SpawnCondition* condition : conditions)
        {
            int32_t nbPointsCondition = 0;
            if(!condition->computePointsForSeat(gameMap, *this, nbPointsCondition))
            {
                nbPointsConditions = -1;
                break;
            }
            nbPointsConditions += nbPointsCondition;
        }

        // Check if the creature can spawn. nbPointsConditions < 0 can happen if a condition is not met or if there are too many
        // negative points. In both cases, we don't want the creature to spawn
        if(nbPointsConditions < 0)
            continue;

        // Check if it is the first time this conditions have been fulfilled. If yes, we force this creature to spawn
        if(!def.second && !conditions.empty())
        {
            def.second = true;

            return def.first;
        }
        nbPointsConditions += configManager.getBaseSpawnPoint();
        defSpawnable.push_back(std::pair<const CreatureDefinition*, int32_t>(def.first, nbPointsConditions));
        nbPointsTotal += nbPointsConditions;
    }

    if(defSpawnable.empty())
        return nullptr;

    // We choose randomly a creature to spawn according to their points
    int32_t cpt = Random::Int(0, nbPointsTotal - 1);
    for(std::pair<const CreatureDefinition*, int32_t>& def : defSpawnable)
    {
        if(cpt < def.second)
            return def.first;

        cpt -= def.second;
    }

    // It is not normal to come here
    OD_LOG_ERR("seatId=" + Helper::toString(getId()));
    return nullptr;
}

//! \brief Returns the tag with the current tile visual name when it holds an older one, e.g. "[/oldName]" -> "[/newName]"
static std::string resolveTileVisualTag(const std::string& tag)
{
    if((tag.size() < 3) || (tag[0] != '[') || (tag[tag.size() - 1] != ']'))
        return tag;

    bool isEndTag = (tag[1] == '/');
    std::string name = tag.substr(isEndTag ? 2 : 1, tag.size() - (isEndTag ? 3 : 2));
    return std::string(isEndTag ? "[/" : "[") + NameAliases::resolve(name) + "]";
}

//! \brief Reads the block of one tile visual if it is next. Returns 1 when read or absent, 0 at [/Seat], -1 when invalid.
int Seat::readTilesVisualInitialStates(TileVisual tileVisual, std::istream& is)
{
    // We check if it is the Seat end tag
    std::string str;
    std::streampos position = is.tellg();
    if(!(is >> str))
    {
        OD_LOG_INF("WARNING: the tile visual blocks of seat id=" + Helper::toString(mId) + " end without [/Seat]");
        return -1;
    }
    if (str == "[/Seat]")
        return 0;

    str = resolveTileVisualTag(str);

    if(str != "[" + Tile::tileVisualToString(tileVisual) + "]")
    {
        // Saves from before a tile visual existed have no block for it: nothing to read.
        // A wrong tag still fails later, when the marked tiles block is expected.
        if(position != std::streampos(-1))
        {
            is.seekg(position);
            return 1;
        }


        OD_LOG_INF("WARNING: expected [" + Tile::tileVisualToString(tileVisual) + "] and read " + str);
        return -1;
    }


    while(true)
    {
        if(!(is >> str))
        {
            OD_LOG_INF("WARNING: [" + Tile::tileVisualToString(tileVisual) + "] of seat id=" + Helper::toString(mId)
                + " has no end");
            return -1;
        }
        if(resolveTileVisualTag(str) == "[/" + Tile::tileVisualToString(tileVisual) + "]")
            break;

        std::pair<int, int> tilecoords;
        tilecoords.first = Helper::toInt(str);

        if(!(is >> str))
            return -1;
        tilecoords.second = Helper::toInt(str);

        int seatId;
        if(!(is >> seatId))
            return -1;

        TileStateNotified& tileState = mTilesStateLoaded[tilecoords];
        tileState.mTileVisual = tileVisual;
        tileState.mSeatIdOwner = seatId;
    }

    return 1;
}

void Seat::setPlayerSettings(bool koCreatures)
{
    mKoCreatures = koCreatures;
    if(!mGameMap->isServerGameMap())
        return;

    if(getPlayer() == nullptr)
        return;

    // We send a message to the client to update his settings
    ServerNotification *serverNotification = new ServerNotification(
        ServerNotificationType::setPlayerSettings, getPlayer());

    serverNotification->mPacket << mKoCreatures;
    ODServer::getSingleton().queueServerNotification(serverNotification);
}

KeeperAIType Seat::playerIdToAIType(int32_t playerId)
{
    int32_t value = playerId - Seat::PLAYER_TYPE_INACTIVE_ID - 1;
    if(value >= static_cast<int32_t>(KeeperAIType::nbAI))
        return KeeperAIType::nbAI;

    return static_cast<KeeperAIType>(value);
}

//! \brief Returns the player ID reserved for an AI level.
int32_t Seat::aITypeToPlayerId(KeeperAIType type)
{
    return KeeperAITypes::toPlayerId(type);
}

//! \brief Takes and clears the AI state loaded from the save.
std::vector<std::string> Seat::takeAiStateLoaded()
{
    std::vector<std::string> result;
    result.swap(mAiStateLoaded);
    return result;
}
