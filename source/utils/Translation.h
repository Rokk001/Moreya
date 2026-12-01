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

#ifndef TRANSLATION_H
#define TRANSLATION_H

#include <functional>
#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <vector>

//! \brief The texts the game shows to the player, in the language chosen in the settings.
//!
//! Every language is a content package (see ContentPackages) whose Package.cfg names the language in a line
//! "Language=<code>" (for example "de") and its own name in a line "LanguageName=<name>" (for example "Deutsch"). The
//! texts lie in the files of the folder "texts/" of the package, one file per area of the game; every line holds one
//! entry "<key>=<text>" in UTF-8. A text missing in the chosen language is taken from English; a key missing in English
//! too is shown as the key itself. Adding a language needs only a new package.
//!
//! Texts may hold placeholders "{name}", replaced by formatText(); every language places them in its own word order.
//! The functions without a state (parse..., chooseLanguage, formatText) have no dependencies on the GUI, so that the
//! small probes of the checks can test them.
namespace Translation
{
    //! The language used for texts missing in the chosen language and when no language can be chosen
    extern const std::string FALLBACK_LANGUAGE;
    //! Key of the definition line that names the language code of a package
    extern const std::string LANGUAGE_KEY;
    //! Key of the definition line that names the language in its own language
    extern const std::string LANGUAGE_NAME_KEY;
    //! Folder of a language package that holds its text files
    extern const std::string TEXTS_FOLDER;
    //! Font file (in gui/fonts of a content package) for the characters that the game's own font file lacks: the
    //! interface fonts use it while a language with such characters is chosen (needsWideFont), and the overlay fonts
    //! take those characters from it (isWideFontCodePoint)
    extern const std::string WIDE_FONT_FILE;
    //! First code point that the game's own font file lacks (the CJK radicals)
    extern const unsigned int WIDE_FONT_FIRST_CODE_POINT;
    //! Size of WIDE_FONT_FILE in a font, relative to the size of the own font file it replaces: the ratio of their
    //! line heights (ascender to descender, 1.371 em of the own file to 1.437 em of the wide file), so that a line of
    //! the wide font is not higher than a line of the own font and fits the same boxes
    extern const float WIDE_FONT_SIZE_FACTOR;

    //! \brief One available language.
    struct LanguageInfo
    {
        //! Code of the language, for example "de"
        std::string mCode;
        //! Name of the language in its own language, for example "Deutsch"
        std::string mName;
        //! Folder of the language package
        std::string mDirectory;
    };

    //! \brief The value of the first line "<key>=<value>" of a definition text, without spaces and a carriage return
    //! around it, or an empty text when the text has no such line.
    std::string parseDefinitionValue(const std::string& definition, const std::string& key);

    //! \brief Reads the entries of one text file into texts. Empty lines and lines starting with '#' are skipped. In a
    //! text "\n" stands for a line break and "\\" for a backslash. A line without '=', an empty key or a key that is
    //! already in texts is an error; its description (with the line number) is added to errors and the line skipped.
    //! \return The number of entries added.
    unsigned int parseTexts(const std::string& fileText, const std::string& fileName,
        std::map<std::string, std::string>& texts, std::vector<std::string>& errors);

    //! \brief The language to use: the saved language when it is available, else the language of the system when it
    //! is available, else English. The system language is first turned into the code of its language package
    //! (toPackageLanguage).
    //! \param saved The language saved in the user configuration, empty on the first start.
    //! \param systemLanguage The tag of the system display language, for example "de", "de-DE" or "zh-TW".
    //! \param available The codes of the available languages.
    std::string chooseLanguage(const std::string& saved, const std::string& systemLanguage,
        const std::vector<std::string>& available);

    //! \brief The code of the language package for the tag of a system display language. Chinese is chosen by its
    //! script or region: the script "Hans" and the regions CN and SG give "zh-Hans", the script "Hant" and the
    //! regions TW, HK and MO give "zh-Hant". Every Portuguese tag gives "pt-BR" and every Spanish tag gives "es".
    //! Every other tag gives its main language part in lower case ("de-DE" gives "de"). The parts may be separated by
    //! '-' or '_' and a POSIX ending ".UTF-8" or "@..." is ignored; an empty tag gives an empty text.
    std::string toPackageLanguage(const std::string& systemLanguage);

    //! \brief The text with every placeholder "{name}" of values replaced by its value; unknown placeholders stay.
    std::string formatText(const std::string& text, const std::map<std::string, std::string>& values);

    //! \brief The names of the placeholders "{name}" of a text, sorted, each once.
    std::vector<std::string> getPlaceholders(const std::string& text);

    //! \brief Reads the language packages among the given package folders and their texts. Earlier languages and
    //! texts are replaced. The chosen language becomes English.
    void loadLanguages(const std::vector<std::string>& packageDirectories);

    //! \brief Loads the languages of the content packages found by ContentPackages::discover().
    void discover();

    //! \brief The available languages, sorted by code.
    const std::vector<LanguageInfo>& getLanguages();

    //! \brief The codes of the available languages, sorted.
    std::vector<std::string> getLanguageCodes();

    //! \brief Makes code the chosen language and tells every listener when it changed. An unknown code chooses English.
    void setLanguage(const std::string& code);

    //! \brief The chosen language.
    const std::string& getLanguage();

    //! \brief The tag of the display language of the system with its region ("de-DE" for German in Germany, "zh-TW"
    //! for Chinese in Taiwan), or an empty text when unknown. chooseLanguage turns it into a package code.
    std::string getSystemLanguage();

    //! \brief The code points of a UTF-8 text; a byte that does not start a valid sequence gives U+FFFD.
    std::vector<unsigned int> decodeUtf8(const std::string& text);

    //! \brief The code points of every text of the language (of every language for an empty code), without the
    //! control characters below U+0020.
    std::set<unsigned int> getLanguageCodePoints(const std::string& code);

    //! \brief The code points of the text of the key in every language, without the control characters.
    std::set<unsigned int> getKeyCodePoints(const std::string& key);

    //! \brief True when a text of the language has a character that the game's own font file lacks
    //! (isWideFontCodePoint), so that the texts of the language are shown with WIDE_FONT_FILE.
    bool needsWideFont(const std::string& code);

    //! \brief True for a code point that the game's own font file (SourceSerif4-Semibold.ttf: Latin, Greek,
    //! Cyrillic and the general punctuation) lacks and WIDE_FONT_FILE has: from WIDE_FONT_FIRST_CODE_POINT on (the
    //! CJK radicals, symbols and punctuation, kana, the CJK ideographs, the full-width forms).
    bool isWideFontCodePoint(unsigned int codePoint);

    //! \brief True for a character of a script written without spaces between its words (Chinese, Japanese: the CJK
    //! ideographs, kana, the CJK symbols and punctuation, the full-width forms): a line may break before and after
    //! it, except where isNoLineStart or isNoLineEnd forbid it.
    bool isBreakAnywhere(unsigned int codePoint);

    //! \brief True for a punctuation mark that may not start a line: closing brackets and quotes, the commas, stops,
    //! colons, question and exclamation marks, the small kana, the iteration and prolonged sound marks.
    bool isNoLineStart(unsigned int codePoint);

    //! \brief True for a punctuation mark that may not end a line: opening brackets and quotes.
    bool isNoLineEnd(unsigned int codePoint);

    //! \brief The pieces of one line of UTF-8 text between which a line may break although no space is there: every
    //! Chinese or Japanese character (isBreakAnywhere) is a piece of its own, a punctuation mark that may not start a
    //! line stays with the piece before it and one that may not end a line with the piece after it; everything else
    //! stays together, so a text without such characters is one piece. Joining the pieces gives the line again.
    std::vector<std::string> splitLineBreakPieces(const std::string& line);

    //! \brief The number of lines of a text when it is word wrapped to width, as CEGUI's word wrap does with the game's
    //! text parser (Gui): a line breaks at a space or between two pieces of splitLineBreakPieces, the spaces at the
    //! start of a new line are dropped, a word wider than a whole line is cut after its last character that fits (at
    //! least one character per line) and every line break "\n" starts a new line. An empty text has one line.
    //! \param measure The width of a text in the font of the window.
    std::size_t countWrappedLines(const std::string& text, float width,
        const std::function<float(const std::string&)>& measure);

    //! \brief True when the key has a text in the chosen language or in English.
    bool hasText(const std::string& key);

    //! \brief The text of the key in the chosen language, else in English, else the key itself. UTF-8.
    std::string tr(const std::string& key);

    //! \brief The text of the key (as tr(key)) with its placeholders replaced (formatText).
    std::string tr(const std::string& key, const std::map<std::string, std::string>& values);

    //! \brief A text reference for a text that travels from the server to the clients, which each show it in their
    //! own language. The reference is "@<key>" followed by "|<name>=<value>" for every value; a backslash, a '|' and
    //! a line break in a value are escaped with a backslash. A value that starts with '@' is a reference itself
    //! (for example the result of another makeReference()) and is resolved when the text is shown.
    std::string makeReference(const std::string& key, const std::map<std::string, std::string>& values);

    //! \brief A text reference without values, "@<key>".
    std::string makeReference(const std::string& key);

    //! \brief A text reference for a name (of a room, a skill, a creature class and the like) whose key another
    //! part of the game may not provide in every language: the reference carries the fallback text in the value "_",
    //! which resolve() shows when no language has a text for the key.
    std::string makeNameReference(const std::string& key, const std::string& fallback);

    //! \brief The id of a game object as a part of a key: lowercase, every character that a key may not have becomes
    //! '_' (for example "Arena" gives "arena", "DwarfWarrior" gives "dwarfwarrior").
    std::string toKeyPart(const std::string& id);

    //! \brief True when the text is a text reference: it starts with '@' followed by a key (lowercase letters,
    //! digits, '.', '_' and '-') and then ends or goes on with '|'.
    bool isReference(const std::string& text);

    //! \brief The text to show for a text received from the server: a reference is replaced by the text of its key in
    //! the chosen language with the placeholders filled with the values (values that are references are resolved
    //! too); any other text (player chat, a plain text of an older game or save) and a reference whose key has no
    //! text in any language are returned unchanged.
    std::string resolve(const std::string& text);

    //! \brief resolve() for every line of a text that holds one text or reference per line. A leading picture tag
    //! "[image='...'] " of a line is kept in front of the resolved text.
    std::string resolveLines(const std::string& text);

    //! \brief Registers a function called after the chosen language changed.
    //! \return An id for removeListener().
    unsigned int addListener(const std::function<void()>& listener);

    //! \brief Removes a listener registered with addListener(); an unknown id is ignored.
    void removeListener(unsigned int id);
}

#endif // TRANSLATION_H
