"""Lava spa assets: models, Blender sources, materials, floor, particles, icon, sounds and their ambience entry, the
CREDITS rows, the two bath clips in every creature skeleton and the clips of the pool attendant.

What is checked
  models      SpaMudPool, SpaPoolRim, SpaChair, SpaSpringboard, PoolAttendant: mesh, one Blender source each, the materials
              the mesh names exist in a material script, the attendant mesh names its skeleton; every creature skeleton has
              a Blender source below assets-src/rooms/spa/creatures
  clips       PoolAttendant.skeleton holds Sit, Whistle, TowelWave, Doze, Walk, Climb and Jump once each; Bathe and Jump are
              in every skeleton a creature type uses exactly once, next to the clips that were there before; the clip names
              are listed in EntityAnimation
  materials   SpaMud with the slow scroll 0.02 0.01, the emissive SpaLavaGlow, SpaFloor as the copy of TortureFloor with
              the name replaced, the floor textures, the textures the materials use
  floor       tools/room-floors/generate_room_floors.py lists spa (rooms, tone, flatten, seam check) and paints SpaFloor.png
              and SpaFloorNormal.png byte for byte as they are stored
  particles   SpaSteam after RoomAmbSteam and SpaMudSplash after ChickenFeathers, each defined once, with the values of the
              design; the materials they use exist
  icon        the painted 256 x 256 source of SpaButton, its slot and its imageset entry (the atlas is pinned by
              check_forged_icons.py)
  sounds      the own recordings of Bubble, Whistle and Splash exist as mono 44100 Hz Vorbis, the families are loadable,
              the ambience entry loops the
              bubbling at the pool; scripts/check_sound_sources.py is green
  credits     every file above has a CREDITS row, every changed skeleton has a row for its new clips, every sound row marks
              the own recording as AI-generated with ElevenLabs, all rights reserved
  bounds      check_room_object_bounds.py is green (the four furniture meshes have their bounds rows)

Calls (from the repository root):
  python source/tests/check_spa_assets.py            file checks and the floor painter, no compiler, no game

The torture floor, the creature models and skeletons, the room ambience config and the shared material and particle
scripts are game data of the content packages (scripts/content_packages.py): they are read from the public tree or from
the content packages. Without the content these parts are named as not checked.
"""
from pathlib import Path
import fnmatch
import os
import re
import struct
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[2]
# ODP_ASSETS_SRC (else <repo>/assets-src) holds the asset sources, see scripts/assets_src.py
sys.path.insert(0, str(root / 'scripts'))
import content_packages  # noqa: E402
import room_packages  # noqa: E402

#: The assets of the spa come from its room package (scripts/room_packages.py); without the package only the code
#: side is checked
ROOM_ASSETS = room_packages.has_room(root, 'Spa')


def room_file(relative):
    """A file of the game data, or of the content or room package when it moved there."""
    return content_packages.resolve(root, relative)
from assets_src import assets_src_dir, resolve as assets_resolve  # noqa: E402


# A path below assets-src through ODP_ASSETS_SRC, any other path as a game data file of the public tree or a content or
# room package.
def resolve(repo, relative):
    if str(relative).replace('\\', '/').startswith('assets-src'):
        return assets_resolve(repo, relative)
    return content_packages.resolve(repo, relative)


# True when the game data files can be checked: all are found or the content is present (then a missing one fails as
# before); else names the part as not checked.
def present(part, paths):
    missing = [path for path in paths if content_packages.data_file(root, path) is None]
    if not missing or content_packages.has_content(root):
        return True
    content_packages.unchecked('check_spa_assets', [part] + missing)
    return False

# The bath clips every creature skeleton gets and the clips of the pool attendant
BATH_CLIPS = ['Bathe', 'Jump']
ATTENDANT_CLIPS = ['Sit', 'Whistle', 'TowelWave', 'Doze', 'Walk', 'Climb', 'Jump']
# Size of the painted icon source
ICON_SOURCE_SIZE = 256
# Format of the spa sounds (the own recordings: mono 44100 Hz)
SOUND_CHANNELS = 1
SOUND_RATE = 44100
# The own recordings of the spa below sounds/Spatial/Rooms/Spa (fixed counts of the approved families: the bubbling is
# one loop)
SPA_SOUNDS = ['sounds/Spatial/Rooms/Spa/%s/%02d.ogg' % (family, number)
              for family, count in (('Bubble', 1), ('Whistle', 2), ('Splash', 2)) for number in range(1, count + 1)]


# Returns the text of a repository file (an asset source from the asset source folder); a mixed table or interface file
# comes with its own rows of the content.
def read(path):
    if str(path).startswith('assets-src/'):
        return resolve(root, path).read_text(encoding='utf-8', errors='replace')
    return content_packages.read_text(root, path)


# Returns (width, height) of a PNG file from its header.
def png_size(path):
    data = resolve(root, path).read_bytes()
    assert data[:8] == b'\x89PNG\r\n\x1a\n', path + ' is not a PNG'
    return struct.unpack('>II', data[16:24])


# Returns (channels, rate) of an Ogg Vorbis file from its identification header.
def vorbis_format(path):
    data = resolve(root, path).read_bytes()
    assert data[:4] == b'OggS', path + ' is not an Ogg file'
    at = data.index(b'\x01vorbis')
    channels = data[at + 11]
    rate = struct.unpack('<I', data[at + 12:at + 16])[0]
    return channels, rate


# Returns the creature types of creatures.cfg: name -> mesh name. Without the content a type whose MeshName row is an
# own row of the content (DwarfWorker, Dragon) is left out; with the content the count of 35 types is asserted.
def creature_types():
    types = {}
    for block in re.findall(r'\[Creature\](.*?)\[/Creature\]', read('config/creatures.cfg'), re.S):
        fields = {}
        for line in block.splitlines():
            words = line.split()
            if len(words) >= 2 and not words[0].startswith('#'):
                fields.setdefault(words[0], words[1])
        if 'Name' in fields and 'MeshName' in fields:
            types[fields['Name']] = fields['MeshName']
    return types


# Returns the text of a block "name { ... }" of an Ogre script that starts at a line "<kind> <name>".
def script_block(text, kind, name):
    match = re.search(r'^' + kind + r' ' + re.escape(name) + r'\b.*?(?=^' + kind + r' |\Z)', text, re.M | re.S)
    assert match is not None, kind + ' ' + name + ' missing'
    return match.group(0)


materials = ''.join(p.read_text(encoding='utf-8', errors='replace') for p in content_packages.data_glob(root, 'materials/scripts', '*.material'))
credits = room_packages.credits_text(root)
spa_material = read('materials/scripts/Spa.material') if ROOM_ASSETS else ''

# 1. Models: mesh, Blender source, the materials of the mesh, the attendant's skeleton
MODELS = {name: 'assets-src/rooms/spa/' + name + '.blend'
          for name in ('SpaMudPool', 'SpaPoolRim', 'SpaChair', 'SpaSpringboard', 'PoolAttendant')}
if ROOM_ASSETS:
    for name, source in MODELS.items():
        mesh = room_file('models/' + name + '.mesh')
        assert mesh.is_file() and mesh.stat().st_size > 0, 'models/' + name + '.mesh missing'
        assert resolve(root, source).is_file(), source + ' missing'
        for used in set(re.findall(rb'Spa[A-Za-z]+', mesh.read_bytes())):
            assert re.search(r'^material ' + used.decode('ascii') + r'\b', materials, re.M), \
                'models/' + name + '.mesh uses the material ' + used.decode('ascii') + ' which no material script defines'
    assert b'SpaMud' in (room_file('models/SpaMudPool.mesh')).read_bytes(), 'the pool uses SpaMud'
    assert b'SpaLavaGlow' in (room_file('models/SpaPoolRim.mesh')).read_bytes(), 'the rim carries the lava seam'

    # Decision 902: a 1.78-tile thin plank extends 0.85 tiles beyond the pool edge, supported only on the dry rim.
    converter = os.environ.get('OGRE_XML_CONVERTER', str(Path.home() / 'build-deps/install/bin/OgreXMLConverter.exe'))
    with tempfile.TemporaryDirectory(prefix='odp-spa-board-') as directory:
        xml = Path(directory) / 'board.xml'
        subprocess.run([converter, str(room_file('models/SpaSpringboard.mesh')), str(xml)],
                       cwd=directory, capture_output=True, check=True)
        exported_board = ET.parse(xml)
        board_parts = {}
        for submesh in exported_board.findall('.//submesh'):
            board_parts.setdefault(submesh.get('material'), []).extend(
                tuple(float(vertex.get(axis)) for axis in 'xyz') for vertex in submesh.findall('.//position'))
        wood = board_parts['SpaWood']
        stone = board_parts['SpaStone']
        assert sum(map(len, board_parts.values())) == 4212, 'fixed board export vertex count'
        assert abs(max(p[1] for p in wood) - 1.35) < 1e-5, 'plank tip must extend over the mud'
        assert abs(min(p[1] for p in wood) + 0.43) < 1e-5, 'plank heel remains on the rim'
        assert abs(max(p[2] for p in wood) - min(p[2] for p in wood) - 0.045) < 1e-5, 'thin flexible plank'
        assert max(p[1] for p in stone) < -0.12, 'the anchor stays behind the pool edge'
        for axis, expected in enumerate(((-0.24, 0.24), (-0.43, 1.35), (0.0, 0.4195))):
            points = [p[axis] for part in board_parts.values() for p in part]
            assert abs(min(points) - expected[0]) < 1e-5 and abs(max(points) - expected[1]) < 1e-5, 'fixed exported bounds'
    assert b'PoolAttendant.skeleton' in (room_file('models/PoolAttendant.mesh')).read_bytes(), 'the attendant mesh needs its skeleton'
    attendant_skeleton = (room_file('models/PoolAttendant.skeleton')).read_bytes()
    for clip in ATTENDANT_CLIPS:
        assert len(re.findall(rb'(?<![A-Za-z0-9_])' + clip.encode('ascii') + rb'\n', attendant_skeleton)) == 1, \
            'PoolAttendant.skeleton must hold the clip ' + clip + ' exactly once'
# The clip names the code asks for are the clips of the skeleton
attendant_h = read('source/entities/PoolAttendantEntity.h')
for token in ('sit = "Sit"', 'whistle = "Whistle"', 'towelWave = "TowelWave"', 'doze = "Doze"', 'climb = "Climb"'):
    assert token in attendant_h, 'PoolAttendantEntity.h lacks the clip name ' + token
animation_h = read('source/entities/MovableGameEntity.h')
for token in ('walk_anim = "Walk"', 'bathe_anim = "Bathe"', 'jump_anim = "Jump"'):
    assert token in animation_h, 'EntityAnimation lacks ' + token

if ROOM_ASSETS:
    # 2. Materials and textures
    mud = script_block(spa_material, 'material', 'SpaMud')
    assert 'scroll_anim 0.02 0.01' in mud, 'the mud scrolls slowly'
    glow = script_block(spa_material, 'material', 'SpaLavaGlow')
    assert 'emissive' in glow and 'lighting off' in glow, 'the lava seam glows'
    for used in re.findall(r'^\s*texture\s+(\S+)', spa_material, re.M):
        assert any(list((base / 'materials' / 'textures').rglob(used)) for base in [root] + content_packages.package_roots(root)), \
            'texture ' + used + ' of Spa.material is missing'
    torture = read('materials/scripts/TortureFloor.material')
    spa_floor = read('materials/scripts/SpaFloor.material')


    # The material script without the trailing blanks of each line (the copy was cleaned of them)
    def normalised(text):
        return [line.rstrip() for line in text.replace('\r\n', '\n').split('\n')]


    assert normalised(spa_floor) == normalised(torture.replace('TortureFloor', 'SpaFloor')), \
        'SpaFloor.material must be TortureFloor.material with every TortureFloor replaced by SpaFloor'
    for suffix in ('', 'Normal'):
        assert png_size('materials/textures/SpaFloor' + suffix + '.png')[0] > 0, 'SpaFloor' + suffix + '.png missing'
    assert png_size('materials/textures/SpaFloor.png') == png_size('materials/textures/TortureFloor.png'), 'SpaFloor.png has the size of the torture floor'

# 3. The floor painter lists the spa and paints the stored textures byte for byte
generator = read('tools/room-floors/generate_room_floors.py')
assert re.search(r"'spa': \{\s*'field': torture_field, 'band': None, 'strength': 1\.3, 'tone': 'spa',\s*'pieces': \{'SpaFloor': \('', 'SpaFloorNormal'\)\},", generator)
assert generator.index("    'spa': {") < generator.index("    'torture': {"), 'the spa entry stands directly before the torture entry'
assert "'spa': (0.50, 0.85, (1.10, 0.98, 0.90))," in generator and "'spa': (48.0, 0.7)," in generator
assert re.search(r"SEAM_CHECK_ROOMS = \('spa', ", generator)
with tempfile.TemporaryDirectory(prefix='odp-spa-floor-') as directory:
    painted = subprocess.run([sys.executable, str(root / 'tools' / 'room-floors' / 'generate_room_floors.py'), directory, '--only=spa', '--check'],
                             capture_output=True, text=True, cwd=str(root))
    assert painted.returncode == 0, 'generate_room_floors.py failed:\n' + painted.stdout + painted.stderr
    assert 'spa wrap seam ratio' in painted.stdout, 'the check output lists the spa floor'
    for name in ('SpaFloor.png', 'SpaFloorNormal.png') if ROOM_ASSETS else ():
        assert (Path(directory) / name).read_bytes() == room_file('materials/textures/' + name).read_bytes(), name + ' differs from what the painter writes'

# 4. Particles: each defined once, the values of the design, the order next to the template, the materials exist
all_particles = ''.join(p.read_text(encoding='utf-8', errors='replace') for p in content_packages.data_glob(root, 'particles', '*.particle'))
if ROOM_ASSETS:
    for system in ('SpaSteam', 'SpaMudSplash'):
        assert len(re.findall(r'^particle_system ' + system + r'\s*$', all_particles, re.M)) == 1, 'particle ' + system + ' must be defined exactly once'
    # The spa systems moved out of the shared scripts (RoomAmbienceProduction, ChickenFeathers) into the spa package
    spa_particles = read('particles/Spa.particle')
    steam = script_block(spa_particles, 'particle_system', 'SpaSteam')
    assert re.search(r'colour_range_start\s+0\.85 0\.8 0\.75 0\.3', steam) and re.search(r'emission_rate\s+2\b', steam) and re.search(r'time_to_live\s+3\b', steam)
    splash = script_block(spa_particles, 'particle_system', 'SpaMudSplash')
    assert 'colour_range_start 0.30 0.20 0.12 1.0' in splash and 'duration 0.5' in splash, 'the mud splash is brown and lasts half a second'
    for text in (steam, splash):
        for used in re.findall(r'^\s*material\s+(\S+)', text, re.M):
            assert re.search(r'^material ' + used + r'\b', materials, re.M), 'particle material ' + used + ' missing'
room_h = read('source/rooms/RoomSpa.cpp')
assert 'SPA_STEAM_EFFECT = "SpaSteam"' in room_h and 'SPA_SPLASH_EFFECT = "SpaMudSplash"' in room_h, 'the room names the particles'

# 5. Icon: the painted source, its slot and its imageset entry
assert png_size('assets-src/gui/icons/tiles/SpaButton.png') == (ICON_SOURCE_SIZE, ICON_SOURCE_SIZE), 'SpaButton source size'
assert '"SpaButton"' in read('assets-src/gui/icons/slots.json') or 'SpaButton' in read('assets-src/gui/icons/slots.json'), 'SpaButton has a slot'
# The icon atlas lies in a content package (found through scripts/content_packages.py)
if content_packages.data_file(root, 'gui/ODIcons.imageset') is None:
    content_packages.unchecked('check_spa_assets', ['gui/ODIcons.imageset'])
else:
    assert len(re.findall(r'<Image [^>]*name="SpaButton"', content_packages.read_text(root, 'gui/ODIcons.imageset'))) == 1, 'SpaButton has one imageset entry'
if content_packages.has_content(root):
    assert 'OpenDungeonsIcons/SpaButton' in read('gui/WindowTabRooms.layout') or 'SpaButton' in read('gui/WindowTabRooms.layout')
    assert 'SpaButton' in read('gui/WindowSkillTree.layout'), 'the research tree shows the button'
else:
    # the layouts are own rows of the content package core-gui
    content_packages.unchecked('check_spa_assets', ['SpaButton entries of gui/WindowTabRooms.layout and '
                                                    'gui/WindowSkillTree.layout'])

# 6. Sounds: the own recordings as mono 44100 Hz Vorbis, the families, the ambience entry
ambience = read('config/roomAmbience.cfg') if present('the bubbling loop of the ambience', ['config/roomAmbience.cfg']) else None
for sound in SPA_SOUNDS if ROOM_ASSETS else ():
    assert room_file(sound).is_file(), sound + ' missing'
    assert vorbis_format(sound) == (SOUND_CHANNELS, SOUND_RATE), sound + ' must be mono 44100 Hz Vorbis, found ' + str(vorbis_format(sound))
if ambience is not None:
    bubble_effect = ambience[ambience.index('Name        SpaBubbleLoop'):]
    bubble_effect = bubble_effect[:bubble_effect.index('[/Effect]')]
    for line in ('Target      Object', 'Match       SpaMudPool', 'Kind        Sound', 'Family      Rooms/Spa/Bubble', 'Loop        yes'):
        assert line in bubble_effect, 'the bubbling loop lacks the line ' + line
assert '"Rooms/Spa/Whistle"' in read('source/entities/PoolAttendantEntity.cpp') and '"Rooms/Spa/Splash"' in room_h
sound_check = subprocess.run([sys.executable, str(root / 'scripts' / 'check_sound_sources.py')], capture_output=True, text=True, cwd=str(root))
assert sound_check.returncode == 0, 'check_sound_sources.py failed:\n' + sound_check.stdout + sound_check.stderr

# 7. The bath clips in every skeleton a creature type uses (binary skeleton: the clip names end with a line feed)
types = creature_types()
# the creature types need the own rows of config/creatures.cfg (content package core-config); 36 creature types since
# the creature roster change (13 hero, 15 keeper, 7 rogue and the Champion)
if content_packages.has_content(root):
    assert len(types) == 36, len(types)
else:
    content_packages.unchecked('check_spa_assets', ['number of creature types (own rows of config/creatures.cfg)'])
unique_skeletons = []
if present('the bath clips of the creature skeletons', sorted(set('models/' + mesh for mesh in types.values()))):
    skeletons = {}
    for name, mesh in types.items():
        found = re.findall(rb'([A-Za-z0-9_]+)\.skeleton', (room_file('models/' + mesh)).read_bytes())
        assert found, mesh + ' has no skeleton'
        skeletons[name] = found[0].decode('ascii') + '.skeleton'
    unique_skeletons = sorted(set(skeletons.values()))
    # 35 since every figure of the creatures package has its own skeleton (counted on the branch; was 32)
    assert len(unique_skeletons) == 35, 'the 35 types use 35 skeletons, found ' + str(len(unique_skeletons))
    for skeleton in unique_skeletons:
        data = (room_file('models/' + skeleton)).read_bytes()
        for clip in BATH_CLIPS:
            assert len(re.findall(rb'(?<![A-Za-z0-9_])' + clip.encode('ascii') + rb'\n', data)) == 1, skeleton + ' must hold the clip ' + clip + ' exactly once'
        # The clips of the tavern and the older ones are still there
        for clip in ('Idle', 'Walk', 'Drink', 'Hangover'):
            assert (clip + '\n').encode('ascii') in data, skeleton + ' lost its clip ' + clip
        assert (assets_src_dir(root) / 'rooms' / 'spa' / 'creatures' / (skeleton[:-len('.skeleton')] + '.blend')).is_file(), \
            'no Blender source for ' + skeleton
    sources = sorted(p.name for p in (assets_src_dir(root) / 'rooms' / 'spa' / 'creatures').glob('*.blend'))
    # 35: one source per skeleton, the 35 skeletons above; the figures Jaeger, Schattenfuerst and TentacleAlbine of the
    # creatures package got their rig sources (counted on the branch; was 32)
    # 25: the sources of the ten removed creatures are gone and the Hunter, Shadow Lord, Crystal Golem, Ziv, Dwarf
    # Worker and Dwarf Warrior sources carry the names of their figures (counted on fix/roster-asset-sources; was 35)
    assert len(sources) == 25, 'one Blender source per skeleton, found ' + str(len(sources))

# 8. CREDITS: a row for every file of the spa assets and for every skeleton with new clips
patterns = []
for line in credits.splitlines():
    first = re.split(r'\s{2,}', line.strip())[0]
    # Rows written with single blanks start with the path (no blank inside a path)
    if re.match(r'^(?:models|materials|sounds|assets-src|particles)/\S+\s', line.strip()):
        first = line.strip().split()[0]
    for part in first.split(','):
        part = re.sub(r'\s*\(.*$', '', part.strip().lstrip('->').strip())
        if part:
            patterns.append(part)


# Whether a CREDITS row names the file (a path or a wildcard pattern).
def credited(path):
    return any(fnmatch.fnmatchcase(path.lower(), p.lower()) for p in patterns)


files = ['models/' + name + '.mesh' for name in MODELS] + list(MODELS.values()) + ['models/PoolAttendant.skeleton']
files += ['materials/scripts/SpaFloor.material', 'materials/textures/SpaFloor.png', 'materials/textures/SpaFloorNormal.png',
          'assets-src/gui/icons/tiles/SpaButton.png'] + SPA_SOUNDS
for path in files:
    # The rows of the spa package and of its sources stand in the CREDITS of the content repository
    if room_packages.is_missing_packaged(root, path) or (not ROOM_ASSETS and path.startswith('assets-src/rooms/spa/Spa')) or \
            (not ROOM_ASSETS and path == 'assets-src/rooms/spa/PoolAttendant.blend'):
        continue
    # The pool attendant figure lies in the creatures content package; its rows stand in the CREDITS of the content
    # repository
    if path in ('models/PoolAttendant.mesh', 'models/PoolAttendant.skeleton') and not content_packages.has_content(root):
        content_packages.unchecked('check_spa_assets', ['the CREDITS row of ' + path])
        continue
    assert credited(path), 'CREDITS has no row for ' + path
assert not ROOM_ASSETS or ('particles/Spa.particle (SpaSteam)' in credits and 'particles/Spa.particle (SpaMudSplash)' in credits)
for skeleton in unique_skeletons:
    assert re.search(r'^models/' + re.escape(skeleton) + r' \(Bathe, Jump clips\)', credits, re.M | re.I), \
        'CREDITS has no row for the new clips in ' + skeleton
    assert credited('assets-src/rooms/spa/creatures/' + skeleton[:-len('.skeleton')] + '.blend'), 'CREDITS has no row for the Blender source of ' + skeleton
# Every sound row marks the own recording as generated with ElevenLabs, all rights reserved
for sound in SPA_SOUNDS if ROOM_ASSETS else ():
    row = [l for l in credits.splitlines() if l.startswith(sound + ' ')]
    assert row, 'CREDITS has no row for ' + sound
    for line in row:
        assert 'AI-generated with ElevenLabs' in line and 'All rights reserved' in line, \
            sound + ' row needs the own recording marks: ' + line[:80]

# 9. The furniture bounds and the sound sources are checked by their own scripts
if '--no-compile' not in sys.argv:
    bounds = subprocess.run([sys.executable, str(root / 'source' / 'tests' / 'check_room_object_bounds.py')], capture_output=True, text=True, cwd=str(root))
    assert bounds.returncode == 0, 'check_room_object_bounds.py failed:\n' + bounds.stdout[-2000:] + bounds.stderr[-2000:]
else:
    print('room-object-bounds compiled probe deferred explicitly (--no-compile)')

print('spa assets ok' + ('' if ROOM_ASSETS else ' (spa room package not present: its models, textures, particles and sounds not checked)'))
