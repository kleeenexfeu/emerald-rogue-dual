#include "global.h"
#include "test/test.h"
#include "battle_setup.h"
#include "battle_tweaks.h"
#include "bg.h"
#include "data.h"
#include "dma3.h"
#include "event_object_movement.h"
#include "field_player_avatar.h"
#include "fieldmap.h"
#include "menu.h"
#include "overworld.h"
#include "rogue_player_customisation.h"
#include "script.h"
#include "sprite.h"
#include "string_util.h"
#include "task.h"
#include "window.h"
#include "constants/event_objects.h"
#include "constants/maps.h"
#include "constants/moves.h"
#include "event_data.h"
#include "item.h"
#include "pokemon.h"
#include "random.h"
#include "rogue_adventurepaths.h"
#include "rogue_controller.h"
#include "rogue_gifts.h"
#include "rogue_gameshow.h"
#include "rogue_pokedex.h"
#include "rogue_query.h"
#include "rogue_quest.h"
#include "rogue_save.h"
#include "rogue_settings.h"
#include "rogue_trainers.h"
#include "constants/rogue.h"
#include "constants/abilities.h"
#include "constants/rogue_pokedex.h"

extern void Rogue_HasDefeatedAllRouteTrainers(void);
extern void Rogue_BattleTower_GiveReward(void);
extern void Rogue_TestGenerateGameShowPrizes(void);
extern void TestInitMapLayoutData(struct MapHeader *header);

static void PrepareEncounter(void)
{
    SaveBlockRogue_ClearData();
    ClearBag();
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    FlagSet(FLAG_SYS_CHALLENGES_UNLOCKED);
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    memset(&gRogueAdvPath, 0, sizeof(gRogueAdvPath));
    RogueQuery_Init();
    Rogue_ResetSettingsToDefaults();
    RogueQuest_OnNewGame();
}

TEST("Kleen encounters upgrade a v9 save without moving previous quests or safari records")
{
    u32 i;
    PrepareEncounter();
    EXPECT_EQ(ADVPATH_ROOM_BOSS, 15);
    EXPECT_EQ(QUEST_ID_FRIGIBAX_MASTERY, 233);
    EXPECT_EQ(QUEST_ID_PLASMA_TRIUMPH, 234);
    EXPECT_EQ(sizeof(gSaveBlockRogue), 9216);
    memset(gSaveBlockRogue.encounterQuestStates, 0, sizeof(gSaveBlockRogue.encounterQuestStates));
    RogueQuest_SetStateFlag(QUEST_ID_CLEFFA_MASTERY, QUEST_STATE_PINNED, TRUE);
    ((u8 *)gSaveBlockRogue.safariCustom)[sizeof(gSaveBlockRogue.safariCustom) - 1] = 0xAB;
    gSaveBlockRogue.bossHistory[0][0] = 0xCA;
    RogueQuest_OnLoadGame();
    for (i = QUEST_ID_PLASMA_TRIUMPH; i < QUEST_ID_COUNT; ++i)
    {
        EXPECT(RogueQuest_IsQuestUnlocked(i));
        EXPECT(!RogueQuest_HasPendingRewards(i));
        RogueQuest_SetStateFlag(i, QUEST_STATE_PINNED, TRUE);
    }
    RogueQuest_OnLoadGame();
    EXPECT(RogueQuest_GetStateFlag(QUEST_ID_CLEFFA_MASTERY, QUEST_STATE_PINNED));
    EXPECT(RogueQuest_GetStateFlag(QUEST_ID_NEW_FRONTIER, QUEST_STATE_PINNED));
    EXPECT_EQ(((u8 *)gSaveBlockRogue.safariCustom)[sizeof(gSaveBlockRogue.safariCustom) - 1], 0xAB);
    EXPECT_EQ(gSaveBlockRogue.bossHistory[0][0], 0xCA);
}

TEST("Kleen encounters Plasma and Flare pick matching bosses, grunts and quest rewards")
{
    u32 i, team;
    for (team = TEAM_NUM_PLASMA; team <= TEAM_NUM_FLARE; ++team)
    {
        u16 grunts[ROGUE_MAX_ACTIVE_TRAINER_COUNT];
        u32 flag = team == TEAM_NUM_PLASMA ? CLASS_FLAG_TEAM_PLASMA : CLASS_FLAG_TEAM_FLARE;
        PrepareEncounter();
        gRogueRun.teamEncounterNum = team;
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        Rogue_ChooseTeamBossTrainerForNewAdventure();
        EXPECT(Rogue_GetTrainer(gRogueRun.teamBossTrainerNum)->classFlags & flag);
        Rogue_ChooseTeamHideoutTrainers(grunts, ARRAY_COUNT(grunts));
        for (i = 0; i < ARRAY_COUNT(grunts); ++i)
            EXPECT(Rogue_GetTrainer(grunts[i])->classFlags & flag);
        RogueQuest_ActivateQuestsFor(QUEST_CONST_ACTIVE_IN_RUN);
        gRogueAdvPath.currentRoomType = ADVPATH_ROOM_TEAM_HIDEOUT;
        RogueQuest_OnTrigger(QUEST_TRIGGER_MAP_SPECIFIC_EVENT);
        EXPECT_EQ(RogueQuest_HasPendingRewards(QUEST_ID_PLASMA_TRIUMPH), team == TEAM_NUM_PLASMA);
        EXPECT_EQ(RogueQuest_HasPendingRewards(QUEST_ID_FLARE_TRIUMPH), team == TEAM_NUM_FLARE);
        EXPECT(!RogueQuest_HasPendingRewards(QUEST_ID_NEW_FRONTIER));
    }
}

TEST("Kleen encounters Tower ignores stale slots, requires every win and restores the run RNG")
{
    u32 i, seed;
    PrepareEncounter();
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    RogueQuest_ActivateQuestsFor(QUEST_CONST_ACTIVE_IN_RUN);
    gRogueAdvPath.currentRoomType = ADVPATH_ROOM_BATTLE_TOWER;
    Rogue_HasDefeatedAllRouteTrainers();
    EXPECT(!gSpecialVar_Result);
    for (i = 0; i < 6; ++i)
    {
        Rogue_SetDynamicTrainer(i, i + 10);
        ClearTrainerFlag(i + 10);
    }
    Rogue_SetDynamicTrainer(7, 27);
    for (i = 0; i < 6; ++i)
    {
        Rogue_HasDefeatedAllRouteTrainers();
        EXPECT(!gSpecialVar_Result);
        SetTrainerFlag(i + 10);
    }
    Rogue_HasDefeatedAllRouteTrainers();
    EXPECT(gSpecialVar_Result);
    SeedRogueRng(801);
    seed = gRngRogueValue;
    Rogue_BattleTower_GiveReward();
    EXPECT_EQ(seed, gRngRogueValue);
    RogueQuest_OnTrigger(QUEST_TRIGGER_MAP_SPECIFIC_EVENT);
    EXPECT(RogueQuest_HasPendingRewards(QUEST_ID_NEW_FRONTIER));
    EXPECT(!RogueQuest_HasPendingRewards(QUEST_ID_FLARE_TRIUMPH));
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    EXPECT(RogueQuest_TryCollectRewards(QUEST_ID_NEW_FRONTIER));
    EXPECT_EQ(GetItemCountInBag(ITEM_BATTLE_CHECKER), 1);
}

TEST("Kleen encounters Z-A Royale accepts both regional dexes only in a full Rainbow run")
{
    u32 i, variant;
    const u8 dexes[] = { POKEDEX_VARIANT_LEGENDS_ZA, POKEDEX_VARIANT_LEGENDS_ZAFULLDLC, POKEDEX_VARIANT_EXTRAS_COLOSSEUM, POKEDEX_VARIANT_LEGENDS_ZA };
    for (variant = 0; variant < ARRAY_COUNT(dexes); ++variant)
    {
        PrepareEncounter();
        Rogue_SetConfigRange(CONFIG_RANGE_GAME_MODE_NUM, variant == 3 ? ROGUE_GAME_MODE_STANDARD : ROGUE_GAME_MODE_RAINBOW);
        RoguePokedex_SetDexVariant(dexes[variant]);
        for (i = CONFIG_TOGGLE_TRAINER_KANTO; i <= CONFIG_TOGGLE_TRAINER_PALDEA; ++i)
            Rogue_SetConfigToggle(i, TRUE);
        EXPECT(AddBagItem(ITEM_MEGA_RING, 1));
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        RogueQuest_ActivateQuestsFor(QUEST_CONST_ACTIVE_IN_RUN);
        RogueQuest_OnTrigger(QUEST_TRIGGER_RUN_START);
        RogueQuest_CheckQuestRequirements();
        EXPECT_EQ(RogueQuest_IsQuestActive(QUEST_ID_Z_A_ROYALE), variant < 2);
        RogueQuest_OnTrigger(QUEST_TRIGGER_ENTER_HALL_OF_FAME);
        EXPECT_EQ(RogueQuest_HasPendingRewards(QUEST_ID_Z_A_ROYALE), variant < 2);
    }
}

TEST("Kleen encounters Exotic Trapinch keeps the prescribed typing and abilities")
{
    struct Pokemon *mon = gPlayerParty;
    PrepareEncounter();
    RogueGift_CreateMon(CUSTOM_MON_EXOTIC_TRAPINCH, mon, SPECIES_TRAPINCH, 20, 31);
    EXPECT_EQ(RogueGift_GetCustomMonId(mon), CUSTOM_MON_EXOTIC_TRAPINCH);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE1, NULL), TYPE_BUG);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE2, NULL), TYPE_DRAGON);
    EXPECT_EQ(GetMonData(mon, MON_DATA_MOVE1, NULL), MOVE_EXTREME_SPEED);
    EXPECT_EQ(RogueGift_GetCustomMonAbility(CUSTOM_MON_EXOTIC_TRAPINCH, 0), ABILITY_EARTH_EATER);
    EXPECT_EQ(RogueGift_GetCustomMonAbility(CUSTOM_MON_EXOTIC_TRAPINCH, 2), ABILITY_DRAGONIZE);
}

extern void Rogue_TestPlanPathEncounters(void);
extern u8 GetCurrentDropRarity(void);

TEST("Kleen Fast Path is opt-in and preserves every saved mode ID")
{
    static const u8 generators[] = { ADV_GENERATOR_STANDARD, ADV_GENERATOR_STANDARD,
        ADV_GENERATOR_STANDARD, ADV_GENERATOR_GAUNTLET, ADV_GENERATOR_GAUNTLET, ADV_GENERATOR_FAST_PATH };
    PrepareEncounter();
    EXPECT_EQ(Rogue_GetConfigRange(CONFIG_RANGE_GAME_MODE_NUM), ROGUE_GAME_MODE_STANDARD);
    EXPECT_EQ(ROGUE_GAME_MODE_FAST_PATH, 5);
    EXPECT_EQ(ARRAY_COUNT(generators), ROGUE_GAME_MODE_COUNT);
    for (u32 i = 0; i < ARRAY_COUNT(generators); ++i)
    {
        Rogue_SetConfigRange(CONFIG_RANGE_GAME_MODE_NUM, i);
        Rogue_SetDifficultyPreset(DIFFICULTY_LEVEL_HARD);
        EXPECT_EQ(Rogue_GetConfigRange(CONFIG_RANGE_GAME_MODE_NUM), i);
        EXPECT_EQ(Rogue_GetModeRules()->adventureGenerator, generators[i]);
    }
    Rogue_ResetSettingsToDefaults();
    EXPECT_EQ(Rogue_GetConfigRange(CONFIG_RANGE_GAME_MODE_NUM), ROGUE_GAME_MODE_STANDARD);
}

TEST("Kleen Fast Path increases loot and winnings only in its own mode")
{
    u32 money = 0;
    PrepareEncounter();
    Rogue_SetCurrentDifficulty(3);
    for (u32 fast = 0; fast < 2; ++fast)
    {
        Rogue_SetConfigRange(CONFIG_RANGE_GAME_MODE_NUM, fast ? ROGUE_GAME_MODE_FAST_PATH : ROGUE_GAME_MODE_STANDARD);
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        EXPECT(!Rogue_CanEditConfig());
        gRogueAdvPath.currentRoomType = ADVPATH_ROOM_TEAM_HIDEOUT;
        EXPECT_EQ(GetCurrentDropRarity(), 3 + fast);
        gRogueAdvPath.currentRoomType = ADVPATH_ROOM_BOSS;
        Rogue_ModifyBattleWinnings(1, &money);
        EXPECT_EQ(money, fast ? 5000 : 4000);
        FlagSet(FLAG_ROGUE_IS_VICTORY_LAP);
        Rogue_ModifyBattleWinnings(1, &money);
        EXPECT_EQ(money, 0);
        FlagClear(FLAG_ROGUE_IS_VICTORY_LAP);
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    }
    PrepareEncounter();
}

// Kleen | Compare real stage zero with its late-game generation balance.
// The scheduled minor must appear before the first boss, never in the
// subsequent chain of bosses. A regular catch route must remain available.
TEST("Kleen Gauntlet offers its minor legendary and routes before badge one")
{
    PrepareEncounter();
    Rogue_SetConfigRange(CONFIG_RANGE_GAME_MODE_NUM, ROGUE_GAME_MODE_GAUNTLET);
    Rogue_SetConfigToggle(CONFIG_TOGGLE_TRAINER_KALOS, TRUE);
    RoguePokedex_SetDexVariant(POKEDEX_VARIANT_NATIONAL_MAX);
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    gRogueRun.baseSeed = 379;
    SeedRogueRng(gRogueRun.baseSeed);
    Rogue_TestPlanPathEncounters();
    u16 minor = gRogueRun.legendarySpecies[ADVPATH_LEGEND_MINOR];
    EXPECT_NE(minor, SPECIES_NONE);
    for (u8 stage = 0; stage <= 1; ++stage)
    {
        u8 routes = 0, legends = 0;
        Rogue_SetCurrentDifficulty(stage);
        gRogueRun.adventureRoomId = ADVPATH_INVALID_ROOM_ID;
        EXPECT(RogueAdv_GenerateAdventurePathsIfRequired());
        for (u8 i = 0; i < gRogueAdvPath.roomCount; ++i)
        {
            const struct RogueAdvPathRoom *room = &gRogueAdvPath.rooms[i];
            if (room->roomType == ADVPATH_ROOM_ROUTE)
                ++routes;
            if (room->roomType == ADVPATH_ROOM_LEGENDARY)
            {
                ++legends;
                EXPECT_EQ(room->roomParams.roomIdx, Rogue_GetLegendaryRoomForSpecies(minor));
            }
        }
        EXPECT_EQ(legends, stage == 0);
        EXPECT_EQ(routes > 0, stage == 0);
    }
    PrepareEncounter();
}

TEST("Kleen Fast Path keeps the two hideouts and legends on separate valid stages")
{
    PrepareEncounter();
    Rogue_SetConfigRange(CONFIG_RANGE_GAME_MODE_NUM, ROGUE_GAME_MODE_FAST_PATH);
    Rogue_SetConfigToggle(CONFIG_TOGGLE_TRAINER_UNOVA, TRUE);
    RoguePokedex_SetDexVariant(POKEDEX_VARIANT_NATIONAL_MAX);
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    for (u32 seed = 0; seed < 8; ++seed)
    {
        u8 *stages = gRogueRun.legendaryDifficulties;
        SeedRogueRng(seed * 379);
        Rogue_TestPlanPathEncounters();
        u8 early = gRogueRun.teamEncounterDifficulties[ADVPATH_TEAM_ENCOUNTER_EARLY];
        EXPECT(gRogueRun.shrineSpawnDifficulty > 0 && gRogueRun.shrineSpawnDifficulty < ROGUE_MAX_BOSS_COUNT);
        EXPECT(early == 2 || early == 4);
        EXPECT_EQ(gRogueRun.teamEncounterDifficulties[ADVPATH_TEAM_ENCOUNTER_PRE_LEGEND], stages[ADVPATH_LEGEND_BOX]);
        EXPECT(stages[ADVPATH_LEGEND_BOX] == 6 || stages[ADVPATH_LEGEND_BOX] == 8);
        for (u32 i = 0; i < ADVPATH_LEGEND_COUNT; ++i)
        {
            if (gRogueRun.legendarySpecies[i] == SPECIES_NONE)
                continue;
            EXPECT_EQ(stages[i] % 2, 0);
            EXPECT(stages[i] != early);
            for (u32 j = i + 1; j < ADVPATH_LEGEND_COUNT; ++j)
                EXPECT(stages[i] != stages[j]);
        }
    }
    PrepareEncounter();
}

TEST("Kleen Fast Path skips only odd pre-Champion routes and keeps the boss path connected")
{
    PrepareEncounter();
    Rogue_SetConfigRange(CONFIG_RANGE_GAME_MODE_NUM, ROGUE_GAME_MODE_FAST_PATH);
    Rogue_SetConfigToggle(CONFIG_TOGGLE_TRAINER_KALOS, TRUE);
    RoguePokedex_SetDexVariant(POKEDEX_VARIANT_NATIONAL_MAX);
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    gSaveBlockRogue.bossHistoryMask |= ROGUE_HISTORY_NEW_FACILITIES;
    gRogueRun.baseSeed = 379;
    SeedRogueRng(gRogueRun.baseSeed);
    Rogue_TestPlanPathEncounters();
    for (u32 stage = 0; stage < ROGUE_MAX_BOSS_COUNT; ++stage)
    {
        u8 counts[ADVPATH_ROOM_COUNT] = {0};
        bool8 skip = stage < ROGUE_CHAMP_START_DIFFICULTY && (stage & 1);
        Rogue_SetCurrentDifficulty(stage);
        gRogueRun.adventureRoomId = ADVPATH_INVALID_ROOM_ID;
        EXPECT(RogueAdv_GenerateAdventurePathsIfRequired());
        EXPECT_EQ(gRogueAdvPath.pathLength, stage >= ROGUE_CHAMP_START_DIFFICULTY ? 5 : (skip ? 4 : 6));
        EXPECT(gRogueAdvPath.roomCount <= ARRAY_COUNT(gRogueAdvPath.rooms));
        for (u32 i = 0; i < gRogueAdvPath.roomCount; ++i)
        {
            const struct RogueAdvPathRoom *room = &gRogueAdvPath.rooms[i];
            EXPECT(room->roomType < ADVPATH_ROOM_COUNT);
            ++counts[room->roomType];
            // Kleen | Verify every outgoing link ends at a real next room.
            EXPECT((room->connectionMask == 0) == (room->coords.x == gRogueAdvPath.pathLength - 1));
            for (u32 bit = 0; bit < 3; ++bit)
            {
                if (!(room->connectionMask & (1 << bit)))
                    continue;
                u32 j;
                for (j = 0; j < gRogueAdvPath.roomCount; ++j)
                    if (gRogueAdvPath.rooms[j].coords.x == room->coords.x + 1
                        && gRogueAdvPath.rooms[j].coords.y == room->coords.y + 1 - (s32)bit)
                        break;
                EXPECT(j < gRogueAdvPath.roomCount);
            }
        }
        EXPECT_EQ(counts[ADVPATH_ROOM_BOSS], 1);
        EXPECT(counts[ADVPATH_ROOM_RESTSTOP] > 0);
        EXPECT_EQ(counts[ADVPATH_ROOM_ROUTE] == 0, skip);
        EXPECT_EQ(counts[ADVPATH_ROOM_SHRINE], stage == gRogueRun.shrineSpawnDifficulty);
        if (skip)
            EXPECT_EQ(counts[ADVPATH_ROOM_BATTLE_TOWER] + counts[ADVPATH_ROOM_BATTLE_SIM]
                + counts[ADVPATH_ROOM_CATCHING_CONTEST] + counts[ADVPATH_ROOM_GAMESHOW]
                + counts[ADVPATH_ROOM_LAB] + counts[ADVPATH_ROOM_DARK_DEAL], 0);
        EXPECT_EQ(counts[ADVPATH_ROOM_TEAM_HIDEOUT], stage == gRogueRun.teamEncounterDifficulties[0] || stage == gRogueRun.teamEncounterDifficulties[1]);
        if (stage == gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_BOX])
            EXPECT_EQ(counts[ADVPATH_ROOM_LEGENDARY], 1);
    }
    PrepareEncounter();
}

// Kleen | Game Show prizes are rolled once when entering the room. A
// Voltorb Flip win advances two prizes, so the round is not a slot index.
TEST("Kleen Game Show rolls six prizes and previews the right amount without rerolling")
{
    static const u16 items[] = { ITEM_POTION, ITEM_MASTER_BALL, ITEM_ESCAPE_ROPE, ITEM_POKE_BALL, ITEM_FIRE_STONE, ITEM_INNATE_PATCH };
    static const u8 amounts[] = { 3, 1, 1, 3, 1, 1 };
    u32 saved = gSaveBlockPlayerPtr->disabledTweaks;
    PrepareEncounter();
    RoguePokedex_SetDexVariant(POKEDEX_VARIANT_NATIONAL_MAX);
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    gRogueAdvPath.currentRoomType = ADVPATH_ROOM_GAMESHOW;
    SeedRogueRng(901);
    for (u32 stage = 0; stage <= 12; stage += 6)
    {
        Rogue_SetCurrentDifficulty(stage);
        for (u32 i = 0; i < 6; ++i)
        {
            FlagSet(FLAG_ROGUE_ITEM_START + i);
            VarSet(VAR_ROGUE_ITEM_START + i, ITEM_NONE);
        }
        Rogue_TestGenerateGameShowPrizes();
        for (u32 i = 0; i < 6; ++i)
        {
            u16 item = VarGet(VAR_ROGUE_ITEM_START + i);
            EXPECT(item > ITEM_NONE && item < ITEMS_COUNT && item != ITEM_PREMIER_BALL);
            EXPECT(!FlagGet(FLAG_ROGUE_ITEM_START + i));
        }
    }
    u32 seed = gRngRogueValue;
    SetBattleTweak(TWEAK_NO_INNATES, FALSE);
    VarSet(VAR_TEMP_0, 2);
    for (u32 i = 0; i < 6; ++i)
    {
        VarSet(VAR_ROGUE_ITEM_START + i, items[i]);
        VarSet(VAR_TEMP_2, i);
        GameShow_SelectRewardItem();
        EXPECT_EQ(VarGet(VAR_TEMP_3), items[i]);
        EXPECT_EQ(VarGet(VAR_TEMP_4), amounts[i]);
    }
    SetBattleTweak(TWEAK_NO_INNATES, TRUE);
    GameShow_SelectRewardItem();
    EXPECT_EQ(VarGet(VAR_TEMP_3), ITEM_ABILITY_PATCH);
    // Kleen | A Voltorb pair uses the same counts and names as collection.
    // Do not append a generic plural suffix or consume the second slot.
    VarSet(VAR_TEMP_6, 2);
    VarSet(VAR_TEMP_2, 0);
    VarSet(VAR_ROGUE_ITEM_START, ITEM_X_ACCURACY);
    VarSet(VAR_ROGUE_ITEM_START + 1, ITEM_RARE_CANDY);
    GameShow_SelectRewardItem();
    EXPECT(!StringCompare(gStringVar1, COMPOUND_STRING("3× X Accuracy")));
    EXPECT(!StringCompare(gStringVar2, COMPOUND_STRING("10× Rare Candy")));
    EXPECT_EQ(VarGet(VAR_TEMP_2), 0);
    VarSet(VAR_ROGUE_ITEM_START, ITEM_TM48);
    GameShow_SelectRewardItem();
    // Both the short and expanded move-name configurations must fit.
    EXPECT(!StringCompare(gStringVar1 + 3, gMoveNames[MOVE_DAZZLING_GLEAM]));
    VarSet(VAR_ROGUE_ITEM6, ITEM_MASTER_BALL);
    VarSet(VAR_TEMP_2, 6);
    GameShow_SelectRewardItem();
    EXPECT_EQ(VarGet(VAR_TEMP_3), ITEM_NONE);
    EXPECT_EQ(VarGet(VAR_TEMP_4), 0);
    EXPECT_EQ(gRngRogueValue, seed);
    gSaveBlockPlayerPtr->disabledTweaks = saved;
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
}

// Kleen | Drive the actual compiled pickup script. A hidden object can
// still be interacted with, so testing its visibility alone misses the bug.
static void TryShowPrize(const struct ObjectEventTemplate *prize, u8 id)
{
    gSelectedObjectEvent = id;
    gSpecialVar_LastTalked = prize->localId;
    ScriptContext_SetupScript(prize->script);
    for (u32 i = 0; i < 24 && ScriptContext_RunScript(); ++i)
        RunTasks();
    EXPECT(!ArePlayerFieldControlsLocked());
}

TEST("Kleen Game Show blocks invisible prizes and lets a full bag retry once")
{
    const struct BgTemplate bg = { .bg = 0, .mapBaseIndex = 31 };
    struct ObjectEventTemplate *objects = gSaveBlockWorldPtr->objectEventTemplates;
    struct WarpData location = gSaveBlockWorldPtr->location;
    u8 *count = &gSaveBlockWorldPtr->objectEventTemplatesCount;
    u8 ids[6];
    PrepareEncounter();
    ResetTasks();
    ResetSpriteData();
    FreeAllSpritePalettes();
    ClearDma3Requests();
    ResetBgsAndClearDma3BusyFlags(0);
    InitBgsFromTemplates(0, &bg, 1);
    InitStandardTextBoxWindows();
    ScriptContext_Init();
    memset(gObjectEvents, 0, sizeof(gObjectEvents));
    memset(&gPlayerAvatar, 0, sizeof(gPlayerAvatar));
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    gRogueAdvPath.currentRoomType = ADVPATH_ROOM_GAMESHOW;
    gSaveBlockWorldPtr->location.mapGroup = MAP_GROUP(ROGUE_ENCOUNTER_GAME_SHOW);
    gSaveBlockWorldPtr->location.mapNum = MAP_NUM(ROGUE_ENCOUNTER_GAME_SHOW);
    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(gSaveBlockWorldPtr->location.mapGroup, gSaveBlockWorldPtr->location.mapNum);
    TestInitMapLayoutData(&gMapHeader);
    *count = gMapHeader.events->objectEventCount;
    EXPECT_EQ(*count, 14);
    memcpy(objects, gMapHeader.events->objectEvents, *count * sizeof(*objects));
    // Kleen | Reload a shifted prize and an obsolete template. The
    // unused slot beyond the saved count must never acquire a script.
    objects[0].localId = 14;
    objects[13].localId = 99;
    objects[14].localId = 8;
    objects[14].script = NULL;
    LoadSaveblockObjEventScripts();
    EXPECT(objects[0].script == gMapHeader.events->objectEvents[13].script);
    EXPECT(objects[13].script == NULL);
    EXPECT(objects[14].script == NULL);
    memset(&objects[14], 0, sizeof(objects[14]));
    memcpy(objects, gMapHeader.events->objectEvents, *count * sizeof(*objects));
    for (u32 i = 0; i < 6; ++i)
    {
        FlagClear(FLAG_ROGUE_ITEM_START + i);
        VarSet(VAR_ROGUE_ITEM_START + i, i ? ITEM_ESCAPE_ROPE : ITEM_POTION);
    }
    Rogue_ModifyObjectEvents(&gMapHeader, FALSE, objects, count, OBJECT_EVENT_TEMPLATES_COUNT);
    EXPECT_EQ(*count, 14);
    EXPECT_EQ(objects[8].graphicsId, OBJ_EVENT_GFX_ITEM_MEDICINE);
    EXPECT_EQ(objects[9].graphicsId, OBJ_EVENT_GFX_ITEM_ESCAPE_ROPE);
    RoguePlayer_SetNewGameOutfit();
    InitPlayerAvatar(6 + MAP_OFFSET, 8 + MAP_OFFSET, DIR_WEST, 0);
    for (u32 i = 0; i < 6; ++i)
    {
        EXPECT_EQ(objects[8 + i].flagId, FLAG_ROGUE_ITEM_START + i);
        ids[i] = TrySpawnObjectEventTemplate(&objects[8 + i], gSaveBlockWorldPtr->location.mapNum,
                                             gSaveBlockWorldPtr->location.mapGroup, 0, 0);
        EXPECT_LT(ids[i], OBJECT_EVENTS_COUNT);
    }
    VarSet(VAR_TEMP_1, 1);
    VarSet(VAR_TEMP_0, 2);
    VarSet(VAR_TEMP_2, 2);
    GameShow_UpdateRewardVisibility();
    for (u32 i = 0; i < 6; ++i)
        EXPECT_EQ((u32)gObjectEvents[ids[i]].invisible, i >= 2);
    TryShowPrize(&objects[8], ids[0]);
    EXPECT_EQ(GetItemCountInBag(ITEM_POTION), 0);
    VarSet(VAR_TEMP_0, 99);
    TryShowPrize(&objects[10], ids[2]);
    EXPECT_EQ(GetItemCountInBag(ITEM_ESCAPE_ROPE), 0);
    GameShow_UpdateRewardVisibility();
    for (u32 i = 0; i < 6; ++i)
    {
        EXPECT_EQ(FlagGet(FLAG_ROGUE_ITEM_START + i), i >= 2);
        EXPECT_EQ((u32)gObjectEvents[ids[i]].active, i < 2);
    }

    // Fill the bag without creating a matching potion stack. Refusing
    // this transaction must leave both the live object and save flag intact.
    for (u32 i = 0; i < GetBagUnreservedTotalSlots(); ++i)
    {
        struct ItemSlot *slot = &gSaveBlockWorldPtr->bagPockets[i];
        slot->itemId = ITEM_POKE_BALL;
        SetBagItemQuantity(&slot->quantity, MAX_BAG_ITEM_CAPACITY);
    }
    UpdateBagItemsPointers();
    TryShowPrize(&objects[8], ids[0]);
    EXPECT(gObjectEvents[ids[0]].active && !FlagGet(FLAG_ROGUE_ITEM0));
    EXPECT_EQ(GetItemCountInBag(ITEM_POTION), 0);
    ClearBag();
    TryShowPrize(&objects[8], ids[0]);
    EXPECT(!gObjectEvents[ids[0]].active && FlagGet(FLAG_ROGUE_ITEM0));
    TryShowPrize(&objects[8], ids[0]);
    EXPECT_EQ(GetItemCountInBag(ITEM_POTION), 3);
    VarSet(VAR_TEMP_0, 100);
    GameShow_UpdateRewardVisibility();
    EXPECT(!gObjectEvents[ids[1]].active && FlagGet(FLAG_ROGUE_ITEM1));
    ClearBag();
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    gSaveBlockWorldPtr->location = location;
    *count = 0;
    ClearDma3Requests();
    ClearScheduledBgCopiesToVram();
    FreeAllWindowBuffers();
    ResetSpriteData();
    memset(gObjectEvents, 0, sizeof(gObjectEvents));
    gMapHeader = (struct MapHeader){0};
    gBackupMapLayout = (struct BackupMapLayout){0};
}
