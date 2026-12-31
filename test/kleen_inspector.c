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
#endif
