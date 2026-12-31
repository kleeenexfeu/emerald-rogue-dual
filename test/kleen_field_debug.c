#include "global.h"
#include "debug_scroll.h"
#include "test/test.h"

#if DEBUG_OVERWORLD_MENU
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
