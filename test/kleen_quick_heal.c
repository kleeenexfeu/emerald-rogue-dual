#include "global.h"
#include "test/test.h"
#include "battle.h"
#include "bg.h"
#include "dma3.h"
#include "item.h"
#include "item_menu.h"
#include "menu.h"
#include "overworld.h"
#include "palette.h"
#include "party_menu.h"
#include "pokemon.h"
#include "quick_heal.h"
#include "rogue_save.h"
#include "script_pokemon_util.h"
#include "string_util.h"
#include "text.h"
#include "window.h"
#include "constants/battle.h"
#include "constants/moves.h"
#include "constants/party_menu.h"

// Kleen | A single press, then release while the actual field menu
// updates. Only the return to the overworld is replaced by the runner.
static void HealFrames(u16 key, u32 frames)
{
    while (frames-- && gMain.callback2 != CB2_TestRunner)
    {
        gMain.newKeys = gMain.newAndRepeatedKeys = key;
        gMain.callback2();
        gMain.newKeys = gMain.newAndRepeatedKeys = 0;
        key = 0;
        VBlankIntrWait();
    }
}

static void CheckHealTarget(u16 hp, u32 status)
{
    EXPECT(!gPaletteFade.active);
    EXPECT(FuncIsActiveTask(Task_HandleChooseMonInput));
    EXPECT(gPartyMenu.menuType == PARTY_MENU_TYPE_FIELD);
    EXPECT_EQ(gPartyMenu.action, PARTY_ACTION_CHOOSE_MON);
    EXPECT_EQ(gPartyMenu.slotId, 1);
    EXPECT_EQ(GetMonData(&gPlayerParty[1], MON_DATA_HP, NULL), hp);
    EXPECT_EQ(GetMonData(&gPlayerParty[1], MON_DATA_STATUS, NULL), status);
    EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HP, NULL), 7);
}

static void OpenHealParty(bool32 direct, u16 hp, u32 status)
{
    u16 maxHP = 101, leadHP = 7;
    ResetTasks();
    ClearDma3Requests();
    SetDefaultFontsPointer();
    SaveBlockRogue_ClearData();
    ClearBag();
    ResetBagScrollPositions();
    ZeroPlayerPartyMons();
    gMain.inBattle = FALSE;
    gBattleTypeFlags = 0;
    CreateMon(&gPlayerParty[0], SPECIES_EEVEE, 30, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    CreateMon(&gPlayerParty[1], SPECIES_EEVEE, 30, 31, TRUE, 456, OT_ID_PLAYER_ID, 0);
    SetMonData(&gPlayerParty[0], MON_DATA_HP, &leadHP);
    SetMonData(&gPlayerParty[1], MON_DATA_MAX_HP, &maxHP);
    SetMonData(&gPlayerParty[1], MON_DATA_HP, &hp);
    SetMonData(&gPlayerParty[1], MON_DATA_STATUS, &status);
    CalculatePlayerPartyCount();
    if (direct)
        CB2_OpenQuickHealPartyMenu();
    else
        CB2_PartyMenuFromStartMenu();
    EXPECT(gPartyMenu.exitCallback == CB2_ReturnToFieldWithOpenMenu);
    gPartyMenu.exitCallback = CB2_TestRunner;
    HealFrames(0, 50);
    HealFrames(DPAD_DOWN, 2);
    CheckHealTarget(hp, status);
}

static void CloseHealParty(void)
{
    HealFrames(B_BUTTON, 48);
    EXPECT(gMain.callback2 == CB2_TestRunner);
    SetVBlankCallback(NULL);
    ResetTasks();
    ClearBag();
    ZeroPlayerPartyMons();
}

static void ChooseHealFromMore(void)
{
    HealFrames(A_BUTTON, 2);
    if (!gPartyMenu.subMenuId)
        HealFrames(DPAD_RIGHT, 3);
    EXPECT_EQ(gPartyMenu.subMenuId, 1);
    HealFrames(DPAD_DOWN, 2);
    EXPECT_EQ(Menu_GetCursorPos(), 1);
    HealFrames(A_BUTTON, 1);
}

static void WaitForHealPrompt(void)
{
    EXPECT(IsPartyMenuTextPrinterActive());
    EXPECT_LE(GetStringWidth(FONT_NORMAL, gStringVar4, 0), 28 * 8);
    for (u32 i = 0; i < 240 && IsPartyMenuTextPrinterActive(); ++i)
        HealFrames(0, 1);
    EXPECT(!IsPartyMenuTextPrinterActive());
    HealFrames(0, 2);
    EXPECT_EQ(Menu_GetCursorPos(), 0);
}

// Acknowledge only the result text, never the next Pokémon selection.
static void ConfirmHeal(void)
{
    WaitForHealPrompt();
    HealFrames(A_BUTTON, 1);
    // Animation is visual only. Even a full heal takes at most 24 ticks.
    u16 healed = GetMonData(&gPlayerParty[1], MON_DATA_HP, NULL);
    for (u32 i = 0; i < 24 && !IsPartyMenuTextPrinterActive(); ++i)
    {
        HealFrames(0, 1);
        EXPECT_EQ(GetMonData(&gPlayerParty[1], MON_DATA_HP, NULL), healed);
    }
    EXPECT(IsPartyMenuTextPrinterActive());
    for (u32 i = 0; i < 160 && IsPartyMenuTextPrinterActive(); ++i)
        HealFrames(A_BUTTON, 2);
    EXPECT(!IsPartyMenuTextPrinterActive());
    HealFrames(0, 4);
}

TEST("Kleen Quick Heal shows the dose and stock and honors B and No on the More page")
{
    static const u8 prompt[] = _("Use Potion ×3?\n(5 in Bag)");
    OpenHealParty(FALSE, 60, 0);
    EXPECT(AddBagItem(ITEM_POTION, 5));
    for (u32 i = 0; i < 2; ++i)
    {
        ChooseHealFromMore();
        EXPECT_EQ(StringCompare(gStringVar4, prompt), 0);
        WaitForHealPrompt();
        if (i)
            HealFrames(DPAD_DOWN, 2);
        HealFrames(i ? A_BUTTON : B_BUTTON, 4);
        CheckHealTarget(60, 0);
        EXPECT_EQ(GetItemCountInBag(ITEM_POTION), 5);
    }
    ChooseHealFromMore();
    ConfirmHeal();
    CheckHealTarget(101, 0);
    EXPECT_EQ(GetItemCountInBag(ITEM_POTION), 2);
    CloseHealParty();
}

TEST("Kleen Quick Heal combines Oran Berries and Potions and keeps status treatment separate")
{
    OpenHealParty(TRUE, 41, STATUS1_BURN);
    EXPECT(AddBagItem(ITEM_BURN_HEAL, 1));
    EXPECT(AddBagItem(ITEM_POTION, 4));
    EXPECT(AddBagItem(ITEM_ORAN_BERRY, 2));
    HealFrames(A_BUTTON, 1);
    WaitForHealPrompt();
    HealFrames(B_BUTTON, 4);
    CheckHealTarget(41, STATUS1_BURN);
    EXPECT_EQ(GetItemCountInBag(ITEM_ORAN_BERRY), 2);
    HealFrames(A_BUTTON, 1);
    ConfirmHeal();
    EXPECT_EQ(GetItemCountInBag(ITEM_ORAN_BERRY), 0);
    CheckHealTarget(101, STATUS1_BURN);
    EXPECT_EQ(GetItemCountInBag(ITEM_POTION), 2);
    EXPECT_EQ(GetItemCountInBag(ITEM_BURN_HEAL), 1);
    HealFrames(A_BUTTON, 1);
    ConfirmHeal();
    CheckHealTarget(101, 0);
    EXPECT_EQ(GetItemCountInBag(ITEM_BURN_HEAL), 0);
    CloseHealParty();
}

TEST("Kleen Quick Heal uses each Sitrus Berry's rounded heal for odd max HP")
{
    OpenHealParty(TRUE, 50, 0);
    EXPECT(AddBagItem(ITEM_SITRUS_BERRY, 4));
    HealFrames(A_BUTTON, 1);
    ConfirmHeal();
    CheckHealTarget(101, 0);
    EXPECT_EQ(GetItemCountInBag(ITEM_SITRUS_BERRY), 1);
    CloseHealParty();
}

TEST("Kleen Quick Heal stays on the same target without medicine or when already healthy")
{
    bool32 healthy = FALSE;
    PARAMETRIZE { healthy = FALSE; }
    PARAMETRIZE { healthy = TRUE; }
    OpenHealParty(TRUE, healthy ? 101 : 12, 0);
    if (healthy)
        EXPECT(AddBagItem(ITEM_POTION, 1));
    HealFrames(A_BUTTON, 8);
    EXPECT(!IsPartyMenuTextPrinterActive());
    CheckHealTarget(healthy ? 101 : 12, 0);
    EXPECT_EQ(GetItemCountInBag(ITEM_POTION), healthy ? 1 : 0);
    CloseHealParty();
}

TEST("Kleen Quick Heal selects one revive before offering regular medicine")
{
    bool32 maxRevive = FALSE;
    PARAMETRIZE { maxRevive = FALSE; }
    PARAMETRIZE { maxRevive = TRUE; }
    OpenHealParty(TRUE, 0, 0);
    EXPECT(AddBagItem(ITEM_MAX_REVIVE, 1));
    EXPECT(AddBagItem(ITEM_POTION, 3));
    if (!maxRevive)
        EXPECT(AddBagItem(ITEM_REVIVE, 1));
    HealFrames(A_BUTTON, 1);
    ConfirmHeal();
    CheckHealTarget(maxRevive ? 101 : 50, 0);
    EXPECT_EQ(GetItemCountInBag(ITEM_MAX_REVIVE), maxRevive ? 0 : 1);
    EXPECT_EQ(GetItemCountInBag(ITEM_REVIVE), 0);
    EXPECT_EQ(GetItemCountInBag(ITEM_POTION), 3);
    CloseHealParty();
}

TEST("Kleen Quick Heal picks a matching dedicated cure or berry before Full Heal")
{
    u32 status = 0;
    u16 item = ITEM_NONE;
    PARAMETRIZE { status = STATUS1_SLEEP_TURN(2); item = ITEM_AWAKENING; }
    PARAMETRIZE { status = STATUS1_TOXIC_POISON | STATUS1_TOXIC_TURN(4); item = ITEM_PECHA_BERRY; }
    PARAMETRIZE { status = STATUS1_FREEZE; item = ITEM_ICE_HEAL; }
    PARAMETRIZE { status = STATUS1_FROSTBITE; item = ITEM_ASPEAR_BERRY; }
    PARAMETRIZE { status = STATUS1_PARALYSIS; item = ITEM_CHERI_BERRY; }
    OpenHealParty(TRUE, 101, status);
    EXPECT(AddBagItem(ITEM_FULL_HEAL, 1));
    EXPECT(AddBagItem(item, 1));
    HealFrames(A_BUTTON, 1);
    ConfirmHeal();
    CheckHealTarget(101, 0);
    EXPECT_EQ(GetItemCountInBag(item), 0);
    EXPECT_EQ(GetItemCountInBag(ITEM_FULL_HEAL), 1);
    CloseHealParty();
}

TEST("Kleen Quick Heal uses only one Full Restore for both missing HP and poison")
{
    OpenHealParty(TRUE, 1, STATUS1_POISON);
    EXPECT(AddBagItem(ITEM_FULL_RESTORE, 2));
    HealFrames(A_BUTTON, 1);
    ConfirmHeal();
    CheckHealTarget(101, 0);
    EXPECT_EQ(GetItemCountInBag(ITEM_FULL_RESTORE), 1);
    CloseHealParty();
}

TEST("Kleen Quick Heal keeps the More page usable if only the wrong medicine is available")
{
    OpenHealParty(FALSE, 0, 0);
    EXPECT(AddBagItem(ITEM_POTION, 2));
    ChooseHealFromMore();
    HealFrames(0, 5);
    EXPECT(!IsPartyMenuTextPrinterActive());
    EXPECT(!FuncIsActiveTask(Task_HandleChooseMonInput));
    EXPECT_EQ(gPartyMenu.subMenuId, 1);
    HealFrames(B_BUTTON, 3);
    CheckHealTarget(0, 0);
    EXPECT_EQ(GetItemCountInBag(ITEM_POTION), 2);
    CloseHealParty();
}

TEST("Kleen Quick Heal rejects a stale confirmation when the batch is no longer available")
{
    OpenHealParty(TRUE, 60, 0);
    EXPECT(AddBagItem(ITEM_POTION, 3));
    HealFrames(A_BUTTON, 1);
    WaitForHealPrompt();
    EXPECT(RemoveBagItem(ITEM_POTION, 1));
    HealFrames(A_BUTTON, 4);
    CheckHealTarget(60, 0);
    EXPECT_EQ(GetItemCountInBag(ITEM_POTION), 2);
    CloseHealParty();
}

TEST("Kleen Quick Heal skips Eggs and never consumes their medicine")
{
    u8 egg = TRUE;
    OpenHealParty(TRUE, 20, 0);
    SetMonData(&gPlayerParty[1], MON_DATA_IS_EGG, &egg);
    EXPECT(AddBagItem(ITEM_POTION, 4));
    HealFrames(A_BUTTON, 8);
    EXPECT(!IsPartyMenuTextPrinterActive());
    CheckHealTarget(20, 0);
    EXPECT_EQ(GetItemCountInBag(ITEM_POTION), 4);
    CloseHealParty();
}

TEST("Kleen Quick Heal ranks the actual dose for each Pokemon and favors berries on ties")
{
    u16 maxHP;
    u16 hp;
    u16 first;
    PARAMETRIZE { maxHP = 100; hp = 5; first = ITEM_SITRUS_BERRY; }
    PARAMETRIZE { maxHP = 240; hp = 180; first = ITEM_SITRUS_BERRY; }
    PARAMETRIZE { maxHP = 400; hp = 280; first = ITEM_SUPER_POTION; }
    PARAMETRIZE { maxHP = 400; hp = 394; first = ITEM_SITRUS_BERRY; }
    OpenHealParty(TRUE, 5, 0);
    SetMonData(&gPlayerParty[1], MON_DATA_MAX_HP, &maxHP);
    SetMonData(&gPlayerParty[1], MON_DATA_HP, &hp);
    EXPECT(AddBagItem(ITEM_SITRUS_BERRY, 4));
    EXPECT(AddBagItem(ITEM_SUPER_POTION, 2));
    HealFrames(A_BUTTON, 1);
    ConfirmHeal();
    CheckHealTarget(maxHP, 0);
    // When 60 HP remain in the 400 HP case, both restore exactly
    // that much. A berry wins the last dose after one Super Potion.
    EXPECT_EQ(GetItemCountInBag(ITEM_SUPER_POTION), first == ITEM_SUPER_POTION ? 1 : 2);
    EXPECT_EQ(GetItemCountInBag(ITEM_SITRUS_BERRY), maxHP == 100 ? 0 : 3);
    CloseHealParty();
}

TEST("Kleen Quick Heal checks every item before spending a mixed berry batch")
{
    static const u8 prompt[] = _("Use Oran Berry ×3\n+ Sitrus Berry ×2?");
    OpenHealParty(TRUE, 21, 0);
    EXPECT(AddBagItem(ITEM_ORAN_BERRY, 3));
    EXPECT(AddBagItem(ITEM_SITRUS_BERRY, 2));
    EXPECT(AddBagItem(ITEM_SUPER_POTION, 1));
    HealFrames(A_BUTTON, 1);
    EXPECT_EQ(StringCompare(gStringVar4, prompt), 0);
    WaitForHealPrompt();
    EXPECT(RemoveBagItem(ITEM_SITRUS_BERRY, 1));
    HealFrames(A_BUTTON, 4);
    CheckHealTarget(21, 0);
    EXPECT_EQ(GetItemCountInBag(ITEM_ORAN_BERRY), 3);
    EXPECT_EQ(GetItemCountInBag(ITEM_SITRUS_BERRY), 1);
    EXPECT_EQ(GetItemCountInBag(ITEM_SUPER_POTION), 1);
    CloseHealParty();
}

// Kleen | Both patients and the Egg start with the same needs. The two
// empty slots between identical moves catch PP Ups applied to the wrong row.
static void SetUpHealBatch(void)
{
    u16 hp = 80, maxHp = 100;
    u32 poison = STATUS1_POISON;
    u8 egg = TRUE, bonuses = 2 << 6, pp = 4;
    SaveBlockRogue_ClearData();
    UpdateBagItemsPointers();
    ClearBag();
    ZeroPlayerPartyMons();
    gMain.inBattle = FALSE;
    gBattleTypeFlags = 0;
    for (u32 i = 0; i < 3; ++i)
    {
        struct Pokemon *mon = &gPlayerParty[i];
        CreateMon(mon, SPECIES_EEVEE, 30, 31, TRUE, 123 + i, OT_ID_PLAYER_ID, 0);
        SetMonData(mon, MON_DATA_MAX_HP, &maxHp);
        SetMonData(mon, MON_DATA_HP, &hp);
        SetMonData(mon, MON_DATA_STATUS, &poison);
        SetMonMoveSlot(mon, MOVE_ICE_BEAM, 0);
        SetMonMoveSlot(mon, MOVE_NONE, 1);
        SetMonMoveSlot(mon, MOVE_NONE, 2);
        SetMonMoveSlot(mon, MOVE_ICE_BEAM, 3);
        SetMonData(mon, MON_DATA_PP_BONUSES, &bonuses);
        SetMonData(mon, MON_DATA_PP4, &pp);
    }
    SetMonData(&gPlayerParty[2], MON_DATA_IS_EGG, &egg);
    CalculatePlayerPartyCount();
}

static void CheckBatchMon(u32 slot, u16 hp, u32 status, u8 pp1, u8 pp4)
{
    struct Pokemon *mon = &gPlayerParty[slot];
    EXPECT_EQ(GetMonData(mon, MON_DATA_HP, NULL), hp);
    EXPECT_EQ(GetMonData(mon, MON_DATA_STATUS, NULL), status);
    EXPECT_EQ(GetMonData(mon, MON_DATA_PP1, NULL), pp1);
    EXPECT_EQ(GetMonData(mon, MON_DATA_PP4, NULL), pp4);
}

TEST("Kleen Quick Heal team revives, tops up and cures, using Elixirs only in All mode")
{
    bool8 partial, all = FALSE;
    u32 zero = 0;
    PARAMETRIZE { all = FALSE; }
    PARAMETRIZE { all = TRUE; }
    u8 mode = all ? QUICK_HEAL_TEAM_ALL : QUICK_HEAL_TEAM_HP;
    SetUpHealBatch();
    SetMonData(&gPlayerParty[0], MON_DATA_HP, &zero);
    SetMonData(&gPlayerParty[0], MON_DATA_STATUS, &zero);
    for (u32 i = 0; i < 2; ++i)
        SetMonData(&gPlayerParty[i], MON_DATA_PP1, &zero);
    EXPECT(AddBagItem(ITEM_REVIVE, 1));
    EXPECT(AddBagItem(ITEM_POTION, 5));
    EXPECT(AddBagItem(ITEM_PECHA_BERRY, 2));
    EXPECT(AddBagItem(ITEM_ELIXIR, 3));
    EXPECT(QuickHealTestBatch(mode, 0, FALSE, &partial) && !partial);
    CheckBatchMon(0, 0, 0, 0, 4);
    CheckBatchMon(1, 80, STATUS1_POISON, 0, 4);
    EXPECT(QuickHealTestBatch(mode, 0, TRUE, &partial) && !partial);
    for (u32 i = 0; i < 2; ++i)
        CheckBatchMon(i, 100, 0, all ? 10 : 0, all ? 14 : 4);
    // Nothing else to heal in this mode despite spare stock and a sick Egg.
    EXPECT(!QuickHealTestBatch(mode, 0, TRUE, &partial));
    CheckBatchMon(2, 80, STATUS1_POISON, 10, 4);
    EXPECT_EQ(GetItemCountInBag(ITEM_REVIVE), 0);
    EXPECT_EQ(GetItemCountInBag(ITEM_POTION), 1);
    EXPECT_EQ(GetItemCountInBag(ITEM_PECHA_BERRY), 1);
    EXPECT_EQ(GetItemCountInBag(ITEM_ELIXIR), all ? 1 : 3);
    ClearBag();
    ZeroPlayerPartyMons();
}

TEST("Kleen Quick Heal team PP shares limited stock and leaves HP and status alone")
{
    bool8 partial;
    SetUpHealBatch();
    EXPECT(AddBagItem(ITEM_LEPPA_BERRY, 1));
    EXPECT(AddBagItem(ITEM_POTION, 1));
    EXPECT(AddBagItem(ITEM_PECHA_BERRY, 1));
    EXPECT(QuickHealTestBatch(QUICK_HEAL_TEAM_PP, 0, FALSE, &partial) && partial);
    EXPECT_EQ(GetItemCountInBag(ITEM_LEPPA_BERRY), 1);
    EXPECT(QuickHealTestBatch(QUICK_HEAL_TEAM_PP, 0, TRUE, &partial) && partial);
    EXPECT_EQ(GetItemCountInBag(ITEM_LEPPA_BERRY), 0);
    EXPECT_EQ(GetItemCountInBag(ITEM_POTION), 1);
    EXPECT_EQ(GetItemCountInBag(ITEM_PECHA_BERRY), 1);
    CheckBatchMon(0, 80, STATUS1_POISON, 10, 14);
    CheckBatchMon(1, 80, STATUS1_POISON, 10, 4);
    CheckBatchMon(2, 80, STATUS1_POISON, 10, 4);
    ClearBag();
    ZeroPlayerPartyMons();
}

TEST("Kleen Quick Heal single PP follows strict item priority on the selected slot")
{
    static const u16 items[] = { ITEM_ETHER, ITEM_MAX_ETHER, ITEM_LEPPA_BERRY, ITEM_ELIXIR, ITEM_MAX_ELIXIR };
    bool8 partial;
    u8 pp = 4;
    SetUpHealBatch();
    for (u32 i = 0; i < ARRAY_COUNT(items); ++i)
        EXPECT(AddBagItem(items[i], 1));
    // Restore the same ten missing PP five times. Each pass must spend
    // exactly the next item and keep all lower-priority choices in the bag.
    for (u32 i = 0; i < ARRAY_COUNT(items); ++i)
    {
        SetMonData(&gPlayerParty[1], MON_DATA_PP4, &pp);
        EXPECT(QuickHealTestBatch(QUICK_HEAL_MON_PP, 1, TRUE, &partial) && !partial);
        CheckBatchMon(1, 80, STATUS1_POISON, 10, 14);
        CheckBatchMon(0, 80, STATUS1_POISON, 10, 4);
        for (u32 j = 0; j < ARRAY_COUNT(items); ++j)
            EXPECT_EQ(GetItemCountInBag(items[j]), j > i);
    }
    ClearBag();
    ZeroPlayerPartyMons();
}

TEST("Kleen Quick Heal dropdown wraps both ways and all choices fit the panel")
{
    SetDefaultFontsPointer();
    EXPECT(QuickHealTestMenu());
}

TEST("Kleen Quick Heal previews all five PP items in reverse without changing consumption")
{
    static const u16 items[] = { ITEM_ETHER, ITEM_MAX_ETHER, ITEM_LEPPA_BERRY, ITEM_ELIXIR, ITEM_MAX_ELIXIR };
    struct QuickHealPreview view = {0};
    u8 zero = 0;
    SetUpHealBatch();
    // The lead needs ten PP in each slot. The last slot has two PP Ups
    // and four PP left. Only the teammate needs the fifth item.
    for (u32 slot = 0; slot < 3; ++slot)
    {
        SetMonMoveSlot(&gPlayerParty[0], MOVE_ICE_BEAM, slot);
        SetMonData(&gPlayerParty[0], MON_DATA_PP1 + slot, &zero);
    }
    for (u32 i = 0; i < ARRAY_COUNT(items); ++i)
        EXPECT(AddBagItem(items[i], 1));
    QuickHealPrepare(&view, QUICK_HEAL_TEAM_PP, 0);
    EXPECT_EQ(view.size, ARRAY_COUNT(items));
    EXPECT_EQ(view.total, ARRAY_COUNT(items));
    for (u32 i = 0; i < view.size; ++i)
    {
        const struct QuickDose *dose = QuickHealPreviewDose(&view, i);
        EXPECT(dose != NULL);
        EXPECT_EQ(dose->item, items[view.size - 1 - i]);
        EXPECT_EQ(dose->count, 1);
        EXPECT_EQ(view.doses[i].item, items[i]);
        EXPECT_EQ(GetItemCountInBag(items[i]), 1);
    }
    EXPECT(QuickHealPreviewDose(&view, view.size) == NULL);
    EXPECT(QuickHealCommit(&view));
    EXPECT(QuickHealPreviewDose(&view, 0) == NULL);
    for (u32 i = 0; i < ARRAY_COUNT(items); ++i)
        EXPECT_EQ(GetItemCountInBag(items[i]), 0);
    for (u32 i = 0; i < 2; ++i)
        CheckBatchMon(i, 80, STATUS1_POISON, 10, 14);
    ClearBag();
    ZeroPlayerPartyMons();
}

TEST("Kleen Quick Heal previews the largest actual HP dose first and reverses berry ties")
{
    struct QuickHealPreview view = {0};
    u32 zero = 0;
    bool8 tie = FALSE;
    PARAMETRIZE { tie = FALSE; }
    PARAMETRIZE { tie = TRUE; }
    SetUpHealBatch();
    // Three Orans heal more in total than a Sitrus, but each heals ten.
    // The teammate needs just five, so the final Super Potion ranks last.
    // At 240 max HP both Sitrus and Super Potion instead heal exactly 60.
    u16 maxHp = tie ? 240 : 100, hp = tie ? 120 : 45, otherHp = tie ? 100 : 95;
    SetMonData(&gPlayerParty[0], MON_DATA_MAX_HP, &maxHp);
    SetMonData(&gPlayerParty[0], MON_DATA_HP, &hp);
    SetMonData(&gPlayerParty[1], MON_DATA_HP, &otherHp);
    for (u32 i = 0; i < 2; ++i)
        SetMonData(&gPlayerParty[i], MON_DATA_STATUS, &zero);
    if (!tie)
        EXPECT(AddBagItem(ITEM_ORAN_BERRY, 3));
    EXPECT(AddBagItem(ITEM_SITRUS_BERRY, 1));
    EXPECT(AddBagItem(ITEM_SUPER_POTION, 1));
    QuickHealPrepare(&view, QUICK_HEAL_TEAM_HP, 0);
    EXPECT_EQ(view.size, tie ? 2 : 3);
    EXPECT_EQ(view.total, tie ? 2 : 5);
    EXPECT_EQ(view.doses[0].item, tie ? ITEM_SITRUS_BERRY : ITEM_ORAN_BERRY);
    EXPECT_EQ(QuickHealPreviewDose(&view, 0)->item, tie ? ITEM_SUPER_POTION : ITEM_SITRUS_BERRY);
    EXPECT_EQ(QuickHealPreviewDose(&view, 1)->item, tie ? ITEM_SITRUS_BERRY : ITEM_ORAN_BERRY);
    EXPECT_EQ(QuickHealPreviewDose(&view, 1)->count, tie ? 1 : 3);
    if (!tie)
        EXPECT_EQ(QuickHealPreviewDose(&view, 2)->item, ITEM_SUPER_POTION);
    EXPECT(QuickHealCommit(&view));
    CheckBatchMon(0, maxHp, 0, 10, 4);
    CheckBatchMon(1, 100, 0, 10, 4);
    ClearBag();
    ZeroPlayerPartyMons();
}

TEST("Kleen Quick Heal refuses a stale team preview or a repeated purchase")
{
    struct QuickHealPreview view = {0};
    u8 pp = 9;
    SetUpHealBatch();
    EXPECT(AddBagItem(ITEM_ETHER, 2));
    QuickHealPrepare(&view, QUICK_HEAL_TEAM_PP, 0);
    EXPECT_EQ(view.total, 2);
    EXPECT(RemoveBagItem(ITEM_ETHER, 1));
    EXPECT(!QuickHealCommit(&view));
    CheckBatchMon(0, 80, STATUS1_POISON, 10, 4);
    EXPECT_EQ(GetItemCountInBag(ITEM_ETHER), 1);
    // A changed patient also invalidates a preview, even if the
    // previously offered quantity is still in the Bag.
    QuickHealPrepare(&view, QUICK_HEAL_TEAM_PP, 0);
    SetMonData(&gPlayerParty[1], MON_DATA_PP1, &pp);
    EXPECT(!QuickHealCommit(&view));
    EXPECT_EQ(GetItemCountInBag(ITEM_ETHER), 1);
    QuickHealPrepare(&view, QUICK_HEAL_TEAM_PP, 0);
    EXPECT(view.partial && QuickHealCommit(&view));
    EXPECT(!QuickHealCommit(&view));
    EXPECT_EQ(GetItemCountInBag(ITEM_ETHER), 0);
    CheckBatchMon(0, 80, STATUS1_POISON, 10, 14);
    CheckBatchMon(1, 80, STATUS1_POISON, 9, 4);
    ClearBag();
    ZeroPlayerPartyMons();
}

TEST("Kleen Quick Heal PP picker shows its result in VRAM even when no item can be used")
{
    bool8 full = FALSE;
    PARAMETRIZE { full = FALSE; }
    PARAMETRIZE { full = TRUE; }
    ResetTasks();
    ClearDma3Requests();
    SetDefaultFontsPointer();
    SetUpHealBatch();
    ResetBagScrollPositions();
    if (full)
        HealPlayerParty();
    CB2_OpenQuickHealPPPicker();
    gPartyMenu.exitCallback = CB2_TestRunner;
    HealFrames(0, 55);
    EXPECT(FuncIsActiveTask(Task_HandleChooseMonInput));
    HealFrames(A_BUTTON, 1);
    // The test save can use slow text. Wait for the longer empty-Bag
    // message to finish before sending B to acknowledge it.
    for (u32 i = 0; i < 240 && IsPartyMenuTextPrinterActive(); ++i)
        HealFrames(0, 1);
    // The party message window follows the six party slots. Checking
    // the text buffer alone misses a fully printed yet invisible result.
    u32 bg = GetWindowAttribute(PARTY_SIZE, WINDOW_BG);
    u32 x = GetWindowAttribute(PARTY_SIZE, WINDOW_TILEMAP_LEFT);
    u32 y = GetWindowAttribute(PARTY_SIZE, WINDOW_TILEMAP_TOP);
    const volatile u16 *map = (const volatile u16 *)BG_SCREEN_ADDR(GetBgAttribute(bg, BG_ATTR_MAPBASEINDEX));
    EXPECT_EQ(map[y * 32 + x] & 0x3FF, GetWindowAttribute(PARTY_SIZE, WINDOW_BASE_BLOCK));
    EXPECT(!IsPartyMenuTextPrinterActive());
    HealFrames(B_BUTTON, 4);
    EXPECT(FuncIsActiveTask(Task_HandleChooseMonInput));
    CloseHealParty();
}
