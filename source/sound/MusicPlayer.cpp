/*!
 * \file   MusicPlayer.cpp
 * \author oln, StefanP.MUC, Bertram
 * \date   November 10 2010
 * \brief  Class "MusicPlayer" containing everything to play music tracks.
 *
 *  Copyright (C) 2010-2016  OpenDungeons Team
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

#include "sound/MusicPlayer.h"

#include "sound/SoundVolumes.h"
#include "utils/ContentPackages.h"
#include "utils/LogManager.h"

#include <chrono>

//! \brief The max music volume value.
const float MAX_VOLUME = 25.0f;

// ODMusic class
ODMusic::ODMusic(const std::string& filename) :
    mMusicState(UNLOADED),
    mFadeVolume(0.0f)
{
    loadFromFile(filename);
}

//! \brief The fade volume times the factor of the music slider.
void ODMusic::setFadeVolume(float volume)
{
    mFadeVolume = volume;
    mMusic.setVolume(mFadeVolume * SoundVolumes::getFactor(SoundVolumes::Group::music));
}

//! \brief Applies the music slider to the current fade volume.
void ODMusic::applyVolume()
{
    if(mMusicState == UNLOADED)
        return;

    setFadeVolume(mFadeVolume);
}

bool ODMusic::loadFromFile(const std::string& filename)
{
    if (mMusic.openFromFile(filename) == false)
    {
        mMusicState = UNLOADED;
        return false;
    }

    // Set convenient values for our use.
    setFadeVolume(MAX_VOLUME);
    mMusic.setAttenuation(0);
    mMusic.setLooping(true);

    mMusicState = STOPPED;
    return true;
}

void ODMusic::play()
{
    if (mMusicState == UNLOADED)
        return;
    if (mMusicState != STOPPED && mMusicState != FADE_OUT)
        return;

    setFadeVolume(MAX_VOLUME);
    mMusic.play();
    mMusicState = PLAYING;
}

void ODMusic::stop()
{
    if (mMusicState == UNLOADED)
        return;
    if (mMusicState != PLAYING && mMusicState != FADE_IN)
        return;

    setFadeVolume(0.0f);
    mMusic.stop();
    mMusicState = STOPPED;
}

void ODMusic::fadeIn()
{
    if (mMusicState == UNLOADED)
        return;

    if (mMusicState != STOPPED && mMusicState != FADE_OUT)
        return;

    mMusic.play();
    mMusicState = FADE_IN;
}

void ODMusic::fadeOut()
{
    if (mMusicState == UNLOADED)
        return;
    if (mMusicState != PLAYING && mMusicState != FADE_IN)
        return;

    if (mFadeVolume > 0.0f)
    {
        mMusicState = FADE_OUT;
    }
    else
    {
        mMusic.stop();
        mMusicState = STOPPED;
    }
}

//! \brief Passes the looping on to the SFML music.
void ODMusic::setLooping(bool looping)
{
    if (mMusicState == UNLOADED)
        return;

    mMusic.setLooping(looping);
}

//! \brief Playing or fading in for the game, but stopped by SFML at the end of the file.
bool ODMusic::hasEnded() const
{
    if (mMusicState != PLAYING && mMusicState != FADE_IN)
        return false;

    return mMusic.getStatus() == sf::SoundSource::Status::Stopped;
}

void ODMusic::update(float timeSinceLastUpdate)
{
    if (mMusicState == UNLOADED || mMusicState == STOPPED || mMusicState == PLAYING)
        return;

    // Handles fade in/outs
    if (mMusicState == FADE_IN)
    {
        // Make the music volume gradually fade in
        float volume = mFadeVolume;

        volume += timeSinceLastUpdate * 10.0f;
        if (volume >= MAX_VOLUME)
        {
            setFadeVolume(MAX_VOLUME);
            mMusicState = PLAYING;
            return;
        }
        else
        {
            setFadeVolume(volume);
        }
    }
    else if (mMusicState == FADE_OUT)
    {
        // Make the music volume gradually fade in
        float volume = mFadeVolume;

        volume -= timeSinceLastUpdate * 10.0f;
        if (volume <= 0.0f)
        {
            setFadeVolume(0.0f);
            mMusic.stop();
            mMusicState = STOPPED;
            return;
        }
        else
        {
            setFadeVolume(volume);
        }
    }
}


// MusicPlayer class
template<> MusicPlayer* Ogre::Singleton<MusicPlayer>::msSingleton = nullptr;

//! \brief Loads every music file (from the content packages) and sorts the tracks into their pools.
MusicPlayer::MusicPlayer(const std::string& musicFilesPath, Ogre::StringVectorPtr musicFilesList) :
    mLoaded(false),
    mCurrentTrack(std::string()),
    mIsPlaying(false),
    mRandom(static_cast<std::mt19937::result_type>(std::random_device()()) ^
        static_cast<std::mt19937::result_type>(std::chrono::steady_clock::now().time_since_epoch().count())),
    mRequestName(std::string()),
    mRequestMode(Mode::loop),
    mResumeLevel(false),
    mLevelActive(false),
    mLevelEnded(false),
    mLevelCalm(MusicRules::CALM_POOL),
    mLevelBattle(MusicRules::BATTLE_POOL),
    mLevelFighting(false),
    mLevelThreat(MusicRules::Threat::none)
{
    OD_LOG_INF("Loading music...");

    /* Create sound objects for all files, Sound objects should be deleted
     * automatically by the sound manager.
     */
    for(const std::string& trackName : *musicFilesList)
    {
        std::unique_ptr<ODMusic> track(new ODMusic());
        OD_LOG_INF("Loading: " + trackName);

        // The music lies in the content packages; the music folder of the game data is looked at first
        if(track->loadFromFile(ContentPackages::resolveFile(musicFilesPath + trackName)))
        {
            mTracks.emplace(trackName, std::move(track));
        }
    }

    // Every track joins the pool of its name; the map keeps the names in order
    for(std::map<std::string, std::unique_ptr<ODMusic>>::const_iterator it = mTracks.begin(); it != mTracks.end(); ++it)
        mPools[MusicRules::getPoolName(it->first)].push_back(it->first);

    if(mTracks.empty())
    {
        OD_LOG_INF("No music files loaded... no music will be played");
    }
    else
    {
        OD_LOG_INF("Music loading done");
        mLoaded = true;
    }
}

MusicPlayer::~MusicPlayer()
{
}

//! \brief Updates the fades of every track; a track of a sequence or a jingle that reached its end goes on as its mode
//! says (onTrackEnded).
void MusicPlayer::update(float timeSinceLastUpdate)
{
    for(std::pair<const std::string, std::unique_ptr<ODMusic>>& pair : mTracks)
    {
        pair.second->update(timeSinceLastUpdate);
    }

    if(mIsPlaying && mTracks[mCurrentTrack]->hasEnded())
        onTrackEnded();
}

//! \brief Loops the track or a random track of the pool; ends the music of a level.
void MusicPlayer::play(const std::string& trackName)
{
    mLevelActive = false;
    mResumeLevel = false;
    request(trackName, Mode::loop);
}

//! \brief Takes the entries of the level and plays its music.
void MusicPlayer::startLevelMusic(const std::string& calmEntry, const std::string& battleEntry)
{
    mLevelCalm = MusicRules::getLevelMusic(calmEntry, isKnown(calmEntry), MusicRules::CALM_POOL);
    mLevelBattle = MusicRules::getLevelMusic(battleEntry, isKnown(battleEntry), MusicRules::BATTLE_POOL);
    mResumeLevel = false;
    mLevelActive = true;
    applyLevelMusic();
}

//! \brief A new game starts without fight, threat or end.
void MusicPlayer::resetLevelMusic()
{
    mLevelFighting = false;
    mLevelThreat = MusicRules::Threat::none;
    mLevelEnded = false;
}

//! \brief Remembers the fight and plays the music it asks for.
void MusicPlayer::setLevelFighting(bool fighting)
{
    mLevelFighting = fighting;
    applyLevelMusic();
}

//! \brief Remembers the threat and plays the music it asks for.
void MusicPlayer::setLevelThreat(MusicRules::Threat threat)
{
    mLevelThreat = threat;
    applyLevelMusic();
}

//! \brief Ends the music of the level with the jingle.
void MusicPlayer::playLevelEndJingle(const std::string& jingleName)
{
    if(mLevelEnded)
        return;

    mLevelEnded = true;
    mResumeLevel = false;
    request(jingleName, Mode::once);
}

//! \brief Plays the jingle; the level music comes back at its end.
void MusicPlayer::playLevelJingle(const std::string& jingleName)
{
    if(!mLevelActive || mLevelEnded)
        return;

    mResumeLevel = true;
    request(jingleName, Mode::once);
}

//! \brief Plays the track or pool once; ends the music of a level.
void MusicPlayer::playOnce(const std::string& trackName)
{
    mLevelActive = false;
    mResumeLevel = false;
    request(trackName, Mode::once);
}

//! \brief A loaded track or the name of a pool.
bool MusicPlayer::isKnown(const std::string& name) const
{
    return (mTracks.find(name) != mTracks.end()) || (mPools.find(name) != mPools.end());
}

//! \brief Starts the name in the mode, keeping a track of the name that already plays.
void MusicPlayer::request(const std::string& name, Mode mode)
{
    if(!mLoaded)
        return;

    mRequestName = name;
    mRequestMode = mode;
    if(mIsPlaying && belongsTo(mCurrentTrack, name) && (mode != Mode::once))
    {
        mTracks[mCurrentTrack]->setLooping(mode == Mode::loop);
        return;
    }

    const std::string track = pickTrack(name, mIsPlaying ? mCurrentTrack : std::string());
    if(track.empty())
    {
        // An unknown name plays nothing: the playing track fades out
        if(mIsPlaying)
        {
            mTracks[mCurrentTrack]->fadeOut();
            mIsPlaying = false;
        }
        return;
    }

    startTrack(track, mode == Mode::loop, mode == Mode::once);
}

//! \brief Fades from the playing track to the given one.
void MusicPlayer::startTrack(const std::string& track, bool looping, bool atOnce)
{
    // If the music is already playing, then don't restart it.
    if (mIsPlaying && mCurrentTrack == track)
    {
        mTracks[mCurrentTrack]->setLooping(looping);
        return;
    }

    if (mIsPlaying)
    {
        mTracks[mCurrentTrack]->fadeOut();
        mIsPlaying = false;
    }

    if (mTracks.find(track) == mTracks.end())
        return;

    mCurrentTrack = track;
    mTracks[mCurrentTrack]->setLooping(looping);
    if(atOnce)
        mTracks[mCurrentTrack]->play();
    else
        mTracks[mCurrentTrack]->fadeIn();
    mIsPlaying = true;
}

//! \brief A track by its name, else a random track of the pool.
std::string MusicPlayer::pickTrack(const std::string& name, const std::string& avoid)
{
    if(mTracks.find(name) != mTracks.end())
        return name;

    std::map<std::string, std::vector<std::string>>::const_iterator pool = mPools.find(name);
    if((pool == mPools.end()) || pool->second.empty())
        return std::string();

    const std::vector<std::string>& tracks = pool->second;
    std::size_t avoidIndex = tracks.size();
    for(std::size_t index = 0; index < tracks.size(); ++index)
    {
        if(tracks[index] == avoid)
            avoidIndex = index;
    }
    const uint32_t randomValue = static_cast<uint32_t>(mRandom());
    return tracks[MusicRules::pickTrackIndex(tracks.size(), avoidIndex, randomValue)];
}

//! \brief The track itself or one of the pool of the name.
bool MusicPlayer::belongsTo(const std::string& track, const std::string& name) const
{
    if(track == name)
        return true;

    return (mTracks.find(name) == mTracks.end()) && (MusicRules::getPoolName(track) == name);
}

//! \brief Goes on after the end of the playing track as the asked mode says.
void MusicPlayer::onTrackEnded()
{
    const std::string ended = mCurrentTrack;
    mTracks[ended]->stop();
    mIsPlaying = false;
    if(mRequestMode == Mode::sequence)
    {
        startTrack(pickTrack(mRequestName, ended), false, false);
        return;
    }

    if(mRequestMode == Mode::once && mResumeLevel)
    {
        mResumeLevel = false;
        mRequestName.clear();
        applyLevelMusic();
    }
}

//! \brief Plays the calm, battle, boss or raid music of the running level.
void MusicPlayer::applyLevelMusic()
{
    if(!mLevelActive || mLevelEnded)
        return;

    // A jingle plays to its end; the level music follows it
    if(mIsPlaying && (mRequestMode == Mode::once))
        return;

    const std::string name = MusicRules::chooseLevelMusic(mLevelCalm, mLevelBattle, mLevelFighting, mLevelThreat);
    request(name, MusicRules::isLoopedLevelMusic(mLevelThreat) ? Mode::loop : Mode::sequence);
}

//! \brief Fades out the playing track; ends the music of a level.
void MusicPlayer::stop()
{
    mLevelActive = false;
    mResumeLevel = false;
    if(!mLoaded || !mIsPlaying)
        return;

    mTracks[mCurrentTrack]->fadeOut();
    mIsPlaying = false;
}

//! \brief Every track takes the volume of the music slider.
void MusicPlayer::applyVolume()
{
    for(std::pair<const std::string, std::unique_ptr<ODMusic>>& pair : mTracks)
        pair.second->applyVolume();
}
