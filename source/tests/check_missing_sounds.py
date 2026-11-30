"""The own sound effects that were missing in the game (list part 2 of the own audio, package P6): every row plays its
own files at its event, and every file is an own sound with its CREDITS row (no compiler needed).

Fixed expected values, counted once for this branch: EXPECTED_ROWS rows with EXPECTED_FILES files (the interface
sounds click and dig marking of the list were made before and are not rows here); EXPECTED_WIRING rows per wiring
(K: an event existed, only a config entry and the file were missing; C: a new event or call site; R: an unused slot
that is wired now); EXPECTED_ROOM_ROWS rows whose families lie below Rooms/ (the sounds that rooms make, the volume
group "room sounds" of the settings, see sound/SoundVolumes.h getSpatialGroup, which sound/SoundEvents.h
groupOfFamily follows; every other row is an effect).

Per row the table names the family, its number of files, the wiring, the volume group and one place that plays the
family: a file of this repository ("code") or a configuration file of the content package core-config ("content")
and the text that must stand there. The content (the files, CREDITS and the configuration) is read from the content
folder (MOREYA_CONTENT_DIR, see scripts/campaign_packages.py); without it only the code part is checked and the check
says so.

Calls (from the repository root):
  python source/tests/check_missing_sounds.py
  python source/tests/check_missing_sounds.py --self-test
"""
import argparse
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / 'scripts'))
import campaign_packages  # noqa: E402

EXPECTED_ROWS = 218
EXPECTED_FILES = 365
EXPECTED_WIRING = {'K': 36, 'C': 174, 'R': 8}
EXPECTED_ROOM_ROWS = 38
#: The package that holds the files
PACKAGE = 'core-sounds'
#: The marks of an own sound in CREDITS
AI_MARK = 'AI-generated with ElevenLabs'
RIGHTS_MARK = 'All rights reserved'

# (row, family, files, wiring, group, repository, file, text that plays the family)
ROWS = [
    (1, 'Spatial/Combat/HitFleshLight', 4, 'C', 'effect', 'code', 'source/render/CreatureWeaponVisuals.cpp', '"Combat/HitFleshLight"'),
    (2, 'Spatial/Combat/HitFleshHeavy', 4, 'C', 'effect', 'code', 'source/render/CreatureWeaponVisuals.cpp', '"Combat/HitFleshHeavy"'),
    (3, 'Spatial/Combat/WeaponClash', 4, 'C', 'effect', 'code', 'source/network/ODClient.cpp', '"Combat/WeaponClash"'),
    (4, 'Spatial/Combat/ShieldBlock', 3, 'C', 'effect', 'code', 'source/render/CreatureWeaponVisuals.cpp', '"Combat/ShieldBlock"'),
    (5, 'Spatial/Combat/Parry', 3, 'C', 'effect', 'code', 'source/render/CreatureWeaponVisuals.cpp', '"Combat/Parry"'),
    (6, 'Spatial/Combat/Dodge', 2, 'C', 'effect', 'code', 'source/render/CreatureWeaponVisuals.cpp', '"Combat/Dodge"'),
    (7, 'Spatial/Combat/Miss', 3, 'C', 'effect', 'code', 'source/render/CreatureWeaponVisuals.cpp', '"Combat/Miss"'),
    (8, 'Spatial/Combat/ClawBite', 3, 'C', 'effect', 'code', 'source/render/CreatureWeaponVisuals.cpp', '"Combat/ClawBite"'),
    (9, 'Spatial/Combat/BowShot', 3, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillMissileLaunch.cpp', '"Combat/BowShot"'),
    (10, 'Spatial/Combat/ArrowImpact', 3, 'C', 'effect', 'code', 'source/render/CreatureWeaponVisuals.cpp', '"Combat/ArrowImpact"'),
    (11, 'Spatial/Combat/MagicBoltLaunch', 2, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillMissileLaunch.cpp', '"Combat/MagicBoltLaunch"'),
    (12, 'Spatial/Combat/MagicBoltImpact', 2, 'C', 'effect', 'code', 'source/render/CreatureWeaponVisuals.cpp', '"Combat/MagicBoltImpact"'),
    (13, 'Spatial/Combat/GrenadeBlast', 2, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillMissileLaunch.cpp', '"Combat/GrenadeBlast"'),
    (14, 'Spatial/Combat/ChainLightning', 2, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillMissileLaunch.cpp', '"Combat/ChainLightning"'),
    (15, 'Spatial/Combat/FreezeHit', 2, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillFreeze.cpp', '"Combat/FreezeHit"'),
    (16, 'Spatial/Combat/SlowHit', 1, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillSlow.cpp', '"Combat/SlowHit"'),
    (17, 'Spatial/Combat/WeakHit', 1, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillWeak.cpp', '"Combat/WeakHit"'),
    (18, 'Spatial/Combat/BleedTick', 2, 'C', 'effect', 'code', 'source/creatureeffect/CreatureEffectDamageOverTime.cpp', '"Combat/BleedTick"'),
    (19, 'Spatial/Combat/PoisonTick', 2, 'C', 'effect', 'code', 'source/creatureeffect/CreatureEffectDamageOverTime.cpp', '"Combat/PoisonTick"'),
    (20, 'Spatial/Combat/BurnTick', 2, 'C', 'effect', 'code', 'source/creatureeffect/CreatureEffectDamageOverTime.cpp', '"Combat/BurnTick"'),
    (21, 'Spatial/Combat/CurseTick', 1, 'C', 'effect', 'code', 'source/creatureeffect/CreatureEffectDamageOverTime.cpp', '"Combat/CurseTick"'),
    (22, 'Spatial/Combat/DrainLife', 2, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillDrain.cpp', '"Combat/DrainLife"'),
    (23, 'Spatial/Combat/Flurry', 2, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillFlurry.cpp', '"Combat/Flurry"'),
    (24, 'Spatial/Combat/Whirlwind', 2, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillWhirlwind.cpp', '"Combat/Whirlwind"'),
    (25, 'Spatial/Combat/Mark', 1, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillMark.cpp', '"Combat/Mark"'),
    (26, 'Spatial/Combat/Hold', 1, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillHold.cpp', '"Combat/Hold"'),
    (27, 'Spatial/Combat/AreaSlam', 2, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillAreaDamage.cpp', '"Combat/AreaSlam"'),
    (28, 'Spatial/Combat/Explosion', 2, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillExplosion.cpp', '"Combat/Explosion"'),
    (29, 'Spatial/Combat/HealOverTime', 2, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillHotArea.cpp', '"Combat/HealOverTime"'),
    (30, 'Spatial/Combat/ShieldAlly', 2, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillShieldAlly.cpp', '"Combat/ShieldAlly"'),
    (31, 'Spatial/Combat/Invisible', 1, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillInvisible.cpp', '"Combat/Invisible"'),
    (32, 'Spatial/Combat/RaiseDead', 2, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillRaiseDead.cpp', '"Combat/RaiseDead"'),
    (33, 'Spatial/Combat/SkeletonArmy', 1, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillSkeletonArmy.cpp', '"Combat/SkeletonArmy"'),
    (34, 'Spatial/Combat/Summon', 1, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillSummon.cpp', '"Combat/Summon"'),
    (35, 'Spatial/Combat/Teleport', 2, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillTeleport.cpp', '"Combat/Teleport"'),
    (36, 'Spatial/Combat/ParryCounter', 2, 'C', 'effect', 'code', 'source/entities/Creature.cpp', '"Combat/ParryCounter"'),
    (37, 'Spatial/Combat/StrikeSkill', 2, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillStrike.cpp', '"Combat/StrikeSkill"'),
    (38, 'Spatial/Combat/Taunt', 2, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillTaunt.cpp', '"Combat/Taunt"'),
    (39, 'Spatial/Combat/StrengthSelf', 1, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillStrengthSelf.cpp', '"Combat/StrengthSelf"'),
    (40, 'Spatial/Combat/AuraAlly', 2, 'C', 'effect', 'code', 'source/creatureskill/CreatureSkillAuraAlly.cpp', '"Combat/AuraAlly"'),
    (41, 'Spatial/Combat/WeaponDraw', 2, 'C', 'effect', 'content', 'packages/core-config/config/creatureReactions.cfg', 'Sound       Combat/WeaponDraw'),
    (42, 'Spatial/Combat/Stunned', 2, 'C', 'effect', 'code', 'source/entities/Creature.cpp', '"Combat/Stunned"'),
    (43, 'Spatial/Combat/DeathVanish', 2, 'C', 'effect', 'code', 'source/entities/Creature.cpp', '"Combat/DeathVanish"'),
    (44, 'Spatial/Footsteps/SmallStone', 4, 'C', 'effect', 'code', 'source/sound/CreatureSteps.cpp', '"Footsteps/SmallStone"'),
    (45, 'Spatial/Footsteps/MediumStone', 4, 'C', 'effect', 'code', 'source/sound/CreatureSteps.cpp', '"Footsteps/MediumStone"'),
    (46, 'Spatial/Footsteps/HeavyStone', 4, 'C', 'effect', 'code', 'source/sound/CreatureSteps.cpp', '"Footsteps/HeavyStone"'),
    (47, 'Spatial/Footsteps/Armoured', 4, 'C', 'effect', 'code', 'source/sound/CreatureSteps.cpp', '"Footsteps/Armoured"'),
    (48, 'Spatial/Footsteps/Tiled', 4, 'C', 'effect', 'code', 'source/sound/CreatureSteps.cpp', '"Footsteps/Tiled"'),
    (49, 'Spatial/Footsteps/Water', 3, 'C', 'effect', 'code', 'source/sound/CreatureSteps.cpp', '"Footsteps/Water"'),
    (50, 'Spatial/Footsteps/WoodenBridge', 3, 'C', 'effect', 'code', 'source/sound/CreatureSteps.cpp', '"Footsteps/WoodenBridge"'),
    (51, 'Spatial/Footsteps/Wings', 2, 'C', 'effect', 'code', 'source/sound/CreatureSteps.cpp', '"Footsteps/Wings"'),
    (52, 'Spatial/Footsteps/InsectBuzz', 1, 'C', 'effect', 'code', 'source/sound/CreatureSteps.cpp', '"Footsteps/InsectBuzz"'),
    (53, 'Spatial/Footsteps/BoneClatter', 3, 'C', 'effect', 'code', 'source/sound/CreatureSteps.cpp', '"Footsteps/BoneClatter"'),
    (54, 'Spatial/Footsteps/CrystalGrind', 3, 'C', 'effect', 'code', 'source/sound/CreatureSteps.cpp', '"Footsteps/CrystalGrind"'),
    (55, 'Spatial/Footsteps/HugeStomp', 3, 'C', 'effect', 'code', 'source/sound/CreatureSteps.cpp', '"Footsteps/HugeStomp"'),
    (56, 'Spatial/Footsteps/Hover', 1, 'C', 'effect', 'code', 'source/sound/CreatureSteps.cpp', '"Footsteps/Hover"'),
    (57, 'Spatial/Game/WallReinforced', 2, 'C', 'effect', 'code', 'source/entities/Tile.cpp', '"WallReinforced"'),
    (58, 'Spatial/Game/ClaimWall', 3, 'K', 'effect', 'code', 'source/entities/Tile.cpp', '"ClaimWall"'),
    (59, 'Spatial/Game/RoomSold', 2, 'K', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Game/RoomSold'),
    (60, 'Spatial/Game/GoldPickup', 2, 'C', 'effect', 'code', 'source/game/Player.cpp', '"Game/GoldPickup"'),
    (61, 'Spatial/Game/GoldDrop', 2, 'C', 'effect', 'code', 'source/game/Player.cpp', '"Game/GoldDrop"'),
    (62, 'Spatial/Game/ItemBag', 2, 'C', 'effect', 'code', 'source/game/Player.cpp', '"Game/ItemBag"'),
    (63, 'Spatial/Game/GiftBoxOpen', 2, 'C', 'effect', 'code', 'source/rooms/RoomDungeonTemple.cpp', '"Game/GiftBoxOpen"'),
    (64, 'Spatial/Game/PaydayCoins', 2, 'C', 'effect', 'content', 'packages/core-config/config/creatureReactions.cfg', 'Sound       Game/PaydayCoins'),
    (65, 'Spatial/Game/LevelUp', 2, 'C', 'effect', 'content', 'packages/core-config/config/creatureReactions.cfg', 'Sound       Game/LevelUp'),
    (66, 'Spatial/Rooms/Portal/Arrival', 2, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/Portal/Arrival'),
    (67, 'Relative/Game/WaveWarningHorn', 2, 'C', 'effect', 'code', 'source/modes/GameMode.cpp', 'SoundInterface::WaveWarningHorn'),
    (68, 'Relative/Game/UnderAttack', 2, 'C', 'effect', 'code', 'source/game/Player.cpp', 'SoundInterface::UnderAttack'),
    (69, 'Spatial/Rooms/Heart/Destroyed', 2, 'C', 'room', 'code', 'source/modes/GameMode.cpp', '"Rooms/Heart/Destroyed"'),
    (70, 'Spatial/Rooms/Heart/Hurt', 2, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/Heart/Hurt'),
    (71, 'Spatial/Rooms/Heart/Idle', 1, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/Heart/Idle'),
    (72, 'Relative/Game/LevelStart', 1, 'C', 'effect', 'code', 'source/modes/GameMode.cpp', 'SoundInterface::LevelStart'),
    (73, 'Relative/Game/TimeTick', 2, 'C', 'effect', 'code', 'source/modes/GameMode.cpp', 'SoundInterface::TimeTick'),
    (74, 'Spatial/Game/PrisonerFreed', 2, 'C', 'effect', 'content', 'packages/core-config/config/creatureReactions.cfg', 'Sound       Game/PrisonerFreed'),
    (75, 'Spatial/Game/GhostRevived', 2, 'C', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Game/GhostRevived'),
    (76, 'Spatial/Game/EatChicken', 3, 'C', 'effect', 'code', 'source/network/ODClient.cpp', '"Game/EatChicken"'),
    (77, 'Spatial/Game/ResearchDone', 2, 'K', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Game/ResearchDone'),
    (78, 'Spatial/Game/ItemCrafted', 2, 'K', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Game/ItemCrafted'),
    (79, 'Spatial/Game/WaterSplash', 3, 'C', 'effect', 'code', 'source/sound/CreatureSteps.cpp', '"Game/WaterSplash"'),
    (80, 'Spatial/Game/LavaSizzle', 2, 'C', 'effect', 'code', 'source/sound/CreatureSteps.cpp', '"Game/LavaSizzle"'),
    (81, 'Spatial/Game/ManaWellHum', 1, 'C', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Game/ManaWellHum'),
    (82, 'Spatial/Game/RaidGateOpen', 2, 'C', 'effect', 'code', 'source/game/RaidManager.cpp', '"Game/RaidGateOpen"'),
    (83, 'Spatial/Game/RaidGateClose', 1, 'C', 'effect', 'code', 'source/game/RaidManager.cpp', '"Game/RaidGateClose"'),
    (84, 'Spatial/Game/RaidPlunder', 2, 'C', 'effect', 'code', 'source/game/RaidManager.cpp', '"Game/RaidPlunder"'),
    (85, 'Relative/Game/HiddenStoneOpens', 1, 'C', 'effect', 'code', 'source/network/ODClient.cpp', 'SoundInterface::HiddenStoneOpens'),
    (86, 'Relative/Game/HeartstoneShard', 1, 'C', 'effect', 'code', 'source/network/ODClient.cpp', 'SoundInterface::HeartstoneShard'),
    (87, 'Spatial/Game/HandCast', 2, 'K', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Game/HandCast'),
    (88, 'Spatial/Game/CaveAmbience', 2, 'C', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Game/CaveAmbience'),
    (89, 'Spatial/Game/DripRumble', 4, 'C', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Game/DripRumble'),
    (90, 'Spatial/Game/LavaAmbience', 1, 'C', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Game/LavaAmbience'),
    (91, 'Spatial/Game/WaterAmbience', 1, 'C', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Game/WaterAmbience'),
    (92, 'Spatial/Rooms/Dormitory/BedCreak', 2, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/Dormitory/BedCreak'),
    (93, 'Spatial/Rooms/Treasury/Full', 1, 'C', 'room', 'content', 'packages/core-config/config/creatureReactions.cfg', 'Sound       Rooms/Treasury/Full'),
    (94, 'Spatial/Rooms/Treasury/PayOut', 2, 'C', 'room', 'code', 'source/creatureaction/CreatureActionGetFee.cpp', '"Rooms/Treasury/PayOut"'),
    (95, 'Spatial/Rooms/Portal/Hum', 1, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/Portal/Hum'),
    (96, 'Spatial/Rooms/Workshop/WorkLoop', 1, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/Workshop/WorkLoop'),
    (97, 'Spatial/Rooms/Workshop/Hammer', 3, 'K', 'room', 'content', 'packages/core-config/config/creatureReactions.cfg', 'Sound       Rooms/Workshop/Hammer'),
    (98, 'Spatial/Rooms/TrainingHall/DummyHit', 4, 'K', 'room', 'content', 'packages/core-config/config/creatureReactions.cfg', 'Sound       Rooms/TrainingHall/DummyHit'),
    (99, 'Spatial/Rooms/TrainingHall/Done', 1, 'C', 'room', 'content', 'packages/core-config/config/creatureReactions.cfg', 'Sound       Rooms/TrainingHall/Done'),
    (100, 'Spatial/Rooms/Library/WorkLoop', 1, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/Library/WorkLoop'),
    (101, 'Spatial/Rooms/Library/PageTurn', 3, 'K', 'room', 'content', 'packages/core-config/config/creatureReactions.cfg', 'Sound       Rooms/Library/PageTurn'),
    (102, 'Spatial/Rooms/Hatchery/HenGrab', 2, 'C', 'room', 'code', 'source/game/Player.cpp', '"Rooms/Hatchery/HenGrab"'),
    (103, 'Spatial/Rooms/Hatchery/ChickenArrived', 1, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/Hatchery/ChickenArrived'),
    (104, 'Spatial/Rooms/Hatchery/GrainPecked', 3, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/Hatchery/GrainPecked'),
    (105, 'Spatial/Rooms/Crypt/Loop', 1, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/Crypt/Loop'),
    (106, 'Spatial/Rooms/Crypt/BodyLaid', 1, 'C', 'room', 'code', 'source/rooms/RoomCrypt.cpp', '"Rooms/Crypt/BodyLaid"'),
    (107, 'Spatial/Rooms/WavePortal/Idle', 1, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/WavePortal/Idle'),
    (108, 'Spatial/Rooms/Prison/Moan', 1, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/Prison/Moan'),
    (109, 'Spatial/Rooms/Prison/CellRattle', 2, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/Prison/CellRattle'),
    (110, 'Spatial/Rooms/WoodenBridge/Creak', 3, 'C', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/WoodenBridge/Creak'),
    (111, 'Spatial/Rooms/WoodenBridge/Break', 1, 'C', 'room', 'code', 'source/rooms/RoomBridge.cpp', '"Rooms/WoodenBridge/Break"'),
    (112, 'Spatial/Rooms/StoneBridge/Build', 1, 'C', 'room', 'code', 'source/rooms/RoomBridgeStone.cpp', '"Rooms/StoneBridge/Build"'),
    (113, 'Spatial/Rooms/Arena/Gong', 1, 'K', 'room', 'content', 'packages/core-config/config/creatureReactions.cfg', 'Sound       Rooms/Arena/Gong'),
    (114, 'Spatial/Rooms/Arena/BoutOver', 1, 'K', 'room', 'content', 'packages/core-config/config/creatureReactions.cfg', 'Sound       Rooms/Arena/BoutOver'),
    (115, 'Spatial/Rooms/Casino/Loop', 1, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/Casino/Loop'),
    (116, 'Spatial/Rooms/Torture/RackLoop', 1, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/Torture/RackLoop'),
    (117, 'Spatial/Rooms/Torture/Broken', 1, 'K', 'room', 'content', 'packages/core-config/config/creatureReactions.cfg', 'Sound       Rooms/Torture/Broken'),
    (118, 'Spatial/Rooms/GuardRoom/Loop', 1, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/GuardRoom/Loop'),
    (119, 'Spatial/Rooms/Temple/Loop', 1, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/Temple/Loop'),
    (120, 'Spatial/Rooms/Merchant/Haggle', 2, 'R', 'room', 'content', 'packages/core-config/config/creatureReactions.cfg', 'Sound Rooms/Merchant/Haggle'),
    (121, 'Spatial/Rooms/Merchant/Giggle', 2, 'R', 'room', 'content', 'packages/core-config/config/creatureReactions.cfg', 'Sound Rooms/Merchant/Giggle'),
    (122, 'Spatial/Rooms/Tavern/DuelLoss', 2, 'K', 'room', 'content', 'packages/core-config/config/creatureReactions.cfg', 'Sound       Rooms/Tavern/DuelLoss'),
    (123, 'Spatial/Rooms/Tavern/Hiccup', 3, 'K', 'room', 'content', 'packages/core-config/config/creatureReactions.cfg', 'Sound       Rooms/Tavern/Hiccup'),
    (124, 'Spatial/Rooms/Tavern/Vomit', 2, 'K', 'room', 'content', 'packages/core-config/config/creatureReactions.cfg', 'Sound       Rooms/Tavern/Vomit'),
    (125, 'Spatial/Rooms/GhostRoom/Ectoplasm', 1, 'K', 'room', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Rooms/GhostRoom/Ectoplasm'),
    (126, 'Spatial/Traps/Cannon/Impact', 2, 'C', 'effect', 'code', 'source/entities/MissileOneHit.cpp', '"Traps/Cannon/Impact"'),
    (127, 'Spatial/Traps/Spike/FleshHit', 2, 'C', 'effect', 'code', 'source/traps/TrapSpike.cpp', '"Spike/FleshHit"'),
    (128, 'Spatial/Traps/Boulder/Roll', 1, 'C', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Traps/Boulder/Roll'),
    (129, 'Spatial/Traps/Boulder/Smash', 1, 'C', 'effect', 'code', 'source/entities/MissileBoulder.cpp', '"Traps/Boulder/Smash"'),
    (130, 'Spatial/Traps/Gas/Hiss', 1, 'C', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Traps/Gas/Hiss'),
    (131, 'Spatial/Traps/Gas/Cough', 2, 'C', 'effect', 'code', 'source/traps/TrapGas.cpp', '"Gas/Cough"'),
    (132, 'Spatial/Traps/Freeze/Frozen', 1, 'C', 'effect', 'code', 'source/traps/TrapFreeze.cpp', '"Traps/Freeze/Frozen"'),
    (133, 'Spatial/Traps/Freeze/Thaw', 1, 'C', 'effect', 'code', 'source/creatureeffect/CreatureEffectFrozen.cpp', '"Traps/Freeze/Thaw"'),
    (134, 'Spatial/Traps/Trigger/Linked', 1, 'K', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Traps/Trigger/Linked'),
    (135, 'Spatial/Traps/WatchBanner/Reload', 1, 'K', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Traps/WatchBanner/Reload'),
    (136, 'Spatial/Traps/Trap/Exhausted', 1, 'C', 'effect', 'code', 'source/traps/Trap.cpp', '"Trap/Exhausted"'),
    (137, 'Spatial/Traps/Trap/Destroyed', 2, 'C', 'effect', 'code', 'source/traps/Trap.cpp', '"Trap/Destroyed"'),
    (138, 'Spatial/Doors/Door/Lock', 2, 'C', 'effect', 'code', 'source/traps/TrapDoor.cpp', '"Doors/Door/Lock"'),
    (139, 'Spatial/Doors/Door/Unlock', 2, 'C', 'effect', 'code', 'source/traps/TrapDoor.cpp', '"Doors/Door/Unlock"'),
    (140, 'Spatial/Doors/Door/KeyUnlock', 1, 'C', 'effect', 'code', 'source/traps/TrapDoor.cpp', '"Doors/Door/KeyUnlock"'),
    (141, 'Spatial/Doors/Door/Hurt', 2, 'K', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Doors/Door/Hurt'),
    (142, 'Spatial/Doors/Secret/Reveal', 1, 'C', 'effect', 'code', 'source/traps/Trap.cpp', '"Doors/Secret/Reveal"'),
    (143, 'Spatial/Doors/Runed/Burn', 1, 'C', 'effect', 'code', 'source/traps/TrapDoor.cpp', '"Doors/Runed/Burn"'),
    (144, 'Spatial/Doors/Runed/Repair', 1, 'C', 'effect', 'code', 'source/traps/TrapDoor.cpp', '"Doors/Runed/Repair"'),
    (145, 'Spatial/Spells/Summon', 2, 'R', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Spells/Summon'),
    (146, 'Spatial/Spells/Rally', 1, 'R', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Spells/Rally'),
    (147, 'Spatial/Spells/RallyEnd', 1, 'C', 'effect', 'code', 'source/spells/Spell.cpp', '"RallyEnd"'),
    (148, 'Spatial/Spells/HasteEnd', 1, 'C', 'effect', 'code', 'source/sound/SoundEvents.cpp', '"Spells/HasteEnd"'),
    (149, 'Spatial/Spells/Defense', 1, 'R', 'effect', 'code', 'source/spells/SpellCreatureDefense.cpp', 'fireSpellSound(*pos, "Defense")'),
    (150, 'Spatial/Spells/DefenseEnd', 1, 'C', 'effect', 'code', 'source/sound/SoundEvents.cpp', '"Spells/DefenseEnd"'),
    (151, 'Spatial/Spells/Slow', 1, 'R', 'effect', 'code', 'source/spells/SpellCreatureSlow.cpp', 'fireSpellSound(*pos, "Slow")'),
    (152, 'Spatial/Spells/SlowEnd', 1, 'C', 'effect', 'code', 'source/sound/SoundEvents.cpp', '"Spells/SlowEnd"'),
    (153, 'Spatial/Spells/StrengthImpact', 1, 'C', 'effect', 'code', 'source/spells/SpellCreatureStrength.cpp', '"StrengthImpact"'),
    (154, 'Spatial/Spells/StrengthEnd', 1, 'C', 'effect', 'code', 'source/sound/SoundEvents.cpp', '"Spells/StrengthEnd"'),
    (155, 'Spatial/Spells/WeakImpact', 1, 'C', 'effect', 'code', 'source/spells/SpellCreatureWeak.cpp', '"WeakImpact"'),
    (156, 'Spatial/Spells/WeakEnd', 1, 'C', 'effect', 'code', 'source/sound/SoundEvents.cpp', '"Spells/WeakEnd"'),
    (157, 'Spatial/Spells/EyeEvilLoop', 1, 'C', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Spells/EyeEvilLoop'),
    (158, 'Spatial/Spells/EyeEvilClose', 1, 'C', 'effect', 'code', 'source/spells/Spell.cpp', '"EyeEvilClose"'),
    (159, 'Spatial/Spells/TremorLoop', 1, 'C', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Spells/TremorLoop'),
    (160, 'Spatial/Spells/TremorDebris', 2, 'C', 'effect', 'code', 'source/spells/SpellTremor.cpp', '"TremorDebris"'),
    (161, 'Spatial/Spells/Hen', 2, 'R', 'effect', 'code', 'source/creatureeffect/CreatureEffectHexenHen.cpp', 'Spell::fireSpellSound(*henTile, "Hen")'),
    (162, 'Spatial/Spells/InfernoHit', 2, 'C', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Spells/InfernoHit'),
    (163, 'Spatial/Spells/Fire', 1, 'R', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Spells/Fire'),
    (164, 'Spatial/Spells/PossessLoop', 1, 'C', 'effect', 'code', 'source/modes/GameMode.cpp', '"Spells/PossessLoop"'),
    (165, 'Relative/Spells/PossessManaWarning', 1, 'C', 'effect', 'code', 'source/creatureaction/CreatureActionPossessed.cpp', 'SoundInterface::PossessManaWarning'),
    (166, 'Spatial/Spells/ChampionArrive', 1, 'C', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Spells/ChampionArrive'),
    (167, 'Spatial/Spells/ChampionLeave', 1, 'C', 'effect', 'code', 'source/entities/Creature.cpp', '"Spells/ChampionLeave"'),
    (168, 'Spatial/Spells/CurseEnd', 1, 'C', 'effect', 'code', 'source/entities/Creature.cpp', '"Spells/CurseEnd"'),
    (169, 'Spatial/Spells/BlessingEnd', 1, 'C', 'effect', 'code', 'source/entities/Creature.cpp', '"Spells/BlessingEnd"'),
    (170, 'Spatial/Spells/InvisibilityEnd', 1, 'C', 'effect', 'code', 'source/creatureeffect/CreatureEffectSpellInvisible.cpp', '"Spells/InvisibilityEnd"'),
    (171, 'Spatial/Spells/Plague', 2, 'C', 'effect', 'code', 'source/spells/SpellPlague.cpp', '"", "Plague", gameMap'),
    (172, 'Spatial/Spells/PlagueCough', 1, 'C', 'effect', 'code', 'source/entities/Creature.cpp', '"PlagueCough"'),
    (173, 'Spatial/Spells/BreakWall', 2, 'C', 'effect', 'code', 'source/spells/SpellBreakWall.cpp', '"Tremor", "BreakWall"'),
    (174, 'Spatial/Spells/RevealEnemy', 1, 'C', 'effect', 'code', 'source/spells/SpellRevealEnemy.cpp', '"", "RevealEnemy", gameMap'),
    (175, 'Spatial/Spells/LichBeetles', 1, 'C', 'effect', 'content', 'packages/core-config/config/roomAmbienceSounds.cfg', 'Family      Spells/LichBeetles'),
    (176, 'Relative/Spells/NoMana', 2, 'C', 'effect', 'code', 'source/spells/Spell.cpp', 'SoundInterface::NoMana'),
    (177, 'Relative/Spells/Cooldown', 1, 'C', 'effect', 'code', 'source/spells/SpellManager.cpp', 'SoundInterface::Cooldown'),
    (179, 'Relative/Interface/Hover', 2, 'C', 'effect', 'code', 'source/render/GuiSounds.cpp', 'SoundInterface::Hover'),
    (180, 'Relative/Interface/TabSwitch', 2, 'C', 'effect', 'code', 'source/render/GuiSounds.cpp', 'SoundInterface::TabSwitch'),
    (181, 'Relative/Interface/Checkbox', 1, 'C', 'effect', 'code', 'source/render/GuiSounds.cpp', 'SoundInterface::Checkbox'),
    (182, 'Relative/Interface/SliderNotch', 1, 'C', 'effect', 'code', 'source/render/GuiSounds.cpp', 'SoundInterface::SliderNotch'),
    (183, 'Relative/Interface/ListSelect', 1, 'C', 'effect', 'code', 'source/render/GuiSounds.cpp', 'SoundInterface::ListSelect'),
    (184, 'Relative/Interface/WindowOpen', 2, 'C', 'effect', 'code', 'source/render/GuiSounds.cpp', 'SoundInterface::WindowOpen'),
    (185, 'Relative/Interface/WindowClose', 2, 'C', 'effect', 'code', 'source/render/GuiSounds.cpp', 'SoundInterface::WindowClose'),
    (186, 'Relative/Interface/SelectRoom', 1, 'C', 'effect', 'code', 'source/render/GuiSounds.cpp', 'SoundInterface::SelectRoom'),
    (187, 'Relative/Interface/SelectTrap', 1, 'C', 'effect', 'code', 'source/render/GuiSounds.cpp', 'SoundInterface::SelectTrap'),
    (188, 'Relative/Interface/SelectSpell', 1, 'C', 'effect', 'code', 'source/render/GuiSounds.cpp', 'SoundInterface::SelectSpell'),
    (189, 'Relative/Interface/PlacementInvalid', 2, 'C', 'effect', 'code', 'source/rooms/RoomManager.cpp', 'SoundInterface::PlacementInvalid'),
    (190, 'Relative/Interface/NoGold', 1, 'C', 'effect', 'code', 'source/game/Player.cpp', 'SoundInterface::NoGold'),
    (191, 'Relative/Interface/HandCooldown', 1, 'C', 'effect', 'code', 'source/game/Player.cpp', 'SoundInterface::HandCooldown'),
    (192, 'Relative/Interface/SellMode', 1, 'C', 'effect', 'code', 'source/modes/GameMode.cpp', 'SoundInterface::SellMode'),
    (193, 'Relative/Interface/SellConfirm', 2, 'C', 'effect', 'code', 'source/rooms/RoomManager.cpp', 'SoundInterface::SellConfirm'),
    (195, 'Relative/Interface/DigUnmark', 1, 'K', 'effect', 'code', 'source/network/ODClient.cpp', 'SoundInterface::DigUnmark'),
    (196, 'Relative/Interface/ResearchQueued', 1, 'C', 'effect', 'code', 'source/modes/GameMode.cpp', 'SoundInterface::ResearchQueued'),
    (197, 'Relative/Interface/ResearchFinished', 1, 'C', 'effect', 'code', 'source/network/ODClient.cpp', 'SoundInterface::ResearchFinished'),
    (198, 'Relative/Interface/EventPopup', 2, 'C', 'effect', 'code', 'source/network/ODClient.cpp', 'SoundInterface::EventPopup'),
    (199, 'Relative/Interface/CriticalPopup', 1, 'C', 'effect', 'code', 'source/network/ODClient.cpp', 'SoundInterface::CriticalPopup'),
    (200, 'Relative/Interface/ChatReceived', 1, 'C', 'effect', 'code', 'source/network/ODClient.cpp', 'SoundInterface::ChatReceived'),
    (201, 'Relative/Interface/ChatSent', 1, 'C', 'effect', 'code', 'source/modes/GameMode.cpp', 'SoundInterface::ChatSent'),
    (202, 'Relative/Interface/MinimapJump', 1, 'C', 'effect', 'code', 'source/modes/GameEditorModeBase.cpp', 'SoundInterface::MinimapJump'),
    (203, 'Relative/Interface/BookmarkSet', 1, 'C', 'effect', 'code', 'source/modes/GameMode.cpp', 'SoundInterface::BookmarkSet'),
    (204, 'Relative/Interface/BookmarkRecall', 1, 'C', 'effect', 'code', 'source/modes/GameMode.cpp', 'SoundInterface::BookmarkRecall'),
    (205, 'Relative/Interface/ObjectiveUpdated', 1, 'C', 'effect', 'code', 'source/modes/GameMode.cpp', 'SoundInterface::ObjectiveUpdated'),
    (206, 'Relative/Interface/MapNodeSelect', 1, 'C', 'effect', 'code', 'source/modes/MenuModeCampaign.cpp', 'SoundInterface::MapNodeSelect'),
    (207, 'Relative/Interface/LevelUnlocked', 1, 'C', 'effect', 'code', 'source/modes/MenuModeCampaign.cpp', 'SoundInterface::LevelUnlocked'),
    (208, 'Relative/Interface/BriefingOpen', 1, 'C', 'effect', 'code', 'source/modes/MenuModeCampaign.cpp', 'SoundInterface::BriefingOpen'),
    (209, 'Relative/Interface/DefeatWindow', 1, 'C', 'effect', 'code', 'source/modes/GameMode.cpp', 'SoundInterface::DefeatWindow'),
    (210, 'Relative/Interface/VictoryWindow', 1, 'C', 'effect', 'code', 'source/modes/GameMode.cpp', 'SoundInterface::VictoryWindow'),
    (211, 'Relative/Interface/SaveDone', 1, 'C', 'effect', 'code', 'source/network/ODClient.cpp', 'SoundInterface::SaveDone'),
    (212, 'Relative/Interface/LoadDone', 1, 'C', 'effect', 'code', 'source/modes/GameMode.cpp', 'SoundInterface::LoadDone'),
    (213, 'Relative/Interface/Pause', 1, 'C', 'effect', 'code', 'source/modes/GameMode.cpp', 'SoundInterface::Pause'),
    (214, 'Relative/Interface/Resume', 1, 'C', 'effect', 'code', 'source/modes/GameMode.cpp', 'SoundInterface::Resume'),
    (215, 'Relative/Interface/Screenshot', 1, 'C', 'effect', 'code', 'source/modes/AbstractApplicationMode.cpp', 'SoundInterface::Screenshot'),
    (216, 'Relative/Interface/EditorPaint', 2, 'C', 'effect', 'code', 'source/modes/EditorMode.cpp', 'SoundInterface::EditorPaint'),
    (217, 'Relative/Interface/EditorPlace', 1, 'C', 'effect', 'code', 'source/modes/EditorMode.cpp', 'SoundInterface::EditorPlace'),
    (218, 'Relative/Interface/EditorErase', 1, 'C', 'effect', 'code', 'source/rooms/RoomManager.cpp', 'SoundInterface::EditorErase'),
    (219, 'Relative/Interface/MenuStart', 1, 'C', 'effect', 'code', 'source/render/GuiSounds.cpp', 'SoundInterface::MenuStart'),
    (220, 'Relative/Interface/MenuBack', 1, 'C', 'effect', 'code', 'source/render/GuiSounds.cpp', 'SoundInterface::MenuBack'),
]


def folder_of(family):
    """The folder of the family below the sounds folder of the package: Spatial/<family> or Relative/Default/<family>."""
    kind, rest = family.split('/', 1)
    return ('Spatial/' + rest) if kind == 'Spatial' else ('Relative/Default/' + rest)


def channels_of(path):
    """The number of channels of an Ogg Vorbis file (from its identification header), 0 if it is none."""
    data = path.read_bytes()[:256]
    start = data.find(b'\x01vorbis')
    if start < 0 or len(data) < start + 16:
        return 0
    return data[start + 11]


def check_table(rows):
    """Problems of the table itself: the counts, the wiring kinds and the groups."""
    problems = []
    if len(rows) != EXPECTED_ROWS:
        problems.append('%d rows, expected %d' % (len(rows), EXPECTED_ROWS))
    files = sum(r[2] for r in rows)
    if files != EXPECTED_FILES:
        problems.append('%d files, expected %d' % (files, EXPECTED_FILES))
    for kind, count in EXPECTED_WIRING.items():
        found = sum(1 for r in rows if r[3] == kind)
        if found != count:
            problems.append('%d rows with wiring %s, expected %d' % (found, kind, count))
    rooms = sum(1 for r in rows if r[4] == 'room')
    if rooms != EXPECTED_ROOM_ROWS:
        problems.append('%d rows of room sounds, expected %d' % (rooms, EXPECTED_ROOM_ROWS))
    families = [r[1] for r in rows]
    if len(set(families)) != len(families):
        problems.append('a family is in the table twice')
    for row, family, _, _, group, _, _, _ in rows:
        # The volume group follows the family: below Rooms/ a room sound, every other family an effect
        expected = 'room' if family.split('/', 1)[1].startswith('Rooms/') else 'effect'
        if group != expected:
            problems.append('row %d %s: group %s, the family says %s' % (row, family, group, expected))
    return problems


def check_places(rows, read):
    """Problems of the places that play the families; read(repository, file) gives the text or None."""
    problems = []
    for row, family, _, _, _, repository, name, text in rows:
        content = read(repository, name)
        if content is None:
            problems.append('row %d %s: %s file %s is missing' % (row, family, repository, name))
        elif text not in content:
            problems.append('row %d %s: %s %s does not play it (%s)' % (row, family, repository, name, text))
    return problems


def check_files(rows, sounds, credits_text):
    """Problems of the files of the content package and of their CREDITS rows."""
    problems = []
    credit_lines = {}
    for line in credits_text.splitlines():
        if line.startswith('sounds/'):
            credit_lines[line.split()[0]] = line
    for row, family, count, _, _, _, _, _ in rows:
        folder = sounds / folder_of(family)
        names = sorted(p.name for p in folder.glob('*.ogg')) if folder.is_dir() else []
        expected = ['%02d.ogg' % i for i in range(1, count + 1)]
        if names != expected:
            problems.append('row %d %s: files %s, expected %s' % (row, family, names, expected))
            continue
        wanted = 1 if family.startswith('Spatial/') else 2
        for name in names:
            if channels_of(folder / name) != wanted:
                problems.append('row %d %s/%s: not a %s Ogg Vorbis file' % (row, family, name,
                    'mono' if wanted == 1 else 'stereo'))
            key = 'sounds/%s/%s' % (folder_of(family), name)
            line = credit_lines.get(key)
            if line is None:
                problems.append('row %d: no CREDITS row for %s' % (row, key))
            elif (AI_MARK not in line) or (RIGHTS_MARK not in line):
                problems.append('row %d: the CREDITS row of %s lacks "%s" or "%s"' % (row, key, AI_MARK, RIGHTS_MARK))
    return problems


def group_rule_problems():
    """The code gives the room sounds the prefix Rooms/ (the rule the table follows): the sliders name it
    (sound/SoundVolumes.h), and SoundEvents takes both the prefix and the group of a family from the sliders."""
    volumes = (REPO / 'source' / 'sound' / 'SoundVolumes.h').read_text(encoding='utf-8')
    events = (REPO / 'source' / 'sound' / 'SoundEvents.cpp').read_text(encoding='utf-8')
    problems = []
    if 'const std::string ROOM_SOUNDS_PREFIX = "Rooms/";' not in volumes:
        problems.append('sound/SoundVolumes.h does not name Rooms/ as the prefix of the room sounds')
    if 'const std::string SoundEvents::ROOM_FAMILY_PREFIX = SoundVolumes::ROOM_SOUNDS_PREFIX;' not in events:
        problems.append('sound/SoundEvents.cpp does not take the prefix of the room sounds from SoundVolumes')
    if 'SoundVolumes::getSpatialGroup(family)' not in events:
        problems.append('sound/SoundEvents.cpp groupOfFamily does not follow SoundVolumes::getSpatialGroup')
    return problems


def self_test():
    """The checks find a wrong group, a family nothing plays, a missing file and CREDITS rows that are missing or
    lack the marks."""
    import tempfile
    rows = [(1, 'Spatial/Test/A', 2, 'C', 'effect', 'code', 'a.cpp', '"Test/A"'),
            (2, 'Spatial/Rooms/B', 1, 'K', 'effect', 'content', 'b.cfg', 'Family      Rooms/B')]
    texts = {('code', 'a.cpp'): 'play("Test/A");', ('content', 'b.cfg'): 'Family      Rooms/X'}
    failures = []
    if not any('group effect' in p for p in check_table(rows)):
        failures.append('a room family marked as an effect was not found')
    if not any('does not play it' in p for p in check_places(rows, lambda r, n: texts.get((r, n)))):
        failures.append('a family that nothing plays was not found')
    with tempfile.TemporaryDirectory() as tmp:
        sounds = Path(tmp)
        folder = sounds / 'Spatial' / 'Test' / 'A'
        folder.mkdir(parents=True)
        header = b'OggS' + bytes(24) + b'\x01vorbis' + bytes(4) + b'\x01' + bytes(40)
        (folder / '01.ogg').write_bytes(header)
        credits_text = 'sounds/Spatial/Test/A/01.ogg    Somebody    CC0\n'
        problems = check_files(rows[:1], sounds, credits_text)
        if not any('files' in p for p in problems):
            failures.append('a missing file was not found')
        (folder / '02.ogg').write_bytes(header)
        problems = check_files(rows[:1], sounds, credits_text)
        if not any('lacks' in p for p in problems) or not any('no CREDITS row' in p for p in problems):
            failures.append('a CREDITS row without the marks or a missing row was not found')
        if any('not a mono' in p for p in problems):
            failures.append('a mono file was taken for another one')
    for failure in failures:
        print('SELF-TEST FAIL ' + failure)
    print('self-test %s' % ('ok' if not failures else 'FAILED'))
    return 0 if not failures else 1


def main():
    """Runs the checks of the table, the places and (with the content) the files."""
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--self-test', action='store_true', help='check the checks with made-up data')
    args = parser.parse_args()
    if args.self_test:
        return self_test()

    content = campaign_packages.content_folder(REPO)

    def read(repository, name):
        """The text of a file of this repository or of the content folder, or None."""
        path = (REPO / name) if repository == 'code' else (content / name[len('packages/'):])
        return path.read_text(encoding='utf-8', errors='replace') if path.is_file() else None

    problems = check_table(ROWS) + group_rule_problems()
    if content is None:
        # Without the content only the code part can be checked
        problems += check_places([r for r in ROWS if r[5] == 'code'], read)
        print('content packages not found (MOREYA_CONTENT_DIR): files, CREDITS and configuration not checked')
    else:
        problems += check_places(ROWS, read)
        credits_path = campaign_packages.content_repository(REPO) / 'CREDITS'
        credits_text = credits_path.read_text(encoding='utf-8') if credits_path.is_file() else ''
        problems += check_files(ROWS, content / PACKAGE / 'sounds', credits_text)

    for problem in problems:
        print('FAIL ' + problem)
    print('%d rows, %d files, %d problems' % (len(ROWS), sum(r[2] for r in ROWS), len(problems)))
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
