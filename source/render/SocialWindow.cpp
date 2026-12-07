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

#include "render/SocialWindow.h"

#include "creaturemood/CreatureMood.h"
#include "creatureskill/CreatureSkillTreeView.h"
#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/CreatureMoodValues.h"
#include "game/CreatureAppearance.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "modes/ModeManager.h"
#include "network/ODClient.h"
#include "render/Gui.h"
#include "render/CreatureAppearancePicture.h"
#include "render/CreaturePortrait.h"
#include "render/DungeonbookQuirks.h"
#include "render/ODFrameListener.h"
#include "rooms/RoomType.h"
#include "social/CreaturePosts.h"
#include "social/PostLog.h"
#include "social/SocialGenerator.h"
#include "social/SocialProfileCache.h"
#include "utils/ConfigManager.h"
#include "utils/Translation.h"
#include "ODApplication.h"

#include <CEGUI/Font.h>
#include <CEGUI/FontManager.h>
#include <CEGUI/Image.h>
#include <CEGUI/ImageManager.h>
#include <CEGUI/InputEvent.h>
#include <CEGUI/PropertyHelper.h>
#include <CEGUI/widgets/Combobox.h>
#include <CEGUI/widgets/FrameWindow.h>
#include <CEGUI/widgets/ListboxTextItem.h>
#include <CEGUI/widgets/ProgressBar.h>
#include <CEGUI/widgets/PushButton.h>
#include <CEGUI/widgets/Scrollbar.h>
#include <CEGUI/Window.h>
#include <CEGUI/WindowManager.h>

#include <algorithm>
#include <cmath>
#include <deque>
#include <functional>
#include <iomanip>
#include <locale>
#include <map>
#include <sstream>

namespace
{
//! Number of posts shown in the feed at most
const std::size_t MAX_FEED_ROWS = 25;
//! Number of posts shown as pictures in the posts column of the profile at most (ProfilePage/PostThumb0..5)
const std::size_t MAX_OWN_POSTS = 6;
//! Rows of the creature list and of the two feeds in gui/WindowSocial.layout (ListRows/Row0.., FeedRows/Row0..).
//! A post row holds the portrait, the name line, two lines of text and the picture of the post below them.
const std::size_t LIST_ROWS = 7;
const std::size_t FEED_ROWS = 3;
//! Number of item slots of the inventory page (6 equipment, 3 potions, 4 inventory)
const std::size_t ITEM_SLOTS = 13;
//! The window checks for changes at most this often (real seconds), so at most 4 redraws per second
const float REFRESH_CHECK_INTERVAL = 0.25f;
//! The relative times of the feed are refreshed at least this often while the window is open
const float FEED_TIME_REFRESH_INTERVAL = 5.0f;

//! Posts younger than this many seconds are shown as "just now"
const double AGE_JUST_NOW_SECONDS = 10.0;
const double SECONDS_PER_MINUTE = 60.0;
const double SECONDS_PER_HOUR = 3600.0;
//! Colours of the caption of the active and of the inactive tab (ARGB)
const char* const TAB_COLOUR_ACTIVE = "FFF2C860";
const char* const TAB_COLOUR_INACTIVE = "FFF0E2C0";
//! Colour of the caption of a button that cannot be used (the disabled text colour of OD/Button)
const char* const TAB_COLOUR_DISABLED = "FF8C7B62";

const char* const FEED_NAME_COLOUR = "[colour='FFF2C860']";
const char* const FEED_TIME_COLOUR = "[colour='FFB8AC90']";
const char* const FEED_TEXT_COLOUR = "[colour='FFE8DCC0']";

//! Language keys of the labels of the filter choices, in their displayed order
const char* const FILTER_KEYS[] = {"ui.dungeonbook.filter.all", "ui.dungeonbook.filter.zivs",
    "ui.dungeonbook.filter.fighters", "ui.dungeonbook.filter.unhappy"};
//! Names of the navigation buttons, in their displayed order
//! The highlighted list row of the chosen menu sheet and the caption colour of its list and buttons (OD/MenuCompactButton
//! NormalTextColour), used for the entries of the creature filter (INGAME-QS-12 K8)
const char* const FILTER_SELECTION_BRUSH = "ODMenuTemplate/LoadRowSelected";
const char* const FILTER_TEXT_COLOUR = "FFF9DAB0";
const char* const NAV_BUTTONS[] = {"NavFeed", "NavProfile", "NavValues", "NavInventory"};
//! The fifth button of the navigation bar, after the four pages (plan INGAME-QS-11 K4): it shows the skill tree of the
//! creature as the Skills page of the book (INGAME-QS-12 K7)
const char* const NAV_SKILLS_BUTTON = "NavSkills";
//! Paths of a skill tree shown side by side on the Skills page (gui/WindowSocial.layout SkillsPage/Column0..3)
const std::size_t SKILL_TREE_COLUMNS = 4;
//! Colours of the symbol of the skills button while it can be used and while the creature has no skill tree
const char* const NAV_ICON_ENABLED = "tl:FFFFFFFF tr:FFFFFFFF bl:FFFFFFFF br:FFFFFFFF";
const char* const NAV_ICON_DISABLED = "tl:FF606060 tr:FF606060 bl:FF606060 br:FF606060";
//! Fonts of the name and of the handle of the profile line, as in gui/WindowSocial.layout ProfilePage/NameText
const char* const PROFILE_NAME_FONT = "MedievalSharp-12";
const char* const PROFILE_HANDLE_FONT = "MedievalSharp-8";
//! Lines of the buffs and debuffs on the profile page (ProfilePage/EffectLine0..2)
const std::size_t PROFILE_EFFECT_LINES = 3;
//! Spaces between the name and the handle of the profile line
const char* const PROFILE_HANDLE_GAP = "   ";
//! The head "< Name >" in fractions of its width (gui/WindowSocial.layout Header): the middle of the name, the largest
//! half width of the name box (the box of the layout), the space added on each side of the name and the space between
//! the name box and an arrow. With the largest name box the arrows stand where the layout puts them.
const float HEADER_CENTRE = 0.5f;
const float HEADER_NAME_HALF_WIDTH = 0.2335f;
const float HEADER_NAME_PADDING = 0.01f;
const float HEADER_ARROW_GAP = 0.0076f;
//! Digits between two thousands commas of a value ("42,600", book-variant-2)
const std::string::size_type THOUSANDS_GROUP = 3;
//! Characters of one value line in the attribute cells (Strength, Dexterity, Life, Mana side by side in one row,
//! book-variant-2, owner decision 816): a longer value continues on the next line of its cell
const std::string::size_type ATTRIBUTE_LINE_CHARS = 14;

bool isEntryBefore(const std::pair<std::string, std::string>& a, const std::pair<std::string, std::string>& b)
{
    return a.first < b.first;
}

//! \brief CEGUI reads [ as the start of a tag in parsed text
std::string escapeMarkup(const std::string& text)
{
    std::string result;
    for(std::size_t i = 0; i < text.size(); ++i)
    {
        if(text[i] == '[')
            result += '\\';
        result += text[i];
    }
    return result;
}

//! \brief The age of a post in words ("just now", "5 min ago") in the chosen language.
std::string formatAge(int64_t turns)
{
    double seconds = static_cast<double>(turns) / ODApplication::turnsPerSecond;
    std::map<std::string, std::string> values;
    if(seconds < AGE_JUST_NOW_SECONDS)
        return Translation::tr("ui.dungeonbook.age.justnow");
    if(seconds < SECONDS_PER_MINUTE)
    {
        values["count"] = std::to_string(static_cast<int32_t>(seconds));
        return Translation::tr("ui.dungeonbook.age.seconds", values);
    }
    if(seconds < SECONDS_PER_HOUR)
    {
        values["count"] = std::to_string(static_cast<int32_t>(seconds / SECONDS_PER_MINUTE));
        return Translation::tr("ui.dungeonbook.age.minutes", values);
    }
    values["count"] = std::to_string(static_cast<int32_t>(seconds / SECONDS_PER_HOUR));
    return Translation::tr("ui.dungeonbook.age.hours", values);
}

//! \brief The text of the key with one value, in the chosen language (UTF-8).
std::string trWith(const char* key, const char* name, const std::string& value)
{
    std::map<std::string, std::string> values;
    values[name] = value;
    return Translation::tr(key, values);
}

//! \brief The level text of a creature row ("Lv. 3", the crown for the champion) as markup text.
std::string levelText(bool champion, uint32_t level)
{
    if(champion)
        return CHAMPION_CROWN_MARKUP;
    return trWith("ui.dungeonbook.level", "level", std::to_string(level));
}

//! \brief Uses locally recorded creatures when roster snapshots cannot be requested.
bool useLocalCreatureRoster()
{
    const ODClient& client = ODClient::getSingleton();
    return client.isReplay() || !client.supportsDungeonbookRoster();
}

//! \brief The text of a post, empty if its category has no template
std::string renderPostText(const social::Post& post, const social::CreatureProfile& profile)
{
    social::SocialProfileCache& cache = social::SocialProfileCache::getSingleton();
    int32_t level = 0;
    std::string room;
    if((post.mCategory == social::PostCategory::LevelUp) || (post.mCategory == social::PostCategory::Payday))
        level = post.mArgument;
    else if((post.mCategory == social::PostCategory::Work) || (post.mCategory == social::PostCategory::Train) ||
        (post.mCategory == social::PostCategory::Wish) || (post.mCategory == social::PostCategory::ThanksWish))
        room = social::CreaturePosts::getRoomName(post.mArgument);

    return social::SocialGenerator::renderPost(cache.getData(), profile, post.mIsWorker,
        social::getPostCategoryName(post.mCategory), post.mVariant, level, room,
        post.mCategory >= social::PostCategory::Bought ? "" : post.mOther,
        post.mCategory >= social::PostCategory::Bought ? post.mOther : "");
}

//! \brief Name of the painted scene (DungeonbookIcons/Post...) of the room of a post: the place where the creature
//! worked, trained or wants to go. Empty if the room has no scene of its own.
std::string roomPictureName(int32_t roomType)
{
    switch(static_cast<RoomType>(roomType))
    {
        case RoomType::dungeonTemple: return "PostTemple";
        case RoomType::temple: return "PostTemple";
        case RoomType::dormitory: return "PostSleep";
        case RoomType::treasury: return "PostGold";
        case RoomType::casino: return "PostGold";
        case RoomType::portal: return "PostPortal";
        case RoomType::portalWave: return "PostPortal";
        case RoomType::workshop: return "PostWorkshop";
        case RoomType::trainingHall: return "PostTrain";
        case RoomType::library: return "PostLibrary";
        case RoomType::hatchery: return "PostFood";
        case RoomType::crypt: return "PostDied";
        case RoomType::prison: return "PostJail";
        case RoomType::torture: return "PostJail";
        case RoomType::bridgeWooden: return "PostDig";
        case RoomType::bridgeStone: return "PostDig";
        case RoomType::arena: return "PostFight";
        case RoomType::guardRoom: return "PostFight";
        case RoomType::toilet: return "PostToilet";
        case RoomType::merchant: return "PostMerchant";
        case RoomType::herbGarden: return "PostPotion";
        case RoomType::alchemyLab: return "PostPotion";
        case RoomType::tavern: return "PostTavern";
        case RoomType::infirmary: return "PostHurt";
        case RoomType::ghostRoom: return "PostGhost";
        case RoomType::spa: return "PostSpa";
        default: return "";
    }
}

//! \brief Name of the painted scene (DungeonbookIcons/Post...) that shows what the post is about, as the pictures
//! of the posts in book-switch-variant-1: a mine for digging, a treasure chest for gold, a crawler fight for fights,
//! a golden arrow for a level up, a sack and meat for hunger, and so on. Work, training and wish posts show the
//! scene of their room. Every category has a scene, so two posts of different kinds never share a picture.
std::string postPictureName(const social::Post& post)
{
    using social::PostCategory;
    switch(post.mCategory)
    {
        case PostCategory::Work:
        case PostCategory::ThanksWork:
        {
            const std::string room = roomPictureName(post.mArgument);
            return room.empty() ? "PostDig" : room;
        }
        case PostCategory::Train:
        {
            const std::string room = roomPictureName(post.mArgument);
            return room.empty() ? "PostTrain" : room;
        }
        case PostCategory::Wish:
        case PostCategory::ThanksWish:
        {
            const std::string room = roomPictureName(post.mArgument);
            return room.empty() ? "PostUnhappy" : room;
        }
        case PostCategory::Eat:
        case PostCategory::ComplainHungry:
        case PostCategory::ThanksHungry:
            return "PostFood";
        case PostCategory::Sleep:
        case PostCategory::ComplainBed:
        case PostCategory::ThanksBed:
        case PostCategory::ComplainTired:
        case PostCategory::ThanksTired:
            return "PostSleep";
        case PostCategory::Payday:
        case PostCategory::ComplainWage:
        case PostCategory::ThanksWage:
            return "PostGold";
        case PostCategory::Fight:
        case PostCategory::ComplainFight:
        case PostCategory::ThanksFight:
            return "PostFight";
        case PostCategory::Hurt:
        case PostCategory::Ko:
        case PostCategory::ComplainWounded:
        case PostCategory::ThanksWounded:
            return "PostHurt";
        case PostCategory::LevelUp:
            return "PostLevelUp";
        case PostCategory::Unhappy:
        case PostCategory::ComplainWork:
            return "PostUnhappy";
        case PostCategory::Died:
            return "PostDied";
        case PostCategory::Jail:
            return "PostJail";
        case PostCategory::PickedUp:
        case PostCategory::ComplainHeld:
        case PostCategory::ThanksHeld:
            return "PostHand";
        case PostCategory::Arrived:
        case PostCategory::Left:
            return "PostPortal";
        case PostCategory::Friendship:
        case PostCategory::Converted:
        case PostCategory::Couple:
            return "PostFriends";
        case PostCategory::Hatred:
        case PostCategory::Nemesis:
        case PostCategory::Breakup:
        case PostCategory::SplitUp:
            return "PostHatred";
        case PostCategory::Relieved:
        case PostCategory::Filthy:
            return "PostToilet";
        case PostCategory::Bought:
        case PostCategory::Bargain:
        case PostCategory::Fleeced:
            return "PostMerchant";
        case PostCategory::Gift:
        case PostCategory::EpicFind:
            return "PostGift";
        case PostCategory::Drank:
        case PostCategory::ComplainThirsty:
        case PostCategory::ThanksThirsty:
        case PostCategory::DuelWon:
        case PostCategory::DuelLost:
        case PostCategory::Drunk:
        case PostCategory::Hungover:
            return "PostTavern";
        case PostCategory::GhostScared:
        case PostCategory::GhostHunted:
            return "PostGhost";
        case PostCategory::Relaxed:
            return "PostSpa";
        default:
            return "";
    }
}

//! \brief Sets the whole plain text of a window. Names and texts are never shortened (owner decision 732): the
//! windows of the book word wrap and gui/WindowSocial.layout gives them the room of the longest name and post
//! (check_dungeonbook_profile_layout.py measures it with the shipped font).
void setFullText(CEGUI::Window* window, const std::string& text)
{
    window->setText(Gui::toCeguiText(escapeMarkup(text)));
}

//! \brief The length of the longest start of the UTF-8 text that is at most the given number of bytes long and does
//! not end inside a character.
std::string::size_type utf8Prefix(const std::string& text, std::string::size_type bytes)
{
    std::string::size_type end = std::min(bytes, text.size());
    while(end > 0 && end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
        --end;
    return end;
}

//! \brief The width of a UTF-8 text in the given font.
float measureFontText(const CEGUI::Font* font, const std::string& text)
{
    return font->getTextExtent(Gui::toCeguiText(text));
}

//! \brief Lines of the text when it wraps at spaces to the given width in the given font, as CEGUI word wrap does: a
//! word that is wider than the line is cut after its last character that fits, and Chinese and Japanese text breaks
//! between its characters (the text parser of the game, Translation::countWrappedLines). Line breaks of the text start
//! a new line.
std::size_t countWrappedTextLines(const CEGUI::Font& font, const std::string& text, float width)
{
    const std::function<float(const std::string&)> measure = std::bind(&measureFontText, &font, std::placeholders::_1);
    return Translation::countWrappedLines(text, width, measure);
}

//! \brief True when the plain text fits the box of the window in its font: on one line, or, for a wrapped window,
//! on as many lines as the window is high and with no word wider than the window.
bool textFitsWindow(const CEGUI::Window* window, const std::string& text, bool wrapped)
{
    const CEGUI::Font* font = window->getFont();
    if(font == nullptr)
        return true;

    const CEGUI::Sizef size = window->getPixelSize();
    if(!wrapped)
        return text.find('\n') == std::string::npos && font->getTextExtent(Gui::toCeguiText(text)) <= size.d_width;

    // A word may not be wider than the box; Chinese and Japanese text may break between any two of its characters
    std::istringstream words(text);
    std::string word;
    while(words >> word)
    {
        const std::vector<std::string> pieces = Translation::splitLineBreakPieces(word);
        for(const std::string& piece : pieces)
        {
            if(font->getTextExtent(Gui::toCeguiText(piece)) > size.d_width)
                return false;
        }
    }
    const std::size_t lines = std::max<std::size_t>(1, static_cast<std::size_t>(size.d_height / font->getLineSpacing()));
    return countWrappedTextLines(*font, text, size.d_width) <= lines;
}

//! \brief Shows the plain text in the window so that it fits its box (book-variant-2, plan INGAME-QS-11 K1): a text
//! that is longer than its place is cut at the end and gets "...", and its tooltip shows the whole text followed by the
//! given tooltip. A text that fits gets the given tooltip. One line, or with wrapped as many lines as the window is high.
void setFittedText(CEGUI::Window* window, const std::string& text, bool wrapped, const std::string& tooltip)
{
    const std::string flat = wrapped ? text : text.substr(0, text.find('\n'));
    if(textFitsWindow(window, flat, wrapped))
    {
        window->setText(Gui::toCeguiText(escapeMarkup(flat)));
        window->setTooltipText(Gui::toCeguiText(escapeMarkup(tooltip)));
        return;
    }

    std::string::size_type length = flat.size();
    std::string shortened = "...";
    while(length > 0)
    {
        length = utf8Prefix(flat, length - 1);
        std::string start = flat.substr(0, length);
        while(!start.empty() && start[start.size() - 1] == ' ')
            start.erase(start.size() - 1);
        shortened = start + "...";
        if(textFitsWindow(window, shortened, wrapped))
            break;
    }
    window->setText(Gui::toCeguiText(escapeMarkup(shortened)));
    // The whole text, then the explaining text of the window when it has one
    window->setTooltipText(Gui::toCeguiText(escapeMarkup(tooltip.empty() ? text : text + "\n" + tooltip)));
}

//! \brief Joins the entries of a social line with commas ("Shiny rocks, Warm puddles").
std::string joinSocialList(const std::vector<std::string>& values)
{
    std::string result;
    for(const std::string& value : values)
        result += (result.empty() ? "" : ", ") + value;
    return result;
}

//! \brief Returns the value after "label: " of the first line of the statistics text that starts with the label,
//! without colour and font markup tags. The result is empty if the line does not exist.
std::string findStatisticsValue(const std::string& stats, const std::string& label)
{
    const std::string prefix = label + ": ";
    std::string::size_type lineStart = 0;
    while(lineStart < stats.size())
    {
        std::string::size_type lineEnd = stats.find('\n', lineStart);
        if(lineEnd == std::string::npos)
            lineEnd = stats.size();
        const std::string line = stats.substr(lineStart, lineEnd - lineStart);
        lineStart = lineEnd + 1;
        // The markup of a line may start before the label (a font or colour tag), so the tags are dropped first
        std::string plain;
        bool inTag = false;
        for(std::size_t i = 0; i < line.size(); ++i)
        {
            if(line[i] == '[')
                inTag = true;
            else if(line[i] == ']' && inTag)
                inTag = false;
            else if(!inTag)
                plain += line[i];
        }
        if(plain.compare(0, prefix.size(), prefix) == 0)
            return plain.substr(prefix.size());
    }
    return std::string();
}

//! \brief The number text with a comma between the thousands of its whole part ("42600.5" -> "42,600.5"). The digits
//! stay as they are; a text in exponent form, "inf" or "nan" is returned unchanged.
std::string groupThousands(const std::string& number)
{
    std::string result = number;
    if(result.find_first_of("eEin") != std::string::npos)
        return result;

    const std::string::size_type sign = (!result.empty() && result[0] == '-') ? 1 : 0;
    std::string::size_type wholeEnd = result.find('.');
    if(wholeEnd == std::string::npos)
        wholeEnd = result.size();
    for(std::string::size_type comma = wholeEnd; comma > sign + THOUSANDS_GROUP; comma -= THOUSANDS_GROUP)
        result.insert(comma - THOUSANDS_GROUP, ",");
    return result;
}

//! \brief Formats a Dungeonbook value rounded to at most two decimals without zeros at the end (owner decision 830,
//! Creature::formatRoundedNumber), with a comma between the thousands of the whole part as in book-variant-2
//! ("42,600"). 14.8 stays "14.8", 51.59700000000005 is shown as "51.6", 41.666666666666664 as "41.67".
std::string formatProfileValue(double value)
{
    return groupThousands(Creature::formatRoundedNumber(value));
}

//! \brief Breaks a value into the lines of an attribute cell (owner decision 816): at most ATTRIBUTE_LINE_CHARS
//! characters per line, broken after a comma or point or before the exponent when one lies in the second half of the
//! line, otherwise after the last character that fits. Every character is kept, nothing is rounded or cut.
std::string breakAttributeValue(const std::string& value)
{
    std::string result;
    std::string rest = value;
    while(rest.size() > ATTRIBUTE_LINE_CHARS)
    {
        std::string::size_type cut = ATTRIBUTE_LINE_CHARS;
        for(std::string::size_type i = ATTRIBUTE_LINE_CHARS; i >= ATTRIBUTE_LINE_CHARS / 2; --i)
        {
            if(rest[i - 1] == ',' || rest[i - 1] == '.' || rest[i] == 'e' || rest[i] == 'E')
            {
                cut = i;
                break;
            }
        }
        result += rest.substr(0, cut) + "\n";
        rest = rest.substr(cut);
    }
    return result + rest;
}

//! \brief Splits a statistics value like "12.5 / 40" at its " / " separators.
std::vector<std::string> splitStatisticsValue(const std::string& value)
{
    std::vector<std::string> parts;
    std::string::size_type start = 0;
    while(true)
    {
        const std::string::size_type separator = value.find(" / ", start);
        parts.push_back(value.substr(start, separator == std::string::npos ? std::string::npos : separator - start));
        if(separator == std::string::npos)
            return parts;
        start = separator + 3;
    }
}

//! \brief A value of the roster or of a creature built of text references ("none", the names of templates, skills and
//! items; Creature::getSkillListText and the like) in the chosen language: every part between the separators is
//! resolved on its own (Translation::resolve), a plain part stays as it is.
std::string resolveValueParts(const std::string& value, const std::string& separator)
{
    std::string result;
    std::string::size_type start = 0;
    while(true)
    {
        const std::string::size_type found = value.find(separator, start);
        result += Translation::resolve(value.substr(start, found == std::string::npos ? std::string::npos : found - start));
        if(found == std::string::npos)
            return result;
        result += separator;
        start = found + separator.size();
    }
}

//! \brief The statistics value with every part that is a plain number rounded to at most two decimals and its
//! thousands grouped (formatProfileValue, owner decision 830). The server already writes the values rounded; a text
//! of an older server with the raw sum (51.59700000000005) is rounded here as well.
std::string formatStatisticsNumbers(const std::string& value)
{
    if(value.empty())
        return "-";

    const std::vector<std::string> parts = splitStatisticsValue(value);
    std::string result;
    for(std::size_t i = 0; i < parts.size(); ++i)
    {
        std::istringstream parser(parts[i]);
        parser.imbue(std::locale::classic());
        double number = 0.0;
        std::string rest;
        const bool isNumber = static_cast<bool>(parser >> number) && !(parser >> rest);
        result += (i > 0 ? " / " : "") + (isNumber ? formatProfileValue(number) : parts[i]);
    }
    return result;
}

//! \brief "filled / slots" for a statistics value listing one item or "-" per slot ("Healing Draught / - / -").
std::string countFilledSlots(const std::string& value)
{
    if(value.empty())
        return "-";

    const std::vector<std::string> parts = splitStatisticsValue(value);
    std::size_t filled = 0;
    for(const std::string& part : parts)
    {
        if(!part.empty() && part != "-")
            ++filled;
    }
    return std::to_string(filled) + " / " + std::to_string(parts.size());
}

//! \brief Lets the mouse wheel of every window below the given one reach it.
void propagateMouseInput(CEGUI::Window* window)
{
    for(std::size_t i = 0; i < window->getChildCount(); ++i)
    {
        CEGUI::Window* child = window->getChildAtIdx(i);
        child->setMouseInputPropagationEnabled(true);
        propagateMouseInput(child);
    }
}

//! \brief Sets the range of a row scrollbar (one step per row) and returns the first shown row.
std::size_t setupRowScroll(CEGUI::Scrollbar* bar, std::size_t count, std::size_t rows)
{
    bar->setDocumentSize(static_cast<float>(count));
    bar->setPageSize(static_cast<float>(rows));
    bar->setStepSize(1.0f);
    bar->setVisible(count > rows);
    const float maximum = count > rows ? static_cast<float>(count - rows) : 0.0f;
    const float position = std::floor(std::max(0.0f, std::min(bar->getScrollPosition(), maximum)) + 0.5f);
    if(position != bar->getScrollPosition())
        bar->setScrollPosition(position);
    return static_cast<std::size_t>(position);
}

//! \brief Shows the image of the given name in the window, or no image.
void setImage(CEGUI::Window* window, const CEGUI::Image* image)
{
    window->setProperty("Image", image == nullptr ? "" : image->getName());
}

//! \brief Colours the label of a navigation button gold while its page is shown.
void setNavState(CEGUI::Window* button, bool active)
{
    button->getChild("Label")->setProperty("TextColours", active ? TAB_COLOUR_ACTIVE : TAB_COLOUR_INACTIVE);
}
}

//! \brief Connects the persistent roster, filter, feed links and creature page controls.
SocialWindow::SocialWindow(CEGUI::Window* rootWindow, GameMap& gameMap) :
    mGameMap(gameMap),
    mWindow(rootWindow->getChild("SocialWindow")),
    mFilter(CreatureFilter::All),
    mPage(Page::Home),
    mUpdatingRows(false),
    mShownRosterVersion(0),
    mShownPostVersion(0),
    mSinceRefreshCheck(0.0f),
    mSinceFeedRebuild(0.0f),
    mShownProfilePostVersion(0),
    mSinceProfileRefresh(0.0f),
    mLanguageListener(0)
{
    CEGUI::Window* home = mWindow->getChild("HomePage");
    CEGUI::Combobox* filter = static_cast<CEGUI::Combobox*>(home->getChild("Filter"));
    for(std::size_t i = 0; i < 4; ++i)
    {
        CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(Gui::trCegui(FILTER_KEYS[i]), static_cast<CEGUI::uint>(i));
        // The entries of the drop-down look like the list rows of the chosen menu sheet (INGAME-QS-12 K8): its caption
        // colour, and the sheet's highlighted row for the chosen entry
        item->setSelectionBrushImage(FILTER_SELECTION_BRUSH);
        item->setTextColours(CEGUI::PropertyHelper<CEGUI::Colour>::fromString(FILTER_TEXT_COLOUR));
        filter->addItem(item);
    }
    filter->setText(Gui::trCegui(FILTER_KEYS[0]));
    connect(filter, CEGUI::Combobox::EventListSelectionAccepted, CEGUI::Event::Subscriber(&SocialWindow::onFilterClicked, this));
    for(std::size_t i = 0; i < 4; ++i)
    {
        CEGUI::Window* nav = mWindow->getChild(std::string("NavBar/") + NAV_BUTTONS[i]);
        // The pages of one creature follow the start page in the order of the navigation buttons
        nav->setUserString("Page", std::to_string(i + 1));
        connect(nav, CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&SocialWindow::onNavClicked, this));
    }
    // The fifth button of the bar shows the skill tree of the creature as the Skills page of the book
    connect(mWindow->getChild(std::string("NavBar/") + NAV_SKILLS_BUTTON), CEGUI::PushButton::EventClicked,
        CEGUI::Event::Subscriber(&SocialWindow::onSkillTreeClicked, this));
    for(std::size_t i = 0; i < LIST_ROWS; ++i)
    {
        CEGUI::Window* button = home->getChild("ListRows/Row" + std::to_string(i) + "/Button");
        button->setUserString("Row", std::to_string(i));
        connect(button, CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&SocialWindow::onListRowClicked, this));
    }
    const std::function<void()> languageChanged = std::bind(&SocialWindow::onLanguageChanged, this);
    mLanguageListener = Translation::addListener(languageChanged);
    // The back arrow sits in the title bar of the book (book-switch-variant-1)
    connect(mWindow->getChild("BackButton"), CEGUI::PushButton::EventClicked,
        CEGUI::Event::Subscriber(&SocialWindow::onBackClicked, this));
    connect(mWindow->getChild("Header/PrevButton"), CEGUI::PushButton::EventClicked,
        CEGUI::Event::Subscriber(&SocialWindow::onPreviousClicked, this));
    connect(mWindow->getChild("Header/NextButton"), CEGUI::PushButton::EventClicked,
        CEGUI::Event::Subscriber(&SocialWindow::onNextClicked, this));
    connect(home->getChild("ListScroll"), CEGUI::Scrollbar::EventScrollPositionChanged,
        CEGUI::Event::Subscriber(&SocialWindow::onListScrolled, this));
    connect(home->getChild("ListRows"), CEGUI::Window::EventMouseWheel,
        CEGUI::Event::Subscriber(&SocialWindow::onListWheel, this));
    propagateMouseInput(home->getChild("ListRows"));
    const char* const feedPages[] = {"HomePage", "FeedPage"};
    for(const char* feedPage : feedPages)
    {
        CEGUI::Window* page = mWindow->getChild(feedPage);
        connect(page->getChild("FeedScroll"), CEGUI::Scrollbar::EventScrollPositionChanged,
            CEGUI::Event::Subscriber(&SocialWindow::onFeedScrolled, this));
        connect(page->getChild("FeedRows"), CEGUI::Window::EventMouseWheel,
            CEGUI::Event::Subscriber(&SocialWindow::onFeedWheel, this));
        propagateMouseInput(page->getChild("FeedRows"));
        // The feed of one creature holds no button (plan INGAME-QS-11 K4); only the rows of the start page open
        // the creature of a post
        for(std::size_t i = 0; (i < FEED_ROWS) && (std::string(feedPage) == "HomePage"); ++i)
        {
            CEGUI::Window* link = page->getChild("FeedRows/Row" + std::to_string(i) + "/ProfileLink");
            connect(link, CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&SocialWindow::onLinkClicked, this));
        }
    }
}

//! \brief Disconnects the controls of the book.
SocialWindow::~SocialWindow()
{
    Translation::removeListener(mLanguageListener);
    for(CEGUI::Event::Connection& connection : mLinkConnections)
        connection->disconnect();
}

//! \brief Writes the filter choices in the chosen language and, while the book is open, draws every page again, so
//! that a language change shows at once.
void SocialWindow::onLanguageChanged()
{
    CEGUI::Combobox* filter = static_cast<CEGUI::Combobox*>(mWindow->getChild("HomePage/Filter"));
    for(std::size_t i = 0; i < 4; ++i)
    {
        CEGUI::ListboxItem* item = filter->getListboxItemFromIndex(i);
        if(item != nullptr)
            item->setText(Gui::trCegui(FILTER_KEYS[i]));
    }
    filter->setText(Gui::trCegui(FILTER_KEYS[static_cast<std::size_t>(mFilter)]));
    if(mWindow->isVisible())
        rebuildCreatureList();
}

void SocialWindow::connect(CEGUI::Window* window, const CEGUI::String& event, const CEGUI::Event::Subscriber& subscriber)
{
    mLinkConnections.push_back(window->subscribeEvent(event, subscriber));
}

void SocialWindow::setTabState(CEGUI::Window* tab, const std::string& label, bool active)
{
    // A bare '[' starts a CEGUI markup tag and would swallow the caption
    tab->setText(Gui::toCeguiText(active ? "\\[ " + label + " ]" : label));
    tab->setProperty("NormalTextColour", active ? TAB_COLOUR_ACTIVE : TAB_COLOUR_INACTIVE);
}

bool SocialWindow::isVisible() const
{
    return mWindow->isVisible();
}

//! \brief Opens the Dungeonbook and subscribes to its allied roster.
void SocialWindow::show()
{
    if(!mWindow->isVisible())
    {
        mFilter = CreatureFilter::All;
        CEGUI::Combobox* filter = static_cast<CEGUI::Combobox*>(mWindow->getChild("HomePage/Filter"));
        filter->setItemSelectState(static_cast<std::size_t>(0), true);
        filter->setText(Gui::trCegui(FILTER_KEYS[0]));
    }
    if(!mWindow->isVisible() && !useLocalCreatureRoster())
    {
        social::PostLog::getSingleton().clearDungeonbookRoster();
        ODClient::getSingleton().queueClientNotification(ClientNotificationType::askDungeonbookRoster, true);
    }
    mWindow->show();
    mWindow->moveToFront();
    rebuildCreatureList();
    showPage(mSelectedCreature.empty() ? Page::Home : mPage);
    mSinceRefreshCheck = 0.0f;
}

//! \brief Opens a creature on its inventory and resets the roster filter.
void SocialWindow::showCreature(const std::string& creatureName)
{
    mFilter = CreatureFilter::All;
    CEGUI::Combobox* filter = static_cast<CEGUI::Combobox*>(mWindow->getChild("HomePage/Filter"));
    filter->setItemSelectState(static_cast<std::size_t>(0), true);
    filter->setText(Gui::trCegui(FILTER_KEYS[0]));
    mSelectedCreature = creatureName;
    mPage = Page::Inventory;
    show();
}

std::string SocialWindow::renderPostTextForLog(const social::Post& post)
{
    social::SocialProfileCache& cache = social::SocialProfileCache::getSingleton();
    return renderPostText(post, cache.getProfile(post.mCreature, post.mClassName, post.mIsWorker));
}

std::string SocialWindow::describeLatestPost(const std::string& creatureName, int64_t turnNow)
{
    const social::Post* post = social::PostLog::getSingleton().findLatestPost(creatureName);
    if(post == nullptr)
        return "";

    social::SocialProfileCache& cache = social::SocialProfileCache::getSingleton();
    std::string text = renderPostText(*post, cache.getProfile(post->mCreature, post->mClassName, post->mIsWorker));
    if(text.empty())
        return text;

    std::map<std::string, std::string> values;
    values["text"] = text;
    values["age"] = formatAge(turnNow - post->mTurn);
    return Translation::tr("ui.dungeonbook.latest", values);
}

//! \brief Closes the Dungeonbook and stops its roster updates.
void SocialWindow::hide()
{
    if(!mWindow->isVisible())
        return;
    if(!useLocalCreatureRoster())
    {
        ODClient::getSingleton().queueClientNotification(ClientNotificationType::askDungeonbookRoster, false);
        social::PostLog::getSingleton().clearDungeonbookRoster();
    }
    mWindow->hide();
}

//! \brief Redraws the shown page when the post log or the roster changed, every few seconds for the ages of the posts,
//! and the Skills page at every check so that it follows the creature (new ranks at a level-up, a reset).
void SocialWindow::update(float elapsed)
{
    if(!mWindow->isVisible())
        return;

    mSinceRefreshCheck += elapsed;
    mSinceFeedRebuild += elapsed;
    mSinceProfileRefresh += elapsed;
    if(mSinceRefreshCheck < REFRESH_CHECK_INTERVAL)
        return;

    mSinceRefreshCheck = 0.0f;
    // The shown skill tree follows the creature (new ranks at a level-up, a reset); a creature that lost its tree
    // falls back to its inventory
    if(mPage == Page::Skills && !refreshSkills())
        showPage(Page::Inventory);
    social::PostLog& log = social::PostLog::getSingleton();
    if(log.getRosterVersion() != mShownRosterVersion)
        rebuildCreatureList();
    if((log.getVersion() != mShownPostVersion) || (mSinceFeedRebuild >= FEED_TIME_REFRESH_INTERVAL))
        rebuildFeed();
    if((mPage != Page::Home) &&
       ((log.getVersion() != mShownProfilePostVersion) || (mSinceProfileRefresh >= FEED_TIME_REFRESH_INTERVAL)))
        refreshPage();
}

bool SocialWindow::onCloseClicked(const CEGUI::EventArgs& /*e*/)
{
    hide();
    return true;
}

//! \brief Filters the roster and returns to the all-creature feed.
bool SocialWindow::onFilterClicked(const CEGUI::EventArgs& /*e*/)
{
    CEGUI::Combobox* filter = static_cast<CEGUI::Combobox*>(mWindow->getChild("HomePage/Filter"));
    const CEGUI::ListboxItem* item = filter->getSelectedItem();
    if(item == nullptr || item->getID() >= 4)
        return true;
    const CreatureFilter filters[] = {CreatureFilter::All, CreatureFilter::Workers, CreatureFilter::Fighters,
        CreatureFilter::Unhappy};
    mFilter = filters[item->getID()];
    mSelectedCreature.clear();
    rebuildCreatureList();
    showPage(Page::Home);
    return true;
}

//! \brief Opens the clicked roster creature on its inventory.
bool SocialWindow::onListRowClicked(const CEGUI::EventArgs& e)
{
    const CEGUI::WindowEventArgs& args = static_cast<const CEGUI::WindowEventArgs&>(e);
    std::istringstream parser(args.window->getUserString("Row").c_str());
    std::size_t row = 0;
    if(!(parser >> row))
        return true;

    CEGUI::Scrollbar* bar = static_cast<CEGUI::Scrollbar*>(mWindow->getChild("HomePage/ListScroll"));
    const std::size_t index = static_cast<std::size_t>(bar->getScrollPosition() + 0.5f) + row;
    // Selecting a creature shows its inventory right away
    if(index < mListedCreatures.size())
        selectCreature(mListedCreatures[index], Page::Inventory);
    return true;
}

bool SocialWindow::onNavClicked(const CEGUI::EventArgs& e)
{
    const CEGUI::WindowEventArgs& args = static_cast<const CEGUI::WindowEventArgs&>(e);
    const std::string index = args.window->getUserString("Page").c_str();
    const Page pages[] = {Page::Feed, Page::Profile, Page::Values, Page::Inventory};
    Page page = Page::Home;
    for(std::size_t i = 0; i < 4; ++i)
    {
        if(index == std::to_string(i + 1))
            page = pages[i];
    }
    // The feed button of the start page is the start page itself; the other buttons need a creature, the selected
    // one or else the first of the list
    if(mPage == Page::Home && page == Page::Feed)
        return true;
    if(mSelectedCreature.empty() && !mListedCreatures.empty())
        mSelectedCreature = mListedCreatures[0];
    if(mSelectedCreature.empty())
        return true;

    showPage(page);
    return true;
}

//! \brief Clears the selected creature and returns to the overview.
bool SocialWindow::onBackClicked(const CEGUI::EventArgs& /*e*/)
{
    mSelectedCreature.clear();
    showPage(Page::Home);
    return true;
}

bool SocialWindow::onPreviousClicked(const CEGUI::EventArgs& /*e*/)
{
    stepCreature(-1);
    return true;
}

bool SocialWindow::onNextClicked(const CEGUI::EventArgs& /*e*/)
{
    stepCreature(1);
    return true;
}

//! \brief Opens a linked creature on its inventory.
bool SocialWindow::onLinkClicked(const CEGUI::EventArgs& e)
{
    const CEGUI::WindowEventArgs& args = static_cast<const CEGUI::WindowEventArgs&>(e);
    if(args.window->isUserStringDefined("Creature"))
        selectCreature(std::string(args.window->getUserString("Creature").c_str()), Page::Inventory);
    return true;
}

bool SocialWindow::selectedCreatureHasSkillTree() const
{
    Creature* creature = mSelectedCreature.empty() ? nullptr : mGameMap.getCreature(mSelectedCreature);
    return creature != nullptr && !creature->getSkillTypeInfo().mGroup.empty();
}

//! \brief Shows the skill tree of the creature selected in the book as its Skills page (Skills button of the
//! navigation bar, INGAME-QS-12 K7); no window opens.
bool SocialWindow::onSkillTreeClicked(const CEGUI::EventArgs& /*e*/)
{
    if(mSelectedCreature.empty() || !selectedCreatureHasSkillTree())
        return true;

    showPage(Page::Skills);
    return true;
}

namespace
{
//! Colour of the title and the frame of the path the creature's template puts its points into, and of the others
const char* const SKILL_TREE_HIGHLIGHT_TEXT = "tl:FFFFC94A tr:FFFFC94A bl:FFFFC94A br:FFFFC94A";
const char* const SKILL_TREE_NORMAL_TEXT = "tl:FFE7E0D0 tr:FFE7E0D0 bl:FFE7E0D0 br:FFE7E0D0";
const char* const SKILL_TREE_HIGHLIGHT_FRAME = "FFFFC94A";
const char* const SKILL_TREE_NORMAL_FRAME = "00FFFFFF";

//! Image of one rank star (gold; an unlearned rank draws it in SKILL_RANK_STAR_EMPTY_COLOUR) and the share of the rank
//! label's height a star takes
const char* const SKILL_RANK_STAR_IMAGE = "SkillRankStar/Star";
const char* const SKILL_RANK_STAR_FULL_COLOUR = "FFFFFFFF";
const char* const SKILL_RANK_STAR_EMPTY_COLOUR = "FF4A4A4A";
const float SKILL_RANK_STAR_HEIGHT_SHARE = 0.8f;

//! \brief Returns the CEGUI markup of the rank stars of a skill: maxRank stars, the first rank of them gold and the
//! rest greyed, each a square of the given share of the label height (at least 8 pixels).
//! \param rank The learned ranks.
//! \param maxRank The ranks the skill can reach.
//! \param labelHeight The height in pixels of the label that shows the stars.
std::string skillRankStars(uint32_t rank, uint32_t maxRank, float labelHeight)
{
    const int size = std::max(8, static_cast<int>(labelHeight * SKILL_RANK_STAR_HEIGHT_SHARE));
    const std::string image = "[image-size='w:" + std::to_string(size) + " h:" + std::to_string(size) +
        "'][image='" + SKILL_RANK_STAR_IMAGE + "']";
    std::string stars;
    for(uint32_t i = 0; i < maxRank; ++i)
    {
        stars += std::string("[colour='") + (i < rank ? SKILL_RANK_STAR_FULL_COLOUR : SKILL_RANK_STAR_EMPTY_COLOUR) +
            "']" + image;
    }
    return stars;
}

//! \brief Shows one skill of the tree in its icon button and rank label: the icon from the imageset
//! CreatureSkillIcons, dark while the skill is not unlocked (like a research button that is not researched), the
//! tooltip lines, the frame colour of a highlighted path and the rank as stars (the rank bar stays hidden).
//! \param tree The window holding the skill's windows.
//! \param name The name of the skill's icon button; the bar and the rank text are named <name>Bar and <name>Rank.
void showSkillTreeNode(CEGUI::Window* tree, const std::string& name, const CreatureSkillTree::ViewNode& node,
    bool highlighted)
{
    CEGUI::Window* button = tree->getChild(name);
    CEGUI::ProgressBar* bar = static_cast<CEGUI::ProgressBar*>(tree->getChild(name + "Bar"));
    CEGUI::Window* rank = tree->getChild(name + "Rank");
    const std::string image = "CreatureSkillIcons/" + node.mId;
    const bool shown = !node.mId.empty() && CEGUI::ImageManager::getSingleton().isDefined(image);
    button->setVisible(shown);
    bar->setVisible(shown);
    rank->setVisible(shown);
    if(!shown)
        return;

    button->setProperty("ButtonImage", image);
    button->setProperty("ButtonImageColour", node.mUnlocked ? "FFFFFFFF" : "FF555555");
    button->setProperty("ResearchTileImage", node.mRank > 0 ? "OpenDungeonsSkin/ResearchTileLearned" :
        "OpenDungeonsSkin/ResearchTileLocked");
    button->setProperty("ResearchLevelColour", highlighted ? SKILL_TREE_HIGHLIGHT_FRAME : SKILL_TREE_NORMAL_FRAME);
    std::string tooltip;
    for(std::size_t i = 0; i < node.mTooltip.size(); ++i)
        tooltip += (i == 0 ? "" : "\n") + node.mTooltip[i];
    button->setTooltipText(Gui::toCeguiText(escapeMarkup(tooltip)));
    // The rank is shown as stars, one per rank the skill can reach: learned ranks gold, the others greyed. The thin
    // progress bar under the icon is no longer shown, and the text "x/y" stays in the tooltip of the label
    bar->setVisible(false);
    rank->setText(Gui::toCeguiText(skillRankStars(node.mRank, node.mMaxRank, rank->getPixelSize().d_height)));
    rank->setTooltipText(Gui::toCeguiText(escapeMarkup(node.mBarText)));
}
}

bool SocialWindow::refreshSkills()
{
    Creature* creature = mSelectedCreature.empty() ? nullptr : mGameMap.getCreature(mSelectedCreature);
    const CreatureSkillTree::TypeInfo type = (creature == nullptr) ? CreatureSkillTree::TypeInfo() :
        creature->getSkillTypeInfo();
    if(type.mGroup.empty())
        return false;

    const ConfigManager& config = ConfigManager::getSingleton();
    CreatureSkillTree::ViewRules rules;
    rules.mMaxRank = config.getSkillRanksPerSkill();
    rules.mTier2UnlockRanks = static_cast<uint32_t>(config.getSkillTier2UnlockRanks());
    rules.mTier3UnlockRanks = static_cast<uint32_t>(config.getSkillTier3UnlockRanks());
    rules.mTier4MinSpent = static_cast<uint32_t>(config.getSkillTier4MinSpent());
    const CreatureSkillTree::TreeView view = CreatureSkillTree::buildTreeView(config.getCreatureSkillTree(), type,
        creature->getSkillBuild(), rules);

    // The head of the book names the creature ("< Name >"), the page shows only its tree
    CEGUI::Window* tree = mWindow->getChild("SkillsPage");
    for(std::size_t column = 0; column < SKILL_TREE_COLUMNS; ++column)
    {
        const std::string prefix = "Column" + std::to_string(column);
        CEGUI::Window* title = tree->getChild(prefix + "Title");
        const bool hasColumn = column < view.mColumns.size();
        title->setVisible(hasColumn);
        title->setText(hasColumn ? Gui::toCeguiText(escapeMarkup(view.mColumns[column].mTitle)) : CEGUI::String());
        title->setProperty("TextColours", (hasColumn && view.mColumns[column].mHighlighted) ?
            SKILL_TREE_HIGHLIGHT_TEXT : SKILL_TREE_NORMAL_TEXT);
        for(uint32_t tier = 1; tier <= CreatureSkillTree::MAX_TIER; ++tier)
        {
            const CreatureSkillTree::ViewNode empty;
            const CreatureSkillTree::ViewNode& node = (hasColumn && tier <= view.mColumns[column].mTiers.size()) ?
                view.mColumns[column].mTiers[tier - 1] : empty;
            showSkillTreeNode(tree, prefix + "Tier" + std::to_string(tier), node,
                hasColumn && view.mColumns[column].mHighlighted);
        }
    }
    showSkillTreeNode(tree, "TierFour", view.mHasTierFour ? view.mTierFour : CreatureSkillTree::ViewNode(), false);
    return true;
}

bool SocialWindow::onListScrolled(const CEGUI::EventArgs& /*e*/)
{
    if(!mUpdatingRows)
        refreshListRows();
    return true;
}

bool SocialWindow::onFeedScrolled(const CEGUI::EventArgs& /*e*/)
{
    if(!mUpdatingRows)
        rebuildFeed();
    return true;
}

bool SocialWindow::onListWheel(const CEGUI::EventArgs& e)
{
    const CEGUI::MouseEventArgs& args = static_cast<const CEGUI::MouseEventArgs&>(e);
    CEGUI::Scrollbar* bar = static_cast<CEGUI::Scrollbar*>(mWindow->getChild("HomePage/ListScroll"));
    if(!bar->isVisible())
        return false;

    bar->setScrollPosition(bar->getScrollPosition() - args.wheelChange);
    return true;
}

bool SocialWindow::onFeedWheel(const CEGUI::EventArgs& e)
{
    const CEGUI::MouseEventArgs& args = static_cast<const CEGUI::MouseEventArgs&>(e);
    CEGUI::Window* page = mWindow->getChild(mPage == Page::Home ? "HomePage" : "FeedPage");
    CEGUI::Scrollbar* bar = static_cast<CEGUI::Scrollbar*>(page->getChild("FeedScroll"));
    if(!bar->isVisible())
        return false;

    bar->setScrollPosition(bar->getScrollPosition() - args.wheelChange);
    return true;
}

//! \brief Selects a creature, making it visible in the roster if necessary.
void SocialWindow::selectCreature(const std::string& creatureName, Page page)
{
    if((mFilter != CreatureFilter::All) &&
       (std::find(mListedCreatures.begin(), mListedCreatures.end(), creatureName) == mListedCreatures.end()))
    {
        mFilter = CreatureFilter::All;
        CEGUI::Combobox* filter = static_cast<CEGUI::Combobox*>(mWindow->getChild("HomePage/Filter"));
        filter->setItemSelectState(static_cast<std::size_t>(0), true);
        filter->setText(Gui::trCegui(FILTER_KEYS[0]));
    }
    mSelectedCreature = creatureName;
    rebuildCreatureList();
    if(!mSelectedCreature.empty())
        showPage(page);
}

void SocialWindow::stepCreature(int direction)
{
    if(mListedCreatures.empty())
        return;

    const std::size_t count = mListedCreatures.size();
    std::vector<std::string>::const_iterator it = std::find(mListedCreatures.cbegin(), mListedCreatures.cend(),
        mSelectedCreature);
    std::size_t index = 0;
    if(it != mListedCreatures.cend())
        index = (static_cast<std::size_t>(it - mListedCreatures.cbegin()) + count + (direction < 0 ? count - 1 : 1)) % count;
    mSelectedCreature = mListedCreatures[index];
    refreshListRows();
    showPage(mPage);
}

//! \brief Shows the overview or creature page while retaining the roster. The Skills page of a creature without a
//! skill tree (switched to with the arrows of the head) shows its inventory instead.
void SocialWindow::showPage(Page page)
{
    // Right after opening, the server roster is still on its way; the page of the creature is filled when it arrives
    const bool waitingForRoster = !mSelectedCreature.empty() && !useLocalCreatureRoster() &&
        !social::PostLog::getSingleton().isDungeonbookRosterReady();
    if(page != Page::Home && findEntry(mSelectedCreature) == nullptr && !waitingForRoster)
        page = Page::Home;
    const bool hasSkillTree = selectedCreatureHasSkillTree();
    if(page == Page::Skills && !hasSkillTree)
        page = Page::Inventory;
    mPage = page;
    const char* const pageNames[] = {"HomePage", "FeedPage", "ProfilePage", "ValuesPage", "InventoryPage", "SkillsPage"};
    const Page pages[] = {Page::Home, Page::Feed, Page::Profile, Page::Values, Page::Inventory, Page::Skills};
    // One creature's pages replace the start page: the creature list is not shown beside them (book-switch-variant-1)
    mWindow->getChild("HomePage")->setVisible(page == Page::Home);
    for(std::size_t i = 1; i < 6; ++i)
    {
        mWindow->getChild(pageNames[i])->setVisible(pages[i] == page);
        if(pages[i] == page)
            mWindow->getChild(pageNames[i])->moveToFront();
    }
    const char* const overviewFeed[] = {"FeedPanel", "FeedTitle", "FeedTitleRule", "FeedRows", "FeedScroll", "FeedEmpty"};
    for(const char* child : overviewFeed)
        mWindow->getChild(std::string("HomePage/") + child)->setVisible(page == Page::Home);
    mWindow->getChild("NavBar")->setVisible(page != Page::Home);
    mWindow->getChild("Header")->setVisible(page != Page::Home);
    mWindow->getChild("BackButton")->setVisible(page != Page::Home);
    // The skills button is shown greyed out for a creature without a skill tree, gold like the other buttons while its
    // page is shown
    CEGUI::Window* skills = mWindow->getChild(std::string("NavBar/") + NAV_SKILLS_BUTTON);
    skills->setEnabled(hasSkillTree);
    skills->getChild("Icon")->setProperty("ImageColours", hasSkillTree ? NAV_ICON_ENABLED : NAV_ICON_DISABLED);
    if(hasSkillTree)
        setNavState(skills, page == Page::Skills);
    else
        skills->getChild("Label")->setProperty("TextColours", TAB_COLOUR_DISABLED);
    // The start page is the feed of all creatures, so its feed button is the active one there
    const Page navPages[] = {Page::Feed, Page::Profile, Page::Values, Page::Inventory};
    for(std::size_t i = 0; i < 4; ++i)
    {
        const bool active = (navPages[i] == page) || (page == Page::Home && i == 0);
        setNavState(mWindow->getChild(std::string("NavBar/") + NAV_BUTTONS[i]), active);
        mWindow->getChild(std::string("NavBar/") + NAV_BUTTONS[i])->setEnabled(
            i == 0 || !mSelectedCreature.empty() || !mListedCreatures.empty());
    }
    if(page == Page::Home)
        refreshListRows();
    if(page == Page::Home || page == Page::Feed)
        rebuildFeed();
    refreshPage();
}

const social::DungeonbookEntry* SocialWindow::findEntry(const std::string& creatureName) const
{
    if(creatureName.empty())
        return nullptr;

    for(const social::DungeonbookEntry& entry : mEntries)
    {
        if(entry.name == creatureName)
            return &entry;
    }
    return nullptr;
}

bool SocialWindow::findAppearance(const std::string& creatureName, CreatureAppearance& appearance) const
{
    // The roster carries the appearance of every listed creature; a creature that left it may still be known here
    std::string token;
    const social::DungeonbookEntry* entry = findEntry(creatureName);
    if(entry != nullptr)
        token = entry->appearance;
    else
    {
        Creature* creature = mGameMap.getCreature(creatureName);
        if(creature != nullptr)
            token = CreatureAppearanceLogic::toToken(creature->getAppearance());
    }
    return !token.empty() && CreatureAppearanceLogic::fromToken(token, appearance);
}

const CEGUI::Image* SocialWindow::findPortrait(const std::string& creatureName, const std::string& className,
    bool worker, bool circular) const
{
    CreatureAppearance appearance;
    const CEGUI::Image* image = nullptr;
    if(findAppearance(creatureName, appearance))
        image = circular ? getCircularCreatureAppearanceImage(creatureName, appearance) :
            getCreatureAppearanceImage(creatureName, appearance);
    if(image != nullptr)
        return image;

    const CreatureDefinition* definition = mGameMap.getClassDescription(className);
    if(definition == nullptr)
        return nullptr;
    const social::CreatureProfile& profile = social::SocialProfileCache::getSingleton().getProfile(creatureName,
        className, worker);
    // The book never shows the square preview portrait of the creature bar; its fallback is the round tinted one
    return &getCircularCreatureProfilePortraitImage(creatureName, definition->getMeshName(), profile.mGender);
}

const CEGUI::Image* SocialWindow::findPostPicture(const social::Post& post) const
{
    // The painted scene of the post kind (DungeonbookIcons/Post...), never the small HUD icon of a room
    const std::string name = postPictureName(post);
    CEGUI::ImageManager& images = CEGUI::ImageManager::getSingleton();
    if(!name.empty() && images.isDefined("DungeonbookIcons/" + name))
        return &images.get("DungeonbookIcons/" + name);
    // Every post has a picture: a post of an unknown kind shows the portrait of the creature
    return findPortrait(post.mCreature, post.mClassName, post.mIsWorker, false);
}

void SocialWindow::describeMood(const social::DungeonbookEntry& entry, std::string& text, std::string& icon) const
{
    // The own creatures carry their mood level on this side; for the others only the unhappy mark of the roster is known
    Creature* creature = mGameMap.getCreature(entry.name);
    const CreatureMoodLevel level = creature == nullptr ? CreatureMoodLevel::Unknown : creature->getMoodValue();
    const uint32_t bits = creature == nullptr ? 0 : creature->getOverlayMoodValue();
    icon = "DungeonbookIcons/MoodUnhappy";
    if((bits & CreatureMoodValues::Hungry) != 0)
        text = Translation::tr("ui.mood.hungry");
    else if((bits & CreatureMoodValues::Tired) != 0)
        text = Translation::tr("ui.mood.tired");
    else if(level == CreatureMoodLevel::Happy)
    {
        text = Translation::tr("ui.mood.happy");
        icon = "DungeonbookIcons/MoodHappy";
    }
    else if(level == CreatureMoodLevel::Neutral)
    {
        text = Translation::tr("ui.mood.neutral");
        icon = "DungeonbookIcons/MoodNeutral";
    }
    else if(level == CreatureMoodLevel::Upset)
        text = Translation::tr("ui.mood.upset");
    else if(level == CreatureMoodLevel::Angry)
        text = Translation::tr("ui.mood.angry");
    else if(level == CreatureMoodLevel::Furious)
        text = Translation::tr("ui.mood.furious");
    else if(entry.unhappy)
        text = Translation::tr("ui.mood.unhappy");
    else
    {
        text = Translation::tr("ui.mood.content");
        icon = "DungeonbookIcons/MoodHappy";
    }
}

//! \brief Lists the server roster of own and allied creatures (or the locally known ones) with the active filter.
void SocialWindow::rebuildCreatureList()
{
    mShownRosterVersion = social::PostLog::getSingleton().getRosterVersion();
    const bool localRoster = useLocalCreatureRoster();
    mEntries.clear();
    if(localRoster)
    {
        Player* localPlayer = mGameMap.getLocalPlayer();
        if(localPlayer != nullptr && localPlayer->getSeat() != nullptr)
        {
            for(Seat* seat : mGameMap.getSeats())
            {
                if(seat == nullptr || seat->getPlayer() == nullptr || !localPlayer->getSeat()->isAlliedSeat(seat))
                    continue;
                for(Creature* creature : mGameMap.getCreaturesBySeat(seat))
                {
                    social::DungeonbookEntry entry{};
                    entry.name = creature->getName();
                    entry.className = creature->getDefinition()->getClassName();
                    entry.keeper = seat->getPlayer()->getNick();
                    entry.appearance = CreatureAppearanceLogic::toToken(creature->getAppearance());
                    entry.level = creature->getLevel();
                    entry.worker = creature->getDefinition()->isWorker();
                    entry.champion = creature->getDefinition()->isChampion();
                    entry.unhappy = (creature->getOverlayMoodValue() &
                        (CreatureMoodValues::Hungry | CreatureMoodValues::Tired)) != 0 ||
                        static_cast<int32_t>(creature->getMoodValue()) >= static_cast<int32_t>(CreatureMoodLevel::Upset);
                    mEntries.push_back(entry);
                }
            }
        }
    }
    else
        mEntries = social::PostLog::getSingleton().getDungeonbookRoster();

    social::SocialProfileCache& cache = social::SocialProfileCache::getSingleton();
    std::vector<std::pair<std::string, std::string> > sorted;
    for(const social::DungeonbookEntry& creature : mEntries)
    {
        if((mFilter == CreatureFilter::Workers) && !creature.worker)
            continue;
        if((mFilter == CreatureFilter::Fighters) && creature.worker)
            continue;
        if((mFilter == CreatureFilter::Unhappy) && !creature.unhappy)
            continue;
        const social::CreatureProfile& profile = cache.getProfile(creature.name, creature.className, creature.worker);
        sorted.push_back(std::make_pair(creature.className + "|" + profile.getFullName() + "|" + creature.name,
            creature.name));
    }
    std::sort(sorted.begin(), sorted.end(), isEntryBefore);
    mListedCreatures.clear();
    for(const std::pair<std::string, std::string>& entry : sorted)
        mListedCreatures.push_back(entry.second);

    // A creature that left the roster (it died or changed sides) cannot be shown any more
    if(findEntry(mSelectedCreature) == nullptr && (localRoster || social::PostLog::getSingleton().isDungeonbookRosterReady()))
        mSelectedCreature.clear();

    CEGUI::Window* home = mWindow->getChild("HomePage");
    std::map<std::string, std::string> labelValues;
    labelValues["count"] = std::to_string(mListedCreatures.size());
    labelValues["total"] = std::to_string(mEntries.size());
    const bool filtered = mListedCreatures.size() != mEntries.size();
    const char* labelKey = localRoster ? (filtered ? "ui.dungeonbook.list.localof" : "ui.dungeonbook.list.local") :
        (filtered ? "ui.dungeonbook.list.serverof" : "ui.dungeonbook.list.server");
    setFullText(home->getChild("CreaturesLabel"), Translation::tr(labelKey, labelValues));
    home->getChild("ListRows")->setTooltipText(Gui::trCegui(localRoster ? "ui.dungeonbook.list.tooltip.local" :
        "ui.dungeonbook.list.tooltip.server"));

    refreshListRows();
    if(mPage != Page::Home && mSelectedCreature.empty())
        showPage(Page::Home);
    else if(mPage != Page::Home)
        refreshPage();
    // The levels in the feed come from the roster
    rebuildFeed();
}

//! \brief Fills the visible rows of the creature list of the home page (portrait, name, level, mood, keeper).
void SocialWindow::refreshListRows()
{
    CEGUI::Window* home = mWindow->getChild("HomePage");
    mUpdatingRows = true;
    const std::size_t first = setupRowScroll(static_cast<CEGUI::Scrollbar*>(home->getChild("ListScroll")),
        mListedCreatures.size(), LIST_ROWS);
    mUpdatingRows = false;
    social::SocialProfileCache& cache = social::SocialProfileCache::getSingleton();
    for(std::size_t i = 0; i < LIST_ROWS; ++i)
    {
        CEGUI::Window* row = home->getChild("ListRows/Row" + std::to_string(i));
        const std::size_t index = first + i;
        const social::DungeonbookEntry* entry = index < mListedCreatures.size() ? findEntry(mListedCreatures[index]) : nullptr;
        row->setVisible(entry != nullptr);
        if(entry == nullptr)
            continue;

        const social::CreatureProfile& profile = cache.getProfile(entry->name, entry->className, entry->worker);
        row->getChild("Highlight")->setVisible(entry->name == mSelectedCreature);
        setImage(row->getChild("Portrait"), findPortrait(entry->name, entry->className, entry->worker, false));
        setFullText(row->getChild("Name"), profile.getFullName());
        // The champion shows a crown instead of its level
        row->getChild("Level")->setText(Gui::toCeguiText(levelText(entry->champion, entry->level)));
        std::string mood;
        std::string icon;
        describeMood(*entry, mood, icon);
        row->getChild("MoodIcon")->setProperty("Image", icon);
        setFullText(row->getChild("Mood"), mood);
        // The keeper the creature serves (INGAME-QS-7 U-2): a nick longer than its place is shortened, the tooltip of
        // the row names it whole. The name of a computer player or of a seat without player is a text reference.
        const std::string keeper = Translation::resolve(entry->keeper);
        setFittedText(row->getChild("Keeper"), keeper, false, "");
        std::map<std::string, std::string> rowValues;
        rowValues["name"] = profile.getFullName();
        rowValues["class"] = CreatureDefinition::getDisplayNameOf(entry->className);
        rowValues["keeper"] = keeper;
        row->getChild("Button")->setTooltipText(Gui::toCeguiText(Translation::tr("ui.dungeonbook.row.tooltip", rowValues)));
    }
}

//! \brief Fills the rows of the feed of the shown page from the scroll position on.
void SocialWindow::rebuildFeed()
{
    social::PostLog& log = social::PostLog::getSingleton();
    mShownPostVersion = log.getVersion();
    mSinceFeedRebuild = 0.0f;
    if(mPage != Page::Home && mPage != Page::Feed)
        return;

    const bool all = (mPage == Page::Home);
    CEGUI::Window* page = mWindow->getChild(all ? "HomePage" : "FeedPage");
    std::vector<const social::Post*> posts;
    const std::deque<social::Post>& allPosts = log.getPosts();
    for(std::deque<social::Post>::const_reverse_iterator it = allPosts.rbegin();
        (it != allPosts.rend()) && (posts.size() < MAX_FEED_ROWS); ++it)
    {
        if(!all && (it->mCreature != mSelectedCreature))
            continue;
        if(renderPostTextForLog(*it).empty())
            continue;
        posts.push_back(&*it);
    }

    mUpdatingRows = true;
    const std::size_t first = setupRowScroll(static_cast<CEGUI::Scrollbar*>(page->getChild("FeedScroll")),
        posts.size(), FEED_ROWS);
    mUpdatingRows = false;
    social::SocialProfileCache& cache = social::SocialProfileCache::getSingleton();
    const int64_t turnNow = mGameMap.getTurnNumber();
    for(std::size_t i = 0; i < FEED_ROWS; ++i)
    {
        CEGUI::Window* row = page->getChild("FeedRows/Row" + std::to_string(i));
        const std::size_t index = first + i;
        row->setVisible(index < posts.size());
        if(index >= posts.size())
            continue;

        const social::Post& post = *posts[index];
        // Only the posts of the start page open their creature; the feed of one creature holds no button
        if(all)
        {
            row->getChild("ProfileLink")->setUserString("Creature", post.mCreature);
            row->getChild("ProfileLink")->setEnabled(findEntry(post.mCreature) != nullptr);
        }
        const social::CreatureProfile& profile = cache.getProfile(post.mCreature, post.mClassName, post.mIsWorker);
        const std::string text = renderPostText(post, profile);
        setImage(row->getChild("Portrait"), findPortrait(post.mCreature, post.mClassName, post.mIsWorker, false));
        // The portrait of the post says whose it is (no picture of the book without a hover text)
        row->getChild("Portrait")->setTooltipText(Gui::toCeguiText(escapeMarkup(profile.getFullName())));
        // Name, then the level of a listed creature (the crown for the champion) and the age of the post
        const social::DungeonbookEntry* entry = findEntry(post.mCreature);
        std::string level;
        if(entry != nullptr)
            level = levelText(entry->champion, entry->level) + " - ";
        const std::string age = formatAge(turnNow - post.mTurn);
        // The whole name, then level and age; the head word wraps, so nothing is shortened
        CEGUI::Window* head = row->getChild("Head");
        head->setText(Gui::toCeguiText(std::string(FEED_NAME_COLOUR) + escapeMarkup(profile.getFullName()) +
            FEED_TIME_COLOUR + "   " + level + age));
        // The whole post text, word wrapped; the text window holds the longest post of config/social-texts.cfg
        CEGUI::Window* textWindow = row->getChild("Text");
        textWindow->setText(Gui::toCeguiText(std::string(FEED_TEXT_COLOUR) + escapeMarkup(text)));
        textWindow->setTooltipText(Gui::toCeguiText(text));
        // The painted scene of the post kind below its text, filling the frame like the concept
        CEGUI::Window* picture = row->getChild("Picture");
        setImage(picture->getChild("Clip/Image"), findPostPicture(post));
        picture->setTooltipText(Gui::toCeguiText(text));
    }
    CEGUI::Window* empty = page->getChild("FeedEmpty");
    empty->setVisible(posts.empty());
    empty->setText(Gui::trCegui(all ? "ui.dungeonbook.feed.quiet" : "ui.dungeonbook.feed.empty"));
}

void SocialWindow::refreshPage()
{
    social::PostLog& log = social::PostLog::getSingleton();
    mShownProfilePostVersion = log.getVersion();
    mSinceProfileRefresh = 0.0f;
    const social::DungeonbookEntry* entry = findEntry(mSelectedCreature);
    if(mPage == Page::Home || entry == nullptr)
        return;

    // The feed of the creature is filled by rebuildFeed(), like the feed of the start page
    refreshHeader(*entry);
    if(mPage == Page::Profile)
        refreshProfile(*entry);
    else if(mPage == Page::Values)
        refreshValues(*entry);
    else if(mPage == Page::Inventory)
        refreshInventory(*entry);
    else if(mPage == Page::Skills)
        refreshSkills();
}

//! \brief Fills the head "< Name >" (book-switch-variant-1): the whole name between the two arrows, which stand right
//! beside the name (HEADER_ARROW_GAP), never outside the room the layout gives them.
void SocialWindow::refreshHeader(const social::DungeonbookEntry& entry)
{
    social::SocialProfileCache& cache = social::SocialProfileCache::getSingleton();
    const social::CreatureProfile& profile = cache.getProfile(entry.name, entry.className, entry.worker);
    CEGUI::Window* header = mWindow->getChild("Header");
    // "< Name >": the place between the arrows holds the widest name of config/social-names.cfg on one line
    setFullText(header->getChild("NameText"), profile.getFullName());
    CEGUI::Window* nameText = header->getChild("NameText");
    const float headerWidth = header->getPixelSize().d_width;
    const CEGUI::Font* font = nameText->getFont();
    if(headerWidth > 0.0f && font != nullptr)
    {
        // The name box shrinks to the name (at most to the room of the layout, HEADER_NAME_HALF_WIDTH on each side of
        // the middle) and the arrows stand right beside it
        const float nameHalf = std::min(HEADER_NAME_HALF_WIDTH,
            font->getTextExtent(Gui::toCeguiText(profile.getFullName())) / headerWidth / 2.0f + HEADER_NAME_PADDING);
        Gui& gui = ODFrameListener::getSingleton().getModeManager()->getGui();
        CEGUI::URect nameArea = nameText->getArea();
        nameArea.d_min.d_x = CEGUI::UDim(HEADER_CENTRE - nameHalf, 0.0f);
        nameArea.d_max.d_x = CEGUI::UDim(HEADER_CENTRE + nameHalf, 0.0f);
        gui.setScaledArea(nameText, nameArea);
        const char* const arrows[] = {"PrevButton", "NextButton"};
        for(std::size_t i = 0; i < 2; ++i)
        {
            CEGUI::Window* arrow = header->getChild(arrows[i]);
            CEGUI::URect area = arrow->getArea();
            const float width = area.d_max.d_x.d_scale - area.d_min.d_x.d_scale;
            const float inner = (i == 0) ? HEADER_CENTRE - nameHalf - HEADER_ARROW_GAP :
                HEADER_CENTRE + nameHalf + HEADER_ARROW_GAP;
            area.d_min.d_x = CEGUI::UDim((i == 0) ? inner - width : inner, 0.0f);
            area.d_max.d_x = CEGUI::UDim((i == 0) ? inner : inner + width, 0.0f);
            gui.setScaledArea(arrow, area);
        }
    }
    // The arrows switch through the list as it is filtered; with a single creature there is nothing to switch to
    const bool canSwitch = mListedCreatures.size() > 1;
    header->getChild("PrevButton")->setEnabled(canSwitch);
    header->getChild("NextButton")->setEnabled(canSwitch);
}

//! \brief Fills the profile page as book-variant-2: the portrait, name and handle on one line, the rows Age, Gender,
//! Relationship, Origin, Job and Path, the skills, the quote in quotation marks and the pictures of the newest posts.
//! Every text is shortened to its box with "..." and shown whole in its tooltip (plan INGAME-QS-11 K1). The age
//! matches the age mark of the picture.
void SocialWindow::refreshProfile(const social::DungeonbookEntry& entry)
{
    CEGUI::Window* page = mWindow->getChild("ProfilePage");
    social::SocialProfileCache& cache = social::SocialProfileCache::getSingleton();
    const social::CreatureProfile& profile = cache.getProfile(entry.name, entry.className, entry.worker);
    setImage(page->getChild("Portrait/Clip/Image"), findPortrait(entry.name, entry.className, entry.worker, false));

    // Name in the large font and the handle in the small one on the same line; a name that does not fit together with
    // its handle is shortened, the handle always stays whole
    CEGUI::Window* nameText = page->getChild("NameText");
    const std::string handle = Creature::getProfileHandle(profile);
    const std::string fullName = profile.getFullName();
    CEGUI::FontManager& fonts = CEGUI::FontManager::getSingleton();
    const CEGUI::Font& nameFont = fonts.get(PROFILE_NAME_FONT);
    const CEGUI::Font& handleFont = fonts.get(PROFILE_HANDLE_FONT);
    const float room = nameText->getPixelSize().d_width -
        handleFont.getTextExtent(Gui::toCeguiText(std::string(PROFILE_HANDLE_GAP) + handle));
    std::string shownName = fullName;
    while(!shownName.empty() &&
        nameFont.getTextExtent(Gui::toCeguiText(shownName == fullName ? shownName : shownName + "...")) > room)
        shownName = shownName.substr(0, utf8Prefix(shownName, shownName.size() - 1));
    if(shownName != fullName)
        shownName += "...";
    nameText->setText(Gui::toCeguiText(std::string("[font='") + PROFILE_NAME_FONT + "']" + escapeMarkup(shownName) +
        "[font='" + PROFILE_HANDLE_FONT + "']" + PROFILE_HANDLE_GAP + escapeMarkup(handle)));
    nameText->setTooltipText(Gui::toCeguiText(shownName == fullName ? std::string() : escapeMarkup(fullName + " " + handle)));

    // The relationship comes from the real relationships while the creature is known here, else from its profile; path
    // and skills come from the roster, or from the creature itself while the roster has none
    Creature* creature = mGameMap.getCreature(entry.name);
    const std::string relationship = creature != nullptr ? creature->getProfileRelationshipText() : profile.mRelationship;
    std::string path = entry.path;
    std::string skills = entry.skills;
    if(path.empty() && creature != nullptr)
        path = creature->getSkillPathText();
    if(skills.empty() && creature != nullptr)
        skills = creature->getSkillListText();
    // Both are built of text references (the names of the template and of the skills, "none")
    path = resolveValueParts(path, ", ");
    skills = resolveValueParts(skills, ", ");
    // The age lies in the third of the class range that matches the age mark of the picture (plan P10); an age joke
    // instead of the number stays as it is
    std::string ageText = profile.mAgeText;
    CreatureAppearance appearance;
    if(ageText == std::to_string(profile.mAge) && findAppearance(entry.name, appearance))
    {
        const int32_t band = getCreatureAppearanceAgeBand(entry.name, appearance);
        if(band != DungeonbookQuirkLogic::AGE_BAND_NONE)
            ageText = std::to_string(social::SocialGenerator::makeAgeInBand(cache.getData(), entry.name,
                entry.className, band));
    }
    const char* const rowWindows[] = {"AgeValue", "GenderValue", "RelationshipValue", "OriginValue", "JobValue",
        "PathValue"};
    const std::string values[] = {ageText, profile.mGender, relationship, profile.mHometown, profile.mJob, path};
    for(std::size_t i = 0; i < 6; ++i)
        setFittedText(page->getChild(rowWindows[i]), values[i].empty() ? std::string("-") : values[i], false, "");
    setFittedText(page->getChild("SkillsValue"), skills.empty() ? std::string("-") : skills, true, "");
    setFittedText(page->getChild("QuoteText"), "\"" + profile.mBio + "\"", true, "");
    refreshProfileSocialLines(page, profile, creature);
    // The portrait explains who it shows (no picture of the book without a hover text)
    page->getChild("Portrait")->setTooltipText(Gui::toCeguiText(escapeMarkup(profile.getFullName() + ", " +
        CreatureDefinition::getDisplayNameOf(entry.className))));

    // The posts of the creature: their number and the pictures of the newest ones, the text in the tooltip
    social::PostLog& log = social::PostLog::getSingleton();
    const int64_t turnNow = mGameMap.getTurnNumber();
    std::size_t count = 0;
    std::size_t rows = 0;
    const std::deque<social::Post>& allPosts = log.getPosts();
    for(std::deque<social::Post>::const_reverse_iterator it = allPosts.rbegin(); it != allPosts.rend(); ++it)
    {
        if(it->mCreature != mSelectedCreature)
            continue;

        const std::string text = renderPostText(*it, cache.getProfile(it->mCreature, it->mClassName, it->mIsWorker));
        if(text.empty())
            continue;

        ++count;
        if(rows < MAX_OWN_POSTS)
        {
            CEGUI::Window* thumb = page->getChild("PostThumb" + std::to_string(rows));
            thumb->setVisible(true);
            setImage(thumb->getChild("Clip/Image"), findPostPicture(*it));
            std::map<std::string, std::string> thumbValues;
            thumbValues["text"] = text;
            thumbValues["age"] = formatAge(turnNow - it->mTurn);
            thumb->setTooltipText(Gui::toCeguiText(Translation::tr("ui.dungeonbook.withage", thumbValues)));
            ++rows;
        }
    }
    for(std::size_t i = rows; i < MAX_OWN_POSTS; ++i)
        page->getChild("PostThumb" + std::to_string(i))->setVisible(false);
    page->getChild("PostsTitle")->setText(Gui::toCeguiText(trWith("ui.dungeonbook.posts", "count", std::to_string(count))));
    CEGUI::Window* empty = page->getChild("PostsEmpty");
    empty->setVisible(rows == 0);
    empty->setText(Gui::toCeguiText(std::string(FEED_TEXT_COLOUR) + Translation::tr("ui.dungeonbook.feed.empty")));
}

void SocialWindow::refreshProfileSocialLines(CEGUI::Window* page, const social::CreatureProfile& profile,
    Creature* creature)
{
    // A creature known here gives everything (Creature::getProfileSocialInfo); out of sight only its profile is known
    Creature::ProfileSocialInfo info;
    if(creature != nullptr)
        info = creature->getProfileSocialInfo();
    else
    {
        for(std::size_t i = 0; i < 2; ++i)
        {
            if(!profile.mLikes[i].empty())
                info.mLikes.push_back(profile.mLikes[i]);
            if(!profile.mDislikes[i].empty())
                info.mDislikes.push_back(profile.mDislikes[i]);
        }
    }

    const std::string likes = info.mLikes.empty() ? Translation::tr("ui.dungeonbook.likes.none") :
        joinSocialList(info.mLikes);
    const std::string dislikes = info.mDislikes.empty() ? Translation::tr("ui.dungeonbook.likes.none") :
        joinSocialList(info.mDislikes);
    setFittedText(page->getChild("LikesText"), trWith("ui.dungeonbook.likes", "list", likes), false,
        trWith("ui.dungeonbook.likes.tooltip", "list", likes));
    setFittedText(page->getChild("DislikesText"), trWith("ui.dungeonbook.dislikes", "list", dislikes), false,
        trWith("ui.dungeonbook.dislikes.tooltip", "list", dislikes));

    // Friends, foe and status are only known for the creatures of the local player and its allies
    CEGUI::Window* friends = page->getChild("FriendsText");
    CEGUI::Window* foe = page->getChild("FoeText");
    CEGUI::Window* status = page->getChild("StatusText");
    friends->setVisible(info.mAllied);
    foe->setVisible(info.mAllied);
    status->setVisible(info.mAllied);
    if(info.mAllied)
    {
        const std::string friendNames = info.mFriends.empty() ? Translation::tr("ui.dungeonbook.friends.none") :
            joinSocialList(info.mFriends);
        setFittedText(friends, trWith("ui.dungeonbook.friends", "list", friendNames), false,
            trWith("ui.dungeonbook.friends.tooltip", "list", friendNames));
        const std::string foeName = info.mFoe.empty() ? Translation::tr("ui.dungeonbook.foe.none") : info.mFoe;
        setFittedText(foe, trWith("ui.dungeonbook.foe", "name", foeName), false,
            trWith("ui.dungeonbook.foe.tooltip", "name", foeName));
        setFittedText(status, info.mStatus, true, trWith("ui.dungeonbook.status.tooltip", "status", info.mStatus));
    }

    // The running buffs and debuffs of an own creature, one line each with the text that explains it; more than the
    // lines of the page are counted on the last line, whose hover text explains all of them
    for(std::size_t i = 0; i < PROFILE_EFFECT_LINES; ++i)
    {
        CEGUI::Window* line = page->getChild("EffectLine" + std::to_string(i));
        const bool shown = i < info.mEffects.size();
        line->setVisible(shown);
        if(!shown)
            continue;

        const bool lastOfMany = (i + 1 == PROFILE_EFFECT_LINES) && (info.mEffects.size() > PROFILE_EFFECT_LINES);
        if(!lastOfMany)
        {
            setFittedText(line, info.mEffects[i], false, i < info.mEffectTooltips.size() ? info.mEffectTooltips[i] : "");
            continue;
        }
        std::string tooltip;
        for(std::size_t k = i; k < info.mEffectTooltips.size(); ++k)
            tooltip += (tooltip.empty() ? "" : "\n") + info.mEffectTooltips[k];
        setFittedText(line, trWith("ui.dungeonbook.effects.more", "count", std::to_string(info.mEffects.size() - i)),
            false, tooltip);
    }

    CEGUI::Window* remarks = page->getChild("RemarksText");
    remarks->setVisible(!info.mRemarks.empty());
    if(!info.mRemarks.empty())
        setFittedText(remarks, info.mRemarks, true, Translation::tr("ui.dungeonbook.remarks.tooltip"));
}

//! \brief Fills the values sheet: the statistics column, the portrait in its 8:9 passport frame, the attributes, the
//! combat and defense blocks and the equipment, path and skills tiles. Without server values (replays, older peers)
//! they show "-".
void SocialWindow::refreshValues(const social::DungeonbookEntry& entry)
{
    CEGUI::Window* page = mWindow->getChild("ValuesPage");
    const bool known = !useLocalCreatureRoster();
    setImage(page->getChild("Portrait/Frame/Clip/Image"),
        findPortrait(entry.name, entry.className, entry.worker, false));
    social::SocialProfileCache& cache = social::SocialProfileCache::getSingleton();
    std::map<std::string, std::string> portraitValues;
    portraitValues["name"] = cache.getProfile(entry.name, entry.className, entry.worker).getFullName();
    portraitValues["level"] = std::to_string(entry.level);
    page->getChild("Portrait")->setTooltipText(Gui::toCeguiText(escapeMarkup(
        Translation::tr("ui.dungeonbook.values.level", portraitValues))));

    // The column of the former statistics page: window, id of the label in the statistics text (Creature::statsLabel,
    // the same in every language), how the value is shown
    struct StatisticsLine { const char* window; const char* label; bool slots; };
    const StatisticsLine lines[] = {
        {"Experience", "experience", false}, {"HitPoints", "hp", false}, {"Gold", "gold", false},
        {"SightRadius", "sight_radius", false}, {"Potions", "potions", true}, {"Inventory", "inventory", true},
        {"DamagePerSecond", "damage_per_second", false}, {"SkillPoints", "skill_points", false}};
    for(const StatisticsLine& line : lines)
    {
        // The item names of the slots are text references
        const std::string value = known ?
            resolveValueParts(findStatisticsValue(entry.stats, Creature::statsLabel(line.label)), " / ") : std::string();
        CEGUI::Window* valueWindow = page->getChild(std::string(line.window) + "Value");
        // The item names of the potion and inventory slots and the meaning of the skill points stay readable
        std::string tooltip = value;
        if(std::string(line.window) == "SkillPoints" && !value.empty())
            tooltip = trWith("ui.dungeonbook.values.skillpoints.tooltip", "value", value);
        // The whole value, word wrapped after a " / " (the column holds the widest value on two lines)
        setFullText(valueWindow, line.slots ? countFilledSlots(value) : formatStatisticsNumbers(value));
        valueWindow->setTooltipText(Gui::toCeguiText(tooltip));
        page->getChild(std::string(line.window) + "Label")->setTooltipText(Gui::toCeguiText(tooltip));
    }

    // The four attributes side by side in one row (book-variant-2, owner decision 816): the label on top, the rounded
    // value on the line below, a long value continues on further lines of its cell
    const char* names[] = {"Strength", "Dexterity", "Life", "Mana"};
    const char* const nameKeys[] = {"ui.dungeonbook.values.strength", "ui.dungeonbook.values.dexterity",
        "ui.dungeonbook.values.life", "ui.dungeonbook.values.mana"};
    const double values[] = {entry.strength, entry.dexterity, entry.life, entry.mana};
    for(std::size_t i = 0; i < 4; ++i)
    {
        std::ostringstream text;
        text << Translation::tr(nameKeys[i]) << "\n"
            << (known ? breakAttributeValue(formatProfileValue(values[i])) : std::string("-"));
        page->getChild(names[i])->setText(Gui::toCeguiText(text.str()));
    }
    // The labels are fixed in the layout; the value column holds one line per label, right aligned.
    std::ostringstream combat;
    std::ostringstream defense;
    if(known)
    {
        combat << formatProfileValue(entry.critical) << "%\n" << formatProfileValue(entry.attackRating) << "\n"
            << formatProfileValue(entry.defenseRating);
        defense << formatProfileValue(entry.physicalDefense) << "\n" << formatProfileValue(entry.magicalDefense) << "\n"
            << formatProfileValue(entry.elementDefense);
    }
    else
    {
        combat << "-\n-\n-";
        defense << "-\n-\n-";
    }
    page->getChild("CombatValues")->setText(Gui::toCeguiText(combat.str()));
    page->getChild("DefenseValues")->setText(Gui::toCeguiText(defense.str()));

    // The tiles are display tiles with symbol and title as in book-variant-2, no buttons; path and skills are rows of
    // the profile page and the hands are on the inventory page. The tooltip shows the whole text.
    const char* const tiles[] = {"Equipment", "Path", "Skills"};
    const char* const tileKeys[] = {"ui.dungeonbook.values.equipment", "ui.dungeonbook.values.path",
        "ui.dungeonbook.values.skills"};
    // "none" and the names of the template and of the skills are text references
    const std::string tileValues[] = {resolveValueParts(entry.equipment, " / "), resolveValueParts(entry.path, ", "),
        resolveValueParts(entry.skills, ", ")};
    // The weapon advantages that act now (plan DROP-ITEMS-ROSTER 11.3b), a line of the equipment tile; the creature
    // copy of this client knows its worn items and skill ranks
    const Creature* creature = known ? mGameMap.getCreature(entry.name) : nullptr;
    const std::string advantages = creature == nullptr ? std::string() : creature->describeWeaponAdvantages();
    for(std::size_t i = 0; i < 3; ++i)
    {
        const std::string value = (known && !tileValues[i].empty()) ? tileValues[i] : std::string("-");
        std::map<std::string, std::string> tileText;
        tileText["tile"] = Translation::tr(tileKeys[i]);
        tileText["value"] = value;
        std::string tooltipText = Translation::tr("ui.dungeonbook.values.tiletooltip", tileText);
        if(i == 0 && !advantages.empty())
            tooltipText += "\n" + trWith("ui.dungeonbook.values.weaponadvantages", "value", advantages);
        const CEGUI::String tooltip = Gui::toCeguiText(tooltipText);
        page->getChild(std::string(tiles[i]) + "Tile")->setTooltipText(tooltip);
        page->getChild(std::string(tiles[i]) + "Icon")->setTooltipText(tooltip);
        page->getChild(std::string(tiles[i]) + "Title")->setTooltipText(tooltip);
    }
}

//! \brief Fills the 13 slots of the inventory page with the items the creature shows to the local player.
void SocialWindow::refreshInventory(const social::DungeonbookEntry& entry)
{
    CEGUI::Window* page = mWindow->getChild("InventoryPage");
    setImage(page->getChild("Portrait/Clip/Image"), findPortrait(entry.name, entry.className, entry.worker, false));
    page->getChild("Portrait")->setTooltipText(Gui::toCeguiText(escapeMarkup(
        social::SocialProfileCache::getSingleton().getProfile(entry.name, entry.className, entry.worker).getFullName())));
    std::vector<CEGUI::Window*> slots;
    for(std::size_t slot = 0; slot < ITEM_SLOTS; ++slot)
        slots.push_back(page->getChild("SlotBox" + std::to_string(slot) + "/Slot" + std::to_string(slot)));
    Creature* creature = mGameMap.getCreature(entry.name);
    Creature::fillItemSlotWindows(creature, slots, true);
    // The framed box with its name is the slot the player sees, but the item picture with the tooltip covers only its
    // middle and the name passes the mouse to the box (decision 863, finding 3). The box repeats the tooltip of its
    // picture (item values, or the lock text), so hovering anywhere on a filled slot shows the item as on the card.
    // An empty slot names itself (no picture of the book without a hover text)
    for(CEGUI::Window* slot : slots)
    {
        if(slot->getTooltipText().empty())
            Gui::setPlainTooltip(slot, trWith("ui.dungeonbook.inventory.empty", "slot",
                std::string(slot->getParent()->getChild("Label")->getText().c_str())));
        Gui::copyTooltip(slot, slot->getParent());
    }

    std::string hint;
    if(creature == nullptr)
        hint = Translation::tr("ui.dungeonbook.inventory.hint.unseen");
    else if(mGameMap.getLocalPlayer() == nullptr || creature->getSeat() != mGameMap.getLocalPlayer()->getSeat())
        hint = Translation::tr("ui.dungeonbook.inventory.hint.foreign");
    page->getChild("HintText")->setText(Gui::toCeguiText(hint));
}
