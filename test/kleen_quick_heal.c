#include "global.h"
#include "test/test.h"
#include "battle.h"
#include "dma3.h"
#include "item.h"
#include "item_menu.h"
#include "menu.h"
#include "overworld.h"
#include "palette.h"
#include "party_menu.h"
#include "pokemon.h"
#include "rogue_save.h"
#include "string_util.h"
#include "text.h"
#include "constants/battle.h"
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
