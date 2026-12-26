"""Run from the project root after make, with the dual-ability test dependencies."""

from pathlib import Path  # FORESEEN_ACCURACY ROAR_OF_TIME_ATTACK
from rogue_test_report import passed  # BUILD_WORKFLOW

# Reuse the compiled-ROM harness without launching its unrelated scenario suite.
exec(Path("tools/test_dual_abilities.py").read_text().split("def innate(")[0])

roar, path = M("ROAR_OF_TIME"), A("FORESEEN_PATH")
dragon, fairy, steel = 16, 18, 8
init()
for name, ptr in [
    ("Name", sym["gAbilityNames"] + 17 * path),
    ("Ability", sym["sForeseenPathDescription"]),
    ("Move", sym["sRoarOfTimeDescription"]),
]:
    width = call("GetStringWidth", 1, ptr, 0)
    assert width <= (104 if name == "Name" else 144)
    print(name, width, "px")
passed("Dialga name and description widths")
for form in ("DIALGA", "DIALGA_ORIGIN"):
    init()
    call("InitHeap", 0x2019000, 0x10000)
    p = sym["gPlayerParty"]
    call("CreateMon", p, S(form), 88, 31, 1, 123, 1, 0)
    for slot in (0, 1, 2):
        assert call("GetAbilityBySpecies", S(form), slot, 0) == path
    assert call("GetMonAbility", p) == path
    assert call("GetInnateToUnlock", p) == A("DAZZLING")
    # An unlocked ID remains stable when the species table changes.
    assert call("UnlockMonInnate", p, A("DAZZLING"))
    w("sSpeciesInnates", A("BATTLE_ARMOR"), 2, S(form) * 2)
    assert not call("UnlockMonInnate", p, A("BATTLE_ARMOR"))
    assert call("GetMonData", p, 79, 0) == A("DAZZLING")
passed("Both forms, ability slots and saved innate stability")  # DUAL_ABILITY_LOGIC


def reset():
    init()
    w("gMain", 2, 1, 0x439)
    w("gBattlersCount", 4)
    w("gBattleTypeFlags", 1, 4)
    w("gCurrentMove", roar, 2)
    w("gChosenMove", roar, 2)
    mon(0, "DIALGA", "FORESEEN_PATH", steel)
    mon(2, "CHARMANDER", "NONE")
    mon(3, "SQUIRTLE", "NONE")
    for i in range(4):
        off = 96 * i
        move = M("TACKLE") if i else roar
        w("gBattleMons", move, 2, off + 12)
        w("gChosenMoveByBattler", move, 2, 2 * i)
        w("gBattleMons", 5, 1, off + 37)
        w("gBattleMons", 9, 1, off + 36)
        if i:
            w("gBattleMons", 0, 2, off + 70)
            w("gBattleMons", 0, 2, off + 32)
        for k in (42, 46):
            w("gBattleMons", 500, 2, off + k)
    w("gBattleMons", dragon, 1, 35)


def invoke():
    pc = r("gBattlescriptCurrInstr", 4)
    sym["opcode"] = r("gBattleScriptingCommandsTable", 4, r(pc) * 4)
    call("opcode")


reset()
entry = sym["gBattleMoves"] + 28 * roar
print("Move data", U.mem_read(entry, 28).hex())
assert r(entry, 2) == 0 and list(U.mem_read(entry + 2, 4)) == [130, dragon, 100, 5]
assert call("GetBattlerMoveTargetType", 0, roar) == 8
passed("Roar of Time move data and spread targeting")  # MOVE_ORDER_SPEED ROAR_OF_TIME_ATTACK
for speed, expected in ((149, 0), (151, 1)):
    w("gBattleMons", speed, 2, 102)
    assert call("GetWhichBattlerFaster", 0, 1, 0) == expected
    assert call("GetWhichBattlerFaster", 1, 0, 0) == 1 - expected
    assert call("GetWhichBattlerFaster", 0, 1, 1) == 1
    assert call("GetBattlerTotalSpeedStat", 0) == 100
    w("gFieldStatuses", 2, 4)
    assert call("GetWhichBattlerFaster", 0, 1, 0) == 1 - expected
    w("gFieldStatuses", 0, 4)
w("gBattleMons", 109, 2, 102)
w("gBattleMainFunc", sym["BattleTurnPassed"] | 1, 4)
assert call("GetWhichBattlerFaster", 0, 1, 0) == 1
w("gBattleMainFunc", 0, 4)
w("gBattleMons", M("QUICK_ATTACK"), 2, 108)
assert call("GetWhichBattlerFaster", 0, 1, 0) == 1
assert call("GetMoveOrderSpeed", 101, roar) == 151
assert call("GetMoveOrderSpeed", 101, M("ABSOLUTE_ZERO")) == 121
passed("Move order, Trick Room, priority, end of turn and actual Speed")

for func in ("CalcTypeEffectivenessMultiplier", "CalcTypeEffectivenessMultiplierForUI"):
    reset()
    for type2, factor in ((fairy, 4096), (dragon, 8192), (steel, 2048)):
        w("gBattleMons", fairy, 1, 130)
        w("gBattleMons", type2, 1, 131)
        assert call(func, roar, dragon, 0, 1, 0, 0) == factor
        assert call(func, M("DRAGON_PULSE"), dragon, 0, 1, 0, 0) == 0
    assert call(func, roar, dragon, 0, 1, A("WONDER_GUARD"), 0) == 0
    assert call(func, M("EARTHQUAKE"), 4, 2, 0, path, 1) == 0
    assert r("gLastUsedAbility", 2) == path
    assert call(func, M("HELPING_HAND"), 0, 2, 0, path, 0) == 4096
    assert call(func, M("EARTHQUAKE"), 4, 0, 2, 0, 0) != 0
passed("Fairy combinations, preview, Wonder Guard, holder-only Telepathy")

reset()
for check in (
    "IsRolePlayBannedAbilityAtk",
    "IsRolePlayBannedAbility",
    "IsSkillSwapBannedAbility",
    "IsWorrySeedBannedAbility",
    "IsGastroAcidBannedAbility",
    "IsEntrainmentBannedAbilityAttacker",
    "IsEntrainmentTargetOrSimpleBeamBannedAbility",
    "IsNeutralizingGasBannedAbility",
):
    assert call(check, path), check
for ability in (
    "NEUTRALIZING_GAS",
    "MOLD_BREAKER",
    "TURBOBLAZE",
    "TERAVOLT",
    "TRINITY_CORE",
    "MYCELIUM_MIGHT",
):
    reset()
    w("gBattlerAttacker", 1)
    w("gBattlerTarget", 0)
    w("gBattlerByTurnOrder", 0x03020001, 4)
    w("gBattleMons", A(ability), 2, 128)
    w("gCurrentMove", M("SPORE") if ability == "MYCELIUM_MIGHT" else M("TACKLE"), 2)
    assert call("GetBattlerAbility", 0) == path
    assert call("IsAbilityOnSide", 2, path) == 1
    w("gStatuses3", 1 << 16, 4)
    assert call("GetBattlerAbility", 0) == path
for attacker in (0, 1):
    reset()
    w("gBattlerAttacker", attacker)
    w("gBattlerTarget", 1 - attacker)
    w("gBattleMons", A("LIMBER"), 2, 128)
    w("gBattlescriptCurrInstr", 0x202C000, 4)
    w(0x202C000, 0x9B)
    invoke()
    assert call("GetBattlerAbility", 0) == path
    assert call("GetBattlerAbility", 1) == A("LIMBER")
passed("Suppression, swap, replacement, Mold Breaker and Transform")

for target in (0, 2):
    reset()
    w("gBattlerAttacker", 1)
    w("gBattlerTarget", target)
    w("gCurrentMove", M("QUICK_ATTACK"), 2)
    w("gBattleMons", M("QUICK_ATTACK"), 2, 108)
    assert call("AbilityBattleEffects", 2, target, 0, 0, M("QUICK_ATTACK"))
    assert r("gLastUsedAbility", 2) == A("DAZZLING")
passed("Dazzling blocks priority against holder and partner")  # ALLY_PRIORITY_GUARD


def accuracy(
    attacker, target, turn, inactive=False, hidden=0, protect=False, enemy=False
):
    reset()
    if enemy:
        w("gBattleMons", 0, 2, 32)
        w("gBattleMons", path, 2, 128)
    if inactive:
        w("gBattleMons", 0, 2, 42)
    w("gBattlerAttacker", attacker)
    w("gBattlerTarget", target)
    w("gCurrentTurnActionNumber", turn)
    w("gCurrentMove", M("FOCUS_BLAST"), 2)
    w("gBattleMons", 0, 1, attacker * 96 + 30)
    w("gBattleMons", 12, 1, target * 96 + 31)
    w("gStatuses3", hidden, 4, target * 4)
    if protect:
        w("gProtectStructs", 1, 4, target * 20)
    pc = sym["BattleScript_HitFromAccCheck"]
    w("gBattlescriptCurrInstr", pc, 4)
    w("gRngValue", 123, 4)
    invoke()
    return r("gBattlescriptCurrInstr", 4) == pc + 7, r("gRngValue", 4)


assert accuracy(0, 1, 0) == (True, 123)
assert accuracy(2, 3, 2) == (True, 123)
assert accuracy(2, 1, 2)[1] != 123
assert accuracy(1, 2, 1)[1] != 123
assert accuracy(1, 2, 1, enemy=True) == (True, 123)
assert accuracy(2, 3, 2, inactive=True)[1] != 123
for mask in (64, 128, 1 << 18, 1 << 24):
    assert not accuracy(2, 3, 2, hidden=mask)[0]
assert not accuracy(2, 3, 2, protect=True)[0]
passed(
    "Live per-target accuracy checks, both sides, fainting, Protect and hiding"
)


# Execute the actual damage script. Skip only audiovisual waits and text.
def spread(case):
    reset()
    if case == "already moved":
        w("gBattlerByTurnOrder", 0x02030001, 4)
        w("gCurrentTurnActionNumber", 1)
    else:
        w("gBattlerByTurnOrder", 0x02030100, 4)
    for i, speed in enumerate((100, 140, 50, 130)):
        w("gBattleMons", speed, 2, i * 96 + 6)
    if case == "Protect":
        w("gProtectStructs", 1, 4, 20)
    if case == "Substitute":
        w("gBattleMons", 1 << 24, 4, 96 + 84)
        w("gDisableStructs", 10, 1, 48 + 22)
    if case == "Wonder Guard":
        w("gBattleMons", A("WONDER_GUARD"), 2, 128)
    if case == "KO":
        w("gBattleMons", 1, 2, 96 + 42)
    if case == "miss":
        w("gStatuses3", 128, 4, 4)
    w("gBattleMons", fairy, 1, 130)
    w("gBattleMons", fairy, 1, 131)
    w("gBattlescriptCurrInstr", sym["BattleScript_EffectHit"], 4)
    notices = []
    for j in range(260):
        pc = r("gBattlescriptCurrInstr", 4)
        op = r(pc)
        w("gBattleControllerExecFlags", 0, 4)
        if pc == sym["BattleScript_RoarOfTimeQuash"]:
            notices.append(r("gBattlerTarget"))
        if pc == sym["BattleScript_TryFaintMon"] and r("gBattlerTarget") == 3:
            break
        if pc == sym["BattleScript_TryFaintMon"] and case == "KO":
            break
        if op == 0x0F:  # Result text can invoke the graphical Wonder Guard popup.
            w("gBattlescriptCurrInstr", pc + 1, 4)
        elif op in (0x10, 0x12, 0x39, 0x45):
            w("gBattlescriptCurrInstr", pc + (7 if op == 0x45 else 3), 4)
        else:
            invoke()
    else:
        raise AssertionError((case, hex(pc), op))
    hp = [r("gBattleMons", 2, i * 96 + 42) for i in range(4)]
    print(case, hp, notices)
    assert hp[0] == hp[2] == 500 and r("gBattleMons", 1, 37) == 4
    if case == "KO":
        assert hp[1] == 0 and not notices
        return
    assert hp[3] < 500 and call("GetChosenMovePriority", 3) & 255 == 248
    assert (hp[1] < 500) == (case in ("both", "already moved"))
    assert notices == ([1, 3] if case == "both" else [3])
    if case == "both":
        call("HandleAction_ActionFinished")
        assert list(U.mem_read(sym["gBattlerByTurnOrder"], 4)) == [0, 2, 1, 3]
    else:
        assert call("GetChosenMovePriority", 1) == 0


for scenario in (
    "both",
    "already moved",
    "KO",
    "Protect",
    "Wonder Guard",
    "miss",
    "Substitute",
):
    spread(scenario)
    passed("Roar of Time spread damage, PP and Quash -", scenario)  # MOVE_ORDER_SPEED ROAR_OF_TIME_ATTACK

# OHKO accuracy is rolled by a separate command. A guaranteed roll must
# still fail if the target has a higher level or Sturdy.
for level, sturdy, lands in ((50, False, True), (51, False, False), (50, True, False)):
    reset()
    w("gBattlerAttacker", 2)
    w("gBattlerTarget", 3)
    w("gCurrentTurnActionNumber", 2)
    w("gCurrentMove", M("FISSURE"), 2)
    w("gBattleMons", level, 1, 3 * 96 + 44)
    if sturdy:
        w("gBattleMons", A("STURDY"), 2, 3 * 96 + 32)
    w("gBattlescriptCurrInstr", 0x202C000, 4)
    w(0x202C000, 0x93)
    invoke()
    assert (r("gBattleMoveDamage", 4) == 500) == lands
passed("OHKO level and Sturdy restrictions")
