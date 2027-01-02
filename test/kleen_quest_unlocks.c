#include "global.h"
#include "test/test.h"
#include "constants/maps.h"
#include "constants/rogue_hub.h"
#include "event_data.h"
#include "item.h"
#include "pokemon.h"
#include "pokemon_storage_system.h"
#include "rogue_hub.h"
#include "rogue_query.h"
#include "rogue_quest.h"
#include "rogue_save.h"
#include "rogue_settings.h"

#ifdef ROGUE_DEBUG
// Use real quest records, including the expansion tail, and real award
// functions. A synthetic flag-only quest would miss mixed reward bugs.
static void PrepareQuestHub(void)
{
    SaveBlockRogue_ClearData();
    UpdateBagItemsPointers();
    ClearBag();
    RogueQuery_Init();
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    FlagClear(FLAG_SYS_CHALLENGES_UNLOCKED);
    FlagClear(FLAG_SYS_MASTERIES_UNLOCKED);
    FlagClear(FLAG_ROGUE_UNLOCKED_VICTORY_LAP);
    FlagClear(FLAG_ROGUE_UNLOCKED_MAP_TELEPORT);
    gSaveBlockWorldPtr->location.mapGroup = MAP_GROUP(ROGUE_HUB);
    gSaveBlockWorldPtr->money = 17;
    gSaveBlockPlayerPtr->playerOutfitUnlockFlags = 0;
    memset(gPlayerParty, 0, sizeof(gPlayerParty));
    gPlayerPartyCount = 0;
    Rogue_ResetSettingsToDefaults();
    RogueQuest_OnNewGame();
    EXPECT(RogueQuest_CanManage());
}

TEST("Kleen quest repair restores earned flags, upgrades, outfits and quests without paying twice")
{
    u16 failed;
    u32 money, outfit;
    PrepareQuestHub();
    EXPECT_EQ(RogueQuest_RestoreUnlocks(), 0);
    EXPECT(!RogueHub_HasLocalUpgrade(HUB_UPGRADE_LAB_UNIQUE_TYPINGS));
    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_TO_ADVENTUREEMARK, QUEST_DEBUG_FINISH, &failed), 1);
    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_PLASMA_TRIUMPH, QUEST_DEBUG_FINISH, &failed), 1);
    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_CHAMPION, QUEST_DEBUG_FINISH, &failed), 1);
    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_Z_A_ROYALE, QUEST_DEBUG_FINISH, &failed), 1);
    EXPECT(RogueQuest_HasPendingRewards(QUEST_ID_Z_A_ROYALE));
    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_Z_A_ROYALE, QUEST_DEBUG_REWARD, &failed), 1);
    EXPECT_EQ(failed, 0);
    EXPECT_EQ(gPlayerPartyCount, 2);
    EXPECT(RogueHub_HasLocalUpgrade(HUB_UPGRADE_LAB_UNIQUE_TYPINGS));
    money = gSaveBlockWorldPtr->money;
    EXPECT(money > 17);

    // Simulate the save just before the new upgrade was added.
    RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_TYPINGS, FALSE);
    RogueQuest_OnLoadGame();
    EXPECT(RogueHub_HasLocalUpgrade(HUB_UPGRADE_LAB_UNIQUE_TYPINGS));
    RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_TYPINGS, FALSE);
    RogueQuest_SetStateFlag(QUEST_ID_WELCOME_HOME, QUEST_STATE_UNLOCKED, FALSE);
    RogueQuest_SetStateFlag(QUEST_ID_CHAMPION, QUEST_STATE_PINNED, TRUE);
    EXPECT(RogueQuest_RestoreUnlocks() >= 4);
    EXPECT(RogueQuest_IsQuestUnlocked(QUEST_ID_WELCOME_HOME));
    EXPECT(FlagGet(FLAG_ROGUE_UNLOCKED_VICTORY_LAP));
    EXPECT(!FlagGet(FLAG_ROGUE_UNLOCKED_MAP_TELEPORT));
    EXPECT(RogueHub_HasLocalUpgrade(HUB_UPGRADE_LAB_UNIQUE_TYPINGS));
    outfit = gSaveBlockPlayerPtr->playerOutfitUnlockFlags;
    EXPECT(outfit != 0);
    EXPECT_EQ(RogueQuest_RestoreUnlocks(), 0);
    EXPECT_EQ(gSaveBlockPlayerPtr->playerOutfitUnlockFlags, outfit);
    EXPECT_EQ(gSaveBlockWorldPtr->money, money);
    EXPECT_EQ(gPlayerPartyCount, 2);
    EXPECT_EQ(CountTotalItemQuantityInBag(ITEM_BUILDING_SUPPLIES), 0);
    EXPECT(RogueQuest_GetStateFlag(QUEST_ID_CHAMPION, QUEST_STATE_PINNED));
    EXPECT(RogueQuest_HasPendingRewards(QUEST_ID_CHAMPION));
    EXPECT(RogueQuest_HasCollectedRewards(QUEST_ID_Z_A_ROYALE));
    EXPECT(!RogueQuest_TryCollectRewards(QUEST_ID_Z_A_ROYALE));
}

TEST("Kleen quest repair rejects an active run even if the player is still on the hub map")
{
    u16 failed;
    PrepareQuestHub();
    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_Z_A_ROYALE, QUEST_DEBUG_FINISH, &failed), 1);
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    EXPECT(!RogueQuest_CanManage());
    EXPECT_EQ(RogueQuest_RestoreUnlocks(), 0);
    EXPECT(!RogueHub_HasLocalUpgrade(HUB_UPGRADE_LAB_UNIQUE_TYPINGS));
    EXPECT(RogueQuest_HasPendingRewards(QUEST_ID_Z_A_ROYALE));

    // The same pending quest is repairable back in the hub. Its pair
    // of Pokémon must remain available to claim at the Quest Board.
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    EXPECT(RogueQuest_RestoreUnlocks() > 0);
    EXPECT(RogueHub_HasLocalUpgrade(HUB_UPGRADE_LAB_UNIQUE_TYPINGS));
    EXPECT(RogueQuest_HasPendingRewards(QUEST_ID_Z_A_ROYALE));
    EXPECT_EQ(gPlayerPartyCount, 0);
}

TEST("Kleen quest debug lock preserves claims, bulk finish skips dormant masteries and respects the hub")
{
    u16 failed, id, count = 0;
    PrepareQuestHub();
    for (id = 0; id < QUEST_ID_COUNT; ++id)
        count += RogueQuest_DebugAvailable(id);
    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_COUNT, QUEST_DEBUG_LOCK, &failed), count);
    RogueQuest_OnLoadGame();
    for (id = 0; id < QUEST_ID_COUNT; ++id)
    {
        EXPECT(!RogueQuest_IsQuestUnlocked(id));
        EXPECT(!RogueQuest_IsQuestActive(id));
    }
    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_COUNT, QUEST_DEBUG_UNLOCK, &failed), count);
    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_COUNT, QUEST_DEBUG_FINISH, &failed), count);
    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_COUNT, QUEST_DEBUG_FINISH, &failed), 0);
    for (id = 0; id < QUEST_ID_COUNT; ++id)
    {
        EXPECT_EQ(RogueQuest_HasPendingRewards(id), RogueQuest_DebugAvailable(id));
        EXPECT(!RogueQuest_IsQuestActive(id));
    }

    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_CHAMPION, QUEST_DEBUG_REWARD, &failed), 1);
    EXPECT(FlagGet(FLAG_ROGUE_UNLOCKED_VICTORY_LAP));
    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_CHAMPION, QUEST_DEBUG_LOCK, &failed), 1);
    EXPECT(!RogueQuest_IsQuestVisible(QUEST_ID_CHAMPION));
    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_CHAMPION, QUEST_DEBUG_UNLOCK, &failed), 1);
    EXPECT(RogueQuest_HasCollectedRewards(QUEST_ID_CHAMPION));
    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_CHAMPION, QUEST_DEBUG_REWARD, &failed), 0);
    EXPECT_EQ(failed, 0);
    FlagClear(FLAG_ROGUE_UNLOCKED_VICTORY_LAP);
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    EXPECT_EQ(RogueQuest_RestoreUnlocks(), 0);
    EXPECT(!FlagGet(FLAG_ROGUE_UNLOCKED_VICTORY_LAP));
    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_COUNT, QUEST_DEBUG_LOCK, &failed), 0);
    EXPECT_EQ(failed, 1);
    EXPECT(RogueQuest_IsQuestUnlocked(QUEST_ID_CHAMPION));
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    gSaveBlockWorldPtr->location.mapGroup = MAP_GROUP(ROGUE_ENCOUNTER_GAME_SHOW);
    EXPECT(!RogueQuest_CanManage());
}

TEST("Kleen quest debug checks both Pokemon fit before paying any part of a mixed prize")
{
    u16 failed;
    u32 b, i;
    PrepareQuestHub();
    RogueQuest_DebugApply(QUEST_ID_Z_A_ROYALE, QUEST_DEBUG_FINISH, &failed);
    for (i = 0; i < PARTY_SIZE - 1; ++i)
        gPlayerParty[i].box.species = SPECIES_EEVEE;
    gPlayerPartyCount = PARTY_SIZE - 1;
    for (b = 0; b < TOTAL_BOXES_COUNT; ++b)
        for (i = 0; i < IN_BOX_COUNT; ++i)
            GetBoxedMonPtr(b, i)->species = SPECIES_EEVEE;
    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_Z_A_ROYALE, QUEST_DEBUG_REWARD, &failed), 0);
    EXPECT_EQ(failed, 1);
    EXPECT_EQ(gSaveBlockWorldPtr->money, 17);
    EXPECT_EQ(gPlayerPartyCount, PARTY_SIZE - 1);
    EXPECT(!RogueHub_HasLocalUpgrade(HUB_UPGRADE_LAB_UNIQUE_TYPINGS));
    EXPECT(RogueQuest_HasPendingRewards(QUEST_ID_Z_A_ROYALE));

    // The failed claim is still fully available once both slots are free.
    gPlayerParty[PARTY_SIZE - 2].box.species = SPECIES_NONE;
    --gPlayerPartyCount;
    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_Z_A_ROYALE, QUEST_DEBUG_REWARD, &failed), 1);
    EXPECT_EQ(failed, 0);
    EXPECT_EQ(gPlayerPartyCount, PARTY_SIZE);
    EXPECT(RogueQuest_HasCollectedRewards(QUEST_ID_Z_A_ROYALE));
}

TEST("Kleen quest debug all rewards is repeat-safe across the three save arrays")
{
    u16 failed, paid;
    u32 money;
    PrepareQuestHub();
    RogueQuest_DebugApply(QUEST_ID_COUNT, QUEST_DEBUG_FINISH, &failed);
    paid = RogueQuest_DebugApply(QUEST_ID_COUNT, QUEST_DEBUG_REWARD, &failed);
    EXPECT(paid > 200);
    EXPECT_EQ(failed, 0);
    EXPECT(!RogueQuest_HasAnyPendingRewards());
    money = gSaveBlockWorldPtr->money;
    EXPECT_EQ(RogueQuest_DebugApply(QUEST_ID_COUNT, QUEST_DEBUG_REWARD, &failed), 0);
    EXPECT_EQ(failed, 0);
    EXPECT_EQ(gSaveBlockWorldPtr->money, money);
    EXPECT_EQ(RogueQuest_RestoreUnlocks(), 0);
}
#endif
