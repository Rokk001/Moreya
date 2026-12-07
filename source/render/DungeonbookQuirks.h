/*
 *  Copyright (C) 2026 OpenDungeons Team
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef DUNGEONBOOKQUIRKS_H
#define DUNGEONBOOKQUIRKS_H

#include <stdint.h>
#include <istream>
#include <map>
#include <string>
#include <utility>
#include <vector>

class CreatureAppearance;
class PortraitCatalog;

//! \brief Profile remarks that match the painted feature tags of a creature's appearance (config/dungeonbook-quirks.cfg).
//! Pure source without any Ogre or engine dependency. Line based, TAB separated, '#' starts a comment:
//!   <feature tag><TAB><text>
//! Feature tags are the ones listed for whole images in index.cfg. Bad lines and repeated keys (the
//! first one wins) are dropped and listed in getWarnings(); the caller logs them once.
class DungeonbookQuirks
{
public:
    //! \brief Loads the config file. Returns false if it cannot be opened (no remarks then).
    bool loadFromFile(const std::string& path);

    //! \brief Same for a stream, source only names the file in the warnings.
    void loadFromStream(std::istream& is, const std::string& source);

    //! \brief Returns nullptr if the painted feature tag has no remark. The text is the one of the file (the English
    //! text); it is the fixed base of the remark choice (see DungeonbookQuirkLogic::pickRemarks), not what the player
    //! reads, see getDisplayText().
    const std::string* find(const std::string& tag) const;

    //! \brief The remark of the feature tag in the chosen language: the text of the key "quirk.<tag>" in the language
    //! files, else the text of the file. Empty if the tag has no remark.
    std::string getDisplayText(const std::string& tag) const;

    //! \brief Returns the number of loaded feature-tag remarks.
    std::size_t size() const
    { return mTexts.size(); }

    //! \brief Returns rejected-entry messages for one-time logging.
    const std::vector<std::string>& getWarnings() const
    { return mWarnings; }

private:
    std::map<std::string, std::string> mTexts;
    std::vector<std::string> mWarnings;
};

namespace DungeonbookQuirkLogic
{
//! Number of remarks one creature shows at most
extern const uint32_t MAX_REMARKS;

//! \brief Returns remarks for the selected image tags in their index order, in the chosen language
//! (DungeonbookQuirks::getDisplayText). A removed image has no remarks until its number is repaired.
std::vector<std::string> collectRemarks(const DungeonbookQuirks& quirks, const PortraitCatalog& catalog,
    const CreatureAppearance& appearance);

//! \brief Picks at most maxCount of the candidates, derived only from the creature name, the appearance
//! and the texts with CreatureAppearanceLogic::stableHash. The same input gives the same remarks on every
//! client and after loading, and nothing has to be stored or sent. The result keeps the order of the
//! candidates.
std::vector<std::string> pickRemarks(const std::vector<std::string>& candidates, const std::string& creatureName,
    const CreatureAppearance& appearance, uint32_t maxCount);

//! \brief The positions (in the order of the candidates) of the candidates that pickRemarks() picks. The choice
//! depends on the texts given as candidates, so the caller gives the texts of the file (not translated ones): the
//! same creature then shows the same remarks in every language.
std::vector<std::size_t> pickRemarkIndexes(const std::vector<std::string>& candidates,
    const std::string& creatureName, const CreatureAppearance& appearance, uint32_t maxCount);

//! \brief Picks the remarks of the tags of the image like pickRemarks() does for the texts of the file, and returns
//! them in the chosen language.
std::vector<std::string> selectRemarks(const DungeonbookQuirks& quirks, const PortraitCatalog& catalog,
    const CreatureAppearance& appearance, const std::string& creatureName);

//! \brief The remarks as one text for the profile: the heading "Quirks:" and one line per remark. Empty if
//! there are none.
std::string formatRemarks(const std::vector<std::string>& remarks);

//! Age band of an image without an age mark
extern const int32_t AGE_BAND_NONE;

//! \brief The age band of the stored whole image from its age mark in index.cfg (agegroup-young 0, agegroup-middle 1,
//! agegroup-old 2), AGE_BAND_NONE if the image is missing or has no mark. The marks have no remark of their own.
int32_t findAgeBand(const PortraitCatalog& catalog, const CreatureAppearance& appearance);
}

#endif // DUNGEONBOOKQUIRKS_H
