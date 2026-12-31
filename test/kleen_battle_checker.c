#include "global.h"
#include "test/test.h"
#include "constants/items.h"
#include "dma3.h"
#include "item.h"
#include "item_use.h"
#include "main.h"
#include "palette.h"
#include "pokemon.h"
#include "rogue_battlechecker.h"
#include "rogue_controller.h"
#include "sprite.h"
#include "task.h"
#include "text.h"
#include "window.h"

static const u16 sEnemyTeam[PARTY_SIZE] =
{
    SPECIES_EEVEE, SPECIES_KINGDRA, SPECIES_TATSUGIRI_CURLY,
    SPECIES_WOBBUFFET, SPECIES_GLIMMORA_MEGA, SPECIES_DONDOZO,
};

static void PrepareTeams(void)
{
    Rogue_ClearBattleHistory();
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    ZeroPlayerPartyMons();
    ZeroEnemyPartyMons();
    for (u32 slot = 0; slot < PARTY_SIZE; ++slot)
    {
        u8 shiny = slot & 1;
        CreateMon(&gPlayerParty[slot], SPECIES_EEVEE, 20, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
        CreateMon(&gEnemyParty[slot], sEnemyTeam[slot], 20, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
        SetMonData(&gEnemyParty[slot], MON_DATA_IS_SHINY, &shiny);
    }
    Rogue_AddPartySnapshot();
}

TEST("Kleen checker preserves all 14 boss teams, both nibbles, shininess and the Hall of Fame")
{
    PrepareTeams();
    EXPECT_EQ(ItemId_GetPocket(ITEM_BATTLE_CHECKER), POCKET_KEY_ITEMS);
    EXPECT(ItemId_GetFieldFunc(ITEM_BATTLE_CHECKER) == ItemUseOutOfBattle_BattleChecker);
    for (u32 boss = 0; boss < ROGUE_MAX_BOSS_COUNT; ++boss)
    {
        for (u32 slot = 0; slot < PARTY_SIZE; ++slot)
        {
            u8 shiny = (boss + slot) & 1;
            SetMonData(&gEnemyParty[slot], MON_DATA_IS_SHINY, &shiny);
        }
        Rogue_RecordBossBattle(boss);
        Rogue_RecordBossBattle(boss);
        EXPECT_EQ(gRogueRun.partySnapshotCount, boss + 2);
    }
    Rogue_SetCurrentDifficulty(ROGUE_MAX_BOSS_COUNT);
    Rogue_AddPartySnapshot();
    EXPECT_EQ(Rogue_GetBattleCheckerBoss(0), ROGUE_MAX_BOSS_COUNT);
    EXPECT_EQ(Rogue_GetBattleCheckerBoss(ROGUE_MAX_BOSS_COUNT + 1), ROGUE_MAX_BOSS_COUNT);
    for (u32 boss = 0; boss < ROGUE_MAX_BOSS_COUNT; ++boss)
    {
        EXPECT_EQ(Rogue_GetBattleCheckerBoss(boss + 1), boss);
        for (u32 slot = 0; slot < PARTY_SIZE; ++slot)
            EXPECT_EQ(Rogue_GetBattleCheckerMon(boss, slot),
                      sEnemyTeam[slot] + (((boss + slot) & 1) ? FOLLOWMON_SHINY_OFFSET : 0));
    }
    Rogue_ClearBattleHistory();
    // Kleen | Do not leave a later EXP test at the Hall of Fame level cap.
    Rogue_SetCurrentDifficulty(0);
    EXPECT_EQ(gSaveBlockRogue.bossHistoryMask, 0);
    EXPECT_EQ(Rogue_GetBattleCheckerMon(0, 0), SPECIES_NONE);
}

TEST("Kleen checker leaves old teams player-only and rejects missing slots and invalid IDs")
{
    PrepareTeams();
    Rogue_AddPartySnapshot(); // Earlier v9 player-only page.
    ZeroMonData(&gEnemyParty[2]);
    Rogue_RecordBossBattle(8);
    EXPECT_EQ(Rogue_GetBattleCheckerBoss(1), ROGUE_MAX_BOSS_COUNT);
    EXPECT_EQ(Rogue_GetBattleCheckerBoss(2), 8);
    EXPECT_EQ(Rogue_GetBattleCheckerMon(8, 2), SPECIES_NONE);
    EXPECT_EQ(Rogue_GetBattleCheckerMon(8, 3), SPECIES_WOBBUFFET + FOLLOWMON_SHINY_OFFSET);
    EXPECT_EQ(Rogue_GetBattleCheckerMon(8, PARTY_SIZE), SPECIES_NONE);
    EXPECT_EQ(Rogue_GetBattleCheckerMon(ROGUE_MAX_BOSS_COUNT, 0), SPECIES_NONE);
    memset(gSaveBlockRogue.bossHistory[8], 0xFF, sizeof(gSaveBlockRogue.bossHistory[8]));
    EXPECT_EQ(Rogue_GetBattleCheckerMon(8, 0), SPECIES_NONE);
    gRogueRun.bossTrainerNums[8] = 0xFFFF;
    EXPECT_EQ(Rogue_GetBattleCheckerBoss(2), ROGUE_MAX_BOSS_COUNT);
    gRogueRun.partySnapshotCount = 0xFF;
    EXPECT_EQ(Rogue_GetBattleCheckerBoss(200), ROGUE_MAX_BOSS_COUNT);
    Rogue_RecordBossBattle(ROGUE_MAX_BOSS_COUNT);
    EXPECT_EQ(gRogueRun.partySnapshotCount, 0xFF);
}

static u32 CheckerSprites(void)
{
    u32 count = 0;
    for (u32 i = 0; i < MAX_SPRITES; ++i)
        if (gSprites[i].inUse)
            ++count;
    return count;
}

static void CheckerFrames(u16 key, u32 frames)
{
    while (frames-- && gMain.callback2 != CB2_TestRunner)
    {
        gMain.newKeys = key;
        gMain.callback2();
        gMain.newKeys = key = 0;
        VBlankIntrWait();
    }
}

TEST("Kleen checker wraps between pages, closes, reopens and frees all icons and windows")
{
    bool32 empty;
    PARAMETRIZE { empty = FALSE; }
    PARAMETRIZE { empty = TRUE; }
    PrepareTeams();
    Rogue_RecordBossBattle(0);
    if (empty)
        gRogueRun.partySnapshotCount = 0;

    ClearDma3Requests();
    SetDefaultFontsPointer();
    for (u32 pass = 0; pass < 2; ++pass)
    {
        Rogue_OpenBattleChecker(CB2_TestRunner);
        CheckerFrames(0, 40);
        EXPECT(gMain.callback2 != CB2_TestRunner);
        EXPECT(!gPaletteFade.active);
        EXPECT_EQ(CheckerSprites(), empty ? 0 : PARTY_SIZE * 2);
        for (u32 step = 0; step < 12; ++step)
        {
            CheckerFrames(step < 6 ? DPAD_LEFT : DPAD_RIGHT, 2);
            EXPECT_EQ(CheckerSprites(), empty ? 0 : PARTY_SIZE * (1 + (step & 1)));
        }
        CheckerFrames(B_BUTTON, 40);
        EXPECT(gMain.callback2 == CB2_TestRunner);
        EXPECT_EQ(CheckerSprites(), 0);
        EXPECT(gWindows[0].tileData == NULL);
    }
    SetVBlankCallback(NULL);
    ResetTasks();
}
