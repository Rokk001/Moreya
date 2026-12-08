#!/usr/bin/env python3
"""Static check of the trap and door effect notification (no compiler needed).

    python source/tests/check_trap_effect_notification.py

Checks that the trap notification keeps its position before timeLimit (campaign victory, equipment and infirmary notifications are appended,
so existing values stay unchanged), that packet fields are written and read in the same order, that the
trap effect kinds only grew at the end, and that every event the client raises has a handler in the
config and every event of the config is raised.
The config lies in the content packages (scripts/content_packages.py); without the content the code part is checked
and the config part is named as not checked.
"""

import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import content_packages  # noqa: E402


def read(*parts):
    """Returns the text of a file below the repository root."""
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as handle:
        return handle.read()


def content(*parts):
    """Returns the text of a game data file of the public tree or of a content package, or None without the content."""
    path = content_packages.data_file(ROOT, "/".join(parts))
    return None if path is None else path.read_text(encoding="utf-8")


problems = []
header = read("source", "network", "ServerNotification.h")
body = header[header.index("enum class ServerNotificationType"):]
body = body[:body.index("};")]
names = re.findall(r"^\s*([A-Za-z_]\w*)\s*,?\s*(?://.*)?$", body, re.M)
if names[-19:] != ["timeLimit", "campaignVictory", "merchantWindow", "merchantSettings", "labWindow", "labSettings", "tavernWindow", "tavernPayer", "infirmaryWindow", "infirmarySettings", "ghostRoomSettings", "spaPayer", "creatureJump", "workerSettings", "dungeonbookRoster", "setHandCooldown", "startGameRefused", "possessionSkillBar", "tutorialWindow"]:
    problems.append("campaignVictory must follow timeLimit without moving existing values")
if "trapEffect" not in names or names.index("trapEffect") + 1 != names.index("timeLimit"):
    problems.append("trapEffect must be right before timeLimit")
# Only the chicken notifications of the hatchery may sit between relationshipTier and trapEffect, in this order
BETWEEN_RELATIONSHIP_AND_TRAP = ["chickenKindChanged", "chickenFight", "hatcheryNests", "chickenRoofFlight", "chickenMount"]
if "relationshipTier" not in names:
    problems.append("trapEffect must follow relationshipTier")
elif "trapEffect" in names:
    between = names[names.index("relationshipTier") + 1:names.index("trapEffect")]
    if between != [name for name in BETWEEN_RELATIONSHIP_AND_TRAP if name in between]:
        problems.append("trapEffect must follow relationshipTier (only %s may be between them, in this order): %s"
                        % (", ".join(BETWEEN_RELATIONSHIP_AND_TRAP), between))

if '"trapEffect"' not in read("source", "network", "ServerNotification.cpp"):
    problems.append("trapEffect has no name in ServerNotification.cpp")

trap_h = read("source", "traps", "Trap.h")
kinds = re.search(r"enum class TrapEffectKind[^{]*\{(.*?)\}", trap_h, re.S)
values = re.findall(r"(\w+)\s*=\s*(\d+)", kinds.group(1)) if kinds else []
if [name for name, _ in values] != ["fired", "linked", "doorHit", "doorWrecked", "reloading", "ready"] or \
        [int(number) for _, number in values] != [0, 1, 2, 3, 4, 5]:
    problems.append("TrapEffectKind values changed: %s" % values)

trap_cpp = read("source", "traps", "Trap.cpp")
client = read("source", "network", "ODClient.cpp")
send = trap_cpp[trap_cpp.index("void Trap::fireTrapEffect"):]
send = send[:send.index("bool Trap::forceTrigger")]
if "static_cast<int32_t>(kind) << tile->getX() << tile->getY()" not in send or \
        "<< typeName << static_cast<float>(fraction)" not in send:
    problems.append("server packet order is not kind, x, y, type name, fraction")
handler = client[client.index("case ServerNotificationType::trapEffect:"):]
handler = handler[:handler.index("break;")]
if "packetReceived >> effectKind >> tileX >> tileY >> typeName >> fraction" not in handler:
    problems.append("client reads the packet in another order")

ambience = read("source", "render", "RoomAmbience.cpp")
door_entity = read("source", "entities", "DoorEntity.cpp")
raised = set(re.findall(r'triggerEvent\("((?:Trap|Door)\w+)"', ambience + door_entity))
# Events the scan of the entities raises (built, sold)
raised |= set(re.findall(r'mEvent = "(Trap\w+)"', ambience))
config = content("config", "roomAmbienceTraps.cfg")
if config is None:
    content_packages.unchecked("check_trap_effect_notification", ["config/roomAmbienceTraps.cfg"])
else:
    configured = set(re.findall(r"^\s*Event\s+((?:Trap|Door)\w+)", config, re.M))
    if raised != configured:
        problems.append("events raised %s, events configured %s" % (sorted(raised), sorted(configured)))

# Reload state: sent once per change (not per turn), only for traps, and used by the client
doup = trap_cpp[trap_cpp.index("void Trap::doUpkeep"):]
doup = doup[:doup.index("bool Trap::fireTile")]
if "wasReloading" not in doup or "TrapEffectKind::ready" not in doup:
    problems.append("the end of a reload is not sent once")
fire = trap_cpp[trap_cpp.index("bool Trap::fireTile"):trap_cpp.index("void Trap::fireTrapEffect")]
if "TrapEffectKind::reloading" not in fire or "!isDoor()" not in fire:
    problems.append("the start of a reload is not sent for traps only")
if "case 4:" not in ambience or "case 5:" not in ambience or "mReloadingUntil" not in ambience:
    problems.append("the client does not keep the reload state")
for word in ("AmbienceWhen::reloading", "AmbienceWhen::ready"):
    if word not in ambience:
        problems.append("the client does not use " + word)
if config is not None and ("When        Reloading" not in config or "When        Ready" not in config):
    problems.append("the config has no effects for reloading and ready")

door = read("source", "traps", "TrapDoor.cpp")
if "TrapEffectKind::doorWrecked" not in door or "TrapEffectKind::doorHit" not in door:
    problems.append("doors do not send hit and wrecked effects")
if "TrapEffectKind::linked" not in read("source", "traps", "TrapTrigger.cpp"):
    problems.append("the trigger trap does not send the linked effect")

if problems:
    for problem in problems:
        print("PROBLEM: " + problem)
    sys.exit(1)
print("fine")
