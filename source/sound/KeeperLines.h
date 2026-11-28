/*
 * Copyright (C) 2026 OpenDungeons Team
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef KEEPERLINES_H
#define KEEPERLINES_H

#include <map>
#include <string>
#include <utility>
#include <vector>

//! \brief The voice families of the keeper: one family per moment the keeper speaks at. The recordings of a family lie
//! in "sounds/Relative/<voice>/Keeper/<family>/" of the language packages (see VoiceLanguage.h); the game plays one of
//! them at random.
namespace SoundRelativeKeeperStatements
{
    // Danger
    const std::string HeartCritical = "Keeper/HeartCritical";
    const std::string HeartUnderAttack = "Keeper/HeartUnderAttack";
    const std::string WeAreUnderAttack = "Keeper/WeAreUnderAttack";
    const std::string AllyUnderAttack = "Keeper/AllyUnderAttack";
    const std::string HeroesComing = "Keeper/HeroesComing";
    const std::string RaidGateOpensSoon = "Keeper/RaidGateOpensSoon";
    const std::string RaidArrives = "Keeper/RaidArrives";
    const std::string RaidLeaderFlees = "Keeper/RaidLeaderFlees";
    const std::string RaidLeaderEscaped = "Keeper/RaidLeaderEscaped";
    const std::string RaidPlunder = "Keeper/RaidPlunder";
    const std::string Jailbreak = "Keeper/Jailbreak";
    const std::string CreatureRampaging = "Keeper/CreatureRampaging";
    // Creatures
    const std::string CreatureNew = "Keeper/CreatureNew";
    const std::string CreatureGhost = "Keeper/CreatureGhost";
    const std::string PrisonerSkeleton = "Keeper/PrisonerSkeleton";
    const std::string LichAwakes = "Keeper/LichAwakes";
    const std::string GhostBoxBurst = "Keeper/GhostBoxBurst";
    const std::string TortureRevealed = "Keeper/TortureRevealed";
    const std::string TortureConverted = "Keeper/TortureConverted";
    const std::string PrisonerStarved = "Keeper/PrisonerStarved";
    const std::string CreatureUnhappy = "Keeper/CreatureUnhappy";
    const std::string CreatureFurious = "Keeper/CreatureFurious";
    const std::string CreatureUncontrolled = "Keeper/CreatureUncontrolled";
    const std::string CreatureLeaving = "Keeper/CreatureLeaving";
    const std::string CasinoWin = "Keeper/CasinoWin";
    // Rooms
    const std::string CreatureNoBed = "Keeper/CreatureNoBed";
    const std::string CreatureNoFood = "Keeper/CreatureNoFood";
    const std::string HatcheryEmpty = "Keeper/HatcheryEmpty";
    const std::string TreasuryFull = "Keeper/TreasuryFull";
    const std::string PrisonFull = "Keeper/PrisonFull";
    const std::string CryptFull = "Keeper/CryptFull";
    const std::string ResearchNothing = "Keeper/ResearchNothing";
    const std::string WorkshopMissing = "Keeper/WorkshopMissing";
    const std::string TavernMissing = "Keeper/TavernMissing";
    const std::string InfirmaryNoMana = "Keeper/InfirmaryNoMana";
    const std::string TrainingNoGold = "Keeper/TrainingNoGold";
    const std::string AlchemyIdle = "Keeper/AlchemyIdle";
    const std::string TempleGift = "Keeper/TempleGift";
    const std::string SpaTooSmall = "Keeper/SpaTooSmall";
    const std::string CreatureRelieved = "Keeper/CreatureRelieved";
    const std::string ToiletQueue = "Keeper/ToiletQueue";
    const std::string MerchantEpicBought = "Keeper/MerchantEpicBought";
    const std::string MerchantEpicFound = "Keeper/MerchantEpicFound";
    const std::string ArenaTooSmall = "Keeper/ArenaTooSmall";
    // Means
    const std::string NotEnoughGold = "Keeper/NotEnoughGold";
    const std::string NotEnoughMana = "Keeper/NotEnoughMana";
    const std::string NoZiv = "Keeper/NoZiv";
    const std::string ZivsVanished = "Keeper/ZivsVanished";
    // Progress
    const std::string NewRoom = "Keeper/NewRoom";
    const std::string NewSpell = "Keeper/NewSpell";
    const std::string NewTrap = "Keeper/NewTrap";
    const std::string EnemyHeartDestroyed = "Keeper/EnemyHeartDestroyed";
    const std::string GoalMet = "Keeper/GoalMet";
    const std::string GoalFailed = "Keeper/GoalFailed";
    // Start and end
    const std::string LevelStart = "Keeper/LevelStart";
    const std::string TimeUp = "Keeper/TimeUp";
    const std::string Victory = "Keeper/Victory";
    const std::string Defeat = "Keeper/Defeat";
    const std::string Lost = "Keeper/Lost";
    const std::string AllyDefeated = "Keeper/AllyDefeated";
}

//! \brief The rules against constant talk of the keeper. A keeper line never plays over another one: the lines wait
//! in a short queue and play one after the other. A line is dropped when the same family is already playing or
//! waiting, when the same family played less than its repeat pause ago, or when the queue is full (danger and end lines
//! are never dropped for a full queue). When one situation triggers several keeper moments at once, the keeper says
//! only one line, chosen at random among the lines of those moments (joinMoments, chooseLine). The functions have no
//! dependency on the sound library, so that the small probes of the checks can test them.
namespace KeeperLines
{
    //! The beginning of every keeper family ("Keeper/")
    extern const std::string FAMILY_PREFIX;
    //! Seconds before the same moment may speak again (the interval of the most frequent existing notices)
    extern const double REPEAT_PAUSE_SECONDS;
    //! Seconds before a frequent moment (marked "pause" in the lines of the keeper, or one that can come many times a
    //! minute) may speak again (the interval of the research and worker notices)
    extern const double LONG_REPEAT_PAUSE_SECONDS;
    //! Lines that may wait behind the playing line before further lines are dropped
    extern const unsigned int MAX_WAITING_LINES;
    //! Seconds before the Moreya gate opens for a raid group at which the keeper says that the gate opens soon (about
    //! ten seconds, before every raid group, only with a raid countdown)
    extern const double RAID_WARNING_SECONDS;

    //! \brief True for a family of the keeper voice ("Keeper/..."), false for the other relative sounds (interface).
    bool isKeeperLine(const std::string& family);

    //! \brief True for the danger and end moments: they are never dropped because the queue is full.
    bool isUrgent(const std::string& family);

    //! \brief The seconds before the family may speak again: LONG_REPEAT_PAUSE_SECONDS for the frequent moments,
    //! REPEAT_PAUSE_SECONDS for every other keeper family.
    double getRepeatPauseSeconds(const std::string& family);

    //! The character between the families of the moments that one situation triggers at once (see joinMoments)
    extern const char MOMENT_SEPARATOR;

    //! \brief The families of the moments that one situation triggers at once as one relative sound family, the
    //! families separated by MOMENT_SEPARATOR; a single family stays unchanged. The client plays one line of them all.
    std::string joinMoments(const std::vector<std::string>& families);

    //! \brief The families of a relative sound family made by joinMoments, in their order; a family without
    //! MOMENT_SEPARATOR gives itself. Empty parts are left out.
    std::vector<std::string> splitMoments(const std::string& families);

    //! \brief Chooses one line among the lines of several moments, every line with the same chance: lineCounts holds
    //! the number of lines of each moment and randomLine a random number from 0 to their sum minus 1 (larger values
    //! count from the start again). Returns the index of the moment and the index of the line within that moment;
    //! without any line it returns (0, 0).
    std::pair<size_t, size_t> chooseLine(const std::vector<size_t>& lineCounts, size_t randomLine);
}

//! \brief Decides whether a requested keeper line is played (queued) or dropped, by the rules of KeeperLines. The
//! caller lets the time pass with advance() and keeps the queue itself.
class KeeperLineGate
{
public:
    //! \brief A gate at time 0 that has accepted no line yet.
    KeeperLineGate();

    //! \brief Lets the given seconds pass.
    void advance(double seconds);

    //! \brief True when the line of the family may be queued now; the gate then remembers the time for the repeat
    //! pause. queuedFamilies are the families of the keeper lines that play or wait (the playing one first).
    bool accept(const std::string& family, const std::vector<std::string>& queuedFamilies);

    //! \brief True when accept() would take the line of the family now, without remembering anything; used to choose
    //! one line among the moments of one situation that may still speak.
    bool isOpen(const std::string& family, const std::vector<std::string>& queuedFamilies) const;

    //! \brief The time of the gate in seconds.
    double getTime() const
    { return mTime; }

private:
    //! \brief Seconds passed since the gate was created
    double mTime;

    //! \brief The time each family was last accepted
    std::map<std::string, double> mLastAccepted;
};

#endif // KEEPERLINES_H
