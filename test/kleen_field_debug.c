#include "global.h"
#include "characters.h"
#include "constants/flags.h"
#include "constants/moves.h"
#include "debug_scroll.h"
#include "event_data.h"
#include "item.h"
#include "test/test.h"

#if DEBUG_OVERWORLD_MENU
TEST("Debug item pickers reject empty records and render normal and dynamic names safely")
{
    u8 text[ITEM_NAME_LENGTH + 8];
    bool8 wasRunning = FlagGet(FLAG_ROGUE_RUN_ACTIVE);
    u16 original = gRogueRun.dynamicTRMoves[1];
    EXPECT(DebugCanSelectItem(ITEM_POKE_BALL));
    EXPECT(DebugCanSelectItem(ITEM_TM01));
    // The test runner can inherit a live run with an unassigned TR.
    // Cover both states explicitly and put the original assignment back.
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    gRogueRun.dynamicTRMoves[1] = MOVE_NONE;
    EXPECT(!DebugCanSelectItem(ITEM_TR01 + 1));
    gRogueRun.dynamicTRMoves[1] = MOVE_THUNDERBOLT;
    EXPECT(DebugCanSelectItem(ITEM_TR01 + 1));
    EXPECT(!DebugCanSelectItem(ITEM_RESERVED_1));
    EXPECT(!DebugCanSelectItem(ITEM_RESERVED_3));
    EXPECT(!DebugCanSelectItem(ITEMS_COUNT));
    // A TR borrows its name from a move. Its own unpopulated item
    // record cannot be used to distinguish it from a reserved ID.
    for (u16 id = 1; id < ITEMS_COUNT; ++id)
    {
        if (DebugCanSelectItem(id))
        {
            u8 i = 0;
            memset(text, 0, sizeof(text));
            const u8 *name = DebugItemLabel(id, text);
            while (i < ITEM_NAME_LENGTH + 4 && name[i] != EOS)
                ++i;
            EXPECT(i > 0 && i < ITEM_NAME_LENGTH + 4);
        }
    }
    gRogueRun.dynamicTRMoves[1] = original;
    if (!wasRunning)
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
}

TEST("Debug digit cursor follows the D-pad and stops at both ends")
{
    for (u8 width = 1; width <= 5; ++width)
    {
        u8 place = 0;
        for (u8 step = 1; step < width; ++step)
        {
            place = DebugMoveDigit(place, width, DPAD_LEFT);
            EXPECT_EQ(place, step);
            EXPECT_EQ(DebugMoveDigit(place, width, DPAD_RIGHT | DPAD_LEFT), place);
        }
        EXPECT_EQ(DebugMoveDigit(place, width, DPAD_LEFT), width - 1);
        while (place != 0)
        {
            u8 next = DebugMoveDigit(place, width, DPAD_RIGHT);
            EXPECT_EQ(next, place - 1);
            --place;
        }
        EXPECT_EQ(DebugMoveDigit(place, width, DPAD_RIGHT), 0);
    }
}

TEST("Debug held arrows accelerate in the chosen place and stop on a field change")
{
    s16 repeat = 0;
    s32 delta = 0;
    EXPECT_EQ(DebugScrollStep(&repeat, DPAD_UP, DPAD_UP, 65535, 100), 100);
    for (u16 i = 1; i < 14; i++)
        delta += DebugScrollStep(&repeat, 0, DPAD_UP, 65535, 100);
    EXPECT_EQ(delta, 0);
    EXPECT_EQ(DebugScrollStep(&repeat, 0, DPAD_UP, 65535, 100), 100);
    for (u16 i = 15; i < 600; i++)
    {
        s32 step = DebugScrollStep(&repeat, 0, DPAD_UP, 65535, 100);
        delta = max(delta, step);
    }
    EXPECT_EQ(delta, 2000);
    EXPECT_EQ(DebugScrollStep(&repeat, DPAD_RIGHT, DPAD_UP | DPAD_RIGHT, 65535, 100), 0);
    EXPECT_EQ(DebugScrollStep(&repeat, 0, DPAD_UP, 65535, 1000), 0);
    EXPECT_EQ(DebugScrollStep(&repeat, DPAD_DOWN, DPAD_DOWN, 65535, 1000), -1000);
    repeat = -122;
    EXPECT_EQ(DebugScrollStep(&repeat, 0, DPAD_DOWN, 65535, 10000), -10000);
    EXPECT_EQ(DebugScrollStep(&repeat, 0, 0, 65535, 10000), 0);
    EXPECT_EQ(repeat, 0);
    repeat = 122;
    EXPECT_EQ(DebugScrollStep(&repeat, 0, DPAD_UP, 8, 1), 1);
}
#endif
