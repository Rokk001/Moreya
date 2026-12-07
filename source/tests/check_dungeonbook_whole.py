#!/usr/bin/env python3
"""Check whole-portrait delivery: catalog coverage, JPEGs, perceptual uniqueness, tags and runtime references.

The whole portraits are the passport photos of the creature book: one catalog per creature class (folder = mesh name),
36 pictures per catalog (three sheets of twelve), one picture for the Shadow Lord who exists only once; every picture is
an upright 320x360 JPEG cut from its sheet without any dark gap line along its edges. The fixed values below were
counted once on 2026-12-06 (36 catalogs, 421 pictures), again on 2026-12-07 after the second sheet (36 catalogs,
841 pictures) and again on 2026-12-07 after the third sheet (36 catalogs, 1261 pictures). The old 1024x1024 portraits fail the size rule, so none of them can remain. Every picture carries
exactly one age mark (plan PROFILE-AND-LOADING-IMAGES P10), which sets the third of the class age range the profile
shows.

The portraits and config/dungeonbook-quirks.cfg are content (core-portraits and core-config packages, found through
scripts/content_packages.py). Without the content the runtime reference scan of the public tree runs and the portrait
and quirk part is named as not checked.
"""
from pathlib import Path
from itertools import combinations
import re
import sys
import json
import time

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts'))
import content_packages  # noqa: E402

#: The content folders and table of the portrait and quirk part
CONTENT_PATHS = ('materials/portraits/whole', 'config/dungeonbook-quirks.cfg')
missing_content = [name for name in CONTENT_PATHS if content_packages.data_file(ROOT, name) is None]
WHOLE = content_packages.resolve(ROOT, 'materials/portraits/whole')
errors = []
near_duplicates = {}


# Report a failed requirement while allowing the other catalogs to be checked.
def fail(message):
    errors.append(message)


#: Side of the difference hash grid: 16x16 = 256 gradients. Passport photos of one class share pose, framing and
#: background, so the 64-gradient hash of the old square portraits called different individuals alike (Mario
#: 2026-12-06 night: measure finer at the same share of bits).
HASH_SIDE = 16
#: Most differing bits of two look-alike pictures: 20 of 256, the same share as the former 5 of 64
NEAR_DUPLICATE_BITS = 20


# Compare the 256 horizontal luminance gradients of the difference hash.
def difference_hash(image):
    pixels = list(image.convert('L').resize((HASH_SIDE + 1, HASH_SIDE), Image.Resampling.LANCZOS).getdata())
    value = 0
    for row in range(HASH_SIDE):
        for column in range(HASH_SIDE):
            value = (value << 1) | (pixels[row * (HASH_SIDE + 1) + column] > pixels[row * (HASH_SIDE + 1) + column + 1])
    return value


#: The catalogs of the 36 creature classes and their picture counts (counted 2026-12-07: three sheets of twelve)
CATALOGS = {name: 36 for name in (
    'Adventurer.mesh', 'Banshee.mesh', 'Butcher.mesh', 'CaveHornet.mesh', 'CrystalGolem.mesh', 'Cultist.mesh',
    'Cyclops.mesh', 'DarkElf.mesh', 'Defender.mesh', 'Dragon.mesh', 'DwarfWarrior.mesh', 'DwarfWorker.mesh', 'Elf.mesh',
    'Ghoul.mesh', 'Gnoll.mesh', 'Gnome.mesh', 'Goblin.mesh', 'Hunter.mesh', 'Knight.mesh', 'Lizardman.mesh',
    'Minotaur.mesh', 'Monk.mesh', 'Orc.mesh', 'Paladin.mesh', 'PitDemon.mesh', 'Priestess.mesh', 'RunelordDwarf.mesh',
    'Troll.mesh', 'Vampire.mesh', 'Werewolf.mesh', 'Witch.mesh', 'Wizard.mesh', 'Ziv.mesh', 'lich.mesh',
    'skeleton.mesh')}
CATALOGS['ShadowLord.mesh'] = 1
#: Size of every passport photo
PICTURE_SIZE = (320, 360)
expected_total = 1261
#: The age marks of the pictures (plan P10); they have no remark line in the quirks
AGE_MARKS = ('agegroup-young', 'agegroup-middle', 'agegroup-old')
age_marks = {mark: 0 for mark in AGE_MARKS}


# A cut picture keeps no gap line of its sheet: an edge line that is almost black and flat is a gap.
def has_gap_edge(image):
    grey = image.convert('L')
    width, height = grey.size
    pixels = grey.load()
    lines = ([pixels[x, 0] for x in range(width)], [pixels[x, height - 1] for x in range(width)],
             [pixels[0, y] for y in range(height)], [pixels[width - 1, y] for y in range(height)])
    for line in lines:
        mean = sum(line) / float(len(line))
        spread = (sum((value - mean) ** 2 for value in line) / float(len(line))) ** 0.5
        if mean < 12 and spread < 6:
            return True
    return False
total = 0
if not missing_content:
    portrait_started = time.perf_counter()
    decode_seconds = 0.0
    catalogs = sorted(CATALOGS)
    if len(catalogs) != 36 or sum(CATALOGS.values()) != expected_total:
        fail('Expected 36 catalogs with %d pictures in the fixed table' % expected_total)
    actual = {path.name for path in WHOLE.iterdir() if path.is_dir()} if WHOLE.exists() else set()
    if actual != set(catalogs):
        fail('Catalog folders differ: missing=%s extra=%s' % (sorted(set(catalogs) - actual), sorted(actual - set(catalogs))))
    all_tags = set()
    for catalog in catalogs:
        folder = WHOLE / catalog
        index = folder / 'index.cfg'
        if not index.is_file():
            fail(catalog + ': missing index.cfg')
            continue
        expected_count = CATALOGS[catalog]
        tag_sets = set()
        rows = []
        for line_number, line in enumerate(index.read_text(encoding='utf-8').splitlines(), 1):
            if not line or line.startswith('#'):
                continue
            columns = line.split('\t')
            if (len(columns) != 3 or not columns[0].isdigit()
                    or not re.fullmatch(r'[a-z0-9-]+(?:,[a-z0-9-]+)*', columns[2])):
                fail('%s/index.cfg:%d: malformed row' % (catalog, line_number))
                continue
            number, filename, tags = int(columns[0]), columns[1], columns[2].split(',')
            if filename != '%02d.jpg' % number or len(tags) != len(set(tags)):
                fail('%s/index.cfg:%d: invalid filename or duplicate tags' % (catalog, line_number))
            if frozenset(tags) in tag_sets:
                fail('%s/index.cfg:%d: same tag set as another picture of the catalog' % (catalog, line_number))
            marks = [tag for tag in tags if tag in AGE_MARKS]
            if len(marks) != 1:
                fail('%s/index.cfg:%d: expected exactly one age mark, found %d' % (catalog, line_number, len(marks)))
            else:
                age_marks[marks[0]] += 1
            tag_sets.add(frozenset(tags))
            rows.append((number, filename))
            all_tags.update(tags)
        numbers = [number for number, _ in rows]
        if (len(numbers) != expected_count or len(set(numbers)) != expected_count
                or set(numbers) != set(range(1, expected_count + 1))):
            fail('%s: expected image numbers 1..%d exactly once, found %d rows'
                 % (catalog, expected_count, len(numbers)))
        listed = {filename for _, filename in rows}
        delivered = {path.name for path in folder.iterdir() if path.name != 'index.cfg'}
        if delivered != listed:
            fail('%s: unlisted or missing images %s' % (catalog, sorted(delivered ^ listed)))
        hashes = []
        for number, filename in rows:
            path = folder / filename
            decode_started = time.perf_counter()
            try:
                with Image.open(path) as image:
                    image.load()
                    if image.format != 'JPEG' or image.size != PICTURE_SIZE:
                        fail('%s: expected a 320x360 JPEG' % content_packages.relative_path(ROOT, path))
                        continue
                    if has_gap_edge(image):
                        fail('%s: a dark gap line of the sheet lies along an edge' % content_packages.relative_path(ROOT, path))
                    hashes.append((filename, difference_hash(image)))
                    total += 1
            except (OSError, ValueError) as error:
                fail('%s: %s' % (content_packages.relative_path(ROOT, path), error))
            finally:
                decode_seconds += time.perf_counter() - decode_started
        for (first, a), (second, b) in combinations(hashes, 2):
            distance = (a ^ b).bit_count()
            if distance <= NEAR_DUPLICATE_BITS:
                near_duplicates.setdefault(catalog, []).append("%s/%s:%d" % (first, second, distance))
                fail('%s: near-identical images %s and %s (256-bit dHash distance %d <= %d)'
                     % (catalog, first, second, distance, NEAR_DUPLICATE_BITS))

    portrait_seconds = time.perf_counter() - portrait_started
    print('ODP_TEST_PHASE ' + json.dumps({'name': 'jpeg-decode-and-exact-hash', 'seconds': decode_seconds}))
    print('ODP_TEST_PHASE ' + json.dumps({'name': 'catalog-and-uniqueness', 'seconds': portrait_seconds - decode_seconds}))

    keys = set()
    for line_number, line in enumerate(content_packages.read_text(ROOT, 'config/dungeonbook-quirks.cfg').splitlines(), 1):
        if not line or line.startswith('#'):
            continue
        columns = line.split('\t')
        if len(columns) != 2 or not columns[1].strip() or columns[0] in keys:
            fail('Quirks line %d: malformed or duplicate tag' % line_number)
            continue
        keys.add(columns[0])
        if columns[0] not in all_tags:
            fail('Quirk tag not present in any image index: ' + columns[0])

else:
    content_packages.unchecked('check_dungeonbook_whole', missing_content)

# Old-save syntax migration retains no runtime part-system dependencies.
obsolete = ('PortraitManifest', 'AppearanceCompose', 'dungeonbook-base-tints', 'dungeonbook-part-tints',
            'dungeonbook-portrait-framing', 'portraits/variants', 'generated-features', 'generated-helmets',
            'generated-outfits', 'helmet-variants', 'neutral-variants')
runtime_started = time.perf_counter()
# Every table of the public tree and of the content packages
runtime = [ROOT / 'CMakeLists.txt', *content_packages.data_glob(ROOT, 'config', '*.cfg')]
runtime += [path for path in (ROOT / 'source').rglob('*') if path.suffix in ('.cpp', '.h', '.txt')]
for path in runtime:
    text = path.read_text(encoding='utf-8', errors='replace')
    for name in obsolete:
        if name in text:
            fail('%s references removed part system: %s' % (content_packages.relative_path(ROOT, path), name))
print('ODP_TEST_PHASE ' + json.dumps({'name': 'runtime-reference-scan', 'seconds': time.perf_counter() - runtime_started}))

for error in errors:
    print('FAIL: ' + error)
for catalog, pairs in sorted(near_duplicates.items()):
    print('NEAR-DUPLICATES %s: %s' % (catalog, ', '.join(pairs)))
print('Whole portraits: %d / %d valid JPEG files; %d errors. Head/headgear containment and skin shade differences also require individual visual review.'
      % (total, expected_total, len(errors)))
print('Age marks: %d young, %d middle-aged, %d old' % tuple(age_marks[mark] for mark in AGE_MARKS))
sys.exit(1 if errors else 0)
