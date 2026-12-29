#include "global.h"
#include "battle.h"
#include "constants/abilities.h"
#include "test/test.h"
#include "event_data.h"
#include "load_save.h"
#include "option_menu.h"
#include "rogue_controller.h"
#include "rogue_gifts.h"
#include "rogue_save.h"
#include "rogue_safari.h"
#include "rogue_settings.h"

// These tests execute the same run exit as the adventure entrance map. The  [UNIQUE_IDENTITY]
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
static const struct UniqueTraits sGiftTraits =  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
{
    .ability = ABILITY_DEFIANT,
    .innate = ABILITY_COMPETITIVE,
    .customInnate = TRUE,  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
    .types = 3, // Surf and Thunderbolt supply both custom types.
    .stats = (1 << STAT_HP) | (1 << STAT_SPEED),
    .rarity = UNIQUE_RARITY_EPIC,
};

static void CheckGift(struct Pokemon *mon, bool32 active, u32 personality)
{
    EXPECT_EQ(mon->box.personality, personality);
    EXPECT_EQ(mon->box.otId, sGiftId);
    EXPECT_EQ(GetMonAbility(mon), ABILITY_DEFIANT);
    EXPECT_EQ(GetMonData(mon, MON_DATA_INNATE_ID, NULL), ABILITY_COMPETITIVE);  /* INNATE_ASSIGNMENTS DUAL_ABILITY_LOGIC */
    EXPECT_EQ(GetMonData(mon, MON_DATA_ABILITY_2, NULL), active ? ABILITY_COMPETITIVE : ABILITY_NONE);
    EXPECT_EQ(GetMonData(mon, MON_DATA_INNATE_ACTIVE, NULL), active);  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE1, NULL), TYPE_WATER);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE2, NULL), TYPE_ELECTRIC);
    EXPECT_EQ(GetMonData(mon, MON_DATA_CUSTOM_HP, NULL), 3);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ(GetMonData(mon, MON_DATA_CUSTOM_SPEED, NULL), 3);  /* UNIQUE_TYPES_AND_STATS */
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
        EXPECT(UnlockMonInnate(wild, ABILITY_COMPETITIVE));  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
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
            // Kleen | A release build preserves a saved cheat without
            // letting it override the run's release-on-fainting rule.
            EXPECT_EQ(gPlayerPartyCount, ROGUE_DEBUG_ACTIVE && route == KEEP_FAINTED);
            EXPECT_EQ((bool32)gSaveBlockPlayerPtr->optionsKeepFainted, route == KEEP_FAINTED);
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
    for (i = 1; i < ROGUE_SAFARI_TOTAL_MONS; i++)  /* SAFARI_RETENTION */
        EXPECT_EQ((u32)gRogueProgressPtr->safariMons[i].species, SPECIES_NONE);

    // Safari intentionally returns this family as Charmander. Its custom  [SAFARI_RECONSTRUCTION]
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

TEST("Safari keeps released Articuno and finishing Moltres in the legendary list")  /* SAFARI_RETENTION SAFARI_SELECTION UNIQUE_IDENTITY */
{
    const u32 first = ROGUE_SAFARI_LEGENDS_START_INDEX;  /* SAFARI_RETENTION */
    u32 i;
    struct RogueSafariMon *entries;

    ClearSaveBlockWorld();
    ClearSaveBlockPlayer();
    SaveBlockRogue_ClearData();
    RogueSafari_ResetSpawns();
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    memset(gPlayerParty, 0, sizeof(gPlayerParty));
    gPlayerPartyCount = 0;
    SaveBlockRogue_SaveHubStates();
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    Rogue_SetCurrentDifficulty(ROGUE_MAX_BOSS_COUNT);
    CreateMon(&gPlayerParty[0], SPECIES_ARTICUNO, 50, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    CreateMon(&gPlayerParty[1], SPECIES_MOLTRES, 50, 31, TRUE, 456, OT_ID_PLAYER_ID, 0);
    gPlayerParty[0].box.metLevel = gPlayerParty[1].box.metLevel = 10;
    gPlayerParty[0].box.isShiny = gPlayerParty[1].box.isShiny = FALSE;
    CalculatePlayerPartyCount();

    RemoveMonAtSlot(0, TRUE, TRUE);
    EXPECT_EQ(gPlayerPartyCount, 1);
    EXPECT_EQ((u32)gPlayerParty[0].box.species, SPECIES_MOLTRES);
    gBattleOutcome = B_OUTCOME_WON;
    Rogue_EndRun();
    SaveBlockRogue_FormatForWriting();
    EXPECT(SaveBlockRogue_FormatForReading());
    entries = gRogueProgressPtr->safariMons;
    EXPECT_EQ((u32)entries[first].species, SPECIES_ARTICUNO);
    EXPECT_EQ((u32)entries[first + 1].species, SPECIES_MOLTRES);
    EXPECT_EQ(entries[first].priorityCounter, 0);
    EXPECT_EQ(entries[first + 1].priorityCounter, 16);
    for (i = 0; i < ROGUE_SAFARI_TOTAL_MONS; i++)  /* SAFARI_RETENTION */
        if (i != first && i != first + 1)
            EXPECT_EQ((u32)entries[i].species, SPECIES_NONE);
    RogueSafari_CreatePreview(&gEnemyParty[0], first);
    EXPECT_EQ((u32)gEnemyParty[0].box.species, SPECIES_ARTICUNO);
    EXPECT_EQ(gEnemyParty[0].box.personality, 123);

    gBattleOutcome = 0;
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    ClearSaveBlockWorld();
    SaveBlockRogue_ClearData();
}

TEST("Safari fills holes before comparing priority within each group")  /* SAFARI_RETENTION UNIQUE_IDENTITY */
{
    struct RogueSafariMon *entries;
    const u32 first = ROGUE_SAFARI_LEGENDS_START_INDEX;  /* SAFARI_RETENTION */
    const u32 last = ROGUE_SAFARI_TOTAL_MONS - 1;  /* SAFARI_RETENTION */
    const u16 species[] = { SPECIES_RATTATA, SPECIES_ARTICUNO, SPECIES_PIDGEY, SPECIES_ZAPDOS };
    u32 i;

    ClearSaveBlockWorld();
    ClearSaveBlockPlayer();
    SaveBlockRogue_ClearData();
    RogueSafari_ResetSpawns();
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    entries = gRogueProgressPtr->safariMons;
    for (i = 0; i <= last; ++i)
    {
        entries[i].species = i < first ? SPECIES_BULBASAUR : SPECIES_MOLTRES;
        entries[i].priorityCounter = 20;
    }
    entries[first - 1].species = entries[last].species = SPECIES_NONE;

    for (i = 0; i < ARRAY_COUNT(species); ++i)
    {
        CreateMon(&gPlayerParty[0], species[i], 50, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
        gPlayerParty[0].box.isShiny = FALSE;
        gPlayerPartyCount = 1;
        RemoveMonAtSlot(0, TRUE, TRUE);
        EXPECT_EQ((u32)entries[i % 2 ? last : first - 1].species, species[i]);
        EXPECT_EQ(entries[i % 2 ? last : first - 1].priorityCounter, 0);
        EXPECT_EQ(entries[0].priorityCounter, i < 2 ? 20 : 19);
        EXPECT_EQ(entries[first].priorityCounter, i < 3 ? 20 : 19);
    }
    EXPECT_EQ((u32)entries[first - 1].species, SPECIES_PIDGEY);
    EXPECT_EQ((u32)entries[last].species, SPECIES_ZAPDOS);
    ClearSaveBlockWorld();
    SaveBlockRogue_ClearData();
}

// Give an ordinary mon values which cannot be inferred from its species
// or a Unique's three tutor move IDs and one-bit stat masks.
static void CustomizeCatch(struct Pokemon *m, u8 tag)
{
    m->box.customHp = tag;  /* UNIQUE_TYPES_AND_STATS */
    m->box.customAtk = 2;  /* UNIQUE_TYPES_AND_STATS */
    m->box.customDef = 3;  /* UNIQUE_TYPES_AND_STATS */
    m->box.customSpeed = 4;  /* UNIQUE_TYPES_AND_STATS */
    m->box.customSpAtk = 5;  /* UNIQUE_TYPES_AND_STATS */
    m->box.customSpDef = 7;  /* UNIQUE_TYPES_AND_STATS */
    m->box.customType1 = F_DYNAMIC_TYPE_SET | TYPE_GHOST;  /* UNIQUE_TYPES_AND_STATS */
    m->box.customType2 = F_DYNAMIC_TYPE_SET | TYPE_DRAGON;  /* UNIQUE_TYPES_AND_STATS */
    m->box.traits.ability = ABILITY_DEFIANT;
    m->box.traits.innate = ABILITY_LIBERO;
    m->box.traits.customInnate = TRUE;  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
    m->box.hpEV = 129;
    m->box.speedEV = 208;
    m->box.friendship = 222;
    SetMonMoveSlot(m, MOVE_SURF, 0);
    SetMonMoveSlot(m, MOVE_THUNDERBOLT, 1);
    SetMonMoveSlot(m, MOVE_SWIRLING_BLADE, 2);  /* SWIRLING_BLADE_MOVE */
    SetMonMoveSlot(m, MOVE_ABSOLUTE_ZERO, 3);  /* ABSOLUTE_ZERO_ATTACK */
    m->box.ppBonuses = 0xE4;
}

static void CheckCustomization(struct Pokemon *m, u8 tag)
{
    EXPECT_EQ((u32)m->box.customHp, tag);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ((u32)m->box.customAtk, 2);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ((u32)m->box.customDef, 3);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ((u32)m->box.customSpeed, 4);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ((u32)m->box.customSpAtk, 5);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ((u32)m->box.customSpDef, 7);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ((u32)m->box.customType1, F_DYNAMIC_TYPE_SET | TYPE_GHOST);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ(m->box.customType2, F_DYNAMIC_TYPE_SET | TYPE_DRAGON);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ((u32)m->box.traits.ability, ABILITY_DEFIANT);
    EXPECT_EQ((u32)m->box.traits.innate, ABILITY_LIBERO);
    EXPECT(m->box.traits.customInnate);  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
    EXPECT_EQ(m->box.hpEV, 129);
    EXPECT_EQ(m->box.speedEV, 208);
    EXPECT_EQ(m->box.friendship, 222);
    // Build the expected list independently from the returned species and
    // level. The run deliberately equipped two moves absent from that list.
    struct Pokemon fresh = {0};
    u16 expected[MAX_MON_MOVES] = {0};
    u8 count = 0;
    CreateMon(&fresh, m->box.species, m->level, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    if (m->box.otId == sGiftId)
    {
        expected[count++] = MOVE_SURF;
        expected[count++] = MOVE_THUNDERBOLT;
        expected[count++] = MOVE_TACKLE;
    }
    for (u8 i = 0; i < MAX_MON_MOVES && count < MAX_MON_MOVES; ++i)
    {
        u16 move = GetMonData(&fresh, MON_DATA_MOVE1 + i, NULL);  /* MON_DATA_ACCESS */
        u8 j = 0;
        while (j < count && expected[j] != move)
            ++j;
        if (move != MOVE_NONE && j == count)
            expected[count++] = move;
    }
    EXPECT_EQ(m->box.ppBonuses, 0);
    for (u8 i = 0; i < MAX_MON_MOVES; ++i)
    {
        EXPECT_EQ(GetMonData(m, MON_DATA_MOVE1 + i, NULL), expected[i]);
        EXPECT_EQ(GetMonData(m, MON_DATA_PP1 + i, NULL), expected[i] ? CalculatePPWithBonus(expected[i], 0, i) : 0);
    }
}

TEST("Run customization survives decline, release, party and daycare through the same Safari writer")  /* DAYCARE_EXCHANGE SAFARI_RETENTION UNIQUE_IDENTITY */
{
    struct Pokemon *m = &gEnemyParty[0];
    ClearSaveBlockWorld();
    ClearSaveBlockPlayer();
    SaveBlockRogue_ClearData();
    RogueSafari_ResetSpawns();
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    memset(gPlayerParty, 0, sizeof(gPlayerParty));
    gPlayerPartyCount = 0;
    SaveBlockRogue_SaveHubStates();
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    for (u8 i = 1; i <= 4; i++)
    {
        CreateMon(m, SPECIES_CHARIZARD, 50, 25, TRUE, i, OT_ID_PLAYER_ID, 0);
        CustomizeCatch(m, i);
        if (i == 1)
            Rogue_DiscardedCaughtMon(m);
        else
        {
            GiveTradedMonToPlayer(m);
            if (i == 2)
                RemoveMonAtSlot(0, TRUE, TRUE);
            if (i == 4)
                Rogue_SwapMonInDaycare(&gPlayerParty[1], 2);
        }
    }
    gBattleOutcome = B_OUTCOME_FORFEITED;
    Rogue_EndRun();
    SaveBlockRogue_FormatForWriting();
    EXPECT(SaveBlockRogue_FormatForReading());
    EXPECT_EQ((u32)gSaveBlockRogue.safariCustom[0].move1, MOVE_NONE);
    EXPECT_EQ(gSaveBlockRogue.safariCustom[0].ppBonuses, 0);
    // Simulate a tagged record created before equipped moves were retired.
    gSaveBlockRogue.safariCustom[0].move1 = MOVE_SURF;
    gSaveBlockRogue.safariCustom[0].move4 = MOVE_ABSOLUTE_ZERO;  /* ABSOLUTE_ZERO_ATTACK */
    gSaveBlockRogue.safariCustom[0].ppBonuses = 0xFF;
    for (u8 i = 0; i < 4; i++)
    {
        RogueSafari_CreatePreview(m, i);
        EXPECT_EQ(m->box.personality, i + 1);
        CheckCustomization(m, i + 1);
    }
    RogueSafari_ClearSafariMonAtIdx(1);
    RogueSafari_CompactEmptyEntries();
    RogueSafari_CreatePreview(m, 1);
    CheckCustomization(m, 3);
    RogueSafari_CreatePreview(m, 2);
    CheckCustomization(m, 4);
    FlagSet(FLAG_ROGUE_WILD_SAFARI);
    RogueSafari_EnqueueBattleMonByIndex(2);
    CreateMon(m, SPECIES_CHARMANDER, 5, 31, FALSE, 0, OT_ID_PLAYER_ID, 0);
    Rogue_ModifyWildMon(m);
    CheckCustomization(m, 4);
    FlagClear(FLAG_ROGUE_WILD_SAFARI);
    gBattleOutcome = 0;
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    ClearSaveBlockWorld();
    SaveBlockRogue_ClearData();
}

TEST("Run customization overrides regenerated Unique defaults in the last legendary slot")  /* UNIQUE_IDENTITY */
{
    struct Pokemon *m = &gEnemyParty[0];
    ClearSaveBlockWorld();
    SaveBlockRogue_ClearData();
    RogueSafari_ResetSpawns();
    RogueGift_CreateWithTraits(sGiftId, sGiftTraits, m, SPECIES_ARTICUNO, 50, 31);
    CustomizeCatch(m, 6);
    for (u8 i = ROGUE_SAFARI_LEGENDS_START_INDEX; i < ROGUE_SAFARI_TOTAL_MONS; i++)  /* SAFARI_RETENTION */
        RogueSafari_PushBoxMon(&m->box);
    RogueSafari_CreatePreview(m, ROGUE_SAFARI_TOTAL_MONS - 1);  /* SAFARI_RETENTION */
    EXPECT_EQ(m->box.otId, sGiftId);
    CheckCustomization(m, 6);
    RogueSafari_ClearSafariMonAtIdx(ROGUE_SAFARI_LEGENDS_START_INDEX);  /* SAFARI_RETENTION */
    RogueSafari_CompactEmptyEntries();
    RogueSafari_CreatePreview(m, ROGUE_SAFARI_TOTAL_MONS - 2);  /* SAFARI_RETENTION */
    CheckCustomization(m, 6);
    ClearSaveBlockWorld();
    SaveBlockRogue_ClearData();
}

TEST("Run customization keeps legacy v9 Unique recipes and never reuses cleared overrides")  /* UNIQUE_IDENTITY */
{
    struct Pokemon *m = &gEnemyParty[0];
    ClearSaveBlockWorld();
    SaveBlockRogue_ClearData();
    RogueSafari_ResetSpawns();
    RogueGift_CreateWithTraits(sGiftId, sGiftTraits, m, SPECIES_CHARIZARD, 50, 31);
    CustomizeCatch(m, 7);
    RogueSafari_PushBoxMon(&m->box);
    // The old table has no extension flag. A legacy record must work
    // even if the spare bytes happen to contain nonzero data.
    gRogueProgressPtr->safariMons[0].hasCustomization = FALSE;
    RogueSafari_CreatePreview(m, 0);
    EXPECT_EQ((u32)m->box.customHp, 3);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ(GetMonData(m, MON_DATA_TYPE1, NULL), TYPE_WATER);
    RogueSafari_ClearSafariMonAtIdx(0);
    EXPECT_EQ(gSaveBlockRogue.safariCustom[0].tag, 0);
    EXPECT_EQ(gSaveBlockWorldPtr->safariTraining[0].speed, 0);
    CreateMon(m, SPECIES_RATTATA, 5, 1, TRUE, 123, OT_ID_PLAYER_ID, 0);
    RogueSafari_PushMon(m);
    RogueSafari_CreatePreview(m, 0);
    EXPECT_EQ((u32)m->box.customHp, 0);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ((u32)m->box.customType1, 0);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ(m->box.speedEV, 0);
    ClearSaveBlockWorld();
    SaveBlockRogue_ClearData();
}

TEST("Run customization keeps the exact hub moves and PP even with unequipped custom moves")  /* HUB_PARTNER_RETURN UNIQUE_IDENTITY */
{
    struct Pokemon *m = &gPlayerParty[0];
    const u32 id = OTID_FLAG_CUSTOM_MON | OTID_FLAG_DYNAMIC_CUSTOM_MON | MOVE_SURF | (MOVE_GROWL << 10);
    ClearSaveBlockWorld();
    ClearSaveBlockPlayer();
    SaveBlockRogue_ClearData();
    memset(gPlayerParty, 0, sizeof(gPlayerParty));
    gPlayerPartyCount = 1;
    RogueGift_CreateWithTraits(id, sGiftTraits, m, SPECIES_CHARMANDER, 10, 10);
    SetMonMoveSlot(m, MOVE_EMBER, 0);
    SetMonMoveSlot(m, MOVE_SCRATCH, 1);
    SetMonMoveSlot(m, MOVE_GROWL, 2);
    SetMonMoveSlot(m, MOVE_SMOKESCREEN, 3);
    m->box.ppBonuses = 1 | (2 << 2) | (3 << 4);
    m->box.ppmove1 = 7;
    m->box.ppmove2 = 9;
    m->box.ppmove3 = 0;
    m->box.ppmove4 = 12;
    *Rogue_GetDaycareBoxMon(1) = m->box;
    Rogue_GetDaycareBoxMon(1)->personality++;
    SaveBlockRogue_SaveHubStates();
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    SetMonMoveSlot(m, MOVE_SURF, 0);
    SetMonMoveSlot(m, MOVE_THUNDERBOLT, 1);
    SetMonMoveSlot(m, MOVE_ABSOLUTE_ZERO, 2);  /* ABSOLUTE_ZERO_ATTACK */
    SetMonMoveSlot(m, MOVE_PROTECT, 3);
    m->box.ppBonuses = 0xFF;
    m->box.attackIV = 31;
    m->box.nature = NATURE_MODEST;
    Rogue_GetDaycareBoxMon(1)->move1 = MOVE_SURF;
    Rogue_GetDaycareBoxMon(1)->ppBonuses = 0;
    SaveBlockRogue_FormatForWriting();
    EXPECT(SaveBlockRogue_FormatForReading());
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    SaveBlockRogue_LoadHubStates();
    for (u8 i = 0; i < 2; ++i)
    {
        struct BoxPokemon *b = i ? Rogue_GetDaycareBoxMon(1) : &m->box;
        EXPECT_EQ(b->otId, id);
        EXPECT_EQ(RogueGift_GetCustomMonMove(b->otId, 0), MOVE_SURF);
        EXPECT_EQ((u32)b->move1, MOVE_EMBER);
        EXPECT_EQ((u32)b->move2, MOVE_SCRATCH);
        EXPECT_EQ((u32)b->move3, MOVE_GROWL);
        EXPECT_EQ((u32)b->move4, MOVE_SMOKESCREEN);
        EXPECT_EQ(b->ppBonuses, 1 | (2 << 2) | (3 << 4));
        EXPECT_EQ(b->ppmove1, 7);
        EXPECT_EQ(b->ppmove2, 9);
        EXPECT_EQ(b->ppmove3, 0);
        EXPECT_EQ(b->ppmove4, 12);
    }
    EXPECT_EQ((u32)m->box.attackIV, 31);
    EXPECT_EQ((u32)m->box.nature, NATURE_MODEST);
    memset(gPlayerParty, 0, sizeof(gPlayerParty));
    gPlayerPartyCount = 0;
    ClearSaveBlockWorld();
    SaveBlockRogue_ClearData();
}

TEST("Run customization puts a forgotten custom move first in Safari without duplicating a species move")  /* SAFARI_RECONSTRUCTION UNIQUE_IDENTITY */
{
    struct Pokemon *m = &gEnemyParty[0];
    ClearSaveBlockWorld();
    ClearSaveBlockPlayer();
    SaveBlockRogue_ClearData();
    RogueSafari_ResetSpawns();
    CreateMon(m, SPECIES_CHARMANDER, STARTER_MON_LEVEL, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    u16 first = m->box.move1;
    u16 second = m->box.move2;
    EXPECT(first && second && first != MOVE_SURF && second != MOVE_SURF);
    u32 id = OTID_FLAG_CUSTOM_MON | OTID_FLAG_DYNAMIC_CUSTOM_MON | MOVE_SURF | (first << 10);  /* DYNAMIC_MON_POOLS */
    RogueGift_CreateWithTraits(id, sGiftTraits, m, SPECIES_CHARIZARD, 50, 31);
    SetMonMoveSlot(m, MOVE_ABSOLUTE_ZERO, 0);  /* ABSOLUTE_ZERO_ATTACK */
    SetMonMoveSlot(m, MOVE_PROTECT, 1);
    m->box.ppBonuses = 0xFF;
    RogueSafari_PushBoxMon(&m->box);
    RogueSafari_CreatePreview(m, 0);
    EXPECT_EQ((u32)m->box.species, SPECIES_CHARMANDER);
    EXPECT_EQ((u32)m->box.move1, MOVE_SURF);
    EXPECT_EQ((u32)m->box.move2, first);
    EXPECT_EQ((u32)m->box.move3, second);
    EXPECT_EQ(m->box.ppBonuses, 0);
    EXPECT_EQ(m->box.ppmove1, CalculatePPWithBonus(MOVE_SURF, 0, 0));
    ClearSaveBlockWorld();
    SaveBlockRogue_ClearData();
}
