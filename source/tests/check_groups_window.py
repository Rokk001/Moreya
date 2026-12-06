"""Check the group window of the keeper (combat system plan K3, W1-W5) without a running game and without compiling.

Pins what can be read from the files, with fixed expected values counted once for this branch:
  W1  the window gui/WindowGroups.layout is imported by the HUD, opened and closed by the HUD button GroupsButton (an
      icon button of the icon row above the minimap, like the Zivs button) and by key U, which no other code uses;
      the game mode creates, hides and updates it; a client without a keeper seat gets neither window nor button;
      Esc and the close button close it.
  W2  the parts of the window: 6 group rows (number, size, complete or not, missing roles, health of the group),
      the members of the chosen group in 5 rows (name, role, level, health, leader mark), the leader and the health of
      the group in its header, 3 rows of unassigned fighters with a scrollbar; the window reads only the
      CombatGroupsView of the seat update and never stores groups itself.
  W3  the switch Automatic / Manual sends askCombatGroupEdit setMode for the whole dungeon.
  W4  in manual mode: "+" of a group row moves the picked member or unassigned fighter into the group, "Out" takes a
      member out (group 0), "New group", "Remove group" and "Lead" send createGroup, removeGroup and setLeader; every
      edit is refused by the window in automatic mode and checked by the server (askCombatGroupEdit, all five
      operations).
  W5  the look of the chosen in-game sheet like the Zivs window: the sheet frame, the timber buttons of four states
      (OD/Button), the sheet scrollbars, list rows with the gold highlight of the Dungeonbook rows; only pictures that
      already exist in the atlases; relative areas inside and a window that fits every screen without shrinking.
  T1  the texts: every text of the window comes from the language packages (fixed English texts below).
The window layout, the HUD rows and the texts lie in the content packages (scripts/content_packages.py); without the
content the code is checked and the layout parts are named as not checked.

Calls (from the repository root):
  python source/tests/check_groups_window.py
"""
from pathlib import Path
import re
import sys
import time
import xml.etree.ElementTree as ET

STARTED = time.monotonic()
repo = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(repo / 'scripts'))
import content_packages  # noqa: E402
from lang_texts import english_texts  # noqa: E402
sys.dont_write_bytecode = True

WITH_CONTENT = content_packages.has_content(repo)
errors = []


def check(condition, message):
    """Collects a failed expectation."""
    if not condition:
        errors.append(message)


def read(path):
    """The text of a tracked file; a game data file also from the content packages, a mixed file joined with its own
    rows."""
    if content_packages.data_file(repo, path) is not None:
        return content_packages.read_text(repo, path)
    return (repo / path).read_text(encoding='utf-8')


NUMBER = r'(-?\d+(?:\.\d+)?)'
UDIM = r'\{' + NUMBER + ',' + NUMBER + r'\}'


def udims(value):
    """The (scale, offset) pairs of a CEGUI property value."""
    return [(float(a), float(b)) for a, b in re.findall(UDIM, value)]


def props(window):
    """The properties of a layout window as a dictionary."""
    return {p.get('name'): p.get('value') for p in window.findall('Property')}


def child(parent, name):
    """The direct child window of the given name, or None (an error is collected)."""
    for node in parent.findall('Window'):
        if node.get('name') == name:
            return node
    errors.append('missing part %s in %s' % (name, parent.get('name')))
    return None


def body(text, start, end):
    """The text from the first start marker up to the following end marker."""
    first = text.index(start)
    return text[first:text.index(end, first)]


# Fixed numbers of the window (counted once for this branch)
GROUP_ROWS = 6
MEMBER_ROWS = 5
UNASSIGNED_ROWS = 3
# 2 mode buttons, New group, Remove group, 6 "+", 5 "Lead", 5 "Out"
EXPECTED_TIMBER_BUTTONS = 20
EXPECTED_SCROLLBARS = 2
# The only pictures the window and its HUD button use: existing pictures of the Zivs window, the fighter icon of the
# creature tab and the lit progress segment of the skin
EXPECTED_IMAGES = {'OpenDungeonsIcons/WorkerHandInactive', 'OpenDungeonsIcons/WorkerHandActive',
                   'OpenDungeonsIcons/FighterButton', 'OpenDungeonsSkin/ProgressBarLitSegment'}
GROUP_ROW_PARTS = ('Highlight', 'Name', 'Size', 'State', 'Missing', 'Health', 'Separator', 'Button', 'Add')
MEMBER_ROW_PARTS = ('Highlight', 'Name', 'Role', 'Level', 'Health', 'HealthText', 'LeaderMark', 'Separator', 'Button',
                    'Lead', 'Out')
UNASSIGNED_ROW_PARTS = ('Highlight', 'Name', 'Role', 'Level', 'Health', 'HealthText', 'Separator', 'Button')
W = 'layout.window_groups.groups_window.'
# The English texts of the window (T1), fixed for this branch: 23 texts of the code, 14 texts of the layouts
ENGLISH = {
    'ui.groups.role.tank': 'Tank', 'ui.groups.role.melee': 'Melee', 'ui.groups.role.supporter': 'Supporter',
    'ui.groups.role.ranged': 'Ranged', 'ui.groups.role.healer': 'Healer', 'ui.groups.place.tank': 'Tank',
    'ui.groups.place.healer': 'Healer', 'ui.groups.place.damage': 'Damage dealer', 'ui.groups.group': 'Group {number}',
    'ui.groups.complete': 'Complete', 'ui.groups.incomplete': 'Incomplete', 'ui.groups.missing': 'Missing: {roles}',
    'ui.groups.missing.count': '{count} \u00d7 {role}', 'ui.groups.leader': 'Leader: {name}',
    'ui.groups.noleader': 'No leader', 'ui.groups.nogroup': 'No group', 'ui.groups.level': 'Level {level}',
    'ui.groups.health': 'Health {percent} %', 'ui.groups.summary': '{groups} groups, {unassigned} unassigned',
    'ui.groups.unassigned': 'Unassigned: {count}',
    'ui.groups.hint.automatic': 'Automatic: the game forms and improves the groups.',
    'ui.groups.hint.manual': 'Pick a creature, then press + at a group.',
    'ui.groups.add.tooltip': 'Put the picked creature into this group',
    W + 'text': 'Groups', W + 'mode_automatic.label.text': 'Automatic', W + 'mode_manual.label.text': 'Manual',
    W + 'new_group.text': 'New group', W + 'new_group.tooltip': 'Create an empty group (manual mode)',
    W + 'groups_title.text': 'Groups', W + 'remove_group.text': 'Remove group',
    W + 'remove_group.tooltip': 'Remove this group; its members become unassigned', W + 'leader_mark.text': 'Leader',
    W + 'lead.text': 'Lead', W + 'lead.tooltip': 'Make this member the leader of its group', W + 'out.text': 'Out',
    W + 'out.tooltip': 'Take this member out of its group', 'layout.mode_game.groups_button.tooltip': 'Groups (U)',
}
EXPECTED_CODE_KEYS = 23
EXPECTED_LAYOUT_KEYS = 14
HELP_LINE = ('  - U or the groups icon above the minimap opens the group window: groups, members, unassigned fighters, '
             'automatic or manual mode.')

code = read('source/render/GroupsWindow.cpp')
header = read('source/render/GroupsWindow.h')
game = read('source/modes/GameMode.cpp')

# --- W1: game mode, key U, HUD button, seat handling, Esc
check('mGroupsWindow.reset(new GroupsWindow(mRootWindow, *mGameMap));' in game, 'the game mode creates the window')
check('mGroupsWindow->hide();' in game and 'guiSheet->getChild("GroupsButton")->hide();' in game,
      'the game mode hides window and button at the start')
check('mGroupsWindow->update();' in game, 'the game mode updates the window every frame')
check(re.search(r'case OIS::KC_U:\s*mGroupsWindow->toggle\(\);\s*break;', game) is not None, 'key U toggles the window')
uses_of_u = 0
for path in sorted((repo / 'source').rglob('*.cpp')) + sorted((repo / 'source').rglob('*.h')):
    uses_of_u += len(re.findall(r'\bKC_U\b', path.read_text(encoding='utf-8', errors='replace')))
check(uses_of_u == 1, 'key U is used %d times in source/, expected 1 (only the group window)' % uses_of_u)
check('std::unique_ptr<GroupsWindow> mGroupsWindow;' in read('source/modes/GameMode.h'), 'GameMode holds the window')
check('${SRC}/render/GroupsWindow.cpp' in read('CMakeLists.txt'), 'CMakeLists.txt builds GroupsWindow.cpp')
check('"GroupsWindow"' in read('source/render/GuiSounds.cpp'), 'the window sounds when it opens and closes')
check('rootWindow->getChild("GroupsWindow")' in code and 'rootWindow->getChild("GroupsButton")' in code,
      'the window finds its layout window and the HUD button')
show = body(code, 'void GroupsWindow::show()', 'void GroupsWindow::hide()')
check('getSeat() == nullptr' in show and show.index('getSeat() == nullptr') < show.index('mWindow->show()'),
      'a client without a keeper seat gets no window')
update = body(code, 'void GroupsWindow::update()', 'bool GroupsWindow::onCloseClicked')
check('mButton->setVisible(keeper)' in update and 'keeper = (getSeat() != nullptr)' in update,
      'the HUD button belongs to a keeper only')
check('CEGUI::FrameWindow::EventCloseClicked' in code, 'Esc and the close button reach the window')
close = body(code, 'bool GroupsWindow::onCloseClicked', 'bool GroupsWindow::onButtonClicked')
check('hide();' in close and 'return true;' in close, 'Esc and the close button close the window')
toggle = body(code, 'void GroupsWindow::toggle()', 'void GroupsWindow::update()')
check('hide();' in toggle and 'show();' in toggle, 'toggle opens the closed and closes the open window')

# --- W2: the window shows only the stored view of the seat
check('seat->getCombatGroupsView()' in code, 'the window reads the groups of the seat update')
check('setCombatGroupsView' not in code, 'the window never stores groups itself')
for name, value in (('GROUP_ROWS', GROUP_ROWS), ('MEMBER_ROWS', MEMBER_ROWS), ('UNASSIGNED_ROWS', UNASSIGNED_ROWS)):
    check('static const std::size_t %s = %d;' % (name, value) in header, '%s is %d in GroupsWindow.h' % (name, value))
check('group.mMembers.size() >= CombatGroupRules::GROUP_SIZE' in code, 'a group is complete with the members of a full group')
check('getGroupHealth(*group)' in code and 'hp / maxHp' in code, 'the health of a group is its summed health share')
check('getMemberHealth(member)' in code, 'every member shows its health')
check('group->mMissingPlaces' in code or 'group.mMissingPlaces' in code, 'the missing roles come from the view')
for needle in ('row->getChild("LeaderMark")->setVisible(isLeader);', 'member->mName == group->mLeader',
               'view.mUnassigned', '"ui.groups.missing"', '"ui.groups.leader"', '"ui.groups.health"',
               '"ui.groups.level"', '"ui.groups.unassigned"', '"ui.groups.summary"'):
    check(needle in code, 'the window code misses ' + needle)

# --- W3 and W4: the edit commands, refused by the window in automatic mode and checked by the server
SENDS = {
    'sendCombatGroupMode(manual)': ('onModeClicked', 1),
    'sendCombatGroupCreate()': ('onNewGroupClicked', 1),
    'sendCombatGroupRemove(mSelectedGroup)': ('onRemoveGroupClicked', 1),
    'sendCombatGroupMove(mPicked, groupId)': ('onAddClicked', 1),
    'sendCombatGroupMove(name, 0)': ('onOutClicked', 1),
    'sendCombatGroupLeader(mSelectedGroup, name)': ('onLeadClicked', 1),
}
check(code.count('ODClient::getSingleton().sendCombatGroup') == len(SENDS),
      'the window sends %d group commands, expected %d' % (code.count('ODClient::getSingleton().sendCombatGroup'),
                                                           len(SENDS)))
handlers = re.split(r'\n(?=bool GroupsWindow::|void GroupsWindow::|std::|double GroupsWindow::|int32_t GroupsWindow::|'
                    r'const CombatGroupView\* GroupsWindow::|uint32_t GroupsWindow::)', code)
for call, (handler, count) in SENDS.items():
    found = [part for part in handlers if part.startswith('bool GroupsWindow::%s(' % handler)]
    check(len(found) == 1 and found[0].count(call) == count, '%s sends %s' % (handler, call))
    if handler != 'onModeClicked' and len(found) == 1:
        check('.mManual' in found[0] and found[0].index('.mManual') < found[0].index(call),
              '%s refuses its command in automatic mode' % handler)
client = read('source/network/ODClient.cpp')
for operation in ('setMode', 'moveMember', 'createGroup', 'removeGroup', 'setLeader'):
    check('CombatGroupOperation::%s' % operation in client, 'ODClient sends ' + operation)
    check('case CombatGroupOperation::%s:' % operation in read('source/network/ODServer.cpp'),
          'the server handles ' + operation)
server = read('source/game/CombatGroupManager.cpp')
for function in ('bool CombatGroupManager::moveMember', 'uint32_t CombatGroupManager::createGroup',
                 'bool CombatGroupManager::removeGroup', 'bool CombatGroupManager::setChosenLeader'):
    part = body(server, function, '\n}\n')
    check('isManualMode(seatId)' in part, function + ' is refused outside manual mode on the server')
check('target->mMembers.size() >= CombatGroupRules::GROUP_SIZE' in server, 'the server refuses a full group')

# --- T1: the texts
texts = english_texts(repo)
code_keys = set(re.findall(r'"(ui\.groups\.[a-z.]+)"', code))
check(len(code_keys) == EXPECTED_CODE_KEYS, 'the window code names %d text keys, expected %d' % (len(code_keys),
                                                                                                EXPECTED_CODE_KEYS))
check(code_keys == set(k for k in ENGLISH if k.startswith('ui.groups.')), 'the text keys of the code are the fixed ones')
if texts is None:
    content_packages.unchecked('check_groups_window', ['English texts of the language package lang-en'])
else:
    for key, value in sorted(ENGLISH.items()):
        check(texts.get(key) == value, 'English text %s is %r, expected %r' % (key, texts.get(key), value))
    check(HELP_LINE in texts.get('mode.game.help.camera.body', '').replace('\\n', '\n'),
          'the help of the game names key U and the groups icon')

# --- Layout (W2, W5)
LAYOUT_FILES = ('gui/WindowGroups.layout', 'gui/ODIcons.imageset', 'gui/ODSkin.imageset')
LAYOUT = all(content_packages.data_file(repo, path) is not None for path in LAYOUT_FILES)
if not LAYOUT:
    content_packages.unchecked('check_groups_window', [path for path in LAYOUT_FILES
                                                       if content_packages.data_file(repo, path) is None])
else:
    layout_text = read('gui/WindowGroups.layout')
    root = ET.fromstring(layout_text)
    window = root.find('Window')
    check(window is not None and window.get('name') == 'GroupsWindow' and window.get('type') == 'OD/SheetWindow',
          'the window is GroupsWindow in the sheet frame (OD/SheetWindow)')
    window_props = props(window)
    check(window_props.get('Text') == '@' + W + 'text', 'the window title is a text reference')
    check(window_props.get('Visible') == 'False', 'the window starts closed')
    for name in ('ModeAutomatic', 'ModeManual', 'NewGroup', 'Summary', 'GroupPanel', 'GroupsTitle', 'GroupRows',
                 'GroupScroll', 'MemberPanel', 'MembersTitle', 'LeaderText', 'GroupHealthText', 'GroupHealth',
                 'RemoveGroup', 'MemberRows', 'UnassignedPanel', 'UnassignedTitle', 'Hint', 'UnassignedRows',
                 'UnassignedScroll'):
        child(window, name)
    for mode in ('ModeAutomatic', 'ModeManual'):
        node = child(window, mode)
        if node is not None:
            child(node, 'Hand')
            child(node, 'Label')
    for rows, count, parts in (('GroupRows', GROUP_ROWS, GROUP_ROW_PARTS), ('MemberRows', MEMBER_ROWS, MEMBER_ROW_PARTS),
                               ('UnassignedRows', UNASSIGNED_ROWS, UNASSIGNED_ROW_PARTS)):
        container = child(window, rows)
        if container is None:
            continue
        check(len(container.findall('Window')) == count, '%s has %d rows, expected %d' % (
            rows, len(container.findall('Window')), count))
        for i in range(count):
            row = child(container, 'Row%d' % i)
            if row is None:
                continue
            for part in parts:
                child(row, part)
            # The row button lies under the buttons of the row, which come after it in the layout
            names = [node.get('name') for node in row.findall('Window')]
            for later in parts[parts.index('Button') + 1:]:
                check(later in names and 'Button' in names and names.index(later) > names.index('Button'),
                      '%s/Row%d: %s lies above the row button' % (rows, i, later))
    # W5: timber buttons, sheet scrollbars, gold highlights like the Dungeonbook rows, existing pictures only
    types = [node.get('type') for node in window.iter('Window')]
    check(types.count('OD/Button') == EXPECTED_TIMBER_BUTTONS, '%d timber buttons, expected %d' % (
        types.count('OD/Button'), EXPECTED_TIMBER_BUTTONS))
    check(types.count('OD/SheetScrollbar') == EXPECTED_SCROLLBARS, 'two sheet scrollbars')
    check(not any(t in ('OD/Listbox', 'OD/Scrollbar', 'OD/FrameWindow', 'OD/MultiColumnList') for t in types),
          'no widget of the old skin')
    for node in window.iter('Window'):
        if node.get('name') == 'Highlight':
            check(props(node).get('FrameColours') == 'tl:FFF2C860 tr:FFF2C860 bl:FFF2C860 br:FFF2C860',
                  'the highlight of a row is the gold frame of the Dungeonbook rows')
    hud = read('gui/ModeGame.layout')
    used_images = set(re.findall(r'"((?:OpenDungeonsIcons|OpenDungeonsSkin)/\w+)"', layout_text + code))
    button_node = None
    for node in ET.fromstring(hud).iter('Window'):
        if node.get('name') == 'GroupsButton':
            button_node = node
    if button_node is not None:
        used_images.add(props(button_node).get('NormalImage'))
    check(used_images == EXPECTED_IMAGES, 'the window uses the pictures %s, expected %s' % (sorted(used_images),
                                                                                           sorted(EXPECTED_IMAGES)))
    atlas = set()
    for imageset in ('gui/ODIcons.imageset', 'gui/ODSkin.imageset'):
        tree = ET.fromstring(read(imageset))
        atlas.update(tree.get('name') + '/' + image.get('name') for image in tree.findall('Image'))
    check(not sorted(used_images - atlas), 'pictures not in the atlases: %s' % sorted(used_images - atlas))
    # Every text of the layout is a text reference or has no letters
    for match in re.finditer(r'<Property name="(Text|TooltipText)" value="([^"]*)"', layout_text):
        value = match.group(2)
        check(value.startswith('@') or not re.search('[A-Za-z]', value), 'literal layout text ' + value)
        if value.startswith('@') and texts is not None:
            check(value[1:] in texts, 'layout text key %s has no English text' % value[1:])
    # The window fits every screen at UI scale 80, 100 and 120 percent without shrinking; the inside is relative
    area = udims(window_props['Area'])
    rel_w, off_w = area[2][0] - area[0][0], area[2][1] - area[0][1]
    rel_h, off_h = area[3][0] - area[1][0], area[3][1] - area[1][1]
    for screen_w, screen_h in ((640, 480), (1024, 768), (1920, 1200), (7680, 4320)):
        for user in (0.8, 1.0, 1.2):
            scale = min(screen_w / 1024.0, screen_h / 768.0) * user
            factor = 1.0
            if off_w * scale > 0 and rel_w < 1.0:
                factor = min(factor, max(0.0, (1.0 - rel_w) * screen_w) / (off_w * scale))
            if off_h * scale > 0 and rel_h < 1.0:
                factor = min(factor, max(0.0, (1.0 - rel_h) * screen_h) / (off_h * scale))
            width = rel_w * screen_w + off_w * scale * factor
            height = rel_h * screen_h + off_h * scale * factor
            check(width <= screen_w + 0.5 and height <= screen_h + 0.5, 'window off screen at %s' % (
                (screen_w, screen_h, user),))
            check(factor >= 0.999, 'window shrinks at %s' % ((screen_w, screen_h, user),))
    for node in window.iter('Window'):
        if node is window:
            continue
        node_props = props(node)
        if 'Area' in node_props:
            check(all(offset == 0 for _scale, offset in udims(node_props['Area'])), node.get('name') + ' uses pixels')
        if 'Font' in node_props:
            check(int(node_props['Font'].rsplit('-', 1)[1]) >= 8, node.get('name') + ' has a font too small to read')

# --- W1: the HUD button in the icon row above the minimap, like the Zivs button
if WITH_CONTENT:
    hud_root = ET.fromstring(read('gui/ModeGame.layout'))
    check('WindowGroups.layout' in [n.get('filename') for n in hud_root.iter('LayoutImport')],
          'the HUD imports WindowGroups.layout')
    nodes = {node.get('name'): node for node in hud_root.iter('Window')}
    button = nodes.get('GroupsButton')
    check(button is not None, 'HUD button GroupsButton is missing')
    if button is not None:
        button_props = props(button)
        check(button.get('type') == 'OD/GameTabButton', 'the HUD button is an icon button like the Zivs button')
        check(button_props.get('TooltipText') == '@layout.mode_game.groups_button.tooltip', 'tooltip of the HUD button')
        check(button_props.get('NavigationFrame') == 'True' and button_props.get('AlwaysOnTop') == 'True',
              'the HUD button is framed and on top like the Zivs button')
        box = [offset for _scale, offset in udims(button_props['Area'])]
        check(box == [292.0, -224.0, 332.0, -184.0], 'the HUD button sits at %s, expected right of the icon row' % box)
        for other in ('GoalsButton', 'ResearchButton', 'RoomManagerButton', 'SocialButton', 'WorkersButton',
                      'SandboxButton'):
            if other not in nodes:
                errors.append('HUD button %s is missing' % other)
                continue
            other_box = [offset for _scale, offset in udims(props(nodes[other])['Area'])]
            check(other_box[1] == box[1] and other_box[3] == box[3], other + ' is in the same row')
            check(other_box[2] <= box[0] or box[2] <= other_box[0], 'the groups icon covers ' + other)
else:
    content_packages.unchecked('check_groups_window', ['HUD button and import (own rows of gui/ModeGame.layout)'])

for error in errors:
    print('FAIL: ' + error)
print('ODP_TEST_PHASE {"name":"check","seconds":%.3f}' % (time.monotonic() - STARTED))
if errors:
    sys.exit(1)
print('OK: group window W1-W5 wired (key U, HUD button, %d+%d+%d rows, %d timber buttons, 6 edit commands, %d texts)' % (
    GROUP_ROWS, MEMBER_ROWS, UNASSIGNED_ROWS, EXPECTED_TIMBER_BUTTONS, EXPECTED_CODE_KEYS + EXPECTED_LAYOUT_KEYS))
