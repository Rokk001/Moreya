#!/usr/bin/env python3
"""Checks config/roomAmbience.cfg (and the files it includes) without starting the game.

    python tools/check_room_ambience.py

Checks that the tags are balanced, that keys and values can be read, that every particle system used
exists in particles/*.particle with a material that has its texture, and that the mesh names and tile
visual names that are matched exist (names of rooms that only some builds have are accepted). It also
checks the room rule: every room type has at least 3 idle effects and 1 operation effect (see below).
Exits with 1 and prints every problem if something is wrong.

    python tools/check_room_ambience.py --table    prints the count per room (idle | operation | files:lines)

The config files, particle and material scripts and meshes are read from the public tree and from the content and room
packages (scripts/content_packages.py). Without the content config/roomAmbience.cfg is not present: the check then says
that it is not checked and exits with 0.
"""

import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import content_packages  # noqa: E402
import room_packages  # noqa: E402

# The game data and the content and room packages that are present: the game adds their asset folders and sounds alike
ROOTS = [ROOT] + [str(package) for package in content_packages.package_roots(ROOT)]
#: The main config file (core-config content package when it is not in the public tree)
AMBIENCE_CONFIG = str(content_packages.resolve(ROOT, "config/roomAmbience.cfg"))


def model_names():
    """The file names of the models folders of the game data and of the content and room packages."""
    return [path.name for path in content_packages.data_glob(ROOT, "models")]
# Stand-in material of the particle systems of a room package that is not present (their names are known, their
# scripts are not)
PACKAGED_MATERIAL = "<room package not present>"


def exists_any(*parts):
    """True when the file is in the game data or a present room package, or belongs to a room package that is not
    present (then only the config side is checked)."""
    relative = "/".join(parts)
    return (any(os.path.exists(os.path.join(root, *parts)) for root in ROOTS)
            or room_packages.is_missing_packaged(ROOT, relative))


def glob_any(*parts):
    """The files of the pattern in the game data and in the present room packages."""
    return [path for root in ROOTS for path in glob.glob(os.path.join(root, *parts))]


def sound_family_present(family):
    """True when a sound family folder holds an .ogg file in the game data or a present room package, or the family
    belongs to a room package that is not present."""
    prefix = "sounds/Spatial/" + family + "/"
    return (bool(glob_any("sounds", "Spatial", *family.split("/") + ["*.ogg"]))
            or any(room_packages.is_missing_packaged(ROOT, relative) for relative in room_packages.ASSET_ROOMS
                   if relative.startswith(prefix)))
SETTINGS = ("ScanInterval", "MaxParticles", "MaxParticlesReduced", "MaxMotions", "MaxOneShots", "MaxMarks", "MaxFlights", "OccupiedRadius",
            "ReducedDistanceFactor")
EFFECT_KEYS = ("Name", "Target", "Match", "When", "Event", "Kind", "System", "Motion", "After", "Offset", "Axis",
               "Amount", "Speed", "Flicker", "Duration", "Chance", "Spacing", "MaxDistance", "Priority", "Reduced",
               "NeedWall", "Clips", "Every", "Family", "Delay", "Mesh", "EndSystem", "Below", "Land", "From",
               "WallSide", "HeartRate", "Sound", "OwnerOnly", "Object", "Loop", "GrainMin", "DirtStage", "DirtStageMin", "Unlimited")
TARGETS = ("Object", "Tile", "Event")
WHENS = ("Always", "Occupied", "Empty", "Hit", "Locked", "Reloading", "Ready", "LowHealth", "Vacated", "Sleeping")
KINDS = ("Particle", "Motion", "Clip", "Model", "Shake", "Mark", "Sound", "Roll", "Turn", "Beam", "Projectile", "CreatureClip", "Crawl")
MOTIONS = ("Sway", "Wobble", "Spin", "Bob", "Pulse", "Flicker")
# Room tile visuals that only some builds have
OPTIONAL_VISUALS = ("guardRoom", "templeRoom")
# Events of the trap and door messages of the server; their Match names a trap or door type
TRAP_EVENTS = ("TrapFired", "TrapLinked", "DoorHit", "DoorHurt", "DoorWrecked", "DoorOpen", "DoorClose", "TrapBuilt",
               "TrapSold")
TRAP_TYPES = ("Spike", "Alarm", "Fear", "Gas", "Lightning", "Fireburst", "Freeze", "WatchBanner", "Trigger", "Cannon",
              "Boulder", "DoorWooden", "DoorIronbound", "DoorSteel", "DoorBarricade", "DoorSecret", "DoorRuned")
# Tile visuals a bridge can lie over
BRIDGE_VISUALS = ("lavaGround", "waterGround")


# The room rule: every room type needs at least this many effects that run all the time (idle: Always,
# on a tile or an object, also sounds) and this many that are tied to a state or an event (operation:
# Occupied, Vacated, Hit, Locked, Ready, Reloading, or an event at the room). Effects with When Empty
# and events without a Match (any room) are not counted, so a room cannot pass on the shared effects.
MIN_IDLE = 3
MIN_OPERATION = 1
# Room type -> tile visuals and object meshes (an effect counts for the room when its Match names one of them)
ROOM_RULE = (
    ("dungeonTemple", ("dungeonTempleRoom",), ("DungeonTempleObject",)),
    ("dormitory", ("dormitoryRoom",), ("*Bed", "Hammock")),
    ("treasury", ("treasuryRoom",), ("GoldstackLv1", "GoldstackLv2", "GoldstackLv3", "GoldstackLv4")),
    ("portal", ("portalRoom",), ("PortalObject",)),
    ("workshop", ("workshopRoom",), ("Chimney", "Anvil", "Grindstone", "WorkshopMachine1", "WorkshopMachine2")),
    ("trainingHall", ("trainingHallRoom",), ("TrainingDummy1", "TrainingDummy2", "TrainingDummy3", "TrainingDummy4")),
    ("library", ("libraryRoom",), ("Podium", "Bookcase", "Bookshelf")),
    ("hatchery", ("hatcheryRoom",), ("ChickenCoop", "Chicken")),
    ("crypt", ("cryptRoom",), ("KnightCoffin", "StoneCoffin", "CelticCross", "KnightStatue", "KnightStatue2")),
    ("portalWave", ("portalWaveRoom",), ()),
    ("prison", ("prisonRoom",), ("Skull", "FenceStraight", "FenceCorner")),
    ("bridgeWooden", ("bridge:WoodBridge",), ()),
    ("bridgeStone", ("bridge:StoneBridge",), ()),
    ("arena", ("arenaRoom",), ("WeaponShield1", "WeaponShield2")),
    ("casino", ("casinoRoom",), ("Roulette", "CasinoPokerTable", "CasinoWallBeer")),
    ("torture", ("tortureRoom",), ("TortureObject",)),
    ("guardRoom", ("guardRoom",), ()),
    ("temple", ("templeRoom",), ()),
    ("toilet", ("toiletRoom",), ("ToiletSeat",)),
)
# Idle effects that the client draws itself instead of reading them from the configuration: room -> (name, pattern
# that must be found in source/render/RenderManager.cpp). Such an effect counts for the room only while its drawing
# code is there, so removing it from the code makes the room rule fail again.
CLIENT_IDLE_EFFECTS = {
    "treasury": (
        ("sparkle of rich piles", r"TreasuryCreatureRules::glintLevel"),
        ("sliding coins on piles", r"TreasuryCreatureRules::slideLevel"),
        ("gold dust over full piles", r'createTreasuryEffect\(pile\.mRoom, "TreasuryGoldDust"'),
        ("glow lights over rich piles", r"^\s+applyTreasuryGlowLights\(\);"),
    ),
}
OPERATION_WHENS = ("Occupied", "Vacated", "Hit", "Locked", "Reloading", "Ready")


def read_lines(path):
    lines = []
    with open(path, encoding="utf-8") as handle:
        for raw in handle:
            words = raw.split("#", 1)[0].split()
            if words:
                lines.append(words)
    return lines


def is_number(text):
    try:
        float(text)
        return True
    except ValueError:
        return False


def tile_visuals():
    names = set(OPTIONAL_VISUALS)
    with open(os.path.join(ROOT, "source", "entities", "Tile.cpp"), encoding="utf-8") as handle:
        for match in re.finditer(r'return "([A-Za-z]+)";', handle.read()):
            names.add(match.group(1))
    return names


def particle_systems():
    systems = {}
    for path in glob_any("particles", "*.particle"):
        with open(path, encoding="utf-8") as handle:
            text = handle.read()
        for match in re.finditer(r"particle_system\s+(\S+)\s*\{(.*?)\n\}", text, re.S):
            material = re.search(r"^\s*material\s+(\S+)", match.group(2), re.M)
            systems[match.group(1)] = material.group(1) if material else None
    for room, names in room_packages.PACKAGED_PARTICLES.items():
        if not room_packages.has_room(ROOT, room):
            systems.update((name, PACKAGED_MATERIAL) for name in names)
    return systems


def materials():
    result = {}
    result[PACKAGED_MATERIAL] = []
    for room, names in room_packages.PACKAGED_MATERIALS.items():
        if not room_packages.has_room(ROOT, room):
            result.update((name, []) for name in names)
    for path in glob_any("materials", "scripts", "*.material"):
        with open(path, encoding="utf-8") as handle:
            text = handle.read()
        for match in re.finditer(r"^material\s+(\S+)", text, re.M):
            start = match.end()
            nxt = re.search(r"^material\s", text[start:], re.M)
            body = text[start:start + nxt.start()] if nxt else text[start:]
            textures = re.findall(r"^\s*texture\s+(\S+)", body, re.M)
            result[match.group(1)] = textures
    return result


SYSTEM_KEYS = ("material", "point_rendering", "particle_width", "particle_height", "cull_each", "quota",
               "billboard_type", "common_direction", "common_up_vector", "billboard_origin", "sorted", "texture_sheet_size")
EMITTER_KEYS = ("angle", "colour", "colour_range_start", "colour_range_end", "direction", "emission_rate", "position",
                "velocity", "velocity_min", "velocity_max", "time_to_live", "time_to_live_min", "time_to_live_max",
                "duration", "duration_min", "duration_max", "repeat_delay", "repeat_delay_min", "repeat_delay_max",
                "width", "height", "depth", "inner_width", "inner_height", "inner_depth")
EMITTERS = ("Point", "Box", "Ring")
AFFECTOR_KEYS = {
    "ColourFader": ("red", "green", "blue", "alpha"),
    "ColourFader2": ("red1", "green1", "blue1", "alpha1", "red2", "green2", "blue2", "alpha2", "state_change"),
    "TextureAnimator": ("texcoord_start", "texcoord_count", "duration", "random_offset"),
    "ColourInterpolator": tuple("time%d" % i for i in range(6)) + tuple("colour%d" % i for i in range(6)),
    "Scaler": ("rate",),
    "Rotator": ("rotation_speed_range_start", "rotation_speed_range_end", "rotation_range_start", "rotation_range_end"),
    "LinearForce": ("force_vector", "force_application"),
    "DirectionRandomiser": ("randomness", "scope", "keep_velocity"),
}
BILLBOARD_TYPES = ("point", "oriented_common", "oriented_self", "perpendicular_common", "perpendicular_self")


def check_particle_files(problems):
    """Looks for misspelled keys in the particle files of the room ambience (OGRE only logs them when it loads them)."""
    for path in sorted(glob_any("particles", "RoomAmbience*.particle")):
        base = os.path.basename(path)
        context = []
        pending = None
        with open(path, encoding="utf-8") as handle:
            for number, raw in enumerate(handle, 1):
                line = raw.split("//", 1)[0].strip()
                if not line:
                    continue
                where = "%s:%d" % (base, number)
                if line == "{":
                    context.append(pending)
                    pending = None
                    continue
                if line == "}":
                    context.pop()
                    continue
                words = line.split()
                if words[0] == "particle_system":
                    pending = ("system",)
                elif words[0] == "emitter":
                    pending = ("emitter",)
                    if len(words) < 2 or words[1] not in EMITTERS:
                        problems.append("%s: unknown emitter %s" % (where, line))
                elif words[0] == "affector":
                    kind = words[1] if len(words) > 1 else "?"
                    pending = ("affector", kind)
                    if kind not in AFFECTOR_KEYS:
                        problems.append("%s: unknown affector %s" % (where, kind))
                elif context:
                    scope = context[-1]
                    if scope == ("system",):
                        if words[0] not in SYSTEM_KEYS:
                            problems.append("%s: unknown system key %s" % (where, words[0]))
                        elif words[0] == "billboard_type" and words[1] not in BILLBOARD_TYPES:
                            problems.append("%s: unknown billboard type %s" % (where, words[1]))
                    elif scope == ("emitter",):
                        if words[0] not in EMITTER_KEYS:
                            problems.append("%s: unknown emitter key %s" % (where, words[0]))
                    elif scope and scope[0] == "affector":
                        if words[0] not in AFFECTOR_KEYS.get(scope[1], ()):
                            problems.append("%s: unknown key %s for affector %s" % (where, words[0], scope[1]))


def mesh_exists(name):
    return exists_any("models", name + ".mesh")


# Gold outside the treasury keeps the classic stack names of the server (GoldstackLv1 .. GoldstackLv<sizeCount>,
# source/render/LooseGoldMesh.h); the client draws them with heap meshes built at run time, so there is no mesh file of
# that name. An object effect matches the name the server sends (RoomAmbience::getObjectEffects).
_loose_gold_names = []


def loose_gold_names():
    """The classic stack names that the client draws with run-time meshes (read from LooseGoldMesh.h and .cpp)."""
    if not _loose_gold_names:
        with open(os.path.join(ROOT, "source", "render", "LooseGoldMesh.h"), encoding="utf-8") as handle:
            sizes = int(re.search(r"sizeCount = (\d+);", handle.read()).group(1))
        with open(os.path.join(ROOT, "source", "render", "LooseGoldMesh.cpp"), encoding="utf-8") as handle:
            prefix = re.search(r'StackPrefix = "(\w+)";', handle.read()).group(1)
        _loose_gold_names.extend("%s%d" % (prefix, size) for size in range(1, sizes + 1))
    return _loose_gold_names


def object_mesh_exists(name):
    """True when an object effect can match the mesh name: a mesh file or a stack name drawn with a run-time mesh."""
    return mesh_exists(name) or name in loose_gold_names()


# The piles of a treasury are meshes built at run time from their names (source/rooms/TreasuryGoldLayer.h):
# TreasuryGold_<level>_<four corner levels>_<variant>. A pattern with a trailing "*" matches a name that starts
# with it, as in the game.
PILE_PREFIX = "TreasuryGold_"
# Systems of the effects that the client starts itself on treasury piles (see TreasuryCreatureRules.h): sparkle from
# glintLevel on, sliding coins from slideLevel on. An idle effect with the same system on such a pile would double them.
PILE_OWN_SPARKLE_SYSTEMS = ("RoomAmbGoldGlint", "RoomAmbGoldGlintRich", "RoomAmbGoldShine")
PILE_OWN_SLIDE_SYSTEMS = ("RoomAmbCoinSlide",)
_pile_names = []


def pile_names():
    if not _pile_names:
        with open(os.path.join(ROOT, "source", "rooms", "TreasuryGoldLayer.h"), encoding="utf-8") as handle:
            layer = handle.read()
        max_level = int(re.search(r"maxLevel = (\d+);", layer).group(1))
        variants = int(re.search(r"variantCount = (\d+);", layer).group(1))
        for level in range(max_level + 1):
            for corners in range((max_level + 1) ** 4):
                digits = "".join(str((corners // (max_level + 1) ** i) % (max_level + 1)) for i in range(4))
                for variant in range(variants):
                    _pile_names.append("%s%d_%s_%d" % (PILE_PREFIX, level, digits, variant))
    return _pile_names


def pile_setting(name):
    with open(os.path.join(ROOT, "source", "rooms", "TreasurySettings.h"), encoding="utf-8") as handle:
        return int(re.search(r"int " + name + r" = (\d+);", handle.read()).group(1))


def pile_levels(match):
    """Levels of the piles a pattern matches, empty when it matches none"""
    if match.endswith("*"):
        head = match[:-1]
        names = [n for n in pile_names() if n.startswith(head)]
    else:
        names = [n for n in pile_names() if n == match]
    return set(int(n[len(PILE_PREFIX)]) for n in names)


# Validates one effect against the engine contract, including default sound intervals and object sound loops.
# Validate effect resources and the supported object clip and sound loop contracts.
def check_effect(effect, where, problems, visuals, systems, mats, counts):
    """Validate effect data, including object sounds with an implemented spatial-loop lifecycle."""
    for key in effect:
        if key not in EFFECT_KEYS:
            problems.append("%s: unknown key %s" % (where, key))
    name = effect.get("Name", ["?"])[0]
    where = "%s (%s)" % (where, name)
    target = effect.get("Target", ["?"])[0]
    if target not in TARGETS:
        problems.append("%s: bad Target %s" % (where, target))
        return
    kind = effect.get("Kind", ["?"])[0]
    if kind not in KINDS:
        problems.append("%s: bad Kind %s" % (where, kind))
    when = effect.get("When", ["Always"])[0]
    if when not in WHENS:
        problems.append("%s: bad When %s" % (where, when))
    if when == "Vacated" and target == "Event":
        problems.append("%s: When Vacated does not work on events" % where)
    if target == "Event":
        counts["events"] += 1
        if "Event" not in effect:
            problems.append("%s: event effect without Event" % where)
        else:
            counts["names"].add(effect["Event"][0])
        if kind not in ("Particle", "Shake", "Mark", "Sound", "Roll", "Beam", "Projectile", "Clip", "CreatureClip", "Crawl"):
            problems.append("%s: event effects must be particles, shakes, marks, sounds, rolls, beams, projectiles, clips or crawlers" % where)
    else:
        if "Match" not in effect:
            problems.append("%s: no Match" % where)
    if kind == "Sound":
        family = effect.get("Family", [None])[0]
        if target == "Tile":
            # A sound of a tile is heard from the nearest matching tile only (RoomAmbience::scanTiles)
            with open(os.path.join(ROOT, "source", "render", "RoomAmbience.cpp"), encoding="utf-8") as handle:
                if "nearestSounds" not in handle.read():
                    problems.append("%s: sounds of tiles lack their runtime (nearest tile)" % where)
        if family is None:
            problems.append("%s: sound without Family" % where)
        else:
            if not sound_family_present(family):
                problems.append("%s: no .ogg file for sound family %s" % (where, family))
        if "Delay" in effect and target != "Event":
            problems.append("%s: Delay only works for events" % where)
        # Object sounds inherit AmbienceEffect.mEvery when omitted; sound loops bypass that timer.
        if target in ("Object", "Tile") and "Every" not in effect and effect.get("Loop", ["no"])[0] not in ("yes", "true", "1"):
            with open(os.path.join(ROOT, "source", "render", "RoomAmbienceConfig.h"), encoding="utf-8") as handle:
                runtime_defaults = handle.read()
            default_every = re.search(r"const double DEFAULT_EFFECT_EVERY\s*=\s*([0-9.]+)\s*;", runtime_defaults)
            if default_every is None or float(default_every.group(1)) <= 0.0 or "mEvery(DEFAULT_EFFECT_EVERY)" not in runtime_defaults:
                problems.append("%s: a sound on an object needs Every or a positive runtime default" % where)
        if target not in ("Object", "Tile") and "Loop" in effect:
            problems.append("%s: sound loops only work on objects and tiles" % where)
    elif "Family" in effect or ("Delay" in effect and kind != "Crawl"):
        problems.append("%s: Family and Delay only belong to sounds" % where)
    if when in ("Locked", "Reloading", "Ready", "LowHealth", "Sleeping") and target != "Object":
        problems.append("%s: When %s only works on objects" % (where, when))
    if when == "LowHealth":
        below = effect.get("Below", [None])[0]
        if below is None or not is_number(below) or not 0.0 < float(below) <= 1.0:
            problems.append("%s: When LowHealth needs Below between 0 and 1" % where)
        if "Match" in effect and effect["Match"] != ["DungeonTempleObject"]:
            problems.append("%s: When LowHealth only works on the dungeon heart (DungeonTempleObject)" % where)
    elif "Below" in effect:
        problems.append("%s: Below only belongs to When LowHealth" % where)
    if kind in ("Shake", "Mark", "Beam", "Projectile") and target != "Event":
        problems.append("%s: shakes, marks, beams and projectiles only work as events" % where)
    if kind in ("Beam", "Projectile"):
        mesh = effect.get("Mesh", [None])[0]
        system = effect.get("System", [None])[0]
        if mesh is not None and not mesh_exists(mesh):
            problems.append("%s: no mesh %s" % (where, mesh))
        if kind == "Beam" and mesh is None:
            problems.append("%s: a beam needs a Mesh" % where)
        if kind == "Projectile" and mesh is None and system is None:
            problems.append("%s: a projectile needs a Mesh or a System" % where)
        if system is not None and system not in systems:
            problems.append("%s: unknown particle system %s" % (where, system))
        for key in ("From", "Duration", "Amount"):
            if key not in effect:
                problems.append("%s: %s without %s" % (where, kind.lower(), key))
        if "Duration" in effect and is_number(effect["Duration"][0]) and not 0.05 <= float(effect["Duration"][0]) <= 1.5:
            problems.append("%s: Duration of a flight must be between 0.05 and 1.5 seconds" % where)
        if "Amount" in effect and is_number(effect["Amount"][0]) and not 0.0 <= float(effect["Amount"][0]) <= 6.0:
            problems.append("%s: Amount of a flight must be between 0 and 6" % where)
        if "From" in effect and len(effect["From"]) == 3 and all(is_number(v) for v in effect["From"]):
            if max(abs(float(v)) for v in effect["From"]) > 20.0:
                problems.append("%s: From is more than 20 units away" % where)
        if kind == "Beam" and "Speed" not in effect:
            problems.append("%s: a beam needs Speed (flickers per second)" % where)
        if "Land" in effect:
            counts["lands"].append((where, effect["Land"][0]))
        if kind == "Beam" and "Land" in effect:
            problems.append("%s: only projectiles have Land" % where)
    elif "Land" in effect or "From" in effect or ("Mesh" in effect and kind not in ("Roll", "Model", "Crawl")):
        problems.append("%s: Mesh, Land and From only belong to beams and projectiles (Mesh also to rolls and models)" % where)
    if kind == "Shake":
        for key in ("Amount", "Duration", "Speed", "MaxDistance"):
            if key not in effect:
                problems.append("%s: shake without %s" % (where, key))
        if "Amount" in effect and is_number(effect["Amount"][0]) and float(effect["Amount"][0]) > 0.5:
            problems.append("%s: shake Amount above 0.5 is too strong" % where)
        if "Duration" in effect and is_number(effect["Duration"][0]) and float(effect["Duration"][0]) > 2.0:
            problems.append("%s: shake Duration above 2 seconds" % where)
    if kind == "Crawl":
        if target != "Event":
            problems.append("%s: crawlers only work as events" % where)
        mesh = effect.get("Mesh", [None])[0]
        if mesh is None or not mesh_exists(mesh):
            problems.append("%s: crawl without an existing Mesh (%s)" % (where, mesh))
        elif not exists_any("models", mesh + ".skeleton"):
            problems.append("%s: the crawl mesh %s has no skeleton for its Crawl clip" % (where, mesh))
        for key in ("Amount", "Speed", "Duration"):
            if key not in effect:
                problems.append("%s: crawl without %s" % (where, key))
        if "Amount" in effect and is_number(effect["Amount"][0]) and float(effect["Amount"][0]) > 10.0:
            problems.append("%s: crawl Amount above 10 creatures" % where)
        if "Duration" in effect and is_number(effect["Duration"][0]) and float(effect["Duration"][0]) > 30.0:
            problems.append("%s: crawl Duration above 30 seconds" % where)
    if kind == "Roll":
        if target != "Event":
            problems.append("%s: rolls only work as events" % where)
        mesh = effect.get("Mesh", [None])[0]
        if mesh is None or not mesh_exists(mesh):
            problems.append("%s: roll without an existing Mesh (%s)" % (where, mesh))
        for key in ("Amount", "Speed", "Duration", "System", "EndSystem"):
            if key not in effect:
                problems.append("%s: roll without %s" % (where, key))
        if "Amount" in effect and is_number(effect["Amount"][0]) and float(effect["Amount"][0]) > 6.0:
            problems.append("%s: roll Amount above 6 tiles" % where)
        if "Duration" in effect and is_number(effect["Duration"][0]) and float(effect["Duration"][0]) > 3.0:
            problems.append("%s: roll Duration above 3 seconds" % where)
        for key in ("System", "EndSystem"):
            name_ = effect.get(key, [None])[0]
            if name_ is not None:
                if name_ not in systems:
                    problems.append("%s: unknown particle system %s" % (where, name_))
                elif systems[name_] not in mats:
                    problems.append("%s: particle system %s uses unknown material %s" % (where, name_, systems[name_]))
    elif kind == "Turn":
        if target != "Object":
            problems.append("%s: turns only work on objects" % where)
        for key in ("Amount", "Speed"):
            if key not in effect:
                problems.append("%s: turn without %s" % (where, key))
        if "Speed" in effect and is_number(effect["Speed"][0]) and not 0.0 < float(effect["Speed"][0]) <= 90.0:
            problems.append("%s: turn Speed must be above 0 and at most 90 degrees per second" % where)
        if "Amount" in effect and is_number(effect["Amount"][0]) and not 0.0 < float(effect["Amount"][0]) <= 14.0:
            problems.append("%s: turn range (Amount) must be above 0 and at most 14 tiles" % where)
    if kind in ("Particle", "Mark"):
        system = effect.get("System", [None])[0]
        if system is None:
            problems.append("%s: particle without System" % where)
        elif system not in systems:
            problems.append("%s: unknown particle system %s" % (where, system))
        else:
            material = systems[system]
            if material not in mats:
                problems.append("%s: particle system %s uses unknown material %s" % (where, system, material))
            else:
                for texture in mats[material]:
                    if not exists_any("materials", "textures", texture):
                        problems.append("%s: material %s uses missing texture %s" % (where, material, texture))
    elif kind == "Model":
        mesh = effect.get("Mesh", [None])[0]
        if mesh is None:
            problems.append("%s: model without Mesh" % where)
        elif not exists_any("models", mesh):
            problems.append("%s: no mesh file %s" % (where, mesh))
        if target != "Tile":
            problems.append("%s: models only work on tiles" % where)
        if "Motion" in effect and effect["Motion"][0] not in MOTIONS:
            problems.append("%s: bad Motion %s" % (where, effect["Motion"][0]))
    elif kind == "Motion":
        bridges = target == "Tile" and all(m.startswith("bridge:") for m in effect.get("Match", []))
        if target != "Object" and not bridges:
            problems.append("%s: motions only work on objects and bridges" % where)
        motion = effect.get("Motion", [None])[0]
        if motion not in MOTIONS:
            problems.append("%s: bad Motion %s" % (where, motion))
    elif kind == "Clip":
        if target == "Tile":
            problems.append("%s: clips only work on objects and events" % where)
        if not effect.get("Clips"):
            problems.append("%s: clip effect without Clips" % where)
        if target == "Event":
            # The clip is played on the nearest of the objects named in Object, within Amount tiles of the event
            if not effect.get("Object"):
                problems.append("%s: an event clip needs Object (the meshes that play it)" % where)
            if "Amount" not in effect:
                problems.append("%s: an event clip needs Amount (radius in tiles)" % where)
            elif is_number(effect["Amount"][0]) and not 0.0 < float(effect["Amount"][0]) <= 6.0:
                problems.append("%s: the radius (Amount) of an event clip must be above 0 and at most 6 tiles" % where)
            if "Loop" in effect:
                problems.append("%s: Loop only belongs to clips of objects" % where)
        elif "Every" not in effect and effect.get("Loop", ["no"])[0] not in ("yes", "true", "1"):
            problems.append("%s: a clip on an object needs Every (or Loop yes)" % where)
    elif kind == "CreatureClip":
        if target != "Event":
            problems.append("%s: creature clips only work as events" % where)
        if not effect.get("Clips"):
            problems.append("%s: creature clip without Clips" % where)
        if "Object" in effect or "Loop" in effect:
            problems.append("%s: Object and Loop do not belong to creature clips" % where)
    for key in ("After", "Amount", "Speed", "Flicker", "Duration", "Every", "Chance", "Spacing", "MaxDistance", "Priority",
                "Delay", "Below", "GrainMin", "DirtStage", "DirtStageMin"):
        if key in effect and not is_number(effect[key][0]):
            problems.append("%s: %s is not a number" % (where, key))
    for key in ("Offset", "Axis", "From"):
        if key in effect and (len(effect[key]) != 3 or not all(is_number(v) for v in effect[key])):
            problems.append("%s: %s needs three numbers" % (where, key))
    if "Object" in effect and not (kind == "Clip" and target == "Event"):
        problems.append("%s: Object only belongs to clips of events" % where)
    if "Loop" in effect and kind != "Clip" and not (kind == "Sound" and target in ("Object", "Tile")):
        problems.append("%s: Loop only belongs to object clips and to object or tile sounds" % where)
    if kind == "Sound" and target in ("Object", "Tile") and effect.get("Loop", ["no"])[0] in ("yes", "true", "1"):
        with open(os.path.join(ROOT, "source", "render", "RoomAmbience.cpp"), encoding="utf-8") as handle:
            runtime = handle.read()
        for required in ("effect.mLoop && isSound", "startSpatialLoop(", "setSpatialLoopPosition(", "stopSpatialLoop(", "activeSoundLoops"):
            if required not in runtime:
                problems.append("%s: sound loop lacks its runtime lifecycle (%s)" % (where, required))
    for pattern in effect.get("Object", []):
        if "*" not in pattern and not mesh_exists(pattern):
            problems.append("%s: no mesh %s" % (where, pattern))
        elif "*" in pattern:
            part = pattern.replace("*", "")
            if not any(f.startswith(part) or f.endswith(part + ".mesh") for f in model_names()):
                problems.append("%s: wildcard %s matches no mesh" % (where, pattern))
    for key in ("Reduced", "NeedWall", "WallSide", "HeartRate", "OwnerOnly", "Loop"):
        if key in effect and effect[key][0] not in ("yes", "no", "true", "false", "1", "0"):
            problems.append("%s: %s needs yes or no" % (where, key))
    if "Sound" in effect:
        if target != "Event":
            problems.append("%s: Sound only works on event effects" % where)
        elif not sound_family_present(effect["Sound"][0]):
            problems.append("%s: no .ogg file in the sound family %s" % (where, effect["Sound"][0]))
    if "HeartRate" in effect and effect["HeartRate"][0] in ("yes", "true", "1") and "Speed" not in effect:
        problems.append("%s: HeartRate needs a Speed" % where)
    for match in effect.get("Match", []):
        if target == "Object" and match.startswith("trap:"):
            if not re.match(r"^[A-Za-z*]+$", match[len("trap:"):]):
                problems.append("%s: bad trap type %s" % (where, match))
        elif target == "Object" and match.startswith(PILE_PREFIX):
            levels = pile_levels(match) if "*" not in match[:-1] else set()
            if not levels:
                problems.append("%s: %s matches no treasury pile name" % (where, match))
            elif effect.get("When", ["Always"])[0] == "Always" and effect.get("Kind", [""])[0] == "Particle":
                system = effect.get("System", [""])[0]
                if system in PILE_OWN_SPARKLE_SYSTEMS and max(levels) >= pile_setting("glintLevel"):
                    problems.append("%s: %s doubles the sparkle that the client starts on piles of level %d and up"
                                    % (where, system, pile_setting("glintLevel")))
                if system in PILE_OWN_SLIDE_SYSTEMS and max(levels) >= pile_setting("slideLevel"):
                    problems.append("%s: %s doubles the sliding coins that the client starts on piles of level %d and up"
                                    % (where, system, pile_setting("slideLevel")))
        elif target == "Object":
            if "*" not in match and not object_mesh_exists(match):
                problems.append("%s: no mesh %s" % (where, match))
            elif "*" in match:
                pattern = match.replace("*", "")
                if not any(f.startswith(pattern) or f.endswith(pattern + ".mesh") for f in model_names()):
                    problems.append("%s: wildcard %s matches no mesh" % (where, match))
        elif match.startswith("bridge:"):
            name = match[len("bridge:"):]
            if name not in BRIDGE_VISUALS and not mesh_exists(name):
                problems.append("%s: unknown bridge mesh or visual %s" % (where, name))
        elif target == "Event" and effect.get("Event", [""])[0] in TRAP_EVENTS:
            if match not in TRAP_TYPES:
                problems.append("%s: unknown trap or door type %s" % (where, match))
        elif match not in visuals:
            problems.append("%s: unknown tile visual %s" % (where, match))
    counts["effects"] += 1


def check_file(path, problems, visuals, systems, mats, counts):
    lines = read_lines(path)
    base = os.path.basename(path)
    if not lines or lines[0] != ["[RoomAmbience]"]:
        problems.append("%s: must start with [RoomAmbience]" % base)
        return
    i = 1
    closed = False
    while i < len(lines):
        words = lines[i]
        i += 1
        if words == ["[/RoomAmbience]"]:
            closed = True
            break
        if words == ["[Settings]"]:
            while i < len(lines) and lines[i] != ["[/Settings]"]:
                if lines[i][0] not in SETTINGS or len(lines[i]) < 2 or not is_number(lines[i][1]):
                    problems.append("%s: bad setting %s" % (base, " ".join(lines[i])))
                i += 1
            i += 1
        elif words == ["[Effects]"]:
            while i < len(lines) and lines[i] != ["[/Effects]"]:
                if lines[i] != ["[Effect]"]:
                    problems.append("%s: expected [Effect], got %s" % (base, " ".join(lines[i])))
                    i += 1
                    continue
                i += 1
                effect = {}
                while i < len(lines) and lines[i] != ["[/Effect]"]:
                    if len(lines[i]) < 2:
                        problems.append("%s: key without value %s" % (base, lines[i][0]))
                    else:
                        effect[lines[i][0]] = lines[i][1:]
                    i += 1
                i += 1
                check_effect(effect, base, problems, visuals, systems, mats, counts)
            i += 1
        elif words[0] == "Include" and len(words) == 2:
            included = os.path.join(os.path.dirname(path), words[1])
            if os.path.exists(included):
                check_file(included, problems, visuals, systems, mats, counts)
        else:
            problems.append("%s: unexpected %s" % (base, " ".join(words)))
    if not closed:
        problems.append("%s: missing [/RoomAmbience]" % base)


def check_started_events(problems, names):
    """Every event that the code starts by name needs at least one effect in the configuration."""
    for source in ("RoomAmbience.cpp", "RoomAmbienceExtras.cpp"):
        path = os.path.join(ROOT, "source", "render", source)
        with open(path, encoding="utf-8") as handle:
            text = handle.read()
        for match in re.finditer(r'triggerEvent\("(\w+)"', text):
            if match.group(1) not in names:
                problems.append("%s starts the event %s, no effect in the configuration uses it" % (source, match.group(1)))


def collect_effects(path, found):
    """Reads every effect of a file and its includes with file and line (for the room rule)."""
    current = None
    with open(path, encoding="utf-8") as handle:
        for number, raw in enumerate(handle, 1):
            words = raw.split("#", 1)[0].split()
            if not words:
                continue
            if words == ["[Effect]"]:
                current = {"_where": "%s:%d" % (os.path.basename(path), number)}
            elif words == ["[/Effect]"]:
                found.append(current)
                current = None
            elif current is not None:
                current[words[0]] = words[1:]
            elif words[0] == "Include" and len(words) == 2:
                included = os.path.join(os.path.dirname(path), words[1])
                if os.path.exists(included):
                    collect_effects(included, found)


def client_idle_effects(room):
    """Where-strings of the idle effects of a room that the client draws itself and that are found in the code, and
    the names of those that are missing"""
    found = []
    missing = []
    path = os.path.join(ROOT, "source", "render", "RenderManager.cpp")
    with open(path, encoding="utf-8") as handle:
        lines = handle.read().splitlines()
    for name, pattern in CLIENT_IDLE_EFFECTS.get(room, ()):
        for number, line in enumerate(lines, 1):
            if re.search(pattern, line):
                found.append("RenderManager.cpp:%d (%s)" % (number, name))
                break
        else:
            missing.append(name)
    return found, missing


def count_rooms(effects):
    """Returns {room: (idle effects, operation effects)}, each a list of where-strings."""
    result = {}
    for room, visuals, meshes in ROOM_RULE:
        idle = []
        operation = []
        for effect in effects:
            matches = effect.get("Match", [])
            target = effect.get("Target", [""])[0]
            when = effect.get("When", ["Always"])[0]
            if target == "Event":
                if any(m in visuals for m in matches):
                    operation.append(effect["_where"])
            elif (target == "Tile" and any(m in visuals for m in matches)) or                     (target == "Object" and any(m in meshes for m in matches)):
                if when == "Always":
                    idle.append(effect["_where"])
                elif when in OPERATION_WHENS:
                    operation.append(effect["_where"])
        idle.extend(client_idle_effects(room)[0])
        result[room] = (idle, operation)
    return result


def check_room_rule(problems, table):
    effects = []
    collect_effects(AMBIENCE_CONFIG, effects)
    counts = count_rooms(effects)
    for room, (idle, operation) in counts.items():
        if table:
            print("%-14s idle %2d | operation %2d | %s | %s" % (room, len(idle), len(operation), ", ".join(idle),
                                                               ", ".join(operation)))
        for name in client_idle_effects(room)[1]:
            problems.append("room %s: the client effect \"%s\" is not found in source/render/RenderManager.cpp" % (room, name))
        if len(idle) < MIN_IDLE:
            problems.append("room %s has %d idle effects, needs %d" % (room, len(idle), MIN_IDLE))
        if len(operation) < MIN_OPERATION:
            problems.append("room %s has %d operation effects, needs %d" % (room, len(operation), MIN_OPERATION))


def main():
    problems = []
    counts = {"effects": 0, "events": 0, "lands": [], "names": set()}
    if not os.path.exists(AMBIENCE_CONFIG) and not content_packages.has_content(ROOT):
        content_packages.unchecked("check_room_ambience", ["config/roomAmbience.cfg and the files it includes"])
        return 0
    check_file(AMBIENCE_CONFIG, problems, tile_visuals(), particle_systems(),
               materials(), counts)
    check_particle_files(problems)
    for where, land in counts["lands"]:
        if land not in counts["names"]:
            problems.append("%s: Land event %s has no effect" % (where, land))
    check_started_events(problems, counts["names"])
    check_room_rule(problems, "--table" in sys.argv)
    if problems:
        for problem in problems:
            print("PROBLEM:", problem)
        return 1
    print("fine (%d effects, %d of them events)" % (counts["effects"], counts["events"]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
