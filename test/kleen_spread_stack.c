#include "global.h"
#include "battle.h"
#include "battle_scripts.h"
#include "util.h"
#include "constants/abilities.h"
#include "constants/items.h"
#include "kleen_battlers.h"
#include "test/test.h"

// Kleen | Use all four positions and 16-bit ability and item IDs. The
// popup and item owners need not be either of the current move's actors.
static void SetRoles(u32 frame)
{
    gBattlerAttacker = frame % 4;
    gBattlerTarget = (frame + 1) % 4;
    gBattleScripting.savedBattler = 0x34 ^ frame;
    gBattleScripting.battler = (frame + 2) % 4;
    gEffectBattler = (frame + 3) % 4;
    gBattlerAbility = (frame / 2) % 4;
    gPotentialItemEffectBattler = (frame / 2 + 1) % 4;
    gLastUsedAbility = ABILITY_THERMAL_EXCHANGE + frame;
    gLastUsedItem = ITEM_MIRROR_HERB + frame;
    gHitMarker = frame & 1 ? HITMARKER_SWAP_ATTACKER_TARGET : 0;
}

static void CheckRoles(u32 frame, u32 liveFlags)
{
    EXPECT_EQ(gBattlerAttacker, frame % 4);
    EXPECT_EQ(gBattlerTarget, (frame + 1) % 4);
    EXPECT_EQ(gBattleScripting.savedBattler, 0x34 ^ frame);
    EXPECT_EQ(gBattleScripting.battler, (frame + 2) % 4);
    EXPECT_EQ(gEffectBattler, (frame + 3) % 4);
    EXPECT_EQ(gBattlerAbility, (frame / 2) % 4);
    EXPECT_EQ(gPotentialItemEffectBattler, (frame / 2 + 1) % 4);
    EXPECT_EQ(gLastUsedAbility, ABILITY_THERMAL_EXCHANGE + frame);
    EXPECT_EQ(gLastUsedItem, ITEM_MIRROR_HERB + frame);
    EXPECT_EQ(gHitMarker, liveFlags | ((frame & 1) ? HITMARKER_SWAP_ATTACKER_TARGET : 0));
}

TEST("Kleen spread stack nested reactions restore every role without reviving a fainted attacker")
{
    gBattleTypeFlags = 0;
    AllocateBattleResources();
    SetRoles(0);
    gBattleMons[0].hp = 32;
    gHitMarker |= HITMARKER_IGNORE_SUBSTITUTE;
    KleenSaveBattlers();

    // A defender becomes the source of a reaction, then its item calls
    // another script. The KO and the new damage records survive both returns.
    SetRoles(1);
    gHitMarker |= HITMARKER_PASSIVE_DAMAGE;
    KleenSaveBattlers();
    SetRoles(2);
    gBattleMons[0].hp = 0;
    gHpDealt = 32;
    gBattleMoveDamage = 48;
    gHitMarker |= HITMARKER_FAINTED(0) | HITMARKER_PLAYER_FAINTED;
    KleenRestoreBattlers();
    CheckRoles(1, HITMARKER_FAINTED(0) | HITMARKER_PLAYER_FAINTED);
    gHitMarker |= HITMARKER_NO_PPDEDUCT;
    KleenRestoreBattlers();
    CheckRoles(0, HITMARKER_FAINTED(0) | HITMARKER_PLAYER_FAINTED | HITMARKER_NO_PPDEDUCT);
    EXPECT_EQ(gBattleMons[0].hp, 0);
    EXPECT_EQ(gHpDealt, 32);
    EXPECT_EQ(gBattleMoveDamage, 48);
    FreeBattleResources();
}

TEST("Kleen spread stack single-role saves nest independently and leave reaction owners alone")
{
    gBattleTypeFlags = 0;
    AllocateBattleResources();
    SetRoles(0);
    KleenSaveTarget();
    SetRoles(1);
    KleenSaveAttacker();
    SetRoles(2);
    KleenSaveBattlers();
    SetRoles(3);
    KleenSaveTarget();
    SetRoles(4);
    KleenSaveAttacker();
    SetRoles(5);

    // Restore in a different order from the interleaved calls.
    KleenRestoreTarget();
    EXPECT_EQ(gBattlerTarget, 0);
    EXPECT_EQ(gBattlerAttacker, 1);
    KleenRestoreAttacker();
    EXPECT_EQ(gBattlerAttacker, 0);
    EXPECT_EQ(gBattlerTarget, 0);
    gBattlerTarget = 2;
    gBattlerAttacker = 1;
    CheckRoles(5, 0);
    KleenRestoreBattlers();
    CheckRoles(2, 0);
    KleenRestoreAttacker();
    EXPECT_EQ(gBattlerAttacker, 1);
    EXPECT_EQ(gBattlerTarget, 3);
    KleenRestoreTarget();
    EXPECT_EQ(gBattlerAttacker, 1);
    EXPECT_EQ(gBattlerTarget, 1);
    FreeBattleResources();
}

TEST("Kleen spread stack all full saves survive multiple skipped pushes and underflow")
{
    gBattleTypeFlags = 0;
    AllocateBattleResources();
    for (u32 i = 0; i < BATTLE_SCRIPT_STACK_DEPTH + 3; i++)
    {
        SetRoles(i);
        KleenSaveBattlers();
        CheckRoles(i, 0);
    }
    for (u32 i = 0; i < 3; i++)
    {
        SetRoles(BATTLE_SCRIPT_STACK_DEPTH + 3 + i);
        KleenRestoreBattlers();
        CheckRoles(BATTLE_SCRIPT_STACK_DEPTH + 3 + i, 0);
    }
    for (u32 i = BATTLE_SCRIPT_STACK_DEPTH; i > 0; i--)
    {
        KleenRestoreBattlers();
        CheckRoles(i - 1, 0);
    }
    SetRoles(10);
    KleenRestoreBattlers();
    KleenRestoreBattlers();
    CheckRoles(10, 0);
    FreeBattleResources();
}

TEST("Kleen spread stack individual overflow counts do not pop a different stack")
{
    gBattleTypeFlags = 0;
    AllocateBattleResources();
    for (u32 i = 0; i < BATTLE_SCRIPT_STACK_DEPTH + 2; i++)
    {
        SetRoles(i);
        KleenSaveTarget();
        if (i < BATTLE_SCRIPT_STACK_DEPTH + 1) KleenSaveAttacker();
        if (i < BATTLE_SCRIPT_STACK_DEPTH) KleenSaveBattlers();
        CheckRoles(i, 0);
    }
    SetRoles(10);
    KleenRestoreTarget();
    KleenRestoreAttacker();
    CheckRoles(10, 0);
    KleenRestoreTarget();
    CheckRoles(10, 0);
    for (u32 i = BATTLE_SCRIPT_STACK_DEPTH; i > 0; i--)
    {
        SetRoles(i);
        KleenRestoreAttacker();
        EXPECT_EQ(gBattlerAttacker, (i - 1) % 4);
        EXPECT_EQ(gBattlerTarget, (i + 1) % 4);
        KleenRestoreTarget();
        EXPECT_EQ(gBattlerTarget, i % 4);
        KleenRestoreBattlers();
        CheckRoles(i - 1, 0);
    }
    SetRoles(7);
    KleenRestoreTarget();
    KleenRestoreAttacker();
    CheckRoles(7, 0);
    FreeBattleResources();
}

TEST("Kleen spread stack reset discards saved and skipped frames without changing live actors")
{
    gBattleTypeFlags = 0;
    AllocateBattleResources();
    for (u32 i = 0; i < BATTLE_SCRIPT_STACK_DEPTH + 2; i++)
    {
        SetRoles(i);
        KleenSaveBattlers();
        KleenSaveTarget();
        KleenSaveAttacker();
    }
    SetRoles(10);
    KleenResetBattlerStacks();
    CheckRoles(10, 0);
    KleenSaveBattlers();
    KleenSaveTarget();
    KleenSaveAttacker();
    SetRoles(11);
    KleenRestoreTarget();
    KleenRestoreAttacker();
    EXPECT_EQ(gBattlerTarget, 3);
    EXPECT_EQ(gBattlerAttacker, 2);
    KleenRestoreBattlers();
    CheckRoles(10, 0);
    SetRoles(12);
    KleenRestoreTarget();
    KleenRestoreAttacker();
    KleenRestoreBattlers();
    CheckRoles(12, 0);
    FreeBattleResources();
}

// Kleen | Send real call and return opcodes through the interpreter. Each
// level has a distinct return address, including the first one beyond 20.
TEST("Kleen spread stack 20 nested calls return in order and the excess call falls through")
{
    struct __attribute__((packed)) Call
    {
        u8 call;
        const u8 *dest;
        u8 ret;
    } chain[BATTLE_SCRIPT_STACK_DEPTH + 1];
    const u8 *saved = gBattlescriptCurrInstr;
    gBattleTypeFlags = 0;
    AllocateBattleResources();
    EXPECT_EQ(BATTLE_SCRIPT_STACK_DEPTH, 20);
    for (u32 i = 0; i < ARRAY_COUNT(chain); i++)
    {
        chain[i].call = 0x41; // call
        chain[i].dest = &chain[(i + 1) % ARRAY_COUNT(chain)].call;
        chain[i].ret = 0x3c; // return
    }
    gBattlescriptCurrInstr = &chain[0].call;
    for (u32 i = 0; i < BATTLE_SCRIPT_STACK_DEPTH; i++)
    {
        gBattleScriptingCommandsTable[*gBattlescriptCurrInstr]();
        EXPECT_EQ(gBattlescriptCurrInstr, &chain[i + 1].call);
        EXPECT_EQ(gBattleResources->battleScriptsStack->size, i + 1);
    }
    gBattleScriptingCommandsTable[*gBattlescriptCurrInstr]();
    EXPECT_EQ(gBattlescriptCurrInstr, &chain[BATTLE_SCRIPT_STACK_DEPTH].ret);
    EXPECT_EQ(gBattleResources->battleScriptsStack->size, BATTLE_SCRIPT_STACK_DEPTH);
    EXPECT(!BattleScriptPush(saved));
    BattleScriptPushCursor();
    BattleScriptPushCursorAndCallback(saved);
    EXPECT_EQ(gBattlescriptCurrInstr, &chain[BATTLE_SCRIPT_STACK_DEPTH].ret);
    EXPECT_EQ(gBattleResources->battleCallbackStack->size, 0);
    EXPECT_EQ(gBattleResources->battleScriptsStack->size, BATTLE_SCRIPT_STACK_DEPTH);
    for (u32 i = BATTLE_SCRIPT_STACK_DEPTH; i > 0; i--)
    {
        gBattleScriptingCommandsTable[*gBattlescriptCurrInstr]();
        EXPECT_EQ(gBattlescriptCurrInstr, &chain[i - 1].ret);
        EXPECT_EQ(gBattleResources->battleScriptsStack->size, i - 1);
    }
    gBattlescriptCurrInstr = saved;
    FreeBattleResources();
}

TEST("Kleen spread stack end3 restores 20 paired callbacks without accepting a partial push")
{
    u8 ends[BATTLE_SCRIPT_STACK_DEPTH + 1];
    const u8 *saved = gBattlescriptCurrInstr;
    void (*mainFunc)(void) = gBattleMainFunc;
    gBattleTypeFlags = 0;
    AllocateBattleResources();
    gBattleMainFunc = RunBattleScriptCommands_PopCallbacksStack;
    gBattlescriptCurrInstr = &ends[0];
    for (u32 i = 1; i <= BATTLE_SCRIPT_STACK_DEPTH; i++)
    {
        ends[i] = 0x3f; // end3
        BattleScriptPushCursorAndCallback(&ends[i]);
        EXPECT_EQ(gBattleResources->battleCallbackStack->size, i);
        EXPECT_EQ(gBattleResources->battleScriptsStack->size, i);
        EXPECT_EQ(gBattleMainFunc, RunBattleScriptCommands);
    }
    BattleScriptExecute(&ends[0]);
    EXPECT_EQ(gBattlescriptCurrInstr, &ends[BATTLE_SCRIPT_STACK_DEPTH]);
    EXPECT_EQ(gBattleMainFunc, RunBattleScriptCommands);
    EXPECT_EQ(gBattleResources->battleCallbackStack->size, BATTLE_SCRIPT_STACK_DEPTH);
    for (u32 i = BATTLE_SCRIPT_STACK_DEPTH; i > 0; i--)
    {
        gBattleScriptingCommandsTable[*gBattlescriptCurrInstr]();
        EXPECT_EQ(gBattlescriptCurrInstr, &ends[i - 1]);
        EXPECT_EQ(gBattleResources->battleCallbackStack->size, i - 1);
        EXPECT_EQ(gBattleResources->battleScriptsStack->size, i - 1);
        EXPECT_EQ(gBattleMainFunc, i == 1 ? RunBattleScriptCommands_PopCallbacksStack : RunBattleScriptCommands);
    }

    // With only callbacks full there must be no orphaned return address.
    for (u32 i = 1; i <= BATTLE_SCRIPT_STACK_DEPTH; i++)
        BattleScriptExecute(&ends[i]);
    BattleScriptPushCursorAndCallback(&ends[0]);
    EXPECT_EQ(gBattlescriptCurrInstr, &ends[BATTLE_SCRIPT_STACK_DEPTH]);
    EXPECT_EQ(gBattleResources->battleScriptsStack->size, 0);
    EXPECT_EQ(gBattleResources->battleCallbackStack->size, BATTLE_SCRIPT_STACK_DEPTH);
    gBattlescriptCurrInstr = saved;
    gBattleMainFunc = mainFunc;
    FreeBattleResources();
}

TEST("Kleen spread stack battle teardown frees pending roles, drops and target snapshots")
{
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    for (u32 battle = 0; battle < 3; battle++)
    {
        AllocateBattleResources();
        EXPECT_EQ(gBattleResources->spread.phase, 0);
        EXPECT_EQ(gBattleResources->spread.hit[3].stack.size, 0);
        EXPECT_EQ(gBattleResources->drops.reactions, 0);
        EXPECT_EQ(gBattleResources->roles.all.size, 0);
        EXPECT_EQ(gBattleResources->roles.target.skipped, 0);
        SetRoles(3);
        KleenRestoreBattlers();
        CheckRoles(3, 0);

        // End a battle before the pending reactions have been consumed.
        KleenSaveBattlers();
        for (u32 i = 0; i <= BATTLE_SCRIPT_STACK_DEPTH; i++)
            KleenSaveTarget();
        gBattleResources->spread.phase = 1;
        gBattleResources->spread.hit[3].stack.size = BATTLE_SCRIPT_STACK_DEPTH;
        gBattleResources->drops.reactions = 3;
        FreeBattleResources();
        EXPECT(gBattleResources == NULL);
    }
}

// Kleen | A C command may borrow several roles for a script which calls
// normal subroutines, explicit saves and another C-managed script in turn.
TEST("Kleen spread stack C calls restore only their own frames and preserve an actual switch")
{
    static const u8 returns[] = {0x3c, 0x3c, 0x3c, 0x3c};
    const u8 *saved = gBattlescriptCurrInstr;
    u16 move = gCurrentMove;
    u16 party = gBattlerPartyIndexes[1];
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    AllocateBattleResources();
    SetRoles(0);
    gBattlescriptCurrInstr = &returns[0];
    gCurrentMove = MOVE_CLANGING_SCALES;
    EXPECT(KleenCallWithBattlers(&returns[1]));
    SetRoles(1);
    gBattlerPartyIndexes[1] = 0;
    gCurrentMove = MOVE_TACKLE;
    EXPECT(BattleScriptPush(&returns[1]));
    gBattlescriptCurrInstr = &returns[2];
    KleenSaveBattlers();
    SetRoles(2);
    KleenRestoreBattlers();
    CheckRoles(1, 0);
    EXPECT(KleenCallWithBattlers(&returns[3]));
    SetRoles(3);
    gBattlerPartyIndexes[1] = 2;
    gCurrentMove = MOVE_NONE;
    gHitMarker |= HITMARKER_FAINTED(2);
    gBattleScriptingCommandsTable[0x3c]();
    EXPECT_EQ(gBattlescriptCurrInstr, &returns[2]);
    EXPECT_EQ(gCurrentMove, MOVE_NONE);
    EXPECT_EQ(gBattlerPartyIndexes[1], 2);
    CheckRoles(1, HITMARKER_FAINTED(2));
    SetRoles(2);
    gBattleScriptingCommandsTable[0x3c]();
    EXPECT_EQ(gBattlescriptCurrInstr, &returns[1]);
    CheckRoles(2, 0);
    EXPECT_EQ(gBattleResources->roles.all.size, 1);
    gBattleScriptingCommandsTable[0x3c]();
    CheckRoles(0, 0);
    EXPECT_EQ(gCurrentMove, MOVE_CLANGING_SCALES);
    EXPECT_EQ(gBattlescriptCurrInstr, &returns[0]);
    EXPECT_EQ(gBattleResources->roles.all.size, 0);
    EXPECT_EQ(gBattleResources->battleScriptsStack->size, 0);
    gBattlerPartyIndexes[1] = party;
    gCurrentMove = move;
    gBattlescriptCurrInstr = saved;
    FreeBattleResources();
}

TEST("Kleen spread stack C calls fill 20 levels atomically and ordinary returns reuse the slots")
{
    const u8 *saved = gBattlescriptCurrInstr;
    u8 returns[BATTLE_SCRIPT_STACK_DEPTH + 1];
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    AllocateBattleResources();
    gBattlescriptCurrInstr = &returns[0];
    for (u32 i = 0; i < BATTLE_SCRIPT_STACK_DEPTH; i++)
    {
        SetRoles(i);
        EXPECT(KleenCallWithBattlers(&returns[i + 1]));
    }
    EXPECT(!KleenCallWithBattlers(saved));
    EXPECT_EQ(gBattlescriptCurrInstr, &returns[BATTLE_SCRIPT_STACK_DEPTH]);
    EXPECT_EQ(gBattleResources->roles.all.skipped, 0);
    for (u32 i = BATTLE_SCRIPT_STACK_DEPTH; i > 0; i--)
    {
        SetRoles(i);
        BattleScriptPop();
        EXPECT_EQ(gBattlescriptCurrInstr, &returns[i - 1]);
        CheckRoles(i - 1, 0);
    }
    // A full role stack must leave the empty script stack unchanged.
    for (u32 i = 0; i < BATTLE_SCRIPT_STACK_DEPTH; i++)
        KleenSaveBattlers();
    EXPECT(!KleenCallWithBattlers(saved));
    EXPECT_EQ(gBattleResources->battleScriptsStack->size, 0);
    KleenResetBattlerStacks();
    // An ordinary call above a manual save must not pop that frame.
    SetRoles(1);
    KleenSaveBattlers();
    SetRoles(2);
    for (u32 i = 0; i < BATTLE_SCRIPT_STACK_DEPTH; i++)
        EXPECT(BattleScriptPush(&returns[i]));
    EXPECT(!KleenCallWithBattlers(saved));
    EXPECT_EQ(gBattleResources->roles.all.size, 1);
    for (u32 i = 0; i < BATTLE_SCRIPT_STACK_DEPTH; i++)
        BattleScriptPop();
    CheckRoles(2, 0);
    KleenRestoreBattlers();
    CheckRoles(1, 0);
    gBattlescriptCurrInstr = saved;
    FreeBattleResources();
}

// Kleen | A blocked stat change must resume at its encoded failure branch.
// The outer C script still owns its popup, item and move after that return.
TEST("Kleen spread stack statbuffchange preserves its caller even if either stack is full")
{
    enum { ROOM, FULL_SCRIPT, FULL_ROLES };
    static const u8 returns[] = {0x3c, 0x3c};
    static const struct __attribute__((packed))
    {
        u8 opcode;
        u16 flags;
        const u8 *failure;
    } cmd = {0x89, STAT_CHANGE_ALLOW_PTR | STAT_CHANGE_NOT_PROTECT_AFFECTED, &returns[1]};
    const u8 *saved = gBattlescriptCurrInstr;
    u16 move = gCurrentMove;
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    gBattlersCount = 4;
    AllocateBattleResources();
    for (u32 i = 0; i < gBattlersCount; ++i)
    {
        gBattlerPositions[i] = i;
        gBattlerPartyIndexes[i] = i / 2;
        gBattleMons[i] = (struct BattlePokemon){.hp = 100, .maxHP = 100};
        gStatuses3[i] = 0;
    }
    gSideTimers[B_SIDE_PLAYER].mistTimer = 0;
    for (u32 mirror = 0; mirror <= 1; ++mirror)
    for (u32 mode = ROOM; mode <= FULL_ROLES; ++mode)
    {
        SetRoles(2);
        gCurrentMove = MOVE_TACKLE;
        gBattlescriptCurrInstr = &returns[0];
        EXPECT(KleenCallWithBattlers(&cmd.opcode));
        for (u32 i = 1; i < BATTLE_SCRIPT_STACK_DEPTH; ++i)
        {
            if (mode == FULL_SCRIPT) EXPECT(BattleScriptPush(&returns[1]));
            if (mode == FULL_ROLES) KleenSaveBattlers();
        }
        SetRoles(1); // Attacker 1, target 2, previous popup owner 0, item owner 1.
        gCurrentMove = MOVE_SCREECH;
        gBattleMons[2].ability = mirror ? ABILITY_MIRROR_ARMOR : ABILITY_CLEAR_BODY;
        gBattleMons[2].statStages[STAT_DEF] = DEFAULT_STAT_STAGE;
        gSpecialStatuses[2].statLowered = FALSE;
        SET_STATCHANGER(STAT_DEF, 2, TRUE);
        gBattleScriptingCommandsTable[*gBattlescriptCurrInstr]();
        EXPECT_EQ(gBattleMons[2].statStages[STAT_DEF], DEFAULT_STAT_STAGE);
        if (mode == ROOM)
        {
            EXPECT_EQ(gBattlescriptCurrInstr, mirror ? BattleScript_MirrorArmorReflect : BattleScript_AbilityNoStatLoss);
            EXPECT_EQ(gBattlerAbility, 2);
            EXPECT_EQ(gLastUsedAbility, gBattleMons[2].ability);
            SetRoles(3);
            gCurrentMove = MOVE_NONE;
            gBattleScriptingCommandsTable[0x3c]();
        }
        EXPECT_EQ(gBattlescriptCurrInstr, cmd.failure);
        EXPECT_EQ(gCurrentMove, MOVE_SCREECH);
        CheckRoles(1, 0);
        EXPECT_EQ(gBattleResources->battleScriptsStack->size, mode == FULL_SCRIPT ? BATTLE_SCRIPT_STACK_DEPTH : 1);
        EXPECT_EQ(gBattleResources->roles.all.size, mode == FULL_ROLES ? BATTLE_SCRIPT_STACK_DEPTH : 1);
        EXPECT_EQ(gBattleResources->roles.all.skipped, 0);
        for (u32 i = 1; i < BATTLE_SCRIPT_STACK_DEPTH; ++i)
        {
            if (mode == FULL_SCRIPT) BattleScriptPop();
            if (mode == FULL_ROLES) KleenRestoreBattlers();
        }
        gBattleScriptingCommandsTable[*gBattlescriptCurrInstr]();
        EXPECT_EQ(gBattlescriptCurrInstr, &returns[0]);
        EXPECT_EQ(gCurrentMove, MOVE_TACKLE);
        CheckRoles(2, 0);
        EXPECT_EQ(gBattleResources->roles.all.size, 0);
        EXPECT_EQ(gBattleResources->battleScriptsStack->size, 0);
    }
    gCurrentMove = move;
    gBattlescriptCurrInstr = saved;
    FreeBattleResources();
}

// Kleen | The battler being inspected can differ from the iterator in
// the caller. A holder that endured at 1 HP has no numerical loss, so
// its own bit is the only evidence available to switching items.
TEST("Kleen spread stack an Endure hit belongs only to the requested slot")
{
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    AllocateBattleResources();
    for (u32 battler = 0; battler < MAX_BATTLERS_COUNT; battler++)
    {
        gSpecialStatuses[battler].physicalDmg = 0;
        gSpecialStatuses[battler].specialDmg = 0;
    }
    for (u32 battler = 0; battler < MAX_BATTLERS_COUNT; battler++)
    {
        gBattleStruct->enduredDamage = gBitTable[battler];
        for (u32 holder = 0; holder < MAX_BATTLERS_COUNT; holder++)
            EXPECT_EQ(!!BATTLER_TURN_DAMAGED(holder), holder == battler);
    }
    FreeBattleResources();
}
