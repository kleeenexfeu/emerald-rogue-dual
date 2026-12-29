#include "global.h"
#include "test/test.h"
#include "battle.h"
#include "battle_anim.h"
#include "main.h"
#include "scanline_effect.h"
#include "task.h"

extern void AnimTask_ExtrasensoryDistortion(u8 taskId);

// Kleen | A horizontal offset of zero on even a few rows can send a strip
// of the target to the left edge. Exercise both layers and both DMA buffers.
static void CheckDistortion(u32 target, s16 center, u32 stage)
{
    u32 row, buffer, tick;
    bool32 bg1 = target == B_POSITION_OPPONENT_LEFT || target == B_POSITION_PLAYER_RIGHT;
    u16 base = bg1 ? gBattle_BG1_X : gBattle_BG2_X;
    u8 task = CreateTask(AnimTask_ExtrasensoryDistortion, 5);

    ScanlineEffect_Clear();
    gBattleAnimTarget = target;
    gBattlerPositions[target] = target;
    gBattlerSpriteIds[target] = 0;
    gSprites[0].y = center - 5;
    gSprites[0].y2 = 5;
    gBattleAnimArgs[0] = stage;
    gAnimVisualTaskCount = 1;
    AnimTask_ExtrasensoryDistortion(task);
    EXPECT(gScanlineEffect.dmaDest == (bg1 ? &REG_BG1HOFS : &REG_BG2HOFS));
    for (buffer = 0; buffer < 2; buffer++)
    {
        bool32 distorted = FALSE;
        gScanlineEffect.srcBuffer = buffer;
        gTasks[task].func(task);
        for (row = 0; row < DISPLAY_HEIGHT; row++)
        {
            s16 offset = gScanlineEffectRegBuffers[buffer][row] - base;
            if ((s32)row < center - MON_PIC_HEIGHT / 2 || (s32)row >= center + MON_PIC_HEIGHT / 2)
                EXPECT_EQ(offset, 0);
            EXPECT(offset >= -19 && offset <= 19);
            if (offset != 0)
                distorted = TRUE;
            if (buffer == 0)
                EXPECT_EQ(gScanlineEffectRegBuffers[1][row], base);
        }
        EXPECT(distorted);
    }
    for (tick = 2; tick < 26; tick++)
        gTasks[task].func(task);
    EXPECT_EQ(gScanlineEffect.state, 3);
    EXPECT_EQ(gAnimVisualTaskCount, 0);
    ScanlineEffect_Clear();
}

TEST("Kleen Extrasensory and Mystical Power keep all three waves on the target layer")
{
    static const s16 centers[] = {96, 40, 140, 20};
    bool32 inBattle = gMain.inBattle;
    u32 target, stage;

    gMain.inBattle = TRUE;
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    gBattlersCount = 4;
    gBattle_BG1_X = -144;
    gBattle_BG2_X = -16;
    for (target = 0; target < MAX_BATTLERS_COUNT; target++)
        for (stage = 0; stage < 3; stage++)
            CheckDistortion(target, centers[target], stage);
    gMain.inBattle = inBattle;
}
