#!/usr/bin/env python3
"""Static check of the final spell effects: bolts and flying charges, own sounds, end of possession and defector.

    python source/tests/check_spell_final.py

No compiler is needed. Checks the network message order, that the kinds Beam and Projectile are wired
from the config to the code, that the bolt mesh, its material and texture exist with CREDITS entries, that every
spell has an own cast sound family (with .ogg and CREDITS entry) that the server uses, that the possession aura
is ended on the client, that the end of the defector spell is shown, and that heal, haste, defense and slow raise
their own events with config effects.

The bolt mesh, the spell material, textures, sounds and configs are game data of the content packages
(scripts/content_packages.py): they are read from the public tree or from the content packages, their CREDITS rows from
the CREDITS of the public tree and of the content repository. Without the content the data part is named as not
checked; the code and the sound generator are checked.
"""

import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import content_packages  # noqa: E402
import room_packages  # noqa: E402

#: The game data files the check reads; they lie in the public tree or in a content package
DATA_FILES = ("models/SpellBolt.mesh", "materials/scripts/RoomAmbienceSpells.material", "config/roomAmbienceSpellsFx.cfg",
              "config/roomAmbienceSpells.cfg", "config/roomAmbience.cfg")


def read(*parts):
    """Returns the text of a file below the repository root (game data from the public tree or a content package)."""
    with open(str(content_packages.resolve(ROOT, "/".join(parts))), encoding="utf-8", errors="replace") as handle:
        return handle.read()


def data_present():
    """True when the game data can be checked: all files are found or the content is present (then a missing one
    fails as before); else names the data part as not checked."""
    missing = [path for path in DATA_FILES if content_packages.data_file(ROOT, path) is None]
    if not missing or content_packages.has_content(ROOT):
        return True
    content_packages.unchecked("check_spell_final", missing + ["the spell textures and sounds and their CREDITS rows"])
    return False


def sound_file(family):
    """The path of the first own recording (01.ogg) of a spell family from the public tree or a content package
    (below the repository when it is not found)."""
    return str(content_packages.resolve(ROOT, "sounds/Spatial/Spells/%s/01.ogg" % family))


DATA = data_present()


problems = []

# 1. Existing network values remain before the appended infirmary notifications.
header = read("source", "network", "ServerNotification.h")
body = header[header.index("enum class ServerNotificationType"):]
body = body[:body.index("};")]
names = re.findall(r"^\s*([A-Za-z_]\w*)\s*,?\s*(?://.*)?$", body, re.M)
if names[-19:] != ["timeLimit", "campaignVictory", "merchantWindow", "merchantSettings", "labWindow", "labSettings", "tavernWindow", "tavernPayer", "infirmaryWindow", "infirmarySettings", "ghostRoomSettings", "spaPayer", "creatureJump", "workerSettings", "dungeonbookRoster", "setHandCooldown", "startGameRefused", "possessionSkillBar", "tutorialWindow"]:
    problems.append("campaignVictory must follow timeLimit without moving existing values")

# 2. Beam and projectile are wired
config_h = read("source", "render", "RoomAmbienceConfig.h")
config_cpp = read("source", "render", "RoomAmbienceConfig.cpp")
kinds = re.search(r"enum class AmbienceKind\s*\{(.*?)\};", config_h, re.S).group(1)
order = re.findall(r"^\s*(\w+),?\s*$", re.sub(r"//.*", "", kinds), re.M)
# roll and turn come from the rolling and turning objects, which were added beside the flights; creatureClip comes with the wake clips; crawl brings the animated vermin of the Lich
if order != ["particle", "motion", "clip", "model", "shake", "mark", "sound", "roll", "turn", "beam", "projectile",
             "creatureClip", "crawl"]:
    problems.append("AmbienceKind order changed: %s" % order)
for word in ("Beam", "Projectile", "Mesh", "Land", "From", "MaxFlights"):
    if '"%s"' % word not in config_cpp:
        problems.append("%s is not read from the config" % word)
ambience = read("source", "render", "RoomAmbience.cpp")
for needle in ("void RoomAmbience::startFlight", "void RoomAmbience::updateFlights", "void RoomAmbience::destroyFlight",
               "updateFlights(dt)", "getMaxFlights()", "destroyFlight(flight)", "mFlights.clear()", "mLand"):
    if needle not in ambience:
        problems.append("RoomAmbience.cpp lacks %s" % needle)
stop = ambience[ambience.index("void RoomAmbience::stopAll"):ambience.index("void RoomAmbience::update(")]
if "destroyFlight" not in stop or "mFlights.clear()" not in stop:
    problems.append("stopAll does not remove the flights")
update = ambience[ambience.index("void RoomAmbience::updateFlights"):ambience.index("void RoomAmbience::destroyFlight")]
if "triggerEvent(arrival.first" not in update:
    problems.append("a landing projectile does not raise its Land event")
if update.index("triggerEvent(arrival.first") < update.index("it = mFlights.erase(it)"):
    problems.append("Land events must be raised after the loop over the flights (the list changes)")

# 3. Bolt mesh, material, texture, credits
if DATA:
    # The CREDITS of the public tree and of the content repository
    credits = room_packages.credits_text(ROOT)
    if content_packages.data_file(ROOT, "models/SpellBolt.mesh") is None:
        problems.append("models/SpellBolt.mesh is missing")
    material = read("materials", "scripts", "RoomAmbienceSpells.material")
    if not re.search(r"^material SpellBolt\b", material, re.M) or "texture SpellBolt.png" not in material:
        problems.append("material SpellBolt is missing or has another texture")
    if content_packages.data_file(ROOT, "materials/textures/SpellBolt.png") is None:
        problems.append("SpellBolt.png is missing")
    for needle in ("models/SpellBolt.mesh", "materials/textures/SpellBolt.png", "tools/gen_spell_bolt.py",
                   "tools/blender-assets/spell_bolt.py", "tools/gen_spell_sounds_individual.py",
                   "particles/RoomAmbienceSpellsExtra.particle"):
        if needle not in credits:
            problems.append("CREDITS has no entry for %s" % needle)
    mesh = open(str(content_packages.resolve(ROOT, "models/SpellBolt.mesh")), "rb").read()
    if b"SpellBolt" not in mesh:
        problems.append("SpellBolt.mesh does not name the material SpellBolt")
    for line in credits.splitlines():
        if line.startswith("models/SpellBolt.mesh") and "AI-generated" not in line:
            problems.append("the bolt mesh must be marked AI-generated")

# 4. Own cast sounds of all spells, used by the server
spell_files = "".join(read("source", "spells", f) for f in sorted(os.listdir(os.path.join(ROOT, "source", "spells")))
                      if f.endswith(".cpp"))
server_code = spell_files + read("source", "creatureeffect", "CreatureEffectHexenHen.cpp") + \
    read("source", "creatureeffect", "CreatureEffectDefector.cpp") + \
    "".join(read("source", "creatureskill", f) for f in ("CreatureSkillHasteSelf.cpp", "CreatureSkillHealSelf.cpp",
                                                         "CreatureSkillDefenseSelf.cpp"))
casts = ("SummonWorkerCast", "CallToWarCast", "HealCast", "ExplosionCast", "HasteCast", "DefenseCast", "SlowCast",
         "StrengthCast", "WeakCast", "EyeEvilCast", "GoldCast", "LightningCast", "TremorCast", "DefectorCast",
         "HexenHenCast", "InfernoCast", "PossessCast", "ChampionCast")
if len(casts) != 18:
    problems.append("expected 18 spells with an own cast sound")
# The six spells of the spells review: Curse, Blessing and Invisibility reuse existing recordings, Plague, Break Wall
# and Reveal Enemy have their own sounds (the own missing sounds, P6): spell source, effect name, family
REVIEW_SOUNDS = (("SpellCurse.cpp", "Weak", "Curse"), ("SpellBlessing.cpp", "Strength", "Boost"),
                 ("SpellInvisibility.cpp", "", "Dark"), ("SpellPlague.cpp", "", "Plague"),
                 ("SpellBreakWall.cpp", "Tremor", "BreakWall"), ("SpellRevealEnemy.cpp", "", "RevealEnemy"))
if len(casts) + len(REVIEW_SOUNDS) != 24:
    problems.append("expected 24 spells")
for source, effect, family in REVIEW_SOUNDS:
    path = sound_file(family)
    if DATA and (not os.path.exists(path) or os.path.getsize(path) < 1000):
        problems.append("sound %s of %s is missing or too small" % (family, source))
    if DATA and ("sounds/Spatial/Spells/%s/01.ogg" % family) not in credits:
        problems.append("CREDITS has no entry for sound %s of %s" % (family, source))
    if ('fireSpellEffect(' not in read("source", "spells", source) or
            ('"%s", "%s", gameMap, player->getSeat())' % (effect, family)) not in read("source", "spells", source)):
        problems.append("%s does not play %s with the effect %s" % (source, family, effect or "(none)"))
others = ("ExplosionImpact", "LightningImpact", "TremorImpact", "InfernoImpact", "GoldImpact", "HealImpact",
          "HasteImpact", "PossessEnd", "DefectorEnd", "HexenHenEnd")
for family in casts + others:
    path = sound_file(family)
    if DATA and (not os.path.exists(path) or os.path.getsize(path) < 1000):
        problems.append("sound %s is missing or too small" % family)
    if DATA and ("sounds/Spatial/Spells/%s/01.ogg" % family) not in credits:
        problems.append("CREDITS has no entry for sound %s" % family)
for family in casts + ("DefectorEnd", "HexenHenEnd"):
    if '"%s"' % family not in server_code:
        problems.append("the server does not play the sound %s" % family)
generator = read("tools", "gen_spell_sounds_individual.py")
for family in casts + others:
    if '("%s",' % family not in generator:
        problems.append("tools/gen_spell_sounds_individual.py does not make %s" % family)
if DATA:
    fx_cfg = read("config", "roomAmbienceSpellsFx.cfg")
    for family in others:
        if family in ("DefectorEnd", "HexenHenEnd"):
            continue
        if ("Spells/%s" % family) not in fx_cfg:
            problems.append("config has no effect that plays %s" % family)

# 5. Each spell has a distinct sound (the files differ)
digests = {}
for family in casts + others:
    path = sound_file(family)
    if os.path.exists(path):
        data = open(path, "rb").read()
        if data in digests:
            problems.append("sounds %s and %s are identical" % (family, digests[data]))
        digests[data] = family

# 6. Possession aura ends with the spell
spell_possess = read("source", "spells", "SpellPossess.cpp")
if not re.search(r'addParticleEffect\(Creature::POSSESSION_AURA_SCRIPT,\s*-1\)', spell_possess):
    problems.append("the possession aura must last until the possession ends")
creature = read("source", "entities", "Creature.cpp")
end_possession = creature[creature.index("void Creature::endPossession"):creature.index("void Creature::formPossessionGroup")]
if 'endParticleEffectsByScript(POSSESSION_AURA_SCRIPT)' not in end_possession or 'POSSESSION_AURA_SCRIPT = "SpellCreaturePossess"' not in creature:
    problems.append("the server does not end the possession aura")
# The aura is permanent on the clients, a refresh never removes a missing effect and the turn deletes the ended effect
# before the refresh of the turn is built: the other keepers are told at once, while the effect is still there
if "fireCreatureRefreshIfNeeded()" not in end_possession or end_possession.index("fireCreatureRefreshIfNeeded()") < end_possession.index("endParticleEffectsByScript"):
    problems.append("endPossession must send the refresh with the ended aura at once")
if "mPacket << lost" not in end_possession or "const bool lost = !isAlive() || isKo() || !getIsOnMap()" not in end_possession:
    problems.append("the server must tell the client whether the creature fell")
client = read("source", "network", "ODClient.cpp")
end = client[client.index("case ServerNotificationType::possessionEnd:"):]
end = end[:end.index("default:")]
for needle in ('endParticleEffectsByScript(Creature::POSSESSION_AURA_SCRIPT)', "creatureLost", "POSSESSION_LOST_EVENT", "POSSESSION_END_EVENT"):
    if needle not in end:
        problems.append("possessionEnd lacks %s" % needle)
if "packetReceived >> creatureLost" not in end or "isAlive()" in end:
    problems.append("possessionEnd must take the fallen creature from the server message, not guess it")
if 'POSSESSION_END_EVENT = "SpellFxPossessEnd"' not in client or 'POSSESSION_LOST_EVENT = "SpellFxPossessLost"' not in client:
    problems.append("the possession end events do not have the names the config uses")
if end.index("POSSESSION_END_EVENT") > end.index("setPossessedCreatureName"):
    problems.append("the effect must be raised before the possessed name is cleared")
entity = read("source", "entities", "GameEntity.cpp")
part = entity[entity.index("uint32_t GameEntity::endParticleEffectsByScript"):entity.index("void GameEntity::restoreEntityState")]
if "rrEntityRemoveParticleEffect" not in part or "getIsOnServerMap()" not in part:
    problems.append("endParticleEffectsByScript must remove on the client and let the server effect run out")

# 7. Defector end
defector = read("source", "creatureeffect", "CreatureEffectDefector.cpp")
if 'fireSpellEffect(*posTile, "DefectorEnd"' not in defector or "changeSeat(originalSeat)" not in defector:
    problems.append("the end of the defector effect shows nothing")
if defector.index("changeSeat(originalSeat)") > defector.index('fireSpellEffect(*posTile, "DefectorEnd"'):
    problems.append("the defector end effect must come after the seat change")

# 8. Heal, haste, defense, slow raise own events with effects of all four moments
cfg_all = fx_cfg + read("config", "roomAmbienceSpells.cfg") if DATA else ""
for event, marker in (("Heal", "Mark"), ("Haste", "Mark"), ("Defense", "Mark"), ("Slow", "Mark")):
    if 'fireSpellEffect(' not in server_code or ('"%s", "%sCast"' % (event, event if event != "Heal" else "Heal")) not in server_code:
        problems.append("%s does not raise its own event" % event)
    block = re.compile(r"Event\s+SpellFx" + event + r"\s*\n\s*Kind\s+Particle\s*\n\s*System\s+(\S+)")
    systems = set(block.findall(cfg_all))
    if DATA and len(systems) < 3:
        problems.append("SpellFx%s has less than 3 particle effects (cast marker, area, impact)" % event)
if DATA:
    for event in ("SpellFxLightning", "SpellFxExplosion", "SpellFxInferno"):
        if not re.search(r"Event\s+%s\s*\n\s*Kind\s+(Beam|Projectile)" % event, fx_cfg):
            problems.append("%s has no beam or projectile" % event)
    if not re.search(r"Land\s+SpellFxExplosionLand", fx_cfg) or not re.search(r"Event\s+SpellFxExplosionLand", cfg_all):
        problems.append("explosion projectile has no landing event with effects")
    for event in ("SpellFxDefectorEnd", "SpellFxHenEnd", "SpellFxPossessLost"):
        if event not in fx_cfg:
            problems.append("config has no effect for %s" % event)

# 9. Settings
if DATA:
    settings = read("config", "roomAmbience.cfg")
    if not re.search(r"^\s*MaxFlights\s+\d+\s*$", settings, re.M):
        problems.append("MaxFlights is not set")
    if "roomAmbienceSpellsFx.cfg" not in settings:
        problems.append("roomAmbience.cfg does not include roomAmbienceSpellsFx.cfg")

if problems:
    for problem in problems:
        print("PROBLEM:", problem)
    sys.exit(1)
print("fine")
