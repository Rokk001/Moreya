/*! \file   main.cpp
 *  \author paul424
 *  \date   Sun Jun 22 18:16:35 CEST 2014
 *  \brief  file containing the main function
 *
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

#include <iostream>
#include <string>
#include <cstring>

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#ifndef __USE_GNU
#define __USE_GNU
#endif

#include "utils/RaidSimulation.h"
#include "utils/ContentPackages.h"
#include "utils/ResourceManager.h"
#include "utils/RunLevelTest.h"
#include "utils/StackTracePrint.h"
#include "utils/Translation.h"
#include "ODApplication.h"

#include <OgrePlatform.h>
#include <OgreException.h>
#include <CEGUI/Exceptions.h>

#include <boost/program_options.hpp>

#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

//! \brief A UTF-8 text as UTF-16 for the wide message boxes.
static std::wstring toWide(const std::string& text)
{
    std::wstring wide(text.size() + 1, L'\0');
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &wide[0], static_cast<int>(wide.size()));
    wide.resize(length > 0 ? static_cast<size_t>(length - 1) : 0);
    return wide;
}

//! \brief A text of the crash dialog in the chosen language: the text of the key, or the English fallback when no
//! language is loaded (the crash happened before the language files were read).
static std::wstring crashText(const std::string& key, const char* fallback)
{
    return toWide(Translation::hasText(key) ? Translation::tr(key) : std::string(fallback));
}

//! \brief Starts the game; an exception that ends it is shown in a message box whose title is in the chosen language.
INT WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR strCmdLine, INT)
#else
//! \brief Starts the game; an exception that ends it is written to the error output.
int main(int argc, char** argv)
#endif
{
    // To log segfaults
    StackTracePrint trace("crash.log");

    try
    {
        std::ios::sync_with_stdio(false);
        boost::program_options::options_description desc("Allowed options");
        // By default, we only add help option. The rest will be added by ConfigManager
        // to make sure it is done at the same location
        desc.add_options()
            ("help", "produce help message")
        ;
        ResourceManager::buildCommandOptions(desc);

        boost::program_options::variables_map options;
#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32
        std::vector<std::string> listArgs = boost::program_options::split_winmain(strCmdLine);
        boost::program_options::store(boost::program_options::command_line_parser(listArgs).options(desc).run(), options);
#else
        boost::program_options::store(boost::program_options::command_line_parser(argc, argv).options(desc).run(), options);
#endif
        boost::program_options::notify(options);

        if (options.count("help"))
        {
            std::stringstream ss;
            ss << "Moreya version: " << ODApplication::VERSION << "\n";
            ss << desc;
#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32
            MessageBox(0, ss.str().c_str(), "Help", MB_OK | MB_TASKMODAL);
#else
            std::cout << ss.str() << "\n";
#endif
            return 0;
        }
        ODApplication od;
        od.startGame(options);
        if(ContentPackages::isStartRefused())
        {
            // The content packages are missing: tell the player and quit. A headless run (server, level test, raid
            // simulation) writes the message to the error output only.
            const std::string message = ContentPackages::getMissingContentMessage(
                ContentPackages::getMissingPackages());
            std::cerr << message << std::endl;
#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32
            const bool headless = (options.count("server") > 0) || (options.count("servercustom") > 0)
                || (options.count("serversave") > 0) || (options.count("run-level") > 0)
                || (options.count("raid-sim") > 0);
            if(!headless)
            {
                // The message is UTF-8 (it may be German), so the wide variant of the message box shows it right
                std::wstring wideMessage(message.size() + 1, L'\0');
                MultiByteToWideChar(CP_UTF8, 0, message.c_str(), -1, &wideMessage[0],
                    static_cast<int>(wideMessage.size()));
                MessageBoxW(0, wideMessage.c_str(), L"Moreya", MB_OK | MB_ICONERROR | MB_TASKMODAL);
            }
#endif
            return ContentPackages::MISSING_CONTENT_EXIT_CODE;
        }
    }
    catch (CEGUI::Exception& e)
    {
        if(RunLevelTest::isActive())
            return RunLevelTest::reportException(e.what());
#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32
        MessageBoxW(0, toWide(e.what()).c_str(), crashText("ui.crash.title", "An exception has occurred!").c_str(),
            MB_OK | MB_ICONERROR | MB_TASKMODAL);
#else
        std::cerr << "An exception has occurred: " << e.what();
#endif
    }
    catch (Ogre::Exception& e)
    {
        if(RunLevelTest::isActive())
            return RunLevelTest::reportException(e.what());
#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32
        MessageBoxW(0, toWide(e.what()).c_str(), crashText("ui.crash.title", "An exception has occurred!").c_str(),
            MB_OK | MB_ICONERROR | MB_TASKMODAL);
#else
        std::cerr << "An exception has occurred: " << e.what();
#endif
    }
    catch (...)
    {
        if(RunLevelTest::isActive())
            return RunLevelTest::reportException("unknown exception");
#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32
        MessageBoxW(0, crashText("ui.crash.unknown", "Unkown Exception").c_str(),
            crashText("ui.crash.unknown_title", "An unkownn exception has occurred!").c_str(),
            MB_OK | MB_ICONERROR | MB_TASKMODAL);
#else
        std::cerr << "An unkownn exception has occurred: " << std::endl;
#endif
    }

    // The raid simulation reports its own result
    if(RaidSimulation::isActive())
        return RaidSimulation::getExitCode();

    return RunLevelTest::getExitCode();
}
