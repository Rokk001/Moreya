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

#include "social/SocialData.h"
#include "social/SocialGenerator.h"
#include "social/SocialRng.h"
#include "utils/Translation.h"

#include <boost/filesystem.hpp>

#include <fstream>
#include <set>
#include <sstream>
#include <vector>

#define BOOST_TEST_MODULE SocialGenerator
#include "BoostTestTargetConfig.h"

namespace
{

//! \brief Writes a file of a test language package, creating the folders on the way.
void writeLanguageFile(const boost::filesystem::path& file, const std::string& text)
{
    boost::filesystem::create_directories(file.parent_path());
    std::ofstream out(file.string().c_str(), std::ios::binary);
    out << text;
}

//! The data files live in ../../config relative to this source file
std::string getConfigDirectory()
{
    std::string path = __FILE__;
    std::string::size_type slash = path.find_last_of("/\\");
    std::string testsDirectory = (slash == std::string::npos) ? std::string(".") : path.substr(0, slash);
    return testsDirectory + "/../../config/";
}

std::string getGoldenFile()
{
    std::string path = __FILE__;
    std::string::size_type slash = path.find_last_of("/\\");
    std::string testsDirectory = (slash == std::string::npos) ? std::string(".") : path.substr(0, slash);
    return testsDirectory + "/social-golden.txt";
}

bool isWorkerClass(const std::string& className)
{
    return (className == "Ziv") || (className == "DwarfWorker");
}

std::string goldenLine(const social::SocialData& data, const std::string& name, const std::string& className)
{
    social::CreatureProfile profile = social::SocialGenerator::makeProfile(data, name, className,
        isWorkerClass(className));
    std::ostringstream stream;
    stream << profile.mFirstName << "|" << profile.mAge << "|" << profile.mHometown << "|" << profile.mJob;
    return stream.str();
}

void checkNoEmptyField(const social::CreatureProfile& profile, bool distinctPairs)
{
    BOOST_CHECK_MESSAGE(!profile.mFirstName.empty(), profile.mCreatureName);
    BOOST_CHECK_MESSAGE(!profile.mAgeText.empty(), profile.mCreatureName);
    BOOST_CHECK_MESSAGE((profile.mGender == "Female") || (profile.mGender == "Male") || profile.mGender.empty(), profile.mCreatureName);
    BOOST_CHECK_MESSAGE(!profile.mRelationship.empty(), profile.mCreatureName);
    BOOST_CHECK_MESSAGE(!profile.mHometown.empty(), profile.mCreatureName);
    BOOST_CHECK_MESSAGE(!profile.mJob.empty(), profile.mCreatureName);
    BOOST_CHECK_MESSAGE(!profile.mLikes[0].empty(), profile.mCreatureName);
    BOOST_CHECK_MESSAGE(!profile.mLikes[1].empty(), profile.mCreatureName);
    BOOST_CHECK_MESSAGE(!profile.mDislikes[0].empty(), profile.mCreatureName);
    BOOST_CHECK_MESSAGE(!profile.mDislikes[1].empty(), profile.mCreatureName);
    BOOST_CHECK_MESSAGE(!profile.mQuirk.empty(), profile.mCreatureName);
    BOOST_CHECK_MESSAGE(!profile.mBio.empty(), profile.mCreatureName);
    BOOST_CHECK_MESSAGE(social::SocialGenerator::countCharacters(profile.mBio) <= social::SocialGenerator::MAX_BIO_LENGTH,
        profile.mCreatureName);
    BOOST_CHECK_MESSAGE(profile.mBio.find('{') == std::string::npos, profile.mCreatureName);
    BOOST_CHECK_MESSAGE(profile.mBio.find('}') == std::string::npos, profile.mCreatureName);
    if(distinctPairs)
    {
        BOOST_CHECK_MESSAGE(profile.mLikes[0] != profile.mLikes[1], profile.mCreatureName);
        BOOST_CHECK_MESSAGE(profile.mDislikes[0] != profile.mDislikes[1], profile.mCreatureName);
    }
}

}

//! Checks that the bio limit counts characters, not bytes: a Cyrillic or Chinese text has as many characters as its
//! letters, and a cut keeps whole characters.
BOOST_AUTO_TEST_CASE(test_SocialBioCharacters)
{
    const std::string cyrillic = "\xD0\x96\xD0\x96\xD0\x96";
    const std::string chinese = "\xE4\xB8\xAD\xE6\x96\x87";
    BOOST_CHECK_EQUAL(social::SocialGenerator::countCharacters("abc"), 3u);
    BOOST_CHECK_EQUAL(social::SocialGenerator::countCharacters(cyrillic), 3u);
    BOOST_CHECK_EQUAL(social::SocialGenerator::countCharacters(chinese), 2u);
    BOOST_CHECK_EQUAL(social::SocialGenerator::cutCharacters(cyrillic, 2), "\xD0\x96\xD0\x96");
    BOOST_CHECK_EQUAL(social::SocialGenerator::cutCharacters(chinese, 1), "\xE4\xB8\xAD");
    BOOST_CHECK_EQUAL(social::SocialGenerator::cutCharacters("abc", 5), "abc");
    BOOST_CHECK_EQUAL(social::SocialGenerator::cutCharacters("abc", 0), "");
}

BOOST_AUTO_TEST_CASE(test_SocialRng)
{
    // Reference values of FNV-1a 64 and splitmix64 (seed 0)
    BOOST_CHECK(social::fnv1a64("") == 0xcbf29ce484222325ULL);
    BOOST_CHECK(social::fnv1a64("a") == 0xaf63dc4c8601ec8cULL);
    social::Rng rng(0);
    BOOST_CHECK(rng.next() == 0xE220A8397B1DCDAFULL);
    BOOST_CHECK(rng.next() == 0x6E789E6AA1B965F4ULL);
    BOOST_CHECK(rng.next() == 0x06C45D188009454FULL);
    BOOST_CHECK(rng.below(0) == 0);
    for(uint32_t i = 0; i < 100; ++i)
        BOOST_CHECK(rng.below(7) < 7);
}

BOOST_AUTO_TEST_CASE(test_SocialDataLoads)
{
    social::SocialData data;
    BOOST_CHECK(data.loadFromDirectory(getConfigDirectory()));
    for(std::size_t i = 0; i < data.getErrors().size(); ++i)
        BOOST_TEST_MESSAGE(data.getErrors()[i]);
    BOOST_CHECK(data.getErrors().empty());
    BOOST_CHECK_EQUAL(data.getGroups().size(), 13u);
    BOOST_CHECK(data.hasGroupForClass("Ziv"));
    BOOST_CHECK(data.hasGroupForClass("Minotaur"));
    BOOST_CHECK(!data.hasGroupForClass("NoSuchClass"));
    BOOST_CHECK_EQUAL(social::SocialGenerator::displayClassName(data, "CaveHornet"), "Cave Hornet");
    BOOST_CHECK_EQUAL(social::SocialGenerator::displayClassName(data, "NoSuchClass"), "NoSuchClass");
}

BOOST_AUTO_TEST_CASE(test_SocialDeterminism)
{
    social::SocialData data;
    data.loadFromDirectory(getConfigDirectory());
    std::string first = social::SocialGenerator::serialize(
        social::SocialGenerator::makeProfile(data, "Orc17", "Orc", false));
    std::string second = social::SocialGenerator::serialize(
        social::SocialGenerator::makeProfile(data, "Orc17", "Orc", false));
    BOOST_CHECK_EQUAL(first, second);

    // After a reload of the data, and with a second instance
    data.loadFromDirectory(getConfigDirectory());
    std::string afterReload = social::SocialGenerator::serialize(
        social::SocialGenerator::makeProfile(data, "Orc17", "Orc", false));
    BOOST_CHECK_EQUAL(first, afterReload);
    social::SocialData otherData;
    otherData.loadFromDirectory(getConfigDirectory());
    std::string otherInstance = social::SocialGenerator::serialize(
        social::SocialGenerator::makeProfile(otherData, "Orc17", "Orc", false));
    BOOST_CHECK_EQUAL(first, otherInstance);

    // Another name gives another profile
    std::string other = social::SocialGenerator::serialize(
        social::SocialGenerator::makeProfile(data, "Orc18", "Orc", false));
    BOOST_CHECK(first != other);
}

BOOST_AUTO_TEST_CASE(test_SocialGenderMatchesProfile)
{
    social::SocialData data;
    data.loadFromDirectory(getConfigDirectory());
    const char* classes[3] = {"Orc", "Ziv", "CaveHornet"};
    for(uint32_t c = 0; c < 3; ++c)
    {
        for(uint32_t i = 0; i < 40; ++i)
        {
            std::ostringstream name;
            name << classes[c] << i;
            social::CreatureProfile profile = social::SocialGenerator::makeProfile(data, name.str(), classes[c],
                isWorkerClass(classes[c]));
            BOOST_CHECK_EQUAL(social::SocialGenerator::makeGender(data, name.str(), classes[c]), profile.mGender);
        }
    }
}

BOOST_AUTO_TEST_CASE(test_SocialNoEmptyField)
{
    social::SocialData data;
    data.loadFromDirectory(getConfigDirectory());

    // All classes of all groups plus a class that is not in any group
    std::vector<std::string> classes;
    for(std::size_t i = 0; i < data.getGroups().size(); ++i)
    {
        for(std::size_t j = 0; j < data.getGroups()[i].mClasses.size(); ++j)
            classes.push_back(data.getGroups()[i].mClasses[j]);
    }
    classes.push_back("FutureCreature");
    BOOST_REQUIRE(classes.size() > 30);

    uint32_t count = 0;
    while(count < 10000)
    {
        for(std::size_t i = 0; (i < classes.size()) && (count < 10000); ++i)
        {
            std::ostringstream name;
            name << classes[i] << (count / classes.size() + 1);
            social::CreatureProfile profile = social::SocialGenerator::makeProfile(data, name.str(),
                classes[i], isWorkerClass(classes[i]));
            checkNoEmptyField(profile, true);
            BOOST_CHECK(profile.mAge > 0);
            ++count;
        }
    }
    BOOST_CHECK(data.getUnmappedClasses().size() == 1);
}

BOOST_AUTO_TEST_CASE(test_SocialGolden)
{
    social::SocialData data;
    data.loadFromDirectory(getConfigDirectory());

    // Each line: name TAB class TAB firstName|age|hometown|job
    std::ifstream file(getGoldenFile().c_str());
    BOOST_REQUIRE(file.is_open());
    std::string line;
    uint32_t count = 0;
    while(std::getline(file, line))
    {
        if((!line.empty()) && (line[line.size() - 1] == '\r'))
            line.erase(line.size() - 1);
        if(line.empty() || (line[0] == '#'))
            continue;
        std::string::size_type firstTab = line.find('\t');
        std::string::size_type secondTab = line.find('\t', firstTab + 1);
        BOOST_REQUIRE(secondTab != std::string::npos);
        std::string name = line.substr(0, firstTab);
        std::string className = line.substr(firstTab + 1, secondTab - firstTab - 1);
        std::string expected = line.substr(secondTab + 1);
        BOOST_CHECK_EQUAL(goldenLine(data, name, className), expected);
        ++count;
    }
    BOOST_CHECK_EQUAL(count, 50u);
}

BOOST_AUTO_TEST_CASE(test_SocialSlots)
{
    std::map<std::string, std::string> slots;
    slots["hometown"] = "Mudcrest";
    slots["like"] = "warm soup";
    slots["empty"] = "";
    BOOST_CHECK_EQUAL(social::SocialGenerator::renderText("From {hometown}, loves {like}.", slots),
        "From Mudcrest, loves warm soup.");
    // Unknown and empty slots are removed, spaces cleaned up
    BOOST_CHECK_EQUAL(social::SocialGenerator::renderText("Loves {unknown} and {empty} things .", slots),
        "Loves and things.");
    BOOST_CHECK_EQUAL(social::SocialGenerator::renderText("  {empty}  ", slots), "");
    // Unterminated slot and stray closing brace do not crash
    BOOST_CHECK_EQUAL(social::SocialGenerator::renderText("Open {hometown", slots), "Open {hometown");
    BOOST_CHECK_EQUAL(social::SocialGenerator::renderText("Closed }", slots), "Closed }");
    BOOST_CHECK_EQUAL(social::SocialGenerator::renderText("", slots), "");
    // Sentences start with a capital letter
    BOOST_CHECK_EQUAL(social::SocialGenerator::renderText("{like} is nice. {like}! Yes? #tag", slots),
        "Warm soup is nice. Warm soup! Yes? #tag");
}

BOOST_AUTO_TEST_CASE(test_SocialAffinity)
{
    BOOST_CHECK_EQUAL(social::SocialGenerator::affinity("Orc1", "Goblin3"),
        social::SocialGenerator::affinity("Goblin3", "Orc1"));
    BOOST_CHECK(social::SocialGenerator::affinity("Orc1", "Goblin3") < 1000);
}

BOOST_AUTO_TEST_CASE(test_SocialMoodAndPosts)
{
    social::SocialData data;
    data.loadFromDirectory(getConfigDirectory());
    const char* states[] = {"Hungry", "Tired", "GetFee", "LeaveDungeon", "KoTemp", "InJail", "Happy",
        "Neutral", "Upset", "Angry", "Furious", "Unknown"};
    for(std::size_t i = 0; i < sizeof(states) / sizeof(states[0]); ++i)
    {
        std::string line = social::SocialGenerator::moodLine(data, "Orc17", "Orc", false, states[i]);
        BOOST_CHECK_MESSAGE(!line.empty(), states[i]);
        BOOST_CHECK_EQUAL(line, social::SocialGenerator::moodLine(data, "Orc17", "Orc", false, states[i]));
    }
    BOOST_CHECK(social::SocialGenerator::moodLine(data, "Orc17", "Orc", false, "NoSuchState").empty());
    BOOST_CHECK(!social::SocialGenerator::postTemplate(data, "Orc17", "Orc", false, "eat", 3).empty());
    BOOST_CHECK_EQUAL(social::SocialGenerator::postTemplate(data, "Orc17", "Orc", false, "eat", 3),
        social::SocialGenerator::postTemplate(data, "Orc17", "Orc", false, "eat", 3));
}

// Every relationship post category renders a non-empty text that contains the other creature name
BOOST_AUTO_TEST_CASE(test_SocialRelationshipPosts)
{
    social::SocialData data;
    data.loadFromDirectory(getConfigDirectory());
    social::CreatureProfile profile = social::SocialGenerator::makeProfile(data, "Orc17", "Orc", false);
    const char* categories[] = {"friendship", "hatred", "nemesis", "breakup", "couple", "splitup"};
    for(std::size_t i = 0; i < sizeof(categories) / sizeof(categories[0]); ++i)
    {
        std::string text = social::SocialGenerator::renderPost(data, profile, false, categories[i], 1, 0, "",
            "Gruk Stonefist");
        BOOST_CHECK_MESSAGE(!text.empty(), categories[i]);
        BOOST_CHECK_MESSAGE(text.find("Gruk Stonefist") != std::string::npos, text);
    }
}

BOOST_AUTO_TEST_CASE(test_SocialFallbacks)
{
    // Missing directory: errors are collected, profiles still work
    social::SocialData missing;
    BOOST_CHECK(!missing.loadFromDirectory("no-such-directory"));
    BOOST_CHECK(missing.getErrors().size() >= 2);
    checkNoEmptyField(social::SocialGenerator::makeProfile(missing, "Orc17", "Orc", false), false);

    // A names file without any group
    social::SocialData noGroup;
    std::istringstream emptyNames("# only a comment\n");
    BOOST_CHECK(!noGroup.loadNames(emptyNames, "empty-names"));
    std::istringstream emptyTexts("# only a comment\n");
    BOOST_CHECK(!noGroup.loadTexts(emptyTexts, "empty-texts"));
    checkNoEmptyField(social::SocialGenerator::makeProfile(noGroup, "Ziv4", "Ziv", true), false);

    // Broken lines are reported and skipped, the rest is used
    social::SocialData broken;
    std::istringstream brokenNames(
        "Given\tF\tOutside\n"
        "[NameGroup]\n"
        "Group\ttest\n"
        "Classes\tTestClass\n"
        "AgeRange\tten\t20\n"
        "Given\tQ\tWrong\n"
        "Given\tX\tOnly\n"
        "Bogus\tvalue\n"
        "[/NameGroup]\n"
        "[NameGroup]\n"
        "Group\tunfinished\n");
    BOOST_CHECK(!broken.loadNames(brokenNames, "broken-names"));
    BOOST_CHECK(broken.getErrors().size() >= 5);
    social::CreatureProfile profile = social::SocialGenerator::makeProfile(broken, "Test1", "TestClass", false);
    BOOST_CHECK_EQUAL(profile.mFirstName, "Only");
    BOOST_CHECK_EQUAL(profile.mGroupName, "test");
    BOOST_CHECK_EQUAL(profile.mHometown, "Somewhere");
    BOOST_CHECK(!broken.hasGroupForClass("unfinished"));
    std::istringstream brokenTexts(
        "Like\t*\n"
        "Unknown\t*\ttext\n"
        "Like\t*\tcake\n"
        "Post\teat\t*\n");
    BOOST_CHECK(!broken.loadTexts(brokenTexts, "broken-texts"));
    BOOST_CHECK_EQUAL(broken.getTextCount("Like"), 1u);
    BOOST_CHECK_EQUAL(social::SocialGenerator::makeProfile(broken, "Test1", "TestClass", false).mLikes[0], "cake");
}

//! \brief Checks that the age of each age band lies in its third of the class range (plan P10), is the same for the
//! same creature and stays inside a range too small to split.
BOOST_AUTO_TEST_CASE(test_SocialAgeInBand)
{
    social::SocialData data;
    std::istringstream names(
        "[NameGroup]\n"
        "Group\twide\n"
        "Classes\tWideClass\n"
        "AgeRange\t18\t70\n"
        "Given\tX\tOnly\n"
        "[/NameGroup]\n"
        "[NameGroup]\n"
        "Group\tnarrow\n"
        "Classes\tNarrowClass\n"
        "AgeRange\t1\t2\n"
        "Given\tX\tOnly\n"
        "[/NameGroup]\n");
    data.loadNames(names, "age-names");
    // 18..70 holds 53 ages: 18..34, 35..52, 53..70
    const int32_t lows[] = {18, 35, 53};
    const int32_t highs[] = {34, 52, 70};
    for(int32_t band = 0; band < 3; ++band)
    {
        for(int32_t i = 0; i < 200; ++i)
        {
            const std::string name = "Wide" + std::to_string(i);
            const int32_t age = social::SocialGenerator::makeAgeInBand(data, name, "WideClass", band);
            BOOST_CHECK(age >= lows[band] && age <= highs[band]);
            BOOST_CHECK_EQUAL(age, social::SocialGenerator::makeAgeInBand(data, name, "WideClass", band));
        }
    }
    for(int32_t band = 0; band < 3; ++band)
    {
        const int32_t age = social::SocialGenerator::makeAgeInBand(data, "Narrow1", "NarrowClass", band);
        BOOST_CHECK(age >= 1 && age <= 2);
    }
}

BOOST_AUTO_TEST_CASE(test_SocialNameVariants)
{
    social::SocialData data;
    data.loadFromDirectory(getConfigDirectory());
    social::CreatureProfile base = social::SocialGenerator::makeProfile(data, "Orc17", "Orc", false);
    social::CreatureProfile variantZero = social::SocialGenerator::makeProfile(data, "Orc17", "Orc", false, 0);
    BOOST_CHECK_EQUAL(social::SocialGenerator::serialize(base), social::SocialGenerator::serialize(variantZero));

    // A variant is deterministic and keeps everything except the name
    social::CreatureProfile variant = social::SocialGenerator::makeProfile(data, "Orc17", "Orc", false, 3);
    BOOST_CHECK_EQUAL(social::SocialGenerator::serialize(variant),
        social::SocialGenerator::serialize(social::SocialGenerator::makeProfile(data, "Orc17", "Orc", false, 3)));
    BOOST_CHECK_EQUAL(variant.mGender, base.mGender);
    BOOST_CHECK_EQUAL(variant.mAge, base.mAge);
    BOOST_CHECK_EQUAL(variant.mHometown, base.mHometown);

    // Beyond the table variants the creature name makes the full name unique
    social::CreatureProfile fallback = social::SocialGenerator::makeProfile(data, "Orc17", "Orc", false,
        social::SocialGenerator::MAX_NAME_VARIANT + 1);
    BOOST_CHECK_EQUAL(fallback.mSurname, "Orc17");
    BOOST_CHECK(fallback.mTitle.empty());
}

// Case "posts": every complaint and thank-you cause has at least 3 different texts, the wish and its thank-you name the room
BOOST_AUTO_TEST_CASE(test_SocialMoodPosts)
{
    social::SocialData data;
    data.loadFromDirectory(getConfigDirectory());
    social::CreatureProfile profile = social::SocialGenerator::makeProfile(data, "Orc17", "Orc", false);
    const char* causes[] = {"bed", "hungry", "thirsty", "tired", "wage", "wounded", "held", "work", "fight"};
    const char* kinds[] = {"complain", "thanks"};
    for(std::size_t kind = 0; kind < sizeof(kinds) / sizeof(kinds[0]); ++kind)
    {
        for(std::size_t cause = 0; cause < sizeof(causes) / sizeof(causes[0]); ++cause)
        {
            const std::string category = std::string(kinds[kind]) + causes[cause];
            std::set<std::string> variants;
            for(uint32_t variant = 0; variant < 64; ++variant)
            {
                std::string text = social::SocialGenerator::renderPost(data, profile, false, category, variant, 0, "", "");
                BOOST_CHECK_MESSAGE(!text.empty(), category);
                variants.insert(text);
            }
            BOOST_CHECK_MESSAGE(variants.size() >= 3, category);
        }
    }

    // The wish and its thank-you say which room the creature wants
    const char* roomCategories[] = {"wish", "thankswish"};
    for(std::size_t i = 0; i < sizeof(roomCategories) / sizeof(roomCategories[0]); ++i)
    {
        std::set<std::string> variants;
        for(uint32_t variant = 0; variant < 64; ++variant)
        {
            std::string text = social::SocialGenerator::renderPost(data, profile, false, roomCategories[i], variant, 0,
                "casino", "");
            BOOST_CHECK_MESSAGE(text.find("casino") != std::string::npos, text);
            variants.insert(text);
        }
        BOOST_CHECK_MESSAGE(variants.size() >= 3, roomCategories[i]);
    }

    // A creature of every kind of name group has a text for a cause that also has texts of its own for the group
    const char* classes[] = {"Ziv", "DwarfWorker", "Knight", "Elf", "Goblin", "Orc", "LizardMan", "Skeleton", "PitDemon",
        "CaveHornet", "Troll", "Minotaur", "Cyclops"};
    for(std::size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); ++i)
    {
        social::CreatureProfile other = social::SocialGenerator::makeProfile(data, "Creature5", classes[i], false);
        BOOST_CHECK_MESSAGE(!social::SocialGenerator::renderPost(data, other, false, "complainbed", 1, 0, "", "").empty(),
            classes[i]);
    }
}

//! The texts of the posts, the mood lines and the name pools come from the language files by key, the generator
//! draws the same entry in every language, and without language files the text of the data file is used.
BOOST_AUTO_TEST_CASE(test_SocialTextsFollowTheLanguage)
{
    const boost::filesystem::path root = boost::filesystem::temp_directory_path() / "od_test_social_language";
    boost::filesystem::remove_all(root);
    writeLanguageFile(root / "lang-en" / "Package.cfg", "Content=lang-en\nLanguage=en\nLanguageName=English\n");
    writeLanguageFile(root / "lang-en" / "texts" / "social.txt",
        "social.post.eat.001=First meal.\nsocial.post.eat.002=Second meal.\nsocial.post.eat.003=Third meal.\n"
        "social.mood.hungry.001=Hungry one.\nsocial.name.tg.title.001=the Damp\nsocial.name.tg.title.002=the Late\n"
        "social.name.tg.hometown.001=Mudcrest\nsocial.name.tg.hometown.002=Soggy Bottom\n");
    writeLanguageFile(root / "lang-de" / "Package.cfg", "Content=lang-de\nLanguage=de\nLanguageName=Deutsch\n");
    writeLanguageFile(root / "lang-de" / "texts" / "social.txt",
        "social.post.eat.001=Erste Mahlzeit.\nsocial.post.eat.002=Zweite Mahlzeit.\nsocial.post.eat.003=Dritte Mahlzeit.\n"
        "social.mood.hungry.001=Hungrig.\nsocial.name.tg.title.001=Feucht\nsocial.name.tg.title.002=Zuspaet\n"
        "social.name.tg.hometown.001=Schlammkamm\nsocial.name.tg.hometown.002=Sumpfgrund\n");
    std::vector<std::string> folders;
    folders.push_back((root / "lang-de").string());
    folders.push_back((root / "lang-en").string());

    std::istringstream names("[NameGroup]\nGroup\ttg\nClasses\tTestClass\nGiven\tX\tPip\nTitle\tthe Damp\tthe Late\n"
        "Hometown\tMudcrest\tSoggy Bottom\n[/NameGroup]\n");
    std::istringstream texts("Post\teat\t*\tFirst meal.\nPost\teat\t*\tSecond meal.\nPost\teat\t*\tThird meal.\n"
        "MoodLine\tHungry\t*\tHungry one.\n");
    social::SocialData data;
    BOOST_REQUIRE(data.loadNames(names, "names"));
    BOOST_REQUIRE(data.loadTexts(texts, "texts"));
    const social::NameGroup& group = data.getGroupForClass("TestClass");
    BOOST_REQUIRE_EQUAL(group.mName, "tg");

    // Without language files: the texts of the data files
    Translation::loadLanguages(std::vector<std::string>());
    BOOST_CHECK_EQUAL(group.getDisplayTitle(1), "the Late");
    BOOST_CHECK_EQUAL(group.getDisplayHometown(0), "Mudcrest");
    BOOST_CHECK_EQUAL(social::SocialGenerator::moodLine(data, "Orc17", "TestClass", false, "Hungry"), "Hungry one.");

    Translation::loadLanguages(folders);
    std::vector<std::string> scopes(1, "*");
    std::vector<std::string> englishPosts;
    std::vector<std::string> germanPosts;
    Translation::setLanguage("en");
    data.getTexts("Post:eat", scopes, englishPosts);
    BOOST_CHECK_EQUAL(group.getDisplayTitle(1), "the Late");
    Translation::setLanguage("de");
    data.getTexts("Post:eat", scopes, germanPosts);
    BOOST_REQUIRE_EQUAL(englishPosts.size(), 3u);
    BOOST_REQUIRE_EQUAL(germanPosts.size(), 3u);
    BOOST_CHECK_EQUAL(germanPosts[0], "Erste Mahlzeit.");
    BOOST_CHECK_EQUAL(germanPosts[2], "Dritte Mahlzeit.");
    BOOST_CHECK_EQUAL(group.getDisplayTitle(1), "Zuspaet");
    BOOST_CHECK_EQUAL(group.getDisplayHometown(0), "Schlammkamm");
    BOOST_CHECK_EQUAL(group.getDisplayHometown(5), "");
    BOOST_CHECK_EQUAL(social::SocialGenerator::moodLine(data, "Orc17", "TestClass", false, "Hungry"), "Hungrig.");

    // The same entry is drawn in both languages (the position in the pool is the draw)
    for(uint32_t variant = 0; variant < 20; ++variant)
    {
        Translation::setLanguage("en");
        std::string english = social::SocialGenerator::postTemplate(data, "Orc17", "TestClass", false, "eat", variant);
        Translation::setLanguage("de");
        std::string german = social::SocialGenerator::postTemplate(data, "Orc17", "TestClass", false, "eat", variant);
        std::size_t position = 0;
        while((position < 3) && (englishPosts[position] != english))
            ++position;
        BOOST_REQUIRE(position < 3);
        BOOST_CHECK_EQUAL(germanPosts[position], german);
    }
    Translation::loadLanguages(std::vector<std::string>());
    boost::filesystem::remove_all(root);
}
