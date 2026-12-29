"""Run the built ROM's trainer generator for solo and paired doubles.

Use real trainer data, level rules, species queries, movesets and the RNG.
Only the settings menu is replaced with a chosen trainer difficulty.
"""
from pathlib import Path  # EVEN_DOUBLE_TEAMS
from rogue_test_report import passed  # BUILD_WORKFLOW

exec(Path("tools/test_dual_abilities.py").read_text().split("def innate(")[0])

TRAINER, DOUBLE, TWO, PARTNER = 8, 1, 1 << 15, 1 << 22
MON_SIZE = 72
ENEMY = sym["gEnemyParty"]
PLAYER = sym["gPlayerParty"]
difficulty = 1
init()
call("InitHeap", 0x2020000, 0x10000)


def config(uc, pc, size, data):
    key = uc.reg_read(UC_ARM_REG_R0)
    uc.reg_write(UC_ARM_REG_R0, difficulty if key == 0 else 0)
    uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))


U.hook_add(UC_HOOK_CODE, config, begin=sym["Rogue_GetConfigRange"],
           end=sym["Rogue_GetConfigRange"])


def trainer(flags, sub=0):
    return next(i for i in range(1, r("gRogueTrainerCount", 2))
                if r("gRogueTrainers", 4, i * 56 + 12) & flags
                and (not sub or r("gRogueTrainers", 4, i * 56 + 8) & sub))


boss, rival, route, chief = map(trainer, (1, 2, 4, 16))
sim = trainer(32, 2)
w("gRogueRun", rival, 2, 0x456)  # rivalTrainerNum


def generate(t, first=True):
    # The full species query needs more instructions than the battle harness.
    for i, a in enumerate((ENEMY if first else ENEMY + 3 * MON_SIZE, t, int(first))):
        U.reg_write(UC_ARM_REG_R0 + i, a)
    U.reg_write(UC_ARM_REG_SP, 0x3007800)
    U.reg_write(UC_ARM_REG_LR, 0x3007001)
    U.emu_start(sym["CreateNPCTrainerParty"] | 1, 0x3007000, count=80000000)
    assert U.reg_read(UC_ARM_REG_PC) == 0x3007000, ("generator stalled", t)
    return U.reg_read(UC_ARM_REG_R0)


def party(base=ENEMY):
    return [call("GetMonData", base + i * MON_SIZE, 8, 0) for i in range(6)]


def setup(badges, flags, a, b=0, seed=123, seed_b=24):
    call("Rogue_SetCurrentDifficulty", badges)
    call("ZeroEnemyPartyMons")
    w("gBattleTypeFlags", TRAINER | flags, 4)
    w("gTrainerBattleOpponent_A", a, 2)
    w("gTrainerBattleOpponent_B", b, 2)
    # Kleen | The Start preview changed the size of the first field in
    # gRogueLocal. Storing B's seed at the old byte offset silently gave
    # the generator a different second team. Let the game save that seed
    # in its own layout, then select A's independent roll for this case.
    if (flags & TWO) and not (flags & PARTNER):
        w("gRngRogueValue", seed_b, 4)
        call("SetupTrainerBattleInternal", a)
        call("Rogue_Battle_RestoreTrainerSeed")
        assert r("gRngRogueValue", 4) == seed_b
    w("gRngRogueValue", seed, 4)
    w("gRngValue", 0x345, 4)
    w("gRng2Value", 0x43, 4)


def check_solo(t, badges, singles, mode=1):
    global difficulty
    difficulty = mode
    for flags, n in [(0, singles), (DOUBLE, singles + singles % 2)]:
        setup(badges, flags, t)
        assert generate(t) == n, (t, badges, flags, party())
        assert r("gEnemyPartyCount") == n
        assert list(map(bool, party())) == [i < n for i in range(6)]
        expected_level = 50 if t == sim else call("GetTrainerLevel", t)
        for base in ((ENEMY, PLAYER) if t == sim else (ENEMY,)):
            for i in range(n):
                addr = base + i * MON_SIZE
                assert call("GetMonData", addr, 43, 0) == expected_level
                assert call("GetMonData", addr, 10, 0)  # at least one move
                assert call("GetMonData", addr, 30, 0) == call("Rogue_GetTrainerPokeballId", t)
        if t == sim:
            assert r("gPlayerPartyCount") == n
            assert list(map(bool, party(PLAYER))) == [i < n for i in range(6)]
            call("ZeroPlayerPartyMons")


check_solo(route, 0, 1)
check_solo(boss, 0, 3)
check_solo(boss, 2, 4)
check_solo(boss, 3, 5)
check_solo(boss, 9, 6)
check_solo(chief, 6, 5)
check_solo(rival, 0, 2)
check_solo(rival, 0, 3, 2)
check_solo(rival, 0, 5, 3)
check_solo(sim, 3, 3)
passed("Solo trainers, bosses, rivals and simulator passed in singles and doubles.")  # EVEN_DOUBLE_TEAMS

# The in-game partner flag can represent two allies against ONE trainer.
setup(3, DOUBLE | TWO | PARTNER, boss, 0xFFFF)
assert generate(boss) == 6 and all(party())


def seed_for(n, badges):
    call("Rogue_SetCurrentDifficulty", badges)
    for seed in range(100):
        w("gRngRogueValue", seed, 4)
        if call("CalculatePartyMonCount", route, 3, 30) == n:
            return seed
    raise AssertionError((badges, n))


# Regular trainers roll 1-2 or 2-3 by badge count. A boss supplies the
# three-member half in the 1+3 and 3+1 cases.
for a in (1, 2, 3):
    for b in (1, 2, 3):
        badges = 2 if min(a, b) == 1 else 3
        ta = boss if a == 3 and badges == 2 else route
        tb = boss if b == 3 and badges == 2 else route
        seed_a = 57 if ta == boss else seed_for(a, badges)
        seed_b = 79 if tb == boss else seed_for(b, badges)
        setup(badges, DOUBLE | TWO, ta, tb, seed_a, seed_b)
        extra = (a + b) % 2
        na, nb = a + extra * (a < b), b + extra * (b < a)
        assert generate(ta) == na, (a, b, party())
        assert r("gRngRogueValue", 4) == seed_b
        left = party()[:3]
        assert generate(tb, False) == nb, (a, b, party())
        slots = party()
        assert slots[:3] == left
        assert list(map(bool, slots)) == [i < n for n in (na, nb) for i in range(3)]
        assert call("CalculateEnemyPartyCount") == na + nb == a + b + extra
        assert r("gEnemyPartyCount") % 2 == 0
passed("All nine paired sizes passed, including 1+1, 1+3, 2+3 and 3+2.")  # EVEN_DOUBLE_TEAMS

# The final quest can replace the boss's generated six with the player's
# original team. Verify that only the opponent gets a newly generated slot.
setup(13, DOUBLE, boss)
call("ZeroPlayerPartyMons")
for i, species in enumerate(("CHARIZARD", "BLASTOISE", "VENUSAUR")):
    call("CreateMon", PLAYER + i * MON_SIZE, S(species), 100, 31, 1, i + 1, 1, 0)
call("CalculatePlayerPartyCount")
original = party(PLAYER)


def final_quest(uc, pc, size, data):
    uc.reg_write(UC_ARM_REG_R0, 1)
    uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))


U.hook_add(UC_HOOK_CODE, final_quest, begin=sym["Rogue_IsFinalQuestFinalBoss"],
           end=sym["Rogue_IsFinalQuestFinalBoss"])
U.ctl_flush_tb()
generate(boss)
assert party()[:3] == original[:3] and party()[3] and not any(party()[4:])
assert call("CalculateEnemyPartyCount") == 4
assert party(sym["sTemporaryPlayerParty"]) == original
passed("The final quest's swapped party is even and the saved player team is intact.")

# Kleen | TESTING substitutes trainer zero and bypasses run-item checks.
# Check the actual release encounter roll and eligibility on both flanks.
init()
call("InitHeap", 0x2020000, 0x10000)
mega_ring, z_ring, band, orb = 714, 715, 716, 783
keys = (mega_ring, z_ring, band, orb)
for key in keys:
    assert call("AddBagItem", key, 1)
call("FlagSet", 0x20)  # Active run, all four unlocks cached at entry
w("gRogueRun", 15, 1, 0x467)
assert all(call(name) for name in ("IsMegaEvolutionEnabled", "IsZMovesEnabled",
                                   "IsDynamaxEnabled", "IsTerastallizeEnabled"))
max_flag, tera_flag, charge = 0x27, 0x68, 0x67
call("FlagSet", charge)
tweaks = r("gSaveBlockPlayerPtr", 4) + 3272
for scope in range(4):  # Normal, Key Trainers, Trainers, All
    w(tweaks, 4 | scope << 3, 4)
    for t in (route, boss, rival, chief):
        setup(6, DOUBLE, t)
        call("SetupTrainerBattleInternal", t)
        key_battle = t != route
        assert bool(call("FlagGet", max_flag)) == key_battle
        if key_battle:
            assert call("FlagGet", tera_flag)
        for battler in (0, 2):
            for key in keys:
                enabled = key_battle or scope >= 2 or (scope == 0 and key != band)
                assert bool(call("Rogue_CanUseBattleGimmick", battler, key)) == enabled, (scope, t, battler, key)
        assert bool(call("CanDynamax", 1)) == key_battle
        assert bool(call("CanDynamax", 0)) == (key_battle or scope >= 2)
        assert bool(call("CanTerastallize", 0)) == (key_battle or scope != 1)
    w("gBattleTypeFlags", DOUBLE, 4)
    call("FlagClear", max_flag)
    for key in keys:
        enabled = scope == 3 or (scope == 0 and key != band)
        assert bool(call("Rogue_CanUseBattleGimmick", 0, key)) == enabled
passed("Shared gimmick settings in wild, regular, boss, rival and team boss encounters.")

for mode in (0, 3):
    difficulty = mode
    setup(6, DOUBLE, boss)
    call("SetupTrainerBattleInternal", boss)
    for species, expected in ((("ZACIAN", "ABRA"), (1, 0)), (("ZACIAN",), (6, 0)), (("ABRA",), (0, 6))):
        for i, name in enumerate(species):
            w(ENEMY + MON_SIZE * i + 12, S(name), 2)
        call("AssignAnySpecialMons", boss, ENEMY, len(species))
        assert tuple(U.mem_read(sym["sTrainerTemp"], 2)) == expected
passed("Opposing trainers assign eligible Max and Tera slots at both difficulty extremes.")

for scope in range(4):
    w(tweaks, scope << 3, 4)
    for t in (boss, route):
        for seed in range(12):
            setup(6, DOUBLE, t, seed=seed)
            call("SetupTrainerBattleInternal", t)
            pair = (call("CanDynamax", 0), call("CanTerastallize", 0))
            assert sum(pair) == int(scope != 1 or t == boss), (scope, t, seed, pair)
            assert pair == (call("CanDynamax", 2), call("CanTerastallize", 2))
            assert not (call("FlagGet", max_flag) and call("FlagGet", tera_flag))
passed("With All Gimmicks off a single Max or Tera choice stays fixed across both player slots.")

# Kleen | Both teams have identical active slots. Only the opponent's
# planned Tera Starstorm should spread, and only its Max move should lose
# the spread targeting of the original attack.
difficulty = 1
w(tweaks, 4, 4)
setup(6, DOUBLE, boss)
call("SetupTrainerBattleInternal", boss)
w("gBattlersCount", 4)
for slot, (species, ability) in enumerate((("TERAPAGOS_TERASTAL", "TERA_SHELL"), ("ABRA", "SYNCHRONIZE"))):
    for side, base in enumerate((PLAYER, ENEMY)):
        battler = 2 * slot + side
        mon(battler, species, ability)
        w("gBattlerPartyIndexes", slot, 2, 2 * battler)
        call("CreateMon", base + MON_SIZE * slot, S(species), 50, 31, 1, slot + 1, 1, 0)
call("AssignAnySpecialMons", boss, ENEMY, 2)
assert tuple(U.mem_read(sym["sTrainerTemp"], 2)) == (1, 0)
ai_data = r(r("gBattleResources", 4), 4, 20)  # struct BattleResources.aiData
call("SetAiLogicDataForTurn", ai_data)
selected, both = 0, 8
assert [call("AI_GetBattlerMoveTargetType", i, M("TERA_STARSTORM")) for i in (0, 1)] == [selected, both]
assert [call("AI_GetBattlerMoveTargetType", i, M("DAZZLING_GLEAM")) for i in (2, 3)] == [both, selected]
passed("AI Max and Tera plans affect only the opposing trainer's targets in mirrored doubles.")
