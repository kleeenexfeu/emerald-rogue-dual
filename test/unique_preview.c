#include "global.h"
#include "battle.h"
#include "constants/abilities.h"
#include "test/test.h"
#include "random.h"
#include "play_time.h"
#include "rogue_gifts.h"
#include "rogue_hub.h"
#include "rogue_query.h"
#include "rogue_quest.h"
#include "rogue_save.h"
#include "event_data.h"

#define TRACKED_ID(first, second) (OTID_FLAG_CUSTOM_MON | OTID_FLAG_DYNAMIC_CUSTOM_MON \
                                   | (first) | ((second) << 10) | (MOVE_METRONOME << 20))

static void CheckTrackedTypes(u32 id, u8 flags, u8 expectedFlags, u8 first, u8 second)  /* UNIQUE_IDENTITY */
{
    struct Pokemon *mon = &gEnemyParty[0];
    struct UniqueTraits traits = {  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
        .innate = ABILITY_PIXILATE, .customInnate = TRUE, .types = flags,  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
        .stats = (1 << STAT_DEF) | (1 << STAT_SPATK), .rarity = UNIQUE_RARITY_EPIC,
    };

    // Exercise both the preview's interpretation and creation from an old tracker roll.
    EXPECT_EQ(RogueGift_ResolveTypeFlags(SPECIES_LARVITAR, id, flags), expectedFlags);
    RogueGift_CreateWithTraits(id, traits, mon, SPECIES_LARVITAR, 25, 31);
    EXPECT_EQ((u32)mon->box.traits.types, expectedFlags);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE1, NULL), first);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE2, NULL), second);
    EXPECT_EQ(GetMonData(mon, MON_DATA_CUSTOM_TYPE1, NULL), (expectedFlags & 1) ? F_DYNAMIC_TYPE_SET | first : 0);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ(GetMonData(mon, MON_DATA_CUSTOM_TYPE2, NULL), (expectedFlags & 2) ? F_DYNAMIC_TYPE_SET | second : 0);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ(mon->box.otId, id);
    EXPECT_EQ(GetMonData(mon, MON_DATA_INNATE_ID, NULL), ABILITY_PIXILATE);  /* INNATE_ASSIGNMENTS DUAL_ABILITY_LOGIC */
    EXPECT_EQ(GetMonData(mon, MON_DATA_CUSTOM_DEF, NULL), 3);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ(GetMonData(mon, MON_DATA_CUSTOM_SPATK, NULL), 3);  /* UNIQUE_TYPES_AND_STATS */
}

TEST("Kleen Unique Lab Z-A Royale unlocks only new type rolls")
{
    struct UniqueTraits before, after;
    u32 i, id, upgradeCount = 0;
    SaveBlockRogue_ClearData();
    RogueQuery_Init();
    EXPECT_EQ(sizeof(gRogueProgressPtr->hubMap.upgradeFlags), 6);
    EXPECT(!RogueHub_HasUpgrade(HUB_UPGRADE_LAB_UNIQUE_TYPINGS));
    for (i = 0; i < RogueQuest_GetRewardCount(QUEST_ID_Z_A_ROYALE); ++i)
    {
        const struct RogueQuestReward *reward = RogueQuest_GetReward(QUEST_ID_Z_A_ROYALE, i);
        if (reward->type == QUEST_REWARD_HUB_UPGRADE)
        {
            EXPECT_EQ(reward->perType.hubUpgrade.upgradeId, HUB_UPGRADE_LAB_UNIQUE_TYPINGS);
            EXPECT(reward->customPopup != NULL);
            ++upgradeCount;
        }
    }
    EXPECT_EQ(upgradeCount, 1);

    // Reproduce the same tracker roll on either side of the unlock.
    // The upgrade adds a chance to change type, not a guaranteed change.
    for (i = 0; i < 32; ++i)
    {
        RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_TYPINGS, FALSE);
        SeedRng(i);
        id = RogueGift_CreateDynamicMonId(UNIQUE_RARITY_EPIC, SPECIES_LARVITAR, &before);
        EXPECT_EQ((u32)before.types, 0);
        RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_TYPINGS, TRUE);
        SeedRng(i);
        EXPECT_EQ(RogueGift_CreateDynamicMonId(UNIQUE_RARITY_EPIC, SPECIES_LARVITAR, &after), id);
        if (after.types != 0)
            break;
    }
    EXPECT(i < 32);
    after.types = 0;
    EXPECT_EQ(memcmp(&before, &after, sizeof(before)), 0);

    // A monster from a pre-upgrade save can already have custom types.
    // Reconstructing it while locked must retain both of those types.
    RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_TYPINGS, FALSE);
    CheckTrackedTypes(TRACKED_ID(MOVE_SURF, MOVE_THUNDERBOLT), 3, 3, TYPE_WATER, TYPE_ELECTRIC);
}

TEST("Unique preview and encounter keep Larvitar's Ground type for two Ghost rolls")  /* UNIQUE_IDENTITY UNIQUE_TYPES_AND_STATS */
{
    CheckTrackedTypes(TRACKED_ID(MOVE_POLTERGEIST, MOVE_RAGE_FIST), 3, 1, TYPE_GHOST, TYPE_GROUND);
}

TEST("Unique preview respects independent single-slot choices and no change")  /* UNIQUE_IDENTITY */
{
    u32 id = TRACKED_ID(MOVE_POLTERGEIST, MOVE_RAGE_FIST);
    CheckTrackedTypes(id, 0, 0, TYPE_ROCK, TYPE_GROUND);
    CheckTrackedTypes(id, 1, 1, TYPE_GHOST, TYPE_GROUND);
    CheckTrackedTypes(id, 2, 2, TYPE_ROCK, TYPE_GHOST);
}

TEST("Unique preview keeps distinct types and a real Normal type override")  /* UNIQUE_IDENTITY UNIQUE_TYPES_AND_STATS */
{
    CheckTrackedTypes(TRACKED_ID(MOVE_SURF, MOVE_THUNDERBOLT), 3, 3, TYPE_WATER, TYPE_ELECTRIC);
    CheckTrackedTypes(TRACKED_ID(MOVE_TACKLE, MOVE_SCRATCH), 3, 1, TYPE_NORMAL, TYPE_GROUND);
}

TEST("Kleen Unique preview keeps Dragon and Fire on the reported Epic Reshiram")
{
    struct Pokemon *mon = &gEnemyParty[0];
    u32 id = OTID_FLAG_CUSTOM_MON | OTID_FLAG_DYNAMIC_CUSTOM_MON
           | MOVE_V_CREATE | (MOVE_THUNDERCLAP << 10) | (MOVE_MAKE_IT_RAIN << 20);
    struct UniqueTraits traits = {
        .rarity = UNIQUE_RARITY_EPIC, .types = 1, .innate = ABILITY_GUTS, .customInnate = TRUE,
        .stats = (1 << STAT_DEF) | (1 << STAT_SPEED),
    };

    EXPECT_EQ(RogueGift_ResolveTypeFlags(SPECIES_RESHIRAM, id, traits.types), 0);
    RogueGift_CreateWithTraits(id, traits, mon, SPECIES_RESHIRAM, 25, 31);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE1, NULL), TYPE_DRAGON);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE2, NULL), TYPE_FIRE);
    EXPECT_EQ(GetMonData(mon, MON_DATA_CUSTOM_TYPE1, NULL), 0);
    EXPECT_EQ((u32)mon->box.traits.types, 0);
    EXPECT_EQ(GetMonData(mon, MON_DATA_INNATE_ID, NULL), ABILITY_GUTS);
    EXPECT_EQ(GetMonData(mon, MON_DATA_CUSTOM_DEF, NULL), 3);
    EXPECT_EQ(GetMonData(mon, MON_DATA_CUSTOM_SPEED, NULL), 3);
    EXPECT_EQ(GetMonData(mon, MON_DATA_MOVE1, NULL), MOVE_V_CREATE);
    EXPECT_EQ(GetMonData(mon, MON_DATA_MOVE2, NULL), MOVE_THUNDERCLAP);
    EXPECT_EQ(GetMonData(mon, MON_DATA_MOVE3, NULL), MOVE_MAKE_IT_RAIN);

    // Both changes together are valid even though the first alone is not.
    traits.types = 3;
    RogueGift_CreateWithTraits(id, traits, mon, SPECIES_RESHIRAM, 25, 31);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE1, NULL), TYPE_FIRE);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE2, NULL), TYPE_ELECTRIC);
}

TEST("Kleen Unique preview rejects either collision but preserves a complete swap")
{
    u32 swap = TRACKED_ID(MOVE_EARTHQUAKE, MOVE_ROCK_SLIDE);
    CheckTrackedTypes(swap, 1, 0, TYPE_ROCK, TYPE_GROUND);
    CheckTrackedTypes(swap, 2, 0, TYPE_ROCK, TYPE_GROUND);
    CheckTrackedTypes(swap, 3, 3, TYPE_GROUND, TYPE_ROCK);
    CheckTrackedTypes(TRACKED_ID(MOVE_EARTHQUAKE, MOVE_DIG), 3, 0, TYPE_ROCK, TYPE_GROUND);
    CheckTrackedTypes(TRACKED_ID(MOVE_EARTHQUAKE, MOVE_NONE), 3, 0, TYPE_ROCK, TYPE_GROUND);
}

TEST("Kleen Unique preview respects evolution and old saved overrides without editing the record")
{
    struct Pokemon *mon = &gEnemyParty[0];
    struct UniqueTraits traits = {.types = 1};
    u32 id = TRACKED_ID(MOVE_FLY, MOVE_THUNDERBOLT);
    RogueGift_CreateWithTraits(id, traits, mon, SPECIES_CHARMANDER, 25, 31);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE1, NULL), TYPE_FLYING);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE2, NULL), TYPE_FIRE);

    // Simulate the same saved bytes after evolution. Charizard already has Flying.
    mon->box.species = SPECIES_CHARIZARD;
    struct BoxPokemon before = mon->box;
    EXPECT_EQ(RogueGift_ActiveTypeFlags(&mon->box), 0);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE1, NULL), TYPE_FIRE);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE2, NULL), TYPE_FLYING);
    EXPECT(GetIndividualMonPalette(&mon->box, SPECIES_CHARIZARD, 0, FALSE)
           == GetMonSpritePalFromSpecies(SPECIES_CHARIZARD, 0, FALSE));
    EXPECT_EQ(memcmp(&before, &mon->box, sizeof(before)), 0);
    mon->box.species = SPECIES_CHARMANDER;
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE1, NULL), TYPE_FLYING);

    // A party editor change independent of the stored move is still intentional.
    mon->box.species = SPECIES_CHARIZARD;
    mon->box.customType1 = F_DYNAMIC_TYPE_SET | TYPE_WATER;
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE1, NULL), TYPE_WATER);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE2, NULL), TYPE_FLYING);
}

TEST("Unique preview shortcut requires both the lab upgrade and meeting Bill")  /* UNIQUE_IDENTITY */
{
    // Test both orders, including older saves with the building already
    // purchased but Bill's introduction still pending.
    SaveBlockRogue_ClearData();
    FlagClear(FLAG_ROGUE_MET_BILL);
    RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_LAB, FALSE);
    EXPECT(!RogueGift_CanConsultUniquePC());
    RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_LAB, TRUE);
    EXPECT(!RogueGift_CanConsultUniquePC());
    FlagSet(FLAG_ROGUE_MET_BILL);
    EXPECT(RogueGift_CanConsultUniquePC());
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    EXPECT(RogueGift_CanConsultUniquePC());
    RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_LAB, FALSE);
    EXPECT(!RogueGift_CanConsultUniquePC());
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    FlagClear(FLAG_ROGUE_MET_BILL);
}

static void CheckUniquePCRefresh(bool32 inRun)  /* UNIQUE_IDENTITY UNIQUE_PC_MENU */
{
    struct UniqueMon *entries;
    struct UniqueMon before[DYNAMIC_UNIQUE_MON_COUNT];
    RAND_TYPE mainRng, runRng;
    u32 i, j;
    SaveBlockRogue_ClearData();
    if (inRun)
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    else
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_LAB, TRUE);
    RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_SLOTS0, FALSE);
    RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_SLOTS1, FALSE);

    // The first timer expired. Both survivors move one place without
    // inheriting another record's remaining time, moves or traits.
    entries = RogueGift_GetDynamicUniqueMon(0);
    entries[0] = (struct UniqueMon){
        .species = SPECIES_EEVEE, .customMonId = TRACKED_ID(MOVE_TACKLE, MOVE_SURF), .countDown = 0
    };
    entries[1] = (struct UniqueMon){
        .species = SPECIES_PIDGEY, .customMonId = TRACKED_ID(MOVE_SURF, MOVE_THUNDERBOLT),
        .traits = {.types = 1, .ability = ABILITY_LEVITATE}, .countDown = 17
    };
    entries[2] = (struct UniqueMon){
        .species = SPECIES_LARVITAR, .customMonId = TRACKED_ID(MOVE_POLTERGEIST, MOVE_RAGE_FIST),
        .traits = {.types = 2, .innate = ABILITY_PIXILATE, .customInnate = TRUE, .stats = 5}, .countDown = 91
    };
    memcpy(before, entries, sizeof(before));
    RogueGift_RefreshUniquePC();
    EXPECT_EQ(memcmp(&before[1], entries, 2 * sizeof(*entries)), 0);
    EXPECT_EQ((u32)entries[2].countDown, 120);
    for (i = 0; i < 3; ++i)
    {
        EXPECT(RogueGift_IsDynamicMonSlotEnabled(i));
        for (j = 0; j < i; ++j)
            EXPECT(entries[i].species != entries[j].species);
    }
    for (i = 3; i < DYNAMIC_UNIQUE_MON_COUNT; ++i)
        EXPECT_EQ(entries[i].customMonId, 0);

    memcpy(before, entries, sizeof(before));
    mainRng = gRngValue;
    runRng = gRngRogueValue;
    RogueGift_RefreshUniquePC();
    EXPECT_EQ(memcmp(before, entries, sizeof(before)), 0);
    EXPECT_EQ(memcmp(&mainRng, &gRngValue, sizeof(mainRng)), 0);
    EXPECT_EQ(memcmp(&runRng, &gRngRogueValue, sizeof(runRng)), 0);

    RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_SLOTS0, TRUE);
    RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_SLOTS1, TRUE);
    RogueGift_RefreshUniquePC();
    EXPECT_EQ(memcmp(before, entries, 3 * sizeof(*entries)), 0);
    EXPECT(RogueGift_IsDynamicMonSlotEnabled(3));
    EXPECT(RogueGift_IsDynamicMonSlotEnabled(4));
    EXPECT_EQ((u32)entries[3].countDown, 150);
    EXPECT_EQ((u32)entries[4].countDown, 180);
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
}

TEST("Unique preview in Bill's Lab shifts active records and appends new rolls")
{
    CheckUniquePCRefresh(FALSE);
}

TEST("Unique preview from Start shifts active records and appends new rolls during a run")
{
    CheckUniquePCRefresh(TRUE);
}

// Kleen | Exercise the actual frame counter and minute callback. A clock
// that changes visually but stops expiring tracked Pokémon still fails.
TEST("Kleen Unique Lab timers tick past 99 hours and the old 999 hour limit")
{
    SaveBlockRogue_ClearData();
    struct UniqueMon *entries = gRogueProgressPtr->dynamicUniquePokemon;
    for (u32 i = 0; i < 2; ++i)
    {
        PlayTimeCounter_Reset();
        entries[0].countDown = 2;
        entries[1].countDown = 0;
        gSaveBlockPlayerPtr->playTimeHours = i ? 999 : 99;
        gSaveBlockPlayerPtr->playTimeMinutes = 59;
        gSaveBlockPlayerPtr->playTimeSeconds = 59;
        gSaveBlockPlayerPtr->playTimeVBlanks = 59;
        PlayTimeCounter_Start();
        PlayTimeCounter_Update();
        EXPECT_EQ(gSaveBlockPlayerPtr->playTimeHours, i ? 999 : 100);
        EXPECT_EQ(gSaveBlockPlayerPtr->playTimeMinutes, 0);
        EXPECT_EQ(gSaveBlockPlayerPtr->playTimeSeconds, 0);
        EXPECT_EQ(gSaveBlockPlayerPtr->playTimeVBlanks, 0);
        EXPECT_EQ((u32)entries[0].countDown, 1);

        // A stopped clock must stay still and must not replay the last
        // tick on resume. A full additional minute expires exactly one slot.
        PlayTimeCounter_Stop();
        PlayTimeCounter_Update();
        EXPECT_EQ(gSaveBlockPlayerPtr->playTimeVBlanks, 0);
        PlayTimeCounter_Start();
        for (u32 frame = 0; frame < 60 * 60 - 1; ++frame)
            PlayTimeCounter_Update();
        EXPECT_EQ((u32)entries[0].countDown, 1);
        PlayTimeCounter_Update();
        EXPECT_EQ(gSaveBlockPlayerPtr->playTimeMinutes, 1);
        EXPECT_EQ((u32)entries[0].countDown, 0);
        EXPECT_EQ((u32)entries[1].countDown, 0);
    }
    PlayTimeCounter_Reset();
}

TEST("Kleen Unique Lab keeps the partial hour when a run crosses the hub time limit")
{
    SaveBlockRogue_ClearData();
    PlayTimeCounter_Reset();
    gSaveBlockPlayerPtr->playTimeHours = 999;
    gSaveBlockPlayerPtr->playTimeMinutes = 58;
    gSaveBlockPlayerPtr->playTimeSeconds = 40;
    SaveBlockRogue_SaveHubStates();

    // 999:58:40 plus 00:04:19 leaves 02:59 in the last displayable hour.
    // The hub restore must neither replay run minutes nor restart the clock.
    PlayTimeCounter_Reset();
    gSaveBlockPlayerPtr->playTimeMinutes = 4;
    gSaveBlockPlayerPtr->playTimeSeconds = 19;
    gSaveBlockPlayerPtr->playTimeVBlanks = 59;
    gRogueProgressPtr->dynamicUniquePokemon[0].countDown = 12;
    SaveBlockRogue_LoadHubStates();
    PlayTimeCounter_Update();
    EXPECT_EQ(gSaveBlockPlayerPtr->playTimeHours, 999);
    EXPECT_EQ(gSaveBlockPlayerPtr->playTimeMinutes, 2);
    EXPECT_EQ(gSaveBlockPlayerPtr->playTimeSeconds, 59);
    EXPECT_EQ(gSaveBlockPlayerPtr->playTimeVBlanks, 59);
    EXPECT_EQ((u32)gRogueProgressPtr->dynamicUniquePokemon[0].countDown, 12);
    PlayTimeCounter_Start();
    PlayTimeCounter_Update();
    EXPECT_EQ(gSaveBlockPlayerPtr->playTimeMinutes, 3);
    EXPECT_EQ((u32)gRogueProgressPtr->dynamicUniquePokemon[0].countDown, 11);
    PlayTimeCounter_Reset();
}

TEST("Kleen Unique Lab counts only the extra minute formed by hub and run seconds")
{
    SaveBlockRogue_ClearData();
    PlayTimeCounter_Reset();
    gSaveBlockPlayerPtr->playTimeHours = 999;
    gSaveBlockPlayerPtr->playTimeMinutes = 59;
    gSaveBlockPlayerPtr->playTimeSeconds = 40;
    SaveBlockRogue_SaveHubStates();

    // The run's seven full minutes were processed live. Its last twenty
    // seconds complete the hub's unfinished minute exactly at the hour cap.
    PlayTimeCounter_Reset();
    PlayTimeCounter_Start();
    gSaveBlockPlayerPtr->playTimeMinutes = 7;
    gSaveBlockPlayerPtr->playTimeSeconds = 20;
    gRogueProgressPtr->dynamicUniquePokemon[0].countDown = 12;
    SaveBlockRogue_LoadHubStates();
    EXPECT_EQ(gSaveBlockPlayerPtr->playTimeHours, 999);
    EXPECT_EQ(gSaveBlockPlayerPtr->playTimeMinutes, 7);
    EXPECT_EQ(gSaveBlockPlayerPtr->playTimeSeconds, 0);
    EXPECT_EQ((u32)gRogueProgressPtr->dynamicUniquePokemon[0].countDown, 11);
    PlayTimeCounter_Update();
    EXPECT_EQ(gSaveBlockPlayerPtr->playTimeVBlanks, 1);
    PlayTimeCounter_Reset();
}
