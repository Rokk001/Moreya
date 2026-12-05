#!/usr/bin/env python3
"""Static check of the door skeletons, the look of the secret door and the sold sounds (no compiler needed).

    python source/tests/check_door_final.py

Checks that every door model links to its own skeleton with the right clips, that the closed secret door gets
a wall material for players who are not allied with its owner, that the barricade collapse takes the length of its
clip from the skeleton, and that the sold sounds exist, are used by the config and are in CREDITS.

The door models, their material, the trap effects and the sold sounds lie in the content packages, their rows in the
CREDITS of the content repository (scripts/content_packages.py); without the content those parts are named as not
checked and the code is still checked.
"""

import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import campaign_packages  # noqa: E402
import content_packages  # noqa: E402
import private_tools  # noqa: E402
HAS_CONTENT = content_packages.has_content(ROOT)


def read(*parts, binary=False):
    """Returns the content of a file below the repository root or of a game data file of a content package, as bytes
    when binary is true."""
    with open(content_packages.resolve(ROOT, "/".join(parts)), "rb" if binary else "r",
              **({} if binary else {"encoding": "utf-8"})) as handle:
        return handle.read()


problems = []
# The rows of the public tree and, with the content, of the content repository
credits = read("CREDITS")
if HAS_CONTENT:
    credits += "\n" + read(str(campaign_packages.content_repository(ROOT) / "CREDITS"))

DOORS = {
    "DoorIronbound": (b"Open", b"Close", b"Destroyed"),
    "DoorSteel": (b"Open", b"Close", b"Destroyed"),
    "DoorSecret": (b"Open", b"Close", b"Destroyed"),
    "DoorRune": (b"Open", b"Close", b"Destroyed"),
    "DoorBarricade": (b"Collapse", b"Destroyed"),
}
if not HAS_CONTENT:
    content_packages.unchecked("check_door_final", ["door models and skeletons of the content"])
else:
    for name, clips in DOORS.items():
        mesh = read("models", name + ".mesh", binary=True)
        if (name + ".skeleton").encode() not in mesh:
            problems.append("%s.mesh does not link to its own skeleton" % name)
        if b"WoodenDoor.skeleton" in mesh:
            problems.append("%s.mesh still uses the shared wooden door skeleton" % name)
        skeleton_path = content_packages.resolve(ROOT, "models/" + name + ".skeleton")
        if not os.path.exists(skeleton_path):
            problems.append("models/%s.skeleton is missing" % name)
            continue
        skeleton = read("models", name + ".skeleton", binary=True)
        for clip in clips:
            if clip not in skeleton:
                problems.append("%s.skeleton lacks the clip %s" % (name, clip.decode()))
        if "models/%s.skeleton" % name not in credits:
            problems.append("models/%s.skeleton is not in CREDITS" % name)
# The rig tool is a private tool (scripts/private_tools.py): it must be present in the private tools folder when that is there
if private_tools.missing(ROOT, "check_door_final", ["tools/blender-assets/door_skeletons.py"]):
    problems.append("tools/blender-assets/door_skeletons.py is missing")
if HAS_CONTENT and b"Collapse" not in read("models", "WoodenDoor.skeleton", binary=True):
    problems.append("WoodenDoor.skeleton lost its clips")

# The look of the secret door: the server shows a wall to every seat that did not discover the door (the tile
# and the door entity only go to the allies and the seats that saw it used); a seat that has the door entity
# sees the door itself, so the client must not paint a wall over it
if "appearsAsWallForSeat(tile, this)" not in read("source", "game", "Seat.cpp"):
    problems.append("the tile of an undiscovered secret door is not sent as a wall")
if "mSeatsNotHidden" not in read("source", "entities", "TrapEntity.cpp"):
    problems.append("the secret door entity is not limited to the seats that saw it")
for client_file in (("source", "render", "RenderManager.cpp"), ("source", "render", "RenderManager.h"),
        ("source", "entities", "DoorEntity.cpp")):
    if "rrUpdateSecretDoorLook" in read(*client_file):
        problems.append(client_file[-1] + " paints a wall look over the secret door of a seat that discovered it")
if HAS_CONTENT and "DoorSecretWall" in read("materials", "scripts", "DoorTypes.material"):
    problems.append("DoorTypes.material has a wall look for the secret door")

# The collapse takes its length from the clip
ambience = read("source", "render", "RoomAmbience.cpp")
update = ambience[ambience.index("void RoomAmbience::updateCollapses"):ambience.index("void RoomAmbience::destroyCollapse")]
if 'getAnimationState(it->mClip)->getLength()' not in update or "clipLength = 0.7" in update:
    problems.append("updateCollapses does not take the clip length from the skeleton")

# Every door type shows its wreck on a ghost copy: the barricade with Collapse, all others with Destroyed
start = ambience[ambience.index("void RoomAmbience::startCollapse"):ambience.index("void RoomAmbience::updateCollapses")]
if '(typeName == BARRICADE_TYPE) ? COLLAPSE_CLIP : DESTROYED_CLIP' not in start or         'BARRICADE_TYPE = "DoorBarricade"' not in ambience or 'COLLAPSE_CLIP = "Collapse"' not in ambience or         'DESTROYED_CLIP = "Destroyed"' not in ambience:
    problems.append("startCollapse does not pick Collapse for the barricade and Destroyed for every other door")
if "entityPrefix" not in start or '"DoorBarricade_"' in start:
    problems.append("startCollapse still only finds barricade entities")
if "hasAnimationState(clipName)" not in start or "createEntity(name, entity->getMeshName()" not in start:
    problems.append("startCollapse does not check the clip on the ghost copy of the door mesh")
if "state = ghost->getAnimationState(clipName)" not in start or "collapse.mClip = clipName" not in start:
    problems.append("startCollapse does not play the picked clip on the ghost copy")
wrecked = ambience[ambience.index("case 3:", ambience.index("void RoomAmbience::notifyTrapEffect")):]
wrecked = wrecked[:wrecked.index("break;")]
if "startCollapse(tileX, tileY, typeName)" not in wrecked or 'typeName == "DoorBarricade"' in wrecked:
    problems.append("doorWrecked does not start the wreck for every door type")
if "std::string mClip;" not in read("source", "render", "RoomAmbience.h"):
    problems.append("Collapse does not remember its clip")

# The glint of a secret door is shown to its keeper only (it must not give the door away to the enemy)
# (the trap effects lie in the content package core-config)
config = read("config", "roomAmbienceTraps.cfg") if HAS_CONTENT else None
if config is None:
    content_packages.unchecked("check_door_final", ["config/roomAmbienceTraps.cfg door effects and sold sounds",
                                                    "materials/scripts/DoorTypes.material"])
else:
    # (the lock glow and the opening and closing sounds too; the hit dust and the wrecking stay for everybody)
    for secret_effect in ("SecretDoorGlint", "SecretDoorDust", "SecretDoorLockGlow", "DoorSecretOpenSound", "DoorSecretCloseSound"):
        found = re.search(r"Name\s+" + secret_effect + r"\s(.*?)\[/Effect\]", config, re.S)
        if found is None or not re.search(r"^\s*OwnerOnly\s+yes\s*$", found.group(1), re.M):
            problems.append("the effect " + secret_effect + " is not OwnerOnly")
    for open_effect in ("DoorLockGlow", "DoorHitDust", "DoorSecretHitSound", "DoorSecretBreakSound", "SecretDoorRevealed"):
        found = re.search(r"Name\s+" + open_effect + r"\s(.*?)\[/Effect\]", config, re.S)
        if found is not None and re.search(r"^\s*OwnerOnly\s", found.group(1), re.M):
            problems.append("the effect " + open_effect + " must stay visible to everybody")
    lock = re.search(r"Name\s+DoorLockGlow\s(.*?)\[/Effect\]", config, re.S)
    if lock is None or "trap:DoorSecret" in lock.group(1) or "trap:DoorRuned" not in lock.group(1):
        problems.append("DoorLockGlow must keep the other doors and not the secret door")
    split = re.search(r"Name\s+SecretDoorLockGlow\s(.*?)\[/Effect\]", config, re.S)
    if split is None or "Match       trap:DoorSecret\n" not in split.group(1) or "When        Locked" not in split.group(1):
        problems.append("SecretDoorLockGlow is not the locked glow of the secret door")
ambience = read("source", "render", "RoomAmbience.cpp")
if "effect.mOwnerOnly" not in ambience or "entity->getSeat() != localPlayer->getSeat()" not in ambience:
    problems.append("scanObjects does not filter OwnerOnly effects by the seat")
if "const Seat* owner" not in ambience or "localPlayer->getSeat() != owner" not in ambience or "(owner == nullptr)" not in ambience:
    problems.append("triggerEvent does not filter OwnerOnly effects by the owner")
door_entity = read("source", "entities", "DoorEntity.cpp")
if door_entity.count("false, getSeat())") != 2:
    problems.append("the door open and close events do not pass the owner")
if "effect.mOwnerOnly" not in read("source", "render", "RoomAmbienceConfig.cpp"):
    problems.append("the config parser does not read OwnerOnly")

# The sold sounds
if config is not None:
    for family, names in (("Doors/Door/Sold", "DoorWooden"), ("Traps/Trap/Sold", "Spike")):
        block = re.search(r"\[Effect\]((?:(?!\[/Effect\]).)*?Family\s+%s\s(?:(?!\[/Effect\]).)*)\[/Effect\]" % re.escape(family), config, re.S)
        if block is None:
            problems.append("no effect with the family " + family)
            continue
        text = block.group(1)
        if "Event       TrapSold" not in text or "Kind        Sound" not in text or names not in text:
            problems.append("the effect of %s is not a sound for TrapSold of %s" % (family, names))
        # The two own recordings of the family
        for number in (1, 2):
            ogg = "sounds/Spatial/%s/%02d.ogg" % (family, number)
            if content_packages.data_file(ROOT, ogg) is None:
                problems.append("sound file %s is missing" % ogg)
            elif ogg not in credits:
                problems.append("sound file %s is not in CREDITS" % ogg)
            elif read(*ogg.split("/"), binary=True)[:4] != b"OggS":
                problems.append("%s is not an Ogg file" % ogg)
generator = read("tools", "gen_trap_door_sounds.py")
for text in ('("Door", "Sold", door_sold)', '("Trap", "Sold", trap_sold)'):
    if text not in generator:
        problems.append("the sound generator lacks " + text)

if problems:
    for problem in problems:
        print("PROBLEM: " + problem)
    sys.exit(1)
print("fine")
