/*
 * Copyright (C) 2026 OpenDungeons Team
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#define BOOST_TEST_MODULE KeeperLines
#include "BoostTestTargetConfig.h"
#include "game/RaidRules.h"
#include "sound/KeeperLines.h"

#include <string>
#include <vector>

namespace
{
//! \brief The families of a queue: the playing line first, then the waiting ones.
std::vector<std::string> queueOf(const std::string& first, const std::string& second, const std::string& third)
{
    std::vector<std::string> queue;
    if(!first.empty())
        queue.push_back(first);
    if(!second.empty())
        queue.push_back(second);
    if(!third.empty())
        queue.push_back(third);
    return queue;
}

//! \brief Lets the countdown of the schedule run in steps of one tenth of a second for the given seconds and counts
//! the warnings, as RaidManager::advanceSchedule does every turn.
unsigned int countWarnings(RaidRules::Schedule& schedule, double seconds, double interval)
{
    unsigned int warnings = 0;
    const double step = 0.1;
    for(double passed = 0.0; passed < seconds; passed += step)
    {
        if(RaidRules::warningDue(schedule, step, 10.0))
            ++warnings;
        RaidRules::advance(schedule, step, interval);
    }
    return warnings;
}
}

//! Checks that only "Keeper/..." families are keeper lines (interface sounds are not)
BOOST_AUTO_TEST_CASE(KeeperFamiliesAreKeeperLines)
{
    BOOST_CHECK(KeeperLines::isKeeperLine(SoundRelativeKeeperStatements::HeartCritical));
    BOOST_CHECK(KeeperLines::isKeeperLine(SoundRelativeKeeperStatements::ArenaTooSmall));
    BOOST_CHECK(!KeeperLines::isKeeperLine("Interface/Click"));
    BOOST_CHECK(!KeeperLines::isKeeperLine("Keeper"));
}

//! Checks the repeat pauses: the long pause for the "pause" and frequent moments, the normal pause otherwise
BOOST_AUTO_TEST_CASE(RepeatPauses)
{
    BOOST_CHECK_EQUAL(KeeperLines::getRepeatPauseSeconds(SoundRelativeKeeperStatements::CreatureGhost), 60.0);
    BOOST_CHECK_EQUAL(KeeperLines::getRepeatPauseSeconds(SoundRelativeKeeperStatements::CreatureUnhappy), 60.0);
    BOOST_CHECK_EQUAL(KeeperLines::getRepeatPauseSeconds(SoundRelativeKeeperStatements::CasinoWin), 60.0);
    BOOST_CHECK_EQUAL(KeeperLines::getRepeatPauseSeconds(SoundRelativeKeeperStatements::ToiletQueue), 60.0);
    BOOST_CHECK_EQUAL(KeeperLines::getRepeatPauseSeconds(SoundRelativeKeeperStatements::HeartUnderAttack), 60.0);
    BOOST_CHECK_EQUAL(KeeperLines::getRepeatPauseSeconds(SoundRelativeKeeperStatements::Victory), 30.0);
    BOOST_CHECK_EQUAL(KeeperLines::getRepeatPauseSeconds(SoundRelativeKeeperStatements::CreatureNoBed), 30.0);
}

//! Checks that a line never plays twice at once and does not repeat within its pause, but may after it
BOOST_AUTO_TEST_CASE(NoRepeatWithinPause)
{
    KeeperLineGate gate;
    const std::string& bed = SoundRelativeKeeperStatements::CreatureNoBed;
    BOOST_CHECK(gate.accept(bed, queueOf("", "", "")));
    // The same family while it plays or waits
    gate.advance(40.0);
    BOOST_CHECK(!gate.accept(bed, queueOf(bed, "", "")));
    // Within the pause after it ended: the time of the drop above does not count as accepted
    KeeperLineGate second;
    BOOST_CHECK(second.accept(bed, queueOf("", "", "")));
    second.advance(29.0);
    BOOST_CHECK(!second.accept(bed, queueOf("", "", "")));
    second.advance(1.0);
    BOOST_CHECK(second.accept(bed, queueOf("", "", "")));
}

//! Checks that a full queue drops ordinary lines but keeps danger and end lines
BOOST_AUTO_TEST_CASE(FullQueueKeepsUrgentLines)
{
    KeeperLineGate gate;
    const std::vector<std::string> full = queueOf(SoundRelativeKeeperStatements::CreatureNoBed,
        SoundRelativeKeeperStatements::CreatureNoFood, SoundRelativeKeeperStatements::NewRoom);
    BOOST_CHECK_EQUAL(full.size(), 1 + KeeperLines::MAX_WAITING_LINES);
    BOOST_CHECK(!gate.accept(SoundRelativeKeeperStatements::NewSpell, full));
    BOOST_CHECK(gate.accept(SoundRelativeKeeperStatements::HeartCritical, full));
    BOOST_CHECK(gate.accept(SoundRelativeKeeperStatements::Victory, full));
    // A queue with room takes an ordinary line
    BOOST_CHECK(gate.accept(SoundRelativeKeeperStatements::NewSpell, queueOf(SoundRelativeKeeperStatements::NewRoom,
        "", "")));
}

//! Checks the warning before the gate opens: once before every raid group, about ten seconds before
BOOST_AUTO_TEST_CASE(RaidWarningBeforeEveryGroup)
{
    RaidRules::Schedule schedule;
    RaidRules::start(schedule, 3, 30.0, false);
    // First group after 30 s, then every 40 s: warnings at 20 s, 60 s and 100 s
    BOOST_CHECK_EQUAL(countWarnings(schedule, 19.0, 40.0), 0u);
    BOOST_CHECK_EQUAL(countWarnings(schedule, 2.0, 40.0), 1u);
    BOOST_CHECK_EQUAL(countWarnings(schedule, 120.0, 40.0), 2u);
    BOOST_CHECK(RaidRules::allArrived(schedule));
    BOOST_CHECK(!RaidRules::warningDue(schedule, 100.0, 10.0));
}

//! Checks that no warning comes without a countdown (Easy and Medium) or for a countdown that starts below ten seconds
BOOST_AUTO_TEST_CASE(RaidWarningOnlyWithCountdown)
{
    RaidRules::Schedule byKeeper;
    RaidRules::start(byKeeper, 2, 30.0, true);
    BOOST_CHECK_EQUAL(countWarnings(byKeeper, 60.0, 40.0), 0u);

    RaidRules::Schedule shortCountdown;
    RaidRules::start(shortCountdown, 1, 5.0, false);
    BOOST_CHECK_EQUAL(countWarnings(shortCountdown, 10.0, 40.0), 0u);
}
