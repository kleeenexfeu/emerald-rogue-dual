#include "global.h"
#include "test/test.h"
#include "bg.h"
#include "util.h"
#include "dma3.h"
#include "menu.h"
#include "money.h"
#include "sprite.h"
#include "text.h"
#include "window.h"

// Kleen: drain the same requests that VBlank handles. Checking only the  [VENDING_BALANCE]
// window in EWRAM misses stale map entries still visible on the screen.
static void FlushMoneyDisplay(void)
{
    DoScheduledBgTilemapCopiesToVram();
    while (CheckForSpaceForDma3Request(-1) != 0)
        ProcessDma3Requests();
}

static void SetupMoneyDisplay(void)
{
    const struct BgTemplate bg = { .bg = 0, .mapBaseIndex = 31 };
    ResetSpriteData();
    FreeAllSpritePalettes();
    ClearDma3Requests();
    ResetBgsAndClearDma3BusyFlags(0);
    InitBgsFromTemplates(0, &bg, 1);
    InitStandardTextBoxWindows();
    SetDefaultFontsPointer();
}

TEST("Kleen vending machine removes the balance and border before the reward reuses the window")  /* VENDING_BALANCE */
{
    volatile u16 *map = (volatile u16 *)BG_SCREEN_ADDR(31);
    u32 x, y;
    u8 next, label;
    const struct WindowTemplate reward = { .bg = 0, .width = 2, .height = 2, .baseBlock = 8 };
    SetupMoneyDisplay();
    DrawMoneyBox(1000, 0, 0);
    FlushMoneyDisplay();
    EXPECT_NE(map[0], 0);
    EXPECT_NE(map[33] & 0x3FF, 0);
    ChangeAmountInMoneyBox(0);
    FlushMoneyDisplay();
    HideMoneyBox();
    next = AddWindow(&reward);
    EXPECT_EQ(next, 1);
    FillWindowPixelBuffer(next, PIXEL_FILL(7));
    CopyWindowToVram(next, COPYWIN_GFX);
    FlushMoneyDisplay();
    // Kleen: the high palette bits may remain on transparent tile zero.
    for (y = 0; y < 4; ++y)
        for (x = 0; x < 12; ++x)
            EXPECT_EQ(map[y * 32 + x] & 0x3FF, 0);
    // The vending script also reaches the common close after giving the  [VENDING_BALANCE]
    // item. Neither a late update nor that close may touch the new owners.
    label = CreateInvisibleSpriteWithCallback(SpriteCallbackDummy);
    EXPECT(label < MAX_SPRITES);
    ChangeAmountInMoneyBox(1234);
    HideMoneyBox();
    EXPECT(gSprites[label].inUse);
    EXPECT(gWindows[next].tileData != NULL);
    EXPECT_EQ(gWindows[next].tileData[0], PIXEL_FILL(7));
    RemoveWindow(next);
    FreeAllWindowBuffers();
    ResetSpriteData();
}

TEST("Kleen vending updates match fresh balances even when the digit count drops")  /* VENDING_BALANCE */
{
    u32 i;
    const u32 before[] = {1000, 10000, 100000, 999999};
    u16 snapshot[20 * TILE_SIZE_4BPP / 2];
    SetupMoneyDisplay();
    for (i = 0; i < ARRAY_COUNT(before); ++i)
    {
        DrawMoneyBox(before[i], 0, 0);
        FlushMoneyDisplay();
        ChangeAmountInMoneyBox(before[i] - 1000);
        FlushMoneyDisplay();
        CpuCopy16((const void *)(BG_VRAM + 8 * TILE_SIZE_4BPP), snapshot, sizeof(snapshot));
        HideMoneyBox();
        FlushMoneyDisplay();
        DrawMoneyBox(before[i] - 1000, 0, 0);
        FlushMoneyDisplay();
        EXPECT_EQ(memcmp(snapshot, (const void *)(BG_VRAM + 8 * TILE_SIZE_4BPP), sizeof(snapshot)), 0);
        HideMoneyBox();
        FlushMoneyDisplay();
    }
    FreeAllWindowBuffers();
    ResetSpriteData();
}

TEST("Kleen vending with no free sprite slot leaves the balance readable and all sprites intact")  /* VENDING_BALANCE */
{
    u32 i;
    SetupMoneyDisplay();
    for (i = 0; i < MAX_SPRITES; ++i)
        EXPECT(CreateInvisibleSpriteWithCallback(SpriteCallbackDummy) < MAX_SPRITES);
    DrawMoneyBox(2000, 0, 0);
    FlushMoneyDisplay();
    EXPECT_NE(((volatile u16 *)BG_SCREEN_ADDR(31))[33] & 0x3FF, 0);
    HideMoneyBox();
    FlushMoneyDisplay();
    EXPECT_EQ(((volatile u16 *)BG_SCREEN_ADDR(31))[33] & 0x3FF, 0);
    for (i = 0; i < MAX_SPRITES; ++i)
        EXPECT(gSprites[i].inUse);
    FreeAllWindowBuffers();
    ResetSpriteData();
}
