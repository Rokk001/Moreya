"""Static checks of the key door and stone delivery code; no game or compilation.

The two key door maps Ebonrook and Mirewatch were old dropped maps and were deleted with the old levels of wings 2 to 6
(Mario, 2026-12-09), so their door stages are gone; the code side of the stone delivery and the trigger state wiring
is still checked.
"""
from pathlib import Path

root = Path(__file__).resolve().parents[2]


# Extract one source function body for transport and save-contract assertions.
def body(text, signature):
    return text.split(signature, 1)[1].split("\n}\n", 1)[0]


stone = (root / "source/entities/MissileStone.cpp").read_text(encoding="utf-8")
carry = (root / "source/creatureaction/CreatureActionCarryEntity.cpp").read_text(encoding="utf-8")
release = body(stone, "void MissileStone::notifyEntityCarryOff(")
complete = body(stone, "void MissileStone::completeDelivery(")
assert "mDelivered =" not in release
assert "mCarried && getDeliveryTile(carrier) != nullptr" in complete
assert "carrier.getPositionTile() == getDeliveryTile(carrier)" in complete
assert "mDelivered = true" in complete
assert "completeDelivery" not in body(carry, "CreatureActionCarryEntity::~CreatureActionCarryEntity()")
assert "new MissileStone" not in release
runner = (root / "source/gamemap/LevelScriptRunner.cpp").read_text(encoding="utf-8")
turn = body(runner, "void LevelScriptRunner::doTurn(")
assert "if(!trigger.mRepeat)" in turn and "continue;" in turn
assert turn.index("++trigger.mTimesFired") < turn.index("runAction(")
assert "MissionTransport" in stone and "mCarried = false;" in stone
script = (root / "source/gamemap/LevelScript.cpp").read_text(encoding="utf-8")
assert 'os << "State\\t" << trigger.mTimesFired' in script
print("Remaining key doors: exact stone deliveries and save wiring PASS")
