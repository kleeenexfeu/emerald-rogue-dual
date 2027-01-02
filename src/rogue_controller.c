#include "global.h"
#include "option_menu.h"
#include "constants/abilities.h"
#include "constants/battle.h"
#include "constants/battle_string_ids.h"
#include "constants/event_objects.h"
#include "constants/heal_locations.h"
#include "constants/hold_effects.h"
#include "constants/items.h"
#include "constants/layouts.h"
#include "constants/map_types.h"
#include "constants/rogue.h"
#include "constants/rgb.h"
#include "constants/songs.h"
#include "constants/trainer_types.h"
#include "constants/weather.h"
#include "data.h"
#include "gba/isagbprint.h"

#include "battle.h"
#include "battle_util.h"
#include "battle_tweaks.h"
#include "battle_z_move.h"
#include "battle_setup.h"
#include "berry.h"
#include "event_data.h"
#include "field_effect.h"
#include "graphics.h"
#include "item.h"
#include "item_menu.h"
#include "item_use.h"
#include "event_object_movement.h"
#include "fieldmap.h"
#include "field_player_avatar.h"
#include "load_save.h"
#include "malloc.h"
#include "main.h"
#include "money.h"
#include "m4a.h"
#include "overworld.h"
#include "party_menu.h"
#include "palette.h"
#include "play_time.h"
#include "player_pc.h"
#include "pokedex.h"
#include "pokemon.h"
#include "pokemon_icon.h"
#include "pokemon_storage_system.h"
#include "random.h"
#include "rtc.h"
#include "safari_zone.h"
#include "script.h"
#include "script_pokemon_util.h"
#include "siirtc.h"
#include "strings.h"
#include "string_util.h"
#include "text.h"
#include "trainer_card.h"

#include "rogue.h"
#include "rogue_assistant.h"
#include "rogue_automation.h"
#include "rogue_adventurepaths.h"
#include "rogue_battlechecker.h"
#include "rogue_campaign.h"
#include "rogue_charms.h"
#include "rogue_controller.h"
#include "config/za_megas.h"
#include "rogue_debug.h"
#include "rogue_gameshow.h"
#include "rogue_gifts.h"
#include "rogue_followmon.h"
#include "rogue_hub.h"
#include "rogue_multiplayer.h"
#include "rogue_player_customisation.h"
#include "rogue_pokedex.h"
#include "rogue_popup.h"
#include "rogue_query.h"
#include "rogue_quest.h"
#include "rogue_ridemon.h"
#include "rogue_safari.h"
#include "rogue_save.h"
#include "rogue_settings.h"
#include "rogue_timeofday.h"
#include "rogue_trainers.h"



#define ROGUE_TRAINER_COUNT (FLAG_ROGUE_TRAINER_END - FLAG_ROGUE_TRAINER_START + 1)
#define ROGUE_ITEM_COUNT (FLAG_ROGUE_ITEM_END - FLAG_ROGUE_ITEM_START + 1)

#ifdef ROGUE_DEBUG
EWRAM_DATA u8 gDebug_CurrentTab = 0;
EWRAM_DATA u8 gDebug_WildOptionCount = 0;
EWRAM_DATA u8 gDebug_ItemOptionCount = 0;
EWRAM_DATA u8 gDebug_TrainerOptionCount = 0;

extern const u8 gText_RogueDebug_Header[];
extern const u8 gText_RogueDebug_Save[];
extern const u8 gText_RogueDebug_Room[];
extern const u8 gText_RogueDebug_BossRoom[];
extern const u8 gText_RogueDebug_Difficulty[];
extern const u8 gText_RogueDebug_PlayerLvl[];
extern const u8 gText_RogueDebug_WildLvl[];
extern const u8 gText_RogueDebug_WildCount[];
extern const u8 gText_RogueDebug_ItemCount[];
extern const u8 gText_RogueDebug_TrainerCount[];
extern const u8 gText_RogueDebug_Seed[];

extern const u8 gText_RogueDebug_AdvHeader[];
extern const u8 gText_RogueDebug_AdvCount[];
extern const u8 gText_RogueDebug_X[];
extern const u8 gText_RogueDebug_Y[];
#endif

extern const u8 gText_TrainerName_Default[];

// Kleen | Only spriteIds[0..count) belong to the open Start menu.  [START_MENU_ICONS]
// Sprite ID zero is valid, so zero-filled entries cannot indicate failure.
// This record lives in temporary field RAM and is never part of a save.
// Changing its size also moves later fields such as rngSeedToRestore.
struct RouteMonPreview
{
    u8 spriteIds[WILD_ENCOUNTER_GRASS_CAPACITY];
    u8 count;
};

struct RogueCatchingContest
{
    u16 winningSpecies;
    u16 winningScore;
    u16 itemCountToRestore;
    u8 activeType;
    u8 activeStat;
    u8 spawnsRemaining;
    u8 isActive : 1;
    // Kleen | Unique PC and other menus need the shared query between spawns.
    // Only the contest owns this filtered set. It never enters the save data.
    u16 speciesCount;
    u8 speciesBits[(NUM_SPECIES + 7) / 8];
};

// Temp data only ever stored in RAM
struct RogueLocalData
{
    struct RouteMonPreview encounterPreview;  /* FIELD_PALETTE_LIMITS START_MENU_ICONS */
    struct RogueGameShow gameShow;
    struct RogueCatchingContest catchingContest;
    RAND_TYPE rngSeedToRestore;
    RAND_TYPE rngToRestore;
    RAND_TYPE rng2ToRestore;
    u32 totalMoneySpentOnMap;
    u32 wildBattleCustomMonId;  /* UNIQUE_IDENTITY */
    u16 cachedObjIds[OBJ_EVENT_ID_MULTIPLAYER_COUNT];
    u16 partyRememberedHealth[PARTY_SIZE];
    u16 wildEncounterHistoryBuffer[3];
    u16 victoryLapHistoryBuffer[8];
    u16 recentObjectEventLoadedLayout;
    bool8 runningToggleActive : 1;
    bool8 hasQuickLoadPending : 1;
    bool8 hasValidQuickSave : 1;
    bool8 hasSaveWarningPending : 1;
    bool8 hasVersionUpdateMsgPending : 1;
    bool8 hasNicknameMonMsgPending : 1;
    bool8 hasBattleEventOccurred : 1;
    bool8 hasUsePlayerTeamTempSave : 1;
    bool8 hasUseEnemyTeamTempSave : 1;
    bool8 hasBattleInputStarted : 1;
    bool8 hasPendingSnagBattle : 1;
    bool8 hasPendingRidemonTrappedCheck : 1;
    bool8 playerPrefersDynamax : 1; // Kleen | One roll per encounter when both items compete.
};

#ifdef ROGUE_FEATURE_HOT_TRACKING
typedef u16 hot_track_dat;

struct RogueHotTracking
{
    hot_track_dat initSeed;
    hot_track_dat rollingSeed;
    hot_track_dat triggerCount;
    hot_track_dat triggerMin;
    hot_track_dat triggerMax;
    hot_track_dat triggerAccumulation;
};

static struct RogueHotTracking gRogueHotTracking;
#endif

EWRAM_DATA struct RogueRunData gRogueRun = {};

// Temporary data, that isn't remembered
EWRAM_DATA struct RogueLocalData gRogueLocal = {};
EWRAM_DATA struct RogueAdvPath gRogueAdvPath = {};

static void ResetHotTracking();

static u8 CalculateWildLevel(u8 variation);

static bool8 CanLearnMoveByLvl(u16 species, u16 move, s32 level);

static u8 GetCurrentWildEncounterCount(void);
static u8 GetCurrentWaterEncounterCount(void);
static u16 GetWildGrassEncounter(u8 index);
static u16 GetWildWaterEncounter(u8 index);
static u16 GetWildEncounterIndexFor(u16 species);
static void HandleForfeitingInCatchingContest();

void EnableRivalEncounterIfRequired();
static void ChooseLegendarysForNewAdventure();
static void ChooseTeamEncountersForNewAdventure();
static void RememberPartyHeldItems();
static void RememberPartyHealth();
static void TryRestorePartyHeldItems(bool8 allowThief);
static void ClearPlayerTeam();
static void CheckAndNotifyForFaintedMons();

static void SwapMonItems(u8 aIdx, u8 bIdx, struct Pokemon *party);

static void RandomiseSafariWildEncounters(void);
static void RandomiseWildEncounters(void);
static bool8 RepairEmptyHoneyTreeGrass(void);
static u8 NotifyTrackedEncounters(u16 visitor);
static void RandomiseFishingEncounters(void);
static void ResetTrainerBattles(void);
static void RandomiseEnabledTrainers(void);
static void RandomiseEnabledItems(void);
static void RandomiseBerryTrees(void);
static void RandomiseTRMoves();

static bool8 IsRareWeightedSpecies(u16 species);
static void RandomiseCharmItems(void);
static bool8 HasHoneyTreeEncounterPending(void);
static void ClearHoneyTreePokeblock(void);

static void SetupTrainerBattleInternal(u16 trainerNum);

u16 RogueRandomRange(u16 range, u8 flag)
{
    // Always use rogue random to avoid seeding issues based on flag
    u16 res = RogueRandom();

    if(range <= 1)
        return 0;

    return res % range;
}

bool8 RogueRandomChance(u8 chance, u16 seedFlag)
{
    if(chance == 0)
        return FALSE;
    else if(chance >= 100)
        return TRUE;

    return (RogueRandomRange(100, seedFlag) + 1) <= chance;
}

u16 Rogue_GetShinyOdds(u8 shinyRoll)
{
    u16 baseOdds = 0;

    switch (shinyRoll)
    {
    case SHINY_ROLL_DYNAMIC:
        baseOdds = 400;
        break;
    
    case SHINY_ROLL_STATIC:
        baseOdds = 100;
        break;
    
    case SHINY_ROLL_SHINY_LOCKED:
        baseOdds = 0;
        break;

    default:
        AGB_ASSERT(FALSE);
        break;
    }
    
    if(VarGet(VAR_ROGUE_ACTIVE_POKEBLOCK) == ITEM_POKEBLOCK_SHINY)
        baseOdds /= 2;

    
    if(IsCurseActive(EFFECT_SNAG_TRAINER_MON))
        baseOdds = 0;

    return baseOdds;
}

bool8 Rogue_RollShinyState(u8 shinyRoll)
{
    // Intentionally don't see shiny state
    u16 shinyOdds = Rogue_GetShinyOdds(shinyRoll);
    u16 rngValue = Random();
    return shinyOdds == 0 ? FALSE : (rngValue % shinyOdds) == 0;
}


static u16 GetEncounterChainShinyOdds(u8 count)
{
    u16 baseOdds = Rogue_GetShinyOdds(SHINY_ROLL_DYNAMIC);

    // By the time we reach 48 encounters, we want to be at max odds
    // Don't start increasing shiny rate until we pass 4 encounters
    if(count <= 4)
    {
        return baseOdds;
    }
    else
    {
        u16 range = ((VarGet(VAR_ROGUE_ACTIVE_POKEBLOCK) == ITEM_POKEBLOCK_SHINY) ? 24 : 48) - 4;
        u16 t = min(count - 4, range);
        u16 targetOdds = 16;

        return (targetOdds * t + baseOdds * (range - t)) / range;
    }
}

bool8 Rogue_IsRunActive(void)
{
    return FlagGet(FLAG_ROGUE_RUN_ACTIVE);
}

bool8 Rogue_IsVictoryLapActive(void)
{
    return Rogue_IsRunActive() && FlagGet(FLAG_ROGUE_IS_VICTORY_LAP);
}

bool8 Rogue_InWildSafari(void)
{
    return FlagGet(FLAG_ROGUE_WILD_SAFARI);
}

bool8 Rogue_UseSafariBattle()
{
    return Rogue_InWildSafari() || Rogue_IsCatchingContestActive();
}

bool8 Rogue_CanChangeSafariBall(void)
{
    return !Rogue_IsCatchingContestActive();
}

u8 Rogue_GetCurrentDifficulty(void)
{
    return gRogueRun.currentDifficulty;
}

void Rogue_SetCurrentDifficulty(u8 difficulty)
{
    AGB_ASSERT(difficulty <= ROGUE_MAX_BOSS_COUNT);
    gRogueRun.currentDifficulty = difficulty;
}

bool8 Rogue_ForceExpAll(void)
{
    return Rogue_GetConfigToggle(CONFIG_TOGGLE_EXP_ALL);
}

u16* Rogue_GetVictoryLapHistoryBufferPtr()
{
    return gRogueLocal.victoryLapHistoryBuffer;
}
u32 Rogue_GetVictoryLapHistoryBufferSize()
{
    return ARRAY_COUNT(gRogueLocal.victoryLapHistoryBuffer);
}

bool8 Rogue_EnableExpGain(void)
{
    // Don't give exp in battle sim flat battles
    if((gBattleTypeFlags & BATTLE_TYPE_TRAINER) != 0 && Rogue_IsBattleSimTrainer(gTrainerBattleOpponent_A))
        return FALSE;

    return TRUE;
}

bool8 Rogue_EnableAffectionMechanics(void)
{
#ifdef ROGUE_EXPANSION
    return Rogue_GetConfigToggle(CONFIG_TOGGLE_AFFECTION);
#else
    return FALSE;
#endif
}

bool8 Rogue_ShouldReleaseFaintedMons(void)
{
    return Rogue_GetConfigToggle(CONFIG_TOGGLE_RELEASE_MONS);
}

bool8 Rogue_FastBattleAnims(void)
{
    if(GetSafariZoneFlag())
    {
        return TRUE;
    }

    return !Rogue_UseKeyBattleAnims();
}

bool8 InBattleChoosingMoves();
bool8 InBattleRunningActions();

static u8 GetBattleSceneOption() 
{
    if(Rogue_UseKeyBattleAnims())
        return gSaveBlockPlayerPtr->optionsBossBattleScene;  /* FOUR_SAVE_BLOCKS */
    else if((gBattleTypeFlags & BATTLE_TYPE_TRAINER) != 0)
        return gSaveBlockPlayerPtr->optionsTrainerBattleScene;
    else
        return gSaveBlockPlayerPtr->optionsWildBattleScene;
}

u8 Rogue_GetBattleSpeedScale(bool8 forHealthbar)
{
    u8 battleSceneOption = GetBattleSceneOption();

    // Hold L to slow down
    if(JOY_HELD(L_BUTTON))
        return 1;

    // We want to speed up all anims until input selection starts
    if(InBattleChoosingMoves())
        gRogueLocal.hasBattleInputStarted = TRUE;

    if(gRogueLocal.hasBattleInputStarted)
    {
        // Always run at 1x speed here
        if(InBattleChoosingMoves())
            return 1;

        // When battle anims are turned off, it's a bit too hard to read text, so force running at normal speed
        if(!forHealthbar && battleSceneOption == OPTIONS_BATTLE_SCENE_DISABLED && InBattleRunningActions())
            return 1;
    }

    // We don't need to speed up health bar anymore as that passively happens now
    switch (battleSceneOption)
    {
    case OPTIONS_BATTLE_SCENE_1X:
        return forHealthbar ? 1 : 1;

    case OPTIONS_BATTLE_SCENE_2X:
        return forHealthbar ? 1 : 2;

    case OPTIONS_BATTLE_SCENE_3X:
        return forHealthbar ? 1 : 3;

    case OPTIONS_BATTLE_SCENE_4X:
        return forHealthbar ? 1 : 4;

    // Print text at a readable speed still
    case OPTIONS_BATTLE_SCENE_DISABLED:
        if(gRogueLocal.hasBattleInputStarted)
            return forHealthbar ? 10 : 1;
        else
            return 4;
    }

    return 1;
}

bool8 Rogue_UseKeyBattleAnims(void)
{
#if !TESTING
    if(Rogue_IsRunActive())
    {
        if(Rogue_IsVictoryLapActive())
            return FALSE;

        // Force slow anims for bosses
        if((gBattleTypeFlags & BATTLE_TYPE_TRAINER) != 0 && Rogue_IsKeyTrainer(gTrainerBattleOpponent_A))
            return TRUE;

        // Force slow anims for legendaries
        if((gBattleTypeFlags & BATTLE_TYPE_LEGENDARY) != 0)
            return TRUE;

        // If we've encountered a wild shiny or unique mon, we're going to treat it as an important battle
        if((gBattleTypeFlags & BATTLE_TYPE_TRAINER) == 0 && (IsMonShiny(&gEnemyParty[0]) || gRogueLocal.wildBattleCustomMonId != 0))  /* UNIQUE_IDENTITY */
            return TRUE;
    }
    else
    {
        // First catch is an important battle
        if(VarGet(VAR_ROGUE_INTRO_STATE) <= ROGUE_INTRO_STATE_REPORT_TO_PROF)
            return TRUE;
    }
#endif

    return FALSE;
}

bool8 Rogue_GetBattleAnimsEnabled(void)
{
    return GetBattleSceneOption() != OPTIONS_BATTLE_SCENE_DISABLED;
}

bool8 CheckOnlyTheseTrainersEnabled(u32 toggleToCheck);

bool8 Rogue_UseFinalQuestEffects(void)
{
    if(RogueQuest_IsQuestUnlocked(QUEST_ID_THE_FINAL_RUN))
    {
        if(RoguePokedex_GetDexVariant() != POKEDEX_VARIANT_NATIONAL_MAX)
            return FALSE;

        if(!CheckOnlyTheseTrainersEnabled(CONFIG_TOGGLE_TRAINER_ROGUE))
            return FALSE;

        if(Rogue_GetConfigRange(CONFIG_RANGE_GAME_MODE_NUM) != ROGUE_GAME_MODE_STANDARD)
            return FALSE;

        return TRUE;
    }

    return FALSE;
}

struct RogueGameShow* Rogue_GetGameShow()
{
    return &gRogueLocal.gameShow;
}

static bool8 HasFinalQuestBossAppliedSwap()
{
    return gRogueLocal.hasBattleEventOccurred != 0;
}

bool8 Rogue_IsFinalQuestFinalBoss(void)
{
    if(Rogue_UseFinalQuestEffects() && (gBattleTypeFlags & BATTLE_TYPE_TRAINER) != 0 && Rogue_GetCurrentDifficulty() >= ROGUE_FINAL_CHAMP_DIFFICULTY)
    {
        return Rogue_IsBossTrainer(gTrainerBattleOpponent_A);
    }

    return FALSE;
}

bool8 Rogue_ApplyFinalQuestFinalBossTeamSwap(void)
{
    if(Rogue_IsFinalQuestFinalBoss())
    {
        if(!HasFinalQuestBossAppliedSwap())
        {
            // Only do this once
            // Swap out team for the "final" mon a custom Wobbuffet
            u8 i;
            u32 fixedIVs = GetMonData(&gEnemyParty[0], MON_DATA_HP_IV, NULL);  /* MON_DATA_ACCESS */

            if(gEnemyPartyCount == PARTY_SIZE)
            {
                // Find an empty index which isn't sent out yet
                // (prefer these to go into the early spots)
                for(i = 0; i < PARTY_SIZE; ++i)
                {
                    if(i == gBattlerPartyIndexes[B_POSITION_OPPONENT_LEFT])
                        continue;

                    if((gBattleTypeFlags & BATTLE_TYPE_DOUBLE) && i == gBattlerPartyIndexes[B_POSITION_OPPONENT_RIGHT])
                        continue;

                    break;
                }
            }
            else
            {
                i = gEnemyPartyCount;
            }

            // Create custom wobbuffet
            RogueGift_CreateMon(CUSTOM_MON_WAHEY_WOBBUFFET, &gEnemyParty[i], SPECIES_WOBBUFFET, MAX_LEVEL, fixedIVs);

            // Apply different music ??
            //PlayBGM();

            gRogueLocal.hasBattleEventOccurred = TRUE;

            return TRUE;
        }
    }

    return FALSE;
}

bool8 Rogue_AssumeFinalQuestFakeChamp(void)
{
    // Present in a way that seems like this is the final champ only for us to reveal after that it wasn't
    return Rogue_UseFinalQuestEffects() && (Rogue_GetCurrentDifficulty() == ROGUE_CHAMP_START_DIFFICULTY && FlagGet(FLAG_ROGUE_FINAL_QUEST_MET_FAKE_CHAMP));
}

bool8 Rogue_Use100PercEffects(void)
{
    u16 mainPerc = RogueQuest_GetQuestCompletePercFor(QUEST_CONST_IS_MAIN_QUEST);

    // TODO - Also consider NG+
    if(mainPerc == 100 && !Rogue_Use200PercEffects())
    {
        return TRUE;
    }

    return FALSE;
}

bool8 Rogue_Use200PercEffects(void)
{
    u16 completionPerc = RogueQuest_GetDisplayCompletePerc();

    if(completionPerc == 100)
    {
        return TRUE;
    }

    return FALSE;
}

extern const struct Song gSongTable[];

u8 Rogue_ModifySoundVolume(struct MusicPlayerInfo *mplayInfo, u8 volume, u16 soundType)
{
    // 10 is eqv of 100%
    u8 audioLevel = 10;

    switch (soundType)
    {
    case ROGUE_SOUND_TYPE_CRY:
        // Don't modify this?
        break;
    
    default:
        if(mplayInfo == &gMPlayInfo_BGM)
        {
            // Fanfares are exempt
            if(
                mplayInfo->songHeader == gSongTable[MUS_LEVEL_UP].header ||
                mplayInfo->songHeader == gSongTable[MUS_OBTAIN_ITEM].header ||
                mplayInfo->songHeader == gSongTable[MUS_EVOLVED].header ||
                mplayInfo->songHeader == gSongTable[MUS_OBTAIN_TMHM].header ||
                mplayInfo->songHeader == gSongTable[MUS_HEAL].header ||
                mplayInfo->songHeader == gSongTable[MUS_DP_HEAL].header ||
                mplayInfo->songHeader == gSongTable[MUS_OBTAIN_BADGE].header ||
                mplayInfo->songHeader == gSongTable[MUS_MOVE_DELETED].header ||
                mplayInfo->songHeader == gSongTable[MUS_OBTAIN_BERRY].header ||
                mplayInfo->songHeader == gSongTable[MUS_AWAKEN_LEGEND].header ||
                mplayInfo->songHeader == gSongTable[MUS_SLOTS_JACKPOT].header ||
                mplayInfo->songHeader == gSongTable[MUS_SLOTS_WIN].header ||
                mplayInfo->songHeader == gSongTable[MUS_TOO_BAD].header ||
                mplayInfo->songHeader == gSongTable[MUS_RG_POKE_FLUTE].header ||
                mplayInfo->songHeader == gSongTable[MUS_RG_OBTAIN_KEY_ITEM].header ||
                mplayInfo->songHeader == gSongTable[MUS_RG_DEX_RATING].header ||
                mplayInfo->songHeader == gSongTable[MUS_OBTAIN_B_POINTS].header ||
                mplayInfo->songHeader == gSongTable[MUS_OBTAIN_SYMBOL].header ||
                mplayInfo->songHeader == gSongTable[MUS_REGISTER_MATCH_CALL].header ||
                mplayInfo->songHeader == gSongTable[MUS_HG_LEVEL_UP].header ||
                mplayInfo->songHeader == gSongTable[MUS_HG_EVOLVED].header ||
                mplayInfo->songHeader == gSongTable[MUS_DP_LEVEL_UP].header ||
                mplayInfo->songHeader == gSongTable[MUS_DP_EVOLVED].header
            )
            {
                // do nothing
            }
            else
            {
                audioLevel = gSaveBlockPlayerPtr->optionsSoundChannelBGM;  /* FOUR_SAVE_BLOCKS */
            }
        }
        else 
        {
            if(
                mplayInfo->songHeader == gSongTable[SE_SELECT].header ||
                mplayInfo->songHeader == gSongTable[SE_DEX_SCROLL].header ||
                mplayInfo->songHeader == gSongTable[SE_PIN].header ||
                mplayInfo->songHeader == gSongTable[SE_WIN_OPEN].header ||
                mplayInfo->songHeader == gSongTable[SE_BALL].header
            )
            {
                // UI sound effects
                audioLevel = gSaveBlockPlayerPtr->optionsSoundChannelSE;
            }
            else if(gMain.inBattle)
            {
                // Assume all sounds are battle effects
                audioLevel = gSaveBlockPlayerPtr->optionsSoundChannelBattleSE;
            }
        }
        break;
    }

    if(audioLevel != 10)
    {
        return (volume * audioLevel) / 10;
    }

    return volume;
}

static u16 ModifyBattleSongByMap(u16 songNum, u32 mapFlags)
{
    switch (songNum)
    {
    case MUS_VS_WILD:
        if(mapFlags & ROUTE_FLAG_KANTO)
            return MUS_RG_VS_WILD;

        else if(mapFlags & ROUTE_FLAG_JOHTO)
            return MUS_HG_VS_WILD;

        else if(mapFlags & ROUTE_FLAG_SINNOH)
            return MUS_DP_VS_WILD;
        break;

    case MUS_VICTORY_WILD:
        if(mapFlags & ROUTE_FLAG_KANTO)
            return MUS_RG_VICTORY_WILD;

        else if(mapFlags & ROUTE_FLAG_JOHTO)
            return MUS_HG_VICTORY_WILD;

        else if(mapFlags & ROUTE_FLAG_SINNOH)
            return MUS_DP_VICTORY_WILD;
        break;

    case MUS_VS_TRAINER:
        if(mapFlags & ROUTE_FLAG_KANTO)
            return MUS_RG_VS_TRAINER;

        else if(mapFlags & ROUTE_FLAG_JOHTO)
            return MUS_HG_VS_TRAINER;

        else if(mapFlags & ROUTE_FLAG_SINNOH)
            return MUS_DP_VS_TRAINER;
        break;

    case MUS_VICTORY_TRAINER:
        if(mapFlags & ROUTE_FLAG_KANTO)
            return MUS_RG_VICTORY_TRAINER;

        else if(mapFlags & ROUTE_FLAG_JOHTO)
            return MUS_HG_VICTORY_TRAINER;

        else if(mapFlags & ROUTE_FLAG_SINNOH)
            return MUS_DP_VICTORY_TRAINER;
        break;
    }

    return songNum;
}

u16 Rogue_ModifyPlayBGM(u16 songNum)
{
    if(Rogue_InWildSafari() || Rogue_IsCatchingContestActive())
    {
        songNum = ModifyBattleSongByMap(songNum, ROUTE_FLAG_KANTO);
    }

    if(Rogue_IsRunActive())
    {
        if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_ROUTE)
        {
            u32 mapFlags = gRogueRouteTable.routes[gRogueRun.currentRouteIndex].mapFlags;
            songNum = ModifyBattleSongByMap(songNum, mapFlags);
        }
        else if (gRogueAdvPath.currentRoomType == ADVPATH_ROOM_BATTLE_TOWER && songNum == MUS_VS_TRAINER)
            songNum = MUS_DP_VS_TRAINER;
    }
    else
    {
        if(VarGet(VAR_ROGUE_INTRO_STATE) == ROGUE_INTRO_STATE_LEAVE_LAB || VarGet(VAR_ROGUE_INTRO_STATE) == ROGUE_INTRO_STATE_CATCH_MON)
        {
            switch (songNum)
            {
            case MUS_LITTLEROOT:
            case MUS_HG_ELM_LAB:
                songNum = MUS_HELP;
                break;
            }
        }

        if(VarGet(VAR_ROGUE_SPECIAL_MODE) == ROGUE_SPECIAL_MODE_DECORATING)
        {
            switch (songNum)
            {
            case MUS_LITTLEROOT:
                songNum = MUS_DP_UNDERGROUND;
                break;
            }
        }

        switch (songNum)
        {
        case MUS_LITTLEROOT:
            switch(RogueToD_GetSeason())
            {
                case SEASON_SPRING:
                    songNum = MUS_HG_NEW_BARK;
                    break;
                case SEASON_SUMMER:
                    songNum = MUS_DP_SANDGEM_DAY;
                    break;
                case SEASON_AUTUMN:
                    songNum = MUS_DP_FLOAROMA_DAY;
                    break;
                case SEASON_WINTER:
                    songNum = MUS_DP_SNOWPOINT_DAY;
                    break;
            }
            break;
        }
    }

    switch (songNum)
    {
    //case MUS_EVOLUTION:
    //    songNum = MUS_HG_EVOLUTION;
    //    break;
    }

    return songNum;
}

u16 Rogue_ModifyPlaySE(u16 songNum)
{
    return songNum;
}

u16 Rogue_ModifyPlayFanfare(u16 songNum)
{
    switch (songNum)
    {
    case MUS_HEAL:
        return MUS_DP_HEAL;

    case MUS_LEVEL_UP:
        return MUS_HG_LEVEL_UP;
    }

    return songNum;
}

void Rogue_ModifyExpGained(struct Pokemon *mon, s32* expGain)
{
    u16 species = GetMonData(mon, MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS */

    if(!Rogue_EnableExpGain())
    {
        *expGain = 0;
        return;
    }
    
    if(Rogue_IsRunActive() && species != SPECIES_NONE)
    {
        u8 targetLevel = Rogue_CalculatePlayerMonLvl();
        u8 maxLevel = Rogue_CalculateBossMonLvl();
        u8 currentLevel = GetMonData(mon, MON_DATA_LEVEL, NULL);

        if(currentLevel != MAX_LEVEL)
        {
            u8 growthRate = gRogueSpeciesInfo[species].growthRate; // Was using GROWTH_FAST?
            u32 currLvlExp;
            u32 nextLvlExp;
            u32 lvlExp;

            s32 desiredExpPerc = 0;

            if(currentLevel < maxLevel)
            {
                if(currentLevel < targetLevel)
                {
                    s16 delta = targetLevel - currentLevel;
                    
                    // Level up immediatly to the targetLevel (As it's the soft cap and moves with each fight)
                    desiredExpPerc = 100 * delta;
                }
            }
            else
            {
                if(Rogue_GetConfigToggle(CONFIG_TOGGLE_OVER_LVL))
                {
                    desiredExpPerc = 34;
                }
                else
                {
                    // No EXP once at target level
                    desiredExpPerc = 0;
                }
            }

            if(desiredExpPerc != 0)
            {
                // Pretty sure expGain get's casted to a u16 at some point so there's a limit to how much exp we can give
                s16 actualExpGain = 0;
                s16 lastExpGain = 0;

                //desiredExpPerc = 100;

                // Give levels
                while(desiredExpPerc > 0)
                {
                    currLvlExp = Rogue_ModifyExperienceTables(growthRate, currentLevel);
                    nextLvlExp = Rogue_ModifyExperienceTables(growthRate, currentLevel + 1);
                    lvlExp = (nextLvlExp - currLvlExp);

                    if(desiredExpPerc >= 100)
                    {
                        actualExpGain += lvlExp;
                        desiredExpPerc -= 100;

                        ++currentLevel;
                    }
                    else
                    {
                        s32 actualDelta = (lvlExp * desiredExpPerc) / 100;

                        // Give leftovers
                        actualExpGain += actualDelta;
                        desiredExpPerc = 0;
                    }

                    if(actualExpGain < lastExpGain)
                    {
                        // We must have overflowed :O
                        actualExpGain = 32767; // Max of a s16
                        break;
                    }

                    lastExpGain = actualExpGain;
                }

                *expGain = actualExpGain;
            }
            else
            {
                *expGain = 0;
            }
        }
    }
    else
    {
        // No EXP outside of runs
        *expGain = 0;
    }
}

void Rogue_ModifyEVGain(int* multiplier)
{
    // We don't give out EVs normally instead we reward at end of trainer battles based on nature
    *multiplier = 0;
}

void Rogue_ModifyCatchRate(u16 species, u16* catchRate, u16* ballMultiplier)  /* GUARANTEED_CATCH */
{ 
    if(GetSafariZoneFlag() || Rogue_UseSafariBattle() || RogueDebug_GetConfigToggle(DEBUG_TOGGLE_INSTANT_CAPTURE))
    {
        *ballMultiplier = 12345; // Masterball equiv
    }
    else if(Rogue_IsRunActive())
    {
        u16 startMultiplier = *ballMultiplier;
        u8 difficulty = Rogue_GetCurrentDifficulty();
        u8 wildEncounterIndex = GetWildEncounterIndexFor(species);
        u8 speciesCatchCount = 0;

        if(wildEncounterIndex != WILD_ENCOUNTER_TOTAL_CAPACITY)
            speciesCatchCount = gRogueRun.wildEncounters.catchCounts[wildEncounterIndex];

        if(gBattleTypeFlags & BATTLE_TYPE_ROAMER)
        {
            // Roamers hard to make early captures possible but not impossible
            difficulty = ROGUE_GYM_MID_DIFFICULTY;

            // If you've have a lot of encounters with the roamer, drop the difficulty
            if(gRogueRun.wildEncounters.roamer.encounerCount >= 4)
                difficulty = ROGUE_GYM_MID_DIFFICULTY - 1;
            else if(gRogueRun.wildEncounters.roamer.encounerCount >= 6)
                difficulty = ROGUE_GYM_MID_DIFFICULTY - 2;

#ifdef ROGUE_EXPANSION
            // Quick ball is specifically nerfed for roamers
            if(gLastUsedItem == ITEM_QUICK_BALL)
                difficulty += 2;
#endif
        }

        if(difficulty <= 1) // First 2 badges
        {
            *ballMultiplier = *ballMultiplier * 8;
        }
        else if(difficulty <= 2)
        {
            *ballMultiplier = *ballMultiplier * 4;
        }
        else if(difficulty <= ROGUE_GYM_MID_DIFFICULTY - 1)
        {
            *ballMultiplier = *ballMultiplier * 3;
        }
        else if(difficulty <= ROGUE_ELITE_START_DIFFICULTY - 1)
        {
            // Minimum of 2x multiplier whilst doing gyms?
            *ballMultiplier = *ballMultiplier * 2;
        }
        else
        {
            // Elite 4 back to normal catch rates
        }

        // Modify the catch rate based on how many times we've caught this mon
        if(speciesCatchCount > 2)
        {
            // Already caught a few, so use the base multiplier
            *ballMultiplier = startMultiplier;
        }
        else if(speciesCatchCount > 4)
        {
            // Now we want to discourage catching more mons
            *ballMultiplier = max(1, startMultiplier / 2);
        }

        // Apply charms
        {
            u32 perc;
            u16 rateInc = GetCharmValue(EFFECT_CATCH_RATE);
            u16 rateDec = GetCurseValue(EFFECT_CATCH_RATE);
            
            if(rateInc > rateDec)
            {
                rateInc = rateInc - rateDec;
                rateDec = 0;
            }
            else
            {
                rateDec = rateDec - rateInc;
                rateInc = 0;
            }

            perc = 100;

            if(rateInc > 0)
            {
                perc = 100 + rateInc;
            }
            else if(rateDec > 0)
            {
                perc = (rateDec > 100 ? 0 : 100 - rateDec);
            }

            if(perc != 100)
                *ballMultiplier = ((u32)*ballMultiplier * perc) / 100;
        }

        // After we've caught a few remove the catch rate buff
        if(speciesCatchCount <= 3)
        {
            // Equiv to Snorlax
            if(*catchRate < 25)
                *catchRate = 25;
        }
    }
}

static void ModifyExistingMonToCustomMon(u32 customMonId, struct UniqueTraits traits, struct Pokemon* mon)  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
{
    u32 species = GetMonData(mon, MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS UNIQUE_IDENTITY */
    u32 level = GetMonData(mon, MON_DATA_LEVEL, NULL);
    u32 hpIV = GetMonData(mon, MON_DATA_HP_IV, NULL);
    u32 atkIV = GetMonData(mon, MON_DATA_ATK_IV, NULL);
    u32 defIV = GetMonData(mon, MON_DATA_DEF_IV, NULL);
    u32 speedIV = GetMonData(mon, MON_DATA_SPEED_IV, NULL);
    u32 spAtkIV = GetMonData(mon, MON_DATA_SPATK_IV, NULL);
    u32 spDefIV = GetMonData(mon, MON_DATA_SPDEF_IV, NULL);
    u32 isShiny = GetMonData(mon, MON_DATA_IS_SHINY, NULL);
    u32 isGenderFlag = GetMonData(mon, MON_DATA_GENDER_FLAG, NULL);
    u32 metLocation = GetMonData(mon, MON_DATA_MET_LOCATION, NULL);  /* MON_DATA_ACCESS UNIQUE_IDENTITY */
    u32 metLevel = GetMonData(mon, MON_DATA_MET_LEVEL, NULL);
    u8 text[POKEMON_NAME_LENGTH + 1];
    bool8 hasCustomNickname = FALSE;

    GetMonData(mon, MON_DATA_NICKNAME, text);

    if(StringCompareN(text, RoguePokedex_GetSpeciesName(species), POKEMON_NAME_LENGTH) != 0)
        hasCustomNickname = TRUE;
    
    RogueGift_CreateWithTraits(customMonId, traits, mon, species, level, 0);  /* UNIQUE_IDENTITY */
    
    SetMonData(mon, MON_DATA_HP_IV, &hpIV);
    SetMonData(mon, MON_DATA_ATK_IV, &atkIV);
    SetMonData(mon, MON_DATA_DEF_IV, &defIV);
    SetMonData(mon, MON_DATA_SPEED_IV, &speedIV);
    SetMonData(mon, MON_DATA_SPATK_IV, &spAtkIV);
    SetMonData(mon, MON_DATA_SPDEF_IV, &spDefIV);
    SetMonData(mon, MON_DATA_IS_SHINY, &isShiny);
    SetMonData(mon, MON_DATA_GENDER_FLAG, &isGenderFlag);
    SetMonData(mon, MON_DATA_MET_LOCATION, &metLocation);
    SetMonData(mon, MON_DATA_MET_LEVEL, &metLevel);

    if(hasCustomNickname)
        SetMonData(mon, MON_DATA_NICKNAME, text);
    CalculateMonStats(mon);
}

// Kleen | Prepare the newly caught Pokemon before the final party decision. Anything that  [RUN_CATCH_FLOW UNIQUE_IDENTITY]
// should only happen when the player keeps it belongs in Rogue_OnAcceptCaughtMon.
void Rogue_ModifyCaughtMon(struct Pokemon *mon)
{
    if(Rogue_IsRunActive())
    {
        u16 hp = GetMonData(mon, MON_DATA_HP, NULL);  /* RUN_CATCH_FLOW MON_DATA_ACCESS UNIQUE_IDENTITY */
        u16 maxHp = GetMonData(mon, MON_DATA_MAX_HP, NULL);
        u32 statusAilment = 0; // STATUS1_NONE

        if(gRogueLocal.wildBattleCustomMonId != 0)
        {
            // The individual already has its two gift words. Never reroll it on capture.
            RogueGift_RemoveDynamicCustomMon(gRogueLocal.wildBattleCustomMonId, mon->box.species);  /* RUN_CATCH_FLOW DYNAMIC_MON_POOLS UNIQUE_IDENTITY */
            gRogueLocal.wildBattleCustomMonId = 0;
        }

        hp = max(maxHp / 2, hp);

        // Heal up to 1/2 health and remove status effect
        SetMonData(mon, MON_DATA_HP, &hp);
        SetMonData(mon, MON_DATA_STATUS, &statusAilment);

        // Apply charms to IVs
        {
            u16 i;
            u16 value;

            u16 ivInc = GetCharmValue(EFFECT_WILD_IV_RATE);
            u16 ivDec = GetCurseValue(EFFECT_WILD_IV_RATE);

            if(ivInc > ivDec)
            {
                ivInc = ivInc - ivDec;
                ivDec = 0;
            }
            else
            {
                ivDec = ivDec - ivInc;
                ivInc = 0;
            }

            ivInc = min(ivInc, 31);
            ivDec = min(ivDec, 31);

            for(i = 0; i < 6; ++i)
            {
                value = GetMonData(mon, MON_DATA_HP_IV + i, NULL);  /* RUN_CATCH_FLOW MON_DATA_ACCESS */

                if(ivInc != 0)
                {
                    value = max(ivInc, value);
                }

                if(ivDec != 0)
                {
                    value = min(31 - ivDec, value);
                }

                SetMonData(mon, MON_DATA_HP_IV + i, &value);
            }
        }
    
        // Increment catch counter for in route mons
        {
            u16 species = GetMonData(mon, MON_DATA_SPECIES, NULL);  /* RUN_CATCH_FLOW MON_DATA_ACCESS */
            u8 index = GetWildEncounterIndexFor(species);

            if(index != WILD_ENCOUNTER_TOTAL_CAPACITY && gRogueRun.wildEncounters.catchCounts[index] != 255)
            {
                ++gRogueRun.wildEncounters.catchCounts[index];
            }
        }

        if(IsCurseActive(EFFECT_SNAG_TRAINER_MON) && FlagGet(FLAG_ROGUE_IN_SNAG_BATTLE))
        {
            mon->rogueExtraData.isSafariIllegal = TRUE;
        }

        // Make sure we log if we end up replacing a fainted mon
        CheckAndNotifyForFaintedMons();
    }
}

// Kleen | This runs on the keep path. The run shortcut around nicknaming still needs to  [RUN_CATCH_FLOW]
// reach this point.
void Rogue_OnAcceptCaughtMon(struct Pokemon *mon)
{
    if(Rogue_IsRunActive())
    {
        u16 species = GetMonData(mon, MON_DATA_SPECIES, NULL);  /* RUN_CATCH_FLOW MON_DATA_ACCESS */

        VarSet(VAR_ROGUE_TOTAL_RUN_CATCHES, VarGet(VAR_ROGUE_TOTAL_RUN_CATCHES) + 1);

        // Quest notifies
        if(RoguePokedex_IsSpeciesLegendary(species))
            RogueQuest_OnTrigger(QUEST_TRIGGER_MON_LEGEND_CAUGHT);

        if(IsMonShiny(mon))
            RogueQuest_OnTrigger(QUEST_TRIGGER_MON_SHINY_CAUGHT);
        else
            RogueQuest_OnTrigger(QUEST_TRIGGER_MON_NON_SHINY_CAUGHT);
    }
}

void Rogue_ModifyEggMon(struct Pokemon *mon)
{
    u32 eggCyclesLeft = 0;
    SetMonData(mon, MON_DATA_FRIENDSHIP, &eggCyclesLeft);

    // The caller announces the egg only once storage has accepted it.  [RUN_CATCH_FLOW DAYCARE_EXCHANGE]
}

// Kleen | The player declined the new catch. Keep this branch distinct from replacing an
// existing party member, where the incoming Pokemon is accepted.
void Rogue_DiscardedCaughtMon(struct Pokemon *mon)
{
    if(Rogue_IsRunActive())
    {
        // Don't track discarded mons for catching contest unless they're shiny
        if(Rogue_IsCatchingContestActive() && !IsMonShiny(mon))
            return;

        RogueSafari_PushLowPriorityMon(mon);
    }
}

u16 Rogue_ModifyItemPickupAmount(u16 itemId, u16 amount)
{
    if(Rogue_IsRunActive())
    {
        // Kleen | The Game Show quotes this quantity and the item-ball
        // script calls this same function again when the prize is collected.
        if (gRogueAdvPath.currentRoomType == ADVPATH_ROOM_ROUTE
         || gRogueAdvPath.currentRoomType == ADVPATH_ROOM_TEAM_HIDEOUT
         || gRogueAdvPath.currentRoomType == ADVPATH_ROOM_GAMESHOW)
        {
            u8 pocket = ItemId_GetPocket(itemId);
            amount = 1;

            switch (pocket)
            {
            case POCKET_BERRIES:
                if(RogueHub_HasUpgrade(HUB_UPGRADE_BERRY_FIELD_HIGHER_YEILD2))
                    amount = 9;
                else if(RogueHub_HasUpgrade(HUB_UPGRADE_BERRY_FIELD_HIGHER_YEILD1))
                    amount = 7;
                else if(RogueHub_HasUpgrade(HUB_UPGRADE_BERRY_FIELD_HIGHER_YEILD0))
                    amount = 5;
                else
                    amount = 3;
                break;

            case POCKET_ITEMS:
            case POCKET_MEDICINE:
                amount = 3;
                break;

            case POCKET_TM_HM:
                //if(itemId >= ITEM_TR01 && itemId <= ITEM_TR50)
                //    amount = 3;
                //else
                //    amount = 1;
                amount = 1;
                break;

            case POCKET_POKE_BALLS:
                amount = 3;
                break;
            }

            switch (itemId)
            {
            case ITEM_MASTER_BALL:
            case ITEM_ESCAPE_ROPE:
                amount = 1;
                break;

            case ITEM_RARE_CANDY:
                amount = 10;
                break;

#ifdef ROGUE_EXPANSION
            case ITEM_ABILITY_CAPSULE:
            case ITEM_ABILITY_PATCH:
            case ITEM_INNATE_PATCH:  /* PERMANENT_INNATE */
                amount = 1;
                break;
#endif
            }

            if(Rogue_IsEvolutionItem(itemId) || Rogue_IsFormItem(itemId) || IS_ZA_STONE(itemId))  /* MEGA_ROSTER SPECIES_QUERY_BOUNDS */
                amount = 1;

#ifdef ROGUE_EXPANSION
            if(itemId >= ITEM_LONELY_MINT && itemId <= ITEM_SERIOUS_MINT)
                amount = 1;

            if(itemId >= ITEM_RED_NECTAR && itemId <= ITEM_PURPLE_NECTAR)
                amount = 1;

            if((itemId >= ITEM_BUG_TERA_SHARD && itemId <= ITEM_WATER_TERA_SHARD) || itemId == ITEM_STELLAR_TERA_SHARD)
                amount = 1;
#endif
        }
    }
    else
    {
        u8 pocket = ItemId_GetPocket(itemId);

        switch (pocket)
        {
        case POCKET_BERRIES:
            if(RogueHub_HasUpgrade(HUB_UPGRADE_BERRY_FIELD_HIGHER_YEILD2))
                amount = 9;
            else if(RogueHub_HasUpgrade(HUB_UPGRADE_BERRY_FIELD_HIGHER_YEILD1))
                amount = 7;
            else if(RogueHub_HasUpgrade(HUB_UPGRADE_BERRY_FIELD_HIGHER_YEILD0))
                amount = 5;
            else
                amount = 3;
            break;
        }
    }

    return amount;
}

#define PERCENT_FEMALE(percent) min(254, ((percent * 255) / 100))

u8 Rogue_ModifyGenderRatio(u8 genderRatio)
{
    if(genderRatio == MON_MALE || genderRatio == MON_FEMALE || genderRatio == MON_GENDERLESS)
    {
        return genderRatio;
    }

    return PERCENT_FEMALE(50.0);
}

#undef PERCENT_FEMALE

const void* Rogue_ModifyPaletteLoad(const void* input)
{
    if(input == &gObjectEventPal_PlayerPlaceholder[0])
    {
        return RoguePlayer_GetOverworldPalette();
    }

    if(input == &gObjectEventPal_NetPlayerPlaceholder[0])
    {
        return RogueNetPlayer_GetOverworldPalette();
    }

    //if(input == &gObjectEventPal_FollowMon0[0])
    //    return FollowMon_GetGraphicsForPalSlot(0);
//
    //if(input == &gObjectEventPal_FollowMon1[0])
    //    return FollowMon_GetGraphicsForPalSlot(1);
//
    //if(input == &gObjectEventPal_FollowMon2[0])
    //    return FollowMon_GetGraphicsForPalSlot(2);
//
    //if(input == &gObjectEventPal_FollowMon3[0])
    //    return FollowMon_GetGraphicsForPalSlot(3);
//
    //if(input == &gObjectEventPal_FollowMon4[0])
    //    return FollowMon_GetGraphicsForPalSlot(4);

    return input;
}

bool8 Rogue_ModifyObjectPaletteSlot(u16 graphicsId, u8* palSlot)
{
    if(graphicsId >= OBJ_EVENT_GFX_NET_PLAYER_FIRST && graphicsId <= OBJ_EVENT_GFX_NET_PLAYER_LAST)
    {
        *palSlot = 8;
        PatchObjectPalette(0x119C, *palSlot); // OBJ_EVENT_PAL_TAG_NET_PLAYER - todo should def pull this out correctly
        return TRUE;
    }

    if(graphicsId == OBJ_EVENT_GFX_FOLLOW_MON_PARTNER)
    {
        *palSlot = 1;
        LoadPalette(FollowMon_GetGraphicsForPalSlot(0), OBJ_PLTT_ID(*palSlot), PLTT_SIZE_4BPP);
        Rogue_ModifyOverworldPalette(OBJ_PLTT_ID(*palSlot), PLTT_SIZE_4BPP);
        return TRUE;
    }

    if(graphicsId >= OBJ_EVENT_GFX_FOLLOW_MON_0 && graphicsId <= OBJ_EVENT_GFX_FOLLOW_MON_3)
    {
        *palSlot = 6 + (graphicsId - OBJ_EVENT_GFX_FOLLOW_MON_0);
        LoadPalette(FollowMon_GetGraphicsForPalSlot(1 + graphicsId - OBJ_EVENT_GFX_FOLLOW_MON_0), OBJ_PLTT_ID(*palSlot), PLTT_SIZE_4BPP);
        Rogue_ModifyOverworldPalette(OBJ_PLTT_ID(*palSlot), PLTT_SIZE_4BPP);
        return TRUE;
    }

    if(graphicsId == OBJ_EVENT_GFX_FOLLOW_MON_4)
    {
        *palSlot = 10;
        LoadPalette(FollowMon_GetGraphicsForPalSlot(1 + graphicsId - OBJ_EVENT_GFX_FOLLOW_MON_0), OBJ_PLTT_ID(*palSlot), PLTT_SIZE_4BPP);
        Rogue_ModifyOverworldPalette(OBJ_PLTT_ID(*palSlot), PLTT_SIZE_4BPP);
        return TRUE;
    }

    if(graphicsId == OBJ_EVENT_GFX_FOLLOW_MON_5)
    {
        *palSlot = 1;
        LoadPalette(FollowMon_GetGraphicsForPalSlot(1 + graphicsId - OBJ_EVENT_GFX_FOLLOW_MON_0), OBJ_PLTT_ID(*palSlot), PLTT_SIZE_4BPP);
        Rogue_ModifyOverworldPalette(OBJ_PLTT_ID(*palSlot), PLTT_SIZE_4BPP);
        return TRUE;
    }

    return FALSE;
}

bool8 Rogue_ModifyPaletteDecompress(const u32* input, void* buffer)
{
    const u16* overrideBuffer = NULL;

    if(input == gTrainerPalette_PlayerFrontPlaceholder)
    {
        overrideBuffer = RoguePlayer_GetTrainerFrontPalette();
    }

    if(input == gTrainerPalette_PlayerBackPlaceholder)
    {
        overrideBuffer = RoguePlayer_GetTrainerBackPalette();
    }

    if(overrideBuffer != NULL)
    {
        // Copy over from override buffer into actual output (only really needed if buffer isn't gDecompressBuffer)
        if(overrideBuffer != buffer)
        {
            u8 i;
            u16* writeBuffer = (u16*)buffer;

            for(i = 0; i < 16; ++i) // assume 16 palette slots (We currently don't have any use cases outside of this anyway)
                writeBuffer[i] = overrideBuffer[i];
        }

        return TRUE;
    }

    return FALSE;
}

void Rogue_ModifyOverworldPalette(u16 offset, u16 count)
{
    RogueToD_ModifyOverworldPalette(offset, count);
}

void Rogue_ModifyBattlePalette(u16 offset, u16 count)
{
    RogueToD_ModifyBattlePalette(offset, count);
}

extern const u8 gPlaceholder_Gym_PreBattleOpenning[];
extern const u8 gPlaceholder_Gym_PreBattleTaunt[];
extern const u8 gPlaceholder_Gym_PostBattleTaunt[];
extern const u8 gPlaceholder_Gym_PostBattleCloser[];

extern const u8 gPlaceholder_Trainer_PreBattleOpenning[];
extern const u8 gPlaceholder_Trainer_PreBattleTaunt[];
extern const u8 gPlaceholder_Trainer_PostBattleTaunt[];
extern const u8 gPlaceholder_Trainer_PostBattleCloser[];

const u8* Rogue_ModifyFieldMessage(const u8* str)
{
    const u8* overrideStr = NULL;

    if(Rogue_IsRunActive())
    {
        if(Rogue_IsVictoryLapActive())
        {
            u16 trainerNum = VarGet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA);

            if(str == gPlaceholder_Gym_PreBattleOpenning)
                overrideStr = Rogue_GetTrainerString(trainerNum, TRAINER_STRING_PRE_BATTLE_OPENNING);
            else if(str == gPlaceholder_Gym_PreBattleTaunt)
                overrideStr = Rogue_GetTrainerString(trainerNum, TRAINER_STRING_PRE_BATTLE_TAUNT);
            else if(str == gPlaceholder_Gym_PostBattleTaunt)
                overrideStr = Rogue_GetTrainerString(trainerNum, TRAINER_STRING_POST_BATTLE_TAUNT);
            else if(str == gPlaceholder_Gym_PostBattleCloser)
                overrideStr = Rogue_GetTrainerString(trainerNum, TRAINER_STRING_POST_BATTLE_CLOSER);
        }
        else if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_BOSS)
        {
            u16 trainerNum;

            // We don't technically have a new room so force the trainer num here
            if(Rogue_UseFinalQuestEffects() && Rogue_GetCurrentDifficulty() >= ROGUE_FINAL_CHAMP_DIFFICULTY)
                trainerNum = gRogueRun.bossTrainerNums[ROGUE_FINAL_CHAMP_DIFFICULTY];
            else
                trainerNum = gRogueAdvPath.currentRoomParams.perType.boss.trainerNum;

            if(str == gPlaceholder_Gym_PreBattleOpenning)
                overrideStr = Rogue_GetTrainerString(trainerNum, TRAINER_STRING_PRE_BATTLE_OPENNING);
            else if(str == gPlaceholder_Gym_PreBattleTaunt)
                overrideStr = Rogue_GetTrainerString(trainerNum, TRAINER_STRING_PRE_BATTLE_TAUNT);
            else if(str == gPlaceholder_Gym_PostBattleTaunt)
                overrideStr = Rogue_GetTrainerString(trainerNum, TRAINER_STRING_POST_BATTLE_TAUNT);
            else if(str == gPlaceholder_Gym_PostBattleCloser)
                overrideStr = Rogue_GetTrainerString(trainerNum, TRAINER_STRING_POST_BATTLE_CLOSER);
        }

        // Overworld trainer messages
        if(str == gPlaceholder_Trainer_PreBattleOpenning)
        {
            u16 trainerNum = Rogue_GetTrainerNumFromLastInteracted();
            overrideStr = Rogue_GetTrainerString(trainerNum, TRAINER_STRING_PRE_BATTLE_OPENNING);
        }
        else if(str == gPlaceholder_Trainer_PreBattleTaunt)
        {
            u16 trainerNum = Rogue_GetTrainerNumFromLastInteracted();
            overrideStr = Rogue_GetTrainerString(trainerNum, TRAINER_STRING_PRE_BATTLE_TAUNT);
        }
        else if(str == gPlaceholder_Trainer_PostBattleTaunt)
        {
            u16 trainerNum = Rogue_GetTrainerNumFromLastInteracted();
            overrideStr = Rogue_GetTrainerString(trainerNum, TRAINER_STRING_POST_BATTLE_TAUNT);
        }
        else if(str == gPlaceholder_Trainer_PostBattleCloser)
        {
            u16 trainerNum = Rogue_GetTrainerNumFromLastInteracted();
            overrideStr = Rogue_GetTrainerString(trainerNum, TRAINER_STRING_POST_BATTLE_CLOSER);
        }
    }

    return overrideStr != NULL ? overrideStr : str;
}

extern const u8* const gBattleStringsTable[];
extern const u8 sText_Trainer1SentOutPkmn2[];

static const u8 sText_FinalQuestFinalMonSendOut[] = _("Wahey!\nI'm not through yet!");

const u8* Rogue_ModifyBattleMessage(const u8* str)
{
    const u8* overrideStr = NULL;

    if(Rogue_ShouldSkipAssignNicknameYesNoMessage())
    {
        // Don't display "Would you like to nickname" msg
        if(str == gBattleStringsTable[STRINGID_GIVENICKNAMECAPTURED - BATTLESTRINGS_TABLE_START])
            overrideStr = gText_EmptyString2;
    }

    if(Rogue_IsFinalQuestFinalBoss() && HasFinalQuestBossAppliedSwap())
    {
        if(str == sText_Trainer1SentOutPkmn2)
            overrideStr = sText_FinalQuestFinalMonSendOut;
    }

    return overrideStr != NULL ? overrideStr : str;
}

// Kleen | A trainer can inherit a level-up move even without a competitive set. Replace  [WYRMFIRE_EFFECT]
// Wyrmfire on the opponent's battle copy here so that fallback cannot give it to a trainer.
void Rogue_ModifyBattleMon(u8 monId, struct BattlePokemon* battleMon, bool8 isPlayer)
{
    // Note monId is a relic and is always 0

    if(isPlayer)
    {
        if(IsCurseActive(EFFECT_TORMENT_STATUS))
            battleMon->status2 |= STATUS2_TORMENT;
    }
    else
    {
        // Level-up fallback moves can reach opponents without a competitive set.  [WYRMFIRE_EFFECT]
        if (!(gBattleTypeFlags & (BATTLE_TYPE_LINK | BATTLE_TYPE_RECORDED)))
        {
            u32 i, j;
            for (i = 0; i < MAX_MON_MOVES; i++)
            {
                if (battleMon->moves[i] != MOVE_WYRMFIRE)  /* WYRMFIRE_EFFECT */
                    continue;
                for (j = 0; j < MAX_MON_MOVES; j++)
                    if (battleMon->moves[j] == MOVE_FLAMETHROWER)
                        break;
                battleMon->moves[i] = j == MAX_MON_MOVES ? MOVE_FLAMETHROWER : MOVE_DRAGON_PULSE;
                battleMon->pp[i] = min(battleMon->pp[i], gBattleMoves[battleMon->moves[i]].pp);
            }
        }
        if(IsCharmActive(EFFECT_TORMENT_STATUS))
            battleMon->status2 |= STATUS2_TORMENT;
    }
}

// Base on Vanilla calcs
static u32 CalculateBattleWinnings(u16 trainerNum)
{
    u32 i = 0;
    u32 lastMonLevel = 0;
    u32 moneyReward;

    {
        struct Trainer trainer;

        Rogue_ModifyTrainer(trainerNum, &trainer);

        // Base calcs of player current level cap
        lastMonLevel = Rogue_CalculatePlayerMonLvl();
        

        for (; gTrainerMoneyTable[i].classId != 0xFF; i++)
        {
            if (gTrainerMoneyTable[i].classId == trainer.trainerClass)
                break;
        }

        // Default multiplier is 4
        if (gBattleTypeFlags & BATTLE_TYPE_TWO_OPPONENTS)
            moneyReward = 6 * lastMonLevel * gTrainerMoneyTable[i].value;
        else if (gBattleTypeFlags & BATTLE_TYPE_DOUBLE)
            moneyReward = 6 * lastMonLevel * 2 * gTrainerMoneyTable[i].value;
        else
            moneyReward = 6 * lastMonLevel * gTrainerMoneyTable[i].value;
    }

    if (gRogueAdvPath.currentRoomType == ADVPATH_ROOM_BATTLE_TOWER)
        moneyReward = moneyReward * 4 / 3;
    return moneyReward;
}

void Rogue_ModifyBattleWinnings(u16 trainerNum, u32* money)
{
    if(Rogue_IsRunActive())
    {
        // Increase by 20%
        *money = (CalculateBattleWinnings(trainerNum) * 120) / 100;

        if(Rogue_IsExpTrainer(trainerNum) || Rogue_IsBattleSimTrainer(trainerNum) || Rogue_IsVictoryLapActive())
        {
            *money = 0;
            return;
        }

        switch (gRogueAdvPath.currentRoomType)
        {
        case ADVPATH_ROOM_BOSS:
            {
                u8 difficulty = Rogue_GetCurrentDifficulty();
                *money = (difficulty + 1) * 1000;
            }
            break;

        case ADVPATH_ROOM_TEAM_HIDEOUT:
            if(Rogue_IsKeyTrainer(trainerNum))
            {
                u8 difficulty = Rogue_GetCurrentDifficulty();
                *money = (difficulty + 1) * 1000;
            }
            else
            {
                // Give slightly more money here
                *money *= 2;
            }
            break;
        }

        // Kleen | Compensate for fewer trainers after the boss and hideout
        // overrides, but before rounding. Zero-reward battles stay exempt.
        if (Rogue_GetModeRules()->adventureGenerator == ADV_GENERATOR_FAST_PATH)
            *money += *money / 4;

        // Snap/Floor to multiple of ten
        if(*money > 100)
        {
            *money /= 10;
            *money *= 10;
        }
        else if(*money != 0)
        {
            *money = 100;
        }
    }
}

void Rogue_ModifyBattleWaitTime(u16* waitTime, bool8 awaitingMessage)
{
    u8 difficulty = Rogue_IsRunActive() ? Rogue_GetCurrentDifficulty() : 0;

    // We won't modify absolute wait flags
    if(*waitTime & B_WAIT_TIME_ABSOLUTE)
    {
        *waitTime &= ~B_WAIT_TIME_ABSOLUTE;
    }
    else
    {
        if(Rogue_FastBattleAnims())
        {
            *waitTime = awaitingMessage ? 8 : 0;
        }
        else if(difficulty < ROGUE_FINAL_CHAMP_DIFFICULTY) // Go at default speed for final fight
        {
            if((gBattleTypeFlags & BATTLE_TYPE_TRAINER) != 0 && Rogue_IsKeyTrainer(gTrainerBattleOpponent_A))
            {
                // Still run faster and default game because it's way too slow :(
                if(difficulty < ROGUE_ELITE_START_DIFFICULTY)
                    *waitTime = *waitTime / 4;
                else
                    *waitTime = *waitTime / 2;
            }
            else
                // Go faster, but not quite gym leader slow
                *waitTime = *waitTime / 6;
        }

        if(!Rogue_GetBattleAnimsEnabled())
        {
            // If we don't have anims on wait message for at least a little bit
            *waitTime = max(4, *waitTime);
        }
    }

    // Now apply speed scale
    //*waitTime = max(1, *waitTime / Rogue_GetBattleSpeedScale(FALSE));
}

s16 Rogue_ModifyBattleSlideAnim(s16 rate)
{
    u8 difficulty = Rogue_IsRunActive() ? Rogue_GetCurrentDifficulty() : 0;

    if(Rogue_FastBattleAnims())
    {
        if(rate < 0)
            return rate * 2 - 1;
        else
            return rate * 2 + 1;
    }
    else if(difficulty < ROGUE_FINAL_CHAMP_DIFFICULTY)
    {
        // Go at default speed for final fight
        return rate * 2;
    }

    // Still run faster and default game because it's way too slow :(
    return rate;
}

bool8 Rogue_UseFastLevelUpAnim()
{
    return gSaveBlockPlayerPtr->optionsTextSpeed != OPTIONS_TEXT_SPEED_SLOW;  /* FOUR_SAVE_BLOCKS */
}

const u8* Rogue_ModifyOverworldInteractionScript(struct MapPosition *position, u16 metatileBehavior, u8 direction, u8 const* script)
{
    u16 specialState = VarGet(VAR_ROGUE_SPECIAL_MODE);

    if(specialState == ROGUE_SPECIAL_MODE_DECORATING)
    {
        script = RogueHub_GetDecoratingScriptFor(gMapHeader.mapLayoutId, position, metatileBehavior, direction, script);
    }

    return script;
}

u16 Rogue_ModifyOverworldMapWeather(u16 weather)
{
    if(gMapHeader.mapType != MAP_TYPE_INDOOR && gMapHeader.mapType != MAP_TYPE_UNDERGROUND)
    {
        if(Rogue_IsRunActive())
        {
            switch (gRogueAdvPath.currentRoomType)
            {
            case ADVPATH_ROOM_ROUTE:
                return VarGet(VAR_ROGUE_DESIRED_WEATHER);
            }
        }
        else if(VarGet(VAR_ROGUE_INTRO_STATE) < ROGUE_INTRO_STATE_COMPLETE)
        {
            // Don't have any special weather until player has completed tutorial
            return WEATHER_NONE;
        }
        else
        {
            u16 weatherState = RogueHub_GetWeatherState();

            switch(RogueToD_GetSeason())
            {
                case SEASON_SPRING:
                {
                    switch (weatherState % 5)
                    {
                    case 0:
                        return WEATHER_RAIN;
                    case 1:
                        return WEATHER_RAIN_THUNDERSTORM;
                    case 2:
                        return WEATHER_MISTY_FOG;

                    case 3:
                    case 4:
                        return WEATHER_NONE;
                    }
                }
                case SEASON_SUMMER:
                {
                    switch (weatherState % 5)
                    {
                    case 0:
                        return WEATHER_RAIN_THUNDERSTORM;

                    case 1:
                    case 2:
                    case 3:
                    case 4:
                        return WEATHER_NONE;
                    }
                }
                case SEASON_AUTUMN:
                {
                    switch (weatherState % 6)
                    {
                    case 0:
                        return WEATHER_RAIN;
                    case 1:
                        return WEATHER_RAIN_THUNDERSTORM;
                    case 2:
                    case 3:
                        return WEATHER_LEAVES;

                    case 4:
                    case 5:
                        return WEATHER_NONE;
                    }
                }
                case SEASON_WINTER:
                {
                    switch (weatherState % 6)
                    {
                    case 0:
                    case 1:
                    case 2:
                        return WEATHER_SNOW;

                    case 3:
                        return WEATHER_SHADE;

                    case 4:
                    case 5:
                        return WEATHER_NONE;
                    }
                }
                    return WEATHER_SNOW;
            }
        }
    }

    return weather;
}

const struct Tileset * Rogue_ModifyOverworldTileset(const struct Tileset * tileset)
{
    extern const struct Tileset gTileset_SecretBaseRedCave;

    // Kleen | Only the home interior can substitute a tileset. Skip the
    // run flag lookup for ordinary map cells, collision and grass checks.
    if (tileset != &gTileset_SecretBaseRedCave || Rogue_IsRunActive())
        return tileset;
    return RogueHub_ModifyOverworldTileset(tileset);
}

bool8 Rogue_CanRenameMon(struct Pokemon* mon)
{
    u32 customMonId;
    u32 otId = GetMonData(mon, MON_DATA_OT_ID, NULL);  /* MON_DATA_ACCESS */
    
    if(!IsOtherTrainer(otId))
        return TRUE;

    customMonId = RogueGift_GetCustomMonId(mon);

    if(customMonId)
        return RogueGift_CanRenameCustomMon(customMonId);

    return FALSE;
}

u8 SpeciesToGen(u16 species)
{
    if(species >= SPECIES_BULBASAUR && species <= SPECIES_MEW)
        return 1;
    if(species >= SPECIES_CHIKORITA && species <= SPECIES_CELEBI)
        return 2;
    if(species >= SPECIES_TREECKO && species <= SPECIES_DEOXYS)
        return 3;
#ifdef ROGUE_EXPANSION
    if(species >= SPECIES_TURTWIG && species <= SPECIES_ARCEUS)
        return 4;
    if(species >= SPECIES_VICTINI && species <= SPECIES_GENESECT)
        return 5;
    if(species >= SPECIES_CHESPIN && species <= SPECIES_VOLCANION)
        return 6;
    if(species >= SPECIES_ROWLET && species <= SPECIES_MELMETAL)
        return 7;
    if(species >= SPECIES_GROOKEY && species <= SPECIES_CALYREX)
        return 8;
    // Hisui is classes as gen8
    if(species >= SPECIES_WYRDEER && species <= SPECIES_ENAMORUS)
        return 8;

    if(species >= SPECIES_SPRIGATITO && species <= SPECIES_PECHARUNT)
        return 9;

    if(species >= SPECIES_RATTATA_ALOLAN && species <= SPECIES_MAROWAK_ALOLAN)
        return 7;
    if(species >= SPECIES_MEOWTH_GALARIAN && species <= SPECIES_STUNFISK_GALARIAN)
        return 8;

    // Hisui is classes as gen8
    if(species >= SPECIES_GROWLITHE_HISUIAN && species <= SPECIES_DECIDUEYE_HISUIAN)
        return 8;

    if(species >= SPECIES_BURMY_SANDY_CLOAK && species <= SPECIES_ARCEUS_FAIRY)
        return 4;

    // Just treat megas as gen 1 as they are controlled by a different mechanism
    if((species >= SPECIES_VENUSAUR_MEGA && species <= SPECIES_GROUDON_PRIMAL) || (species >= SPECIES_CLEFABLE_MEGA && species <= SPECIES_GLIMMORA_MEGA))  /* MEGA_ROSTER */
        return 1;
    if(species >= SPECIES_VENUSAUR_GIGANTAMAX && species <= SPECIES_URSHIFU_RAPID_STRIKE_STYLE_GIGANTAMAX)
        return 1;
    
    switch(species)
    {
        case SPECIES_GIRATINA_ORIGIN:
            return 4;

        case SPECIES_PALKIA_ORIGIN:
        case SPECIES_DIALGA_ORIGIN:
            return 8;

        case SPECIES_KYUREM_WHITE:
        case SPECIES_KYUREM_BLACK:
        case SPECIES_KYUREM_COMPLETE:  /* COMPLETE_KYUREM */
            return 5;
        
        //case SPECIES_ZYGARDE_COMPLETE:
        //    return 6;

        case SPECIES_NECROZMA_DUSK_MANE:
        case SPECIES_NECROZMA_DAWN_WINGS:
        case SPECIES_NECROZMA_ULTRA:
            return 7;

        case SPECIES_ZACIAN_CROWNED_SWORD:
        case SPECIES_ZAMAZENTA_CROWNED_SHIELD:
        case SPECIES_ETERNATUS_ETERNAMAX:
        case SPECIES_URSHIFU_RAPID_STRIKE_STYLE:
        case SPECIES_ZARUDE_DADA:
        case SPECIES_CALYREX_ICE_RIDER:
        case SPECIES_CALYREX_SHADOW_RIDER:
            return 8;

        case SPECIES_ENAMORUS_THERIAN:
            return 8;

        case SPECIES_FLOETTE_ETERNAL_FLOWER:
            return 9;
    }

    // Alternate forms
    switch(species)
    {
        case SPECIES_MEOWSTIC_FEMALE:
            return 7;

        case SPECIES_INDEEDEE_FEMALE:
            return 8;
    }

    if(species >= SPECIES_LYCANROC_MIDNIGHT && species <= SPECIES_LYCANROC_DUSK)
        return 7;

    if(species >= SPECIES_TOXTRICITY_LOW_KEY && species <= SPECIES_ALCREMIE_STRAWBERRY_RAINBOW_SWIRL)
        return 8;

    if(species >= SPECIES_ALCREMIE_BERRY_VANILLA_CREAM && species <= SPECIES_ALCREMIE_RIBBON_RAINBOW_SWIRL)
        return 8;
#endif
    
    return 0;
}

static u8 ItemToGen(u16 item)
{
    if(!Rogue_IsRunActive() && FlagGet(FLAG_ROGUE_MET_POKABBIE))
    {
        // We want all items to appear in the hub, so long as we've unlocked the expanded mode
        return 1;
    }

#ifdef ROGUE_EXPANSION
    if(item >= ITEM_FLAME_PLATE && item <= ITEM_PIXIE_PLATE)
        return 4;

    if(item >= ITEM_DOUSE_DRIVE && item <= ITEM_CHILL_DRIVE)
        return 5;

    if((item >= ITEM_FIRE_MEMORY && item <= ITEM_FAIRY_MEMORY) || item == ITEM_LEGEND_MEMORY)  /* LEGEND_TYPE_SELECTION */
        return 7;

    if(item >= ITEM_RED_NECTAR && item <= ITEM_PURPLE_NECTAR)
        return 7;

    // Mega stones are gonna be gen'd by the mons as we already feature toggle them based on key items
    if(item >= ITEM_VENUSAURITE && item <= ITEM_MEWTWONITE_Y)
        return 1;
    if(item >= ITEM_AMPHAROSITE && item <= ITEM_TYRANITARITE)
        return 2;
    if(item >= ITEM_SCEPTILITE && item <= ITEM_LATIOSITE)
        return 3;
    if(item >= ITEM_LOPUNNITE && item <= ITEM_GALLADITE)
        return 4;
    if(item == ITEM_AUDINITE)
        return 5;
    if(item == ITEM_DIANCITE)
        return 6;

    // Z-crystals are key item feature toggled so leave them as always on except to for mon specific ones
    if(item >= ITEM_NORMALIUM_Z && item <= ITEM_MEWNIUM_Z)
        return 1;
    if(item >= ITEM_DECIDIUM_Z && item <= ITEM_ULTRANECROZIUM_Z)
        return 7;

    switch(item)
    {
        case ITEM_SWEET_HEART:
            return 5;

        case ITEM_PEWTER_CRUNCHIES:
            return 1;
        case ITEM_RAGE_CANDY_BAR:
            return 2;
        case ITEM_LAVA_COOKIE:
            return 3;
        case ITEM_OLD_GATEAU:
            return 4;
        case ITEM_CASTELIACONE:
            return 5;
        case ITEM_LUMIOSE_GALETTE:
            return 6;
        case ITEM_SHALOUR_SABLE:
            return 7;
        case ITEM_BIG_MALASADA:
            return 8;

        case ITEM_SUN_STONE:
        case ITEM_DRAGON_SCALE:
        case ITEM_UPGRADE:
        case ITEM_KINGS_ROCK:
        case ITEM_METAL_COAT:
            return 2;

        case ITEM_SHINY_STONE:
        case ITEM_DUSK_STONE:
        case ITEM_DAWN_STONE:
        case ITEM_ICE_STONE: // needed for gen 4 evos
        case ITEM_PROTECTOR:
        case ITEM_ELECTIRIZER:
        case ITEM_MAGMARIZER:
        case ITEM_DUBIOUS_DISC:
        case ITEM_REAPER_CLOTH:
        case ITEM_OVAL_STONE:
        case ITEM_RAZOR_FANG:
        case ITEM_RAZOR_CLAW:
            return 4;

        case ITEM_PRISM_SCALE:
            return 5;

        case ITEM_WHIPPED_DREAM:
        case ITEM_SACHET:
            return 6;

        case ITEM_SWEET_APPLE:
        case ITEM_TART_APPLE:
        case ITEM_CRACKED_POT:
        case ITEM_CHIPPED_POT:
        case ITEM_GALARICA_CUFF:
        case ITEM_GALARICA_WREATH:
        case ITEM_STRAWBERRY_SWEET:
        case ITEM_LOVE_SWEET:
        case ITEM_BERRY_SWEET:
        case ITEM_CLOVER_SWEET:
        case ITEM_FLOWER_SWEET:
        case ITEM_STAR_SWEET:
        case ITEM_RIBBON_SWEET:
            return 8;

        case ITEM_RUSTED_SWORD:
        case ITEM_RUSTED_SHIELD:
            return 8;

        case ITEM_RED_ORB:
        case ITEM_BLUE_ORB:
            return 3;

        case ITEM_LIGHT_BALL:
        case ITEM_LEEK:
        case ITEM_THICK_CLUB:
            return 1;

        case ITEM_DEEP_SEA_SCALE:
        case ITEM_DEEP_SEA_TOOTH:
        case ITEM_SOUL_DEW:
            return 3;

        case ITEM_ADAMANT_ORB:
        case ITEM_LUSTROUS_ORB:
        case ITEM_GRISEOUS_ORB:
        case ITEM_GRISEOUS_CORE: // <- Always have griseous core avaliable, so can transform as we did in og game
            return 4;

        case ITEM_ROTOM_CATALOG:
        case ITEM_GRACIDEA:
            return 4;

        case ITEM_REVEAL_GLASS:
            return 5;

        case ITEM_ZYGARDE_CUBE:
        case ITEM_PRISON_BOTTLE:
            return 6;

        // Hisui items gen8
        case ITEM_BLACK_AUGURITE:
        case ITEM_PEAT_BLOCK:
        case ITEM_ADAMANT_CRYSTAL:
        case ITEM_LUSTROUS_GLOBE:
            return 8;

        // Custom items
        case ITEM_ALOLA_STONE:
            return 7;
        case ITEM_GALAR_STONE:
            return 8;
        case ITEM_HISUI_STONE:
            return 8;
    };

#else
    // Item ranges are different so handle differently for EE and vanilla
    switch(item)
    {       
        case ITEM_SUN_STONE:
        case ITEM_DRAGON_SCALE:
        case ITEM_UP_GRADE:
        case ITEM_KINGS_ROCK:
        case ITEM_METAL_COAT:
            return 2;

        case ITEM_DEEP_SEA_SCALE:
        case ITEM_DEEP_SEA_TOOTH:
        case ITEM_SOUL_DEW:
        case ITEM_RED_ORB:
        case ITEM_BLUE_ORB:
        case ITEM_LAVA_COOKIE:
            return 3;
    };
#endif
    
    // Assume gen 1 if we get here (i.e. always on)
    return 1;
}

extern const u16 gRogueBake_EvoItems_Count;
extern const u16 gRogueBake_FormItems_Count;

static void SetEvolutionItemFlag(u16 itemId, bool8 state)
{
    u16 elem = Rogue_GetEvolutionItemIndex(itemId);
    u16 idx = elem / 8;
    u16 bit = elem % 8;
    u8 bitMask = 1 << bit;
    
    AGB_ASSERT(elem < gRogueBake_EvoItems_Count);
    AGB_ASSERT(idx < ARRAY_COUNT(gRogueRun.activeEvoItemFlags));

    if(state)
        gRogueRun.activeEvoItemFlags[idx] |= bitMask;
    else
        gRogueRun.activeEvoItemFlags[idx] &= ~bitMask;
}

static bool8 GetEvolutionItemFlag(u16 itemId)
{
    u16 elem = Rogue_GetEvolutionItemIndex(itemId);
    u16 idx = elem / 8;
    u16 bit = elem % 8;
    u8 bitMask = 1 << bit;

    AGB_ASSERT(idx < ARRAY_COUNT(gRogueRun.activeEvoItemFlags));

    return (gRogueRun.activeEvoItemFlags[idx] & bitMask) != 0;
}

// The old run has 120 baked form items and only 128 bits. Resolve  [MEGA_ROSTER SPECIES_QUERY_BOUNDS]
// new stones from the run dex instead of renumbering or overrunning that array.
static bool8 IsZaStoneAvailable(u16 itemId)  /* MASTERY_REWARDS MEGA_ROSTER SPECIES_QUERY_BOUNDS */
{
    static const u16 owners[] = {
        [ITEM_CLEFABLITE - ITEM_CLEFABLITE] = SPECIES_CLEFABLE,
        [ITEM_VICTREEBELITE - ITEM_CLEFABLITE] = SPECIES_VICTREEBEL,
        [ITEM_STARMINITE - ITEM_CLEFABLITE] = SPECIES_STARMIE,
        [ITEM_DRAGONINITE - ITEM_CLEFABLITE] = SPECIES_DRAGONITE,
        [ITEM_MEGANIUMITE - ITEM_CLEFABLITE] = SPECIES_MEGANIUM,
        [ITEM_FERALIGITE - ITEM_CLEFABLITE] = SPECIES_FERALIGATR,
        [ITEM_SKARMORITE - ITEM_CLEFABLITE] = SPECIES_SKARMORY,
        [ITEM_FROSLASSITE - ITEM_CLEFABLITE] = SPECIES_FROSLASS,  /* MEGA_ROSTER SPECIES_QUERY_BOUNDS */
        [ITEM_EMBOARITE - ITEM_CLEFABLITE] = SPECIES_EMBOAR,
        [ITEM_EXCADRITE - ITEM_CLEFABLITE] = SPECIES_EXCADRILL,
        [ITEM_SCOLIPITE - ITEM_CLEFABLITE] = SPECIES_SCOLIPEDE,
        [ITEM_SCRAFTINITE - ITEM_CLEFABLITE] = SPECIES_SCRAFTY,
        [ITEM_EELEKTROSSITE - ITEM_CLEFABLITE] = SPECIES_EELEKTROSS,
        [ITEM_CHANDELURITE - ITEM_CLEFABLITE] = SPECIES_CHANDELURE,
        [ITEM_CHESNAUGHTITE - ITEM_CLEFABLITE] = SPECIES_CHESNAUGHT,
        [ITEM_DELPHOXITE - ITEM_CLEFABLITE] = SPECIES_DELPHOX,
        [ITEM_GRENINJITE - ITEM_CLEFABLITE] = SPECIES_GRENINJA,
        [ITEM_PYROARITE - ITEM_CLEFABLITE] = SPECIES_PYROAR,  /* MEGA_ROSTER SPECIES_QUERY_BOUNDS */
        [ITEM_FLOETTITE - ITEM_CLEFABLITE] = SPECIES_FLOETTE,  /* FLOETTE_SWITCH MEGA_ROSTER SPECIES_QUERY_BOUNDS */
        [ITEM_MALAMARITE - ITEM_CLEFABLITE] = SPECIES_MALAMAR,
        [ITEM_BARBARACITE - ITEM_CLEFABLITE] = SPECIES_BARBARACLE,
        [ITEM_DRAGALGITE - ITEM_CLEFABLITE] = SPECIES_DRAGALGE,
        [ITEM_HAWLUCHANITE - ITEM_CLEFABLITE] = SPECIES_HAWLUCHA,
        [ITEM_ZYGARDITE - ITEM_CLEFABLITE] = SPECIES_ZYGARDE,
        [ITEM_DRAMPANITE - ITEM_CLEFABLITE] = SPECIES_DRAMPA,
        [ITEM_FALINKSITE - ITEM_CLEFABLITE] = SPECIES_FALINKS,
        [ITEM_HEATRANITE - ITEM_CLEFABLITE] = SPECIES_HEATRAN,
        [ITEM_DARKRANITE - ITEM_CLEFABLITE] = SPECIES_DARKRAI,
        [ITEM_ZERAORITE - ITEM_CLEFABLITE] = SPECIES_ZERAORA,  /* MEGA_ROSTER SPECIES_QUERY_BOUNDS */
        [ITEM_RAICHUNITE_X - ITEM_CLEFABLITE] = SPECIES_RAICHU,
        [ITEM_RAICHUNITE_Y - ITEM_CLEFABLITE] = SPECIES_RAICHU,
        [ITEM_CHIMECHITE - ITEM_CLEFABLITE] = SPECIES_CHIMECHO,
        [ITEM_ABSOLITE_Z - ITEM_CLEFABLITE] = SPECIES_ABSOL,
        [ITEM_STARAPTITE - ITEM_CLEFABLITE] = SPECIES_STARAPTOR,
        [ITEM_GARCHOMPITE_Z - ITEM_CLEFABLITE] = SPECIES_GARCHOMP,
        [ITEM_LUCARIONITE_Z - ITEM_CLEFABLITE] = SPECIES_LUCARIO,
        [ITEM_GOLURKITE - ITEM_CLEFABLITE] = SPECIES_GOLURK,
        [ITEM_MEOWSTICITE - ITEM_CLEFABLITE] = SPECIES_MEOWSTIC,
        [ITEM_CRABOMINITE - ITEM_CLEFABLITE] = SPECIES_CRABOMINABLE,  /* MEGA_ROSTER */
        [ITEM_GOLISOPITE - ITEM_CLEFABLITE] = SPECIES_GOLISOPOD,
        [ITEM_MAGEARNITE - ITEM_CLEFABLITE] = SPECIES_MAGEARNA,
        [ITEM_SCOVILLAINITE - ITEM_CLEFABLITE] = SPECIES_SCOVILLAIN,
        [ITEM_BAXCALIBRITE - ITEM_CLEFABLITE] = SPECIES_BAXCALIBUR,
        [ITEM_TATSUGIRINITE - ITEM_CLEFABLITE] = SPECIES_TATSUGIRI,
        [ITEM_GLIMMORANITE - ITEM_CLEFABLITE] = SPECIES_GLIMMORA,
    };
    return IsMegaEvolutionEnabled() && Query_IsSpeciesEnabledForceDexChecking(owners[itemId - ITEM_CLEFABLITE]);
}

static void SetFormItemFlag(u16 itemId, bool8 state)
{
    if (IS_ZA_STONE(itemId))  /* MEGA_ROSTER SPECIES_QUERY_BOUNDS */
        return;
    u16 elem = Rogue_GetFormItemIndex(itemId);
    u16 idx = elem / 8;
    u16 bit = elem % 8;
    u8 bitMask = 1 << bit;

    AGB_ASSERT(elem < gRogueBake_FormItems_Count);
    AGB_ASSERT(idx < ARRAY_COUNT(gRogueRun.activeFormItemFlags));

    if(state)
        gRogueRun.activeFormItemFlags[idx] |= bitMask;
    else
        gRogueRun.activeFormItemFlags[idx] &= ~bitMask;
}

static bool8 GetFormItemFlag(u16 itemId)
{
    u16 elem = Rogue_GetFormItemIndex(itemId);
    u16 idx = elem / 8;
    u16 bit = elem % 8;
    u8 bitMask = 1 << bit;

    AGB_ASSERT(idx < ARRAY_COUNT(gRogueRun.activeFormItemFlags));

    return (gRogueRun.activeFormItemFlags[idx] & bitMask) != 0;
}

extern const struct RogueItem gRogueItems[];

bool8 Rogue_IsItemEnabled(u16 itemId)
{
    // Kleen | Skip unusable rewards. Existing Patches stay in the bag.
    if (itemId == ITEM_INNATE_PATCH && !InnatesEnabled())
        return FALSE;

    if (IS_RETIRED_ITEM(itemId) || IsDeferredMegaStone(itemId))  /* PREVIEW_ONLY_MEGAS MEGA_ROSTER RETIRED_SYSTEMS */
        return FALSE;

    // Handle perma banned entries
    // (There is no scenario in which we will allow these)
    {
        if(itemId >= ITEM_ROGUE_ITEM_FIRST && itemId <= ITEM_ROGUE_ITEM_LAST)
        {
            if(itemId >= ITEM_TR01 && itemId <= ITEM_TR50)
            {
                // do nothing, the ID is never set on these and that's intentional as they copy from a template
            }
            // Item isn't enabled in this build config / doesn't have any data associated with this ID
            else if(gRogueItems[itemId - ITEM_ROGUE_ITEM_FIRST].itemId != itemId)
                return FALSE;
        }

        if(itemId >= FIRST_MAIL_INDEX && itemId <= LAST_MAIL_INDEX)
            return FALSE;

        if(itemId >= ITEM_RED_SCARF && itemId <= ITEM_YELLOW_SCARF)
            return FALSE;

        if(itemId >= ITEM_RED_SHARD && itemId <= ITEM_GREEN_SHARD)
            return FALSE;

        if(itemId >= ITEM_BLUE_FLUTE && itemId <= ITEM_WHITE_FLUTE)
            return FALSE;

#ifdef ROGUE_EXPANSION
        if(itemId >= ITEM_GROWTH_MULCH && itemId <= ITEM_BLACK_APRICORN)
            return FALSE;

        // Exclude all treasures then turn on the ones we want to use
        if(itemId >= ITEM_BOTTLE_CAP && itemId <= ITEM_STRANGE_SOUVENIR)
            return FALSE;

        // These TMs aren't setup
        if(itemId >= ITEM_TM51 && itemId <= ITEM_TM100)
            return FALSE;

        // Ignore fossils for now
        if(itemId >= ITEM_HELIX_FOSSIL && itemId <= ITEM_FOSSILIZED_DINO)
            return FALSE;

        // Ignore sweets, as they are not used
        if(itemId >= ITEM_STRAWBERRY_SWEET && itemId <= ITEM_RIBBON_SWEET)
            return FALSE;

        // No dynamax
        if(itemId >= ITEM_EXP_CANDY_XS && itemId <= ITEM_DYNAMAX_CANDY)
            return FALSE;

        // No mochi
        if(itemId >= ITEM_HEALTH_MOCHI && itemId <= ITEM_FRESH_START_MOCHI)
            return FALSE;
#endif

        if(Rogue_IsRunActive())
        {
            // Berries are not functional outside of the hub
            switch (itemId)
            {
                case ITEM_DURIN_BERRY:
                case ITEM_PAMTRE_BERRY:
                case ITEM_NOMEL_BERRY:
                case ITEM_BELUE_BERRY:
                case ITEM_WATMEL_BERRY:
                case ITEM_SPELON_BERRY:
                case ITEM_RABUTA_BERRY:
                case ITEM_CORNN_BERRY:
                case ITEM_MAGOST_BERRY:
                    return FALSE;

#ifdef ROGUE_EXPANSION
                // Specific held items which don't trigger form changes, so won't be caught by the logic below
                // we don't want unless the mon is avaliable
                case ITEM_SOUL_DEW:
                    return Query_IsSpeciesEnabledForceDexChecking(SPECIES_LATIAS) || Query_IsSpeciesEnabledForceDexChecking(SPECIES_LATIOS);

                case ITEM_ADAMANT_ORB:
                    return Query_IsSpeciesEnabledForceDexChecking(SPECIES_DIALGA);

                case ITEM_LUSTROUS_ORB:
                    return Query_IsSpeciesEnabledForceDexChecking(SPECIES_PALKIA);

                case ITEM_GRISEOUS_ORB:
                    return Query_IsSpeciesEnabledForceDexChecking(SPECIES_GIRATINA);
#endif
            }
        }

        switch (itemId)
        {
        case ITEM_REVIVE:
        case ITEM_MAX_REVIVE:
            if(Rogue_IsRunActive() && !Rogue_ShouldReleaseFaintedMons())
            {
                return TRUE;
            }
            return FALSE;
            break;

#ifdef ROGUE_EXPANSION
        case ITEM_MAX_MUSHROOMS:
            return Rogue_IsRunActive() && IsDynamaxEnabled();

        // Only active in hub via quest reward
        case ITEM_BERSERK_GENE:
            return !Rogue_IsRunActive();
#endif

        case ITEM_SACRED_ASH:
        case ITEM_REVIVAL_HERB:
        case ITEM_RARE_CANDY:
        case ITEM_HEART_SCALE:
        case ITEM_LUCKY_EGG:
        case ITEM_EXP_SHARE:
        case ITEM_SHOAL_SALT:
        case ITEM_SHOAL_SHELL:
        case ITEM_FLUFFY_TAIL:
        case ITEM_SOOTHE_BELL:
        case ITEM_EVERSTONE:

        case ITEM_SMALL_COIN_CASE:
        case ITEM_LARGE_COIN_CASE:

        case ITEM_PINAP_BERRY:
        case ITEM_NANAB_BERRY:
        case ITEM_RAZZ_BERRY:
        case ITEM_WEPEAR_BERRY:
        case ITEM_BLUK_BERRY:

        // Berries that may confuse
        case ITEM_AGUAV_BERRY:
        case ITEM_WIKI_BERRY:
        case ITEM_PERSIM_BERRY:
        case ITEM_IAPAPA_BERRY:
        case ITEM_MAGO_BERRY:
        case ITEM_FIGY_BERRY:
#ifdef ROGUE_EXPANSION

        // Not implemented/needed
        case ITEM_MAX_HONEY:
        case ITEM_LURE:
        case ITEM_SUPER_LURE:
        case ITEM_MAX_LURE:
        case ITEM_WISHING_PIECE:
        case ITEM_ARMORITE_ORE:
        case ITEM_DYNITE_ORE:
        case ITEM_GALARICA_TWIG:
        case ITEM_SWEET_HEART:
        case ITEM_POKE_TOY:

        case ITEM_BIG_BAMBOO_SHOOT:
        case ITEM_TINY_BAMBOO_SHOOT:

        // Link cable is Rogue's item
        case ITEM_LINKING_CORD:

        // Exclude all treasures then turn on the ones we want to use
        //case ITEM_NUGGET:
        //case ITEM_PEARL:
        //case ITEM_BIG_PEARL:
        //case ITEM_STARDUST:
        //case ITEM_STAR_PIECE:

        // Ignore these, as mons/form swaps currently not enabled
        case ITEM_PIKASHUNIUM_Z:
#endif
            return FALSE;
        }
    }

    // Run only excludes
    if(Rogue_IsRunActive())
    {
        u8 genLimit = RoguePokedex_GetDexGenLimit();

        if(!Rogue_GetConfigToggle(CONFIG_TOGGLE_EV_GAIN))
        {
#if defined(ROGUE_EXPANSION)
            if(itemId >= ITEM_HP_UP && itemId <= ITEM_CARBOS)
                return FALSE;

            if(itemId >= ITEM_HEALTH_FEATHER && itemId <= ITEM_SWIFT_FEATHER)
                return FALSE;

            if(itemId >= ITEM_MACHO_BRACE && itemId <= ITEM_POWER_ANKLET)
                return FALSE;
#else
            if((itemId >= ITEM_HP_UP && itemId <= ITEM_CALCIUM) || itemId == ITEM_ZINC)
                return FALSE;
#endif
        }

#ifdef ROGUE_EXPANSION
        if (IS_ZA_STONE(itemId))  /* MEGA_ROSTER SPECIES_QUERY_BOUNDS */
            return IsZaStoneAvailable(itemId);  /* MASTERY_REWARDS MEGA_ROSTER SPECIES_QUERY_BOUNDS */

        // Mass exclude mega, Z moves & Tera Shards
        // Only show tera shards if we have teras enabled
        if((itemId >= ITEM_BUG_TERA_SHARD && itemId <= ITEM_WATER_TERA_SHARD) || itemId == ITEM_STELLAR_TERA_SHARD)
        {
            if(Rogue_IsRunActive())
                return IsTerastallizeEnabled();
            else
                return TRUE;
        }
        
        if(itemId >= ITEM_RED_ORB && itemId <= ITEM_DIANCITE)
        {
            if(Rogue_IsRunActive())
                return IsMegaEvolutionEnabled();
            else
                return TRUE;
        }
        
        if(itemId >= ITEM_NORMALIUM_Z && itemId <= ITEM_ULTRANECROZIUM_Z)
        {
            if(Rogue_IsRunActive())
                return IsZMovesEnabled();
            else
                return TRUE;
        }

        // Regional treat (Avoid spawning in multiple)
        if(itemId >= ITEM_PEWTER_CRUNCHIES && itemId <= ITEM_BIG_MALASADA)
        {
            switch(genLimit)
            {
                case 1:
                    if(itemId != ITEM_PEWTER_CRUNCHIES)
                        return FALSE;
                    break;
                case 2:
                    if(itemId != ITEM_RAGE_CANDY_BAR)
                        return FALSE;
                    break;
                case 3:
                    if(itemId != ITEM_LAVA_COOKIE)
                        return FALSE;
                    break;
                case 4:
                    if(itemId != ITEM_OLD_GATEAU)
                        return FALSE;
                    break;
                case 5:
                    if(itemId != ITEM_CASTELIACONE)
                        return FALSE;
                    break;
                case 6:
                    if(itemId != ITEM_LUMIOSE_GALETTE)
                        return FALSE;
                    break;
                case 7:
                    if(itemId != ITEM_SHALOUR_SABLE)
                        return FALSE;
                    break;
                //case 8:
                default:
                    if(itemId != ITEM_BIG_MALASADA)
                        return FALSE;
                    break;
            }
        }
#endif

        if(Rogue_IsEvolutionItem(itemId))
        {
            // Only include the active evo items
            return GetEvolutionItemFlag(itemId) != FALSE;
        }

#ifdef ROGUE_EXPANSION
        // Share Silvally's existing availability flag without shifting baked form-item indices.
        if (itemId == ITEM_LEGEND_MEMORY)  /* LEGEND_TYPE_SELECTION */
            return GetFormItemFlag(ITEM_FIRE_MEMORY);  /* SPECIES_QUERY_BOUNDS */
#endif
        if(Rogue_IsFormItem(itemId))
        {
            // Only include the active form change items
            return GetFormItemFlag(itemId) != FALSE;
        }

        if(ItemToGen(itemId) > genLimit)
            return FALSE;
    }
    // Hub only excludes
    else
    {
        if(itemId >= ITEM_TR01 && itemId <= ITEM_TR50)
            return FALSE;
    }

    // Only return true if the actual item is valid
    {
        struct Item item;
        Rogue_ModifyItem(itemId, &item);

        // Best entry to check that this item is valid
        return (item.description != NULL);
    }
}

bool8 IsMegaEvolutionEnabled(void)
{
#if TESTING && defined(ROGUE_EXPANSION)
    // todo - once we have Rogue specific tests, should come up with a good way to make this testable
    return TRUE;
#elif defined(ROGUE_EXPANSION)
    if(Rogue_IsRunActive())
        return gRogueRun.megasEnabled; // cached result
    else
        return CheckBagHasItem(ITEM_MEGA_RING, 1);

#else
    return FALSE;
#endif
}

bool8 IsZMovesEnabled(void)
{
#if TESTING && defined(ROGUE_EXPANSION)
    // todo - once we have Rogue specific tests, should come up with a good way to make this testable
    return TRUE;
#elif defined(ROGUE_EXPANSION)
    if(Rogue_IsRunActive())
        return gRogueRun.zMovesEnabled; // cached result
    else
        return CheckBagHasItem(ITEM_Z_POWER_RING, 1);
#else
    return FALSE;
#endif
}

bool8 IsDynamaxEnabled(void)
{
#if TESTING && defined(ROGUE_EXPANSION)
    // todo - once we have Rogue specific tests, should come up with a good way to make this testable
    return TRUE;
#elif defined(ROGUE_EXPANSION)
    if(Rogue_IsRunActive())
        return gRogueRun.dynamaxEnabled; // cached result
    else
        return CheckBagHasItem(ITEM_DYNAMAX_BAND, 1);
#else
    return FALSE;
#endif
}

bool8 IsTerastallizeEnabled(void)
{
#if TESTING && defined(ROGUE_EXPANSION)
    // todo - once we have Rogue specific tests, should come up with a good way to make this testable
    return TRUE;
#elif defined(ROGUE_EXPANSION)
    if(Rogue_IsRunActive())
        return gRogueRun.terastallizeEnabled; // cached result
    else
        return CheckBagHasItem(ITEM_TERA_ORB, 1);
#else
    return FALSE;
#endif
}

bool8 IsHealingFlaskEnabled(void)
{
    return CheckBagHasItem(ITEM_HEALING_FLASK, 1);
}

static bool8 IsRareShopActiveInternal()
{
    u16 itemId;

    for(itemId = ITEM_NONE + 1; itemId < ITEMS_COUNT; ++itemId)
    {
        if(ItemId_GetPocket(itemId) == POCKET_STONES)
        {
            if(Rogue_IsItemEnabled(itemId))
                return TRUE;
        }
    }

    return FALSE;
}

static bool8 IsRareShopActive()
{
    if(Rogue_IsRunActive())
        return gRogueRun.rareShopEnabled; // cached result
    else
        return TRUE; // just assume it's active when in hub
}

#if defined(ROGUE_DEBUG)

u16 Debug_MiniMenuHeight(void)
{
    u16 height = 10;
    return height;
}

static u8* AppendNumberField(u8* strPointer, const u8* field, u32 num)
{
    u8 pow = 2;

    if(num >= 1000)
    {
        pow = 9;
    }
    else if(num >= 100)
    {
        pow = 3;
    }

    ConvertUIntToDecimalStringN(gStringVar1, num, STR_CONV_MODE_RIGHT_ALIGN, pow);

    strPointer = StringAppend(strPointer, field);
    return StringAppend(strPointer, gStringVar1);
}

u8* Debug_GetMiniMenuContent(void)
{
    u8* strPointer = &gStringVar4[0];
    *strPointer = EOS;

    if(JOY_NEW(R_BUTTON) && gDebug_CurrentTab != 2)
    {
        ++gDebug_CurrentTab;
    }
    else if(JOY_NEW(L_BUTTON) && gDebug_CurrentTab != 0)
    {
        --gDebug_CurrentTab;
    }

    // Main tab
    //
    if(gDebug_CurrentTab == 0)
    {
        u8 difficultyLevel = Rogue_GetCurrentDifficulty();
        u8 playerLevel = Rogue_CalculatePlayerMonLvl();
        u8 wildLevel = CalculateWildLevel(0);

        strPointer = StringAppend(strPointer, gText_RogueDebug_Header);
        strPointer = AppendNumberField(strPointer, gText_RogueDebug_Save, SaveBlockRogue_GetVersionId());  /* FOUR_SAVE_BLOCKS */
        strPointer = AppendNumberField(strPointer, gText_RogueDebug_Room, gRogueRun.enteredRoomCounter);
        strPointer = AppendNumberField(strPointer, gText_RogueDebug_Difficulty, difficultyLevel);
        strPointer = AppendNumberField(strPointer, gText_RogueDebug_PlayerLvl, playerLevel);
        strPointer = AppendNumberField(strPointer, gText_RogueDebug_WildLvl, wildLevel);
        strPointer = AppendNumberField(strPointer, gText_RogueDebug_WildCount, gDebug_WildOptionCount);
        strPointer = AppendNumberField(strPointer, gText_RogueDebug_ItemCount, gDebug_ItemOptionCount);
        strPointer = AppendNumberField(strPointer, gText_RogueDebug_TrainerCount, gDebug_TrainerOptionCount);
    }
    // Adventure path tab
    //
    else if(gDebug_CurrentTab == 1)
    {
        strPointer = StringAppend(strPointer, gText_RogueDebug_AdvHeader);
        strPointer = AppendNumberField(strPointer, gText_RogueDebug_AdvCount, gRogueAdvPath.roomCount);
        //strPointer = AppendNumberField(strPointer, gText_RogueDebug_X, gRogueAdvPath.currentNodeX);
        //strPointer = AppendNumberField(strPointer, gText_RogueDebug_Y, gRogueAdvPath.currentNodeY);
    }
#ifdef ROGUE_FEATURE_AUTOMATION
    // Automation tab
    //
    else
    {
        u16 i;

        strPointer = StringAppend(strPointer, gText_RogueDebug_Header);

        for(i = 0; i < 8; ++i) // Rogue_AutomationBufferSize()
        {
            strPointer = AppendNumberField(strPointer, gText_RogueDebug_X, Rogue_ReadAutomationBuffer(i));
        }
    }
#else
    // Misc. debug tab
    //
    else
    {

        strPointer = StringAppend(strPointer, gText_RogueDebug_Header);
        strPointer = AppendNumberField(strPointer, gText_RogueDebug_Seed, gSaveBlockWorldPtr->rogueWords.seed[0]);  /* FOUR_SAVE_BLOCKS */
        strPointer = AppendNumberField(strPointer, gText_RogueDebug_Seed, gSaveBlockWorldPtr->rogueWords.seed[1]);
    }
#endif

    return gStringVar4;
}

#endif

bool8 Rogue_ShouldShowMiniMenu(void)
{
    if(RogueDebug_GetConfigToggle(DEBUG_TOGGLE_INFO_PANEL))
        return TRUE;

    if(GetSafariZoneFlag())
        return FALSE;

    return TRUE;
}

u16 Rogue_MiniMenuHeight(void)
{
    u16 height = Rogue_IsRunActive() ? 3 : 1;

#if defined(ROGUE_DEBUG)
    if(RogueDebug_GetConfigToggle(DEBUG_TOGGLE_INFO_PANEL))
        return Debug_MiniMenuHeight();
#endif

    if(GetSafariZoneFlag())
    {
        height = 3;
    }
    else
    {
        if(Rogue_IsActiveCampaignScored())
        {
            ++height;
        }
    }

    return height * 2;
}

extern const u8 gText_StatusRoute[];
extern const u8 gText_StatusBadges[];
extern const u8 gText_StatusScore[];
extern const u8 gText_StatusTimer[];
extern const u8 gText_StatusClock[];
extern const u8 gText_StatusSeasonSpring[];
extern const u8 gText_StatusSeasonSummer[];
extern const u8 gText_StatusSeasonAutumn[];
extern const u8 gText_StatusSeasonWinter[];

u8* Rogue_GetMiniMenuContent(void)
{
    u8* strPointer = &gStringVar4[0];

#if defined(ROGUE_DEBUG)
    if(RogueDebug_GetConfigToggle(DEBUG_TOGGLE_INFO_PANEL))
        return Debug_GetMiniMenuContent();
#endif

    *strPointer = EOS;

    // Season stamp
    switch(RogueToD_GetSeason())
    {
        case SEASON_SPRING:
            strPointer = StringAppend(strPointer, gText_StatusSeasonSpring);
            break;
        case SEASON_SUMMER:
            strPointer = StringAppend(strPointer, gText_StatusSeasonSummer);
            break;
        case SEASON_AUTUMN:
            strPointer = StringAppend(strPointer, gText_StatusSeasonAutumn);
            break;
        case SEASON_WINTER:
            strPointer = StringAppend(strPointer, gText_StatusSeasonWinter);
            break;
    }

    // Clock
    ConvertIntToDecimalStringN(gStringVar1, RogueToD_GetHours(), STR_CONV_MODE_RIGHT_ALIGN, 2);
    ConvertIntToDecimalStringN(gStringVar2, RogueToD_GetMinutes(), STR_CONV_MODE_LEADING_ZEROS, 2);

    StringExpandPlaceholders(gStringVar3, gText_StatusClock);
    strPointer = StringAppend(strPointer, gStringVar3);
    
    if(Rogue_IsRunActive())
    {
        // Run time
        ConvertIntToDecimalStringN(gStringVar1, gSaveBlockPlayerPtr->playTimeHours, STR_CONV_MODE_RIGHT_ALIGN, 3);  /* FOUR_SAVE_BLOCKS */
        ConvertIntToDecimalStringN(gStringVar2, gSaveBlockPlayerPtr->playTimeMinutes, STR_CONV_MODE_LEADING_ZEROS, 2);
        StringExpandPlaceholders(gStringVar3, gText_StatusTimer);
        strPointer = StringAppend(strPointer, gStringVar3);

        // Badges
        ConvertIntToDecimalStringN(gStringVar1, Rogue_GetCurrentDifficulty(), STR_CONV_MODE_RIGHT_ALIGN, 4);
        StringExpandPlaceholders(gStringVar3, gText_StatusBadges);
        strPointer = StringAppend(strPointer, gStringVar3);
    }

    // Score
    if(Rogue_IsActiveCampaignScored())
    {
        ConvertIntToDecimalStringN(gStringVar1, Rogue_GetCampaignScore(), STR_CONV_MODE_RIGHT_ALIGN, 6);

        StringExpandPlaceholders(gStringVar3, gText_StatusScore);
        strPointer = StringAppend(strPointer, gStringVar3);
    }

    *(strPointer - 1) = EOS; // Remove trailing \n
    return gStringVar4;
}

static u16 GetMenuWildEncounterCount()
{
    if(Rogue_IsRideMonSwimming())
        return GetCurrentWaterEncounterCount();

    return GetCurrentWildEncounterCount();
}

static u16 GetMenuWildEncounterSpecies(u8 i)
{
    if(Rogue_IsRideMonSwimming())
        return GetWildWaterEncounter(i);

    return GetWildGrassEncounter(i);
}

void Rogue_CreateMiniMenuExtraGFX(void)
{
    struct RouteMonPreview *preview = &gRogueLocal.encounterPreview;  /* FIELD_PALETTE_LIMITS START_MENU_ICONS */
    u16 count, yOffset;
    u8 i;

    if (preview->count)
        return;

#if defined(ROGUE_DEBUG)
    if (RogueDebug_GetConfigToggle(DEBUG_TOGGLE_INFO_PANEL))
        return;
#endif

    // Kleen | Start can open halfway through a step. Clearing every
    // field effect here used to remove sprites whose callbacks still
    // needed to finish and could release a script waiting for an effect.
    // Keep the field intact. The optional preview uses only free resources.
    if (gRogueAdvPath.currentRoomType != ADVPATH_ROOM_ROUTE && !GetSafariZoneFlag())
        return;

    count = GetMenuWildEncounterCount();  /* START_MENU_ICONS */
    count = min(count, ARRAY_COUNT(preview->spriteIds));
    yOffset = 24 + Rogue_MiniMenuHeight() * 8;
    for (i = 0; i < count; ++i)
    {
        u16 species = GetMenuWildEncounterSpecies(i);
        u8 spriteId;

        if (!GetSetPokedexSpeciesFlag(species, FLAG_GET_SEEN))
            species = SPECIES_NONE;

        // The first displayed icon supplies the colors for all rows,
        // including question marks. One free OBJ palette is sufficient
        // regardless of the number of encounters. If none is available,
        // Start remains usable with no icons and no cleanup to perform.
        if (i == 0 && !TryLoadEncounterIconPalette(species))  /* FIELD_PALETTE_LIMITS START_MENU_ICONS */
            return;

        spriteId = CreateEncounterIcon(species, 14 + (i % 3) * 32, yOffset + (i / 3) * 32);  /* FIELD_PALETTE_LIMITS START_MENU_ICONS */
        if (spriteId >= MAX_SPRITES)
        {
            // The palette succeeded but the sprite or tile allocation
            // failed. Roll it back now only when there are no live icons.
            // A partial grid keeps its colors until the menu closes.
            if (!preview->count)
                FreeEncounterIconPalette();  /* FIELD_PALETTE_LIMITS START_MENU_ICONS */
            break;
        }
        preview->spriteIds[preview->count++] = spriteId;
    }
}

void Rogue_RemoveMiniMenuExtraGFX(void)
{
    struct RouteMonPreview *preview = &gRogueLocal.encounterPreview;

    // Kleen | The player may have changed terrain or the preview may
    // have stopped halfway through the list. Recomputing encounter count
    // or visibility here could destroy another sprite or leak our own.
    // Remove exactly the recorded icons, then free the shared tag once.
    // Draining count makes a second close harmless.
    if (!preview->count)
        return;

    while (preview->count)
        DestroySprite(&gSprites[preview->spriteIds[--preview->count]]);
    FreeEncounterIconPalette();  /* FIELD_PALETTE_LIMITS START_MENU_ICONS */
}

struct StarterSelectionData
{
    u16 species[3];
    bool8 shinyState[3];
    u8 count;
};

static const u8 sStarterTypeTriangles[] = 
{
    TYPE_WATER, TYPE_GRASS, TYPE_FIRE,
    TYPE_BUG, TYPE_ROCK, TYPE_GRASS,
#ifdef ROGUE_EXPANSION
    TYPE_FAIRY, TYPE_STEEL, TYPE_FIGHTING,
#endif

    // dragon, dragon, dragon
    TYPE_ROCK, TYPE_GRASS, TYPE_FIRE,
    TYPE_DARK, TYPE_FIGHTING, TYPE_PSYCHIC,

    TYPE_PSYCHIC, TYPE_BUG, TYPE_POISON,
    // ghost, ghost, ghost
    TYPE_ICE, TYPE_FIGHTING, TYPE_FLYING,

    TYPE_ELECTRIC, TYPE_GROUND, TYPE_WATER,
    TYPE_GRASS, TYPE_ICE, TYPE_ROCK,
    TYPE_POISON, TYPE_GROUND, TYPE_GRASS,

    TYPE_FIRE, TYPE_GROUND, TYPE_ICE,
    TYPE_ROCK, TYPE_FIGHTING, TYPE_PSYCHIC,
    TYPE_FIGHTING, TYPE_FLYING, TYPE_ROCK,

    TYPE_GROUND, TYPE_ICE, TYPE_STEEL,
    TYPE_FLYING, TYPE_ROCK, TYPE_GRASS,
    TYPE_STEEL, TYPE_FIRE, TYPE_ROCK
};

static struct StarterSelectionData SelectStarterMons(bool8 isSeeded)
{
    struct StarterSelectionData starters;
    u8 i;
    bool8 isValidTriangle = FALSE;
    u16 typeTriangleOffset = (isSeeded ? RogueRandom() : Random());

    while(!isValidTriangle)
    {
        u16 triangleCount = ARRAY_COUNT(sStarterTypeTriangles) / 3;

        typeTriangleOffset = (typeTriangleOffset + 1) % triangleCount;
        isValidTriangle = TRUE;

        for(i = 0; i < 3; ++i)
        {
            u32 typeFlags = MON_TYPE_VAL_TO_FLAGS(sStarterTypeTriangles[typeTriangleOffset * 3 + i]);
            RogueMonQuery_Begin();

            RogueMonQuery_IsSpeciesActive();
            RogueMonQuery_IsBaseSpeciesInCurrentDex(QUERY_FUNC_INCLUDE);
            RogueMonQuery_EvosContainType(QUERY_FUNC_INCLUDE, typeFlags);
            RogueMonQuery_IsLegendary(QUERY_FUNC_EXCLUDE);

            RogueMonQuery_TransformIntoEggSpecies();
            RogueMonQuery_TransformIntoEvos(2, FALSE, FALSE); // to force mons to fit gen settings
            RogueMonQuery_AnyActiveEvos(QUERY_FUNC_INCLUDE);

            RogueMonQuery_IsOfType(QUERY_FUNC_INCLUDE, typeFlags);

            // Exclude other types in triangle
            typeFlags = 0;
            if(i != 0)
                typeFlags |= MON_TYPE_VAL_TO_FLAGS(sStarterTypeTriangles[typeTriangleOffset * 3 + 0]);
            if(i != 1)
                typeFlags |= MON_TYPE_VAL_TO_FLAGS(sStarterTypeTriangles[typeTriangleOffset * 3 + 1]);
            if(i != 2)
                typeFlags |= MON_TYPE_VAL_TO_FLAGS(sStarterTypeTriangles[typeTriangleOffset * 3 + 2]);

            RogueMonQuery_IsOfType(QUERY_FUNC_EXCLUDE, typeFlags);

            RogueWeightQuery_Begin();
            {
                RogueWeightQuery_FillWeights(1);

                // No valid starter for this type so exit this triangle here
                if(!RogueWeightQuery_HasAnyWeights())
                {
                    RogueWeightQuery_End();
                    RogueMonQuery_End();

                    isValidTriangle = FALSE;
                    break;
                }

                starters.species[i] = RogueWeightQuery_SelectRandomFromWeights(isSeeded ? RogueRandom() : Random());
                starters.shinyState[i] = Rogue_RollShinyState(SHINY_ROLL_DYNAMIC);
            }
            RogueWeightQuery_End();

            RogueMonQuery_End();
        }
    }

    return starters;
}

void Rogue_RandomiseStarters()
{
    struct StarterSelectionData starters = SelectStarterMons(FALSE);
    VarSet(VAR_ROGUE_STARTER0, starters.species[0]);
    VarSet(VAR_ROGUE_STARTER1, starters.species[1]);
    VarSet(VAR_ROGUE_STARTER2, starters.species[2]);
}

static void UNUSED ClearPokemonHeldItems(void)
{
    struct BoxPokemon* boxMon;
    u16 boxId, boxPosition;
    u16 itemId = ITEM_NONE;

    for (boxId = 0; boxId < TOTAL_BOXES_COUNT; boxId++)
    {
        for (boxPosition = 0; boxPosition < IN_BOX_COUNT; boxPosition++)
        {
            boxMon = GetBoxedMonPtr(boxId, boxPosition);

            if(GetBoxMonData(boxMon, MON_DATA_SPECIES, NULL) != SPECIES_NONE)  /* MON_DATA_ACCESS */
                SetBoxMonData(boxMon, MON_DATA_HELD_ITEM, &itemId);
        }
    }

    for(boxId = 0; boxId < gPlayerPartyCount; ++boxId)
    {
        if(GetMonData(&gPlayerParty[boxId], MON_DATA_SPECIES, NULL) != SPECIES_NONE)
                SetMonData(&gPlayerParty[boxId], MON_DATA_HELD_ITEM, &itemId);
    }
}

void Rogue_ResetConfigHubSettings(void)
{
    // TODO - Replace this??

    // Seed settings
    FlagClear(FLAG_SET_SEED_ENABLED);
    FlagSet(FLAG_SET_SEED_ITEMS);
    FlagSet(FLAG_SET_SEED_TRAINERS);
    FlagSet(FLAG_SET_SEED_BOSSES);
    FlagSet(FLAG_SET_SEED_WILDMONS);
    
    // Expansion Room settings
    VarSet(VAR_ROGUE_ENABLED_GEN_LIMIT, 3);
    VarSet(VAR_ROGUE_REGION_DEX_LIMIT, 0);
}

static void ChooseRandomPokeballReward()
{
    if(VarGet(VAR_ROGUE_FREE_POKE_BALL) == ITEM_NONE)
    {
        RogueItemQuery_Begin();

        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_POKE_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_GREAT_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_ULTRA_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_PREMIER_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_LUXURY_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_TIMER_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_REPEAT_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_NEST_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_DIVE_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_NET_BALL);

#ifdef ROGUE_EXPANSION
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_HEAL_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_DUSK_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_QUICK_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_LEVEL_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_LURE_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_MOON_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_FRIEND_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_LOVE_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_FAST_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_HEAVY_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_DREAM_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_BEAST_BALL);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_CHERISH_BALL);
#endif

        VarSet(VAR_ROGUE_FREE_POKE_BALL, RogueMiscQuery_SelectRandomElement(Random()));

        RogueItemQuery_End();
    }
}

void Rogue_OnNewGame(void)
{
    SaveBlockRogue_ClearData();  /* FOUR_SAVE_BLOCKS */

    gSaveBlockWorldPtr->bagSortMode = ITEM_SORT_MODE_TYPE;
    gSaveBlockWorldPtr->bagCapacityUpgrades = 0;

    RoguePlayer_SetNewGameOutfit();
    RogueQuest_OnNewGame();

    StringCopy(gSaveBlockPlayerPtr->playerName, gText_TrainerName_Default);
    StringCopy(gSaveBlockPlayerPtr->pokemonHubName, gText_ExpandedPlaceholder_PokemonHub);
    memset(&gRogueRun.completedBadges[0], TYPE_NONE, sizeof(gRogueRun.completedBadges));
    
    SetMoney(&gSaveBlockWorldPtr->money, 0);
    memset(&gRogueLocal, 0, sizeof(gRogueLocal));

    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    FlagClear(FLAG_ROGUE_IS_VICTORY_LAP);
    FlagClear(FLAG_ROGUE_WILD_SAFARI);
    FlagClear(FLAG_ROGUE_LVL_TUTORIAL);
    FlagSet(FLAG_ROGUE_HIDE_WORKBENCHES);

    FlagClear(FLAG_ROGUE_PRE_RELEASE_COMPAT_WARNING);

#ifdef ROGUE_EXPANSION
    FlagSet(FLAG_ROGUE_EXPANSION_ACTIVE);
#else
    FlagClear(FLAG_ROGUE_EXPANSION_ACTIVE);
#endif

    VarSet(VAR_ROGUE_DESIRED_CAMPAIGN, ROGUE_CAMPAIGN_NONE);

    Rogue_ResetSettingsToDefaults();
    Rogue_ResetConfigHubSettings();
    ChooseRandomPokeballReward();

    VarSet(VAR_ROGUE_DIFFICULTY, 0);
    VarSet(VAR_ROGUE_FURTHEST_DIFFICULTY, 0);
    VarSet(VAR_ROGUE_CURRENT_ROOM_IDX, 0);
    VarSet(VAR_ROGUE_ADVENTURE_MONEY, 0);
    VarSet(VAR_ROGUE_DESIRED_WEATHER, WEATHER_NONE);

    VarSet(VAR_ROGUE_REGION_DEX_LIMIT, 0);
    VarSet(VAR_ROGUE_DESIRED_CAMPAIGN, ROGUE_CAMPAIGN_NONE);

    FlagSet(FLAG_SYS_B_DASH);
    EnableNationalPokedex();

    RogueToD_SetTime(60 * 10);
    RogueHub_UpdateWeatherState();

    SetLastHealLocationWarp(HEAL_LOCATION_ROGUE_HUB);

    ClearBerryTrees();

    // Plant default berries (these are the free gifts you get)
    PlantBerryTree(BERRY_TREE_HUB_11, ItemIdToBerryType(ITEM_ORAN_BERRY), BERRY_STAGE_BERRIES, FALSE);
    PlantBerryTree(BERRY_TREE_HUB_12, ItemIdToBerryType(ITEM_RAWST_BERRY), BERRY_STAGE_BERRIES, FALSE);
    PlantBerryTree(BERRY_TREE_HUB_13, ItemIdToBerryType(ITEM_CHERI_BERRY), BERRY_STAGE_BERRIES, FALSE);
    PlantBerryTree(BERRY_TREE_HUB_14, ItemIdToBerryType(ITEM_CHESTO_BERRY), BERRY_STAGE_BERRIES, FALSE);
    PlantBerryTree(BERRY_TREE_HUB_15, ItemIdToBerryType(ITEM_PECHA_BERRY), BERRY_STAGE_BERRIES, FALSE);

    Rogue_ResetCampaignAfter(0);
    RogueHub_ClearProgress();

#ifdef ROGUE_DEBUG
    FlagClear(FLAG_ROGUE_DEBUG_DISABLED);
#else
    FlagSet(FLAG_ROGUE_DEBUG_DISABLED);
#endif

    memset(gRogueProgressPtr->safariMons, 0, sizeof(gRogueProgressPtr->safariMons));  /* SAFARI_RETENTION FOUR_SAVE_BLOCKS */
    memset(gRogueProgressPtr->dynamicUniquePokemon, 0, sizeof(gRogueProgressPtr->dynamicUniquePokemon));
    memset(gRogueProgressPtr->daycarePokemon, 0, sizeof(gRogueProgressPtr->daycarePokemon));  /* DAYCARE_EXCHANGE FOUR_SAVE_BLOCKS */
    memset(gRogueProgressPtr->adventureReplay, 0, sizeof(gRogueProgressPtr->adventureReplay));
    memset(gRogueProgressPtr->monMasteryFlags, 0, sizeof(gRogueProgressPtr->monMasteryFlags));  /* MASTERY_REWARDS FOUR_SAVE_BLOCKS */

    Rogue_ClearPopupQueue();
}

void Rogue_GameClear(void)
{
    SetContinueGameWarpToHealLocation(HEAL_LOCATION_ROGUE_HUB);
}

void Rogue_SetDefaultOptions(void)
{
#ifdef ROGUE_DEBUG
    gSaveBlockPlayerPtr->optionsTextSpeed = OPTIONS_TEXT_SPEED_FAST;
#else
    gSaveBlockPlayerPtr->optionsTextSpeed = OPTIONS_TEXT_SPEED_MID;
#endif
    //gSaveBlockPlayerPtr->optionsSound = OPTIONS_SOUND_MONO;
    //gSaveBlockPlayerPtr->optionsBattleSceneOff = FALSE;
    //gSaveBlockPlayerPtr->regionMapZoom = FALSE;
}

extern const u8 Rogue_QuickSaveLoad[];
extern const u8 Rogue_QuickSaveVersionWarning[];
extern const u8 Rogue_QuickSaveVersionUpdate[];
extern const u8 Rogue_ForceNicknameMon[];
extern const u8 Rogue_AskNicknameMon[];
extern const u8 Rogue_Encounter_RestStop_RandomMan[];
extern const u8 Rogue_EventScript_AttemptSnagBattle[];
extern const u8 Rogue_Ridemon_PlayerIsTrapped[];

void Rogue_NotifySaveVersionUpdated(u16 fromNumber, u16 toNumber)
{
    u32 i;

    if(Rogue_IsRunActive())
        gRogueLocal.hasSaveWarningPending = TRUE;
    else
        gRogueLocal.hasVersionUpdateMsgPending = TRUE;

    // Clear saved adventures
    for(i = 0; i < ARRAY_COUNT(gRogueProgressPtr->adventureReplay); ++i)  /* FOUR_SAVE_BLOCKS */
        gRogueProgressPtr->adventureReplay[i].isValid = FALSE;

    FlagClear(FLAG_ROGUE_ADVENTURE_REPLAY_ACTIVE);
    
    // TODO - Hook up warnings here??
    //if(IsPreReleaseCompatVersion(gSaveBlockWorldPtr->rogueCompatVersion))
    //    FlagSet(FLAG_ROGUE_PRE_RELEASE_COMPAT_WARNING);
}

void Rogue_NotifySaveLoaded(void)
{
    RogueQuest_OnLoadGame();
    FollowMon_RecountActiveObjects();

    gRogueLocal.hasQuickLoadPending = FALSE;

    if(Rogue_IsRunActive() && !FlagGet(FLAG_ROGUE_RUN_COMPLETED))
    {
        gRogueLocal.hasQuickLoadPending = TRUE;
    }

    RogueQuest_OnTrigger(QUEST_TRIGGER_MISC_UPDATE);
}

bool8 Rogue_IsObjectEventExcludedFromSave(struct ObjectEvent* objectEvent)
{
    // Don't save MP objects
    if(objectEvent->localId >= OBJ_EVENT_ID_MULTIPLAYER_FIRST && objectEvent->localId <= OBJ_EVENT_ID_MULTIPLAYER_LAST)
        return TRUE;

    // We probably don't need this, as the template should still be setup in the same order they're saved in so this should be fine
    //if(RogueHub_IsPlayerBaseLayout(gMapHeader.mapLayoutId))
    //{
    //    // To avoid scripts being setup incorrectly, always reload the props dynamically
    //    if(objectEvent->localId != OBJ_EVENT_ID_PLAYER && objectEvent->localId != OBJ_EVENT_ID_FOLLOWER)
    //        return TRUE;
    //}

    return FALSE;
}

void Rogue_OnSecondPassed(void)
{

}

void Rogue_OnMinutePassed(void)
{
    RogueGift_CountDownDynamicCustomMons();  /* DYNAMIC_MON_POOLS UNIQUE_RARITY_ROLLS UNIQUE_IDENTITY */
}

void Rogue_OnHourPassed(void)
{

}

void ForceRunRidemonTrappedCheck()
{
    gRogueLocal.hasPendingRidemonTrappedCheck = TRUE;
}

bool8 Rogue_OnProcessPlayerFieldInput(void)
{
    if(gRogueLocal.hasSaveWarningPending)
    {
        gRogueLocal.hasSaveWarningPending = FALSE;
        ScriptContext_SetupScript(Rogue_QuickSaveVersionWarning);
        return TRUE;
    }
    else if(gRogueLocal.hasVersionUpdateMsgPending)
    {
        gRogueLocal.hasVersionUpdateMsgPending = FALSE;
        ScriptContext_SetupScript(Rogue_QuickSaveVersionUpdate);
        return TRUE;
    }
    else if(gRogueLocal.hasNicknameMonMsgPending)
    {
        gRogueLocal.hasNicknameMonMsgPending = FALSE;
        if(Rogue_ShouldSkipAssignNicknameYesNoMessage())
            ScriptContext_SetupScript(Rogue_ForceNicknameMon);
        else
            ScriptContext_SetupScript(Rogue_AskNicknameMon);
        return TRUE;
    }
    else if(!RogueDebug_GetConfigToggle(DEBUG_TOGGLE_ALLOW_SAVE_SCUM) && gRogueLocal.hasQuickLoadPending)
    {
        gRogueLocal.hasQuickLoadPending = FALSE;

        VarSet(VAR_0x8004, gRogueRun.isQuickSaveValid);
        gRogueRun.isQuickSaveValid = FALSE;

        ScriptContext_SetupScript(Rogue_QuickSaveLoad);
        return TRUE;
    }
    else if(gRogueLocal.hasPendingSnagBattle)
    {
        gRogueLocal.hasPendingSnagBattle = FALSE;
        gSpecialVar_0x800A = RogueRandom() % gEnemyPartyCount;
        gSpecialVar_0x800B = GetMonData(&gEnemyParty[gSpecialVar_0x800A], MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS */
        StringCopy_Nickname(gStringVar1, RoguePokedex_GetSpeciesName(gSpecialVar_0x800B));
        ScriptContext_SetupScript(Rogue_EventScript_AttemptSnagBattle);
        return TRUE;
    }
    else if(gRogueLocal.hasPendingRidemonTrappedCheck && !Rogue_IsRideMonFlying()) // wait until we've landed to run the script
    {
        gRogueLocal.hasPendingRidemonTrappedCheck = FALSE;

        if(Rogue_ShouldRunRidemonTrappedScript())
        {
            ScriptContext_SetupScript(Rogue_Ridemon_PlayerIsTrapped);
            return TRUE;
        }

        return FALSE;
    }
    else if(RogueMP_IsActive() && RogueMP_TryExecuteScripts())
    {
        // Do nothing here, as we expect any update to be done above
        return TRUE;
    }
    else if(FollowMon_ProcessMonInteraction() == TRUE)
    {
        return TRUE;
    }
    else if(Rogue_HandleRideMonInput() == TRUE)  /* MOUNT_CONTROLS */
    {
        return TRUE;
    }

    return FALSE;
}

#ifdef ROGUE_FEATURE_HOT_TRACKING
static hot_track_dat HotTrackingRtcToCounter(struct SiiRtcInfo* rtc)
{
    return RtcGetDayCount(rtc) * 24 * 60 * 60 +
           ConvertBcdToBinary(rtc->hour) * 60 * 60 + 
           ConvertBcdToBinary(rtc->minute) * 60 + 
           ConvertBcdToBinary(rtc->second);
}

static hot_track_dat HotTrackingLocalRtcToCounter(void)
{
    struct SiiRtcInfo localRtc;
    RtcGetRawInfo(&localRtc);

    return HotTrackingRtcToCounter(&localRtc);
}
#endif

static void ResetHotTracking()
{
#ifdef ROGUE_FEATURE_HOT_TRACKING
    gRogueHotTracking.initSeed = HotTrackingLocalRtcToCounter();
    gRogueHotTracking.rollingSeed = gRogueHotTracking.initSeed;
    gRogueHotTracking.triggerCount = 0;
    gRogueHotTracking.triggerMin = (hot_track_dat)-1;
    gRogueHotTracking.triggerMax = 0;
    gRogueHotTracking.triggerAccumulation = 0;

    DebugPrintf("HotTracking init:%d roll:%d", gRogueHotTracking.initSeed, gRogueHotTracking.rollingSeed);
#endif
}

static void UpdateHotTracking()
{
#ifdef ROGUE_FEATURE_HOT_TRACKING
    hot_track_dat localCounter = HotTrackingLocalRtcToCounter();
    hot_track_dat rollingCounter = localCounter - gRogueHotTracking.rollingSeed;
    DEBUG_CODE(hot_track_dat seedCounter = localCounter - gRogueHotTracking.initSeed);

    if(rollingCounter > 1)
    {
        gRogueHotTracking.initSeed = localCounter;
        gRogueHotTracking.rollingSeed = localCounter;
        
        ++gRogueHotTracking.triggerCount;
        gRogueHotTracking.triggerMin = min(gRogueHotTracking.triggerMin, rollingCounter);
        gRogueHotTracking.triggerMax = max(gRogueHotTracking.triggerMax, rollingCounter);
        gRogueHotTracking.triggerAccumulation += rollingCounter;

        DebugPrintf("HotTracking trigger:%d roll:%d trigger:%d", seedCounter, rollingCounter, gRogueHotTracking.triggerCount);
    }
    else
    {
        gRogueHotTracking.rollingSeed = localCounter;
    }
#endif
}

void Rogue_MainInit(void)
{
    u32 i;

    for(i = 0; i < OBJ_EVENT_ID_MULTIPLAYER_COUNT; ++i)
        gRogueLocal.cachedObjIds[i] = OBJECT_EVENTS_COUNT;

    ResetHotTracking();

    FollowMon_ClearCachedPartnerSpecies();

    RogueQuery_Init();
    Rogue_RideMonInit();
    Rogue_AssistantInit();

#ifdef ROGUE_FEATURE_AUTOMATION
    Rogue_AutomationInit();
#endif

    RogueDebug_MainInit();
}

void Rogue_MainEarlyCB(void)
{
    // Want to process before overworld update
    Rogue_AssistantMainCB();
}

void Rogue_MainLateCB(void)
{
    //Additional 3rd maincallback which is always called

    if(Rogue_GetActiveCampaign() != ROGUE_CAMPAIGN_NONE)
    {
        UpdateHotTracking();
    }

#ifdef ROGUE_FEATURE_AUTOMATION
    Rogue_AutomationCallback();
#endif
    RogueDebug_MainCB();
}

void Rogue_OverworldCB(u16 newKeys, u16 heldKeys, bool8 inputActive)
{
    if(inputActive)
    {
        if(!(gPlayerAvatar.flags & (PLAYER_AVATAR_FLAG_MACH_BIKE | PLAYER_AVATAR_FLAG_ACRO_BIKE | PLAYER_AVATAR_FLAG_SURFING | PLAYER_AVATAR_FLAG_UNDERWATER | PLAYER_AVATAR_FLAG_CONTROLLABLE)))
        {
            // Update running toggle
            if(gSaveBlockPlayerPtr->optionsAutoRunToggle && (newKeys & B_BUTTON) != 0)  /* FOUR_SAVE_BLOCKS */
            {
                gRogueLocal.runningToggleActive = !gRogueLocal.runningToggleActive;
            }
        }
    }
    
    START_TIMER(ROGUE_ASSISTANT_CALLBACK);
    Rogue_AssistantOverworldCB();
    STOP_TIMER(ROGUE_ASSISTANT_CALLBACK);
}

void Rogue_OnReturnToField()
{
    if(!Rogue_IsRunActive())
    {
        RogueHub_ReloadObjectsAndTiles();
    }
}

bool8 Rogue_IsCollisionExempt(struct ObjectEvent* obstacle, struct ObjectEvent* collider)
{
    if(Rogue_RideMonIsCollisionExempt(obstacle, collider))
        return TRUE;

    if(FollowMon_IsCollisionExempt(obstacle, collider))
        return TRUE;

    if (obstacle->localId >= OBJ_EVENT_ID_MULTIPLAYER_FIRST && obstacle->localId <= OBJ_EVENT_ID_MULTIPLAYER_LAST)
    {
        // Don't collide in the map screen
        if(RogueAdv_IsViewingPath()) //Rogue_IsRunActive())
            return TRUE;
    }

    return FALSE;
}

bool8 Rogue_IsRunningToggledOn()
{
    return gRogueLocal.runningToggleActive;
}

void Rogue_OnSpawnObjectEvent(struct ObjectEvent *objectEvent, u8 objectEventId)
{
    if(FollowMon_IsMonObject(objectEvent, TRUE))
    {
        FollowMon_OnObjectEventSpawned(objectEvent);
    }

    if (objectEvent->localId >= OBJ_EVENT_ID_MULTIPLAYER_FIRST && objectEvent->localId <= OBJ_EVENT_ID_MULTIPLAYER_LAST)
    {
        gRogueLocal.cachedObjIds[objectEvent->localId - OBJ_EVENT_ID_MULTIPLAYER_FIRST] = objectEventId;
    }
}

void Rogue_OnRemoveObjectEvent(struct ObjectEvent *objectEvent)
{
    if(FollowMon_IsMonObject(objectEvent, TRUE))
    {
        FollowMon_OnObjectEventRemoved(objectEvent);
    }
    
    if (objectEvent->localId >= OBJ_EVENT_ID_MULTIPLAYER_FIRST && objectEvent->localId <= OBJ_EVENT_ID_MULTIPLAYER_LAST)
    {
        gRogueLocal.cachedObjIds[objectEvent->localId - OBJ_EVENT_ID_MULTIPLAYER_FIRST] = OBJECT_EVENTS_COUNT;
    }
}

void Rogue_OnMovementType_Player(struct Sprite *sprite)
{
    //Rogue_UpdateRideMons();
}

void Rogue_OnObjectEventMovement(u8 objectEventId)
{
    Rogue_HandleRideMonMovementIfNeeded(objectEventId);
}

void Rogue_OnResumeMap()
{
}

void Rogue_OnObjectEventsInit()
{
    u32 i;

    gRogueLocal.hasPendingRidemonTrappedCheck = TRUE;
    SetupFollowParterMonObjectEvent();

    // Clear
    for(i = 0; i < OBJ_EVENT_ID_MULTIPLAYER_COUNT; ++i)
        gRogueLocal.cachedObjIds[i] = OBJECT_EVENTS_COUNT;

    // Repopulate with existing object events
    for(i = 0; i < OBJECT_EVENTS_COUNT; ++i)
    {
        if(gObjectEvents[i].active && gObjectEvents[i].localId >= OBJ_EVENT_ID_MULTIPLAYER_FIRST && gObjectEvents[i].localId <= OBJ_EVENT_ID_MULTIPLAYER_LAST)
            gRogueLocal.cachedObjIds[gObjectEvents[i].localId - OBJ_EVENT_ID_MULTIPLAYER_FIRST] = i;
    }
}

void Rogue_OnResetAllSprites()
{
    Rogue_OnResetRideMonSprites();
}

bool8 Rogue_TryGetCachedObjectEventId(u32 localId, u8* eventObjectId)
{
    if (localId >= OBJ_EVENT_ID_MULTIPLAYER_FIRST && localId <= OBJ_EVENT_ID_MULTIPLAYER_LAST)
    {
        *eventObjectId = gRogueLocal.cachedObjIds[localId - OBJ_EVENT_ID_MULTIPLAYER_FIRST];
        return TRUE;
    }

    *eventObjectId = OBJECT_EVENTS_COUNT;
    return FALSE;
}

void Rogue_GetHotTrackingData(u16* count, u16* average, u16* min, u16* max)
{
#ifdef ROGUE_FEATURE_HOT_TRACKING
    *count = gRogueHotTracking.triggerCount;
    *average = gRogueHotTracking.triggerAccumulation / gRogueHotTracking.triggerCount;
    *min = gRogueHotTracking.triggerMin;
    *max = gRogueHotTracking.triggerMax;
#else
    *count = 0;
    *average = 0;
    *min = 0;
    *max = 0;
#endif
}


void Rogue_OnLoadMap(void)
{
    if(GetSafariZoneFlag())
    {
        // Reset preview data
        gRogueLocal.encounterPreview.count = 0;  /* FIELD_PALETTE_LIMITS START_MENU_ICONS */
        Rogue_ClearPopupQueue();

        RandomiseSafariWildEncounters();
        //Rogue_PushPopup(POPUP_MSG_SAFARI_ENCOUNTERS, 0);
    }
    else if(!Rogue_IsRunActive())
    {
        // Apply metatiles for the map we're in
        RogueHub_UpdateWarpStates();
        RogueHub_ApplyMapMetatiles();
    }
    else if (gMapHeader.mapLayoutId == LAYOUT_ROGUE_ENCOUNTER_HONEY_TREE
          && RepairEmptyHoneyTreeGrass())
    {
        // Kleen | A quick save made on the old build can already have an
        // empty table. Only announce newly restored grass on this path.
        NotifyTrackedEncounters(SPECIES_NONE);
    }
}

bool8 Rogue_ShouldSkipReloadMapTileView()
{
    if(!Rogue_IsRunActive())
    {
        // If actually updated tiles only?
        return TRUE;
    }

    return FALSE;
}

u16 GetStartDifficulty(void)
{
    u16 skipToDifficulty = 0;

    if(RogueDebug_GetConfigRange(DEBUG_RANGE_START_DIFFICULTY) != 0)
    {
        skipToDifficulty = RogueDebug_GetConfigRange(DEBUG_RANGE_START_DIFFICULTY);
    }

    return skipToDifficulty;
}

static bool8 HasAnyActiveEvos(u16 species)
{
    u8 i;
    struct Evolution evo;
    u8 evoCount = Rogue_GetMaxEvolutionCount(species);

    for(i = 0; i < evoCount; ++i)
    {
        Rogue_ModifyEvolution(species, i, &evo);

        if(evo.targetSpecies != SPECIES_NONE)
        {
            return TRUE;
        }
    }

    return FALSE;
}

static void GiveMonPartnerRibbon(void)
{
    u8 i;
    u16 species;
    bool8 ribbonSet = TRUE;

    for(i = 0; i < PARTY_SIZE; ++i)
    {
        species = GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS */
        if(species != SPECIES_NONE)
        {
            SetMonData(&gPlayerParty[i], MON_DATA_TEMP_PARTNER_RIBBON, &ribbonSet);

            if(Rogue_GetMaxEvolutionCount(species) != 0 && !HasAnyActiveEvos(species))
                Rogue_PushPopup_UnableToEvolve(i);
        }
    }
}

bool8 Rogue_IsPartnerMonInTeam(void)
{
    u8 i;

    for(i = 0; i < PARTY_SIZE; ++i)
    {
        if(GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL) != SPECIES_NONE && GetMonData(&gPlayerParty[i], MON_DATA_HP, NULL) != 0)
        {
            if(GetMonData(&gPlayerParty[i], MON_DATA_TEMP_PARTNER_RIBBON, NULL))
                return TRUE;
        }
    }

    return FALSE;
}

static u16 CalculateRewardLvlMonCount()
{
    u8 i;
    u16 validCount = 0;

    for(i = 0; i < gPlayerPartyCount; ++i)
    {
        if(gPlayerParty[i].box.species && !gPlayerParty[i].box.isEgg && gPlayerParty[i].level < MAX_LEVEL)  /* DAYCARE_REWARDS */
        {
            ++validCount;
        }
    }

    return validCount;
}

// The hub restores its own daycare before paying out. Work directly  [DAYCARE_EXCHANGE DAYCARE_REWARDS HUB_PARTNER_RETURN]
// on each unlocked box so gaps cannot stop the scan and the enemy
// party is never used as scratch storage.
static void RewardDaycareLevels(u32 levels)  /* DAYCARE_EXCHANGE DAYCARE_REWARDS */
{
    if (!levels)
        return;

    if (!RogueHub_HasUpgrade(HUB_UPGRADE_DAY_CARE_EXP_SHARE2))
    {
        if (RogueHub_HasUpgrade(HUB_UPGRADE_DAY_CARE_EXP_SHARE1))
            levels = max(1, levels / 2);
        else if (RogueHub_HasUpgrade(HUB_UPGRADE_DAY_CARE_EXP_SHARE0))
            levels = max(1, levels / 4);
        else
            return;
    }

    u8 slots = Rogue_GetCurrentDaycareSlotCount();  /* DAYCARE_EXCHANGE DAYCARE_REWARDS */
    for (u8 i = 0; i < slots; ++i)
    {
        struct BoxPokemon *box = Rogue_GetDaycareBoxMon(i);  /* DAYCARE_EXCHANGE DAYCARE_REWARDS MON_DATA_ACCESS */
        if (!box->species || box->isEgg)
            continue;
        u8 level = GetLevelFromBoxMonExp(box);
        if (level < MAX_LEVEL)
        {
            // Post-run rewards are whole levels. Leave friendship, PP,
            // innate, identity and the safari eligibility flag untouched.
            u32 exp = Rogue_ModifyExperienceTables(gRogueSpeciesInfo[box->species].growthRate,
                                                   min(MAX_LEVEL, level + levels));
            SetBoxMonData(box, MON_DATA_EXP, &exp);  /* DAYCARE_EXCHANGE DAYCARE_REWARDS MON_DATA_ACCESS */
        }
    }
}

u16 Rogue_PostRunRewardLvls(void)  /* DAYCARE_REWARDS */
{
    u16 eligible = CalculateRewardLvlMonCount();
    // The full partner rate is also the daycare basis when every partner
    // is capped. Only the party message should be suppressed in that case.
    u32 levels = (eligible > 1 ? 1u : 2u) * (Rogue_GetCurrentDifficulty() + gRogueRun.victoryLapTotalWins);
    RewardDaycareLevels(levels);  /* DAYCARE_EXCHANGE DAYCARE_REWARDS */
    if (!eligible || !levels)
        return 0;

    // Victory Lap totals can produce more than 255 reward levels. Stop
    // at the actual cap so the loop cannot wrap or award phantom levels.
    for (u8 i = 0; i < gPlayerPartyCount; ++i)
    {
        struct Pokemon *mon = &gPlayerParty[i];
        if (!mon->box.species || mon->box.isEgg)
            continue;

        for (u32 j = 0; j < levels && mon->level < MAX_LEVEL; ++j)  /* DAYCARE_REWARDS */
        {
            u32 exp = Rogue_ModifyExperienceTables(gRogueSpeciesInfo[mon->box.species].growthRate, mon->level + 1);
            SetMonData(mon, MON_DATA_EXP, &exp);  /* DAYCARE_EXCHANGE DAYCARE_REWARDS MON_DATA_ACCESS */
            CalculateMonStats(mon);
            AdjustFriendship(mon, FRIENDSHIP_EVENT_GROW_LEVEL);
        }
    }

    return min(MAX_LEVEL - 1, levels);
}

u16 Rogue_PostRunRewardMoney()
{
    u16 amount = 0;

    if(gRogueRun.enteredRoomCounter > 1)
    {
        u16 i = gRogueRun.victoryLapTotalWins + gRogueRun.enteredRoomCounter - 1;

        switch (Rogue_GetDifficultyRewardLevel())
        {
        case DIFFICULTY_LEVEL_EASY:
            amount = i * 200;
            break;

        case DIFFICULTY_LEVEL_AVERAGE:
            amount = i * 250;
            break;

        case DIFFICULTY_LEVEL_HARD:
            amount = i * 300;
            break;
        
        case DIFFICULTY_LEVEL_BRUTAL:
            amount = i * 350;
            break;
        }
    }

    AddMoney(&gSaveBlockWorldPtr->money, amount);  /* FOUR_SAVE_BLOCKS */
    return amount;
}

static struct Pokemon* GetLabMon(u8 slot)
{
    AGB_ASSERT(slot < LAB_MON_COUNT);
    return &gRogueRun.labParty[slot];
}

static void ResetFaintedLabMonAtSlot(u16 slot)
{
    u16 species;

    struct Pokemon* mon = GetLabMon(slot);

    species = VarGet(VAR_ROGUE_STARTER0 + slot);

    if(species == VarGet(VAR_STARTER_SWAP_SPECIES))
    {
        species = SPECIES_SUNKERN;
    }

    CreateMonWithNature(mon, species, STARTER_MON_LEVEL, USE_RANDOM_IVS, Random() % NUM_NATURES);
}

static void InitialiseFaintedLabMons(void)
{
    u16 i;
    for(i = 0; i < LAB_MON_COUNT; ++i)
    {
        ResetFaintedLabMonAtSlot(i);
    }
}

static u16 GetActiveWeakLegendary(bool8* fromDaycare)
{
    u16 i;
    *fromDaycare = FALSE;

    for(i = 0; i < gPlayerPartyCount; ++i)
    {
        u16 species = GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS */
        if(species != SPECIES_NONE && RoguePokedex_IsSpeciesLegendary(species))
        {
            return species;
        }
    }

    for(i = 0; i < Rogue_GetCurrentDaycareSlotCount(); ++i)
    {
        u16 species = GetBoxMonData(Rogue_GetDaycareBoxMon(i), MON_DATA_SPECIES, NULL);  /* DAYCARE_EXCHANGE MON_DATA_ACCESS */
        if(species != SPECIES_NONE && RoguePokedex_IsSpeciesLegendary(species))
        {
            *fromDaycare = TRUE;
            return species;
        }
    }

    return SPECIES_NONE;
}

static u16 GetActiveStrongLegendary(bool8* fromDaycare)
{
    u16 i;
    *fromDaycare = FALSE;

    for(i = 0; i < gPlayerPartyCount; ++i)
    {
        u16 species = GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL);
        
        if(species != SPECIES_NONE && RoguePokedex_IsSpeciesLegendary(species))
        {
            if(Rogue_CheckMonFlags(species, MON_FLAG_STRONG_WILD))
            {
                return species;
            }
        }
    }

    for(i = 0; i < Rogue_GetCurrentDaycareSlotCount(); ++i)
    {
        u16 species = GetBoxMonData(Rogue_GetDaycareBoxMon(i), MON_DATA_SPECIES, NULL);  /* DAYCARE_EXCHANGE MON_DATA_ACCESS */
        if(species != SPECIES_NONE && RoguePokedex_IsSpeciesLegendary(species))
        {
            if(Rogue_CheckMonFlags(species, MON_FLAG_STRONG_WILD))
            {
                *fromDaycare = TRUE;
                return species;
            }
        }
    }

    return SPECIES_NONE;
}

static bool8 CanBringInHeldItem(u16 itemId)
{
    switch(itemId)
    {
        case ITEM_SMALL_COIN_CASE:
        case ITEM_LARGE_COIN_CASE:
            return FALSE;
    }

    return TRUE;
}

// Kleen | Apply this only to the adventure copy after the hub snapshot.
// Both Gauntlets share the same generator, including in an adventure
// replay. The ordinary starter level still applies in all other modes.
static u8 RunStartingLevel(void)
{
    return Rogue_GetModeRules()->adventureGenerator == ADV_GENERATOR_GAUNTLET ? MAX_LEVEL : STARTER_MON_LEVEL;
}

// SaveBlockRogue_SaveHubStates already owns a copy of every hub slot.  [DAYCARE_EXCHANGE HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS]
// Fresh Start affects only this temporary run copy. Mark only occupied
// imports as ineligible for Safari, never an empty destination slot.
static void PrepareDaycareForRun(u8 startLevel)  /* DAYCARE_EXCHANGE HUB_PARTNER_RETURN */
{
    u16 temp;
    bool8 freshStart = Rogue_GetConfigToggle(CONFIG_TOGGLE_BAG_WIPE);
    for(u8 i = 0; i < DAYCARE_SLOT_COUNT; ++i)
    {
        struct BoxPokemon* boxMon = Rogue_GetDaycareBoxMon(i);  /* DAYCARE_EXCHANGE MON_DATA_ACCESS HUB_PARTNER_RETURN */
        u16 species = boxMon->species;
        if (freshStart || !species)
        {
            ZeroBoxMonData(boxMon);
            gRogueProgressPtr->daycarePokemon[i].isSafariIllegal = FALSE;
            continue;
        }

        if (!boxMon->isEgg)
        {
            u32 exp = Rogue_ModifyExperienceTables(gRogueSpeciesInfo[species].growthRate, startLevel);
            SetBoxMonData(boxMon, MON_DATA_EXP, &exp);

            temp = 0;
            SetBoxMonData(boxMon, MON_DATA_HP_EV, &temp);
            SetBoxMonData(boxMon, MON_DATA_ATK_EV, &temp);
            SetBoxMonData(boxMon, MON_DATA_DEF_EV, &temp);
            SetBoxMonData(boxMon, MON_DATA_SPEED_EV, &temp);
            SetBoxMonData(boxMon, MON_DATA_SPATK_EV, &temp);
            SetBoxMonData(boxMon, MON_DATA_SPDEF_EV, &temp);

            // Adjust item
            temp = GetBoxMonData(boxMon, MON_DATA_HELD_ITEM, NULL);  /* MON_DATA_ACCESS */
            if(!CanBringInHeldItem(temp))
            {
                temp = ITEM_NONE;
                SetBoxMonData(boxMon, MON_DATA_HELD_ITEM, &temp);
            }
        }

        gRogueProgressPtr->daycarePokemon[i].isSafariIllegal = TRUE;  /* DAYCARE_EXCHANGE FOUR_SAVE_BLOCKS */
    }
}

#if TESTING
void Rogue_TestPrepareDaycareForRun(void)  /* DAYCARE_EXCHANGE HUB_PARTNER_RETURN */
{
    PrepareDaycareForRun(RunStartingLevel());
}
#endif

static void BeginRogueRun_ModifyParty(void)
{
    u16 starterSpecies = VarGet(VAR_STARTER_SWAP_SPECIES);
    u8 startLevel = RunStartingLevel();

    FlagClear(FLAG_ROGUE_HAS_RANDOM_STARTER);

    if(starterSpecies != SPECIES_NONE)
    {
        FlagSet(FLAG_ROGUE_HAS_RANDOM_STARTER);
        ClearPlayerTeam();

        CreateMon(&gEnemyParty[0], starterSpecies, startLevel, USE_RANDOM_IVS, 0, 0, OT_ID_PLAYER_ID, 0);

        GiveMonToPlayer(&gEnemyParty[0]);
        CalculatePlayerPartyCount();

        if(!Rogue_ShouldSkipAssignNickname(&gPlayerParty[0]))
            gRogueLocal.hasNicknameMonMsgPending = TRUE;
    }

    // Always clear out EVs as we shouldn't have them in the HUB anymore
    {
        u16 i;
        u16 temp = 0;
        u32 exp;
        for(i = 0; i < gPlayerPartyCount; ++i)
        {
            u16 species = GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS */
            if(species != SPECIES_NONE)
            {
                temp = 0;
                SetMonData(&gPlayerParty[i], MON_DATA_HP_EV, &temp);
                SetMonData(&gPlayerParty[i], MON_DATA_ATK_EV, &temp);
                SetMonData(&gPlayerParty[i], MON_DATA_DEF_EV, &temp);
                SetMonData(&gPlayerParty[i], MON_DATA_SPEED_EV, &temp);
                SetMonData(&gPlayerParty[i], MON_DATA_SPATK_EV, &temp);
                SetMonData(&gPlayerParty[i], MON_DATA_SPDEF_EV, &temp);

                // Imported partners keep their chosen moves. Change actual
                // EXP before recalculating HP and the other derived stats.
                exp = Rogue_ModifyExperienceTables(gRogueSpeciesInfo[species].growthRate, startLevel);
                SetMonData(&gPlayerParty[i], MON_DATA_EXP, &exp);

                if(starterSpecies != SPECIES_NONE)
                {
                    // This mon was just added so it can appear in the safari
                }
                else
                {
                    // Partner's can't reappear in safari
                    gPlayerParty[i].rogueExtraData.isSafariIllegal = TRUE;
                }

                // Adjust item
                temp = GetMonData(&gPlayerParty[i], MON_DATA_HELD_ITEM, NULL);  /* MON_DATA_ACCESS */
                if(!CanBringInHeldItem(temp))
                {
                    temp = ITEM_NONE;
                    SetMonData(&gPlayerParty[i], MON_DATA_HELD_ITEM, &temp);
                }

                CalculateMonStats(&gPlayerParty[i]);
            }
        }

        PrepareDaycareForRun(startLevel);  /* DAYCARE_EXCHANGE HUB_PARTNER_RETURN */
    }
}

static void BeginRogueRun_ConsiderItems(void)
{
    DebugPrintf("Evos: required bits %d, avaliable bits %d", gRogueBake_EvoItems_Count, ARRAY_COUNT(gRogueRun.activeEvoItemFlags) * 8);
    AGB_ASSERT(gRogueBake_EvoItems_Count < ARRAY_COUNT(gRogueRun.activeEvoItemFlags) * 8);

    memset(&gRogueRun.activeEvoItemFlags, 0, sizeof(gRogueRun.activeEvoItemFlags));

#ifdef ROGUE_EXPANSION
    DebugPrintf("Forms: required bits %d, avaliable bits %d", gRogueBake_FormItems_Count, ARRAY_COUNT(gRogueRun.activeFormItemFlags) * 8);
    AGB_ASSERT(gRogueBake_FormItems_Count < ARRAY_COUNT(gRogueRun.activeFormItemFlags) * 8);

    memset(&gRogueRun.activeFormItemFlags, 0, sizeof(gRogueRun.activeFormItemFlags));
#endif

    // Go through all active evo/forms and figure out what items we want to enable
    {
        struct Evolution evo;
        u16 e, evoCount, species;

        // Always enable these as they have a non mon specific held effect
        SetEvolutionItemFlag(ITEM_KINGS_ROCK, TRUE);
        SetEvolutionItemFlag(ITEM_METAL_COAT, TRUE);
#ifdef ROGUE_EXPANSION
        SetEvolutionItemFlag(ITEM_RAZOR_CLAW, TRUE);
#endif

        // Always enable? as we may get an evo curse 
        //SetEvoFormItemFlag(ITEM_LINK_CABLE, TRUE);

        for(species = SPECIES_NONE + 1; species < NUM_SPECIES; ++species)
        {
            if(Query_IsSpeciesEnabledForceDexChecking(species))
            {
                evoCount = Rogue_GetMaxEvolutionCount(species);

                for(e = 0; e < evoCount; ++e)
                {
                    Rogue_ModifyEvolution(species, e, &evo);

                    switch (evo.method)
                    {
                    case EVO_ITEM:
#ifdef ROGUE_EXPANSION
                    case EVO_ITEM_MALE:
                    case EVO_ITEM_FEMALE:
#endif
                        SetEvolutionItemFlag(evo.param, TRUE);
                        break;
                    }
                }
            }
        }
    }

#ifdef ROGUE_EXPANSION
    {
        struct FormChange form;
        u16 species, e;

        for (species = SPECIES_NONE + 1; species < NUM_SPECIES; ++species)
        {
            if(Query_IsSpeciesEnabledForceDexChecking(species))
            {
                for (e = 0; TRUE; ++e)
                {
                    Rogue_ModifyFormChange(species, e, &form);

                    if(form.method == FORM_CHANGE_TERMINATOR)
                        break;

                    switch (form.method)
                    {
                    case FORM_CHANGE_ITEM_HOLD:
                    case FORM_CHANGE_ITEM_USE:
                    case FORM_CHANGE_BEGIN_BATTLE:
                    case FORM_CHANGE_END_BATTLE:
                    case FORM_CHANGE_BATTLE_MEGA_EVOLUTION_ITEM:
                    case FORM_CHANGE_BATTLE_PRIMAL_REVERSION:
                        if(form.param1 != ITEM_NONE)
                            SetFormItemFlag(form.param1, TRUE);
                        break;
                    }
                }
            }
        }
    }
#endif
}

#if TESTING
void Rogue_TestPrepareRunParty(void)
{
    BeginRogueRun_ModifyParty();
}

void Rogue_TestPrepareRunItems(void)
{
    BeginRogueRun_ConsiderItems();
}
#endif

static bool8 CanEnterWithItem(u16 itemId, bool8 isBasicBagEnabled)
{
    u8 pocket;
    if(!isBasicBagEnabled)
        return TRUE;

    pocket = GetPocketByItemId(itemId);
    if(pocket == POCKET_KEY_ITEMS)
        return TRUE;

    return FALSE;
}

static void SetupRogueRunBag()
{
    u16 i;
    u16 itemId;
    u32 quantity;
    bool8 isBasicBagEnabled = Rogue_GetConfigToggle(CONFIG_TOGGLE_BAG_WIPE);

    SetMoney(&gSaveBlockWorldPtr->money, 0);  /* FOUR_SAVE_BLOCKS */
    ClearBag();

    // Re-add items
    for(i = 0; i < BAG_ITEM_CAPACITY; ++i)
    {
        itemId = SaveBlockRogue_GetHubBagItemIdAt(i);
        quantity = SaveBlockRogue_GetHubBagItemQuantityAt(i);
        
        if(itemId != ITEM_NONE && CanEnterWithItem(itemId, isBasicBagEnabled))
        {
            switch (itemId)
            {
            case ITEM_SMALL_COIN_CASE:
                AddMoney(&gSaveBlockWorldPtr->money, 1000 * quantity);
                break;

            case ITEM_LARGE_COIN_CASE:
                AddMoney(&gSaveBlockWorldPtr->money, 10000 * quantity);
                break;

            default:
                AddBagItem(itemId, quantity);
                break;
            }
        }
    }

    // Give basic inventory
    if(isBasicBagEnabled)
    {
        AddBagItem(ITEM_POKE_BALL, 5);
        AddBagItem(ITEM_POTION, 1);
    }

    RecalcCharmCurseValues();

    // TODO - Rework this??
    //SetMoney(&gSaveBlockWorldPtr->money, VarGet(VAR_ROGUE_ADVENTURE_MONEY));  [FOUR_SAVE_BLOCKS]
}

static u8 ChooseShrineStage(void)
{
    // Kleen | Stage zero is the first gym. Do not lose the Fast Path
    // shrine to stage 14, after the last boss. Preserve other modes' seeds.
    u8 range = ROGUE_MAX_BOSS_COUNT;
    if (Rogue_GetModeRules()->adventureGenerator == ADV_GENERATOR_FAST_PATH)
        --range;
    return 1 + RogueRandomRange(range, 0);
}

static void BeginRogueRun(void)
{
    DebugPrint("BeginRogueRun");
    
    memset(&gRogueLocal, 0, sizeof(gRogueLocal));
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    Rogue_ClearBattleHistory();
    gSaveBlockRogue.bossHistoryMask |= ROGUE_HISTORY_NEW_FACILITIES;
    memset(&gRogueAdvPath, 0, sizeof(gRogueAdvPath));
    ClearHoneyTreePokeblock();
    ResetHotTracking();

    RogueGift_EnsureDynamicCustomMonsAreValid();  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY */
    SaveBlockRogue_SaveHubStates();  /* HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */

#ifdef ROGUE_EXPANSION
    // Cache the results for the run (Must do before ActiveRun flag is set)
    gRogueRun.megasEnabled = IsMegaEvolutionEnabled();
    gRogueRun.zMovesEnabled = IsZMovesEnabled();
    gRogueRun.dynamaxEnabled = IsDynamaxEnabled();
    gRogueRun.terastallizeEnabled = IsTerastallizeEnabled();
    // CheckBagHasItem(ITEM_DYNAMAX_BAND, 1)
#endif

    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    FlagClear(FLAG_ROGUE_IS_VICTORY_LAP);
    FlagClear(FLAG_ROGUE_MYSTERIOUS_SIGN_KNOWN);

    Rogue_ResetMartVisits();
    VarSet(VAR_ROGUE_COURIER_ITEM, ITEM_NONE);
    VarSet(VAR_ROGUE_COURIER_COUNT, 0);
    FlagClear(FLAG_ROGUE_COURIER_READY);

    gRogueRun.victoryLapTotalWins = 0;
    Rogue_RefillFlightCharges(FALSE);

    Rogue_PreActivateDesiredCampaign();

    if(RogueMP_IsActive() && RogueMP_IsClient())
    {
        AGB_ASSERT(gRogueMultiplayer != NULL);
        AGB_ASSERT(gRogueMultiplayer->gameState.adventure.isRunActive);
        
        gRogueRun.baseSeed = gRogueMultiplayer->gameState.adventure.baseSeed;
    }
    else
    {
        struct AdventureReplay const* replay = &gRogueProgressPtr->adventureReplay[ROGUE_ADVENTURE_REPLAY_REMEMBERED];  /* FOUR_SAVE_BLOCKS */

        if(RogueHub_HasUpgrade(HUB_UPGRADE_ADVENTURE_ENTRANCE_ADVENTURE_REPLAY) && FlagGet(FLAG_ROGUE_ADVENTURE_REPLAY_ACTIVE) && replay->isValid)
        {
            gRogueRun.baseSeed = replay->baseSeed;
            memcpy(&gRogueProgressPtr->difficultyConfig, &replay->difficultyConfig, sizeof(gRogueProgressPtr->difficultyConfig));

            Rogue_PushPopup_AdventureReplay();
        }
        else
        {
            gRogueRun.baseSeed = Random();
            FlagClear(FLAG_ROGUE_ADVENTURE_REPLAY_ACTIVE);
        }
    }

    Rogue_SetCurrentDifficulty(GetStartDifficulty());
    gRogueRun.currentLevelOffset = Rogue_GetModeRules()->initialLevelOffset;
    gRogueRun.adventureRoomId = ADVPATH_INVALID_ROOM_ID;
    
    if(gRogueRun.currentLevelOffset == 0)
    {
        // This is the opening catch-up target, not the party's entry
        // level. Gauntlet starts three levels below its 100 boss cap
        // for encounter scaling, as in the upstream adventure.
        gRogueRun.currentLevelOffset = 3;
    }

    // Apply some base seed for anything which needs to be randomly setup
    SeedRogueRng(gRogueRun.baseSeed * 23151 + 29867);
    
    memset(&gRogueRun.completedBadges[0], TYPE_NONE, sizeof(gRogueRun.completedBadges));

    VarSet(VAR_ROGUE_DIFFICULTY, Rogue_GetCurrentDifficulty());
    VarSet(VAR_ROGUE_CURRENT_ROOM_IDX, 0);
    VarSet(VAR_ROGUE_DESIRED_WEATHER, WEATHER_NONE);
    VarSet(VAR_ROGUE_TOTAL_RUN_CATCHES, 0);

    VarSet(VAR_ROGUE_FLASK_HEALS_USED, 0);
    VarSet(VAR_ROGUE_FLASK_HEALS_MAX, 3);

    ClearBerryTreeRange(BERRY_TREE_ROUTE_FIRST, BERRY_TREE_ROUTE_LAST);
    ClearBerryTreeRange(BERRY_TREE_DAYCARE_FIRST, BERRY_TREE_DAYCARE_LAST);

    RandomiseFishingEncounters();
    RandomiseTRMoves();
    InitialiseFaintedLabMons();
    PlayTimeCounter_Reset();
    PlayTimeCounter_Start();

    BeginRogueRun_ConsiderItems();

    // After we've decided what items are active, cache the rare shop state
    gRogueRun.rareShopEnabled = IsRareShopActiveInternal();

    BeginRogueRun_ModifyParty();
    SetupRogueRunBag();

    FlagClear(FLAG_ROGUE_FREE_HEAL_USED);
    FlagClear(FLAG_ROGUE_RUN_COMPLETED);
    FlagClear(FLAG_ROGUE_FINAL_QUEST_MET_FAKE_CHAMP);
    FlagClear(FLAG_ROGUE_DYNAMAX_BATTLE);
    FlagClear(FLAG_ROGUE_TERASTALLIZE_BATTLE);
    FlagClear(FLAG_ROGUE_IN_SNAG_BATTLE);

    FlagSet(FLAG_ROGUE_DAYCARE_PHONE_CHARGED);
    FlagSet(FLAG_ROGUE_TERA_ORB_CHARGED);

    Rogue_PostActivateDesiredCampaign();

    FlagClear(FLAG_ROGUE_TRAINERS_WEAK_LEGENDARIES);
    FlagClear(FLAG_ROGUE_TRAINERS_STRONG_LEGENDARIES);

    {
        bool8 weakSpeciesInDaycare;
        bool8 strongSpeciesInDaycare;
        u16 weakSpecies = GetActiveWeakLegendary(&weakSpeciesInDaycare);
        u16 strongSpecies = GetActiveStrongLegendary(&strongSpeciesInDaycare);

        if(weakSpecies != SPECIES_NONE)
            FlagSet(FLAG_ROGUE_TRAINERS_WEAK_LEGENDARIES);

        if(strongSpecies != SPECIES_NONE)
            FlagSet(FLAG_ROGUE_TRAINERS_STRONG_LEGENDARIES);

        if(strongSpecies != SPECIES_NONE)
            Rogue_PushPopup_StrongPokemonClause(strongSpecies, strongSpeciesInDaycare);
        else if(weakSpecies != SPECIES_NONE)
            Rogue_PushPopup_WeakPokemonClause(weakSpecies, weakSpeciesInDaycare);

    }

    GiveMonPartnerRibbon();

    // Choose legendaries before trainers so rival can avoid these legends
    ChooseLegendarysForNewAdventure();
    ChooseTeamEncountersForNewAdventure();

    // Choose bosses last
    Rogue_ChooseRivalTrainerForNewAdventure();
    Rogue_ChooseBossTrainersForNewAdventure();
    EnableRivalEncounterIfRequired();

    gRogueRun.shrineSpawnDifficulty = ChooseShrineStage();

    RogueSafari_CompactEmptyEntries();

    IncrementGameStat(GAME_STAT_TOTAL_RUNS);

    // Trigger before and after as we may have hub/run only quests which are interested in this trigger
    RogueQuest_OnTrigger(QUEST_TRIGGER_RUN_START);
    RogueQuest_ActivateQuestsFor(QUEST_CONST_ACTIVE_IN_RUN);
    RogueQuest_OnTrigger(QUEST_TRIGGER_RUN_START);


    Rogue_AddPartySnapshot();

    if(Rogue_ShouldDisableMainQuests())
        Rogue_PushPopup_MainQuestsDisabled();

    if(Rogue_ShouldDisableChallengeQuests())
        Rogue_PushPopup_ChallengeQuestsDisabled();

    // Remember adventure replay
    //
    gRogueProgressPtr->adventureReplay[ROGUE_ADVENTURE_REPLAY_MOST_RECENT].isValid = TRUE;  /* FOUR_SAVE_BLOCKS */
    gRogueProgressPtr->adventureReplay[ROGUE_ADVENTURE_REPLAY_MOST_RECENT].baseSeed = gRogueRun.baseSeed;
    
    if(RogueMP_IsActive() && RogueMP_IsClient())
    {
        AGB_ASSERT(gRogueMultiplayer != NULL);
        AGB_ASSERT(gRogueMultiplayer->gameState.adventure.isRunActive);
        memcpy(&gRogueProgressPtr->adventureReplay[ROGUE_ADVENTURE_REPLAY_MOST_RECENT].difficultyConfig, &gRogueMultiplayer->gameState.hub.difficultyConfig, sizeof(gRogueProgressPtr->difficultyConfig));
    }
    else
    {
        memcpy(&gRogueProgressPtr->adventureReplay[ROGUE_ADVENTURE_REPLAY_MOST_RECENT].difficultyConfig, &gRogueProgressPtr->difficultyConfig, sizeof(gRogueProgressPtr->difficultyConfig));
    }

    RogueQuest_CheckQuestRequirements();
}

static u16 GetRequiredBadgesForEggToHatch(u16 species)
{
    // Equiv to egg cyles of 210
    if(RoguePokedex_IsSpeciesLegendary(species))
        return ROGUE_MAX_BOSS_COUNT + (ROGUE_MAX_BOSS_COUNT / 2);

    // Badge = 10 egg cyles
    return gRogueSpeciesInfo[species].eggCycles / 10;
}

void Rogue_EndRun(void)
{
    HandleForfeitingInCatchingContest();

    if(Rogue_IsCampaignActive())
        Rogue_DeactivateActiveCampaign();

    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    FlagClear(FLAG_ROGUE_IS_VICTORY_LAP);

    gRogueAdvPath.currentRoomType = ADVPATH_ROOM_NONE;
    gRogueRun.wildEncounters.roamer.species = SPECIES_NONE;


    // We're back from adventure, so any mon we finished or retired with add to the safari
    {
        u8 i;

        for(i = 0; i < PARTY_SIZE; ++i)  /* SAFARI_RETENTION */
        {
            u16 species = GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS SAFARI_RETENTION */
            if(species != SPECIES_NONE)
            {
                RogueSafari_PushMon(&gPlayerParty[i]);
            }
        }
    }

    // A catch parked in the run daycare is about to be overwritten by  [DAYCARE_EXCHANGE HUB_PARTNER_RETURN SAFARI_RETENTION]
    // the hub snapshot. Imported hub mons were marked ineligible on entry.
    for (u32 slot = 0; slot < DAYCARE_SLOT_COUNT; slot++)
    {
        struct RogueDaycarePokemon *entry = &gRogueProgressPtr->daycarePokemon[slot];  /* DAYCARE_EXCHANGE HUB_PARTNER_RETURN SAFARI_RETENTION FOUR_SAVE_BLOCKS */
        if (!entry->isSafariIllegal && entry->box.species != SPECIES_NONE)
            RogueSafari_PushBoxMon(&entry->box);
    }
    SaveBlockRogue_LoadHubStates();
    RogueGift_EnsureDynamicCustomMonsAreValid();  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY */

    // Trigger before and after as we may have hub/run only quests which are interested in this trigger
    RogueQuest_OnTrigger(QUEST_TRIGGER_RUN_END);
    RogueQuest_OnTrigger(QUEST_TRIGGER_MISC_UPDATE);
    RogueQuest_ActivateQuestsFor(QUEST_CONST_ACTIVE_IN_HUB);
    RogueQuest_OnTrigger(QUEST_TRIGGER_RUN_END);
    RogueQuest_OnTrigger(QUEST_TRIGGER_MISC_UPDATE);

    if(Rogue_GetCurrentDifficulty() > 0)
    {
        u16 eggSpecies = VarGet(VAR_ROGUE_DAYCARE_EGG_SPECIES);

        // Update the egg we're looking for in the daycare
        if(eggSpecies != SPECIES_NONE)
        {
            u16 eggCounter = VarGet(VAR_ROGUE_DAYCARE_EGG_CYCLES) + Rogue_GetCurrentDifficulty();
            VarSet(VAR_ROGUE_DAYCARE_EGG_CYCLES, eggCounter);

            if(eggCounter >= GetRequiredBadgesForEggToHatch(eggSpecies))
            {
                // Egg has now been cought
                FlagSet(FLAG_ROGUE_DAYCARE_EGG_READY);
            }
        }

        // Give ball guy a random ball
        ChooseRandomPokeballReward();
    }
    else if(Rogue_GetCurrentDifficulty() != ROGUE_MAX_BOSS_COUNT)
    {
        // Increment stats
        IncrementGameStat(GAME_STAT_RUN_LOSSES);
        IncrementGameStat(GAME_STAT_CURRENT_RUN_LOSS_STREAK);
        SetGameStat(GAME_STAT_CURRENT_RUN_WIN_STREAK, 0);

        if(GetGameStat(GAME_STAT_CURRENT_RUN_LOSS_STREAK) > GetGameStat(GAME_STAT_LONGEST_RUN_LOSS_STREAK))
            SetGameStat(GAME_STAT_LONGEST_RUN_LOSS_STREAK, GetGameStat(GAME_STAT_CURRENT_RUN_LOSS_STREAK));
    }

    RogueQuest_CheckQuestRequirements();
    RogueHub_UpdateWanderMons();
}

// Conditional on the original dex pool having selected a Kyurem form.  [COMPLETE_KYUREM]
#define KYUREM_COMPLETE_CHANCE 50

#define TRACKED_LEGEND_WEIGHT 100  /* LEGEND_TRACKING */

#ifdef ROGUE_EXPANSION
// Kleen | Only an existing Kyurem, Black Kyurem or White Kyurem candidate gets the extra
// form roll. The roll cannot turn an unrelated legendary into Kyurem.
static bool8 CanRollKyuremComplete(u16 species)  /* FUSED_KYUREM COMPLETE_KYUREM */
{
    return species == SPECIES_KYUREM || species == SPECIES_KYUREM_BLACK || species == SPECIES_KYUREM_WHITE;
}
#endif

// Only score candidates left after the map, dex, duplicate and slot filters.
// Match the same unlocked, unexpired unique families used by TryApplyCustomMon.  [LEGEND_TRACKING]
// Kleen | Weights are relative. One tracked candidate and four ordinary ones give the
// tracked choice a 100 in 104 chance. The eligibility filters have already removed
// unavailable species.
static u8 LegendaryEncounter_CalculateWeight(u16 index, u16 species, void* data)  /* LEGEND_TRACKING */
{
    if (RogueGift_TryFindEnabledDynamicCustomMonForSpecies(species))  /* DYNAMIC_MON_POOLS LEGEND_TRACKING UNIQUE_IDENTITY */
        return TRACKED_LEGEND_WEIGHT;

#ifdef ROGUE_EXPANSION
    // Complete can only appear through an eligible Kyurem roll. Keep the 50% split.
    if (CanRollKyuremComplete(species) && RogueGift_TryFindEnabledDynamicCustomMonForSpecies(SPECIES_KYUREM_COMPLETE))  /* DYNAMIC_MON_POOLS FUSED_KYUREM COMPLETE_KYUREM LEGEND_TRACKING UNIQUE_IDENTITY */
        return TRACKED_LEGEND_WEIGHT;
#endif

    return 1;
}

// Kleen | First draw an eligible legendary. The 50 percent Complete roll applies only after
// drawing a qualifying Kyurem, so it is conditional on that first selection.
static u16 SelectLegendarySpecies(u8 legendId)
{
    u16 i;
    u16 species;
    RogueMonQuery_Begin();
    RogueMonQuery_Reset(QUERY_FUNC_EXCLUDE);

    // Only include legends which we have valid encounter maps for
    for(i = 0; i < gRogueLegendaryEncounterInfo.mapCount; ++i)
    {
        species = gRogueLegendaryEncounterInfo.mapTable[i].encounterId;

#ifdef ROGUE_EXPANSION
        // Complete has a room, but never a separate ticket in the pool.
        if (species == SPECIES_KYUREM_COMPLETE)  /* COMPLETE_KYUREM */
            continue;
        // Match the BW2 rules used by dynamic gifts, before species selection.  [FUSED_KYUREM COMPLETE_KYUREM SPECIES_QUERY_BOUNDS]
        if (species == SPECIES_KYUREM && RoguePokedex_GetDexVariant() == POKEDEX_VARIANT_UNOVA_BW2)  /* NATIONAL_DEX_LISTS FUSED_KYUREM COMPLETE_KYUREM SPECIES_QUERY_BOUNDS */
            continue;
        if ((species == SPECIES_KYUREM_WHITE || species == SPECIES_KYUREM_BLACK)
            && RoguePokedex_GetDexVariant() != POKEDEX_VARIANT_UNOVA_BW2)
            continue;
#endif
        if(Query_IsSpeciesEnabledForceDexChecking(species))
            RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, species);
    }

    for(i = 0; i < ADVPATH_LEGEND_COUNT; ++i)
    {
        if(gRogueRun.legendarySpecies[i] != SPECIES_NONE)
            RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, gRogueRun.legendarySpecies[i]);
    }

    switch (legendId)
    {
    case ADVPATH_LEGEND_BOX:
        RogueMonQuery_IsBoxLegendary(QUERY_FUNC_INCLUDE);
        break;

    case ADVPATH_LEGEND_MINOR:
        RogueMonQuery_IsBoxLegendary(QUERY_FUNC_EXCLUDE);
        break;

    case ADVPATH_LEGEND_ROAMER:
        RogueMonQuery_IsRoamerLegendary(QUERY_FUNC_INCLUDE);
        break;

    default:
        AGB_ASSERT(FALSE);
        break;
    }

    RogueWeightQuery_Begin();
    {
        RogueWeightQuery_CalculateWeights(LegendaryEncounter_CalculateWeight, NULL);  /* LEGEND_TRACKING */
        if(RogueWeightQuery_HasAnyWeights())
        {
            species = RogueWeightQuery_SelectRandomFromWeights(RogueRandom());
        }
        else
        {
            AGB_ASSERT(FALSE);
            species = SPECIES_NONE;
        }
    }
    RogueWeightQuery_End();

    RogueMonQuery_End();

#ifdef ROGUE_EXPANSION  /* COMPLETE_KYUREM */
    // Resolve once when constructing the run. The room, follower, battle
    // and capture all read the same species, including after a reload.
    if (CanRollKyuremComplete(species) && RogueRandomChance(KYUREM_COMPLETE_CHANCE, 0))  /* FUSED_KYUREM COMPLETE_KYUREM */
        species = SPECIES_KYUREM_COMPLETE;  /* COMPLETE_KYUREM */
#endif

#ifdef ROGUE_DEBUG
    // Call this to throw asserts early
    Rogue_GetLegendaryRoomForSpecies(species);
#endif

    return species;
}

static void ChooseLegendarysForNewAdventure()
{
    bool8 spawnRoamer = RogueRandomChance(50, 0);
    bool8 spawnMinor = RogueRandomChance(75, 0);
    bool8 spawnBox = TRUE;

    // Always have 1
    if(!spawnRoamer && !spawnMinor)
    {
        if(RogueRandom() % 2)
            spawnRoamer = TRUE;
        else
            spawnMinor = TRUE;
    }

    if(Rogue_GetModeRules()->adventureGenerator == ADV_GENERATOR_GAUNTLET)
    {
        // Gauntlet always generates a minor legendary only
        spawnRoamer = FALSE;
        spawnMinor = TRUE;
        spawnBox = FALSE;
        
    }

    // DEBUG - Force all legends to spawn
    if(RogueDebug_GetConfigToggle(DEBUG_TOGGLE_DEBUG_LEGENDS))
    {
        spawnRoamer = TRUE;
        spawnMinor = TRUE;
    }

    // Reset
    memset(&gRogueRun.legendarySpecies, 0, sizeof(gRogueRun.legendarySpecies));
    memset(&gRogueRun.legendaryDifficulties, ROGUE_MAX_BOSS_COUNT, sizeof(gRogueRun.legendaryDifficulties));


    // Prioritise box legend first, then roamer, then finally minor

    if(spawnBox)
    {
        gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_BOX] = (Rogue_GetModeRules()->adventureGenerator == ADV_GENERATOR_GAUNTLET) ? 0 : ROGUE_ELITE_START_DIFFICULTY - 1 + RogueRandomRange(3, 0);
        gRogueRun.legendarySpecies[ADVPATH_LEGEND_BOX] = SelectLegendarySpecies(ADVPATH_LEGEND_BOX);
    }

    if(spawnRoamer)
    {
        gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_ROAMER] = (Rogue_GetModeRules()->adventureGenerator == ADV_GENERATOR_GAUNTLET) ? 0 : 1 + RogueRandomRange(5, 0);
        gRogueRun.legendarySpecies[ADVPATH_LEGEND_ROAMER] = SelectLegendarySpecies(ADVPATH_LEGEND_ROAMER);
#ifdef ROGUE_EXPANSION
        // Kleen | Diancie is the only non-box legend in base Z-A. Once
        // it roams, asking for another distinct minor would empty the pool.
        if (RoguePokedex_GetDexVariant() == POKEDEX_VARIANT_LEGENDS_ZA
            && gRogueRun.legendarySpecies[ADVPATH_LEGEND_ROAMER] == SPECIES_DIANCIE)
            spawnMinor = FALSE;
#endif
    }

    if(spawnMinor)
    {
        u8 generator = Rogue_GetModeRules()->adventureGenerator;
        if (generator == ADV_GENERATOR_FAST_PATH)
            gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_MINOR] = ROGUE_GYM_MID_DIFFICULTY - 1 + RogueRandomRange(3, 0);
        else
            gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_MINOR] = (generator == ADV_GENERATOR_GAUNTLET) ? 0 : 4 + RogueRandomRange(4, 0);
        gRogueRun.legendarySpecies[ADVPATH_LEGEND_MINOR] = SelectLegendarySpecies(ADVPATH_LEGEND_MINOR);
    }

    if (Rogue_GetModeRules()->adventureGenerator == ADV_GENERATOR_FAST_PATH)
    {
        // Kleen | Only even stages have routes. Reserve one of 2 and 4 for
        // the first hideout, without rerolling or bumping a clash onto an
        // odd stage. Never change the sentinel for an absent legendary.
        u8 *stages = gRogueRun.legendaryDifficulties;
        stages[ADVPATH_LEGEND_BOX] &= ~1;
        if (spawnMinor)
            stages[ADVPATH_LEGEND_MINOR] &= ~1;
        if (spawnRoamer)
        {
            u8 roamer = stages[ADVPATH_LEGEND_ROAMER] & ~1;
            stages[ADVPATH_LEGEND_ROAMER] = spawnMinor ? 0 : roamer;
        }
        return;
    }

    // DEBUG - Force all legends to spawn at specific difficulties
    if(RogueDebug_GetConfigToggle(DEBUG_TOGGLE_DEBUG_LEGENDS))
    {
        gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_ROAMER] = 0;
        gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_MINOR] = 1;
        gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_BOX] = 2;
    }

    if(gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_ROAMER] == gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_MINOR])
        ++gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_MINOR];

    if(gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_ROAMER] == gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_BOX])
        ++gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_BOX];

    if(gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_MINOR] == gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_BOX])
        ++gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_BOX];
}

static u16 ChooseTeamEncounterNum()
{
    u16 i;
    RogueCustomQuery_Begin();

    if(Rogue_GetConfigToggle(CONFIG_TOGGLE_TRAINER_KANTO))
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, TEAM_NUM_KANTO_ROCKET);

    if(Rogue_GetConfigToggle(CONFIG_TOGGLE_TRAINER_JOHTO))
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, TEAM_NUM_JOHTO_ROCKET);

    if(Rogue_GetConfigToggle(CONFIG_TOGGLE_TRAINER_HOENN))
    {
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, TEAM_NUM_AQUA);
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, TEAM_NUM_MAGMA);
    }

#ifdef ROGUE_EXPANSION
    if(Rogue_GetConfigToggle(CONFIG_TOGGLE_TRAINER_SINNOH))
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, TEAM_NUM_GALACTIC);

    if(Rogue_GetConfigToggle(CONFIG_TOGGLE_TRAINER_UNOVA))
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, TEAM_NUM_PLASMA);
    if(Rogue_GetConfigToggle(CONFIG_TOGGLE_TRAINER_KALOS))
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, TEAM_NUM_FLARE);

    //if(Rogue_GetConfigToggle(CONFIG_TOGGLE_TRAINER_ALOLA))
    //    filter->trainerFlagsInclude |= TRAINER_FLAG_REGION_ALOLA;
//
    //if(Rogue_GetConfigToggle(CONFIG_TOGGLE_TRAINER_GALAR))
    //    filter->trainerFlagsInclude |= TRAINER_FLAG_REGION_GALAR;
//
    //if(Rogue_GetConfigToggle(CONFIG_TOGGLE_TRAINER_PALDEA))
    //    filter->trainerFlagsInclude |= TRAINER_FLAG_REGION_PALDEA;
#endif

    if(!RogueMiscQuery_AnyActiveElements())
    {
        // Enable all teams if we wouldn't have one active now
        for(i = 0; i < TEAM_NUM_COUNT; ++i)
            RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, i);
    }

    RogueWeightQuery_Begin();
    {
        RogueWeightQuery_FillWeights(1);

        i = RogueWeightQuery_SelectRandomFromWeights(RogueRandom());
    }
    RogueWeightQuery_End();

    RogueCustomQuery_End();

    // Kleen | An out-of-range override would leave the trainer query empty.
    u8 forced = RogueDebug_GetConfigRange(DEBUG_RANGE_FORCED_EVIL_TEAM);
    if (forced != 0 && forced <= TEAM_NUM_COUNT)
        return forced - 1;

    return i;
}

static void ChooseTeamEncountersForNewAdventure()
{
    u16 i;

    // Reset
    memset(&gRogueRun.teamEncounterRooms, 0, sizeof(gRogueRun.teamEncounterRooms));
    memset(&gRogueRun.teamEncounterDifficulties, ROGUE_MAX_BOSS_COUNT, sizeof(gRogueRun.teamEncounterDifficulties));

    // Select a random active team to encounter this run
    gRogueRun.teamEncounterNum = ChooseTeamEncounterNum();

    Rogue_ChooseTeamBossTrainerForNewAdventure();

    // Don't place any of these encounters
    if(Rogue_GetModeRules()->adventureGenerator == ADV_GENERATOR_GAUNTLET)
        return;

    // Setup maps (There's only 1 per each currently)
    for(i = 0; i < gRogueTeamEncounterInfo.mapCount; ++i)
    {
        if(gRogueTeamEncounterInfo.mapTable[i].encounterId == gRogueRun.teamEncounterNum)
            gRogueRun.teamEncounterRooms[ADVPATH_TEAM_ENCOUNTER_EARLY] = i;
        else if(gRogueTeamEncounterInfo.mapTable[i].encounterId == gRogueRun.teamEncounterNum + TEAM_PRE_LEGEND_MAP_OFFSET)
            gRogueRun.teamEncounterRooms[ADVPATH_TEAM_ENCOUNTER_PRE_LEGEND] = i;
    }

    // Pre legend matches the difficulty
    gRogueRun.teamEncounterDifficulties[ADVPATH_TEAM_ENCOUNTER_PRE_LEGEND] = gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_BOX];

    if (Rogue_GetModeRules()->adventureGenerator == ADV_GENERATOR_FAST_PATH)
    {
        u8 first = RogueRandomChance(50, 0) ? 2 : 4;
        if (first == gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_MINOR]
            || first == gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_ROAMER])
            first = (first == 2) ? 4 : 2;
        gRogueRun.teamEncounterDifficulties[ADVPATH_TEAM_ENCOUNTER_EARLY] = first;
        return;
    }

    // Early can be anytime from badge 2 to badge 5 (provided there is no legend at that time)
    while(TRUE)
    {
        gRogueRun.teamEncounterDifficulties[ADVPATH_TEAM_ENCOUNTER_EARLY] = 2 + RogueRandomRange(3, 0);

        if(gRogueRun.teamEncounterDifficulties[ADVPATH_TEAM_ENCOUNTER_EARLY] == gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_MINOR])
            continue;
        if(gRogueRun.teamEncounterDifficulties[ADVPATH_TEAM_ENCOUNTER_EARLY] == gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_ROAMER])
            continue;

        break;
    };
}

#if TESTING
// Exercise both halves of the real schedule without starting an entire run.
void Rogue_TestPlanPathEncounters(void)
{
    ChooseLegendarysForNewAdventure();
    ChooseTeamEncountersForNewAdventure();
    gRogueRun.shrineSpawnDifficulty = ChooseShrineStage();
}
#endif

u8 Rogue_GetCurrentLegendaryEncounterId()
{
    u8 i;

    for(i = 0; i < ADVPATH_LEGEND_COUNT; ++i)
    {
        if(gRogueRun.legendaryDifficulties[i] == Rogue_GetCurrentDifficulty())
            return i;
    }

    AGB_ASSERT(FALSE);
    return 0;
}

u16 Rogue_GetLegendaryRoomForSpecies(u16 species)
{
    u16 i;

    for(i = 0; i < gRogueLegendaryEncounterInfo.mapCount; ++i)
    {
        if(gRogueLegendaryEncounterInfo.mapTable[i].encounterId == species)
            return i;
    }

    AGB_ASSERT(FALSE);
    return 0;
}

u8 Rogue_GetCurrentTeamHideoutEncounterId(void)
{
    u8 i;

    for(i = 0; i < ADVPATH_TEAM_ENCOUNTER_COUNT; ++i)
    {
        if(gRogueRun.teamEncounterDifficulties[i] == Rogue_GetCurrentDifficulty())
            return i;
    }

    AGB_ASSERT(FALSE);
    return 0;
}

bool8 Rogue_IsBattleAlphaMon(u16 species)  /* UNIQUE_IDENTITY */
{
    // Roamer legend fight is not an alpha fight
    if(gRogueRun.legendarySpecies[ADVPATH_LEGEND_MINOR] == species && gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_MINOR] == Rogue_GetCurrentDifficulty())
        return TRUE;

    if(gRogueRun.legendarySpecies[ADVPATH_LEGEND_BOX] == species && gRogueRun.legendaryDifficulties[ADVPATH_LEGEND_BOX] == Rogue_GetCurrentDifficulty())
        return TRUE;

    if(Rogue_IsRunActive())
    {
        if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_GAMESHOW && species == SPECIES_ELECTRODE)
            return TRUE;

        if(gRogueLocal.wildBattleCustomMonId != 0)  /* UNIQUE_IDENTITY */
            return TRUE;
    }
    
    return FALSE;
}

bool8 Rogue_IsBattleRoamerMon(u16 species)  /* ROAMER_FLEE_RULES LEGEND_TRACKING */
{
    if(gRogueRun.legendarySpecies[ADVPATH_LEGEND_ROAMER] == species)
        return TRUE;

    return FALSE;
}

void Rogue_SelectMiniBossRewardMons()
{
    u16 indexA, indexB;
    RAND_TYPE startSeed = gRngRogueValue;
    u8 partySize = CalculateEnemyPartyCount();

    if(partySize == 1)
    {
        indexA = 0;
        indexB = 0;
    }
    else if(partySize == 2)
    {
        indexA = 0;
        indexB = 1;
    }
    else
    {
        u8 i;
        u16 species;

        // Select first index
        indexA = RogueRandomRange(partySize, FLAG_SET_SEED_TRAINERS);

        for(i = 0; i < partySize; ++i)
        {
            species = GetMonData(&gEnemyParty[indexA], MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS */

            // Accept first non legendary
            if(!RoguePokedex_IsSpeciesLegendary(species))
                break;
            
            indexA = (indexA + 1) % partySize;
        }

        // Select 2nd index
        indexB = RogueRandomRange(partySize, FLAG_SET_SEED_TRAINERS);

        for(i = 0; i < partySize; ++i)
        {
            species = GetMonData(&gEnemyParty[indexB], MON_DATA_SPECIES, NULL);

            // Avoid duplicate index
            if(indexB != indexA)
            {
                // Accept first non legendary
                if(!RoguePokedex_IsSpeciesLegendary(species))
                    break;
            }
            
            indexB = (indexB + 1) % partySize;
        }
    }

    VarSet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA1, GetMonData(&gEnemyParty[indexA], MON_DATA_SPECIES, NULL));  /* MON_DATA_ACCESS */
    VarSet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA2, GetMonData(&gEnemyParty[indexB], MON_DATA_SPECIES, NULL));

    gRngRogueValue = startSeed;
}

static u8 UNUSED RandomMonType(u16 seedFlag)
{
    u8 type;

    do
    {
        type = RogueRandomRange(NUMBER_OF_MON_TYPES, seedFlag);
    }
    while(!IS_STANDARD_TYPE(type));

    return type;
}

static u8 WildDenEncounter_CalculateWeight(u16 index, u16 species, void* data)
{
    if(RoguePokedex_IsSpeciesParadox(species))
    {
        if(Rogue_GetCurrentDifficulty() < ROGUE_GYM_START_DIFFICULTY + 2)
            return 0;
    }

    if(IsRareWeightedSpecies(species))
    {
        // Rare species become more common into late game
        if(Rogue_GetCurrentDifficulty() >= ROGUE_GYM_MID_DIFFICULTY + 1)
            return 3;
        else if(Rogue_GetCurrentDifficulty() >= ROGUE_GYM_MID_DIFFICULTY - 1)
            return 2;
        else
            return 1;
    }

    return 3;
}

u16 Rogue_SelectWildDenEncounterRoom(void)
{
    u16 species;

    RogueMonQuery_Begin();

    RogueMonQuery_IsSpeciesActive();
    RogueMonQuery_IsLegendary(QUERY_FUNC_EXCLUDE);
    RogueMonQuery_TransformIntoEggSpecies();
    RogueMonQuery_TransformIntoEvos(Rogue_CalculatePlayerMonLvl(), TRUE, FALSE);

    // Remove random entries until we can safely calcualte weights without going over
    while(RogueWeightQuery_IsOverSafeCapacity())
    {
        RogueMiscQuery_FilterByChance(RogueRandom(), QUERY_FUNC_INCLUDE, 50, 1);
    }

    // Now transform back into egg species, so the spawning should still be deteministic 
    // (although the type hints could be invalid)
    if(IsCurseActive(EFFECT_WILD_EGG_SPECIES))
        RogueMonQuery_TransformIntoEggSpecies();

    RogueWeightQuery_Begin();
    {
        RogueWeightQuery_CalculateWeights(WildDenEncounter_CalculateWeight, NULL);

        species = RogueWeightQuery_SelectRandomFromWeights(RogueRandom());
    }
    RogueWeightQuery_End();

    RogueMonQuery_End();

    return species;
}

//static u8 HoneyTree_CalculateWeight(u16 weightIndex, u16 species, void* data)
//{
//    u32 weight;
//    u8 type1 = RoguePokedex_GetSpeciesType(species, 0);
//    u8 type2 = RoguePokedex_GetSpeciesType(species, 1);
//
//    u8 matchingTypes = 0;
//    if(IS_STANDARD_TYPE(type1) && (gRogueRun.honeyTreePokeblockTypeFlags & MON_TYPE_VAL_TO_FLAGS(type1)))
//        ++matchingTypes;
//
//    if(type1 != type2 && IS_STANDARD_TYPE(type2) && (gRogueRun.honeyTreePokeblockTypeFlags & MON_TYPE_VAL_TO_FLAGS(type2)))
//        ++matchingTypes;
//
//    if(matchingTypes == 2)
//        weight = 32;
//    else
//        weight = 1;
//
//    if(IsRareWeightedSpecies(species))
//    {
//        weight /= 2;
//
//        if(weight == 0)
//            weight = 1;
//    }
//
//    return weight;
//}

u16 Rogue_SelectHoneyTreeEncounterRoom(void)
{
    // Intentionally use Random instead of RogueRandom as this may be conditionally rerolled per player
    // so could break with sacred ash
    //
    u16 species;
    u32 typeFlags;

    if(!HasHoneyTreeEncounterPending())
        return SPECIES_NONE;

    species = SPECIES_NONE;
    typeFlags = gRogueRun.honeyTreePokeblockTypeFlags;

    while(species == SPECIES_NONE)
    {
        RogueMonQuery_Begin();

        RogueMonQuery_IsSpeciesActive();

        // Prefilter to mons of types we're interested in
        RogueMonQuery_EvosContainType(QUERY_FUNC_INCLUDE, typeFlags);
        RogueMonQuery_IsLegendary(QUERY_FUNC_EXCLUDE);

        RogueMonQuery_TransformIntoEggSpecies();
        RogueMonQuery_TransformIntoEvos(Rogue_CalculatePlayerMonLvl(), TRUE, FALSE);

        // Now we've evolved we're only caring about mons of this type
        //RogueMonQuery_IsOfType(QUERY_FUNC_INCLUDE, typeFlags);
        {
            // Go through all types 1 by 1 and filter on top, so we only get matching dual types
            u8 type;

            for(type = 0; type < NUMBER_OF_MON_TYPES; ++type)
            {
                u32 currTypeFlag = MON_TYPE_VAL_TO_FLAGS(type);

                if(IS_STANDARD_TYPE(type) && (typeFlags & currTypeFlag))
                    RogueMonQuery_IsOfType(QUERY_FUNC_INCLUDE, currTypeFlag);
            }
        }

        // Remove random entries until we can safely calcualte weights without going over
        while(RogueWeightQuery_IsOverSafeCapacity())
        {
            RogueMiscQuery_FilterByChance(Random(), QUERY_FUNC_INCLUDE, 50, 1);
        }

        // Now transform back into egg species, so the spawning should still be deteministic 
        // (although the type hints could be invalid)
        if(IsCurseActive(EFFECT_WILD_EGG_SPECIES))
            RogueMonQuery_TransformIntoEggSpecies();

        RogueWeightQuery_Begin();
        {
            RogueWeightQuery_FillWeights(1);
            //RogueWeightQuery_CalculateWeights(HoneyTree_CalculateWeight, NULL);

            if(RogueWeightQuery_HasAnyWeights())
            {
                species = RogueWeightQuery_SelectRandomFromWeights(Random());
            }
            else
            {
                // Randomly remove one of the type flags for the next attempt
                u8 randType = Random() % NUMBER_OF_MON_TYPES;

                while(!IS_STANDARD_TYPE(randType) || (typeFlags & MON_TYPE_VAL_TO_FLAGS(randType)) == 0)
                {
                    randType = Random() % NUMBER_OF_MON_TYPES;
                }

                typeFlags &= ~MON_TYPE_VAL_TO_FLAGS(randType);
            }
        }
        RogueWeightQuery_End();

        RogueMonQuery_End();
    }

    return species;
}

void Rogue_ResetAdventurePathBuffers()
{
    memset(&gRogueAdvPath.routeHistoryBuffer[0], (u16)-1, sizeof(u16) * ARRAY_COUNT(gRogueAdvPath.routeHistoryBuffer));
}

static u8 SelectRouteRoom_CalculateWeight(u16 index, u16 routeId, void* data, bool8 applyDelaySeeds)
{
    u8 const roomDelay = 3; // maybe can increase this once added more routes
    u8 difficulty = *((u8*)data);
    u16 currentSeed = difficulty % roomDelay;
    u16 roomSeed = (gRogueRun.baseSeed * 2135 ^ (13890 * routeId)) % roomDelay;

    if(HistoryBufferContains(&gRogueAdvPath.routeHistoryBuffer[0], ARRAY_COUNT(gRogueAdvPath.routeHistoryBuffer), routeId))
    {
        // Don't repeat routes on same screen
        return 0;
    }

    if(applyDelaySeeds)
    {
        if(roomSeed == currentSeed)
            return 255;
        else
            // Don't place routes we've recently seen
            return 0;
    }
    else
    {
        return 255;
    }
}

static u8 SelectRouteRoom_CalculateWeightDefault(u16 index, u16 routeId, void* data)
{
    return SelectRouteRoom_CalculateWeight(index, routeId, data, TRUE);
}

static u8 SelectRouteRoom_CalculateWeightFallback(u16 index, u16 routeId, void* data)
{
    return SelectRouteRoom_CalculateWeight(index, routeId, data, FALSE);
}

u8 Rogue_SelectRouteRoom(u8 difficulty)
{
    u16 routeId;

    RogueCustomQuery_Begin();
    {
        u16 i;
        
        for(i = 0; i < gRogueRouteTable.routeCount; ++i)
        {
            RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, i);
        }

        RogueWeightQuery_Begin();
        {
            RogueWeightQuery_CalculateWeights(SelectRouteRoom_CalculateWeightDefault, &difficulty);

            if(!RogueWeightQuery_HasAnyWeights())
            {
                // Fallback and include all routes
                RogueWeightQuery_CalculateWeights(SelectRouteRoom_CalculateWeightFallback, &difficulty);
            }

            routeId = RogueWeightQuery_SelectRandomFromWeights(RogueRandom());
        }
        RogueWeightQuery_End();
    }
    RogueCustomQuery_End();

    // Sanity check that we haven't already placed this route on this path
    AGB_ASSERT(!HistoryBufferContains(&gRogueAdvPath.routeHistoryBuffer[0], ARRAY_COUNT(gRogueAdvPath.routeHistoryBuffer), routeId));

    HistoryBufferPush(&gRogueAdvPath.routeHistoryBuffer[0], ARRAY_COUNT(gRogueAdvPath.routeHistoryBuffer), routeId);

    if(RogueDebug_GetConfigRange(DEBUG_RANGE_FORCED_ROUTE) != 0)
    {
        routeId = RogueDebug_GetConfigRange(DEBUG_RANGE_FORCED_ROUTE) - 1;
    }

    return routeId;
}

static void ResetSpecialEncounterStates(void)
{
    // Special states
    // Rayquaza
    VarSet(VAR_SKY_PILLAR_STATE, 2); // Keep in clean layout, but act as is R is has left for G/K cutscene
    //VarSet(VAR_SKY_PILLAR_RAQUAZA_CRY_DONE, 1); // Hide cutscene R
    FlagClear(FLAG_HIDE_SKY_PILLAR_TOP_RAYQUAZA_STILL); // Show battle
    FlagSet(FLAG_HIDE_SKY_PILLAR_TOP_RAYQUAZA); // Hide cutscene R

    // Mew
    FlagClear(FLAG_HIDE_MEW);
    FlagClear(FLAG_DEFEATED_MEW);
    FlagClear(FLAG_CAUGHT_MEW);

    // Deoxys
    FlagClear(FLAG_BATTLED_DEOXYS);
    FlagClear(FLAG_DEFEATED_DEOXYS);

    // Ho-oh + Lugia
    FlagClear(FLAG_CAUGHT_HO_OH);
    FlagClear(FLAG_CAUGHT_LUGIA);

    // Latis
    //FlagClear(FLAG_DEFEATED_LATIAS_OR_LATIOS);
    //FlagClear(FLAG_CAUGHT_LATIAS_OR_LATIOS);

    // Reset ledgendary encounters
    //FlagSet(FLAG_HIDE_SOUTHERN_ISLAND_EON_STONE);
}

void Rogue_OnWarpIntoMap(void)
{
    gRogueAdvPath.isOverviewActive = FALSE;

    VarSet(VAR_ROGUE_ACTIVE_POKEBLOCK, ITEM_NONE);
    FlagSet(FLAG_ROGUE_REWARD_ITEM_MART_DISABLED);
    FlagSet(FLAG_ROGUE_RARE_ITEM_MART_DISABLED);

    if(IsRareShopActive())
        FlagClear(FLAG_ROGUE_RARE_ITEM_MART_DISABLED);


    // Set new safari flag on entering area
    if(gMapHeader.mapLayoutId == LAYOUT_ROGUE_AREA_SAFARI_ZONE || gMapHeader.mapLayoutId == LAYOUT_ROGUE_AREA_SAFARI_ZONE_TUTORIAL || gMapHeader.mapLayoutId == LAYOUT_ROGUE_INTERIOR_SAFARI_CAVE)
    {
        FlagSet(FLAG_ROGUE_WILD_SAFARI);
        RogueSafari_ResetSpawns();
    }
    else
        FlagClear(FLAG_ROGUE_WILD_SAFARI);


    if(gMapHeader.mapLayoutId == LAYOUT_ROGUE_HUB_TRANSITION)
    {
        if(!Rogue_IsRunActive())
        {
            BeginRogueRun();
        }
    }
    else if(gMapHeader.mapLayoutId == LAYOUT_ROGUE_ADVENTURE_PATHS)
    {
        gRogueAdvPath.isOverviewActive = TRUE;
    }
    else if((gMapHeader.mapLayoutId == LAYOUT_ROGUE_AREA_ADVENTURE_ENTRANCE || gMapHeader.mapLayoutId == LAYOUT_ROGUE_HUB_ADVENTURE_ENTERANCE) && Rogue_IsRunActive())
    {
        Rogue_EndRun();
    }
    else if(gMapHeader.mapLayoutId == LAYOUT_ROGUE_AREA_SAFARI_ZONE_TUTORIAL)
    {
        // Generate starters now (Do it now, so config/pokedex settings can be used to limit starters moreso)
        struct StarterSelectionData starters = SelectStarterMons(FALSE);
        VarSet(VAR_ROGUE_STARTER0, starters.species[0]);
        VarSet(VAR_ROGUE_STARTER1, starters.species[1]);
        VarSet(VAR_ROGUE_STARTER2, starters.species[2]);

        FollowMon_SetGraphics(0, starters.species[0], starters.shinyState[0]);
        FollowMon_SetGraphics(1, starters.species[1], starters.shinyState[1]);
        FollowMon_SetGraphics(2, starters.species[2], starters.shinyState[2]);
    }

    if(Rogue_IsRunActive())
    {
        RogueToD_AddMinutes(60);
    }
    else
    {
        u16 specialState = VarGet(VAR_ROGUE_SPECIAL_MODE);

        if(specialState != ROGUE_SPECIAL_MODE_NONE)
        {
            if(specialState == ROGUE_SPECIAL_MODE_DECORATING)
            {
                // Maintain special state provided we're still in any player home area
                bool8 inHomeMap = RogueHub_IsPlayerBaseLayout(gMapHeader.mapLayoutId);

                if(!inHomeMap)
                    VarSet(VAR_ROGUE_SPECIAL_MODE, ROGUE_SPECIAL_MODE_NONE);
            }
            else
            {
                // Clear map state
                VarSet(VAR_ROGUE_SPECIAL_MODE, ROGUE_SPECIAL_MODE_NONE);
            }
        }


        // In the hub, clients just copy host state
        if(RogueMP_IsActive() && RogueMP_IsClient())
        {
            AGB_ASSERT(gRogueMultiplayer != NULL);
            RogueToD_SetTime(gRogueMultiplayer->gameState.hub.timeOfDay);
            RogueToD_SetSeason(gRogueMultiplayer->gameState.hub.season);
        }
        else
            RogueToD_AddMinutes(15);
    }
}

static void TryRandomanSpawn(u8 chance)
{
    if(Rogue_GetModeRules()->forceRandomanAlwaysActive || IsCurseActive(EFFECT_RANDOMAN_ALWAYS_SPAWN) || RogueRandomChance(chance, OVERWORLD_FLAG))
    {
        // Enable random trader
        FlagClear(FLAG_ROGUE_RANDOM_TRADE_DISABLED);

        // Update tracking flags
        FlagSet(FLAG_ROGUE_RANDOM_TRADE_WAS_ACTIVE);
    }
    else
    {
        FlagSet(FLAG_ROGUE_RANDOM_TRADE_DISABLED);

        FlagClear(FLAG_ROGUE_RANDOM_TRADE_WAS_ACTIVE);
    }
}

static void TryOptionalRandomanSpawn()
{
    if(IsCurseActive(EFFECT_RANDOMAN_ROUTE_SPAWN))
    {
        if(gRogueRun.hasPendingRivalBattle)
        {
            // Force off in scenario where rival would be here
            FlagSet(FLAG_ROGUE_RANDOM_TRADE_DISABLED);

            FlagClear(FLAG_ROGUE_RANDOM_TRADE_WAS_ACTIVE);
        }
        else
        {
            TryRandomanSpawn(20);
        }
    }
}

// Kleen | The visitor is separate from the grass. Report the families the
// player can actually meet, once per active PC entry even if two evolutions
// rolled together. A detection is a chance to meet the Unique, not a catch.
static u8 NotifyTrackedEncounters(u16 visitor)
{
    struct UniqueMon *seen[DYNAMIC_UNIQUE_MON_COUNT];
    u8 i, j, found = 0;
    u8 count = GetCurrentWildEncounterCount();

    for (i = 0; i <= count; ++i)
    {
        u16 species = i == 0 ? visitor : GetWildGrassEncounter(i - 1);
        struct UniqueMon *entry;
        if (species == SPECIES_NONE)
            continue;
        entry = RogueGift_FindUnique(species);
        if (!entry)
            continue;
        for (j = 0; j < found && seen[j] != entry; ++j)
            ;
        if (j == found)
        {
            seen[found++] = entry;
            Rogue_PushPopup_UniquePokemonDetected(species);
        }
    }
    return found;
}

void Rogue_OnSetWarpData(struct WarpData *warp)
{
    if(warp->mapGroup == MAP_GROUP(ROGUE_HUB) && warp->mapNum == MAP_NUM(ROGUE_HUB))
    {
        // Warping back to hub must be intentional
        return;
    }
    else if(warp->mapGroup == MAP_GROUP(ROGUE_BOSS_VICTORY_LAP) && warp->mapNum == MAP_NUM(ROGUE_BOSS_VICTORY_LAP))
    {
        // Never override this warp
        return;
    }
    else if(warp->mapGroup == MAP_GROUP(ROGUE_BOSS_FINAL) && warp->mapNum == MAP_NUM(ROGUE_BOSS_FINAL))
    {
        // Never override this warp
        return;
    }
    else if(warp->mapGroup == MAP_GROUP(ROGUE_AREA_ADVENTURE_ENTRANCE) && warp->mapNum == MAP_NUM(ROGUE_AREA_ADVENTURE_ENTRANCE))
    {
        // Warping back to hub must be intentional
        return;
    }
    else if(warp->mapGroup == MAP_GROUP(ROGUE_HUB_ADVENTURE_ENTERANCE) && warp->mapNum == MAP_NUM(ROGUE_HUB_ADVENTURE_ENTERANCE))
    {
        // Warping back to hub must be intentional
        return;
    }
    else if(warp->mapGroup == MAP_GROUP(ROGUE_ADVENTURE_PATHS) && warp->mapNum == MAP_NUM(ROGUE_ADVENTURE_PATHS))
    {
        // Ensure the run has started if we're trying to directly warp into the paths screen
        if(!Rogue_IsRunActive())
        {
            BeginRogueRun();
        }
    }
    else if(warp->warpId != 0 && warp->mapGroup == gSaveBlockWorldPtr->location.mapGroup && warp->mapNum == gSaveBlockWorldPtr->location.mapNum)  /* FOUR_SAVE_BLOCKS */
    {
        // Allow warping to non-0 warps within the same ID
        if(warp->warpId == WARP_ID_MAP_START)
        {
            // Warp back to start of map
            warp->warpId = 0;
        }
        return;
    }

    FlagClear(FLAG_ROGUE_MAP_EVENT);

    // Weird edge case fix for gyms
    VarSet(VAR_ROGUE_ALWAYS_ZERO, 0);

    // Reset preview data
    gRogueLocal.encounterPreview.count = 0;  /* FIELD_PALETTE_LIMITS START_MENU_ICONS */

    if(Rogue_IsRunActive())
    {
        u8 warpType = RogueAdv_OverrideNextWarp(warp);

        if(warpType == ROGUE_WARP_TO_ADVPATH)
        {
        }
        else if(warpType == ROGUE_WARP_TO_ROOM)
        {
            ++gRogueRun.enteredRoomCounter;

            FlagSet(FLAG_ROGUE_TERA_ORB_CHARGED);

            // Grow berries based on progress in runs (This will grow in run berries and hub berries)
            BerryTreeTimeUpdate(120);

            VarSet(VAR_ROGUE_DESIRED_WEATHER, WEATHER_NONE);

            // We're warping into a valid map
            // We've already set the next room type so adjust the scaling now
            switch(gRogueAdvPath.currentRoomType)
            {
                case ADVPATH_ROOM_RESTSTOP:
                {
                    FlagSet(FLAG_ROGUE_DAYCARE_PHONE_CHARGED);
                    FlagSet(FLAG_ROGUE_COURIER_READY);
                    FlagClear(FLAG_ROGUE_VENDING_MACHINE_USED);
                    TryRandomanSpawn(33);
                    break;
                }

                case ADVPATH_ROOM_ROUTE:
                {
                    u8 weatherChance = 5 + 20 * gRogueAdvPath.currentRoomParams.perType.route.difficulty;

                    gRogueRun.currentRouteIndex = gRogueAdvPath.currentRoomParams.roomIdx;

                    RandomiseWildEncounters();
                    ResetTrainerBattles();
                    RandomiseBerryTrees();
                    RandomiseEnabledTrainers();
                    RandomiseEnabledItems();
                    TryOptionalRandomanSpawn();

                    if(Rogue_GetCurrentDifficulty() != 0 && RogueRandomChance(weatherChance, OVERWORLD_FLAG))
                    {
                        u8 randIdx = RogueRandomRange(ARRAY_COUNT(gRogueRouteTable.routes[gRogueRun.currentRouteIndex].wildTypeTable), OVERWORLD_FLAG);
                        u16 chosenType = gRogueRouteTable.routes[gRogueRun.currentRouteIndex].wildTypeTable[randIdx];
                        u16 weatherType = gRogueTypeWeatherTable[chosenType];

                        VarSet(VAR_ROGUE_DESIRED_WEATHER, weatherType);
                    }

                    NotifyTrackedEncounters(SPECIES_NONE);
                    break;
                }

                case ADVPATH_ROOM_TEAM_HIDEOUT:
                {
                    gRogueRun.currentRouteIndex = gRogueAdvPath.currentRoomParams.roomIdx;

                    ResetTrainerBattles();
                    RandomiseEnabledTrainers();
                    RandomiseEnabledItems();
                    TryOptionalRandomanSpawn();

                    FlagClear(FLAG_ROGUE_TEAM_BOSS_DISABLED);

                    VarSet(VAR_ROGUE_DESIRED_WEATHER, Rogue_GetTrainerWeather(gRogueRun.teamBossTrainerNum));
                    break;
                }

                case ADVPATH_ROOM_BOSS:
                {
                    u16 trainerNum;
                    trainerNum = gRogueAdvPath.currentRoomParams.perType.boss.trainerNum;
                    gRogueLocal.rngSeedToRestore = gRngRogueValue;

                    gRogueRun.currentLevelOffset = 0;
                    RandomiseEnabledTrainers();
                    RandomiseEnabledItems();

                    VarSet(VAR_OBJ_GFX_ID_0, Rogue_GetTrainerObjectEventGfx(trainerNum));
                    VarSet(VAR_ROGUE_DESIRED_WEATHER, Rogue_GetTrainerWeather(trainerNum));

                    VarSet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA, trainerNum);
                    VarSet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA1, Rogue_GetTrainerTypeAssignment(trainerNum));

                    // Restore seed so it's predictable and we can reliably generate gym team in other encounters
                    gRngRogueValue = gRogueLocal.rngSeedToRestore;
                    break;
                }

                case ADVPATH_ROOM_MINIBOSS:
                {
                    u16 trainerNum;
                    trainerNum = gRogueAdvPath.currentRoomParams.perType.miniboss.trainerNum;

                    RandomiseEnabledItems();

                    VarSet(VAR_OBJ_GFX_ID_0, Rogue_GetTrainerObjectEventGfx(trainerNum));
                    VarSet(VAR_ROGUE_DESIRED_WEATHER, Rogue_GetTrainerWeather(trainerNum));

                    VarSet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA, trainerNum);
                    VarSet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA1, Rogue_GetTrainerTypeAssignment(trainerNum));
                    break;
                }

                case ADVPATH_ROOM_LEGENDARY:
                {
                    u16 species = gRogueLegendaryEncounterInfo.mapTable[gRogueAdvPath.currentRoomParams.roomIdx].encounterId;
                    ResetSpecialEncounterStates();
                    ResetTrainerBattles();
                    VarSet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA, species);
                    FollowMon_SetGraphics(
                        0, 
                        species,
                        gRogueAdvPath.currentRoomParams.perType.legendary.shinyState
                    );
                    break;
                }

                case ADVPATH_ROOM_WILD_DEN:
                {
                    ResetSpecialEncounterStates();
                    VarSet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA, gRogueAdvPath.currentRoomParams.perType.wildDen.species);
                    
                    FollowMon_SetGraphics(
                        0, 
                        gRogueAdvPath.currentRoomParams.perType.wildDen.species, 
                        gRogueAdvPath.currentRoomParams.perType.wildDen.shinyState
                    );
                    break;
                }

                case ADVPATH_ROOM_HONEY_TREE:
                {
                    ResetSpecialEncounterStates();
                    VarSet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA, gRogueAdvPath.currentRoomParams.perType.honeyTree.species);

                    RandomiseWildEncounters();
                    
                    FollowMon_SetGraphics(
                        0, 
                        gRogueAdvPath.currentRoomParams.perType.honeyTree.species, 
                        gRogueAdvPath.currentRoomParams.perType.honeyTree.shinyState
                    );

                    NotifyTrackedEncounters(gRogueAdvPath.currentRoomParams.perType.honeyTree.species);

                    // Only clear the last scattered Pokeblock once we've actually entered the encounter
                    ClearHoneyTreePokeblock();
                    break;
                }

                case ADVPATH_ROOM_LAB:
                {
                    u8 i;
                    RandomiseCharmItems();

                    // Copy lab mons into enemy party, so we can send mons to the lab whilst being inside the lab
                    for(i = 0; i < LAB_MON_COUNT; ++i)
                    {
                        struct Pokemon* labMon = GetLabMon(i);
                        CopyMon(&gEnemyParty[i], labMon, sizeof(struct Pokemon));
                    }

                    VarSet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA, GetMonData(&gEnemyParty[0], MON_DATA_SPECIES, NULL));  /* MON_DATA_ACCESS */
                    VarSet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA1, GetMonData(&gEnemyParty[1], MON_DATA_SPECIES, NULL));
                    VarSet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA2, GetMonData(&gEnemyParty[2], MON_DATA_SPECIES, NULL));
                    break;
                }

                case ADVPATH_ROOM_DARK_DEAL:
                {
                    RandomiseCharmItems();
                    break;
                }

                case ADVPATH_ROOM_SHRINE:
                {
                    break;
                }

                case ADVPATH_ROOM_CATCHING_CONTEST:
                {
                    break;
                }

                case ADVPATH_ROOM_BATTLE_TOWER:
                {
                    u8 const battleWeather[] = 
                    {
                        WEATHER_NONE,
                        WEATHER_SUNNY,
                        WEATHER_SANDSTORM,
                        WEATHER_DROUGHT,
                        WEATHER_DOWNPOUR,
                        WEATHER_LEAVES,
                        WEATHER_RAIN_THUNDERSTORM,
                        WEATHER_PSYCHIC_FOG,
                        WEATHER_SNOW,
                        WEATHER_MISTY_FOG,
                    };

                    VarSet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA, RogueRandom());

                    if(Rogue_GetConfigRange(CONFIG_RANGE_TRAINER) != DIFFICULTY_LEVEL_EASY)
                        VarSet(VAR_ROGUE_DESIRED_WEATHER, battleWeather[RogueRandomRange(ARRAY_COUNT(battleWeather), 0)]);

                    ResetTrainerBattles();
                    RandomiseEnabledTrainers();
                    break;
                }

                case ADVPATH_ROOM_BATTLE_SIM:
                {
                    break;
                }

                case ADVPATH_ROOM_GAMESHOW:
                {
                    // Kleen | Roll once at room entry, before the game builds
                    // the object list. Resuming the map or viewing a prize
                    // must not reroll it or advance the run's random stream.
                    RandomiseEnabledItems();
                    break;
                }

                case ADVPATH_ROOM_SIGN:
                {
                    u8 i;
                    u16 strongestSpecies = SPECIES_NONE;
                    u16 trainerNum = gRogueRun.bossTrainerNums[Rogue_GetCurrentDifficulty()];

                    SetupTrainerBattleInternal(trainerNum);
                    Rogue_CreateTrainerParty(trainerNum, gEnemyParty, PARTY_SIZE, TRUE);
                    gRngRogueValue = gRogueLocal.rngSeedToRestore;

                    for(i = 0; i < PARTY_SIZE; ++i)
                    {
                        u16 species = GetMonData(&gEnemyParty[i], MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS */
                        if(species != SPECIES_NONE)
                        {
                            if(strongestSpecies == SPECIES_NONE || RoguePokedex_GetSpeciesBST(species) > RoguePokedex_GetSpeciesBST(strongestSpecies))
                                strongestSpecies = species;
                        }
                    }

                    VarSet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA, GetMonData(&gEnemyParty[0], MON_DATA_SPECIES, NULL));
                    VarSet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA1, Rogue_GetTrainerTypeAssignment(trainerNum));
                    VarSet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA2, strongestSpecies);
                    break;
                }
            };

            // Update VARs
            VarSet(VAR_ROGUE_CURRENT_ROOM_IDX, gRogueRun.enteredRoomCounter);
            VarSet(VAR_ROGUE_CURRENT_LEVEL_CAP, Rogue_CalculateBossMonLvl());

            RogueQuest_OnTrigger(QUEST_TRIGGER_ENTER_ENCOUNTER);
        }
    }

    gRogueLocal.totalMoneySpentOnMap = 0;

    FollowMon_OnWarp();
}

void Rogue_ModifyMapHeader(struct MapHeader *mapHeader)
{
    // NOTE: This method shouldn't be used
    // For some reason editing the map header and repointing stuff messes with other collections in the header
    // e.g. repointing object events messes with the warps for some reason
}

void Rogue_ModifyMapWarpEvent(struct MapHeader *mapHeader, u8 warpId, struct WarpEvent *warp)
{
    RogueHub_ModifyMapWarpEvent(mapHeader, warpId, warp);
}

bool8 Rogue_AcceptMapConnection(struct MapHeader *mapHeader, const struct MapConnection *connection)
{
    if(!RogueHub_AcceptMapConnection(mapHeader, connection))
    {
        return FALSE;
    }

    return TRUE;
}

static bool8 IsHubMapGroup()
{
    return gSaveBlockWorldPtr->location.mapGroup == MAP_GROUP(ROGUE_HUB) || gSaveBlockWorldPtr->location.mapGroup == MAP_GROUP(ROGUE_AREA_HOME) || gSaveBlockWorldPtr->location.mapGroup == MAP_GROUP(ROGUE_INTERIOR_HOME);  /* FOUR_SAVE_BLOCKS */
}

static bool8 ShouldAdjustRouteObjectEvents()
{
    return gRogueAdvPath.currentRoomType == ADVPATH_ROOM_ROUTE || gRogueAdvPath.currentRoomType == ADVPATH_ROOM_TEAM_HIDEOUT || gRogueAdvPath.currentRoomType == ADVPATH_ROOM_BOSS
        || gRogueAdvPath.currentRoomType == ADVPATH_ROOM_BATTLE_TOWER
        || gRogueAdvPath.currentRoomType == ADVPATH_ROOM_GAMESHOW;
}

void Rogue_ModifyObjectEvents(struct MapHeader *mapHeader, bool8 loadingFromSave, struct ObjectEventTemplate *objectEvents, u8* objectEventCount, u8 objectEventCapacity)
{
    bool8 isLoadingSameMap = (gRogueLocal.recentObjectEventLoadedLayout == mapHeader->mapLayoutId);
    gRogueLocal.recentObjectEventLoadedLayout = mapHeader->mapLayoutId;

    // If we're in run and not trying to exit (gRogueAdvPath.currentRoomType isn't wiped at this point)
    if(Rogue_IsRunActive() && !IsHubMapGroup())
    {
        u8 originalObjectCount = *objectEventCount;

        if(mapHeader->mapLayoutId == LAYOUT_ROGUE_ADVENTURE_PATHS)
        {
            RogueAdv_ModifyObjectEvents(mapHeader, objectEvents, objectEventCount, objectEventCapacity);
        }
        else if(ShouldAdjustRouteObjectEvents() && !loadingFromSave)
        {
            u8 write, read;
            u16 trainerCounter;

            trainerCounter = 0;
            write = 0;
            read = 0;

            for(;read < originalObjectCount; ++read)
            {
                if(write != read)
                {
                    memcpy(&objectEvents[write], &objectEvents[read], sizeof(struct ObjectEventTemplate));
                }

                // Adjust trainers
                //
                if(objectEvents[write].trainerType == TRAINER_TYPE_NORMAL && objectEvents[write].trainerRange_berryTreeId != 0)
                {
                    u16 trainerIndex = trainerCounter++;
                    // Kleen | Extra placeholders must never read past the saved roster.
                    u16 trainerNum = trainerIndex < ROGUE_MAX_ACTIVE_TRAINER_COUNT
                        ? Rogue_GetDynamicTrainer(trainerIndex) : TRAINER_NONE;

                    // Don't increment write, if we're not accepting the trainer // RogueRandomChanceTrainer
                    if(trainerNum != TRAINER_NONE)
                    {
                        objectEvents[write].graphicsId = OBJ_EVENT_GFX_DYNAMIC_TRAINER_FIRST + trainerIndex;
                        objectEvents[write].flagId = 0;//FLAG_ROGUE_TRAINER0 + ;

                        // Accept this trainer
                        write++;
                    }
                }
                // Adjust items
                //
                else if(objectEvents[write].flagId >= FLAG_ROGUE_ITEM_START && objectEvents[write].flagId <= FLAG_ROGUE_ITEM_END)
                {
                    // Already decided this earlier
                    if(!FlagGet(objectEvents[write].flagId))
                    {
                        u16 idx = objectEvents[write].flagId - FLAG_ROGUE_ITEM_START;
                        u16 itemId = VarGet(VAR_ROGUE_ITEM_START + idx);

                        // Default to a greyed out pokeball
                        objectEvents[write].graphicsId = OBJ_EVENT_GFX_ITEM_POKE_BALL;

                        if(itemId == ITEM_RARE_CANDY)
                        {
                            objectEvents[write].graphicsId = OBJ_EVENT_GFX_ITEM_RARE_CANDY;
                        }
                        else if(itemId == ITEM_ESCAPE_ROPE)
                        {
                            objectEvents[write].graphicsId = OBJ_EVENT_GFX_ITEM_ESCAPE_ROPE;
                        }
#ifdef ROGUE_EXPANSION
                        else if(itemId >= ITEM_LONELY_MINT && itemId <= ITEM_SERIOUS_MINT)
                        {
                            objectEvents[write].graphicsId = OBJ_EVENT_GFX_ITEM_MINT;
                        }
                        else if((itemId >= ITEM_BUG_TERA_SHARD && itemId <= ITEM_WATER_TERA_SHARD) || itemId == ITEM_STELLAR_TERA_SHARD)
                        {
                            objectEvents[write].graphicsId = OBJ_EVENT_GFX_ITEM_TERA_SHARD;
                        }
#endif
                        else if(Rogue_IsEvolutionItem(itemId))
                        {
                            objectEvents[write].graphicsId = OBJ_EVENT_GFX_ITEM_EVO_STONE;
                        }
                        else
                        {
                            
                            switch (ItemId_GetPocket(itemId))
                            {
                            case POCKET_ITEMS:
                                // Kleen | Match the upstream treasure hint only
                                // for items with no field or battle use.
                                if (ItemId_GetFieldFunc(itemId) == ItemUseOutOfBattle_CannotUse
                                    && ItemId_GetBattleUsage(itemId) == 0)
                                    objectEvents[write].graphicsId = OBJ_EVENT_GFX_ITEM_TREASURE;
                                break;

                            case POCKET_HELD_ITEMS:
                                objectEvents[write].graphicsId = OBJ_EVENT_GFX_ITEM_HOLD_ITEM;
                                break;

                            case POCKET_MEDICINE:
                                objectEvents[write].graphicsId = OBJ_EVENT_GFX_ITEM_MEDICINE;
                                break;

                            case POCKET_POKE_BALLS:
                                objectEvents[write].graphicsId = OBJ_EVENT_GFX_ITEM_BALL;
                                break;

                            case POCKET_TM_HM:
                                if(itemId >= ITEM_TR01 && itemId <= ITEM_TR50)
                                    objectEvents[write].graphicsId = OBJ_EVENT_GFX_ITEM_SILVER_TM;
                                else
                                    objectEvents[write].graphicsId = OBJ_EVENT_GFX_ITEM_GOLD_TM;
                                break;
#ifdef ROGUE_EXPANSION
                            case POCKET_STONES:
                                if((itemId >= ITEM_RED_ORB && itemId <= ITEM_DIANCITE) || IS_ZA_STONE(itemId))  /* MEGA_ROSTER SPECIES_QUERY_BOUNDS */
                                    objectEvents[write].graphicsId = OBJ_EVENT_GFX_ITEM_MEGA_STONE;
                                else if(itemId >= ITEM_NORMALIUM_Z && itemId <= ITEM_ULTRANECROZIUM_Z)
                                    objectEvents[write].graphicsId = OBJ_EVENT_GFX_ITEM_Z_CRYSTAL;
                                else
                                    objectEvents[write].graphicsId = OBJ_EVENT_GFX_ITEM_HOLD_ITEM;
                                break;
#endif
                            }
                        }

                        // Accept this item
                        write++;
                    }
                }
                else
                {
                    // Accept all other types of object
                    write++;
                }
            }

            *objectEventCount = write;
        }

        // We need to reapply this as pending when loading from a save, as we would've already consumed it here
        if(loadingFromSave || isLoadingSameMap)
        {
            if(!FlagGet(FLAG_ROGUE_RIVAL_DISABLED))
                gRogueRun.hasPendingRivalBattle = TRUE;
        }

        // Attempt to find and activate the rival object
        FlagSet(FLAG_ROGUE_RIVAL_DISABLED);

        // Don't place rival battle on first encounter for first fight, otherwise place at earliest convenience :3
        if(Rogue_GetCurrentDifficulty() >= 1 || gRogueAdvPath.rooms[gRogueRun.adventureRoomId].coords.x < gRogueAdvPath.pathLength - 1)
        {
            if(gRogueRun.hasPendingRivalBattle)
            {
                u8 i;

                for(i = 0; i < originalObjectCount; ++i)
                {
                    // Found rival, so make visible and clear pending
                    if(objectEvents[i].flagId == FLAG_ROGUE_RIVAL_DISABLED)
                    {
                        const struct RogueTrainer* trainer = Rogue_GetTrainer(gRogueRun.rivalTrainerNum);

                        FlagClear(FLAG_ROGUE_RIVAL_DISABLED);
                        gRogueRun.hasPendingRivalBattle = FALSE; // TODO - Need to make sure this works when warping within a map e.g. rocket base?

                        if(trainer != NULL)
                        {
                            objectEvents[i].graphicsId = trainer->objectEventGfx;
                        }
                        break;
                    }
                }
            }
            // Place randoman where rival would be
            else if(IsCurseActive(EFFECT_RANDOMAN_ROUTE_SPAWN) && gRogueAdvPath.currentRoomType != ADVPATH_ROOM_RESTSTOP)
            {
                u8 i;

                for(i = 0; i < originalObjectCount; ++i)
                {
                    // Found rival, so make visible and clear pending
                    if(objectEvents[i].flagId == FLAG_ROGUE_RIVAL_DISABLED)
                    {
                        objectEvents[i].flagId = FLAG_ROGUE_RANDOM_TRADE_DISABLED;
                        objectEvents[i].graphicsId = OBJ_EVENT_GFX_CONTEST_JUDGE;
                        objectEvents[i].script = Rogue_Encounter_RestStop_RandomMan;
                        break;
                    }
                }
            }
        }

        // Look for team boss NPC and update
        if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_TEAM_HIDEOUT)
        {
            u8 i;
            
            for(i = 0; i < originalObjectCount; ++i)
            {
                // Found rival, so make visible and clear pending
                if(objectEvents[i].flagId == FLAG_ROGUE_TEAM_BOSS_DISABLED)
                {
                    const struct RogueTrainer* trainer = Rogue_GetTrainer(gRogueRun.teamBossTrainerNum);

                    if(trainer != NULL)
                    {
                        objectEvents[i].graphicsId = trainer->objectEventGfx;
                    }
                    break;
                }
            }
        }
    }
    else
    {
        if(RogueHub_IsPlayerBaseLayout(mapHeader->mapLayoutId))
        {
            RogueHub_ModifyPlayerBaseObjectEvents(mapHeader->mapLayoutId, loadingFromSave, objectEvents, objectEventCount, objectEventCapacity);
        }
    }
}

static void PushFaintedMonToLab(struct Pokemon* srcMon)
{
    u16 temp;
    struct Pokemon* destMon;
    u16 i = Random() % (LAB_MON_COUNT + 1);
    
    if(Rogue_IsCatchingContestActive())
    {
        // Don't send temp catching contest mons to the lab
        return;
    }

    if(i >= LAB_MON_COUNT)
    {
        // Ignore this fainted mon
        return;
    }

    destMon = GetLabMon(i);
    CopyMon(destMon, srcMon, sizeof(*destMon));

    temp = max(1, GetMonData(destMon, MON_DATA_MAX_HP, NULL) / 2);  /* MON_DATA_ACCESS */
    SetMonData(destMon, MON_DATA_HP, &temp);

    // Wipe EVs
    temp = 0;
    SetMonData(destMon, MON_DATA_HP_EV, &temp);
    SetMonData(destMon, MON_DATA_ATK_EV, &temp);
    SetMonData(destMon, MON_DATA_DEF_EV, &temp);
    SetMonData(destMon, MON_DATA_SPEED_EV, &temp);
    SetMonData(destMon, MON_DATA_SPATK_EV, &temp);
    SetMonData(destMon, MON_DATA_SPDEF_EV, &temp);
    CalculateMonStats(destMon);
}

void Rogue_CopyLabEncounterMonNickname(u16 index, u8* dst)
{
    AGB_ASSERT(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_LAB);

    if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_LAB)
    {
        if(index < LAB_MON_COUNT)
        {
            GetMonData(&gEnemyParty[index], MON_DATA_NICKNAME, dst);
            StringGet_Nickname(dst);
        }
    }
}

bool8 Rogue_GiveLabEncounterMon(u16 index)
{
    AGB_ASSERT(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_LAB);

    if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_LAB)
    {
        if(gPlayerPartyCount < PARTY_SIZE && index < LAB_MON_COUNT)
        {
            CopyMon(&gPlayerParty[gPlayerPartyCount], &gEnemyParty[index], sizeof(gPlayerParty[gPlayerPartyCount]));

            // Already in safari from? (Maybe should track index and then wipe here, as we could have higher priority)
            gPlayerParty[gPlayerPartyCount].rogueExtraData.isSafariIllegal = TRUE;

            gPlayerPartyCount = CalculatePlayerPartyCount();
            ResetFaintedLabMonAtSlot(index);
            return TRUE;
        }
    }

    return FALSE;
}

void RemoveMonAtSlot(u8 slot, bool8 keepItems, bool8 compactPartySlots)
{
    if(slot < gPlayerPartyCount)
    {
        if(GetMonData(&gPlayerParty[slot], MON_DATA_SPECIES, NULL) != SPECIES_NONE)  /* MON_DATA_ACCESS */
        {
            if(keepItems)
            {
                u16 heldItem = GetMonData(&gPlayerParty[slot], MON_DATA_HELD_ITEM, NULL);

                // Try to put held item back in bag
                if(heldItem != ITEM_NONE && AddBagItem(heldItem, 1))
                {
                    heldItem = ITEM_NONE;
                    SetMonData(&gPlayerParty[slot], MON_DATA_HELD_ITEM, &heldItem);
                }
            }

            // Forget about re-equipping the held item
            gRogueRun.partyHeldItems[slot] = ITEM_NONE;

            // Both a field release and making room for a catch remove a teammate.  [SAFARI_RETENTION]
            // Record it before the lab copy and slot clear. Temporary teams belong
            // to contests, simulations or the opposing trainer.
            if (Rogue_IsRunActive() && !gRogueLocal.hasUsePlayerTeamTempSave)
            {
                SaveBlockRogue_RecordRunDeparture(&gPlayerParty[slot]);  /* HUB_PARTNER_RETURN SAFARI_RETENTION FOUR_SAVE_BLOCKS */
                RogueSafari_PushLowPriorityMon(&gPlayerParty[slot]);
            }

            PushFaintedMonToLab(&gPlayerParty[slot]);

            ZeroMonData(&gPlayerParty[slot]);

            if(compactPartySlots)
            {
                CompactPartySlots();
                CalculatePlayerPartyCount();
            }
            
            if(Rogue_IsRunActive())
                IncrementGameStat(GAME_STAT_POKEMON_RELEASED);
        }
    }
}

static void CheckAndNotifyForFaintedMons()
{
    if(Rogue_IsRunActive())
    {
        u8 i;
        u8 faintedCount = 0;

        for(i = 0; i < PARTY_SIZE; ++i)
        {
            bool8 hasValidSpecies = GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL) != SPECIES_NONE;  /* MON_DATA_ACCESS */

            if(hasValidSpecies && GetMonData(&gPlayerParty[i], MON_DATA_HP, NULL) != 0)
            {
                // This mon is alive
            }
            else if(hasValidSpecies)
            {
                ++faintedCount;

                if(gRogueLocal.partyRememberedHealth[i] != 0) // todo - check this still works
                {
                    IncrementGameStat(GAME_STAT_POKEMON_FAINTED);
                }
            }
        }

        if(faintedCount != 0)
        {
            RogueQuest_OnTrigger(QUEST_TRIGGER_MON_FAINTED);
        }
    }
}

void RemoveAnyFaintedMons(bool8 keepItems)
{
    bool8 hasValidSpecies;
    u8 read;
    u8 write = 0;
    bool8 skipReleasing = FALSE;

    // Keep this override separate from difficulty, quest tracking and shop rules.
    if (KeepFaintedEnabled())  /* KEEP_FAINTED_RULES FOUR_SAVE_BLOCKS */
        return;

    if(Rogue_IsRunActive())
    {
        // If we're finished, we don't want to release any mons, just check if anything has fainted or not
        if(Rogue_GetCurrentDifficulty() >= ROGUE_MAX_BOSS_COUNT)
            skipReleasing = TRUE;

        // Don't release any fainted mons for final champ fight
        if(Rogue_UseFinalQuestEffects() && Rogue_GetCurrentDifficulty() >= ROGUE_FINAL_CHAMP_DIFFICULTY)
            skipReleasing = TRUE;

        // Leave all mons in party
        if(Rogue_IsVictoryLapActive())
            skipReleasing = TRUE;
    }

    if(!Rogue_ShouldReleaseFaintedMons())
        skipReleasing = TRUE;

    if(!skipReleasing)
    {
        for(read = 0; read < PARTY_SIZE; ++read)
        {
            hasValidSpecies = GetMonData(&gPlayerParty[read], MON_DATA_SPECIES, NULL) != SPECIES_NONE;  /* MON_DATA_ACCESS */

            if(hasValidSpecies && GetMonData(&gPlayerParty[read], MON_DATA_HP, NULL) != 0)
            {
                // This mon is alive

                // No need to do anything as this mon is in the correct slot
                if(write != read)
                {
                    CopyMon(&gPlayerParty[write], &gPlayerParty[read], sizeof(struct Pokemon));
                    ZeroMonData(&gPlayerParty[read]);
                }

                ++write;
            }
            else if(hasValidSpecies)
            {
                if(keepItems)
                {
                    // Dead so give back held item
                    u16 heldItem = GetMonData(&gPlayerParty[read], MON_DATA_HELD_ITEM, NULL);
                    if(heldItem != ITEM_NONE)
                        AddBagItem(heldItem, 1);
                }

                if (!gRogueLocal.hasUsePlayerTeamTempSave)
                    SaveBlockRogue_RecordRunDeparture(&gPlayerParty[read]);  /* HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
                // Only push mons if run is active
                if(Rogue_IsRunActive() && !Rogue_IsVictoryLapActive())
                {
                    RogueSafari_PushMon(&gPlayerParty[read]);
                }

                if(Rogue_IsRunActive())
                    IncrementGameStat(GAME_STAT_POKEMON_RELEASED);

                PushFaintedMonToLab(&gPlayerParty[read]);

                ZeroMonData(&gPlayerParty[read]);
            }
        }
    }

    gPlayerPartyCount = CalculatePlayerPartyCount();
}

// Rogue borrows entire teams for simulations and party swaps. These buffers  [EVEN_DOUBLE_TEAMS]
// have no relationship to replay data or the persistent hub return party.
EWRAM_DATA static struct Pokemon sTemporaryPlayerParty[PARTY_SIZE] = {0};
EWRAM_DATA static struct Pokemon sTemporaryEnemyParty[PARTY_SIZE] = {0};

static void TempSavePlayerTeam()
{
    u8 i;
    struct Pokemon* tempParty = sTemporaryPlayerParty;
    AGB_ASSERT(!gRogueLocal.hasUsePlayerTeamTempSave);

    for(i = 0; i < PARTY_SIZE; ++i)
        CopyMon(&tempParty[i], &gPlayerParty[i], sizeof(struct Pokemon));

    gRogueLocal.hasUsePlayerTeamTempSave = TRUE;
}

static void TempRestorePlayerTeam()
{
    u8 i;
    struct Pokemon* tempParty = sTemporaryPlayerParty;  /* EVEN_DOUBLE_TEAMS */
    AGB_ASSERT(gRogueLocal.hasUsePlayerTeamTempSave);

    for(i = 0; i < PARTY_SIZE; ++i)
        CopyMon(&gPlayerParty[i], &tempParty[i], sizeof(struct Pokemon));

    CalculatePlayerPartyCount();
    gRogueLocal.hasUsePlayerTeamTempSave = FALSE;
}

static void ClearPlayerTeam()
{
    u8 i;

    for(i = 0; i < PARTY_SIZE; ++i)
        ZeroMonData(&gPlayerParty[i]);

    CalculatePlayerPartyCount();
}

static void TempSaveEnemyTeam()
{
    u8 i;
    struct Pokemon* tempParty = sTemporaryEnemyParty;  /* EVEN_DOUBLE_TEAMS */
    AGB_ASSERT(!gRogueLocal.hasUseEnemyTeamTempSave);

    for(i = 0; i < PARTY_SIZE; ++i)
        CopyMon(&tempParty[i], &gEnemyParty[i], sizeof(struct Pokemon));

    gRogueLocal.hasUseEnemyTeamTempSave = TRUE;
}

static void UNUSED TempRestoreEnemyTeam()
{
    u8 i;
    struct Pokemon* tempParty = sTemporaryEnemyParty;  /* EVEN_DOUBLE_TEAMS */
    AGB_ASSERT(gRogueLocal.hasUseEnemyTeamTempSave);

    for(i = 0; i < PARTY_SIZE; ++i)
        CopyMon(&gEnemyParty[i], &tempParty[i], sizeof(struct Pokemon));

    CalculateEnemyPartyCount();
    gRogueLocal.hasUseEnemyTeamTempSave = FALSE;
}

// Kleen | Mastery is shared by an evolution family. Only the current form
// determines whether that unlock is usable. A live G-Max form is its own
// target and would fail the normal change-to-a-different-species check.
enum RogueGmaxStatus Rogue_GetGmaxStatus(u16 species, bool32 hasFactor)
{
    if (species == SPECIES_NONE || species >= SPECIES_EGG || !IsDynamaxEnabled()
        || gSpeciesInfo[species].isMegaEvolution)
        return ROGUE_GMAX_UNAVAILABLE;
    if (gSpeciesInfo[species].isGigantamax)
        return ROGUE_GMAX_FACTOR;
    if (!DoesSpeciesHaveFormChangeMethod(species, FORM_CHANGE_BATTLE_GIGANTAMAX))
        return ROGUE_GMAX_UNAVAILABLE;
    if (hasFactor)
        return ROGUE_GMAX_FACTOR;
    return RogueQuest_GetMonMasteryFlag(species) ? ROGUE_GMAX_MASTERY : ROGUE_GMAX_CAN_UNLOCK;
}

// Kleen | Check again after the Yes/No prompt. A duplicate unlock or a
// missing item must leave both the Pokémon and the bag untouched.
bool32 Rogue_TryGiveMaxMushroom(struct Pokemon *mon)
{
    u16 species = GetMonData(mon, MON_DATA_SPECIES_OR_EGG, NULL);
    u8 factor = TRUE;
    if (Rogue_GetGmaxStatus(species, GetMonData(mon, MON_DATA_GIGANTAMAX_FACTOR, NULL)) != ROGUE_GMAX_CAN_UNLOCK
        || !RemoveBagItem(ITEM_MAX_MUSHROOMS, 1))
        return FALSE;
    SetMonData(mon, MON_DATA_GIGANTAMAX_FACTOR, &factor);
    SaveBlockRogue_RecordRunGmaxUnlock(mon);
    return TRUE;
}

// Kleen | Check and spend the same trainer's items in partner battles.
bool32 Rogue_IsPlayerGimmickUser(u32 battler)
{
    u32 position = GetBattlerPosition(battler);
    return position == B_POSITION_PLAYER_LEFT
        || (position == B_POSITION_PLAYER_RIGHT && IsPartnerMonFromSameTrainer(battler));
}

// Kleen | The two encounter flags also drive opposing team generation.
// An expanded player setting must never give a route trainer a boss team.
bool32 Rogue_CanUseBattleGimmick(u32 battler, u16 keyItem)
{
    bool32 player = Rogue_IsPlayerGimmickUser(battler);
    u32 scope = player ? GetGimmickScope() : GIMMICK_SCOPE_NORMAL;

    if (player)
    {
        if (gBattleTypeFlags & (BATTLE_TYPE_SAFARI | BATTLE_TYPE_WALLY_TUTORIAL))
            return FALSE;
        if ((scope == GIMMICK_SCOPE_TRAINERS || scope == GIMMICK_SCOPE_KEY)
            && !(gBattleTypeFlags & BATTLE_TYPE_TRAINER))
            return FALSE;
        if (scope == GIMMICK_SCOPE_KEY
            && (gTrainerBattleOpponent_A >= gRogueTrainerCount || !Rogue_IsKeyTrainer(gTrainerBattleOpponent_A)))
            return FALSE;
        if (!CheckBagHasItem(keyItem, 1))
            return FALSE;
        if (keyItem == ITEM_TERA_ORB && B_FLAG_TERA_ORB_CHARGED
            && !UnlimitedTeraOrb() && !FlagGet(B_FLAG_TERA_ORB_CHARGED))
            return FALSE;
    }

    if (keyItem != ITEM_DYNAMAX_BAND && keyItem != ITEM_TERA_ORB)
        return TRUE;

    if (scope != GIMMICK_SCOPE_NORMAL)
    {
        // With mixing disabled, keep one choice for the entire encounter.
        // Never reroll when the cursor moves, the partner acts or a mon switches.
        if (AllowAllGimmicks() || !CheckBagHasItem(keyItem == ITEM_DYNAMAX_BAND ? ITEM_TERA_ORB : ITEM_DYNAMAX_BAND, 1))
            return TRUE;
        return (keyItem == ITEM_DYNAMAX_BAND) == gRogueLocal.playerPrefersDynamax;
    }

    // Normal retains the game's existing player Orb rules. The Tera
    // encounter flag controls the trainer's plan, not the player's charge.
    if (keyItem == ITEM_DYNAMAX_BAND)
        return FlagGet(FLAG_ROGUE_DYNAMAX_BATTLE)
            && (AllowAllGimmicks() || !FlagGet(FLAG_ROGUE_TERASTALLIZE_BATTLE));
    return AllowAllGimmicks() || !FlagGet(FLAG_ROGUE_DYNAMAX_BATTLE);
}

static bool8 AllowBattleGimics(u16 trainerNum, bool8 keyBattlesOnly)
{
    if(Rogue_IsRunActive())
    {
        // Always enable for key trainer
        if(Rogue_IsKeyTrainer(trainerNum))
            return TRUE;
        else if(!keyBattlesOnly)
            return RogueRandomChance(33, 0); // Only a chance?
        else
            return FALSE;
    }
    else
        return TRUE;
}

static void SetupTrainerBattleInternal(u16 trainerNum)
{
    bool8 shouldDoubleBattle = FALSE;
    gRogueLocal.hasBattleEventOccurred = FALSE;

    // Apply trainer specific seed
    // (seed regular RNG so the internal mon stats are always the same)
    gRogueLocal.rngSeedToRestore = gRngRogueValue;
    gRogueLocal.rngToRestore = gRngValue;
    gRogueLocal.rng2ToRestore = gRng2Value;
    
    SeedRogueRng(RogueRandom() + (trainerNum ^ RogueRandom()));
    SeedRng(RogueRandom() + (trainerNum ^ RogueRandom()));
    SeedRng2(RogueRandom() + (trainerNum ^ RogueRandom()));

    // enable dyanmax for this fight
    if(IsDynamaxEnabled() && AllowBattleGimics(trainerNum, TRUE))
        FlagSet(FLAG_ROGUE_DYNAMAX_BATTLE);
    else
        FlagClear(FLAG_ROGUE_DYNAMAX_BATTLE);

    // enable tera for this fight
    if(IsTerastallizeEnabled() && AllowBattleGimics(trainerNum, FALSE))
        FlagSet(FLAG_ROGUE_TERASTALLIZE_BATTLE);
    else
        FlagClear(FLAG_ROGUE_TERASTALLIZE_BATTLE);

    // Kleen | Keep the original coin toss and RNG sequence by default.
    // A wider player scope can also offer the Band in ordinary trainer battles.
    gRogueLocal.playerPrefersDynamax = FALSE;
    if (!AllowAllGimmicks())
    {
        if (FlagGet(FLAG_ROGUE_DYNAMAX_BATTLE) && FlagGet(FLAG_ROGUE_TERASTALLIZE_BATTLE))
        {
            if (RogueRandom() % 2)
                FlagClear(FLAG_ROGUE_DYNAMAX_BATTLE);
            else
                FlagClear(FLAG_ROGUE_TERASTALLIZE_BATTLE);
            gRogueLocal.playerPrefersDynamax = FlagGet(FLAG_ROGUE_DYNAMAX_BATTLE);
        }
        else if (GetGimmickScope() >= GIMMICK_SCOPE_TRAINERS && IsDynamaxEnabled() && IsTerastallizeEnabled())
            gRogueLocal.playerPrefersDynamax = RogueRandom() % 2;
    }

    switch(Rogue_GetConfigRange(CONFIG_RANGE_BATTLE_FORMAT))
    {
        case BATTLE_FORMAT_SINGLES:
            shouldDoubleBattle = FALSE;
            break;

        case BATTLE_FORMAT_DOUBLES:
            shouldDoubleBattle = TRUE;
            break;

        case BATTLE_FORMAT_MIXED:
            shouldDoubleBattle = (RogueRandom() % 2);
            break;

        default:
            AGB_ASSERT(FALSE);
            break;
    }

    if(Rogue_IsExpTrainer(trainerNum))
        shouldDoubleBattle = FALSE;

    if(shouldDoubleBattle) //NoOfApproachingTrainers != 2 
    {
        // The party generator rounds up the enemy total for doubles.  [EVEN_DOUBLE_TEAMS]
        if(gPlayerPartyCount >= 2) // gEnemyPartyCount >= 2
        {
             // Force double?
            gBattleTypeFlags |= BATTLE_TYPE_DOUBLE;
        }
    }
}

void Rogue_Battle_StartTrainerBattle(void)
{
    gRogueLocal.hasBattleInputStarted = FALSE;

    // Remove soft level cap
    if(Rogue_IsExpTrainer(gTrainerBattleOpponent_A))
        gRogueRun.currentLevelOffset = 0;

    SetupTrainerBattleInternal(gTrainerBattleOpponent_A);

    RememberPartyHeldItems();
    RememberPartyHealth();

    if(Rogue_IsBattleSimTrainer(gTrainerBattleOpponent_A))
    {
        TempSavePlayerTeam();
        ClearPlayerTeam();
    }
    
    if(Rogue_IsRunActive())
    {
        IncrementGameStat(GAME_STAT_TOTAL_BATTLES);
        IncrementGameStat(GAME_STAT_TRAINER_BATTLES);

        if(Rogue_IsRivalTrainer(gTrainerBattleOpponent_A))
            IncrementGameStat(GAME_STAT_RIVAL_BATTLES);
    }

    RogueQuest_OnTrigger(QUEST_TRIGGER_TRAINER_BATTLE_START);
}

void Rogue_Battle_RestoreTrainerSeed(void)  /* EVEN_DOUBLE_TEAMS */
{
    gRngRogueValue = gRogueLocal.rngSeedToRestore;
}

void Rogue_Battle_TrainerTeamReady(void)
{
    if(Rogue_IsFinalQuestFinalBoss())
    {
        u32 temp;
        u8 i, j;
        struct Pokemon* tempPlayerParty = sTemporaryPlayerParty;  /* EVEN_DOUBLE_TEAMS */
        struct Pokemon* tempEnemyParty = sTemporaryEnemyParty;

        // Now swap teams but the player's team keeps it's IVs/EVs and the EnemyTeam keeps it's IVs/EVs
        TempSavePlayerTeam();
        TempSaveEnemyTeam();

        // Heal player's mons before swapping them over
        HealPlayerParty();

        for(i = 0; i < PARTY_SIZE; ++i)
        {
            CopyMon(&gEnemyParty[i], &gPlayerParty[i], sizeof(struct Pokemon));
            CopyMon(&gPlayerParty[i], &tempEnemyParty[i], sizeof(struct Pokemon));

            // Maintain IVs/EVs on swapped mons
            for(j = 0; j < NUM_STATS; ++j)
            {
                temp = GetMonData(&tempPlayerParty[i], MON_DATA_HP_IV + j, NULL);  /* MON_DATA_ACCESS */
                SetMonData(&gPlayerParty[i], MON_DATA_HP_IV + j, &temp);
                temp = GetMonData(&tempPlayerParty[i], MON_DATA_HP_EV + j, NULL);
                SetMonData(&gPlayerParty[i], MON_DATA_HP_EV + j, &temp);

                temp = GetMonData(&tempEnemyParty[i], MON_DATA_HP_IV + j, NULL);
                SetMonData(&gEnemyParty[i], MON_DATA_HP_IV + j, &temp);
                temp = GetMonData(&tempEnemyParty[i], MON_DATA_HP_EV + j, NULL);
                SetMonData(&gEnemyParty[i], MON_DATA_HP_EV + j, &temp);
            }

            // Make sure everything is lvl 100
            temp = Rogue_ModifyExperienceTables(gRogueSpeciesInfo[GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL)].growthRate, MAX_LEVEL);
            SetMonData(&gPlayerParty[i], MON_DATA_EXP, &temp);
    
            temp = Rogue_ModifyExperienceTables(gRogueSpeciesInfo[GetMonData(&gEnemyParty[i], MON_DATA_SPECIES, NULL)].growthRate, MAX_LEVEL);
            SetMonData(&gEnemyParty[i], MON_DATA_EXP, &temp);
            
            CalculateMonStats(&gPlayerParty[i]);
            CalculateMonStats(&gEnemyParty[i]);
        }

        CalculatePlayerPartyCount();
        CalculateEnemyPartyCount();
        // The swap can replace an even generated team with an odd player team.  [EVEN_DOUBLE_TEAMS]
        Rogue_CompleteDoubleBattleParty(gTrainerBattleOpponent_A);
    }

    // Kleen | The start hook runs before the trainer party exists. Capture
    // both actual teams here, including champion rivals and the final swap.
    if (Rogue_IsRunActive() && !Rogue_IsVictoryLapActive()
        && Rogue_GetCurrentDifficulty() < ROGUE_MAX_BOSS_COUNT
        && gTrainerBattleOpponent_A == gRogueRun.bossTrainerNums[Rogue_GetCurrentDifficulty()]
        && (Rogue_IsBossTrainer(gTrainerBattleOpponent_A)
            || (Rogue_IsRivalTrainer(gTrainerBattleOpponent_A)
                && Rogue_GetCurrentDifficulty() >= ROGUE_CHAMP_START_DIFFICULTY)))
        Rogue_RecordBossBattle(Rogue_GetCurrentDifficulty());

    // Can restore the seed now
    Rogue_Battle_RestoreTrainerSeed();
    gRngValue = gRogueLocal.rngToRestore;
    gRng2Value = gRogueLocal.rng2ToRestore;
}

static bool32 IsPlayerDefeated(u32 battleOutcome)
{
    switch (battleOutcome)
    {
    case B_OUTCOME_LOST:
    case B_OUTCOME_FORFEITED:
    case B_OUTCOME_DREW:
        return TRUE;
    case B_OUTCOME_WON:
    case B_OUTCOME_RAN:
    case B_OUTCOME_PLAYER_TELEPORTED:
    case B_OUTCOME_MON_FLED:
    case B_OUTCOME_CAUGHT:
        return FALSE;
    default:
        return FALSE;
    }
}

static bool32 DidPlayerRun(u32 battleOutcome)
{
    switch (battleOutcome)
    {
    case B_OUTCOME_RAN:
    case B_OUTCOME_PLAYER_TELEPORTED:
    case B_OUTCOME_MON_FLED:
        return TRUE;
    default:
        return FALSE;
    }
}

static bool32 DidPlayerCatch(u32 battleOutcome)
{
    switch (battleOutcome)
    {
    case B_OUTCOME_CAUGHT:
        return TRUE;
    default:
        return FALSE;
    }
}

static bool32 DidCompleteWildChain(u32 battleOutcome)
{
    switch (battleOutcome)
    {
    case B_OUTCOME_WON:
        return TRUE;
    }

    return FALSE;
}

static bool32 DidFailWildChain(u32 battleOutcome, u16 species)
{
    switch (battleOutcome)
    {
    // If you catch anything, you end the chain
    case B_OUTCOME_CAUGHT:
        return TRUE;
    }

    // If we fail a battle against the mon we're chaining, end the chain
    if(GetWildChainSpecies() == species)
    {
        switch (battleOutcome)
        {
        case B_OUTCOME_LOST:
        case B_OUTCOME_DREW:
        case B_OUTCOME_RAN:
        case B_OUTCOME_PLAYER_TELEPORTED:
        case B_OUTCOME_MON_FLED:
        case B_OUTCOME_FORFEITED:
        case B_OUTCOME_MON_TELEPORTED:
            return TRUE;
        }
    }

    return FALSE;
}

const u16 gNatureEvRewardStatTable[NUM_NATURES][NUM_STATS] =
{
                       // Hp  Atk Def Spd Sp.Atk Sp.Def
    [NATURE_HARDY]   = {  6,  2,  2,  4,  4,     4},
    [NATURE_LONELY]  = {  4,  6,  0,  4,  4,     4},
    [NATURE_BRAVE]   = {  4,  6,  4,  0,  4,     4},
    [NATURE_ADAMANT] = {  4,  6,  4,  4,  0,     4},
    [NATURE_NAUGHTY] = {  4,  6,  4,  4,  4,     0},
    [NATURE_BOLD]    = {  4,  0,  6,  4,  4,     4},
    [NATURE_DOCILE]  = {  6,  4,  4,  4,  2,     2},
    [NATURE_RELAXED] = {  4,  4,  6,  0,  4,     4},
    [NATURE_IMPISH]  = {  4,  4,  6,  4,  0,     4},
    [NATURE_LAX]     = {  4,  4,  6,  4,  4,     0},
    [NATURE_TIMID]   = {  4,  0,  4,  6,  4,     4},
    [NATURE_HASTY]   = {  4,  4,  0,  6,  4,     4},
    [NATURE_SERIOUS] = {  6,  2,  4,  4,  2,     4},
    [NATURE_JOLLY]   = {  4,  4,  4,  6,  0,     4},
    [NATURE_NAIVE]   = {  4,  4,  4,  6,  4,     0},
    [NATURE_MODEST]  = {  4,  0,  4,  4,  6,     4},
    [NATURE_MILD]    = {  4,  4,  0,  4,  6,     4},
    [NATURE_QUIET]   = {  4,  4,  4,  0,  6,     4},
    [NATURE_BASHFUL] = {  6,  4,  2,  4,  4,     2},
    [NATURE_RASH]    = {  4,  4,  4,  4,  6,     0},
    [NATURE_CALM]    = {  4,  0,  4,  4,  4,     6},
    [NATURE_GENTLE]  = {  4,  4,  0,  4,  4,     6},
    [NATURE_SASSY]   = {  4,  4,  4,  0,  4,     6},
    [NATURE_CAREFUL] = {  4,  4,  4,  4,  0,     6},
    [NATURE_QUIRKY]  = {  2,  4,  4,  4,  4,     4},
};

// Modified version of MonGainEVs
// Award EVs based on nature
static void MonGainRewardEVs(struct Pokemon *mon)
{
    u8 evs[NUM_STATS];
    u16 evIncrease;
    u16 totalEVs;
    u16 heldItem;
    u8 holdEffect;
    int i, multiplier;
    u8 stat;
    u8 bonus;
    u8 nature;

    heldItem = GetMonData(mon, MON_DATA_HELD_ITEM, 0);
    nature = GetNature(mon);

    holdEffect = ItemId_GetHoldEffect(heldItem);

    stat = ItemId_GetSecondaryId(heldItem);
    bonus = ItemId_GetHoldEffectParam(heldItem);
    totalEVs = 0;

    for (i = 0; i < NUM_STATS; i++)
    {
        evs[i] = GetMonData(mon, MON_DATA_HP_EV + i, 0);
        totalEVs += evs[i];
    }

    for (i = 0; i < NUM_STATS; i++)
    {
        if (totalEVs >= MAX_TOTAL_EVS)
            break;

        multiplier = 1;
        
        if(multiplier == 0)
            continue;

        evIncrease = gNatureEvRewardStatTable[nature][i];

#ifdef ROGUE_EXPANSION
        if (holdEffect == HOLD_EFFECT_POWER_ITEM && stat == i)
            evIncrease += bonus;
#endif

        if (holdEffect == HOLD_EFFECT_MACHO_BRACE)
            multiplier *= 2;

        evIncrease *= multiplier;

        if (totalEVs + (s16)evIncrease > MAX_TOTAL_EVS)
            evIncrease = ((s16)evIncrease + MAX_TOTAL_EVS) - (totalEVs + evIncrease);

        if (evs[i] + (s16)evIncrease > MAX_PER_STAT_EVS)
        {
            int val1 = (s16)evIncrease + MAX_PER_STAT_EVS;
            int val2 = evs[i] + evIncrease;
            evIncrease = val1 - val2;
        }

        evs[i] += evIncrease;
        totalEVs += evIncrease;
        SetMonData(mon, MON_DATA_HP_EV + i, &evs[i]);
    }
}

void EnableRivalEncounterIfRequired()
{
    u8 i;

    gRogueRun.hasPendingRivalBattle = FALSE;

    for(i = 0; i < ROGUE_RIVAL_MAX_ROUTE_ENCOUNTERS; ++i)
    {
        if(gRogueRun.rivalEncounterDifficulties[i] == Rogue_GetCurrentDifficulty())
        {
            gRogueRun.hasPendingRivalBattle = TRUE;
            return;
        }
    }
}

void Rogue_Battle_EndTrainerBattle(u16 trainerNum)
{
    if(Rogue_IsFinalQuestFinalBoss())
    {
        TempRestorePlayerTeam();
    }

    if(Rogue_IsBattleSimTrainer(trainerNum))
    {
        TempRestorePlayerTeam();
    }

    TryRestorePartyHeldItems(FALSE);
    FlagClear(FLAG_ROGUE_DYNAMAX_BATTLE);
    FlagClear(FLAG_ROGUE_TERASTALLIZE_BATTLE);
    CheckAndNotifyForFaintedMons();
    RogueQuest_OnTrigger(QUEST_TRIGGER_TRAINER_BATTLE_END);

    if(Rogue_IsRunActive())
    {
        bool8 isBossTrainer = Rogue_IsBossTrainer(trainerNum);

        if(Rogue_IsRivalTrainer(trainerNum) && Rogue_GetCurrentDifficulty() >= ROGUE_CHAMP_START_DIFFICULTY)
        {
            // If we fight rival in champ phase, it must've been a champ fight
            isBossTrainer = TRUE;
        }

        if(Rogue_IsVictoryLapActive() && IsPlayerDefeated(gBattleOutcome) != TRUE)
        {
            ++gRogueRun.victoryLapTotalWins;
            Rogue_PushPopup_VictoryLapProgress(Rogue_GetTrainerTypeAssignment(trainerNum), gRogueRun.victoryLapTotalWins);

            VarSet(VAR_TEMP_1, gRogueRun.victoryLapTotalWins);

            if(gRogueRun.victoryLapTotalWins == 5)
            {
                if(!CheckBagHasItem(ITEM_BATTLE_ITEM_CURSE, 1))
                {
                    AddBagItem(ITEM_BATTLE_ITEM_CURSE, 1);
                    Rogue_PushPopup_AddItem(ITEM_BATTLE_ITEM_CURSE, 1);
                }
            }
            else if(gRogueRun.victoryLapTotalWins == 15)
            {
                if(!CheckBagHasItem(ITEM_HEALING_FLASK, 1))
                {
                    AddBagItem(ITEM_HEALING_FLASK, 1);
                    Rogue_PushPopup_AddItem(ITEM_HEALING_FLASK, 1);
                }
            }
        }
        else
        {
            if (IsPlayerDefeated(gBattleOutcome) != TRUE && isBossTrainer)
            {
                u8 nextLevel;
                u8 prevLevel = Rogue_CalculateBossMonLvl();

                // Update badge for trainer card
                gRogueRun.completedBadges[Rogue_GetCurrentDifficulty()] = Rogue_GetTrainerTypeAssignment(trainerNum);

                if(gRogueRun.completedBadges[Rogue_GetCurrentDifficulty()] == TYPE_NONE)
                    gRogueRun.completedBadges[Rogue_GetCurrentDifficulty()] = TYPE_MYSTERY;

                // Increment difficulty
                Rogue_SetCurrentDifficulty(Rogue_GetCurrentDifficulty() + 1);
                nextLevel = Rogue_CalculateBossMonLvl();
                
                RogueQuest_OnTrigger(QUEST_TRIGGER_EARN_BADGE);

                gRogueRun.currentLevelOffset = nextLevel - prevLevel;
                gRogueRun.wildEncounters.roamerActiveThisPath = TRUE;

                if(Rogue_GetCurrentDifficulty() >= ROGUE_MAX_BOSS_COUNT)
                {
                    // Snapshot HoF team
                    Rogue_AddPartySnapshot();
                    UpdateTrainerCardMonIconsFromParty();

                    FlagSet(FLAG_IS_CHAMPION);
                    FlagSet(FLAG_ROGUE_RUN_COMPLETED);
                    RogueQuest_SetMonMasteryFlagFromParty();
                    RogueQuest_OnTrigger(QUEST_TRIGGER_ENTER_HALL_OF_FAME);
                    RogueQuest_OnTrigger(QUEST_TRIGGER_MISC_UPDATE);

                    // Increment stats
                    IncrementGameStat(GAME_STAT_RUN_WINS);
                    IncrementGameStat(GAME_STAT_CURRENT_RUN_WIN_STREAK);
                    SetGameStat(GAME_STAT_CURRENT_RUN_LOSS_STREAK, 0);

                    if(GetGameStat(GAME_STAT_CURRENT_RUN_WIN_STREAK) > GetGameStat(GAME_STAT_LONGEST_RUN_WIN_STREAK))
                        SetGameStat(GAME_STAT_LONGEST_RUN_WIN_STREAK, GetGameStat(GAME_STAT_CURRENT_RUN_WIN_STREAK));
                }
                else
                {
                    IncrementGameStat(GAME_STAT_TOTAL_BADGES);

                    // Increment stats
                    if(Rogue_GetCurrentDifficulty() <= ROGUE_ELITE_START_DIFFICULTY)
                        IncrementGameStat(GAME_STAT_GYM_BADGES);
                    else if(Rogue_GetCurrentDifficulty() <= ROGUE_CHAMP_START_DIFFICULTY)
                        IncrementGameStat(GAME_STAT_ELITE_BADGES);
                    else
                        IncrementGameStat(GAME_STAT_CHAMPION_BADGES);
                }

                FlagClear(FLAG_ROGUE_MYSTERIOUS_SIGN_KNOWN);
                VarSet(VAR_ROGUE_DIFFICULTY, Rogue_GetCurrentDifficulty());
                VarSet(VAR_ROGUE_FURTHEST_DIFFICULTY, max(Rogue_GetCurrentDifficulty(), VarGet(VAR_ROGUE_FURTHEST_DIFFICULTY)));

                EnableRivalEncounterIfRequired();
            }

            // Don't adjust soft cap for battle sim
            if(!Rogue_IsBattleSimTrainer(trainerNum))
            {
                // Adjust this after the boss reset
                if(gRogueRun.currentLevelOffset)
                {
                    u8 levelOffsetDelta = Rogue_GetModeRules()->levelOffsetInterval;
                    
                    if(levelOffsetDelta == 0)
                    {
                        // Apply default
                        levelOffsetDelta = 4;
                    }

                    // Every trainer battle drops level cap slightly
                    if(gRogueRun.currentLevelOffset < levelOffsetDelta)
                        gRogueRun.currentLevelOffset = 0;
                    else
                        gRogueRun.currentLevelOffset -= levelOffsetDelta;
                }
            }
        }

        if (IsPlayerDefeated(gBattleOutcome) != TRUE)
        {
            RemoveAnyFaintedMons(FALSE);
            
            if(isBossTrainer)
            {
                if(IsCurseActive(EFFECT_SNOWBALL_CURSES) && Rogue_GetCurrentDifficulty() < ROGUE_MAX_BOSS_COUNT)
                {
                    // Add new curse
                    u16 tempBuffer[5];
                    u16 tempBufferCount = 0;
                    u16 itemId = Rogue_NextCurseItem(tempBuffer, tempBufferCount++);

                    AddBagItem(itemId, 1);
                    Rogue_PushPopup_AddItem(itemId, 1);
                }
            }

            if(IsCurseActive(EFFECT_SNAG_TRAINER_MON) && !Rogue_IsBattleSimTrainer(trainerNum) && !Rogue_IsExpTrainer(trainerNum))
                gRogueLocal.hasPendingSnagBattle = TRUE;

            // Reward EVs based on nature
            if(Rogue_GetConfigToggle(CONFIG_TOGGLE_EV_GAIN))
            {
                u16 i;

                for(i = 0; i < gPlayerPartyCount; ++i)
                {
                    if(GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL) != SPECIES_NONE)  /* MON_DATA_ACCESS */
                    {
                        MonGainRewardEVs(&gPlayerParty[i]);
                        CalculateMonStats(&gPlayerParty[i]);
                    }
                }
            }
        }
    }
}

void Rogue_Battle_StartWildBattle(void)
{
    gRogueLocal.hasBattleInputStarted = FALSE;
    gRogueLocal.hasBattleEventOccurred = FALSE;
    RememberPartyHeldItems();
    RememberPartyHealth();

    // Kleen | Never carry a trainer's selection into a wild encounter.
    FlagClear(FLAG_ROGUE_DYNAMAX_BATTLE);
    gRogueLocal.playerPrefersDynamax = !AllowAllGimmicks() && GetGimmickScope() == GIMMICK_SCOPE_ALL
        && IsDynamaxEnabled() && IsTerastallizeEnabled() && (RogueRandom() % 2);

    // Kleen | Wild Tera permission belongs to this encounter only.
    // The orb's charge is tracked separately and survives this cleanup.
    if (IsTerastallizeEnabled())
        FlagSet(FLAG_ROGUE_TERASTALLIZE_BATTLE);
    else
        FlagClear(FLAG_ROGUE_TERASTALLIZE_BATTLE);

    RogueQuest_OnTrigger(QUEST_TRIGGER_WILD_BATTLE_START);

    if(Rogue_IsRunActive())
    {
        IncrementGameStat(GAME_STAT_TOTAL_BATTLES);
        IncrementGameStat(GAME_STAT_WILD_BATTLES);
    }
}

void Rogue_Battle_EndWildBattle(void)
{
    u16 wildSpecies = GetMonData(&gEnemyParty[0], MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS */

    TryRestorePartyHeldItems(TRUE);
    CheckAndNotifyForFaintedMons();
    RogueQuest_OnTrigger(QUEST_TRIGGER_WILD_BATTLE_END);

    FlagClear(FLAG_ROGUE_TERASTALLIZE_BATTLE);
    FlagClear(FLAG_ROGUE_IN_SNAG_BATTLE);

    if(DidCompleteWildChain(gBattleOutcome))
    {
        UpdateWildEncounterChain(wildSpecies);
        DebugPrintf("ShinyOdds n:%d odds:%d", GetWildChainCount(), GetEncounterChainShinyOdds(GetWildChainCount()));
    }
    else if(DidFailWildChain(gBattleOutcome, wildSpecies))
        UpdateWildEncounterChain(SPECIES_NONE);

    if(Rogue_IsRunActive())
    {
        if(DidPlayerCatch(gBattleOutcome))
        {
            IncrementGameStat(GAME_STAT_POKEMON_CAUGHT);

            if(IsMonShiny(&gEnemyParty[0]))
                IncrementGameStat(GAME_STAT_SHINIES_CAUGHT);

            if(RoguePokedex_IsSpeciesLegendary(wildSpecies))
                IncrementGameStat(GAME_STAT_LEGENDS_CAUGHT);

            if(Rogue_IsBattleRoamerMon(wildSpecies))
                IncrementGameStat(GAME_STAT_ROAMERS_CAUGHT);
        }

        if(gRogueRun.currentLevelOffset && !DidPlayerRun(gBattleOutcome))
        {
            u8 levelOffsetDelta = Rogue_GetModeRules()->levelOffsetInterval;
            
            if(levelOffsetDelta == 0)
            {
                // Apply default
                levelOffsetDelta = 4;
            }

            // Don't increase the level caps if we only caught the mon
            if(!DidPlayerCatch(gBattleOutcome))
            {
                // Every trainer battle drops level cap slightly
                if(gRogueRun.currentLevelOffset < levelOffsetDelta)
                    gRogueRun.currentLevelOffset = 0;
                else
                    gRogueRun.currentLevelOffset -= levelOffsetDelta;
            }
        }

        if(Rogue_IsBattleRoamerMon(wildSpecies))
        {
            if(gBattleOutcome == B_OUTCOME_CAUGHT || gBattleOutcome == B_OUTCOME_WON)
            {
                // Roamer is gone
                gRogueRun.wildEncounters.roamer.species = SPECIES_NONE;
            }
            else
            {
                if(gRogueRun.wildEncounters.roamer.species != wildSpecies)
                {
                    gRogueRun.wildEncounters.roamer.encounerCount = 0;
                    Rogue_PushPopup_RoamerPokemonActivated(wildSpecies);
                }
                else if(gRogueRun.wildEncounters.roamer.encounerCount < 10)
                    ++gRogueRun.wildEncounters.roamer.encounerCount;

                // Keep track of roamer
                gRogueRun.wildEncounters.roamer.species = wildSpecies;
                gRogueRun.wildEncounters.roamer.hpIV = GetMonData(&gEnemyParty[0], MON_DATA_HP_IV, NULL);  /* MON_DATA_ACCESS */
                gRogueRun.wildEncounters.roamer.attackIV = GetMonData(&gEnemyParty[0], MON_DATA_ATK_IV, NULL);
                gRogueRun.wildEncounters.roamer.defenseIV = GetMonData(&gEnemyParty[0], MON_DATA_DEF_IV, NULL);
                gRogueRun.wildEncounters.roamer.shinyFlag = GetMonData(&gEnemyParty[0], MON_DATA_IS_SHINY, NULL);
                gRogueRun.wildEncounters.roamer.speedIV = GetMonData(&gEnemyParty[0], MON_DATA_SPEED_IV, NULL);
                gRogueRun.wildEncounters.roamer.spAttackIV = GetMonData(&gEnemyParty[0], MON_DATA_SPATK_IV, NULL);
                gRogueRun.wildEncounters.roamer.spDefenseIV = GetMonData(&gEnemyParty[0], MON_DATA_SPDEF_IV, NULL);
                gRogueRun.wildEncounters.roamer.abilityNum = GetMonData(&gEnemyParty[0], MON_DATA_ABILITY_NUM, NULL);
                gRogueRun.wildEncounters.roamer.genderFlag = GetMonData(&gEnemyParty[0], MON_DATA_GENDER_FLAG, NULL);
                gRogueRun.wildEncounters.roamer.status = GetMonData(&gEnemyParty[0], MON_DATA_STATUS, NULL);
                gRogueRun.wildEncounters.roamer.hpPerc = (GetMonData(&gEnemyParty[0], MON_DATA_HP, NULL) * 100) / GetMonData(&gEnemyParty[0], MON_DATA_MAX_HP, NULL);
            }
        }

        if (IsPlayerDefeated(gBattleOutcome) != TRUE)
        {
            RemoveAnyFaintedMons(FALSE);
        }
    }
}

void Rogue_Safari_EndWildBattle(void)
{
    if(VarGet(VAR_ROGUE_INTRO_STATE) == ROGUE_INTRO_STATE_CATCH_MON)
    {
        if(gBattleOutcome == B_OUTCOME_CAUGHT)
        {
            u8 i;

            for(i = 0; i < gSaveBlockWorldPtr->objectEventTemplatesCount; ++i)  /* FOUR_SAVE_BLOCKS */
            {
                // Hide all the mons and the NPC
                if(gSaveBlockWorldPtr->objectEventTemplates[i].graphicsId == OBJ_EVENT_GFX_MISC_RUIN_MANIAC || (gSaveBlockWorldPtr->objectEventTemplates[i].graphicsId >= OBJ_EVENT_GFX_FOLLOW_MON_FIRST && gSaveBlockWorldPtr->objectEventTemplates[i].graphicsId <= OBJ_EVENT_GFX_FOLLOW_MON_LAST))
                {
                    RemoveObjectEventByLocalIdAndMap(gSaveBlockWorldPtr->objectEventTemplates[i].localId, gSaveBlockWorldPtr->location.mapNum, gSaveBlockWorldPtr->location.mapGroup);
                    FlagSet(gSaveBlockWorldPtr->objectEventTemplates[i].flagId);
                }

                // Move prof just above the player
                if(gSaveBlockWorldPtr->objectEventTemplates[i].graphicsId == OBJ_EVENT_GFX_MISC_PROFESSOR_ELM)
                {
                    SetObjEventTemplateCoords(gSaveBlockWorldPtr->objectEventTemplates[i].localId, gSaveBlockWorldPtr->pos.x, gSaveBlockWorldPtr->pos.y - 2);
                    TryMoveObjectEventToMapCoords(gSaveBlockWorldPtr->objectEventTemplates[i].localId, gSaveBlockWorldPtr->location.mapNum, gSaveBlockWorldPtr->location.mapGroup, gSaveBlockWorldPtr->pos.x, gSaveBlockWorldPtr->pos.y - 2);
                }
            }

            // Prof may not have been in view, so force it to spawn
            TrySpawnObjectEvents(gSaveBlockWorldPtr->pos.x, gSaveBlockWorldPtr->pos.y);  /* FOUR_SAVE_BLOCKS FIELD_SPAWN_LIMITS */

            VarSet(VAR_ROGUE_INTRO_STATE, VarGet(VAR_ROGUE_INTRO_STATE) + 1);
        }
    }
    else if (gBattleOutcome == B_OUTCOME_CAUGHT)
    {
        u8 safariIndex = RogueSafari_GetPendingBattleMonIdx();
        RogueSafari_ClearSafariMonAtIdx(safariIndex);
    }
}

static void RememberPartyHeldItems()
{
    if(Rogue_IsRunActive())
    {
        CalculatePlayerPartyCount(); // fixes held items being lost sometimes
        u8 i;

        for(i = 0; i < PARTY_SIZE; ++i)
        {
            if(i >= gPlayerPartyCount)
                gRogueRun.partyHeldItems[i] = ITEM_NONE; // account for if we catch a mon
            else
                gRogueRun.partyHeldItems[i] = GetMonData(&gPlayerParty[i], MON_DATA_HELD_ITEM, NULL);  /* MON_DATA_ACCESS */
        }
    }
}

static void RememberPartyHealth()
{
    if(Rogue_IsRunActive())
    {
        u8 i;

        for(i = 0; i < PARTY_SIZE; ++i)
        {
            if(GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL) != SPECIES_NONE)
                gRogueLocal.partyRememberedHealth[i] = GetMonData(&gPlayerParty[i], MON_DATA_HP, NULL);
            else
                gRogueLocal.partyRememberedHealth[i] = 0;
        }
    }
}

static void TryRestorePartyHeldItems(bool8 allowThief)
{
    if(Rogue_IsRunActive())
    {
        u8 i;
        u32 item;
        u16 successBerryIcon = ITEM_NONE;
        u16 failBerryIcon = ITEM_NONE;

        for(i = 0; i < gPlayerPartyCount; ++i)
        {
            item = gRogueRun.partyHeldItems[i];

            // Ignore fainted mons
            //if(GetMonData(&gPlayerParty[i], MON_DATA_HP) == 0)
            //    continue;

            // We're still holding the same item no need to continue
            if(GetMonData(&gPlayerParty[i], MON_DATA_HELD_ITEM, NULL) == item)  /* MON_DATA_ACCESS */
                continue;

            if(item == ITEM_NONE)
            {
                // We previously weren't holding anything but if we're allowed to steal then don't stomp over current held item
                if(allowThief)
                    continue;
            }

            /*// Consume berries but attempt to auto re-equip from bag
            if(item >= FIRST_BERRY_INDEX && item <= LAST_BERRY_INDEX)
            {
                if(RemoveBagItem(item, 1))
                    successBerryIcon = item;
                else
                {
                    failBerryIcon = item;
                    item = ITEM_NONE;
                }
            }*/

            SetMonData(&gPlayerParty[i], MON_DATA_HELD_ITEM, &item);
        }

        // Make a popup to indicate the berries have or haven't been requiped
        if(failBerryIcon != ITEM_NONE)
            Rogue_PushPopup_RequipBerryFail(failBerryIcon);
        else if(successBerryIcon != ITEM_NONE)
            Rogue_PushPopup_RequipBerrySuccess(successBerryIcon);
    }
}

bool8 Rogue_AllowItemUse(u16 itemId)
{
    //if (gMain.inBattle)
    //{
    //    return FALSE;
    //}

    return TRUE;
}

void Rogue_OnItemUse(u16 itemId)
{
    // Expected to be called in such a way that we can check the var
    AGB_ASSERT(itemId == gSpecialVar_ItemId);

    if (gMain.inBattle)
    {
        RogueQuest_OnTrigger(QUEST_TRIGGER_BATTLE_ITEM_USED);
    }
    else
    {
        RogueQuest_OnTrigger(QUEST_TRIGGER_FIELD_ITEM_USED);
    }
}

void Rogue_OnSpendMoney(u32 money)
{
    gRogueLocal.totalMoneySpentOnMap += money;
}

u32 Rogue_GetTotalSpentOnActiveMap()
{
    return gRogueLocal.totalMoneySpentOnMap;
}

u16 Rogue_GetBagCapacity()
{
    if(gSaveBlockWorldPtr->bagCapacityUpgrades >= ITEM_BAG_MAX_CAPACITY_UPGRADE)  /* FOUR_SAVE_BLOCKS */
        return BAG_ITEM_CAPACITY;
    else
    {
        // Takes into account BAG_ITEM_RESERVED_SLOTS
        u16 startingSlots = BAG_ITEM_CAPACITY - ITEM_BAG_MAX_CAPACITY_UPGRADE * ITEM_BAG_SLOTS_PER_UPGRADE;
        u16 slotCount = startingSlots + gSaveBlockWorldPtr->bagCapacityUpgrades * ITEM_BAG_SLOTS_PER_UPGRADE;
        return min(slotCount, BAG_ITEM_CAPACITY);
    }
}

u16 Rogue_GetBagPocketAmountPerItem(u8 pocket)
{
    return MAX_BAG_ITEM_CAPACITY;
}

u32 Rogue_CalcBagUpgradeCost()
{
    return 500 + 250 * (u32)(gSaveBlockWorldPtr->bagCapacityUpgrades);
}

void Rogue_AddPartySnapshot()
{
    AGB_ASSERT(gRogueRun.partySnapshotCount < ARRAY_COUNT(gRogueRun.partySnapshots));

    if(gRogueRun.partySnapshotCount < ARRAY_COUNT(gRogueRun.partySnapshots))
    {
        u8 i, s;
        u8 index = gRogueRun.partySnapshotCount++;
        memset(&gRogueRun.partySnapshots[index], 0, sizeof(gRogueRun.partySnapshots[index]));

        s = 0;

        for(i = 0; i < PARTY_SIZE; ++i)
        {
            if(GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL) != SPECIES_NONE && GetMonData(&gPlayerParty[i], MON_DATA_HP, NULL) != 0)  /* MON_DATA_ACCESS */
            {
                gRogueRun.partySnapshots[index].partySpeciesGfx[s] = FollowMon_GetMonGraphics(&gPlayerParty[i]);
                gRogueRun.partySnapshots[index].partyPersonalities[s] = (GetMonData(&gPlayerParty[i], MON_DATA_PERSONALITY, NULL) & ~24); // remove nature part as that might change
                ++s;
            }
        }
    }
}

#ifdef ROGUE_DEBUG
static u16 Debug_RandomActiveSpecies()
{
    u16 species;
    RogueMonQuery_Begin();
    RogueMonQuery_IsSpeciesActive();

    species = RogueMiscQuery_SelectRandomElement(Random());

    RogueMonQuery_End();

    return species;
}
#endif

void Rogue_DebugFillPartySnapshots()
{
#ifdef ROGUE_DEBUG
    u8 i, j, snapshotIndex;
    gRogueRun.partySnapshotCount = 0;
    Rogue_ClearBattleHistory();

    for(i = 0; i < ROGUE_MAX_BOSS_COUNT; ++i)
    {
        snapshotIndex = gRogueRun.partySnapshotCount++;

        if(i == 0)
        {
            gRogueRun.partySnapshots[snapshotIndex].partySpeciesGfx[0] = SPECIES_CHARMANDER;
            gRogueRun.partySnapshots[snapshotIndex].partyPersonalities[0] = 123;

            for(j = 1; j < PARTY_SIZE; ++j)
            {
                gRogueRun.partySnapshots[snapshotIndex].partySpeciesGfx[0] = SPECIES_NONE;
                gRogueRun.partySnapshots[snapshotIndex].partyPersonalities[0] = 0;
            }
        }
        else if(i == 1)
        {
            gRogueRun.partySnapshots[snapshotIndex].partySpeciesGfx[0] = SPECIES_CHARMELEON;
            gRogueRun.partySnapshots[snapshotIndex].partyPersonalities[0] = 123;
        }
        else
        {
            gRogueRun.partySnapshots[snapshotIndex].partySpeciesGfx[0] = SPECIES_CHARIZARD;
            gRogueRun.partySnapshots[snapshotIndex].partyPersonalities[0] = 123;
        }

        if(i != 0)
        {
            for(j = 1; j < PARTY_SIZE; ++j)
            {
                switch (Random() % 6)
                {
                case 0:
                    gRogueRun.partySnapshots[snapshotIndex].partySpeciesGfx[j] = Debug_RandomActiveSpecies() + ((Random() % 5) ? 0 : FOLLOWMON_SHINY_OFFSET);
                    gRogueRun.partySnapshots[snapshotIndex].partyPersonalities[j] = Random();
                    break;

                case 1:
                    gRogueRun.partySnapshots[snapshotIndex].partySpeciesGfx[j] = 0;
                    gRogueRun.partySnapshots[snapshotIndex].partyPersonalities[j] = 0;
                    break;

                default:
                    if(gRogueRun.partySnapshots[snapshotIndex - 1].partySpeciesGfx[j] != 0)
                    {
                        RogueMonQuery_Begin();
                        if(gRogueRun.partySnapshots[snapshotIndex - 1].partySpeciesGfx[j] >= FOLLOWMON_SHINY_OFFSET)
                            RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, gRogueRun.partySnapshots[snapshotIndex - 1].partySpeciesGfx[j] - FOLLOWMON_SHINY_OFFSET);
                        else
                            RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, gRogueRun.partySnapshots[snapshotIndex - 1].partySpeciesGfx[j]);

                        RogueMonQuery_TransformIntoEvos(10 * i, TRUE, FALSE);

                        gRogueRun.partySnapshots[snapshotIndex].partySpeciesGfx[j] = RogueMiscQuery_SelectRandomElement(Random());
                        gRogueRun.partySnapshots[snapshotIndex].partyPersonalities[j] = gRogueRun.partySnapshots[snapshotIndex - 1].partyPersonalities[j];

                        RogueMonQuery_End();
                    }
                    else
                    {
                        gRogueRun.partySnapshots[snapshotIndex].partySpeciesGfx[j] = Debug_RandomActiveSpecies() + ((Random() % 5) ? 0 : FOLLOWMON_SHINY_OFFSET);
                        gRogueRun.partySnapshots[snapshotIndex].partyPersonalities[j] = Random();
                    }
                    break;
                }
            }
        }

        // Force spawn 2 large mons
        if(i == 4)
        {
            u8 randIdx = 1 + Random() % 5;
            gRogueRun.partySnapshots[snapshotIndex].partySpeciesGfx[randIdx] = SPECIES_RAYQUAZA + ((Random() % 5) ? 0 : FOLLOWMON_SHINY_OFFSET);
            gRogueRun.partySnapshots[snapshotIndex].partyPersonalities[randIdx] = Random();

            randIdx = 1 + Random() % 5;
            gRogueRun.partySnapshots[snapshotIndex].partySpeciesGfx[randIdx] = SPECIES_KYOGRE + ((Random() % 5) ? 0 : FOLLOWMON_SHINY_OFFSET);
            gRogueRun.partySnapshots[snapshotIndex].partyPersonalities[randIdx] = Random();
        }
    }
#endif
}

void Rogue_PreBattleSetup(void)
{
    if(IsCurseActive(EFFECT_ITEM_SHUFFLE))
    {
        u16 i;
        u8 size = CalculatePlayerPartyCount();

        for(i = 0; i < size; ++i)
            SwapMonItems(i, Random() % size, gPlayerParty);
    }
}

bool8 Rogue_OverrideTrainerItems(u16* items)
{
    u8 i;

    for (i = 0; i < MAX_TRAINER_ITEMS; i++)
    {
        items[i] = ITEM_NONE;
    }

    return TRUE;
}

static void SwapMonItems(u8 aIdx, u8 bIdx, struct Pokemon *party)
{
    if(aIdx != bIdx)
    {
        u16 itemA = GetMonData(&party[aIdx], MON_DATA_HELD_ITEM, NULL);  /* MON_DATA_ACCESS */
        u16 itemB = GetMonData(&party[bIdx], MON_DATA_HELD_ITEM, NULL);

        SetMonData(&party[aIdx], MON_DATA_HELD_ITEM, &itemB);
        SetMonData(&party[bIdx], MON_DATA_HELD_ITEM, &itemA);
    }
}

static bool8 CanLearnMoveByLvl(u16 species, u16 move, s32 level)
{
    u16 eggSpecies;
    s32 i;

    for (i = 0; gRoguePokemonProfiles[species].levelUpMoves[i].move != MOVE_NONE; i++)
    {
        u16 moveLevel;

        if(move == gRoguePokemonProfiles[species].levelUpMoves[i].move)
        {
            moveLevel = gRoguePokemonProfiles[species].levelUpMoves[i].level;

            if (moveLevel > level)
                return FALSE;

            return TRUE;
        }
    }

    eggSpecies = Rogue_GetEggSpecies(species);

    if(eggSpecies == species)
    {
        // Must be taught by some other means
        return TRUE;
    }
    else
    {
        // Check if we would've learnt this before evolving (not 100% as can skip middle exclusive learn moves)
        return CanLearnMoveByLvl(eggSpecies, move, level);
    }
}

#ifdef ROGUE_EXPANSION
static bool32 MatchesTrainerCrystal(u16 species, u16 item, u16 move)
{
    if (item <= ITEM_FAIRIUM_Z)
        return gBattleMoves[move].type == gItems[item].secondaryId;
    // Kleen | Necrozma needs Photon Geyser in its set before Ultra Burst.
    if (item == ITEM_ULTRANECROZIUM_Z && (species == SPECIES_NECROZMA_DUSK_MANE || species == SPECIES_NECROZMA_DAWN_WINGS))
        species = SPECIES_NECROZMA_ULTRA;
    return GetSignatureZMove(move, species, item) != MOVE_NONE;
}

static u16 FindTrainerZMove(struct Pokemon *mon, u16 item)
{
    u16 species = GetMonData(mon, MON_DATA_SPECIES, NULL);
    const struct RoguePokemonProfile *profile = &gRoguePokemonProfiles[species];
    u32 bestScore = 0;
    u16 bestMove = MOVE_NONE;
    // A move in both pools must still pass the same level check as the
    // original set. Weigh physical and special attacks by the user's stats.
    u32 attack = GetMonData(mon, MON_DATA_ATK, NULL);
    u32 spAttack = GetMonData(mon, MON_DATA_SPATK, NULL);
    for (u32 tutor = 0; tutor <= 1; ++tutor)
    {
        for (u32 i = 0; ; ++i)
        {
            u16 move = tutor ? profile->tutorMoves[i] : profile->levelUpMoves[i].move;
            if (move == MOVE_NONE)
                break;
            if (!MatchesTrainerCrystal(species, item, move)
                || !CanLearnMoveByLvl(species, move, mon->level))
                continue;
            // Kleen | Xurkitree has no Psychic attack, but Z-Hypnosis
            // can still give it Speed. Prefer damage when available.
            if (gBattleMoves[move].split == SPLIT_STATUS)
            {
                if (bestMove == MOVE_NONE && gBattleMoves[move].zMoveEffect >= Z_EFFECT_ATK_UP_1)
                    bestMove = move;
                continue;
            }
            if (item <= ITEM_FAIRIUM_Z && (gBattleMoves[move].power <= 1 || move == MOVE_SELF_DESTRUCT
                || move == MOVE_EXPLOSION || move == MOVE_LAST_RESORT || move == MOVE_SNORE || move == MOVE_DREAM_EATER
                || move == MOVE_FLING || move == MOVE_NATURAL_GIFT || move == MOVE_BELCH))
                continue;
            u32 stat = gBattleMoves[move].split == SPLIT_PHYSICAL ? attack : spAttack;
            u32 score = stat * (GetZMovePower(move, MOVE_NONE) + gBattleMoves[move].power);
            if (score > bestScore)
            {
                bestScore = score;
                bestMove = move;
            }
        }
    }
    return bestMove;
}

// Kleen | Reject an impossible preset before it claims the only crystal.
// Serperior's Waterium Z set, for example, has no Water move in either pool.
bool32 Rogue_CanUseTrainerZSet(struct Pokemon *mon, const struct RoguePokemonCompetitiveSet *set)
{
    u16 species = GetMonData(mon, MON_DATA_SPECIES, NULL);
    for (u32 i = 0; i < MAX_MON_MOVES; ++i)
    {
        u16 move = set->moves[i];
        if (move != MOVE_NONE && MatchesTrainerCrystal(species, set->heldItem, move)
            && CanLearnMoveByLvl(species, move, mon->level))
            return TRUE;
    }
    return FindTrainerZMove(mon, set->heldItem) != MOVE_NONE;
}

// Kleen | The level cap and easier trainer settings can remove the preset's
// only compatible move. Check the actual moves and keep useful Z-status sets.
void Rogue_EnsureTrainerZMove(struct Pokemon *mon, u16 item)
{
    u16 species = GetMonData(mon, MON_DATA_SPECIES, NULL);
    u32 leastValue = 0xFFFFFFFF;
    u8 replace = 0;
    bool32 hasStatus = FALSE;

    for (u32 i = 0; i < MAX_MON_MOVES; ++i)
    {
        u16 move = GetMonData(mon, MON_DATA_MOVE1 + i, NULL);
        u32 value = 0;
        if (move != MOVE_NONE && GetMonData(mon, MON_DATA_PP1 + i, NULL))
        {
            if (MatchesTrainerCrystal(species, item, move))
                return;
            // Fill a gap first, then sacrifice extra support or a weaker
            // attack. Preserve the first setup move and favor STAB coverage.
            if (gBattleMoves[move].split == SPLIT_STATUS)
            {
                value = hasStatus ? 1 : 0xFFFF;
                hasStatus = TRUE;
            }
            else
            {
                u8 type = gBattleMoves[move].type;
                value = 2 + gBattleMoves[move].power;
                if (type == RoguePokedex_GetSpeciesType(species, 0) || type == RoguePokedex_GetSpeciesType(species, 1))
                    value += value / 2;
            }
        }
        if (value < leastValue)
        {
            leastValue = value;
            replace = i;
        }
    }

    u16 bestMove = FindTrainerZMove(mon, item);
    if (bestMove != MOVE_NONE)
        SetMonMoveSlot(mon, bestMove, replace);
}
#endif

void Rogue_ApplyMonCompetitiveSet(struct Pokemon* mon, u8 level, struct RoguePokemonCompetitiveSet const* preset, struct RoguePokemonCompetitiveSetRules const* rules)
{
#ifdef ROGUE_EXPANSION
    u16 const abilityCount = 3;
#else
    u16 const abilityCount = 2;
#endif
    u16 i;
    u16 move;
    u8 writeMoveIdx;
    u16 initialMonMoves[MAX_MON_MOVES];
    u16 species = GetMonData(mon, MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS */
    bool8 useMaxHappiness = TRUE;

    if(!rules->skipMoves)
    {
        // We want to start writing the move from the first free slot and loop back around
        for (i = 0; i < MAX_MON_MOVES; i++)
        {
            initialMonMoves[i] = GetMonData(mon, MON_DATA_MOVE1 + i, NULL);

            move = MOVE_NONE;
            SetMonData(mon, MON_DATA_MOVE1 + i, &move);
        }
    }

    if(!rules->skipAbility)
    {
        if(preset->ability != ABILITY_NONE)
        {
            // We need to set the ability index
            for(i = 0; i < abilityCount; ++i)
            {
                SetMonData(mon, MON_DATA_ABILITY_NUM, &i);

                if(GetMonAbility(mon) == preset->ability)
                {
                    // Ability is set
                    break;
                }
            }

            if(i >= abilityCount)
            {
                // We failed to set it, so fall back to default
                i = 0;
                SetMonData(mon, MON_DATA_ABILITY_NUM, &i);
            }
        }
    }

    if(!rules->skipHeldItem)
    {
        if(preset->heldItem != ITEM_NONE)
        {
            SetMonData(mon, MON_DATA_HELD_ITEM, &preset->heldItem);
        }
    }

    // Teach moves from set that we can learn at this lvl
    writeMoveIdx = 0;

    if(!rules->skipMoves)
    {
        for (i = 0; i < MAX_MON_MOVES; i++)
        {
            move = preset->moves[i]; 

            if(move != MOVE_NONE && CanLearnMoveByLvl(species, move, level))
            {
                if(move == MOVE_FRUSTRATION)
                    useMaxHappiness = FALSE;

                SetMonData(mon, MON_DATA_MOVE1 + writeMoveIdx, &move);
                SetMonData(mon, MON_DATA_PP1 + writeMoveIdx, &gBattleMoves[move].pp);
                ++writeMoveIdx;
            }
        }

        if(rules->allowMissingMoves)
        {
            // Fill the remainer slots with empty moves
            for (i = writeMoveIdx; i < MAX_MON_MOVES; i++)
            {
                move = MOVE_NONE; 
                SetMonData(mon, MON_DATA_MOVE1 + i, &move);
                SetMonData(mon, MON_DATA_PP1 + i, &gBattleMoves[move].pp);
            }
        }
        else
        {
            // Try to re-teach initial moves to fill out last slots
            for(i = 0; i < MAX_MON_MOVES && writeMoveIdx < MAX_MON_MOVES; ++i)
            {
                move = initialMonMoves[i]; 

                if(move != MOVE_NONE && !MonKnowsMove(mon, move))
                {
                    SetMonData(mon, MON_DATA_MOVE1 + writeMoveIdx, &move);
                    SetMonData(mon, MON_DATA_PP1 + writeMoveIdx, &gBattleMoves[move].pp);
                    ++writeMoveIdx;
                }
            }
        }
    }

    move = useMaxHappiness ? MAX_FRIENDSHIP : 0;
    SetMonData(mon, MON_DATA_FRIENDSHIP, &move);

#ifdef ROGUE_EXPANSION
    if(!rules->skipTeraType)
    {
        u32 teraType = preset->teraType;
        if(teraType != TYPE_NONE)
        {
            SetMonData(mon, MON_DATA_TERA_TYPE, &teraType);
        }
    }
#endif

    if(!rules->skipHiddenPowerType)
    {
        u8 hiddenPowerType = preset->hiddenPowerType;

        if(hiddenPowerType != TYPE_NONE)
        {
            u16 value;
            bool8 ivStatsOdd[6];

            if(hiddenPowerType == TYPE_MYSTERY)
            {
                // Source data didn't provide type so just default to primary type
                hiddenPowerType = RoguePokedex_GetSpeciesType(species, 0);
            }

            #define oddHP ivStatsOdd[0]
            #define oddAtk ivStatsOdd[1]
            #define oddDef ivStatsOdd[2]
            #define oddSpeed ivStatsOdd[3]
            #define oddSpAtk ivStatsOdd[4]
            #define oddSpDef ivStatsOdd[5]

            oddHP = TRUE;
            oddAtk = TRUE;
            oddDef = TRUE;
            oddSpeed = TRUE;
            oddSpAtk = TRUE;
            oddSpDef = TRUE;

            switch(hiddenPowerType)
            {
                case TYPE_FIGHTING:
                    oddDef = FALSE;
                    oddSpeed = FALSE;
                    oddSpAtk = FALSE;
                    oddSpDef = FALSE;
                    break;

                case TYPE_FLYING:
                    oddSpeed = FALSE;
                    oddSpAtk = FALSE;
                    oddSpDef = FALSE;
                    break;

                case TYPE_POISON:
                    oddDef = FALSE;
                    oddSpAtk = FALSE;
                    oddSpDef = FALSE;
                    break;

                case TYPE_GROUND:
                    oddSpAtk = FALSE;
                    oddSpDef = FALSE;
                    break;

                case TYPE_ROCK:
                    oddDef = FALSE;
                    oddSpeed = FALSE;
                    oddSpDef = FALSE;
                    break;

                case TYPE_BUG:
                    oddSpeed = FALSE;
                    oddSpDef = FALSE;
                    break;

                case TYPE_GHOST:
                    oddAtk = FALSE;
                    oddSpDef = FALSE;
                    break;

                case TYPE_STEEL:
                    oddSpDef = FALSE;
                    break;

                case TYPE_FIRE:
                    oddAtk = FALSE;
                    oddSpeed = FALSE;
                    oddSpAtk = FALSE;
                    break;

                case TYPE_WATER:
                    oddSpeed = FALSE;
                    oddSpAtk = FALSE;
                    break;

                case TYPE_GRASS:
                    oddHP = FALSE;
                    oddSpAtk = FALSE;
                    break;

                case TYPE_ELECTRIC:
                    oddSpAtk = FALSE;
                    break;

                case TYPE_PSYCHIC:
                    oddHP = FALSE;
                    oddSpeed = FALSE;
                    break;

                case TYPE_ICE:
                    oddSpeed = FALSE;
                    break;

                case TYPE_DRAGON:
                    oddHP = FALSE;
                    break;

                case TYPE_DARK:
                    break;
            }

            #undef oddHP
            #undef oddAtk
            #undef oddDef
            #undef oddSpeed
            #undef oddSpAtk
            #undef oddSpDef

            for(i = 0; i < 6; ++i)
            {
                value = GetMonData(mon, MON_DATA_HP_IV + i, NULL);  /* MON_DATA_ACCESS */

                if((value % 2) == 0) // Current IV is even
                {
                    if(ivStatsOdd[i]) // Wants to be odd
                    {
                        if(value == 0)
                            value = 1;
                        else
                            --value;
                    }
                }
                else // Current IV is odd
                {
                    if(!ivStatsOdd[i]) // Wants to be even
                        --value;
                }

                SetMonData(mon, MON_DATA_HP_IV + i, &value);
            }
        }
    }
}

static u8 GetCurrentWildEncounterCount()
{    
    u16 count = 0;

    if(Rogue_IsRunActive())
    {
        if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_HONEY_TREE)
        {
            count = 1;
        }
        else if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_ROUTE)
        {
            u8 difficultyModifier = Rogue_GetEncounterDifficultyModifier();
            count = 5;

            if(difficultyModifier == ADVPATH_SUBROOM_ROUTE_TOUGH) // Hard route
            {
                // Less encounters
                count = 2;
            }
            else if(difficultyModifier == ADVPATH_SUBROOM_ROUTE_AVERAGE) // Avg route
            {
                // Slightly less encounters
                count = 3;
            }
        }
        else
        {
            return 0;
        }

        // Apply charms
        {
            u16 decValue = GetCurseValue(EFFECT_WILD_ENCOUNTER_COUNT);

            count += GetCharmValue(EFFECT_WILD_ENCOUNTER_COUNT);

            if(decValue > count)
                count = 0;
            else
                count -= decValue;
        }

        // Clamp
        count = max(count, 1);
        count = min(count, WILD_ENCOUNTER_GRASS_CAPACITY);

        // Move count down if we have haven't actually managed to spawn in enough unique encounters
        while(count != 0 && GetWildGrassEncounter(count - 1) == SPECIES_NONE)
        {
            count--;
        }
    }
    else if(GetSafariZoneFlag())
    {
        count = 6;
    }

    return count;
}

static u8 GetCurrentWaterEncounterCount(void)
{
    u16 count = 0;

    if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_ROUTE)
    {
        u8 difficultyModifier = Rogue_GetEncounterDifficultyModifier();
        count = 2;

        if(difficultyModifier == ADVPATH_SUBROOM_ROUTE_TOUGH) // Hard route
        {
            // Less encounters
            count = 1;
        }
        else if(difficultyModifier == ADVPATH_SUBROOM_ROUTE_AVERAGE) // Avg route
        {
            // Slightly less encounters
            count = 1;
        }

        // Apply charms
        {
            u16 decValue = GetCurseValue(EFFECT_WILD_ENCOUNTER_COUNT);

            count += GetCharmValue(EFFECT_WILD_ENCOUNTER_COUNT);

            if(decValue > count)
                count = 0;
            else
                count -= decValue;
        }

        // Clamp
        count = max(count, 1);
        count = min(count, WILD_ENCOUNTER_WATER_CAPACITY);

        // Move count down if we have haven't actually managed to spawn in enough unique encounters
        while(count != 0 && GetWildWaterEncounter(count - 1) == SPECIES_NONE)
        {
            count--;
        }
    }

    return count;
}

static u16 GetWildGrassEncounter(u8 index)
{
    AGB_ASSERT(index < WILD_ENCOUNTER_GRASS_CAPACITY);

    if(index < WILD_ENCOUNTER_GRASS_CAPACITY)
    {
        return gRogueRun.wildEncounters.species[index];
    }

    return SPECIES_NONE;
}

static u16 GetWildWaterEncounter(u8 index)
{
    AGB_ASSERT(index < WILD_ENCOUNTER_WATER_CAPACITY);

    if(index < WILD_ENCOUNTER_WATER_CAPACITY)
    {
        return gRogueRun.wildEncounters.species[WILD_ENCOUNTER_GRASS_CAPACITY + index];
    }

    return SPECIES_NONE;
}

static u16 GetWildEncounterIndexFor(u16 species)
{
    u8 i;
    u16 checkSpecies;

#ifdef ROGUE_EXPANSION
    species = GET_BASE_SPECIES_ID(species);
#endif

    for(i = 0; i < WILD_ENCOUNTER_TOTAL_CAPACITY; ++i)
    {
        checkSpecies = gRogueRun.wildEncounters.species[i];

#ifdef ROGUE_EXPANSION
        checkSpecies = GET_BASE_SPECIES_ID(checkSpecies);
#endif

        if(species == checkSpecies)
        {
            return i;
        }
    }

    return WILD_ENCOUNTER_TOTAL_CAPACITY;
}

void Rogue_ModifyWildMonHeldItem(u16* itemId)
{
    if(Rogue_IsRunActive())
    {
        if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_LEGENDARY || gRogueAdvPath.currentRoomType == ADVPATH_ROOM_WILD_DEN || gRogueAdvPath.currentRoomType == ADVPATH_ROOM_CATCHING_CONTEST)
        {
            *itemId = 0;
            return;
        }

        if(!Rogue_IsItemEnabled(*itemId))
        {
            *itemId = 0;
        }
    }
    else if(GetSafariZoneFlag() || Rogue_InWildSafari())
    {
        *itemId = 0;
    }

}

static bool8 IsChainSpeciesValidForSpawning(u8 area, u16 species)
{
    u8 i;

    if(species == SPECIES_NONE)
        return FALSE;

    if(area == 1) //WILD_AREA_WATER)
    {
        u16 count = GetCurrentWaterEncounterCount();

        for(i = 0; i < count; ++i)
        {
            if(GetWildWaterEncounter(i) == species)
                return TRUE;
        }
    }
    else
    {
        u16 count = GetCurrentWildEncounterCount();

        for(i = 0; i < count; ++i)
        {
            if(GetWildGrassEncounter(i) == species)
                return TRUE;
        }
    }

    return FALSE;
}

static u16 GetChainSpawnOdds(u8 encounterCount)
{
    return 10 - min(encounterCount, 9);
}

static bool8 ForceChainSpeciesSpawn(u8 area)
{
    if(GetWildChainCount() > 1 && IsChainSpeciesValidForSpawning(area, GetWildChainSpecies()))
    {
        // We're allow to spawn the chain species in for this area
        return ((Random() % GetChainSpawnOdds(GetWildChainCount())) == 0);
    }

    return FALSE;
}

// Kleen | The higher chance helps a tracked roamer appear. The path check limits when the  [LEGEND_TRACKING]
// extra opportunity is available.
static bool8 ForceRoamerMonSpawn()
{
    if(gRogueRun.wildEncounters.roamer.species != SPECIES_NONE && gRogueRun.wildEncounters.roamerActiveThisPath)
    {
        // A tracked roamer returns more often, still at most once per path.
        u8 chance = RogueGift_TryFindEnabledDynamicCustomMonForSpecies(gRogueRun.wildEncounters.roamer.species) ? 35 : 7;  /* DYNAMIC_MON_POOLS LEGEND_TRACKING UNIQUE_IDENTITY */
        if(Random() % 100 < chance)
            return TRUE;
    }

    return FALSE;
}

// Match RogueMiscQuery_SelectRandomElement: one roll per spawn, in ascending
// species order, with replacement. Rolling the whole contest on entry would
// change the seeded encounters when other events consume RNG between spawns.
static u16 SelectContestSpecies(void)
{
    const struct RogueCatchingContest *contest = &gRogueLocal.catchingContest;
    u32 index, byte;

    if (!contest->speciesCount)
        return SPECIES_NONE;

    index = RogueRandom() % contest->speciesCount;
    for (byte = 0; byte < ARRAY_COUNT(contest->speciesBits); ++byte)
    {
        u32 bits = contest->speciesBits[byte];
        u32 bit;
        for (bit = 0; bits; ++bit, bits >>= 1)
        {
            if (bits & 1)
            {
                if (index == 0)
                    return byte * 8 + bit;
                --index;
            }
        }
    }

    AGB_ASSERT(FALSE);
    return SPECIES_NONE;
}

void Rogue_CreateWildMon(u8 area, u16* species, u8* level, bool8* forceShiny)
{
    if(Rogue_InWildSafari())
    {
        *species = SPECIES_ABRA;
        *level = STARTER_MON_LEVEL;
        *forceShiny = FALSE;
        return;
    }

    // Note: Don't seed individual encounters
    else if(Rogue_IsRunActive() || GetSafariZoneFlag())
    {
        u16 shinyOdds = Rogue_GetShinyOdds(SHINY_ROLL_DYNAMIC);

        if(GetSafariZoneFlag())
            *level  = CalculateWildLevel(3);
        else
            *level  = CalculateWildLevel(6);

        if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_CATCHING_CONTEST)
        {
            *species = SPECIES_NONE;
            if(gRogueLocal.catchingContest.isActive && gRogueLocal.catchingContest.spawnsRemaining != 0)
                *species = SelectContestSpecies();

            if(*species != SPECIES_NONE)
            {
                u8 stats[NUM_STATS];

                *level = Rogue_CalculatePlayerMonLvl();
                --gRogueLocal.catchingContest.spawnsRemaining;

                // Update score
                RoguePokedex_GetSpeciesStatArray(*species, stats, ARRAY_COUNT(stats));

                if(stats[gRogueLocal.catchingContest.activeStat] > gRogueLocal.catchingContest.winningScore)
                {
                    gRogueLocal.catchingContest.winningSpecies = *species;
                    gRogueLocal.catchingContest.winningScore = stats[gRogueLocal.catchingContest.activeStat];
                }
            }
            else
            {
                gRogueLocal.catchingContest.spawnsRemaining = 0;
            }
        }
        else if(ForceChainSpeciesSpawn(area))
        {
            *species = GetWildChainSpecies();
            shinyOdds = GetEncounterChainShinyOdds(GetWildChainCount());
        }
        else if(area == 1) //WILD_AREA_WATER)
        {
            u16 randIdx = Random() % GetCurrentWaterEncounterCount(); 

            *species = GetWildWaterEncounter(randIdx);
        }
        else
        {
            u16 count = GetCurrentWildEncounterCount();
            u16 historyBufferCount = ARRAY_COUNT(gRogueLocal.wildEncounterHistoryBuffer);
            u16 randIdx;
            
            if(ForceRoamerMonSpawn())
            {
                *species = gRogueRun.wildEncounters.roamer.species;
                *forceShiny = gRogueRun.wildEncounters.roamer.shinyFlag;
                gRogueRun.wildEncounters.roamerActiveThisPath = FALSE;
                return;
            }

            do
            {
                // Prevent recent duplicates when on a run (Don't use this in safari mode though)
                randIdx = Random() % count; 
                *species = GetWildGrassEncounter(randIdx);

                if(Rogue_GetActiveCampaign() == ROGUE_CAMPAIGN_LATERMANNER)
                    break;
            }
            while(!GetSafariZoneFlag() && (count > historyBufferCount) && HistoryBufferContains(&gRogueLocal.wildEncounterHistoryBuffer[0], historyBufferCount, *species));

            HistoryBufferPush(&gRogueLocal.wildEncounterHistoryBuffer[0], historyBufferCount, *species);
        }

        *forceShiny = (shinyOdds == 0) ? FALSE : (Random() % shinyOdds) == 0;
    }
}

u16 Rogue_SelectRandomWildMon(void)
{
    if(Rogue_IsRunActive() || GetSafariZoneFlag())
    {
        u16 count = GetCurrentWildEncounterCount();
        if(count != 0)
            return GetWildGrassEncounter(Random() % count);
    }

    return SPECIES_NONE;
}

bool8 Rogue_PreferTraditionalWildMons(void)
{
    if(Rogue_IsRunActive())
    {
        return !Rogue_GetConfigToggle(CONFIG_TOGGLE_OVERWORLD_MONS);
    }

    return FALSE;
}

bool8 Rogue_AreWildMonEnabled(void)
{
    if(Rogue_PreferTraditionalWildMons())
    {
        return FALSE;
    }

    if(Rogue_IsRunActive())
    {
        if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_CATCHING_CONTEST)
        {
            return gRogueLocal.catchingContest.isActive ? TRUE : FALSE;
        }

        return GetCurrentWildEncounterCount() > 0;
    }

    if(GetSafariZoneFlag())
    {
        return GetCurrentWildEncounterCount() > 0;
    }

    if(Rogue_InWildSafari() && gMapHeader.mapLayoutId != LAYOUT_ROGUE_INTERIOR_SAFARI_CAVE)
    {
        return TRUE;
    }

    return FALSE;
}

void Rogue_CreateEventMon(u16* species, u8* level, u16* itemId)
{
    if(Rogue_InWildSafari())
    {
        // Thrown away later, so doesn't matter too much
        *level = STARTER_MON_LEVEL;
    }
    else
    {
        *level = CalculateWildLevel(3);
    }
}

static void FillWithRoamerState(struct Pokemon* mon, u8 level)
{
    u32 temp;

    ZeroMonData(mon);
    CreateMon(mon, gRogueRun.wildEncounters.roamer.species, level, USE_RANDOM_IVS, 0, 0, OT_ID_PLAYER_ID, 0);

    temp = gRogueRun.wildEncounters.roamer.hpIV;
    SetMonData(mon, MON_DATA_HP_IV, &temp);

    temp = gRogueRun.wildEncounters.roamer.attackIV;
    SetMonData(mon, MON_DATA_ATK_IV, &temp);

    temp = gRogueRun.wildEncounters.roamer.defenseIV;
    SetMonData(mon, MON_DATA_DEF_IV, &temp);

    temp = gRogueRun.wildEncounters.roamer.shinyFlag;
    SetMonData(mon, MON_DATA_IS_SHINY, &temp);

    temp = gRogueRun.wildEncounters.roamer.speedIV;
    SetMonData(mon, MON_DATA_SPEED_IV, &temp);

    temp = gRogueRun.wildEncounters.roamer.spAttackIV;
    SetMonData(mon, MON_DATA_SPATK_IV, &temp);

    temp = gRogueRun.wildEncounters.roamer.spDefenseIV;
    SetMonData(mon, MON_DATA_SPDEF_IV, &temp);

    temp = gRogueRun.wildEncounters.roamer.abilityNum;
    SetMonData(mon, MON_DATA_ABILITY_NUM, &temp);

    temp = gRogueRun.wildEncounters.roamer.genderFlag;
    SetMonData(mon, MON_DATA_GENDER_FLAG, &temp);

    temp = gRogueRun.wildEncounters.roamer.status;
    SetMonData(mon, MON_DATA_STATUS, &temp);

    temp = (((u32)gRogueRun.wildEncounters.roamer.hpPerc) * GetMonData(mon, MON_DATA_MAX_HP, NULL)) / 100;  /* MON_DATA_ACCESS */
    if(temp <= 0)
        temp = 1;
    SetMonData(mon, MON_DATA_HP, &temp);
}

// Kleen | Match the encounter against active unique entries before applying custom traits  [UNIQUE_IDENTITY]
// and moves. This is the other half of the weighted legendary selection.
static void TryApplyCustomMon(u16 species, struct Pokemon* mon)  /* LEGEND_TRACKING UNIQUE_IDENTITY */
{
    if(Rogue_IsRunActive())
    {
        switch (gRogueAdvPath.currentRoomType)
        {
        case ADVPATH_ROOM_ROUTE:
        case ADVPATH_ROOM_WILD_DEN:
        case ADVPATH_ROOM_HONEY_TREE: // Kleen | Both the baited visitor and ordinary grass use this roll.
        case ADVPATH_ROOM_LEGENDARY:
            // Allow these
            break;
        
        default:
            // Don't allow any
            return;
        }

        // If we're here, we're allowed to apply unique species

        // Only a chance to apply if not legendary
        if ((gRogueAdvPath.currentRoomType == ADVPATH_ROOM_LEGENDARY) || ((Random() % 2) == 0))
        {
            struct UniqueMon *entry = RogueGift_FindUnique(species);  /* UNIQUE_IDENTITY UNIQUE_PC_MENU */

            if(entry != NULL)
            {
                // Make sure shiny state isn't changed
                u32 shinyState = GetMonData(mon, MON_DATA_IS_SHINY, NULL);  /* MON_DATA_ACCESS UNIQUE_IDENTITY */

                ModifyExistingMonToCustomMon(entry->customMonId, entry->traits, mon);

                SetMonData(mon, MON_DATA_IS_SHINY, &shinyState);

                gRogueLocal.wildBattleCustomMonId = entry->customMonId;
            }
        }
    }
}

// Both the sign/statue preview and the encounter must restore the same individual.
// Kleen | Rebuild from the compact Safari entry. When returning to the base species, adjust
// the displayed species name as well so the old evolution's name does not linger.
static void ApplySafariMon(struct Pokemon *mon, struct RogueSafariMon *safariMon)  /* SAFARI_RETENTION SAFARI_RECONSTRUCTION */
{
    u8 text[POKEMON_NAME_LENGTH + 1];
    u16 eggSpecies = Rogue_GetEggSpecies(safariMon->species);
    u8 nature = safariMon->nature;

    RogueSafari_CopyFromSafariMon(safariMon, &mon->box);
    if (eggSpecies != safariMon->species)
    {
        SetMonData(mon, MON_DATA_SPECIES, &eggSpecies);  /* MON_DATA_ACCESS */
        GetMonData(mon, MON_DATA_NICKNAME, text);
        if (StringCompareN(text, RoguePokedex_GetSpeciesName(safariMon->species), POKEMON_NAME_LENGTH) == 0)  /* SAFARI_RETENTION */
        {
            StringCopy_Nickname(text, RoguePokedex_GetSpeciesName(eggSpecies));
            SetMonData(mon, MON_DATA_NICKNAME, text);
        }
    }

    if (safariMon->customMonId != CUSTOM_MON_NONE)  /* SAFARI_RETENTION SAFARI_RECONSTRUCTION UNIQUE_IDENTITY */
    {
        // Recreate permanent moves, types and bonus stats first. Creation
        // rolls a new personality and resets several fields, so restore
        // the saved individual afterwards. Keep the base species and name
        // chosen above rather than reapplying the evolved species.
        ModifyExistingMonToCustomMon(safariMon->customMonId, safariMon->traits, mon);
        mon->box.abilityNum = safariMon->abilityNum;
        mon->box.pokeball = safariMon->pokeball;  /* SAFARI_RETENTION SAFARI_SELECTION */
        mon->box.markings = safariMon->markings;  /* PC_MARKING_BITS SAFARI_RETENTION */
        mon->box.teraType = safariMon->teraType;
        mon->box.gigantamaxFactor = safariMon->gigantamaxFactor;
        mon->box.personality = safariMon->personality;
        mon->box.traits = safariMon->traits;
        mon->box.innateActive = safariMon->innateActive;  /* PERMANENT_INNATE SAFARI_RETENTION DUAL_ABILITY_LOGIC */
    }
    else
    {
        // The preview may have been created as the evolved species. Start
        // both paths with the actual Safari species and encounter level.
        mon->box.ppBonuses = 0;
        for (u8 slot = 0; slot < MAX_MON_MOVES; ++slot)
            SetMonMoveSlot(mon, MOVE_NONE, slot);
        GiveMonInitialMoveset(mon);
    }

    // A Unique is rebuilt from its original recipe above. Apply exact
    // overrides last, including deliberate zeros and cleared secondary types.
    // Preview and real recapture both reach this point.
    RogueSafari_RestoreCustomization(safariMon, &mon->box);  /* SAFARI_RETENTION SAFARI_RECONSTRUCTION */
    if (safariMon->innateActive && !mon->box.traits.customInnate && eggSpecies != safariMon->species)  /* PERMANENT_INNATE SAFARI_RETENTION SAFARI_RECONSTRUCTION DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
        RestoreBoxMonInnate(&mon->box);  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
    SetMonData(mon, MON_DATA_NATURE, &nature);  /* MON_DATA_ACCESS */
    CalculateMonStats(mon);
}

// Kleen | Generating a Pokemon can draw random numbers. Save and restore all three random
// states so browsing summaries cannot change the next encounter.
void RogueSafari_CreatePreview(struct Pokemon *mon, u8 index)  /* SAFARI_RETENTION SAFARI_SELECTION */
{
    struct RogueSafariMon *entry = &gRogueProgressPtr->safariMons[index];  /* SAFARI_RETENTION SAFARI_SELECTION FOUR_SAVE_BLOCKS */
    RAND_TYPE mainRng = gRngValue;
    RAND_TYPE altRng = gRng2Value;
    RAND_TYPE rogueRng = gRngRogueValue;

    // Do not enqueue an encounter, overwrite either party, or consume encounter rolls.
    CreateMon(mon, entry->species, STARTER_MON_LEVEL, USE_RANDOM_IVS, FALSE, 0, OT_ID_PLAYER_ID, 0);
    ApplySafariMon(mon, entry);  /* SAFARI_RETENTION SAFARI_RECONSTRUCTION */
    gRngValue = mainRng;
    gRng2Value = altRng;
    gRngRogueValue = rogueRng;
}

void Rogue_ModifyWildMon(struct Pokemon* mon)
{
    gRogueLocal.wildBattleCustomMonId = 0;  /* UNIQUE_IDENTITY */

    if(Rogue_InWildSafari())
    {
        if(VarGet(VAR_ROGUE_INTRO_STATE) == ROGUE_INTRO_STATE_CATCH_MON)
        {
            // Do nothing in intro i.e. generate IVs moves etc normally

            // If player has tried to be smart and thrown away pokeball, silently give them another ;)
            if(!CheckBagHasItem(ITEM_POKE_BALL, 1))
            {
                AddBagItem(ITEM_POKE_BALL, 1);
                Rogue_ClearPopupQueue();
            }
            return;
        }
        else
        {
            struct RogueSafariMon* safariMon = RogueSafari_GetPendingBattleMon();

            AGB_ASSERT(safariMon != NULL);
            if(safariMon != NULL)
                ApplySafariMon(mon, safariMon);  /* SAFARI_RETENTION SAFARI_RECONSTRUCTION */
        }
    }
    else if(Rogue_IsRunActive())
    {
        u16 species = GetMonData(mon, MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS */

        if(IsCurseActive(EFFECT_SNAG_TRAINER_MON) && FlagGet(FLAG_ROGUE_IN_SNAG_BATTLE))
        {
            // Save values to restore
            u8 slot = 0;
            u8 genderFlag = GetMonData(&gEnemyParty[gSpecialVar_0x800A], MON_DATA_GENDER_FLAG, NULL);
            u8 shinyFlag = GetMonData(&gEnemyParty[gSpecialVar_0x800A], MON_DATA_IS_SHINY, NULL);
            u8 abilityNum = GetMonData(&gEnemyParty[gSpecialVar_0x800A], MON_DATA_ABILITY_NUM, NULL);
            u8 nature = GetNature(&gEnemyParty[gSpecialVar_0x800A]);
            u16 move1 = GetMonData(&gEnemyParty[gSpecialVar_0x800A], MON_DATA_MOVE1, NULL);
            u16 move2 = GetMonData(&gEnemyParty[gSpecialVar_0x800A], MON_DATA_MOVE2, NULL);
            u16 move3 = GetMonData(&gEnemyParty[gSpecialVar_0x800A], MON_DATA_MOVE3, NULL);
            u16 move4 = GetMonData(&gEnemyParty[gSpecialVar_0x800A], MON_DATA_MOVE4, NULL);

            // Recreate mon to use a custom OtID
            CreateMon(
                mon,
                GetMonData(mon, MON_DATA_SPECIES, NULL),
                GetMonData(mon, MON_DATA_LEVEL, NULL),
                USE_RANDOM_IVS,
                0,
                0,
                OT_ID_RANDOM_NO_SHINY,
                0
            );

            // Copy over some of the data from the mon the trainer actually used
            SetMonData(mon, MON_DATA_GENDER_FLAG, &genderFlag);
            SetMonData(mon, MON_DATA_IS_SHINY, &shinyFlag);
            SetMonData(mon, MON_DATA_ABILITY_NUM, &abilityNum);
            SetNature(mon, nature);

            slot = 0;
            if(move1 != MOVE_NONE)
                SetMonMoveSlot(mon, move1, slot++);
            if(move2 != MOVE_NONE)
                SetMonMoveSlot(mon, move2, slot++);
            if(move3 != MOVE_NONE)
                SetMonMoveSlot(mon, move3, slot++);
            if(move4 != MOVE_NONE)
                SetMonMoveSlot(mon, move4, slot++);
        }
        else if(species == gRogueRun.wildEncounters.roamer.species)
        {
            FillWithRoamerState(mon, GetMonData(mon, MON_DATA_LEVEL, NULL));  /* MON_DATA_ACCESS */

            // TODO - Consider interaction for roamer kleen: I made them not flee when they're unique, all good.
            TryApplyCustomMon(species, mon);  /* LEGEND_TRACKING UNIQUE_IDENTITY */
        }
        else if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_GAMESHOW)
        {
            RogueGift_CreateMon(CUSTOM_MON_WAHEY_ELECTRODE, mon, SPECIES_ELECTRODE, GetMonData(mon, MON_DATA_LEVEL, NULL), 31);
        }
        else if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_WILD_DEN)
        {
            u16 presetIndex;
            u16 presetCount = gRoguePokemonProfiles[species].competitiveSetCount;
            u16 statA = (Random() % 6);
            //u16 statB = (statA + 1 + (Random() % 5)) % 6;
            u16 temp = 31;

            if(presetCount != 0)
            {
                struct RoguePokemonCompetitiveSetRules rules;
                memset(&rules, 0, sizeof(rules));

                presetIndex = Random() % presetCount;
                Rogue_ApplyMonCompetitiveSet(mon, GetMonData(mon, MON_DATA_LEVEL, NULL), &gRoguePokemonProfiles[species].competitiveSets[presetIndex], &rules);  /* MON_DATA_ACCESS */
            }

            // Clear friendship
            temp = 0;
            SetMonData(mon, MON_DATA_FRIENDSHIP, &temp);

            // Bump 2 of the IVs to max
            temp = 31;
            SetMonData(mon, MON_DATA_HP_IV + statA, &temp);
            //SetMonData(mon, MON_DATA_HP_IV + statB, &temp);

            // Clear held item
            temp = 0;
            SetMonData(mon, MON_DATA_HELD_ITEM, &temp);
            
            TryApplyCustomMon(species, mon);  /* LEGEND_TRACKING UNIQUE_IDENTITY */
        }
        else if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_LEGENDARY)
        {
            u8 i;
            u16 moveId;

            // TODO - Consider interaction for roamer 
            TryApplyCustomMon(species, mon);

            // Replace roar with hidden power to avoid pokemon roaring itself out of battle
            for (i = 0; i < MAX_MON_MOVES; i++)
            {
                moveId = GetMonData(mon, MON_DATA_MOVE1 + i, NULL);  /* MON_DATA_ACCESS */
                if( moveId == MOVE_ROAR || 
                    moveId == MOVE_WHIRLWIND || 
                    moveId == MOVE_EXPLOSION ||
                    moveId == MOVE_SELF_DESTRUCT || 
                    moveId == MOVE_TELEPORT)
                {
                    moveId = MOVE_HIDDEN_POWER;
                    SetMonData(mon, MON_DATA_MOVE1 + i, &moveId);
                    SetMonData(mon, MON_DATA_PP1 + i, &gBattleMoves[moveId].pp);
                }
            }
        }
        else
        {
            TryApplyCustomMon(species, mon);  /* LEGEND_TRACKING UNIQUE_IDENTITY */
        }
    }
}

void Rogue_ModifyScriptMon(struct Pokemon* mon)
{
    if(Rogue_IsRunActive())
    {
        if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_MINIBOSS)
        {
            u32 temp;
            u16 species = GetMonData(mon, MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS */
            u16 statA = (Random() % 6);
            u16 statB = (statA + 1 + (Random() % 5)) % 6;

            // Apply the miniboss preset for this mon
            {
                u8 i;
                u8 target;
                u8 partySize = CalculateEnemyPartyCount();

                // Find the matching species
                for(i = 0; i < partySize; ++i)
                {
                    if(species == GetMonData(&gEnemyParty[i], MON_DATA_SPECIES, NULL))
                        break;
                }

                target = i;

                if(target != partySize)
                {
                    struct RoguePokemonCompetitiveSetRules rules;
                    struct RoguePokemonCompetitiveSet customPreset;

                    memset(&rules, 0, sizeof(rules));
                    customPreset.heldItem = GetMonData(&gEnemyParty[target], MON_DATA_HELD_ITEM, NULL);  /* MON_DATA_ACCESS */
                    customPreset.ability = GetMonAbility(&gEnemyParty[target]);
                    customPreset.nature = GetNature(&gEnemyParty[target]);
                    customPreset.hiddenPowerType = CalcMonHiddenPowerType(&gEnemyParty[target]);

                    for(i = 0; i < MAX_MON_MOVES; ++i)
                        customPreset.moves[i] = GetMonData(&gEnemyParty[target], MON_DATA_MOVE1 + i, NULL);

                    Rogue_ApplyMonCompetitiveSet(mon, Rogue_CalculatePlayerMonLvl(), &customPreset, &rules);
                }
            }

            // Bump 2 of the IVs to max
            temp = 31;
            SetMonData(mon, MON_DATA_HP_IV + statA, &temp);
            SetMonData(mon, MON_DATA_HP_IV + statB, &temp);

            // Clear held item
            temp = 0;
            SetMonData(mon, MON_DATA_HELD_ITEM, &temp);

            // Set to the correct level
            temp = Rogue_ModifyExperienceTables(gRogueSpeciesInfo[species].growthRate, Rogue_CalculatePlayerMonLvl());
            SetMonData(mon, MON_DATA_EXP, &temp);
            CalculateMonStats(mon);

            temp = GetMonData(mon, MON_DATA_LEVEL, NULL);  /* MON_DATA_ACCESS */
            SetMonData(mon, MON_DATA_MET_LEVEL, &temp);
        }
    }
}

void Rogue_ModifyGiveMon(struct Pokemon* mon)
{
    if(!Rogue_IsRunActive())
    {
        if(gMapHeader.mapLayoutId == LAYOUT_ROGUE_AREA_RIDE_TRAINING)
        {
            if(GetMonData(mon, MON_DATA_SPECIES, NULL) == SPECIES_STANTLER)
            {
                // The stantler you are given by the clown
                u32 temp;

                ZeroMonData(mon);
                RogueGift_CreateMon(CUSTOM_MON_CLOWN_STANTLER, mon, SPECIES_STANTLER, STARTER_MON_LEVEL, USE_RANDOM_IVS);

                temp = 0;
                SetMonData(mon, MON_DATA_GENDER_FLAG, &temp);
            }
        }
    }

    // Clear popup data on catch
    mon->rogueExtraData.lastPopupLevel = GetMonData(mon, MON_DATA_LEVEL, NULL) - 1;  /* MON_DATA_ACCESS */
    mon->rogueExtraData.hasPendingEvo = FALSE;
}

struct BoxPokemon* Rogue_GetDaycareBoxMon(u8 slot)
{
    AGB_ASSERT(slot < DAYCARE_SLOT_COUNT);
    return &gRogueProgressPtr->daycarePokemon[slot].box;  /* DAYCARE_EXCHANGE FOUR_SAVE_BLOCKS */
}

u8 Rogue_GetCurrentDaycareSlotCount()
{
    if(RogueHub_HasUpgrade(HUB_UPGRADE_DAY_CARE_CAPACITY1))
        return 3;
    else if(RogueHub_HasUpgrade(HUB_UPGRADE_DAY_CARE_CAPACITY0))
        return 2;
    else
        return 1;
}

void Rogue_SwapMonInDaycare(struct Pokemon* partyMon, u8 daycareSlot)
{
    u16 species;
    u8 wasSafariIllegal = (GetMonData(partyMon, MON_DATA_SPECIES, NULL) == SPECIES_NONE) ? FALSE : partyMon->rogueExtraData.isSafariIllegal;  /* MON_DATA_ACCESS SAFARI_RETENTION SAFARI_RECONSTRUCTION */
    AGB_ASSERT(daycareSlot < DAYCARE_SLOT_COUNT);
    if (daycareSlot >= DAYCARE_SLOT_COUNT)  /* DAYCARE_EXCHANGE */
        return;
    struct BoxPokemon* daycareMon = Rogue_GetDaycareBoxMon(daycareSlot);
    struct BoxPokemon temp = *daycareMon;

    if (partyMon->box.species)
    {
        *daycareMon = partyMon->box;
        BoxMonRestorePP(daycareMon);
    }
    else
        ZeroBoxMonData(daycareMon);  /* DAYCARE_EXCHANGE */

    ZeroMonData(partyMon);
    if (temp.species)
        BoxMonToMon(&temp, partyMon);

    if(Rogue_IsRunActive())
    {
        partyMon->rogueExtraData.isSafariIllegal = temp.species && gRogueProgressPtr->daycarePokemon[daycareSlot].isSafariIllegal;  /* DAYCARE_EXCHANGE FOUR_SAVE_BLOCKS */
        gRogueProgressPtr->daycarePokemon[daycareSlot].isSafariIllegal = wasSafariIllegal;
    }

    species = GetMonData(partyMon, MON_DATA_SPECIES, NULL);  /* DAYCARE_EXCHANGE MON_DATA_ACCESS */

    if(Rogue_IsRunActive() && species != SPECIES_NONE && !partyMon->box.isEgg)
    {
        // Scale level so it just lags behind the player
        u8 level = GetMonData(partyMon, MON_DATA_LEVEL, NULL);
        u8 targetLevel = Rogue_CalculatePlayerMonLvl();

        if(targetLevel < 5)
            targetLevel = 1;
        else
            targetLevel -= 5;

        if(level < targetLevel)
        {
            u32 exp = Rogue_ModifyExperienceTables(gRogueSpeciesInfo[species].growthRate, targetLevel);
            SetMonData(partyMon, MON_DATA_EXP, &exp);
        }

        // Always recalc for safety
        CalculateMonStats(partyMon);
    }

    CompactPartySlots();
    CalculatePlayerPartyCount();
}

static const u8 sText_EmptyDaycareSlot[] = _("Empty / -");
static const u8 sText_DaycareSlotSpacing[] = _(" / ");

void Rogue_DaycareMultichoiceCallback(struct MenuAction* outList, u8* outCount, u8 listCapacity)
{
    u8 i;
    u16 species;
    struct BoxPokemon* mon;
    u8* str;
    u8* stringVars[] =
    {
        gStringVar1,
        gStringVar2,
        gStringVar3
    };

    // The phone and the attendant use the same fixed slot numbers.  [DAYCARE_EXCHANGE]
    // Never pack out empty slots or write beyond the caller's menu.
    u8 count = Rogue_GetCurrentDaycareSlotCount();
    for(i = 0; i < min(listCapacity, count); ++i)
    {
        mon = Rogue_GetDaycareBoxMon(i);
        species = GetBoxMonData(mon, MON_DATA_SPECIES, NULL);  /* DAYCARE_EXCHANGE MON_DATA_ACCESS */

        if(species == SPECIES_NONE)
        {
            outList[i].text = sText_EmptyDaycareSlot;
        }
        else
        {
            GetBoxMonData(mon, MON_DATA_NICKNAME, stringVars[i]);

            str = StringAppend(stringVars[i], sText_DaycareSlotSpacing);
            str = StringAppend(str, RoguePokedex_GetSpeciesName(species));

            outList[i].text = stringVars[i];
        }
    }

    *outCount = i;
}

void Rogue_BeginCatchingContest(u8 type, u8 stat)
{
    struct RogueCatchingContest *contest = &gRogueLocal.catchingContest;
    u32 species;

    contest->activeType = type;
    contest->activeStat = stat;
    contest->winningSpecies = SPECIES_NONE;
    contest->winningScore = 0;
    contest->spawnsRemaining = 10 + Random() % 20;
    contest->isActive = TRUE;

    // Take player team
    TempSavePlayerTeam();
    ClearPlayerTeam();

    // Temporarily take pokeballs away
    contest->itemCountToRestore = CountTotalItemQuantityInBag(ITEM_CATCHING_CONTEST_POKEBALL);

    RogueMonQuery_Begin();

    RogueMonQuery_IsSpeciesActive();

    // Prefilter to mons of types we're interested in
    RogueMonQuery_EvosContainType(QUERY_FUNC_INCLUDE, MON_TYPE_VAL_TO_FLAGS(type));
    RogueMonQuery_IsLegendary(QUERY_FUNC_EXCLUDE);

    RogueMonQuery_TransformIntoEggSpecies();
    RogueMonQuery_TransformIntoEvos(Rogue_CalculatePlayerMonLvl(), TRUE, FALSE);

    // Now we've evolved we're only caring about mons of this type
    RogueMonQuery_IsOfType(QUERY_FUNC_INCLUDE, MON_TYPE_VAL_TO_FLAGS(type));

    // Now transform back into egg species, so the spawning should still be deteministic 
    // (although the type hints could be invalid)
    if(IsCurseActive(EFFECT_WILD_EGG_SPECIES))
        RogueMonQuery_TransformIntoEggSpecies();

    // Finish the query before returning control to the player. Keep the final
    // set after all transforms (including the wild egg species curse).
    memset(contest->speciesBits, 0, sizeof(contest->speciesBits));
    contest->speciesCount = 0;
    for (species = 1; species < NUM_SPECIES; ++species)
    {
        if (RogueMiscQuery_CheckState(species))
        {
            contest->speciesBits[species / 8] |= 1u << (species % 8);
            ++contest->speciesCount;
        }
    }
    RogueMonQuery_End();
    if (!contest->speciesCount)
        contest->spawnsRemaining = 0;

    SetupFollowParterMonObjectEvent();
}

static void CloseContestSpawns(void)
{
    gRogueLocal.catchingContest.isActive = FALSE;
    gRogueLocal.catchingContest.spawnsRemaining = 0;
    gRogueLocal.catchingContest.speciesCount = 0;
}

void Rogue_EndCatchingContest()
{
    if (!gRogueLocal.catchingContest.isActive)
        return;

    while(gRogueLocal.catchingContest.spawnsRemaining != 0)
    {
        // Force spawn remaining mons
        u8 area = 0;
        u16 species = 0; 
        u8 level = 0; 
        bool8 forceShiny = FALSE;
        u8 remaining = gRogueLocal.catchingContest.spawnsRemaining;
        Rogue_CreateWildMon(area, &species, &level, &forceShiny);
        if (gRogueLocal.catchingContest.spawnsRemaining >= remaining)
            break;
    }

    // Re-add pokeballs we had when entering
    while(TRUE)
    {
        if(!RemoveBagItem(ITEM_CATCHING_CONTEST_POKEBALL, 1))
            break;
    }
    if(gRogueLocal.catchingContest.itemCountToRestore)
        AddBagItem(ITEM_CATCHING_CONTEST_POKEBALL, gRogueLocal.catchingContest.itemCountToRestore);

    CloseContestSpawns();

    // Store caught mon for later
    CopyMon(&gEnemyParty[0], &gPlayerParty[0], sizeof(struct Pokemon));

    // Hack to hide follower
    ZeroMonData(&gPlayerParty[0]);
    SetupFollowParterMonObjectEvent();

    // Give back player team
    TempRestorePlayerTeam();

    SetupFollowParterMonObjectEvent();
}

static void HandleForfeitingInCatchingContest()
{
    if(gRogueLocal.catchingContest.isActive)
    {
        // Handle forfeiting mid catching contest
        TempRestorePlayerTeam();
        CloseContestSpawns();
    }
}

bool8 Rogue_IsCatchingContestActive()
{
    return Rogue_IsRunActive() && gRogueLocal.catchingContest.isActive;
}

void Rogue_GetCatchingContestResults(u16* caughtSpecies, bool8* didWin, u16* winningSpecies)
{
    u8 stats[NUM_STATS];  /* MON_DATA_ACCESS */

    *caughtSpecies = GetMonData(&gEnemyParty[0], MON_DATA_SPECIES, NULL);
    *winningSpecies = gRogueLocal.catchingContest.winningSpecies;
    *didWin = FALSE;

    if(*caughtSpecies != SPECIES_NONE)
    {
        RoguePokedex_GetSpeciesStatArray(*caughtSpecies, stats, ARRAY_COUNT(stats));

        if(stats[gRogueLocal.catchingContest.activeStat] >= gRogueLocal.catchingContest.winningScore)
        {
            *didWin = TRUE;
        }
    }
}

// Kleen | Run shops use a stable roll per item, independent of room RNG and
// the number of eligible items. A later visit only raises the price or roll
// ceiling. The two unused save variables hold eight 4-bit (tier + 1) values.
// Zero means unseen, including when opening an old save for the first time.
STATIC_ASSERT(ROGUE_MAX_BOSS_COUNT < 15, MartVisitTierFits);

void Rogue_ResetMartVisits(void)
{
    VarSet(VAR_ROGUE_MART_VISITS_A, 0);
    VarSet(VAR_ROGUE_MART_VISITS_B, 0);
}

static u16 RecordMartVisit(u16 category, u16 difficulty)
{
    u16 slot, var, shift, visits, previous;
    if (!Rogue_IsRunActive() || Rogue_GetModeRules()->forceFullShopInventory
        || RogueDebug_GetConfigToggle(DEBUG_TOGGLE_DEBUG_SHOPS))
        return 0;

    switch (category)
    {
    case ROGUE_SHOP_GENERAL:          slot = 0; break;
    case ROGUE_SHOP_BALLS:            slot = 1; break;
    case ROGUE_SHOP_TMS:              slot = 2; break;
    case ROGUE_SHOP_BATTLE_ENHANCERS: slot = 3; break;
    case ROGUE_SHOP_HELD_ITEMS:       slot = 4; break;
    case ROGUE_SHOP_RARE_HELD_ITEMS:  slot = 5; break;
    case ROGUE_SHOP_BERRIES:          slot = 6; break;
    case ROGUE_SHOP_TREATS:           slot = 7; break;
    default: return 0; // Courier and special shops have their own rules.
    }

    var = slot < 4 ? VAR_ROGUE_MART_VISITS_A : VAR_ROGUE_MART_VISITS_B;
    shift = (slot % 4) * 4;
    visits = VarGet(var);
    previous = (visits >> shift) & 15;
    if (previous < difficulty + 1)
        VarSet(var, (visits & ~(15u << shift)) | ((difficulty + 1) << shift));
    return previous;
}

static u16 MartPriceLimit(u16 category, u16 difficulty)
{
    if (category == ROGUE_SHOP_BALLS)
    {
        if (difficulty == 0) return 200;
        if (difficulty == 1) return 600;
        if (difficulty == 2) return 1000;
        if (difficulty < 11) return 2000;
    }
    return 300 + difficulty * 400;
}

// Keep the initial 50% roll, then open a fifth of the reserve per
// badge. Previously max(50, 10 + 5 * badges) froze stock through badge 7.
#define ENHANCER_FULL_BADGES 5

static u16 MartStockChance(u16 category, u16 difficulty)
{
    u16 chance = 100;
    if (category == ROGUE_SHOP_BATTLE_ENHANCERS)
        return 50 + 50 * min(difficulty, ENHANCER_FULL_BADGES) / ENHANCER_FULL_BADGES;
    if (difficulty < ROGUE_ELITE_START_DIFFICULTY)
        chance = 10 + 5 * difficulty;
    else if (difficulty < ROGUE_CHAMP_START_DIFFICULTY)
        chance = 60 + 10 * (difficulty - ROGUE_ELITE_START_DIFFICULTY);
    return chance;
}

// Count only eligible evolution items. A small regional dex can otherwise
// roll no new stones for several badges even as the percentage rises.
static u32 EvolutionReserveUnlocked(u32 count, u32 badges, bool32 hasStarter)
{
    u32 start = !hasStarter && count ? 1 : 0;
    u32 left = count - start;
    if (left <= ENHANCER_FULL_BADGES)
        return start + min(left, badges);
    return start + (left * min(badges, ENHANCER_FULL_BADGES) + ENHANCER_FULL_BADGES - 1) / ENHANCER_FULL_BADGES;
}

static void FilterRunMart(u16 category, u16 difficulty, u16 previous, u8 *newItems)
{
    u32 item, bestItem = ITEM_NONE, bestRoll = 0x10000;
    u32 seed = gRogueRun.baseSeed * 23151u + 29867u + category * 7919u;
    u32 reserve[sizeof(gRogueRun.activeEvoItemFlags) * 8];
    u32 count = 0;
    bool32 hasStarter = FALSE;
    u16 chance = MartStockChance(category, difficulty);
    u16 oldChance = newItems ? MartStockChance(category, previous) : chance;
    if (oldChance == 100)
        return;

    for (item = ITEM_NONE + 1; item < ITEMS_COUNT; ++item)
    {
        // Advance even for disabled IDs, so filtering an unavailable stone or
        // toggling an item cannot reshuffle the rest of the catalogue.
        u32 roll = RandomCustom(&seed);
        if (!RogueMiscQuery_CheckState(item))
            continue;
        if (roll < bestRoll)
        {
            bestRoll = roll;
            bestItem = item;
        }
        if (category == ROGUE_SHOP_BATTLE_ENHANCERS && Rogue_IsEvolutionItem(item))
        {
            if (roll < 0x8000)
                hasStarter = TRUE;
            else if (count < ARRAY_COUNT(reserve))
            {
                // Use the same roll as before. Sorting just the unstocked
                // stones by roll then ID needs no extra save bits or RNG.
                u32 key = (roll << 16) | item;
                u32 pos = count++;
                while (pos && reserve[pos - 1] > key)
                {
                    reserve[pos] = reserve[pos - 1];
                    --pos;
                }
                reserve[pos] = key;
                RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, item);
                continue;
            }
        }
        if (roll * 100 >= (u32)chance << 16)
            RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, item);
        else if (newItems && roll * 100 >= (u32)oldChance << 16)
            newItems[item / 8] |= 1u << (item % 8);
    }

    if (count)
    {
        u32 limit = EvolutionReserveUnlocked(count, difficulty, hasStarter);
        u32 before = newItems ? EvolutionReserveUnlocked(count, previous, hasStarter) : limit;
        u32 i;
        for (i = 0; i < limit; ++i)
        {
            item = (u16)reserve[i];
            RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, item);
            if (i >= before)
                newItems[item / 8] |= 1u << (item % 8);
        }
    }

    // The lowest roll always survives, even when no item met the first
    // threshold. The guaranteed item can never disappear or look new later.
    if (bestItem != ITEM_NONE)
    {
        RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, bestItem);
        if (newItems)
            newItems[bestItem / 8] &= ~(1u << (bestItem % 8));
    }
}

static void OpenMartQuery(u16 itemCategory, u16 *minSalePrice, u16 difficulty, u16 previous, u8 *newItems)
{
    bool8 applyRandomChance = FALSE;
    bool8 applyPriceRange = TRUE;
    u16 maxPriceRange = 65000;
    u16 originalItemCategory = itemCategory;

    if (Rogue_GetModeRules()->forceFullShopInventory)
        difficulty = ROGUE_FINAL_CHAMP_DIFFICULTY;

    gRogueLocal.rngSeedToRestore = gRngRogueValue;

    if(itemCategory == ROGUE_SHOP_COURIER)
    {
        u16 range = IsRareShopActive() ? 5 : 4;

        switch (RogueRandomRange(range, 0))
        {
        case 0:
            itemCategory = ROGUE_SHOP_TMS;
            break;
        case 1:
            itemCategory = ROGUE_SHOP_BALLS;
            break;
        case 2:
            itemCategory = ROGUE_SHOP_BATTLE_ENHANCERS;
            break;
        case 3:
            itemCategory = ROGUE_SHOP_HELD_ITEMS;
            break;
        case 4:
            itemCategory = ROGUE_SHOP_RARE_HELD_ITEMS;
            break;
        
        default:
            AGB_ASSERT(FALSE);
            itemCategory = ROGUE_SHOP_TMS;
            break;
        }

        difficulty = ROGUE_FINAL_CHAMP_DIFFICULTY;
    }

    RogueItemQuery_Begin();
    RogueItemQuery_IsItemActive();

    RogueItemQuery_IsStoredInPocket(QUERY_FUNC_EXCLUDE, POCKET_KEY_ITEMS);

    switch (itemCategory)
    {
    case ROGUE_SHOP_GENERAL:
        RogueItemQuery_IsGeneralShopItem(QUERY_FUNC_INCLUDE);
        {
            u8 pocket;
            for(pocket = POCKET_NONE + 1; pocket <= POCKET_KEY_ITEMS; ++pocket)
            {
                switch (pocket)
                {
                // Allow these pockets
                case POCKET_ITEMS:
                case POCKET_MEDICINE:
                    break;

                default:
                    RogueItemQuery_IsStoredInPocket(QUERY_FUNC_EXCLUDE, pocket);
                    break;
                }
            }
        }
        
        if(Rogue_IsRunActive())
        {
            maxPriceRange = MartPriceLimit(itemCategory, difficulty);
        }
        else
        {
            if(!RogueHub_HasUpgrade(HUB_UPGRADE_MARTS_GENERAL_STOCK))
            {
                maxPriceRange = 1200;
                RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_FULL_HEAL);
            }
        }
        break;

    case ROGUE_SHOP_BALLS:
        RogueItemQuery_IsStoredInPocket(QUERY_FUNC_INCLUDE, POCKET_POKE_BALLS);
        *minSalePrice = 100;
        
        if(Rogue_IsRunActive())
        {
            maxPriceRange = MartPriceLimit(itemCategory, difficulty);
        }
        else
        {
            if(!RogueHub_HasUpgrade(HUB_UPGRADE_MARTS_POKE_BALLS_STOCK))
            {
                RogueItemQuery_InPriceRange(QUERY_FUNC_INCLUDE, 10, 600);
                RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_ULTRA_BALL);
            }
        }
        break;

    case ROGUE_SHOP_TMS:
        RogueItemQuery_IsStoredInPocket(QUERY_FUNC_INCLUDE, POCKET_TM_HM);
        *minSalePrice = 0;
        applyRandomChance = TRUE;

        if(!Rogue_IsRunActive())
        {
            if(!RogueHub_HasUpgrade(HUB_UPGRADE_MARTS_TMS_STOCK))
            {
#ifdef ROGUE_EXPANSION
                maxPriceRange = 15000;
#else
                maxPriceRange = 8000;
#endif
            }
        }
        break;

    case ROGUE_SHOP_BATTLE_ENHANCERS:
        RogueItemQuery_IsGeneralShopItem(QUERY_FUNC_EXCLUDE);

#ifdef ROGUE_EXPANSION
        // Mints are in treat shop
        RogueMiscQuery_EditRange(QUERY_FUNC_EXCLUDE, ITEM_LONELY_MINT, ITEM_SERIOUS_MINT);
#endif
        {
            u8 pocket;
            for(pocket = POCKET_NONE + 1; pocket <= POCKET_KEY_ITEMS; ++pocket)
            {
                switch (pocket)
                {
                // Allow these pockets
                case POCKET_ITEMS:
                case POCKET_MEDICINE:
                    break;

                default:
                    RogueItemQuery_IsStoredInPocket(QUERY_FUNC_EXCLUDE, pocket);
                    break;
                }
            }
        }
        applyRandomChance = TRUE;
        break;

    case ROGUE_SHOP_HELD_ITEMS:
        RogueItemQuery_IsStoredInPocket(QUERY_FUNC_INCLUDE, POCKET_HELD_ITEMS);
        *minSalePrice = 0;
        applyRandomChance = TRUE;
        break;

    case ROGUE_SHOP_RARE_HELD_ITEMS:
#ifdef ROGUE_EXPANSION
        RogueItemQuery_IsStoredInPocket(QUERY_FUNC_INCLUDE, POCKET_STONES);
        applyRandomChance = TRUE;
#else
        AGB_ASSERT(FALSE);
#endif
        break;

    case ROGUE_SHOP_QUEST_REWARDS:
        AGB_ASSERT(FALSE);
        break;

    case ROGUE_SHOP_BERRIES:
        RogueItemQuery_IsStoredInPocket(QUERY_FUNC_INCLUDE, POCKET_BERRIES);
        if(Rogue_IsRunActive())
            *minSalePrice = 1000;
        else
            *minSalePrice = 2500;
        applyRandomChance = TRUE;
        break;

    case ROGUE_SHOP_TREATS:
        // Pokeblock and mints
        RogueItemQuery_IsStoredInPocket(QUERY_FUNC_INCLUDE, POCKET_POKEBLOCK);

        if(Rogue_IsRunActive())
        {
            // No need to sell these in run
            RogueMiscQuery_EditRange(QUERY_FUNC_EXCLUDE, ITEM_POKEBLOCK_HP, ITEM_POKEBLOCK_SPDEF);
        }
        else
        {
            // In Vanilla this shop only sells pokeblock
#ifdef ROGUE_EXPANSION
            if(!RogueHub_HasUpgrade(HUB_UPGRADE_MARKET_TREAT_SHOP_STOCK))
                RogueMiscQuery_EditRange(QUERY_FUNC_EXCLUDE, FIRST_ITEM_POKEBLOCK, LAST_ITEM_POKEBLOCK);
#endif
        }
        

#ifdef ROGUE_EXPANSION
        RogueMiscQuery_EditRange(QUERY_FUNC_INCLUDE, ITEM_LONELY_MINT, ITEM_SERIOUS_MINT);
#endif

        *minSalePrice = 1500;
        maxPriceRange = 10000;
        applyRandomChance = TRUE;
        break;

    case ROGUE_SHOP_CURSES:
        RogueItemQuery_Reset(QUERY_FUNC_EXCLUDE);
        RogueMiscQuery_EditRange(QUERY_FUNC_INCLUDE, FIRST_ITEM_CURSE, LAST_ITEM_CURSE);
        applyPriceRange = FALSE;
        break;

    case ROGUE_SHOP_CHARMS:
        RogueItemQuery_Reset(QUERY_FUNC_EXCLUDE);
        RogueMiscQuery_EditRange(QUERY_FUNC_INCLUDE, FIRST_ITEM_CHARM, LAST_ITEM_CHARM);
        applyPriceRange = FALSE;
        break;
    
    default:
        AGB_ASSERT(FALSE);
        break;
    }

    if(Rogue_GetModeRules()->forceFullShopInventory)
    {
        applyRandomChance = FALSE;
    }
    
    if(originalItemCategory == ROGUE_SHOP_COURIER)
    {
        applyRandomChance = FALSE;
    }

    // Run only items
    //if(!Rogue_IsRunActive())
    //{
    //    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_ESCAPE_ROPE);
    //}

    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_TINY_MUSHROOM);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_BIG_MUSHROOM);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_PEARL);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_BIG_PEARL);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_STARDUST);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_STAR_PIECE);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_NUGGET);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_ENERGY_POWDER);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_ENERGY_ROOT);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_HEAL_POWDER);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_BERRY_JUICE);

    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_MOOMOO_MILK);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_SODA_POP);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_FRESH_WATER);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_LEMONADE);

    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_LAVA_COOKIE);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_PREMIER_BALL);

#ifdef ROGUE_EXPANSION
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_PEWTER_CRUNCHIES);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_RAGE_CANDY_BAR);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_LAVA_COOKIE);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_OLD_GATEAU);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_CASTELIACONE);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_LUMIOSE_GALETTE);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_SHALOUR_SABLE);
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_BIG_MALASADA);
#endif

    // Remove quests unlocks
    if(!Rogue_IsRunActive() && !RogueDebug_GetConfigToggle(DEBUG_TOGGLE_DEBUG_SHOPS))
    {
        u16 questId, i, rewardCount;
        struct RogueQuestReward const* reward;

        for(questId = 0; questId < QUEST_ID_COUNT; ++questId)
        {
            if(!RogueQuest_HasCollectedRewards(questId))
            {
                // TODO - If this is slow probably want to break this out to only check items or quests which definately have shop items as rewards
                rewardCount = RogueQuest_GetRewardCount(questId);

                for(i = 0; i < rewardCount; ++i)
                {
                    reward = RogueQuest_GetReward(questId, i);
                    if(reward->type == QUEST_REWARD_SHOP_ITEM)
                    {
                        RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, reward->perType.shopItem.item);
                    }
                }
            }
        }
    }

    // Remove EV items
    if(!Rogue_IsRunActive() || !Rogue_GetConfigToggle(CONFIG_TOGGLE_EV_GAIN))
    {
        RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_HP_UP);
        RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_PROTEIN);
        RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_IRON);
        RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_CALCIUM);
        RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_ZINC);
        RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_CARBOS);
#ifdef ROGUE_EXPANSION
        RogueMiscQuery_EditRange(QUERY_FUNC_EXCLUDE, ITEM_HP_UP, ITEM_CARBOS);
#endif
    }

#ifdef ROGUE_EXPANSION
    //Always exclude feathers from shop
    RogueMiscQuery_EditRange(QUERY_FUNC_EXCLUDE, ITEM_HEALTH_FEATHER, ITEM_SWIFT_FEATHER);
#endif

    // Only show items with a valid price
    if(RogueDebug_GetConfigToggle(DEBUG_TOGGLE_DEBUG_SHOPS))
    {
        *minSalePrice = 0;
    }
    else
    {
        if(applyPriceRange)
            RogueItemQuery_InPriceRange(QUERY_FUNC_INCLUDE, 10, maxPriceRange);

        if(Rogue_IsRunActive())
        {
            // Always allow to always buy revives if players have this on
            if(itemCategory == ROGUE_SHOP_GENERAL && !Rogue_ShouldReleaseFaintedMons())
                RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_REVIVE);

            if (applyRandomChance)
                FilterRunMart(itemCategory, difficulty, previous, newItems);
            else if (newItems && (itemCategory == ROGUE_SHOP_GENERAL || itemCategory == ROGUE_SHOP_BALLS))
            {
                u16 limit = MartPriceLimit(itemCategory, previous);
                u32 item;
                for (item = ITEM_NONE + 1; item < ITEMS_COUNT; ++item)
                {
                    if (RogueMiscQuery_CheckState(item) && item != ITEM_REVIVE && ItemId_GetPrice(item) > limit)
                        newItems[item / 8] |= 1u << (item % 8);
                }
            }
        }
    }
}

// Read-only inventory checks must not mark the shop as visited.
void Rogue_OpenMartQuery(u16 itemCategory, u16 *minSalePrice)
{
    OpenMartQuery(itemCategory, minSalePrice, Rogue_GetCurrentDifficulty(), 0, NULL);
}

const u16 *Rogue_OpenMartList(u16 itemCategory, u16 *minSalePrice, u8 sortMode, u16 *newItemCount)
{
    u8 newItems[(ITEMS_COUNT + 7) / 8] = {0};
    u16 difficulty = Rogue_GetCurrentDifficulty();
    u16 visit = RecordMartVisit(itemCategory, difficulty);
    u16 previous = visit ? visit - 1 : difficulty;
    u8 *markers = previous < difficulty ? newItems : NULL;

    OpenMartQuery(itemCategory, minSalePrice, max(previous, difficulty), previous, markers);
    RogueListQuery_Begin();
    return RogueListQuery_CollapseMartItems(sortMode, markers, newItemCount);
}

void Rogue_CloseMartQuery()
{
    RogueItemQuery_End();
    gRngRogueValue = gRogueLocal.rngSeedToRestore;
}

static void ApplyTutorMoveCapacity(u8* count, u16* moves, u16 capacity)
{
    u16 i;
    u16 randIdx;
    RAND_TYPE startSeed = gRngRogueValue;

    while(*count > capacity)
    {
        
        if(Rogue_IsRunActive())
            randIdx = RogueRandom() % *count;
        else
            randIdx = 0; // Always take from the front, as that's where the "good moves" are

        --*count;

        for(i = randIdx; i < *count; ++i)
        {
            moves[i] = moves[i + 1];
        }
    }

    gRngRogueValue = startSeed;
}

void Rogue_ModifyTutorMoves(struct Pokemon* mon, u8 tutorType, u8* count, u8* hiddenCount, u16* moves)
{
    if(tutorType != 0) // TEACH_STATE_RELEARN
    {
        u16 difficulty;
        u16 capacity = 0; // MAX is 0
        u8 startCount = *count;
    
        if(Rogue_IsRunActive())
        {
            difficulty = Rogue_GetCurrentDifficulty();

            //if(FlagGet(FLAG_ROGUE_GAUNTLET_MODE))
            //    difficulty = 13;

            if(difficulty < 8)
                capacity = 3 + difficulty * 1;
        }
        else
        {
            // TODO - Reimplement moves maybe?

            //capacity = 5;
//
            //if(IsQuestCollected(QUEST_NoFainting2) && IsQuestCollected(QUEST_NoFainting3))
            //    capacity = 0;
            //else if(IsQuestCollected(QUEST_NoFainting2) || IsQuestCollected(QUEST_NoFainting3))
            //    capacity += 5;
        }

        // TEMP
        capacity = 0;

        if(capacity != 0)
        {
            ApplyTutorMoveCapacity(count, moves, capacity);
        }

        *hiddenCount = startCount - *count;
        
        // Remove moves we already know (We want to do this after capacity so the randomisation is consistent)
        {
            u16 readIdx;
            u16 writeIdx = 0;

            for(readIdx = 0; readIdx < *count; ++readIdx)
            {
                if(!MonKnowsMove(mon, moves[readIdx]))
                {
                    moves[writeIdx++] = moves[readIdx];
                }
            }

            *count = writeIdx;
        }
    }
}

void Rogue_CorrectMonDetails(struct Pokemon* party, u8 count)
{
    u8 i;

    for(i = 0; i < count; ++i)
    {
        Rogue_CorrectBoxMonDetails(&party[i].box);
    }
}

void Rogue_CorrectBoxMonDetails(struct BoxPokemon* mon)
{
    // The name is derived on read. Refresh the stored text variant for our own Pokémon.
    u32 otId = GetBoxMonData(mon, MON_DATA_OT_ID, NULL);

    if(!IsOtherTrainer(otId))
    {
        u16 gender = RoguePlayer_GetTextVariantId();

        SetBoxMonData(mon, MON_DATA_OT_GENDER, &gender);
    }
}

static bool8 IsRareWeightedSpecies(u16 species)
{
    if(RoguePokedex_GetSpeciesBST(species) >= 570)
    {
        if(Rogue_GetMaxEvolutionCount(species) == 0)
            return TRUE;
    }

    return FALSE;
}

static u8 RandomiseWildEncounters_CalculateWeight(u16 index, u16 species, void* data)
{
#ifdef ROGUE_EXPANSION
    switch (species)
    {
    case SPECIES_DEERLING:
    case SPECIES_SAWSBUCK:
        if(RogueToD_GetSeason() != SEASON_SPRING)
            return 0;
        break;

    case SPECIES_DEERLING_SUMMER:
    case SPECIES_SAWSBUCK_SUMMER:
        if(RogueToD_GetSeason() != SEASON_SUMMER)
            return 0;
        break;

    case SPECIES_DEERLING_AUTUMN:
    case SPECIES_SAWSBUCK_AUTUMN:
        if(RogueToD_GetSeason() != SEASON_AUTUMN)
            return 0;
        break;

    case SPECIES_DEERLING_WINTER:
    case SPECIES_SAWSBUCK_WINTER:
        if(RogueToD_GetSeason() != SEASON_WINTER)
            return 0;
        break;

    case SPECIES_LYCANROC:
        if(RogueToD_IsNight() || RogueToD_IsDusk())
            return 0;
        break;

    case SPECIES_LYCANROC_MIDNIGHT:
        if(!RogueToD_IsNight())
            return 0;
        break;

    case SPECIES_LYCANROC_DUSK:
        if(!RogueToD_IsDusk())
            return 0;
        break;

    case SPECIES_ROCKRUFF:
        if(RogueToD_IsDusk())
            return 0;
        break;

    case SPECIES_ROCKRUFF_OWN_TEMPO:
        if(!RogueToD_IsDusk())
            return 0;
        break;

    default:
        break;
    }

#endif

    if(RoguePokedex_IsSpeciesParadox(species))
    {
        if(Rogue_GetCurrentDifficulty() < ROGUE_GYM_MID_DIFFICULTY)
            return 0;
    }

    if(IsRareWeightedSpecies(species))
    {
        // Rare species become more common into late game
        if(Rogue_GetCurrentDifficulty() >= ROGUE_GYM_MID_DIFFICULTY + 1)
            return 3;
        else if(Rogue_GetCurrentDifficulty() >= ROGUE_GYM_MID_DIFFICULTY - 1)
            return 2;
        else
            return 1;
    }

    return 3;
}

static u8 RandomiseWildEncounters_CalculateInitialWeight(u16 index, u16 species, void* data)
{
    // For the 1st encounter, we ensure we will have a mon of that typ
    u8 typeHint = *((u8*)data);

    if(RoguePokedex_GetSpeciesType(species, 0) == typeHint || RoguePokedex_GetSpeciesType(species, 1) == typeHint)
        return RandomiseWildEncounters_CalculateWeight(index, species, NULL);
    else
        return 0;
}

static void BeginWildEncounterQuery(bool8 anyType)
{
    u8 maxlevel = CalculateWildLevel(0);
    u32 typeFlags = 0;

    if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_ROUTE)
    {
        typeFlags = Rogue_GetTypeFlagsFromArray(
            &gRogueRouteTable.routes[gRogueRun.currentRouteIndex].wildTypeTable[0], 
            ARRAY_COUNT(gRogueRouteTable.routes[gRogueRun.currentRouteIndex].wildTypeTable)
        );
    }
    else if (anyType)
    {
        // Kleen | A zero mask disables both type filters in the query.
        // Leave the active dex, evolution, level and curse filters intact.
        AGB_ASSERT(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_HONEY_TREE);
    }
    else if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_HONEY_TREE)
    {
        u8 type;

        do
        {
            type = RogueRandom() % NUMBER_OF_MON_TYPES;
        }
        while(!IS_STANDARD_TYPE(type));

        typeFlags = MON_TYPE_VAL_TO_FLAGS(type);
    }
    else
    {
        AGB_ASSERT(FALSE);
    }

    RogueMonQuery_Begin();

    RogueMonQuery_IsSpeciesActive();

    // Prefilter to mons of types we're interested in
    RogueMonQuery_EvosContainType(QUERY_FUNC_INCLUDE, typeFlags);
    RogueMonQuery_IsLegendary(QUERY_FUNC_EXCLUDE);

    RogueMonQuery_TransformIntoEggSpecies();
    RogueMonQuery_TransformIntoEvos(maxlevel - min(6, maxlevel - 1), FALSE, FALSE);

    // Now we've evolved we're only caring about mons of this type
    RogueMonQuery_IsOfType(QUERY_FUNC_INCLUDE, typeFlags);

    // Now transform back into egg species, so the spawning should still be deteministic 
    // (although the type hints could be invalid)
    if(IsCurseActive(EFFECT_WILD_EGG_SPECIES))
        RogueMonQuery_TransformIntoEggSpecies();

    // Remove random entries until we can safely calcualte weights without going over
    while(RogueWeightQuery_IsOverSafeCapacity())
    {
        RogueMiscQuery_FilterByChance(RogueRandom(), QUERY_FUNC_INCLUDE, 50, WILD_ENCOUNTER_GRASS_CAPACITY);
    }
}

static void EndWildEncounterQuery()
{
    RogueMonQuery_End();
}

static void RollWildEncounters(bool8 anyType)
{
    BeginWildEncounterQuery(anyType);
    {
        u8 i;
        RogueWeightQuery_Begin();

        if (anyType)
            RogueWeightQuery_CalculateWeights(RandomiseWildEncounters_CalculateWeight, NULL);
        else
        {
            u8 typeHint = Rogue_GetTypeForHintForRoom(&gRogueAdvPath.rooms[gRogueRun.adventureRoomId]);
            RogueWeightQuery_CalculateWeights(RandomiseWildEncounters_CalculateInitialWeight, &typeHint);
        }

        for(i = 0; i < WILD_ENCOUNTER_GRASS_CAPACITY; ++i)
        {
            if(i == 0 && !anyType)
            {
                if(RogueWeightQuery_HasAnyWeights())
                {
                    // We actually have a mon of this type
                    gRogueRun.wildEncounters.species[i] = RogueWeightQuery_SelectRandomFromWeightsWithUpdate(RogueRandom(), 0);

                    // Reroll query to allow anything now
                    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, gRogueRun.wildEncounters.species[i]);
                    RogueWeightQuery_CalculateWeights(RandomiseWildEncounters_CalculateWeight, NULL);
                    continue;
                }
                else
                {
                    // Reroll query to allow anything and fallback to below (Can hit here if no mon of hint type e.g. gen 1 on dark hint route)
                    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, gRogueRun.wildEncounters.species[i]);
                    RogueWeightQuery_CalculateWeights(RandomiseWildEncounters_CalculateWeight, NULL);
                }
            }

            if(RogueWeightQuery_HasAnyWeights())
                gRogueRun.wildEncounters.species[i] = RogueWeightQuery_SelectRandomFromWeightsWithUpdate(RogueRandom(), 0);
            else
                gRogueRun.wildEncounters.species[i] = SPECIES_NONE;

            gRogueRun.wildEncounters.catchCounts[i] = 0;
        }

        RogueWeightQuery_End();
    }
    EndWildEncounterQuery();
}

// Kleen | Honey Tree grass normally picks one type. Some dexes have no
// legal candidates for that type (Dark in Kanto RBY). Retry once without
// the type constraint, using the room seed so a quick load gives the same
// result. The next room's RNG, tree visitor and Pokeblock bait are separate.
static bool8 RepairEmptyHoneyTreeGrass(void)
{
    RAND_TYPE saved;
    if (gRogueAdvPath.currentRoomType != ADVPATH_ROOM_HONEY_TREE
     || gRogueRun.wildEncounters.species[0] != SPECIES_NONE
     || gRogueRun.adventureRoomId >= ARRAY_COUNT(gRogueAdvPath.rooms))
        return FALSE;

    saved = gRngRogueValue;
    SeedRogueRng(gRogueAdvPath.rooms[gRogueRun.adventureRoomId].rngSeed);
    RollWildEncounters(TRUE);
    gRngRogueValue = saved;
    return gRogueRun.wildEncounters.species[0] != SPECIES_NONE;
}

static void RandomiseWildEncounters(void)
{
    RollWildEncounters(FALSE);
    RepairEmptyHoneyTreeGrass();
}

#if TESTING
void Rogue_TestRollHoneyTreeGrass(void)
{
    RandomiseWildEncounters();
}

u8 Rogue_TestNotifyTrackedEncounters(u16 visitor)
{
    return NotifyTrackedEncounters(visitor);
}
#endif

bool8 Rogue_CanScatterPokeblock(u16 itemId)
{
    if(Rogue_IsRunActive())
    {
        if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_HONEY_TREE)
        {
            if(itemId != ITEM_POKEBLOCK_SHINY)
                return TRUE;
        }
        else
            return VarGet(VAR_ROGUE_ACTIVE_POKEBLOCK) == ITEM_NONE && GetCurrentWildEncounterCount() > 0;
    }

    return FALSE;
}

bool8 Rogue_RerollSingleWildSpecies(u8 type)
{
    bool8 success = FALSE;

    BeginWildEncounterQuery(FALSE);
    RogueMonQuery_IsOfType(QUERY_FUNC_INCLUDE, MON_TYPE_VAL_TO_FLAGS(type));

    {
        RogueWeightQuery_Begin();
        RogueWeightQuery_FillWeights(1);

        if(RogueWeightQuery_HasAnyWeights())
        {
            u16 species = RogueWeightQuery_SelectRandomFromWeights(Random());
            u8 index = Random() % GetCurrentWildEncounterCount();

            gRogueRun.wildEncounters.species[index] = species;
            success = TRUE;
        }
        else
        {
            success = FALSE;
        }

        RogueWeightQuery_End();
    }

    EndWildEncounterQuery();

    return success;
}

static bool8 HasHoneyTreeEncounterPending()
{
    return gRogueRun.honeyTreePokeblockTypeFlags != 0;
}

static void ClearHoneyTreePokeblock()
{
    gRogueRun.honeyTreePokeblockTypeFlags = 0;
}

bool8 Rogue_TryAddHoneyTreePokeblock(u16 itemId)
{
    // Shiny pokeblock isn't supported by honey tree atm for balance concerns
    if(itemId >= FIRST_ITEM_POKEBLOCK && itemId <= LAST_ITEM_POKEBLOCK && itemId != ITEM_POKEBLOCK_SHINY)
    {
        //u16 itemId = FIRST_ITEM_POKEBLOCK + i;
        u8 type = ItemId_GetSecondaryId(itemId);
        u32 mask = MON_TYPE_VAL_TO_FLAGS(type);

        if(mask != 0)
        {
            if((gRogueRun.honeyTreePokeblockTypeFlags & mask) == 0)
            {
                gRogueRun.honeyTreePokeblockTypeFlags |= mask;
                return 1;
            }

            return 2;
        }
    }

    return 0;
}

static u8 RandomiseFishingEncounters_CalculateWeight(u16 index, u16 species, void* data)
{
    if(IsRareWeightedSpecies(species))
        return 1;

    return 10;
}

static void RandomiseFishingEncounters(void)
{
    RogueMonQuery_Begin();

    RogueMonQuery_IsSpeciesActive();

    // Prefilter to mons of types we're interested in
    RogueMonQuery_EvosContainType(QUERY_FUNC_INCLUDE, MON_TYPE_VAL_TO_FLAGS(TYPE_WATER));
    RogueMonQuery_IsLegendary(QUERY_FUNC_EXCLUDE);

    RogueMonQuery_TransformIntoEggSpecies();

    // Now we've evolved we're only caring about mons of this type
    RogueMonQuery_IsOfType(QUERY_FUNC_INCLUDE, MON_TYPE_VAL_TO_FLAGS(TYPE_WATER));

    {
        u8 i;
        RogueWeightQuery_Begin();

        RogueWeightQuery_CalculateWeights(RandomiseFishingEncounters_CalculateWeight, NULL);

        for(i = 0; i < WILD_ENCOUNTER_WATER_CAPACITY; ++i)
        {
            if(RogueWeightQuery_HasAnyWeights())
                gRogueRun.wildEncounters.species[WILD_ENCOUNTER_GRASS_CAPACITY + i] = RogueWeightQuery_SelectRandomFromWeightsWithUpdate(RogueRandom(), 0);
            else
                gRogueRun.wildEncounters.species[WILD_ENCOUNTER_GRASS_CAPACITY + i] = SPECIES_NONE;

            gRogueRun.wildEncounters.catchCounts[WILD_ENCOUNTER_GRASS_CAPACITY + i] = 0;
        }

        RogueWeightQuery_End();
    }

    RogueMonQuery_End();
}

void Rogue_SafariTypeForMap(u8* outArray, u8 arraySize)
{
    AGB_ASSERT(arraySize == 3);

    outArray[0] = TYPE_NONE;
    outArray[1] = TYPE_NONE;
    outArray[2] = TYPE_NONE;

    if(gMapHeader.mapLayoutId == LAYOUT_SAFARI_ZONE_SOUTH)
    {
        outArray[0] = TYPE_NORMAL;
        outArray[1] = TYPE_FIGHTING;
#ifdef ROGUE_EXPANSION
        outArray[2] = TYPE_FAIRY;
#endif
    }
    else if(gMapHeader.mapLayoutId == LAYOUT_SAFARI_ZONE_SOUTHWEST)
    {
        outArray[0] = TYPE_GRASS;
        outArray[1] = TYPE_POISON;
        outArray[2] = TYPE_DARK;
    }
    else if(gMapHeader.mapLayoutId == LAYOUT_SAFARI_ZONE_NORTHWEST)
    {
        outArray[0] = TYPE_DRAGON;
        outArray[1] = TYPE_STEEL;
        outArray[2] = TYPE_PSYCHIC;
    }
    else if(gMapHeader.mapLayoutId == LAYOUT_SAFARI_ZONE_NORTH)
    {
        outArray[0] = TYPE_FLYING;
        outArray[1] = TYPE_GHOST;
        outArray[2] = TYPE_FIRE;
    }
    else if(gMapHeader.mapLayoutId == LAYOUT_SAFARI_ZONE_NORTHEAST)
    {
        outArray[0] = TYPE_ROCK;
        outArray[1] = TYPE_GROUND;
        outArray[2] = TYPE_ELECTRIC;
    }
    else // SAFARI_ZONE_SOUTHEAST
    {
        outArray[0] = TYPE_WATER;
        outArray[1] = TYPE_BUG;
        outArray[2] = TYPE_ICE;
    }
}

static void RandomiseSafariWildEncounters(void)
{
    // No longer supported code path
    AGB_ASSERT(FALSE);
}

static void ResetTrainerBattles(void)
{
    // Reset trainer encounters
    s16 i;
    for(i = 0; i < TRAINERS_COUNT; ++i)
    {
        ClearTrainerFlag(i);
    }
}

static bool8 RogueRandomChanceTrainer();

static void RandomiseEnabledTrainers()
{
    u16 i;
    u16 activeTrainers = 0;
    u16 trainerBuffer[ROGUE_TRAINER_COUNT];

    if (gRogueAdvPath.currentRoomType == ADVPATH_ROOM_BATTLE_TOWER)
    {
        // Kleen | The Tower has six physical trainer slots. Query only the
        // ones we can spawn and clear every leftover slot from the last map.
        u8 count = RogueRandomChance(20, 0) ? 5 + RogueRandomRange(2, 0) : 3 + RogueRandomRange(3, 0);
        Rogue_ChooseSpectatorTrainers(trainerBuffer, count);
        for (i = 0; i < ROGUE_MAX_ACTIVE_TRAINER_COUNT; ++i)
            Rogue_SetDynamicTrainer(i, i < count ? trainerBuffer[i] : TRAINER_NONE);
        return;
    }

    if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_TEAM_HIDEOUT)
        Rogue_ChooseTeamHideoutTrainers(trainerBuffer, ARRAY_COUNT(trainerBuffer));
    else if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_BOSS)
        Rogue_ChooseSpectatorTrainers(trainerBuffer, ARRAY_COUNT(trainerBuffer));
    else
        Rogue_ChooseRouteTrainers(trainerBuffer, ARRAY_COUNT(trainerBuffer));

    for(i = 0; i < ROGUE_MAX_ACTIVE_TRAINER_COUNT; ++i)
    {
        if(RogueRandomChanceTrainer())
        {
            Rogue_SetDynamicTrainer(i, trainerBuffer[i]);
            ++activeTrainers;
        }
        else
            Rogue_SetDynamicTrainer(i, TRAINER_NONE);
    }

    // May only limited number of trainers active
    if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_BOSS)
    {
        while(activeTrainers > 12)
        {
            i = RogueRandom() % ROGUE_MAX_ACTIVE_TRAINER_COUNT;

            if(Rogue_GetDynamicTrainer(i) != TRAINER_NONE)
            {
                Rogue_SetDynamicTrainer(i, TRAINER_NONE);
                --activeTrainers;
            }
        }
    }
}

u8 GetLeadMonLevel(void);

static u8 CalculateWildLevel(u8 variation)
{
    u8 wildLevel;
    u8 playerLevel = Rogue_CalculatePlayerMonLvl();

    if(GetSafariZoneFlag())
    {
        if((Random() % 6) == 0)
        {
            // Occasionally throw in starter level mons
            wildLevel = 7;
        }
        else
        {
            wildLevel = GetLeadMonLevel();
        }
    }
    else if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_LEGENDARY || gRogueAdvPath.currentRoomType == ADVPATH_ROOM_WILD_DEN)
    {
        wildLevel = playerLevel - 5;
    }
    else if(playerLevel < 10)
    {
        wildLevel = 4;
    }
    else
    {
        wildLevel = playerLevel - 7;
    }

    variation = min(variation, wildLevel);

    if(variation != 0)
        return wildLevel - (Random() % variation);
    else
        return wildLevel;
}

u8 Rogue_GetEncounterDifficultyModifier()
{
    switch (gRogueAdvPath.currentRoomType)
    {
    case ADVPATH_ROOM_ROUTE:
        return gRogueAdvPath.currentRoomParams.perType.route.difficulty;
    
    case ADVPATH_ROOM_TEAM_HIDEOUT:
        return ADVPATH_SUBROOM_ROUTE_TOUGH;
    }

    return ADVPATH_SUBROOM_ROUTE_AVERAGE;
}

u16 Rogue_GetTRMove(u16 trNumber)
{
    if(trNumber < NUM_TECHNICAL_RECORDS && Rogue_IsRunActive())
        return gRogueRun.dynamicTRMoves[trNumber];

    // Return dud moves for item pricing calcs etc.
    return MOVE_SPLASH;
}

static u8 TRMove_CalculateWeight(u16 index, u16 move, void* data)
{
    // We're specifically going to use moves which would be Tutor moves i.e. ignore moves like growl or splash
    u16 usage = gRoguePokemonSpecialMoveUsages[move];

    // If we don't have comp usage, the chance is impossible
    if(usage == 0)
        return 0;

    if(usage >= 300)
        return 5;
    if(usage >= 200)
        return 4;
    if(usage >= 100)
        return 3;
    if(usage >= 50)
        return 2;

    return 1;
}

static void RandomiseTRMoves()
{
    RogueMoveQuery_Begin();
    RogueMoveQuery_Reset(QUERY_FUNC_INCLUDE);

    RogueMoveQuery_IsTM(QUERY_FUNC_EXCLUDE);
    RogueMoveQuery_IsHM(QUERY_FUNC_EXCLUDE);

    RogueWeightQuery_Begin();
    {
        u8 i;
        RogueWeightQuery_CalculateWeights(TRMove_CalculateWeight, NULL);

        for(i = 0; i < NUM_TECHNICAL_RECORDS; ++i)
        {
            AGB_ASSERT(RogueWeightQuery_HasAnyWeights());
            gRogueRun.dynamicTRMoves[i] = RogueWeightQuery_SelectRandomFromWeightsWithUpdate(RogueRandom(), 0);
            AGB_ASSERT(gRogueRun.dynamicTRMoves[i] != MOVE_NONE);
        }
    }
    RogueWeightQuery_End();

    RogueMoveQuery_End();
}

static bool8 RogueRandomChanceTrainer()
{
    u8 difficultyLevel = Rogue_GetCurrentDifficulty();
    u8 difficultyModifier = Rogue_GetEncounterDifficultyModifier();
    s32 chance = 4 * (difficultyLevel + 1);

    if(Rogue_GetModeRules()->disableRouteTrainers)
    {
        return FALSE;
    }

    if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_BOSS)
    {
        // Scale with badge count
        switch (difficultyLevel)
        {
        case 0:
            chance = 1;
            break;
        
        case 1:
            chance = 5;
            break;
        
        case 2:
            chance = 10;
            break;
        
        case 3:
            chance = 20;
            break;
        
        case 4:
            chance = 35;
            break;
        
        case 5:
            chance = 55;
            break;

        case 6:
            chance = 80;
            break;

        default:
            chance = 100;
            break;
        }
    }
    else if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_TEAM_HIDEOUT)
    {
        // We want a good number of trainers in the hideout
        chance = max(66, chance);
    }
    else
    {
        if(difficultyModifier == ADVPATH_SUBROOM_ROUTE_CALM)
            chance = max(5, chance - 20); // Trainers are fewer
        else
            chance = max(15, chance); // Trainers are harder on tough routes
    }

    return RogueRandomChance(chance, FLAG_SET_SEED_TRAINERS);
}

static bool8 RogueRandomChanceItem()
{
    s32 chance;
    u8 difficultyModifier = Rogue_GetEncounterDifficultyModifier();

    if(difficultyModifier == ADVPATH_SUBROOM_ROUTE_CALM)
        chance = 65;
    else if(difficultyModifier == ADVPATH_SUBROOM_ROUTE_TOUGH)
        chance = 95;
    else
        chance = 80;

    return RogueRandomChance(chance, FLAG_SET_SEED_ITEMS);
}

static bool8 RogueRandomChanceBerry()
{
    u8 difficultyLevel = Rogue_GetCurrentDifficulty();
    u8 chance = max(10, 70 - min(65, 5 * difficultyLevel));

    return RogueRandomChance(chance, FLAG_SET_SEED_ITEMS);
}

static u8 RouteItems_CalculateWeight(u16 index, u16 itemId, void* data)
{
    u8 pocket = ItemId_GetPocket(itemId);
    u8 weight;

    // Kleen | Abbie's two jackpot rolls bypass the normal price range.
    // Keep their weights low even when the early item pool is small.
    if (gRogueAdvPath.currentRoomType == ADVPATH_ROOM_GAMESHOW)
    {
        if (itemId == ITEM_MASTER_BALL)
            return 1;
        if (itemId == ITEM_ESCAPE_ROPE)
            return 2;
    }

    switch (pocket)
    {
    case POCKET_TM_HM:
        weight = 3;
        break;

    case POCKET_HELD_ITEMS:
        weight = 3;
        break;

    case POCKET_STONES:
        weight = 6;
        break;

    case POCKET_MEDICINE:
    case POCKET_ITEMS:
        weight = 20;
        break;
    
    default:
        weight = 10;
        break;
    }

    return weight;
}

u8 GetCurrentDropRarity()
{
    u8 bonus = Rogue_GetModeRules()->adventureGenerator == ADV_GENERATOR_FAST_PATH;
    switch (gRogueAdvPath.currentRoomType)
    {
    case ADVPATH_ROOM_ROUTE:
        return bonus + gRogueRouteTable.routes[gRogueRun.currentRouteIndex].dropRarity;

    case ADVPATH_ROOM_TEAM_HIDEOUT:
        return bonus + 3;
    }

    return bonus;
}

static void RandomiseItemContent(u8 difficultyLevel, u8 itemCount)
{
    u8 difficultyModifier = Rogue_GetEncounterDifficultyModifier();
    u8 dropRarity = GetCurrentDropRarity();

    if(difficultyModifier == ADVPATH_SUBROOM_ROUTE_CALM) // Easy
    {
        if(dropRarity != 0)
            --dropRarity;
    }
    else if(difficultyModifier == ADVPATH_SUBROOM_ROUTE_TOUGH) // Hard
    {
        if(dropRarity != 0)
            ++dropRarity;
    }

    RogueItemQuery_Begin();
    {
        RogueItemQuery_IsItemActive();

        RogueItemQuery_IsStoredInPocket(QUERY_FUNC_EXCLUDE, POCKET_KEY_ITEMS);
        RogueItemQuery_IsStoredInPocket(QUERY_FUNC_EXCLUDE, POCKET_BERRIES);
        RogueItemQuery_IsStoredInPocket(QUERY_FUNC_EXCLUDE, POCKET_POKEBLOCK);

        RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, ITEM_PREMIER_BALL);

        RogueItemQuery_InPriceRange(QUERY_FUNC_INCLUDE, 50 + 100 * (difficultyLevel + dropRarity), 300 + 800 * (difficultyLevel + dropRarity));

        if(difficultyLevel <= 1)
        {
            //RogueItemQuery_IsStoredInPocket(QUERY_FUNC_EXCLUDE, POCKET_BERRIES);
        }

        if(difficultyLevel <= 3)
        {
            RogueItemQuery_IsHeldItem(QUERY_FUNC_EXCLUDE);
        }

        if(gRogueAdvPath.currentRoomType == ADVPATH_ROOM_TEAM_HIDEOUT)
        {
            // Allow rare candies and escape ropes in hideouts
            RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_RARE_CANDY);
            RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_ESCAPE_ROPE);
        }
        else if (gRogueAdvPath.currentRoomType == ADVPATH_ROOM_GAMESHOW)
        {
            RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_ESCAPE_ROPE);
            RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, ITEM_MASTER_BALL);
        }

        RogueWeightQuery_Begin();
        {
            u8 i;
            u16 itemId;

            RogueWeightQuery_CalculateWeights(RouteItems_CalculateWeight, NULL);

            for(i = 0; i < itemCount; ++i)
            {
                // Make unlikely to get this item again, but not impossible
                itemId = RogueWeightQuery_SelectRandomFromWeightsWithUpdate(RogueRandom(), 1);
                VarSet(VAR_ROGUE_ITEM_START + i, itemId);
            }
        }
        RogueWeightQuery_End();

    }
    RogueItemQuery_End();
}

static void RandomiseEnabledItems(void)
{
    s32 i;
    u8 difficultyLevel = Rogue_GetCurrentDifficulty();

    if(Rogue_GetModeRules()->forceEndGameRouteItems)
    {
        difficultyLevel = ROGUE_MAX_BOSS_COUNT - 1;
    }

    // Kleen | Only the first six map items are prizes. Roll all six
    // without the route's chance of an empty pedestal. The show uses its
    // own steeper difficulty curve but still respects the usual dex,
    // item and mode filters. No new save fields or persistent RNG state.
    bool32 gameShow = gRogueAdvPath.currentRoomType == ADVPATH_ROOM_GAMESHOW;
    u8 itemCount = gameShow ? GAME_SHOW_PRIZE_COUNT : ROGUE_ITEM_COUNT;
    if (gameShow)
        difficultyLevel = min(ROGUE_MAX_BOSS_COUNT - 1, 2 + difficultyLevel * 2);

    for(i = 0; i < itemCount; ++i)
    {
        if(gameShow || RogueRandomChanceItem())
        {
            // Clear flag to show
            FlagClear(FLAG_ROGUE_ITEM_START + i);
        }
        else
        {
            // Set flag to hide
            FlagSet(FLAG_ROGUE_ITEM_START + i);
        }
    }

    RandomiseItemContent(difficultyLevel, itemCount);
}

#if TESTING
void Rogue_TestGenerateGameShowPrizes(void)
{
    RandomiseEnabledItems();
}
#endif

static void RandomiseCharmItems(void)
{
    u16 tempBuffer[5];
    u16 tempBufferCount = 0;

    // Charm Items
    VarSet(VAR_ROGUE_ITEM0, Rogue_NextCharmItem(tempBuffer, tempBufferCount++));
    VarSet(VAR_ROGUE_ITEM1, Rogue_NextCharmItem(tempBuffer, tempBufferCount++));
    VarSet(VAR_ROGUE_ITEM2, Rogue_NextCharmItem(tempBuffer, tempBufferCount++));

    // Curse Items
    VarSet(VAR_ROGUE_ITEM10, Rogue_NextCurseItem(tempBuffer, tempBufferCount++));
    //VarSet(VAR_ROGUE_ITEM11, Rogue_NextCurseItem(tempBuffer, 4));
    //VarSet(VAR_ROGUE_ITEM12, Rogue_NextCurseItem(tempBuffer, 5));
}

#define FIRST_USELESS_BERRY_INDEX ITEM_RAZZ_BERRY
#define LAST_USELESS_BERRY_INDEX  ITEM_BELUE_BERRY

// Ignore enigma berry as it's useless in gen 3
#define BERRY_COUNT (LAST_BERRY_INDEX - FIRST_BERRY_INDEX)

static void RandomiseBerryTrees(void)
{
    RogueItemQuery_Begin();
    {
        RogueItemQuery_IsItemActive();
        RogueItemQuery_IsStoredInPocket(QUERY_FUNC_INCLUDE, POCKET_BERRIES);

        RogueWeightQuery_Begin();
        {
            u8 i, berryNum;
            u16 itemId;

            // The higher this number the less likely a berry repeats
            RogueWeightQuery_FillWeights(4);

            for(i = BERRY_TREE_ROUTE_FIRST; i <= BERRY_TREE_ROUTE_LAST; ++i)
            {
                if(RogueRandomChanceBerry())
                {
                    // Make unlikely to get this item again, but not impossible
                    itemId = RogueWeightQuery_SelectRandomFromWeightsWithUpdate(RogueRandom(), 1);
                    berryNum = ItemIdToBerryType(itemId);

                    PlantBerryTree(i, berryNum, BERRY_STAGE_BERRIES, FALSE);
                }
                else
                {
                    RemoveBerryTree(i);
                }
            }
        }
        RogueWeightQuery_End();

    }
    RogueItemQuery_End();
}
