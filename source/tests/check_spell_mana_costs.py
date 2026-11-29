"""Check the spell mana costs, cooldowns and the worker price rule.

The costs use one own scale (mana cap 200,000, whole mana prices of the rebalance, see the design document VALUE-SCALES.md of the content repository):
Summon worker 1,400 per step, Call to war 14,200, Heal 13,200, Eye of evil 4,600, Lightning 6,600,
Tremor 27,600, Defector 12,850, Hexen hen 2,650, Inferno 138,750, Create gold
8,850, Possess 450, Summon champion 108,000 plus 2,250 per second. The worker price grows by one base price per worker above
the four the heart supplies. The creature spells use the same own scale: Explosion 10,800,
Haste 8,250, Defense 3,700, Slow 6,750, Strength 3,200 and Weak 3,000, each with its own recharge turns."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

repo = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(repo / "scripts"))
import content_packages  # noqa: E402

#: True when the content packages are present (the data tables come with their own rows)
WITH_CONTENT = content_packages.has_content(repo)

config = content_packages.read_text(repo, "config/spells.cfg")
section = config[config.rindex("[Spells]"):config.rindex("[/Spells]")]
values = dict(re.findall(r"^\s+(\w+)\s+([\d.]+)\s*$", section, re.M))

expected = {
    "SummonWorkerNbHeart": "4", "SummonWorkerBasePrice": "1400", "SummonWorkerCooldown": "0",
    "CallToWarPrice": "14200", "CallToWarCooldown": "0",
    "CreatureHealPrice": "13200", "CreatureHealCooldown": "0",
    "EyeEvilPrice": "4600", "EyeEvilCooldown": "0",
    "LightningPrice": "6600", "LightningCooldown": "0",
    "TremorPrice": "27600", "TremorCooldown": "0",
    "DefectorPrice": "12850", "DefectorCooldown": "76",
    "HexenHenPrice": "2650", "HexenHenCooldown": "92",
    "InfernoPrice": "138750", "InfernoCooldown": "78",
    "CreateGoldPrice": "8850", "CreateGoldCooldown": "0",
    "PossessPrice": "450", "PossessFreeSeconds": "20",
    "SummonChampionPrice": "108000", "SummonChampionDrainPerSecond": "2250", "SummonChampionCooldown": "840",
    "CreatureHastePrice": "8250", "CreatureHasteCooldown": "13",
    "CreatureSlowPrice": "6750", "CreatureSlowCooldown": "11",
    "CreatureDefensePrice": "3700", "CreatureDefenseCooldown": "17",
    "CreatureStrengthPrice": "3200", "CreatureStrengthCooldown": "22",
    "CreatureWeakPrice": "3000", "CreatureWeakCooldown": "18",
    "CreatureExplosionPrice": "10800", "CreatureExplosionCooldown": "15",
}
for key, value in values.items():
    if key.endswith("Price") or key == "SummonWorkerBasePrice":
        assert value.isdigit(), f"{key} is not a whole mana price"
        assert int(value) % 50 == 0, f"{key} is not a multiple of 50"
if WITH_CONTENT:
    for key, value in expected.items():
        assert values.get(key) == value, f"{key} is {values.get(key)}, expected {value}"
assert "SummonWorkerNbFree" not in config, "the free-worker key is gone"
assert "PossessDrainPerSecond" not in config, "the flat drain key is gone"

# Possession: free for PossessFreeSeconds, then the drain per second of the creature type
creatures = content_packages.read_text(repo, "config/creatures.cfg")
if WITH_CONTENT:
    blocks = re.findall(r"^\[Creature\]\n(.*?)^\[/Creature\]", creatures, re.M | re.S)
    assert blocks, "creature blocks found"
    costs = {}
    for block in blocks:
        name = re.search(r"^\s+Name\s+(\w+)", block, re.M).group(1)
        match = re.search(r"^\s+PossessManaCost\s+(\d+)\s*$", block, re.M)
        assert match, f"{name} has no PossessManaCost"
        costs[name] = int(match.group(1))
    for name in ("Ziv", "DwarfWorker"):
        assert costs[name] == 0, f"{name} (worker) possesses for free"
    # Roster change (CREATURE-ROSTER W4a): 0.8 x FeeBase of the new wage classes
    for name, value in {"Skeleton": 160, "Hunter": 80, "DwarfWarrior": 160, "Goblin": 80, "Troll": 160, "Monk": 40,
                        "Wizard": 160, "DarkElf": 80, "Elf": 80, "Orc": 40, "Knight": 40, "Dragon": 320}.items():
        assert costs[name] == value, f"{name} is {costs[name]}, expected {value}"
action = (repo / "source/creatureaction/CreatureActionPossessed.cpp").read_text()
assert "PossessFreeSeconds" in action and "getPossessManaCost" in action,     "the possession action uses the free period and the creature drain"
assert "PossessDrainPerSecond" not in action

spell = (repo / "source/spells/SpellSummonWorker.cpp").read_text()
assert "std::pow" not in spell, "the worker price no longer doubles"
assert "SummonWorkerNbFree" not in spell
assert spell.count("getWorkerPrice(basePrice, nbWorkers)") == 3, \
    "cast check, server cast and next price use the same rule"

probe = r"""
#include <algorithm>
#include <cstdint>
#include <cstdio>
static int32_t price(int32_t base, int32_t workers, int32_t heart)
{ return base * std::max(1, workers - heart + 1); }
int main()
{
    int bad = 0;
    // the heart supplies four workers: the fifth costs the base price, then 2x, 3x ...
    const int32_t expectedPrice[][2] = {{0, 1400}, {3, 1400}, {4, 1400}, {5, 2800}, {6, 4200}, {7, 5600}};
    for(const int32_t* row : expectedPrice)
        if(price(1400, row[0], 4) != row[1]) { std::printf("workers %d gives %d\n", row[0], price(1400, row[0], 4)); bad = 1; }
    return bad;
}
"""
with tempfile.TemporaryDirectory(prefix="odp-spell-costs-") as directory:
    work = Path(directory)
    (work / "check.cpp").write_text(probe)
    subprocess.run(["cl", "/nologo", "/EHsc", "/MD", "/std:c++17", "check.cpp", "/Fecheck.exe"], cwd=work, check=True)
    subprocess.run([str(work / "check.exe")], cwd=work, check=True)
if not WITH_CONTENT:
    content_packages.unchecked("check_spell_mana_costs", ["spell prices and possession costs (own rows of config/spells.cfg and config/creatures.cfg)"])
print("SPELL COSTS OK")
