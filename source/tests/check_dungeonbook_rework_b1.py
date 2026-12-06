"""Static check of the Dungeonbook rework after owner check build 0.7.3.37 (decision 664, package B1).

No game and no compiler needed. Targets: book-variant-2.png (pages of one creature) and book-switch-variant-1.png (start
page) in ingame-qs-8/m1/ below ODP_ASSETS_SRC.

1. Whole book: start page with the creature list left and the all-creature feed right, the pages of one creature with
   the bottom navigation; framed panels with the thin rust frame of the concepts.
2. Profile: portrait left, data in the middle, posts right. The portrait lies over nothing: the build 37 portrait
   used HorizontalAlignment Centre, a window alignment in CEGUI, so it was centred in the page and covered the name,
   the health and XP bars and the handle. The boxes below are computed WITH the CEGUI alignment rules.
   The left column holds only the portrait; the posts are the right column of 2 x 3 pictures (book-variant-2, plan
   INGAME-QS-11 K1).
3. Inventory: no slot (Left Hand and Armour included) touches the portrait.
4. Feed: every post row of both feeds has a picture: the painted scene of its post kind (DungeonbookIcons/Post*,
   decision 710; check_dungeonbook_post_pictures.py checks the scenes), the portrait only for an unknown kind. Names,
   level, age and post texts are set in full and word wrap (decision 732), as do the names of the creature list.
5. Sizes: pictures, post thumbnails and portraits keep a readable size at 640x480, 1920x1200 and 7680x4320 with the UI
   scale 80 % and 120 % (check_dungeonbook_profile_layout.py measures the texts of all pages at the same sizes).

The layout and the icon imageset are content (core-gui package, found through scripts/content_packages.py); every part
measures the layout, so without the content the removed shared page is checked absent and the rest is named as not
checked.
"""
from pathlib import Path
import re
import sys
import xml.etree.ElementTree as ET

repo = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(repo / 'scripts'))
import content_packages  # noqa: E402

# Absent from the public tree and from every content package
assert content_packages.data_file(repo, 'gui/WindowCreatureProfilePage.layout') is None
missing_content = [name for name in ('gui/WindowSocial.layout', 'gui/DungeonbookIcons.imageset')
                   if content_packages.data_file(repo, name) is None]
if missing_content:
    content_packages.unchecked('check_dungeonbook_rework_b1', missing_content)
    sys.exit(0)
layout_text = content_packages.read_layout_text(repo, 'gui/WindowSocial.layout')
book = ET.fromstring(layout_text).find('Window')
social = (repo / 'source/render/SocialWindow.cpp').read_text()
header = (repo / 'source/render/SocialWindow.h').read_text()


def props(element):
    return {p.get('name'): p.get('value') for p in element.findall('Property')}


def collect(element, box, path, out):
    """Absolute boxes (fractions of the frame client) with the CEGUI rules for HorizontalAlignment and
    VerticalAlignment: Centre puts the window in the middle of its parent, the area position is an offset from there."""
    for child in element.findall('Window'):
        p = props(child)
        dims = [float(a) for a, _ in re.findall(r'\{(-?[0-9.]+),(-?[0-9.]+)\}', p['Area'])]
        x0, y0, x1, y1 = dims
        width, height = box[2] - box[0], box[3] - box[1]
        w, h = (x1 - x0) * width, (y1 - y0) * height
        left = box[0] + x0 * width
        top = box[1] + y0 * height
        if p.get('HorizontalAlignment') == 'Centre':
            left = box[0] + (width - w) / 2 + x0 * width
        if p.get('VerticalAlignment') == 'Centre':
            top = box[1] + (height - h) / 2 + y0 * height
        absolute = (left, top, left + w, top + h)
        name = (path + '/' if path else '') + child.get('name')
        out[name] = (absolute, child)
        collect(child, absolute, name, out)


boxes = {}
collect(book, (0.0, 0.0, 1.0, 1.0), '', boxes)


def overlaps(a, b):
    return a[0] < b[2] - 1e-9 and b[0] < a[2] - 1e-9 and a[1] < b[3] - 1e-9 and b[1] < a[3] - 1e-9


RUST = 'tl:FF6E4A2C tr:FF6E4A2C bl:FF6E4A2C br:FF6E4A2C'


def framed(name):
    p = props(boxes[name][1])
    return p.get('FrameEnabled') == 'True' and p.get('FrameColours') == RUST


# 1. Whole book
home = 'HomePage'
assert boxes['HomePage/ListRows'][0][2] <= boxes['HomePage/FeedRows'][0][0], 'start page: list left, feed right'
assert props(boxes['HomePage/FeedTitle'][1])['Text'] == 'All-Creature Feed'
assert framed('HomePage/ListPanel') and framed('HomePage/FeedPanel'), 'list and feed sit in framed panels'
assert boxes['HomePage/ListPanel'][0][2] <= boxes['HomePage/FeedPanel'][0][0], 'the two panels do not overlap'
for row in range(7):
    assert framed('HomePage/ListRows/Row%d/PortraitFrame' % row), 'list portraits are framed'
nav = boxes['NavBar'][0]
for page in ('FeedPage', 'ProfilePage', 'ValuesPage', 'InventoryPage'):
    assert boxes[page][0][3] <= nav[1] + 1e-6, page + ' ends above the bottom navigation (variant 2)'
assert props(boxes['FeedPage/FeedTitle'][1])['Text'] == 'Feed'
print('1. whole book: start page list left / feed right in framed panels, bottom navigation on every page')

# 2. Profile: portrait left, social data right, six posts below; the portrait covers nothing
portrait = boxes['ProfilePage/Portrait']
pp = props(portrait[1])
assert 'HorizontalAlignment' not in pp and 'VerticalAlignment' not in pp, \
    'the portrait frame must be placed at its area, not centred in the page (build 37 bug)'
assert framed('ProfilePage/Portrait')
clip = boxes['ProfilePage/Portrait/Clip']
image = props(boxes['ProfilePage/Portrait/Clip/Image'][1])
assert clip[1].get('type') == 'DefaultWindow' and image.get('ClippedByParent', 'True') == 'True', \
    'the picture is clipped by the frame, nothing of it reaches the text'
# The square portrait of the concept became the 8:9 passport photo (plan PROFILE-AND-LOADING-IMAGES P8): the picture
# fills its 8:9 clip in the 8:9 frame, never stretched
assert image['AspectMode'] == 'Expand' and image['AspectRatio'] == '0.888889', '8:9 passport photo, filled like the concept'
assert pp.get('AspectMode') == 'Shrink' and pp.get('AspectRatio') == '0.888889', 'the frame itself is 8:9'
assert 'page->getChild("Portrait/Clip/Image")' in social
middle = ('NameText', 'AgeLabel', 'AgeValue', 'GenderValue', 'RelationshipValue', 'OriginValue', 'JobValue',
          'PathValue', 'SkillsLabel', 'SkillsValue', 'QuoteText')
right = ['PostsTitle'] + ['PostThumb%d' % i for i in range(6)] + ['PostsEmpty']
for name in middle + tuple(right):
    assert not overlaps(portrait[0], boxes['ProfilePage/' + name][0]), ('the portrait lies over', name)
    assert boxes['ProfilePage/' + name][0][0] >= portrait[0][2] - 1e-9, name + ' is right of the portrait'
for name in middle[1:]:
    assert boxes['ProfilePage/' + name][0][2] <= boxes['ProfilePage/ColumnRule'][0][0] + 1e-9, name + ' in the middle'
for name in right:
    assert boxes['ProfilePage/' + name][0][0] >= boxes['ProfilePage/ColumnRule'][0][2] - 1e-9, name + ' right'
# The book fills its own rows; no shared page with bars and links sits in it any more
assert content_packages.data_file(repo, 'gui/WindowCreatureProfilePage.layout') is None and \
    'SocialHolder' not in layout_text
# The left column holds the portrait and below it the social lines of the creature (owner decision 2026-11-18:
# likes, dislikes, friends, foe, buffs and debuffs, the remarks of the picture); nothing lies over the portrait
left_column = [n for n in boxes if n.startswith('ProfilePage/') and n.count('/') == 1
               and boxes[n][0][0] < portrait[0][2] - 1e-9]
social_lines = ['ProfilePage/' + n for n in ('LikesText', 'DislikesText', 'FriendsText', 'FoeText', 'EffectLine0',
                                              'EffectLine1', 'EffectLine2', 'RemarksText')]
assert sorted(left_column) == sorted(['ProfilePage/Portrait'] + social_lines), left_column
for name in social_lines:
    assert boxes[name][0][1] >= portrait[0][3] - 1e-9, name + ' lies below the portrait'
# Six pictures of the newest posts as two columns of three rows below "Posts"
thumbs = [boxes['ProfilePage/PostThumb%d' % i][0] for i in range(6)]
for i, a in enumerate(thumbs):
    assert framed('ProfilePage/PostThumb%d' % i) and 'ProfilePage/PostThumb%d/Clip/Image' % i in boxes
    for b in thumbs[i + 1:]:
        assert not overlaps(a, b), 'post pictures overlap'
    assert a[1] >= boxes['ProfilePage/PostsTitle'][0][3] - 1e-9, 'the pictures are below "Posts"'
for row in range(3):
    left, right_thumb = thumbs[2 * row], thumbs[2 * row + 1]
    assert abs(left[1] - right_thumb[1]) < 1e-9 and left[2] <= right_thumb[0], 'two pictures side by side'
    if row:
        assert thumbs[2 * row - 2][3] <= left[1], 'three rows from top to bottom'
assert 'MAX_OWN_POSTS = 6' in social
posts = social[social.index('// The posts of the creature'):social.index('//! \\brief Fills the values sheet')]
for fragment in ('findPostPicture(*it)', 'thumb->setTooltipText(', '->setVisible(false)', '"PostsEmpty"',
                 'trWith("ui.dungeonbook.posts", "count", std::to_string(count))'):
    assert fragment in posts, fragment
print('2. profile: portrait left without window centring, social data in the middle, 2 x 3 post pictures right')

# 3. Inventory: the slots stay right of the portrait
inv = boxes['InventoryPage/Portrait']
ip = props(inv[1])
assert 'HorizontalAlignment' not in ip and 'VerticalAlignment' not in ip, 'inventory portrait centred in the page'
assert 'page->getChild("Portrait/Clip/Image")' in social[social.index('void SocialWindow::refreshInventory'):]
for i in range(13):
    slot = boxes['InventoryPage/SlotBox%d' % i]
    assert not overlaps(inv[0], slot[0]), ('slot over the portrait', props(boxes['InventoryPage/SlotBox%d/Label' % i][1])['Text'])
    assert slot[0][0] >= inv[0][2], 'every slot is right of the portrait'
for name in ('HintText', 'PotionsLabel', 'InventoryLabel'):
    assert not overlaps(inv[0], boxes['InventoryPage/' + name][0]), name
# head above left hand / armour / right hand, boots and ring below (book-variant-2)
head, right_hand, left_hand, armour, boots, ring = (boxes['InventoryPage/SlotBox%d' % i][0] for i in (2, 0, 1, 3, 4, 5))
assert head[3] <= armour[1] and abs(head[0] - armour[0]) < 1e-9
assert left_hand[2] <= armour[0] and armour[2] <= right_hand[0] and abs(left_hand[1] - right_hand[1]) < 1e-9
assert armour[3] <= boots[1] and boots[2] <= ring[0]
print('3. inventory: Left Hand, Armour and all other slots right of the portrait, variant 2 arrangement')

# 4. Feed: every post has a picture
for page in ('HomePage', 'FeedPage'):
    for row in range(3):
        base = '%s/FeedRows/Row%d' % (page, row)
        picture = boxes[base + '/Picture']
        assert framed(base + '/Picture') and base + '/Picture/Clip/Image' in boxes, base
        assert picture[0][1] >= boxes[base + '/Text'][0][3] - 1e-9, 'the picture sits below the text'
        assert not overlaps(picture[0], boxes[base + '/Portrait'][0]), 'the picture leaves the portrait free'
        assert picture[0][3] <= boxes[base][0][3] + 1e-9, 'the picture stays inside its row'
        # decision 732: name, level, age and post text in full, word wrapped (no "..."); the head stays above the text
        for part in ('Head', 'Text'):
            assert props(boxes[base + '/' + part][1])['HorzFormatting'].startswith('WordWrap'), base + '/' + part
        assert boxes[base + '/Head'][0][3] <= boxes[base + '/Text'][0][1] + 1e-9, base
feed = social[social.index('void SocialWindow::rebuildFeed'):social.index('void SocialWindow::refreshPage')]
assert 'setImage(picture->getChild("Clip/Image"), findPostPicture(post));' in feed
assert 'escapeMarkup(profile.getFullName()) +\n            FEED_TIME_COLOUR' in feed and 'escapeMarkup(text)));' in feed
for shortening in ('elideToWidth', 'fitTextToWindow', '"..."', 'getTextExtent'):
    assert shortening not in feed, 'the feed shortens its texts: ' + shortening
# the list rows: the whole name word wrapped on two lines above level and mood
for row in range(7):
    base = 'HomePage/ListRows/Row%d/' % row
    assert props(boxes[base + 'Name'][1])['HorzFormatting'] == 'WordWrapLeftAligned', base
    for part in ('Level', 'MoodIcon', 'Mood'):
        assert boxes[base + 'Name'][0][3] <= boxes[base + part][0][1] + 1e-9, (base, part)
        assert boxes[base + part][0][3] <= boxes['HomePage/ListRows/Row%d' % row][0][3] + 1e-9, (base, part)
assert 'const CEGUI::Image* findPostPicture(const social::Post& post) const;' in header
finder = social[social.index('const CEGUI::Image* SocialWindow::findPostPicture'):]
finder = finder[:finder.index('\n}\n')]
assert 'return findPortrait(post.mCreature, post.mClassName, post.mIsWorker, false);' in finder, \
    'a post of an unknown kind shows the portrait of the creature'
assert 'images.isDefined("DungeonbookIcons/" + name)' in finder, 'only shipped pictures are used'
icons = {i.get('name') for i in ET.parse(content_packages.resolve(repo, 'gui/DungeonbookIcons.imageset')).getroot().findall('Image')}
pictures = social[social.index('std::string roomPictureName('):social.index('//! \\brief Sets the whole plain text')]
used = set(re.findall(r'return "(\w+)";', pictures)) | set(re.findall(r'\? "(\w+)"', pictures))
assert used, 'no pictures found'
for name in used:
    assert name in icons, name + ' is not a picture of the game'
categories = set(re.findall(r'^\s+(\w+),', (repo / 'source/social/PostLog.h').read_text().split('enum class PostCategory')[1]
                            .split('};')[0], re.M))
for category in re.findall(r'PostCategory::(\w+):', pictures):
    assert category in categories, category
rooms = (repo / 'source/rooms/RoomType.h').read_text()
for room in re.findall(r'RoomType::(\w+):', pictures):
    assert re.search(r'\b%s\b' % room, rooms), room
print('4. feed: every post row of both feeds has a picture (%d painted post scenes, portrait otherwise)' % len(used))

# 4b. Values (owner decision 816): Strength, Dexterity, Life and Mana side by side in ONE row as in book-variant-2,
# between the portrait ring and the combat block, each cell with the label on top and the rounded value below
attribute_names = ('Strength', 'Dexterity', 'Life', 'Mana')
cells = [boxes['ValuesPage/' + name] for name in attribute_names]
for name, (cell, element) in zip(attribute_names, cells):
    p = props(element)
    assert 'HorizontalAlignment' not in p and 'VerticalAlignment' not in p, name + ' is placed at its area'
    assert abs(cell[1] - cells[0][0][1]) < 1e-9 and abs(cell[3] - cells[0][0][3]) < 1e-9, name + ' leaves the one row'
    assert p['HorzFormatting'] == 'CentreAligned' and p['VertFormatting'] == 'CentreAligned', name
for (a, _), (b, _) in zip(cells, cells[1:]):
    assert a[2] <= b[0] and not overlaps(a, b), 'the attributes follow from left to right'
for other in ('Portrait', 'CombatPanel', 'StatsPanel', 'DefensePanel'):
    for name, (cell, _) in zip(attribute_names, cells):
        assert not overlaps(cell, boxes['ValuesPage/' + other][0]), (name, other)
assert boxes['ValuesPage/Portrait'][0][3] <= cells[0][0][1] and cells[0][0][3] <= boxes['ValuesPage/CombatPanel'][0][1]
assert abs(cells[0][0][0] - boxes['ValuesPage/CombatPanel'][0][0]) < 1e-9
assert abs(cells[-1][0][2] - boxes['ValuesPage/CombatPanel'][0][2]) < 1e-9
assert 'breakAttributeValue(formatProfileValue(values[i]))' in social
print('4b. values: Strength, Dexterity, Life and Mana in one row between portrait ring and combat block (variant 2)')

# 5. Sizes at 640x480, 1920x1200 and 8K, UI 80 % and 120 % (the window is 860x620 design pixels, fitted to the screen)
size = re.search(r'name="Area" value="\{\{0\.5,(-?\d+)\},\{0\.5,(-?\d+)\},\{0\.5,(\d+)\},\{0\.5,(\d+)\}\}"', layout_text)
book_w, book_h = int(size[3]) - int(size[1]), int(size[4]) - int(size[2])
# Client: the ornate frame (at most 12 design px per edge) and the title band of the 20 point title (45 + 12 px),
# decision 710; check_dungeonbook_profile_layout.py computes it per screen with the shipped font
CLIENT_W, CLIENT_H = book_w - 24.0, book_h - 69.0
for screen_w, screen_h in ((640, 480), (1920, 1200), (7680, 4320)):
    for user in (0.8, 1.2):
        scale = min(screen_w / 1024.0, screen_h / 768.0) * user
        fit = min(1.0, screen_w / (book_w * scale), screen_h / (book_h * scale))
        px = scale * fit

        def edge(name):
            b = boxes[name][0]
            return min((b[2] - b[0]) * CLIENT_W, (b[3] - b[1]) * CLIENT_H) * px

        smallest = {
            'feed picture': min(edge('%s/FeedRows/Row%d/Picture' % (p, r)) for p in ('HomePage', 'FeedPage') for r in range(3)),
            'post thumbnail': min(edge('ProfilePage/PostThumb%d' % i) for i in range(6)),
            'portrait': min(edge('ProfilePage/Portrait'), edge('InventoryPage/Portrait')),
        }
        limits = {'feed picture': 28.0, 'post thumbnail': 40.0, 'portrait': 100.0}
        for name, value in smallest.items():
            assert value >= limits[name], (name, screen_w, screen_h, user, round(value))
        assert book_w * fit * scale <= screen_w + 1e-6 and book_h * fit * scale <= screen_h + 1e-6
        print('  %dx%d UI %d%%: book %dx%d px, smallest feed picture %d px, post picture %d px, portrait %d px' % (
            screen_w, screen_h, round(user * 100), round(book_w * px), round(book_h * px),
            smallest['feed picture'], smallest['post thumbnail'], smallest['portrait']))
print('5. sizes: pictures and portraits readable from 640x480 to 8K at UI 80 and 120 percent')
