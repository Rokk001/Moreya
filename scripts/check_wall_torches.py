#!/usr/bin/env python3
"""Static check of the wall torches (no compiler needed).

    python scripts/check_wall_torches.py

Checks the config keys of config/rooms.cfg, the wiring server -> network -> client -> room ambience /
wall torch view, the hatchery light check, the build entries, and that the old room torches are gone.
The placement rules themselves are covered by the unit test 00-WallTorches.

The particles, the material, the torch mesh, the room ambience table and the torch recording are files of the
content packages (scripts/content_packages.py); without content their parts are named as not checked and the code
parts are checked alone.
"""

import os
import re
import sys
import struct
import math

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import content_packages  # noqa: E402


def read(*parts):
    """A file of the repository as text."""
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as handle:
        return handle.read()


# Game data files of the content packages that are not present (named as not checked at the end)
not_present = []


def read_data(*parts):
    """A game data file (public tree or content package) as text, None when it is not present (no content)."""
    found = content_packages.data_file(ROOT, "/".join(parts))
    if found is None:
        if "/".join(parts) not in not_present:
            not_present.append("/".join(parts))
        return None
    with open(str(found), encoding="utf-8") as handle:
        return handle.read()


def body(text, start):
    """The text of the function that starts with start, up to the first closing brace in column 0"""
    index = text.index(start)
    return text[index:text.index("\n}\n", index)]


problems = []


def check(condition, message):
    if not condition:
        problems.append(message)


# Config keys: every key read by the code is in rooms.cfg, with the default of the code
config_cpp = read("source", "rooms", "WallTorchConfig.cpp")
# rooms.cfg as the game reads it: its own rows (the torch values) come from the content packages; without the
# content the values are named as not checked
rooms_cfg = content_packages.read_text(ROOT, "config/rooms.cfg")
rooms_values = content_packages.has_content(ROOT)
if not rooms_values:
    not_present.append("config/rooms.cfg own rows (WallTorch*, HatcheryCareLightRadius values)")
# The defaults are named constants (DEFAULT_TORCH_*) in WallTorchConfig.h and WallTorches.h
constants = dict(re.findall(r"const\s+(?:double|float|uint32_t|int32_t)\s+(\w+)\s*=\s*([0-9.]+)f?;",
                            read("source", "rooms", "WallTorchConfig.h") + read("source", "rooms", "WallTorches.h")))
reads = []
for key, default in re.findall(r'read(?:Count|Clamped)\("(WallTorch\w+)",\s*([A-Za-z_0-9.]+)', config_cpp):
    check(default in constants or re.match(r"^[0-9.]+$", default), "WallTorchConfig: unknown default " + default)
    reads.append((key, constants.get(default, default)))
check(len(reads) >= 12, "WallTorchConfig reads fewer than 12 keys")
for key, default in (reads if rooms_values else []):
    match = re.search(r"^\s*%s\s+([0-9.]+)\s*$" % key, rooms_cfg, re.M)
    check(match is not None, "config/rooms.cfg has no value for " + key)
    if match is not None:
        check(float(match.group(1)) == float(default), "%s: rooms.cfg %s differs from the default %s of the code"
              % (key, match.group(1), default))
for key in ("WallTorchRoomSideDivisor", "WallTorchCorridorSpacing", "WallTorchMinDistance", "WallTorchActiveLights",
            "WallTorchActiveLightsReduced", "WallTorchSoundLoops", "WallTorchLightRadius", "WallTorchLightIntensity",
            "WallTorchFlickerStrength", "WallTorchFlickerSpeed"):
    check(key in dict(reads), "WallTorchConfig does not read " + key)
check(not rooms_values or "HatcheryCareLightRadius" in rooms_cfg, "HatcheryCareLightRadius is missing in rooms.cfg")

# Server: the list is computed by the placement and sent after the visible tiles
game_map = read("source", "gamemap", "GameMap.cpp")
check("WallTorches::compute(" in body(game_map, "void GameMap::updateWallTorches"),
      "the server does not compute the torches with WallTorches::compute")
turn = body(game_map, "unsigned long int GameMap::doMiscUpkeep")
check("updateWallTorches();" in turn and turn.index("sendVisibleTiles") < turn.index("updateWallTorches();"),
      "updateWallTorches is not called after sendVisibleTiles in doMiscUpkeep")
for place in (("source", "entities", "Tile.cpp"), ("source", "entities", "Building.cpp")):
    check("markWallTorchesDirty" in read(*place), "%s does not mark the torches dirty" % place[-1])
check("markWallTorchesDirty" in body(game_map, "void GameMap::addRoom") or
      game_map.count("markWallTorchesDirty();") >= 3, "adding or removing a room does not mark the torches dirty")

# Network: the packet is written and read in the same order, the message is known on both sides
written = body(game_map, "void GameMap::updateWallTorches")
read_back = body(game_map, "void GameMap::updateWallTorchesFromPacket")
check("mPacket << full;" in written and "OD_ASSERT_TRUE(is >> full >> nbRemoved);" in read_back,
      "wall torch packet: header differs on the two sides")
check("<< (index % sizeX) << (index / sizeX) << dir;" in written and "is >> x >> y >> dir" in read_back,
      "wall torch packet: removed torches differ on the two sides")
check("<< torch->mX << torch->mY << torch->mDir << torch->mSeatId;" in written
      and "is >> torch.mX >> torch.mY >> torch.mDir >> torch.mSeatId" in read_back,
      "wall torch packet: added torches differ on the two sides")
check("wallTorches" in read("source", "network", "ServerNotification.h"), "no wallTorches server notification")
check('return "wallTorches";' in read("source", "network", "ServerNotification.cpp"), "wallTorches has no type string")
client = read("source", "network", "ODClient.cpp")
check("case ServerNotificationType::wallTorches:" in client and "updateWallTorchesFromPacket" in client,
      "the client does not handle wallTorches")
server = read("source", "network", "ODServer.cpp")
check("resetWallTorchesSent" in server and "setWallTorchesSynced" in server,
      "the server does not send the whole list to a joining player")

# Client: the room ambience hands the list to the wall torch view, which reads the same config
ambience = read("source", "render", "RoomAmbience.cpp")
check("getWallTorchesVersion()" in body(ambience, "void RoomAmbience::syncWallTorches")
      and "setWallTorchSpots(spots)" in body(ambience, "void RoomAmbience::syncWallTorches"),
      "RoomAmbience does not pass the torch list on")
check("syncWallTorches();" in body(ambience, "void RoomAmbience::update"), "RoomAmbience::update does not sync the torches")
check("mWallTorches.update(" in ambience, "RoomAmbience does not update the wall torch view")
# The client shows exactly the list of the server: it stores what it receives and derives nothing
game_map_cpp = read("source", "gamemap", "GameMap.cpp")
received = body(game_map_cpp, "void GameMap::updateWallTorchesFromPacket")
check("WallTorches::compute(" not in received and "getTile(" not in received and "isServerGameMap" not in received,
      "the client derives torches from the map instead of taking the server list")
check("mWallTorches[WallTorches::getKey(torch.mX, torch.mY, torch.mDir, sizeX)] = torch;" in received
      and "mWallTorches.erase(" in received and "mWallTorches.clear();" in received,
      "updateWallTorchesFromPacket does not store the received list as it is")
check(game_map_cpp.count("WallTorches::compute(") == 1, "the torches are computed in more than one place")
check(game_map_cpp.count("mWallTorches[") == 2, "mWallTorches is written in an unexpected place")
sync = body(ambience, "void RoomAmbience::syncWallTorches")
check("getWallTorches()" in sync and "WallTorches::compute(" not in sync and "getTile(" not in sync
      and sync.count("spots.push_back(") == 1, "RoomAmbience::syncWallTorches does not pass on the list one to one")
# Recomputation at most once per turn: a flag, cleared when the list is computed
update = body(game_map_cpp, "void GameMap::updateWallTorches")
check("if(mWallTorchesDirty)" in update and "mWallTorchesDirty = false;" in update,
      "updateWallTorches does not compute only when the dirty flag is set")
check(game_map_cpp.count("updateWallTorches();") == 1, "updateWallTorches is called more than once per turn")
view = read("source", "render", "WallTorchView.cpp")
check("WallTorchConfig::load()" in view, "WallTorchView does not read WallTorchConfig")
particle = read_data("particles", "RoomAmbienceDeferred.particle")
for system in ("RoomAmbTorchBracket", "RoomAmbTorchFlame", "RoomAmbTorchGlow", "RoomAmbTorchSmoke"):
    check(system in view, "WallTorchView does not use " + system)
    if particle is not None:
        check(system in particle, "particle system %s is missing" % system)
glow_particle = particle
glow_material = read_data("materials", "scripts", "RoomAmbience.material")
if glow_particle is not None and glow_material is not None:
    glow_particle = glow_particle[glow_particle.index("particle_system RoomAmbTorchGlow"):
                                  glow_particle.index("particle_system RoomAmbTorchSmoke")]
    check("material        RoomAmbGlow" in glow_particle, "the torch glow does not use the soft additive sprite")
    glow_material = glow_material[glow_material.index("material RoomAmbGlow"):glow_material.index("material RoomAmbSmoke")]
    check("scene_blend src_alpha one" in glow_material and "depth_write off" in glow_material,
          "torch glow must use alpha-weighted additive blending without writing depth")

check("position += torch.mDirection" in body(view, "void WallTorchView::createPart"), "flame offset does not follow wall side")
check("std::atan2(-torch.mDirection.x, torch.mDirection.y)" in body(view, "bool WallTorchView::createModel"), "holder orientation does not follow wall side")
# The visible flame emitter must start at the actual mesh head, on all sides.
# Read the shared position buffer directly; no converter, compiler or game needed.
mesh_file = content_packages.data_file(ROOT, "models/WallTorch.mesh")
if mesh_file is None:
    not_present.append("models/WallTorch.mesh")
if mesh_file is not None and particle is not None:
    with open(str(mesh_file), "rb") as handle:
        mesh = handle.read()
    vertices = []
    def mesh_chunks(start, end, count=0, binding=-1, stride=0):
        while start + 6 <= end:
            chunk, length = struct.unpack_from("<HI", mesh, start)
            data, stop = start + 6, start + length
            if length < 6 or stop > len(mesh):
                raise ValueError("Invalid wall torch mesh chunk")
            if chunk == 0x3000:
                mesh_chunks(data + 1, stop)
            elif chunk == 0x5000:
                mesh_chunks(data + 4, stop, struct.unpack_from("<I", mesh, data)[0])
            elif chunk == 0x5200:
                binding, stride = struct.unpack_from("<HH", mesh, data)
                mesh_chunks(data + 4, stop, count, binding, stride)
            elif chunk == 0x5210 and binding == 0:
                vertices.extend(struct.unpack_from("<fff", mesh, data + i * stride) for i in range(count))
            start = stop
    mesh_chunks(mesh.index(b"\n") + 1, len(mesh))
    # The head's tilted top ring has the mesh's highest vertices; its center is the
    # midpoint of that ring's front/back and highest/lowest extrema.
    top = max(vertex[2] for vertex in vertices)
    head = [vertex for vertex in vertices if vertex[2] > top - 0.004]
    head_y = (min(vertex[1] for vertex in head) + max(vertex[1] for vertex in head)) / 2
    head_z = (min(vertex[2] for vertex in head) + max(vertex[2] for vertex in head)) / 2
    model_height = float(re.search(r"MODEL_HEIGHT = ([0-9.]+)", view).group(1))
    flame_offset = float(re.search(r"FLAME_WALL_OFFSET = ([0-9.]+)", view).group(1))
    heights = [float(number) for number in re.search(r"PART_HEIGHTS\[NB_PARTS\] = \{([^}]+)", view).group(1).split(",")]
    flame = particle[particle.index("particle_system RoomAmbTorchFlame"):particle.index("particle_system RoomAmbTorchSmoke")]
    emitter = tuple(float(number) for number in re.search(r"position\s+([\d.-]+)\s+([\d.-]+)\s+([\d.-]+)", flame).groups())
    check("billboard_origin bottom_center" in flame, "torch flame is not anchored at its bottom")
    check(emitter == (0, 0, 0), "torch flame emitter adds an offset above the torch head")
    check(abs(flame_offset - head_y) < 0.00001, "flame forward offset does not match the torch head")
    check(abs(heights[1] - (model_height + head_z)) < 0.00001, "flame height does not match the torch head")
    for dx, dy in ((0, 1), (0, -1), (1, 0), (-1, 0)):
        angle = math.atan2(-dx, dy)
        rotated = (-math.sin(angle) * head_y, math.cos(angle) * head_y, model_height + head_z)
        emitted = (dx * flame_offset, dy * flame_offset, heights[1])
        check(all(abs(a - b) < 0.00001 for a, b in zip(rotated, emitted)), "flame misses head for wall side %s" % ((dx, dy),))

refresh = body(view, "void WallTorchView::refresh")
# Camera-height regression: torch visibility is measured on the floor, not in 3D from the camera.
# At default zoom a wall under the camera is already farther than the old 16-tile limit.
check("torch.mDistance = (torch.mPosition - lookPoint).length();" in refresh,
      "torch visibility must use the floor look point instead of camera height")
check("lookPoint.z = 0.0f;" in refresh and
      "cameraPosition.z / -direction.z" in refresh,
      "torch look point must be the camera ray's intersection with the floor")
check("camera->isVisible(Ogre::AxisAlignedBox" in refresh,
      "wall torches lost camera-frustum culling")
show_distance = float(re.search(r"SHOW_DISTANCE = ([0-9.]+)", view).group(1))
part_distances = [float(number) for number in re.search(r"PART_DISTANCES\[NB_PARTS\] = \{([^}]+)", view).group(1).split(",")]
reduced_parts = int(re.search(r"NB_REDUCED_PARTS = ([0-9]+)", view).group(1))
part_systems = re.findall(r'"(RoomAmbTorch\w+)"', re.search(r"PART_SYSTEMS\[NB_PARTS\] = \{([^}]+)", view).group(1))
check(part_systems == ["RoomAmbTorchBracket", "RoomAmbTorchFlame", "RoomAmbTorchGlow", "RoomAmbTorchSmoke"],
      "wall torch parts do not keep flame and glow ahead of optional smoke")
check(reduced_parts == 3 and part_distances[1] == show_distance and part_distances[2] == show_distance,
      "every shown torch must retain flame and glow, including reduced mode and unlit torches")
check("mSettings.mActiveLights" in refresh and "mSettings.mActiveLightsReduced" in refresh and
      "i < nbLights" in refresh and "NearerTorch(lookDistances)" in refresh,
      "nearest-N real-light budgets must remain configured and sorted")
# The crackling goes to the torches in view at the distance of the mode "full" (audible), also with the room
# ambience off: the setting changes no sound
check("cameraDistances.push_back((audible[i]->second.mPosition - cameraPosition).length());" in refresh,
      "the visibility fix must preserve camera-distance ordering of crackling sounds")
for height in (3.0, 16.0, 32.0):
    # A diagonal downward camera keeps the same floor focus when zooming out.
    camera_position = (0.0, -height, height)
    direction = (0.0, math.sqrt(0.5), -math.sqrt(0.5))
    look_point = tuple(camera_position[i] + direction[i] * (height / -direction[2]) for i in range(3))
    for x, expected in ((0.55, True), (8.0, True), (17.0, False)):
        floor_distance = math.dist((x, 0.0, 0.0), look_point)
        check((floor_distance <= show_distance) == expected,
              "torch visibility changes with camera height %s at floor distance %s" % (height, x))
        if expected:
            check(all(floor_distance <= distance for distance in part_distances[:reduced_parts]),
                  "a shown torch loses its flame or glow after zooming")
check("((part < NB_REDUCED_PARTS) || (torch.mLight != nullptr))" in refresh,
      "smoke must remain limited to torches with real light")
check(refresh.index("if(lit[i])") < refresh.index("bool wanted ="),
      "torch particles are selected before nearest-N lights")
check("for(uint32_t i = 0; i < NB_PARTS; ++i)\n                destroyPart(torch.mParts[i]);" in refresh,
      "hidden torches do not remove all particle parts")

# Hatchery: torches of every owner within HatcheryCareLightRadius, asked for the box around the hatchery
lit = body(read("source", "rooms", "RoomHatchery.cpp"), "bool RoomHatchery::isLit")
check("WallTorches::hasTorchWithin(getGameMap()->getWallTorches()" in lit, "isLit does not ask the wall torches")
check("HatcheryCareLightRadius" in lit and "getMapLights" in lit, "isLit lost the radius or the map lights")
check("getSeat" not in lit and "isAlliedSeat" not in lit, "isLit must count the torches of every owner")
check("getRooms" not in lit, "isLit must not walk over all rooms")

# The old room torches are gone
for old in ("RoomTorches.h", "RoomTorches.cpp"):
    check(not os.path.exists(os.path.join(ROOT, "source", "rooms", old)), "source/rooms/%s still exists" % old)
for path in (("source", "rooms", "Room.h"), ("source", "rooms", "Room.cpp"), ("source", "render", "RoomAmbience.cpp"),
             ("source", "render", "RoomAmbienceConfig.h"), ("source", "render", "RoomAmbienceConfig.cpp"),
             ("source", "rooms", "RoomHatchery.cpp"), ("CMakeLists.txt")):
    text = read(*path) if isinstance(path, tuple) else read(path)
    for word in ("RoomTorches", "hasTorchOn", "isTorchSpot", "torchShift", "mTorch"):
        check(word not in text, "%s still mentions %s" % ("/".join(path) if isinstance(path, tuple) else path, word))
deferred = read_data("config", "roomAmbienceDeferred.cfg")
if deferred is not None:
    check("Torch       yes" not in deferred and "WallTorchBracket" not in deferred,
          "roomAmbienceDeferred.cfg still has the old room torch effects")

# Build entries
cmake = read("CMakeLists.txt")
for source in ("rooms/WallTorches.cpp", "rooms/WallTorchConfig.cpp", "render/WallTorchView.cpp"):
    check("${SRC}/" + source in cmake, source + " is not in CMakeLists.txt")
tests_cmake = read("source", "tests", "CMakeLists.txt")
check("add_boost_test(00-WallTorches" in tests_cmake and "test_WallTorches.cpp" in tests_cmake,
      "the unit test 00-WallTorches is not registered")
check("RoomTorches" not in tests_cmake, "source/tests/CMakeLists.txt still names RoomTorches")

# Crackling loop: nearest N torches, loop family from the real recording, stopped on removal / stopAll / hide
sounds = read("source", "sound", "SoundEffectsManager.cpp")
check("startSpatialLoop" in sounds and "stopSpatialLoop" in sounds and "setLooping(true)" in sounds,
      "SoundEffectsManager has no start/stop for positioned loops")
TORCH_LOOP = "sounds/Spatial/Rooms/Torch/Loop/01.ogg"
if content_packages.has_content(ROOT):
    check(content_packages.data_file(ROOT, TORCH_LOOP) is not None, "the torch loop recording is missing")
elif content_packages.data_file(ROOT, TORCH_LOOP) is None:
    not_present.append(TORCH_LOOP)
check('"Rooms/Torch/Loop"' in view and "startSpatialLoop(LOOP_FAMILY" in view and "mSettings.mSoundLoops" in view,
      "WallTorchView does not start the loop for the nearest torches")
check("stopSound(torch);" in body(view, "void WallTorchView::destroyTorch")
      and "stopSound(torch);" in body(view, "void WallTorchView::refresh"),
      "the loop is not stopped when a torch is removed or hidden")
check("destroyTorch(it->second);" in body(view, "void WallTorchView::stopAll"), "stopAll does not free the loops")
# With the content present every content file must be there; without it the content parts are named as not checked
if content_packages.has_content(ROOT):
    check(not not_present, "content files missing although the content is present: " + ", ".join(not_present))
else:
    content_packages.unchecked("check_wall_torches", not_present)
if problems:
    print("\n".join("PROBLEM: " + p for p in problems))
    sys.exit(1)

print("wall torch checks passed")
