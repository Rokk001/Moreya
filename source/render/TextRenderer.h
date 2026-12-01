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

#ifndef TEXTRENDERER_H
#define TEXTRENDERER_H

#include <OgreColourValue.h>
#include <OgreSingleton.h>
#include <Overlay/OgreFont.h>

#include <set>
#include <string>

namespace Ogre
{
    class OverlayManager;
    class Overlay;
    class OverlayContainer;
}

//! \brief See: http://www.ogre3d.org/tikiwiki/Simple+Text+Output&structure=Cookbook
class TextRenderer: public Ogre::Singleton<TextRenderer>
{
public:
    //! \brief Creates the overlay of the text boxes; the font of the text boxes (MedievalSharp) gets the characters
    //! of every language first (addCodePoints).
    TextRenderer();
    ~TextRenderer();

    //! \brief Prepares an Ogre TrueType font for the given characters before it is loaded: the characters that its
    //! code point ranges lack are added, those of the game's own font file to the font itself and those of the wide
    //! font (Translation::isWideFontCodePoint) to the merge font "<font>Wide" of Translation::WIDE_FONT_FILE with the
    //! same resolution and the size of Translation::WIDE_FONT_SIZE_FACTOR in the same resource group. Without that file those characters stay missing and an
    //! error is logged. A font that is loaded already is loaded again.
    static void addCodePoints(const Ogre::FontPtr& font, const std::set<unsigned int>& codePoints);

    void addTextBox(const std::string& ID, const std::string& text,
                    Ogre::Real x, Ogre::Real y, Ogre::Real width,
                    Ogre::Real height, const Ogre::ColourValue& color =
                    Ogre::ColourValue(1.0, 1.0, 1.0, 1.0));

    void removeTextBox(const std::string& ID);

    void setText(const std::string& ID, const std::string& Text);

    //! \brief Change the text color
    void setColor(const std::string& ID, const Ogre::ColourValue& color);

    //! \brief Change the character height (in pixels) of an existing text box
    void setCharacterHeight(const std::string& ID, Ogre::Real height);

    void moveText(const std::string& ID, Ogre::Real left, Ogre::Real top);

private:
    Ogre::OverlayManager* mOverlayMgr;
    Ogre::Overlay* mOverlay;
    Ogre::OverlayContainer* mPanel;
};

#endif // TEXTRENDERER_H
