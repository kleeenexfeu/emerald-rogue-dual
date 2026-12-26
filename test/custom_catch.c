#include "global.h"
#include "battle.h"
#include "constants/abilities.h"
#include "test/test.h"
#include "event_data.h"
#include "load_save.h"
#include "rogue_controller.h"
#include "rogue_gifts.h"
#include "rogue_save.h"
#include "rogue_safari.h"
#include "rogue_settings.h"

// These tests execute the same run exit as the adventure entrance map. The
// Python suite separately drives the battle commands and reloads a RAM image.
enum CatchRoute
{
    DISCARD_CATCH,
    FINISH_CHAMPION,
    WIPE_OUT,
    RETIRE_EARLY,
    PARK_IN_DAYCARE,
    RELEASE_FAINTED,
    KEEP_FAINTED,
};

static const u32 sGiftId = OTID_FLAG_CUSTOM_MON | OTID_FLAG_DYNAMIC_CUSTOM_MON
    | MOVE_SURF | (MOVE_THUNDERBOLT << 10) | (MOVE_TACKLE << 20);
static const struct UniqueTraits sGiftTraits =
{
    .ability = ABILITY_DEFIANT,
    .innate = ABILITY_COMPETITIVE,
    .customInnate = TRUE,
    .types = 3, // Surf and Thunderbolt supply both custom types.
    .stats = (1 << STAT_HP) | (1 << STAT_SPEED),
    .rarity = UNIQUE_RARITY_EPIC,
};

static void CheckGift(struct Pokemon *mon, bool32 active, u32 personality)
{
    EXPECT_EQ(mon->box.personality, personality);
    EXPECT_EQ(mon->box.otId, sGiftId);
    EXPECT_EQ(GetMonAbility(mon), ABILITY_DEFIANT);
    EXPECT_EQ(GetMonData(mon, MON_DATA_INNATE_ID, NULL), ABILITY_COMPETITIVE);
    EXPECT_EQ(GetMonData(mon, MON_DATA_ABILITY_2, NULL), active ? ABILITY_COMPETITIVE : ABILITY_NONE);
    EXPECT_EQ(GetMonData(mon, MON_DATA_INNATE_ACTIVE, NULL), active);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE1, NULL), TYPE_WATER);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE2, NULL), TYPE_ELECTRIC);
    EXPECT_EQ(GetMonData(mon, MON_DATA_CUSTOM_HP, NULL), 3);
    EXPECT_EQ(GetMonData(mon, MON_DATA_CUSTOM_SPEED, NULL), 3);
    EXPECT_EQ(GetMonData(mon, MON_DATA_MARKINGS, NULL), 9);
    EXPECT_EQ(GetMonData(mon, MON_DATA_NATURE, NULL), NATURE_MODEST);
    EXPECT_EQ(GetMonData(mon, MON_DATA_ATK_IV, NULL), 16);
    EXPECT_EQ(GetMonData(mon, MON_DATA_POKEBALL, NULL), ITEM_GREAT_BALL);
    EXPECT_EQ(RogueGift_GetCustomMonMove(mon->box.otId, 2), MOVE_TACKLE);
}

static void CheckCatchRoute(enum CatchRoute route, bool32 active)
{
    struct Pokemon *wild = &gEnemyParty[0];
    u32 personality;
    u32 i;

    ClearSaveBlockWorld();
    ClearSaveBlockPlayer();
    SaveBlockRogue_ClearData();
    RogueSafari_ResetSpawns();
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    memset(gPlayerParty, 0, sizeof(gPlayerParty));
    gPlayerPartyCount = 0;
    SaveBlockRogue_SaveHubStates();
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    Rogue_SetCurrentDifficulty(route == FINISH_CHAMPION ? ROGUE_MAX_BOSS_COUNT : 3);
    RogueGift_CreateWithTraits(sGiftId, sGiftTraits, wild, SPECIES_CHARIZARD, 50, 31);
    if (active)
        EXPECT(UnlockMonInnate(wild, ABILITY_COMPETITIVE));
    wild->box.markings = 9;
    wild->box.attackIV = 16;
    wild->box.nature = NATURE_MODEST;
    wild->box.pokeball = ITEM_GREAT_BALL;
    wild->box.metLevel = 10;
    personality = wild->box.personality;
    Rogue_ModifyCaughtMon(wild);
    CheckGift(wild, active, personality);

    if (route == DISCARD_CATCH)
    {
        Rogue_DiscardedCaughtMon(wild);
        EXPECT_EQ(gPlayerPartyCount, 0);
    }
    else
    {
        Rogue_OnAcceptCaughtMon(wild);
        GiveTradedMonToPlayer(wild); // The encoded OT ID belongs to the gift.
        EXPECT_EQ(gPlayerPartyCount, 1);
        CheckGift(&gPlayerParty[0], active, personality);
        if (route == PARK_IN_DAYCARE)
        {
            Rogue_SwapMonInDaycare(&gPlayerParty[0], DAYCARE_SLOT_COUNT - 1);
            EXPECT_EQ(CalculatePlayerPartyCount(), 0);
        }
        if (route == WIPE_OUT || route == RELEASE_FAINTED || route == KEEP_FAINTED)
            gPlayerParty[0].hp = 0;
        if (route == RELEASE_FAINTED || route == KEEP_FAINTED)
        {
            Rogue_SetConfigToggle(CONFIG_TOGGLE_RELEASE_MONS, TRUE);
            gSaveBlockPlayerPtr->optionsKeepFainted = route == KEEP_FAINTED;
            RemoveAnyFaintedMons(FALSE);
            EXPECT_EQ(gPlayerPartyCount, route == KEEP_FAINTED);
        }
    }

    gBattleOutcome = route == FINISH_CHAMPION ? B_OUTCOME_WON :
        (route == WIPE_OUT || route == KEEP_FAINTED) ? B_OUTCOME_LOST : B_OUTCOME_FORFEITED;
    Rogue_EndRun();
    EXPECT(!Rogue_IsRunActive());
    EXPECT_EQ(gPlayerPartyCount, 0);
    SaveBlockRogue_FormatForWriting();
    EXPECT(SaveBlockRogue_FormatForReading());
    EXPECT_EQ((u32)gRogueProgressPtr->safariMons[0].species, SPECIES_CHARIZARD);
    EXPECT_EQ(gRogueProgressPtr->safariMons[0].priorityCounter, route == DISCARD_CATCH ? 0 : 16);
    for (i = 1; i < ROGUE_SAFARI_TOTAL_MONS; i++)
        EXPECT_EQ((u32)gRogueProgressPtr->safariMons[i].species, SPECIES_NONE);

    // Safari intentionally returns this family as Charmander. Its custom
    // identity must survive that change in both the preview and encounter.
    RogueSafari_CreatePreview(wild, 0);
    EXPECT_EQ((u32)wild->box.species, SPECIES_CHARMANDER);
    CheckGift(wild, active, personality);
    FlagSet(FLAG_ROGUE_WILD_SAFARI);
    RogueSafari_EnqueueBattleMonByIndex(0);
    CreateMon(wild, SPECIES_CHARMANDER, 5, 31, FALSE, 0, OT_ID_PLAYER_ID, 0);
    Rogue_ModifyWildMon(wild);
    CheckGift(wild, active, personality);
    gBattleOutcome = B_OUTCOME_RAN;
    Rogue_Safari_EndWildBattle();
    EXPECT(RogueSafari_GetPendingBattleMon() != NULL);
    GiveTradedMonToPlayer(wild);
    gBattleOutcome = B_OUTCOME_CAUGHT;
    Rogue_Safari_EndWildBattle();
    EXPECT_EQ((u32)gRogueProgressPtr->safariMons[0].species, SPECIES_NONE);
    CheckGift(&gPlayerParty[0], active, personality);

    // Every test process runs more than one case. Leave a clean hub.
    FlagClear(FLAG_ROGUE_WILD_SAFARI);
    gSaveBlockPlayerPtr->optionsKeepFainted = FALSE;
    gBattleOutcome = 0;
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    ClearSaveBlockWorld();
    SaveBlockRogue_ClearData();
}

#define CHECK_ROUTE(name, route) \
    TEST("Custom catch survives " name " and Safari recapture, locked and unlocked") \
    { \
        CheckCatchRoute(route, FALSE); \
        CheckCatchRoute(route, TRUE); \
    }

CHECK_ROUTE("immediate release", DISCARD_CATCH)
CHECK_ROUTE("champion victory", FINISH_CHAMPION)
CHECK_ROUTE("a wipe", WIPE_OUT)
CHECK_ROUTE("a forfeit", RETIRE_EARLY)
CHECK_ROUTE("run daycare", PARK_IN_DAYCARE)
CHECK_ROUTE("release on fainting", RELEASE_FAINTED)
CHECK_ROUTE("keep on fainting", KEEP_FAINTED)
