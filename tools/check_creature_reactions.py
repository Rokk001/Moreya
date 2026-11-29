#!/usr/bin/env python3
"""Checks config/creatureReactions.cfg without starting the game.

    python tools/check_creature_reactions.py

Checks that the tags are balanced, that the values can be read, that the creatures of the groups and
variants exist in config/creatures.cfg and that every emote and effect used has a material, a texture
and a particle system. Exits with 1 and prints every problem if something is wrong.

config/creatureReactions.cfg and most emote, prop and effect files are content (core-config and core-models packages,
found through scripts/content_packages.py); without the content the check says that it is not checked and exits with 0.
"""

import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import content_packages  # noqa: E402


def data_path(*parts):
    """The file of a game data path: the public file, else the file of a content or room package, else the public path."""
    return str(content_packages.resolve(ROOT, "/".join(parts)))


def data_exists(*parts):
    """True when the game data file is in the public tree or in a content or room package."""
    return content_packages.data_file(ROOT, "/".join(parts)) is not None
PRIORITIES = ("death", "combat", "held", "event", "work", "mood", "ambient")
JOBS = ("Fighter", "Worker")
MOTIONS = ("hop", "shake", "squash", "spin", "turn", "look", "lookat", "sit", "lie", "startle", "lunge")
PROPS = ("juggle", "yoyo", "flip", "stack", "toss", "critter", "balance", "doodle", "shadow", "kick", "fall")
ROOMS = ("Hatchery", "Treasury", "Portal", "Dormitory", "Library", "Workshop", "TrainingHall", "Prison", "Torture",
         "Arena", "Temple", "Casino", "GuardRoom", "Crypt", "DungeonTemple")
SETTINGS = ("MaxSimultaneous", "MaxCameraDistance", "GroupStaggerMin", "GroupStaggerMax", "DefaultGroup",
            "MoodInterval", "MoodPerTick", "MoodWalkingChance", "ImpatientAfter", "ProudSeconds", "BoredAfter",
            "AmbientAfter", "SitAfter", "LieAfter", "LookRadius", "InteractionChance", "InteractionRadius",
            "InteractionPause", "ArenaSpectatorInterval", "ArenaCheerPause",
            "TwoWeaponMode", "TwoWeaponArmStrength", "ArrowFollowsHand",
            "ArrowPullDistance", "ArrowDrawTime", "ArrowRetakeGap", "ArrowReloadTime", "ArrowHandOffset",
            "WeaponTrail", "WeaponTrailLife",
            "WeaponTrailWidth", "WeaponTrailLength", "WeaponTrailColour", "WeaponTrailBrightness",
            "WeaponTrailMinShare", "WeaponTrailMax")
DRAG_EVENTS = ("DragWounded", "DraggedGroan", "PutWoundedDown")
RELATION_EVENTS = ("RelationFriend", "RelationBestFriend", "RelationLovers", "RelationNemesis", "RelationHated",
                   "RelationBreakUp")
# Sound: the sound family (below sounds/Spatial) played at the creature when the event is triggered
EVENT_KEYS = ("Name", "Priority", "Cooldown", "Probability", "GroupMax", "WhileWorking", "InHand", "Dying", "Sound")
VARIANT_KEYS = ("Name", "Weight", "Clip", "Fallback", "Emote", "Effect", "Motion", "Cooldown", "Probability",
                "Creatures", "Groups", "Jobs", "Moods", "RequiresSleepNeed", "RequiresWall", "RequiresNeighbour", "LookAtRoom",
                "LateEmote", "LateEffect", "Prop", "Spreads")


# Every entry of the reaction list (E events, R rooms, M moods, S meetings, A ambient) and the event(s) that show it.
# M03 lists the variants a to n instead.
CATALOGUE = {
    "E01": ("Victory",), "E02": ("GroupVictory",), "E03": ("LevelUp",), "E04": ("GoldGift",),
    "E05": ("ChickenGift",), "E06": ("PaydayPaid", "PaydayUnpaid"), "E07": ("Slapped",), "E08": ("PickedUp",),
    "E09": ("Dropped",), "E10": ("PortalArrival",), "E11": ("LeaveAngry",), "E12": ("Healed",),
    "E13": ("SpellHaste", "SpellStrength", "SpellDefense"), "E14": ("PrisonFreed", "PrisonConverted"),
    "E15": ("HurtWalk", "HurtIdle"), "E16": ("FleePanic",), "E17": ("AllyDied",), "E18": ("EnemySpotted",),
    "E19": ("HandHover", "HandHoverDuck"), "E20": ("Death",), "E21": ("LostFight",),
    "R01": ("LibraryWork", "ResearchDone", "ResearchLookUp"), "R02": ("WorkshopWork", "ItemCrafted", "ItemCraftedApplause"),
    "R03": ("TrainingWork", "TrainingDone"), "R04": ("TreasuryWork", "TreasuryFull"),
    "R05": ("HatcheryWork", "HatcheryMealDone"), "R06": ("DormitoryWork", "WakeRested"),
    "R07": ("TempleWork", "TempleDone"), "R08": ("PrisonWork", "PrisonConverted"),
    "R09": ("TortureWork", "TortureBroken"), "R10": ("ArenaWork", "ArenaBoutOver"),
    "R11": ("DigWork", "DigGold"), "R12": ("ClaimWork", "ClaimDone"), "R13": ("CarryGold", "GoldDelivered"),
    "M01": ("MoodHappy",), "M02": ("MoodContent",), "M03": ("MoodBored",), "M04": ("MoodAngry",),
    "M05": ("MoodUpset",), "M06": ("MoodScared",), "M07": ("MoodTired",), "M08": ("MoodHungry",),
    "M09": ("MoodGreedy",), "M10": ("MoodProud",), "M11": ("MoodImpatient",), "M12": ("MoodLeaving",),
    "S01": ("Chat", "ChatReply"), "S02": ("GroupVictory",), "S03": ("SparPush", "SparStumble"),
    "S04": ("LaughAtSlapped",), "S05": ("WaveAtFighter", "NodBack"), "S06": ("Grumble", "GrumbleBack"),
    "A01": ("AmbientIdle",), "A02": ("AmbientSitDown", "AmbientLieDown"), "A03": ("AmbientHabit",),
    "A04": ("AmbientLookFight", "AmbientLookSlap", "AmbientLookGold"),
}
BORED_VARIANTS = {
    "M03a": ("JuggleBalls",), "M03b": ("YoYo",), "M03c": ("WideYawn", "YawnCovered", "DoubleYawn", "YawnSpreads"),
    "M03d": ("TwiddleThumbs",), "M03e": ("FlipCoin",), "M03f": ("StackPebbles",), "M03g": ("DoodleInDust",),
    "M03h": ("PebbleAtWall",), "M03i": ("PlayWithBeetle",), "M03j": ("BalanceTool",), "M03k": ("ShadowFigures",),
    "M03l": ("NodOff",), "M03m": ("SighAtCeiling",), "M03n": ("KickPebbles",),
}


def check_catalogue(events, error):
    """Every entry of the reaction list has its events, and the events of the list have the variants of the list."""
    for entry, names in CATALOGUE.items():
        for name in names:
            if name not in events:
                error("catalogue %s: event %s is missing" % (entry, name))
    bored = events.get("MoodBored")
    have = set(v["Name"][0] for v in bored["variants"] if "Name" in v) if bored else set()
    for entry, names in BORED_VARIANTS.items():
        for name in names:
            if name not in have:
                error("catalogue %s: MoodBored has no variant %s" % (entry, name))


def read_lines(path):
    """Returns the lines of the file as lists of words, without comments and empty lines."""
    lines = []
    with open(path, encoding="utf-8") as handle:
        for raw in handle:
            words = raw.split("#", 1)[0].split()
            if words:
                lines.append(words)
    return lines


def is_number(text):
    """True if the text can be read as a number."""
    try:
        float(text)
        return True
    except ValueError:
        return False


def creature_names():
    """Returns the names of all creatures of config/creatures.cfg (joined with its own rows of the content)."""
    names = set()
    for raw in content_packages.read_text(ROOT, "config/creatures.cfg").splitlines():
        words = raw.split("#", 1)[0].split()
        if len(words) >= 2 and words[0] == "Name":
            names.add(words[1])
    return names


def collect(pattern, directory, extension):
    """Returns what the regular expression finds in all files with this extension of the directory, in the public tree
    and in the content and room packages."""
    found = set()
    for path in content_packages.data_glob(ROOT, directory.replace(os.sep, "/"), "*" + extension):
        with open(str(path), encoding="utf-8") as handle:
            found.update(re.findall(pattern, handle.read(), re.MULTILINE))
    return found


def main():
    """Checks the whole file, prints every problem and returns the exit code."""
    errors = []
    if not data_exists("config", "creatureReactions.cfg") and not content_packages.has_content(ROOT):
        content_packages.unchecked("check_creature_reactions", ["config/creatureReactions.cfg"])
        return 0
    lines = read_lines(data_path("config", "creatureReactions.cfg"))
    creatures = creature_names()
    materials = collect(r"^\s*material\s+(\S+)", os.path.join("materials", "scripts"), ".material")
    particles = collect(r"^\s*particle_system\s+(\S+)", "particles", ".particle")

    def error(text):
        """Remembers one problem."""
        errors.append(text)

    if not lines or lines[0] != ["[CreatureReactions]"] or lines[-1] != ["[/CreatureReactions]"]:
        error("the file must start with [CreatureReactions] and end with [/CreatureReactions]")
        return finish(errors)

    groups = {}
    events = {}
    index = 1
    block = None
    event = None
    variant = None
    group = None
    while index < len(lines) - 1:
        words = lines[index]
        index += 1
        key = words[0]
        if key in ("[Settings]", "[Groups]", "[Events]"):
            if block is not None:
                error("%s inside %s" % (key, block))
            block = key
            continue
        if key in ("[/Settings]", "[/Groups]", "[/Events]"):
            if block != key.replace("/", ""):
                error("%s without %s" % (key, key.replace("/", "")))
            block = None
            continue

        if block == "[Settings]":
            if key not in SETTINGS:
                error("unknown setting %s" % key)
            elif len(words) < 2 or (key != "DefaultGroup" and not is_number(words[1])):
                error("setting %s needs a value" % key)
            elif key == "ArrowHandOffset" and not (len(words) == 4 and all(is_number(w) for w in words[1:])):
                error("setting ArrowHandOffset needs three numbers")
        elif block == "[Groups]":
            if key == "[Group]":
                group = {"Name": None, "Creatures": []}
            elif key == "[/Group]":
                if not group or not group["Name"]:
                    error("group without Name")
                else:
                    groups[group["Name"]] = group["Creatures"]
                group = None
            elif group is None:
                error("%s outside [Group]" % key)
            elif key == "Name" and len(words) >= 2:
                group["Name"] = words[1]
            elif key == "Creatures":
                group["Creatures"] = words[1:]
                for name in words[1:]:
                    if name not in creatures:
                        error("group %s: unknown creature %s" % (group["Name"], name))
            else:
                error("unknown group key %s" % key)
        elif block == "[Events]":
            if key == "[Event]":
                event = {"Name": None, "variants": []}
            elif key == "[/Event]":
                if not event or not event["Name"]:
                    error("event without Name")
                elif event["Name"] in events:
                    error("event %s defined twice" % event["Name"])
                elif not event["variants"]:
                    error("event %s has no variant" % event["Name"])
                else:
                    events[event["Name"]] = event
                event = None
            elif key == "[Variant]":
                variant = {}
            elif key == "[/Variant]":
                if variant is None or event is None:
                    error("[/Variant] outside an event")
                else:
                    event["variants"].append(variant)
                variant = None
            elif variant is not None:
                check_variant(key, words, variant, event, creatures, groups, materials, particles, error)
            elif event is not None:
                if key not in EVENT_KEYS:
                    error("unknown event key %s" % key)
                elif len(words) < 2:
                    error("event key %s needs a value" % key)
                elif key == "Name":
                    event["Name"] = words[1]
                elif key == "Priority" and words[1] not in PRIORITIES:
                    error("event %s: unknown priority %s" % (event["Name"], words[1]))
                elif key in ("Cooldown", "Probability", "GroupMax") and not is_number(words[1]):
                    error("event %s: %s must be a number" % (event["Name"], key))
                elif key == "Probability" and not 0.0 <= float(words[1]) <= 1.0:
                    error("event %s: Probability must be between 0 and 1" % event["Name"])
                elif key == "Sound" and "/" not in words[1]:
                    error("event %s: Sound must be a family below sounds/Spatial (Folder/Name)" % event["Name"])
                if key in EVENT_KEYS and len(words) >= 2:
                    event.setdefault(key, words[1])
            else:
                error("%s outside [Event]" % key)
        else:
            error("%s outside a block" % key)

    if block is not None or event is not None or variant is not None or group is not None:
        error("a block, event, variant or group is not closed")

    for name, found in events.items():
        for found_variant in found["variants"]:
            target = found_variant.get("Spreads")
            if target and target[0] not in events:
                error("event %s: Spreads names the unknown event %s" % (name, target[0]))

    check_relationship_events(events, error)
    check_drag_events(events, error)
    check_catalogue(events, error)

    check_material_lookups(error)

    default_group = None
    for words in lines:
        if words[0] == "DefaultGroup" and len(words) >= 2:
            default_group = words[1]
    if default_group is not None and default_group not in groups:
        error("DefaultGroup %s is not a defined group" % default_group)

    return finish(errors, len(events))


def check_relationship_events(events, error):
    """The events CreatureReactions::noteRelationshipTier triggers must exist, show an emote and not spam."""
    with open(os.path.join(ROOT, "source", "render", "CreatureReactions.cpp"), encoding="utf-8") as handle:
        used = set(re.findall(r'"(Relation[A-Za-z]+)"', handle.read()))
    if used != set(RELATION_EVENTS):
        error("CreatureReactions.cpp triggers %s, expected %s" % (sorted(used), sorted(RELATION_EVENTS)))
    for name in RELATION_EVENTS:
        found = events.get(name)
        if found is None:
            error("relationship event %s is missing" % name)
            continue
        if float(found.get("Cooldown", "0")) < 30:
            error("event %s: Cooldown must be at least 30 seconds" % name)
        for found_variant in found["variants"]:
            if "Emote" not in found_variant:
                error("event %s: variant %s has no Emote" % (name, found_variant.get("Name", ["?"])[0]))


def check_drag_events(events, error):
    """The worker that pulls a hurt creature by the legs and the creature that is pulled: the events that
    WorkerReactions.cpp shows for the clips Drag and Dragged must exist, show an emote and be rare enough."""
    with open(os.path.join(ROOT, "source", "render", "WorkerReactions.cpp"), encoding="utf-8") as handle:
        text = handle.read()
    for name in DRAG_EVENTS:
        if '"%s"' % name not in text:
            error("WorkerReactions.cpp does not show the drag event %s" % name)
        found = events.get(name)
        if found is None:
            error("drag event %s is missing" % name)
            continue
        if float(found.get("Cooldown", "0")) < 4:
            error("event %s: Cooldown must be at least 4 seconds" % name)
        for found_variant in found["variants"]:
            if "Emote" not in found_variant:
                error("event %s: variant %s has no Emote" % (name, found_variant.get("Name", ["?"])[0]))
    if "PickWounded" in text or "PickWounded" in events:
        error("PickWounded is gone: wounded creatures are pulled, not lifted")


def check_variant(key, words, variant, event, creatures, groups, materials, particles, error):
    """Checks one line of a variant: known key, value types and that icons, effects, creatures, groups and jobs exist."""
    where = "event %s" % (event["Name"] if event else "?")
    if key not in VARIANT_KEYS:
        error("%s: unknown variant key %s" % (where, key))
        return
    if len(words) < 2:
        error("%s: variant key %s needs a value" % (where, key))
        return
    variant[key] = words[1:]
    if key in ("Weight", "Cooldown", "Probability") and not is_number(words[1]):
        error("%s: %s must be a number" % (where, key))
    if key == "Weight" and is_number(words[1]) and float(words[1]) <= 0:
        error("%s: Weight must be above 0" % where)
    if key == "Probability" and is_number(words[1]) and not 0.0 <= float(words[1]) <= 1.0:
        error("%s: Probability must be between 0 and 1" % where)
    if key in ("Clip", "Fallback") and not all(is_number(w) for w in words[2:]):
        error("%s: %s speed and range must be numbers" % (where, key))
    if key == "Fallback" and len(words) in (4,):
        error("%s: Fallback needs both start and end" % where)
    if key in ("Emote", "LateEmote"):
        if "CreatureEmote_" + words[1] not in materials:
            error("%s: no material CreatureEmote_%s" % (where, words[1]))
        elif not data_exists("materials", "textures", "CreatureEmote%s.png" % words[1]):
            error("%s: no texture for emote %s" % (where, words[1]))
        if not all(is_number(w) for w in words[2:]):
            error("%s: %s times must be numbers" % (where, key))
    if key in ("Effect", "LateEffect"):
        if words[1] not in particles:
            error("%s: no particle system %s" % (where, words[1]))
        if not all(is_number(w) for w in words[2:]):
            error("%s: %s times must be numbers" % (where, key))
    if key == "Prop":
        if len(words) != 6 or words[1] not in PROPS or not all(is_number(w) for w in words[3:]):
            error("%s: Prop must be '<%s> <sprite> <count> <size> <seconds>'" % (where, "|".join(PROPS)))
        elif words[1] == "fall":
            if not data_exists("models", words[2]):
                error("%s: no model %s for the prop" % (where, words[2]))
        elif "CreatureProp_" + words[2] not in materials:
            error("%s: no material CreatureProp_%s" % (where, words[2]))
        elif not data_exists("materials", "textures", "CreatureProp%s.png" % words[2]):
            error("%s: no texture for prop %s" % (where, words[2]))
    if key == "Moods" and not all(w in ("happy", "neutral", "unhappy") for w in words[1:]):
        error("%s: Moods must be happy, neutral or unhappy" % where)
    if key == "LookAtRoom" and words[1] not in ROOMS:
        error("%s: unknown room %s" % (where, words[1]))
    if key in ("RequiresWall", "RequiresNeighbour") and words[1] not in ("yes", "no"):
        error("%s: %s must be yes or no" % (where, key))
    if key == "Motion" and (words[1] not in MOTIONS or len(words) < 5 or not all(is_number(w) for w in words[2:5])):
        error("%s: Motion must be '<%s> <count> <amount> <seconds>'" % (where, "|".join(MOTIONS)))
    if key == "Creatures":
        for name in words[1:]:
            if name not in creatures:
                error("%s: unknown creature %s" % (where, name))
    if key == "Groups":
        for name in words[1:]:
            if name not in groups:
                error("%s: unknown group %s" % (where, name))
    if key == "Jobs":
        for name in words[1:]:
            if name not in JOBS:
                error("%s: unknown job %s" % (where, name))
    if key == "RequiresSleepNeed" and words[1] not in ("yes", "no"):
        error("%s: RequiresSleepNeed must be yes or no" % where)


def check_material_lookups(error):
    """The materials live in the resource group Graphics; a lookup without the group never finds them."""
    path = os.path.join(ROOT, "source", "render", "CreatureReactions.cpp")
    with open(path, encoding="utf-8") as source:
        text = source.read()
    for found in re.finditer(r"MaterialManager::getSingleton\(\)\.resourceExists\(([^;]*?)\)\)", text):
        if "," not in found.group(1):
            error("CreatureReactions.cpp: MaterialManager resourceExists(%s) needs the group \"Graphics\"" % found.group(1))


def finish(errors, nb_events=0):
    """Prints the problems (or the summary) and returns the exit code."""
    if errors:
        for text in errors:
            print("ERROR: " + text)
        return 1
    print("creatureReactions.cfg is fine (%d events)" % nb_events)
    return 0


if __name__ == "__main__":
    sys.exit(main())
