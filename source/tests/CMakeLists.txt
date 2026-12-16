include(BoostTestTargets)

# SFML 3 is found through its CMake package, which only provides imported targets;
# the tests name the network and system libraries through SFML_LIBRARIES.
if(NOT SFML_LIBRARIES)
    set(SFML_LIBRARIES SFML::System SFML::Network)
endif()

# The aa-*/ab-* tests are integration tests: each test binary is a game client
# that expects a headless game server listening on localhost:32222 and hosting
# the multiplayer level named after the two-letter test prefix
# (levels/multiplayer/aa.level, ab.level, ...). The 00-* tests are plain unit
# tests and need no server.
# On Unix we wrap the integration tests in a launcher script that starts and
# stops that server, so they can be run through a plain `ctest` (or by running
# scripts/unix/run_unit_tests.sh from the build directory). On Windows, start the
# server of an integration test by hand (moreya.exe --server LL.level --port 32222)
# before running its boosttest-source_tests-LL-* executable.
if(UNIX)
    set(SERVER_LAUNCHER_AA LAUNCHER
        ${CMAKE_SOURCE_DIR}/scripts/unix/run_boost_test_with_server.sh
        $<TARGET_FILE:${PROJECT_BINARY_NAME}> aa.level)
    set(SERVER_LAUNCHER_AB LAUNCHER
        ${CMAKE_SOURCE_DIR}/scripts/unix/run_boost_test_with_server.sh
        $<TARGET_FILE:${PROJECT_BINARY_NAME}> ab.level)
else()
    set(SERVER_LAUNCHER_AA)
    set(SERVER_LAUNCHER_AB)
endif()

add_boost_test(00-Random
        SOURCES
        test_Random.cpp
        ${SRC}/utils/Random.h
        ${SRC}/utils/Random.cpp)

add_boost_test(00-AiLevels
        SOURCES
        test_AiLevels.cpp
        ${SRC}/ai/AiMath.h
        ${SRC}/ai/AiMath.cpp
        ${SRC}/ai/AiSaveFormat.h
        ${SRC}/ai/AiSaveFormat.cpp)

add_boost_test(00-SocialGenerator
        SOURCES
        test_SocialGenerator.cpp
        ${SRC}/social/CreatureProfile.h
        ${SRC}/social/SocialRng.h
        ${SRC}/social/SocialData.h
        ${SRC}/social/SocialData.cpp
        ${SRC}/social/SocialGenerator.h
        ${SRC}/social/SocialGenerator.cpp
        ${SRC}/utils/Translation.h
        ${SRC}/utils/Translation.cpp
        ${SRC}/utils/LogManager.cpp
        LIBRARIES
        ${OGRE_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE}
        Threads::Threads)

add_boost_test(00-SelectionSize
        SOURCES
        test_SelectionSize.cpp
        ${SRC}/utils/SelectionSize.h)

add_boost_test(00-EdgePlaces
        SOURCES
        test_EdgePlaces.cpp
        ${SRC}/utils/EdgePlaces.h)

add_boost_test(00-PointerMapping
        SOURCES
        test_PointerMapping.cpp
        ${SRC}/modes/PointerMapping.h)

add_boost_test(00-WheelAccumulator
        SOURCES
        test_WheelAccumulator.cpp
        ${SRC}/modes/WheelAccumulator.h)

# Language choice, text files and the English fallback of the texts (localization plan R1, R2)
add_boost_test(00-Translation
        SOURCES
        test_Translation.cpp
        ${SRC}/utils/Translation.h
        ${SRC}/utils/Translation.cpp
        ${SRC}/utils/LogManager.cpp
        LIBRARIES
        ${OGRE_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE}
        Threads::Threads)

add_boost_test(00-ItemTooltipPlacement
        SOURCES
        test_ItemTooltipPlacement.cpp
        ${SRC}/render/ItemTooltipPlacement.h)

add_boost_test(00-ItemValueLines
        SOURCES
        test_ItemValueLines.cpp
        ${SRC}/entities/ItemValueLines.h)

add_boost_test(00-PostLog
        SOURCES
        test_PostLog.cpp
        ${SRC}/social/SocialRng.h
        ${SRC}/social/PostLog.h
        ${SRC}/social/PostLog.cpp)

add_boost_test(00-ODPacket
        SOURCES
        test_ODPacket.cpp
        ${SRC}/network/ODPacket.h
        ${SRC}/network/ODPacket.cpp
        LIBRARIES
        ${SFML_LIBRARIES})

# Frame layout and decoder of the pipe protocol between the game and the relay helper; no dependencies.
add_boost_test(00-HelperPipeProtocol
        SOURCES
        test_HelperPipeProtocol.cpp
        ${SRC}/network/HelperPipeProtocol.h)

# TCP transport backend over the loopback interface, through the NetListener and NetConnection interfaces.
add_boost_test(00-NetTransport
        SOURCES
        test_NetTransport.cpp
        ${SRC}/network/HelperPipeProtocol.h
        ${SRC}/network/NetTransport.h
        ${SRC}/network/TcpNetTransport.h
        ${SRC}/network/TcpNetTransport.cpp
        ${SRC}/network/ODPacket.h
        ${SRC}/network/ODPacket.cpp
        LIBRARIES
        ${SFML_LIBRARIES})

# Test-only stand-in for the relay helper program: answers HelperPipeProtocol.h frames on its standard
# input and output with fixed values; no platform SDK.
add_executable(odp-fake-net-helper
        mocks/FakeNetHelper.cpp
        ${SRC}/network/HelperPipeProtocol.h)
target_include_directories(odp-fake-net-helper PRIVATE ${SRC})

# Game side of the helper relay (process, pipes, listener, connections) against the fake helper. The relay
# backend is compiled for this test only; the game build keeps the CMake option OD_NET_HELPER_RELAY off.
add_boost_test(00-HelperRelay
        SOURCES
        test_HelperRelay.cpp
        ${SRC}/network/HelperPipeProtocol.h
        ${SRC}/network/HelperRelayProcess.h
        ${SRC}/network/HelperRelayProcess.cpp
        ${SRC}/network/HelperRelayTransport.h
        ${SRC}/network/HelperRelayTransport.cpp
        ${SRC}/network/NetTransport.h
        ${SRC}/network/TcpNetTransport.h
        ${SRC}/network/TcpNetTransport.cpp
        ${SRC}/network/ODPacket.h
        ${SRC}/network/ODPacket.cpp
        ${SRC}/utils/Helper.cpp
        ${SRC}/render/FrameStatistics.cpp
        ${SRC}/utils/LogManager.cpp
        ${SRC}/utils/LogSinkConsole.cpp
        LIBRARIES
        ${OGRE_LIBRARIES}
        ${SFML_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE}
        Threads::Threads)
if(DEFINED 00-HelperRelay_TARGET_NAME)
    target_compile_definitions(${00-HelperRelay_TARGET_NAME} PRIVATE
        OD_NET_HELPER_RELAY
        OD_FAKE_NET_HELPER="$<TARGET_FILE:odp-fake-net-helper>")
    add_dependencies(${00-HelperRelay_TARGET_NAME} odp-fake-net-helper)
endif()

add_boost_test(00-ConsoleInterface
        SOURCES
        test_ConsoleInterface.cpp
        ${SRC}/modes/AbstractModeManager.h
        ${SRC}/modes/ConsoleInterface.h
        ${SRC}/modes/ConsoleInterface.cpp
        ${SRC}/modes/Command.h
        ${SRC}/modes/Command.cpp)

add_boost_test(00-Goal
        SOURCES
        test_Goal.cpp
        ${SRC}/goals/Goal.cpp
        ${SRC}/utils/Helper.cpp
        ${SRC}/render/FrameStatistics.cpp
        ${SRC}/utils/LogManager.cpp
        ${SRC}/utils/LogSinkConsole.cpp
        LIBRARIES
        ${OGRE_LIBRARIES}
        ${SFML_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE})

add_boost_test(00-CreatureRelationships
        SOURCES
        test_CreatureRelationships.cpp
        ${SRC}/game/CreatureRelationships.h
        ${SRC}/game/CreatureRelationships.cpp
        ${SRC}/utils/Helper.cpp
        ${SRC}/render/FrameStatistics.cpp
        ${SRC}/utils/LogManager.cpp
        ${SRC}/utils/LogSinkConsole.cpp
        LIBRARIES
        ${OGRE_LIBRARIES}
        ${SFML_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE})

add_boost_test(00-PortraitCatalog
        SOURCES
        test_PortraitCatalog.cpp
        ${SRC}/render/PortraitCatalog.cpp
        ${SRC}/render/DungeonbookAppearanceConfig.cpp)

add_boost_test(00-CreatureAppearance
        SOURCES
        test_CreatureAppearance.cpp
        ${SRC}/game/CreatureAppearance.cpp
        ${SRC}/render/PortraitCatalog.cpp
        ${SRC}/render/PortraitCatalogRegistry.cpp)

add_boost_test(00-DungeonbookQuirks
        SOURCES
        test_DungeonbookQuirks.cpp
        ${SRC}/render/DungeonbookQuirks.cpp
        ${SRC}/render/PortraitCatalog.cpp
        ${SRC}/game/CreatureAppearance.cpp
        ${SRC}/utils/Translation.h
        ${SRC}/utils/Translation.cpp
        ${SRC}/utils/LogManager.cpp
        LIBRARIES
        ${OGRE_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE}
        Threads::Threads)

add_boost_test(00-DungeonbookMultiplayer
        SOURCES
        test_DungeonbookMultiplayer.cpp
        ${SRC}/network/ODPacket.cpp
        ${SRC}/render/PortraitCatalog.cpp
        ${SRC}/render/DungeonbookQuirks.cpp
        ${SRC}/game/CreatureAppearance.cpp
        ${SRC}/utils/Translation.h
        ${SRC}/utils/Translation.cpp
        ${SRC}/utils/LogManager.cpp
        LIBRARIES
        ${SFML_LIBRARIES}
        ${OGRE_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE}
        Threads::Threads)

# The delivered sample portrait: in the public tree, else in a content package (the folder MOREYA_CONTENT_DIR of the
# cache or of the environment, else the packages folder of a Moreya-Content checkout next to the repository, like
# scripts/content_packages.py). Without the content the test is not built and is named as not checked.
set(OD_WHOLE_PORTRAIT_RELATIVE "materials/portraits/whole/Elf.mesh/01.jpg")
set(OD_WHOLE_PORTRAIT_SAMPLE_FILE "${CMAKE_SOURCE_DIR}/${OD_WHOLE_PORTRAIT_RELATIVE}")
if(NOT EXISTS "${OD_WHOLE_PORTRAIT_SAMPLE_FILE}")
    set(OD_TEST_CONTENT_DIR "${MOREYA_CONTENT_DIR}")
    if(NOT OD_TEST_CONTENT_DIR)
        set(OD_TEST_CONTENT_DIR "$ENV{MOREYA_CONTENT_DIR}")
    endif()
    if(NOT OD_TEST_CONTENT_DIR)
        get_filename_component(OD_TEST_CONTENT_DIR "${CMAKE_SOURCE_DIR}/../Moreya-Content/packages" ABSOLUTE)
    endif()
    file(GLOB OD_WHOLE_PORTRAIT_CANDIDATES "${OD_TEST_CONTENT_DIR}/*/${OD_WHOLE_PORTRAIT_RELATIVE}")
    list(SORT OD_WHOLE_PORTRAIT_CANDIDATES)
    list(LENGTH OD_WHOLE_PORTRAIT_CANDIDATES OD_WHOLE_PORTRAIT_COUNT)
    if(OD_WHOLE_PORTRAIT_COUNT GREATER 0)
        list(GET OD_WHOLE_PORTRAIT_CANDIDATES 0 OD_WHOLE_PORTRAIT_SAMPLE_FILE)
    endif()
endif()
if(EXISTS "${OD_WHOLE_PORTRAIT_SAMPLE_FILE}")
    add_boost_test(00-WholePortraitJpeg
            SOURCES
            test_WholePortraitJpeg.cpp
            LIBRARIES
            ${OGRE_LIBRARIES})
    if(DEFINED 00-WholePortraitJpeg_TARGET_NAME)
        target_compile_definitions(${00-WholePortraitJpeg_TARGET_NAME} PRIVATE
            OD_WHOLE_PORTRAIT_SAMPLE="${OD_WHOLE_PORTRAIT_SAMPLE_FILE}")
    endif()
else()
    message(STATUS "00-WholePortraitJpeg: content not present, not checked: ${OD_WHOLE_PORTRAIT_RELATIVE}")
endif()

add_boost_test(00-RelationshipHooks
        SOURCES
        test_RelationshipHooks.cpp
        ${SRC}/game/CreatureRelationships.h
        ${SRC}/game/CreatureRelationships.cpp
        ${SRC}/network/ODPacket.h
        ${SRC}/network/ODPacket.cpp
        ${SRC}/network/RelationshipPacket.h
        ${SRC}/utils/Helper.cpp
        ${SRC}/render/FrameStatistics.cpp
        ${SRC}/utils/LogManager.cpp
        ${SRC}/utils/LogSinkConsole.cpp
        LIBRARIES
        ${OGRE_LIBRARIES}
        ${SFML_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE})

add_boost_test(00-LevelScript
        SOURCES
        test_LevelScript.cpp
        ${SRC}/gamemap/LevelScript.h
        ${SRC}/gamemap/LevelScript.cpp)

add_boost_test(00-CreatureSkillTreeView
        SOURCES
        test_CreatureSkillTreeView.cpp
        ${SRC}/creatureskill/CreatureSkillTreeView.h
        ${SRC}/creatureskill/CreatureSkillTreeView.cpp
        ${SRC}/creatureskill/CreatureSkillTree.cpp
        ${SRC}/utils/Translation.cpp
        ${SRC}/tests/mocks/ConfigManagerSingleton.cpp
        ${SRC}/utils/Helper.cpp
        ${SRC}/render/FrameStatistics.cpp
        ${SRC}/utils/LogManager.cpp
        ${SRC}/utils/LogSinkConsole.cpp
        LIBRARIES
        ${SFML_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE}
        ${OGRE_LIBRARIES})

add_boost_test(00-Campaign
        SOURCES
        test_Campaign.cpp
        EnglishTestTexts.h
        ${SRC}/game/Campaign.h
        ${SRC}/game/Campaign.cpp
        ${SRC}/game/CampaignWorld.cpp
        ${SRC}/utils/Translation.cpp
        ${SRC}/utils/LogManager.cpp
        LIBRARIES
        ${OGRE_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE}
        Threads::Threads)

add_boost_test(00-CampaignLevels
        SOURCES
        test_CampaignLevels.cpp
        EnglishTestTexts.h
        ${SRC}/game/Campaign.h
        ${SRC}/game/Campaign.cpp
        ${SRC}/game/CampaignWorld.cpp
        ${SRC}/utils/Translation.cpp
        ${SRC}/utils/LogManager.cpp
        LIBRARIES
        ${OGRE_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE}
        Threads::Threads)

add_boost_test(00-HandLimitRules
        SOURCES
        test_HandLimitRules.cpp
        ${SRC}/game/HandLimitRules.h
        ${SRC}/game/HandLimitRules.cpp
        ${SRC}/utils/Translation.h
        ${SRC}/utils/Translation.cpp
        ${SRC}/utils/LogManager.cpp
        LIBRARIES
        ${OGRE_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE}
        Threads::Threads)

# Creature limit, research level cap and random loot bags of a campaign level, and the targets of unowned traps
add_boost_test(00-CampaignLevelRules
        SOURCES
        test_CampaignLevelRules.cpp
        ${SRC}/game/CampaignLevelRules.h
        ${SRC}/game/CampaignLevelRules.cpp
        ${SRC}/traps/TrapTargetRules.h)

# The old locked doors of no keeper (campaign levels): they hold back the keepers' creatures until they are broken
add_boost_test(00-TrapTargetRules
        SOURCES
        test_TrapTargetRules.cpp
        ${SRC}/traps/TrapTargetRules.h)

# Recording families of the campaign story, end, tutorial and hint texts
add_boost_test(00-CampaignVoice
        SOURCES
        test_CampaignVoice.cpp
        ${SRC}/sound/CampaignVoice.h
        ${SRC}/sound/CampaignVoice.cpp)

# Chests of a level opened at the Workshop: the tools Rare and Epic chests need and the roll for the level's creatures
add_boost_test(00-ChestRules
        SOURCES
        test_ChestRules.cpp
        ${SRC}/giftboxes/ChestRules.h
        ${SRC}/giftboxes/ChestRules.cpp
        ${SRC}/game/CampaignLevelRules.h
        ${SRC}/game/CampaignLevelRules.cpp)

# Herb bundles raid members steal, drop when they fall and carry off through the gate
add_boost_test(00-RaidHerbLoot
        SOURCES
        test_RaidHerbLoot.cpp
        ${SRC}/game/RaidHerbLoot.h
        ${SRC}/game/RaidHerbLoot.cpp)

# Ectoplasm raid members steal, drop when they fall and carry off through the gate (wing 3)
add_boost_test(00-RaidEctoplasmLoot
        SOURCES
        test_RaidEctoplasmLoot.cpp
        ${SRC}/game/RaidEctoplasmLoot.h
        ${SRC}/game/RaidEctoplasmLoot.cpp)

# The boss of a keeper in its boss room: confinement, ability costs and cone, health shown in place of the heart, the
# heart falling with the last boss and the plain attacks left to a silenced creature; the heart that shares one pool of
# health with the boss of wing 3 and his abilities
add_boost_test(00-BossRules
        SOURCES
        test_BossRules.cpp
        ${SRC}/game/BossRules.h
        ${SRC}/game/BossRules.cpp)

add_boost_test(00-PossessionBarRules
        SOURCES
        test_PossessionBarRules.cpp
        ${SRC}/modes/PossessionBarRules.h
        ${SRC}/modes/PossessionBarRules.cpp)

add_boost_test(00-ServerGuards
        SOURCES
        test_ServerGuards.cpp
        ${SRC}/network/ServerGuards.h
        ${SRC}/network/ODPacket.cpp
        LIBRARIES
        ${SFML_LIBRARIES})

add_boost_test(00-WorkerDigOrder
        SOURCES
        test_WorkerDigOrder.cpp
        ${SRC}/game/WorkerDigOrder.h)

add_boost_test(00-Pathfinding
        SOURCES
        test_Pathfinding.cpp)

add_boost_test(00-DungeonHeartTier
        SOURCES
        test_DungeonHeartTier.cpp
        ${SRC}/rooms/HeartHealthTier.h
        ${SRC}/rooms/HeartHealthTier.cpp)

add_boost_test(00-HatcheryCycle
        SOURCES
        test_HatcheryCycle.cpp
        ${SRC}/rooms/HatcheryCycle.h
        ${SRC}/rooms/HatcheryCycle.cpp
        ${SRC}/rooms/HatcheryNestField.h
        ${SRC}/rooms/HatcheryRooster.h
        ${SRC}/rooms/HatcheryRooster.cpp
        ${SRC}/tests/mocks/ConfigManagerRoomDefaults.cpp
        LIBRARIES
        ${OGRE_LIBRARIES})

add_boost_test(00-WallTorches
        SOURCES
        test_WallTorches.cpp
        ${SRC}/rooms/WallTorches.h
        ${SRC}/rooms/WallTorches.cpp)

add_boost_test(00-WallCorners
        SOURCES
        test_WallCorners.cpp
        ${SRC}/gamemap/WallCorners.h
        ${SRC}/gamemap/WallCorners.cpp)

add_boost_test(00-LevelPreview
        SOURCES
        test_LevelPreview.cpp
        ${SRC}/gamemap/LevelPreview.h
        ${SRC}/gamemap/LevelPreview.cpp
        ${SRC}/gamemap/MiniMapColours.h
        ${SRC}/gamemap/MiniMapColours.cpp
        LIBRARIES
        ${OGRE_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE})
if(DEFINED 00-LevelPreview_TARGET_NAME)
    target_compile_definitions(${00-LevelPreview_TARGET_NAME} PRIVATE
        OD_LEVELS_DIR="${CMAKE_SOURCE_DIR}/levels")
endif()

# The protection of the shipped levels, as a release build and with the developer option; both use the checksums
# generated for the game (OD_LEVEL_CHECKSUMS_SOURCE of the main CMakeLists.txt)
add_boost_test(00-OfficialLevels
        SOURCES
        test_OfficialLevels.cpp
        ${SRC}/gamemap/OfficialLevels.h
        ${SRC}/gamemap/OfficialLevels.cpp
        ${SRC}/gamemap/OfficialLevelChecksums.h
        ${OD_LEVEL_CHECKSUMS_SOURCE}
        LIBRARIES
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE})
if(DEFINED 00-OfficialLevels_TARGET_NAME)
    target_compile_definitions(${00-OfficialLevels_TARGET_NAME} PRIVATE
        OD_LEVELS_DIR="${CMAKE_SOURCE_DIR}/levels")
    add_dependencies(${00-OfficialLevels_TARGET_NAME} od_official_level_checksums)
endif()

add_boost_test(00-OfficialLevelsDeveloper
        SOURCES
        test_OfficialLevels.cpp
        ${SRC}/gamemap/OfficialLevels.h
        ${SRC}/gamemap/OfficialLevels.cpp
        ${SRC}/gamemap/OfficialLevelChecksums.h
        ${OD_LEVEL_CHECKSUMS_SOURCE}
        LIBRARIES
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE})
if(DEFINED 00-OfficialLevelsDeveloper_TARGET_NAME)
    target_compile_definitions(${00-OfficialLevelsDeveloper_TARGET_NAME} PRIVATE
        OD_LEVELS_DIR="${CMAKE_SOURCE_DIR}/levels" OD_DEVELOPER_MODE)
    add_dependencies(${00-OfficialLevelsDeveloper_TARGET_NAME} od_official_level_checksums)
endif()

add_boost_test(aa-LaunchGame
        ${SERVER_LAUNCHER_AA}
        SOURCES
        ${SRC}/tests/mocks/ODClientTest.cpp
        ${SRC}/tests/mocks/ConfigManagerRoomDefaults.cpp
        ${SRC}/game/SeatData.cpp
        ${SRC}/game/SkillType.cpp
        ${SRC}/utils/Translation.cpp
        ${SRC}/network/ClientNotification.cpp
        ${SRC}/network/NetTransport.cpp
        ${SRC}/network/ODPacket.cpp
        ${SRC}/network/ODSocketClient.cpp
        ${SRC}/network/ODSocketServer.cpp
        ${SRC}/network/ServerMode.cpp
        ${SRC}/network/ServerNotification.cpp
        ${SRC}/network/TcpNetTransport.cpp
        ${SRC}/utils/Helper.cpp
        ${SRC}/utils/NameAliases.cpp
        ${SRC}/render/FrameStatistics.cpp
        ${SRC}/utils/LogManager.cpp
        ${SRC}/utils/LogSinkConsole.cpp
        test_LaunchGame.cpp
        LIBRARIES
        ${SFML_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE}
        ${OGRE_LIBRARIES})

add_boost_test(aa-TestCreatures
        ${SERVER_LAUNCHER_AA}
        SOURCES
        ${SRC}/tests/mocks/ODClientTest.cpp
        ${SRC}/tests/mocks/ConfigManagerRoomDefaults.cpp
        ${SRC}/game/SeatData.cpp
        ${SRC}/game/SkillType.cpp
        ${SRC}/utils/Translation.cpp
        ${SRC}/network/ClientNotification.cpp
        ${SRC}/network/NetTransport.cpp
        ${SRC}/network/ODPacket.cpp
        ${SRC}/network/ODSocketClient.cpp
        ${SRC}/network/ODSocketServer.cpp
        ${SRC}/network/ServerMode.cpp
        ${SRC}/network/ServerNotification.cpp
        ${SRC}/network/TcpNetTransport.cpp
        ${SRC}/utils/Helper.cpp
        ${SRC}/utils/NameAliases.cpp
        ${SRC}/render/FrameStatistics.cpp
        ${SRC}/utils/LogManager.cpp
        ${SRC}/utils/LogSinkConsole.cpp
        test_Creatures.cpp
        LIBRARIES
        ${SFML_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE}
        ${OGRE_LIBRARIES})

add_boost_test(aa-TestRooms
        ${SERVER_LAUNCHER_AA}
        SOURCES
        ${SRC}/tests/mocks/ODClientTest.cpp
        ${SRC}/tests/mocks/ConfigManagerRoomDefaults.cpp
        ${SRC}/game/SeatData.cpp
        ${SRC}/game/SkillType.cpp
        ${SRC}/utils/Translation.cpp
        ${SRC}/network/ClientNotification.cpp
        ${SRC}/network/NetTransport.cpp
        ${SRC}/network/ODPacket.cpp
        ${SRC}/network/ODSocketClient.cpp
        ${SRC}/network/ODSocketServer.cpp
        ${SRC}/network/ServerMode.cpp
        ${SRC}/network/ServerNotification.cpp
        ${SRC}/network/TcpNetTransport.cpp
        ${SRC}/rooms/RoomType.cpp
        ${SRC}/utils/Helper.cpp
        ${SRC}/utils/NameAliases.cpp
        ${SRC}/render/FrameStatistics.cpp
        ${SRC}/utils/LogManager.cpp
        ${SRC}/utils/LogSinkConsole.cpp
        test_Rooms.cpp
        LIBRARIES
        ${SFML_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE}
        ${OGRE_LIBRARIES})

add_boost_test(aa-TestRoomSplit
        ${SERVER_LAUNCHER_AA}
        SOURCES
        ${SRC}/tests/mocks/ODClientTest.cpp
        ${SRC}/tests/mocks/ConfigManagerRoomDefaults.cpp
        ${SRC}/game/SeatData.cpp
        ${SRC}/game/SkillType.cpp
        ${SRC}/utils/Translation.cpp
        ${SRC}/network/ClientNotification.cpp
        ${SRC}/network/NetTransport.cpp
        ${SRC}/network/ODPacket.cpp
        ${SRC}/network/ODSocketClient.cpp
        ${SRC}/network/ODSocketServer.cpp
        ${SRC}/network/ServerMode.cpp
        ${SRC}/network/ServerNotification.cpp
        ${SRC}/network/TcpNetTransport.cpp
        ${SRC}/rooms/RoomType.cpp
        ${SRC}/utils/Helper.cpp
        ${SRC}/utils/NameAliases.cpp
        ${SRC}/render/FrameStatistics.cpp
        ${SRC}/utils/LogManager.cpp
        ${SRC}/utils/LogSinkConsole.cpp
        test_RoomSplit.cpp
        LIBRARIES
        ${SFML_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE}
        ${OGRE_LIBRARIES})

add_boost_test(ab-TestTraps
        ${SERVER_LAUNCHER_AB}
        SOURCES
        ${SRC}/tests/mocks/ODClientTest.cpp
        ${SRC}/tests/mocks/ConfigManagerRoomDefaults.cpp
        ${SRC}/game/SeatData.cpp
        ${SRC}/game/SkillType.cpp
        ${SRC}/utils/Translation.cpp
        ${SRC}/network/ClientNotification.cpp
        ${SRC}/network/NetTransport.cpp
        ${SRC}/network/ODPacket.cpp
        ${SRC}/network/ODSocketClient.cpp
        ${SRC}/network/ODSocketServer.cpp
        ${SRC}/network/ServerMode.cpp
        ${SRC}/network/ServerNotification.cpp
        ${SRC}/network/TcpNetTransport.cpp
        ${SRC}/rooms/RoomType.cpp
        ${SRC}/utils/Helper.cpp
        ${SRC}/utils/NameAliases.cpp
        ${SRC}/render/FrameStatistics.cpp
        ${SRC}/utils/LogManager.cpp
        ${SRC}/utils/LogSinkConsole.cpp
        test_Traps.cpp
        LIBRARIES
        ${SFML_LIBRARIES}
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE}
        ${OGRE_LIBRARIES})


if(UNIX)
    # The integration tests all use the same server port: prevent ctest from
    # running two of them concurrently (e.g. with ctest -j).
    set_tests_properties(
        aa-LaunchGame-boost_test
        aa-TestCreatures-boost_test
        aa-TestRooms-boost_test
        aa-TestRoomSplit-boost_test
        ab-TestTraps-boost_test
        PROPERTIES RESOURCE_LOCK od-test-server)
endif()

# Keeper lines without constant talk and the warning before the Moreya gate opens
add_boost_test(00-KeeperLines
        SOURCES
        test_KeeperLines.cpp
        ${SRC}/sound/KeeperLines.h
        ${SRC}/sound/KeeperLines.cpp
        ${SRC}/game/RaidRules.h
        ${SRC}/game/RaidRules.cpp
        LIBRARIES
        Threads::Threads)

# Volume groups of the audio settings: every sound family goes by exactly one slider
add_boost_test(00-SoundVolumes
        SOURCES
        test_SoundVolumes.cpp
        ${SRC}/sound/SoundVolumes.h
        ${SRC}/sound/SoundVolumes.cpp
        ${SRC}/sound/KeeperLines.h
        ${SRC}/sound/KeeperLines.cpp
        LIBRARIES
        Threads::Threads)

# Voice lines of the chosen language with the English fallback (localization plan R9)
add_boost_test(00-VoiceLanguage
        SOURCES
        test_VoiceLanguage.cpp
        ${SRC}/sound/VoiceLanguage.h
        ${SRC}/sound/VoiceLanguage.cpp
        LIBRARIES
        ${Boost_FILESYSTEM_LIBRARY_RELEASE}
        ${Boost_SYSTEM_LIBRARY_RELEASE}
        Threads::Threads)
