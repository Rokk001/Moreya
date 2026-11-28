/*
 * Copyright (C) 2026 OpenDungeons Team
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "sound/KeeperLines.h"

#include <algorithm>

const std::string KeeperLines::FAMILY_PREFIX = "Keeper/";
const double KeeperLines::REPEAT_PAUSE_SECONDS = 30.0;
const double KeeperLines::LONG_REPEAT_PAUSE_SECONDS = 60.0;
const unsigned int KeeperLines::MAX_WAITING_LINES = 2;
const double KeeperLines::RAID_WARNING_SECONDS = 10.0;

namespace
{
//! \brief True when the family is one of the count families of the list.
bool isOneOf(const std::string& family, const std::string* const list, size_t count)
{
    for(size_t i = 0; i < count; ++i)
    {
        if(list[i] == family)
            return true;
    }
    return false;
}
}

//! \brief Keeper families start with "Keeper/".
bool KeeperLines::isKeeperLine(const std::string& family)
{
    return family.compare(0, FAMILY_PREFIX.size(), FAMILY_PREFIX) == 0;
}

//! \brief The danger moments and the moments of the end of a game.
bool KeeperLines::isUrgent(const std::string& family)
{
    static const std::string urgent[] = {
        SoundRelativeKeeperStatements::HeartCritical, SoundRelativeKeeperStatements::HeartUnderAttack,
        SoundRelativeKeeperStatements::WeAreUnderAttack, SoundRelativeKeeperStatements::AllyUnderAttack,
        SoundRelativeKeeperStatements::HeroesComing, SoundRelativeKeeperStatements::RaidGateOpensSoon,
        SoundRelativeKeeperStatements::RaidArrives, SoundRelativeKeeperStatements::RaidLeaderFlees,
        SoundRelativeKeeperStatements::RaidLeaderEscaped, SoundRelativeKeeperStatements::RaidPlunder,
        SoundRelativeKeeperStatements::Jailbreak, SoundRelativeKeeperStatements::CreatureRampaging,
        SoundRelativeKeeperStatements::TimeUp, SoundRelativeKeeperStatements::Victory,
        SoundRelativeKeeperStatements::Defeat, SoundRelativeKeeperStatements::Lost,
        SoundRelativeKeeperStatements::AllyDefeated
    };
    return isOneOf(family, urgent, sizeof(urgent) / sizeof(urgent[0]));
}

//! \brief The long pause for the "pause" moments and the moments that can come many times a minute.
double KeeperLines::getRepeatPauseSeconds(const std::string& family)
{
    static const std::string frequent[] = {
        // Marked "pause" in the lines of the keeper
        SoundRelativeKeeperStatements::CreatureGhost, SoundRelativeKeeperStatements::CreatureUnhappy,
        SoundRelativeKeeperStatements::CasinoWin, SoundRelativeKeeperStatements::ToiletQueue,
        // Can come many times a minute (every hit, every try, every creature)
        SoundRelativeKeeperStatements::HeartUnderAttack, SoundRelativeKeeperStatements::RaidPlunder,
        SoundRelativeKeeperStatements::CreatureRampaging, SoundRelativeKeeperStatements::CreatureFurious,
        SoundRelativeKeeperStatements::CreatureUncontrolled, SoundRelativeKeeperStatements::CreatureLeaving,
        SoundRelativeKeeperStatements::PrisonerSkeleton, SoundRelativeKeeperStatements::PrisonerStarved,
        SoundRelativeKeeperStatements::TortureRevealed, SoundRelativeKeeperStatements::HatcheryEmpty,
        SoundRelativeKeeperStatements::PrisonFull, SoundRelativeKeeperStatements::CryptFull,
        SoundRelativeKeeperStatements::TrainingNoGold, SoundRelativeKeeperStatements::AlchemyIdle,
        SoundRelativeKeeperStatements::ArenaTooSmall, SoundRelativeKeeperStatements::NotEnoughGold,
        SoundRelativeKeeperStatements::NotEnoughMana
    };
    if(isOneOf(family, frequent, sizeof(frequent) / sizeof(frequent[0])))
        return LONG_REPEAT_PAUSE_SECONDS;
    return REPEAT_PAUSE_SECONDS;
}

//! \brief Starts at time 0 without accepted lines.
KeeperLineGate::KeeperLineGate() :
    mTime(0.0)
{
}

//! \brief Adds the seconds to the time of the gate (negative values are ignored).
void KeeperLineGate::advance(double seconds)
{
    if(seconds > 0.0)
        mTime += seconds;
}

//! \brief Drops a family that plays or waits, a family inside its repeat pause and, when the queue is full, every
//! line that is not urgent; otherwise remembers the time and accepts.
bool KeeperLineGate::accept(const std::string& family, const std::vector<std::string>& queuedFamilies)
{
    if(std::find(queuedFamilies.begin(), queuedFamilies.end(), family) != queuedFamilies.end())
        return false;

    std::map<std::string, double>::const_iterator last = mLastAccepted.find(family);
    if((last != mLastAccepted.end()) && (mTime - last->second < KeeperLines::getRepeatPauseSeconds(family)))
        return false;

    // The playing line plus MAX_WAITING_LINES waiting lines fill the queue
    if((queuedFamilies.size() > KeeperLines::MAX_WAITING_LINES) && !KeeperLines::isUrgent(family))
        return false;

    mLastAccepted[family] = mTime;
    return true;
}
