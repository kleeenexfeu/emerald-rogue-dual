#include "global.h"
#include "config/debug.h"
#if TESTING && DEBUG_BATTLE_MENU
#include "test/battle.h"
#include "battle_debug.h"
#include "malloc.h"

TEST("Kleen debug inspector visits allies first and skips absent, fainted and invalid slots")
{
    gBattlersCount = 4;
    gAbsentBattlerFlags = 0;
    for (u32 i = 0; i < MAX_BATTLERS_COUNT; i++)
    {
        gBattlerPositions[i] = i;
        gBattlerPartyIndexes[i] = i;
        gBattleMons[i].hp = 10;
    }
    EXPECT_EQ(Debug_TestInspectorNext(0, TRUE), 2);
    EXPECT_EQ(Debug_TestInspectorNext(2, TRUE), 1);
    EXPECT_EQ(Debug_TestInspectorNext(0, FALSE), 3);
    gAbsentBattlerFlags = 1u << 2;
    gBattleMons[3].hp = 0;
    EXPECT_EQ(Debug_TestInspectorNext(0, TRUE), 1);
    gBattlerPartyIndexes[1] = PARTY_SIZE;
    EXPECT_EQ(Debug_TestInspectorNext(0, TRUE), 0);
    gBattleMons[0].hp = 0;
    EXPECT_EQ(Debug_TestInspectorNext(0, FALSE), MAX_BATTLERS_COUNT);
}

TEST("Kleen debug inspector edits only the live innate, preserves digits and cancels held input")
{
    struct Pokemon before = gPlayerParty[0];
    gBattlersCount = 2;
    gBattlerPositions[0] = 0;
    gBattlerPartyIndexes[0] = 0;
    gAbsentBattlerFlags = 0;
    gBattleMons[0] = (struct BattlePokemon){.hp = 20, .ability = ABILITY_OVERGROW};
    EXPECT_EQ(Debug_TestInspectorInnate(0, 1, FALSE), 1);
    EXPECT_EQ(Debug_TestInspectorInnate(1, 1, FALSE), 10);
    EXPECT_EQ(Debug_TestInspectorInnate(2, 1, FALSE), 100);
    EXPECT(Debug_TestInspectorInnate(0, 90, FALSE) > 40);
    EXPECT_EQ(gBattleMons[0].innate, ABILITY_NONE);
    gBattleMons[0].innate = ABILITY_TRACE - 1;
    EXPECT_EQ(Debug_TestInspectorInnate(0, 1, TRUE), ABILITY_ILLUMINATE);
    EXPECT_EQ(gBattleMons[0].innate, ABILITY_ILLUMINATE);
    gBattleMons[0].innate = ABILITY_NONE;
    EXPECT_EQ(Debug_TestInspectorInnate(1, 1, TRUE), 10);
    EXPECT_EQ(gBattleMons[0].innate, 10);
    EXPECT_EQ(gBattleMons[0].ability, ABILITY_OVERGROW);
    EXPECT_EQ(memcmp(&before, &gPlayerParty[0], sizeof(before)), 0);
}

TEST("Kleen debug inspector selects place values left and right without wrapping or carrying a held direction")
{
    const u16 ascending[] = {DPAD_UP, DPAD_LEFT, DPAD_UP, DPAD_LEFT, DPAD_UP, DPAD_LEFT, DPAD_UP};
    const u16 descending[] = {DPAD_LEFT, DPAD_LEFT, DPAD_LEFT, DPAD_RIGHT, DPAD_UP, DPAD_RIGHT, DPAD_UP};
    const u16 leftEdge[] = {DPAD_LEFT, DPAD_LEFT, DPAD_LEFT, DPAD_LEFT, DPAD_UP};
    const u16 rightEdge[] = {DPAD_RIGHT, DPAD_UP};
    const u16 both[] = {DPAD_LEFT, DPAD_LEFT | DPAD_RIGHT, DPAD_UP};
    const u16 heldOnEntry[] = {A_BUTTON | DPAD_LEFT, DPAD_LEFT, DPAD_UP};
    const u16 released[] = {A_BUTTON | DPAD_LEFT, DPAD_LEFT, 0, DPAD_LEFT, DPAD_UP};
    const u16 shoulders[] = {DPAD_LEFT, L_BUTTON, START_BUTTON, R_BUTTON, DPAD_UP};
    EXPECT_EQ(Debug_TestInspectorDigits(ascending, ARRAY_COUNT(ascending)), 1111);
    EXPECT_EQ(Debug_TestInspectorDigits(descending, ARRAY_COUNT(descending)), 110);
    EXPECT_EQ(Debug_TestInspectorDigits(leftEdge, ARRAY_COUNT(leftEdge)), 1000);
    EXPECT_EQ(Debug_TestInspectorDigits(rightEdge, ARRAY_COUNT(rightEdge)), 1);
    EXPECT_EQ(Debug_TestInspectorDigits(both, ARRAY_COUNT(both)), 10);
    EXPECT_EQ(Debug_TestInspectorDigits(heldOnEntry, ARRAY_COUNT(heldOnEntry)), 1);
    EXPECT_EQ(Debug_TestInspectorDigits(released, ARRAY_COUNT(released)), 10);
    EXPECT_EQ(Debug_TestInspectorDigits(shoulders, ARRAY_COUNT(shoulders)), 10);
}

TEST("Kleen debug inspector refuses reserved held items and can clear an existing item")
{
    // Isolate live edits from party synchronization for this input test.
    gBattlersCount = 0;
    gBattleMons[0].item = ITEM_LEFTOVERS;
    EXPECT(!Debug_TestInspectorItem(ITEM_RESERVED_1));
    EXPECT(!Debug_TestInspectorItem(ITEM_RESERVED_2));
    EXPECT_EQ(gBattleMons[0].item, ITEM_LEFTOVERS);
    EXPECT(Debug_TestInspectorItem(ITEM_NONE));
    EXPECT_EQ(gBattleMons[0].item, ITEM_NONE);
    EXPECT(Debug_TestInspectorItem(ITEM_LEFTOVERS));
    EXPECT_EQ(gBattleMons[0].item, ITEM_LEFTOVERS);
}

TEST("Kleen debug inspector keeps moves reachable and clears stale move locks")
{
    struct BattleStruct *old = gBattleStruct;
    gBattleStruct = AllocZeroed(sizeof(*gBattleStruct));
    EXPECT(gBattleStruct != NULL);
    gBattleStruct->skyDropTargets[0] = 0xFF;
    gBattlersCount = 2;
    gAbsentBattlerFlags = 0;
    gBattlerPositions[0] = 0;
    gBattlerPositions[1] = 1;
    gBattlerPartyIndexes[0] = 0;
    gBattleMons[1].hp = 20;
    gStatuses3[0] = gStatuses4[1] = 0;
    gChosenActionByBattler[0] = B_ACTION_NONE;
    gDisableStructs[0] = (struct DisableStruct){0};
    // Transformed moves recalculate their live PP without writing the party.
    gBattleMons[0] = (struct BattlePokemon){.hp = 20, .status2 = STATUS2_TRANSFORMED, .moves = {MOVE_SURF, MOVE_TACKLE}};
    EXPECT(!Debug_TestInspectorApply(0, DEBUG_INSPECT_MOVES, 0, MOVE_NONE));
    EXPECT(!Debug_TestInspectorApply(0, DEBUG_INSPECT_MOVES, 4, MOVE_NONE));
    EXPECT(!Debug_TestInspectorApply(0, DEBUG_INSPECT_MOVES, 3, MOVE_BIDE));
    EXPECT(!Debug_TestInspectorApply(0, DEBUG_INSPECT_MOVES, 2, FIRST_Z_MOVE));
    EXPECT(!Debug_TestInspectorApply(0, DEBUG_INSPECT_MOVES, 2, FIRST_MAX_MOVE));
    EXPECT(!Debug_TestInspectorApply(0, DEBUG_INSPECT_STATUS2, 5, 1));
    EXPECT(!Debug_TestInspectorApply(0, DEBUG_INSPECT_STATUS2, 3, 2));
    EXPECT(Debug_TestInspectorApply(0, DEBUG_INSPECT_MOVES, 2, MOVE_BIDE));
    EXPECT(gBattleMons[0].pp[2] != 0);
    EXPECT(Debug_TestInspectorApply(0, DEBUG_INSPECT_STATUS2, 3, 2));
    EXPECT(gLockedMoves[0] == MOVE_BIDE && gBattleStruct->chosenMovePositions[0] == 2);
    EXPECT(!Debug_TestInspectorApply(0, DEBUG_INSPECT_MOVES, 2, MOVE_NONE));
    EXPECT(Debug_TestInspectorApply(0, DEBUG_INSPECT_STATUS2, 3, 0));
    EXPECT(gLockedMoves[0] == MOVE_NONE && gBattleMons[0].status2 == STATUS2_TRANSFORMED);
    gChosenActionByBattler[0] = B_ACTION_USE_MOVE;
    EXPECT(!Debug_TestInspectorApply(0, DEBUG_INSPECT_MOVES, 2, MOVE_NONE));
    gChosenActionByBattler[0] = B_ACTION_NONE;
    gMoveSelectionCursor[0] = 2;
    gBattleStruct->choicedMove[0] = MOVE_BIDE;
    gDisableStructs[0] = (struct DisableStruct){.disabledMove = MOVE_BIDE, .disableTimer = 2,
        .encoredMove = MOVE_BIDE, .encoredMovePos = 2, .encoreTimer = 1};
    EXPECT(Debug_TestInspectorApply(0, DEBUG_INSPECT_MOVES, 2, MOVE_NONE));
    EXPECT(!gBattleMons[0].pp[2] && !gMoveSelectionCursor[0] && !gBattleStruct->choicedMove[0]);
    EXPECT(!gDisableStructs[0].disableTimer && !gDisableStructs[0].encoreTimer);
    Free(gBattleStruct);
    gBattleStruct = old;
}

TEST("Kleen debug inspector starts status timers and attributes hazards to an active foe")
{
    gBattlersCount = 4;
    gAbsentBattlerFlags = 1u << 1;
    for (u32 i = 0; i < MAX_BATTLERS_COUNT; i++)
    {
        gBattlerPositions[i] = i;
        gBattleMons[i] = (struct BattlePokemon){.hp = 10};
        gStatuses3[i] = gStatuses4[i] = 0;
    }
    gDisableStructs[0] = (struct DisableStruct){0};
    gSideTimers[0] = (struct SideTimer){0};
    gSideStatuses[0] = 0;
    EXPECT(Debug_TestInspectorApply(0, DEBUG_INSPECT_TEAM, 10, 1));
    EXPECT(gSideTimers[0].stickyWebBattlerId == 3 && gSideTimers[0].stickyWebBattlerSide == B_SIDE_OPPONENT);
    EXPECT(Debug_TestInspectorApply(0, DEBUG_INSPECT_TEAM, 10, 0));
    EXPECT(gSideTimers[0].stickyWebBattlerId == 0xFF && gSideTimers[0].stickyWebBattlerSide == 0xFF);
    gStatuses4[3] = STATUS4_COMMANDING;
    EXPECT(!Debug_TestInspectorApply(0, DEBUG_INSPECT_STATUS2, 11, 1));
    gStatuses4[3] = 0;
    EXPECT(Debug_TestInspectorApply(0, DEBUG_INSPECT_STATUS2, 11, 1));
    EXPECT(gDisableStructs[0].battlerPreventingEscape == 3);
    EXPECT(Debug_TestInspectorApply(0, DEBUG_INSPECT_STATUS3, 0, 1));
    EXPECT(gDisableStructs[0].battlerWithSureHit == 3);
    EXPECT(Debug_TestInspectorApply(0, DEBUG_INSPECT_STATUS3, 2, 1));
    EXPECT(gDisableStructs[0].chargeTimer == 1);
    EXPECT(Debug_TestInspectorApply(0, DEBUG_INSPECT_STATUS3, 2, 0));
    EXPECT(!gDisableStructs[0].chargeTimer);
}
#endif
