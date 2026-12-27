#include "global.h"
#include "test/test.h"
#include "bg.h"
#include "dma3.h"
#include "main.h"
#include "move_relearner.h"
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
    while (frames-- && gMain.callback2 != CB2_TestRunner)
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

static void OpenSummary(bool32 relearn)
{
    struct Pokemon *mon = &gPlayerParty[0];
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
    EXPECT(!SummaryHasSprite(48, 129));
    EXPECT_EQ(SummaryTile(15 * 32 + 10), 0);
    SummaryFrames(0, 4);
    EXPECT(SummaryHasSprite(89, 40));
    EXPECT_NE(SummaryTile(15 * 32 + 10), 0);
    EXPECT_EQ(SummaryTile(18 * 32), 0);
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
