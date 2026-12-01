/*
 * Copyright (C) 2026 OpenDungeons Team
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#define BOOST_TEST_MODULE Translation
#include "BoostTestTargetConfig.h"
#include "utils/Translation.h"

#include <boost/filesystem.hpp>

#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{
//! \brief Writes a file below folder, creating the folders on the way.
void writeFile(const boost::filesystem::path& file, const std::string& text)
{
    boost::filesystem::create_directories(file.parent_path());
    std::ofstream out(file.string().c_str(), std::ios::binary);
    out << text;
}

//! \brief A fresh temporary folder with an English and a German language package and one content package that is
//! no language; returns the package folders in name order.
std::vector<std::string> makeLanguagePackages(const boost::filesystem::path& root)
{
    boost::filesystem::remove_all(root);
    writeFile(root / "core-x" / "Package.cfg", "Content=core-x\n");
    writeFile(root / "lang-de" / "Package.cfg", "Content=lang-de\r\nLanguage=de\r\nLanguageName=Deutsch\r\n");
    writeFile(root / "lang-de" / "texts" / "menu.txt", "# Hauptmenü\nmenu.quit=Beenden\nmenu.greet=Hallo {name}, {count} Kreaturen\n");
    writeFile(root / "lang-en" / "Package.cfg", "Content=lang-en\nLanguage=en\nLanguageName=English\n");
    writeFile(root / "lang-en" / "texts" / "menu.txt",
        "menu.quit=Quit\nmenu.greet={count} creatures, hello {name}\nmenu.only.english=Only English\n");
    std::vector<std::string> folders;
    folders.push_back((root / "core-x").string());
    folders.push_back((root / "lang-de").string());
    folders.push_back((root / "lang-en").string());
    return folders;
}
} // namespace

//! Checks R2.2: a saved language that is available is used, whatever the system language is.
BOOST_AUTO_TEST_CASE(test_SavedLanguageWins)
{
    std::vector<std::string> available;
    available.push_back("de");
    available.push_back("en");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("en", "de", available), "en");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("de", "en", available), "de");
}

//! Checks R2.3: without a saved language a German system chooses German and any other system English.
BOOST_AUTO_TEST_CASE(test_FirstStartUsesSystemLanguage)
{
    std::vector<std::string> available;
    available.push_back("de");
    available.push_back("en");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("", "de", available), "de");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("", "fr", available), "en");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("", "", available), "en");
}

//! Checks R2.5: a saved language whose package is gone falls back to the system language, else English.
BOOST_AUTO_TEST_CASE(test_RemovedLanguageFallsBack)
{
    std::vector<std::string> available;
    available.push_back("en");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("de", "de", available), "en");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("fr", "", available), "en");
}

//! Checks the first start with a Chinese, Portuguese or Spanish Windows display language: Chinese by region (CN, SG
//! Simplified; TW, HK, MO Traditional), every Portuguese gives Portuguese (Brazil), every Spanish gives Spanish, any
//! other tag its main language when its package exists, else English; a saved language still wins.
BOOST_AUTO_TEST_CASE(test_SystemLanguageChoosesPackage)
{
    std::vector<std::string> available;
    available.push_back("de");
    available.push_back("en");
    available.push_back("es");
    available.push_back("ja");
    available.push_back("pt-BR");
    available.push_back("zh-Hans");
    available.push_back("zh-Hant");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("", "zh-CN", available), "zh-Hans");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("", "zh-SG", available), "zh-Hans");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("", "zh-TW", available), "zh-Hant");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("", "zh-HK", available), "zh-Hant");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("", "zh-MO", available), "zh-Hant");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("", "pt-PT", available), "pt-BR");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("", "pt-BR", available), "pt-BR");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("", "es-ES", available), "es");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("", "es-MX", available), "es");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("", "ko-KR", available), "en");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("", "de-DE", available), "de");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("", "ja-JP", available), "ja");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("de", "zh-TW", available), "de");
    // Script tags and POSIX locales
    BOOST_CHECK_EQUAL(Translation::toPackageLanguage("zh-Hant-CN"), "zh-Hant");
    BOOST_CHECK_EQUAL(Translation::toPackageLanguage("zh-Hans"), "zh-Hans");
    BOOST_CHECK_EQUAL(Translation::toPackageLanguage("zh_TW.UTF-8"), "zh-Hant");
    BOOST_CHECK_EQUAL(Translation::toPackageLanguage("pt_PT"), "pt-BR");
    BOOST_CHECK_EQUAL(Translation::toPackageLanguage("FR-ca"), "fr");
    BOOST_CHECK_EQUAL(Translation::toPackageLanguage(""), "");
    // Without the package of the region the rule of English stays
    std::vector<std::string> germanEnglish;
    germanEnglish.push_back("de");
    germanEnglish.push_back("en");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("", "pt-PT", germanEnglish), "en");
    BOOST_CHECK_EQUAL(Translation::chooseLanguage("", "zh-HK", germanEnglish), "en");
}

//! Checks the line break pieces of Chinese and Japanese text: every character is a piece of its own, closing
//! punctuation stays with the character before it and opening punctuation with the one after it, Latin words and
//! texts without such characters stay whole, and the pieces give the text again (also with a bad byte).
BOOST_AUTO_TEST_CASE(test_LineBreakPieces)
{
    const std::string zhong = "\xE4\xB8\xAD";
    const std::string wen = "\xE6\x96\x87";
    const std::string stop = "\xE3\x80\x82";
    const std::string open = "\xE3\x80\x8C";
    const std::string close = "\xE3\x80\x8D";
    std::vector<std::string> pieces = Translation::splitLineBreakPieces(zhong + wen + stop);
    BOOST_REQUIRE_EQUAL(pieces.size(), 2u);
    BOOST_CHECK_EQUAL(pieces[0], zhong);
    BOOST_CHECK_EQUAL(pieces[1], wen + stop);
    pieces = Translation::splitLineBreakPieces(open + zhong + close + wen);
    BOOST_REQUIRE_EQUAL(pieces.size(), 2u);
    BOOST_CHECK_EQUAL(pieces[0], open + zhong + close);
    BOOST_CHECK_EQUAL(pieces[1], wen);
    pieces = Translation::splitLineBreakPieces("Moreya" + zhong + wen + "!");
    BOOST_REQUIRE_EQUAL(pieces.size(), 3u);
    BOOST_CHECK_EQUAL(pieces[0], "Moreya");
    BOOST_CHECK_EQUAL(pieces[1], zhong);
    BOOST_CHECK_EQUAL(pieces[2], wen + "!");
    pieces = Translation::splitLineBreakPieces("Hello world, Gr\xC3\xBC\xC3\x9F" "e");
    BOOST_REQUIRE_EQUAL(pieces.size(), 1u);
    pieces = Translation::splitLineBreakPieces(zhong + "\xFF" + wen);
    std::string joined;
    for(const std::string& piece : pieces)
        joined += piece;
    BOOST_CHECK_EQUAL(joined, zhong + "\xFF" + wen);
    BOOST_CHECK_EQUAL(Translation::splitLineBreakPieces("").size(), 1u);
}

//! Checks the line count of the game's own wrapping code, as CEGUI wraps: Chinese text without spaces breaks between
//! its characters, closing punctuation stays on the line of its character, Latin text breaks at its spaces, a word
//! wider than the line is cut and a line break starts a new line.
BOOST_AUTO_TEST_CASE(test_CountWrappedLines)
{
    // Every character is one unit wide
    const std::function<float(const std::string&)> measure = [](const std::string& text)
    {
        return static_cast<float>(Translation::decodeUtf8(text).size());
    };
    const std::string zhong = "\xE4\xB8\xAD";
    const std::string wen = "\xE6\x96\x87";
    const std::string stop = "\xE3\x80\x82";
    BOOST_CHECK_EQUAL(Translation::countWrappedLines(zhong + wen + zhong + wen + zhong + wen, 4.0f, measure), 2u);
    BOOST_CHECK_EQUAL(Translation::countWrappedLines(zhong + wen + stop + zhong, 2.0f, measure), 3u);
    BOOST_CHECK_EQUAL(Translation::countWrappedLines("Hello world", 5.0f, measure), 2u);
    BOOST_CHECK_EQUAL(Translation::countWrappedLines("Hello world", 11.0f, measure), 1u);
    BOOST_CHECK_EQUAL(Translation::countWrappedLines("abcdefghij", 4.0f, measure), 3u);
    BOOST_CHECK_EQUAL(Translation::countWrappedLines("a\nb", 4.0f, measure), 2u);
    BOOST_CHECK_EQUAL(Translation::countWrappedLines("", 4.0f, measure), 1u);
    BOOST_CHECK_EQUAL(Translation::countWrappedLines("ab " + zhong + wen + zhong, 4.0f, measure), 2u);
}

//! Checks the characters of the wide font: a language with Chinese or Japanese texts needs it, German and English do
//! not, and the code points of a key are collected from every language.
BOOST_AUTO_TEST_CASE(test_WideFontLanguages)
{
    const boost::filesystem::path root = boost::filesystem::temp_directory_path() / "od_test_translation_wide";
    std::vector<std::string> folders = makeLanguagePackages(root);
    writeFile(root / "lang-ja" / "Package.cfg", "Content=lang-ja\nLanguage=ja\nLanguageName=\xE6\x97\xA5\xE6\x9C\xAC\n");
    writeFile(root / "lang-ja" / "texts" / "menu.txt", "menu.quit=\xE7\xB5\x82\xE4\xBA\x86\n");
    folders.push_back((root / "lang-ja").string());
    Translation::loadLanguages(folders);
    BOOST_CHECK(Translation::needsWideFont("ja"));
    BOOST_CHECK(!Translation::needsWideFont("de"));
    BOOST_CHECK(!Translation::needsWideFont("en"));
    BOOST_CHECK(!Translation::needsWideFont("xx"));
    const std::set<unsigned int> quit = Translation::getKeyCodePoints("menu.quit");
    BOOST_CHECK(quit.count('B') == 1);
    BOOST_CHECK(quit.count('Q') == 1);
    BOOST_CHECK(quit.count(0x7D42) == 1);
    BOOST_CHECK(Translation::getLanguageCodePoints("de").count(0x7D42) == 0);
    BOOST_CHECK(Translation::getLanguageCodePoints("").count(0x7D42) == 1);
    BOOST_CHECK(Translation::isWideFontCodePoint(0x7D42));
    BOOST_CHECK(!Translation::isWideFontCodePoint(0x0436));
    BOOST_CHECK(!Translation::isWideFontCodePoint(0xFFFD));
    boost::filesystem::remove_all(root);
}

//! Checks the text file rules of R1.4: comments, a byte order mark, line ends, escapes, and errors for bad lines.
BOOST_AUTO_TEST_CASE(test_ParseTexts)
{
    std::map<std::string, std::string> texts;
    std::vector<std::string> errors;
    const std::string file = "\xEF\xBB\xBF" "a=First\\nSecond\r\n# comment\n\n b = x=y \nbad line\n=empty\na=again\nc=back\\\\slash\n";
    BOOST_CHECK_EQUAL(Translation::parseTexts(file, "t.txt", texts, errors), 3u);
    BOOST_CHECK_EQUAL(texts["a"], "First\nSecond");
    BOOST_CHECK_EQUAL(texts["b"], " x=y ");
    BOOST_CHECK_EQUAL(texts["c"], "back\\slash");
    BOOST_REQUIRE_EQUAL(errors.size(), 3u);
    BOOST_CHECK_EQUAL(errors[0], "t.txt:5: no '=' in the line");
    BOOST_CHECK_EQUAL(errors[1], "t.txt:6: empty key");
    BOOST_CHECK_EQUAL(errors[2], "t.txt:7: key a is given twice");
}

//! Checks R1.5: placeholders are replaced in the word order of each language and listed once each.
BOOST_AUTO_TEST_CASE(test_FormatText)
{
    std::map<std::string, std::string> values;
    values["name"] = "Ziv";
    values["count"] = "3";
    BOOST_CHECK_EQUAL(Translation::formatText("Hallo {name}, {count} Kreaturen", values), "Hallo Ziv, 3 Kreaturen");
    BOOST_CHECK_EQUAL(Translation::formatText("{count} creatures, hello {name}", values), "3 creatures, hello Ziv");
    BOOST_CHECK_EQUAL(Translation::formatText("{unknown} {", values), "{unknown} {");
    std::vector<std::string> names = Translation::getPlaceholders("{b} {a} {b}");
    BOOST_REQUIRE_EQUAL(names.size(), 2u);
    BOOST_CHECK_EQUAL(names[0], "a");
    BOOST_CHECK_EQUAL(names[1], "b");
}

//! Checks R1.2, R1.3 and the English fallback: language packages are found among the content packages, a text
//! missing in German comes from English, a key missing everywhere is shown as itself, and an unknown language
//! chooses English. A listener is told once per real change.
BOOST_AUTO_TEST_CASE(test_LoadAndFallback)
{
    const boost::filesystem::path root = boost::filesystem::temp_directory_path() / "od_test_translation";
    Translation::loadLanguages(makeLanguagePackages(root));

    BOOST_REQUIRE_EQUAL(Translation::getLanguages().size(), 2u);
    BOOST_CHECK_EQUAL(Translation::getLanguages()[0].mCode, "de");
    BOOST_CHECK_EQUAL(Translation::getLanguages()[0].mName, "Deutsch");
    BOOST_CHECK_EQUAL(Translation::getLanguages()[1].mName, "English");
    BOOST_CHECK_EQUAL(Translation::getLanguage(), "en");

    unsigned int calls = 0;
    const std::function<void()> countCall = [&calls]() { ++calls; };
    const unsigned int id = Translation::addListener(countCall);
    Translation::setLanguage("de");
    BOOST_CHECK_EQUAL(calls, 1u);
    Translation::setLanguage("de");
    BOOST_CHECK_EQUAL(calls, 1u);

    BOOST_CHECK_EQUAL(Translation::tr("menu.quit"), "Beenden");
    BOOST_CHECK_EQUAL(Translation::tr("menu.only.english"), "Only English");
    BOOST_CHECK_EQUAL(Translation::tr("menu.unknown"), "menu.unknown");
    BOOST_CHECK(Translation::hasText("menu.only.english"));
    BOOST_CHECK(!Translation::hasText("menu.unknown"));
    std::map<std::string, std::string> values;
    values["name"] = "Ziv";
    values["count"] = "2";
    BOOST_CHECK_EQUAL(Translation::tr("menu.greet", values), "Hallo Ziv, 2 Kreaturen");

    Translation::setLanguage("fr");
    BOOST_CHECK_EQUAL(Translation::getLanguage(), "en");
    BOOST_CHECK_EQUAL(calls, 2u);
    BOOST_CHECK_EQUAL(Translation::tr("menu.quit"), "Quit");

    Translation::removeListener(id);
    Translation::setLanguage("de");
    BOOST_CHECK_EQUAL(calls, 2u);
    boost::filesystem::remove_all(root);
}

//! Checks R5: the same text reference of the server is shown in German on one client and in English on another,
//! with values that are references themselves resolved in the language of the client; plain texts (player chat,
//! old saves), unknown keys and a '@' in a plain text stay unchanged; values keep '|', backslashes and line breaks.
BOOST_AUTO_TEST_CASE(test_ResolveReferences)
{
    const boost::filesystem::path root = boost::filesystem::temp_directory_path() / "od_test_translation_refs";
    std::vector<std::string> folders = makeLanguagePackages(root);
    writeFile(root / "lang-de" / "texts" / "msg.txt",
        "msg.claimed=Du hast {room} erobert ({count} Felder)\nmsg.room.arena=Arena\nmsg.pair=[{a}|{b}]\n");
    writeFile(root / "lang-en" / "texts" / "msg.txt",
        "msg.claimed=You have claimed a {room} ({count} tiles)\nmsg.room.arena=arena room\nmsg.pair=[{a}|{b}]\n");
    Translation::loadLanguages(folders);

    std::map<std::string, std::string> values;
    values["room"] = Translation::makeReference("msg.room.arena");
    values["count"] = "12";
    const std::string reference = Translation::makeReference("msg.claimed", values);
    BOOST_CHECK_EQUAL(reference, "@msg.claimed|count=12|room=@msg.room.arena");

    Translation::setLanguage("de");
    BOOST_CHECK_EQUAL(Translation::resolve(reference), "Du hast Arena erobert (12 Felder)");
    Translation::setLanguage("en");
    BOOST_CHECK_EQUAL(Translation::resolve(reference), "You have claimed a arena room (12 tiles)");

    // A nested reference with values travels escaped inside the value and still resolves
    std::map<std::string, std::string> inner;
    inner["room"] = "Arena";
    inner["count"] = "3";
    std::map<std::string, std::string> outer;
    outer["a"] = Translation::makeReference("msg.claimed", inner);
    outer["b"] = "x|y\\z\nw";
    BOOST_CHECK_EQUAL(Translation::resolve(Translation::makeReference("msg.pair", outer)),
        "[You have claimed a Arena (3 tiles)|x|y\\z\nw]");

    // A name reference shows its key when a language has it, else its fallback text
    BOOST_CHECK_EQUAL(Translation::resolve(Translation::makeNameReference("msg.room.arena", "Fallback")), "arena room");
    BOOST_CHECK_EQUAL(Translation::resolve(Translation::makeNameReference("msg.room.none", "Fallback")), "Fallback");

    // Plain texts, unknown keys and texts that only contain a '@' are shown as they are
    BOOST_CHECK_EQUAL(Translation::resolve("You lost the game"), "You lost the game");
    BOOST_CHECK_EQUAL(Translation::resolve("@unknown.key"), "@unknown.key");
    BOOST_CHECK_EQUAL(Translation::resolve("@bob says hi"), "@bob says hi");
    BOOST_CHECK_EQUAL(Translation::resolve(""), "");
    BOOST_CHECK_EQUAL(Translation::toKeyPart("Dwarf Worker2"), "dwarf_worker2");
    BOOST_CHECK(Translation::isReference("@menu.quit"));
    BOOST_CHECK(!Translation::isReference("@Menu quit"));

    // One reference per line, with the picture tag of the objectives window kept
    BOOST_CHECK_EQUAL(Translation::resolveLines("[image='GoalStatus/Open'] @menu.quit\nplain\n@menu.quit\n"),
        "[image='GoalStatus/Open'] Quit\nplain\nQuit\n");
    boost::filesystem::remove_all(root);
}
