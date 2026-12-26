#include "global.h"
#include "test/test.h"
#include "constants/rgb.h"
#include "battle.h"
#include "battle_anim.h"
#include "battle_bg.h"
#include "battle_gfx_sfx_util.h"
#include "battle_main.h"
#include "battle_util2.h"
#include "gpu_regs.h"
#include "main.h"
#include "palette.h"
#include "window.h"

extern void TestBattleOverviewAction(u32 battler);  /* BATTLE_OVERVIEW_MENU */

#define BATTLE_DISPLAY (DISPCNT_BG_ALL_ON | DISPCNT_OBJ_ON | DISPCNT_OBJ_1D_MAP)
#define BATTLE_BG0 0x9810
#define BATTLE_BLEND 0x0840
#define TILES ((vu16 *)VRAM)
#define COLORS ((vu16 *)BG_PLTT)

static IntrCallback sTransfer;
static volatile u16 sFinished;

// Kleen | Measure the real DMA on mGBA, including its last register write.
static void MeasureTransfer(void)
{
    sTransfer();
    sFinished = REG_VCOUNT;
}

static void BattleCallback(void) {}
static void BattleVBlank(void) {}
static void BattleHBlank(void) {}

// Kleen | Hold just the VBlank interrupt while the input callback draws. This
// gives the test a deterministic look at VRAM before the frame is published.
// Let the normal VBlank interrupt run the actual transfer afterwards.
static void Press(u32 battler, u16 keys)
{
    u16 ie = REG_IE;
    gMain.newKeys = gMain.newAndRepeatedKeys = keys;
    REG_IE = ie & ~INTR_FLAG_VBLANK;
    if (gMain.callback1 == BattleCallback)
        TestBattleOverviewAction(battler);
    else
        gMain.callback2();
    sTransfer = gMain.vblankCallback;
    // Calling CB2 again with the same keys must leave pending work intact.
    if (sTransfer && sTransfer != BattleVBlank)
        gMain.callback2();
    SetVBlankCallback(NULL);
    REG_IE = ie;
    gMain.newKeys = gMain.newAndRepeatedKeys = 0;
    EXPECT(sTransfer != NULL && sTransfer != BattleVBlank);
    // A transfer started late would run into the beginning of the next frame.
    while (REG_VCOUNT != 212) {}
    SetVBlankCallback(sTransfer);
    sTransfer();
    EXPECT(gMain.vblankCallback == sTransfer);
    SetVBlankCallback(NULL);
}

static void Publish(void)
{
    sFinished = 0;
    while (REG_VCOUNT != 60) {}
    SetVBlankCallback(MeasureTransfer);
    VBlankIntrWait();
    EXPECT(sFinished >= DISPLAY_HEIGHT && sFinished < 227);
    EXPECT(gMain.vblankCallback == NULL);
}

static u16 TilePattern(u32 i)
{
    // Transparent tile zero is repeated across the field in the action menu.
    return i < 16 ? 0 : (i ^ 0x5A5A);
}

static void CheckBattle(void)
{
    u32 i;
    EXPECT_EQ(REG_DISPCNT, BATTLE_DISPLAY);
    EXPECT_EQ(REG_BG0CNT, BATTLE_BG0);
    EXPECT_EQ(REG_BLDCNT, BATTLE_BLEND);
    EXPECT_EQ(GetGpuReg(REG_OFFSET_BG0HOFS), gBattle_BG0_X);
    EXPECT_EQ(GetGpuReg(REG_OFFSET_BG0VOFS), gBattle_BG0_Y);
    for (i = 0; i <= 0x5000 / 2; i++)
        if (TILES[i] != TilePattern(i))
            Test_ExitWithResult(TEST_RESULT_FAIL, "Battle tile data changed at halfword %d", i);
    for (i = 0; i <= 5 * 16; i++)
        EXPECT_EQ(COLORS[i], 0x4100 + i);
}

static void CheckPage(u32 count, u32 selected)
{
    u32 i;
    EXPECT_EQ(REG_DISPCNT, DISPCNT_BG0_ON);
    EXPECT_EQ(REG_BG0CNT, 0);
    EXPECT_EQ(REG_BLDCNT, 0);
    EXPECT_EQ(GetGpuReg(REG_OFFSET_BG0HOFS), 0);
    EXPECT_EQ(GetGpuReg(REG_OFFSET_BG0VOFS), 0);
    EXPECT_EQ(TILES[0], 40);
    EXPECT_EQ(TILES[19 * 32 + 29], 639);
    EXPECT_EQ(TILES[0x5000 / 2], TilePattern(0x5000 / 2));
    EXPECT_EQ(COLORS[0], RGB(4,4,5));
    EXPECT_EQ(COLORS[(count + 1) * 16], 0x4100 + (count + 1) * 16);
    for (i = 0; i < count; i++)
    {
        u32 x = 30 - 4 * (count - i);
        // The icon's map entry selects its own palette. The first two pixel
        // rows underneath it use color 7 only on the current battler.
        EXPECT_EQ(TILES[x] >> 12, i + 1);
        EXPECT_EQ(TILES[(40 + 4 * 30 + x) * 16] == 0x7777, i == selected);
    }
}

static void CheckOverview(bool32 doubles, u32 absent, u32 battler, u32 count, u32 selected)
{
    static const u16 species[] = {SPECIES_CHARIZARD, SPECIES_TORNADUS, SPECIES_DIALGA, SPECIES_HYDREIGON};
    u32 i, pass;
    u32 mode = gSaveBlockPlayerPtr->optionsButtonMode;  /* FOUR_SAVE_BLOCKS */
    MainCallback saved1 = gMain.callback1, saved2 = gMain.callback2;
    IntrCallback savedVBlank = gMain.vblankCallback, savedHBlank = gMain.hblankCallback;
    struct Window window;

    SetVBlankCallback(NULL);
    SetHBlankCallback(NULL);
    gBattleTypeFlags = doubles ? BATTLE_TYPE_DOUBLE : 0;
    gBattlersCount = doubles ? 4 : 2;
    gAbsentBattlerFlags = absent;
    gAnimScriptActive = FALSE;
    AllocateBattleResources();
    AllocateBattleSpritesData();
    AllocateMonSpritesGfx();
    BattleInitBgsAndWindows();
    ResetPaletteFade();
    window = gWindows[0];
    for (i = 0; i < gBattlersCount; i++)
    {
        gBattlerPositions[i] = i;
        gBattleMons[i] = (struct BattlePokemon){.species = species[i], .hp = 100};
        memset(gBattleMons[i].statStages, DEFAULT_STAT_STAGE, sizeof(gBattleMons[i].statStages));
    }
    // More than seven rows of effects exercise redraws while scrolling.
    gSideStatuses[B_SIDE_PLAYER] = SIDE_STATUS_REFLECT | SIDE_STATUS_LIGHTSCREEN
                                  | SIDE_STATUS_SPIKES | SIDE_STATUS_TAILWIND;
    gBattleMons[battler].statStages[STAT_ATK] += 2;
    gBattleMons[battler].statStages[STAT_SPEED] -= 1;
    gBattle_BG0_X = 4;
    gBattle_BG0_Y = 160;
    SetGpuReg(REG_OFFSET_BG0HOFS, gBattle_BG0_X);
    SetGpuReg(REG_OFFSET_BG0VOFS, gBattle_BG0_Y);
    SetGpuReg(REG_OFFSET_BG0CNT, BATTLE_BG0);
    SetGpuReg(REG_OFFSET_BLDCNT, BATTLE_BLEND);
    SetGpuReg(REG_OFFSET_DISPCNT, BATTLE_DISPLAY);
    VBlankIntrWait();
    for (i = 0; i <= 0x5000 / 2; i++)
        TILES[i] = TilePattern(i);
    for (i = 0; i <= 5 * 16; i++)
        COLORS[i] = 0x4100 + i;
    gMain.callback1 = BattleCallback;
    gMain.callback2 = BattleMainCB2;
    SetVBlankCallback(BattleVBlank);
    SetHBlankCallback(BattleHBlank);

    for (pass = 0; pass < 2; pass++)
    {
        gSaveBlockPlayerPtr->optionsButtonMode = pass ? OPTIONS_BUTTON_MODE_L_EQUALS_A : OPTIONS_BUTTON_MODE_NORMAL;
        Press(battler, pass ? SELECT_BUTTON : L_BUTTON);
        EXPECT(gMain.callback1 == NULL && gMain.hblankCallback == NULL);
        EXPECT_EQ(memcmp(&window, &gWindows[0], sizeof(window)), 0);
        CheckBattle();
        Publish();
        CheckPage(count, selected);
        for (i = 0; i < count; i++)
        {
            Press(battler, DPAD_RIGHT);
            CheckPage(count, (selected + i) % count);
            Publish();
            CheckPage(count, (selected + i + 1) % count);
        }
        Press(battler, DPAD_DOWN);
        CheckPage(count, selected);
        Publish();
        CheckPage(count, selected);
        Press(battler, DPAD_UP);
        Publish();
        CheckPage(count, selected);
        Press(battler, B_BUTTON | DPAD_LEFT);
        CheckPage(count, selected);
        Publish();
        CheckBattle();
        EXPECT(gMain.callback1 == NULL);
        gMain.callback2();
        EXPECT(gMain.callback1 == BattleCallback && gMain.callback2 == BattleMainCB2);
        EXPECT(gMain.vblankCallback == BattleVBlank && gMain.hblankCallback == BattleHBlank);
        EXPECT_EQ(memcmp(&window, &gWindows[0], sizeof(window)), 0);
    }
    gMain.callback1 = saved1;
    gMain.callback2 = saved2;
    SetVBlankCallback(savedVBlank);
    SetHBlankCallback(savedHBlank);
    gSaveBlockPlayerPtr->optionsButtonMode = mode;
    gSideStatuses[B_SIDE_PLAYER] = 0;
    gAbsentBattlerFlags = 0;
    gBattleTypeFlags = 0;
    FreeAllWindowBuffers();
    FreeMonSpritesGfx();
    FreeBattleSpritesData();
    FreeBattleResources();
}

TEST("Kleen battle overview - singles keep the battle intact until VBlank")  /* BATTLE_OVERVIEW_MENU */
{
    CheckOverview(FALSE, 0, 0, 2, 0);
}

TEST("Kleen battle overview - doubles cycle all four portraits and return to the second ally")  /* BATTLE_OVERVIEW_MENU */
{
    CheckOverview(TRUE, 0, 2, 4, 1);
}

TEST("Kleen battle overview - doubles skip a missing opponent on both opens")  /* BATTLE_OVERVIEW_MENU */
{
    CheckOverview(TRUE, 1 << 1, 0, 3, 0);
}
