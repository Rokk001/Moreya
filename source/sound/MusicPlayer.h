/*!
 * \file   MusicPlayer.h
 * \author oln, StefanP.MUC, Bertram
 * \date   November 10 2010
 * \brief  Header of class "MusicPlayer" containing everything to play
 *         music tracks.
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

#ifndef MUSICPLAYER_H
#define MUSICPLAYER_H

#include "sound/MusicRules.h"

#include <SFML/Audio.hpp>
#include <OgreStringVector.h>
#include <OgreSingleton.h>

#include <memory>
#include <map>
#include <random>
#include <string>
#include <vector>

//! \brief A small class adding fade in/out support over sf::Music
class ODMusic
{
public:
    ODMusic(const std::string& filename);

    ODMusic():
        mMusicState(UNLOADED),
        mFadeVolume(0.0f)
    {}

    ~ODMusic()
    { mMusic.stop(); }

    enum MusicState
    {
        UNLOADED = 0,
        STOPPED,
        PLAYING,
        FADE_IN,
        FADE_OUT
    };

    bool loadFromFile(const std::string& filename);

    void play();
    void stop();

    void fadeIn();
    void fadeOut();

    //! \brief Sets whether the track starts again at its end (loop) or stops there.
    void setLooping(bool looping);

    //! \brief True when a track that does not loop has played to its end (it was playing or fading in and SFML
    //! stopped it). The track stays in its state until stop() is called.
    bool hasEnded() const;

    //! \brief Handles potential fade in/out updates
    //! \param timeSinceLastUpdate time in seconds since the last update.
    //! \note The parameter comes from Ogre frameListener. See Ogre::FrameEvent
    //! This is used to make the fade in/out framerate independent.
    void update(float timeSinceLastUpdate);

    //! \brief Sets the volume of the music again from its fade volume and the slider of the music
    //! (SoundVolumes::Group::music), so a change of the slider is heard at once.
    void applyVolume();

private:
    //! \brief The SFML music object
    sf::Music mMusic;

    //! \brief The music current state
    MusicState mMusicState;

    //! \brief The volume of the fade in/out (0 to the max music volume) before the factor of the music slider
    float mFadeVolume;

    //! \brief Sets the fade volume and gives the music that volume times the factor of the music slider.
    void setFadeVolume(float volume);
};

//! \brief Class to manage playing of music.
class MusicPlayer: public Ogre::Singleton<MusicPlayer>
{
public:
    /*! \brief Initialize variables and load music files in the resource
     *  locations listed under "Music".
     *  \param musicFilesPath The music folder of the game data; a file that is not there is taken from the same
     *  folder of the content packages (ContentPackages::resolveFile), where the music of the game lies.
     *  \param musicFilesList The names of the music files; every file also joins the pool of its name
     *  (MusicRules::getPoolName).
     */
    MusicPlayer(const std::string& musicFilesPath, Ogre::StringVectorPtr musicFilesList);

    virtual ~MusicPlayer();

    //! \brief Takes care of updating the music states in case of fade in/out.
    //! \param timeSinceLastUpdate time in seconds since the last update.
    //! \note The parameter comes from Ogre frameListener. See Ogre::FrameEvent
    //! This is used to make the fade in/out framerate independent.
    void update(float timeSinceLastUpdate);

    /** \brief Start music playback with a fade in effect.
     *  \param trackNname name of the track to play, or of a pool (MusicRules::getPoolName): a random track of it
     *  \note The previous track is faded out. The track loops. A track that already plays (also one of the asked
     *  pool) goes on without restarting. Ends the music of a level (startLevelMusic).
     */
    void play(const std::string& trackName);

    //! \brief Starts the music of a level: the calm music, the battle music while a fight goes on, the boss or raid
    //! music while the threat lasts (MusicRules::chooseLevelMusic). The calm and battle pools play track after track
    //! at random, the boss and raid music loops one track.
    //! \param calmEntry The level entry Music, battleEntry the level entry FightMusic: a pool or track name; an empty
    //! entry or a track that no longer exists plays the pool calm or battle (MusicRules::getLevelMusic).
    //! \note The fight, the threat and an ended level are kept (the game mode comes back from another mode, like the
    //! console); resetLevelMusic forgets them when the client joins a game.
    void startLevelMusic(const std::string& calmEntry, const std::string& battleEntry);

    //! \brief Forgets the fight, the threat and the end of the last level (the client joins a game).
    void resetLevelMusic();

    //! \brief Tells whether the keeper or an ally fights (server notifications playerFighting and
    //! playerNoMoreFighting): battle music or calm music.
    void setLevelFighting(bool fighting);

    //! \brief Tells the threat of the level (sent with the time limit): boss or raid music, or none. Kept until the
    //! next value, also before the level music starts.
    void setLevelThreat(MusicRules::Threat threat);

    //! \brief Plays a jingle once (victory, defeat) at the end of the level: the music of the level stops for good
    //! until the next startLevelMusic, nothing follows the jingle.
    void playLevelEndJingle(const std::string& jingleName);

    //! \brief Plays a jingle once while the level goes on (a mastered sandbox realm): after the jingle the music of
    //! the level comes back.
    void playLevelJingle(const std::string& jingleName);

    //! \brief Plays a track or pool once and then nothing (the campaign end). Ends the music of a level.
    void playOnce(const std::string& trackName);

    //! \brief True when the name is a loaded track or a pool of loaded tracks.
    bool isKnown(const std::string& name) const;

    //! \brief Stops the currently played music with a fade out.
    void stop();

    //! \brief Gives every track the volume of the music slider (SoundVolumes::Group::music). Called after the
    //! slider changed.
    void applyVolume();

private:
    //! \brief The tracks names and corresponding list
    std::map<std::string, std::unique_ptr<ODMusic>> mTracks;

    //! \brief Tells whether the tracks are loaded in memory.
    bool mLoaded;

    //! \brief The currently played track index
    std::string mCurrentTrack;

    //! \brief Whether the track is actually playing
    bool mIsPlaying;

    //! \brief How the asked music goes on at the end of a track
    enum class Mode
    {
        //! The track starts again at its end
        loop,
        //! A random other track of the pool follows at the end
        sequence,
        //! Nothing follows at the end (a jingle)
        once
    };

    //! \brief Plays a random track of the pool or the track of the name (fade in) in the given mode. A track that
    //! already plays and belongs to the name goes on without restarting; only its looping follows the mode.
    void request(const std::string& name, Mode mode);

    //! \brief Fades out the playing track (if another) and starts the track: with a fade in, or at full volume at once
    //! (a jingle). A track that already plays goes on.
    void startTrack(const std::string& track, bool looping, bool atOnce);

    //! \brief The track to play for the name: the track itself, or a random track of the pool other than avoid when
    //! the pool has more than one; empty when the name is unknown.
    std::string pickTrack(const std::string& name, const std::string& avoid);

    //! \brief True when the track is the name or belongs to the pool of the name.
    bool belongsTo(const std::string& track, const std::string& name) const;

    //! \brief The playing track reached its end: the next random track of a sequence, nothing after a jingle (or the
    //! music of the level after a jingle in a running level).
    void onTrackEnded();

    //! \brief Plays the music the state of the level asks for, unless no level runs, the level ended or a jingle plays.
    void applyLevelMusic();

    //! \brief The tracks of every pool, by pool name (MusicRules::getPoolName), in name order
    std::map<std::string, std::vector<std::string>> mPools;

    //! \brief Generator of the random track choice. Its own generator, so that the music does not change the random
    //! numbers of the game (Random), which a seeded test run repeats.
    std::mt19937 mRandom;

    //! \brief The name (track or pool) that was asked for last and how it goes on
    std::string mRequestName;
    Mode mRequestMode;

    //! \brief True after a jingle of playLevelJingle: the level music comes back at its end
    bool mResumeLevel;

    //! \brief True while the music of a level plays (startLevelMusic until play, playOnce or stop)
    bool mLevelActive;

    //! \brief True once the level ended with a jingle (playLevelEndJingle)
    bool mLevelEnded;

    //! \brief The calm and battle music of the level (pool or track names)
    std::string mLevelCalm;
    std::string mLevelBattle;

    //! \brief True while the keeper or an ally fights
    bool mLevelFighting;

    //! \brief The threat the server sent last
    MusicRules::Threat mLevelThreat;
};

#endif // MUSICPLAYER_H
