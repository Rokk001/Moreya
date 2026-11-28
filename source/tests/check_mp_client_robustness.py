"""Multiplayer client robustness: lost server, pause in multiplayer, defeat exit, refused start, join port, room packages.

The runtime probe compiles source/network/MultiplayerClientRules.h and source/network/ContentPackageCheck.h as they are
and checks their decisions against fixed expected values (counted once on this branch: 8 session cases, 6 pause cases,
4 debriefing exits, 5 seat lists, 8 refusal reasons, 14 port inputs, 8 room package list bounds, 5 missing package
comparisons, 2 refusal messages, 7 package list reads; 67 checks). The wiring part checks that the client, the frame
listener, the defeat debriefing, the lobby (with the startGameRefused answer of the server), the join menu and the
room package lists of hello, loadLevel and clientRejected use these decisions. Use --source-only to skip the compiled
probe.
"""
from pathlib import Path
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts'))
import content_packages  # noqa: E402

#: The menu layouts are whole only with their own rows of the content (core-gui)
WITH_CONTENT = content_packages.has_content(ROOT)


def read(relative):
    """Returns a repository text file with LF line ends."""
    return (ROOT / relative).read_text(encoding='utf-8').replace('\r\n', '\n')


def function(text, signature):
    """Returns one complete function of a source text, found by its signature."""
    start = text.index(signature)
    end = text.index('{', start) + 1
    depth = 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]


PROBE = r'''
#include <iostream>
#include <string>
#include <vector>
#include "network/MultiplayerClientRules.h"
#include "network/ContentPackageCheck.h"

namespace R = MultiplayerClientRules;
namespace P = ContentPackageCheck;
int gChecks = 0;
int gFailures = 0;

//! \brief Counts one expectation and reports it when it fails.
void check(bool ok, const std::string& what)
{
    ++gChecks;
    if(!ok)
    {
        ++gFailures;
        std::cout << "FAIL " << what << std::endl;
    }
}

//! \brief Builds the choices of one lobby seat.
R::LobbySeatChoice seat(bool player, bool team, bool faction)
{
    R::LobbySeatChoice choice;
    choice.mPlayerChosen = player;
    choice.mTeamChosen = team;
    choice.mFactionChosen = faction;
    return choice;
}

//! \brief Reads a port with the default 32222 and returns -1 when it is refused.
long port(const std::string& text, uint32_t defaultPort = 32222)
{
    uint32_t value = 7;
    if(!R::parsePort(text, defaultPort, value))
        return value == 7 ? -1 : -2;
    return static_cast<long>(value);
}

//! \brief Stands in for ODPacket: keeps the written values in order and fails a read past the end.
struct FakePacket
{
    std::vector<std::string> mItems;
    size_t mRead = 0;
    bool mOk = true;

    //! \brief Writes a count.
    FakePacket& operator<<(uint32_t value) { mItems.push_back(std::to_string(value)); return *this; }
    //! \brief Writes a name.
    FakePacket& operator<<(const std::string& value) { mItems.push_back(value); return *this; }
    //! \brief Reads a count, failing past the end.
    FakePacket& operator>>(uint32_t& value)
    {
        if(mRead >= mItems.size()) { mOk = false; return *this; }
        value = static_cast<uint32_t>(std::stoul(mItems[mRead++]));
        return *this;
    }
    //! \brief Reads a name, failing past the end.
    FakePacket& operator>>(std::string& value)
    {
        if(mRead >= mItems.size()) { mOk = false; return *this; }
        value = mItems[mRead++];
        return *this;
    }
    //! \brief True while no read failed.
    operator bool() const { return mOk; }
};

//! \brief Builds a list of names from a text with names separated by spaces.
std::vector<std::string> names(const std::string& text)
{
    std::vector<std::string> list;
    std::string::size_type start = 0;
    while(start < text.size())
    {
        std::string::size_type end = text.find(' ', start);
        if(end == std::string::npos)
            end = text.size();
        if(end > start)
            list.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    return list;
}

//! \brief Reads a list from a packet holding the given items and returns whether the read succeeded.
bool readItems(const std::vector<std::string>& items, std::vector<std::string>& list)
{
    FakePacket packet;
    packet.mItems = items;
    list.push_back("stale");
    return P::readList(packet, list);
}

int main()
{
    // Session: network client, local server running, local server is the multiplayer host
    check(!R::isMultiplayerSession(false, false, false), "replay or no client: not multiplayer");
    check(!R::isMultiplayerSession(false, true, false), "no network client beside a single player server");
    check(!R::isMultiplayerSession(false, true, true), "no network client beside a multiplayer server");
    check(!R::isMultiplayerSession(false, false, true), "no network client, no server");
    check(R::isMultiplayerSession(true, false, false), "joined a remote server: multiplayer");
    check(!R::isMultiplayerSession(true, true, false), "local single player, loaded game or editor server: not multiplayer");
    check(R::isMultiplayerSession(true, true, true), "host of a multiplayer game: multiplayer");
    check(R::isMultiplayerSession(true, false, true), "remote server, stale host flag: multiplayer");

    // Pause: game started, paused, exit requested, multiplayer
    check(R::pauseStopsNetwork(true, true, false, false), "a paused single player game stops reading the server");
    check(!R::pauseStopsNetwork(true, true, false, true), "a paused multiplayer game keeps reading the server");
    check(!R::pauseStopsNetwork(false, true, false, false), "before the first turn the server is read");
    check(!R::pauseStopsNetwork(true, true, true, false), "an exit request is handled even while paused");
    check(!R::pauseStopsNetwork(true, false, false, false), "a running single player game reads the server");
    check(!R::pauseStopsNetwork(true, false, false, true), "a running multiplayer game reads the server");

    // Defeat debriefing: campaign active, multiplayer
    check(R::debriefingExit(true, false) == R::DebriefingExit::campaignMenu, "campaign: campaign menu");
    check(R::debriefingExit(true, true) == R::DebriefingExit::campaignMenu, "campaign wins over multiplayer");
    check(R::debriefingExit(false, true) == R::DebriefingExit::multiplayerSubMenu, "multiplayer: multiplayer sub-menu");
    check(R::debriefingExit(false, false) == R::DebriefingExit::skirmishSubMenu, "skirmish: skirmish sub-menu");

    // Lobby seats
    std::vector<R::LobbySeatChoice> seats;
    check(!R::areSeatsFilled(seats), "no seat: not filled");
    seats.push_back(seat(true, true, true));
    seats.push_back(seat(true, true, true));
    check(R::areSeatsFilled(seats), "two complete seats: filled");
    seats[1] = seat(false, true, true);
    check(!R::areSeatsFilled(seats), "a seat without player: not filled");
    seats[1] = seat(true, false, true);
    check(!R::areSeatsFilled(seats), "a seat without team: not filled");
    seats[1] = seat(true, true, false);
    check(!R::areSeatsFilled(seats), "a seat without faction: not filled");

    // The reason codes of startGameRefused are fixed on the wire, and each has its lobby message
    check(static_cast<int32_t>(StartGameRefusal::Reason::seatsIncomplete) == 0, "seats incomplete is sent as 0");
    check(static_cast<int32_t>(StartGameRefusal::Reason::notHost) == 1, "not the host is sent as 1");
    check(static_cast<int32_t>(StartGameRefusal::Reason::wrongState) == 2, "wrong state is sent as 2");
    check(std::string(R::startRefusedMessage(0)) == R::SEATS_NOT_FILLED_MESSAGE, "seats incomplete: the seat message");
    // The messages are text keys of the language files (their English texts are checked below)
    check(std::string(R::startRefusedMessage(1)) == "ui.multiplayer.not_host", "not the host: the host message");
    check(std::string(R::startRefusedMessage(2)) == "ui.multiplayer.wrong_state", "wrong state: the state message");
    check(std::string(R::startRefusedMessage(3)) == "ui.multiplayer.start_refused", "an unknown reason: the general message");
    check(std::string(R::startRefusedMessage(-1)) == "ui.multiplayer.start_refused", "a negative reason: the general message");

    // Join port
    check(port("") == 32222, "empty: the configured port");
    check(port("   ") == 32222, "only spaces: the configured port");
    check(port("", 0) == -1, "empty with an invalid configured port: refused");
    check(port("", 70000) == -1, "empty with a configured port above 65535: refused");
    check(port("32223") == 32223, "a typed port");
    check(port(" 4000 ") == 4000, "spaces around the port are ignored");
    check(port("1") == 1, "the lowest port");
    check(port("65535") == 65535, "the highest port");
    check(port("0") == -1, "port 0: refused");
    check(port("65536") == -1, "above 65535: refused");
    check(port("99999999999") == -1, "a long number: refused without overflow");
    check(port("12a") == -1, "letters: refused");
    check(port("-1") == -1, "a sign: refused");
    check(port("80 81") == -1, "two numbers: refused");

    // Room package lists: bounds of the lists on the wire
    check(P::MAX_PACKAGES == 64, "at most 64 package names");
    check(P::MAX_NAME_BYTES == 64, "at most 64 bytes per package name");
    check(P::isCountAllowed(64), "64 names are allowed");
    check(!P::isCountAllowed(65), "65 names are refused");
    check(P::isNameAllowed("Spa"), "a short name is allowed");
    check(!P::isNameAllowed(""), "an empty name is refused");
    check(P::isNameAllowed(std::string(64, 'a')), "a name of 64 bytes is allowed");
    check(!P::isNameAllowed(std::string(65, 'a')), "a name of 65 bytes is refused");

    // The packages of the server the client lacks; the server's packages govern
    check(P::findMissing(names("Tavern Spa"), names("Spa Tavern")).empty(), "same packages: nothing missing");
    check(P::findMissing(names("Tavern Spa GhostRoom"), names("Spa")) == names("GhostRoom Tavern"),
        "the missing packages, sorted");
    check(P::findMissing(names("Spa"), names("Spa Tavern Temple")).empty(), "a client with more packages is accepted");
    check(P::findMissing(names(""), names("")).empty(), "no packages on both sides: nothing missing");
    check(P::findMissing(names("Spa Spa"), names("")) == names("Spa"), "a duplicate name is missing once");

    // The message of the refused client
    check(P::missingMessage(names("GhostRoom Tavern")) == "Missing content package(s): GhostRoom, Tavern",
        "two missing packages");
    check(P::missingMessage(names("Spa")) == "Missing content package(s): Spa", "one missing package");

    // Reading and writing the lists
    FakePacket written;
    P::writeList(written, names("GhostRoom Spa"));
    std::vector<std::string> list;
    check(readItems(written.mItems, list) && list == names("GhostRoom Spa"), "a written list reads back");
    FakePacket empty;
    P::writeList(empty, std::vector<std::string>());
    check(readItems(empty.mItems, list) && list.empty(), "an empty list reads back empty");
    check(!readItems(names("65"), list) && list.empty(), "a count above the limit is refused");
    check(!readItems(names("2 Spa"), list) && list.empty(), "a list shorter than its count is refused");
    std::vector<std::string> longName = names("1");
    longName.push_back(std::string(65, 'a'));
    check(!readItems(longName, list) && list.empty(), "a name above the limit is refused");
    std::vector<std::string> emptyName = names("1");
    emptyName.push_back("");
    check(!readItems(emptyName, list) && list.empty(), "an empty name is refused");
    check(!readItems(std::vector<std::string>(), list) && list.empty(), "a packet without count is refused");

    std::cout << "CHECKS=" << gChecks << " FAILURES=" << gFailures << std::endl;
    return gFailures == 0 && gChecks == 67 ? 0 : 1;
}
'''


def compile_probe():
    """Compiles and runs the rules probe without building the game."""
    started = time.monotonic()
    with tempfile.TemporaryDirectory(prefix='odp-mp-client-robustness-') as directory:
        work = Path(directory)
        (work / 'check.cpp').write_text(PROBE, encoding='utf-8')
        args = ['cl', '/nologo', '/EHsc', '/MD', '/O2', '/W3',
                '/I' + str(ROOT / 'source'), 'check.cpp', '/Fecheck.exe']
        if shutil.which('cl'):
            subprocess.run(args, cwd=work, check=True, stdout=subprocess.DEVNULL)
        else:
            vcvars = Path(os.environ['ProgramFiles(x86)']) / 'Microsoft Visual Studio/18/BuildTools/VC/Auxiliary/Build/vcvars64.bat'
            batch = work / 'compile.cmd'
            batch.write_text('@echo off\ncall "' + str(vcvars) + '" >nul\n' +
                             subprocess.list2cmdline(args) + '\nexit /b %errorlevel%\n', encoding='utf-8')
            subprocess.run(['cmd', '/d', '/c', str(batch)], cwd=work, check=True, stdout=subprocess.DEVNULL)
        print('ODP_TEST_PHASE {"name":"compile","seconds":%.3f}' % (time.monotonic() - started))
        started = time.monotonic()
        subprocess.run([str(work / 'check.exe')], cwd=work, check=True, timeout=30)
        print('ODP_TEST_PHASE {"name":"probe","seconds":%.3f}' % (time.monotonic() - started))


# 1. Lost server: the client stops itself once in multiplayer, the frame listener returns to the main menu
client = read('source/network/ODClient.cpp')
lost = function(client, 'void ODClient::playerDisconnected()')
assert lost.index('if(isMultiplayerSession())') < lost.index('disconnect();') < lost.index('mServerLost = true;') \
    < lost.index('return;') < lost.index('addEventMessage('), 'multiplayer stops the client before the old event message'
session = function(client, 'bool ODClient::isMultiplayerSession()')
assert 'getSource() == ODSource::network' in session and 'ServerMode::ModeGameMultiPlayer' in session \
    and 'MultiplayerClientRules::isMultiplayerSession(' in session
consume = function(client, 'bool ODClient::consumeServerLost()')
assert 'mServerLost = false;' in consume
assert 'mServerLost(false)' in client
listener = read('source/render/ODFrameListener.cpp')
queued = function(listener, 'bool ODFrameListener::frameRenderingQueued(')
assert '(currentTurn != -1) && (mGameMap->getGamePaused()) && (!mExitRequested)' not in queued
socket = queued.index('processClientSocketMessages(0);')
assert queued.index('MultiplayerClientRules::pauseStopsNetwork(') < socket, 'the pause decision comes before the socket read'
assert 'isMultiplayerSession()' in queued[:socket]
assert socket < queued.index('consumeServerLost()') < queued.index('returnToMenuAfterLostServer();') \
    < queued.index('processClientNotifications();'), 'the lost server is handled right after the socket read'
back = function(listener, 'void ODFrameListener::returnToMenuAfterLostServer()')
assert 'refusal.empty() ? Translation::tr(MultiplayerClientRules::LOST_SERVER_MESSAGE) : refusal' in back
assert back.index('consumeRefusalMessage()') < back.index('setMainMenuNotice(') \
    < back.index('requestMainMenuWithMultiplayerSubMenu();')
print('LOST SERVER OK: one disconnect, one return to the main menu with its message')

# 1b. Room packages: the hello names the client's packages, loadLevel limits the rooms to the server's, a join refused
# for missing packages returns to the multiplayer menu with their names, and a disconnect removes the limit
connect = function(client, 'bool ODClient::connect(')
assert connect.index('RoomPackages::clearServerPackages();') < connect.index('ODSocketClient::connect(') \
    < connect.index('ContentPackageCheck::writeList(packSend, RoomPackages::getAvailablePackageNames());') \
    < connect.index('send(packSend);'), 'the hello names the room packages of the client'
load_level = client[client.index('case ServerNotificationType::loadLevel:'):]
load_level = load_level[:load_level.index('createNewMap(')]
assert load_level.index('packetReceived >> odVersion') < load_level.index('ContentPackageCheck::readList(packetReceived, serverPackages)') \
    < load_level.index('RoomPackages::setServerPackages(serverPackages);'), 'loadLevel limits the rooms to the server\'s'
rejected = client[client.index('case ServerNotificationType::clientRejected:'):]
rejected = rejected[:rejected.index('\n        case ServerNotificationType::')]
assert rejected.index('ContentPackageCheck::readList(packetReceived, missingPackages)') \
    < rejected.index('mRefusalMessage = Translation::tr("ui.multiplayer.missing_packages",') \
    < rejected.index('disconnect();') < rejected.index('mServerLost = true;') < rejected.index('mode->goBack();'), \
    'a join refused for missing room packages stops the client before the lobby rejection'
assert 'RoomPackages::clearServerPackages();' in function(client, 'void ODClient::disconnect(') \
    and 'RoomPackages::clearServerPackages();' in function(client, 'bool ODClient::replay(')
assert 'mRefusalMessage.clear();' in function(client, 'std::string ODClient::consumeRefusalMessage()')
print('ROOM PACKAGES OK: hello list, server limit, refusal message and limit removed on disconnect')

# 2. The main menu shows the message once and opens the multiplayer sub-menu after its flight
menu = read('source/modes/MenuModeMain.cpp')
activate = function(menu, 'void MenuModeMain::activate()')
assert activate.index('consumeSkirmishSubMenuRequest()') < activate.index('consumeMultiplayerSubMenuRequest()') \
    < activate.index('consumeMainMenuNotice()') < activate.index('giveFocus();')
assert 'noticeText->setVisible(!notice.empty());' in activate and 'mMultiplayerSubMenuPending = true;' in activate
assert 'mSkirmishSubMenuPending || mMultiplayerSubMenuPending' in activate
assert 'toggleSubMenu(WINDOW_MULTIPLAYER);' in function(menu, 'void MenuModeMain::onFrameStarted(')
# The exit screen (ADVERTISMENT) that cleared the pending sub-menus in changeModeAfterFlight was removed from the game;
# no path to it is left that could keep a pending sub-menu.
assert 'ADVERTISMENT' not in function(menu, 'bool MenuModeMain::changeModeAfterFlight(')
assert 'const std::string TEXT_NOTICE = "NoticeText";' in menu
if WITH_CONTENT:
    main_layout = ET.fromstring(content_packages.read_text(ROOT, 'gui/MenuMain.layout'))
    notice = [w for w in main_layout.iter('Window') if w.get('name') == 'NoticeText']
    assert len(notice) == 1 and notice[0].get('type') == 'OD/StaticText'
    assert {p.get('name'): p.get('value') for p in notice[0].findall('Property')}.get('Visible') == 'False'
print('MAIN MENU OK: hidden notice text, multiplayer sub-menu after the arrival flight')

# 3. The defeat debriefing of a multiplayer game leads to the multiplayer sub-menu
confirm = function(read('source/modes/GameMode.cpp'), 'bool GameMode::onClickDefeatDebriefingConfirm(')
assert 'MultiplayerClientRules::debriefingExit(' in confirm and 'ODClient::getSingleton().isMultiplayerSession()' in confirm
assert 'requestMainMenuWithMultiplayerSubMenu();' in confirm and 'requestMainMenuWithSkirmishSubMenu();' in confirm \
    and 'MENU_CAMPAIGN' in confirm
print('DEBRIEFING OK: campaign, multiplayer and skirmish exits')

# 4. The lobby shows the loading picture only in single player and shows at once why the server refused the start
seats = read('source/modes/MenuModeConfigureSeats.cpp')
launch = function(seats, 'bool MenuModeConfigureSeats::launchSelectedButtonPressed(')
multiplayer = launch.index('if(ODClient::getSingleton().isMultiplayerSession())')
picture = launch.index('LoadingScreen loading;')
assert multiplayer < launch.index('areSeatsFilled(collectSeatChoices())') < launch.index('SEATS_NOT_FILLED_MESSAGE') \
    < launch.index('ClientNotificationType::seatConfigurationSet') < picture, \
    'in multiplayer the start is only asked for with filled seats, without the loading picture'
assert launch.count('LoadingScreen loading;') == 1
# The server answers a refused start, so the lobby has no timeout any more
assert 'void MenuModeConfigureSeats::onFrameStarted(' not in seats and 'mLaunchPending' not in seats
refused = function(seats, 'void MenuModeConfigureSeats::showStartRefused(int32_t reasonValue)')
assert refused.index('LoadingScreen::finish();') < refused.index(
    'showLobbyMessage(Translation::tr(MultiplayerClientRules::startRefusedMessage(reasonValue)));')
assert 'void showStartRefused(int32_t reasonValue);' in read('source/modes/MenuModeConfigureSeats.h')
answer = client[client.index('case ServerNotificationType::startGameRefused:'):]
answer = answer[:answer.index('\n        case ServerNotificationType::')]
assert answer.index('if(!(packetReceived >> reasonValue))') < answer.index('ModeManager::ModeType::MENU_CONFIGURE_SEATS') \
    < answer.index('mode->showStartRefused(reasonValue);'), 'the client reads the reason and shows it in the lobby'
choices = function(seats, 'MenuModeConfigureSeats::collectSeatChoices()')
for prefix in ('COMBOBOX_PLAYER_PREFIX', 'COMBOBOX_TEAM_ID_PREFIX', 'COMBOBOX_PLAYER_FACTION_PREFIX'):
    assert prefix in choices, prefix
print('LOBBY OK: no loading picture before a multiplayer start, messages for unfilled seats and the refusal reason')

# 5. The join menu has an optional, validated port
client_menu = read('source/modes/MenuModeMultiplayerClient.cpp')
pressed = function(client_menu, 'bool MenuModeMultiplayerClient::clientButtonPressed(')
assert pressed.index('MultiplayerClientRules::parsePort(') < pressed.index('INVALID_PORT_MESSAGE') \
    < pressed.index('ODClient::getSingleton().connect(ip, static_cast<int>(port)'), 'the port is checked before connecting'
assert 'getNetworkPort()' in pressed and 'getNetworkPort()' in function(client_menu, 'void MenuModeMultiplayerClient::activate()')
assert 'const std::string Gui::MPM_EDIT_PORT = "LevelWindowFrame/PortEdit";' in read('source/render/Gui.cpp')
if WITH_CONTENT:
    frame_window = [w for w in ET.fromstring(content_packages.read_text(ROOT, 'gui/MenuMultiplayerClient.layout')).iter('Window')
                    if w.get('name') == 'LevelWindowFrame'][0]
    children = {w.get('name'): w.get('type') for w in frame_window.findall('Window')}
    assert children.get('PortEdit') == 'OD/Editbox' and children.get('PortText') == 'OD/StaticText'
print('JOIN MENU OK: optional port field, validated before connecting')

assert re.search(r'\bauto\b', PROBE) is None and re.search(r'\bauto\b', read('source/network/MultiplayerClientRules.h')) is None
assert re.search(r'\bauto\b', read('source/network/ContentPackageCheck.h')) is None

# The messages of MultiplayerClientRules.h and of a join refused for missing packages are text keys; their English
# texts are the messages of before
if WITH_CONTENT:
    import language_package_texts  # noqa: E402
    english = language_package_texts.english(ROOT)
    rules = read('source/network/MultiplayerClientRules.h')
    for name, key, text in (
            ('LOST_SERVER_MESSAGE', 'ui.multiplayer.lost_server', 'The connection to the server was lost.'),
            ('SEATS_NOT_FILLED_MESSAGE', 'ui.multiplayer.seats_not_filled',
             'Every seat needs a player, a team and a faction before the game can start.'),
            ('NOT_HOST_MESSAGE', 'ui.multiplayer.not_host', 'Only the host can start the game.'),
            ('WRONG_STATE_MESSAGE', 'ui.multiplayer.wrong_state', 'The game cannot be started now.'),
            ('START_REFUSED_MESSAGE', 'ui.multiplayer.start_refused', 'The server did not start the game.'),
            ('INVALID_PORT_MESSAGE', 'ui.multiplayer.invalid_port', 'Please enter a port from 1 to 65535.'),
            (None, 'ui.multiplayer.missing_packages', 'Missing content package(s): {packages}')):
        assert name is None or 'const char* const %s = "%s";' % (name, key) in rules, name
        assert english.get(key) == text, key
    print('MESSAGES OK: the messages are text keys with the English texts of before')

if not WITH_CONTENT:
    content_packages.unchecked('check_mp_client_robustness', [
        'notice text of gui/MenuMain.layout and port field of gui/MenuMultiplayerClient.layout (own rows)',
        'English texts of the multiplayer messages'])
if '--source-only' not in sys.argv:
    compile_probe()
print('check_mp_client_robustness: ok')
