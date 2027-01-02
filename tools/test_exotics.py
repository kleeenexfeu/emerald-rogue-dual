"""Check the real expansion gift table against the game's resolved innate IDs."""
from pathlib import Path

# Reuse the compiled-ROM fixture. All gifts live in emulated RAM only.
exec(Path("tools/test_dual_abilities.py").read_text().split("def innate(")[0])

# Tracker entries contain these numeric IDs. Pin the old roster to catch
# an accidental insertion before Trapinch when extending custom_mons.json.
families = {
    4: "FARFETCHD",
    5: "SPINARAK ARIADOS",
    6: "CASTFORM CASTFORM_SUNNY CASTFORM_RAINY CASTFORM_SNOWY",
    7: "LOTAD LOMBRE LUDICOLO",
    8: "CARNIVINE",
    9: "KLINK KLANG KLINKLANG",
    10: "LITLEO PYROAR PYROAR_MEGA",
    11: "DRAMPA DRAMPA_MEGA",
    12: "CLOBBOPUS GRAPPLOCT",
    13: "CAPSAKID SCOVILLAIN SCOVILLAIN_MEGA",
    14: "PIKACHU_ORIGINAL_CAP",
    16: "TYMPOLE PALPITOAD SEISMITOAD",
    17: "BURMY BURMY_SANDY_CLOAK BURMY_TRASH_CLOAK WORMADAM WORMADAM_SANDY_CLOAK WORMADAM_TRASH_CLOAK MOTHIM",
    18: "CARBINK",
    19: "WATTREL KILOWATTREL",
    20: "SHINX LUXIO LUXRAY",
    21: "VENIPEDE WHIRLIPEDE SCOLIPEDE SCOLIPEDE_MEGA",
    22: "TRAPINCH VIBRAVA FLYGON",
    23: "LUGIA",
}
init()
call("InitHeap", 0x2019000, 0x10000)
p = sym["gPlayerParty"]
for gift, line in families.items():
    forms = line.split()
    call("RogueGift_CreateMon", gift, p, S(forms[0]), 30, 31)
    assert call("RogueGift_GetCustomMonId", p) == gift, (gift, forms[0])
    # Include the hidden slot and every evolution. Missing slots are
    # ABILITY_NONE and never represent a selectable replacement.
    slots = [call("RogueGift_GetCustomMonAbility", gift, i) for i in range(3)]
    choices = [x for x in slots if x]
    assert choices and len(set(choices)) == len(choices), (gift, slots)
    for form in forms:
        assert call("GetSpeciesInnate", S(form)) not in choices, (form, choices)
    fixed = {22: (6, 16), 23: (17, 17)}.get(gift, (255, 255))  # Bug/Dragon, Dark, or no override
    for i, t in enumerate(fixed):
        assert call("RogueGift_FixedType", gift, i) == t
        assert call("GetMonData", p, 76+i, 0) == (0 if t == 255 else 0x80 | t), gift
        if t != 255:
            assert call("GetMonData", p, 80+i, 0) == t, gift
passed("Exotic IDs, all ability slots, evolved innates and fixed preview types")

# Lugia was appended last. Check the actual party member, including the
# fourth learned move, so a table-only change cannot silently drop a slot.
assert call("GetMonData", p, 78, 0) == A("LEVITATE")
assert call("GetMonData", p, 82, 0) == A("RAIN_DISH")
for i, move in enumerate(("SHADOW_SNEAK", "PHANTOM_FORCE", "DARK_PULSE", "DARK_VOID")):
    assert call("GetMonData", p, 10+i, 0) == M(move), move
passed("Dark Lugia keeps all four attacks, Levitate and its separate Rain Dish innate")

# Follow the real Gen 7+ script only as far as the shared Sleep checks.
# Jump to the original failure path for an ordinary Lugia or a copied form.
def dark_void(allowed):
    w("gBattlescriptCurrInstr", sym["BattleScript_EffectDarkVoid"], 4)
    for _ in range(3):  # species gate, fixed-gift gate, optional failure jump
        pc = r("gBattlescriptCurrInstr", 4)
        if pc in (sym["BattleScript_EffectSleep"], sym["BattleScript_PokemonCantUseTheMove"]):
            break
        sym["exotic_op"] = r("gBattleScriptingCommandsTable", 4, r(pc)*4)
        call("exotic_op")
    expected = "BattleScript_EffectSleep" if allowed else "BattleScript_PokemonCantUseTheMove"
    assert r("gBattlescriptCurrInstr", 4) == sym[expected], expected


w("gBattlerAttacker", 0)
w("gBattlerPartyIndexes", 0, 2)
w("gCurrentMove", M("DARK_VOID"), 2)
call("PokemonToBattleMon", p, sym["gBattleMons"])
dark_void(True)
w("gBattleMons", 1 << 21, 4, 84)  # STATUS2_TRANSFORMED
dark_void(False)
w("gBattleMons", 0, 4, 84)
w("gBattlerPartyIndexes", 6, 2)  # invalid party slot
dark_void(False)
w("gBattlerPartyIndexes", 0, 2)
scratch = 0x3006000
w(scratch, 0)
call("SetMonData", p, 77, scratch)  # Even a matching OT must have both Dark slots.
dark_void(False)
call("CreateMon", p, S("LUGIA"), 30, 31, 1, 123, 1, 0)
call("PokemonToBattleMon", p, sym["gBattleMons"])
w("gBattleMons", 0x1111, 2, 34)  # Temporary Dark typing alone does not qualify.
dark_void(False)
w("gBattleMons", S("DARKRAI"), 2)
dark_void(True)
passed("Dark Void admits the original Darkrai and the fixed Dark Lugia only")

