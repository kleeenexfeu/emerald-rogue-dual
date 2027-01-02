#include "global.h"
#include "config/summary_layout.h"
#include "test/test.h"
#include "battle.h"
#include "battle_gfx_sfx_util.h"
#include "battle_tweaks.h"
#include "bg.h"
#include "dma3.h"
#include "main.h"
#include "move_relearner.h"
#include "event_data.h"
#include "overworld.h"
#include "party_menu.h"
#include "rogue_save.h"
#include "rogue_safari.h"
#include "pokemon.h"
#include "palette.h"
#include "pokemon_summary_screen.h"
#include "region_map.h"
#include "sprite.h"
#include "constants/region_map_sections.h"
#include "task.h"
#include "constants/battle.h"
#include "text.h"
#include "constants/moves.h"

// Kleen | Drive the actual summary callbacks, including the page printers
// and BG transfers. Stop before calling the test runner recursively.
static void SummaryFrames(u16 key, u32 frames)
{
    while (frames-- && gMain.callback2 != CB2_TestRunner && gMain.callback2 != CB2_ReturnToField)
    {
        gMain.newKeys = gMain.newAndRepeatedKeys = key;
        gMain.callback2();
        // Kleen | Let the normal VBlank handler finish the page transfers
        // before looking at VRAM or sending the next input.
        gMain.newKeys = gMain.newAndRepeatedKeys = 0;
        key = 0;
        VBlankIntrWait();
    }
}

// Kleen | Exercise every route with both tilemaps and window layouts.
static void ChooseSummaryLayout(void)
{
    bool32 single = FALSE;
    PARAMETRIZE { single = FALSE; }
    PARAMETRIZE { single = TRUE; }
    SetBattleTweak(TWEAK_NO_INNATES, single);
}

static void OpenSummary(bool32 relearn)
{
    struct Pokemon *mon = &gPlayerParty[0];
    ChooseSummaryLayout();
    ResetTasks();
    ClearDma3Requests();
    SetDefaultFontsPointer();
    ZeroPlayerPartyMons();
    gMain.inBattle = FALSE;
    CreateMon(mon, SPECIES_VENIPEDE, 25, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    SetMonMoveSlot(mon, MOVE_BUG_BITE, 0);
    SetMonMoveSlot(mon, MOVE_SPORE, 1);
    SetMonMoveSlot(mon, MOVE_POISON_STING, 2);
    SetMonMoveSlot(mon, MOVE_DEFENSE_CURL, 3);
    CalculatePlayerPartyCount();
    if (relearn)
    {
        u32 status = STATUS1_POISON;
        SetMonData(mon, MON_DATA_STATUS, &status);
        ShowSelectMovePokemonSummaryScreen(mon, 0, 0, CB2_TestRunner, MOVE_VENOSHOCK);
    }
    else
        ShowPokemonSummaryScreen(SUMMARY_MODE_NORMAL, mon, 0, 0, CB2_TestRunner);
    SummaryFrames(0, 40);
    EXPECT(gMain.callback2 != CB2_TestRunner);
    EXPECT(!gPaletteFade.active);
}

static void CloseSummary(u16 key)
{
    SummaryFrames(key, 40);
    EXPECT(gMain.callback2 == CB2_TestRunner);
    SetBattleTweak(TWEAK_NO_INNATES, FALSE);
    SetVBlankCallback(NULL);
    ResetTasks();
}

#define MAP_TILES (32 * 20)

static u16 SummaryTile(u32 index)
{
    const volatile u16 *map = (const volatile u16 *)BG_SCREEN_ADDR(31);
    u16 entry = map[index];
    // Clearing a window leaves palette bits on transparent tile zero.
    return (entry & 0x3FF) ? entry : 0;
}

static void ReadSummaryMap(u16 *tiles)
{
    u32 i;
    for (i = 0; i < MAP_TILES; i++)
        tiles[i] = SummaryTile(i);
}

static void CheckSummaryMap(const u16 *expected)
{
    u32 i;
    for (i = 0; i < MAP_TILES; i++)
        EXPECT_EQ(SummaryTile(i), expected[i]);
}

TEST("Kleen summary relearning restores Skills and Moves after viewing Info")
{
    u16 moves[MAP_TILES], skills[MAP_TILES];
    u32 i;
    OpenSummary(TRUE);
    SummaryFrames(DPAD_DOWN, 2);
    ReadSummaryMap(moves);
    EXPECT_NE(moves[15 * 32 + 10], 0); // Description
    for (i = 0; i < 2; i++)
    {
        SummaryFrames(DPAD_LEFT, 12);
        if (i == 0)
        {
            ReadSummaryMap(skills);
            EXPECT_NE(skills[7 * 32 + 16], 0); // Stats
            EXPECT_NE(skills[0], moves[0]); // Page title
        }
        else
            CheckSummaryMap(skills);
        SummaryFrames(DPAD_LEFT, 12);
        EXPECT_NE(SummaryTile(14 * 32 + 22), 0); // Memo
        SummaryFrames(DPAD_RIGHT, 12);
        CheckSummaryMap(skills);
        SummaryFrames(DPAD_RIGHT, 12);
        CheckSummaryMap(moves);
    }
    CloseSummary(A_BUTTON);
    EXPECT_EQ(GetMoveSlotToReplace(), 1);
}

TEST("Kleen summary cancelling from Info keeps all four moves")
{
    struct Pokemon saved;
    OpenSummary(TRUE);
    saved = gPlayerParty[0];
    SummaryFrames(DPAD_LEFT, 12);
    SummaryFrames(DPAD_LEFT, 12);
    EXPECT_NE(SummaryTile(14 * 32 + 22), 0); // Memo
    CloseSummary(B_BUTTON);
    EXPECT_EQ(GetMoveSlotToReplace(), MAX_MON_MOVES);
    EXPECT_EQ(memcmp(&saved, &gPlayerParty[0], sizeof(saved)), 0);
}

TEST("Kleen summary ordinary party pages return to the original Info layout")
{
    u16 info[MAP_TILES];
    OpenSummary(FALSE);
    ReadSummaryMap(info);
    EXPECT_NE(info[14 * 32 + 22], 0);
    SummaryFrames(DPAD_RIGHT, 12);
    EXPECT_NE(SummaryTile(0), info[0]);
    SummaryFrames(DPAD_RIGHT, 12);
    EXPECT_NE(SummaryTile(4 * 32 + 15), 0); // First move
    EXPECT_EQ(SummaryTile(15 * 32 + 10), 0); // No description yet
    SummaryFrames(DPAD_LEFT, 12);
    SummaryFrames(DPAD_LEFT, 12);
    CheckSummaryMap(info);
    CloseSummary(B_BUTTON);
}

// Kleen | The ball can still be alive but behind an opaque page. Check
// the two visible screen blocks as well as the priority-3 sprite itself.
static bool32 SummaryHasSprite(s16 x, s16 y)
{
    u32 i;
    for (i = 0; i < MAX_SPRITES; ++i)
        if (gSprites[i].inUse && !gSprites[i].invisible && gSprites[i].x == x && gSprites[i].y == y)
            return TRUE;
    return FALSE;
}

static void CheckPortrait(void)
{
    u32 bg, x, y;
    EXPECT(SummaryHasSprite(16, 136));
    for (bg = 1; bg <= 2; ++bg)
    {
        u32 block = GetBgAttribute(bg, BG_ATTR_MAPBASEINDEX) + ((GetBgX(bg) >> 16) & 1);
        const volatile u16 *map = (const volatile u16 *)BG_SCREEN_ADDR(block);
        for (y = 16; y < 18; ++y)
            for (x = 1; x < 3; ++x)
                EXPECT_EQ(map[y * 32 + x] & 0x3FF, 0);
    }
    EXPECT_NE(SummaryTile(14 * 32 + 1), 0); // Species
    EXPECT_NE(SummaryTile(16 * 32 + 4), 0); // Level
    EXPECT_NE(SummaryTile(18 * 32), 0); // Status
}

TEST("Kleen summary keeps the ball clear on the first Info visit and after cycling stats")
{
    u32 i;
    OpenSummary(TRUE);
    for (i = 0; i < 2; ++i)
    {
        SummaryFrames(DPAD_LEFT, 12);
        SummaryFrames(A_BUTTON, 3);
        SummaryFrames(DPAD_LEFT, 12);
        CheckPortrait();
        SummaryFrames(DPAD_RIGHT, 12);
        CheckPortrait();
        SummaryFrames(DPAD_RIGHT, 12);
    }
    CloseSummary(B_BUTTON);
}

TEST("Kleen summary shows the selector and move details only after the page lands")
{
    OpenSummary(TRUE);
    SummaryFrames(DPAD_LEFT, 12);
    SummaryFrames(DPAD_RIGHT, 2);
    EXPECT(!SummaryHasSprite(89, 40));
    SummaryFrames(0, 6);
    EXPECT(!SummaryHasSprite(SUMMARY_MOVES_ICON_RIGHT ? 228 : 92, 24));
    EXPECT_EQ(SummaryTile(15 * 32 + 10), 0);
    SummaryFrames(0, 4);
    EXPECT(SummaryHasSprite(89, 40));
    EXPECT_NE(SummaryTile(15 * 32 + 10), 0);
    EXPECT(SummaryHasSprite(SUMMARY_MOVES_ICON_RIGHT ? 228 : 92, 24));
    // The full-width panel now owns the old status and species area.
    // Check both corners and the covered status tile for a continuous
    // 30x6 window rather than requiring the left ten columns to be empty.
    u16 first = SummaryTile(14 * 32);
    EXPECT_NE(first, 0);
    EXPECT_EQ(SummaryTile(18 * 32), first + 120);
    EXPECT_EQ(SummaryTile(19 * 32 + 29), first + 179);
    CloseSummary(B_BUTTON);
}

TEST("Kleen summary party can count moves before opening Relearn")
{
    struct Pokemon mon;
    u16 moves[255];
    u32 count;
    CreateMon(&mon, SPECIES_VENIPEDE, 25, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    TeachMoveSetContextRelearnMove();
    count = GetMoveRelearnerMoves(&mon, moves);
    EXPECT(count > 0);
    EXPECT_EQ((u32)GetNumberOfRelearnableMoves(&mon), count);
}

TEST("Kleen summary hub location ends inside the name buffer even on a blank save")
{
    u8 saved[POKEMON_HUB_NAME_LENGTH + 1];
    u8 location[POKEMON_HUB_NAME_LENGTH + 2];
    u8 *name = gSaveBlockPlayerPtr->pokemonHubName;
    memcpy(saved, name, sizeof(saved));
    memset(name, 0, sizeof(saved));
    memset(location, 0x55, sizeof(location));
    GetMapName(location, MAPSEC_POKEMON_HUB, 0);
    memcpy(name, saved, sizeof(saved));
    EXPECT_EQ(location[POKEMON_HUB_NAME_LENGTH - 1], 0);
    EXPECT_EQ(location[POKEMON_HUB_NAME_LENGTH], EOS);
    EXPECT_EQ(location[POKEMON_HUB_NAME_LENGTH + 1], 0x55);
}

TEST("Kleen summary portrait managers map each slot to its own frames")
{
    struct MonSpritesGfxManager *gfx;
    u32 mode = MON_SPR_GFX_MODE_NORMAL, i, j;
    PARAMETRIZE { mode = MON_SPR_GFX_MODE_NORMAL; }
    PARAMETRIZE { mode = MON_SPR_GFX_MODE_FULL_PARTY; }

    gfx = CreateMonSpritesGfxManager(MON_SPR_GFX_MANAGER_A, mode);
    EXPECT(gfx != NULL);
    EXPECT_EQ((u32)gfx->numSprites, mode == MON_SPR_GFX_MODE_FULL_PARTY ? PARTY_SIZE + 1 : MAX_BATTLERS_COUNT);
    EXPECT_EQ((u32)gfx->numFrames, MAX_MON_PIC_FRAMES);
    for (i = 0; i < gfx->numSprites; i++)
    {
        const struct SpriteFrameImage *frames = gfx->templates[i].images;
        EXPECT_EQ(frames, &gfx->frameImages[i * gfx->numFrames]);
        for (j = 0; j < gfx->numFrames; j++)
        {
            EXPECT_EQ(frames[j].data, &gfx->spritePointers[i][j * MON_PIC_SIZE]);
            EXPECT_EQ(frames[j].size, MON_PIC_SIZE);
        }
    }
    DestroyMonSpritesGfxManager(MON_SPR_GFX_MANAGER_A);
    EXPECT(MonSpritesGfxManager_GetSpritePtr(MON_SPR_GFX_MANAGER_A, 0) == NULL);
}

// Kleen | Battle borrows the battler portrait allocation, including when
// the Move chooser returns early from Info. Keep it alive for battle reshow.
TEST("Kleen summary in battle can reopen the move chooser after browsing the locked party")
{
    struct Pokemon saved;
    struct MonSpritesGfx *gfx;
    bool32 single;
    ResetTasks();
    ClearDma3Requests();
    SetDefaultFontsPointer();
    ZeroPlayerPartyMons();
    CreateMon(&gPlayerParty[0], SPECIES_CHARIZARD, 75, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    EXPECT(UnlockMonInnate(&gPlayerParty[0], GetInnateToUnlock(&gPlayerParty[0])));
    CalculatePlayerPartyCount();
    saved = gPlayerParty[0];
    ChooseSummaryLayout();
    single = !InnatesEnabled();
    gMain.inBattle = TRUE;
    AllocateMonSpritesGfx();
    gfx = gMonSpritesGfxPtr;
    ShowPokemonSummaryScreen(SUMMARY_MODE_LOCK_MOVES, gPlayerParty, 0, 0, CB2_TestRunner);
    SummaryFrames(0, 40);
    EXPECT_NE(SummaryTile(14 * 32 + 22), 0);
    SummaryFrames(DPAD_RIGHT, 12);
    SummaryFrames(DPAD_RIGHT, 12);
    CloseSummary(B_BUTTON);
    EXPECT(gMonSpritesGfxPtr == gfx);
    SetBattleTweak(TWEAK_NO_INNATES, single);
    ShowSelectMovePokemonSummaryScreen(gPlayerParty, 0, 0, CB2_TestRunner, MOVE_ICE_BURN);
    SummaryFrames(0, 40);
    SummaryFrames(DPAD_DOWN, 3);
    SummaryFrames(DPAD_LEFT, 12);
    SummaryFrames(DPAD_LEFT, 12);
    EXPECT_NE(SummaryTile(14 * 32 + 22), 0);
    CloseSummary(B_BUTTON);
    EXPECT_EQ(GetMoveSlotToReplace(), MAX_MON_MOVES);
    EXPECT_EQ(gLastViewedMonIndex, 0);
    EXPECT_EQ(memcmp(&saved, gPlayerParty, sizeof(saved)), 0);
    EXPECT(gMonSpritesGfxPtr == gfx);
    FreeMonSpritesGfx();
    gMain.inBattle = FALSE;
}

TEST("Kleen summary multi battles show eggs only on Info in both layouts")
{
    u32 oldFlags = gBattleTypeFlags;
    u8 egg = TRUE;
    bool32 single;
    ResetTasks();
    ClearDma3Requests();
    SetDefaultFontsPointer();
    ZeroPlayerPartyMons();
    for (u32 i = 0; i < 4; ++i)
        CreateMon(&gPlayerParty[i], SPECIES_VENIPEDE, 25, 31, TRUE, 123 + i, OT_ID_PLAYER_ID, 0);
    SetMonData(&gPlayerParty[2], MON_DATA_IS_EGG, &egg);
    CalculatePlayerPartyCount();
    ChooseSummaryLayout();
    single = !InnatesEnabled();
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE | BATTLE_TYPE_MULTI;
    gMain.inBattle = TRUE;
    AllocateMonSpritesGfx();

    // Kleen | The first three slots in display order are 0, 2, 3.
    ShowPokemonSummaryScreen(SUMMARY_MODE_LOCK_MOVES, gPlayerParty, 0, 3, CB2_TestRunner);
    SummaryFrames(0, 40);
    SummaryFrames(DPAD_DOWN, 32);
    CloseSummary(B_BUTTON);
    EXPECT_EQ(gLastViewedMonIndex, 2);

    SetBattleTweak(TWEAK_NO_INNATES, single);
    ShowPokemonSummaryScreen(SUMMARY_MODE_LOCK_MOVES, gPlayerParty, 3, 3, CB2_TestRunner);
    SummaryFrames(0, 40);
    SummaryFrames(DPAD_RIGHT, 12);
    EXPECT_NE(SummaryTile(7 * 32 + 16), 0);
    SummaryFrames(DPAD_UP, 32);
    CloseSummary(B_BUTTON);
    EXPECT_EQ(gLastViewedMonIndex, 0);
    FreeMonSpritesGfx();
    gMain.inBattle = FALSE;
    gBattleTypeFlags = oldFlags;
}

TEST("Kleen summary PC skips holes, switches between eggs and mons and returns the last slot")
{
    struct BoxPokemon boxed[5] = {0}, saved[5];
    struct Pokemon mon;
    u8 egg = TRUE;
    bool32 single;
    ResetTasks();
    ClearDma3Requests();
    SetDefaultFontsPointer();
    gMain.inBattle = FALSE;
    CreateMon(&mon, SPECIES_CHARIZARD, 75, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    EXPECT(UnlockMonInnate(&mon, GetInnateToUnlock(&mon)));
    boxed[0] = mon.box;
    CreateMon(&mon, SPECIES_VENIPEDE, 25, 31, TRUE, 456, OT_ID_PLAYER_ID, 0);
    boxed[4] = mon.box;
    SetMonData(&mon, MON_DATA_IS_EGG, &egg);
    boxed[2] = mon.box;
    memcpy(saved, boxed, sizeof(saved));
    ChooseSummaryLayout();
    single = !InnatesEnabled();
    ShowPokemonSummaryScreen(SUMMARY_MODE_BOX, boxed, 0, 4, CB2_TestRunner);
    SummaryFrames(0, 40);
    SummaryFrames(DPAD_DOWN, 32);
    CloseSummary(B_BUTTON);
    EXPECT_EQ(gLastViewedMonIndex, 2);
    EXPECT(MonSpritesGfxManager_GetSpritePtr(MON_SPR_GFX_MANAGER_A, 0) == NULL);
    SetBattleTweak(TWEAK_NO_INNATES, single);
    ShowPokemonSummaryScreen(SUMMARY_MODE_BOX, boxed, gLastViewedMonIndex, 4, CB2_TestRunner);
    SummaryFrames(0, 40);
    SummaryFrames(DPAD_UP, 32);
    SummaryFrames(DPAD_RIGHT, 12);
    SummaryFrames(DPAD_DOWN, 32); // Skills skips the egg.
    SummaryFrames(DPAD_LEFT, 12);
    EXPECT_NE(SummaryTile(14 * 32 + 22), 0);
    CloseSummary(B_BUTTON);
    EXPECT_EQ(gLastViewedMonIndex, 4);
    EXPECT_EQ(memcmp(boxed, saved, sizeof(saved)), 0);
}

// Kleen | The Move Deleter reads the script variable, while TM and battle
// code read GetMoveSlotToReplace. Cancelling must invalidate both results.
TEST("Kleen summary Move Deleter returns the right slot and clears it on a second cancelled visit")
{
    struct Pokemon saved;
    struct Pokemon *mon = &gPlayerParty[1];
    ResetTasks();
    ClearDma3Requests();
    SetDefaultFontsPointer();
    ZeroPlayerPartyMons();
    gMain.inBattle = FALSE;
    CreateMon(&gPlayerParty[0], SPECIES_CHARIZARD, 75, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    CreateMon(mon, SPECIES_VENIPEDE, 25, 31, TRUE, 456, OT_ID_PLAYER_ID, 0);
    SetMonMoveSlot(mon, MOVE_SPORE, 1);
    SetMonMoveSlot(mon, MOVE_BUG_BITE, 2);
    CalculatePlayerPartyCount();
    ChooseSummaryLayout();
    gSpecialVar_0x8004 = 1;
    MoveDeleterChooseMoveToForget();
    SummaryFrames(0, 40);
    SummaryFrames(DPAD_DOWN, 3);
    SummaryFrames(DPAD_LEFT, 12);
    SummaryFrames(DPAD_LEFT, 12);
    SummaryFrames(DPAD_RIGHT, 12);
    SummaryFrames(DPAD_RIGHT, 12);
    SummaryFrames(A_BUTTON, 40);
    EXPECT(gMain.callback2 == CB2_ReturnToField);
    EXPECT_EQ(gSpecialVar_0x8005, 1);
    EXPECT_EQ(GetMoveSlotToReplace(), 1);
    EXPECT_EQ(gLastViewedMonIndex, 1);
    MoveDeleterForgetMove();
    EXPECT_EQ(GetMonData(mon, MON_DATA_MOVE2, NULL), MOVE_BUG_BITE);
    saved = *mon;
    MoveDeleterChooseMoveToForget();
    SummaryFrames(0, 40);
    SummaryFrames(DPAD_LEFT, 12);
    SummaryFrames(B_BUTTON, 40);
    EXPECT(gMain.callback2 == CB2_ReturnToField);
    EXPECT_EQ(GetMoveSlotToReplace(), MAX_MON_MOVES);
    EXPECT_EQ(gSpecialVar_0x8005, MAX_MON_MOVES);
    EXPECT_EQ(memcmp(&saved, mon, sizeof(saved)), 0);
    gFieldCallback = NULL;
    SetMainCallback2(CB2_TestRunner);
    SetVBlankCallback(NULL);
    SetBattleTweak(TWEAK_NO_INNATES, FALSE);
    ResetTasks();
}

TEST("Kleen summary Safari and catch comparison preserve the source records and the return index")
{
    struct RogueSafariMon safari;
    struct Pokemon player, caught;
    bool32 single;
    ResetTasks();
    ClearDma3Requests();
    SetDefaultFontsPointer();
    ZeroPlayerPartyMons();
    gMain.inBattle = FALSE;
    SaveBlockRogue_ClearData();
    CreateMon(gPlayerParty, SPECIES_CHARIZARD, 75, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    CreateMon(gEnemyParty, SPECIES_VENIPEDE, 25, 31, TRUE, 456, OT_ID_PLAYER_ID, 0);
    EXPECT(UnlockMonInnate(gPlayerParty, GetInnateToUnlock(gPlayerParty)));
    CalculatePlayerPartyCount();
    player = *gPlayerParty;
    caught = *gEnemyParty;
    RogueSafari_CopyToSafariMon(&player.box, &gRogueProgressPtr->safariMons[0]);
    RogueSafari_CopyToSafariMon(&caught.box, &gRogueProgressPtr->safariMons[3]);
    safari = gRogueProgressPtr->safariMons[0];
    ChooseSummaryLayout();
    single = !InnatesEnabled();
    ShowSafariSummary(0, CB2_TestRunner);
    SummaryFrames(0, 40);
    SummaryFrames(DPAD_RIGHT, 12);
    SummaryFrames(DPAD_DOWN, 32);
    SummaryFrames(DPAD_LEFT, 12);
    CloseSummary(B_BUTTON);
    EXPECT_EQ(gLastViewedMonIndex, 3);
    EXPECT_EQ(memcmp(&safari, &gRogueProgressPtr->safariMons[0], sizeof(safari)), 0);
    SetBattleTweak(TWEAK_NO_INNATES, single);
    ShowCatchComparison(0, 0, TRUE, CB2_TestRunner);
    SummaryFrames(0, 40);
    SummaryFrames(SELECT_BUTTON, 32);
    SummaryFrames(SELECT_BUTTON, 32);
    CloseSummary(B_BUTTON);
    EXPECT_EQ(gLastViewedMonIndex, 0);
    EXPECT_EQ(memcmp(&player, gPlayerParty, sizeof(player)), 0);
    EXPECT_EQ(memcmp(&caught, gEnemyParty, sizeof(caught)), 0);
    SaveBlockRogue_ClearData();
}
