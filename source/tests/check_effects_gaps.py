#!/usr/bin/env python3
"""Static check of the last room, trap, door and spell effects (no compiler needed).

    python source/tests/check_effects_gaps.py

Checks that the events HeartHit, CryptRaised, PrisonerArrived, TortureConverted and SpellFxHandCast are raised by the
client from what it already knows (no new network value), that the declarations in RoomAmbience.h match the
definitions, that every effect of config/roomAmbienceFixEffects.cfg exists with the right event, match and kind, that
its particle systems and sounds exist and have CREDITS entries, and that the watch banner fires through the server (it
calls the guards, then reloads: the flag flares, hangs and flies again).

The room ambience tables, particle scripts, the banner model and the sounds are content (content and room packages,
found through scripts/content_packages.py); the CREDITS rows of the sounds stand in the CREDITS of the content
repository. Without the content the code and the public CREDITS are checked and the effect, model, particle and sound
part with its CREDITS rows is named as not checked.
"""

import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import content_packages  # noqa: E402
import private_tools  # noqa: E402
import room_packages  # noqa: E402

problems = []
#: The content files of the effect part (core-config and core-models packages)
CONTENT_FILES = ("config/roomAmbience.cfg", "config/roomAmbienceFixEffects.cfg", "models/WarBanner.mesh",
                 "models/WarBanner.skeleton", "particles/RoomAmbienceFixEffects.particle")
missing_content = [name for name in CONTENT_FILES if content_packages.data_file(ROOT, name) is None]


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as handle:
        return handle.read()


def need(condition, text):
    if not condition:
        problems.append(text)


def effects(path):
    """Returns the [Effect] blocks of a room ambience file as a dictionary name -> {key: words}."""
    result = {}
    current = None
    for raw in content_packages.read_text(ROOT, "/".join(path)).splitlines():
        words = raw.split("#", 1)[0].split()
        if not words:
            continue
        if words[0] == "[Effect]":
            current = {}
        elif words[0] == "[/Effect]":
            result[current["Name"][0]] = current
            current = None
        elif current is not None and len(words) > 1:
            current[words[0]] = words[1:]
    return result


header = read("source", "render", "RoomAmbience.h")
source = read("source", "render", "RoomAmbience.cpp")
client = read("source", "network", "ODClient.cpp")
render_h = read("source", "render", "RenderManager.h")
render_cpp = read("source", "render", "RenderManager.cpp")
banner = read("source", "traps", "TrapWatchBanner.cpp")
banner_h = read("source", "traps", "TrapWatchBanner.h")
notification = read("source", "network", "ServerNotification.h")
# The public CREDITS plus the CREDITS of the content repository when the packages are present
credits = room_packages.credits_text(ROOT)
if not missing_content:
    main_cfg = content_packages.read_text(ROOT, "config/roomAmbience.cfg")
    fx = effects(("config", "roomAmbienceFixEffects.cfg"))
    systems = {}
    # The particle scripts of the public tree and of every content and room package
    for path in content_packages.data_glob(ROOT, "particles", "*.particle"):
        for match in re.finditer(r"particle_system\s+(\S+)", open(path, encoding="utf-8").read()):
            systems[match.group(1)] = os.path.basename(path)

    need("Include roomAmbienceFixEffects.cfg" in main_cfg, "roomAmbienceFixEffects.cfg is not included")

# --- code: declared and defined, wired into the scan
for decl in ("scanHeartHit", "noteHandCast"):
    need(re.search(r"\b%s\(" % decl, header), "%s not declared" % decl)
    need("RoomAmbience::%s(" % decl in source, "%s not defined" % decl)
need(source.index("scanHeartHit();") < source.index("scanObjects(camera, cameraPosition);"),
     "scanHeartHit must run before scanObjects (the hit pulse starts in the same scan)")

# --- heart: hit found from the badge of the local keeper, never from the network
heart = source[source.index("void RoomAmbience::scanHeartHit"):source.index("void RoomAmbience::noteHandCast")]
need("getHeartBadge().mHP" in heart and "mLastHeartHP" in heart, "the hit must come from the health of the heart badge")
need("getSeat() != localPlayer->getSeat()" in heart, "only the heart of the local keeper may be hit")
need('"HeartHit"' in heart and "mHitUntil" in heart, "HeartHit and the state for When Hit must be set together")
need("mLastHeartHP = -1.0;" in source, "mLastHeartHP must be reset by stopAll")

# --- creatures: crypt, prison, torture chamber
need('"CryptRaised"' in source and "TileVisual::cryptRoom" in source, "CryptRaised is not raised on a crypt tile")
need("arrivalTile->getSeat() == creature->getSeat()" in source, "a raised creature must belong to the crypt's keeper")
need('"PrisonerArrived"' in source and "isInContainment()" in source, "PrisonerArrived is not found from the jail state")
need('visual == "prisonRoom"' in source, "PrisonerArrived must be limited to the prison")
need('"TortureConverted"' in source and "snapshot.mSeat != creatureSeat" in source, "TortureConverted is not found from a seat change")
need('visual == "tortureRoom"' in source, "TortureConverted must be limited to the torture chamber")
need("mPrisoner" in header and "mSeat" in header, "the creature snapshot must remember the jail state and the seat")

# --- banner: it fires when it calls the guards (the server tells the clients: fired, reloading, ready), the flag flies
# (clip Loop) while it is ready and hangs (clip Droop) while it reloads; the client does not guess the call any more
need("scanBannerAlerts" not in source and "scanBannerAlerts" not in header and "mBannerAlertUntil" not in header,
     "the client must not guess the banner call, the server sends it")
need('"WarBanner"' in banner, "the watch banner must use the flag mesh")
if not missing_content:
    need(content_packages.data_file(ROOT, "models/WarBanner.mesh") is not None, "the watch banner must use the flag mesh")
need("virtual bool shoot(Tile* tile) override\n    { return false; }" in banner_h.replace("\r\n", "\n"),
     "the watch banner shoots nothing, its call is its shot")
need("fireTrapEffect(TrapEffectKind::fired, callingTile, 1.0)" in banner and "fireTrapEffect(TrapEffectKind::reloading, postTile, 1.0)" in banner
     and "fireTrapEffect(TrapEffectKind::ready, postTile, 1.0)" in banner, "the banner must tell the clients fired, reloading and ready")
need(banner.index("fireTrapEffect(TrapEffectKind::fired") > banner.index("mNextDistressTurn = turn +") and "mReloading" in banner_h,
     "the call starts the reload")
# The Droop clip is content: its row stands in the CREDITS of the content repository (the clip tool is code, covered by
# the CREDITS header); without the content the row is not checked
need(bool(missing_content) or "WarBanner.skeleton (clip Droop)" in credits, "CREDITS has no entry for the Droop clip")
# The clip tool is private (scripts/private_tools.py): checked when the private tools folder is there
need(not private_tools.missing(ROOT, "check_effects_gaps", ["tools/blender-assets/banner_droop_clip.py"]),
     "tools/blender-assets/banner_droop_clip.py is missing")
if not missing_content:
    skeleton = content_packages.resolve(ROOT, "models/WarBanner.skeleton").read_bytes()
    need(b"Loop" in skeleton, "WarBanner.skeleton has no clip Loop")
    need(b"Droop" in skeleton, "WarBanner.skeleton has no clip Droop")
    need("WatchBannerWave" in fx and fx["WatchBannerWave"]["When"] == ["Ready"], "the flag only waves while the post is ready")
    need("WatchBannerDroop" in fx and fx["WatchBannerDroop"]["When"] == ["Reloading"] and fx["WatchBannerDroop"]["Clips"] == ["Droop"],
         "the flag hangs while the post reloads")

# --- hand: sent with the local cast, no network value
server_code = read("source", "network", "ODServer.cpp")
need('HAND_CAST_EFFECT_NAME' in server_code and server_code.index("SpellManager::castSpell(gameMap") < server_code.index('HAND_CAST_EFFECT_NAME'),
     "the server must send the hand spark only after the spell was accepted")
need('family == (Spell::SPELL_EFFECT_PREFIX + Spell::HAND_CAST_EFFECT_NAME)' in client and "noteHandCast" in client, "the client does not show the hand spark on the server message")
need("ClientNotificationType::askCastSpell" not in client[client.index("void ODClient::queueClientNotification"):][:400],
     "the hand spark must not be raised by the local request any more")
need("getKeeperHandPosition" in render_h and "getKeeperHandPosition" in render_cpp, "RenderManager::getKeeperHandPosition missing")

# --- no new network value: the last value stays timeLimit
need("timeLimit" in notification, "ServerNotificationType::timeLimit missing")
need(not re.search(r"HeartHit|CryptRaised|PrisonerArrived|TortureConverted|BannerAlert|HandCast", notification),
     "a new network value was added for an effect that is found on the client")

# --- effects
EXPECTED = (
    # name, Target, Event or Object match, Kind
    ("HeartHitBurst", "Event", "HeartHit", "Particle"),
    ("HeartHitFlash", "Event", "HeartHit", "Particle"),
    ("HeartHitSound", "Event", "HeartHit", "Sound"),
    ("WaveSurgeLight", "Event", "CreatureArrived", "Particle"),
    ("WaveSurgeShockwave", "Event", "CreatureArrived", "Particle"),
    ("WaveSurgeShake", "Event", "CreatureArrived", "Shake"),
    ("WaveSurgeSound", "Event", "CreatureArrived", "Sound"),
    ("CryptRaiseEarth", "Event", "CryptRaised", "Particle"),
    ("CryptRaiseClods", "Event", "CryptRaised", "Particle"),
    ("CryptRaiseSpirit", "Event", "CryptRaised", "Particle"),
    ("CryptRaiseSound", "Event", "CryptRaised", "Sound"),
    ("PrisonerDoorDust", "Event", "PrisonerArrived", "Particle"),
    ("PrisonerDoorSparks", "Event", "PrisonerArrived", "Particle"),
    ("PrisonerDoorClang", "Event", "PrisonerArrived", "Sound"),
    ("TortureConvertFlash", "Event", "TortureConverted", "Particle"),
    ("TortureConvertShackles", "Event", "TortureConverted", "Particle"),
    ("TortureConvertSound", "Event", "TortureConverted", "Sound"),
    ("CannonMuzzleFlash", "Event", "TrapFired", "Particle"),
    ("CannonSmokeRing", "Event", "TrapFired", "Particle"),
    ("SpikeShootDust", "Event", "TrapFired", "Particle"),
    ("LightningTrapBolt", "Event", "TrapFired", "Beam"),
    ("WatchBannerFlare", "Event", "TrapFired", "Particle"),
    ("WatchBannerAlertSound", "Event", "TrapFired", "Sound"),
    ("RuneDoorCracks", "Event", "DoorHurt", "Particle"),
    ("RuneDoorFlickerRunes", "Event", "DoorHurt", "Particle"),
    ("SteelDoorHitDust", "Event", "DoorHit", "Particle"),
    ("SecretDoorOpenGlow", "Event", "DoorOpen", "Particle"),
    ("SpellHandCastSpark", "Event", "SpellFxHandCast", "Particle"),
    ("HeartHitPulse", "Object", "DungeonTempleObject", "Motion"),
    ("WaveRumbleDust", "Tile", "portalWaveRoom", "Particle"),
    ("WatchBannerWave", "Object", "trap:WatchBanner", "Clip"),
    ("RuneDoorFlicker", "Object", "trap:DoorRuned", "Motion"),
    ("SteelDoorDent", "Object", "trap:DoorSteel", "Motion"),
)
if not missing_content:
    for name, target, wanted, kind in EXPECTED:
        e = fx.get(name)
        if e is None:
            problems.append("effect %s missing" % name)
            continue
        need(e.get("Target") == [target], "%s: Target must be %s" % (name, target))
        need(e.get("Kind") == [kind], "%s: Kind must be %s" % (name, kind))
        if target == "Event":
            need(e.get("Event") == [wanted], "%s: Event must be %s" % (name, wanted))
        else:
            need(wanted in e.get("Match", []), "%s: must match %s" % (name, wanted))

    need(fx["HeartHitPulse"].get("When") == ["Hit"], "the heart pulse must run When Hit")
    need(fx["RuneDoorFlicker"].get("Motion") == ["Flicker"], "the rune door must flicker")
    need(fx["SteelDoorDent"].get("When") == ["Hit"], "the dent must run When Hit")
    need(fx["WatchBannerWave"].get("Clips") == ["Loop"], "the banner plays the clip Loop")
    need(fx["LightningTrapBolt"].get("Mesh") == ["SpellBolt"], "the lightning trap bolt uses the bolt mesh")
    need(fx["CannonMuzzleFlash"].get("Match") == ["Cannon"] and fx["CannonSmokeRing"].get("Match") == ["Cannon"],
         "the muzzle effects belong to the cannon")
    need(fx["SpikeShootDust"].get("System") == ["RoomAmbHitDust"], "the spike dust is RoomAmbHitDust")
    need(fx["RuneDoorCracks"].get("Match") == ["DoorRuned"], "the cracks belong to the rune door")
    need(fx["SecretDoorOpenGlow"].get("System") == ["RoomAmbRevealGlow"], "the secret door opens with the reveal glow")
    for name in ("WaveSurgeLight", "WaveSurgeShockwave", "WaveSurgeShake", "WaveSurgeSound"):
        need(fx[name].get("Match") == ["portalWaveRoom"], "%s must be limited to the wave portal" % name)
    need(any(e.get("Reduced") == ["yes"] for e in fx.values()), "no effect in the mode reduced")
    for e in fx.values():
        system = e.get("System", [None])[0]
        if system is not None:
            need(system in systems, "%s: unknown particle system %s" % (e["Name"][0], system))

    # --- new particle systems and sounds with CREDITS
    for system in ("RoomAmbHeartHitBurst", "RoomAmbWaveRumble", "RoomAmbWaveSurgeLight", "RoomAmbWaveShockRing",
                   "RoomAmbCryptEarth", "RoomAmbCryptClods", "RoomAmbCryptSpirit", "RoomAmbTortureFlash",
                   "RoomAmbTortureLinks", "RoomAmbCannonMuzzle", "RoomAmbCannonSmokeRing", "RoomAmbDoorRuneCracks",
                   "RoomAmbDoorRuneFlicker", "RoomAmbHandCastSpark"):
        need(systems.get(system) == "RoomAmbienceFixEffects.particle", "particle system %s missing" % system)
# Each family has two own recordings (01.ogg and 02.ogg), credited as AI-generated, all rights reserved
for family in ("Prison/Clang", "Torture/Shackles", "Crypt/Raise", "WavePortal/Surge", "Heart/Hit"):
    if missing_content:
        continue
    for name in ("01", "02"):
        sound = "sounds/Spatial/Rooms/%s/%s.ogg" % (family, name)
        rows = [line for line in credits.splitlines() if line.startswith(sound + " ")]
        need(bool(rows), "CREDITS entry for %s missing" % sound)
        need(bool(rows) and "AI-generated with ElevenLabs" in rows[0] and "All rights reserved" in rows[0],
             "the own sound %s must be marked as AI-generated, all rights reserved in CREDITS" % sound)
        # The sound of the public tree or of a content or room package
        path = content_packages.data_file(ROOT, sound)
        need(path is not None and os.path.getsize(path) > 1000, "sound %s missing" % sound)
    need(any(e.get("Family") == ["Rooms/" + family] for e in fx.values()), "no effect plays Rooms/%s" % family)
generator = read("tools", "gen_room_effect_sounds.py")
for function in ("prison_clang", "torture_shackles", "crypt_raise", "wave_portal_surge", "heart_hit"):
    need("def %s(" % function in generator, "tools/gen_room_effect_sounds.py lacks %s" % function)

content_packages.unchecked("check_effects_gaps", missing_content)
if problems:
    for problem in problems:
        print("PROBLEM:", problem)
    sys.exit(1)
print("fine")
