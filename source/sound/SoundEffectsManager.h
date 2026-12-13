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

#ifndef SOUNDEFFECTSMANAGER_H_
#define SOUNDEFFECTSMANAGER_H_

#include "sound/KeeperLines.h"
#include "sound/SoundVolumes.h"

#include <OgreSingleton.h>
#include <Ogre.h>
#include <SFML/Audio.hpp>
#include <vector>
#include <map>

// Forward declarations
class CreatureDefinition;
class ODPacket;
namespace Ogre
{
    class Quaternion;
}

//! \brief Special Relative sounds
namespace SoundRelativeInterface
{
    const std::string Click = "Interface/Click";
    const std::string PickSelector = "Interface/PickSelector";
}

// The Z value to use for tile positioned sounds.
// Tiles are from -0.25 to 3.0 in z value, the floor is at 0,
// and we're using an pseudo-average value.
const float TILE_ZPOS = 2.5;

//! \brief A small object used to contain both the sound and its buffer,
//! as both  must have the same life-cycle.
class GameSound
{
public:
    //! \brief Game sound constructor
    //! \param filename The sound filename used to load the sound.
    //! \param spatialSound tells whether the sound should be prepared to be a spatial sound.
    //! with a position, strength and attenuation relative to the camera position.
    GameSound(const std::string& filename, bool spatialSound);

    ~GameSound();

    bool isInitialized() const
    { return !(mSoundBuffer == nullptr); }

    bool isPlaying() const
    { return mSound->getStatus() == sf::SoundSource::Status::Playing; }

    //! \brief Play at the given spatial position
    void play(float x, float y, float z);

    void play()
    { mSound->play(); }

    void stop()
    { mSound->stop(); }

    //! \brief Sets the volume of the sound to its own volume times the factor of its volume group (0 to 1, see
    //! SoundVolumes). A sound that plays changes its volume at once.
    void setVolumeFactor(float factor);

    const std::string& getFilename() const
    { return mFilename; }

    //! \brief The sample data (nullptr if the file could not be loaded). Needed to start looping channels.
    const sf::SoundBuffer* getBuffer() const
    { return mSoundBuffer; }

private:
    //! \brief The corresponding sound buffer, must not be destroyed
    //! before the sound object itself is deleted. Declared before the sound
    //! object because the sound is constructed with it.
    sf::SoundBuffer* mSoundBuffer;

    //! \brief The Main sound object
    sf::Sound* mSound;

    //! \brief The sound filename
    std::string mFilename;

    //! \brief The own volume of the sound (spatial or relative) before the factor of its volume group
    float mBaseVolume;
};

//! \brief Helper class to manage sound effects.
class SoundEffectsManager: public Ogre::Singleton<SoundEffectsManager>
{
public:
    static const std::string DEFAULT_KEEPER_VOICE;

    //! \brief Lists the files of the normal sound families, of the named infirmary room recordings and of the voice
    //! lines of the chosen language; no recording is decoded here (see getGameSound)
    SoundEffectsManager();

    //! \brief Deletes both sound caches and removes the language listener.
    virtual ~SoundEffectsManager();

    //! \brief Moves the listener to the camera, lets the time of the keeper line gate pass and starts the next queued
    //! keeper line.
    void updateListener(float timeSinceLastFrame,
        const Ogre::Vector3& position, const Ogre::Quaternion& orientation);

    //! \brief Plays a spatial sound at the given tile position.
    void playSpatialSound(const std::string& family,
        float XPos, float YPos, float height = TILE_ZPOS);

    //! \brief Starts a looping spatial sound at the given position, with the same attenuation as the
    //! other spatial sounds. Returns a handle for stopSpatialLoop, or 0 if the family has no sound.
    uint32_t startSpatialLoop(const std::string& family, float XPos, float YPos, float height = TILE_ZPOS);

    //! \brief Moves an existing spatial loop with its room figure; unknown handles are ignored.
    void setSpatialLoopPosition(uint32_t handle, float x, float y, float height = TILE_ZPOS);

    //! \brief Stops and frees a loop started with startSpatialLoop. Unknown handles (and 0) are ignored.
    void stopSpatialLoop(uint32_t handle);

    //! \brief Proxy used for sounds that aren't spatial and can be heard everywhere. A keeper line ("Keeper/...")
    //! waits until the keeper line before it has ended and is dropped by the rules of KeeperLines (no constant
    //! talk); every other relative sound (interface) plays at once. familyOrMoments is one family or the families
    //! joined by KeeperLines::joinMoments (the keeper moments of one situation): then only one line plays, chosen at
    //! random among the lines of those moments.
    void playRelativeSound(const std::string& familyOrMoments);

    //! \brief Plays the keeper voice recording of a campaign text family ("Keeper/Campaign/<key>", see CampaignVoice.h)
    //! or an existing keeper line through the keeper line queue. Returns false, silently, when there is no recording.
    bool playKeeperVoiceLine(const std::string& family);

    //! \brief Plays the narrator recording of a campaign text family ("Campaign/<key>", see CampaignVoice.h) and stops the
    //! one that played before. Returns false, silently, when there is no recording.
    bool playNarratorLine(const std::string& family);

    //! \brief Stops the narrator recording that plays, if any.
    void stopNarratorLine();

    //! \brief Gives every loaded sound and every running loop the volume of its group (SoundVolumes), so a slider of
    //! the settings changes the sounds that play at once. Called after a volume group changed.
    void applyVolumes();

private:
    //! \brief The files of every spatial game sound family (spells, traps, creatures...). The file names are read
    //! when launching the game by browsing the sound directory; a file is decoded the first time it is played
    //! \note the GameSound of a file is handled by the game sound cache.
    std::map<std::string, std::vector<std::string>> mSpatialSounds;

    //! \brief The files of every relative (ie not spatial) game sound family (interface, keeper statements, ...) of
    //! the chosen language and of English. The file names are read when launching the game and again when the
    //! language changes; a file is decoded the first time it is played
    //! \note the GameSound of a file is handled by the game sound cache.
    std::map<std::string, std::vector<std::string>> mRelativeSounds;

    //! \brief The running loops (see startSpatialLoop). They only borrow the buffers of the sound cache.
    std::map<uint32_t, sf::Sound*> mSpatialLoops;

    //! \brief The volume group of every running loop (see startSpatialLoop), by its handle
    std::map<uint32_t, SoundVolumes::Group> mSpatialLoopGroups;

    uint32_t mNextLoopHandle;

    //! \brief The sound cache, containing the sound references, used by game entities.
    //! \brief The GameSounds here must be deleted at destruction.
    std::map<std::string, GameSound*> mGameSoundCache;

    //! \brief Stores the keeper lines to play with their families, the playing one first. Once a line has stopped
    //! playing, the next one will start
    std::vector<std::pair<std::string, GameSound*>> mRelativeSoundQueue;

    //! \brief Id of the language change listener (Translation::addListener)
    unsigned int mLanguageListener;

    //! \brief The narrator recording that plays (borrowed from the sound cache), nullptr when none plays
    GameSound* mNarratorSound;

    //! \brief Finds the recordings of the family in the voice (chosen language, then English). Returns the sound
    //! key, empty when the family has no recording.
    std::string findVoiceRecordings(const std::string& voice, const std::string& family);

    //! \brief Decides which keeper lines are queued and which are dropped (no constant talk)
    KeeperLineGate mKeeperLineGate;

    //! \brief Returns a game sounds from the cache.
    //! \param filename The sound filename.
    //! \param spatialSound Whether the sound is a spatial sound.
    //! If an unexisting file is given, a new cache instance is returned.
    //! \note Use this function only to create new game sounds as it is the only way to make sure
    //! the GameSound* instance is correclty cleared up when quitting.
    //! \warning Returns nullptr if the filename is an invalid/unreadable sound; such a file is remembered and not
    //! decoded again.
    GameSound* getGameSound(const std::string& filename, bool spatialSound = false);

    //! \brief Returns the game sound of a file of a family, decoding it on its first use. A file that cannot be
    //! decoded is taken out of the family, so the random choice only meets playable files.
    //! \param files The files of the family (an entry of mSpatialSounds or mRelativeSounds).
    //! \param index The index of the file in files.
    //! \param spatialSound Whether the sound is a spatial sound.
    //! \return The sound, nullptr when the file cannot be decoded.
    GameSound* loadFamilySound(std::vector<std::string>& files, size_t index, bool spatialSound);

    //! \brief Recursive function that fills the sound map with the sound files found and reads
    //! child directories. The files are only listed, not decoded.
    void readSounds(std::map<std::string, std::vector<std::string>>& soundsFamily,
        const std::string& parentPath, const std::string& parentFamily);

    //! \brief Lists the relative sound files (interface sounds, the keeper voice and the narrator) of the chosen
    //! language and of English into mRelativeSounds, replacing the lists of the language before. Voice lines of the
    //! other languages are left out; nothing is decoded.
    void collectRelativeSounds();

    //! \brief Called when the chosen language changed: lists the voice lines of the new language.
    void onLanguageChanged();
};

#endif // SOUNDEFFECTSMANAGER_H_
