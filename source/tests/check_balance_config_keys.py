#!/usr/bin/env python3
"""Checks the configuration values, readers and removed constants of the balance settings.

The table records the delivered settings once; no external plan or compiler is needed. Configuration files of the
content packages (config/relationships.cfg) are found through scripts/content_packages.py; without the content their
shipped values are named as not checked and the readers are still checked.
"""

from pathlib import Path
import math
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts'))
import content_packages  # noqa: E402

# Item, config file, entity, key, shipped value, original reader anchor. Items 12 and 13 (SupportTargetDistanceFactor,
# TargetThreatFactorMax, TargetThreatFactorMin) are gone: the target choice follows the aggro list of every creature
# and no longer weights by combat class or threat (combat system A6, check_aggro_rules.py).
SETTINGS = [
    (1, 'config/global.cfg', '-', 'AuraAllyMinAllies', '2', 'source/creatureskill/CreatureSkillAuraAlly.cpp'),
    (2, 'config/global.cfg', '-', 'SkeletonArmyRadius', '2', 'source/creatureskill/CreatureSkillSkeletonArmy.cpp'),
    (3, 'config/global.cfg', '-', 'AngryFleeChancePercent', '20', 'source/creaturebehaviour/CreatureBehaviourAttackEnemy.cpp'),
    (4, 'config/global.cfg', '-', 'BuildingDamageCurve', '1 1.25 1.5 1.75 2 2.25 2.5 3 4 6', 'source/entities/CreatureProgression.h'),
    (5, 'config/global.cfg', '-', 'FleeMaxTurns', '5', 'source/creatureaction/CreatureActionFlee.cpp'),
    (6, 'config/global.cfg', '-', 'HitChanceMax', '95', 'source/entities/DefenceChance.h'),
    (6, 'config/global.cfg', '-', 'HitChanceMin', '5', 'source/entities/DefenceChance.h'),
    (6, 'config/global.cfg', '-', 'HitChanceScale', '200', 'source/entities/DefenceChance.h'),
    (7, 'config/global.cfg', '-', 'NaturalEnemyEngageChance', '0.2079207920792079', 'source/creaturebehaviour/CreatureBehaviourEngageNaturalEnemy.cpp'),
    (8, 'config/global.cfg', '-', 'SkillDeviationPoints', '20', 'source/creatureskill/CreatureSkillTree.cpp'),
    (8, 'config/global.cfg', '-', 'SkillResetMinFollowers', '3', 'source/creatureskill/CreatureSkillTree.cpp'),
    (8, 'config/global.cfg', '-', 'SkillUnfollowedWeight', '3', 'source/creatureskill/CreatureSkillTree.cpp'),
    (9, 'config/global.cfg', '-', 'SkillTier2UnlockRanks', '1', 'source/creatureskill/CreatureSkillTree.cpp'),
    (9, 'config/global.cfg', '-', 'SkillTier3UnlockRanks', '2', 'source/creatureskill/CreatureSkillTree.cpp'),
    (9, 'config/global.cfg', '-', 'SkillTier4MinSpent', '20', 'source/creatureskill/CreatureSkillTree.cpp'),
    (10, 'config/global.cfg', '-', 'SlapJobCooldownFactor', '0.8', 'source/entities/Creature.cpp'),
    (11, 'config/global.cfg', '-', 'SlapMemoryMax', '10', 'source/entities/Creature.cpp'),
    (14, 'config/global.cfg', '-', 'ThreatPercentByLevel', '100 125 150 175 200 225 250 300 400 500', 'source/entities/Creature.cpp'),
    (15, 'config/global.cfg', '-', 'WeakFleeChancePercent', '20', 'source/creaturebehaviour/CreatureBehaviourFleeWhenWeak.cpp'),
    (17, 'config/global.cfg', '-', 'SandboxHeroLevelMax', '10', 'source/gamemap/SandboxMode.cpp'),
    (18, 'config/global.cfg', '-', 'SandboxHeroLevelMin', '1', 'source/gamemap/SandboxMode.cpp'),
    (19, 'config/global.cfg', '-', 'SandboxHeroesPerWave', '8', 'source/gamemap/SandboxMode.cpp'),
    (20, 'config/global.cfg', '-', 'SandboxWaves', '10', 'source/gamemap/SandboxMode.cpp'),
    (21, 'config/relationships.cfg', '-', 'BrawlStartHealthMarginPercent', '25', 'source/game/CreatureRelationships.cpp'),
    (22, 'config/rooms.cfg', '-', 'RoomSellRefundShare', '0.5', 'source/rooms/RoomManager.cpp'),
    (23, 'config/rooms.cfg', 'Casino', 'CasinoBrokeFightPercent', '50', 'source/rooms/RoomCasino.cpp'),
    (24, 'config/rooms.cfg', 'DungeonHeart', 'DungeonHeartGoldPerTile', '1000', 'source/rooms/RoomDungeonTemple.cpp'),
    (25, 'config/rooms.cfg', 'DungeonHeart', 'HeartRewardWeightGold', '15', 'source/rooms/RoomDungeonTemple.cpp'),
    (25, 'config/rooms.cfg', 'DungeonHeart', 'HeartRewardWeightHealAll', '8', 'source/rooms/RoomDungeonTemple.cpp'),
    (25, 'config/rooms.cfg', 'DungeonHeart', 'HeartRewardWeightKillCreatures', '2', 'source/rooms/RoomDungeonTemple.cpp'),
    (25, 'config/rooms.cfg', 'DungeonHeart', 'HeartRewardWeightLevelUp', '6', 'source/rooms/RoomDungeonTemple.cpp'),
    (25, 'config/rooms.cfg', 'DungeonHeart', 'HeartRewardWeightMakeHappy', '9', 'source/rooms/RoomDungeonTemple.cpp'),
    (25, 'config/rooms.cfg', 'DungeonHeart', 'HeartRewardWeightMakeSafe', '7', 'source/rooms/RoomDungeonTemple.cpp'),
    (25, 'config/rooms.cfg', 'DungeonHeart', 'HeartRewardWeightMakeUnhappy', '4', 'source/rooms/RoomDungeonTemple.cpp'),
    (25, 'config/rooms.cfg', 'DungeonHeart', 'HeartRewardWeightMana', '14', 'source/rooms/RoomDungeonTemple.cpp'),
    (25, 'config/rooms.cfg', 'DungeonHeart', 'HeartRewardWeightReceiveWorkers', '10', 'source/rooms/RoomDungeonTemple.cpp'),
    (25, 'config/rooms.cfg', 'DungeonHeart', 'HeartRewardWeightRevealMap', '12', 'source/rooms/RoomDungeonTemple.cpp'),
    (25, 'config/rooms.cfg', 'DungeonHeart', 'HeartRewardWeightStunWorkers', '6', 'source/rooms/RoomDungeonTemple.cpp'),
    (25, 'config/rooms.cfg', 'DungeonHeart', 'HeartRewardWeightWeakenWalls', '7', 'source/rooms/RoomDungeonTemple.cpp'),
    (26, 'config/rooms.cfg', 'Hatchery', 'HatcheryAdultLostTurns', '30', 'source/entities/ChickenEntity.cpp'),
    (27, 'config/rooms.cfg', 'Hatchery', 'HatcheryCareMaxPercent', '90', 'source/rooms/HatcheryCycle.cpp'),
    (28, 'config/rooms.cfg', 'Hatchery', 'HatcheryStageJitterMaxPercent', '120', 'source/rooms/HatcheryCycle.cpp'),
    (28, 'config/rooms.cfg', 'Hatchery', 'HatcheryStageJitterMinPercent', '80', 'source/rooms/HatcheryCycle.cpp'),
    (29, 'config/rooms.cfg', 'Portal', 'PortalHP', '10', 'source/entities/Building.cpp'),
    (29, 'config/rooms.cfg', 'PortalWave', 'PortalWaveHP', '10', 'source/entities/Building.cpp'),
    (29, 'config/rooms.cfg', 'StoneBridge', 'StoneBridgeHP', '10', 'source/entities/Building.cpp'),
    (29, 'config/rooms.cfg', 'WoodenBridge', 'WoodenBridgeHP', '10', 'source/entities/Building.cpp'),
    (29, 'config/traps.cfg', 'Alarm', 'AlarmHP', '10', 'source/entities/Building.cpp'),
    (29, 'config/traps.cfg', 'Boulder', 'BoulderHP', '10', 'source/entities/Building.cpp'),
    (29, 'config/traps.cfg', 'Cannon', 'CannonHP', '10', 'source/entities/Building.cpp'),
    (29, 'config/traps.cfg', 'Fear', 'FearHP', '10', 'source/entities/Building.cpp'),
    (29, 'config/traps.cfg', 'Fireburst', 'FireburstHP', '10', 'source/entities/Building.cpp'),
    (29, 'config/traps.cfg', 'Freeze', 'FreezeHP', '10', 'source/entities/Building.cpp'),
    (29, 'config/traps.cfg', 'Gas', 'GasHP', '10', 'source/entities/Building.cpp'),
    (29, 'config/traps.cfg', 'Lightning', 'LightningHP', '10', 'source/entities/Building.cpp'),
    (29, 'config/traps.cfg', 'Spike', 'SpikeHP', '10', 'source/entities/Building.cpp'),
    (29, 'config/traps.cfg', 'Trigger', 'TriggerHP', '10', 'source/entities/Building.cpp'),
    (29, 'config/traps.cfg', 'WatchBanner', 'WatchBannerHP', '10', 'source/entities/Building.cpp'),
    (30, 'config/global.cfg', '-', 'ResearchCostFactorLevel2', '2', 'source/game/Skill.cpp'),
    (30, 'config/global.cfg', '-', 'ResearchCostFactorLevel3', '4', 'source/game/Skill.cpp'),
    (31, 'config/global.cfg', '-', 'ResearchLevel2TabShare', '0.5', 'source/game/Seat.cpp'),
    (31, 'config/global.cfg', '-', 'ResearchLevel3TabShare', '1', 'source/game/Seat.cpp'),
    (32, 'config/spells.cfg', 'SummonWorker', 'SummonWorkerRefundShare', '0.5', 'source/game/Player.cpp'),
    (33, 'config/traps.cfg', '-', 'TrapSellRefundShare', '0.5', 'source/traps/TrapManager.cpp'),
    (34, 'config/traps.cfg', 'Boulder', 'BoulderMaxHits', '10', 'source/entities/MissileBoulder.cpp'),
    (35, 'config/traps.cfg', 'Boulder', 'BoulderWallBreakPercent', '50', 'source/entities/MissileBoulder.cpp'),
    (36, 'config/traps.cfg', 'Lightning', 'LightningWaterDamageFactor', '2', 'source/traps/TrapLightning.cpp'),
    (37, 'config/global.cfg', '-', 'BleedTurns', '5', 'source/creatureeffect/CreatureEffectBleed.cpp'),
    (38, 'config/global.cfg', '-', 'BulwarkRadius', '2', 'source/entities/Creature.cpp'),
    (38, 'config/global.cfg', '-', 'LastStandHealthShare', '0.25', 'source/entities/Creature.cpp'),
    (39, 'config/global.cfg', '-', 'ChillFactor', '0.9', 'source/entities/ItemEffects.cpp'),
    (39, 'config/global.cfg', '-', 'WeakenFactor', '0.95', 'source/entities/ItemEffects.cpp'),
    (40, 'config/global.cfg', '-', 'DexterityPotionFactorSmall', '1.10', 'source/entities/Creature.cpp'),
    (40, 'config/global.cfg', '-', 'DexterityPotionFactorMedium', '1.15', 'source/entities/Creature.cpp'),
    (40, 'config/global.cfg', '-', 'DexterityPotionFactorLarge', '1.20', 'source/entities/Creature.cpp'),
    (40, 'config/global.cfg', '-', 'DexterityPotionCritLarge', '6', 'source/entities/Creature.cpp'),
    (40, 'config/global.cfg', '-', 'DexterityPotionCritMedium', '4', 'source/entities/Creature.cpp'),
    (40, 'config/global.cfg', '-', 'DexterityPotionCritSmall', '2', 'source/entities/Creature.cpp'),
    (41, 'config/global.cfg', '-', 'EquipUpgradeMargin', '0.5', 'source/entities/CreatureEquipmentAI.cpp'),
    (42, 'config/global.cfg', '-', 'HeroDropLargeLevel', '20', 'source/game/ItemDrops.cpp'),
    (42, 'config/global.cfg', '-', 'HeroDropMediumLevel', '10', 'source/game/ItemDrops.cpp'),
    (43, 'config/global.cfg', '-', 'ItemAuraRadius', '2', 'source/gamemap/GameMap.cpp'),
    (44, 'config/global.cfg', '-', 'LifespringHpShare', '0.5', 'source/entities/CreaturePotions.cpp'),
    (45, 'config/global.cfg', '-', 'LifespringLowHpShare', '0.25', 'source/entities/CreaturePotions.cpp'),
    (46, 'config/global.cfg', '-', 'LifespringManaShare', '0.25', 'source/entities/CreaturePotions.cpp'),
    (47, 'config/global.cfg', '-', 'MaxItemEffects', '2', 'source/entities/ItemInstance.cpp'),
    (48, 'config/global.cfg', '-', 'MendingSeconds', '10', 'source/entities/Creature.cpp'),
    (49, 'config/global.cfg', '-', 'PotionManaDrinkShare', '0.3', 'source/entities/CreaturePotions.cpp'),
    (50, 'config/global.cfg', '-', 'PotionRegenSeconds', '10', 'source/creatureeffect/CreatureEffectPotion.cpp'),
    (51, 'config/global.cfg', '-', 'PotionSlotLevel2', '10', 'source/entities/Creature.cpp'),
    (51, 'config/global.cfg', '-', 'PotionSlotLevel3', '20', 'source/entities/Creature.cpp'),
    (52, 'config/global.cfg', '-', 'SecondWindHealthShare', '0.5', 'source/entities/Creature.cpp'),
    (53, 'config/rooms.cfg', 'AlchemyLab', 'AlchemyLabBangMaxSeconds', '120', 'source/rooms/RoomAlchemyLab.cpp'),
    (53, 'config/rooms.cfg', 'AlchemyLab', 'AlchemyLabBangMinSeconds', '60', 'source/rooms/RoomAlchemyLab.cpp'),
    (53, 'config/rooms.cfg', 'AlchemyLab', 'AlchemyLabLargeLevel', '20', 'source/rooms/RoomAlchemyLab.cpp'),
    (53, 'config/rooms.cfg', 'AlchemyLab', 'AlchemyLabMediumLevel', '10', 'source/rooms/RoomAlchemyLab.cpp'),
    (54, 'config/rooms.cfg', 'Merchant', 'MerchantEquipMargin', '0.5', 'source/rooms/RoomMerchant.cpp'),
    (54, 'config/rooms.cfg', 'Merchant', 'MerchantReservationTurns', '60', 'source/rooms/RoomMerchant.cpp'),
    (56, 'config/rooms.cfg', 'Merchant', 'MerchantTradeChance', '0.3', 'source/game/CreatureMerchantAI.cpp'),
    (57, 'config/rooms.cfg', 'Tavern', 'TavernDrinkChainHalving', '2', 'source/rooms/RoomTavern.cpp'),
    (57, 'config/rooms.cfg', 'Tavern', 'TavernDuelMaxTurnsFactor', '4', 'source/rooms/RoomTavern.cpp'),
]


# These readers use each runtime type's name to select its existing <Name>HP setting.
ROOM_HP_READER = 'getRoomNameFromRoomType(getType()) + "HP"'
TRAP_HP_READER = 'getTrapNameFromTrapType(getType()) + "HP"'

# Exact old decision expressions or removed constant definitions, grouped by item.
OLD_EXPRESSIONS = {
    1: r'allies\.size\(\)\s*<\s*2\b',
    2: r'const int SKELETON_ARMY_RADIUS\s*=',
    3: r'Random::Int\(0,\s*100\)\s*>\s*80\b',
    4: r'static const double anchors\[\]',
    5: r'const int NB_TURN_FLEE_MAX\s*=',
    6: r'static const double (?:HIT_SCALE|MIN_HIT_PERCENT|MAX_HIT_PERCENT)\s*=',
    7: r'Random::Int\(0,\s*100\)\s*<\s*80\b',
    8: r'const uint32_t (?:DEVIATION_POINTS|RESET_MIN_FOLLOWERS|UNFOLLOWED_WEIGHT)\s*=',
    9: r'const uint32_t TIER_(?:TWO_UNLOCK_RANKS|THREE_UNLOCK_RANKS|FOUR_MIN_SPENT)\s*=',
    10: r'static_cast<float>\(val\)\s*\*\s*0\.8f',
    11: r'mSlapTurns\.size\(\)\s*>\s*10\b',
    14: r'static const double THREAT_PERCENT_BY_LEVEL\[',
    15: r'Random::Uint\(0,\s*100\)\s*<\s*20\b',
    17: r'const uint32_t SandboxMode::MAX_HERO_LEVEL\s*=',
    18: r'const uint32_t SandboxMode::MIN_HERO_LEVEL\s*=',
    19: r'const uint32_t SandboxMode::NB_HEROES_PER_WAVE\s*=',
    20: r'const uint32_t SandboxMode::NB_WAVES\s*=',
    21: r'const int32_t BRAWL_START_HEALTH_MARGIN_PERCENT\s*=',
    22: r'costPerTile\(room->getType\(\)\)\s*/\s*2\b',
    23: r'Random::Uint\(0,\s*100\)\s*<=\s*50\b',
    24: r'const int treasuryTileCapacity\s*=',
    25: r'GiftBoxType::\w+,\s*\d+\s*}',
    26: r'const int32_t NB_TURNS_OUTSIDE_HATCHERY_BEFORE_DIE\s*=',
    27: r'std::min<uint32_t>\(percent,\s*90\)',
    28: r'const uint32_t STAGE_(?:MIN|MAX)_PERCENT\s*=',
    30: r'mNeededSkillPoints\s*\*\s*\(level == 2\s*\?\s*2\s*:\s*4\)',
    31: r'\(nbAllowed\s*\+\s*1\)\s*/\s*2',
    32: r'getNextWorkerPriceForPlayer\(mGameMap, this\)\s*/\s*2',
    33: r'costPerTile\(trap->getType\(\)\)\s*/\s*2\b',
    34: r'10\s*-\s*mNbHits',
    36: r'const double WATER_DAMAGE_FACTOR\s*=',
    37: r'const double BLEED_TURNS\s*=',
    38: r'const double (?:BULWARK_RADIUS|LAST_STAND_HEALTH_SHARE)\s*=',
    39: r'const double (?:CHILL_FACTOR|WEAKEN_FACTOR)\s*=',
    40: r'(?:points\s*\+=|return)\s*[246]\.0\s*;',
    41: r'const double EQUIP_UPGRADE_MARGIN\s*=',
    42: r'const uint32_t (?:MEDIUM|LARGE)_HERO_LEVEL\s*=',
    43: r'const double AURA_RADIUS_SQUARED\s*=\s*4\.0',
    44: r'const double LIFESPRING_HP\s*=',
    45: r'const double LIFESPRING_LOW_HP\s*=',
    46: r'const double LIFESPRING_MANA\s*=',
    47: r'const uint32_t MAX_ITEM_EFFECTS\s*=',
    48: r'const double MENDING_SECONDS\s*=',
    49: r'const double MANA_DRINK_SHARE\s*=',
    50: r'const double REGEN_SECONDS\s*=',
    51: r'const uint32_t (?:SECOND|THIRD)_SLOT_LEVEL\s*=',
    52: r'const double SECOND_WIND_HEALTH_SHARE\s*=',
    53: r'const (?:double BANG_(?:MIN|MAX)_SECONDS|uint32_t (?:LARGE|MEDIUM)_LEVEL)\s*=',
    54: r'const (?:double EQUIP_MARGIN|int64_t RESERVATION_TURNS)\s*=',
    56: r'const double TRADE_CHANCE\s*=',
    57: r'const (?:double DRINK_CHAIN_HALVING|int32_t DUEL_MAX_TURNS_FACTOR)\s*=',
}


# Reads a tracked source or config as text.
def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


# Reads a configuration file of the public tree or of a content package as the game reads it (a mixed table with
# its own rows from the content packages); None when the content is not present.
def read_data(path):
    found = content_packages.data_file(ROOT, path)
    if found is None and content_packages.has_content(ROOT):
        found = ROOT / path  # the content is present, so a missing file fails
    return None if found is None else content_packages.read_text(ROOT, path)


# True when the text is a mixed table whose own rows are not there (marker lines left, the content is not present):
# a key that is not in its public rows cannot be decided.
def lacks_own_rows(text):
    return not content_packages.has_content(ROOT) and re.search(r'^#@own \d+\s*$', text, re.M) is not None


# Compares scalar or curve values without discarding fractions.
def numbers_equal(actual, expected):
    try:
        left = [float(value) for value in actual.split()]
        right = [float(value) for value in expected.split()]
        return len(left) == len(right) and all(
            math.isclose(a, b, rel_tol=0.0, abs_tol=1e-9) for a, b in zip(left, right))
    except ValueError:
        return False


# Checks every table entry, its configuration reader and the original removed expression.
def main():
    problems = []
    unchecked = []
    global_cfg = read_data("config/global.cfg")
    for key in ("WorkerCarryFirstMaxShare", "WorkerClaimWallFirstMinShare"):
        if key in global_cfg or key in read("source/utils/ConfigManager.cpp"):
            problems.append(f"Removed worker share {key} is still configured")
    # The weighting of the target choice by combat class and threat is gone (combat system A6)
    for key in ("SupportTargetDistanceFactor", "TargetThreatFactorMax", "TargetThreatFactorMin"):
        if key in global_cfg or key in read("source/utils/ConfigManager.cpp"):
            problems.append(f"Removed target weighting {key} is still configured")
    if lacks_own_rows(global_cfg):
        unchecked.append("config/global.cfg own rows without the removed worker shares")
    manager = read("source/utils/ConfigManager.cpp")
    manager_header = read("source/utils/ConfigManager.h")
    tree = read("source/creatureskill/CreatureSkillTree.cpp")
    for item, config_file, entity, key, expected, source_file in SETTINGS:
        config = read_data(config_file)
        source = read(source_file)
        if config is None:
            unchecked.append(f"{config_file} {key}")
        else:
            match = re.search(r'^\s*' + re.escape(key) + r'\s+([^\n]+)', config, re.M)
            if match is None and lacks_own_rows(config):
                unchecked.append(f"{config_file} {key}")
            elif match is None or not numbers_equal(match.group(1), expected):
                problems.append(f"M{item}: {key} is absent or differs from {expected}")
        if item == 29:
            reader = read("source/rooms/Room.cpp" if config_file.endswith("rooms.cfg") else "source/traps/Trap.cpp")
            if (ROOM_HP_READER if config_file.endswith("rooms.cfg") else TRAP_HP_READER) not in reader:
                problems.append(f"M29: no type-specific HP reader for {key}")
        elif 37 <= item <= 52:
            section = ("ItemDrops" if item == 42 else
                       "Potions" if item in (40, 44, 45, 46, 49, 50, 51) else "ItemEffects")
            direct = f'getItemSetting("{section}", "{key}")' in source
            via_drop_helper = (item == 42 and f'dropSetting("{key}")' in source and
                               'getItemSetting("ItemDrops", key)' in source)
            if not direct and not via_drop_helper:
                problems.append(f"M{item}: {key} item setting reader is missing")
        elif config_file == "config/global.cfg":
            readers = source + (read("source/gamemap/SandboxMode.h") if item in (17, 18, 19, 20) else "")
            if item == 6:
                readers += read("source/entities/Creature.cpp")
                if f'get{key}()' in source:
                    problems.append(f"M{item}: {key} getter must stay outside the standalone header")
            if f'get{key}()' not in readers or f'm{key}' not in manager_header or f'nextParam == "{key}"' not in manager:
                problems.append(f"M{item}: {key} getter/parser is missing")
            default = re.search(r'\bm' + key + r'\(([^\n]+)\),', manager)
            if default is None or not numbers_equal(default.group(1).strip('{}').replace(',', ' '), expected):
                problems.append(f"M{item}: {key} constructor fallback differs from shipped value")
        elif item == 21:
            if f'"{key}", &settings.m{key}' not in source or f'settings.m{key}' not in source:
                problems.append(f"M21: relationship margin is not loaded/used")
        else:
            reader = re.search(r'get(?:Room|Trap|Spell|Equipment|Research)ConfigDoubleOrDefault\("' + re.escape(key) + r'",\s*([\d.eE+-]+)\)', source)
            if reader is None or not numbers_equal(reader.group(1), expected):
                problems.append(f"M{item}: {key} reader or shipped fallback is missing")
            if config_file.endswith(("equipments.cfg", "skills.cfg")) and f'nextParam == "{key}"' not in manager:
                problems.append(f"M{item}: {key} is not parsed from its numeric settings block")
        expression = OLD_EXPRESSIONS.get(item)
        # Critical point constants are scoped to the potion method, not unrelated return values.
        if item == 40:
            source = source.split('double Creature::getPotionCritChance() const', 1)[1].split('\n}', 1)[0]
        if expression and re.search(expression, source):
            problems.append(f"M{item}: original hard-coded expression remains in {source_file}")
    if 'Building::DEFAULT_TILE_HP = 10.0' not in read("source/entities/Building.cpp"):
        problems.append("M29: building tile HP fallback is missing")
    if 'getTileHP() / burnTurns' not in read("source/rooms/RoomBridgeWooden.cpp"):
        problems.append("M29: wooden bridge burning ignores configured tile health")
    # M35 replaces only the wall-break draw; the independent direction draw stays unchanged.
    boulder = read("source/entities/MissileBoulder.cpp").split('bool MissileBoulder::wallHitNextDirection', 1)[1]
    first_draw = boulder.split('if(Random::', 1)[1].split('\n', 1)[0]
    if 'BoulderWallBreakPercent' not in first_draw:
        problems.append("M35: wall-break decision still uses a hard-coded chance")
    # M55 was already configurable; its separate legacy default remains intentional.
    if 'MerchantMarginDefault' not in read("source/game/Seat.cpp"):
        problems.append("M55: existing merchant margin reader is missing")
    picks = tree[tree.index("std::vector<std::string> templatePicks("):tree.index("uint32_t nextDeviationDraw(")]
    if "getSkillTier2UnlockRanks()" not in picks or "getSkillTier3UnlockRanks()" not in picks:
        problems.append("M9: template pick order is not derived from both configured unlock ranks")
    content_packages.unchecked("check_balance_config_keys", unchecked)
    if problems:
        print('\n'.join(problems))
        return 1
    print(f"Balance config keys: {len(SETTINGS)} settings checked, retired worker shares absent")
    return 0


if __name__ == "__main__":
    sys.exit(main())
