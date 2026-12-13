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

#include "sound/SoundEffectsManager.h"

#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/ResourceManager.h"
#include "utils/Random.h"
#include "utils/LogManager.h"
#include "rooms/RoomPackages.h"
#include "utils/ContentPackages.h"
#include "utils/Translation.h"
#include "sound/VoiceLanguage.h"
#include "sound/CampaignVoice.h"
#include "sound/KeeperLines.h"
#include "sound/SoundVolumes.h"
#include "network/ODPacket.h"

#include <OgreQuaternion.h>

#include <boost/filesystem.hpp>

#include <functional>
#include <set>

namespace
{
//! \brief Volume of a positioned loop (the same as the other spatial sounds)
const float SPATIAL_LOOP_VOLUME = 100.0f;
//! \brief Attenuation of a positioned loop (the same as the other spatial sounds)
const float SPATIAL_LOOP_ATTENUATION = 3.0f;
//! \brief Distance within which a positioned loop plays at full volume (the same as the other spatial sounds)
const float SPATIAL_LOOP_MIN_DISTANCE = 3.0f;
//! \brief Own volume of a spatial sound, before the factor of its volume group
const float SPATIAL_SOUND_VOLUME = 100.0f;
//! \brief Own volume of a relative sound (interface, keeper lines), before the factor of its volume group; it
//! prevents these sounds from being too loud
const float RELATIVE_SOUND_VOLUME = 30.0f;

//! \brief The key of a file in the game sound cache. A suffix is added for spatial sounds, as two versions of a file
//! can be kept, one spatial and one which isn't.
//! \param filename The sound filename.
//! \param spatialSound Whether the sound is a spatial sound.
std::string cacheKey(const std::string& filename, bool spatialSound)
{
    return filename + (spatialSound ? "_spatial" : "");
}

//! \brief Gives every decoded sound of the families the factor of the volume group of its family. A file that was
//! never played has no sound yet; it gets its factor when it is played.
//! \param families The sound files by family (spatial or relative).
//! \param groupOf The volume group of a family (SoundVolumes::getSpatialGroup or getRelativeGroup).
//! \param cache The game sound cache by cacheKey.
//! \param spatialSound Whether the families are the spatial ones.
void applyFamilyVolumes(const std::map<std::string, std::vector<std::string>>& families,
    SoundVolumes::Group (*groupOf)(const std::string&), const std::map<std::string, GameSound*>& cache,
    bool spatialSound)
{
    for(std::map<std::string, std::vector<std::string>>::const_iterator family = families.begin();
        family != families.end(); ++family)
    {
        const float factor = SoundVolumes::getFactor(groupOf(family->first));
        for(const std::string& filename : family->second)
        {
            std::map<std::string, GameSound*>::const_iterator sound = cache.find(cacheKey(filename, spatialSound));
            if((sound != cache.end()) && (sound->second != nullptr))
                sound->second->setVolumeFactor(factor);
        }
    }
}

//! \brief True for a language whose voice lines are listed: the chosen language and English, the fallback of every
//! voice line (VoiceLanguage::getLookupKeys).
//! \param code The code of the language.
//! \param chosenLanguage The code of the chosen language.
bool isListedVoiceLanguage(const std::string& code, const std::string& chosenLanguage)
{
    return (code == chosenLanguage) || (code == VoiceLanguage::FALLBACK_LANGUAGE);
}

//! \brief True when the sound key "<voice>/<language>/<family>" lies in the language folder of a language whose voice
//! lines are not listed (isListedVoiceLanguage). Keys without a language folder ("<voice>/<family>": the English
//! recordings and the interface sounds) are always kept.
//! \param key The sound key.
//! \param languageCodes The codes of every known language.
//! \param chosenLanguage The code of the chosen language.
bool isOtherLanguageKey(const std::string& key, const std::set<std::string>& languageCodes,
    const std::string& chosenLanguage)
{
    const std::string::size_type voiceEnd = key.find('/');
    if(voiceEnd == std::string::npos)
        return false;
    const std::string::size_type languageEnd = key.find('/', voiceEnd + 1);
    if(languageEnd == std::string::npos)
        return false;
    const std::string language = key.substr(voiceEnd + 1, languageEnd - voiceEnd - 1);
    return (languageCodes.count(language) != 0) && !isListedVoiceLanguage(language, chosenLanguage);
}

//! \brief Adds the interface sounds of the content packages to the relative sound files. They do not depend on the
//! language, so they lie in a content package that is no language package, below "sounds/Relative/<voice>" in the
//! same layout as in the game data, and get the key "<voice>/<family>" (the English recordings without a language
//! folder, the last key of the lookup). The language packages are left out: their voice folders are read with their
//! language by VoiceLanguage::collectPackageFiles.
//! \param contentPackages The folders of the found content packages.
//! \param relativeFiles The relative sound files by key, extended here.
void collectPackageInterfaceSounds(const std::vector<std::string>& contentPackages,
    std::map<std::string, std::vector<std::string>>& relativeFiles)
{
    std::set<std::string> languageDirectories;
    for(const Translation::LanguageInfo& language : Translation::getLanguages())
        languageDirectories.insert(language.mDirectory);

    const std::string& voice = ConfigManager::DEFAULT_KEEPER_VOICE;
    for(const std::string& package : contentPackages)
    {
        if(languageDirectories.count(package) != 0)
            continue;
        VoiceLanguage::collectFiles(package + "/sounds/Relative/" + voice, voice, relativeFiles);
    }
}
}

// class GameSound
//! \brief Loads the sound buffer and creates the sound constructed with it.
GameSound::GameSound(const std::string& filename, bool spatialSound):
    mSoundBuffer(nullptr),
    mSound(nullptr),
    mBaseVolume(spatialSound ? SPATIAL_SOUND_VOLUME : RELATIVE_SOUND_VOLUME)
{
    // Loads the buffer
    mSoundBuffer = new sf::SoundBuffer();
    if (mSoundBuffer->loadFromFile(filename) == false)
    {
        delete mSoundBuffer;
        mSoundBuffer = nullptr;
        return;
    }

    mFilename = filename;

    // Loads the main sound object (SFML 3 needs the buffer at construction)
    mSound = new sf::Sound(*mSoundBuffer);

    mSound->setLooping(false);

    // Sets a correct attenuation value if the sound is spatial
    if (spatialSound == true)
    {
        // Set convenient spatial fading unit.
        mSound->setVolume(mBaseVolume);
        mSound->setAttenuation(3.0f);
        mSound->setMinDistance(3.0f);
    }
    else // Disable attenuation for sounds that must heard the same way everywhere
    {
        // Prevents the sound from being too loud
        mSound->setRelativeToListener(true);
        mSound->setVolume(mBaseVolume);
        mSound->setAttenuation(0.0f);
    }
}

GameSound::~GameSound()
{
    // The sound object must be stopped and destroyed before its corresponding
    // buffer to ensure detaching the sound stream from the sound source.
    // This prevents a lot of warnings at app quit.
    if (mSound != nullptr)
    {
        mSound->stop();
        delete mSound;
    }

    if (mSoundBuffer != nullptr)
        delete mSoundBuffer;
}

//! \brief The own volume times the factor of the volume group.
void GameSound::setVolumeFactor(float factor)
{
    if(mSound != nullptr)
        mSound->setVolume(mBaseVolume * factor);
}

//! \brief Plays the sound at the given position unless it is too far from the listener.
void GameSound::play(float x, float y, float z)
{
    // Check whether the sound is spatial
    if (mSound->getAttenuation() > 0.0f)
    {
        // Check the distance against the listener height and cull the sound accordingly.
        // This permits to hear only the sound of the area seen in game,
        // and avoid glitches in heard sounds.
        sf::Vector3f lis = sf::Listener::getPosition();
        float distance2 = (lis.x - x) * (lis.x - x) + (lis.y - y) * (lis.y - y);
        double height2 = (lis.z * lis.z) + (lis.z * lis.z);

        if (distance2 > height2)
            return;
    }

    mSound->setPosition(sf::Vector3f(x, y, z));
    mSound->play();
}

// SoundEffectsManager class
template<> SoundEffectsManager* Ogre::Singleton<SoundEffectsManager>::msSingleton = nullptr;

//! \brief Lists the files of the normal sound families and of the named infirmary recordings, from the game data and
//! from the sounds folder of every found room package and content package (the same layout as the game data), and
//! the voice lines of the chosen language and of English (collectRelativeSounds). The only voice is the default voice;
//! the narrator of the campaign texts has its own voice folder. Nothing is decoded here: every recording is loaded
//! when it is played the first time (getGameSound), so the start of the game does not wait for thousands of files.
SoundEffectsManager::SoundEffectsManager() :
    mNextLoopHandle(1),
    mLanguageListener(0),
    mNarratorSound(nullptr)
{
    const std::string& soundFolderPath = ResourceManager::getSingleton().getSoundPath();
    // We read the spatial sound directory
    readSounds(mSpatialSounds, soundFolderPath + "Spatial/", "");
    // The sounds of the room packages and of the content packages lie in the same layout below the sounds folder of
    // each package
    std::vector<std::string> packageSoundFolders;
    std::vector<std::string> packages = RoomPackages::getPackageDirectories();
    const std::vector<std::string> contentPackages = ContentPackages::getPackageDirectories();
    packages.insert(packages.end(), contentPackages.begin(), contentPackages.end());
    for(const std::string& package : packages)
    {
        const std::string packageSounds = package + "/sounds/";
        boost::system::error_code error;
        if(!boost::filesystem::is_directory(packageSounds, error))
            continue;
        packageSoundFolders.push_back(packageSounds);
        readSounds(mSpatialSounds, packageSounds + "Spatial/", "");
    }
    // These room recordings may also be individual files rather than per-family directories (the own infirmary
    // sounds are family directories, read above, which take precedence). The package of the room holds them, so they
    // are looked up there first; a recording that is in no folder is left out.
    static const char* const infirmarySounds[] = {"Admit", "Discharge", "Chant", "Rattle"};
    for(const std::string& packageSounds : packageSoundFolders)
    {
        for(const char* name : infirmarySounds)
        {
            const std::string family = std::string("Rooms/Infirmary/") + name;
            const std::string file = packageSounds + family + ".ogg";
            boost::system::error_code error;
            if((mSpatialSounds.find(family) != mSpatialSounds.end()) || !boost::filesystem::is_regular_file(file, error))
                continue;
            mSpatialSounds[family].push_back(file);
        }
    }
    for(const char* name : infirmarySounds)
    {
        const std::string family = std::string("Rooms/Infirmary/") + name;
        const std::string file = soundFolderPath + family + ".ogg";
        boost::system::error_code error;
        if((mSpatialSounds.find(family) != mSpatialSounds.end())
            || !boost::filesystem::is_regular_file(file, error))
            continue;
        mSpatialSounds[family].push_back(file);
    }

    collectRelativeSounds();
    // A language change in the settings lists the voice lines of the new language
    mLanguageListener = Translation::addListener(std::bind(&SoundEffectsManager::onLanguageChanged, this));
}

//! \brief Lists the interface sounds, the keeper voice and the narrator of the chosen language and of English.
void SoundEffectsManager::collectRelativeSounds()
{
    const std::string& soundFolderPath = ResourceManager::getSingleton().getSoundPath();

    // We read the relative sound directory. The recordings of a language lie in the language folder of a voice
    // ("Relative/<voice>/<language>/...", key "<voice>/<language>/<family>"); the recordings below the voice folder
    // are English. The language packages bring their recordings without a language folder.
    std::map<std::string, std::vector<std::string>> relativeFiles;
    // There is no keeper voice to choose any more: only the default voice is read
    const std::string& keeper = ConfigManager::DEFAULT_KEEPER_VOICE;
    if(!VoiceLanguage::collectFiles(soundFolderPath + "Relative/" + keeper, keeper, relativeFiles))
        OD_LOG_INF("Could not find sounds in directory=" + soundFolderPath + "Relative/" + keeper);
    // The narrator of the campaign texts has its own voice folder; a game without its recordings stays silent
    VoiceLanguage::collectFiles(soundFolderPath + "Relative/" + CampaignVoice::NARRATOR_VOICE, CampaignVoice::NARRATOR_VOICE,
        relativeFiles);
    // Only the language packages of the chosen language and of English (the fallback of every voice line) are read;
    // the other languages are read when they are chosen (onLanguageChanged)
    const std::string chosenLanguage = Translation::getLanguage();
    std::set<std::string> languageCodes;
    for(const Translation::LanguageInfo& language : Translation::getLanguages())
    {
        languageCodes.insert(language.mCode);
        if(!isListedVoiceLanguage(language.mCode, chosenLanguage))
            continue;
        VoiceLanguage::collectPackageFiles(language.mDirectory, language.mCode, relativeFiles);
    }
    // The interface sounds of the content packages do not depend on the language
    collectPackageInterfaceSounds(ContentPackages::getPackageDirectories(), relativeFiles);

    mRelativeSounds.clear();
    uint32_t fileCount = 0;
    for(std::map<std::string, std::vector<std::string>>::const_iterator files = relativeFiles.begin();
        files != relativeFiles.end(); ++files)
    {
        // The language folders of the game data may hold every language; the other languages are left out
        if(isOtherLanguageKey(files->first, languageCodes, chosenLanguage))
            continue;
        // Every recording, the long recordings of the campaign texts too, is only listed here and loaded when it is
        // played (getGameSound)
        mRelativeSounds[files->first] = files->second;
        fileCount += static_cast<uint32_t>(files->second.size());
    }
    OD_LOG_INF("Relative sounds listed for language=" + chosenLanguage + ": families="
        + Helper::toString(static_cast<uint32_t>(mRelativeSounds.size())) + ", files=" + Helper::toString(fileCount));
}

//! \brief Lists the voice lines of the new language. The recordings that were already played stay in the cache, so
//! the keeper line queue and the narrator keep their sounds.
void SoundEffectsManager::onLanguageChanged()
{
    collectRelativeSounds();
}

//! \brief Stops the loops, deletes the cached sounds and removes the language listener.
SoundEffectsManager::~SoundEffectsManager()
{
    Translation::removeListener(mLanguageListener);

    // The loops use the buffers of the cache, so they have to go first
    for(std::map<uint32_t, sf::Sound*>::iterator loopIt = mSpatialLoops.begin(); loopIt != mSpatialLoops.end(); ++loopIt)
    {
        loopIt->second->stop();
        delete loopIt->second;
    }
    mSpatialLoops.clear();
    mSpatialLoopGroups.clear();

    // Clear up every cached sounds...
    std::map<std::string, GameSound*>::iterator it = mGameSoundCache.begin();
    std::map<std::string, GameSound*>::iterator it_end = mGameSoundCache.end();
    for (; it != it_end; ++it)
    {
        if (it->second != nullptr)
            delete it->second;
    }
}

//! \brief Lists the ".ogg" files of every sub directory as the files of its family; nothing is decoded.
void SoundEffectsManager::readSounds(std::map<std::string, std::vector<std::string>>& soundsFamily,
        const std::string& parentPath, const std::string& parentFamily)
{
    std::vector<std::string> directories;
    if(!Helper::fillDirList(parentPath, directories, false))
    {
        OD_LOG_INF("Could not find sounds in directory=" + parentPath);
        return;
    }

    for(const std::string& directory : directories)
    {
        // We read sub directories
        std::string fullDir = parentPath + "/" + directory;
        std::string fullFamily = parentFamily.empty() ? directory : parentFamily + "/" + directory;
        readSounds(soundsFamily, fullDir, fullFamily);

        std::vector<std::string> soundFilenames;
        if(!Helper::fillFilesList(fullDir, soundFilenames, ".ogg"))
        {
            OD_LOG_ERR("Cannot load sounds from=" + fullDir);
            continue;
        }

        // We do not create entries for empty directories
        if(soundFilenames.empty())
            continue;

        // The files are decoded when they are played the first time (loadFamilySound)
        std::vector<std::string>& sounds = soundsFamily[fullFamily];
        sounds.insert(sounds.end(), soundFilenames.begin(), soundFilenames.end());
    }
}

//! \brief Moves the listener to the camera position and direction, lets the time of the keeper line gate pass and
//! starts the next queued keeper line.
void SoundEffectsManager::updateListener(float timeSinceLastFrame,
        const Ogre::Vector3& position, const Ogre::Quaternion& orientation)
{
    sf::Listener::setPosition(sf::Vector3f(static_cast<float> (position.x),
                                           static_cast<float> (position.y),
                                           static_cast<float> (position.z)));

    Ogre::Vector3 vDir = orientation.zAxis();
    sf::Listener::setDirection(sf::Vector3f(-vDir.x, -vDir.y, -vDir.z));

    mKeeperLineGate.advance(static_cast<double>(timeSinceLastFrame));

    // We launch the next pending keeper line if any
    if(mRelativeSoundQueue.empty())
        return;

    std::vector<std::pair<std::string, GameSound*>>::iterator it = mRelativeSoundQueue.begin();
    GameSound* sound = it->second;
    if(sound->isPlaying())
        return;

    mRelativeSoundQueue.erase(it);
    if(mRelativeSoundQueue.empty())
        return;

    // The keeper lines go by the slider of the keeper voice
    mRelativeSoundQueue[0].second->setVolumeFactor(SoundVolumes::getFactor(SoundVolumes::Group::keeperLines));
    mRelativeSoundQueue[0].second->play();
}

void SoundEffectsManager::playSpatialSound(const std::string& family,
        float XPos, float YPos, float height)
{
    std::map<std::string, std::vector<std::string>>::iterator it = mSpatialSounds.find(family);
    if(it == mSpatialSounds.end())
    {
        OD_LOG_ERR("Couldn't find sound family=" + family);
        return;
    }

    std::vector<std::string>& sounds = it->second;
    if(sounds.empty())
    {
        OD_LOG_ERR("No sound found for sound family=" + family);
        return;
    }

    unsigned int soundId = Random::Uint(0, sounds.size() - 1);
    // The chosen file is decoded on its first use
    GameSound* sound = loadFamilySound(sounds, soundId, true);
    if(sound == nullptr)
        return;
    // Room sounds and effects go by their sliders (SoundVolumes::getSpatialGroup)
    sound->setVolumeFactor(SoundVolumes::getFactor(SoundVolumes::getSpatialGroup(family)));
    sound->play(XPos, YPos, height);
}

//! \brief Starts a looping spatial sound with the first file of the family, decoded on its first use; returns its
//! handle or 0 if there is none.
uint32_t SoundEffectsManager::startSpatialLoop(const std::string& family,
        float XPos, float YPos, float height)
{
    std::map<std::string, std::vector<std::string>>::iterator it = mSpatialSounds.find(family);
    if((it == mSpatialSounds.end()) || it->second.empty())
    {
        OD_LOG_ERR("No sound found for loop family=" + family);
        return 0;
    }

    GameSound* firstSound = loadFamilySound(it->second, 0, true);
    if(firstSound == nullptr)
        return 0;
    const sf::SoundBuffer* buffer = firstSound->getBuffer();
    if(buffer == nullptr)
        return 0;

    // Same fall-off as the other spatial sounds; the volume goes by the slider of the group of the family
    const SoundVolumes::Group group = SoundVolumes::getSpatialGroup(family);
    sf::Sound* sound = new sf::Sound(*buffer);
    sound->setLooping(true);
    sound->setVolume(SPATIAL_LOOP_VOLUME * SoundVolumes::getFactor(group));
    sound->setAttenuation(SPATIAL_LOOP_ATTENUATION);
    sound->setMinDistance(SPATIAL_LOOP_MIN_DISTANCE);
    sound->setPosition(sf::Vector3f(XPos, YPos, height));
    sound->play();

    uint32_t handle = mNextLoopHandle++;
    mSpatialLoops[handle] = sound;
    mSpatialLoopGroups[handle] = group;
    return handle;
}

//! \brief Moves a room ambience loop without restarting its recording.
void SoundEffectsManager::setSpatialLoopPosition(uint32_t handle, float x, float y, float height)
{
    std::map<uint32_t, sf::Sound*>::iterator sound = mSpatialLoops.find(handle);
    if(sound != mSpatialLoops.end())
        sound->second->setPosition(sf::Vector3f(x, y, height));
}

void SoundEffectsManager::stopSpatialLoop(uint32_t handle)
{
    std::map<uint32_t, sf::Sound*>::iterator it = mSpatialLoops.find(handle);
    if(it == mSpatialLoops.end())
        return;

    it->second->stop();
    delete it->second;
    mSpatialLoops.erase(it);
    mSpatialLoopGroups.erase(handle);
}

//! \brief Plays a voice line in the chosen language: the recording of the voice in the chosen language, else its
//! English recording. The language is read at every call, so a language change applies to the next line. A keeper
//! line is queued behind the keeper line that plays (never over it) unless the keeper line gate drops it; an interface
//! sound plays at once. When familyOrMoments holds the keeper moments that one situation triggers at once
//! (KeeperLines::joinMoments), the keeper says only one line, chosen at random among the lines of those moments that
//! the gate would take now. The chosen recording is decoded on its first use.
void SoundEffectsManager::playRelativeSound(const std::string& familyOrMoments)
{
    // No constant talk: the gate drops a line that waits already, repeats too soon or finds the queue full
    std::vector<std::string> queuedFamilies;
    for(const std::pair<std::string, GameSound*>& queued : mRelativeSoundQueue)
        queuedFamilies.push_back(queued.first);

    // We search for the selected sound in the voice. There is only the default voice (the voice selection was
    // removed); the lookup keeps the fallback from the chosen language to English
    const std::string& keeperVoice = ConfigManager::DEFAULT_KEEPER_VOICE;
    std::function<bool(const std::string&)> hasKey = [this](const std::string& key) -> bool
        {
            return mRelativeSounds.find(key) != mRelativeSounds.end();
        };
    // One family, or the families of the moments of one situation: their lines together are the choice
    const std::vector<std::string> moments = KeeperLines::splitMoments(familyOrMoments);
    std::vector<std::string> choiceFamilies;
    std::vector<std::vector<std::string>*> choiceSounds;
    std::vector<size_t> lineCounts;
    for(const std::string& family : moments)
    {
        const std::vector<std::string> keys = VoiceLanguage::getLookupKeys(keeperVoice, ConfigManager::DEFAULT_KEEPER_VOICE,
            Translation::getLanguage(), family);
        const std::string key = VoiceLanguage::chooseKey(keys, hasKey);
        if(key.empty())
        {
            OD_LOG_ERR("Couldn't find sound family=" + family);
            continue;
        }
        std::map<std::string, std::vector<std::string>>::iterator it = mRelativeSounds.find(key);

        std::vector<std::string>& sounds = it->second;
        if(sounds.empty())
            continue;

        // A keeper moment the gate would drop now gives no line to the choice
        if(KeeperLines::isKeeperLine(family) && !mKeeperLineGate.isOpen(family, queuedFamilies))
            continue;

        choiceFamilies.push_back(family);
        choiceSounds.push_back(&sounds);
        lineCounts.push_back(sounds.size());
    }
    if(choiceFamilies.empty())
        return;

    size_t lines = 0;
    for(size_t count : lineCounts)
        lines += count;
    const std::pair<size_t, size_t> chosen = KeeperLines::chooseLine(lineCounts,
        Random::Uint(0, static_cast<unsigned int>(lines - 1)));
    const std::string& chosenFamily = choiceFamilies[chosen.first];
    GameSound* sound = loadFamilySound(*choiceSounds[chosen.first], chosen.second, false);
    if(sound == nullptr)
        return;
    // The keeper lines go by the slider of the keeper voice, the interface sounds by the slider of the effects
    sound->setVolumeFactor(SoundVolumes::getFactor(SoundVolumes::getRelativeGroup(chosenFamily)));
    // Interface sounds answer the hand at once; they do not wait for the keeper
    if(!KeeperLines::isKeeperLine(chosenFamily))
    {
        sound->play();
        return;
    }

    if(!mKeeperLineGate.accept(chosenFamily, queuedFamilies))
        return;

    if(mRelativeSoundQueue.empty())
        sound->play();

    mRelativeSoundQueue.push_back(std::make_pair(chosenFamily, sound));
}

//! \brief Gives the loaded sounds of every family and the running loops the volume of their groups. A file that
//! belongs to two families takes the group of the last one; its next play sets the group of the family it plays for.
//! A file that was not played yet is not loaded and gets its volume when it is played.
void SoundEffectsManager::applyVolumes()
{
    applyFamilyVolumes(mSpatialSounds, &SoundVolumes::getSpatialGroup, mGameSoundCache, true);
    applyFamilyVolumes(mRelativeSounds, &SoundVolumes::getRelativeGroup, mGameSoundCache, false);
    for(std::map<uint32_t, sf::Sound*>::iterator loop = mSpatialLoops.begin(); loop != mSpatialLoops.end(); ++loop)
    {
        std::map<uint32_t, SoundVolumes::Group>::const_iterator group = mSpatialLoopGroups.find(loop->first);
        const SoundVolumes::Group loopGroup = (group != mSpatialLoopGroups.end()) ? group->second :
            SoundVolumes::Group::effects;
        loop->second->setVolume(SPATIAL_LOOP_VOLUME * SoundVolumes::getFactor(loopGroup));
    }
}

//! \brief Decodes the file on its first use and keeps it in the cache; later calls return the cached sound.
GameSound* SoundEffectsManager::getGameSound(const std::string& filename, bool spatialSound)
{
    // We add a suffix to the sound filename as two versions of it can be kept, one spatial,
    // and one which isn't.
    std::string soundFile = cacheKey(filename, spatialSound);

    std::map<std::string, GameSound*>::iterator it = mGameSoundCache.find(soundFile);
    // Create a new game sound instance when the sound doesn't exist and register it.
    if (it == mGameSoundCache.end())
    {
        GameSound* gm = new GameSound(filename, spatialSound);
        if (gm->isInitialized() == false)
        {
            // Invalid sound filename; it is kept as nullptr so that it is not decoded again
            delete gm;
            mGameSoundCache.insert(std::make_pair(soundFile, static_cast<GameSound*>(nullptr)));
            return nullptr;
        }

        OD_LOG_INF("Sound loaded filename=" + filename);
        mGameSoundCache.insert(std::make_pair(soundFile, gm));
        return gm;
    }

    return it->second;
}

//! \brief Decodes the file of the family on its first use; a file that cannot be decoded leaves the family.
GameSound* SoundEffectsManager::loadFamilySound(std::vector<std::string>& files, size_t index, bool spatialSound)
{
    OD_ASSERT_TRUE_MSG(index < files.size(), "index=" + Helper::toString(static_cast<uint64_t>(index)));
    if(index >= files.size())
        return nullptr;

    const std::string filename = files[index];
    GameSound* sound = getGameSound(filename, spatialSound);
    if(sound == nullptr)
    {
        OD_LOG_ERR("Cannot load sound=" + filename);
        files.erase(files.begin() + static_cast<std::vector<std::string>::difference_type>(index));
    }
    return sound;
}

//! \brief Looks the family up in the chosen language, then in English; the recordings are listed, not decoded.
std::string SoundEffectsManager::findVoiceRecordings(const std::string& voice, const std::string& family)
{
    if(family.empty())
        return std::string();

    std::function<bool(const std::string&)> hasKey = [this](const std::string& key) -> bool
        {
            std::map<std::string, std::vector<std::string>>::const_iterator listed = mRelativeSounds.find(key);
            return (listed != mRelativeSounds.end()) && !listed->second.empty();
        };
    const std::vector<std::string> keys = VoiceLanguage::getLookupKeys(voice, voice, Translation::getLanguage(), family);
    return VoiceLanguage::chooseKey(keys, hasKey);
}

//! \brief Queues the keeper line like every keeper line once its recordings are known (they are loaded when played).
bool SoundEffectsManager::playKeeperVoiceLine(const std::string& family)
{
    if(findVoiceRecordings(ConfigManager::DEFAULT_KEEPER_VOICE, family).empty())
        return false;
    playRelativeSound(family);
    return true;
}

//! \brief Plays one recording of the family at the volume of the keeper voice slider, after stopping the one before.
bool SoundEffectsManager::playNarratorLine(const std::string& family)
{
    stopNarratorLine();
    const std::string key = findVoiceRecordings(CampaignVoice::NARRATOR_VOICE, family);
    if(key.empty())
        return false;

    // The chosen recording is decoded on its first use
    std::vector<std::string>& sounds = mRelativeSounds[key];
    GameSound* sound = loadFamilySound(sounds, Random::Uint(0, static_cast<unsigned int>(sounds.size() - 1)), false);
    if(sound == nullptr)
        return false;
    sound->setVolumeFactor(SoundVolumes::getFactor(SoundVolumes::Group::keeperLines));
    sound->play();
    mNarratorSound = sound;
    return true;
}

//! \brief Stops the narrator; the sound itself stays in the cache.
void SoundEffectsManager::stopNarratorLine()
{
    if(mNarratorSound == nullptr)
        return;
    mNarratorSound->stop();
    mNarratorSound = nullptr;
}