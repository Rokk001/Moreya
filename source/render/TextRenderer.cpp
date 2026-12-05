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

#include "render/TextRenderer.h"

#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/Translation.h"

#include <OgreResourceGroupManager.h>
#include <Overlay/OgreFontManager.h>
#include <Overlay/OgreOverlayManager.h>
#include <Overlay/OgreOverlay.h>
#include <Overlay/OgreOverlayContainer.h>

#include <vector>

template<> TextRenderer* Ogre::Singleton<TextRenderer>::msSingleton = nullptr;

namespace
{
//! \brief The code point ranges of the sorted code points: every run of consecutive code points is one range.
std::vector<Ogre::Font::CodePointRange> toRanges(const std::set<unsigned int>& codePoints)
{
    std::vector<Ogre::Font::CodePointRange> ranges;
    for(unsigned int codePoint : codePoints)
    {
        if(!ranges.empty() && (ranges.back().second + 1 == codePoint))
            ranges.back().second = codePoint;
        else
            ranges.push_back(Ogre::Font::CodePointRange(codePoint, codePoint));
    }
    return ranges;
}
} // namespace

//! \brief Sorts the missing characters into the font and its wide merge font.
void TextRenderer::addCodePoints(const Ogre::FontPtr& font, const std::set<unsigned int>& codePoints)
{
    if(!font)
        return;
    std::set<unsigned int> own;
    std::set<unsigned int> wide;
    const Ogre::Font::CodePointRangeList& existing = font->getCodePointRangeList();
    for(unsigned int codePoint : codePoints)
    {
        bool covered = false;
        for(const Ogre::Font::CodePointRange& range : existing)
            covered = covered || ((codePoint >= range.first) && (codePoint <= range.second));
        if(covered)
            continue;
        if(Translation::isWideFontCodePoint(codePoint))
            wide.insert(codePoint);
        else
            own.insert(codePoint);
    }
    if(own.empty() && wide.empty())
        return;

    const bool reload = font->isLoaded();
    if(reload)
        font->unload();
    const std::vector<Ogre::Font::CodePointRange> ownRanges = toRanges(own);
    for(const Ogre::Font::CodePointRange& range : ownRanges)
        font->addCodePointRange(range);
    if(!wide.empty())
    {
        Ogre::ResourceGroupManager& groups = Ogre::ResourceGroupManager::getSingleton();
        if(!groups.resourceExists(font->getGroup(), Translation::WIDE_FONT_FILE))
        {
            OD_LOG_ERR("The font file " + Translation::WIDE_FONT_FILE + " is missing; " + Helper::toString(wide.size())
                + " characters of the font " + font->getName() + " stay missing");
        }
        else
        {
            const std::string wideName = font->getName() + "Wide";
            Ogre::FontManager& fonts = Ogre::FontManager::getSingleton();
            Ogre::FontPtr wideFont = fonts.getByName(wideName, font->getGroup());
            if(!wideFont)
            {
                wideFont = fonts.create(wideName, font->getGroup());
                wideFont->setType(Ogre::FT_TRUETYPE);
                wideFont->setSource(Translation::WIDE_FONT_FILE);
                // The same line height as the own font file (Translation::WIDE_FONT_SIZE_FACTOR)
                wideFont->setTrueTypeSize(font->getTrueTypeSize() * Translation::WIDE_FONT_SIZE_FACTOR);
                wideFont->setTrueTypeResolution(font->getTrueTypeResolution());
                font->addMergeFont(wideFont);
            }
            const std::vector<Ogre::Font::CodePointRange> wideRanges = toRanges(wide);
            for(const Ogre::Font::CodePointRange& range : wideRanges)
                wideFont->addCodePointRange(range);
        }
    }
    if(reload)
    {
        OD_LOG_WRN("The font " + font->getName() + " was loaded before it got the characters of the languages");
        font->load();
    }
}

TextRenderer::TextRenderer() :
        mOverlayMgr(Ogre::OverlayManager::getSingletonPtr()),
        mOverlay(mOverlayMgr->create("overlay1")),
        mPanel(static_cast<Ogre::OverlayContainer*>(mOverlayMgr->createOverlayElement("Panel", "container1")))
{
    // The text boxes and the texts above the creatures show the texts of every language with this font
    addCodePoints(Ogre::FontManager::getSingleton().getByName("MedievalSharp", "GUI"),
        Translation::getLanguageCodePoints(std::string()));
    mPanel->setDimensions(1, 1);
    mPanel->setPosition(0, 0);

    mOverlay->add2D(mPanel);
    mOverlay->show();
}

TextRenderer::~TextRenderer()
{
    // note: Ogre does this.
    //mOverlayMgr->destroyOverlayElement(mPanel);
    //mOverlayMgr->destroy(mOverlay);
}

void TextRenderer::addTextBox(const std::string& ID, const std::string& text,
                              Ogre::Real x, Ogre::Real y, Ogre::Real width, Ogre::Real height,
                              const Ogre::ColourValue& color)
{
    Ogre::OverlayElement* textBox = mOverlayMgr->createOverlayElement("TextArea", ID);
    textBox->setDimensions(width, height);
    textBox->setMetricsMode(Ogre::GMM_PIXELS);
    textBox->setPosition(x, y);
    textBox->setParameter("font_name", "MedievalSharp");
    textBox->setParameter("char_height", "16");
    textBox->setColour(color);

    textBox->setCaption(text);

    mPanel->addChild(textBox);
}

void TextRenderer::removeTextBox(const std::string& ID)
{
    mPanel->removeChild(ID);
    mOverlayMgr->destroyOverlayElement(ID);
}

void TextRenderer::setText(const std::string& ID, const std::string& text)
{
    Ogre::OverlayElement* textBox = mOverlayMgr->getOverlayElement(ID);
    // Note: We make ogre handle an UTF8 string
    if (textBox != nullptr)
        textBox->setCaption(text);
}

void TextRenderer::setColor(const std::string& ID, const Ogre::ColourValue& color)
{
    Ogre::OverlayElement* textBox = mOverlayMgr->getOverlayElement(ID);
    if (textBox != nullptr)
        textBox->setColour(color);
}

void TextRenderer::setCharacterHeight(const std::string& ID, Ogre::Real height)
{
    Ogre::OverlayElement* textBox = mOverlayMgr->getOverlayElement(ID);
    if (textBox != nullptr)
        textBox->setParameter("char_height", Helper::toString(height));
}

void TextRenderer::moveText(const std::string& ID, Ogre::Real left, Ogre::Real top)
{
    Ogre::OverlayElement* textBox = mPanel->getChild(ID);
    if (textBox != nullptr)
        textBox->setPosition(left, top);
}
