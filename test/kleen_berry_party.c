#include "global.h"
#include "test/test.h"
#include "battle.h"
#include "data.h"
#include "window.h"
#include "dma3.h"
#include "fieldmap.h"
#include "item.h"
#include "item_menu.h"
#include "menu.h"
#include "overworld.h"
#include "palette.h"
#include "party_menu.h"
#include "pokemon.h"
#include "rogue_save.h"
#include "string_util.h"
#include "strings.h"
#include "text.h"
#include "constants/battle.h"
#include "constants/layouts.h"
#include "constants/moves.h"
#include "constants/party_menu.h"

extern void CB2_BagMenuRun(void);

// Kleen | Drive the actual bag, move picker and party tasks. A key is a
// single press, including when a fade or HP animation takes several frames.
static void BerryFrames(u16 key, u32 frames)
{
    while (frames-- && gMain.callback2 != CB2_TestRunner && gMain.callback2 != CB2_ReturnToField)
    {
        gMain.newKeys = gMain.newAndRepeatedKeys = key;
        gMain.callback2();
        gMain.newKeys = gMain.newAndRepeatedKeys = 0;
        key = 0;
        VBlankIntrWait();
    }
}

static void CheckPartyChoice(u16 berry, u8 slot, u16 count)
{
    EXPECT(!gPaletteFade.active);
    EXPECT(FuncIsActiveTask(Task_HandleChooseMonInput));
    EXPECT(gPartyMenu.menuType == PARTY_MENU_TYPE_FIELD);
    EXPECT_EQ(gPartyMenu.action, PARTY_ACTION_USE_ITEM);
    EXPECT_EQ(gPartyMenu.slotId, slot);
    EXPECT_EQ(gSpecialVar_ItemId, berry);
    EXPECT_EQ(StringCompare(gStringVar4, gText_UseOnWhichPokemon) == 0, count != 0);
    EXPECT_EQ(GetItemCountInBag(berry), count);
}

static void OpenBerry(u16 berry, u16 count)
{
    u16 tiles[4] = {0};
    u32 i;
    ResetTasks();
    ClearDma3Requests();
    SetDefaultFontsPointer();
    SaveBlockRogue_ClearData();
    ClearBag();
    ResetBagScrollPositions();
    ZeroPlayerPartyMons();
    gMain.inBattle = FALSE;
    gBattleTypeFlags = 0;
    gPartyMenu.slotId = 0;
    for (i = 0; i < 2; i++)
    {
        struct Pokemon *mon = &gPlayerParty[i];
        u16 hp = 5;
        u8 pp = 0;
        u32 status = STATUS1_POISON;
        CreateMon(mon, SPECIES_EEVEE, 30, 31, TRUE, 123 + i, OT_ID_PLAYER_ID, 0);
        SetMonData(mon, MON_DATA_HP, &hp);
        SetMonData(mon, MON_DATA_STATUS, &status);
        SetMonMoveSlot(mon, MOVE_TACKLE, 0);
        SetMonMoveSlot(mon, MOVE_GROWL, 1);
        SetMonData(mon, MON_DATA_PP2, &pp);
    }
    CalculatePlayerPartyCount();

    // Berry Use checks for soil before it opens the party screen.
    memset(gObjectEvents, 0, sizeof(gObjectEvents));
    gPlayerAvatar.objectEventId = 0;
    gObjectEvents[0].facingDirection = DIR_SOUTH;
    gMapHeader.mapLayout = GetMapLayout(LAYOUT_ROGUE_ROUTE_MOUNTAIN0);
    gBackupMapLayout = (struct BackupMapLayout){2, 2, tiles};
    EXPECT(AddBagItem(berry, count));
    GoToBagMenu(ITEMMENULOCATION_FIELD, BERRIES_POCKET, CB2_TestRunner);
    BerryFrames(0, 40);
    EXPECT(gMain.callback2 == CB2_BagMenuRun);
    BerryFrames(A_BUTTON, 3);
    EXPECT_EQ(gSpecialVar_ItemId, berry);
    BerryFrames(A_BUTTON, 64);
    gBackupMapLayout = (struct BackupMapLayout){0};
    gMapHeader.mapLayout = NULL;
    CheckPartyChoice(berry, 0, count);
}

static void FinishBerryMessage(void)
{
    u32 i;
    // HP recovery counts up first. Only send acknowledgement while the
    // message is present, so the next target cannot be selected by accident.
    for (i = 0; i < 120 && !IsPartyMenuTextPrinterActive(); i++)
        BerryFrames(0, 1);
    EXPECT(IsPartyMenuTextPrinterActive());
    for (i = 0; i < 160 && IsPartyMenuTextPrinterActive(); i++)
        BerryFrames(A_BUTTON, 2);
    EXPECT(!IsPartyMenuTextPrinterActive());
    BerryFrames(0, 4);
}

static void LeaveBerryParty(u16 berry, u16 count)
{
    BerryFrames(B_BUTTON, 64);
    EXPECT(gMain.callback2 == CB2_BagMenuRun);
    EXPECT_EQ(gBagPosition.pocket, BERRIES_POCKET);
    EXPECT_EQ(GetItemCountInBag(berry), count);
    BerryFrames(B_BUTTON, 40);
    EXPECT(gMain.callback2 == CB2_TestRunner);
    SetVBlankCallback(NULL);
    ResetTasks();
    ClearBag();
    ZeroPlayerPartyMons();
}

TEST("Kleen berry party Leppa cancels the move picker, rejects full PP and restores only the chosen move")
{
    u32 fullPP;
    OpenBerry(ITEM_LEPPA_BERRY, 3);
    fullPP = GetMonData(&gPlayerParty[0], MON_DATA_PP1, NULL);
    BerryFrames(A_BUTTON, 2);
    BerryFrames(B_BUTTON, 3);
    CheckPartyChoice(ITEM_LEPPA_BERRY, 0, 3);
    BerryFrames(A_BUTTON, 2);
    BerryFrames(A_BUTTON, 1);
    FinishBerryMessage();
    CheckPartyChoice(ITEM_LEPPA_BERRY, 0, 3);
    EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_PP2, NULL), 0);

    for (u32 slot = 0; slot < 2; slot++)
    {
        if (slot)
            BerryFrames(DPAD_DOWN, 2);
        BerryFrames(A_BUTTON, 2);
        BerryFrames(DPAD_DOWN, 2);
        EXPECT_EQ(Menu_GetCursorPos(), 1);
        // Kleen | Count real VBlanks inside the party task. A frame counter
        // incremented by the test loop alone would hide long bag operations.
        u32 start = gMain.vblankCounter1;
        BerryFrames(A_BUTTON, 1);
        u32 selected = gMain.vblankCounter1 - start;
        FinishBerryMessage();
        MgbaPrintf_("Leppa selection %d frames, through confirmation %d", selected, gMain.vblankCounter1 - start);
        EXPECT_LE(selected, 2);
        CheckPartyChoice(ITEM_LEPPA_BERRY, slot, 2 - slot);
        EXPECT_EQ(GetMonData(&gPlayerParty[slot], MON_DATA_PP1, NULL), fullPP);
        EXPECT_EQ(GetMonData(&gPlayerParty[slot], MON_DATA_PP2, NULL), 10);
    }
    LeaveBerryParty(ITEM_LEPPA_BERRY, 1);
}

TEST("Kleen berry party Pecha cures two targets and wastes nothing on a healthy target")
{
    OpenBerry(ITEM_PECHA_BERRY, 3);
    BerryFrames(A_BUTTON, 1);
    FinishBerryMessage();
    CheckPartyChoice(ITEM_PECHA_BERRY, 0, 2);
    EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_STATUS, NULL), 0);
    EXPECT_EQ(GetMonData(&gPlayerParty[1], MON_DATA_STATUS, NULL), STATUS1_POISON);
    BerryFrames(A_BUTTON, 1);
    FinishBerryMessage();
    CheckPartyChoice(ITEM_PECHA_BERRY, 0, 2);
    BerryFrames(DPAD_DOWN, 2);
    BerryFrames(A_BUTTON, 1);
    FinishBerryMessage();
    CheckPartyChoice(ITEM_PECHA_BERRY, 1, 1);
    EXPECT_EQ(GetMonData(&gPlayerParty[1], MON_DATA_STATUS, NULL), 0);
    LeaveBerryParty(ITEM_PECHA_BERRY, 1);
}

TEST("Kleen berry party Oran stays open after the last berry and cannot heal for free")
{
    OpenBerry(ITEM_ORAN_BERRY, 2);
    for (u32 i = 0; i < 2; i++)
    {
        BerryFrames(A_BUTTON, 1);
        FinishBerryMessage();
        CheckPartyChoice(ITEM_ORAN_BERRY, 0, 1 - i);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HP, NULL), 15 + 10 * i);
    }
    BerryFrames(A_BUTTON, 32);
    CheckPartyChoice(ITEM_ORAN_BERRY, 0, 0);
    EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HP, NULL), 25);
    BerryFrames(DPAD_DOWN, 2);
    BerryFrames(A_BUTTON, 32);
    CheckPartyChoice(ITEM_ORAN_BERRY, 1, 0);
    EXPECT_EQ(GetMonData(&gPlayerParty[1], MON_DATA_HP, NULL), 5);
    LeaveBerryParty(ITEM_ORAN_BERRY, 0);
}

// Kleen | Exercise both the quantity-only path and last-item compaction,
// including the selected stack when the same item occurs more than once.
TEST("Kleen berry split stacks stay ordered, encrypted and atomic")
{
    struct ItemSlot *slots = gSaveBlockWorldPtr->bagPockets;
    u16 i;
    const u16 items[] = { ITEM_LEPPA_BERRY, ITEM_ORAN_BERRY, ITEM_LEPPA_BERRY, ITEM_SITRUS_BERRY };
    ClearBag();
    for (i = 0; i < ARRAY_COUNT(items); ++i)
    {
        slots[i].itemId = items[i];
        SetBagItemQuantity(&slots[i].quantity, i + 1);
    }
    UpdateBagItemsPointers();
    gBagPosition.scrollPosition[BERRIES_POCKET] = 0;
    gBagPosition.cursorPosition[BERRIES_POCKET] = 2;
    EXPECT(!RemoveBagItem(ITEM_LEPPA_BERRY, 5));
    EXPECT_EQ(GetItemCountInBag(ITEM_LEPPA_BERRY), 4);
    EXPECT(RemoveBagItem(ITEM_LEPPA_BERRY, 1));
    EXPECT_EQ(GetBagItemQuantity(&slots[0].quantity), 1);
    EXPECT_EQ(GetBagItemQuantity(&slots[2].quantity), 2);
    EXPECT(RemoveBagItem(ITEM_LEPPA_BERRY, 3));
    EXPECT_EQ(gBagPockets[BERRIES_POCKET].capacity, 2);
    EXPECT_EQ(slots[0].itemId, ITEM_ORAN_BERRY);
    EXPECT_EQ(slots[1].itemId, ITEM_SITRUS_BERRY);
    EXPECT_EQ(GetItemCountInBag(ITEM_SITRUS_BERRY), 4);
    EXPECT_EQ(GetItemCountInBag(ITEM_ORAN_BERRY), 2);
    EXPECT_EQ(slots[2].itemId, ITEM_NONE);
    gBagPosition.cursorPosition[BERRIES_POCKET] = 0;
    ClearBag();
}

// Compare the last five tiles with separately printed reference text.
// This covers the actual picker, including its cursor and right margin.
static void CheckMovePPRow(u8 id, u8 row, const u8 *expected)
{
    u32 width = GetWindowAttribute(id, WINDOW_WIDTH);
    u8 *top = gWindows[id].tileData + (row * 2 * width + width - 5) * 32;
    u8 *bottom = top + width * 32;
    u8 pixels[2][5 * 32];
    memcpy(pixels[0], top, sizeof(pixels[0]));
    memcpy(pixels[1], bottom, sizeof(pixels[1]));
    FillWindowPixelRect(id, PIXEL_FILL(TEXT_COLOR_WHITE), width * 8 - 40, row * 16, 40, 16);
    AddTextPrinterParameterized(id, FONT_NORMAL, expected,
        width * 8 - 3 - GetStringWidth(FONT_NORMAL, expected, 0), row * 16 + 1, TEXT_SKIP_DRAW, NULL);
    EXPECT_EQ(memcmp(top, pixels[0], sizeof(pixels[0])), 0);
    EXPECT_EQ(memcmp(bottom, pixels[1], sizeof(pixels[1])), 0);
}

TEST("Kleen berry party Leppa skips empty move slots and applies PP to the displayed move")
{
    static const u8 plain[] = _("5/10");
    static const u8 boosted[] = _("5/14");
    struct Pokemon *mon = &gPlayerParty[0];
    u8 pp = 5, bonuses = 2 << 6;
    u32 id;

    OpenBerry(ITEM_LEPPA_BERRY, 3);
    for (u32 slot = 0; slot < MAX_MON_MOVES; ++slot)
        SetMonMoveSlot(mon, MOVE_NONE, slot);
    BerryFrames(A_BUTTON, 1);
    FinishBerryMessage();
    CheckPartyChoice(ITEM_LEPPA_BERRY, 0, 3);

    // Two identical moves in slots 2 and 4, with PP Ups only on slot 4.
    SetMonMoveSlot(mon, MOVE_ICE_BEAM, 1);
    SetMonMoveSlot(mon, MOVE_ICE_BEAM, 3);
    SetMonData(mon, MON_DATA_PP2, &pp);
    SetMonData(mon, MON_DATA_PP4, &pp);
    SetMonData(mon, MON_DATA_PP_BONUSES, &bonuses);
    BerryFrames(A_BUTTON, 3);
    for (id = 0; id < WINDOWS_MAX; ++id)
        if (gWindows[id].tileData && GetWindowAttribute(id, WINDOW_BASE_BLOCK) == 0x2E9)
            break;
    EXPECT_LT(id, WINDOWS_MAX);
    CheckMovePPRow(id, 0, plain);
    CheckMovePPRow(id, 1, boosted);
    BerryFrames(DPAD_UP, 2);
    EXPECT_EQ(Menu_GetCursorPos(), 1);
    BerryFrames(A_BUTTON, 1);
    FinishBerryMessage();
    CheckPartyChoice(ITEM_LEPPA_BERRY, 0, 2);
    EXPECT_EQ(GetMonData(mon, MON_DATA_PP2, NULL), 5);
    EXPECT_EQ(GetMonData(mon, MON_DATA_PP4, NULL), 14);
    BerryFrames(A_BUTTON, 3);
    BerryFrames(A_BUTTON, 1);
    FinishBerryMessage();
    CheckPartyChoice(ITEM_LEPPA_BERRY, 0, 1);
    EXPECT_EQ(GetMonData(mon, MON_DATA_PP2, NULL), 10);
    EXPECT_EQ(GetMonData(mon, MON_DATA_PP4, NULL), 14);
    LeaveBerryParty(ITEM_LEPPA_BERRY, 1);
}

TEST("Kleen berry party Leppa prints current and boosted max PP in each move row")
{
    static const u8 half[] = _("5/10");
    static const u8 empty[] = _("0/64");
    static const u8 boosted[] = _("5/14");
    u8 pp = 5, bonuses = (3 << 2) | (2 << 4);
    u32 id;
    OpenBerry(ITEM_LEPPA_BERRY, 1);
    SetMonMoveSlot(&gPlayerParty[0], MOVE_ICE_BEAM, 0);
    SetMonMoveSlot(&gPlayerParty[0], MOVE_ICE_BEAM, 2);
    SetMonData(&gPlayerParty[0], MON_DATA_PP1, &pp);
    SetMonData(&gPlayerParty[0], MON_DATA_PP3, &pp);
    SetMonData(&gPlayerParty[0], MON_DATA_PP_BONUSES, &bonuses);
    BerryFrames(A_BUTTON, 3);
    for (id = 0; id < WINDOWS_MAX; ++id)
        if (gWindows[id].tileData && GetWindowAttribute(id, WINDOW_BASE_BLOCK) == 0x2E9)
            break;
    EXPECT_LT(id, WINDOWS_MAX);
    CheckMovePPRow(id, 0, half);
    CheckMovePPRow(id, 1, empty);
    CheckMovePPRow(id, 2, boosted);
    for (u32 move = 1; move < MOVES_COUNT; move++)
        EXPECT_LE(12 + GetStringWidth(FONT_NARROW, gMoveNames[move], 0)
            + GetStringWidth(FONT_NORMAL, empty, 0) + 10, GetWindowAttribute(id, WINDOW_WIDTH) * 8);
    BerryFrames(B_BUTTON, 3);
    CheckPartyChoice(ITEM_LEPPA_BERRY, 0, 1);
    LeaveBerryParty(ITEM_LEPPA_BERRY, 1);
}
