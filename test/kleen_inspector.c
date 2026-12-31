#include "global.h"
#include "config/debug.h"
#if TESTING && DEBUG_BATTLE_MENU
#include "test/battle.h"
#include "battle_debug.h"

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
#endif
