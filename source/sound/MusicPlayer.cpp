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
#include "utils/LogManager.h"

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

MusicPlayer::MusicPlayer(const std::string& musicFilesPath, Ogre::StringVectorPtr musicFilesList) :
    mLoaded(false),
    mCurrentTrack(std::string()),
    mIsPlaying(false)
{
    OD_LOG_INF("Loading music...");

    /* Create sound objects for all files, Sound objects should be deleted
     * automatically by the sound manager.
     */
    for(const std::string& trackName : *musicFilesList)
    {
        std::unique_ptr<ODMusic> track(new ODMusic());
        OD_LOG_INF("Loading: " + trackName);

        if(track->loadFromFile(musicFilesPath + trackName))
        {
            mTracks.emplace(trackName, std::move(track));
        }
    }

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

void MusicPlayer::update(float timeSinceLastUpdate)
{
    for(std::pair<const std::string, std::unique_ptr<ODMusic>>& pair : mTracks)
    {
        pair.second->update(timeSinceLastUpdate);
    }
}

void MusicPlayer::play(const std::string& trackName)
{
    if(!mLoaded)
        return;

    // If the music is already playing, then don't restart it.
    if (mIsPlaying && mCurrentTrack == trackName)
        return;

    if (mIsPlaying)
    {
        mTracks[mCurrentTrack]->fadeOut();
        mIsPlaying = false;
    }

    if (mTracks.find(trackName) == mTracks.end())
        return;

    mCurrentTrack = trackName;
    mTracks[mCurrentTrack]->fadeIn();
    mIsPlaying = true;
}

void MusicPlayer::stop()
{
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
