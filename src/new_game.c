#include "global.h"
#include "battle_tweaks.h"
#include "innate_options.h"
#include "constants/items.h"

#include "new_game.h"
#include "random.h"
#include "pokemon.h"
#include "roamer.h"
#include "script.h"
#include "lottery_corner.h"
#include "play_time.h"
#include "match_call.h"
#include "load_save.h"
#include "berry.h"
#include "rtc.h"
#include "easy_chat.h"
#include "event_data.h"
#include "money.h"
#include "trainer_hill.h"
#include "coins.h"
#include "text.h"
#include "overworld.h"
#include "battle_records.h"
#include "item.h"
#include "pokedex.h"
#include "frontier_util.h"
#include "pokedex.h"
#include "save.h"
#include "strings.h"
#include "string_util.h"
#include "link_rfu.h"
#include "main.h"
#include "contest.h"
#include "item_menu.h"
#include "pokemon_storage_system.h"
#include "decoration_inventory.h"
#include "player_pc.h"
#include "field_specials.h"
#include "union_room_chat.h"
#include "constants/items.h"

#include "rogue_controller.h"

extern const u8 EventScript_ResetAllMapFlags[];

static void ClearFrontierRecord(void);
static void WarpToTruck(void);
static void WarpToIntro(void);
static void ResetMiniGamesRecords(void);

EWRAM_DATA bool8 gDifferentSaveFile = FALSE;
EWRAM_DATA bool8 gEnableContestDebugging = FALSE;

void SetTrainerId(u32 trainerId, u8 *dst)
{
    dst[0] = trainerId;
    dst[1] = trainerId >> 8;
    dst[2] = trainerId >> 16;
    dst[3] = trainerId >> 24;
}

u32 GetTrainerId(u8 *trainerId)
{
    return (trainerId[3] << 24) | (trainerId[2] << 16) | (trainerId[1] << 8) | (trainerId[0]);
}

void CopyTrainerId(u8 *dst, u8 *src)
{
    s32 i;
    for (i = 0; i < TRAINER_ID_LENGTH; i++)
        dst[i] = src[i];
}

static void InitPlayerTrainerId(void)
{
    u32 trainerId = ((u32)(Random() << 16) | (u32)Random()) & OTID_FLAG_STANDARD_MASK;
    SetTrainerId(trainerId, gSaveBlockPlayerPtr->playerTrainerId);  /* FOUR_SAVE_BLOCKS */
}

// L=A isnt set here for some reason.
static void SetDefaultOptions(void)
{
    gSaveBlockPlayerPtr->optionsTextSpeed = OPTIONS_TEXT_SPEED_MID;
    gSaveBlockPlayerPtr->optionsWindowFrameType = 0;
    gSaveBlockPlayerPtr->optionsSound = OPTIONS_SOUND_MONO;
    gSaveBlockPlayerPtr->optionsPopupSoundOff = FALSE;
    gSaveBlockPlayerPtr->optionsSoundChannelBGM = 10;
    gSaveBlockPlayerPtr->optionsSoundChannelSE = 10;
    gSaveBlockPlayerPtr->optionsSoundChannelBattleSE = 10;
    gSaveBlockPlayerPtr->optionsWildBattleScene = OPTIONS_BATTLE_SCENE_2X;
    gSaveBlockPlayerPtr->optionsTrainerBattleScene = OPTIONS_BATTLE_SCENE_1X;
    gSaveBlockPlayerPtr->optionsBossBattleScene = OPTIONS_BATTLE_SCENE_1X;
    gSaveBlockPlayerPtr->optionsAutoRunToggle = FALSE;
    gSaveBlockPlayerPtr->optionsNicknameMode = OPTIONS_NICKNAME_MODE_ASK;
    gSaveBlockPlayerPtr->optionsLowHealthBeep = OPTIONS_HEALTH_BEEP_3_BEEPS;
    gSaveBlockPlayerPtr->timeOfDayVisuals = TRUE;
    gSaveBlockPlayerPtr->seasonVisuals = TRUE;
    gSaveBlockPlayerPtr->weatherVisuals = TRUE;
    gSaveBlockPlayerPtr->regionMapZoom = FALSE;  /* FOUR_SAVE_BLOCKS */
    SetAllInnatesEnabled(FALSE);  /* GLOBAL_INNATES */
    // Set defaults only on profile creation. Loading a v9 save keeps its choices.
    gSaveBlockPlayerPtr->optionsAlwaysCatch = TRUE;  /* GUARANTEED_CATCH FOUR_SAVE_BLOCKS */
    gSaveBlockPlayerPtr->optionsKeepFainted = TRUE;  /* KEEP_FAINTED_RULES FOUR_SAVE_BLOCKS */
    gSaveBlockPlayerPtr->disabledTweaks = 0;
    gSaveBlockPlayerPtr->developmentTools = 0;  /* DEBUG_MENU_ACCESS FOUR_SAVE_BLOCKS */
    
    Rogue_SetDefaultOptions();
}

static void ClearPokedexFlags(void)
{
    gUnusedPokedexU8 = 0;
}

void ClearAllContestWinnerPics(void)
{
    ClearContestWinnerPicsInContestHall();
}

static void ClearFrontierRecord(void)
{
    CpuFill32(0, &gSaveBlockPlayerPtr->frontier, sizeof(gSaveBlockPlayerPtr->frontier));

    gSaveBlockPlayerPtr->frontier.opponentNames[0][0] = EOS;
    gSaveBlockPlayerPtr->frontier.opponentNames[1][0] = EOS;
}

static void UNUSED WarpToTruck(void)
{
    // HMM
    SetWarpDestination(MAP_GROUP(INSIDE_OF_TRUCK), MAP_NUM(INSIDE_OF_TRUCK), WARP_ID_NONE, -1, -1);
    WarpIntoMap();
}

static void WarpToIntro(void)
{
    SetWarpDestination(MAP_GROUP(ROGUE_INTRO), MAP_NUM(ROGUE_INTRO), WARP_ID_NONE, 8, 5);
    WarpIntoMap();
}

void ResetSaveBlockPlayerDefaults(void)  /* FOUR_SAVE_BLOCKS */
{
    ClearSaveBlockPlayer();
    SetDefaultOptions();
}

void ResetMenuAndMonGlobals(void)
{
    gDifferentSaveFile = FALSE;
    ResetPokedexScrollPositions();
    ZeroPlayerPartyMons();
    ZeroEnemyPartyMons();
    ResetBagScrollPositions();
}

void NewGameInitData(void)
{
    if (gSaveFileStatus == SAVE_STATUS_EMPTY || gSaveFileStatus == SAVE_STATUS_CORRUPT)
        RtcReset();

    gDifferentSaveFile = TRUE;
    gSaveBlockPlayerPtr->encryptionKey = 0;
    ZeroPlayerPartyMons();
    ZeroEnemyPartyMons();
    ResetPokedex();
    ClearFrontierRecord();
    ClearSaveBlockWorld();  /* FOUR_SAVE_BLOCKS */
    gSaveBlockPlayerPtr->specialSaveWarpFlags = 0;
    InitPlayerTrainerId();
    PlayTimeCounter_Reset();
    ClearPokedexFlags();
    InitEventData();
    ClearBerryTrees();
    SetMoney(&gSaveBlockWorldPtr->money, 3000);
    SetCoins(0);
    ResetLinkContestBoolean();
    ResetGameStats();
    ClearAllContestWinnerPics();
    ClearPlayerLinkBattleRecords();
    gPlayerPartyCount = 0;
    ZeroPlayerPartyMons();
    ResetPokemonStorageSystem();
    ClearRoamerData();
    ClearRoamerLocationData();
    memset(gSaveBlockWorldPtr->registeredItems, 0, sizeof(gSaveBlockWorldPtr->registeredItems));  /* FOUR_SAVE_BLOCKS REGISTERED_WHISTLE */
    ClearBag();
    NewGameInitPCItems();
    ClearDecorationInventories();
    InitEasyChatPhrases();
    ResetFanClub();
    ResetLotteryCorner();
    WarpToIntro();
    RunScriptImmediately(EventScript_ResetAllMapFlags);
    ResetMiniGamesRecords();
    InitUnionRoomChatRegisteredTexts();
    ClearRankingHallRecords();
    InitMatchCallCounters();
    WipeTrainerNameRecords();
    ResetTrainerHillResults();
    ResetContestLinkResults();
    Rogue_OnNewGame();

    memset(&gSaveBlockPlayerPtr->follower, 0, sizeof(gSaveBlockPlayerPtr->follower));
}

static void ResetMiniGamesRecords(void)
{
}
