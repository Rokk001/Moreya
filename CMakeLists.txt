cmake_minimum_required(VERSION 3.13)

##################################
#### Project settings ############
##################################

project(opendungeons-plus)

# Name of the CMake target (stays the project name; scripts build it with --target opendungeons-plus)
if(WIN32)
    set(PROJECT_BINARY_NAME "opendungeons-plus")
else()
    set(PROJECT_BINARY_NAME "opendungeons-plus")
endif()
# Name of the game executable (moreya.exe on Windows, moreya on Linux) and of the installed
# data, config and documentation folders, the desktop entry, the manual page and the icons.
set(OD_EXECUTABLE_NAME "moreya")

# Project version
set(OD_MAJOR_VERSION 0)
set(OD_MINOR_VERSION 7)
set(OD_PATCH_LEVEL   4)

# Fourth version digit: the integrator passes the next running number (-DOD_BUILD_NUMBER=N)
# for release builds that are pushed and deployed; branch and test builds keep 0.
set(OD_BUILD_NUMBER 0 CACHE STRING "Fourth version digit (running build number)")
set(OD_VERSION "${OD_MAJOR_VERSION}.${OD_MINOR_VERSION}.${OD_PATCH_LEVEL}.${OD_BUILD_NUMBER}")

# Set the project version ready to be used in the code.
if(NOT MSVC)
    add_definitions(-DOD_VERSION="${OD_VERSION}")
endif()

# Set the data path depending on the platform
if(WIN32)
    set(OD_DATA_PATH ".")
    set(OD_PLUGINS_CFG_PATH ".")
    set(OD_BIN_PATH ${CMAKE_INSTALL_PREFIX})
else()
    # Set binary and data install locations if we want to use the installer
    set(OD_BIN_PATH ${CMAKE_INSTALL_PREFIX}/games CACHE PATH "Absolute path to the game binary directory")
    set(OD_DATA_PATH ${CMAKE_INSTALL_PREFIX}/share/games/${OD_EXECUTABLE_NAME} CACHE PATH "Absolute path to the game data directory") 
    set(OD_SHARE_PATH ${CMAKE_INSTALL_PREFIX}/share CACHE PATH "Absolute path to the shared data directory (desktop file, icons, etc.)")
    set(OD_MAN_PATH ${OD_SHARE_PATH}/man CACHE PATH "Absolute path to the manpages directory")
    # Set the plugins.cfg file path to a common but architecture-dependent location.
    # Because the plugins.cfg Ogre plugins path path may vary depending on the architecture used.
    set(OD_PLUGINS_CFG_PATH /etc/${OD_EXECUTABLE_NAME} CACHE PATH "Absolute path to the Ogre plugins.cfg file")
    
endif()

if(NOT MSVC)
    # Set the data paths
    add_definitions(-DOD_DATA_PATH="${OD_DATA_PATH}")
    add_definitions(-DOD_PLUGINS_CFG_PATH="${OD_PLUGINS_CFG_PATH}")
endif()

# Where we want the binary
set(EXECUTABLE_OUTPUT_PATH ${PROJECT_BINARY_DIR})

# Compilation options
option(OD_ENABLE_WARNINGS "Compile the game with all standard warnings enabled" ON)
option(OD_TREAT_WARNINGS_AS_ERRORS "Treat any warning seen while compiling as errors." ON)
option(OD_USE_SFML_WINDOW "Use SFML for window and input handling" OFF)
# Lobby multiplayer through a separate helper process (the design document NETWORK-TRANSPORT.md of the content repository); off by default
option(OD_NET_HELPER_RELAY "Build the lobby and relay transport through a separate helper process" OFF)
# Map development builds: a changed shipped level still loads outside of multiplayer; off for every release build
option(OD_DEVELOPER_MODE "Load changed shipped levels outside of multiplayer (map development builds only)" OFF)

# enable/disable unit tests
option(OD_BUILD_TESTING "Compile unit tests (to enable unit tests both this and BUILD_TESTING has to be on." OFF)

if(OD_BUILD_TESTING)
    include(CTest)
endif()

##################################
#### Useful variables ############
##################################

#project paths
set(SRC "${CMAKE_SOURCE_DIR}/source")

#cmake paths
set(CMAKE_CONFIG_DIR "${CMAKE_SOURCE_DIR}/cmake/config")
set(CMAKE_MODULE_PATH
    ${CMAKE_MODULE_PATH}
    ${CMAKE_SOURCE_DIR}/cmake/modules
    ${CMAKE_SOURCE_DIR}/cmake/modules/BoostTestTargets
)

if(NOT CMAKE_BUILD_TYPE)
    message(STATUS "CMake build type is not set, defaulting to 'RelWithDebInfo'")
    set(CMAKE_BUILD_TYPE "RelWithDebInfo")
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
# For MSVC builds, the debug flags is added below.
    add_definitions("-DOD_DEBUG")
endif()

# From Boost cmake file

# We want to differentiate MinGW64 and MinGW32
if(WIN32 AND MINGW)
    exec_program(${CMAKE_CXX_COMPILER} ARGS ${CMAKE_CXX_COMPILER_ARG1} -dumpversion OUTPUT_VARIABLE OD_MINGW_COMPILER_VERSION)
    string(REGEX REPLACE "([0-9])\\.([0-9])(\\.[0-9])?" "\\1\\2" OD_MINGW_COMPILER_VERSION ${OD_MINGW_COMPILER_VERSION})
    message(STATUS "OD_MINGW_COMPILER_VERSION: ${OD_MINGW_COMPILER_VERSION}")
endif()

## We check for dependencies
set(OD_DEPENDENCIES_DIR "$ENV{OD_DEPS}" CACHE PATH "Path to prebuilt OD dependencies")
if(OD_DEPENDENCIES_DIR)
    if(WIN32 AND MINGW)
        set(OD_ARCH_SUFIX "/mingw${OD_MINGW_COMPILER_VERSION}")
    elseif(WIN32 AND MSVC)
        set(OD_ARCH_SUFIX "/msvc")
    else()
        set(OD_ARCH_SUFIX "")
    endif()
    set(OD_DEP_SEARCH_PATH
    # Boost binaries contains compiler name. They can be put in the same directory
        ${OD_DEPENDENCIES_DIR}/boost
        ${OD_DEPENDENCIES_DIR}/stage/lib
        ${OD_DEPENDENCIES_DIR}/cegui/include/cegui-0
        ${OD_DEPENDENCIES_DIR}/cegui/lib${OD_ARCH_SUFIX}
        ${OD_DEPENDENCIES_DIR}/ogresdk/include
        ${OD_DEPENDENCIES_DIR}/ogresdk/lib${OD_ARCH_SUFIX}
        ${OD_DEPENDENCIES_DIR}/sfml/include
        ${OD_DEPENDENCIES_DIR}/sfml/lib${OD_ARCH_SUFIX}
        )

    # hints to the find_package calls
    set(CMAKE_PREFIX_PATH ${OD_DEP_SEARCH_PATH} ${CMAKE_PREFIX_PATH})

    message(STATUS "Search path dependencies: ${OD_DEP_SEARCH_PATH}")
endif()

##################################
#### ExplicitCompilerFlags #######
##################################

# TODO: Use add_compiler_options instead of setting CMAKE_CXX_FLAGS

# CMAKE_CXX_FLAGS are meant to be defined using these two public strings
# This makes it possible to have them explicitly displayed in CMake GUI
# CMAKE_CXX_FLAGS can still be used to override our default defintions
set(OD_OPT_FLAGS CACHE STRING "Optimization and optional compilation flags")

# The project is built as C++17 (required by SFML 3)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    # Optimisation flags can be added if deemed useful
else()
    include(CheckCXXCompilerFlag)
    if(OD_ENABLE_WARNINGS)
        # Help getting compilation warnings
        set(OD_OPT_FLAGS "${OD_OPT_FLAGS} -Wall -Wcast-align -Wcast-qual -Wctor-dtor-privacy -Wdisabled-optimization -Wold-style-cast")
        set(OD_OPT_FLAGS "${OD_OPT_FLAGS} -Woverloaded-virtual -Wredundant-decls -Winvalid-pch")
        set(OD_OPT_FLAGS "${OD_OPT_FLAGS} -Wswitch-default -Wstack-protector")
        if (NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
          set(OD_OPT_FLAGS "${OD_OPT_FLAGS} -Wstrict-null-sentinel")
        endif()
        #for later https://stackoverflow.com/questions/5088460/flags-to-enable-thorough-and-verbose-g-warnings/9862800#9862800:
        #set(OD_OPT_FLAGS "${OD_OPT_FLAGS} -pedantic -Wextra -Wcast-align -Wcast-qual -Wctor-dtor-privacy -Wdisabled-optimization ")
        #set(OD_OPT_FLAGS "${OD_OPT_FLAGS} -Wformat=2 -Winit-self -Wlogical-op -Wmissing-declarations -Wmissing-include-dirs -Wnoexcept")
        #set(OD_OPT_FLAGS "${OD_OPT_FLAGS} -Wold-style-cast -Woverloaded-virtual -Wredundant-decls -Wshadow -Wsign-conversion -Wsign-promo")
        #set(OD_OPT_FLAGS "${OD_OPT_FLAGS} -Wstrict-null-sentinel -Wstrict-overflow=5 -Wswitch-default -Wundef -Wno-unused")
        #set(OD_OPT_FLAGS "${OD_OPT_FLAGS} -Winline -Winvalid-pch -Wswitch-enum -Wzero-as-null-pointer-constant -Wuseless-cast")
        #set(OD_OPT_FLAGS "${OD_OPT_FLAGS} -Weffc++")
    endif()
    if(MINGW)
        # Disable some warnings on MinGW
        if(OD_ENABLE_WARNINGS)
            set(OD_OPT_FLAGS "${OD_OPT_FLAGS} -Wno-unused-local-typedefs -Wno-format")
        endif()

        # This includes enough debug information to get something useful
        # from Dr. Mingw while keeping binary size down. Almost useless
        # with gdb, though.
        set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "-O2 -ggdb0 -gstabs2")
    endif()
endif()

# Set compiler options in MSVC
if(WIN32 AND MSVC)
    #Set some extra compiler flags
    #TODO - investigate if these are what they should be
    set(PLATFORM_C_FLAGS "/W3 /DWIN32 /D_WINDOWS /Gm- /Gy /fp:fast /EHsc")
    set(PLATFORM_C_FLAGS_DEBUG "/W3 /MDd /Od /Gm- /Gy /fp:fast /ZI /DOD_DEBUG" )

    # Set the application version
    add_definitions(/DOD_VERSION="${OD_VERSION}")

    # Set the data paths
    add_definitions(/DOD_DATA_PATH="${OD_DATA_PATH}")
    add_definitions(/DOD_PLUGINS_CFG_PATH="${OD_PLUGINS_CFG_PATH}")

    set(CMAKE_CXX_FLAGS "${PLATFORM_C_FLAGS}")
    set(CMAKE_CXX_FLAGS_RELEASE "/MD /O2 /Zi")
    set(CMAKE_CXX_FLAGS_DEBUG "${PLATFORM_C_FLAGS_DEBUG}")
endif()

if(WIN32)
    #Tell OIS we are linking dynamically for dllexport/dllimport attributes.
    #TODO: Find out if this is needed.
    add_definitions(-DOIS_DYNAMIC_LIB)
endif()

if(OD_USE_SFML_WINDOW)
    add_definitions(-DOD_USE_SFML_WINDOW)
endif()

set(CMAKE_CXX_FLAGS "${OD_OPT_FLAGS} ${CMAKE_CXX_FLAGS}")
message(STATUS "CMake CXX Flags: " ${CMAKE_CXX_FLAGS})

set(EXTRA_LIBRARIES "")

if(CMAKE_SYSTEM_NAME MATCHES "BSD")
    find_path(EXECINFO_INC execinfo.h)
    find_library(EXECINFO_LIB execinfo)
    if (NOT EXECINFO_INC OR NOT EXECINFO_LIB)
        message(FATAL_ERROR "Needs execinfo library for backtrace")
    endif()

    include_directories(${EXECINFO_LIB})
    set(EXTRA_LIBRARIES ${EXECINFO_LIB})
endif()

##################################
#### Source files (.cpp) #########
##################################

#Add new .cpp files here so that they get compiled
set(OD_SOURCEFILES

    #OpenDungeons sources
    ${SRC}/ai/AIFactory.cpp
    ${SRC}/ai/AiKnowledge.cpp
    ${SRC}/ai/AiWar.cpp
    ${SRC}/ai/AiMath.cpp
    ${SRC}/ai/AiMind.cpp
    ${SRC}/ai/AiMath.h
    ${SRC}/ai/AiEvents.h
    ${SRC}/ai/AiEvents.cpp
    ${SRC}/ai/AiActions.cpp
    ${SRC}/ai/AiItems.cpp
    ${SRC}/ai/AiItems.h
    ${SRC}/ai/AiCare.cpp
    ${SRC}/ai/AiCare.h
    ${SRC}/ai/AiPrison.cpp
    ${SRC}/ai/AiPrison.h
    ${SRC}/ai/AiActions.h
    ${SRC}/ai/AiMind.h
    ${SRC}/ai/AiSpells.cpp
    ${SRC}/ai/AiSpells.h
    ${SRC}/ai/AiTraps.cpp
    ${SRC}/ai/AiTraps.h
    ${SRC}/ai/AIManager.cpp
    ${SRC}/ai/BaseAI.cpp
    ${SRC}/ai/AiSaveFormat.h
    ${SRC}/ai/AiSaveFormat.cpp
    ${SRC}/ai/AiEconomy.cpp
    ${SRC}/ai/AiRooms.cpp
    ${SRC}/ai/AiResearch.cpp
    ${SRC}/ai/KeeperAI.cpp
    ${SRC}/ai/KeeperAIType.cpp

    ${SRC}/camera/CameraManager.cpp
    ${SRC}/camera/HermiteCatmullSpline.cpp
    ${SRC}/camera/CullingManager.cpp
    ${SRC}/camera/CullingVectorManager.cpp
    ${SRC}/camera/SlopeWalk.cpp

    ${SRC}/creatureaction/CreatureAction.cpp
    ${SRC}/creatureaction/CreatureActionBuyItem.cpp
    ${SRC}/creatureaction/CreatureActionSellItem.cpp
    ${SRC}/creatureaction/CreatureActionCarryEntity.cpp
    ${SRC}/creatureaction/CreatureActionClaimGroundTile.cpp
    ${SRC}/creatureaction/CreatureActionClaimWallTile.cpp
    ${SRC}/creatureaction/CreatureActionCleanTile.cpp
    ${SRC}/creatureaction/CreatureActionDigTile.cpp
    ${SRC}/creatureaction/CreatureActionEatChicken.cpp
    ${SRC}/creatureaction/CreatureActionFight.cpp
    ${SRC}/creatureaction/CreatureActionFightFriendly.cpp
    ${SRC}/creatureaction/CreatureActionFindHome.cpp
    ${SRC}/creatureaction/CreatureActionFlee.cpp
    ${SRC}/creatureaction/CreatureActionGetFee.cpp
    ${SRC}/creatureaction/CreatureActionGoCallToWar.cpp
    ${SRC}/creatureaction/CreatureActionGoDefendHeart.cpp
    ${SRC}/creatureaction/CreatureActionGroupFollow.cpp
    ${SRC}/creatureaction/CreatureActionGroupRetreat.cpp
    ${SRC}/creatureaction/CreatureActionWatchBanner.cpp
    ${SRC}/creatureaction/CreatureActionGrabEntity.cpp
    ${SRC}/creatureaction/CreatureActionLeaveDungeon.cpp
    ${SRC}/creatureaction/CreatureActionParkToTile.cpp
    ${SRC}/creatureaction/CreatureActionRampage.cpp
    ${SRC}/creatureaction/CreatureActionReloadTrap.cpp
    ${SRC}/creatureaction/CreatureActionSearchDirtToClean.cpp
    ${SRC}/creatureaction/CreatureActionSearchDrink.cpp
    ${SRC}/creatureaction/CreatureActionSearchSpa.cpp
    ${SRC}/creatureaction/CreatureActionSearchEntityToCarry.cpp
    ${SRC}/creatureaction/CreatureActionSearchFood.cpp
    ${SRC}/creatureaction/CreatureActionSearchInfirmary.cpp
    ${SRC}/creatureaction/CreatureActionSearchGroundTileToClaim.cpp
    ${SRC}/creatureaction/CreatureActionSearchJob.cpp
    ${SRC}/creatureaction/CreatureActionSearchTileToDig.cpp
    ${SRC}/creatureaction/CreatureActionSearchToilet.cpp
    ${SRC}/creatureaction/CreatureActionSearchWallTileToClaim.cpp
    ${SRC}/creatureaction/CreatureActionSleep.cpp
    ${SRC}/creatureaction/CreatureActionInfirmaryRest.cpp
    ${SRC}/creatureaction/CreatureActionStealFreeGold.cpp
    ${SRC}/creatureaction/CreatureActionPickupItem.cpp
    ${SRC}/creatureaction/CreatureActionTunnel.cpp
    ${SRC}/creatureaction/CreatureActionUseRoom.cpp
    ${SRC}/creatureaction/CreatureActionUseToilet.cpp
    ${SRC}/creatureaction/CreatureActionVomit.cpp
    ${SRC}/creatureaction/CreatureActionWalkToTile.cpp
    ${SRC}/creatureaction/CreatureActionPossessed.cpp

    ${SRC}/creaturebehaviour/CreatureBehaviour.cpp
    ${SRC}/creaturebehaviour/CreatureBehaviourAttackEnemy.cpp
    ${SRC}/creaturebehaviour/CreatureBehaviourEngageNaturalEnemy.cpp
    ${SRC}/creaturebehaviour/CreatureBehaviourFleeWhenOutmatched.cpp
    ${SRC}/creaturebehaviour/CreatureBehaviourFleeWhenWeak.cpp
    ${SRC}/creaturebehaviour/CreatureBehaviourLeaveDungeonWhenFurious.cpp
    ${SRC}/creaturebehaviour/CreatureBehaviourManager.cpp

    ${SRC}/creatureeffect/CreatureEffect.cpp
    ${SRC}/creatureeffect/CreatureEffectDefense.cpp
    ${SRC}/creatureeffect/CreatureEffectDigTile.cpp
    ${SRC}/creatureeffect/CreatureEffectExplosion.cpp
    ${SRC}/creatureeffect/CreatureEffectHeal.cpp
    ${SRC}/creatureeffect/CreatureEffectManager.cpp
    ${SRC}/creatureeffect/CreatureEffectSlap.cpp
    ${SRC}/creatureeffect/CreatureEffectSpeedChange.cpp
    ${SRC}/creatureeffect/CreatureEffectDefector.cpp
    ${SRC}/creatureeffect/CreatureEffectHexenHen.cpp
    ${SRC}/creatureeffect/CreatureEffectFrozen.cpp
    ${SRC}/creatureeffect/CreatureEffectInvisible.cpp
    ${SRC}/creatureeffect/CreatureEffectSpellInvisible.cpp
    ${SRC}/creatureeffect/CreatureEffectBurn.cpp
    ${SRC}/creatureeffect/CreatureEffectTemporary.cpp
    ${SRC}/creatureeffect/CreatureEffectAreaDamage.cpp
    ${SRC}/creatureeffect/CreatureEffectStrengthChange.cpp
    ${SRC}/creatureeffect/CreatureEffectBleed.cpp
    ${SRC}/creatureeffect/CreatureEffectPotion.cpp
    ${SRC}/creatureeffect/CreatureEffectTaunt.cpp
    ${SRC}/creatureeffect/CreatureEffectMark.cpp
    ${SRC}/creatureeffect/CreatureEffectGuilt.cpp
    ${SRC}/creatureeffect/CreatureEffectMonologue.cpp
    ${SRC}/creatureeffect/CreatureEffectHold.cpp
    ${SRC}/creatureeffect/CreatureEffectProtection.cpp
    ${SRC}/creatureeffect/CreatureEffectShield.cpp
    ${SRC}/creatureeffect/CreatureEffectDamageOverTime.cpp
    ${SRC}/creatureeffect/CreatureEffectHealOverTime.cpp

    ${SRC}/creaturemood/CreatureMood.cpp
    ${SRC}/creaturemood/CreatureMoodWakefulness.cpp
    ${SRC}/creaturemood/CreatureMoodCreature.cpp
    ${SRC}/creaturemood/CreatureMoodDirt.cpp
    ${SRC}/creaturemood/CreatureMoodFee.cpp
    ${SRC}/creaturemood/CreatureMoodHunger.cpp
    ${SRC}/creaturemood/CreatureMoodHeldInHand.cpp
    ${SRC}/creaturemood/CreatureMoodHpLoss.cpp
    ${SRC}/creaturemood/CreatureMoodNoLair.cpp
    ${SRC}/creaturemood/CreatureMoodOutOfWork.cpp
    ${SRC}/creaturemood/CreatureMoodSlapped.cpp
    ${SRC}/creaturemood/CreatureMoodThirst.cpp
    ${SRC}/creaturemood/CreatureMoodTortured.cpp
    ${SRC}/creaturemood/CreatureMoodRested.cpp
    ${SRC}/creaturemood/CreatureMoodHatedCompany.cpp
    ${SRC}/creaturemood/CreatureMoodManager.cpp
    ${SRC}/creaturemood/CreatureMoodTurnsWithoutFight.cpp

    ${SRC}/creatureskill/CreatureSkill.cpp
    ${SRC}/creatureskill/CreatureSkillAuraAlly.cpp
    ${SRC}/creatureskill/CreatureSkillDefenseSelf.cpp
    ${SRC}/creatureskill/CreatureSkillExplosion.cpp
    ${SRC}/creatureskill/CreatureSkillHasteSelf.cpp
    ${SRC}/creatureskill/CreatureSkillHealAlly.cpp
    ${SRC}/creatureskill/CreatureSkillHealArea.cpp
    ${SRC}/creatureskill/CreatureSkillHealSelf.cpp
    ${SRC}/creatureskill/CreatureSkillManager.cpp
    ${SRC}/creatureskill/CreatureSkillMeleeFight.cpp
    ${SRC}/creatureskill/CreatureSkillMissileLaunch.cpp
    ${SRC}/creatureskill/CreatureSkillSlow.cpp
    ${SRC}/creatureskill/CreatureSkillStrike.cpp
    ${SRC}/creatureskill/CreatureSkillTree.cpp
    ${SRC}/creatureskill/CreatureSkillTreeView.cpp
    ${SRC}/creatureskill/CreatureSkillFreeze.cpp
    ${SRC}/creatureskill/CreatureSkillDrain.cpp
    ${SRC}/creatureskill/CreatureSkillInvisible.cpp
    ${SRC}/creatureskill/CreatureSkillStrengthSelf.cpp
    ${SRC}/creatureskill/CreatureSkillWeak.cpp
    ${SRC}/creatureskill/CreatureSkillWhirlwind.cpp
    ${SRC}/creatureskill/CreatureSkillTeleport.cpp
    ${SRC}/creatureskill/CreatureSkillAreaDamage.cpp
    ${SRC}/creatureskill/CreatureSkillGuidedBolt.cpp
    ${SRC}/creatureskill/CreatureSkillGrenade.cpp
    ${SRC}/creatureskill/CreatureSkillSummon.cpp
    ${SRC}/creatureskill/CreatureSkillRaiseDead.cpp
    ${SRC}/creatureskill/CreatureSkillSkeletonArmy.cpp
    ${SRC}/creatureskill/CreatureSkillRole.cpp
    ${SRC}/creatureskill/CreatureSkillTaunt.cpp
    ${SRC}/creatureskill/CreatureSkillParryCounter.cpp
    ${SRC}/creatureskill/CreatureSkillAuraAllyDefense.cpp
    ${SRC}/creatureskill/CreatureSkillBuffAllyDefense.cpp
    ${SRC}/creatureskill/CreatureSkillShieldAlly.cpp
    ${SRC}/creatureskill/CreatureSkillShieldArea.cpp
    ${SRC}/creatureskill/CreatureSkillHealInstant.cpp
    ${SRC}/creatureskill/CreatureSkillHotArea.cpp
    ${SRC}/creatureskill/CreatureSkillHotSelf.cpp
    ${SRC}/creatureskill/CreatureSkillDamageOverTime.cpp
    ${SRC}/creatureskill/CreatureSkillCurseDot.cpp
    ${SRC}/creatureskill/CreatureSkillBleed.cpp
    ${SRC}/creatureskill/CreatureSkillBoss.cpp
    ${SRC}/creatureskill/CreatureSkillPoison.cpp
    ${SRC}/creatureskill/CreatureSkillBurnDot.cpp
    ${SRC}/creatureskill/CreatureSkillMark.cpp
    ${SRC}/creatureskill/CreatureSkillHold.cpp
    ${SRC}/creatureskill/CreatureSkillDrainHealAllies.cpp
    ${SRC}/creatureskill/CreatureSkillChainLightning.cpp
    ${SRC}/creatureskill/CreatureSkillFlurry.cpp

    ${SRC}/entities/Building.cpp
    ${SRC}/entities/BuildingObject.cpp
    ${SRC}/rooms/RoomInfirmaryShaman.cpp
    ${SRC}/rooms/InfirmaryShamanWalk.h
    ${SRC}/entities/InfirmaryShamanEntity.cpp
    ${SRC}/entities/GhostBoxEntity.cpp
    ${SRC}/entities/GhostEntity.cpp
    ${SRC}/entities/ChickenEntity.cpp
    ${SRC}/entities/MerchantEntity.cpp
    ${SRC}/entities/CraftedTrap.cpp
    ${SRC}/entities/Creature.cpp
    ${SRC}/entities/CreaturePotions.cpp
    ${SRC}/entities/HerbBundleEntity.cpp
    ${SRC}/entities/CreatureDefinition.cpp
    ${SRC}/entities/DirtPileEntity.cpp
    ${SRC}/entities/InnkeeperEntity.cpp
    ${SRC}/entities/PoolAttendantEntity.cpp
    ${SRC}/entities/DoorEntity.cpp
    ${SRC}/entities/EntityLoading.cpp
    ${SRC}/entities/GameEntity.cpp
    ${SRC}/entities/GameEntityType.cpp
    ${SRC}/entities/GiftBoxEntity.cpp
    ${SRC}/entities/MapLight.cpp
    ${SRC}/entities/MissileBoulder.cpp
    ${SRC}/entities/MissileBlast.cpp
    ${SRC}/entities/MissileBomb.cpp
    ${SRC}/entities/MissileJavelin.cpp
    ${SRC}/entities/MissileStone.cpp
    ${SRC}/entities/MissileObject.cpp
    ${SRC}/entities/MissileOneHit.cpp
    ${SRC}/entities/MovableGameEntity.cpp
    ${SRC}/entities/NodeType.cpp
    ${SRC}/entities/PersistentObject.cpp
    ${SRC}/entities/RenderedMovableEntity.cpp
    ${SRC}/entities/RockLava.cpp    
    ${SRC}/entities/SkillEntity.cpp
    ${SRC}/entities/SmallSpiderEntity.cpp
    ${SRC}/entities/Tile.cpp
    ${SRC}/entities/TileLava.cpp
    ${SRC}/entities/TrapEntity.cpp
    ${SRC}/entities/TreasuryObject.cpp
    ${SRC}/entities/Weapon.cpp
    ${SRC}/entities/ItemAdvantages.cpp
    ${SRC}/entities/ItemDefinition.cpp
    ${SRC}/entities/ItemInstance.cpp
    ${SRC}/entities/ItemBagEntity.cpp
    ${SRC}/entities/CreatureEquipmentAI.cpp
    ${SRC}/entities/ItemEffects.cpp
    ${SRC}/entities/PotionDefinition.cpp


	${SRC}/eventsystem/CreatureMoved.cpp
	${SRC}/eventsystem/EventHandler.cpp		
	${SRC}/eventsystem/Subject.cpp		
	
    ${SRC}/game/AggroRules.cpp
    ${SRC}/game/BossRules.cpp
    ${SRC}/game/Campaign.cpp
    ${SRC}/game/CampaignPackages.cpp
    ${SRC}/game/CampaignWorld.cpp
    ${SRC}/game/CombatGroupManager.cpp
    ${SRC}/game/CombatGroupRules.cpp
    ${SRC}/game/RaidManager.cpp
    ${SRC}/game/RaidRules.cpp
    ${SRC}/game/RaidEctoplasmLoot.cpp
    ${SRC}/game/RaidHerbLoot.cpp
    ${SRC}/game/HandLimitRules.cpp
    ${SRC}/game/CampaignLevelRules.cpp
    ${SRC}/game/Player.cpp
    ${SRC}/game/ItemDrops.cpp
    ${SRC}/game/CreaturePanelData.cpp
    ${SRC}/game/CreatureMerchantAI.cpp
    ${SRC}/game/CreatureAppearance.cpp
    ${SRC}/game/CreatureRelationships.cpp
    ${SRC}/game/TrapProductionData.cpp
    ${SRC}/game/PlayerSelection.cpp
    ${SRC}/game/Skill.cpp
    ${SRC}/game/SkillManager.cpp
    ${SRC}/game/SkillType.cpp
    ${SRC}/game/Seat.cpp
    ${SRC}/game/WorkerAllocation.cpp
    ${SRC}/game/WorkerTargets.cpp
    ${SRC}/game/WorkerJobs.cpp
    ${SRC}/game/SeatData.cpp

    ${SRC}/gamemap/DraggableTileContainer.cpp
    ${SRC}/gamemap/GameMap.cpp
    ${SRC}/gamemap/LevelScript.cpp
    ${SRC}/gamemap/LevelScriptRunner.cpp
    ${SRC}/gamemap/LevelPreview.cpp
    ${SRC}/gamemap/RoomObjectNavigation.cpp
    ${SRC}/gamemap/MapHandler.cpp
    ${SRC}/gamemap/OfficialLevels.cpp
    ${SRC}/gamemap/MiniMap.cpp
    ${SRC}/gamemap/MiniMapColours.cpp
    ${SRC}/gamemap/MiniMapDrawn.cpp
    ${SRC}/gamemap/MiniMapDrawnFull.cpp
    ${SRC}/gamemap/SandboxMode.cpp
    ${SRC}/gamemap/MiniMapCamera.cpp
    ${SRC}/gamemap/TileContainer.cpp
    ${SRC}/gamemap/TileDirtSync.cpp
    ${SRC}/gamemap/TileSet.cpp
    ${SRC}/gamemap/WallCorners.cpp

    ${SRC}/giftboxes/GiftBoxBonus.cpp
    ${SRC}/giftboxes/GiftBoxSkill.cpp
    ${SRC}/giftboxes/GiftBoxItem.cpp
    ${SRC}/giftboxes/ChestRules.cpp

    ${SRC}/goals/Goal.cpp
    ${SRC}/goals/GoalClaimNTiles.cpp
    ${SRC}/goals/GoalLoading.cpp
    ${SRC}/goals/GoalKillAllEnemies.cpp
    ${SRC}/goals/GoalMineNGold.cpp
    ${SRC}/goals/GoalProtectCreature.cpp
    ${SRC}/goals/GoalProtectDungeonTemple.cpp

    ${SRC}/modes/AbstractApplicationMode.cpp
    ${SRC}/modes/Command.cpp
    ${SRC}/modes/ConsoleCommands.cpp
    ${SRC}/modes/ConsoleInterface.cpp
    ${SRC}/modes/EditorMode.cpp
    ${SRC}/modes/GameMode.cpp
    ${SRC}/modes/GameModeMerchant.cpp
    ${SRC}/modes/GameModeAlchemy.cpp
    ${SRC}/modes/GameModeRoomManager.cpp
    ${SRC}/modes/InputCommand.cpp
    ${SRC}/modes/GameEditorModeBase.cpp
    ${SRC}/modes/GameEditorModeConsole.cpp
    ${SRC}/modes/InputBridge.cpp
    ${SRC}/modes/InputManager.cpp
    ${SRC}/modes/Keyboard.cpp
    ${SRC}/modes/MenuModeCampaign.cpp
    ${SRC}/modes/MenuModeMain.cpp
    ${SRC}/modes/MenuModeConfigureSeats.cpp
    ${SRC}/modes/MenuModeEditorLoad.cpp
    ${SRC}/modes/MenuModeEditorNew.cpp
    ${SRC}/modes/MenuModeLoad.cpp
    ${SRC}/modes/MenuModeMasterServerJoin.cpp
    ${SRC}/modes/MenuModeMultiplayerClient.cpp
    ${SRC}/modes/MenuModeMultiplayerServer.cpp
    ${SRC}/modes/MenuModeReplay.cpp
    ${SRC}/modes/MenuModeSkirmish.cpp
    ${SRC}/modes/ModeManager.cpp
    ${SRC}/modes/PossessionBarRules.cpp
    ${SRC}/modes/SFMLToOISListener.cpp
    ${SRC}/modes/SettingsWindow.cpp

    ${SRC}/network/ChatEventMessage.cpp
    ${SRC}/network/ClientNotification.cpp
    ${SRC}/network/CosmeticEvent.cpp
    ${SRC}/network/NetTransport.cpp
    ${SRC}/network/ODClient.cpp
    ${SRC}/network/ODPacket.cpp
    ${SRC}/network/ODServer.cpp
    ${SRC}/network/ODSocketClient.cpp
    ${SRC}/network/ODSocketServer.cpp
    ${SRC}/network/ServerMode.cpp
    ${SRC}/network/ServerNotification.cpp
    ${SRC}/network/TcpNetTransport.cpp

    ${SRC}/render/CreatureOverlayStatus.cpp
    ${SRC}/render/CreatureReactionConfig.cpp
    ${SRC}/render/CreatureReactions.cpp
    ${SRC}/render/CreatureCombatReactions.cpp
    ${SRC}/render/CreatureWeaponVisuals.cpp
    ${SRC}/render/BowStringVisuals.cpp
    ${SRC}/render/WeaponTrail.cpp
    ${SRC}/render/WorkerReactions.cpp
    ${SRC}/render/WorkerExtras.cpp
    ${SRC}/render/DebugDrawer.cpp    
    ${SRC}/render/LoadingScreen.cpp
    ${SRC}/render/Gui.cpp
    ${SRC}/render/GuiSounds.cpp
    ${SRC}/render/CreaturePortrait.cpp
    ${SRC}/render/PortraitTint.cpp
    ${SRC}/render/PortraitCatalog.cpp
    ${SRC}/render/CreatureAppearancePicture.cpp
    ${SRC}/render/MenuDisplayShading.cpp
    ${SRC}/render/PortraitCatalogRegistry.cpp
    ${SRC}/render/DungeonbookAppearanceConfig.cpp
    ${SRC}/render/DungeonbookQuirks.cpp
    ${SRC}/render/CreaturePanel.cpp
    ${SRC}/render/SocialWindow.cpp
    ${SRC}/render/WorkersWindow.cpp
    ${SRC}/render/GroupsWindow.cpp
    ${SRC}/render/TutorialWindow.cpp
    ${SRC}/render/LooseGoldMesh.cpp
    ${SRC}/render/MovableTextOverlay.cpp
    ${SRC}/render/RoomAmbience.cpp
    ${SRC}/render/RoomAmbienceConfig.cpp
    ${SRC}/render/RoomAmbienceExtras.cpp
    ${SRC}/render/WallTorchView.cpp
    ${SRC}/render/ODFrameListener.cpp
    ${SRC}/render/FrameStatistics.cpp
    ${SRC}/render/RenderManager.cpp
    ${SRC}/render/RenderManagerChickens.cpp
    ${SRC}/render/TreasuryGoldBatch.cpp
    ${SRC}/render/TerrainDrawBatch.cpp
    ${SRC}/render/ShadowCasterSceneManager.cpp
    ${SRC}/render/TreasuryGoldMesh.cpp
    ${SRC}/render/TextRenderer.cpp

    ${SRC}/social/CreaturePosts.cpp
    ${SRC}/social/PostLog.cpp
    ${SRC}/social/SocialData.cpp
    ${SRC}/social/SocialGenerator.cpp
    ${SRC}/social/SocialProfileCache.cpp

    ${SRC}/renderscene/RenderScene.cpp
    ${SRC}/renderscene/RenderSceneAddEntity.cpp
    ${SRC}/renderscene/RenderSceneAddParticleEffect.cpp
    ${SRC}/renderscene/RenderSceneAddParticleEffectBone.cpp
    ${SRC}/renderscene/RenderSceneAddPointLight.cpp
    ${SRC}/renderscene/RenderSceneCameraMove.cpp
    ${SRC}/renderscene/RenderSceneGroup.cpp
    ${SRC}/renderscene/RenderSceneManager.cpp
    ${SRC}/renderscene/RenderSceneMenu.cpp
    ${SRC}/renderscene/RenderSceneAnimationOnce.cpp
    ${SRC}/renderscene/RenderSceneAnimationTime.cpp
    ${SRC}/renderscene/RenderSceneMoveEntity.cpp
    ${SRC}/renderscene/RenderScenePosEntity.cpp
    ${SRC}/renderscene/RenderSceneResizeEntity.cpp
    ${SRC}/renderscene/RenderSceneSyncWait.cpp
    ${SRC}/renderscene/RenderSceneSyncWaitAnimation.cpp
    ${SRC}/renderscene/RenderSceneSyncPost.cpp
    ${SRC}/renderscene/RenderSceneTurnEntity.cpp
    ${SRC}/renderscene/RenderSceneWait.cpp
    
    ${SRC}/rooms/FencedRoom.cpp
    ${SRC}/rooms/HeartHealthTier.cpp
    ${SRC}/rooms/HatcheryCycle.cpp
    ${SRC}/rooms/HatcheryRooster.cpp
    ${SRC}/rooms/Room.cpp
    ${SRC}/rooms/RoomArena.cpp
    ${SRC}/rooms/RoomBridge.cpp
    ${SRC}/rooms/RoomBridgeStone.cpp
    ${SRC}/rooms/RoomBridgeWooden.cpp
    ${SRC}/rooms/RoomCasino.cpp
    ${SRC}/rooms/RoomMerchant.cpp
    ${SRC}/rooms/MerchantWallTable.h
    ${SRC}/rooms/RoomHerbGarden.cpp
    ${SRC}/rooms/RoomAlchemyLab.cpp
    ${SRC}/rooms/RoomCrypt.cpp
    ${SRC}/rooms/RoomDormitory.cpp
    ${SRC}/rooms/RoomGhostRoom.cpp
    ${SRC}/creatureaction/CreatureActionHuntGhost.cpp
    ${SRC}/rooms/RoomInfirmary.cpp
    ${SRC}/rooms/RoomInfirmaryEconomy.cpp
    ${SRC}/rooms/RoomInfirmaryStreams.cpp
    ${SRC}/rooms/RoomDungeonTemple.cpp
    ${SRC}/rooms/RoomHatchery.cpp
    ${SRC}/rooms/RoomLibrary.cpp
    ${SRC}/rooms/RoomManager.cpp
    ${SRC}/rooms/RoomPackages.cpp
    ${SRC}/rooms/RoomPortal.cpp
    ${SRC}/rooms/RoomPortalWave.cpp
    ${SRC}/rooms/RoomPrison.cpp
    ${SRC}/rooms/RoomTorture.cpp
    ${SRC}/rooms/RoomGuardRoom.cpp
    ${SRC}/rooms/RoomTemple.cpp
    ${SRC}/rooms/RoomToilet.cpp
    ${SRC}/rooms/RoomSpa.cpp
    ${SRC}/rooms/RoomTavern.cpp
    ${SRC}/rooms/RoomTrainingHall.cpp
    ${SRC}/rooms/RoomTreasury.cpp
    ${SRC}/rooms/RoomType.cpp
    ${SRC}/rooms/RoomWorkshop.cpp
    ${SRC}/rooms/WallTorchConfig.cpp
    ${SRC}/rooms/WallTorches.cpp

    ${SRC}/sound/CreatureSteps.cpp
    ${SRC}/sound/KeeperLines.cpp
    ${SRC}/sound/MusicPlayer.cpp
    ${SRC}/sound/SoundEffectsManager.cpp
    ${SRC}/sound/SoundEvents.cpp
    ${SRC}/sound/SoundVolumes.cpp
    ${SRC}/sound/VoiceLanguage.cpp
    ${SRC}/sound/CampaignVoice.cpp

    ${SRC}/spawnconditions/SpawnCondition.cpp
    ${SRC}/spawnconditions/SpawnConditionCreature.cpp
    ${SRC}/spawnconditions/SpawnConditionGold.cpp
    ${SRC}/spawnconditions/SpawnConditionRoom.cpp

    ${SRC}/spells/Spell.cpp
    ${SRC}/spells/SpellCallToWar.cpp
    ${SRC}/spells/SpellCreateGold.cpp
    ${SRC}/spells/SpellCreatureDefense.cpp
    ${SRC}/spells/SpellCreatureExplosion.cpp
    ${SRC}/spells/SpellCreatureHaste.cpp
    ${SRC}/spells/SpellCreatureHeal.cpp
    ${SRC}/spells/SpellCreatureSlow.cpp
    ${SRC}/spells/SpellCreatureStrength.cpp
    ${SRC}/spells/SpellCreatureWeak.cpp
    ${SRC}/spells/SpellEyeEvil.cpp
    ${SRC}/spells/SpellLightning.cpp
    ${SRC}/spells/SpellTremor.cpp
    ${SRC}/spells/SpellDefector.cpp
    ${SRC}/spells/SpellHexenHen.cpp
    ${SRC}/spells/SpellInferno.cpp
    ${SRC}/spells/SpellPossess.cpp
    ${SRC}/spells/SpellManager.cpp
    ${SRC}/spells/SpellSummonChampion.cpp
    ${SRC}/spells/SpellSummonWorker.cpp
    ${SRC}/spells/SpellCurse.cpp
    ${SRC}/spells/SpellBlessing.cpp
    ${SRC}/spells/SpellInvisibility.cpp
    ${SRC}/spells/SpellPlague.cpp
    ${SRC}/spells/SpellBreakWall.cpp
    ${SRC}/spells/SpellRevealEnemy.cpp
    ${SRC}/spells/SpellType.cpp

    ${SRC}/traps/Trap.cpp
    ${SRC}/traps/TrapAlarm.cpp
    ${SRC}/traps/TrapBoulder.cpp
    ${SRC}/traps/TrapCannon.cpp
    ${SRC}/traps/TrapDoor.cpp
    ${SRC}/traps/TrapFear.cpp
    ${SRC}/traps/TrapFireburst.cpp
    ${SRC}/traps/TrapFreeze.cpp
    ${SRC}/traps/TrapGas.cpp
    ${SRC}/traps/TrapWatchBanner.cpp
    ${SRC}/traps/TrapLightning.cpp
    ${SRC}/traps/TrapManager.cpp
    ${SRC}/traps/TrapSpike.cpp
    ${SRC}/traps/TrapTrigger.cpp
    ${SRC}/traps/TrapType.cpp

    ${SRC}/utils/ConfigManager.cpp
    ${SRC}/utils/ContentPackages.cpp
    ${SRC}/utils/FrameRateLimiter.cpp
    ${SRC}/utils/Helper.cpp
    ${SRC}/utils/LogManager.cpp
    ${SRC}/utils/LogSinkConsole.cpp
    ${SRC}/utils/LogSinkFile.cpp
    ${SRC}/utils/LogSinkOgre.cpp
    ${SRC}/utils/MasterServer.cpp
    ${SRC}/utils/NameAliases.cpp
    ${SRC}/utils/Random.cpp
    ${SRC}/utils/ResourceManager.cpp
    ${SRC}/utils/Translation.cpp
    ${SRC}/utils/RaidSimulation.cpp
    ${SRC}/utils/RaidSimGoalPlayer.cpp
    ${SRC}/utils/RunLevelTest.cpp
    ${SRC}/utils/VectorInt64.cpp

    ${SRC}/ODApplication.cpp
    ${SRC}/main.cpp
)

IF (MINGW)
    SET(OD_SOURCEFILES ${OD_SOURCEFILES} ${SRC}/utils/StackTraceWinMinGW.cpp)
ELSEIF(MSVC)
    SET(OD_SOURCEFILES ${OD_SOURCEFILES} ${SRC}/utils/StackTraceWinMSVC.cpp)
ELSEIF(APPLE)
    # StackTraceUnix relies on struct sigcontext and the deprecated ucontext
    # routines, neither of which exists on macOS.
    SET(OD_SOURCEFILES ${OD_SOURCEFILES} ${SRC}/utils/StackTraceStub.cpp)
ELSEIF(UNIX)
    SET(OD_SOURCEFILES ${OD_SOURCEFILES} ${SRC}/utils/StackTraceUnix.cpp)
ELSE()
    SET(OD_SOURCEFILES ${OD_SOURCEFILES} ${SRC}/utils/StackTraceStub.cpp)
ENDIF ()

# The helper relay transport is compiled only with OD_NET_HELPER_RELAY
IF (OD_NET_HELPER_RELAY)
    SET(OD_SOURCEFILES ${OD_SOURCEFILES}
        ${SRC}/network/HelperRelayProcess.cpp
        ${SRC}/network/HelperRelayTransport.cpp)
ENDIF ()

# The checksums of the shipped levels (every .level below levels/skirmish, levels/multiplayer and levels/campaign)
# are computed from the levels folder at every build into a generated source of the build directory and compiled into
# the game; the generated file is not part of the repository. It is written once at configure time so that the
# project files can list it, and the target below rewrites it at every build when a level changed.
# The shipped levels lie in the content packages as well: the packages folder of MOREYA_CONTENT_DIR (the cache option
# of a release build, else the environment variable of a run-in-place build, else the packages folder of a
# Moreya-Content checkout next to this repository) adds the levels/ folder of every content package and the levels of
# the wing 1 package (keyed campaign/wing1/<file>, the path the installed package has below levels/).
set(OD_LEVEL_CONTENT_DIR "${MOREYA_CONTENT_DIR}")
if(NOT OD_LEVEL_CONTENT_DIR AND DEFINED ENV{MOREYA_CONTENT_DIR})
    set(OD_LEVEL_CONTENT_DIR "$ENV{MOREYA_CONTENT_DIR}")
endif()
if(NOT OD_LEVEL_CONTENT_DIR AND IS_DIRECTORY "${CMAKE_SOURCE_DIR}/../Moreya-Content/packages")
    set(OD_LEVEL_CONTENT_DIR "${CMAKE_SOURCE_DIR}/../Moreya-Content/packages")
endif()
set(OD_LEVEL_CHECKSUMS_SOURCE "${CMAKE_BINARY_DIR}/generated/OfficialLevelChecksums.cpp")
set(OD_LEVEL_CHECKSUMS_SCRIPT "${CMAKE_SOURCE_DIR}/cmake/GenerateOfficialLevelChecksums.cmake")
execute_process(COMMAND ${CMAKE_COMMAND} "-DLEVELS_DIR=${CMAKE_SOURCE_DIR}/levels"
                "-DCONTENT_DIR=${OD_LEVEL_CONTENT_DIR}" "-DOUTPUT=${OD_LEVEL_CHECKSUMS_SOURCE}" -P "${OD_LEVEL_CHECKSUMS_SCRIPT}"
                RESULT_VARIABLE OD_LEVEL_CHECKSUMS_RESULT)
if(NOT OD_LEVEL_CHECKSUMS_RESULT EQUAL 0)
    message(FATAL_ERROR "Could not compute the checksums of the shipped levels")
endif()
SET(OD_SOURCEFILES ${OD_SOURCEFILES} ${OD_LEVEL_CHECKSUMS_SOURCE})

# Adds the Windows icon resource file when building on windows.
IF (WIN32)
    SET(OD_SOURCEFILES ${OD_SOURCEFILES} ${CMAKE_SOURCE_DIR}/dist/icon.rc)
    IF (MSVC)
        SET(OD_SOURCEFILES ${OD_SOURCEFILES} ${CMAKE_SOURCE_DIR}/dist/moreya.manifest)
    ENDIF ()
ENDIF ()

##################################
#### Find packages ###############
##################################

find_package(Threads REQUIRED)
find_package(Python 3.14 REQUIRED COMPONENTS Interpreter Development.Embed)
find_package(pybind11 REQUIRED)
find_package(OIS REQUIRED)
find_package(OGRE REQUIRED CONFIG)
set(RTSHADER_DIR "${OGRE_MEDIA_DIR}/RTShaderLib") # use upstream version
set(OGRE_PLUGIN_DIR_REL ${OGRE_PLUGIN_DIR})
set(OGRE_PLUGIN_DIR_DBG ${OGRE_PLUGIN_DIR})
find_package(CEGUI REQUIRED)
if(OD_USE_SFML_WINDOW)
    find_package(SFML 3 CONFIG REQUIRED COMPONENTS Audio System Network Window Graphics)
else()
    find_package(SFML 3 CONFIG REQUIRED COMPONENTS Audio System Network)
endif()
if("${OGRE_VERSION}" VERSION_LESS "14.0.0")
    message(FATAL_ERROR "OGRE version >= 14.0.0 required")
endif()

if("${CEGUI_VERSION}" VERSION_LESS "0.8.0")
    message(FATAL_ERROR "CEGUI version >= 0.8.0 required")
endif()

if(SFML_VERSION VERSION_LESS 3.0)
    message(FATAL_ERROR "SFML version >= 3.0 required")
else()
    message(STATUS "SFML ${SFML_VERSION} config directory: ${SFML_DIR}")
endif()

#This has to cover the versions not already known by CMake
set(Boost_ADDITIONAL_VERSIONS 1.47 1.47.0 1.47.1 1.55.0)

set(OD_BOOST_COMPONENTS  filesystem locale program_options thread)

if(BUILD_TESTING AND OD_BUILD_TESTING)
    set(OD_BOOST_COMPONENTS ${OD_BOOST_COMPONENTS} unit_test_framework)
endif()

if(WIN32 AND ${OGRE_FOUND})
    # On windows we can try to use boost from the Ogre SDK instead
    set(CMAKE_LIBRARY_PATH ${CMAKE_LIBRARY_PATH} ${ENV_OGRE_HOME}/boost_1_44/lib)
    set(CMAKE_INCLUDE_PATH ${CMAKE_INCLUDE_PATH} ${ENV_OGRE_HOME}/boost_1_44)

    # We set these instead of searching if using MSVC
    # This is because the libs in the ogre dir has a lib prefix making findboost not find them
    set(OD_BOOST_LIB_DIRS  ${ENV_OGRE_HOME}/boost_1_44/lib)
    set(OD_BOOST_INCLUDE_DIRS ${ENV_OGRE_HOME}/boost_1_44)

    find_package(Boost REQUIRED COMPONENTS ${OD_BOOST_COMPONENTS})
    if(Boost_FOUND)
        set(OD_BOOST_LIB_DIRS  ${Boost_LIBRARY_DIRS})
        set(OD_BOOST_INCLUDE_DIRS ${Boost_INCLUDE_DIRS})
    endif()
else()
    find_package(Boost REQUIRED COMPONENTS ${OD_BOOST_COMPONENTS})
endif()

##################################
#### Headers and linking #########
##################################

#add all project specific include directorieS
include_directories(
    #OpenDungeons includes
    ${CMAKE_SOURCE_DIR}/source

    #external packages includes
    SYSTEM ${CEGUI_INCLUDE_DIR}
    SYSTEM ${OGRE_INCLUDE_DIRS}
    SYSTEM ${OIS_INCLUDE_DIRS}
)

if(WIN32)
    if(MINGW)
        #TODO: Why are we linking boost here? It's linked again later.
        # Boost
        link_libraries(${Boost_LIBRARIES})
        include_directories(SYSTEM ${Boost_INCLUDE_DIRS})
    endif()

    if(MSVC)
        include_directories(SYSTEM ${OD_BOOST_INCLUDE_DIRS})
        link_directories(${OD_BOOST_LIB_DIRS})
    endif()
endif()

##################################
#### Binary ######################
##################################

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})

if(WIN32 OR APPLE)
    set(OD_BUILD_SUFFIX "_d" CACHE STRING "String holding a suffix appended to the name of output binaries (under CMake build, only used for debug).")
else()
    set(OD_BUILD_SUFFIX "" CACHE STRING "String holding a suffix appended to the name of output binaries (under CMake build, only used for debug).")
endif()

if(OD_BUILD_SUFFIX)
    set(OD_HAS_BUILD_SUFFIX TRUE)
    set(CMAKE_DEBUG_POSTFIX ${OD_BUILD_SUFFIX})
endif()

# Treat warnings as errors
if(NOT MSVC AND OD_TREAT_WARNINGS_AS_ERRORS)
    add_compile_options("-Werror")
endif()

# Create the binary file (WIN32 makes sure there is no console window on windows.)
add_executable(${PROJECT_BINARY_NAME} WIN32 ${OD_SOURCEFILES})
set_target_properties(${PROJECT_BINARY_NAME} PROPERTIES OUTPUT_NAME "${OD_EXECUTABLE_NAME}")

# Only the game gets the define; the unit test of the relay sets it on its own target (source/tests)
if(OD_NET_HELPER_RELAY)
    target_compile_definitions(${PROJECT_BINARY_NAME} PRIVATE OD_NET_HELPER_RELAY)
endif()

# A custom target without output runs at every build: it recomputes the checksums of the shipped levels before the
# game is compiled (the generated source only changes, and is only recompiled, when a level changed)
add_custom_target(od_official_level_checksums
    COMMAND ${CMAKE_COMMAND} "-DLEVELS_DIR=${CMAKE_SOURCE_DIR}/levels" "-DCONTENT_DIR=${OD_LEVEL_CONTENT_DIR}"
            "-DOUTPUT=${OD_LEVEL_CHECKSUMS_SOURCE}"
            -P "${OD_LEVEL_CHECKSUMS_SCRIPT}"
    BYPRODUCTS "${OD_LEVEL_CHECKSUMS_SOURCE}"
    COMMENT "Computing the checksums of the shipped levels"
    VERBATIM)
add_dependencies(${PROJECT_BINARY_NAME} od_official_level_checksums)

# The developer code path is compiled only with OD_DEVELOPER_MODE
if(OD_DEVELOPER_MODE)
    target_compile_definitions(${PROJECT_BINARY_NAME} PRIVATE OD_DEVELOPER_MODE)
endif()

#target_link_libraries(opendungeons-plus PRIVATE Python::Development)


##################################
#### Link libraries ##############
##################################

# Link libraries
target_link_libraries(
    #target
    ${PROJECT_BINARY_NAME}

    #libraries
    ${OGRE_LIBRARIES}
    ${OGRE_Bites_LIBRARIES}
    ${OGRE_RTShaderSystem_LIBRARIES}
    ${OIS_LIBRARIES}
    ${CEGUI_LIBRARIES}
    ${CEGUI_OgreRenderer_LIBRARIES}
    ${EXTRA_LIBRARIES}

)

target_link_libraries(opendungeons-plus pybind11::embed Python::Python)

if(MSVC AND Python_LIBRARY_DEBUG AND NOT PYTHON_IS_DEBUG)
    # Keep pybind11's headers consistent with the selected debug Python library.
    # Python's Windows header defines Py_DEBUG without a value as well.
    target_compile_definitions(${PROJECT_BINARY_NAME} PRIVATE "$<$<CONFIG:Debug>:Py_DEBUG=>")
endif()

# BUILD_MP_JOBS > 1 lets MSVC compile that many source files in parallel (/MP); unset keeps the default single-process compile.
if(MSVC AND BUILD_MP_JOBS GREATER 1)
    target_compile_options(${PROJECT_BINARY_NAME} PRIVATE "/MP${BUILD_MP_JOBS}")
endif()

# Set linker options in MSVC
if(WIN32 AND MSVC)
    # We need to force output because of the boost lib used, defining two times the
    # same set of functions, once for Ogre, once for OD. It is harmless in our case
    # to select this option.
    SET_TARGET_PROPERTIES(${PROJECT_BINARY_NAME} PROPERTIES LINK_FLAGS " /FORCE:MULTIPLE")
    set_property(TARGET ${PROJECT_BINARY_NAME} APPEND_STRING PROPERTY LINK_FLAGS_RELEASE " /DEBUG:FULL")
    # Keep the full Release symbols alongside the executable for deployment and profiling.
    set_target_properties(${PROJECT_BINARY_NAME} PROPERTIES
        PDB_OUTPUT_DIRECTORY_RELEASE "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}"
        PDB_NAME_RELEASE "${OD_EXECUTABLE_NAME}")
endif()

if(OD_HAS_BUILD_SUFFIX)
    SET_TARGET_PROPERTIES(${PROJECT_BINARY_NAME} PROPERTIES OUTPUT_NAME_DEBUG "${OD_EXECUTABLE_NAME}${OD_BUILD_SUFFIX}")
endif()

# The name of the OGRE Overlay library is available as CMAKE variable, also discovering debug versions correctly; please leave it like that!
target_link_libraries(${PROJECT_BINARY_NAME} ${OGRE_Overlay_LIBRARY})

# We link needed libraries to display stacktrace on uncatched exception
if(MINGW)
# MinGW32 needs intl while not MinGW64. To differentiate them, we test the compiler version as it does not change very often for MinGW32
    if(${OD_MINGW_COMPILER_VERSION} EQUAL 48)
        message(STATUS "MINGW32 COMPILER VERSION: " ${CMAKE_CXX_COMPILER_VERSION})
        target_link_libraries(${PROJECT_BINARY_NAME} OpenGL32 imagehlp bfd intl iberty z)
    else()
        message(STATUS "MINGW64 COMPILER VERSION: " ${CMAKE_CXX_COMPILER_VERSION})
        target_link_libraries(${PROJECT_BINARY_NAME} OpenGL32 imagehlp bfd iberty z)
    endif()
elseif(MSVC)
    target_link_libraries(${PROJECT_BINARY_NAME} OpenGL32 imagehlp)
endif()

# MSVC automatically links boost
if(NOT MSVC)
    target_link_libraries(${PROJECT_BINARY_NAME} ${Boost_LIBRARIES} Threads::Threads)
endif()

# Link sfml
# No need to make a difference when release/debug is found because even
# if only one is found, the other is set to the same value
target_link_libraries(${PROJECT_BINARY_NAME} SFML::Audio SFML::System SFML::Network)

##################################
#### Unit testing ################
##################################

if(BUILD_TESTING AND OD_BUILD_TESTING)
    if(Boost_UNIT_TEST_FRAMEWORK_FOUND)
        message(STATUS "boost testing framework found, enabling tests")
        add_subdirectory("${SRC}/tests")
    else()
        message(STATUS "boost testing framework not found, not enabling tests")
    endif()
endif()

##################################
#### Configure settings files ####
##################################

if(WIN32)
    #On windows, use current directory for plugins and data for now
    set(OD_OGRE_PLUGIN_DIR_REL "")
    set(OD_OGRE_PLUGIN_DIR_DBG "")
else()
    set(OD_OGRE_PLUGIN_DIR_REL ${OGRE_PLUGIN_DIR_REL})
    set(OD_OGRE_PLUGIN_DIR_DBG ${OGRE_PLUGIN_DIR_DBG})

    message(STATUS "Plugin path rel: " ${OD_OGRE_PLUGIN_DIR_REL})
    message(STATUS "Plugin path dbg: " ${OD_OGRE_PLUGIN_DIR_DBG})
endif()

# Do the configuration
# Convoluted check because old CMake has no VERSION_GREATER_EQUAL,
# we want this true for 1.11 or later since plugins have to be declared manually.
if("${OGRE_VERSION}" VERSION_LESS "1.11")
    set(OD_OGRE_VERSION_SPECIFIC_PLUGINS "")
else()
    set(OD_OGRE_VERSION_SPECIFIC_PLUGINS "Plugin=Codec_STBI")
    if(OGRE_RenderSystem_GL3Plus_FOUND)
        string(APPEND OD_OGRE_VERSION_SPECIFIC_PLUGINS "\nPlugin=RenderSystem_GL3Plus")
    endif()
endif()
configure_file(${CMAKE_CONFIG_DIR}/plugins.cfg.in ${CMAKE_BINARY_DIR}/plugins.cfg)
if(WIN32)
    configure_file(${CMAKE_CONFIG_DIR}/plugins_d.cfg.in ${CMAKE_BINARY_DIR}/plugins_d.cfg)
endif()
set(OD_OGRE_MEDIA_DIR "${CMAKE_INSTALL_PREFIX}/share/OGRE/Media")
if(WIN32)
    # Build-tree startup uses the discovered SDK, not the uninstalled game prefix.
    file(TO_CMAKE_PATH "${OGRE_MEDIA_DIR}" OD_OGRE_MEDIA_DIR)
    if(NOT IS_DIRECTORY "${OD_OGRE_MEDIA_DIR}/Main")
        message(FATAL_ERROR "OGRE Main media is missing: ${OD_OGRE_MEDIA_DIR}/Main")
    endif()
endif()
set(OD_OGRE_SHADER_RESOURCES "")
foreach(OD_OGRE_SUBDIR RTShaderLib RTShaderLib/materials)
    if(NOT WIN32 OR IS_DIRECTORY "${OD_OGRE_MEDIA_DIR}/${OD_OGRE_SUBDIR}")
        string(APPEND OD_OGRE_SHADER_RESOURCES "FileSystem=${OD_OGRE_MEDIA_DIR}/${OD_OGRE_SUBDIR}\n")
    endif()
endforeach()
if(WIN32)
    # OGRE 14 resolves shader includes only inside the group of the program, and Main cannot be listed in a
    # second group (its scripts would load twice), so the shared shader includes are copied into their own folder.
    foreach(OD_OGRE_INCLUDE OgreUnifiedShader.h GLSL_GL3Support.glsl HLSL_SM4Support.hlsl DefaultShaders.metal)
        configure_file("${OD_OGRE_MEDIA_DIR}/Main/${OD_OGRE_INCLUDE}" ${CMAKE_BINARY_DIR}/ogre-includes/${OD_OGRE_INCLUDE} COPYONLY)
    endforeach()
    string(APPEND OD_OGRE_SHADER_RESOURCES "FileSystem=ogre-includes\n")
endif()
configure_file(${CMAKE_CONFIG_DIR}/resources.cfg.in ${CMAKE_BINARY_DIR}/resources.cfg @ONLY)
# Link icon with its full path when not installed in the /usr prefix since it might not be caught by the hicolor theme
if(CMAKE_INSTALL_PREFIX STREQUAL "/usr")
    set(OD_ICON_FULLPATH ${OD_EXECUTABLE_NAME})
else()
    set(OD_ICON_FULLPATH ${OD_SHARE_PATH}/icons/hicolor/scalable/apps/moreya.svg)
endif()
configure_file(${CMAKE_CONFIG_DIR}/moreya.desktop.in ${CMAKE_BINARY_DIR}/moreya.desktop)
configure_file(${CMAKE_CONFIG_DIR}/moreya.6.in ${CMAKE_BINARY_DIR}/moreya.6)

##################################
### Run-in-place customisation ###
##################################

# If the project is not built in the source directory, create symbolic links
# pointing to the game resources so that the game can be run in place
# NOTE: This won't work on FAT filesystems
if(NOT CMAKE_BINARY_DIR STREQUAL CMAKE_SOURCE_DIR)
    foreach(RES config gui levels materials models music particles python scripts shaders sounds)
        if(NOT EXISTS ${CMAKE_BINARY_DIR}/${RES})
            message(STATUS "Creating symlink to ${CMAKE_SOURCE_DIR}/${RES} in ${CMAKE_BINARY_DIR}")
            if(UNIX)
                execute_process(COMMAND ln -s -r -T ${CMAKE_SOURCE_DIR}/${RES} ${CMAKE_BINARY_DIR}/${RES})
            elseif(WIN32 AND ${CMAKE_SYSTEM_VERSION} GREATER 6.0) # Windows Vista or newer
                # For some reason "COMMAND cmd.exe /c mklink /j" does not work as expected
                # so we use a batch file to workaround it (cf. https://github.com/OpenDungeons/OpenDungeons/pull/206 for details)
                execute_process(COMMAND cmd.exe /c ${CMAKE_SOURCE_DIR}/cmake/winsymlink.bat ${CMAKE_BINARY_DIR}/${RES} ${CMAKE_SOURCE_DIR}/${RES})
            endif()
        endif()
    endforeach(RES)
endif()

##################################
#### Installation ################
##################################

# The campaign is read from wing packages (folders with a Package.cfg below levels/campaign/ of the game data). Wing 1
# is part of this repository; a release build (Steam) adds the packages of the private content repository: set
# MOREYA_CONTENT_DIR to its packages folder and they are installed next to wing 1. Without it the game runs with
# wing 1 and shows the other wings locked. A run-in-place build finds them through the environment variable
# MOREYA_CONTENT_DIR at run time instead. The room packages of the content repository (packages/room-*, the assets of
# the own rooms) are installed the same way; a room without its package is not available.
set(MOREYA_CONTENT_DIR "" CACHE PATH "Folder of the campaign content packages (packages folder of the content repository)")
if(MOREYA_CONTENT_DIR AND NOT IS_DIRECTORY "${MOREYA_CONTENT_DIR}")
    message(FATAL_ERROR "MOREYA_CONTENT_DIR is not a folder: ${MOREYA_CONTENT_DIR}")
endif()

if(UNIX)
    set(OD_PLUGINSCFGFILE ${CMAKE_BINARY_DIR}/plugins.cfg)

    set(OD_RESOURCESFILE ${CMAKE_BINARY_DIR}/resources.cfg)
    
    # Game data folders; scripts/ holds developer tools only and is not installed.
    set(OD_RESOURCES   ${CMAKE_SOURCE_DIR}/config
                       ${CMAKE_SOURCE_DIR}/gui
                       ${CMAKE_SOURCE_DIR}/levels
                       ${CMAKE_SOURCE_DIR}/materials
                       ${CMAKE_SOURCE_DIR}/models
                       ${CMAKE_SOURCE_DIR}/music
                       ${CMAKE_SOURCE_DIR}/particles
                       ${CMAKE_SOURCE_DIR}/python
                       ${CMAKE_SOURCE_DIR}/shaders
                       ${CMAKE_SOURCE_DIR}/sounds)

    set(OD_DOC         ${CMAKE_SOURCE_DIR}/AUTHORS
                       ${CMAKE_SOURCE_DIR}/CREDITS
                       ${CMAKE_SOURCE_DIR}/LICENSE.md
                       ${CMAKE_SOURCE_DIR}/README.md
                       ${CMAKE_SOURCE_DIR}/RELEASE-NOTES.md)

    # Install required game files: binary, configuration files and resources
    install(TARGETS ${PROJECT_BINARY_NAME}
            DESTINATION ${OD_BIN_PATH}
            PERMISSIONS OWNER_WRITE OWNER_READ OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    install(FILES ${OD_PLUGINSCFGFILE}
            DESTINATION ${OD_PLUGINS_CFG_PATH})
    install(FILES ${OD_RESOURCESFILE}
            DESTINATION ${OD_DATA_PATH})
    install(DIRECTORY ${OD_RESOURCES}
            DESTINATION ${OD_DATA_PATH})           
    # Content packages of the private content repository (wings 2 to 6 and the room packages): installed next to the
    # wing 1 package
    if(MOREYA_CONTENT_DIR)
        install(DIRECTORY ${MOREYA_CONTENT_DIR}/
                DESTINATION ${OD_DATA_PATH}/levels/campaign)
    endif()

    # Additional distribution content (desktop file, icons, man page, doc)
    install(FILES ${CMAKE_SOURCE_DIR}/dist/moreya.appdata.xml
            DESTINATION ${OD_SHARE_PATH}/appdata)
    install(FILES ${CMAKE_BINARY_DIR}/moreya.desktop
            DESTINATION ${OD_SHARE_PATH}/applications)
    install(FILES ${CMAKE_BINARY_DIR}/moreya.6
            DESTINATION ${OD_MAN_PATH}/man6)
    install(FILES ${OD_DOC}
            DESTINATION ${OD_SHARE_PATH}/doc/${OD_EXECUTABLE_NAME})
    install(DIRECTORY ${CMAKE_SOURCE_DIR}/dist/hicolor
            DESTINATION ${OD_SHARE_PATH}/icons)
elseif(WIN32)
    # To include redistributable needed files
    include(InstallRequiredSystemLibraries)
    message(STATUS "RUNTIME_LIBS: ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS}")

    # try to locate needed dlls
    if(Boost_CHRONO_LIBRARY_RELEASE)
        get_filename_component(BOOST_CHRONO_NAME ${Boost_CHRONO_LIBRARY_RELEASE} NAME_WE)
        find_file(DEPS_BOOST_CHRONO_BIN_REL NAMES "${BOOST_CHRONO_NAME}.dll" PATH_SUFFIXES "${Boost_LIBRARY_DIR}" "")
        set(BOOST_BIN_REL ${BOOST_BIN_REL} ${DEPS_BOOST_CHRONO_BIN_REL})
    endif()
    if(Boost_FILESYSTEM_LIBRARY_RELEASE)
        get_filename_component(BOOST_FILESYSTEM_NAME ${Boost_FILESYSTEM_LIBRARY_RELEASE} NAME_WE)
        find_file(DEPS_BOOST_FILESYSTEM_BIN_REL NAMES "${BOOST_FILESYSTEM_NAME}.dll" PATH_SUFFIXES "${Boost_LIBRARY_DIR}" "")
        set(BOOST_BIN_REL ${BOOST_BIN_REL} ${DEPS_BOOST_FILESYSTEM_BIN_REL})
    endif()
    if(Boost_LOCALE_LIBRARY_RELEASE)
        get_filename_component(BOOST_LOCALE_NAME ${Boost_LOCALE_LIBRARY_RELEASE} NAME_WE)
        find_file(DEPS_BOOST_LOCALE_BIN_REL NAMES "${BOOST_LOCALE_NAME}.dll" PATH_SUFFIXES "${Boost_LIBRARY_DIR}" "")
        set(BOOST_BIN_REL ${BOOST_BIN_REL} ${DEPS_BOOST_LOCALE_BIN_REL})
    endif()
    if(Boost_PROGRAM_OPTIONS_LIBRARY_RELEASE)
        get_filename_component(BOOST_PROGRAM_OPTIONS_NAME ${Boost_PROGRAM_OPTIONS_LIBRARY_RELEASE} NAME_WE)
        find_file(DEPS_BOOST_PROGRAM_OPTIONS_BIN_REL NAMES "${BOOST_PROGRAM_OPTIONS_NAME}.dll" PATH_SUFFIXES "${Boost_LIBRARY_DIR}" "")
        set(BOOST_BIN_REL ${BOOST_BIN_REL} ${DEPS_BOOST_PROGRAM_OPTIONS_BIN_REL})
    endif()
    if(Boost_SYSTEM_LIBRARY_RELEASE)
        get_filename_component(BOOST_SYSTEM_NAME ${Boost_SYSTEM_LIBRARY_RELEASE} NAME_WE)
        find_file(DEPS_BOOST_SYSTEM_BIN_REL NAMES "${BOOST_SYSTEM_NAME}.dll" PATH_SUFFIXES "${Boost_LIBRARY_DIR}" "")
        set(BOOST_BIN_REL ${BOOST_BIN_REL} ${DEPS_BOOST_SYSTEM_BIN_REL})
    endif()
    if(Boost_THREAD_LIBRARY_RELEASE)
        get_filename_component(BOOST_THREAD_NAME ${Boost_THREAD_LIBRARY_RELEASE} NAME_WE)
        find_file(DEPS_BOOST_THREAD_BIN_REL NAMES "${BOOST_THREAD_NAME}.dll" PATH_SUFFIXES "${Boost_LIBRARY_DIR}" "")
        set(BOOST_BIN_REL ${BOOST_BIN_REL} ${DEPS_BOOST_THREAD_BIN_REL})
    endif()
    message(STATUS "BOOST_BIN_REL: ${BOOST_BIN_REL}")

    #CEGUI
    find_file(DEPS_CEGUI_MAIN_BIN_REL NAMES "CEGUIBase-0.dll" "libCEGUIBase-0.dll" PATH_SUFFIXES "")
    find_file(DEPS_CEGUI_COREWINDOWRENDERERSET_BIN_REL NAMES "CEGUICoreWindowRendererSet.dll" "libCEGUICoreWindowRendererSet.dll" PATH_SUFFIXES "")
    find_file(DEPS_CEGUI_EXPATPARSER_BIN_REL NAMES "CEGUIExpatParser.dll" "libCEGUIExpatParser.dll" PATH_SUFFIXES "")
    find_file(DEPS_CEGUI_OGRERENDERER_BIN_REL NAMES "CEGUIOgreRenderer-0.dll" "libCEGUIOgreRenderer-0.dll" PATH_SUFFIXES "")
    # Ogre
    find_file(DEPS_OGRE_MAIN_BIN_REL NAMES "OgreMain.dll" "libOgreMain.dll" PATH_SUFFIXES "")
    find_file(DEPS_OGRE_OVERLAY_BIN_REL NAMES "OgreOverlay.dll" "libOgreOverlay.dll" PATH_SUFFIXES "")
    find_file(DEPS_OGRE_RTSHADERSSYSTEM_BIN_REL NAMES "OgreRTShaderSystem.dll" "libOgreRTShaderSystem.dll" PATH_SUFFIXES "")
    find_file(DEPS_OGRE_PLUGIN_OCTREE_BIN_REL NAMES "Plugin_OctreeSceneManager.dll" "libPlugin_OctreeSceneManager.dll" PATH_SUFFIXES "")
    find_file(DEPS_OGRE_PLUGIN_PARTICLEFX_BIN_REL NAMES "Plugin_ParticleFX.dll" "libPlugin_ParticleFX.dll" PATH_SUFFIXES "")
    find_file(DEPS_OGRE_RENDER_GL_BIN_REL NAMES "RenderSystem_GL3Plus.dll" "libRenderSystem_GL3Plus.dll" PATH_SUFFIXES "")
    find_file(DEPS_OGRE_RENDER_D3D9_BIN_REL NAMES "RenderSystem_Direct3D9.dll" "libRenderSystem_Direct3D9.dll" PATH_SUFFIXES "")
    # SFML
    find_file(DEPS_SFML_AUDIO_BIN_REL NAMES "sfml-audio-3.dll" PATH_SUFFIXES "")
    find_file(DEPS_SFML_NETWORK_BIN_REL NAMES "sfml-network-3.dll" PATH_SUFFIXES "")
    find_file(DEPS_SFML_SYSTEM_BIN_REL NAMES "sfml-system-3.dll" PATH_SUFFIXES "")
    # Other
    find_file(DEPS_OIS_BIN_REL NAMES "OIS.dll" "libOIS.dll" PATH_SUFFIXES "")
    find_file(DEPS_FREETYPE_BIN_REL NAMES "freetype.dll" "libfreetype.dll" PATH_SUFFIXES "")
    find_file(DEPS_EXPAT_BIN_REL NAMES "expat.dll" "libexpat.dll" PATH_SUFFIXES "")

    set(OD_PLUGINSCFGFILE ${CMAKE_BINARY_DIR}/plugins.cfg)

    set(OD_RESOURCESFILE ${CMAKE_BINARY_DIR}/resources.cfg)

    # Game data folders; scripts/ holds developer tools only and is not installed.
    set(OD_RESOURCES   ${CMAKE_SOURCE_DIR}/config
                       ${CMAKE_SOURCE_DIR}/gui
                       ${CMAKE_SOURCE_DIR}/levels
                       ${CMAKE_SOURCE_DIR}/licenses
                       ${CMAKE_SOURCE_DIR}/materials
                       ${CMAKE_SOURCE_DIR}/models
                       ${CMAKE_SOURCE_DIR}/music
                       ${CMAKE_SOURCE_DIR}/particles
                       ${CMAKE_SOURCE_DIR}/python
                       ${CMAKE_SOURCE_DIR}/shaders
                       ${CMAKE_SOURCE_DIR}/sounds)

    set(OD_DOC         ${CMAKE_SOURCE_DIR}/AUTHORS
                       ${CMAKE_SOURCE_DIR}/CREDITS
                       ${CMAKE_SOURCE_DIR}/LICENSE.md
                       ${CMAKE_SOURCE_DIR}/README.md
                       ${CMAKE_SOURCE_DIR}/RELEASE-NOTES.md)

    set(EXT_LIBS       # boost
                       ${BOOST_BIN_REL}
                       #CEGUI
                       ${DEPS_CEGUI_MAIN_BIN_REL}
                       ${DEPS_CEGUI_COREWINDOWRENDERERSET_BIN_REL}
                       ${DEPS_CEGUI_EXPATPARSER_BIN_REL}
                       ${DEPS_CEGUI_OGRERENDERER_BIN_REL}
                       # Ogre
                       ${DEPS_OGRE_MAIN_BIN_REL}
                       ${DEPS_OGRE_OVERLAY_BIN_REL}
                       ${DEPS_OGRE_RTSHADERSSYSTEM_BIN_REL}
                       ${DEPS_OGRE_PLUGIN_OCTREE_BIN_REL}
                       ${DEPS_OGRE_PLUGIN_PARTICLEFX_BIN_REL}
                       # SFML
                       ${DEPS_SFML_AUDIO_BIN_REL}
                       ${DEPS_SFML_NETWORK_BIN_REL}
                       ${DEPS_SFML_SYSTEM_BIN_REL}
                       # Dependencies
                       ${DEPS_OIS_BIN_REL}
                       ${DEPS_FREETYPE_BIN_REL}
                       ${DEPS_EXPAT_BIN_REL}
                       )
    # Optional renderers
    if(DEPS_OGRE_RENDER_GL_BIN_REL)
       set(EXT_LIBS ${EXT_LIBS} ${DEPS_OGRE_RENDER_GL_BIN_REL})
    endif()
    if(DEPS_OGRE_RENDER_D3D9_BIN_REL)
       set(EXT_LIBS ${EXT_LIBS} ${DEPS_OGRE_RENDER_D3D9_BIN_REL})
    endif()
    if(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS)
       set(EXT_LIBS ${EXT_LIBS} ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS})
    endif()

    # Install required game files: binary, configuration files and resources
    install(TARGETS ${PROJECT_BINARY_NAME}
            RUNTIME DESTINATION ${OD_BIN_PATH}
            PERMISSIONS OWNER_WRITE OWNER_READ OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    install(FILES ${OD_PLUGINSCFGFILE}
            DESTINATION ${OD_PLUGINS_CFG_PATH})
    install(FILES ${OD_RESOURCESFILE}
            DESTINATION ${OD_DATA_PATH})
    install(DIRECTORY ${OD_RESOURCES}
            DESTINATION ${OD_DATA_PATH})
    # Content packages of the private content repository (wings 2 to 6 and the room packages): installed next to the
    # wing 1 package
    if(MOREYA_CONTENT_DIR)
        install(DIRECTORY ${MOREYA_CONTENT_DIR}/
                DESTINATION ${OD_DATA_PATH}/levels/campaign)
    endif()

    # Additional distribution content (desktop file, icons, man page, doc)
    install(FILES ${OD_DOC}
            DESTINATION ${OD_BIN_PATH})

    # External libraries
    install(FILES ${EXT_LIBS}
            DESTINATION ${OD_BIN_PATH})
endif()
