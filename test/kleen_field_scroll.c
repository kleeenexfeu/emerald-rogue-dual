#include "global.h"
#include "test/test.h"
#include "bg.h"
#include "dma3.h"
#include "field_camera.h"
#include "fieldmap.h"
#include "malloc.h"
#include "menu.h"
#include "overworld.h"
#include "constants/layouts.h"

static void FlushScroll(void)
{
    DoScheduledBgTilemapCopiesToVram();
    while (CheckForSpaceForDma3Request(-1) != 0)
        ProcessDma3Requests();
}

// Kleen | Mark every VRAM entry before a step. An unnecessary full
// transfer would erase the marks outside the newly drawn strip.
static void CheckCameraStep(s32 dx, s32 dy, s32 firstRow)
{
    u32 bg, i;
    for (bg = 1; bg <= 3; ++bg)
        CpuFill16(0x5AAA, (void *)BG_SCREEN_ADDR(30 - bg), BG_SCREEN_SIZE);
    gFieldCamera.movementSpeedX = dx * 16;
    gFieldCamera.movementSpeedY = dy * 16;
    CameraUpdate();
    FlushScroll();
    for (bg = 1; bg <= 3; ++bg)
    {
        const u16 *buffer = GetBgTilemapBuffer(bg);
        const volatile u16 *map = (const volatile u16 *)BG_SCREEN_ADDR(30 - bg);
        for (i = 0; i < 32 * 32; ++i)
        {
            bool32 copied = firstRow < 0 || (u32)(i / 32 - firstRow) < 2;
            EXPECT_EQ(map[i], copied ? buffer[i] : 0x5AAA);
        }
    }
}

TEST("Kleen overworld field scroll copies only the entering rows across wrap and all layers for columns")
{
    static const struct BgTemplate bgs[] = {
        { .bg = 1, .mapBaseIndex = 29 },
        { .bg = 2, .mapBaseIndex = 28 },
        { .bg = 3, .mapBaseIndex = 27 },
    };
    ClearDma3Requests();
    ClearScheduledBgCopiesToVram();
    ResetBgsAndClearDma3BusyFlags(0);
    InitBgsFromTemplates(0, bgs, ARRAY_COUNT(bgs));
    ResetCameraUpdateInfo();
    ResetFieldCamera();
    memset(gObjectEvents, 0, sizeof(gObjectEvents));
    gMapHeader = (struct MapHeader){ .mapLayout = GetMapLayout(LAYOUT_ROGUE_ROUTE_SINNOH_212) };
    gBackupMapLayout = (struct BackupMapLayout){ .width = 28, .height = 28, .map = sBackupMapData };
    CpuFill16(0x3001, sBackupMapData, 28 * 28 * sizeof(u16));
    gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->pos.y = 4;
    SetBgTilemapBuffer(1, gOverworldTilemapBuffer_Bg1 = AllocZeroed(BG_SCREEN_SIZE));
    SetBgTilemapBuffer(2, gOverworldTilemapBuffer_Bg2 = AllocZeroed(BG_SCREEN_SIZE));
    SetBgTilemapBuffer(3, gOverworldTilemapBuffer_Bg3 = AllocZeroed(BG_SCREEN_SIZE));
    CheckCameraStep(0, 1, 30);
    CheckCameraStep(0, 1, 0);
    CheckCameraStep(0, -1, 2);
    CheckCameraStep(1, 0, -1);
    CheckCameraStep(-1, -1, -1);
    DrawWholeMapView();
    CheckCameraStep(0, 1, -1);
    UnsetBgTilemapBuffer(1);
    UnsetBgTilemapBuffer(2);
    UnsetBgTilemapBuffer(3);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg2);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg3);
    ResetCameraUpdateInfo();
    ResetFieldCamera();
    gTotalCameraPixelOffsetX = gTotalCameraPixelOffsetY = 0;
    gMapHeader = (struct MapHeader){0};
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen overworld field scroll coalesces same rows and preserves full copies and other background layouts")
{
    struct BgTemplate bg = { .bg = 2, .mapBaseIndex = 28 };
    volatile u16 *map = (volatile u16 *)BG_SCREEN_ADDR(28);
    u16 *buffer = AllocZeroed(2 * BG_SCREEN_SIZE);
    ClearDma3Requests();
    ClearScheduledBgCopiesToVram();
    ResetBgsAndClearDma3BusyFlags(0);
    InitBgsFromTemplates(0, &bg, 1);
    SetBgTilemapBuffer(2, buffer);
    map[0] = 77;
    ScheduleBgTilemapRowPairToVram(2, 4);
    ScheduleBgTilemapRowPairToVram(2, 4);
    FlushScroll();
    EXPECT_EQ(map[0], 77);
    ScheduleBgTilemapRowPairToVram(2, 4);
    ScheduleBgTilemapRowPairToVram(2, 8);
    FlushScroll();
    EXPECT_EQ(map[0], 0);
    buffer[0] = 9;
    ScheduleBgTilemapRowPairToVram(2, 6);
    ScheduleBgCopyTilemapToVram(2);
    FlushScroll();
    EXPECT_EQ(map[0], 9);
    bg.screenSize = 1;
    InitBgsFromTemplates(0, &bg, 1);
    SetBgTilemapBuffer(2, buffer);
    map[2047] = 77;
    ScheduleBgTilemapRowPairToVram(2, 0);
    FlushScroll();
    EXPECT_EQ(map[2047], 0);
    bg.screenSize = 0;
    InitBgsFromTemplates(1, &bg, 1);
    SetBgTilemapBuffer(2, buffer);
    map[127] = map[128] = 77;
    ScheduleBgTilemapRowPairToVram(2, 0);
    FlushScroll();
    EXPECT_EQ(map[127], 0);
    EXPECT_EQ(map[128], 77);
    UnsetBgTilemapBuffer(2);
    Free(buffer);
    ResetBgsAndClearDma3BusyFlags(0);
}
