#include "global.h"
#include "test/test.h"
#include "constants/flags.h"
#include "constants/rogue.h"
#include "constants/rogue_pokedex.h"
#include "event_data.h"
#include "pokemon.h"
#include "random.h"
#include "rogue_adventurepaths.h"
#include "rogue_controller.h"
#include "rogue_gifts.h"
#include "rogue_hub.h"
#include "rogue_pokedex.h"
#include "rogue_query.h"
#include "rogue_save.h"
#include "rogue_trainers.h"

// Kleen | Start > Unique PC calls the tracker from the contest field. A full
// tracker skips its query, so leave a vacancy to exercise the original freeze.
static void StartGroundContest(void)
{
    SaveBlockRogue_ClearData();
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    memset(&gRogueAdvPath, 0, sizeof(gRogueAdvPath));
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    FlagClear(FLAG_SYS_SAFARI_MODE);
    FlagClear(FLAG_ROGUE_WILD_SAFARI);
    FlagClear(FLAG_SYS_SHOW_POKE_FOLLOWER);
    gRogueRun.currentDifficulty = 3;
    gRogueAdvPath.currentRoomType = ADVPATH_ROOM_CATCHING_CONTEST;
    RoguePokedex_SetDexVariant(POKEDEX_VARIANT_KANTO_RBY);
    FlagSet(FLAG_ROGUE_MET_BILL);
    RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_LAB, TRUE);
    memset(RogueGift_GetDynamicUniqueMon(0), 0, sizeof(struct UniqueMon) * DYNAMIC_UNIQUE_MON_COUNT);
    ZeroPlayerPartyMons();
    CreateMon(&gPlayerParty[0], SPECIES_EEVEE, 30, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    CalculatePlayerPartyCount();
    SeedRng(1357);
    SeedRogueRng(2468);
    Rogue_BeginCatchingContest(TYPE_GROUND, STAT_HP);
    EXPECT(Rogue_IsCatchingContestActive());
    EXPECT_EQ(gPlayerPartyCount, 0);
    EXPECT(RogueGift_CanConsultUniquePC());
    EXPECT(!RogueGift_IsDynamicMonSlotEnabled(0));
    RogueGift_RefreshUniquePC();
    EXPECT(RogueGift_IsDynamicMonSlotEnabled(0));
}

static void CheckContestExit(void)
{
    EXPECT(!Rogue_IsCatchingContestActive());
    EXPECT_EQ(gPlayerPartyCount, 1);
    EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_SPECIES, NULL), SPECIES_EEVEE);
    EXPECT_EQ(gPlayerParty[0].level, 30);
    RogueMonQuery_Begin();
    RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, SPECIES_EEVEE);
    EXPECT_EQ(RogueMiscQuery_SelectRandomElement(0), SPECIES_EEVEE);
    RogueMonQuery_End();
    ZeroPlayerPartyMons();
    CalculatePlayerPartyCount();
    ZeroEnemyPartyMons();
    FlagClear(FLAG_ROGUE_MET_BILL);
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    memset(&gRogueAdvPath, 0, sizeof(gRogueAdvPath));
    SaveBlockRogue_ClearData();
}

TEST("Kleen catching contest keeps its Ground spawns and HP winner after Unique PC refills")
{
    u16 caught, winner, best = SPECIES_NONE;
    u8 bestHP = 0, stats[NUM_STATS], level = 0;
    bool8 shiny = FALSE, won;
    u32 count;

    StartGroundContest();
    for (count = 0; count < 30; ++count)
    {
        u16 species = SPECIES_NONE;
        Rogue_CreateWildMon(0, &species, &level, &shiny);
        if (species == SPECIES_NONE)
            break;
        EXPECT(species < NUM_SPECIES);
        EXPECT(RoguePokedex_GetSpeciesType(species, 0) == TYPE_GROUND
            || RoguePokedex_GetSpeciesType(species, 1) == TYPE_GROUND);
        EXPECT_EQ(level, Rogue_CalculatePlayerMonLvl());
        RoguePokedex_GetSpeciesStatArray(species, stats, ARRAY_COUNT(stats));
        if (stats[STAT_HP] > bestHP)
        {
            best = species;
            bestHP = stats[STAT_HP];
        }
    }
    EXPECT_GE(count, 10);
    EXPECT_LT(count, 30);
    CreateMon(&gPlayerParty[0], best, level, 31, TRUE, 456, OT_ID_PLAYER_ID, 0);
    CalculatePlayerPartyCount();
    Rogue_EndCatchingContest();
    Rogue_GetCatchingContestResults(&caught, &won, &winner);
    EXPECT_EQ(caught, best);
    EXPECT_EQ(winner, best);
    EXPECT(won);
    CheckContestExit();
}

TEST("Kleen catching contest scores remaining spawns when leaving Unique PC and finishing immediately")
{
    u16 caught, winner;
    bool8 won;

    StartGroundContest();
    Rogue_EndCatchingContest();
    Rogue_GetCatchingContestResults(&caught, &won, &winner);
    EXPECT_EQ(caught, SPECIES_NONE);
    EXPECT(!won);
    EXPECT(winner != SPECIES_NONE && winner < NUM_SPECIES);
    EXPECT(RoguePokedex_GetSpeciesType(winner, 0) == TYPE_GROUND
        || RoguePokedex_GetSpeciesType(winner, 1) == TYPE_GROUND);
    CheckContestExit();
}
