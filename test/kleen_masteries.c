#include "global.h"
#include "config/za_megas.h"  /* MASTERY_REWARDS */
#include "test/test.h"
#include "event_data.h"
#include "item.h"
#include "rogue_controller.h"
#include "rogue_query.h"
#include "rogue_quest.h"
#include "rogue_save.h"
#include "constants/rogue.h"

static const struct
{
    u16 item, species, quest, mega;
} sUnlocks[] =
{
    { ITEM_CLEFABLITE, SPECIES_CLEFABLE, QUEST_ID_CLEFFA_MASTERY, SPECIES_CLEFABLE_MEGA },
    { ITEM_VICTREEBELITE, SPECIES_VICTREEBEL, QUEST_ID_BELLSPROUT_MASTERY, SPECIES_VICTREEBEL_MEGA },
    { ITEM_STARMINITE, SPECIES_STARMIE, QUEST_ID_STARYU_MASTERY, SPECIES_STARMIE_MEGA },
    { ITEM_DRAGONINITE, SPECIES_DRAGONITE, QUEST_ID_DRATINI_MASTERY, SPECIES_DRAGONITE_MEGA },
    { ITEM_MEGANIUMITE, SPECIES_MEGANIUM, QUEST_ID_CHIKORITA_MASTERY, SPECIES_MEGANIUM_MEGA },
    { ITEM_FERALIGITE, SPECIES_FERALIGATR, QUEST_ID_TOTODILE_MASTERY, SPECIES_FERALIGATR_MEGA },
    { ITEM_SKARMORITE, SPECIES_SKARMORY, QUEST_ID_SKARMORY_MASTERY, SPECIES_SKARMORY_MEGA },
    { ITEM_FROSLASSITE, SPECIES_FROSLASS, QUEST_ID_SNORUNT_MASTERY, SPECIES_FROSLASS_MEGA },
    { ITEM_EMBOARITE, SPECIES_EMBOAR, QUEST_ID_TEPIG_MASTERY, SPECIES_EMBOAR_MEGA },
    { ITEM_EXCADRITE, SPECIES_EXCADRILL, QUEST_ID_DRILBUR_MASTERY, SPECIES_EXCADRILL_MEGA },
    { ITEM_SCOLIPITE, SPECIES_SCOLIPEDE, QUEST_ID_VENIPEDE_MASTERY, SPECIES_SCOLIPEDE_MEGA },
    { ITEM_SCRAFTINITE, SPECIES_SCRAFTY, QUEST_ID_SCRAGGY_MASTERY, SPECIES_SCRAFTY_MEGA },
    { ITEM_EELEKTROSSITE, SPECIES_EELEKTROSS, QUEST_ID_TYNAMO_MASTERY, SPECIES_EELEKTROSS_MEGA },
    { ITEM_CHANDELURITE, SPECIES_CHANDELURE, QUEST_ID_LITWICK_MASTERY, SPECIES_CHANDELURE_MEGA },
    { ITEM_CHESNAUGHTITE, SPECIES_CHESNAUGHT, QUEST_ID_CHESPIN_MASTERY, SPECIES_CHESNAUGHT_MEGA },
    { ITEM_DELPHOXITE, SPECIES_DELPHOX, QUEST_ID_FENNEKIN_MASTERY, SPECIES_DELPHOX_MEGA },
    { ITEM_GRENINJITE, SPECIES_GRENINJA, QUEST_ID_FROAKIE_MASTERY, SPECIES_GRENINJA_MEGA },
    { ITEM_PYROARITE, SPECIES_PYROAR, QUEST_ID_LITLEO_MASTERY, SPECIES_PYROAR_MEGA },
    { ITEM_FLOETTITE, SPECIES_FLOETTE, QUEST_ID_FLABEBE_MASTERY, SPECIES_FLOETTE_MEGA },
    { ITEM_MALAMARITE, SPECIES_MALAMAR, QUEST_ID_INKAY_MASTERY, SPECIES_MALAMAR_MEGA },
    { ITEM_BARBARACITE, SPECIES_BARBARACLE, QUEST_ID_BINACLE_MASTERY, SPECIES_BARBARACLE_MEGA },
    { ITEM_DRAGALGITE, SPECIES_DRAGALGE, QUEST_ID_SKRELP_MASTERY, SPECIES_DRAGALGE_MEGA },
    { ITEM_HAWLUCHANITE, SPECIES_HAWLUCHA, QUEST_ID_HAWLUCHA_MASTERY, SPECIES_HAWLUCHA_MEGA },
    { ITEM_ZYGARDITE, SPECIES_ZYGARDE, QUEST_ID_ZYGARDE_MASTERY, SPECIES_ZYGARDE_MEGA },
    { ITEM_DRAMPANITE, SPECIES_DRAMPA, QUEST_ID_DRAMPA_MASTERY, SPECIES_DRAMPA_MEGA },
    { ITEM_FALINKSITE, SPECIES_FALINKS, QUEST_ID_FALINKS_MASTERY, SPECIES_FALINKS_MEGA },
    { ITEM_HEATRANITE, SPECIES_HEATRAN, QUEST_ID_HEATRAN_MASTERY, SPECIES_HEATRAN_MEGA },
    { ITEM_DARKRANITE, SPECIES_DARKRAI, QUEST_ID_DARKRAI_MASTERY, SPECIES_DARKRAI_MEGA },
    { ITEM_ZERAORITE, SPECIES_ZERAORA, QUEST_ID_ZERAORA_MASTERY, SPECIES_ZERAORA_MEGA },
    { ITEM_RAICHUNITE_X, SPECIES_RAICHU, QUEST_ID_PICHU_MASTERY, SPECIES_RAICHU_MEGA_X },
    { ITEM_RAICHUNITE_Y, SPECIES_RAICHU, QUEST_ID_PICHU_MASTERY, SPECIES_RAICHU_MEGA_Y },
    { ITEM_CHIMECHITE, SPECIES_CHIMECHO, QUEST_ID_CHINGLING_MASTERY, SPECIES_CHIMECHO_MEGA },
    { ITEM_ABSOLITE_Z, SPECIES_ABSOL, QUEST_ID_ABSOL_MASTERY, SPECIES_ABSOL_MEGA_Z },
    { ITEM_STARAPTITE, SPECIES_STARAPTOR, QUEST_ID_STARLY_MASTERY, SPECIES_STARAPTOR_MEGA },
    { ITEM_GARCHOMPITE_Z, SPECIES_GARCHOMP, QUEST_ID_GIBLE_MASTERY, SPECIES_GARCHOMP_MEGA_Z },
    { ITEM_LUCARIONITE_Z, SPECIES_LUCARIO, QUEST_ID_RIOLU_MASTERY, SPECIES_LUCARIO_MEGA_Z },
    { ITEM_GOLURKITE, SPECIES_GOLURK, QUEST_ID_GOLETT_MASTERY, SPECIES_GOLURK_MEGA },
    { ITEM_MEOWSTICITE, SPECIES_MEOWSTIC, QUEST_ID_ESPURR_MASTERY, SPECIES_MEOWSTIC_MALE_MEGA },
    { ITEM_CRABOMINITE, SPECIES_CRABOMINABLE, QUEST_ID_CRABRAWLER_MASTERY, SPECIES_CRABOMINABLE_MEGA },
    { ITEM_GOLISOPITE, SPECIES_GOLISOPOD, QUEST_ID_WIMPOD_MASTERY, SPECIES_GOLISOPOD_MEGA },
    { ITEM_MAGEARNITE, SPECIES_MAGEARNA, QUEST_ID_MAGEARNA_MASTERY, SPECIES_MAGEARNA_MEGA },
    { ITEM_SCOVILLAINITE, SPECIES_SCOVILLAIN, QUEST_ID_CAPSAKID_MASTERY, SPECIES_SCOVILLAIN_MEGA },
    { ITEM_BAXCALIBRITE, SPECIES_BAXCALIBUR, QUEST_ID_FRIGIBAX_MASTERY, SPECIES_BAXCALIBUR_MEGA },
    { ITEM_TATSUGIRINITE, SPECIES_TATSUGIRI, QUEST_ID_TATSUGIRI_MASTERY, SPECIES_TATSUGIRI_CURLY_MEGA },
    { ITEM_GLIMMORANITE, SPECIES_GLIMMORA, QUEST_ID_GLIMMET_MASTERY, SPECIES_GLIMMORA_MEGA },
    { ITEM_LEGEND_PLATE, SPECIES_ARCEUS, QUEST_ID_ARCEUS_MASTERY, SPECIES_NONE },  /* LEGEND_TYPE_SELECTION */
    { ITEM_LEGEND_MEMORY, SPECIES_SILVALLY, QUEST_ID_SILVALLY_MASTERY, SPECIES_NONE },  /* LEGEND_TYPE_SELECTION */
};

// Independent expectations for the two build configurations.
static const u16 sStagedStones[] = {
    ITEM_ZYGARDITE, ITEM_HEATRANITE, ITEM_DARKRANITE, ITEM_ZERAORITE,
    ITEM_ABSOLITE_Z, ITEM_GARCHOMPITE_Z, ITEM_LUCARIONITE_Z, ITEM_GOLISOPITE,
    ITEM_MAGEARNITE, ITEM_BAXCALIBRITE, ITEM_TATSUGIRINITE,
};
static const u16 sReservedQuests[] = {
    QUEST_ID_HEATRAN_MASTERY, QUEST_ID_DARKRAI_MASTERY, QUEST_ID_ZERAORA_MASTERY,
    QUEST_ID_WIMPOD_MASTERY, QUEST_ID_FRIGIBAX_MASTERY, QUEST_ID_TATSUGIRI_MASTERY,
};

static bool8 ExpectEnabled(u16 item)
{
    u32 i;
    for (i = 0; i < ARRAY_COUNT(sStagedStones); ++i)
        if (item == sStagedStones[i])
            return KLEEN_PREVIEW_MEGAS;
    return TRUE;
}

static void InitMasteries(void)  /* MASTERY_REWARDS */
{
    SaveBlockRogue_ClearData();
    UpdateBagItemsPointers();
    RogueQuery_Init();
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    FlagSet(FLAG_SYS_MASTERIES_UNLOCKED);
    RogueQuest_OnNewGame();
}

static void CheckShop(bool8 available)
{
    u16 price = 0;
    u32 i, j;
    const u16 *list;
    Rogue_OpenMartQuery(ROGUE_SHOP_RARE_HELD_ITEMS, &price);
    RogueListQuery_Begin();
    list = RogueListQuery_CollapseItems(ITEM_SORT_MODE_TYPE, FALSE);
    for (i = 0; i < ARRAY_COUNT(sUnlocks); ++i)
    {
        for (j = 0; list[j] != ITEM_NONE && list[j] != sUnlocks[i].item; ++j)
            ;
        EXPECT_EQ(list[j], available && ExpectEnabled(sUnlocks[i].item) ? sUnlocks[i].item : ITEM_NONE);
    }
    RogueListQuery_End();
    Rogue_CloseMartQuery();
}

TEST("Kleen mastery rewards are absent until claimed and appear in the actual sorted shop list")  /* MASTERY_REWARDS */
{
    u32 i, j, q;
    InitMasteries();
    CheckShop(FALSE);
    for (i = 0; i < ARRAY_COUNT(sUnlocks); ++i)
    {
        u32 matches = 0;
        for (q = 0; q < QUEST_ID_COUNT; ++q)
        {
            for (j = 0; j < RogueQuest_GetRewardCount(q); ++j)
            {
                const struct RogueQuestReward *reward = RogueQuest_GetReward(q, j);
                if (reward->type == QUEST_REWARD_SHOP_ITEM && reward->perType.shopItem.item == sUnlocks[i].item)
                {
                    EXPECT_EQ(q, sUnlocks[i].quest);
                    ++matches;
                }
            }
        }
        EXPECT_EQ(matches, ExpectEnabled(sUnlocks[i].item));
        RogueQuest_SetMonMasteryFlag(sUnlocks[i].species);
    }
    RogueQuest_ActivateQuestsFor(QUEST_CONST_IS_MON_MASTERY);
    RogueQuest_OnTrigger(QUEST_TRIGGER_ENTER_HALL_OF_FAME);
    CheckShop(FALSE);
    RogueQuest_BeginRewardSequence();
    for (i = 0; i < ARRAY_COUNT(sUnlocks); ++i)
    {
        q = sUnlocks[i].quest;
        if (!KLEEN_PREVIEW_MEGAS)
        {
            for (j = 0; j < ARRAY_COUNT(sReservedQuests); ++j)
                if (q == sReservedQuests[j])
                    break;
            if (j < ARRAY_COUNT(sReservedQuests))
            {
                EXPECT(!RogueQuest_HasPendingRewards(q));
                continue;
            }
        }
        if (!RogueQuest_HasCollectedRewards(q))
        {
            EXPECT(RogueQuest_HasPendingRewards(q));
            EXPECT(RogueQuest_TryCollectRewards(q));
        }
        EXPECT(RogueQuest_HasCollectedRewards(q));
    }
    RogueQuest_EndRewardSequence();
    CheckShop(TRUE);
}

TEST("Kleen mastery old v9 tracker credit is claimable once and unrelated progress stays intact")  /* MASTERY_REWARDS */
{
    u8 original[sizeof(gRogueProgressPtr->questStates)];  /* FOUR_SAVE_BLOCKS */
    InitMasteries();
    RogueQuest_SetStateFlag(QUEST_ID_TERAPAGOS_MASTERY, QUEST_STATE_PINNED, TRUE);
    RogueQuest_SetMonMasteryFlag(SPECIES_DRAGONITE);
    RogueQuest_SetMonMasteryFlag(SPECIES_VICTREEBEL);
    memcpy(original, gRogueProgressPtr->questStates, sizeof(original));
    memset(gSaveBlockRogue.extraQuestStates, 0, sizeof(gSaveBlockRogue.extraQuestStates));
    RogueQuest_OnLoadGame();
    EXPECT_EQ(memcmp(original, gRogueProgressPtr->questStates, sizeof(original)), 0);
    EXPECT(RogueQuest_HasPendingRewards(QUEST_ID_DRATINI_MASTERY));
    EXPECT(RogueQuest_HasPendingRewards(QUEST_ID_BELLSPROUT_MASTERY));
    EXPECT(!RogueQuest_HasPendingRewards(QUEST_ID_CLEFFA_MASTERY));
    EXPECT(RogueQuest_TryCollectRewards(QUEST_ID_DRATINI_MASTERY));
    RogueQuest_OnLoadGame();
    EXPECT(RogueQuest_HasCollectedRewards(QUEST_ID_DRATINI_MASTERY));
    EXPECT(RogueQuest_HasPendingRewards(QUEST_ID_BELLSPROUT_MASTERY));
    EXPECT_EQ(memcmp(original, gRogueProgressPtr->questStates, sizeof(original)), 0);
}

TEST("Kleen mastery an old mid-run save can qualify on its first Hall of Fame")  /* MASTERY_REWARDS */
{
    InitMasteries();
    memset(gSaveBlockRogue.extraQuestStates, 0, sizeof(gSaveBlockRogue.extraQuestStates));
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    RogueQuest_OnLoadGame();
    EXPECT(RogueQuest_IsQuestActive(QUEST_ID_DRATINI_MASTERY));
    gPlayerPartyCount = 1;
    gPlayerParty[0].box.species = SPECIES_DRAGONITE;
    RogueQuest_SetMonMasteryFlagFromParty();
    RogueQuest_OnTrigger(QUEST_TRIGGER_ENTER_HALL_OF_FAME);
    EXPECT(RogueQuest_HasPendingRewards(QUEST_ID_DRATINI_MASTERY));
    EXPECT(!RogueQuest_HasPendingRewards(QUEST_ID_GLIMMET_MASTERY));
}

TEST("Kleen mastery quest book order covers every ID once and keeps Pichu beside Cleffa")  /* MASTERY_REWARDS */
{
    u32 sort, i, q;
    InitMasteries();
    for (sort = 0; sort < 2; ++sort)
    {
        u8 seen[QUEST_ID_COUNT] = {0};
        for (i = 0; i < QUEST_ID_COUNT; ++i)
        {
            q = RogueQuest_GetOrderedQuest(i, sort);
            EXPECT(q < QUEST_ID_COUNT);
            if (q >= QUEST_ID_COUNT)
                return;
            EXPECT(!seen[q]);
            seen[q] = 1;
            if (!sort && q == QUEST_ID_PICHU_MASTERY)
                EXPECT_EQ(RogueQuest_GetOrderedQuest(i + 1, FALSE), QUEST_ID_CLEFFA_MASTERY);
        }
    }
}

static void CheckMegaFamily(u16 mega, u16 owner)
{
    memset(gRogueProgressPtr->monMasteryFlags, 0, sizeof(gRogueProgressPtr->monMasteryFlags));
    RogueQuest_SetMonMasteryFlag(mega);
    EXPECT(RogueQuest_GetMonMasteryFlag(owner));
}

TEST("Kleen mastery each new Mega form maps to the same tracker entry as its stone owner")  /* MASTERY_REWARDS */
{
    u32 i, count = 0;
    InitMasteries();
    for (i = 0; i < ARRAY_COUNT(sUnlocks); ++i)
    {
        if (sUnlocks[i].mega == SPECIES_NONE)
            continue;
        CheckMegaFamily(sUnlocks[i].mega, sUnlocks[i].species);
        ++count;
    }
    EXPECT_EQ(count, 45);
    CheckMegaFamily(SPECIES_MEOWSTIC_FEMALE_MEGA, SPECIES_MEOWSTIC);
    CheckMegaFamily(SPECIES_MAGEARNA_ORIGINAL_COLOR_MEGA, SPECIES_MAGEARNA);
    CheckMegaFamily(SPECIES_TATSUGIRI_DROOPY_MEGA, SPECIES_TATSUGIRI);
    CheckMegaFamily(SPECIES_TATSUGIRI_STRETCHY_MEGA, SPECIES_TATSUGIRI);
}

#if !KLEEN_PREVIEW_MEGAS
TEST("Kleen mastery dormant records stay hidden and unmodified even with stale pending flags")  /* MASTERY_REWARDS */
{
    u32 i;
    InitMasteries();
    EXPECT_EQ(RogueQuest_GetQuestTotalCountFor(QUEST_CONST_IS_MON_MASTERY, TRUE), 133);
    for (i = 0; i < ARRAY_COUNT(sReservedQuests); ++i)
    {
        u16 q = sReservedQuests[i];
        struct RogueQuestState *record = &gSaveBlockRogue.extraQuestStates[q - V9_ORIGINAL_QUEST_COUNT];
        EXPECT_EQ((u16)record->stateFlags, 0);
        EXPECT(!RogueQuest_TryUnlockQuest(q));
        record->stateFlags = QUEST_STATE_UNLOCKED | QUEST_STATE_ACTIVE | QUEST_STATE_HAS_COMPLETE
                           | QUEST_STATE_PENDING_REWARDS | QUEST_STATE_PINNED;
    }
    RogueQuest_OnLoadGame();
    RogueQuest_ActivateQuestsFor(QUEST_CONST_IS_MON_MASTERY);
    RogueQuest_OnTrigger(QUEST_TRIGGER_ENTER_HALL_OF_FAME);
    for (i = 0; i < ARRAY_COUNT(sReservedQuests); ++i)
    {
        u16 q = sReservedQuests[i];
        EXPECT(!RogueQuest_IsQuestVisible(q));
        EXPECT(!RogueQuest_IsQuestUnlocked(q));
        EXPECT(!RogueQuest_IsQuestActive(q));
        EXPECT(!RogueQuest_HasPendingRewards(q));
        EXPECT(!RogueQuest_TryCollectRewards(q));
        EXPECT_EQ(RogueQuest_GetRewardCount(q), 0);
        EXPECT_EQ((u16)gSaveBlockRogue.extraQuestStates[q - V9_ORIGINAL_QUEST_COUNT].stateFlags,
                  QUEST_STATE_UNLOCKED | QUEST_STATE_ACTIVE | QUEST_STATE_HAS_COMPLETE
                  | QUEST_STATE_PENDING_REWARDS | QUEST_STATE_PINNED);
    }
}

TEST("Kleen mastery deferred stones stay out of hub and run item pools")  /* PREVIEW_ONLY_MEGAS MASTERY_REWARDS */
{
    u32 i;
    InitMasteries();
    for (i = 0; i < ARRAY_COUNT(sStagedStones); ++i)
        EXPECT(!Rogue_IsItemEnabled(sStagedStones[i]));
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    for (i = 0; i < ARRAY_COUNT(sStagedStones); ++i)
        EXPECT(!Rogue_IsItemEnabled(sStagedStones[i]));
}

TEST("Kleen mastery shared quests keep their original rewards")  /* MASTERY_REWARDS */
{
    static const u16 quests[] = { QUEST_ID_ABSOL_MASTERY, QUEST_ID_GIBLE_MASTERY,
        QUEST_ID_RIOLU_MASTERY, QUEST_ID_ZYGARDE_MASTERY, QUEST_ID_MAGEARNA_MASTERY };
    static const u16 stones[] = { ITEM_ABSOLITE, ITEM_GARCHOMPITE, ITEM_LUCARIONITE };
    u32 i;
    InitMasteries();
    for (i = 0; i < ARRAY_COUNT(quests); ++i)
    {
        const struct RogueQuestReward *r;
        EXPECT(RogueQuest_IsQuestVisible(quests[i]));
        EXPECT_EQ(RogueQuest_GetRewardCount(quests[i]), 2);
        EXPECT_EQ(RogueQuest_GetReward(quests[i], 0)->type, QUEST_REWARD_MONEY);
        r = RogueQuest_GetReward(quests[i], 1);
        if (i < ARRAY_COUNT(stones))
        {
            EXPECT_EQ(r->type, QUEST_REWARD_SHOP_ITEM);
            EXPECT_EQ(r->perType.shopItem.item, stones[i]);
        }
        else if (quests[i] == QUEST_ID_ZYGARDE_MASTERY)
        {
            EXPECT_EQ(r->type, QUEST_REWARD_ITEM);
            EXPECT_EQ(r->perType.item.item, ITEM_ZYGARDE_CUBE);
        }
        else
        {
            EXPECT_EQ(r->type, QUEST_REWARD_POKEMON);
            EXPECT_EQ(r->perType.pokemon.species, SPECIES_MAGEARNA_ORIGINAL_COLOR);
        }
    }
}
#endif
