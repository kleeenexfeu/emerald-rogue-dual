#include "global.h"
#include "test/test.h"
#include "task.h"

#if DEBUG_POKEMON_MENU
bool32 Debug_TestSpriteViewer(void);

TEST("Kleen sprite viewer handles L=A, immediate intro replay and edited shadows")
{
    u8 before = GetTaskCount();
    EXPECT(before < NUM_TASKS);
    EXPECT(Debug_TestSpriteViewer());
    EXPECT_EQ(GetTaskCount(), before);
}
#endif
