#include "global.h"
#include "test/test.h"
#include "party_menu.h"
#include "item_icon.h"
#include "decompress.h"
#include "constants/party_menu.h"
#include "dma3.h"
#include "menu.h"
#include "palette.h"
#include "text.h"
#include "string_util.h"
#include "battle_tweaks.h"
#include "event_data.h"
#include "innate_options.h"
#include "constants/abilities.h"

extern void TestInitPartyItemPreview(u8 *markers);  /* HELD_ITEM_CURSOR PARTY_SHORTCUTS */
extern u8 TestUpdatePartyItemPreview(void);
extern void TestClosePartyItemPreview(void);

static u8 CheckIcon(u16 item)
{
    u32 pixels[0x120 / 4];
    u32 row;
    u8 id = TestUpdatePartyItemPreview();
    EXPECT(id < MAX_SPRITES);
    EXPECT(gSprites[id].inUse && !gSprites[id].invisible);
    LZDecompressWram(GetItemIconPicOrPalette(item, 0), pixels);
    for (row = 0; row < 3; row++)
        EXPECT_EQ(memcmp((u8 *)OBJ_VRAM0 + gSprites[id].oam.tileNum * 32 + row * 128,
                         pixels + row * 24, 96), 0);
    return id;
}

TEST("Kleen party cursor draws the actual item, restores badges and releases graphics")  /* HELD_ITEM_CURSOR PARTY_SHORTCUTS */
{
    u8 markers[PARTY_SIZE];
    u8 id;
    u16 tag;
    u16 items[] = { ITEM_FLAME_ORB, ITEM_AIR_BALLOON, ITEM_NONE };  /* HIT_ITEM_TRIGGERS */
    u32 i;

    ResetSpriteData();
    FreeAllSpritePalettes();
    ZeroPlayerPartyMons();
    for (i = 0; i < ARRAY_COUNT(items); i++)
    {
        gPlayerParty[i].box.species = SPECIES_GENGAR;
        SetMonData(&gPlayerParty[i], MON_DATA_HELD_ITEM, &items[i]);
    }
    TestInitPartyItemPreview(markers);
    EXPECT_EQ(gPlayerPartyCount, ARRAY_COUNT(items));
    id = CheckIcon(ITEM_FLAME_ORB);
    tag = GetSpriteTileTagByTileStart(gSprites[id].oam.tileNum);
    EXPECT_NE(tag, TAG_NONE);
    EXPECT_EQ(TestUpdatePartyItemPreview(), id);
    EXPECT(gSprites[markers[0]].invisible && !gSprites[markers[1]].invisible);

    gPartyMenu.slotId = 1;
    CheckIcon(ITEM_AIR_BALLOON);
    EXPECT(!gSprites[markers[0]].invisible && gSprites[markers[1]].invisible);
    gPartyMenu.slotId = 2;
    EXPECT_EQ(TestUpdatePartyItemPreview(), SPRITE_NONE);
    EXPECT(!gSprites[markers[1]].invisible && gSprites[markers[2]].invisible);
    gPartyMenu.action = PARTY_ACTION_SWITCH;
    gPartyMenu.slotId2 = 0;
    CheckIcon(ITEM_FLAME_ORB);
    SetMonData(&gPlayerParty[0], MON_DATA_HELD_ITEM, &items[2]);
    EXPECT_EQ(TestUpdatePartyItemPreview(), SPRITE_NONE);
    EXPECT(gSprites[markers[0]].invisible);
    gPartyMenu.slotId2 = PARTY_SIZE + 1;
    EXPECT_EQ(TestUpdatePartyItemPreview(), SPRITE_NONE);
    gPartyMenu.slotId2 = 1;
    CheckIcon(ITEM_AIR_BALLOON);
    TestClosePartyItemPreview();
    EXPECT_EQ(GetSpriteTileStartByTag(tag), TAG_NONE);
    EXPECT_EQ(IndexOfSpritePaletteTag(tag), 0xFF);
}

// Kleen: Leftovers in the last slot crosses the top of WIN_MSG.
// The BG2 window has priority 0. Keep the preview on the same plane
// as its badge, ahead of the party icon (subpriority 4).
TEST("Kleen party sixth slot Leftovers stays beneath dialogue when the cursor moves back")  /* HELD_ITEM_CURSOR PARTY_SHORTCUTS */
{
    u8 markers[PARTY_SIZE];
    u32 i;
    u16 item = ITEM_LEFTOVERS;
    ResetSpriteData();
    FreeAllSpritePalettes();
    ZeroPlayerPartyMons();
    for (i = 0; i < PARTY_SIZE; ++i)
    {
        gPlayerParty[i].box.species = SPECIES_GENGAR;
        SetMonData(&gPlayerParty[i], MON_DATA_HELD_ITEM, &item);
    }
    TestInitPartyItemPreview(markers);
    for (i = 0; i < 3; ++i)
    {
        u8 id;
        gPartyMenu.slotId = (i == 1) ? 0 : PARTY_SIZE - 1;
        id = CheckIcon(item);
        EXPECT_EQ((u32)gSprites[id].oam.priority, 1);
        EXPECT_EQ((u32)gSprites[id].oam.priority, (u32)gSprites[markers[gPartyMenu.slotId]].oam.priority);
        EXPECT(gSprites[id].subpriority < 4);
        EXPECT_EQ(TestUpdatePartyItemPreview(), id);
    }
    TestClosePartyItemPreview();
}

// Kleen: run the real input handler and flush the field UI after every key.
extern void TestSetupPartyMoves(void);

static void PartyKey(u16 key)
{
    gMain.newKeys = gMain.newAndRepeatedKeys = key;
    gTasks[0].func(0);
    gMain.newKeys = gMain.newAndRepeatedKeys = 0;
    TestUpdatePartyItemPreview();
    DoScheduledBgTilemapCopiesToVram();
    while (CheckForSpaceForDma3Request(-1) != 0)
        ProcessDma3Requests();
}

static void SetupPartyMoves(u16 a, u16 b, u16 itemA, u16 itemB)
{
    ResetTasks();
    ResetSpriteData();
    ResetPaletteFade();
    FreeAllSpritePalettes();
    ClearDma3Requests();
    ClearScheduledBgCopiesToVram();
    SetDefaultFontsPointer();
    ZeroPlayerPartyMons();
    gMain.inBattle = FALSE;
    CreateMon(&gPlayerParty[0], a, 30, 20, TRUE, 123, OT_ID_PLAYER_ID, 0);
    CreateMon(&gPlayerParty[1], b, 30, 20, TRUE, 456, OT_ID_PLAYER_ID, 0);
    SetMonData(&gPlayerParty[0], MON_DATA_HELD_ITEM, &itemA);
    SetMonData(&gPlayerParty[1], MON_DATA_HELD_ITEM, &itemB);
    TestSetupPartyMoves();
    EXPECT_EQ(CreateTask(Task_HandleChooseMonInput, 0), 0);
    PartyKey(0);
    EXPECT(GetStringWidth(FONT_NORMAL, gStringVar4, 0) <= 21 * 8);
}

static u16 HeldAt(u8 slot)
{
    return GetMonData(&gPlayerParty[slot], MON_DATA_HELD_ITEM, NULL);
}

TEST("Kleen party Select moves into an empty slot and B cancels without closing")  /* PARTY_SHORTCUTS */
{
    struct Pokemon saved[2];
    SetupPartyMoves(SPECIES_CHARIZARD, SPECIES_KYUREM, ITEM_LEFTOVERS, ITEM_NONE);
    memcpy(saved, gPlayerParty, sizeof(saved));
    PartyKey(SELECT_BUTTON);
    EXPECT_EQ(gPartyMenu.action, PARTY_ACTION_SWITCH);
    EXPECT(GetStringWidth(FONT_NORMAL, gStringVar4, 0) <= 21 * 8);
    PartyKey(DPAD_DOWN);
    EXPECT_EQ(gPartyMenu.slotId2, 1);
    EXPECT_EQ(TestUpdatePartyItemPreview(), SPRITE_NONE);
    PartyKey(B_BUTTON);
    EXPECT_EQ(gPartyMenu.action, PARTY_ACTION_CHOOSE_MON);
    EXPECT_EQ(memcmp(saved, gPlayerParty, sizeof(saved)), 0);
    EXPECT(gTasks[0].func == Task_HandleChooseMonInput);
    PartyKey(SELECT_BUTTON);
    EXPECT_EQ(gPartyMenu.action, PARTY_ACTION_CHOOSE_MON);
    PartyKey(DPAD_UP);
    PartyKey(SELECT_BUTTON);
    PartyKey(DPAD_DOWN);
    PartyKey(A_BUTTON);
    EXPECT_EQ(HeldAt(0), ITEM_NONE);
    EXPECT_EQ(HeldAt(1), ITEM_LEFTOVERS);
    CheckIcon(ITEM_LEFTOVERS);
    TestClosePartyItemPreview();
}

TEST("Kleen party Select swaps in place and updates both item-dependent forms")  /* PARTY_SHORTCUTS */
{
    SetupPartyMoves(SPECIES_DIALGA_ORIGIN, SPECIES_DIALGA, ITEM_ADAMANT_CRYSTAL, ITEM_LEFTOVERS);
    PartyKey(SELECT_BUTTON);
    PartyKey(DPAD_DOWN);
    CheckIcon(ITEM_LEFTOVERS);
    PartyKey(SELECT_BUTTON);
    EXPECT_EQ(gPartyMenu.action, PARTY_ACTION_CHOOSE_MON);
    EXPECT_EQ(HeldAt(0), ITEM_LEFTOVERS);
    EXPECT_EQ(HeldAt(1), ITEM_ADAMANT_CRYSTAL);
    EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_SPECIES, NULL), SPECIES_DIALGA);
    EXPECT_EQ(GetMonData(&gPlayerParty[1], MON_DATA_SPECIES, NULL), SPECIES_DIALGA_ORIGIN);
    EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_PERSONALITY, NULL), 123);
    CheckIcon(ITEM_ADAMANT_CRYSTAL);
    PartyKey(DPAD_UP);
    CheckIcon(ITEM_LEFTOVERS);
    TestClosePartyItemPreview();
}

TEST("Kleen party L and R use normal sliding swaps and B leaves both records intact")  /* PARTY_SHORTCUTS */
{
    struct Pokemon saved[2];
    u32 frame;
    SetupPartyMoves(SPECIES_ZEKROM, SPECIES_KYUREM, ITEM_LEFTOVERS, ITEM_AIR_BALLOON);
    memcpy(saved, gPlayerParty, sizeof(saved));
    PartyKey(L_BUTTON | A_BUTTON); // L=A option
    EXPECT_EQ(gPartyMenu.action, PARTY_ACTION_SWITCH);
    EXPECT(GetStringWidth(FONT_NORMAL, gStringVar4, 0) <= 21 * 8);
    PartyKey(DPAD_DOWN);
    PartyKey(B_BUTTON);
    EXPECT_EQ(memcmp(saved, gPlayerParty, sizeof(saved)), 0);
    PartyKey(R_BUTTON);
    PartyKey(DPAD_UP);
    PartyKey(L_BUTTON);
    EXPECT_EQ(gPartyMenu.action, PARTY_ACTION_SWITCHING);
    for (frame = 0; frame < 60 && gPartyMenu.action == PARTY_ACTION_SWITCHING; frame++)
        PartyKey(0);
    EXPECT_EQ(gPartyMenu.action, PARTY_ACTION_CHOOSE_MON);
    EXPECT_EQ(memcmp(&saved[1], &gPlayerParty[0], sizeof(saved[1])), 0);
    EXPECT_EQ(memcmp(&saved[0], &gPlayerParty[1], sizeof(saved[0])), 0);
    CheckIcon(ITEM_AIR_BALLOON);
    TestClosePartyItemPreview();
}

TEST("Kleen party shortcuts respect battle and bag targeting, Eggs and Cancel")  /* PARTY_SHORTCUTS */
{
    u8 egg = TRUE;
    SetupPartyMoves(SPECIES_GENGAR, SPECIES_KYUREM, ITEM_FLAME_ORB, ITEM_NONE);
    gMain.inBattle = TRUE;
    PartyKey(SELECT_BUTTON);
    EXPECT_EQ(gPartyMenu.action, PARTY_ACTION_CHOOSE_MON);
    gMain.inBattle = FALSE;
    gPartyMenu.menuType = PARTY_MENU_TYPE_IN_BATTLE;
    PartyKey(R_BUTTON);
    EXPECT_EQ(gPartyMenu.action, PARTY_ACTION_CHOOSE_MON);
    gPartyMenu.menuType = PARTY_MENU_TYPE_FIELD;
    gPartyMenu.action = PARTY_ACTION_GIVE_ITEM;
    PartyKey(SELECT_BUTTON);
    EXPECT_EQ(gPartyMenu.action, PARTY_ACTION_GIVE_ITEM);
    gPartyMenu.action = PARTY_ACTION_CHOOSE_MON;
    gPartyMenu.slotId = 0;
    SetMonData(&gPlayerParty[1], MON_DATA_IS_EGG, &egg);
    PartyKey(SELECT_BUTTON);
    PartyKey(DPAD_DOWN);
    PartyKey(A_BUTTON);
    EXPECT_EQ(gPartyMenu.action, PARTY_ACTION_SWITCH);
    PartyKey(DPAD_DOWN);
    EXPECT_EQ(gPartyMenu.slotId2, PARTY_SIZE + 1);
    PartyKey(A_BUTTON);
    EXPECT_EQ(gPartyMenu.action, PARTY_ACTION_CHOOSE_MON);
    EXPECT_EQ(HeldAt(0), ITEM_FLAME_ORB);
    EXPECT_EQ(HeldAt(1), ITEM_NONE);
    TestClosePartyItemPreview();
}

// Kleen: an L/R repeat event has no fresh press. The old scroll shortcut
// must not select a different target under a held shoulder button.  [PARTY_SHORTCUTS]
TEST("Kleen party shoulder repeat stays put and B has priority over confirmation")  /* PARTY_SHORTCUTS */
{
    u32 oldMode = gSaveBlockPlayerPtr->optionsButtonMode;  /* FOUR_SAVE_BLOCKS */
    SetupPartyMoves(SPECIES_GENGAR, SPECIES_KYUREM, ITEM_FLAME_ORB, ITEM_NONE);
    gSaveBlockPlayerPtr->optionsButtonMode = OPTIONS_BUTTON_MODE_LR;
    PartyKey(R_BUTTON);
    gMain.newAndRepeatedKeys = R_BUTTON;
    Task_HandleChooseMonInput(0);
    gMain.newAndRepeatedKeys = 0;
    EXPECT_EQ(gPartyMenu.action, PARTY_ACTION_SWITCH);
    EXPECT_EQ(gPartyMenu.slotId2, 0);
    PartyKey(DPAD_DOWN);
    PartyKey(R_BUTTON | B_BUTTON);
    EXPECT_EQ(gPartyMenu.action, PARTY_ACTION_CHOOSE_MON);
    EXPECT_EQ(HeldAt(0), ITEM_FLAME_ORB);
    EXPECT_EQ(HeldAt(1), ITEM_NONE);
    gSaveBlockPlayerPtr->optionsButtonMode = oldMode;
    TestClosePartyItemPreview();
}

// Kleen | Relearn and Evolve can add rows above the choices. Count up
// from Cancel and More, then let the real message task open Yes/No.
static void ChooseCustomTrait(bool32 innate, const u8 *prompt, u16 answer)
{
    struct Pokemon before = gPlayerParty[0];
    PartyKey(A_BUTTON);
    for (u32 i = 0; i < (innate ? 3 : 4); ++i)
        PartyKey(DPAD_UP);
    PartyKey(A_BUTTON);
    EXPECT(IsPartyMenuTextPrinterActive());
    EXPECT_EQ(StringCompare(gStringVar4, prompt), 0);
    EXPECT(GetStringWidth(FONT_NORMAL, gStringVar4, 0) <= 28 * 8);
    for (u32 i = 0; i < 300 && IsPartyMenuTextPrinterActive(); ++i)
    {
        RunTasks();
        while (CheckForSpaceForDma3Request(-1) != 0)
            ProcessDma3Requests();
    }
    EXPECT(!IsPartyMenuTextPrinterActive());
    PartyKey(0);
    EXPECT_EQ(Menu_GetCursorPos(), 0);
    EXPECT_EQ(memcmp(&before, gPlayerParty, sizeof(before)), 0);
    if (answer == DPAD_DOWN)
        PartyKey(DPAD_DOWN);
    PartyKey(answer == B_BUTTON ? B_BUTTON : A_BUTTON);
    PartyKey(0);
    EXPECT(gTasks[0].func == Task_HandleChooseMonInput);
    EXPECT_EQ(gPartyMenu.slotId, 0);
    if (answer != A_BUTTON)
        EXPECT_EQ(memcmp(&before, gPlayerParty, sizeof(before)), 0);
}

TEST("Kleen custom traits show the proposed choice, cancel on B or No and reopen after applying")
{
    static const u8 abilityOff[] = _("Turn custom ability Off?\nUse Blaze.");
    static const u8 innateOff[] = _("Turn custom innate Off?\nTurboblaze (locked)");
    static const u8 abilityOn[] = _("Turn custom ability On?\nUse Punk Rock.");
    static const u8 innateOn[] = _("Turn custom innate On?\nPixilate (locked)");
    struct Pokemon *mon = gPlayerParty;
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    SetBattleTweak(TWEAK_NO_INNATES, FALSE);
    SetAllInnatesEnabled(FALSE);
    SetupPartyMoves(SPECIES_CHARMANDER, SPECIES_KYUREM, ITEM_LEFTOVERS, ITEM_NONE);
    mon->box.abilityNum = 0;
    mon->box.traits.ability = ABILITY_PUNK_ROCK;
    mon->box.traits.customInnate = TRUE;
    mon->box.traits.innate = ABILITY_PIXILATE;
    struct Pokemon original = *mon;
    ChooseCustomTrait(FALSE, abilityOff, B_BUTTON);
    ChooseCustomTrait(TRUE, innateOff, DPAD_DOWN);
    ChooseCustomTrait(FALSE, abilityOff, A_BUTTON);
    EXPECT_EQ(GetMonAbility(mon), ABILITY_BLAZE);
    EXPECT_EQ(GetInnateToUnlock(mon), ABILITY_PIXILATE);
    ChooseCustomTrait(TRUE, innateOff, A_BUTTON);
    EXPECT_EQ(GetInnateToUnlock(mon), ABILITY_TURBOBLAZE);
    EXPECT(!mon->box.innateActive);
    ChooseCustomTrait(FALSE, abilityOn, A_BUTTON);
    ChooseCustomTrait(TRUE, innateOn, A_BUTTON);
    EXPECT_EQ(memcmp(&original, mon, sizeof(original)), 0);
    CheckIcon(ITEM_LEFTOVERS);
    TestClosePartyItemPreview();
}
