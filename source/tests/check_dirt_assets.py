"""Dirt, cleaning and toilet assets: pile models and textures, stain and decal models, the toilet seat, icon, particle,
sounds, the credits rows, and the RelievePit / Relieve / Clean clips in the creature skeletons.

Calls (from the repository root):
  python source/tests/check_dirt_assets.py            plain file checks, no compiler, no game

The game data is read from the public tree and the content packages (scripts/content_packages.py), the CREDITS rows from
the public CREDITS and the CREDITS of the content repository. Without the content the parts that need the content are
named as not checked; the asset sources, the public files and the code are still checked.
"""
from pathlib import Path
import fnmatch
import re
import struct

root = Path(__file__).resolve().parents[2]
import sys
# ODP_ASSETS_SRC (else <repo>/assets-src) holds the asset sources, see scripts/assets_src.py
sys.path.insert(0, str(root / 'scripts'))
from assets_src import assets_src_dir, resolve  # noqa: E402
import content_packages  # noqa: E402
import room_packages  # noqa: E402

# The pile models, the stains, the particle, the sounds and the room ambience lie in the content packages
HAS_CONTENT = content_packages.has_content(root)

# The toilet seat, the toilet floors and the toilet sounds come from the toilet room package; without the package only
# the other dirt assets are checked
TOILET = room_packages.has_room(root, 'Toilet')

# Width and height of a pile texture
PILE_TEXTURE_SIZE = 64


# The file of a path: an asset source below the asset sources folder, else the file of the public tree or of a content
# or room package (a missing path below the repository).
def data_path(path):
    if str(path).replace('\\', '/').startswith('assets-src/'):
        return resolve(root, path)
    return content_packages.resolve(root, path)


# The text of a file (see data_path); a game data file as the game reads it, a mixed table or interface file with its
# own rows from the content packages.
def read(path):
    if str(path).replace('\\', '/').startswith('assets-src/'):
        return data_path(path).read_text(encoding='utf-8')
    return content_packages.read_text(root, path)


# Returns (width, height) of a PNG file from its header.
def png_size(path):
    data = data_path(path).read_bytes()
    assert data[:8] == b'\x89PNG\r\n\x1a\n', path + ' is not a PNG'
    return struct.unpack('>II', data[16:24])


# The creature types of creatures.cfg: name -> mesh name
creatures_cfg = read('config/creatures.cfg')
types = {}
for block in re.findall(r'\[Creature\](.*?)\[/Creature\]', creatures_cfg, re.S):
    fields = {}
    for line in block.splitlines():
        words = line.split()
        if len(words) >= 2 and not words[0].startswith('#'):
            fields.setdefault(words[0], words[1])
    if 'Name' in fields:
        # the MeshName of a class can be an own row of the content package (Dwarf1, Champion): without the content
        # such a class is left out and named as not checked below
        if 'MeshName' not in fields and not HAS_CONTENT:
            continue
        types[fields['Name']] = fields['MeshName']
# Most creature rows are own rows of the content package core-config: without the content only the public rows count
# 36 creature types since the creature roster change (13 hero, 15 keeper, 7 rogue and the Champion), and the boss of
# wing 2 (MotherInLaw): 37, and the boss of wing 3 (Testator): 38
if HAS_CONTENT:
    assert len(types) == 38, len(types)
else:
    content_packages.unchecked('check_dirt_assets', ['config/creatures.cfg own creature rows'])

materials = ''.join(p.read_text(encoding='utf-8', errors='replace') for folder in [root] + content_packages.package_roots(root)
                    for p in (folder / 'materials' / 'scripts').glob('*.material'))
credits = room_packages.credits_text(root)

# 1. Pile models and textures: one per creature type, a material each, 64 x 64 textures
# The Blender sources of the piles (asset sources folder)
for name in types:
    assert (assets_src_dir(root) / 'dirt' / ('Pile_' + name + '.blend')).is_file(), 'assets-src/dirt/Pile_' + name + '.blend missing'
if not HAS_CONTENT:
    content_packages.unchecked('check_dirt_assets', ['pile models, textures and materials'])
else:
    for name in types:
        assert content_packages.data_file(root, 'models/Pile_' + name + '.mesh') is not None, 'models/Pile_' + name + '.mesh missing'
        assert png_size('materials/textures/Pile_' + name + '.png') == (PILE_TEXTURE_SIZE, PILE_TEXTURE_SIZE), name + ' texture size'
        assert re.search(r'^material Pile_' + name + r'\b', materials, re.M), 'material Pile_' + name + ' missing'
    # Level-specific classes keep their explicitly declared species mesh, including its unchanged pile geometry.
    # (the VeteranScarab class and its pile alias were removed with the roster change, Mario 2026-11-27)
    pile_aliases = {'DragonBoss': 'Dragon', 'BossDragon': 'Dragon'}
    expected_piles = {'Pile_' + name + '.mesh' for name in types} | {'Pile_' + name + '.mesh' for name in pile_aliases}
    assert {path.name for path in content_packages.data_glob(root, 'models', 'Pile_*.mesh')} == expected_piles, 'exactly 35 species piles and two declared-species aliases'
    for alias, original in pile_aliases.items():
        original_bytes = data_path('models/Pile_' + original + '.mesh').read_bytes()
        assert data_path('models/Pile_' + alias + '.mesh').read_bytes() == original_bytes, alias + ' changes the original geometry'
        assert ('Pile_' + original + '\n').encode('ascii') in original_bytes, original + ' pile material is missing'
        assert re.search(r'^material Pile_' + original + r'\b', materials, re.M), original + ' pile material has no definition'
        alias_credit = next((line for line in credits.splitlines() if line.startswith('models/Pile_' + alias + '.mesh ')), '')
        # GPLv3+ in the public CREDITS, "All rights reserved" for the row in the CREDITS of the content repository
        assert 'OD Team' in alias_credit and room_packages.licence_ok(root, alias_credit, 'GPLv3+') and \
            'models/Pile_' + original + '.mesh' in alias_credit, alias + ' needs its own original-source credit'
    assert len(content_packages.data_glob(root, 'materials/textures', 'Pile_*.png')) == 35, 'exactly 35 pile textures'

# 2. Stain, decals and the seat: model, texture, material, Blender source
for name, source in [('BloodStain', 'assets-src/dirt/BloodStain.blend'), ('DirtStage1', 'assets-src/dirt/DirtStage1.blend'),
                     ('DirtStage2', 'assets-src/dirt/DirtStage2.blend'), ('DirtStage3', 'assets-src/dirt/DirtStage3.blend'),
                     ('ToiletSeat', 'assets-src/rooms/ToiletSeat.blend')]:
    assert resolve(root, source).is_file(), source + ' missing'
    if name == 'ToiletSeat' and not TOILET:
        continue
    if not HAS_CONTENT:
        content_packages.unchecked('check_dirt_assets', ['models/' + name + '.mesh, its texture and material'])
        continue
    assert data_path('models/' + name + '.mesh').is_file(), name + '.mesh missing'
    assert data_path('materials/textures/' + name + '.png').is_file(), name + '.png missing'
    assert re.search(r'^material ' + name + r'\b', materials, re.M), 'material ' + name + ' missing'

# 3. Particle, icon and the sounds
if not HAS_CONTENT:
    content_packages.unchecked('check_dirt_assets', ['particles/DirtFlies.particle', 'dirt sounds', 'config/roomAmbience.cfg'])
else:
    assert re.search(r'^particle_system DirtFlies\b', read('particles/DirtFlies.particle'), re.M), 'particle DirtFlies missing'
# The icon atlas lies whole in a content package
if not HAS_CONTENT:
    content_packages.unchecked('check_dirt_assets', ['gui/ODIcons.imageset', 'gui/ODIcons.png'])
else:
    imageset = read('gui/ODIcons.imageset')
    assert 'name="ToiletButton"' in imageset, 'icon ToiletButton missing in ODIcons.imageset'
    assert data_path('gui/ODIcons.png').is_file()
# The own sounds: two recordings per family
DIRT_SOUNDS = ['%s/%02d.ogg' % (family, number) for family in ('Creatures/Default/Relieve', 'Creatures/Default/Clean',
                                                                'Rooms/Toilet/Flush', 'Rooms/Toilet/Drip')
               for number in (1, 2)]
for sound in DIRT_SOUNDS:
    if (sound.startswith('Rooms/Toilet/') and not TOILET) or not HAS_CONTENT:
        continue
    assert data_path('sounds/Spatial/' + sound).is_file(), 'sounds/Spatial/' + sound + ' missing'
if HAS_CONTENT:
    ambience = read('config/roomAmbience.cfg')
    assert 'ToiletDrip' in ambience, 'roomAmbience.cfg has no toilet entry'

# 4. Clips: the 26 humanoid creature types have RelievePit (bent over, on a seat and on the floor), the other creature
# skeletons at least the Relieve clip the client falls back to; the worker skeletons also Clean (binary skeleton: names end with a line feed)
skeletons = {}
for name, mesh in types.items():
    if content_packages.data_file(root, 'models/' + mesh) is None and not HAS_CONTENT:
        content_packages.unchecked('check_dirt_assets', ['clips of models/' + mesh])
        continue
    data = data_path('models/' + mesh).read_bytes()
    found = re.findall(rb'([A-Za-z0-9_]+)\.skeleton', data)
    assert found, mesh + ' has no skeleton'
    skeletons[name] = found[0].decode('ascii') + '.skeleton'
bent_over = set()
# The boss of wing 2 has only her seven clips (wing 2 plan G5) and no needs, so no relieve clip; the boss of wing 3 the
# same with his seven clips (wing 3 plan F5)
NO_RELIEVE = {'MotherInLaw', 'Testator'}
for name, skeleton in skeletons.items():
    if name in NO_RELIEVE:
        continue
    clips = data_path('models/' + skeleton).read_bytes()
    if b'RelievePit\n' in clips:
        bent_over.add(name)
    else:
        assert b'Relieve\n' in clips, skeleton + ' of ' + name + ' has neither RelievePit nor Relieve'
if HAS_CONTENT:
    assert len(bent_over) == 26, sorted(bent_over)
    assert {'Ziv', 'DwarfWorker', 'Knight', 'Troll', 'Skeleton'} <= bent_over, sorted(bent_over)
for name in ('Ziv', 'DwarfWorker'):
    # a worker whose model lies in the content package creatures is already named as not checked above
    if name not in skeletons and not HAS_CONTENT:
        continue
    clips = data_path('models/' + skeletons[name]).read_bytes()
    assert b'Clean\n' in clips, skeletons[name] + ' of ' + name + ' has no Clean clip'
# The clip names the client asks for
animation_h = read('source/entities/MovableGameEntity.h')
assert 'relieve_pit_anim = "RelievePit"' in animation_h and 'clean_anim = "Clean"' in animation_h

# 5. Credits rows in the same change: every file is covered by a row
credit_lines = credits.splitlines()
patterns = []
for line in credit_lines:
    first = re.split(r'\s{2,}', line.strip())[0]
    for part in first.split(','):
        part = part.strip().lstrip('->').strip()
        part = re.sub(r'\s*\(.*$', '', part)
        if part:
            patterns.append(part)


# Whether a CREDITS row names the file (a path, a wildcard, or a file-name pattern in the same folder).
def credited(path):
    return any(fnmatch.fnmatchcase(path.lower(), p.lower()) for p in patterns)


files = ['models/Pile_Orc.mesh', 'assets-src/dirt/Pile_Orc.blend', 'materials/textures/Pile_Orc.png', 'models/BloodStain.mesh',
         'assets-src/dirt/BloodStain.blend', 'materials/textures/BloodStain.png', 'models/ToiletSeat.mesh',
         'assets-src/rooms/ToiletSeat.blend', 'materials/textures/ToiletSeat.png', 'models/DirtStage1.mesh',
         'models/DirtStage3.mesh', 'assets-src/dirt/DirtStage2.blend', 'materials/textures/DirtStage1.png',
         'materials/textures/DirtStage3.png', 'materials/scripts/DirtPiles.material', 'materials/scripts/DirtStage.material',
         'materials/scripts/ToiletSeat.material', 'particles/DirtFlies.particle', 'tools/gen_pile_textures.py',
         'tools/gen_dirt_decals.py'] + ['sounds/Spatial/' + sound for sound in DIRT_SOUNDS]
for path in files:
    # The rows of the toilet seat and its source stand in the CREDITS of the content repository
    if room_packages.is_missing_packaged(root, path) or (not TOILET and 'ToiletSeat' in path):
        continue
    # The generators are code: the CREDITS header covers every code file, so the generator itself must be present
    if path.startswith('tools/'):
        assert (root / path).is_file(), path + ' is missing'
        continue
    # The rows of the files of the content packages and of their asset sources stand in the CREDITS of the content
    # repository: without the content a row that is not in the public CREDITS is not checked
    if not HAS_CONTENT and not path.startswith('tools/') and not credited(path):
        content_packages.unchecked('check_dirt_assets', ['CREDITS row of ' + path])
        continue
    assert credited(path), 'CREDITS has no row for ' + path
# The toilet icon is content (interface package): its row stands in the CREDITS of the content repository; without the
# content it is not checked
if HAS_CONTENT:
    assert re.search(r'^gui/ODIcons\.png \(ToiletButton\)', credits, re.M), 'CREDITS row for the toilet icon'
else:
    content_packages.unchecked('check_dirt_assets', ['CREDITS row of the toilet icon'])
for skeleton in sorted(set(skeleton for name, skeleton in skeletons.items() if name not in NO_RELIEVE)):
    if not HAS_CONTENT and not re.search(r'^models/' + re.escape(skeleton) + r' \(clip', credits, re.M | re.I):
        # the row may stand in the CREDITS of the content repository
        content_packages.unchecked('check_dirt_assets', ['CREDITS row of the clip in models/' + skeleton])
        continue
    # The former rigs name the clip in a row of their own ("models/X.skeleton (clip Relieve)"); a figure of the Meshy
    # rebuild names its relieve clip in the row of its skeleton
    assert re.search(r'^models/' + re.escape(skeleton) + r' \(clip', credits, re.M | re.I) or \
        re.search(r'^models/' + re.escape(skeleton) + r'\s.*\bRelieve(Pit)?\b', credits, re.M), \
        'CREDITS has no row for the clip in ' + skeleton
# The floor and wall pieces of the toilet room (toilet room package)
for mask in range(16 if TOILET else 0):
    name = 'Toilet' + format(mask, '04b')
    assert data_path('materials/textures/' + name + '.png').is_file(), name + '.png missing'
# The credits must hold a row that names exactly the toilet floor pattern and its normal maps (no looser fallback), and
# every piece and normal map must be covered by a pattern of such a row
toilet_row = [line for line in credit_lines if line.startswith('materials/textures/Toilet????.png')]
assert len(toilet_row) == (1 if TOILET else 0), 'CREDITS needs exactly one row that starts with the pattern materials/textures/Toilet????.png'
if TOILET:
    assert 'materials/textures/Toilet????Normal.png' in toilet_row[0].split('  ')[0], 'the toilet row must also name the Normal variants'
    toilet_patterns = [part.strip() for part in re.split(r'\s{2,}', toilet_row[0].strip())[0].split(',')]
    for mask in range(16):
        for suffix in ('', 'Normal'):
            piece = 'materials/textures/Toilet' + format(mask, '04b') + suffix + '.png'
            assert data_path(piece).is_file(), piece + ' missing'
            assert any(fnmatch.fnmatchcase(piece.lower(), pattern.lower()) for pattern in toilet_patterns), 'the toilet row does not cover ' + piece
    assert credited('materials/scripts/ToiletFloor.material'), 'CREDITS has no row for the toilet floor material'

print('dirt assets ok' + ('' if TOILET else ' (toilet room package not present: its seat, floors and sounds not checked)'))
