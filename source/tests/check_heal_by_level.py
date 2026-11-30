#!/usr/bin/env python3
"""Check level-scaled natural, bed and chicken healing.

config/creatures.cfg and config/global.cfg are mixed tables read with their own rows from the content
(scripts/content_packages.py); without the content their values are named as not checked."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts'))
import content_packages  # noqa: E402
creature = (ROOT / 'source/entities/Creature.cpp').read_text(encoding='utf-8')
sleep = (ROOT / 'source/creatureaction/CreatureActionSleep.cpp').read_text(encoding='utf-8')
eat = (ROOT / 'source/creatureaction/CreatureActionEatChicken.cpp').read_text(encoding='utf-8')
prison = (ROOT / 'source/rooms/RoomPrison.cpp').read_text(encoding='utf-8')
assert re.search(r'getMaxHp\(\)\s*/\s*\(.*?getNaturalFullHealSeconds\(\)\s*\*\s*ODApplication::turnsPerSecond\)', creature)
assert re.search(r'if\(getDefinition\(\)->isUndead\(\)\)\s*naturalHeal\s*\*=\s*.*?getUndeadHealFactor\(\)', creature)
assert re.search(r'getSleepHeal\(\)\s*==\s*0\.0\s*\?\s*0\.0\s*:\s*creature.getMaxHp\(\)\s*/\s*\(.*?DormitoryFullHealSeconds', sleep, re.S)
for source, subject in ((eat, 'creature'), (prison, 'nearest')):
    assert re.search(rf'{subject}(?:\.|->)getMaxHp\(\)\s*\*.*?HatcheryChickenHealSeconds.*?getNaturalFullHealSeconds\(\)', source, re.S)
progression = (ROOT / 'source/entities/CreatureProgression.h').read_text(encoding='utf-8')
assert 'CreatureProgression::combatStatAt(mMaxHP, mDefinition->getHpPerLevel(), getLifeLevel()' in creature
assert 'base + (level - 1.0) * perLevel, base * multiplier(level)' in progression
assert 'damageMultiplierAt(level) * (1.0 + ConfigManager::getSingleton().getCreatureHpGrowthPerLevel() * steps)' in progression
assert 'config.getCreatureDamageGrowth() *' in progression and 'config.getCreatureDamageExponent()' in progression
assert re.search(r'ODApplication::turnsPerSecond\s*=\s*1\.4\s*;', (ROOT / 'source/ODApplication.cpp').read_text(encoding='utf-8'))
if not content_packages.has_content(ROOT):
    content_packages.unchecked('check_heal_by_level', ['healing values of config/creatures.cfg and config/global.cfg'])
    print('level-scaled healing ok (code only)')
    sys.exit(0)
# The tables as the game reads them, with their own rows from the content
config = content_packages.read_text(ROOT, 'config/creatures.cfg')
assert len(re.findall(r'^\s*SleepHeal\s+0\s*$', config, re.M)) == 3
assert not re.search(r'^\s*SleepHeal\s+2\.05\s*$', config, re.M)
global_config = content_packages.read_text(ROOT, 'config/global.cfg')
seconds = float(re.search(r'^\s*NaturalFullHealSeconds\s+(\S+)', global_config, re.M).group(1))
undead_factor = float(re.search(r'^\s*UndeadHealFactor\s+(\S+)', global_config, re.M).group(1))
growth, exponent, hp_growth = (float(re.search(r'^\s*' + key + r'\s+(\S+)', global_config, re.M).group(1))
                               for key in ('CreatureDamageGrowth', 'CreatureDamageExponent', 'CreatureHpGrowthPerLevel'))
blocks = re.findall(r'^\[Creature\]\s*$(.*?)^\[/Creature\]', config, re.M | re.S)
assert blocks
for block in blocks:
    base = float(re.search(r'^\s*MinHP\s+(\S+)', block, re.M).group(1))
    per_level = float(re.search(r'^\s*HP/Level\s+(\S+)', block, re.M).group(1))
    name = re.search(r'^\s*Name\s+(\S+)', block, re.M).group(1)
    heal = float(re.search(r'^\s*Heal/Turn\s+(\S+)', block, re.M).group(1))
    undead = re.search(r'^\s*Undead\s+1\s*$', block, re.M) is not None
    factor = undead_factor if undead else 1.0
    if name == 'ShadowLord':
        assert heal == 0  # The unchanged legacy reference is not used by the healing formula.
    else:
        assert abs(heal - base * factor / (seconds * 1.4)) <= 0.00000051, name
    for level in (1, 10, 30):
        steps = level - 1
        max_hp = max(base + steps * per_level, base * (1 + growth * steps ** exponent) * (1 + hp_growth * steps))
        assert max_hp > 0
        if name != 'ShadowLord':
            scaled_heal = heal * max_hp / base
            assert abs(scaled_heal * seconds * 1.4 - max_hp * factor) <= 0.00000051 * max_hp / base * seconds * 1.4, (name, level)
print('level-scaled healing ok')
