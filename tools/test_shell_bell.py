"""Compiled ARM checks for Shell Bell, spread hits and opposing Wish in doubles."""

from pathlib import Path  # SHELL_BELL_HEALING
from rogue_test_report import passed  # BUILD_WORKFLOW

exec(Path("tools/test_dual_abilities.py").read_text().split("def innate(")[0])


def setup():
    init()
    w("gMain", 2, 1, 0x439)
    w("gBattlersCount", 4)
    w("gBattleTypeFlags", 1, 4)
    w("gFieldStatuses", 128, 4)  # Misty Terrain
    mon(0, "DIALGA", "FORESEEN_PATH", 8)
    mon(1, "ENAMORUS", "CONTRARY", 18)
    mon(2, "KYUREM_COMPLETE", "TRINITY_CORE", 15)
    mon(3, "CLEFABLE", "MAGIC_GUARD", 18)
    for i, move in enumerate(("ROAR_OF_TIME", "TACKLE", "ABSOLUTE_ZERO", "WISH")):
        w("gBattleMons", M(move), 2, i * 96 + 12)
        w("gChosenMoveByBattler", M(move), 2, 2 * i)
        w("gBattleMons", 5, 1, i * 96 + 37)
        w("gBattleMons", 9, 1, i * 96 + 36)
        for k in (42, 46):
            w("gBattleMons", 500, 2, i * 96 + k)
    w("gBattleMons", 16, 1, 35)
    w("gBattleMons", 2, 1, 96 + 35)
    w("gBattleMons", 16, 1, 192 + 35)
    w("gBattleMons", 250, 2, 192 + 42)
    w("gBattleMons", 484, 2, 192 + 48)
    w("gBattlerByTurnOrder", 0x02030100, 4)


def hp():
    return [r("gBattleMons", 2, i * 96 + 42) for i in range(4)]


def step():
    pc = r("gBattlescriptCurrInstr", 4)
    op = r(pc)
    w("gBattleControllerExecFlags", 0, 4)
    # Bypass faint animations, EXP and replacement selection after HP has been
    # updated. Leave the actual damage cap, next target and item commands intact.
    if pc == sym["BattleScript_TryFaintMon"] and not hp()[r("gBattlerTarget")]:
        w("gBattlescriptCurrInstr", sym["BattleScript_MoveEnd"], 4)
        return
    skip = {0x0F: 1, 0x10: 3, 0x12: 3, 0x39: 3, 0x45: 7}
    if op in skip:
        w("gBattlescriptCurrInstr", pc + skip[op], 4)
    else:
        sym["opcode"] = r("gBattleScriptingCommandsTable", 4, op * 4)
        call("opcode")


def attack(i, move):
    call("MoveValuesCleanUp")
    w("gHitMarker", 0, 4)
    w("gBattlerAttacker", i)
    w("gBattlerTarget", 1)
    w("gCurrentMove", M(move), 2)
    w("gChosenMove", M(move), 2)
    w("gBattleMons", M(move), 2, i * 96 + 12)
    w("gChosenMoveByBattler", M(move), 2, 2 * i)
    effect = r("gBattleMoves", 2, M(move) * 28)
    w("gBattlescriptCurrInstr", r("gBattleScriptsForMoveEffects", 4, effect * 4), 4)
    notices, heals = [], []
    hits = 0
    for _ in range(400):
        pc = r("gBattlescriptCurrInstr", 4)
        if pc == sym["BattleScript_RoarOfTimeQuash"]:
            notices.append(r("gBattlerTarget"))
        if pc == sym["BattleScript_ItemHealHP_Ret"]:
            heals.append(2**32 - r("gBattleMoveDamage", 4))
        if r(pc) == 0x0C and r(pc + 1) == 0:
            hits += 1
        if r(pc) == 0x3D:
            if move == "DUAL_WINGBEAT":
                assert hits == 2, hits
            return notices, heals
        step()
    raise AssertionError((move, hex(pc), r(pc)))


def after_roar():
    notices, heals = attack(0, "ROAR_OF_TIME")
    assert notices == [1, 3] and not heals
    call("HandleAction_ActionFinished")
    assert r("gBattlerByTurnOrder", 1, 1) == 2


def check_heal(move, blocked=False, substitute=0):
    before = hp()
    notices, heals = attack(2, move)
    after = hp()
    damage = sum(before[i] - after[i] for i in [1, 3]) + substitute
    expected = max(1, damage // 8) if damage and not blocked else 0
    print(move, "damage", damage, "healing", heals, "Kyurem HP", after[2])
    assert not notices and after[0] == before[0]
    assert heals == ([expected] if expected else []) and after[2] == min(
        500, before[2] + expected
    )
    return damage


# A pending Wish belongs to the opposing slot even when both foes are Quashed.  # ROAR_OF_TIME_ATTACK
setup()
call("InitHeap", 0x2019000, 0x10000)
call("CreateMon", sym["gEnemyParty"], S("CLEFABLE"), 88, 31, 1, 123, 1, 0)
w("gBattlerAttacker", 3)
w("gBattlerTarget", 3)
w("gBattlescriptCurrInstr", sym["BattleScript_EffectWish"] + 3, 4)
step()  # trywish 0
assert r("gWishFutureKnock", 1, 19) == 2
w("gWishFutureKnock", 1, 1, 19)  # Advance to the turn when Wish is due.
after_roar()
before = hp()
check_heal("ABSOLUTE_ZERO")
assert hp()[1] < before[1] and hp()[3] < before[3]
call("HandleAction_ActionFinished")
before = hp()
assert call("DoFieldEndTurnEffects") == 1
assert r("gBattlescriptCurrInstr", 4) == sym["BattleScript_WishComesTrue"]
assert r("gBattlerTarget") == 3
for _ in range(20):
    if r(r("gBattlescriptCurrInstr", 4)) == 0x3E:
        break
    step()
else:
    raise AssertionError("Wish did not finish")
assert hp()[:3] == before[:3] and hp()[3] > before[3]
passed("Misty Terrain, Quash and opposing Wish")  # ROAR_OF_TIME_ATTACK

# One or both targets immune. The old last-target calculation healed 8191 HP.
for ghosts in ((3,), (1,), (1, 3)):
    setup()
    for i in ghosts:
        mon(i, "GENGAR", "NONE", 7)
        w("gBattleMons", 0, 2, 96 * i + 70)
        w("gBattleMons", 9, 1, 96 * i + 36)
    before = hp()
    check_heal("HYPER_VOICE")
    for i in (1, 3):
        assert (hp()[i] == before[i]) == (i in ghosts)
passed("Hyper Voice healing with one or both targets immune")

setup()
w("gBattleMons", 0, 2, 130)  # Normal first target, Fairy last.
after_roar()
before = hp()
assert check_heal("DRAGON_ENERGY") > 0 and hp()[3] == before[3]
passed("Dragon Energy ignores damage to the immune final target")

for slot in (0, 2):
    setup()
    w("gStatuses3", 1 << 27, 4, slot * 4)
    assert check_heal("ABSOLUTE_ZERO", blocked=slot == 2) > 0
passed("Heal Block checked on the item holder")

for hp1, hp3 in [(1, 2), (31, 20)]:
    setup()
    w("gBattleMons", hp1, 2, 96 + 42)
    w("gBattleMons", hp3, 2, 288 + 42)
    assert check_heal("ABSOLUTE_ZERO") == hp1 + hp3
passed("Double KO, overkill cap and minimum heal")  # ABSOLUTE_ZERO_ATTACK SHELL_BELL_HEALING

setup()
w("gBattleMons", 1 << 24, 4, 96 + 84)
w("gDisableStructs", 10, 1, 48 + 22)
before = hp()
assert check_heal("ABSOLUTE_ZERO", substitute=10) > 10
assert hp()[1] == before[1] and not r("gDisableStructs", 1, 48 + 22)
passed("Substitute damage capped at remaining HP")

setup()
w("gBattleMons", 499, 2, 192 + 42)
assert check_heal("ABSOLUTE_ZERO") > 8 and hp()[2] == 500
setup()
assert check_heal("DUAL_WINGBEAT") > 0
passed("Shell Bell HP limit and Dual Wingbeat damage")  # SHELL_BELL_HEALING

# Clefable has a Heal Pulse set. Quash can postpone the move until after  # ROAR_OF_TIME_ATTACK
# Kyurem attacks. It must not move a chosen ally target to the other side.
for selected, fainted in ((1, False), (1, True), (2, False)):
    setup()
    w("gBattleMons", M("HEAL_PULSE"), 2, 3 * 96 + 12)
    w("gChosenMoveByBattler", M("HEAL_PULSE"), 2, 6)
    w("gBattleMons", 140, 2, 3 * 96 + 6)
    w(r("gBattleStruct", 4) + 12 + 3 * 2, selected, 2)  # moveTarget[3]
    after_roar()
    check_heal("ABSOLUTE_ZERO")
    call("HandleAction_ActionFinished")
    if fainted:
        w("gBattleMons", 0, 2, 96 + 42)
    before = hp()
    w("gHitMarker", 0, 4)
    call("HandleAction_UseMove")
    assert r("gBattlerAttacker") == 3 and r("gBattlerTarget") == selected
    assert r("gCurrentMove", 2) == M("HEAL_PULSE")
    for _ in range(120):
        if r(r("gBattlescriptCurrInstr", 4)) == 0x3D:
            break
        step()
    else:
        raise AssertionError("Heal Pulse did not finish")
    expected = before.copy()
    if not fainted:
        expected[selected] = min(500, before[selected] + 250)
    assert hp() == expected
passed("Quashed Heal Pulse retained its chosen target, including a fainted ally")  # ROAR_OF_TIME_ATTACK
