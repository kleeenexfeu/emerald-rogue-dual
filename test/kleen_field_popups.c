#include "global.h"
#include "test/test.h"
#include "bg.h"
#include "dma3.h"
#include "event_object_lock.h"
#include "event_object_movement.h"
#include "field_player_avatar.h"
#include "fieldmap.h"
#include "gpu_regs.h"
#include "item.h"
#include "item_menu.h"
#include "item_use.h"
#include "m4a.h"
#include "main.h"
#include "menu.h"
#include "overworld.h"
#include "rogue_followmon.h"
#include "rogue_player_customisation.h"
#include "rogue_popup.h"
#include "rogue_ridemon.h"
#include "rogue_save.h"
#include "script.h"
#include "task.h"
#include "text.h"
#include "window.h"
#include "constants/maps.h"

// Kleen | Use the field's actual character and screen blocks. A bad copy
// to tile zero covers the entire map even if the tilemap is still blank.
static void FlushFieldPopup(void)
{
    const volatile u16 *blank = (const volatile u16 *)BG_CHAR_ADDR(2);
    u32 i;
    DoScheduledBgTilemapCopiesToVram();
    while (CheckForSpaceForDma3Request(-1) != 0)
        ProcessDma3Requests();
    for (i = 0; i < TILE_SIZE_4BPP / 2; i++)
        EXPECT_EQ(blank[i], 0);
    EXPECT_EQ(gWindows[0].tileData[0], PIXEL_FILL(7));
}

static void InitFieldPopup(void)
{
    const struct BgTemplate bg = { .bg = 0, .charBaseIndex = 2, .mapBaseIndex = 31 };
    SaveBlockRogue_ClearData();
    ResetTasks();
    Rogue_ClearPopupQueue();
    m4aMPlayAllStop();
    ClearDma3Requests();
    ClearScheduledBgCopiesToVram();
    ResetBgsAndClearDma3BusyFlags(0);
    InitBgsFromTemplates(0, &bg, 1);
    InitStandardTextBoxWindows();
    SetDefaultFontsPointer();
    FillWindowPixelBuffer(0, PIXEL_FILL(7));
    CpuFastFill(0, (void *)BG_CHAR_ADDR(2), TILE_SIZE_4BPP);
    CopyBgTilemapBufferToVram(0);
    FlushFieldPopup();
}

static void StartBerryPopup(u32 frames)
{
    Rogue_PushPopup_AddBerry(ITEM_ORAN_BERRY, 2);
    Rogue_UpdatePopups(TRUE, TRUE);
    EXPECT_EQ(GetTaskCount(), 1);
    while (frames--)
        RunTasks();
    FlushFieldPopup();
}

static void CheckFieldRestored(void)
{
    const volatile u16 *map = (const volatile u16 *)BG_SCREEN_ADDR(31);
    u32 i;
    FlushFieldPopup();
    EXPECT_EQ(GetTaskCount(), 0);
    EXPECT_EQ(GetGpuReg(REG_OFFSET_BG0HOFS), 0);
    EXPECT_EQ(GetGpuReg(REG_OFFSET_BG0VOFS), 0);
    for (i = 1; i < WINDOWS_MAX; i++)
        EXPECT(gWindows[i].tileData == NULL);
    for (i = 0; i < 32 * 32; i++)
        if (map[i] & 0x3FF)
            Test_ExitWithResult(TEST_RESULT_FAIL, "Field tile %d was not cleared", i);
}

TEST("Kleen field popup interruption before the berry window exists never requests DMA")
{
    u32 frame;
    InitFieldPopup();
    // Kleen | The popup task is live for six ticks before its first draw.
    // A window ID of 255 must never be treated as an allocated window.
    for (frame = 0; frame <= 6; frame++)
    {
        StartBerryPopup(frame);
        EXPECT(gWindows[1].tileData == NULL);
        Rogue_UpdatePopups(TRUE, FALSE);
        EXPECT_EQ(CheckForSpaceForDma3Request(-1), 0);
        CheckFieldRestored();
    }
    Rogue_ClearPopupQueue();
    FreeAllOverworldWindowBuffers();
}

static void CheckWheelTaskHandoff(void)
{
    u32 i;
    // Kleen | Reopen with only one task slot free. RIGHT must still
    // hand off the basic whistle without changing another task's data.
    for (i = 0; i < NUM_TASKS - 1; i++)
        EXPECT_EQ(CreateTask(TaskDummy, 1), i);
    gTasks[0].data[3] = 123;
    EXPECT(UseRegisteredKeyItemOnField());
    RunTasks();
    FlushFieldPopup();
    gMain.newKeys = DPAD_RIGHT;
    RunTasks();
    gMain.newKeys = 0;
    for (i = 0; i < 32 && !FuncIsActiveTask(ItemUseOutOfBattle_RideMon); i++)
    {
        AnimateSprites();
        RunTasks();
    }
    EXPECT(FuncIsActiveTask(ItemUseOutOfBattle_RideMon));
    EXPECT_EQ(gSpecialVar_ItemId, ITEM_BASIC_RIDING_WHISTLE);
    EXPECT_EQ(gTasks[0].data[3], 123);
    EXPECT_EQ(gTasks[NUM_TASKS - 1].data[3], TRUE);
    ResetTasks();
    ScriptUnfreezeObjectEvents();
    UnlockPlayerFieldControls();
    CheckFieldRestored();
}

TEST("Kleen field popup SELECT wheel interrupts a berry before drawing and while visible")
{
    struct MapHeader oldMap = gMapHeader;
    struct BackupMapLayout oldLayout = gBackupMapLayout;
    const volatile u16 *map = (const volatile u16 *)BG_SCREEN_ADDR(31);
    u16 blocks[20 * 20] = {0};
    u32 pass;
    InitFieldPopup();
    UpdateBagItemsPointers();
    ClearBag();
    EXPECT(AddBagItem(ITEM_GOLD_RIDING_WHISTLE, 1));
    EXPECT(AddBagItem(ITEM_BASIC_RIDING_WHISTLE, 1));
    gSaveBlockWorldPtr->registeredItems[0] = ITEM_GOLD_RIDING_WHISTLE;
    gSaveBlockWorldPtr->registeredItems[1] = ITEM_BASIC_RIDING_WHISTLE;
    gSaveBlockWorldPtr->registeredItems[2] = ITEM_MACH_BIKE;
    gSaveBlockWorldPtr->registeredItems[3] = ITEM_NONE;
    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(ROGUE_AREA_LABS), MAP_NUM(ROGUE_AREA_LABS));
    gBackupMapLayout = (struct BackupMapLayout){20, 20, blocks};
    blocks[8 * 20 + 8] = 0x3001;
    ResetSpriteData();
    FreeAllSpritePalettes();
    ResetObjectEvents();
    UnlockPlayerFieldControls();
    Rogue_RideMonInit();
    FollowMon_ClearCachedPartnerSpecies();
    RoguePlayer_SetNewGameOutfit();
    InitPlayerAvatar(8, 8, DIR_SOUTH, 0);
    for (pass = 0; pass < 2; pass++)
    {
        m4aMPlayAllStop();
        StartBerryPopup(pass ? 24 : 6);
        EXPECT_EQ(gWindows[1].tileData != NULL, pass);
        EXPECT_EQ(gWindows[2].tileData != NULL, pass);
        EXPECT_EQ((map[10] & 0x3FF) != 0, pass);
        // The input handler creates the wheel task first. The overworld
        // then hides the popup before running that task on the same tick.
        EXPECT(UseRegisteredKeyItemOnField());
        Rogue_UpdatePopups(TRUE, FALSE);
        RunTasks();
        FlushFieldPopup();
        EXPECT(ArePlayerFieldControlsLocked());
        EXPECT_EQ(map[10] & 0x3FF, 0);
        EXPECT_NE(map[4 * 32 + 13] & 0x3FF, 0);
        EXPECT_NE(map[8 * 32 + 17] & 0x3FF, 0);
        // LEFT is unassigned, DOWN is registered but missing from the
        // bag. Both must leave the wheel open and ready for B.
        gMain.newKeys = pass ? DPAD_LEFT : DPAD_DOWN;
        RunTasks();
        gMain.newKeys = B_BUTTON;
        RunTasks();
        gMain.newKeys = 0;
        RunTasks();
        EXPECT(!ArePlayerFieldControlsLocked());
        CheckFieldRestored();
    }
    CheckWheelTaskHandoff();
    gMapHeader = oldMap;
    gBackupMapLayout = oldLayout;
    ResetObjectEvents();
    ResetSpriteData();
    FreeAllSpritePalettes();
    ClearBag();
    Rogue_ClearPopupQueue();
    FreeAllOverworldWindowBuffers();
}

TEST("Kleen field popup no free window leaves the field intact and the next berry can display")
{
    u32 i;
    InitFieldPopup();
    for (i = 1; i < WINDOWS_MAX; i++)
    {
        EXPECT_EQ(AddWindowParameterized(0, 1, 1, 1, 1, 15, i), i);
        FillWindowPixelBuffer(i, PIXEL_FILL(3));
    }
    StartBerryPopup(160);
    EXPECT_EQ(GetTaskCount(), 0);
    for (i = 1; i < WINDOWS_MAX; i++)
    {
        EXPECT_EQ(gWindows[i].tileData[0], PIXEL_FILL(3));
        RemoveWindow(i);
    }
    CheckFieldRestored();
    StartBerryPopup(24);
    EXPECT(gWindows[1].tileData != NULL);
    EXPECT(gWindows[2].tileData != NULL);
    Rogue_UpdatePopups(TRUE, FALSE);
    CheckFieldRestored();
    Rogue_ClearPopupQueue();
    FreeAllOverworldWindowBuffers();
}

TEST("Kleen field popup waits for a free task without changing task zero")
{
    u32 i;
    InitFieldPopup();
    for (i = 0; i < NUM_TASKS; i++)
        EXPECT_EQ(CreateTask(TaskDummy, 1), i);
    gTasks[0].data[0] = 123;
    Rogue_PushPopup_AddBerry(ITEM_ORAN_BERRY, 1);
    Rogue_UpdatePopups(TRUE, TRUE);
    EXPECT_EQ(gTasks[0].data[0], 123);
    EXPECT_EQ(GetTaskCount(), NUM_TASKS);
    DestroyTask(NUM_TASKS - 1);
    Rogue_UpdatePopups(TRUE, TRUE);
    EXPECT_EQ(GetTaskCount(), NUM_TASKS);
    for (i = 0; i < 24; i++)
        RunTasks();
    EXPECT(gWindows[1].tileData != NULL);
    EXPECT(gWindows[2].tileData != NULL);
    FlushFieldPopup();
    Rogue_UpdatePopups(TRUE, FALSE);
    EXPECT_EQ(GetTaskCount(), NUM_TASKS - 1);
    EXPECT_EQ(gTasks[0].data[0], 123);
    ResetTasks();
    CheckFieldRestored();
    Rogue_ClearPopupQueue();
    FreeAllOverworldWindowBuffers();
}
