#include "global.h"
#include "test/test.h"
#include "bg.h"
#include "characters.h"
#include "dma3.h"
#include "event_data.h"
#include "event_object_lock.h"
#include "event_object_movement.h"
#include "field_player_avatar.h"
#include "fieldmap.h"
#include "follow_me.h"
#include "gpu_regs.h"
#include "item.h"
#include "item_menu.h"
#include "item_use.h"
#include "m4a.h"
#include "main.h"
#include "menu.h"
#include "overworld.h"
#include "palette.h"
#include "pokemon.h"
#include "quick_heal.h"
#include "rogue_followmon.h"
#include "rogue_player_customisation.h"
#include "rogue_popup.h"
#include "rogue_ridemon.h"
#include "rogue_save.h"
#include "script.h"
#include "start_menu.h"
#include "task.h"
#include "text.h"
#include "window.h"
#include "constants/maps.h"
#include "constants/moves.h"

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

// Both field menus freeze the actual player. Give them a walkable tile
// and a valid avatar so the test exercises the normal lock/unlock paths.
static void InitPopupPlayer(u16 *blocks)
{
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
    InitPopupPlayer(blocks);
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

// Kleen | A team command must never even begin the fade to the party.
// Check every press and release, including confirmation and cancellation.
static void HealFieldKey(u16 key)
{
    for (u32 frame = 0; frame < 2; ++frame)
    {
        gMain.newKeys = gMain.newAndRepeatedKeys = frame ? 0 : key;
        RunTasks();
        EXPECT(!gPaletteFade.active);
        FlushFieldPopup();
    }
}

static bool32 HealArrowVisible(void)
{
    for (u32 i = 1; i < WINDOWS_MAX; ++i)
        if (gWindows[i].tileData && gWindows[i].window.width == 2 && gWindows[i].window.height == 3)
            return TRUE;
    return FALSE;
}

// Kleen | Sample the actual uploaded tiles after the field has flushed
// DMA. A page counter changing in RAM alone would miss a stale window.
static u32 HealCardPixels(void)
{
    const volatile u16 *tiles = (const volatile u16 *)(BG_CHAR_ADDR(2) + 0x240 * TILE_SIZE_4BPP);
    u32 value = 0;
    for (u32 i = 0; i < 16 * 12 * TILE_SIZE_4BPP / 2; ++i)
        value = value * 31 + tiles[i];
    return value;
}

static void CheckHealPages(void)
{
    static const u16 supplies[] = { ITEM_ETHER, ITEM_MAX_ETHER, ITEM_LEPPA_BERRY, ITEM_ELIXIR, ITEM_MAX_ELIXIR };
    // The next two bytes are the start of the field's first screen
    // block. Catch even a single tile written beyond the card.
    volatile u16 *map = (volatile u16 *)BG_SCREEN_ADDR(28);
    u16 original = *map;
    u8 zero = 0;
    ClearBag();
    for (u32 i = 0; i < ARRAY_COUNT(supplies); ++i)
        EXPECT(AddBagItem(supplies[i], 1));
    for (u32 mon = 0; mon < 2; ++mon)
    {
        SetMonData(&gPlayerParty[mon], MON_DATA_PP_BONUSES, &zero);
        for (u32 slot = 0; slot < MAX_MON_MOVES; ++slot)
        {
            SetMonMoveSlot(&gPlayerParty[mon], MOVE_ICE_BEAM, slot);
            SetMonData(&gPlayerParty[mon], MON_DATA_PP1 + slot, &zero);
        }
    }

    *map = 0x5A5A;
    HealFieldKey(DPAD_LEFT);
    HealFieldKey(DPAD_DOWN);
    HealFieldKey(DPAD_DOWN);
    HealFieldKey(A_BUTTON);
    u32 first = HealCardPixels();
    HealFieldKey(DPAD_RIGHT);
    u32 last = HealCardPixels();
    EXPECT_NE(first, last);
    HealFieldKey(DPAD_RIGHT);
    EXPECT_EQ(HealCardPixels(), first);
    HealFieldKey(DPAD_LEFT);
    EXPECT_EQ(HealCardPixels(), last);
    HealFieldKey(B_BUTTON);
    for (u32 i = 0; i < ARRAY_COUNT(supplies); ++i)
        EXPECT_EQ(GetItemCountInBag(supplies[i]), 1);
    for (u32 mon = 0; mon < 2; ++mon)
        EXPECT_EQ(GetMonData(&gPlayerParty[mon], MON_DATA_PP1, NULL), 0);

    // Reopening starts at page one. Confirm on the last page and
    // check the entire plan, including all four items off screen.
    HealFieldKey(A_BUTTON);
    EXPECT_EQ(HealCardPixels(), first);
    HealFieldKey(DPAD_RIGHT);
    HealFieldKey(A_BUTTON);
    for (u32 i = 0; i < ARRAY_COUNT(supplies); ++i)
        EXPECT_EQ(GetItemCountInBag(supplies[i]), 0);
    for (u32 mon = 0; mon < 2; ++mon)
        for (u32 slot = 0; slot < MAX_MON_MOVES; ++slot)
            EXPECT_EQ(GetMonData(&gPlayerParty[mon], MON_DATA_PP1 + slot, NULL), 10);
    HealFieldKey(B_BUTTON);
    EXPECT(HealArrowVisible());
    EXPECT_EQ(*map, 0x5A5A);
    *map = original;
}

// Returning from the party normally rebuilds all object graphics.
// In the field, ensure a revived lead replaces the old small partner
// with the correct 64x64 sprite, while a mount keeps its own identity.
static void CheckHealRevive(bool32 riding)
{
    u16 zero = 0;
    u8 mount = MAX_SPRITES;
    CreateMon(&gPlayerParty[0], SPECIES_RESHIRAM, 50, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    SetMonData(&gPlayerParty[0], MON_DATA_HP, &zero);
    ClearBag();
    EXPECT(AddBagItem(ITEM_MAX_REVIVE, 1));
    FlagSet(FLAG_SYS_SHOW_POKE_FOLLOWER);
    FlagClear(FLAG_SCRIPT_HIDE_FOLLOWER);
    gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->pos.y = 1;
    gSaveBlockWorldPtr->objectEventTemplatesCount = 0;
    FollowMon_ClearCachedPartnerSpecies();
    if (riding)
    {
        gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_RIDING;
        Rogue_SetupRideObject(0, gPlayerAvatar.objectEventId, SPECIES_CHARIZARD, FALSE);
        Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
        mount = Rogue_GetRideMonSprite(&gObjectEvents[gPlayerAvatar.objectEventId]);
        EXPECT(mount < MAX_SPRITES);
    }
    else
    {
        SetupFollowParterMonObjectEvent();
        EXPECT(GetFollowerObjectId() < OBJECT_EVENTS_COUNT);
        EXPECT_EQ(FollowMon_GetPartnerFollowSpecies(FALSE), SPECIES_EEVEE);
    }
    HealFieldKey(DPAD_LEFT);
    HealFieldKey(DPAD_DOWN);
    HealFieldKey(A_BUTTON);
    // Simulate L=A being mapped while the preview is open.
    HealFieldKey(L_BUTTON | A_BUTTON);
    EXPECT_EQ(GetItemCountInBag(ITEM_MAX_REVIVE), 1);
    HealFieldKey(A_BUTTON);
    EXPECT_EQ(GetItemCountInBag(ITEM_MAX_REVIVE), 0);
    EXPECT_EQ(gPlayerParty[0].hp, gPlayerParty[0].maxHP);
    HealFieldKey(B_BUTTON);
    EXPECT(HealArrowVisible());
    if (riding)
    {
        EXPECT(Rogue_IsRideActive());
        EXPECT_EQ(Rogue_GetRideMonSprite(&gObjectEvents[gPlayerAvatar.objectEventId]), mount);
        EXPECT_EQ(Rogue_GetRideMonSpeciesGfx(0), SPECIES_CHARIZARD);
        EXPECT(!PlayerHasFollower());
        Rogue_ClearRideObject(0);
        gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_ON_FOOT;
    }
    else
    {
        u8 id = GetFollowerObjectId();
        EXPECT(id < OBJECT_EVENTS_COUNT);
        EXPECT_EQ(FollowMon_GetPartnerFollowSpecies(FALSE), SPECIES_RESHIRAM);
        EXPECT(gObjectEvents[id].spriteId < MAX_SPRITES);
        EXPECT_EQ(gSprites[gObjectEvents[id].spriteId].images[0].size, 2048);
        ResetFollowParterMonObjectEvent();
    }
}

TEST("Kleen Quick Heal team modes confirm and spend in Start without opening the party")
{
    struct MapHeader oldMap = gMapHeader;
    struct BackupMapLayout oldLayout = gBackupMapLayout;
    MainCallback field = gMain.callback2;
    u16 blocks[20 * 20] = {0};
    u16 hp = 90, maxHp = 100;
    u8 pp = 0;
    InitFieldPopup();
    InitPopupPlayer(blocks);
    ResetPaletteFade();
    UpdateBagItemsPointers();
    ClearBag();
    ZeroPlayerPartyMons();
    gMain.inBattle = FALSE;
    // The test save is zero-filled. Give the Trainer Card row a
    // terminated name before Start expands its player placeholder.
    gSaveBlockPlayerPtr->playerName[0] = CHAR_A;
    gSaveBlockPlayerPtr->playerName[1] = EOS;
    FlagSet(FLAG_SYS_POKEMON_GET);
    for (u32 slot = 0; slot < 2; ++slot)
    {
        CreateMon(&gPlayerParty[slot], SPECIES_EEVEE, 30, 31, TRUE, 123 + slot, OT_ID_PLAYER_ID, 0);
        SetMonData(&gPlayerParty[slot], MON_DATA_MAX_HP, &maxHp);
        SetMonMoveSlot(&gPlayerParty[slot], MOVE_ICE_BEAM, 0);
    }
    CalculatePlayerPartyCount();
    ShowStartMenu();
    // The title list varies with flags and build. Find the moving arrow
    // instead of hard-coding the position of Quick Heal on that list.
    for (u32 i = 0; i < 10; ++i)
        HealFieldKey(0);
    for (u32 i = 0; i < 12 && !HealArrowVisible(); ++i)
        HealFieldKey(DPAD_DOWN);
    EXPECT(HealArrowVisible());
    u8 start = GetStartMenuWindowId();
    EXPECT_NE(start, WINDOW_NONE);
    for (u32 mode = QUICK_HEAL_TEAM_ALL; mode <= QUICK_HEAL_TEAM_PP; ++mode)
    {
        bool32 healHP = mode != QUICK_HEAL_TEAM_PP;
        bool32 healPP = mode != QUICK_HEAL_TEAM_HP;
        ClearBag();
        EXPECT(AddBagItem(ITEM_ORAN_BERRY, 2));
        EXPECT(AddBagItem(ITEM_ETHER, 2));
        for (u32 slot = 0; slot < 2; ++slot)
        {
            SetMonData(&gPlayerParty[slot], MON_DATA_HP, &hp);
            SetMonData(&gPlayerParty[slot], MON_DATA_PP1, &pp);
        }
        HealFieldKey(DPAD_LEFT);
        for (u32 i = QUICK_HEAL_TEAM_ALL; i < mode; ++i)
            HealFieldKey(DPAD_DOWN);
        HealFieldKey(A_BUTTON);
        if (mode == QUICK_HEAL_TEAM_ALL)
            HealFieldKey(DPAD_RIGHT);
        HealFieldKey(B_BUTTON);
        EXPECT_EQ(GetItemCountInBag(ITEM_ORAN_BERRY), 2);
        EXPECT_EQ(GetItemCountInBag(ITEM_ETHER), 2);
        // B should return to this exact mode. A twice previews and
        // commits it, without selecting a target or losing the Start task.
        HealFieldKey(A_BUTTON);
        HealFieldKey(A_BUTTON);
        EXPECT_EQ(GetItemCountInBag(ITEM_ORAN_BERRY), healHP ? 0 : 2);
        EXPECT_EQ(GetItemCountInBag(ITEM_ETHER), healPP ? 0 : 2);
        for (u32 slot = 0; slot < 2; ++slot)
        {
            EXPECT_EQ(GetMonData(&gPlayerParty[slot], MON_DATA_HP, NULL), healHP ? 100 : 90);
            EXPECT_EQ(GetMonData(&gPlayerParty[slot], MON_DATA_PP1, NULL), healPP ? 10 : 0);
        }
        HealFieldKey(B_BUTTON);
        EXPECT(HealArrowVisible());
        EXPECT(gMain.callback2 == field && FuncIsActiveTask(Task_ShowStartMenu));
        EXPECT_EQ(GetStartMenuWindowId(), start);
        EXPECT(ArePlayerFieldControlsLocked());
    }
    CheckHealPages();
    CheckHealRevive(FALSE);
    CheckHealRevive(TRUE);
    HealFieldKey(DPAD_LEFT);
    HealFieldKey(B_BUTTON);
    EXPECT(HealArrowVisible());
    HealFieldKey(B_BUTTON);
    EXPECT(!ArePlayerFieldControlsLocked());
    CheckFieldRestored();
    gMapHeader = oldMap;
    gBackupMapLayout = oldLayout;
    ResetObjectEvents();
    ResetSpriteData();
    FreeAllSpritePalettes();
    ClearBag();
    ZeroPlayerPartyMons();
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
