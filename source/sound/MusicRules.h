/*
 * Copyright (C) 2026 OpenDungeons Team
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef MUSICRULES_H
#define MUSICRULES_H

#include <cstddef>
#include <cstdint>
#include <string>

//! \brief The rules of the music: which track or pool of tracks plays in which situation. The music files lie in the
//! folder music/ of the content packages (core-sounds) and are named after their pool: "calm-1.ogg" to "calm-6.ogg"
//! form the pool "calm", a file without a number ("menu.ogg", "campaign-end.ogg") is a pool of its own. A name that
//! is played (a level entry Music or FightMusic, the config value MainMenuMusic, a constant below) is either a file
//! name or a pool name; a pool plays one of its tracks at random.
//!
//! The situations: the menu track plays in the main menu, the start-up and loading screens, the campaign map and the
//! editor without restarting between them; in a level the calm pool and the battle pool play track after track at
//! random (battle while the keeper or an ally fights); while heroes attack the keeper's heart (the keeper's boss once
//! there are bosses) a random boss track loops, while a raid group is in the level the raid track loops; the
//! victory, defeat and campaign end jingles play once at those moments, the victory jingle also when a sandbox realm
//! is mastered. The credits track is there for a credits screen.
//!
//! This header has no other dependencies and no source file, so that the small probes of the checks can use it.
namespace MusicRules
{
    //! Pool of the calm music of a level (level entry Music)
    const std::string CALM_POOL = "calm";
    //! Pool of the battle music of a level (level entry FightMusic)
    const std::string BATTLE_POOL = "battle";
    //! Pool of the tracks that loop while heroes attack the keeper's heart
    const std::string BOSS_POOL = "boss";
    //! Pool of the track that loops while a raid group is in the level
    const std::string RAID_POOL = "raid";
    //! Jingle of a won level and of a mastered sandbox realm
    const std::string VICTORY_JINGLE = "victory";
    //! Jingle of a lost level (the defeat sequence)
    const std::string DEFEAT_JINGLE = "defeat";
    //! Jingle of the end of the campaign (the campaign end message)
    const std::string CAMPAIGN_END_JINGLE = "campaign-end";
    //! Track of a credits screen (MusicPlayer::play(MusicRules::CREDITS_TRACK) loops it)
    const std::string CREDITS_TRACK = "credits";

    //! \brief The threat of a level that changes its music, sent by the server with the time limit (timeLimit).
    //! A higher value wins over a lower one.
    enum class Threat
    {
        none = 0,
        raid = 1,
        boss = 2
    };

    //! \brief The threat a received number stands for; an unknown number is none.
    inline Threat toThreat(int32_t value)
    {
        if(value == static_cast<int32_t>(Threat::boss))
            return Threat::boss;
        if(value == static_cast<int32_t>(Threat::raid))
            return Threat::raid;
        return Threat::none;
    }

    //! \brief The threat of the music of a keeper: boss while heroes attack its heart, else raid while a raid group is
    //! in the level, else none.
    inline Threat getThreat(bool heroesAttackHeart, bool raidGroupInLevel)
    {
        if(heroesAttackHeart)
            return Threat::boss;
        if(raidGroupInLevel)
            return Threat::raid;
        return Threat::none;
    }

    //! \brief The pool of a music file: the name without its extension and without a number at its end after a dash
    //! ("calm-3.ogg" gives "calm", "boss-1.ogg" gives "boss", "campaign-end.ogg" gives "campaign-end").
    inline std::string getPoolName(const std::string& fileName)
    {
        std::string stem = fileName;
        const std::string::size_type dot = stem.rfind('.');
        if(dot != std::string::npos)
            stem.erase(dot);
        const std::string::size_type dash = stem.rfind('-');
        if((dash == std::string::npos) || (dash == 0) || (dash + 1 >= stem.size()))
            return stem;
        for(std::string::size_type index = dash + 1; index < stem.size(); ++index)
        {
            if((stem[index] < '0') || (stem[index] > '9'))
                return stem;
        }
        return stem.substr(0, dash);
    }

    //! \brief The name a level entry (Music or FightMusic) plays: the entry when it names a known track or pool, else
    //! the default pool (an empty entry, or a track that no longer exists, as in levels and saved games made before
    //! the own music).
    inline std::string getLevelMusic(const std::string& entry, bool isKnown, const std::string& defaultPool)
    {
        if(entry.empty() || !isKnown)
            return defaultPool;
        return entry;
    }

    //! \brief The name the music of a running level plays: the boss pool while heroes attack the heart, the raid pool
    //! while a raid group is in the level, the battle music while the keeper or an ally fights, else the calm music.
    inline std::string chooseLevelMusic(const std::string& calm, const std::string& battle, bool fighting,
        Threat threat)
    {
        if(threat == Threat::boss)
            return BOSS_POOL;
        if(threat == Threat::raid)
            return RAID_POOL;
        if(fighting)
            return battle;
        return calm;
    }

    //! \brief True when the music of the threat loops one track (boss, raid); false when track follows track at random
    //! (calm and battle).
    inline bool isLoopedLevelMusic(Threat threat)
    {
        return threat != Threat::none;
    }

    //! \brief The index of the next track of a pool of count tracks from a random value: any track but the one at
    //! avoid (the track that just played) when there are two or more; avoid at count or above avoids none.
    inline std::size_t pickTrackIndex(std::size_t count, std::size_t avoid, uint32_t randomValue)
    {
        if(count <= 1)
            return 0;
        const bool hasAvoid = avoid < count;
        const std::size_t choices = hasAvoid ? count - 1 : count;
        std::size_t index = static_cast<std::size_t>(randomValue) % choices;
        if(hasAvoid && (index >= avoid))
            ++index;
        return index;
    }
}

#endif // MUSICRULES_H
