#include "global.h"
#include "test/test.h"
#include "event_data.h"
#include "load_save.h"
#include "menu.h"
#include "string_util.h"
#include "pokemon.h"
#include "party_menu.h"
#include "rogue_controller.h"
#include "rogue_hub.h"
#include "rogue_save.h"
#include "rogue_quest.h"
#include "item.h"
#include "rogue_settings.h"
#include "rogue_trainers.h"
#include "constants/abilities.h"
#include "constants/items.h"
#include "script_pokemon_util.h"
#include "pokemon_storage_system.h"
#include "pokedex.h"
#include "debug.h"
#include "constants/rogue_hub.h"

// Build genuine hub records. No mock levels, special party layout or  [DAYCARE_EXCHANGE HUB_PARTNER_RETURN]
// alternative EXP formula is used when calling the production functions.
static void InitDaycare(u8 count, u8 level, u8 capacity, u8 share)  /* DAYCARE_EXCHANGE DAYCARE_REWARDS */
{
    ClearSaveBlockWorld();
    ClearSaveBlockPlayer();
    SaveBlockRogue_ClearData();
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    memset(gPlayerParty, 0, sizeof(gPlayerParty));
    gPlayerPartyCount = count;
    for (u8 i = 0; i < count; ++i)
        CreateMon(&gPlayerParty[i], SPECIES_CHARMANDER + i, level, 10, TRUE, 123 + i, OT_ID_PLAYER_ID, 0);
    RogueHub_SetUpgrade(HUB_UPGRADE_DAY_CARE_CAPACITY0, capacity >= 2);
    RogueHub_SetUpgrade(HUB_UPGRADE_DAY_CARE_CAPACITY1, capacity >= 3);
    RogueHub_SetUpgrade(HUB_UPGRADE_DAY_CARE_EXP_SHARE0, share >= 1);
    RogueHub_SetUpgrade(HUB_UPGRADE_DAY_CARE_EXP_SHARE1, share >= 2);
    RogueHub_SetUpgrade(HUB_UPGRADE_DAY_CARE_EXP_SHARE2, share >= 3);
    Rogue_SetCurrentDifficulty(4);
}

static struct BoxPokemon *Park(u8 slot, u8 level)
{
    struct BoxPokemon *box = Rogue_GetDaycareBoxMon(slot);
    CreateBoxMon(box, SPECIES_BULBASAUR + slot, level, 11, TRUE, 777 + slot, OT_ID_PLAYER_ID, 0);
    return box;
}

// The ROM runner reuses each emulator for several unrelated tests.
// Restore the same empty hub used at startup, including difficulty,
// so subsequent battle tests do not inherit our level cap or party.
static void FinishDaycare(void)  /* DAYCARE_EXCHANGE */
{
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    memset(gPlayerParty, 0, sizeof(gPlayerParty));
    memset(gEnemyParty, 0, sizeof(gEnemyParty));
    memset(gSaveBlockPcPtr->boxes, 0, sizeof(gSaveBlockPcPtr->boxes));
    gPlayerPartyCount = 0;
    ClearSaveBlockWorld();
    ClearSaveBlockPlayer();
    SaveBlockRogue_ClearData();
}

TEST("Daycare EXP still applies with a level 100 partner and an empty middle slot")  /* DAYCARE_EXCHANGE DAYCARE_REWARDS HUB_PARTNER_RETURN */
{
    InitDaycare(1, MAX_LEVEL, 3, 3);
    Park(0, 20);
    Park(2, 98);
    Rogue_PostRunRewardLvls();
    EXPECT_EQ(GetLevelFromBoxMonExp(Rogue_GetDaycareBoxMon(0)), 28);
    EXPECT_EQ(GetLevelFromBoxMonExp(Rogue_GetDaycareBoxMon(2)), 100);
    EXPECT_EQ((u16)Rogue_GetDaycareBoxMon(1)->species, SPECIES_NONE);
    EXPECT_EQ(gPlayerParty[0].level, 100);
    FinishDaycare();
}

TEST("Daycare EXP handles every share tier, solo and multiple partners, and three capacities")  /* DAYCARE_EXCHANGE DAYCARE_REWARDS HUB_PARTNER_RETURN */
{
    for (u8 size = 1; size <= 2; size++)
    {
        for (u8 capacity = 1; capacity <= 3; capacity++)
        {
            for (u8 share = 0; share <= 3; share++)
            {
                InitDaycare(size, 10, capacity, share);
                const u8 levels = size == 1 ? 8 : 4;
                for (u8 i = 0; i < DAYCARE_SLOT_COUNT; i++)
                    Park(i, 20 + i);
                EXPECT_EQ(Rogue_PostRunRewardLvls(), levels);
                EXPECT_EQ(gPlayerParty[0].level, 10 + levels);
                for (u8 i = 0; i < DAYCARE_SLOT_COUNT; i++)
                {
                    u8 bonus = share && i < capacity ? levels >> (3 - share) : 0;
                    EXPECT_EQ(GetLevelFromBoxMonExp(Rogue_GetDaycareBoxMon(i)), 20 + i + bonus);
                }
            }
        }
    }
    FinishDaycare();
}

TEST("Daycare no badges gives no EXP and a fractional share rounds up to at least one")  /* DAYCARE_EXCHANGE DAYCARE_REWARDS HUB_PARTNER_RETURN */
{
    InitDaycare(2, 12, 3, 1);
    struct BoxPokemon *box = Park(2, 10);
    Rogue_SetCurrentDifficulty(0);
    Rogue_PostRunRewardLvls();
    EXPECT_EQ(GetLevelFromBoxMonExp(box), 10);
    Rogue_SetCurrentDifficulty(1);
    Rogue_PostRunRewardLvls();
    EXPECT_EQ(GetLevelFromBoxMonExp(box), 11);
    FinishDaycare();
}

TEST("Daycare rewards preserve empty slots, custom traits, friendship and enemy party memory")  /* DAYCARE_EXCHANGE DAYCARE_REWARDS HUB_PARTNER_RETURN */
{
    InitDaycare(1, 10, 3, 3);
    struct BoxPokemon *box = Park(2, 50);
    box->traits.innate = ABILITY_DEFIANT;
    box->innateActive = TRUE;  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
    gEnemyParty[PARTY_SIZE - 1] = gPlayerParty[0];
    struct BoxPokemon before = *box;
    Rogue_PostRunRewardLvls();
    EXPECT_EQ(GetLevelFromBoxMonExp(box), 58);
    before.experience = box->experience;
    EXPECT_EQ(memcmp(&before, box, sizeof(before)), 0);
    EXPECT_EQ((u16)gEnemyParty[PARTY_SIZE - 1].box.species, SPECIES_CHARMANDER);
    FinishDaycare();
}

TEST("Daycare hub save follows training across a full party swap and restores original slots")  /* RUN_CATCH_FLOW DAYCARE_EXCHANGE HUB_PARTNER_RETURN */
{
    InitDaycare(PARTY_SIZE, 22, 3, 0);
    Park(2, 39);
    Rogue_GetDaycareBoxMon(2)->traits.customInnate = TRUE;  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
    Rogue_GetDaycareBoxMon(2)->traits.innate = ABILITY_COMPETITIVE;
    SaveBlockRogue_SaveHubStates();
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    gPlayerParty[3].rogueExtraData.isSafariIllegal = TRUE;
    gRogueProgressPtr->daycarePokemon[2].isSafariIllegal = TRUE;
    gPlayerParty[3].box.attackIV = 31;
    gPlayerParty[3].box.nature = 15;
    Rogue_SwapMonInDaycare(&gPlayerParty[3], 2);
    EXPECT_EQ(gPlayerParty[3].box.personality, 779);
    EXPECT_EQ(Rogue_GetDaycareBoxMon(2)->personality, 126);
    gPlayerParty[3].box.attackIV = 30;
    gPlayerParty[3].box.nature = 3;
    EXPECT(UnlockMonInnate(&gPlayerParty[3], ABILITY_COMPETITIVE));  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
    SaveBlockRogue_RecordRunInnateUnlock(&gPlayerParty[3]);
    SaveBlockRogue_FormatForWriting();
    EXPECT(SaveBlockRogue_FormatForReading());
    EXPECT_EQ(Rogue_GetDaycareBoxMon(2)->personality, 126);
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    SaveBlockRogue_LoadHubStates();
    EXPECT_EQ(gPlayerParty[3].box.personality, 126);
    EXPECT_EQ(gPlayerParty[3].level, 22);
    EXPECT_EQ((u8)gPlayerParty[3].box.attackIV, 31);
    EXPECT_EQ((u8)gPlayerParty[3].box.nature, 15);
    struct BoxPokemon *original = Rogue_GetDaycareBoxMon(2);
    EXPECT_EQ(original->personality, 779);
    EXPECT_EQ(GetLevelFromBoxMonExp(original), 39);
    EXPECT_EQ((u8)original->attackIV, 30);
    EXPECT_EQ((u8)original->nature, 3);
    EXPECT((bool8)original->innateActive);  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
    EXPECT_EQ((u16)original->traits.innate, ABILITY_COMPETITIVE);
    FinishDaycare();
}

TEST("Daycare deposit and direct withdrawal preserve identities, apply the run level floor and compact the party")  /* DAYCARE_EXCHANGE DAYCARE_REWARDS HUB_PARTNER_RETURN */
{
    InitDaycare(3, 10, 3, 0);
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    gPlayerParty[0].rogueExtraData.isSafariIllegal = TRUE;
    Rogue_SwapMonInDaycare(gPlayerParty, 2);
    EXPECT_EQ(gPlayerPartyCount, 2);
    EXPECT_EQ(gPlayerParty[0].box.personality, 124);
    EXPECT_EQ(Rogue_GetDaycareBoxMon(2)->personality, 123);
    EXPECT(gRogueProgressPtr->daycarePokemon[2].isSafariIllegal);
    Rogue_SwapMonInDaycare(&gPlayerParty[5], 2);
    EXPECT_EQ(gPlayerPartyCount, 3);
    EXPECT_EQ(gPlayerParty[2].box.personality, 123);
    EXPECT_EQ(gPlayerParty[2].level, Rogue_CalculatePlayerMonLvl() - 5);
    EXPECT(gPlayerParty[2].rogueExtraData.isSafariIllegal);
    EXPECT_EQ((u16)Rogue_GetDaycareBoxMon(2)->species, SPECIES_NONE);
    EXPECT(!gRogueProgressPtr->daycarePokemon[2].isSafariIllegal);
    FinishDaycare();
}

TEST("Daycare phone list respects output capacity and keeps empty middle slots in place")  /* DAYCARE_EXCHANGE HUB_PARTNER_RETURN */
{
    struct MenuAction entries[3] = {0};
    u8 count;
    InitDaycare(1, 18, 3, 0);
    Park(0, 5);
    Park(2, 7);
    Rogue_DaycareMultichoiceCallback(entries, &count, 1);
    EXPECT_EQ(count, 1);
    EXPECT(entries[1].text == NULL);
    EXPECT(entries[2].text == NULL);
    Rogue_DaycareMultichoiceCallback(entries, &count, 3);
    EXPECT_EQ(count, 3);
    EXPECT(entries[0].text == gStringVar1);
    EXPECT(entries[1].text != NULL && entries[1].text != gStringVar2);
    EXPECT(entries[2].text == gStringVar3);
    FinishDaycare();
}

TEST("Daycare innate patch survives a subsequent departure of a withdrawn partner")  /* DAYCARE_EXCHANGE PERMANENT_INNATE HUB_PARTNER_RETURN DUAL_ABILITY_LOGIC */
{
    InitDaycare(1, 30, 2, 0);
    struct BoxPokemon *box = Park(1, 20);
    box->traits.customInnate = TRUE;  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
    box->traits.innate = ABILITY_COMPETITIVE;
    SaveBlockRogue_SaveHubStates();
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    Rogue_SwapMonInDaycare(&gPlayerParty[5], 1);
    EXPECT(UnlockMonInnate(&gPlayerParty[1], ABILITY_COMPETITIVE));  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
    SaveBlockRogue_RecordRunInnateUnlock(&gPlayerParty[1]);
    ZeroMonData(&gPlayerParty[1]);
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    SaveBlockRogue_LoadHubStates();
    EXPECT(box->innateActive);  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
    EXPECT_EQ((u16)box->traits.innate, ABILITY_COMPETITIVE);
    FinishDaycare();
}

extern void Rogue_TestPrepareRunParty(void);

// Kleen | Exercise the same party and daycare conversion as departure.
// Use ordinary and Fast Path as controls so a change to the shared starter
// level or hub copy cannot silently raise every starter in the game.
TEST("Kleen Gauntlet starts six partners and daycare at 100 with every eligible tutor move")
{
    for (u8 mode = 0; mode < ROGUE_GAME_MODE_COUNT; ++mode)
    {
        bool8 gauntlet = mode == ROGUE_GAME_MODE_GAUNTLET || mode == ROGUE_GAME_MODE_RAINBOW_GAUNTLET;
        u8 level = gauntlet ? MAX_LEVEL : STARTER_MON_LEVEL;
        InitDaycare(PARTY_SIZE, 25, 1, 0);
        Rogue_SetCurrentDifficulty(0);
        Rogue_SetConfigRange(CONFIG_RANGE_GAME_MODE_NUM, mode);
        Rogue_SetConfigToggle(CONFIG_TOGGLE_BAG_WIPE, FALSE);
        Park(0, 37);
        SaveBlockRogue_SaveHubStates();
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        Rogue_TestPrepareRunParty();
        for (u8 i = 0; i < PARTY_SIZE; ++i)
        {
            EXPECT_EQ(gPlayerParty[i].level, level);
            EXPECT_EQ(GetLevelFromBoxMonExp(&gPlayerParty[i].box), level);
        }
        EXPECT_EQ(GetLevelFromBoxMonExp(Rogue_GetDaycareBoxMon(0)), level);
        if (gauntlet)
        {
            // Charizard occupies slot three in InitDaycare. At zero badges,
            // compare the actual menu list against its full species profile.
            struct Pokemon *mon = &gPlayerParty[2];
            const u16 *profile = gRoguePokemonProfiles[SPECIES_CHARIZARD].tutorMoves;
            u16 moves[255];
            u8 count = GetTutorMoves(mon, moves, ARRAY_COUNT(moves));
            u8 hidden = 0, expected = 0;
            Rogue_ModifyTutorMoves(mon, 2 /* TEACH_STATE_TUTOR_MOVES */, &count, &hidden, moves);
            for (; *profile != MOVE_NONE; ++profile)
                if (BattleMoveIdToItemId(*profile) == ITEM_NONE && !MonKnowsMove(mon, *profile))
                {
                    EXPECT(expected < count);
                    EXPECT_EQ(moves[expected], *profile);
                    ++expected;
                }
            EXPECT_EQ(count, expected);
            EXPECT_EQ(hidden, 0);
            EXPECT_EQ(Rogue_GetStartingMonCapacity(), PARTY_SIZE);
            EXPECT_EQ(Rogue_CalculateBossMonLvl(), MAX_LEVEL);
            EXPECT_EQ(Rogue_GetModeRules()->initialLevelOffset, 0);
        }
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        SaveBlockRogue_LoadHubStates();
        EXPECT_EQ(gPlayerParty[PARTY_SIZE - 1].level, 25);
        EXPECT_EQ(GetLevelFromBoxMonExp(Rogue_GetDaycareBoxMon(0)), 37);
    }
    FinishDaycare();
}

TEST("Daycare Fresh Start hides only the temporary copy and both modes restore all three originals")  /* DAYCARE_EXCHANGE HUB_PARTNER_RETURN */
{
    for (u8 fresh = 0; fresh <= 1; fresh++)
    {
        InitDaycare(1, 25, 3, 3);
        Rogue_SetConfigToggle(CONFIG_TOGGLE_BAG_WIPE, fresh);
        for (u8 i = 0; i < 3; i++)
        {
            struct BoxPokemon *box = Park(i, 39 + i);
            box->heldItem = ITEM_SMALL_COIN_CASE;
            box->isShiny = TRUE;
            box->traits.innate = ABILITY_DEFIANT;
            box->innateActive = TRUE;  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
        }
        struct RogueDaycarePokemon before[3];
        memcpy(before, gRogueProgressPtr->daycarePokemon, sizeof(before));
        SaveBlockRogue_SaveHubStates();
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        Rogue_TestPrepareDaycareForRun();
        SaveBlockRogue_FormatForWriting();
        EXPECT(SaveBlockRogue_FormatForReading());
        for (u8 i = 0; i < 3; i++)
        {
            struct BoxPokemon *box = Rogue_GetDaycareBoxMon(i);
            EXPECT_EQ((u16)box->species, fresh ? SPECIES_NONE : SPECIES_BULBASAUR + i);
            EXPECT_EQ(gRogueProgressPtr->daycarePokemon[i].isSafariIllegal, !fresh);
            EXPECT_EQ((u16)box->heldItem, ITEM_NONE);
            if (!fresh)
            {
                EXPECT_EQ(GetLevelFromBoxMonExp(box), STARTER_MON_LEVEL);
                EXPECT(box->isShiny && box->innateActive);  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
                EXPECT_EQ(box->personality, 777 + i);
            }
        }
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        SaveBlockRogue_LoadHubStates();
        EXPECT_EQ(memcmp(before, gRogueProgressPtr->daycarePokemon, sizeof(before)), 0);
    }
    FinishDaycare();
}

TEST("Daycare long Victory Laps cap both rewards without touching eggs or empty slots")  /* DAYCARE_EXCHANGE DAYCARE_REWARDS HUB_PARTNER_RETURN */
{
    InitDaycare(1, 10, 3, 1);
    Park(0, 60);
    Park(1, 1)->isEgg = TRUE;
    gRogueRun.victoryLapTotalWins = 150;
    Rogue_PostRunRewardLvls();
    EXPECT_EQ(gPlayerParty[0].level, 100);
    EXPECT_EQ(GetLevelFromBoxMonExp(Rogue_GetDaycareBoxMon(0)), 100);
    EXPECT_EQ(GetLevelFromBoxMonExp(Rogue_GetDaycareBoxMon(1)), 1);
    EXPECT_EQ((u16)Rogue_GetDaycareBoxMon(2)->species, SPECIES_NONE);
    FinishDaycare();
}

TEST("Daycare high-level withdrawal never lowers a catch or confuses it with the original partner")  /* DAYCARE_EXCHANGE DAYCARE_REWARDS HUB_PARTNER_RETURN */
{
    InitDaycare(1, 80, 3, 3);
    Park(2, 95);
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    gPlayerParty[0].rogueExtraData.isSafariIllegal = TRUE;
    Rogue_SwapMonInDaycare(gPlayerParty, 2);
    EXPECT_EQ(gPlayerParty[0].level, 95);
    EXPECT(!gPlayerParty[0].rogueExtraData.isSafariIllegal);
    EXPECT(gRogueProgressPtr->daycarePokemon[2].isSafariIllegal);
    Rogue_SwapMonInDaycare(gPlayerParty, 2);
    EXPECT_EQ(gPlayerParty[0].level, 80);
    EXPECT(gPlayerParty[0].rogueExtraData.isSafariIllegal);
    EXPECT(!gRogueProgressPtr->daycarePokemon[2].isSafariIllegal);
    FinishDaycare();
}

TEST("Daycare breeder can deliver to the party or PC and reports full storage without overwriting a mon")  /* DAYCARE_EXCHANGE HUB_PARTNER_RETURN */
{
    InitDaycare(5, 20, 3, 0);
    EXPECT_EQ(ScriptGiveEgg(SPECIES_BULBASAUR), MON_GIVEN_TO_PARTY);
    EXPECT(gPlayerParty[5].box.isEgg);
    EXPECT_EQ((u16)gPlayerParty[5].box.species, SPECIES_BULBASAUR);
    for (u8 i = 0; i < TOTAL_BOXES_COUNT; ++i)
        for (u8 j = 0; j < IN_BOX_COUNT; ++j)
            gSaveBlockPcPtr->boxes[i][j] = gPlayerParty[0].box;
    EXPECT_EQ(ScriptGiveEgg(SPECIES_SQUIRTLE), MON_CANT_GIVE);
    struct BoxPokemon *last = &gSaveBlockPcPtr->boxes[TOTAL_BOXES_COUNT-1][IN_BOX_COUNT-1];
    EXPECT_EQ((u16)last->species, SPECIES_CHARMANDER);
    ZeroBoxMonData(last);
    EXPECT_EQ(ScriptGiveEgg(SPECIES_SQUIRTLE), MON_GIVEN_TO_PC);
    EXPECT_EQ((u16)last->species, SPECIES_SQUIRTLE);
    EXPECT(last->isEgg);
    FinishDaycare();
}

#if DEBUG_OVERWORLD_MENU
TEST("Daycare debug dex rebuild retains shiny residents and separates Vivillon from Arceus")  /* DAYCARE_EXCHANGE HUB_PARTNER_RETURN */
{
    InitDaycare(1, 20, 3, 0);
    memset(gSaveBlockPcPtr->boxes, 0, sizeof(gSaveBlockPcPtr->boxes));
    Park(2, 20)->isShiny = TRUE;
    gSaveBlockPcPtr->boxes[0][0].species = SPECIES_VIVILLON_POLAR;
    gSaveBlockPcPtr->boxes[0][1].species = SPECIES_SQUIRTLE;
    gSaveBlockPcPtr->boxes[0][1].isEgg = TRUE;
    Debug_UpdateDexFlags(TRUE);
    EXPECT(GetSetPokedexSpeciesFlag(SPECIES_ARCEUS, FLAG_GET_CAUGHT));
    Debug_UpdateDexFlags(FALSE);
    EXPECT(!GetSetPokedexSpeciesFlag(SPECIES_ARCEUS, FLAG_GET_CAUGHT));
    EXPECT(GetSetPokedexSpeciesFlag(SPECIES_VIVILLON, FLAG_GET_CAUGHT));
    EXPECT(GetSetPokedexSpeciesFlag(SPECIES_VENUSAUR, FLAG_GET_CAUGHT_SHINY));
    EXPECT(GetSetPokedexSpeciesFlag(SPECIES_CHARMANDER, FLAG_GET_CAUGHT));
    EXPECT(!GetSetPokedexSpeciesFlag(SPECIES_SQUIRTLE, FLAG_GET_CAUGHT));
    FinishDaycare();
}
#endif

// Kleen | Use real hub records. Winning mastery applies to a whole family,
// but does not put a G-Max form on every stage of that family.
TEST("Kleen G-Max mastery and individual factors only show on compatible forms")
{
    InitDaycare(3, 40, 0, 0);
    ClearBag();
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    EXPECT(!Rogue_TryGiveMaxMushroom(&gPlayerParty[2]));
    EXPECT_EQ(Rogue_GetGmaxStatus(SPECIES_CHARIZARD, FALSE), ROGUE_GMAX_CAN_UNLOCK);
    EXPECT(AddBagItem(ITEM_MAX_MUSHROOMS, 1));
    EXPECT(!Rogue_TryGiveMaxMushroom(&gPlayerParty[0]));
    RogueQuest_SetMonMasteryFlag(SPECIES_CHARIZARD);
    EXPECT(RogueQuest_GetMonMasteryFlag(SPECIES_CHARMANDER));
    EXPECT_EQ(Rogue_GetGmaxStatus(SPECIES_CHARMANDER, FALSE), ROGUE_GMAX_UNAVAILABLE);
    EXPECT_EQ(Rogue_GetGmaxStatus(SPECIES_CHARMANDER, TRUE), ROGUE_GMAX_UNAVAILABLE);
    EXPECT_EQ(Rogue_GetGmaxStatus(SPECIES_EGG, TRUE), ROGUE_GMAX_UNAVAILABLE);
    EXPECT_EQ(Rogue_GetGmaxStatus(SPECIES_CHARIZARD_MEGA_X, TRUE), ROGUE_GMAX_UNAVAILABLE);
    EXPECT_EQ(Rogue_GetGmaxStatus(SPECIES_CHARIZARD, FALSE), ROGUE_GMAX_MASTERY);
    EXPECT_EQ(Rogue_GetGmaxStatus(SPECIES_CHARIZARD_GIGANTAMAX, FALSE), ROGUE_GMAX_FACTOR);
    EXPECT(!Rogue_TryGiveMaxMushroom(&gPlayerParty[2]));
    EXPECT(!GetMonData(&gPlayerParty[2], MON_DATA_GIGANTAMAX_FACTOR, NULL));
    EXPECT(CheckBagHasItem(ITEM_MAX_MUSHROOMS, 1));
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    ClearBag();
    FinishDaycare();
}

TEST("Kleen G-Max Mushroom follows a withdrawn partner through saving and a trade")
{
    InitDaycare(3, 40, 3, 0);
    Park(2, 39); // Venusaur
    ClearBag();
    SaveBlockRogue_SaveHubStates();
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    gRogueProgressPtr->daycarePokemon[2].isSafariIllegal = TRUE;
    gPlayerParty[2].rogueExtraData.isSafariIllegal = TRUE;
    Rogue_SwapMonInDaycare(&gPlayerParty[2], 2);
    EXPECT_EQ(gPlayerParty[2].box.personality, 779);
    EXPECT(AddBagItem(ITEM_MAX_MUSHROOMS, 2));
    EXPECT(Rogue_TryGiveMaxMushroom(&gPlayerParty[2]));
    EXPECT(GetMonData(&gPlayerParty[2], MON_DATA_GIGANTAMAX_FACTOR, NULL));
    EXPECT(!Rogue_TryGiveMaxMushroom(&gPlayerParty[2]));
    EXPECT(CheckBagHasItem(ITEM_MAX_MUSHROOMS, 1));
    EXPECT(!CheckBagHasItem(ITEM_MAX_MUSHROOMS, 2));
    SaveBlockRogue_FormatForWriting();
    EXPECT(SaveBlockRogue_FormatForReading());
    CreateMon(&gPlayerParty[2], SPECIES_VENUSAUR, 40, 10, TRUE, 999, OT_ID_PLAYER_ID, 0);
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    SaveBlockRogue_LoadHubStates();
    EXPECT_EQ(Rogue_GetDaycareBoxMon(2)->personality, 779);
    EXPECT((bool8)Rogue_GetDaycareBoxMon(2)->gigantamaxFactor);
    EXPECT(!GetMonData(&gPlayerParty[2], MON_DATA_GIGANTAMAX_FACTOR, NULL));
    FinishDaycare();
}

TEST("Kleen G-Max recovers an older mid-run factor after a temporary evolution")
{
    InitDaycare(1, 15, 0, 0);
    SaveBlockRogue_SaveHubStates();
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    gPlayerParty[0].box.species = SPECIES_CHARIZARD;
    gPlayerParty[0].box.gigantamaxFactor = TRUE;
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    SaveBlockRogue_LoadHubStates();
    EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_SPECIES, NULL), SPECIES_CHARMANDER);
    EXPECT(GetMonData(&gPlayerParty[0], MON_DATA_GIGANTAMAX_FACTOR, NULL));
    EXPECT_EQ(gPlayerParty[0].level, 15);
    FinishDaycare();
}
