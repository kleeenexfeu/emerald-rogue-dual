//CREDITS  [DEBUG_MENU_ACCESS]
//TheXaman:             https://github.com/TheXaman/pokeemerald/tree/tx_debug_system
//CODE USED FROM:
//ketsuban:             https://github.com/pret/pokeemerald/wiki/Add-a-debug-menu
//Pyredrid:             https://github.com/Pyredrid/pokeemerald/tree/debugmenu
//AsparagusEduardo:     https://github.com/AsparagusEduardo/pokeemerald/tree/InfusedEmerald_v2
//Ghoulslash:           https://github.com/ghoulslash/pokeemerald
//Jaizu:                https://jaizu.moe/
#include "global.h"
#include "development.h"
#include "pokemon_debug.h"
#include "start_menu.h"
#include "event_object_lock.h"
#include "rogue.h"
#include "rogue_save.h"
#include "battle.h"
#include "battle_setup.h"
#include "clock.h"
#include "coins.h"
#include "credits.h"
#include "data.h"
#include "daycare.h"
#include "debug.h"
#include "debug_scroll.h"
#include "config/za_megas.h"
#include "constants/moves.h"
#include "event_data.h"
#include "event_object_movement.h"
#include "event_scripts.h"
#include "field_message_box.h"
#include "field_screen_effect.h"
#include "field_weather.h"
#include "international_string_util.h"
#include "item.h"
#include "item_icon.h"
#include "list_menu.h"
#include "m4a.h"
#include "main.h"
#include "main_menu.h"
#include "malloc.h"
#include "map_name_popup.h"
#include "menu.h"
#include "money.h"
#include "naming_screen.h"
#include "new_game.h"
#include "overworld.h"
#include "rogue_settings.h"
#include "palette.h"
#include "party_menu.h"
#include "pokedex.h"
#include "pokemon.h"
#include "pokemon_icon.h"
#include "pokemon_storage_system.h"
#include "random.h"
#include "region_map.h"
#include "rtc.h"
#include "script.h"
#include "script_pokemon_util.h"
#include "sound.h"
#include "strings.h"
#include "string_util.h"
#include "task.h"
#include "pokemon.h"
#include "pokemon_summary_screen.h"
#include "wild_encounter.h"
#include "constants/abilities.h"
#include "constants/battle_ai.h"
#include "constants/battle_frontier.h"
#include "constants/coins.h"
#include "constants/expansion.h"
#include "constants/flags.h"
#include "constants/items.h"
#include "constants/map_groups.h"
#include "constants/rgb.h"
#include "constants/songs.h"
#include "constants/species.h"
#include "constants/weather.h"
#include "save.h"

#include "rogue_adventurepaths.h"
#include "rogue_controller.h"
#include "rogue_pokedex.h"
#include "rogue_popup.h"
#include "rogue_query.h"
#include "rogue_quest.h"

#ifndef ROGUE_EXPANSION
#define MON_DATA_SPECIES_OR_EGG MON_DATA_SPECIES2
#endif

// The battle screen is linked in both builds. Its entry point remains
// debug-only, but the field and battle helpers must link in Release too.
// Decimal editing has to pass through unused numbers. Keep the digits
// editable there, without handing an empty record to the text printer,
// the icon decompressor or the actual bag/battler update.
bool8 DebugCanSelectItem(u16 itemId)
{
    const u8 *name;
    if (itemId == ITEM_NONE)
        return TRUE;
    if (itemId >= ITEMS_COUNT || IS_RETIRED_ITEM(itemId) || IsDeferredMegaStone(itemId))
        return FALSE;

    // TRs share a template. Their individual name fields may be empty
    // even when a run has assigned a real move. Validate the move before
    // the icon loader uses it to look up the type and palette.
    if ((itemId >= ITEM_TR01 && itemId <= ITEM_TR50) || (itemId >= ITEM_TM01 && itemId <= ITEM_HM08))
    {
        u16 move = ItemIdToBattleMoveId(itemId);
        return move != MOVE_NONE && move < MOVES_COUNT;
    }

    // Zero is a space in this encoding. A zero-filled record has no EOS,
    // so measuring that name would read through adjacent item records.
    name = ItemId_GetName(itemId);
    if (!name || name[0] == CHAR_SPACE || name[0] == CHAR_QUESTION_MARK || name[0] == EOS)
        return FALSE;
    for (u8 i = 1; i < ITEM_NAME_LENGTH; ++i)
        if (name[i] == EOS)
            return TRUE;
    return FALSE;
}

const u8 *DebugItemLabel(u16 itemId, u8 *buffer)
{
    // CopyItemName uses fixed-length copies. A long TM/TR move can use
    // every byte, so terminate it after the three-character prefix too.
    CopyItemName(itemId, buffer);
    buffer[ITEM_NAME_LENGTH + 3] = EOS;
    return buffer;
}

#if DEBUG_OVERWORLD_MENU == TRUE
// *******************************
enum DebugMenu
{
    DEBUG_MENU_ITEM_GUIDE,  /* DEBUG_MENU_ACCESS */
#if DEV_ANIMATION_LAB  /* ANIMATION_LAB_CONTROLS */
    DEBUG_MENU_ITEM_LAB,
#endif
#if DEV_PARTY_EDITOR  /* PARTY_EDITING */
    DEBUG_MENU_ITEM_EDITOR,
#endif
#if DEBUG_POKEMON_MENU
    DEBUG_MENU_ITEM_SPRITES,  /* DEBUG_MENU_ACCESS SPRITE_VIEWER_CONTROLS */
#endif
    DEBUG_MENU_ITEM_CONFIG,
#if DEBUG_BATTLE_MENU  /* BATTLE_INSPECTOR */
    DEBUG_MENU_ITEM_LIVE,
#endif
    DEBUG_MENU_ITEM_UTILITIES,
    DEBUG_MENU_ITEM_ROGUE_UTILITIES,
    DEBUG_MENU_ITEM_PARTY_BOXES,
    DEBUG_MENU_ITEM_GIVE,
    DEBUG_MENU_ITEM_SCRIPTS,
    DEBUG_MENU_ITEM_FLAGVAR,
    DEBUG_MENU_ITEM_FILL,
    //DEBUG_MENU_ITEM_BATTLE,
    DEBUG_MENU_ITEM_SOUND,
#if DEV_PARTY_EDITOR  /* PARTY_EDITING */
    DEBUG_MENU_ITEM_UNIQUE,  /* DEBUG_MENU_ACCESS */
#else
    DEBUG_MENU_ITEM_CANCEL,
#endif
    // Internal destination of Rogue Utils > Config Lab, outside the list.
    DEBUG_OPEN_CONFIG_ROOT,
};

enum UtilMenu
{
    DEBUG_UTIL_MENU_ITEM_FLY,
    DEBUG_UTIL_MENU_ITEM_WARP,
    DEBUG_UTIL_MENU_ITEM_SAVEBLOCK,
    DEBUG_UTIL_MENU_ITEM_ROM_SPACE,
    DEBUG_UTIL_MENU_ITEM_WEATHER,
    DEBUG_UTIL_MENU_ITEM_WATCHCREDITS,
    DEBUG_UTIL_MENU_ITEM_PLAYER_NAME,
    DEBUG_UTIL_MENU_ITEM_PLAYER_GENDER,
    DEBUG_UTIL_MENU_ITEM_PLAYER_ID,
    DEBUG_UTIL_MENU_ITEM_CHEAT,
    DEBUG_UTIL_MENU_ITEM_EXPANSION_VER,
};

enum RogueUtilMenu
{
    DEBUG_ROGUE_UTIL_MENU_CONFIG_LAB,
    DEBUG_ROGUE_UTIL_MENU_QUESTS,
    DEBUG_ROGUE_UTIL_MENU_NEXT_DIFFICULTY,
    DEBUG_ROGUE_UTIL_MENU_GIVE_COMMON_ITEMS,
    DEBUG_ROGUE_UTIL_MENU_SET_WEATHER,
    DEBUG_ROGUE_UTIL_MENU_CHANGE_OUTFIT,
    DEBUG_ROGUE_UTIL_MENU_RANDOM_TEAM,
};

enum PartyBoxesMenu
{
    DEBUG_PARTY_BOXES_MENU_ITEM_ACCESS_PC,
    DEBUG_PARTY_BOXES_MENU_ITEM_HATCH_AN_EGG,
    DEBUG_PARTY_BOXES_MENU_ITEM_HEAL_PARTY,
    DEBUG_PARTY_BOXES_MENU_ITEM_POISON_MONS,
    DEBUG_PARTY_BOXES_MENU_ITEM_CLEAR_BOXES,
};

enum ScriptMenu
{
    DEBUG_UTIL_MENU_ITEM_SCRIPT_1,
    DEBUG_UTIL_MENU_ITEM_SCRIPT_2,
    DEBUG_UTIL_MENU_ITEM_SCRIPT_3,
    DEBUG_UTIL_MENU_ITEM_SCRIPT_4,
    DEBUG_UTIL_MENU_ITEM_SCRIPT_5,
    DEBUG_UTIL_MENU_ITEM_SCRIPT_6,
    DEBUG_UTIL_MENU_ITEM_SCRIPT_7,
    DEBUG_UTIL_MENU_ITEM_SCRIPT_8,
};

enum FlagsVarsMenu
{
    DEBUG_FLAGVAR_MENU_ITEM_FLAGS,
    DEBUG_FLAGVAR_MENU_ITEM_VARS,
    DEBUG_FLAGVAR_MENU_ITEM_DEXFLAGS_ALL,
    DEBUG_FLAGVAR_MENU_ITEM_DEXFLAGS_RESET,
    DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_POKEDEX,
    DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_NATDEX,
    DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_MATCH_CALL,
    DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_RUN_SHOES,
    DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_LOCATIONS,
    DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_BADGES_ALL,
    DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_FRONTIER_PASS,
    DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_COLISSION,
    DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_ENCOUNTER,
    DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_TRAINER_SEE,
    DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_BAG_USE,
    DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_CATCHING,
};

enum BattleType
{
    DEBUG_BATTLE_0_MENU_ITEM_WILD,
    DEBUG_BATTLE_0_MENU_ITEM_WILD_DOUBLE,
    DEBUG_BATTLE_0_MENU_ITEM_SINGLE,
    DEBUG_BATTLE_0_MENU_ITEM_DOUBLE,
    DEBUG_BATTLE_0_MENU_ITEM_MULTI,
};

enum BattleAIFlags
{
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_00,
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_01,
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_02,
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_03,
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_04,
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_05,
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_06,
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_07,
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_08,
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_09,
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_10,
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_11,
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_12,
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_13,
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_14,
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_15,
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_16,
    DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_17,
    DEBUG_BATTLE_1_MENU_ITEM_CONTINUE,
};

enum BattleTerrain
{
    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_0,
    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_1,
    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_2,
    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_3,
    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_4,
    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_5,
    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_6,
    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_7,
    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_8,
    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_9,
};

enum GiveMenu
{
    DEBUG_GIVE_MENU_ITEM_ITEM_X,
    DEBUG_GIVE_MENU_ITEM_ALLTMS,
    DEBUG_GIVE_MENU_ITEM_POKEMON_SIMPLE,
    DEBUG_GIVE_MENU_ITEM_POKEMON_COMPLEX,
    DEBUG_GIVE_MENU_ITEM_MAX_MONEY,
    DEBUG_GIVE_MENU_ITEM_MAX_COINS,
    DEBUG_GIVE_MENU_ITEM_MAX_BATTLE_POINTS,
    DEBUG_GIVE_MENU_ITEM_DAYCARE_EGG,
};

enum GiveFillMenu
{
    DEBUG_FILL_MENU_ITEM_PC_BOXES_FAST,
    DEBUG_FILL_MENU_ITEM_PC_BOXES_SLOW,
    DEBUG_FILL_MENU_ITEM_PC_ITEMS,
    DEBUG_FILL_MENU_ITEM_POCKET_ITEMS,
    DEBUG_FILL_MENU_ITEM_POCKET_BALLS,
    DEBUG_FILL_MENU_ITEM_POCKET_TMHM,
    DEBUG_FILL_MENU_ITEM_POCKET_BERRIES,
    DEBUG_FILL_MENU_ITEM_POCKET_KEY_ITEMS,
};

enum SoundMenu
{
    DEBUG_SOUND_MENU_ITEM_SE,
    DEBUG_SOUND_MENU_ITEM_MUS,
};

// *******************************
// Constants
#define DEBUG_MENU_FONT FONT_NORMAL

#define DEBUG_MENU_WIDTH_MAIN 16
#define DEBUG_MENU_HEIGHT_MAIN 9

#define DEBUG_MENU_WIDTH_EXTRA 17
#define DEBUG_MENU_HEIGHT_EXTRA 4

#define DEBUG_MENU_WIDTH_WEATHER 20
#define DEBUG_MENU_HEIGHT_WEATHER 3

#define DEBUG_MENU_WIDTH_SOUND 26
#define DEBUG_MENU_HEIGHT_SOUND 6

#define DEBUG_MENU_WIDTH_FLAGVAR 4
#define DEBUG_MENU_HEIGHT_FLAGVAR 2

#define DEBUG_NUMBER_DIGITS_FLAGS 4
#define DEBUG_NUMBER_DIGITS_VARIABLES 5
#define DEBUG_NUMBER_DIGITS_VARIABLE_VALUE 5
#define DEBUG_NUMBER_DIGITS_ITEMS 4
#define DEBUG_NUMBER_DIGITS_ITEM_QUANTITY 3

#define DEBUG_NUMBER_ICON_X 210
#define DEBUG_NUMBER_ICON_Y 50

#define DEBUG_MAX_MENU_ITEMS 50

// *******************************
struct DebugMonData
{
    u16 species;
    u8 level;
    bool8 isShiny:1;
    u8 nature:5;
    u8 abilityNum:2;
    u8 ivs[NUM_STATS];
    u16 moves[MAX_MON_MOVES];
};

struct DebugMenuListData
{
    struct ListMenuItem listItems[DEBUG_MAX_MENU_ITEMS + 1];
    u8 itemNames[DEBUG_MAX_MENU_ITEMS + 1][48];
    u8 listId;
};

struct DebugBattleData
{
    u8 submenu;
    u8 battleType;
    u8 battleTerrain;
    bool8 aiFlags[AI_FLAG_COUNT];
};

// EWRAM
static EWRAM_DATA struct DebugMonData *sDebugMonData = NULL;
static EWRAM_DATA struct DebugMenuListData *sDebugMenuListData = NULL;
static EWRAM_DATA struct DebugBattleData *sDebugBattleData = NULL;
EWRAM_DATA bool8 gIsDebugBattle = FALSE;
EWRAM_DATA u32 gDebugAIFlags = 0;

// *******************************
// Define functions
static void Debug_ReShowMainMenu(void);
static void Debug_ShowMenu(void (*HandleInput)(u8), struct ListMenuTemplate LMtemplate);
static void Debug_DestroyMenu(u8 taskId);
static void Debug_DestroyMenu_Full(u8 taskId);
static void DebugAction_Cancel(u8 taskId);
static void Debug_InitDebugBattleData(void);
static void Debug_RefreshListMenu(u8 taskId);
static void Debug_RedrawListMenu(u8 taskId);

static void DebugAction_Util_Script_1(u8 taskId);
static void DebugAction_Util_Script_2(u8 taskId);
static void DebugAction_Util_Script_3(u8 taskId);
static void DebugAction_Util_Script_4(u8 taskId);
static void DebugAction_Util_Script_5(u8 taskId);
static void DebugAction_Util_Script_6(u8 taskId);
static void DebugAction_Util_Script_7(u8 taskId);
static void DebugAction_Util_Script_8(u8 taskId);

static void DebugAction_OpenUtilitiesMenu(u8 taskId);
static void DebugAction_OpenRogueUtilitiesMenu(u8 taskId);
static void DebugAction_OpenPartyBoxesMenu(u8 taskId);
static void DebugAction_OpenScriptsMenu(u8 taskId);
static void DebugAction_OpenFlagsVarsMenu(u8 taskId);
static void DebugAction_OpenGiveMenu(u8 taskId);
static void DebugAction_OpenFillMenu(u8 taskId);
static void DebugAction_OpenSoundMenu(u8 taskId);

static void DebugTask_HandleMenuInput_Main(u8 taskId);
static void DebugTask_HandleMenuInput_Utilities(u8 taskId);
static void DebugTask_HandleMenuInput_PartyBoxes(u8 taskId);
static void DebugTask_HandleMenuInput_Scripts(u8 taskId);
static void DebugTask_HandleMenuInput_Battle(u8 taskId);
static void DebugTask_HandleMenuInput_Fill(u8 taskId);
static void DebugTask_HandleMenuInput_Sound(u8 taskId);

static void DebugAction_Util_Fly(u8 taskId);
static void DebugAction_Util_Warp_Warp(u8 taskId);
static void DebugAction_Util_Warp_SelectMapGroup(u8 taskId);
static void DebugAction_Util_Warp_SelectMap(u8 taskId);
static void DebugAction_Util_Warp_SelectWarp(u8 taskId);
static void DebugAction_Util_CheckSaveBlock(u8 taskId);
static void DebugAction_Util_CheckROMSpace(u8 taskId);
static void DebugAction_Util_Weather(u8 taskId);
static void DebugAction_Util_Weather_SelectId(u8 taskId);
static void DebugAction_Util_WatchCredits(u8 taskId);
static void DebugAction_Util_Player_Name(u8 taskId);
static void DebugAction_Util_Player_Gender(u8 taskId);
static void DebugAction_Util_Player_Id(u8 taskId);
static void DebugAction_Util_CheatStart(u8 taskId);
static void DebugAction_Util_ExpansionVersion(u8 taskId);

static void DebugAction_RogueUtil_ConfigLab(u8 taskId);
static void DebugAction_RogueUtil_Quests(u8 taskId);
static void DebugAction_RogueUtil_NextDifficulty(u8 taskId);
static void DebugAction_RogueUtil_GiveCommonItems(u8 taskId);
static void DebugAction_RogueUtil_SetWeather(u8 taskId);
static void DebugAction_RogueUtil_ChangeOutfit(u8 taskId);
static void DebugAction_RogueUtil_RandomTradeTeam(u8 taskId);

static void DebugAction_PartyBoxes_AccessPC(u8 taskId);
static void DebugAction_PartyBoxes_HatchAnEgg(u8 taskId);
static void DebugAction_PartyBoxes_HealParty(u8 taskId);
static void DebugAction_PartyBoxes_PoisonMons(u8 taskId);
static void DebugAction_PartyBoxes_ClearBoxes(u8 taskId);

static void DebugAction_FlagsVars_Flags(u8 taskId);
static void DebugAction_FlagsVars_Vars(u8 taskId);
static void DebugAction_FlagsVars_PokedexFlags_All(u8 taskId);
static void DebugAction_FlagsVars_PokedexFlags_Reset(u8 taskId);
static void DebugAction_FlagsVars_SwitchDex(u8 taskId);
static void DebugAction_FlagsVars_SwitchNatDex(u8 taskId);
static void DebugAction_FlagsVars_SwitchMatchCall(u8 taskId);
static void DebugAction_FlagsVars_ToggleFlyFlags(u8 taskId);
static void DebugAction_FlagsVars_ToggleBadgeFlags(u8 taskId);
static void DebugAction_FlagsVars_ToggleFrontierPass(u8 taskId);
static void DebugAction_FlagsVars_CollisionOnOff(u8 taskId);
static void DebugAction_FlagsVars_EncounterOnOff(u8 taskId);
static void DebugAction_FlagsVars_TrainerSeeOnOff(u8 taskId);
static void DebugAction_FlagsVars_BagUseOnOff(u8 taskId);
static void DebugAction_FlagsVars_CatchingOnOff(u8 taskId);
static void DebugAction_FlagsVars_RunningShoes(u8 taskId);

static void Debug_InitializeBattle(u8 taskId);

static void DebugAction_Give_Item(u8 taskId);
static void DebugAction_Give_AllTMs(u8 taskId);
static void DebugAction_Give_PokemonSimple(u8 taskId);
static void DebugAction_Give_PokemonComplex(u8 taskId);
static void DebugAction_Give_Pokemon_ComplexCreateMon(u8 taskId);
static void DebugAction_Give_MaxMoney(u8 taskId);
static void DebugAction_Give_MaxCoins(u8 taskId);
static void DebugAction_Give_MaxBattlePoints(u8 taskId);
static void DebugAction_Give_DayCareEgg(u8 taskId);

static void DebugAction_Fill_PCBoxes_Fast(u8 taskId);
static void DebugAction_Fill_PCBoxes_Slow(u8 taskId);
static void DebugAction_Fill_PCItemStorage(u8 taskId);
static void DebugAction_Fill_PocketItems(u8 taskId);
static void DebugAction_Fill_PocketPokeBalls(u8 taskId);
static void DebugAction_Fill_PocketTMHM(u8 taskId);
static void DebugAction_Fill_PocketBerries(u8 taskId);
static void DebugAction_Fill_PocketKeyItems(u8 taskId);

static void DebugAction_Sound_SE(u8 taskId);
static void DebugAction_Sound_SE_SelectId(u8 taskId);
static void DebugAction_Sound_MUS(u8 taskId);
static void DebugAction_Sound_MUS_SelectId(u8 taskId);


extern const u8 Debug_FlagsNotSetOverworldConfigMessage[];
extern const u8 Debug_FlagsNotSetBattleConfigMessage[];
extern const u8 Debug_FlagsAndVarNotSetBattleConfigMessage[];
extern const u8 Debug_EventScript_Script_1[];
extern const u8 Debug_EventScript_Script_2[];
extern const u8 Debug_EventScript_Script_3[];
extern const u8 Debug_EventScript_Script_4[];
extern const u8 Debug_EventScript_Script_5[];
extern const u8 Debug_EventScript_Script_6[];
extern const u8 Debug_EventScript_Script_7[];
extern const u8 Debug_EventScript_Script_8[];
extern const u8 DebugScript_DaycareMonsNotCompatible[];
extern const u8 DebugScript_OneDaycareMons[];
extern const u8 DebugScript_ZeroDaycareMons[];

extern const u8 Debug_ShowFieldMessageStringVar4[];
extern const u8 Debug_CheatStart[];
extern const u8 Debug_HatchAnEgg[];
extern const u8 Debug_CheckSaveBlock[];
extern const u8 Debug_CheckROMSpace[];
extern const u8 Debug_BoxFilledMessage[];
extern const u8 Debug_ShowExpansionVersion[];
extern const u8 Rogue_Debug_SetWeather[];
extern const u8 Rogue_Debug_ChangeOutfit[];
extern const u8 Rogue_Debug_RandomTradeTeam[];

#include "data/map_group_count.h"

// Text
// General
static const u8 sDebugText_Dashes[] =        _("---");
static const u8 sDebugText_Empty[] =         _("");
static const u8 sDebugText_Continue[] =      _("Continue…{CLEAR_TO 110}{RIGHT_ARROW}");
// Main Menu
static const u8 sDebugText_Utilities[] =        _("Utilities");
static const u8 sDebugText_RogueUtilities[] =   _("Rogue Utils");
static const u8 sDebugText_PartyBoxes[] =       _("Party/Boxes");
static const u8 sDebugText_Scripts[] =          _("Scripts");
static const u8 sDebugText_FlagsVars[] =        _("Flags & Vars");
static const u8 sDebugText_Battle[] =           _("Battle Test{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Give[] =             _("Give X");
static const u8 sDebugText_Fill[] =             _("Fill PC/Pockets");
static const u8 sDebugText_Sound[] =            _("Sound");
#if !DEV_PARTY_EDITOR  /* PARTY_EDITING */
static const u8 sDebugText_Cancel[] =           _("Back");
#endif
// Script menu
static const u8 sDebugText_Util_Script_1[] =               _("Open C-Gear");
static const u8 sDebugText_Util_Script_2[] =               _("Fill PC from Query");
static const u8 sDebugText_Util_Script_3[] =               _("Fill Bag from Query");
static const u8 sDebugText_Util_Script_4[] =               _("Script 4");
static const u8 sDebugText_Util_Script_5[] =               _("Script 5");
static const u8 sDebugText_Util_Script_6[] =               _("Script 6");
static const u8 sDebugText_Util_Script_7[] =               _("Script 7");
static const u8 sDebugText_Util_Script_8[] =               _("Script 8");
// Util Menu
static const u8 sDebugText_Util_FlyToMap[] =                 _("Fly to map…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Util_WarpToMap[] =                _("Warp to map warp…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Util_WarpToMap_SelectMapGroup[] = _("Group: {STR_VAR_1}{CLEAR_TO 90}\n{CLEAR_TO 90}\n\n{STR_VAR_3}{CLEAR_TO 90}");
static const u8 sDebugText_Util_WarpToMap_SelectMap[] =      _("Map: {STR_VAR_1}{CLEAR_TO 90}\nMapSec:{CLEAR_TO 90}\n{STR_VAR_2}{CLEAR_TO 90}\n{STR_VAR_3}{CLEAR_TO 90}");
static const u8 sDebugText_Util_WarpToMap_SelectWarp[] =     _("Warp:{CLEAR_TO 90}\n{STR_VAR_1}{CLEAR_TO 90}\n{CLEAR_TO 90}\n{STR_VAR_3}{CLEAR_TO 90}");
static const u8 sDebugText_Util_WarpToMap_SelMax[] =         _("{STR_VAR_1} / {STR_VAR_2}");
static const u8 sDebugText_Util_SaveBlockSpace[] =           _("SaveBlock Space…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Util_ROMSpace[] =                 _("ROM Space…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Util_Weather[] =                  _("Set weather…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Util_Weather_ID[] =               _("Weather Id: {STR_VAR_3}\n{STR_VAR_1}\n{STR_VAR_2}");
static const u8 sDebugText_Util_WatchCredits[] =             _("Watch Credits…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Util_Player_Name[] =              _("Player name");
static const u8 sDebugText_Util_Player_Gender[] =            _("Toggle Gender");
static const u8 sDebugText_Util_Player_Id[] =                _("New Trainer Id");
static const u8 sDebugText_Util_CheatStart[] =               _("CHEAT Start");
static const u8 sDebugText_Util_ExpansionVersion[] =         _("Expansion Version");
// Rogue Util Menu
static const u8 sDebugText_RogueUtil_ConfigLab[] =           _("Config Lab");
static const u8 sDebugText_RogueUtil_NextDifficulty[] =      _("Next Difficulty");
static const u8 sDebugText_RogueUtil_GiveCommonItems[] =     _("Common items");
static const u8 sDebugText_RogueUtil_SetWeather[] =          _("Set Weather");
static const u8 sDebugText_RogueUtil_ChangeOutfit[] =        _("Change Outfit");
static const u8 sDebugText_RogueUtil_TradeTeam[] =           _("Trade Team");
// Party/Boxes Menu
static const u8 sDebugText_PartyBoxes_AccessPC[] =           _("Access PC");
static const u8 sDebugText_PartyBoxes_HatchAnEgg[] =         _("Hatch an Egg");
static const u8 sDebugText_PartyBoxes_HealParty[] =          _("Heal Party");
static const u8 sDebugText_PartyBoxes_PoisonParty[] =        _("Poison party");
static const u8 sDebugText_PartyBoxes_ClearBoxes[] =         _("Clear Storage Boxes");
// Flags/Vars Menu
static const u8 sDebugText_FlagsVars_Flags[] =                  _("Flag editor");
static const u8 sDebugText_FlagsVars_Vars[] =                   _("Variable editor");
static const u8 sDebugText_FlagsVars_PokedexFlags_All[] =       _("Complete Dex");
static const u8 sDebugText_FlagsVars_PokedexFlags_Reset[] =     _("Clear Dex");
static const u8 sDebugText_FlagsVars_SwitchDex[] =              _("Pokédex");
static const u8 sDebugText_FlagsVars_SwitchNationalDex[] =      _("National Dex");
static const u8 sDebugText_FlagsVars_SwitchMatchCall[] =        _("Match Call");
static const u8 sDebugText_FlagsVars_RunningShoes[] =           _("Running shoes");
static const u8 sDebugText_FlagsVars_ToggleFlyFlags[] =         _("Fly points");
static const u8 sDebugText_FlagsVars_ToggleAllBadges[] =        _("All badges");
static const u8 sDebugText_FlagsVars_ToggleFrontierPass[] =     _("Frontier Pass");
static const u8 sDebugText_FlagsVars_SwitchCollision[] =        _("No collision");
static const u8 sDebugText_FlagsVars_SwitchEncounter[] =        _("No encounters");
static const u8 sDebugText_FlagsVars_SwitchTrainerSee[] =       _("No trainer sight");
static const u8 sDebugText_FlagsVars_SwitchBagUse[] =           _("No Bag");
static const u8 sDebugText_FlagsVars_SwitchCatching[] =         _("No catching");
// Battle
static const u8 sDebugText_Battle_0_Wild[] =        _("Wild…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Battle_0_WildDouble[] =  _("Wild Double…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Battle_0_Single[] =      _("Single…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Battle_0_Double[] =      _("Double…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Battle_0_Mulit[] =       _("Multi…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Battle_1_AIFlag_00[] =   _("{STR_VAR_1}Check bad move");
static const u8 sDebugText_Battle_1_AIFlag_01[] =   _("{STR_VAR_1}Try to faint");
static const u8 sDebugText_Battle_1_AIFlag_02[] =   _("{STR_VAR_1}Check viability");
static const u8 sDebugText_Battle_1_AIFlag_03[] =   _("{STR_VAR_1}Setup first turn");
static const u8 sDebugText_Battle_1_AIFlag_04[] =   _("{STR_VAR_1}Risky");
static const u8 sDebugText_Battle_1_AIFlag_05[] =   _("{STR_VAR_1}Prefer strongest move");
static const u8 sDebugText_Battle_1_AIFlag_06[] =   _("{STR_VAR_1}Prefer baton pass");
static const u8 sDebugText_Battle_1_AIFlag_07[] =   _("{STR_VAR_1}Double battle");
static const u8 sDebugText_Battle_1_AIFlag_08[] =   _("{STR_VAR_1}Hp aware");
static const u8 sDebugText_Battle_1_AIFlag_09[] =   _("{STR_VAR_1}Negate unaware");
static const u8 sDebugText_Battle_1_AIFlag_10[] =   _("{STR_VAR_1}Will suicide");
static const u8 sDebugText_Battle_1_AIFlag_11[] =   _("{STR_VAR_1}Help partner");
static const u8 sDebugText_Battle_1_AIFlag_12[] =   _("{STR_VAR_1}Prefer status moves");
static const u8 sDebugText_Battle_1_AIFlag_13[] =   _("{STR_VAR_1}Stall");
static const u8 sDebugText_Battle_1_AIFlag_14[] =   _("{STR_VAR_1}Screener");
static const u8 sDebugText_Battle_1_AIFlag_15[] =   _("{STR_VAR_1}Smart switching");
static const u8 sDebugText_Battle_1_AIFlag_16[] =   _("{STR_VAR_1}Ace pokemon");
static const u8 sDebugText_Battle_1_AIFlag_17[] =   _("{STR_VAR_1}Omniscient");
static const u8 sDebugText_Battle_2_Terrain_0[] =   _("Grass…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Battle_2_Terrain_1[] =   _("Long grass…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Battle_2_Terrain_2[] =   _("Sand…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Battle_2_Terrain_3[] =   _("Underwater…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Battle_2_Terrain_4[] =   _("Water…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Battle_2_Terrain_5[] =   _("Pond…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Battle_2_Terrain_6[] =   _("Mountain…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Battle_2_Terrain_7[] =   _("Cave…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Battle_2_Terrain_8[] =   _("Building…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Battle_2_Terrain_9[] =   _("Plain…{CLEAR_TO 110}{RIGHT_ARROW}");
// Give Menu
static const u8 sDebugText_Give_GiveItem[] =            _("Give item");
static const u8 sDebugText_Give_AllTMs[] =              _("Give all TMs");
static const u8 sDebugText_Give_GivePokemonSimple[] =   _("Pokémon");
static const u8 sDebugText_Give_GivePokemonComplex[] =  _("Custom Pokémon");
static const u8 sDebugText_Give_MaxMoney[] =            _("Max Money");
static const u8 sDebugText_Give_MaxCoins[] =            _("Max Coins");
static const u8 sDebugText_Give_BattlePoints[] =        _("Max Battle Points");
static const u8 sDebugText_Give_DaycareEgg[] =          _("Daycare Egg");
// Fill Menu
static const u8 sDebugText_Fill_Pc_Fast[] =             _("Fill PCBoxes Fast");
static const u8 sDebugText_Fill_Pc_Slow[] =             _("Fill PCBoxes Slow (LAG!)");
static const u8 sDebugText_Fill_Pc_Items[] =            _("Fill PCItems");
static const u8 sDebugText_Fill_PocketItems[] =         _("Fill Pocket Items");
static const u8 sDebugText_Fill_PocketPokeBalls[] =     _("Fill Pocket PokeBalls");
static const u8 sDebugText_Fill_PocketTMHM[] =          _("Fill Pocket TMHM");
static const u8 sDebugText_Fill_PocketBerries[] =       _("Fill Pocket Berries");
static const u8 sDebugText_Fill_PocketKeyItems[] =      _("Fill Pocket KeyItems");
// Sound Menu
static const u8 sDebugText_Sound_SFX[] =                _("SFX…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Sound_SFX_ID[] =   	        _("SFX Id: {STR_VAR_3}   {START_BUTTON} Stop\n{STR_VAR_1}    \n{STR_VAR_2}");
static const u8 sDebugText_Sound_Music[] =              _("Music…{CLEAR_TO 110}{RIGHT_ARROW}");
static const u8 sDebugText_Sound_Music_ID[] =           _("Music Id: {STR_VAR_3}   {START_BUTTON} Stop\n{STR_VAR_1}    \n{STR_VAR_2}");

static const u8 sDebugText_Digit_1[] =        _("{LEFT_ARROW}+1{RIGHT_ARROW}        ");
static const u8 sDebugText_Digit_10[] =       _("{LEFT_ARROW}+10{RIGHT_ARROW}       ");
static const u8 sDebugText_Digit_100[] =      _("{LEFT_ARROW}+100{RIGHT_ARROW}      ");
static const u8 sDebugText_Digit_1000[] =     _("{LEFT_ARROW}+1000{RIGHT_ARROW}     ");
static const u8 sDebugText_Digit_10000[] =    _("{LEFT_ARROW}+10000{RIGHT_ARROW}    ");
static const u8 sDebugText_Digit_100000[] =   _("{LEFT_ARROW}+100000{RIGHT_ARROW}   ");
static const u8 sDebugText_Digit_1000000[] =  _("{LEFT_ARROW}+1000000{RIGHT_ARROW}  ");
static const u8 sDebugText_Digit_10000000[] = _("{LEFT_ARROW}+10000000{RIGHT_ARROW} ");
const u8 *const gText_DigitIndicator[] =
{
    sDebugText_Digit_1,
    sDebugText_Digit_10,
    sDebugText_Digit_100,
    sDebugText_Digit_1000,
    sDebugText_Digit_10000,
    sDebugText_Digit_100000,
    sDebugText_Digit_1000000,
    sDebugText_Digit_10000000
};

static const s32 sPowersOfTen[] =
{
             1,
            10,
           100,
          1000,
         10000,
        100000,
       1000000,
      10000000,
     100000000,
    1000000000,
};

// *******************************
// List Menu Items
static const struct ListMenuItem sDebugMenu_Items_Main[] =
{
#if DEV_ANIMATION_LAB  /* ANIMATION_LAB_CONTROLS */
    [DEBUG_MENU_ITEM_LAB] = {COMPOUND_STRING("Animation Lab"), DEBUG_MENU_ITEM_LAB},  /* DEBUG_MENU_ACCESS ANIMATION_LAB_CONTROLS */
#endif
#if DEV_PARTY_EDITOR  /* PARTY_EDITING */
    [DEBUG_MENU_ITEM_EDITOR] = {COMPOUND_STRING("Party Editor"), DEBUG_MENU_ITEM_EDITOR},
#endif
#if DEBUG_POKEMON_MENU
    [DEBUG_MENU_ITEM_SPRITES] = {COMPOUND_STRING("Pokémon Sprites"), DEBUG_MENU_ITEM_SPRITES},  /* DEBUG_MENU_ACCESS SPRITE_VIEWER_CONTROLS */
#endif
    [DEBUG_MENU_ITEM_CONFIG] = {COMPOUND_STRING("Rogue Settings"), DEBUG_MENU_ITEM_CONFIG},
#if DEBUG_BATTLE_MENU  /* BATTLE_INSPECTOR */
    [DEBUG_MENU_ITEM_LIVE] = {COMPOUND_STRING("Battle Debug"), DEBUG_MENU_ITEM_LIVE},
#endif
    [DEBUG_MENU_ITEM_GUIDE] = {COMPOUND_STRING("How to Debug"), DEBUG_MENU_ITEM_GUIDE},
    [DEBUG_MENU_ITEM_UTILITIES]     = {sDebugText_Utilities,    DEBUG_MENU_ITEM_UTILITIES},
    [DEBUG_MENU_ITEM_ROGUE_UTILITIES]= {sDebugText_RogueUtilities,   DEBUG_MENU_ITEM_ROGUE_UTILITIES},
    [DEBUG_MENU_ITEM_PARTY_BOXES]   = {sDebugText_PartyBoxes,   DEBUG_MENU_ITEM_PARTY_BOXES},
    [DEBUG_MENU_ITEM_GIVE]          = {sDebugText_Give,         DEBUG_MENU_ITEM_GIVE},
    [DEBUG_MENU_ITEM_SCRIPTS]       = {sDebugText_Scripts,      DEBUG_MENU_ITEM_SCRIPTS},
    [DEBUG_MENU_ITEM_FLAGVAR]       = {sDebugText_FlagsVars,    DEBUG_MENU_ITEM_FLAGVAR},
    [DEBUG_MENU_ITEM_FILL]          = {sDebugText_Fill,         DEBUG_MENU_ITEM_FILL},
    //[DEBUG_MENU_ITEM_BATTLE]        = {sDebugText_Battle,       DEBUG_MENU_ITEM_BATTLE},
    [DEBUG_MENU_ITEM_SOUND]         = {sDebugText_Sound,        DEBUG_MENU_ITEM_SOUND},
#if DEV_PARTY_EDITOR  /* PARTY_EDITING */
    // Use the last cell for the editor. B still closes the grid.
    [DEBUG_MENU_ITEM_UNIQUE] = {COMPOUND_STRING("Unique Editor"), DEBUG_MENU_ITEM_UNIQUE},  /* DEBUG_MENU_ACCESS UNIQUE_EDITING */
#else
    [DEBUG_MENU_ITEM_CANCEL]        = {sDebugText_Cancel,       DEBUG_MENU_ITEM_CANCEL},
#endif
};

static const struct ListMenuItem sDebugMenu_Items_Utilities[] =
{
    [DEBUG_UTIL_MENU_ITEM_FLY]            = {sDebugText_Util_FlyToMap,       DEBUG_UTIL_MENU_ITEM_FLY},
    [DEBUG_UTIL_MENU_ITEM_WARP]           = {sDebugText_Util_WarpToMap,      DEBUG_UTIL_MENU_ITEM_WARP},
    [DEBUG_UTIL_MENU_ITEM_SAVEBLOCK]      = {sDebugText_Util_SaveBlockSpace, DEBUG_UTIL_MENU_ITEM_SAVEBLOCK},
    [DEBUG_UTIL_MENU_ITEM_ROM_SPACE]      = {sDebugText_Util_ROMSpace,       DEBUG_UTIL_MENU_ITEM_ROM_SPACE},
    [DEBUG_UTIL_MENU_ITEM_WEATHER]        = {sDebugText_Util_Weather,        DEBUG_UTIL_MENU_ITEM_WEATHER},
    [DEBUG_UTIL_MENU_ITEM_WATCHCREDITS]   = {sDebugText_Util_WatchCredits,   DEBUG_UTIL_MENU_ITEM_WATCHCREDITS},
    [DEBUG_UTIL_MENU_ITEM_PLAYER_NAME]    = {sDebugText_Util_Player_Name,    DEBUG_UTIL_MENU_ITEM_PLAYER_NAME},
    [DEBUG_UTIL_MENU_ITEM_PLAYER_GENDER]  = {sDebugText_Util_Player_Gender,  DEBUG_UTIL_MENU_ITEM_PLAYER_GENDER},
    [DEBUG_UTIL_MENU_ITEM_PLAYER_ID]      = {sDebugText_Util_Player_Id,      DEBUG_UTIL_MENU_ITEM_PLAYER_ID},
    [DEBUG_UTIL_MENU_ITEM_CHEAT]          = {sDebugText_Util_CheatStart,     DEBUG_UTIL_MENU_ITEM_CHEAT},
    [DEBUG_UTIL_MENU_ITEM_EXPANSION_VER]  = {sDebugText_Util_ExpansionVersion,DEBUG_UTIL_MENU_ITEM_EXPANSION_VER},
};

static const struct ListMenuItem sDebugMenu_Items_RogueUtilities[] =
{
    [DEBUG_ROGUE_UTIL_MENU_CONFIG_LAB]          = {sDebugText_RogueUtil_ConfigLab,       DEBUG_ROGUE_UTIL_MENU_CONFIG_LAB},
    [DEBUG_ROGUE_UTIL_MENU_QUESTS]              = {COMPOUND_STRING("Quests"),             DEBUG_ROGUE_UTIL_MENU_QUESTS},
    [DEBUG_ROGUE_UTIL_MENU_NEXT_DIFFICULTY]     = {sDebugText_RogueUtil_NextDifficulty,  DEBUG_ROGUE_UTIL_MENU_NEXT_DIFFICULTY},
    [DEBUG_ROGUE_UTIL_MENU_GIVE_COMMON_ITEMS]   = {sDebugText_RogueUtil_GiveCommonItems, DEBUG_ROGUE_UTIL_MENU_GIVE_COMMON_ITEMS},
    [DEBUG_ROGUE_UTIL_MENU_SET_WEATHER]         = {sDebugText_RogueUtil_SetWeather,      DEBUG_ROGUE_UTIL_MENU_SET_WEATHER},
    [DEBUG_ROGUE_UTIL_MENU_CHANGE_OUTFIT]       = {sDebugText_RogueUtil_ChangeOutfit,    DEBUG_ROGUE_UTIL_MENU_CHANGE_OUTFIT},
    [DEBUG_ROGUE_UTIL_MENU_RANDOM_TEAM]         = {sDebugText_RogueUtil_TradeTeam,       DEBUG_ROGUE_UTIL_MENU_RANDOM_TEAM},
};

static const struct ListMenuItem sDebugMenu_Items_PartyBoxes[] =
{
    [DEBUG_PARTY_BOXES_MENU_ITEM_ACCESS_PC]      = {sDebugText_PartyBoxes_AccessPC,       DEBUG_PARTY_BOXES_MENU_ITEM_ACCESS_PC},
    [DEBUG_PARTY_BOXES_MENU_ITEM_HATCH_AN_EGG]   = {sDebugText_PartyBoxes_HatchAnEgg,     DEBUG_PARTY_BOXES_MENU_ITEM_HATCH_AN_EGG},
    [DEBUG_PARTY_BOXES_MENU_ITEM_HEAL_PARTY]     = {sDebugText_PartyBoxes_HealParty,      DEBUG_PARTY_BOXES_MENU_ITEM_HEAL_PARTY},
    [DEBUG_PARTY_BOXES_MENU_ITEM_POISON_MONS]    = {sDebugText_PartyBoxes_PoisonParty,    DEBUG_PARTY_BOXES_MENU_ITEM_POISON_MONS},
    [DEBUG_PARTY_BOXES_MENU_ITEM_CLEAR_BOXES]    = {sDebugText_PartyBoxes_ClearBoxes,     DEBUG_PARTY_BOXES_MENU_ITEM_CLEAR_BOXES},
};

static const struct ListMenuItem sDebugMenu_Items_Scripts[] =
{
    [DEBUG_UTIL_MENU_ITEM_SCRIPT_1] = {sDebugText_Util_Script_1, DEBUG_UTIL_MENU_ITEM_SCRIPT_1},
    [DEBUG_UTIL_MENU_ITEM_SCRIPT_2] = {sDebugText_Util_Script_2, DEBUG_UTIL_MENU_ITEM_SCRIPT_2},
    [DEBUG_UTIL_MENU_ITEM_SCRIPT_3] = {sDebugText_Util_Script_3, DEBUG_UTIL_MENU_ITEM_SCRIPT_3},
    [DEBUG_UTIL_MENU_ITEM_SCRIPT_4] = {sDebugText_Util_Script_4, DEBUG_UTIL_MENU_ITEM_SCRIPT_4},
    [DEBUG_UTIL_MENU_ITEM_SCRIPT_5] = {sDebugText_Util_Script_5, DEBUG_UTIL_MENU_ITEM_SCRIPT_5},
    [DEBUG_UTIL_MENU_ITEM_SCRIPT_6] = {sDebugText_Util_Script_6, DEBUG_UTIL_MENU_ITEM_SCRIPT_6},
    [DEBUG_UTIL_MENU_ITEM_SCRIPT_7] = {sDebugText_Util_Script_7, DEBUG_UTIL_MENU_ITEM_SCRIPT_7},
    [DEBUG_UTIL_MENU_ITEM_SCRIPT_8] = {sDebugText_Util_Script_8, DEBUG_UTIL_MENU_ITEM_SCRIPT_8},
};

static const struct ListMenuItem sDebugMenu_Items_FlagsVars[] =
{
    [DEBUG_FLAGVAR_MENU_ITEM_FLAGS]                = {sDebugText_FlagsVars_Flags,              DEBUG_FLAGVAR_MENU_ITEM_FLAGS},
    [DEBUG_FLAGVAR_MENU_ITEM_VARS]                 = {sDebugText_FlagsVars_Vars,               DEBUG_FLAGVAR_MENU_ITEM_VARS},
    [DEBUG_FLAGVAR_MENU_ITEM_DEXFLAGS_ALL]         = {sDebugText_FlagsVars_PokedexFlags_All,   DEBUG_FLAGVAR_MENU_ITEM_DEXFLAGS_ALL},
    [DEBUG_FLAGVAR_MENU_ITEM_DEXFLAGS_RESET]       = {sDebugText_FlagsVars_PokedexFlags_Reset, DEBUG_FLAGVAR_MENU_ITEM_DEXFLAGS_RESET},
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_POKEDEX]       = {sDebugText_FlagsVars_SwitchDex,          DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_POKEDEX},
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_NATDEX]        = {sDebugText_FlagsVars_SwitchNationalDex,  DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_NATDEX},
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_MATCH_CALL]    = {sDebugText_FlagsVars_SwitchMatchCall,    DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_MATCH_CALL},
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_RUN_SHOES]     = {sDebugText_FlagsVars_RunningShoes,       DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_RUN_SHOES},
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_LOCATIONS]     = {sDebugText_FlagsVars_ToggleFlyFlags,     DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_LOCATIONS},
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_BADGES_ALL]    = {sDebugText_FlagsVars_ToggleAllBadges,    DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_BADGES_ALL},
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_FRONTIER_PASS] = {sDebugText_FlagsVars_ToggleFrontierPass, DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_FRONTIER_PASS},
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_COLISSION]     = {sDebugText_FlagsVars_SwitchCollision,    DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_COLISSION},
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_ENCOUNTER]     = {sDebugText_FlagsVars_SwitchEncounter,    DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_ENCOUNTER},
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_TRAINER_SEE]   = {sDebugText_FlagsVars_SwitchTrainerSee,   DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_TRAINER_SEE},
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_BAG_USE]       = {sDebugText_FlagsVars_SwitchBagUse,       DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_BAG_USE},
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_CATCHING]      = {sDebugText_FlagsVars_SwitchCatching,     DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_CATCHING},
};

static const struct ListMenuItem sDebugMenu_Items_Battle_0[] =
{
    [DEBUG_BATTLE_0_MENU_ITEM_WILD]        = {sDebugText_Battle_0_Wild,       DEBUG_BATTLE_0_MENU_ITEM_WILD},
    [DEBUG_BATTLE_0_MENU_ITEM_WILD_DOUBLE] = {sDebugText_Battle_0_WildDouble, DEBUG_BATTLE_0_MENU_ITEM_WILD_DOUBLE},
    [DEBUG_BATTLE_0_MENU_ITEM_SINGLE]      = {sDebugText_Battle_0_Single,     DEBUG_BATTLE_0_MENU_ITEM_SINGLE},
    [DEBUG_BATTLE_0_MENU_ITEM_DOUBLE]      = {sDebugText_Battle_0_Double,     DEBUG_BATTLE_0_MENU_ITEM_DOUBLE},
    [DEBUG_BATTLE_0_MENU_ITEM_MULTI]       = {sDebugText_Battle_0_Mulit,      DEBUG_BATTLE_0_MENU_ITEM_MULTI},
};

static const struct ListMenuItem sDebugMenu_Items_Battle_1[] =
{
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_00] = {sDebugText_Battle_1_AIFlag_00, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_00},
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_01] = {sDebugText_Battle_1_AIFlag_01, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_01},
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_02] = {sDebugText_Battle_1_AIFlag_02, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_02},
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_03] = {sDebugText_Battle_1_AIFlag_03, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_03},
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_04] = {sDebugText_Battle_1_AIFlag_04, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_04},
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_05] = {sDebugText_Battle_1_AIFlag_05, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_05},
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_06] = {sDebugText_Battle_1_AIFlag_06, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_06},
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_07] = {sDebugText_Battle_1_AIFlag_07, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_07},
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_08] = {sDebugText_Battle_1_AIFlag_08, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_08},
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_09] = {sDebugText_Battle_1_AIFlag_09, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_09},
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_10] = {sDebugText_Battle_1_AIFlag_10, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_10},
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_11] = {sDebugText_Battle_1_AIFlag_11, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_11},
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_12] = {sDebugText_Battle_1_AIFlag_12, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_12},
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_13] = {sDebugText_Battle_1_AIFlag_13, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_13},
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_14] = {sDebugText_Battle_1_AIFlag_14, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_14},
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_15] = {sDebugText_Battle_1_AIFlag_15, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_15},
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_16] = {sDebugText_Battle_1_AIFlag_16, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_16},
    [DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_17] = {sDebugText_Battle_1_AIFlag_17, DEBUG_BATTLE_1_MENU_ITEM_AI_FLAG_17},
    [DEBUG_BATTLE_1_MENU_ITEM_CONTINUE]   = {sDebugText_Continue,           DEBUG_BATTLE_1_MENU_ITEM_CONTINUE},
};

static const struct ListMenuItem sDebugMenu_Items_Battle_2[] =
{
    [DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_0]     = {sDebugText_Battle_2_Terrain_0,    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_0},
    [DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_1]     = {sDebugText_Battle_2_Terrain_1,    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_1},
    [DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_2]     = {sDebugText_Battle_2_Terrain_2,    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_2},
    [DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_3]     = {sDebugText_Battle_2_Terrain_3,    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_3},
    [DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_4]     = {sDebugText_Battle_2_Terrain_4,    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_4},
    [DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_5]     = {sDebugText_Battle_2_Terrain_5,    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_5},
    [DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_6]     = {sDebugText_Battle_2_Terrain_6,    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_6},
    [DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_7]     = {sDebugText_Battle_2_Terrain_7,    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_7},
    [DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_8]     = {sDebugText_Battle_2_Terrain_8,    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_8},
    [DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_9]     = {sDebugText_Battle_2_Terrain_9,    DEBUG_BATTLE_2_MENU_ITEM_TERRAIN_9},
};

static const struct ListMenuItem sDebugMenu_Items_Give[] =
{
    [DEBUG_GIVE_MENU_ITEM_ITEM_X]            = {sDebugText_Give_GiveItem,           DEBUG_GIVE_MENU_ITEM_ITEM_X},
    [DEBUG_GIVE_MENU_ITEM_ALLTMS]            = {sDebugText_Give_AllTMs,             DEBUG_GIVE_MENU_ITEM_ALLTMS},
    [DEBUG_GIVE_MENU_ITEM_POKEMON_SIMPLE]    = {sDebugText_Give_GivePokemonSimple,  DEBUG_GIVE_MENU_ITEM_POKEMON_SIMPLE},
    [DEBUG_GIVE_MENU_ITEM_POKEMON_COMPLEX]   = {sDebugText_Give_GivePokemonComplex, DEBUG_GIVE_MENU_ITEM_POKEMON_COMPLEX},
    [DEBUG_GIVE_MENU_ITEM_MAX_MONEY]         = {sDebugText_Give_MaxMoney,           DEBUG_GIVE_MENU_ITEM_MAX_MONEY},
    [DEBUG_GIVE_MENU_ITEM_MAX_COINS]         = {sDebugText_Give_MaxCoins,           DEBUG_GIVE_MENU_ITEM_MAX_COINS},
    [DEBUG_GIVE_MENU_ITEM_MAX_BATTLE_POINTS] = {sDebugText_Give_BattlePoints,       DEBUG_GIVE_MENU_ITEM_MAX_BATTLE_POINTS},
    [DEBUG_GIVE_MENU_ITEM_DAYCARE_EGG]       = {sDebugText_Give_DaycareEgg,         DEBUG_GIVE_MENU_ITEM_DAYCARE_EGG},
};

static const struct ListMenuItem sDebugMenu_Items_Fill[] =
{
    [DEBUG_FILL_MENU_ITEM_PC_BOXES_FAST]    = {sDebugText_Fill_Pc_Fast,         DEBUG_FILL_MENU_ITEM_PC_BOXES_FAST},
    [DEBUG_FILL_MENU_ITEM_PC_BOXES_SLOW]    = {sDebugText_Fill_Pc_Slow,         DEBUG_FILL_MENU_ITEM_PC_BOXES_SLOW},
    [DEBUG_FILL_MENU_ITEM_PC_ITEMS]         = {sDebugText_Fill_Pc_Items ,       DEBUG_FILL_MENU_ITEM_PC_ITEMS},
    [DEBUG_FILL_MENU_ITEM_POCKET_ITEMS]     = {sDebugText_Fill_PocketItems,     DEBUG_FILL_MENU_ITEM_POCKET_ITEMS},
    [DEBUG_FILL_MENU_ITEM_POCKET_BALLS]     = {sDebugText_Fill_PocketPokeBalls, DEBUG_FILL_MENU_ITEM_POCKET_BALLS},
    [DEBUG_FILL_MENU_ITEM_POCKET_TMHM]      = {sDebugText_Fill_PocketTMHM,      DEBUG_FILL_MENU_ITEM_POCKET_TMHM},
    [DEBUG_FILL_MENU_ITEM_POCKET_BERRIES]   = {sDebugText_Fill_PocketBerries,   DEBUG_FILL_MENU_ITEM_POCKET_BERRIES},
    [DEBUG_FILL_MENU_ITEM_POCKET_KEY_ITEMS] = {sDebugText_Fill_PocketKeyItems,  DEBUG_FILL_MENU_ITEM_POCKET_KEY_ITEMS},
};

static const struct ListMenuItem sDebugMenu_Items_Sound[] =
{
    [DEBUG_SOUND_MENU_ITEM_SE]  = {sDebugText_Sound_SFX,  DEBUG_SOUND_MENU_ITEM_SE},
    [DEBUG_SOUND_MENU_ITEM_MUS] = {sDebugText_Sound_Music, DEBUG_SOUND_MENU_ITEM_MUS},
};

// *******************************
// Menu Actions
static void DebugAction_FullScreen(u8 taskId);
static void (*const sDebugMenu_Actions_Main[])(u8) =
{
#if DEV_ANIMATION_LAB  /* ANIMATION_LAB_CONTROLS */
    [DEBUG_MENU_ITEM_LAB] = DebugAction_FullScreen,  /* DEBUG_MENU_ACCESS */
#endif
#if DEV_PARTY_EDITOR  /* PARTY_EDITING */
    [DEBUG_MENU_ITEM_EDITOR] = DebugAction_FullScreen,
#endif
#if DEBUG_POKEMON_MENU
    [DEBUG_MENU_ITEM_SPRITES] = DebugAction_FullScreen,  /* DEBUG_MENU_ACCESS SPRITE_VIEWER_CONTROLS */
#endif
    [DEBUG_MENU_ITEM_CONFIG] = DebugAction_FullScreen,
#if DEBUG_BATTLE_MENU  /* BATTLE_INSPECTOR */
    [DEBUG_MENU_ITEM_LIVE] = DebugAction_FullScreen,
#endif
    [DEBUG_MENU_ITEM_GUIDE] = DebugAction_FullScreen,
    [DEBUG_MENU_ITEM_UTILITIES]     = DebugAction_OpenUtilitiesMenu,
    [DEBUG_MENU_ITEM_ROGUE_UTILITIES]= DebugAction_OpenRogueUtilitiesMenu,
    [DEBUG_MENU_ITEM_PARTY_BOXES]   = DebugAction_OpenPartyBoxesMenu,
    [DEBUG_MENU_ITEM_GIVE]          = DebugAction_OpenGiveMenu,
    [DEBUG_MENU_ITEM_SCRIPTS]       = DebugAction_OpenScriptsMenu,
    [DEBUG_MENU_ITEM_FLAGVAR]       = DebugAction_OpenFlagsVarsMenu,
    [DEBUG_MENU_ITEM_FILL]          = DebugAction_OpenFillMenu,
    //[DEBUG_MENU_ITEM_BATTLE]        = DebugAction_OpenBattleMenu,
    [DEBUG_MENU_ITEM_SOUND]         = DebugAction_OpenSoundMenu,
#if DEV_PARTY_EDITOR  /* PARTY_EDITING */
    [DEBUG_MENU_ITEM_UNIQUE] = DebugAction_FullScreen,  /* DEBUG_MENU_ACCESS */
#else
    [DEBUG_MENU_ITEM_CANCEL]        = DebugAction_Cancel
#endif
};

static void (*const sDebugMenu_Actions_Utilities[])(u8) =
{
    [DEBUG_UTIL_MENU_ITEM_FLY]            = DebugAction_Util_Fly,
    [DEBUG_UTIL_MENU_ITEM_WARP]           = DebugAction_Util_Warp_Warp,
    [DEBUG_UTIL_MENU_ITEM_SAVEBLOCK]      = DebugAction_Util_CheckSaveBlock,
    [DEBUG_UTIL_MENU_ITEM_ROM_SPACE]      = DebugAction_Util_CheckROMSpace,
    [DEBUG_UTIL_MENU_ITEM_WEATHER]        = DebugAction_Util_Weather,
    [DEBUG_UTIL_MENU_ITEM_WATCHCREDITS]   = DebugAction_Util_WatchCredits,
    [DEBUG_UTIL_MENU_ITEM_PLAYER_NAME]    = DebugAction_Util_Player_Name,
    [DEBUG_UTIL_MENU_ITEM_PLAYER_GENDER]  = DebugAction_Util_Player_Gender,
    [DEBUG_UTIL_MENU_ITEM_PLAYER_ID]      = DebugAction_Util_Player_Id,
    [DEBUG_UTIL_MENU_ITEM_CHEAT]          = DebugAction_Util_CheatStart,
    [DEBUG_UTIL_MENU_ITEM_EXPANSION_VER]  = DebugAction_Util_ExpansionVersion,
};

static void (*const sDebugMenu_Actions_RogueUtilities[])(u8) =
{
    [DEBUG_ROGUE_UTIL_MENU_CONFIG_LAB]      = DebugAction_RogueUtil_ConfigLab,
    [DEBUG_ROGUE_UTIL_MENU_QUESTS]          = DebugAction_RogueUtil_Quests,
    [DEBUG_ROGUE_UTIL_MENU_NEXT_DIFFICULTY] = DebugAction_RogueUtil_NextDifficulty,
    [DEBUG_ROGUE_UTIL_MENU_GIVE_COMMON_ITEMS] = DebugAction_RogueUtil_GiveCommonItems,
    [DEBUG_ROGUE_UTIL_MENU_SET_WEATHER]       = DebugAction_RogueUtil_SetWeather,
    [DEBUG_ROGUE_UTIL_MENU_CHANGE_OUTFIT]     = DebugAction_RogueUtil_ChangeOutfit,
    [DEBUG_ROGUE_UTIL_MENU_RANDOM_TEAM]       = DebugAction_RogueUtil_RandomTradeTeam,
};

static void (*const sDebugMenu_Actions_PartyBoxes[])(u8) =
{
    [DEBUG_PARTY_BOXES_MENU_ITEM_ACCESS_PC]     = DebugAction_PartyBoxes_AccessPC,
    [DEBUG_PARTY_BOXES_MENU_ITEM_HATCH_AN_EGG]  = DebugAction_PartyBoxes_HatchAnEgg,
    [DEBUG_PARTY_BOXES_MENU_ITEM_HEAL_PARTY]    = DebugAction_PartyBoxes_HealParty,
    [DEBUG_PARTY_BOXES_MENU_ITEM_POISON_MONS]   = DebugAction_PartyBoxes_PoisonMons,
    [DEBUG_PARTY_BOXES_MENU_ITEM_CLEAR_BOXES]   = DebugAction_PartyBoxes_ClearBoxes,
};

static void (*const sDebugMenu_Actions_Scripts[])(u8) =
{
    [DEBUG_UTIL_MENU_ITEM_SCRIPT_1] = DebugAction_Util_Script_1,
    [DEBUG_UTIL_MENU_ITEM_SCRIPT_2] = DebugAction_Util_Script_2,
    [DEBUG_UTIL_MENU_ITEM_SCRIPT_3] = DebugAction_Util_Script_3,
    [DEBUG_UTIL_MENU_ITEM_SCRIPT_4] = DebugAction_Util_Script_4,
    [DEBUG_UTIL_MENU_ITEM_SCRIPT_5] = DebugAction_Util_Script_5,
    [DEBUG_UTIL_MENU_ITEM_SCRIPT_6] = DebugAction_Util_Script_6,
    [DEBUG_UTIL_MENU_ITEM_SCRIPT_7] = DebugAction_Util_Script_7,
    [DEBUG_UTIL_MENU_ITEM_SCRIPT_8] = DebugAction_Util_Script_8,
};

static void (*const sDebugMenu_Actions_Flags[])(u8) =
{
    [DEBUG_FLAGVAR_MENU_ITEM_FLAGS]                = DebugAction_FlagsVars_Flags,
    [DEBUG_FLAGVAR_MENU_ITEM_VARS]                 = DebugAction_FlagsVars_Vars,
    [DEBUG_FLAGVAR_MENU_ITEM_DEXFLAGS_ALL]         = DebugAction_FlagsVars_PokedexFlags_All,
    [DEBUG_FLAGVAR_MENU_ITEM_DEXFLAGS_RESET]       = DebugAction_FlagsVars_PokedexFlags_Reset,
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_POKEDEX]       = DebugAction_FlagsVars_SwitchDex,
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_NATDEX]        = DebugAction_FlagsVars_SwitchNatDex,
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_MATCH_CALL]    = DebugAction_FlagsVars_SwitchMatchCall,
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_RUN_SHOES]     = DebugAction_FlagsVars_RunningShoes,
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_LOCATIONS]     = DebugAction_FlagsVars_ToggleFlyFlags,
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_BADGES_ALL]    = DebugAction_FlagsVars_ToggleBadgeFlags,
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_FRONTIER_PASS] = DebugAction_FlagsVars_ToggleFrontierPass,
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_COLISSION]     = DebugAction_FlagsVars_CollisionOnOff,
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_ENCOUNTER]     = DebugAction_FlagsVars_EncounterOnOff,
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_TRAINER_SEE]   = DebugAction_FlagsVars_TrainerSeeOnOff,
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_BAG_USE]       = DebugAction_FlagsVars_BagUseOnOff,
    [DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_CATCHING]      = DebugAction_FlagsVars_CatchingOnOff,
};
static void (*const sDebugMenu_Actions_Give[])(u8) =
{
    [DEBUG_GIVE_MENU_ITEM_ITEM_X]            = DebugAction_Give_Item,
    [DEBUG_GIVE_MENU_ITEM_ALLTMS]            = DebugAction_Give_AllTMs,
    [DEBUG_GIVE_MENU_ITEM_POKEMON_SIMPLE]    = DebugAction_Give_PokemonSimple,
    [DEBUG_GIVE_MENU_ITEM_POKEMON_COMPLEX]   = DebugAction_Give_PokemonComplex,
    [DEBUG_GIVE_MENU_ITEM_MAX_MONEY]         = DebugAction_Give_MaxMoney,
    [DEBUG_GIVE_MENU_ITEM_MAX_COINS]         = DebugAction_Give_MaxCoins,
    [DEBUG_GIVE_MENU_ITEM_MAX_BATTLE_POINTS] = DebugAction_Give_MaxBattlePoints,
    [DEBUG_GIVE_MENU_ITEM_DAYCARE_EGG]       = DebugAction_Give_DayCareEgg,
};

static void (*const sDebugMenu_Actions_Fill[])(u8) =
{
    [DEBUG_FILL_MENU_ITEM_PC_BOXES_FAST]    = DebugAction_Fill_PCBoxes_Fast,
    [DEBUG_FILL_MENU_ITEM_PC_BOXES_SLOW]    = DebugAction_Fill_PCBoxes_Slow,
    [DEBUG_FILL_MENU_ITEM_PC_ITEMS]         = DebugAction_Fill_PCItemStorage,
    [DEBUG_FILL_MENU_ITEM_POCKET_ITEMS]     = DebugAction_Fill_PocketItems,
    [DEBUG_FILL_MENU_ITEM_POCKET_BALLS]     = DebugAction_Fill_PocketPokeBalls,
    [DEBUG_FILL_MENU_ITEM_POCKET_TMHM]      = DebugAction_Fill_PocketTMHM,
    [DEBUG_FILL_MENU_ITEM_POCKET_BERRIES]   = DebugAction_Fill_PocketBerries,
    [DEBUG_FILL_MENU_ITEM_POCKET_KEY_ITEMS] = DebugAction_Fill_PocketKeyItems,
};

static void (*const sDebugMenu_Actions_Sound[])(u8) =
{
    [DEBUG_SOUND_MENU_ITEM_SE]  = DebugAction_Sound_SE,
    [DEBUG_SOUND_MENU_ITEM_MUS] = DebugAction_Sound_MUS,
};

// *******************************
// Windows
static const struct WindowTemplate sDebugMenuWindowTemplateMain =
{
    .bg = 0,
    .tilemapLeft = 1,
    .tilemapTop = 1,
    .width = DEBUG_MENU_WIDTH_MAIN,
    .height = 2 * DEBUG_MENU_HEIGHT_MAIN,
    .paletteNum = 15,
    .baseBlock = 1,
};

static const struct WindowTemplate sDebugMenuWindowTemplateExtra =
{
    .bg = 0,
    .tilemapLeft = 30 - DEBUG_MENU_WIDTH_EXTRA - 1,
    .tilemapTop = 1,
    .width = DEBUG_MENU_WIDTH_EXTRA,
    .height = 2 * DEBUG_MENU_HEIGHT_EXTRA,
    .paletteNum = 15,
    .baseBlock = 1,
};

static const struct WindowTemplate sDebugMenuWindowTemplateWeather =
{
    .bg = 0,
    .tilemapLeft = 30 - DEBUG_MENU_WIDTH_WEATHER - 1,
    .tilemapTop = 1,
    .width = DEBUG_MENU_WIDTH_WEATHER,
    .height = 2 * DEBUG_MENU_HEIGHT_WEATHER,
    .paletteNum = 15,
    .baseBlock = 1,
};

static const struct WindowTemplate sDebugMenuWindowTemplateSound =
{
    .bg = 0,
    .tilemapLeft = 30 - DEBUG_MENU_WIDTH_SOUND - 1,
    .tilemapTop = 1,
    .width = DEBUG_MENU_WIDTH_SOUND,
    .height = DEBUG_MENU_HEIGHT_SOUND,
    .paletteNum = 15,
    .baseBlock = 1,
};

static const struct WindowTemplate sDebugMenuWindowTemplateFlagsVars =
{
    .bg = 0,
    .tilemapLeft = 30 - DEBUG_MENU_WIDTH_FLAGVAR - 1,
    .tilemapTop = 1,
    .width = DEBUG_MENU_WIDTH_FLAGVAR,
    .height = DEBUG_MENU_HEIGHT_FLAGVAR,
    .paletteNum = 15,
    .baseBlock = 1 + DEBUG_MENU_WIDTH_MAIN * DEBUG_MENU_HEIGHT_MAIN * 2,
};

// *******************************
// List Menu Templates
static const struct ListMenuTemplate sDebugMenu_ListTemplate_Utilities =
{
    .items = sDebugMenu_Items_Utilities,
    .moveCursorFunc = ListMenuDefaultCursorMoveFunc,
    .totalItems = ARRAY_COUNT(sDebugMenu_Items_Utilities),
};

static const struct ListMenuTemplate sDebugMenu_ListTemplate_RogueUtilities =
{
    .items = sDebugMenu_Items_RogueUtilities,
    .moveCursorFunc = ListMenuDefaultCursorMoveFunc,
    .totalItems = ARRAY_COUNT(sDebugMenu_Items_RogueUtilities),
};

static const struct ListMenuTemplate sDebugMenu_ListTemplate_PartyBoxes =
{
    .items = sDebugMenu_Items_PartyBoxes,
    .moveCursorFunc = ListMenuDefaultCursorMoveFunc,
    .totalItems = ARRAY_COUNT(sDebugMenu_Items_PartyBoxes),
};

static const struct ListMenuTemplate sDebugMenu_ListTemplate_Scripts =
{
    .items = sDebugMenu_Items_Scripts,
    .moveCursorFunc = ListMenuDefaultCursorMoveFunc,
    .totalItems = ARRAY_COUNT(sDebugMenu_Items_Scripts),
};

static const struct ListMenuTemplate sDebugMenu_ListTemplate_FlagsVars =
{
    .items = sDebugMenu_Items_FlagsVars,
    .moveCursorFunc = ListMenuDefaultCursorMoveFunc,
    .totalItems = ARRAY_COUNT(sDebugMenu_Items_FlagsVars),
};

static const struct ListMenuTemplate sDebugMenu_ListTemplate_Battle_0 =
{
    .items = sDebugMenu_Items_Battle_0,
    .moveCursorFunc = ListMenuDefaultCursorMoveFunc,
    .totalItems = ARRAY_COUNT(sDebugMenu_Items_Battle_0),
};

static const struct ListMenuTemplate sDebugMenu_ListTemplate_Battle_1 =
{
    .items = sDebugMenu_Items_Battle_1,
    .moveCursorFunc = ListMenuDefaultCursorMoveFunc,
    .totalItems = ARRAY_COUNT(sDebugMenu_Items_Battle_1),
};

static const struct ListMenuTemplate sDebugMenu_ListTemplate_Battle_2 =
{
    .items = sDebugMenu_Items_Battle_2,
    .moveCursorFunc = ListMenuDefaultCursorMoveFunc,
    .totalItems = ARRAY_COUNT(sDebugMenu_Items_Battle_2),
};

STATIC_ASSERT(DEBUG_GIVE_MENU_ITEM_DAYCARE_EGG + 1 == ARRAY_COUNT(sDebugMenu_Items_Give), DaycareGuardMustBeLast);  /* DAYCARE_EXCHANGE */
static const struct ListMenuTemplate sDebugMenu_ListTemplate_Give =
{
    .items = sDebugMenu_Items_Give,
    .moveCursorFunc = ListMenuDefaultCursorMoveFunc,
    // The final row is a reserved handler with an unconditional assertion.
    // Keep that diagnostic intact, but never offer it as a working command.
    .totalItems = DEBUG_GIVE_MENU_ITEM_DAYCARE_EGG,
};

static const struct ListMenuTemplate sDebugMenu_ListTemplate_Fill =
{
    .items = sDebugMenu_Items_Fill,
    .moveCursorFunc = ListMenuDefaultCursorMoveFunc,
    .totalItems = ARRAY_COUNT(sDebugMenu_Items_Fill),
};

static const struct ListMenuTemplate sDebugMenu_ListTemplate_Sound =
{
    .items = sDebugMenu_Items_Sound,
    .moveCursorFunc = ListMenuDefaultCursorMoveFunc,
    .totalItems = ARRAY_COUNT(sDebugMenu_Items_Sound),
};


// *******************************
// Functions universal
// A single row spans both columns at the top. The other entries follow
// the enum in reading order. These three bytes never enter the save.
static EWRAM_DATA bool8 sDebugFromStart = FALSE;
static EWRAM_DATA bool8 sResumeGrid = FALSE;
static EWRAM_DATA u8 sGridCursor = 0;

static void Debug_OpenGrid(void)
{
    LockPlayerFieldControls();
    sDebugBattleData = AllocZeroed(sizeof(*sDebugBattleData));
    sDebugMenuListData = AllocZeroed(sizeof(*sDebugMenuListData));
    if (!sDebugBattleData || !sDebugMenuListData)  /* BATTLE_INSPECTOR */
    {
        TRY_FREE_AND_SET_NULL(sDebugMenuListData);
        TRY_FREE_AND_SET_NULL(sDebugBattleData);
        ScriptUnfreezeObjectEvents();
        UnlockPlayerFieldControls();
        return;
    }
    Debug_InitDebugBattleData();

    Debug_ReShowMainMenu();
}

void Debug_ShowFromStart(void)  /* DEBUG_MENU_ACCESS */
{
    sGridCursor = 0;
    sDebugFromStart = TRUE;
    Debug_OpenGrid();
}

void Debug_ShowMainMenu(void)  /* DEBUG_MENU_ACCESS */
{
    // R + Start draws immediately. Retire the active field notification
    // first so the overworld cannot erase a rectangle from the new grid
    // when it locks controls later this frame. Keep queued notices intact.
    Rogue_UpdatePopups(TRUE, FALSE);
    sGridCursor = 0;
    sDebugFromStart = FALSE;
    Debug_OpenGrid();
}

bool8 Debug_TryResumeGrid(void)
{
    if (!sResumeGrid)
        return FALSE;
    // The full-screen tool has destroyed the old heap. Recreate both
    // native data blocks and the window, retaining only the cursor/route.
    sResumeGrid = FALSE;
    FreezeObjectEvents();
    Debug_OpenGrid();
    FadeInFromBlack();
    return TRUE;
}

#define tMenuTaskId   data[0]
#define tWindowId     data[1]
#define tSubWindowId  data[2]
#define tInput        data[3]
#define tDigit        data[4]

// 28 x 18 tiles fit below the field border tiles at 0x200. Draw the
// grid and native lists at different times so they can share tile memory.
static void Debug_DrawGrid(u8 win)
{
    FillWindowPixelBuffer(win, PIXEL_FILL(1));
    FillWindowPixelRect(win, PIXEL_FILL(3), 0, 17, 224, 1);
    FillWindowPixelRect(win, PIXEL_FILL(3), 111, 21, 1, 120);
    for (u8 i = 0; i < ARRAY_COUNT(sDebugMenu_Items_Main); ++i)
    {
        u8 x = i == 0 ? 0 : 113 * ((i - 1) % 2);
        u8 y = i == 0 ? 0 : 19 + 18 * ((i - 1) / 2);
        bool8 selected = sGridCursor == i;
        u8 colors[] = {selected ? 2 : 1, selected ? 1 : 2, selected ? 2 : 3};
        const u8 *name = sDebugMenu_Items_Main[i].name;
        u8 width = i == 0 ? 224 : 111;
        if (selected)
            FillWindowPixelRect(win, PIXEL_FILL(2), x, y, width, 16);
        AddTextPrinterParameterized3(win, FONT_NORMAL,
            x + (width - GetStringWidth(FONT_NORMAL, name, 0)) / 2, y,
            colors, TEXT_SKIP_DRAW, name);
    }
    CopyWindowToVram(win, COPYWIN_FULL);
}

// RunTasks can visit a replacement task on the very same frame. Consume
// neither the A that opened a sub-list nor the B that just closed it.
static void Debug_WaitForRelease(u8 taskId)
{
    if (!JOY_HELD(A_BUTTON | B_BUTTON | DPAD_ANY | L_BUTTON | R_BUTTON))
        SwitchTaskToFollowupFunc(taskId);
}

static void Debug_ReShowMainMenu(void)
{
    struct WindowTemplate grid = sDebugMenuWindowTemplateMain;
    u8 id, win;
    HideMapNamePopUpWindow();
    LoadMessageBoxAndBorderGfx();
    grid.width = 28;
    grid.height = 18;
    win = AddWindow(&grid);
    id = CreateTask(DebugTask_HandleMenuInput_Main, 3);
    if (win == WINDOW_NONE || id == TASK_NONE)
    {
        if (win != WINDOW_NONE)
            RemoveWindow(win);
        if (id != TASK_NONE)
            DestroyTask(id);
        TRY_FREE_AND_SET_NULL(sDebugMenuListData);
        TRY_FREE_AND_SET_NULL(sDebugBattleData);  /* BATTLE_INSPECTOR */
        ScriptUnfreezeObjectEvents();
        UnlockPlayerFieldControls();
        return;
    }
    // A grid has no ListMenu task. A sentinel prevents cleanup from
    // accidentally destroying task zero (often the field controller).
    SetTaskFuncWithFollowupFunc(id, Debug_WaitForRelease, DebugTask_HandleMenuInput_Main);
    gTasks[id].tMenuTaskId = TASK_NONE;
    gTasks[id].tWindowId = win;
    gTasks[id].tSubWindowId = WINDOW_NONE;
    DrawStdWindowFrame(win, FALSE);
    Debug_DrawGrid(win);
}

static void Debug_ShowMenuAt(TaskFunc HandleInput, struct ListMenuTemplate LMtemplate, u16 scroll, u16 row)
{
    struct ListMenuTemplate menuTemplate;
    u8 windowId;
    u8 menuTaskId;
    u8 inputTaskId;

    // create window
    HideMapNamePopUpWindow();
    LoadMessageBoxAndBorderGfx();
    // A scroll list needs one input task and one list task. The grid
    // needs just one, so return there if the field is too crowded.
    if (GetTaskCount() > NUM_TASKS - 2)
    {
        Debug_ReShowMainMenu();
        return;
    }
    windowId = AddWindow(&sDebugMenuWindowTemplateMain);
    if (windowId == WINDOW_NONE)
    {
        Debug_ReShowMainMenu();
        return;
    }
    DrawStdWindowFrame(windowId, FALSE);

    // create list menu
    menuTemplate = LMtemplate;
    menuTemplate.maxShowed = DEBUG_MENU_HEIGHT_MAIN;
    menuTemplate.windowId = windowId;
    menuTemplate.header_X = 0;
    menuTemplate.item_X = 8;
    menuTemplate.cursor_X = 0;
    menuTemplate.upText_Y = 1;
    menuTemplate.cursorPal = 2;
    menuTemplate.fillValue = 1;
    menuTemplate.cursorShadowPal = 3;
    menuTemplate.lettersSpacing = 1;
    menuTemplate.itemVerticalPadding = 0;
    menuTemplate.scrollMultiple = LIST_NO_MULTIPLE_SCROLL;
    menuTemplate.fontId = DEBUG_MENU_FONT;
    menuTemplate.cursorKind = 0;
    menuTaskId = ListMenuInit(&menuTemplate, scroll, row);

    // create input handler task
    inputTaskId = CreateTask(HandleInput, 3);
    SetTaskFuncWithFollowupFunc(inputTaskId, Debug_WaitForRelease, HandleInput);
    gTasks[inputTaskId].tMenuTaskId = menuTaskId;
    gTasks[inputTaskId].tWindowId = windowId;
    gTasks[inputTaskId].tSubWindowId = WINDOW_NONE;

    Debug_RefreshListMenu(inputTaskId);

    // draw everything
    CopyWindowToVram(windowId, COPYWIN_FULL);
}

static void Debug_ShowMenu(TaskFunc handleInput, struct ListMenuTemplate template)
{
    Debug_ShowMenuAt(handleInput, template, 0, 0);
}

// A picker often reuses the list's window ID. Retire both the task and
// the ID before AddWindow, so cleanup never frees a recycled slot twice.
static void Debug_ReleaseList(u8 taskId)
{
    if (gTasks[taskId].tMenuTaskId != TASK_NONE)
    {
        DestroyListMenuTask(gTasks[taskId].tMenuTaskId, NULL, NULL);
        gTasks[taskId].tMenuTaskId = TASK_NONE;
    }
    if (gTasks[taskId].tWindowId != WINDOW_NONE)
    {
        ClearStdWindowAndFrame(gTasks[taskId].tWindowId, TRUE);
        RemoveWindow(gTasks[taskId].tWindowId);
        gTasks[taskId].tWindowId = WINDOW_NONE;
    }
}

static void Debug_DestroyMenu(u8 taskId)
{
    Debug_ReleaseList(taskId);
    DestroyTask(taskId);
}

static void Debug_DestroyMenu_Full(u8 taskId)
{
    // One owner for both windows, list task and heap blocks. The old
    // extra-window path could destroy a task twice or leak both blocks.
    u8 extra = gTasks[taskId].tSubWindowId;
    if (extra != WINDOW_NONE)
    {
        ClearStdWindowAndFrame(extra, TRUE);
        RemoveWindow(extra);
        gTasks[taskId].tSubWindowId = WINDOW_NONE;
    }
    Debug_DestroyMenu(taskId);
    TRY_FREE_AND_SET_NULL(sDebugMenuListData);
    TRY_FREE_AND_SET_NULL(sDebugBattleData);  /* BATTLE_INSPECTOR */
    UnfreezeObjectEvents();
}

// Store the destination in the existing task. The next callback must not
// reset the task list or sprite memory while RunTasks is still using it.
static void DebugTask_EnterScreen(u8 taskId)
{
    u16 target = gTasks[taskId].tInput;
    if (gPaletteFade.active)
        return;

    sResumeGrid = TRUE;
    Debug_DestroyMenu_Full(taskId);
    PlayRainStoppingSoundEffect();
    CleanupOverworldWindowsAndTilemaps();
    switch (target)
    {
#if DEV_ANIMATION_LAB  /* ANIMATION_LAB_CONTROLS */
    case DEBUG_MENU_ITEM_LAB: SetMainCallback2(CB2_DevelopmentLab); break;  /* DEBUG_MENU_ACCESS */
#endif
#if DEV_PARTY_EDITOR  /* PARTY_EDITING */
    case DEBUG_MENU_ITEM_EDITOR: SetMainCallback2(CB2_DevelopmentEditor); break;
    case DEBUG_MENU_ITEM_UNIQUE: SetMainCallback2(CB2_DevelopmentUnique); break;
#endif
#if DEBUG_POKEMON_MENU
    case DEBUG_MENU_ITEM_SPRITES: SetMainCallback2(CB2_Debug_Pokemon); break;  /* DEBUG_MENU_ACCESS SPRITE_VIEWER_CONTROLS */
#endif
#if DEBUG_BATTLE_MENU  /* BATTLE_INSPECTOR */
    case DEBUG_MENU_ITEM_LIVE: SetMainCallback2(CB2_DebugBattleGuide); break;
#endif
    case DEBUG_MENU_ITEM_CONFIG: Debug_OpenRogueSettings(); break;
    case DEBUG_OPEN_CONFIG_ROOT: Rogue_OpenDifficultyConfigMenu(CB2_ReturnToFieldWithOpenMenu); break;
    default: SetMainCallback2(CB2_HowToDebug); break;
    }
}

static void DebugAction_FullScreen(u8 taskId)
{
    BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
    gTasks[taskId].func = DebugTask_EnterScreen;
}

static void Debug_DestroyMenu_Full_Script(u8 taskId, const u8 *script)
{
    Debug_DestroyMenu_Full(taskId);
    LockPlayerFieldControls();
    FreezeObjectEvents();
    ScriptContext_SetupScript(script);
}

static void DebugAction_Cancel(u8 taskId)
{
    Debug_DestroyMenu_Full(taskId);
    if (sDebugFromStart)
        ShowStartMenu();
    else
    {
        // R + Start was called from field input, with no pending script.
        ScriptUnfreezeObjectEvents();
        UnlockPlayerFieldControls();
    }
}

// Sound and Utilities temporarily replace their list with a picker.
// Remember its position in the picker task, not in global save data.
#define tListScroll data[10]
#define tListRow    data[11]
static void Debug_ClosePicker(u8 taskId)
{
    struct Task *task = &gTasks[taskId];
    u16 scroll = task->tListScroll, row = task->tListRow;
    ClearStdWindowAndFrame(task->tSubWindowId, TRUE);
    RemoveWindow(task->tSubWindowId);
    Debug_DestroyMenu(taskId);
    if (sGridCursor == DEBUG_MENU_ITEM_SOUND)
        Debug_ShowMenuAt(DebugTask_HandleMenuInput_Sound, sDebugMenu_ListTemplate_Sound, scroll, row);
    else
        Debug_ShowMenuAt(DebugTask_HandleMenuInput_Utilities, sDebugMenu_ListTemplate_Utilities, scroll, row);
}

static u8 Debug_OpenPicker(u8 taskId, const struct WindowTemplate *template)
{
    u8 windowId;
    u16 scroll, row;
    ListMenuGetScrollAndRow(gTasks[taskId].tMenuTaskId, &scroll, &row);
    gTasks[taskId].tListScroll = scroll;
    gTasks[taskId].tListRow = row;
    Debug_ReleaseList(taskId);
    HideMapNamePopUpWindow();
    LoadMessageBoxAndBorderGfx();
    windowId = AddWindow(template);
    if (windowId == WINDOW_NONE)
    {
        TRY_FREE_AND_SET_NULL(sDebugMonData);  /* SPRITE_VIEWER_CONTROLS */
        Debug_DestroyMenu_Full(taskId);
        FreezeObjectEvents();
        Debug_OpenGrid();
        return WINDOW_NONE;
    }
    gTasks[taskId].tSubWindowId = windowId;
    DrawStdWindowFrame(windowId, FALSE);
    return windowId;
}

#undef tListRow
#undef tListScroll

static u8 Debug_CheckToggleFlags(u8 id)
{
    u8 result = FALSE;

    switch (id)
    {
        case DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_POKEDEX:
            result = FlagGet(FLAG_SYS_POKEDEX_GET);
            break;
        case DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_NATDEX:
            result = IsNationalPokedexEnabled();
            break;
        case DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_MATCH_CALL:
            result = FlagGet(FLAG_ADDED_MATCH_CALL_TO_POKENAV) && FlagGet(FLAG_HAS_MATCH_CALL);
            break;
        case DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_RUN_SHOES:
            result = FlagGet(FLAG_SYS_B_DASH);
            break;
        case DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_LOCATIONS:
            result = FlagGet(FLAG_VISITED_LITTLEROOT_TOWN) &&
                FlagGet(FLAG_VISITED_OLDALE_TOWN) &&
                FlagGet(FLAG_VISITED_DEWFORD_TOWN) &&
                FlagGet(FLAG_VISITED_LAVARIDGE_TOWN) &&
                FlagGet(FLAG_VISITED_FALLARBOR_TOWN) &&
                FlagGet(FLAG_VISITED_VERDANTURF_TOWN) &&
                FlagGet(FLAG_VISITED_PACIFIDLOG_TOWN) &&
                FlagGet(FLAG_VISITED_PETALBURG_CITY) &&
                FlagGet(FLAG_VISITED_SLATEPORT_CITY) &&
                FlagGet(FLAG_VISITED_MAUVILLE_CITY) &&
                FlagGet(FLAG_VISITED_RUSTBORO_CITY) &&
                FlagGet(FLAG_VISITED_FORTREE_CITY) &&
                FlagGet(FLAG_VISITED_LILYCOVE_CITY) &&
                FlagGet(FLAG_VISITED_MOSSDEEP_CITY) &&
                FlagGet(FLAG_VISITED_SOOTOPOLIS_CITY) &&
                FlagGet(FLAG_VISITED_EVER_GRANDE_CITY) &&
                FlagGet(FLAG_LANDMARK_POKEMON_LEAGUE) &&
                FlagGet(FLAG_LANDMARK_BATTLE_FRONTIER);
            break;
        case DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_BADGES_ALL:
            result = FlagGet(FLAG_BADGE01_GET) &&
                FlagGet(FLAG_BADGE02_GET) &&
                FlagGet(FLAG_BADGE03_GET) &&
                FlagGet(FLAG_BADGE04_GET) &&
                FlagGet(FLAG_BADGE05_GET) &&
                FlagGet(FLAG_BADGE06_GET) &&
                FlagGet(FLAG_BADGE07_GET) &&
                FlagGet(FLAG_BADGE08_GET);
            break;
        case DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_FRONTIER_PASS:
            result = FlagGet(FLAG_SYS_FRONTIER_PASS);
            break;
    #if OW_FLAG_NO_COLLISION != 0
        case DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_COLISSION:
            result = FlagGet(OW_FLAG_NO_COLLISION);
            break;
    #endif
    #if OW_FLAG_NO_ENCOUNTER != 0
        case DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_ENCOUNTER:
            result = FlagGet(OW_FLAG_NO_ENCOUNTER);
            break;
    #endif
    #if OW_FLAG_NO_TRAINER_SEE != 0
        case DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_TRAINER_SEE:
            result = FlagGet(OW_FLAG_NO_TRAINER_SEE);
            break;
    #endif
    #if B_FLAG_NO_BAG_USE != 0
        case DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_BAG_USE:
            result = FlagGet(B_FLAG_NO_BAG_USE);
            break;
    #endif
    #if B_FLAG_NO_CATCHING != 0
        case DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_CATCHING:
            result = FlagGet(B_FLAG_NO_CATCHING);
            break;
    #endif
        default:
            result = 0xFF;
            break;
    }

    return result;
}

static void Debug_InitDebugBattleData(void)
{
    u32 i;
    sDebugBattleData->submenu       = 0;
    sDebugBattleData->battleType    = 0xFF;
    sDebugBattleData->battleTerrain = 0xFF;

    for (i = 0; i < AI_FLAG_COUNT; i++)
        sDebugBattleData->aiFlags[i] = FALSE;
}

static void Debug_RefreshListMenu(u8 taskId)
{
    u16 i;
    const u8 sColor_Red[] = _("{COLOR RED}");
    const u8 sColor_Green[] = _("{COLOR GREEN}");
    u8 totalItems = 0, flagResult = 0;
    u8 const *name = NULL;

    if (sDebugMenuListData->listId == 0)
    {
        gMultiuseListMenuTemplate = sDebugMenu_ListTemplate_FlagsVars;
        totalItems = gMultiuseListMenuTemplate.totalItems;
    }
    else if (sDebugMenuListData->listId == 1 && sDebugBattleData->submenu <= 1)
    {
        gMultiuseListMenuTemplate = sDebugMenu_ListTemplate_Battle_1;
        totalItems = gMultiuseListMenuTemplate.totalItems;
    }
    else if (sDebugMenuListData->listId == 1 && sDebugBattleData->submenu > 1)
    {
        gMultiuseListMenuTemplate = sDebugMenu_ListTemplate_Battle_2;
        totalItems = 7;
    }

    // Failsafe to prevent memory corruption
    totalItems = min(totalItems, DEBUG_MAX_MENU_ITEMS);
    // Copy item names for all entries but the last (which is Cancel)
    for(i = 0; i < totalItems; i++)
    {

        if (sDebugMenuListData->listId == 1 && sDebugBattleData->submenu > 1)
        {
            u16 species;
            if (i == 6)
            {
                name = sDebugText_Continue;
                StringCopy(&sDebugMenuListData->itemNames[i][0], name);
            }
            else if (GetMonData(&gEnemyParty[i], MON_DATA_SANITY_HAS_SPECIES, NULL))  /* MON_DATA_ACCESS */
            {
                species = GetMonData(&gEnemyParty[i], MON_DATA_SPECIES, NULL);
                StringCopy(gStringVar1, RoguePokedex_GetSpeciesName(species));
                StringCopy(&sDebugMenuListData->itemNames[i][0], gStringVar1);
            }
            else
            {
                StringCopy(&sDebugMenuListData->itemNames[i][0], sDebugText_Dashes);
            }
        }
        else
        {
            if (sDebugMenuListData->listId == 0)
            {
                flagResult = Debug_CheckToggleFlags(i);
                name = sDebugMenu_Items_FlagsVars[i].name;
            }
            else if (sDebugMenuListData->listId == 1)
            {
                flagResult = sDebugBattleData->aiFlags[i];
                if (i == totalItems - 1)
                    flagResult = 0xFF;
                name = sDebugMenu_Items_Battle_1[i].name;
            }

            if (flagResult == 0xFF)
            {
                StringCopy(&sDebugMenuListData->itemNames[i][0], name);
            }
            else if (flagResult)
            {
                StringCopy(gStringVar1, sColor_Green);
                StringExpandPlaceholders(gStringVar4, name);
                StringCopy(&sDebugMenuListData->itemNames[i][0], gStringVar4);
            }
            else
            {
                StringCopy(gStringVar1, sColor_Red);
                StringExpandPlaceholders(gStringVar4, name);
                StringCopy(&sDebugMenuListData->itemNames[i][0], gStringVar4);
            }
        }

        sDebugMenuListData->listItems[i].name = &sDebugMenuListData->itemNames[i][0];
        sDebugMenuListData->listItems[i].id = i;
    }

    // Set list menu data
    gMultiuseListMenuTemplate.items = sDebugMenuListData->listItems;
    gMultiuseListMenuTemplate.totalItems = totalItems;
    gMultiuseListMenuTemplate.maxShowed = DEBUG_MENU_HEIGHT_MAIN;
    gMultiuseListMenuTemplate.windowId = gTasks[taskId].tWindowId;
    gMultiuseListMenuTemplate.header_X = 0;
    gMultiuseListMenuTemplate.item_X = 8;
    gMultiuseListMenuTemplate.cursor_X = 0;
    gMultiuseListMenuTemplate.upText_Y = 1;
    gMultiuseListMenuTemplate.cursorPal = 2;
    gMultiuseListMenuTemplate.fillValue = 1;
    gMultiuseListMenuTemplate.cursorShadowPal = 3;
    gMultiuseListMenuTemplate.lettersSpacing = 1;
    gMultiuseListMenuTemplate.itemVerticalPadding = 0;
    gMultiuseListMenuTemplate.scrollMultiple = LIST_NO_MULTIPLE_SCROLL;
    gMultiuseListMenuTemplate.fontId = 1;
    gMultiuseListMenuTemplate.cursorKind = 0;
}

static void Debug_RedrawListMenu(u8 taskId)
{
    u8 listTaskId = gTasks[taskId].tMenuTaskId;
    u16 scrollOffset, selectedRow;
    ListMenuGetScrollAndRow(listTaskId, &scrollOffset, &selectedRow);

    DestroyListMenuTask(gTasks[taskId].tMenuTaskId, &scrollOffset, &selectedRow);
    Debug_RefreshListMenu(taskId);
    gTasks[taskId].tMenuTaskId = ListMenuInit(&gMultiuseListMenuTemplate, scrollOffset, selectedRow);
}


// *******************************
// Handle Inputs
// Keep the column when moving vertically. If a compile-time switch
// removes a cell, skip that gap and wrap through the guide instead.
u8 Debug_GridMove(u8 pos, u16 key)
{
    const u8 last = ARRAY_COUNT(sDebugMenu_Items_Main) - 1;
    if (key & DPAD_UP)
        return !pos ? last : pos <= 2 ? 0 : pos - 2;
    if (key & DPAD_DOWN)
        return !pos ? 1 : pos + 2 > last ? 0 : pos + 2;
    if (key & (DPAD_LEFT | DPAD_RIGHT))
    {
        if (!pos)
            return key & DPAD_RIGHT ? 2 : 1;
        if (pos % 2 == 0)
            return pos - 1;
        return pos < last ? pos + 1 : pos;
    }
    return pos;
}

#if TESTING
bool8 Debug_GridValid(void)
{
    if (ARRAY_COUNT(sDebugMenu_Items_Main) != ARRAY_COUNT(sDebugMenu_Actions_Main))
        return FALSE;
    for (u8 i = 0; i < ARRAY_COUNT(sDebugMenu_Items_Main); ++i)
    {
        if (!sDebugMenu_Actions_Main[i] || !sDebugMenu_Items_Main[i].name
            || GetStringWidth(FONT_NORMAL, sDebugMenu_Items_Main[i].name, 0) > (i ? 111 : 224))
            return FALSE;
    }
    return ARRAY_COUNT(sDebugMenu_Items_Main) <= 15;
}
#endif

static void DebugTask_HandleMenuInput_Main(u8 taskId)
{
    u8 next;
    if (!IsWeatherNotFadingIn() || gPaletteFade.active)
        return;
    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        DebugAction_Cancel(taskId);
        return;
    }
    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        gTasks[taskId].tInput = sGridCursor;
        sDebugMenu_Actions_Main[sGridCursor](taskId);
        return;
    }
    next = Debug_GridMove(sGridCursor, JOY_REPEAT(DPAD_ANY));
    if (next != sGridCursor)
    {
        PlaySE(SE_SELECT);
        sGridCursor = next;
        Debug_DrawGrid(gTasks[taskId].tWindowId);
    }
}

static void DebugTask_HandleMenuInput_Utilities(u8 taskId)
{
    void (*func)(u8);
    u32 input = ListMenu_ProcessInput(gTasks[taskId].tMenuTaskId);

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        if (input < ARRAY_COUNT(sDebugMenu_Actions_Utilities) && (func = sDebugMenu_Actions_Utilities[input]) != NULL)
            func(taskId);
    }
    else if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        Debug_DestroyMenu(taskId);
        Debug_ReShowMainMenu();
    }
}


static void DebugTask_HandleMenuInput_PartyBoxes(u8 taskId)
{
    void (*func)(u8);
    u32 input = ListMenu_ProcessInput(gTasks[taskId].tMenuTaskId);

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        if (input < ARRAY_COUNT(sDebugMenu_Actions_PartyBoxes) && (func = sDebugMenu_Actions_PartyBoxes[input]) != NULL)
            func(taskId);
    }
    else if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        Debug_DestroyMenu(taskId);
        Debug_ReShowMainMenu();
    }
}

static void DebugTask_HandleMenuInput_Scripts(u8 taskId)
{
    void (*func)(u8);
    u32 input = ListMenu_ProcessInput(gTasks[taskId].tMenuTaskId);

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        if (input < ARRAY_COUNT(sDebugMenu_Actions_Scripts) && (func = sDebugMenu_Actions_Scripts[input]) != NULL)
            func(taskId);
    }
    else if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        Debug_DestroyMenu(taskId);
        Debug_ReShowMainMenu();
    }
}


static void DebugTask_HandleBattleMenuReDraw(u8 taskId)
{
    Debug_RefreshListMenu(taskId);
    switch (sDebugBattleData->submenu)
    {
    case 0:
        Debug_DestroyMenu(taskId);
        Debug_ShowMenu(DebugTask_HandleMenuInput_Battle, sDebugMenu_ListTemplate_Battle_0);
        break;
    case 1:
        Debug_DestroyMenu(taskId);
        Debug_ShowMenu(DebugTask_HandleMenuInput_Battle, gMultiuseListMenuTemplate);
        break;
    case 2:
        Debug_DestroyMenu(taskId);
        Debug_ShowMenu(DebugTask_HandleMenuInput_Battle, sDebugMenu_ListTemplate_Battle_2);
        break;
    case 3:
        Debug_DestroyMenu(taskId);
        Debug_ShowMenu(DebugTask_HandleMenuInput_Battle, gMultiuseListMenuTemplate);
        break;
    }
}

static void DebugTask_HandleMenuInput_Battle(u8 taskId)
{
    u16 idx;
    u8 listTaskId = gTasks[taskId].tMenuTaskId;
    ListMenu_ProcessInput(listTaskId);

    ListMenuGetCurrentItemArrayId(listTaskId, &idx);

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);

        switch (sDebugBattleData->submenu)
        {
        case 0: // Battle type
            sDebugBattleData->battleType = idx;
            sDebugBattleData->submenu++;
            Debug_DestroyMenu(taskId);

            if (sDebugBattleData->battleType == DEBUG_BATTLE_0_MENU_ITEM_WILD // Skip AI Flag selection if wild battle
             || sDebugBattleData->battleType == DEBUG_BATTLE_0_MENU_ITEM_WILD_DOUBLE)
            {
                sDebugBattleData->submenu++;
                Debug_ShowMenu(DebugTask_HandleMenuInput_Battle, sDebugMenu_ListTemplate_Battle_2);
            }
            else
            {
                Debug_ShowMenu(DebugTask_HandleMenuInput_Battle, gMultiuseListMenuTemplate);
            }
            break;
        case 1: // AI Flags
            if (idx == sDebugMenu_ListTemplate_Battle_1.totalItems - 1)
            {
                sDebugBattleData->submenu++;
                Debug_DestroyMenu(taskId);
                Debug_ShowMenu(DebugTask_HandleMenuInput_Battle, sDebugMenu_ListTemplate_Battle_2);
            }
            else
            {
                sDebugBattleData->aiFlags[idx] = !sDebugBattleData->aiFlags[idx];
                Debug_RedrawListMenu(taskId);
            }

            break;
        case 2: // Terrain
            sDebugBattleData->submenu++;
            sDebugBattleData->battleTerrain = idx;
            Debug_DestroyMenu(taskId);
            Debug_ShowMenu(DebugTask_HandleMenuInput_Battle, gMultiuseListMenuTemplate);
            break;
        case 3: // Enemy pokemon
            if (idx == 6)
                Debug_InitializeBattle(taskId);
            break;
        }
    }
    else if (JOY_NEW(B_BUTTON))
    {
        switch (sDebugBattleData->submenu)
        {
        case 0: // Return to Main menu
            PlaySE(SE_SELECT);
            Debug_DestroyMenu(taskId);
            Debug_ReShowMainMenu();
            break;
        case 2: // Skip AI Flag selection if wild battle
            if (sDebugBattleData->battleType == DEBUG_BATTLE_0_MENU_ITEM_WILD
             || sDebugBattleData->battleType == DEBUG_BATTLE_0_MENU_ITEM_WILD_DOUBLE)
            {
                sDebugBattleData->submenu = 0;
            }
            else
                sDebugBattleData->submenu--;
            DebugTask_HandleBattleMenuReDraw(taskId);
            break;
        default:
            sDebugBattleData->submenu--;
            DebugTask_HandleBattleMenuReDraw(taskId);
            break;
        }
    }
}

static void Debug_InitializeBattle(u8 taskId)
{
    u32 i;
    gBattleTypeFlags = 0;

    // Set main battle flags
    switch (sDebugBattleData->battleType)
    {
    case DEBUG_BATTLE_0_MENU_ITEM_WILD:
        break;
    case DEBUG_BATTLE_0_MENU_ITEM_SINGLE:
        gBattleTypeFlags = (BATTLE_TYPE_TRAINER);
        break;
    case DEBUG_BATTLE_0_MENU_ITEM_DOUBLE:
        gBattleTypeFlags = (BATTLE_TYPE_DOUBLE | BATTLE_TYPE_TWO_OPPONENTS | BATTLE_TYPE_TRAINER);
        break;
    case DEBUG_BATTLE_0_MENU_ITEM_MULTI:
        gBattleTypeFlags = (BATTLE_TYPE_DOUBLE | BATTLE_TYPE_TWO_OPPONENTS | BATTLE_TYPE_TRAINER | BATTLE_TYPE_INGAME_PARTNER);
        break;
    }

    // Set terrain
    gBattleTerrain = sDebugBattleData->battleTerrain;

    // Populate enemy party
    for (i = 0; i < PARTY_SIZE; i++)
    {
        ZeroMonData(&gEnemyParty[i]);
        if (GetMonData(&gPlayerParty[i], MON_DATA_SANITY_HAS_SPECIES, NULL))  /* MON_DATA_ACCESS */
            gEnemyParty[i] = gPlayerParty[i];
    }

    // Set AI flags
    for (i = 0; i < ARRAY_COUNT(sDebugBattleData->aiFlags); i++)
    {
        if (sDebugBattleData->aiFlags[i])
            gDebugAIFlags |= (1 << i);
    }

    gIsDebugBattle = TRUE;

#ifdef ROGUE_EXPANSION
    BattleSetup_StartTrainerBattle_Debug();
#else
    AGB_ASSERT(FALSE); // todo
#endif

    Debug_DestroyMenu_Full(taskId);
}


static void DebugTask_HandleMenuInput_Fill(u8 taskId)
{
    void (*func)(u8);
    u32 input = ListMenu_ProcessInput(gTasks[taskId].tMenuTaskId);

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        if (input < ARRAY_COUNT(sDebugMenu_Actions_Fill) && (func = sDebugMenu_Actions_Fill[input]) != NULL)
            func(taskId);
    }
    else if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        Debug_DestroyMenu(taskId);
        Debug_ReShowMainMenu();
    }
}

static void DebugTask_HandleMenuInput_Sound(u8 taskId)
{
    void (*func)(u8);
    u32 input = ListMenu_ProcessInput(gTasks[taskId].tMenuTaskId);

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        if (input < ARRAY_COUNT(sDebugMenu_Actions_Sound) && (func = sDebugMenu_Actions_Sound[input]) != NULL)
            func(taskId);
    }
    else if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        Debug_DestroyMenu(taskId);
        Debug_ReShowMainMenu();
    }
}

// *******************************
// Open sub-menus
// Kleen | Reuse the grid window, list allocations and task. The spare words
// survive transitions between tabs, but disappear when leaving debug.
// Words 14 and 15 remain reserved for SetTaskFuncWithFollowupFunc.
#define tField        data[5]
#define tIcon         data[6]
#define tParentValue  data[7]
#define tRepeat       data[8]
#define tTab          data[9]
#define tRow(tab)     data[10 + (tab)]
#define tIconPal      data[13]

enum { TOOL_GIVE, TOOL_ROGUE, TOOL_FLAGS, TOOL_COUNT };

static const struct
{
    const u8 *title;
    u8 grid;
    const struct ListMenuTemplate *list;
    void (*const *actions)(u8);
} sFieldTools[] =
{
    [TOOL_GIVE] = {sDebugText_Give, DEBUG_MENU_ITEM_GIVE, &sDebugMenu_ListTemplate_Give, sDebugMenu_Actions_Give},
    [TOOL_ROGUE] = {sDebugText_RogueUtilities, DEBUG_MENU_ITEM_ROGUE_UTILITIES, &sDebugMenu_ListTemplate_RogueUtilities, sDebugMenu_Actions_RogueUtilities},
    [TOOL_FLAGS] = {sDebugText_FlagsVars, DEBUG_MENU_ITEM_FLAGVAR, &sDebugMenu_ListTemplate_FlagsVars, sDebugMenu_Actions_Flags},
};

static const u8 *const sGiveHints[] = {
    COMPOUND_STRING("Item ID and quantity"), COMPOUND_STRING("Missing TMs and HMs"),
    COMPOUND_STRING("Species and level"), COMPOUND_STRING("Stats, ability and moves"),
    COMPOUND_STRING("Wallet"), COMPOUND_STRING("Coin Case"), COMPOUND_STRING("Frontier")
};
static const u8 *const sRogueHints[] = {
    COMPOUND_STRING("Run settings"), COMPOUND_STRING("Progress and rewards"),
    COMPOUND_STRING("Advance one stage"),
    COMPOUND_STRING("Stock the Bag"), COMPOUND_STRING("Field weather"),
    COMPOUND_STRING("Player appearance"), COMPOUND_STRING("Randomize party")
};
STATIC_ASSERT(ARRAY_COUNT(sGiveHints) == DEBUG_GIVE_MENU_ITEM_DAYCARE_EGG, GiveHintsMatch);
STATIC_ASSERT(ARRAY_COUNT(sRogueHints) == ARRAY_COUNT(sDebugMenu_Items_RogueUtilities), RogueHintsMatch);
STATIC_ASSERT(ARRAY_COUNT(sDebugMenu_Items_FlagsVars) == 16, FlagGridSize);

static const u8 sToolsFooter[] = _("{L_BUTTON}{R_BUTTON} Tabs    {A_BUTTON} Choose    {B_BUTTON} Back");
static const u8 sFieldOn[] = _("On");
static const u8 sFieldOff[] = _("Off");
static const u8 sFieldDisabled[] = _("N/A");
static const u8 sFieldHubOnly[] = _("Solo hub only");
static const u8 sFieldOpen[] = _("{RIGHT_ARROW}");
static const u8 sFieldNormal[] = {1, 2, 3};
static const u8 sFieldSelected[] = {2, 1, 2};
static const u8 sFieldHint[] = {1, 8, 9};
static const u8 sFieldEnabled[] = {1, 6, 7};
static const u8 sFieldBlocked[] = {1, 4, 5};

static void Debug_DrawToolRow(u8 taskId, u8 row, bool8 clear)
{
    struct Task *task = &gTasks[taskId];
    u8 win = task->tWindowId;
    u8 tab = task->tTab;
    bool8 selected = task->tRow(tab) == row;
    const u8 *label = sFieldTools[tab].list->items[row].name;
    const u8 *detail, *color = sFieldHint;
    u8 x = row >= 8 ? 113 : 0;
    u8 y = 16 + (row & 7) * 14;
    u8 width = tab == TOOL_FLAGS ? 111 : 224;
    if (tab == TOOL_FLAGS)
    {
        u8 state = Debug_CheckToggleFlags(row);
        if (state == 0xFF)
            detail = row < DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_POKEDEX ? sFieldOpen : sFieldDisabled;
        else
        {
            detail = state ? sFieldOn : sFieldOff;
            color = state ? sFieldEnabled : sFieldBlocked;
        }
    }
    else if (tab == TOOL_ROGUE)
    {
        detail = sRogueHints[row];
        if (row == DEBUG_ROGUE_UTIL_MENU_QUESTS && !RogueQuest_CanManage())
            detail = sFieldHubOnly;
        if (row == DEBUG_ROGUE_UTIL_MENU_NEXT_DIFFICULTY
            && (!Rogue_IsRunActive() || Rogue_GetCurrentDifficulty() >= ROGUE_MAX_BOSS_COUNT - 1))
            detail = sFieldDisabled;
    }
    else
        detail = sGiveHints[row];

    if (clear || selected)
        FillWindowPixelRect(win, PIXEL_FILL(selected ? 2 : 1), x, y, width, 14);
    AddTextPrinterParameterized3(win, FONT_SHORT, x + 3, y, selected ? sFieldSelected : sFieldNormal,
                                 TEXT_SKIP_DRAW, label);
    AddTextPrinterParameterized3(win, FONT_SMALL, x + width - 3 - GetStringWidth(FONT_SMALL, detail, 0), y + 1,
                                 selected ? sFieldSelected : color, TEXT_SKIP_DRAW, detail);
}

static void Debug_ToolInput(u8 taskId);

static void Debug_OpenTool(u8 taskId, u8 tab)
{
    struct Task *task = &gTasks[taskId];
    u8 win = task->tWindowId;
    task->tTab = tab;
    task->tRepeat = 0;
    sGridCursor = sFieldTools[tab].grid;
    task->func = Debug_ToolInput;
    FillWindowPixelBuffer(win, PIXEL_FILL(1));
    for (u8 i = 0; i < TOOL_COUNT; i++)
    {
        u8 x = i * 75;
        const u8 *title = sFieldTools[i].title;
        if (i == tab)
            FillWindowPixelRect(win, PIXEL_FILL(2), x, 0, 74, 15);
        AddTextPrinterParameterized3(win, FONT_SHORT, x + (74 - GetStringWidth(FONT_SHORT, title, 0)) / 2, 0,
                                     i == tab ? sFieldSelected : sFieldNormal, TEXT_SKIP_DRAW, title);
    }
    FillWindowPixelRect(win, PIXEL_FILL(3), 0, 15, 224, 1);
    if (tab == TOOL_FLAGS)
        FillWindowPixelRect(win, PIXEL_FILL(3), 111, 16, 1, 112);
    for (u8 i = 0; i < sFieldTools[tab].list->totalItems; i++)
        Debug_DrawToolRow(taskId, i, FALSE);
    FillWindowPixelRect(win, PIXEL_FILL(3), 0, 128, 224, 1);
    AddTextPrinterParameterized3(win, FONT_SMALL, 4, 130, sFieldNormal, TEXT_SKIP_DRAW, sToolsFooter);
    CopyWindowToVram(win, COPYWIN_GFX);
}

static u8 Debug_MoveTool(u8 tab, u8 row, s32 delta, bool8 sideways)
{
    u8 size = tab == TOOL_FLAGS ? 8 : sFieldTools[tab].list->totalItems;
    if (sideways && tab == TOOL_FLAGS)
        return row ^ 8;
    return (row & 8) + ((row & 7) + size - delta) % size;
}

static void Debug_ToolInput(u8 taskId)
{
    struct Task *task = &gTasks[taskId];
    u8 tab = task->tTab;
    u8 row = task->tRow(tab);
    s32 delta = DebugScrollStep(&task->tRepeat, gMain.newKeys, gMain.heldKeys, 8, 1);
    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        SetTaskFuncWithFollowupFunc(taskId, Debug_WaitForRelease, DebugTask_HandleMenuInput_Main);
        Debug_DrawGrid(task->tWindowId);
        return;
    }
    // L=A also sets A in gMain.newKeys. A shoulder press here must
    // never execute the highlighted action (e.g. Clear Dex).
    if (JOY_NEW(L_BUTTON | R_BUTTON))
    {
        if (JOY_NEW(L_BUTTON | R_BUTTON) != (L_BUTTON | R_BUTTON))
        {
            PlaySE(SE_SELECT);
            Debug_OpenTool(taskId, (tab + (JOY_NEW(L_BUTTON) ? TOOL_COUNT - 1 : 1)) % TOOL_COUNT);
        }
        return;
    }
    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        sFieldTools[tab].actions[row](taskId);
        // Scripts, menus and fades can destroy or repurpose the task.
        if (task->isActive && task->func == Debug_ToolInput && tab == TOOL_FLAGS)
        {
            Debug_DrawToolRow(taskId, row, TRUE);
            CopyWindowToVram(task->tWindowId, COPYWIN_GFX);
        }
        return;
    }
    if (JOY_NEW(DPAD_LEFT | DPAD_RIGHT) == (DPAD_LEFT | DPAD_RIGHT))
        return;
    if (tab != TOOL_FLAGS && JOY_NEW(DPAD_LEFT | DPAD_RIGHT))
    {
        PlaySE(SE_SELECT);
        Debug_OpenTool(taskId, (tab + (JOY_NEW(DPAD_LEFT) ? TOOL_COUNT - 1 : 1)) % TOOL_COUNT);
        return;
    }
    if (delta || JOY_NEW(DPAD_LEFT | DPAD_RIGHT))
    {
        u8 next = Debug_MoveTool(tab, row, delta, JOY_NEW(DPAD_LEFT | DPAD_RIGHT) != 0);
        PlaySE(SE_SELECT);
        task->tRow(tab) = next;
        Debug_DrawToolRow(taskId, row, TRUE);
        Debug_DrawToolRow(taskId, next, TRUE);
        for (u8 i = 0; i < 2; i++)
        {
            u8 y = 16 + ((i ? next : row) & 7) * 14;
            CopyWindowRectToVram(task->tWindowId, COPYWIN_GFX, 0, y / 8, 28, (y + 21) / 8 - y / 8);
        }
    }
}

static void DebugAction_OpenUtilitiesMenu(u8 taskId)
{
    Debug_DestroyMenu(taskId);
    Debug_ShowMenu(DebugTask_HandleMenuInput_Utilities, sDebugMenu_ListTemplate_Utilities);
}

static void DebugAction_OpenRogueUtilitiesMenu(u8 taskId)
{
    Debug_OpenTool(taskId, TOOL_ROGUE);
}

static void DebugAction_OpenPartyBoxesMenu(u8 taskId)
{
    Debug_DestroyMenu(taskId);
    Debug_ShowMenu(DebugTask_HandleMenuInput_PartyBoxes, sDebugMenu_ListTemplate_PartyBoxes);
}

static void DebugAction_OpenScriptsMenu(u8 taskId)
{
    Debug_DestroyMenu(taskId);
    Debug_ShowMenu(DebugTask_HandleMenuInput_Scripts, sDebugMenu_ListTemplate_Scripts);
}

static void DebugAction_OpenFlagsVarsMenu(u8 taskId)
{
    Debug_OpenTool(taskId, TOOL_FLAGS);
}


static void DebugAction_OpenGiveMenu(u8 taskId)
{
    Debug_OpenTool(taskId, TOOL_GIVE);
}

static void DebugAction_OpenFillMenu(u8 taskId)
{
    Debug_DestroyMenu(taskId);
    Debug_ShowMenu(DebugTask_HandleMenuInput_Fill, sDebugMenu_ListTemplate_Fill);
}

static void DebugAction_OpenSoundMenu(u8 taskId)
{
    Debug_DestroyMenu(taskId);
    Debug_ShowMenu(DebugTask_HandleMenuInput_Sound, sDebugMenu_ListTemplate_Sound);
}

// *******************************
// Actions Utilities

static void DebugAction_Util_Fly(u8 taskId)
{
    Debug_DestroyMenu_Full(taskId);
    SetMainCallback2(CB2_OpenFlyMap);
}

// The same place selection and repeat curve as Give, Flags and Vars.
// Only expose decimal places that exist in the current picker's range.
static u8 Debug_PickerDigits(u16 maxValue)
{
    u8 digits = 1;
    while (maxValue >= 10)
    {
        maxValue /= 10;
        ++digits;
    }
    return digits;
}

static bool8 Debug_AdjustPicker(struct Task *task, s32 low, s32 high)
{
    u8 digit = task->tDigit;
    s32 old = task->tInput;
    s32 delta = DebugScrollStep(&task->tRepeat, gMain.newKeys, gMain.heldKeys,
                                high - low, sPowersOfTen[digit]);
    // A horizontal press selects a place once. Only vertical input
    // repeats, and switching places clears the old acceleration.
    task->tDigit = DebugMoveDigit(digit, Debug_PickerDigits(high), gMain.newKeys);
    task->tInput = min(high, max(low, old + delta));
    return digit != task->tDigit || old != task->tInput;
}

static void Debug_ResetPicker(struct Task *task, u16 value)
{
    task->tInput = value;
    task->tDigit = 0;
    task->tRepeat = 0;
}

#define tMapGroup  data[5]
#define tMapNum    data[6]
#define LAST_MAP_GROUP (MAP_GROUPS_COUNT - 1)

// Warp numbers are zero-based. After the last real entry offer the
// existing map-centre fallback explicitly, including on maps with no warps.
static u8 Debug_WarpLimit(struct Task *task)
{
    const struct MapHeader *map = Overworld_GetMapHeaderByGroupAndId(task->tMapGroup, task->tMapNum);
    return map->events ? min(127, map->events->warpCount) : 0;
}

static void Debug_DrawWarpPicker(struct Task *task)
{
    const u8 *label;
    u16 limit;
    u8 digits;
    bool8 group = task->func == DebugAction_Util_Warp_SelectMapGroup;
    StringCopy(gStringVar3, gText_DigitIndicator[task->tDigit]);
    if (task->func == DebugAction_Util_Warp_SelectWarp)
    {
        limit = Debug_WarpLimit(task);
        if (task->tInput == limit)
            StringCopy(gStringVar1, COMPOUND_STRING("Map center"));
        else
            ConvertIntToDecimalStringN(gStringVar1, task->tInput, STR_CONV_MODE_LEADING_ZEROS, Debug_PickerDigits(limit));
        label = sDebugText_Util_WarpToMap_SelectWarp;
    }
    else
    {
        limit = group ? LAST_MAP_GROUP : MAP_GROUP_COUNT[task->tMapGroup] - 1;
        digits = Debug_PickerDigits(limit);
        ConvertIntToDecimalStringN(gStringVar1, task->tInput, STR_CONV_MODE_LEADING_ZEROS, digits);
        ConvertIntToDecimalStringN(gStringVar2, limit, STR_CONV_MODE_LEADING_ZEROS, digits);
        StringExpandPlaceholders(gStringVar4, sDebugText_Util_WarpToMap_SelMax);
        StringCopy(gStringVar1, gStringVar4);
        if (!group)
            GetMapName(gStringVar2, Overworld_GetMapHeaderByGroupAndId(task->tMapGroup, task->tInput)->regionMapSectionId, 0);
        label = group ? sDebugText_Util_WarpToMap_SelectMapGroup : sDebugText_Util_WarpToMap_SelectMap;
    }
    FillWindowPixelBuffer(task->tSubWindowId, PIXEL_FILL(1));
    StringExpandPlaceholders(gStringVar4, label);
    AddTextPrinterParameterized(task->tSubWindowId, DEBUG_MENU_FONT, gStringVar4, 1, 1, 0, NULL);
}

static void Debug_WarpStep(struct Task *task, TaskFunc next, u16 value)
{
    task->func = next;
    Debug_ResetPicker(task, value);
    Debug_DrawWarpPicker(task);
}

static void DebugAction_Util_Warp_Warp(u8 taskId)
{
    struct Task *task = &gTasks[taskId];
    if (Debug_OpenPicker(taskId, &sDebugMenuWindowTemplateExtra) == WINDOW_NONE)
        return;

    task->tMapGroup = 0;
    task->tMapNum = 0;
    Debug_WarpStep(task, DebugAction_Util_Warp_SelectMapGroup, 0);
    CopyWindowToVram(task->tSubWindowId, COPYWIN_FULL);
}

static void DebugAction_Util_Warp_SelectMapGroup(u8 taskId)
{
    struct Task *task = &gTasks[taskId];
    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        Debug_ClosePicker(taskId);
    }
    else if (JOY_NEW(A_BUTTON))
    {
        if (!MAP_GROUP_COUNT[task->tInput])
        {
            PlaySE(SE_FAILURE);
            return;
        }
        task->tMapGroup = task->tInput;
        Debug_WarpStep(task, DebugAction_Util_Warp_SelectMap, 0);
    }
    else if (Debug_AdjustPicker(task, 0, LAST_MAP_GROUP))
    {
        PlaySE(SE_SELECT);
        Debug_DrawWarpPicker(task);
    }
}

static void DebugAction_Util_Warp_SelectMap(u8 taskId)
{
    struct Task *task = &gTasks[taskId];
    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        Debug_WarpStep(task, DebugAction_Util_Warp_SelectMapGroup, task->tMapGroup);
    }
    else if (JOY_NEW(A_BUTTON))
    {
        task->tMapNum = task->tInput;
        Debug_WarpStep(task, DebugAction_Util_Warp_SelectWarp, 0);
    }
    else if (Debug_AdjustPicker(task, 0, MAP_GROUP_COUNT[task->tMapGroup] - 1))
    {
        PlaySE(SE_SELECT);
        Debug_DrawWarpPicker(task);
    }
}

static void DebugAction_Util_Warp_SelectWarp(u8 taskId)
{
    struct Task *task = &gTasks[taskId];
    u8 limit = Debug_WarpLimit(task);
    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        Debug_WarpStep(task, DebugAction_Util_Warp_SelectMap, task->tMapNum);
    }
    else if (JOY_NEW(A_BUTTON))
    {
        SetWarpDestinationToMapWarp(task->tMapGroup, task->tMapNum, task->tInput == limit ? -1 : task->tInput);
        DoWarp();
        ResetInitialPlayerAvatarState();
        Debug_DestroyMenu_Full(taskId);
        ScriptContext_Enable();
    }
    else if (Debug_AdjustPicker(task, 0, limit))
    {
        PlaySE(SE_SELECT);
        Debug_DrawWarpPicker(task);
    }
}

#undef tMapGroup
#undef tMapNum

static void ShowSaveSize(u32 used, u32 capacity)
{
    ConvertIntToDecimalStringN(gStringVar1, used, STR_CONV_MODE_LEFT_ALIGN, 6);
    ConvertIntToDecimalStringN(gStringVar2, capacity, STR_CONV_MODE_LEFT_ALIGN, 6);
    ConvertIntToDecimalStringN(gStringVar3, capacity - used, STR_CONV_MODE_LEFT_ALIGN, 6);
}

void CheckSaveBlockPlayerSize(struct ScriptContext *ctx)  /* FOUR_SAVE_BLOCKS */
{
    ShowSaveSize(sizeof(struct SaveBlockPlayer), SAVE_PLAYER_BYTES);
}

void CheckSaveBlockWorldSize(struct ScriptContext *ctx)  /* FOUR_SAVE_BLOCKS */
{
    ShowSaveSize(sizeof(struct SaveBlockWorld), SAVE_WORLD_BYTES);
}

void CheckSaveBlockPcSize(struct ScriptContext *ctx)  /* FOUR_SAVE_BLOCKS */
{
    ShowSaveSize(sizeof(struct SaveBlockPc), SAVE_PC_BYTES);
}

void CheckSaveBlockRogueSize(struct ScriptContext *ctx)  /* FOUR_SAVE_BLOCKS */
{
    ShowSaveSize(sizeof(struct SaveBlockRogue), SAVE_ROGUE_BYTES);
}

static void DebugAction_Util_CheckSaveBlock(u8 taskId)
{
    Debug_DestroyMenu_Full_Script(taskId, Debug_CheckSaveBlock);
}

enum RoundMode
{
    ROUND_CEILING,
    ROUND_NEAREST,
    ROUND_FLOOR,
};

static u8 *ConvertQ22_10ToDecimalString(u8 *string, u32 q22_10, u32 decimalDigits, enum RoundMode roundMode)
{
    string = ConvertIntToDecimalStringN(string, q22_10 >> 10, STR_CONV_MODE_LEFT_ALIGN, 10);

    if (decimalDigits == 0)
        return string;

    *string++ = CHAR_PERIOD;

    q22_10 &= (1 << 10) - 1;
    while (decimalDigits-- > 1)
    {
        q22_10 *= 10;
        *string++ = CHAR_0 + (q22_10 >> 10);
        q22_10 &= (1 << 10) - 1;
    }

    q22_10 *= 10;
    switch (roundMode)
    {
    case ROUND_CEILING: q22_10 += (1 << 10) - 1; break;
    case ROUND_NEAREST: q22_10 += 1 << (10 - 1); break;
    case ROUND_FLOOR:                            break;
    }
    *string++ = CHAR_0 + (q22_10 >> 10);

    *string++ = EOS;

    return string;
}

void CheckROMSize(struct ScriptContext *ctx)
{
    extern u8 __rom_end[];
    u32 currROMSizeB = __rom_end - (const u8 *)ROM_START;
    u32 currROMSizeKB = (currROMSizeB + 1023) / 1024;
    u32 currROMFreeKB = ((const u8 *)ROM_END - __rom_end) / 1024;
    ConvertQ22_10ToDecimalString(gStringVar1, currROMSizeKB, 2, ROUND_CEILING);
    ConvertQ22_10ToDecimalString(gStringVar2, currROMFreeKB, 2, ROUND_FLOOR);
}

static void DebugAction_Util_CheckROMSpace(u8 taskId)
{
    Debug_DestroyMenu_Full(taskId);
    LockPlayerFieldControls();
    ScriptContext_SetupScript(Debug_CheckROMSpace);
}

static const u8 sWeatherNames[22][24] = {
    [WEATHER_NONE]               = _("NONE"),
    [WEATHER_SUNNY_CLOUDS]       = _("SUNNY CLOUDS"),
    [WEATHER_SUNNY]              = _("SUNNY"),
    [WEATHER_RAIN]               = _("RAIN"),
    [WEATHER_SNOW]               = _("SNOW"),
    [WEATHER_RAIN_THUNDERSTORM]  = _("RAIN THUNDERSTORM"),
    [WEATHER_FOG_HORIZONTAL]     = _("FOG HORIZONTAL"),
    [WEATHER_VOLCANIC_ASH]       = _("VOLCANIC ASH"),
    [WEATHER_SANDSTORM]          = _("SANDSTORM"),
    [WEATHER_FOG_DIAGONAL]       = _("FOG DIAGONAL"),
    [WEATHER_UNDERWATER]         = _("UNDERWATER"),
    [WEATHER_SHADE]              = _("SHADE"),
    [WEATHER_DROUGHT]            = _("DROUGHT"),
    [WEATHER_DOWNPOUR]           = _("DOWNPOUR"),
    [WEATHER_UNDERWATER_BUBBLES] = _("UNDERWATER BUBBLES"),
    [WEATHER_LEAVES]             = _("LEAVES"),
    [WEATHER_ROUTE119_CYCLE]     = _("ROUTE119 CYCLE"),
    [WEATHER_ROUTE123_CYCLE]     = _("ROUTE123 CYCLE"),
};

// The scripted abnormal weather and the unassigned IDs cannot be set
// here. Keep the real IDs visible and step over those gaps in both directions.
static u8 Debug_WeatherChoice(u8 previous, u8 next)
{
    if (next == WEATHER_ABNORMAL)
        return next > previous ? WEATHER_LEAVES : WEATHER_UNDERWATER_BUBBLES;
    if (next > WEATHER_LEAVES && next < WEATHER_ROUTE119_CYCLE)
        return next > previous ? WEATHER_ROUTE119_CYCLE : WEATHER_LEAVES;
    return next;
}

static void DebugAction_Util_Weather(u8 taskId)
{
    u8 windowId;

    windowId = Debug_OpenPicker(taskId, &sDebugMenuWindowTemplateWeather);
    if (windowId == WINDOW_NONE)
        return;

    CopyWindowToVram(windowId, COPYWIN_FULL);

    // The first weather entry is NONE (00).
    StringCopy(gStringVar2, gText_DigitIndicator[0]);
    ConvertIntToDecimalStringN(gStringVar3, WEATHER_NONE, STR_CONV_MODE_LEADING_ZEROS, 2);
    StringCopyPadded(gStringVar1, sWeatherNames[0], CHAR_SPACE, 30);
    StringExpandPlaceholders(gStringVar4, sDebugText_Util_Weather_ID);
    AddTextPrinterParameterized(windowId, DEBUG_MENU_FONT, gStringVar4, 1, 1, 0, NULL);

    gTasks[taskId].func = DebugAction_Util_Weather_SelectId;
    Debug_ResetPicker(&gTasks[taskId], WEATHER_NONE);
}

static void DebugAction_Util_Weather_SelectId(u8 taskId)
{
    struct Task *task = &gTasks[taskId];
    u8 previous = task->tInput;
    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        Debug_ClosePicker(taskId);
    }
    else if (JOY_NEW(A_BUTTON))
    {
        SetWeather(task->tInput);
    }
    else if (Debug_AdjustPicker(task, WEATHER_NONE, WEATHER_ROUTE123_CYCLE))
    {
        task->tInput = Debug_WeatherChoice(previous, task->tInput);
        PlaySE(SE_SELECT);
        StringCopy(gStringVar2, gText_DigitIndicator[task->tDigit]);
        ConvertIntToDecimalStringN(gStringVar3, task->tInput, STR_CONV_MODE_LEADING_ZEROS, 2);
        StringCopyPadded(gStringVar1, sWeatherNames[task->tInput], CHAR_SPACE, 30);
        StringExpandPlaceholders(gStringVar4, sDebugText_Util_Weather_ID);
        AddTextPrinterParameterized(task->tSubWindowId, DEBUG_MENU_FONT, gStringVar4, 1, 1, 0, NULL);
    }
}

static void DebugAction_Util_WatchCredits(u8 taskId)
{
    Debug_DestroyMenu_Full(taskId);
    Rogue_DebugFillPartySnapshots();
    SetMainCallback2(CB2_StartCreditsSequence);
}

static void DebugAction_Util_Player_Name(u8 taskId)
{
    // The naming screen resets field tasks. Free the debug-owned list
    // and both heap blocks while their task IDs are still valid.
    Debug_DestroyMenu_Full(taskId);
    DoNamingScreen(NAMING_SCREEN_PLAYER, gSaveBlockPlayerPtr->playerName, gSaveBlockPlayerPtr->playerGender, 0, 0, CB2_ReturnToFieldContinueScript);  /* TRAINER_NAME_STORAGE FOUR_SAVE_BLOCKS */
}

static void DebugAction_Util_Player_Gender(u8 taskId)
{
    if (gSaveBlockPlayerPtr->playerGender == MALE)
        gSaveBlockPlayerPtr->playerGender = FEMALE;
    else
        gSaveBlockPlayerPtr->playerGender = MALE;
    Debug_DestroyMenu_Full(taskId);
    ScriptContext_Enable();
}

static void DebugAction_Util_Player_Id(u8 taskId)
{
    u32 trainerId = ((Random() << 16) | Random());
    SetTrainerId(trainerId, gSaveBlockPlayerPtr->playerTrainerId);
    Debug_DestroyMenu_Full(taskId);
    ScriptContext_Enable();
}

static void DebugAction_Util_CheatStart(u8 taskId)
{
    if (!FlagGet(FLAG_SYS_CLOCK_SET))
        RtcInitLocalTimeOffset(0, 0);

    InitTimeBasedEvents();
    Debug_DestroyMenu_Full_Script(taskId, Debug_CheatStart);
}

static void DebugAction_Util_ExpansionVersion(u8 taskId)
{
    Debug_DestroyMenu_Full(taskId);
    LockPlayerFieldControls();
    ScriptContext_SetupScript(Debug_ShowExpansionVersion);
}

// Kleen | Reuse the Rogue Utils task and its 28 x 18 window. Keep the
// three tool cursors untouched. In particular, changing the sort order
// must never change which quest the next action will affect.
#define tQuestIndex  data[3]
#define tQuestAZ     data[4]
#define tQuestAction data[5]
#define tQuestAll    data[6]
#define tQuestState  data[7]

enum { QUEST_LIST, QUEST_ACTIONS, QUEST_CONFIRM, QUEST_RESULT };
#define QUEST_ROWS 7

static const u8 sQuestLocked[] = _("Locked");
static const u8 sQuestHidden[] = _("Hidden");
static const u8 sQuestUnclaimed[] = _("Unclaimed");
static const u8 sQuestClaimed[] = _("Claimed");
static const u8 sQuestOpen[] = _("Open");
static const u8 sQuestListKeys[] = _("{DPAD_UPDOWN} Scroll   {DPAD_LEFTRIGHT} Page   {A_BUTTON} Edit   {B_BUTTON} Back");
static const u8 sQuestActionKeys[] = _("{DPAD_UPDOWN} Choose    {A_BUTTON} Review    {B_BUTTON} Back");
static const u8 sQuestConfirmKeys[] = _("{START_BUTTON} Confirm    {B_BUTTON} Cancel");
static const u8 sQuestResultKeys[] = _("{A_BUTTON} Actions    {B_BUTTON} Quest list");

static const u8 *const sQuestActions[] = {
    [QUEST_DEBUG_LOCK] = COMPOUND_STRING("Lock"),
    [QUEST_DEBUG_UNLOCK] = COMPOUND_STRING("Unlock"),
    [QUEST_DEBUG_FINISH] = COMPOUND_STRING("Finish"),
    [QUEST_DEBUG_REWARD] = COMPOUND_STRING("Claim rewards"),
};
static const u8 *const sQuestHints[] = {
    [QUEST_DEBUG_LOCK] = COMPOUND_STRING("Hide and keep progress"),
    [QUEST_DEBUG_UNLOCK] = COMPOUND_STRING("Keep existing progress"),
    [QUEST_DEBUG_FINISH] = COMPOUND_STRING("Complete at top tier. Claim separately."),
    [QUEST_DEBUG_REWARD] = COMPOUND_STRING("Collect pending rewards once"),
};

static u16 Debug_QuestId(u16 index, bool8 az)
{
    return az ? RogueQuest_GetOrderedQuest(index, TRUE) : index;
}

// The generated index includes dormant masteries kept for save
// compatibility. Skip those in both directions, including on page jumps.
// Store only a cursor, never a second list of quest IDs in field RAM.
static u16 Debug_StepQuest(u16 index, bool8 az, s32 delta)
{
    s32 step = delta > 0 ? 1 : -1;
    while (delta)
    {
        u16 start = index;
        do
        {
            if (index == 0 && step < 0)
                index = QUEST_ID_COUNT - 1;
            else
            {
                index += step;
                if (index == QUEST_ID_COUNT)
                    index = 0;
            }
        } while (index != start && !RogueQuest_DebugAvailable(Debug_QuestId(index, az)));
        delta -= step;
    }
    return index;
}

static void Debug_QuestText(u8 win, u8 x, u8 y, const u8 *colors, const u8 *text)
{
    AddTextPrinterParameterized3(win, FONT_SMALL, x, y, colors, TEXT_SKIP_DRAW, text);
}

static void Debug_QuestRow(u8 win, u8 y, u16 id, bool8 selected)
{
    const u8 *status, *color = sFieldHint;
    u8 num[6];
    // Masteries can earn progress before their category opens. Until
    // it does, they need Unlock before the board can pay those rewards.
    if (!RogueQuest_IsQuestVisible(id))
    {
        status = RogueQuest_IsQuestUnlocked(id) ? sQuestHidden : sQuestLocked;
        color = sFieldBlocked;
    }
    else if (RogueQuest_GetStateFlag(id, QUEST_STATE_PENDING_REWARDS))
    {
        status = sQuestUnclaimed;
        color = sFieldEnabled;
    }
    else if (RogueQuest_GetStateFlag(id, QUEST_STATE_HAS_COMPLETE))
        status = sQuestClaimed;
    else
        status = sQuestOpen;

    ConvertIntToDecimalStringN(num, id, STR_CONV_MODE_LEADING_ZEROS, QUEST_ID_COUNT > 1000 ? 4 : 3);
    Debug_QuestText(win, 3, y + 1, selected ? sFieldSelected : sFieldHint, num);
    AddTextPrinterParameterized3(win, FONT_NARROW, 30, y, selected ? sFieldSelected : sFieldNormal,
                                 TEXT_SKIP_DRAW, RogueQuest_GetTitle(id));
    Debug_QuestText(win, 221 - GetStringWidth(FONT_SMALL, status, 0), y + 1, selected ? sFieldSelected : color, status);
}

// Each 16px entry occupies exactly two complete rows of 4bpp tiles.
// On a one-step scroll, reuse four entries and print only the new edge
// and the two entries changing highlight. Copy towards the vacated edge
// so the source never gets overwritten. Sort and state changes pass zero
// to redraw everything, since order and reward labels may have changed.
static void Debug_DrawQuestRows(struct Task *task, s32 delta)
{
    u8 win = task->tWindowId;
    u32 stride = GetWindowAttribute(win, WINDOW_WIDTH) * 2 * TILE_SIZE_4BPP;
    u8 *tiles = (u8 *)GetWindowAttribute(win, WINDOW_TILE_DATA) + stride; // Skip the header.
    s32 mid = QUEST_ROWS / 2;
    s32 step = delta < 0 ? -1 : 1;
    s32 row = mid - step * mid;
    u16 index = Debug_StepQuest(task->tQuestIndex, task->tQuestAZ, row - mid);
    for (; row >= 0 && row < QUEST_ROWS; row += step)
    {
        s32 source = row + delta;
        u8 *dest = tiles + row * stride;
        if (delta && source >= 0 && source < QUEST_ROWS && source != mid && row != mid)
            CpuFastCopy(tiles + source * stride, dest, stride);
        else
        {
            CpuFastFill8(PIXEL_FILL(row == mid ? 2 : 1), dest, stride);
            Debug_QuestRow(win, 16 + 16 * row, Debug_QuestId(index, task->tQuestAZ), row == mid);
        }
        index = Debug_StepQuest(index, task->tQuestAZ, step);
    }
}

static void Debug_DrawQuests(struct Task *task, u16 changed, u16 failed)
{
    u8 win = task->tWindowId;
    u8 action = task->tQuestAction;
    bool8 all = task->tQuestAll;
    const u8 *keys;
    FillWindowPixelBuffer(win, PIXEL_FILL(1));
    FillWindowPixelRect(win, PIXEL_FILL(3), 0, 128, 224, 1);
    if (task->tQuestState == QUEST_LIST)
    {
        Debug_QuestText(win, 3, 0, sFieldHint, COMPOUND_STRING("Quests"));
        Debug_QuestText(win, 66, 0, sFieldNormal, task->tQuestAZ ? COMPOUND_STRING("{SELECT_BUTTON} Sort by ID") : COMPOUND_STRING("{SELECT_BUTTON} Sort A-Z"));
        Debug_QuestText(win, 156, 0, sFieldNormal, COMPOUND_STRING("{START_BUTTON} All"));
        FillWindowPixelRect(win, PIXEL_FILL(3), 0, 15, 224, 1);
        Debug_DrawQuestRows(task, 0);
        keys = sQuestListKeys;
    }
    else
    {
        if (all)
            Debug_QuestText(win, 5, 1, sFieldBlocked, COMPOUND_STRING("ALL QUESTS"));
        else
            Debug_QuestRow(win, 0, Debug_QuestId(task->tQuestIndex, task->tQuestAZ), FALSE);
        FillWindowPixelRect(win, PIXEL_FILL(3), 0, 16, 224, 1);
        if (task->tQuestState == QUEST_ACTIONS)
        {
            for (u8 i = 0; i < QUEST_DEBUG_COUNT; ++i)
            {
                u8 y = 24 + i * 18;
                if (action == i)
                    FillWindowPixelRect(win, PIXEL_FILL(2), 0, y, 224, 16);
                AddTextPrinterParameterized3(win, FONT_SHORT, 7, y, action == i ? sFieldSelected : sFieldNormal,
                                             TEXT_SKIP_DRAW, sQuestActions[i]);
            }
            Debug_QuestText(win, 5, 105, sFieldHint, sQuestHints[action]);
            keys = sQuestActionKeys;
        }
        else
        {
            AddTextPrinterParameterized3(win, FONT_NORMAL, 5, 28, sFieldNormal, TEXT_SKIP_DRAW, sQuestActions[action]);
            if (task->tQuestState == QUEST_CONFIRM)
            {
                Debug_QuestText(win, 5, 55, sFieldHint, sQuestHints[action]);
                Debug_QuestText(win, 5, 92, sFieldBlocked, all ? COMPOUND_STRING("Apply to ALL quests?") : COMPOUND_STRING("Apply to this quest?"));
                keys = sQuestConfirmKeys;
            }
            else
            {
                u8 num[6];
                Debug_QuestText(win, 5, 56, sFieldNormal, COMPOUND_STRING("Changed"));
                ConvertIntToDecimalStringN(num, changed, STR_CONV_MODE_LEFT_ALIGN, 5);
                Debug_QuestText(win, 80, 56, sFieldEnabled, num);
                if (failed)
                {
                    Debug_QuestText(win, 5, 76, sFieldNormal, COMPOUND_STRING("Blocked"));
                    ConvertIntToDecimalStringN(num, failed, STR_CONV_MODE_LEFT_ALIGN, 5);
                    Debug_QuestText(win, 80, 76, sFieldBlocked, num);
                    Debug_QuestText(win, 5, 101, sFieldHint, COMPOUND_STRING("Check unlocks and Bag or PC space."));
                }
                else if (!changed)
                    Debug_QuestText(win, 5, 101, sFieldHint, COMPOUND_STRING("Nothing to apply."));
                keys = sQuestResultKeys;
            }
        }
    }
    Debug_QuestText(win, 4, 130, sFieldNormal, keys);
    CopyWindowToVram(win, COPYWIN_GFX);
}

static void Debug_QuestInput(u8 taskId)
{
    struct Task *task = &gTasks[taskId];
    u16 id = Debug_QuestId(task->tQuestIndex, task->tQuestAZ);
    u16 changed = 0, failed = 0;
    s32 delta;

    // A held key must never approve a batch. Only a fresh START on
    // the separate review screen can write progress. B always wins.
    if (!RogueQuest_CanManage() || (JOY_NEW(B_BUTTON) && task->tQuestState == QUEST_LIST))
    {
        Debug_OpenTool(taskId, TOOL_ROGUE);
        return;
    }
    if (JOY_NEW(B_BUTTON))
        task->tQuestState = task->tQuestState == QUEST_CONFIRM ? QUEST_ACTIONS : QUEST_LIST;
    else if (JOY_NEW(L_BUTTON | R_BUTTON))
        return; // L=A should not select an action.
    else if (task->tQuestState == QUEST_LIST)
    {
        if (JOY_NEW(START_BUTTON | A_BUTTON))
        {
            task->tQuestAll = JOY_NEW(START_BUTTON) != 0;
            task->tQuestAction = task->tQuestAll || !RogueQuest_IsQuestVisible(id) ? QUEST_DEBUG_UNLOCK
                               : RogueQuest_GetStateFlag(id, QUEST_STATE_PENDING_REWARDS) ? QUEST_DEBUG_REWARD
                               : QUEST_DEBUG_FINISH;
            task->tQuestState = QUEST_ACTIONS;
        }
        else if (JOY_NEW(SELECT_BUTTON))
        {
            task->tQuestAZ ^= 1;
            task->tQuestIndex = id;
            if (task->tQuestAZ)
                for (u16 i = 0; i < QUEST_ID_COUNT; ++i)
                    if (Debug_QuestId(i, TRUE) == id)
                    {
                        task->tQuestIndex = i;
                        break;
                    }
        }
        else
        {
            delta = -DebugScrollStep(&task->tRepeat, gMain.newKeys, gMain.heldKeys, QUEST_ID_COUNT, 1);
            if (JOY_NEW(DPAD_LEFT | DPAD_RIGHT))
                delta = JOY_NEW(DPAD_LEFT) ? -QUEST_ROWS : QUEST_ROWS;
            if (!delta)
                return;
            task->tQuestIndex = Debug_StepQuest(task->tQuestIndex, task->tQuestAZ, delta);
            PlaySE(SE_SELECT);
            Debug_DrawQuestRows(task, delta);
            CopyWindowToVram(task->tWindowId, COPYWIN_GFX);
            return;
        }
    }
    else if (task->tQuestState == QUEST_ACTIONS)
    {
        if (JOY_NEW(A_BUTTON))
            task->tQuestState = QUEST_CONFIRM;
        else
        {
            delta = DebugScrollStep(&task->tRepeat, gMain.newKeys, gMain.heldKeys, QUEST_DEBUG_COUNT, 1);
            if (!delta)
                return;
            task->tQuestAction = (task->tQuestAction + QUEST_DEBUG_COUNT - delta) % QUEST_DEBUG_COUNT;
            PlaySE(SE_SELECT);
            Debug_DrawQuests(task, 0, 0);
            return;
        }
    }
    else if (task->tQuestState == QUEST_CONFIRM && JOY_NEW(START_BUTTON))
    {
        changed = RogueQuest_DebugApply(task->tQuestAll ? QUEST_ID_COUNT : id, task->tQuestAction, &failed);
        task->tQuestState = QUEST_RESULT;
    }
    else if (task->tQuestState == QUEST_RESULT && JOY_NEW(A_BUTTON))
    {
        if (task->tQuestAction == QUEST_DEBUG_FINISH)
            task->tQuestAction = QUEST_DEBUG_REWARD;
        task->tQuestState = QUEST_ACTIONS;
    }
    else
        return;

    task->tRepeat = 0;
    PlaySE(failed ? SE_FAILURE : SE_SELECT);
    Debug_DrawQuests(task, changed, failed);
}

static void DebugAction_RogueUtil_Quests(u8 taskId)
{
    struct Task *task = &gTasks[taskId];
    if (!RogueQuest_CanManage())
    {
        PlaySE(SE_FAILURE);
        return;
    }
    task->func = Debug_QuestInput;
    task->tQuestAZ = task->tQuestAll = task->tQuestState = task->tRepeat = 0;
    task->tQuestAction = QUEST_DEBUG_UNLOCK;
    task->tQuestIndex = Debug_StepQuest(QUEST_ID_COUNT - 1, FALSE, 1);
    Debug_DrawQuests(task, 0, 0);
}

#undef QUEST_ROWS
#undef tQuestIndex
#undef tQuestAZ
#undef tQuestAction
#undef tQuestAll
#undef tQuestState

static void DebugAction_RogueUtil_ConfigLab(u8 taskId)
{
    // This entry has no running map script to resume on exit.
    gTasks[taskId].tInput = DEBUG_OPEN_CONFIG_ROOT;
    DebugAction_FullScreen(taskId);
}

void EnableRivalEncounterIfRequired();

static void DebugAction_RogueUtil_NextDifficulty(u8 taskId)
{
    if(Rogue_IsRunActive() && Rogue_GetCurrentDifficulty() < ROGUE_MAX_BOSS_COUNT - 1)
    {
        Debug_DestroyMenu_Full(taskId);

        Rogue_PushPopup_NewBadgeGet(Rogue_GetCurrentDifficulty());
        Rogue_SetCurrentDifficulty(Rogue_GetCurrentDifficulty() + 1);
        EnableRivalEncounterIfRequired();
        RogueAdv_Debug_ForceRegenerateAdventurePaths();
    }
    else
        PlaySE(SE_FAILURE);
}

// Kleen | Reopening Common items used to add another five stacks, even
// if the Bag already held 999 of each. A full Bag could also receive
// only part of the kit and still play the success sound. Top up existing
// stacks and reserve space for all missing items before changing any.
static bool8 Debug_RefillCommonItems(void)
{
    static const u16 items[] = {
        ITEM_ESCAPE_ROPE, ITEM_RARE_CANDY, ITEM_STAR_PIECE, ITEM_MASTER_BALL, ITEM_FULL_RESTORE,
    };
    u16 needed[ARRAY_COUNT(items)];
    u16 missing = 0;
    for (u32 i = 0; i < ARRAY_COUNT(items); i++)
    {
        u16 owned = GetItemCountInBag(items[i]);
        needed[i] = owned < MAX_BAG_ITEM_CAPACITY ? MAX_BAG_ITEM_CAPACITY - owned : 0;
        if (!owned)
            ++missing;
    }

    // None of these five items can use reserved key-item slots. Every
    // nonempty stack already has room for the difference to one full stack.
    if (missing > GetBagUnreservedFreeSlots())
        return FALSE;
    for (u32 i = 0; i < ARRAY_COUNT(items); i++)
        if (needed[i] && !AddBagItem(items[i], needed[i]))
            return FALSE;
    return TRUE;
}

static void DebugAction_RogueUtil_GiveCommonItems(u8 taskId)
{
    PlaySE(Debug_RefillCommonItems() ? SE_USE_ITEM : SE_FAILURE);
}

static void DebugAction_RogueUtil_SetWeather(u8 taskId)
{
    Debug_DestroyMenu_Full(taskId);
    LockPlayerFieldControls();
    ScriptContext_SetupScript(Rogue_Debug_SetWeather);
}

static void DebugAction_RogueUtil_ChangeOutfit(u8 taskId)
{
    Debug_DestroyMenu_Full(taskId);
    LockPlayerFieldControls();
    ScriptContext_SetupScript(Rogue_Debug_ChangeOutfit);
}

static void DebugAction_RogueUtil_RandomTradeTeam(u8 taskId)
{
    Debug_DestroyMenu_Full(taskId);
    LockPlayerFieldControls();
    ScriptContext_SetupScript(Rogue_Debug_RandomTradeTeam);
}

void BufferExpansionVersion(struct ScriptContext *ctx)
{
#ifdef ROGUE_EXPANSION
    static const u8 sText_Released[] = _("\nRelease Build");
    static const u8 sText_Unreleased[] = _("\nDevelopment Build");
    u8 *string = gStringVar1;
    *string++ = CHAR_v;
    string = ConvertIntToDecimalStringN(string, EXPANSION_VERSION_MAJOR, STR_CONV_MODE_LEFT_ALIGN, 3);
    *string++ = CHAR_PERIOD;
    string = ConvertIntToDecimalStringN(string, EXPANSION_VERSION_MINOR, STR_CONV_MODE_LEFT_ALIGN, 3);
    *string++ = CHAR_PERIOD;
    string = ConvertIntToDecimalStringN(string, EXPANSION_VERSION_PATCH, STR_CONV_MODE_LEFT_ALIGN, 3);
    if (EXPANSION_TAGGED_RELEASE)
        string = StringCopy(string, sText_Released);
    else
        string = StringCopy(string, sText_Unreleased);
#else
    static const u8 sText_VanillaBuild[] = _("Vanilla Build");
    StringCopy(gStringVar1, sText_VanillaBuild);
#endif
}

// *******************************
// Actions Scripts
static void DebugAction_Util_Script_1(u8 taskId)
{
    Debug_DestroyMenu_Full_Script(taskId, Debug_EventScript_Script_1);
}

static void DebugAction_Util_Script_2(u8 taskId)
{
    RogueDebugQuery_FillPC(FALSE);
    Debug_DestroyMenu_Full_Script(taskId, Debug_EventScript_Script_2);
}

static void DebugAction_Util_Script_3(u8 taskId)
{
    RogueDebugQuery_FillBag();
    Debug_DestroyMenu_Full_Script(taskId, Debug_EventScript_Script_3);
}

static void DebugAction_Util_Script_4(u8 taskId)
{
    Debug_DestroyMenu_Full_Script(taskId, Debug_EventScript_Script_4);
}

static void DebugAction_Util_Script_5(u8 taskId)
{
    Debug_DestroyMenu_Full_Script(taskId, Debug_EventScript_Script_5);
}

static void DebugAction_Util_Script_6(u8 taskId)
{
    Debug_DestroyMenu_Full_Script(taskId, Debug_EventScript_Script_6);
}

static void DebugAction_Util_Script_7(u8 taskId)
{
    Debug_DestroyMenu_Full_Script(taskId, Debug_EventScript_Script_7);
}

static void DebugAction_Util_Script_8(u8 taskId)
{
    Debug_DestroyMenu_Full_Script(taskId, Debug_EventScript_Script_8);
}

// *******************************
// Actions Flags and Vars
// Inspect raw slots. The ordinary battle lookup substitutes slot zero
// for an empty slot, which would let the picker commit a different slot.
static u8 Debug_GiftAbilitySlot(u16 species, u8 slot, bool8 forward)
{
    for (u8 count = 0; count < NUM_ABILITY_SLOTS; count++)
    {
        slot = (slot + (forward ? 1 : NUM_ABILITY_SLOTS - 1)) % NUM_ABILITY_SLOTS;
        if (gSpeciesInfo[species].abilities[slot] != ABILITY_NONE)
            return slot;
    }
    return 0;
}

// Kleen | Use a single editor for every decimal field. tInput is a signed
// task word, so convert it to u16 before arithmetic and clamp in 32 bits.
enum DebugNumberField
{
    EDIT_FLAG, EDIT_VAR, EDIT_VALUE, EDIT_ITEM, EDIT_COUNT,
    EDIT_SPECIES, EDIT_LEVEL, EDIT_SHINY, EDIT_NATURE, EDIT_ABILITY,
    EDIT_HP, EDIT_ATTACK, EDIT_DEFENSE, EDIT_SPEED, EDIT_SP_ATK, EDIT_SP_DEF,
    EDIT_MOVE1, EDIT_MOVE2, EDIT_MOVE3, EDIT_MOVE4
};

static const struct
{
    const u8 *name;
    u16 low, high;
    u8 digits;
} sNumberFields[] = {
    [EDIT_FLAG] = {COMPOUND_STRING("Flag"), FLAG_TEMP_1, FLAGS_COUNT - 1, 4},
    [EDIT_VAR] = {COMPOUND_STRING("Variable ID"), VARS_START, VARS_END, 5},
    [EDIT_VALUE] = {COMPOUND_STRING("Variable value"), 0, 65535, 5},
    [EDIT_ITEM] = {COMPOUND_STRING("Item"), 1, ITEMS_COUNT - 1, 4},
    [EDIT_COUNT] = {COMPOUND_STRING("Quantity"), 1, MAX_BAG_ITEM_CAPACITY, 3},
    [EDIT_SPECIES] = {COMPOUND_STRING("Species"), 1, NUM_SPECIES - 1, 4},
    [EDIT_LEVEL] = {COMPOUND_STRING("Level"), 1, 100, 3},
    [EDIT_SHINY] = {COMPOUND_STRING("Shiny"), 0, 1, 1},
    [EDIT_NATURE] = {COMPOUND_STRING("Nature"), 0, NUM_NATURES - 1, 2},
    [EDIT_ABILITY] = {COMPOUND_STRING("Ability slot"), 0, NUM_ABILITY_SLOTS - 1, 1},
    [EDIT_HP] = {COMPOUND_STRING("HP IV"), 0, 31, 2},
    [EDIT_ATTACK] = {COMPOUND_STRING("Attack IV"), 0, 31, 2},
    [EDIT_DEFENSE] = {COMPOUND_STRING("Defense IV"), 0, 31, 2},
    [EDIT_SPEED] = {COMPOUND_STRING("Speed IV"), 0, 31, 2},
    [EDIT_SP_ATK] = {COMPOUND_STRING("Sp. Atk IV"), 0, 31, 2},
    [EDIT_SP_DEF] = {COMPOUND_STRING("Sp. Def IV"), 0, 31, 2},
    [EDIT_MOVE1] = {COMPOUND_STRING("Move 1"), 0, MOVES_COUNT - 1, 4},
    [EDIT_MOVE2] = {COMPOUND_STRING("Move 2"), 0, MOVES_COUNT - 1, 4},
    [EDIT_MOVE3] = {COMPOUND_STRING("Move 3"), 0, MOVES_COUNT - 1, 4},
    [EDIT_MOVE4] = {COMPOUND_STRING("Move 4"), 0, MOVES_COUNT - 1, 4},
};
STATIC_ASSERT(EDIT_MOVE1 - EDIT_HP == NUM_STATS, DebugStatCount);
STATIC_ASSERT(EDIT_MOVE4 - EDIT_MOVE1 + 1 == MAX_MON_MOVES, DebugMoveCount);

static const u8 sEditKeys[] = _("Hold {DPAD_UPDOWN} Change    {DPAD_LEFTRIGHT} Place    {B_BUTTON} Back");
static const u8 sChoiceKeys[] = _("{DPAD_UPDOWN} Change    {A_BUTTON} Choose    {B_BUTTON} Back");
static const u8 sEditPrompt[] = _("{A_BUTTON} Next");
static const u8 sApplyPrompt[] = _("{A_BUTTON} Apply");
static const u8 sTogglePrompt[] = _("{A_BUTTON} Toggle");
static const u8 sGivePrompt[] = _("{A_BUTTON} Give");
static const u8 sFinishMoves[] = _("Keep remaining moves");
static const u8 sDuplicateMove[] = _("Already selected");
static const u8 sBadSpecies[] = _("Incomplete species");
static const u8 sBadItem[] = _("Unavailable");
static const u8 sPickAnother[] = _("Choose another ID");
static const u8 sVarNumber[] = _("0x{STR_VAR_1}    Value {STR_VAR_2}");
static const u8 sVarDraft[] = _("0x{STR_VAR_1}    Saved {STR_VAR_2}");
static const u8 sFlagNumber[] = _("0x{STR_VAR_1}    {STR_VAR_2}");
static const u8 sNoRoom[] = _("No room in the Bag.");

#define ITEM_TAG 0xFDF3

static bool8 Debug_ValidSpecies(u16 species)
{
    return species > 0 && species < NUM_SPECIES && gSpeciesInfo[species].baseHP
        && gSpeciesInfo[species].abilities[0] && gRoguePokemonProfiles[species].levelUpMoves
        && gRoguePokemonProfiles[species].tutorMoves;
}

// A digit change doesn't replace the icon. During fast ID changes, release
// only the preview we created, never every icon palette on the field.
static void Debug_RemovePreview(struct Task *task)
{
    if (task->tField == EDIT_ITEM)
    {
        if (task->tIcon < MAX_SPRITES)
            DestroySprite(&gSprites[task->tIcon]);
        FreeSpriteTilesByTag(ITEM_TAG);
        FreeSpritePaletteByTag(ITEM_TAG);
    }
    else if (task->tField == EDIT_SPECIES)
    {
        if (task->tIcon < MAX_SPRITES)
            FreeAndDestroyMonIconSprite(&gSprites[task->tIcon]);
        if (task->tIconPal)
            FreeSpritePaletteByTag((u16)task->tIconPal);
    }
    task->tIcon = MAX_SPRITES;
    task->tIconPal = 0;
}

static void Debug_CreatePreview(struct Task *task)
{
    u16 id = task->tInput;
    if (task->tField == EDIT_ITEM)
    {
        // A missing icon should hide the preview, not break the picker.
        // The text and confirm action still work for a valid item.
        if (!DebugCanSelectItem(id) || !GetItemIconPicOrPalette(id, 0) || !GetItemIconPicOrPalette(id, 1))
            return;
        task->tIcon = AddItemIconSprite(ITEM_TAG, ITEM_TAG, id);
        if (task->tIcon < MAX_SPRITES)
        {
            gSprites[task->tIcon].x = 206;
            gSprites[task->tIcon].y = 63;
        }
    }
    else if (task->tField == EDIT_SPECIES && Debug_ValidSpecies(id))
    {
        u16 tag = gMonIconPaletteTable[GetMonIconPaletteIndexFromSpecies(id)].tag;
        if (IndexOfSpritePaletteTag(tag) == 0xFF)
        {
            LoadMonIconPalette(id);
            if (IndexOfSpritePaletteTag(tag) == 0xFF)
                return;
            task->tIconPal = tag;
        }
        task->tIcon = CreateMonIcon(id, SpriteCB_MonIcon, 206, 63, 4, 0, MON_MALE);
    }
    if (task->tIcon < MAX_SPRITES)
        gSprites[task->tIcon].oam.priority = 0;
}

static u16 Debug_StepVariable(u16 current, s32 delta)
{
    s32 value = current + delta;
    return min(65535, max(0, value));
}

static bool8 Debug_DetailedGift(struct Task *task)
{
    return task->tRow(TOOL_GIVE) == DEBUG_GIVE_MENU_ITEM_POKEMON_COMPLEX;
}

// Kleen | The player may back up and replace an earlier choice. Only
// confirmed slots before the current one are part of the draft so far.
static bool8 Debug_DuplicateGiftMove(const struct DebugMonData *gift, u8 slot, u16 move)
{
    for (u8 i = 0; i < slot; i++)
        if (move != MOVE_NONE && gift->moves[i] == move)
            return TRUE;
    return FALSE;
}

static void Debug_DrawNumber(struct Task *task, bool8 first)
{
    u8 win = task->tWindowId;
    u8 field = task->tField;
    u8 digits = sNumberFields[field].digits;
    u16 value = task->tInput;
    u16 id = field == EDIT_VALUE ? task->tParentValue : value;
    const u8 *detail = NULL, *prompt = sEditPrompt;
    bool8 choice = field == EDIT_SHINY || field == EDIT_ABILITY;
    u8 number[6];
    switch (field)
    {
    case EDIT_FLAG:
        ConvertIntToHexStringN(gStringVar1, id, STR_CONV_MODE_LEADING_ZEROS, 4);
        StringCopy(gStringVar2, FlagGet(id) ? sFieldOn : sFieldOff);
        StringExpandPlaceholders(gStringVar4, sFlagNumber);
        detail = gStringVar4;
        prompt = sTogglePrompt;
        break;
    case EDIT_VAR:
    case EDIT_VALUE:
        ConvertIntToHexStringN(gStringVar1, id, STR_CONV_MODE_LEADING_ZEROS, 4);
        ConvertIntToDecimalStringN(gStringVar2, VarGet(id), STR_CONV_MODE_LEFT_ALIGN, 5);
        StringExpandPlaceholders(gStringVar4, field == EDIT_VAR ? sVarNumber : sVarDraft);
        detail = gStringVar4;
        if (field == EDIT_VALUE)
            prompt = sApplyPrompt;
        break;
    case EDIT_ITEM:
    case EDIT_COUNT:
        id = field == EDIT_ITEM ? value : task->tParentValue;
        if (!DebugCanSelectItem(id))
        {
            detail = sBadItem;
            prompt = sPickAnother;
            break;
        }
        detail = DebugItemLabel(id, gStringVar1);
        if (field == EDIT_COUNT)
            prompt = sGivePrompt;
        break;
    case EDIT_SPECIES:
        detail = Debug_ValidSpecies(value) ? RoguePokedex_GetSpeciesName(value) : sBadSpecies;
        break;
    case EDIT_SHINY:
        detail = value ? sFieldOn : sFieldOff;
        break;
    case EDIT_NATURE:
        detail = gNatureNamePointers[value];
        break;
    case EDIT_ABILITY:
        detail = gAbilityNames[gSpeciesInfo[sDebugMonData->species].abilities[value]];
        break;
    default:
        if (field >= EDIT_MOVE1)
        {
            detail = value ? gMoveNames[value] : sFinishMoves;
            if (Debug_DuplicateGiftMove(sDebugMonData, field - EDIT_MOVE1, value))
                prompt = sDuplicateMove;
            else if (!value || field == EDIT_MOVE4)
                prompt = sGivePrompt;
        }
        else
        {
            detail = RoguePokedex_GetSpeciesName(sDebugMonData->species);
            if (field == EDIT_LEVEL && !Debug_DetailedGift(task))
                prompt = sGivePrompt;
        }
        break;
    }
    // Only the detail, digits and prompt can change during a hold.
    // These ten full tile rows are contiguous in the grid window. A BIOS
    // fill avoids walking over 20,000 individual pixels per repeat.
    if (!first)
        CpuFastFill8(PIXEL_FILL(1), gWindows[win].tileData + 5 * 28 * 32, 10 * 28 * 32);
    AddTextPrinterParameterized3(win, FONT_NORMAL, 8, 46, sFieldHint, TEXT_SKIP_DRAW, detail);
    ConvertIntToDecimalStringN(number, value, STR_CONV_MODE_LEADING_ZEROS, digits);
    for (u8 i = 0; i < digits; ++i)
    {
        bool8 on = !choice && digits - 1 - i == task->tDigit;
        u8 digit[] = {number[i], EOS};
        u8 x = 8 + 14 * i;
        if (on)
            FillWindowPixelRect(win, PIXEL_FILL(2), x, 72, 12, 16);
        AddTextPrinterParameterized3(win, FONT_NORMAL, x + 3, 72, on ? sFieldSelected : sFieldNormal, TEXT_SKIP_DRAW, digit);
    }
    if (!choice)
        AddTextPrinterParameterized3(win, FONT_NORMAL, 92, 72, sFieldNormal, TEXT_SKIP_DRAW, gText_DigitIndicator[task->tDigit]);
    AddTextPrinterParameterized3(win, FONT_NORMAL, 8, 100, sFieldNormal, TEXT_SKIP_DRAW, prompt);
    if (first)
        CopyWindowToVram(win, COPYWIN_GFX);
    else
        CopyWindowRectToVram(win, COPYWIN_GFX, 0, 5, 28, 10);
}

static void Debug_NumberInput(u8 taskId);

static void Debug_NumberStart(struct Task *task, u8 field, u16 value)
{
    u8 win = task->tWindowId;
    bool8 choice = field == EDIT_ABILITY || field == EDIT_SHINY;
    task->func = Debug_NumberInput;
    task->tField = field;
    task->tInput = value;
    task->tDigit = 0;
    task->tRepeat = 0;
    task->tIcon = MAX_SPRITES;
    task->tIconPal = 0;
    FillWindowPixelBuffer(win, PIXEL_FILL(1));
    CpuFastFill8(PIXEL_FILL(2), gWindows[win].tileData, 2 * 28 * 32);
    AddTextPrinterParameterized3(win, FONT_NORMAL, 5, 0, sFieldSelected, TEXT_SKIP_DRAW,
        sFieldTools[task->tTab].list->items[task->tRow(task->tTab)].name);
    FillWindowPixelRect(win, PIXEL_FILL(3), 0, 128, 224, 1);
    AddTextPrinterParameterized3(win, FONT_SMALL, 5, 130, sFieldNormal, TEXT_SKIP_DRAW,
                                 choice ? sChoiceKeys : sEditKeys);
    AddTextPrinterParameterized3(win, FONT_NORMAL, 8, 24, sFieldNormal, TEXT_SKIP_DRAW, sNumberFields[field].name);
    Debug_CreatePreview(task);
    Debug_DrawNumber(task, TRUE);
}

static void DebugAction_FlagsVars_Flags(u8 taskId)
{
    Debug_NumberStart(&gTasks[taskId], EDIT_FLAG, FLAG_TEMP_1);
}

static void DebugAction_FlagsVars_Vars(u8 taskId)
{
    Debug_NumberStart(&gTasks[taskId], EDIT_VAR, VARS_START);
}

static void DebugAction_Give_Item(u8 taskId)
{
    Debug_NumberStart(&gTasks[taskId], EDIT_ITEM, 1);
}

static void DebugAction_Give_PokemonSimple(u8 taskId)
{
    sDebugMonData = AllocZeroed(sizeof(*sDebugMonData));
    if (!sDebugMonData)
    {
        PlaySE(SE_FAILURE);
        return;
    }
    sDebugMonData->species = 1;
    sDebugMonData->level = 1;
    Debug_NumberStart(&gTasks[taskId], EDIT_SPECIES, 1);
}

static void DebugAction_Give_PokemonComplex(u8 taskId)
{
    DebugAction_Give_PokemonSimple(taskId);
}

// Only the draft changes when stepping through a custom Pokémon. B can
// revisit every choice, including the last IV and each previous move.
static u16 Debug_GiftValue(u8 field, u16 value, bool8 write)
{
    struct DebugMonData *gift = sDebugMonData;
    switch (field)
    {
    case EDIT_SPECIES:
        if (write && gift->species != value)
        {
            gift->species = value;
            gift->abilityNum = 0;
        }
        return gift->species;
    case EDIT_LEVEL:
        if (write)
            gift->level = value;
        return gift->level;
    case EDIT_SHINY:
        if (write)
            gift->isShiny = value;
        return gift->isShiny;
    case EDIT_NATURE:
        if (write)
            gift->nature = value;
        return gift->nature;
    case EDIT_ABILITY:
        if (write)
            gift->abilityNum = value;
        return gift->abilityNum;
    default:
        if (field < EDIT_MOVE1)
        {
            if (write)
                gift->ivs[field - EDIT_HP] = value;
            return gift->ivs[field - EDIT_HP];
        }
        if (write)
            gift->moves[field - EDIT_MOVE1] = value;
        return gift->moves[field - EDIT_MOVE1];
    }
}

static void Debug_AcceptNumber(u8 taskId)
{
    struct Task *task = &gTasks[taskId];
    u8 field = task->tField;
    u16 value = task->tInput;
    u16 id = task->tParentValue;
    switch (field)
    {
    case EDIT_FLAG:
        FlagToggle(value);
        Debug_DrawNumber(task, FALSE);
        return;
    case EDIT_VAR:
        task->tParentValue = value;
        Debug_NumberStart(task, EDIT_VALUE, VarGet(value));
        return;
    case EDIT_VALUE:
        VarSet(id, value);
        Debug_NumberStart(task, EDIT_VAR, id);
        return;
    case EDIT_ITEM:
        if (!DebugCanSelectItem(value) || ItemId_GetPocket(value) == POCKET_NONE || ItemId_GetPocket(value) > POCKETS_COUNT)
        {
            PlaySE(SE_FAILURE);
            return;
        }
        Debug_RemovePreview(task);
        task->tParentValue = value;
        Debug_NumberStart(task, EDIT_COUNT, 1);
        return;
    case EDIT_COUNT:
        if (!CheckBagHasSpace(id, value) || !AddBagItem(id, value))
        {
            PlaySE(SE_FAILURE);
            AddTextPrinterParameterized(task->tWindowId, FONT_NORMAL, sNoRoom, 8, 100, 0, NULL);
            return;
        }
        PlayFanfare(MUS_OBTAIN_ITEM);
        Debug_NumberStart(task, EDIT_ITEM, id);
        return;
    case EDIT_SPECIES:
        if (!Debug_ValidSpecies(value))
        {
            PlaySE(SE_FAILURE);
            return;
        }
        Debug_RemovePreview(task);
        break;
    case EDIT_LEVEL:
        if (!Debug_DetailedGift(task))
        {
            if (ScriptGiveMon(sDebugMonData->species, value, ITEM_NONE, 0, 0, 0) == MON_CANT_GIVE)
            {
                PlaySE(SE_FAILURE);
                return;
            }
            FlagSet(FLAG_SYS_POKEMON_GET);
            PlayFanfare(MUS_LEVEL_UP);
            TRY_FREE_AND_SET_NULL(sDebugMonData);
            Debug_OpenTool(taskId, TOOL_GIVE);
            return;
        }
        break;
    case EDIT_MOVE1 ... EDIT_MOVE4:
        if (Debug_DuplicateGiftMove(sDebugMonData, field - EDIT_MOVE1, value))
        {
            PlaySE(SE_FAILURE);
            return;
        }
        break;
    }
    Debug_GiftValue(field, value, TRUE);
    if (field == EDIT_MOVE4 || (field >= EDIT_MOVE1 && value == MOVE_NONE))
        DebugAction_Give_Pokemon_ComplexCreateMon(taskId);
    else
        Debug_NumberStart(task, field + 1, Debug_GiftValue(field + 1, 0, FALSE));
}

static void Debug_NumberInput(u8 taskId)
{
    struct Task *task = &gTasks[taskId];
    u8 field = task->tField;
    u16 value = task->tInput;
    u8 digit = task->tDigit;
    u16 low = sNumberFields[field].low, high = sNumberFields[field].high;
    s32 delta;
    // Back restores the parent value without applying a draft, handing
    // out an item, or leaving a preview sprite on top of the parent.
    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        Debug_RemovePreview(task);
        if (field == EDIT_COUNT || field == EDIT_VALUE)
            Debug_NumberStart(task, field - 1, task->tParentValue);
        else if (field > EDIT_SPECIES)
            Debug_NumberStart(task, field - 1, Debug_GiftValue(field - 1, 0, FALSE));
        else
        {
            TRY_FREE_AND_SET_NULL(sDebugMonData);
            Debug_OpenTool(taskId, task->tTab);
        }
        return;
    }
    if (JOY_NEW(A_BUTTON))
    {
        task->tRepeat = 0;
        PlaySE(SE_SELECT);
        Debug_AcceptNumber(taskId);
        return;
    }
    if (field == EDIT_COUNT && ItemId_GetPocket(task->tParentValue) == POCKET_BERRIES)
        high = MAX_BERRY_CAPACITY;
    delta = DebugScrollStep(&task->tRepeat, gMain.newKeys, gMain.heldKeys,
                            high - low, sPowersOfTen[digit]);
    // Store the place (0 = ones). Debug_DrawNumber reverses the column
    // when painting, so input must never reverse this index a second time.
    task->tDigit = DebugMoveDigit(digit, sNumberFields[field].digits, gMain.newKeys);
    if (delta)
    {
        u16 next = Debug_StepVariable(value, delta);
        if (field == EDIT_ABILITY)
            next = Debug_GiftAbilitySlot(sDebugMonData->species, value, delta > 0);
        next = min(high, max(low, next));
        if (next != value)
        {
            Debug_RemovePreview(task);
            task->tInput = next;
            Debug_CreatePreview(task);
        }
    }
    if (digit != task->tDigit || (u16)task->tInput != value)
    {
        if (JOY_NEW(DPAD_ANY))
            PlaySE(SE_SELECT);
        Debug_DrawNumber(task, FALSE);
    }
}

#undef ITEM_TAG

static void DebugAction_FlagsVars_PokedexFlags_All(u8 taskId)
{
    Debug_UpdateDexFlags(TRUE);
    PlaySE(SE_PC_LOGIN);
}

static void DebugAction_FlagsVars_PokedexFlags_Reset(u8 taskId)
{
    Debug_UpdateDexFlags(FALSE);
    PlaySE(SE_PC_OFF);
}

static void DebugAction_FlagsVars_SwitchDex(u8 taskId)
{
    if (FlagGet(FLAG_SYS_POKEDEX_GET))
        PlaySE(SE_PC_OFF);
    else
        PlaySE(SE_PC_LOGIN);
    FlagToggle(FLAG_SYS_POKEDEX_GET);
}

static void DebugAction_FlagsVars_SwitchNatDex(u8 taskId)
{
    if (IsNationalPokedexEnabled())
    {
        DisableNationalPokedex();
        PlaySE(SE_PC_OFF);
    }
    else
    {
        EnableNationalPokedex();
        PlaySE(SE_PC_LOGIN);
    }
}

static void DebugAction_FlagsVars_SwitchMatchCall(u8 taskId)
{
    if (Debug_CheckToggleFlags(DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_MATCH_CALL))
    {
        PlaySE(SE_PC_OFF);
        FlagClear(FLAG_ADDED_MATCH_CALL_TO_POKENAV);
        FlagClear(FLAG_HAS_MATCH_CALL);
    }
    else
    {
        PlaySE(SE_PC_LOGIN);
        FlagSet(FLAG_ADDED_MATCH_CALL_TO_POKENAV);
        FlagSet(FLAG_HAS_MATCH_CALL);
    }
}

static void DebugAction_FlagsVars_RunningShoes(u8 taskId)
{
    if (FlagGet(FLAG_SYS_B_DASH))
        PlaySE(SE_PC_OFF);
    else
        PlaySE(SE_PC_LOGIN);
    FlagToggle(FLAG_SYS_B_DASH);
}

static void DebugAction_FlagsVars_ToggleFlyFlags(u8 taskId)
{
    if (Debug_CheckToggleFlags(DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_LOCATIONS))
    {
        PlaySE(SE_PC_OFF);
        FlagClear(FLAG_VISITED_LITTLEROOT_TOWN);
        FlagClear(FLAG_VISITED_OLDALE_TOWN);
        FlagClear(FLAG_VISITED_DEWFORD_TOWN);
        FlagClear(FLAG_VISITED_LAVARIDGE_TOWN);
        FlagClear(FLAG_VISITED_FALLARBOR_TOWN);
        FlagClear(FLAG_VISITED_VERDANTURF_TOWN);
        FlagClear(FLAG_VISITED_PACIFIDLOG_TOWN);
        FlagClear(FLAG_VISITED_PETALBURG_CITY);
        FlagClear(FLAG_VISITED_SLATEPORT_CITY);
        FlagClear(FLAG_VISITED_MAUVILLE_CITY);
        FlagClear(FLAG_VISITED_RUSTBORO_CITY);
        FlagClear(FLAG_VISITED_FORTREE_CITY);
        FlagClear(FLAG_VISITED_LILYCOVE_CITY);
        FlagClear(FLAG_VISITED_MOSSDEEP_CITY);
        FlagClear(FLAG_VISITED_SOOTOPOLIS_CITY);
        FlagClear(FLAG_VISITED_EVER_GRANDE_CITY);
        FlagClear(FLAG_LANDMARK_POKEMON_LEAGUE);
        FlagClear(FLAG_LANDMARK_BATTLE_FRONTIER);
    }
    else
    {
        PlaySE(SE_PC_LOGIN);
        FlagSet(FLAG_VISITED_LITTLEROOT_TOWN);
        FlagSet(FLAG_VISITED_OLDALE_TOWN);
        FlagSet(FLAG_VISITED_DEWFORD_TOWN);
        FlagSet(FLAG_VISITED_LAVARIDGE_TOWN);
        FlagSet(FLAG_VISITED_FALLARBOR_TOWN);
        FlagSet(FLAG_VISITED_VERDANTURF_TOWN);
        FlagSet(FLAG_VISITED_PACIFIDLOG_TOWN);
        FlagSet(FLAG_VISITED_PETALBURG_CITY);
        FlagSet(FLAG_VISITED_SLATEPORT_CITY);
        FlagSet(FLAG_VISITED_MAUVILLE_CITY);
        FlagSet(FLAG_VISITED_RUSTBORO_CITY);
        FlagSet(FLAG_VISITED_FORTREE_CITY);
        FlagSet(FLAG_VISITED_LILYCOVE_CITY);
        FlagSet(FLAG_VISITED_MOSSDEEP_CITY);
        FlagSet(FLAG_VISITED_SOOTOPOLIS_CITY);
        FlagSet(FLAG_VISITED_EVER_GRANDE_CITY);
        FlagSet(FLAG_LANDMARK_POKEMON_LEAGUE);
        FlagSet(FLAG_LANDMARK_BATTLE_FRONTIER);
    }
}

static void DebugAction_FlagsVars_ToggleBadgeFlags(u8 taskId)
{
    if (Debug_CheckToggleFlags(DEBUG_FLAGVAR_MENU_ITEM_TOGGLE_BADGES_ALL))
    {
        PlaySE(SE_PC_OFF);
        FlagClear(FLAG_BADGE01_GET);
        FlagClear(FLAG_BADGE02_GET);
        FlagClear(FLAG_BADGE03_GET);
        FlagClear(FLAG_BADGE04_GET);
        FlagClear(FLAG_BADGE05_GET);
        FlagClear(FLAG_BADGE06_GET);
        FlagClear(FLAG_BADGE07_GET);
        FlagClear(FLAG_BADGE08_GET);
    }
    else
    {
        PlaySE(SE_PC_LOGIN);
        FlagSet(FLAG_BADGE01_GET);
        FlagSet(FLAG_BADGE02_GET);
        FlagSet(FLAG_BADGE03_GET);
        FlagSet(FLAG_BADGE04_GET);
        FlagSet(FLAG_BADGE05_GET);
        FlagSet(FLAG_BADGE06_GET);
        FlagSet(FLAG_BADGE07_GET);
        FlagSet(FLAG_BADGE08_GET);
    }
}

static void DebugAction_FlagsVars_ToggleFrontierPass(u8 taskId)
{
    // Sound effect
    if (FlagGet(FLAG_SYS_FRONTIER_PASS))
        PlaySE(SE_PC_OFF);
    else
        PlaySE(SE_PC_LOGIN);
    FlagToggle(FLAG_SYS_FRONTIER_PASS);
}

static void DebugAction_FlagsVars_CollisionOnOff(u8 taskId)
{
#if OW_FLAG_NO_COLLISION == 0
    Debug_DestroyMenu_Full_Script(taskId, Debug_FlagsNotSetOverworldConfigMessage);
#else
    if (FlagGet(OW_FLAG_NO_COLLISION))
        PlaySE(SE_PC_OFF);
    else
        PlaySE(SE_PC_LOGIN);
    FlagToggle(OW_FLAG_NO_COLLISION);
#endif
}

static void DebugAction_FlagsVars_EncounterOnOff(u8 taskId)
{
#if OW_FLAG_NO_ENCOUNTER == 0
    Debug_DestroyMenu_Full_Script(taskId, Debug_FlagsNotSetOverworldConfigMessage);
#else
    if (FlagGet(OW_FLAG_NO_ENCOUNTER))
        PlaySE(SE_PC_OFF);
    else
        PlaySE(SE_PC_LOGIN);
    FlagToggle(OW_FLAG_NO_ENCOUNTER);
#endif
}

static void DebugAction_FlagsVars_TrainerSeeOnOff(u8 taskId)
{
#if OW_FLAG_NO_TRAINER_SEE == 0
    Debug_DestroyMenu_Full_Script(taskId, Debug_FlagsNotSetOverworldConfigMessage);
#else
    if (FlagGet(OW_FLAG_NO_TRAINER_SEE))
        PlaySE(SE_PC_OFF);
    else
        PlaySE(SE_PC_LOGIN);
    FlagToggle(OW_FLAG_NO_TRAINER_SEE);
#endif
}

static void DebugAction_FlagsVars_BagUseOnOff(u8 taskId)
{
#if B_FLAG_NO_BAG_USE == 0
    Debug_DestroyMenu_Full_Script(taskId, Debug_FlagsNotSetBattleConfigMessage);
#else
    if (FlagGet(B_FLAG_NO_BAG_USE))
        PlaySE(SE_PC_OFF);
    else
        PlaySE(SE_PC_LOGIN);
    FlagToggle(B_FLAG_NO_BAG_USE);
#endif
}

static void DebugAction_FlagsVars_CatchingOnOff(u8 taskId)
{
#if B_FLAG_NO_CATCHING == 0
    Debug_DestroyMenu_Full_Script(taskId, Debug_FlagsNotSetBattleConfigMessage);
#else
    if (FlagGet(B_FLAG_NO_CATCHING))
        PlaySE(SE_PC_OFF);
    else
        PlaySE(SE_PC_LOGIN);
    FlagToggle(B_FLAG_NO_CATCHING);
#endif
}

// *******************************
// Actions Give
//TMs
static void DebugAction_Give_AllTMs(u8 taskId)
{
    u16 i;
    PlayFanfare(MUS_OBTAIN_TMHM);
    for (i = ITEM_TM01; i <= ITEM_HM08; i++)
    {
        if (ItemIdToBattleMoveId(i) != MOVE_NONE && !CheckBagHasItem(i, 1))
            AddBagItem(i, 1);
    }
}

// Kleen | "Keep remaining moves" starts from the level-up set. If a
// requested move is already in a later slot, swap it forward so that the
// displaced move survives and the gift never gets two copies of one move.
// SetMonMoveSlot also sets the correct initial PP for each moved attack.
static void Debug_ApplyGiftMoves(struct Pokemon *mon, const struct DebugMonData *gift)
{
    for (u8 i = 0; i < MAX_MON_MOVES && gift->moves[i] != MOVE_NONE; i++)
    {
        u16 move = gift->moves[i];
        for (u8 j = i + 1; j < MAX_MON_MOVES; j++)
        {
            if (GetMonData(mon, MON_DATA_MOVE1 + j, NULL) == move)
            {
                SetMonMoveSlot(mon, GetMonData(mon, MON_DATA_MOVE1 + i, NULL), j);
                break;
            }
        }
        SetMonMoveSlot(mon, move, i);
    }
}

// Rogue stores both nature and shininess independently of personality.
// CreateMon initializes these fields, so the picker must apply them last.
static void Debug_CreateGift(struct Pokemon *mon, const struct DebugMonData *gift)  /* SPRITE_VIEWER_CONTROLS */
{
    u8 nature = gift->nature, shiny = gift->isShiny, slot = gift->abilityNum;
    CreateMon(mon, gift->species, gift->level, USE_RANDOM_IVS, FALSE, 0, OT_ID_PLAYER_ID, 0);
    SetMonData(mon, MON_DATA_NATURE, &nature);  /* MON_DATA_ACCESS */
    SetMonData(mon, MON_DATA_IS_SHINY, &shiny);
    SetMonData(mon, MON_DATA_ABILITY_NUM, &slot);
    SetMonData(mon, MON_DATA_OT_GENDER, &gSaveBlockPlayerPtr->playerGender);  /* MON_DATA_ACCESS FOUR_SAVE_BLOCKS */
    for (u8 i = 0; i < NUM_STATS; i++)
        SetMonData(mon, MON_DATA_HP_IV + i, &gift->ivs[i]);

    // MOVE_NONE ends the picker. ID 255 is the valid move Spit Up.
    Debug_ApplyGiftMoves(mon, gift);
    CalculateMonStats(mon);
    mon->hp = mon->maxHP;
}

#if TESTING
bool8 Debug_TestCommonItems(void)
{
    return Debug_RefillCommonItems();
}

bool8 Debug_TestGiftMoves(struct Pokemon *mon, u16 first, u16 second)
{
    struct DebugMonData gift = {.moves = {first, second}};
    if (Debug_DuplicateGiftMove(&gift, 1, second))
        return FALSE;
    Debug_ApplyGiftMoves(mon, &gift);
    return TRUE;
}

void Debug_TestGift(struct Pokemon *mon, bool8 shiny)
{
    struct DebugMonData gift = {  /* SPRITE_VIEWER_CONTROLS */
        .species = SPECIES_BULBASAUR, .level = 25, .isShiny = shiny, .nature = 3,
        .abilityNum = Debug_GiftAbilitySlot(SPECIES_BULBASAUR, 0, TRUE),
        .ivs = {[STAT_HP] = 31, [STAT_SPDEF] = 21},
        .moves = {MOVE_SPIT_UP, MOVE_SURF, MOVE_PROTECT, MOVE_ICE_BEAM},
    };
    Debug_CreateGift(mon, &gift);
}

bool8 Debug_TestNativeLimits(void)
{
    if (Debug_PickerDigits(0) != 1 || Debug_PickerDigits(9) != 1 || Debug_PickerDigits(10) != 2
        || Debug_PickerDigits(100) != 3 || Debug_PickerDigits(65535) != 5
        || Debug_WeatherChoice(14, 15) != 16 || Debug_WeatherChoice(16, 15) != 14
        || Debug_WeatherChoice(16, 17) != 20 || Debug_WeatherChoice(20, 19) != 16)
        return FALSE;
    if (Debug_MoveTool(TOOL_FLAGS, 1, 0, TRUE) != 9 || Debug_MoveTool(TOOL_FLAGS, 8, 1, FALSE) != 15
        || Debug_MoveTool(TOOL_FLAGS, 15, -1, FALSE) != 8 || Debug_MoveTool(TOOL_GIVE, 0, 1, FALSE) != 6
        || Debug_MoveTool(TOOL_ROGUE, ARRAY_COUNT(sDebugMenu_Items_RogueUtilities) - 1, -1, FALSE) != 0)
        return FALSE;
    // A held jump followed by the opposite jump must return to the
    // same quest in either sort order, even past a dormant mastery.
    for (u8 az = 0; az < 2; ++az)
    {
        u16 first = Debug_StepQuest(QUEST_ID_COUNT - 1, az, 1);
        u16 last = Debug_StepQuest(first, az, -1);
        if (!RogueQuest_DebugAvailable(Debug_QuestId(first, az))
            || !RogueQuest_DebugAvailable(Debug_QuestId(last, az))
            || Debug_StepQuest(last, az, 1) != first
            || Debug_StepQuest(Debug_StepQuest(first, az, -20), az, 20) != first)
            return FALSE;
    }
    return Debug_StepVariable(32000, 10000) == 42000 && Debug_StepVariable(64000, 10000) == 65535
        && Debug_StepVariable(65535, -1) == 65534 && Debug_StepVariable(0, -1) == 0
        && sDebugMenu_ListTemplate_Give.totalItems == DEBUG_GIVE_MENU_ITEM_DAYCARE_EGG  /* DAYCARE_EXCHANGE */
        && sDebugMenu_Actions_Give[DEBUG_GIVE_MENU_ITEM_DAYCARE_EGG] == DebugAction_Give_DayCareEgg
        && Debug_GiftAbilitySlot(SPECIES_BULBASAUR, 2, FALSE) == 0;
}
#endif

static void DebugAction_Give_Pokemon_ComplexCreateMon(u8 taskId)
{
    int sentToPc;
    struct Pokemon mon;
    u8 i;
    u16 species = sDebugMonData->species;  /* SPRITE_VIEWER_CONTROLS */
    Debug_CreateGift(&mon, sDebugMonData);
    for (i = 0; i < PARTY_SIZE; i++)
    {
        if (GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL) == SPECIES_NONE)
            break;
    }

    if (i >= PARTY_SIZE)
        sentToPc = CopyMonToPC(&mon);
    else
    {
        sentToPc = MON_GIVEN_TO_PARTY;
        CopyMon(&gPlayerParty[i], &mon, sizeof(mon));
        gPlayerPartyCount = i + 1;
    }

    //Pokedex entry
    switch(sentToPc)
    {
    case MON_GIVEN_TO_PARTY:
    case MON_GIVEN_TO_PC:
        GetSetPokedexSpeciesFlag(species, FLAG_SET_SEEN);
        GetSetPokedexSpeciesFlag(species, FLAG_SET_CAUGHT);
        FlagSet(FLAG_SYS_POKEMON_GET);
        PlayFanfare(MUS_LEVEL_UP);
        break;
    case MON_CANT_GIVE:
        PlaySE(SE_FAILURE);
        return;
    }

    TRY_FREE_AND_SET_NULL(sDebugMonData);  /* SPRITE_VIEWER_CONTROLS */
    Debug_OpenTool(taskId, TOOL_GIVE);
}

static void DebugAction_Give_MaxMoney(u8 taskId)
{
    SetMoney(&gSaveBlockWorldPtr->money, MAX_MONEY);  /* FOUR_SAVE_BLOCKS */
}

static void DebugAction_Give_MaxCoins(u8 taskId)
{
    SetCoins(MAX_COINS);
}

static void DebugAction_Give_MaxBattlePoints(u8 taskId)
{
    gSaveBlockPlayerPtr->frontier.battlePoints = MAX_BATTLE_FRONTIER_POINTS;
}

static void DebugAction_Give_DayCareEgg(u8 taskId)
{
    AGB_ASSERT(FALSE); // todo
    //s32 emptySlot = Daycare_FindEmptySpot(&gSaveBlockWorldPtr->daycare);  [DAYCARE_EXCHANGE FOUR_SAVE_BLOCKS]
    //if (emptySlot == 0) // no daycare mons
    //    Debug_DestroyMenu_Full_Script(taskId, DebugScript_ZeroDaycareMons);
    //else if (emptySlot == 1) // 1 daycare mon
    //    Debug_DestroyMenu_Full_Script(taskId, DebugScript_OneDaycareMons);
    //else if (GetDaycareCompatibilityScore(&gSaveBlockWorldPtr->daycare) == PARENTS_INCOMPATIBLE) // not compatible parents
    //    Debug_DestroyMenu_Full_Script(taskId, DebugScript_DaycareMonsNotCompatible);
    //else // 2 pokemon which can have a pokemon baby together
    //    TriggerPendingDaycareEgg();
}

// *******************************
// Actions Fill
static void DebugAction_Fill_PCBoxes_Fast(u8 taskId) //Credit: Sierraffinity
{
    int boxId, boxPosition;
    u32 personality;
    struct BoxPokemon boxMon;
    u16 species = SPECIES_BULBASAUR;
    u8 speciesName[POKEMON_NAME_LENGTH + 1];

    personality = Random32();

    CreateBoxMon(&boxMon, species, 100, USE_RANDOM_IVS, FALSE, personality, OT_ID_PLAYER_ID, 0);

    for (boxId = 0; boxId < TOTAL_BOXES_COUNT; boxId++)
    {
        for (boxPosition = 0; boxPosition < IN_BOX_COUNT; boxPosition++, species++)
        {
            if (!GetBoxMonData(&gSaveBlockPcPtr->boxes[boxId][boxPosition], MON_DATA_SANITY_HAS_SPECIES, NULL))  /* MON_DATA_ACCESS FOUR_SAVE_BLOCKS */
            {
                StringCopy(speciesName, RoguePokedex_GetSpeciesName(species));
                SetBoxMonData(&boxMon, MON_DATA_NICKNAME, &speciesName);
                SetBoxMonData(&boxMon, MON_DATA_SPECIES, &species);
#ifdef ROGUE_EXPANSION
                GiveBoxMonInitialMoveset_Fast(&boxMon);
#else
                GiveBoxMonInitialMoveset(&boxMon);
#endif
                gSaveBlockPcPtr->boxes[boxId][boxPosition] = boxMon;
            }
        }
    }

    // Set flag for user convenience
    FlagSet(FLAG_SYS_POKEMON_GET);
    Debug_DestroyMenu_Full(taskId);
    ScriptContext_Enable();
}

static void DebugAction_Fill_PCBoxes_Slow(u8 taskId)
{
    int boxId, boxPosition;
    struct BoxPokemon boxMon;
    u32 species = SPECIES_BULBASAUR;
    bool8 spaceAvailable = FALSE;

    for (boxId = 0; boxId < TOTAL_BOXES_COUNT; boxId++)
    {
        for (boxPosition = 0; boxPosition < IN_BOX_COUNT; boxPosition++)
        {
            if (!GetBoxMonData(&gSaveBlockPcPtr->boxes[boxId][boxPosition], MON_DATA_SANITY_HAS_SPECIES, NULL))  /* MON_DATA_ACCESS FOUR_SAVE_BLOCKS */
            {
                if (!spaceAvailable)
                    PlayBGM(MUS_RG_MYSTERY_GIFT);
                CreateBoxMon(&boxMon, species, 100, USE_RANDOM_IVS, FALSE, 0, OT_ID_PLAYER_ID, 0);
                gSaveBlockPcPtr->boxes[boxId][boxPosition] = boxMon;
                species = (species < NUM_SPECIES - 1) ? species + 1 : 1;
                spaceAvailable = TRUE;
            }
        }
    }

    // Set flag for user convenience
    FlagSet(FLAG_SYS_POKEMON_GET);
    if (spaceAvailable)
        PlayBGM(GetCurrentMapMusic());

    Debug_DestroyMenu_Full_Script(taskId, Debug_BoxFilledMessage);
}

static void DebugAction_Fill_PCItemStorage(u8 taskId)
{
    u16 itemId;

    for (itemId = 1; itemId < ITEMS_COUNT; itemId++)
    {
        if (!CheckPCHasItem(itemId, MAX_PC_ITEM_CAPACITY))
            AddPCItem(itemId, MAX_PC_ITEM_CAPACITY);
    }
}

static void DebugAction_Fill_PocketItems(u8 taskId)
{
    u16 itemId;

    for (itemId = 1; itemId < ITEMS_COUNT; itemId++)
    {
        if (ItemId_GetPocket(itemId) == POCKET_ITEMS && CheckBagHasSpace(itemId, MAX_BAG_ITEM_CAPACITY))
            AddBagItem(itemId, MAX_BAG_ITEM_CAPACITY);
    }
}

static void DebugAction_Fill_PocketPokeBalls(u8 taskId)
{
    u16 itemId;

    for (itemId = FIRST_BALL; itemId <= LAST_BALL; itemId++)
    {
        if (CheckBagHasSpace(itemId, MAX_BAG_ITEM_CAPACITY))
            AddBagItem(itemId, MAX_BAG_ITEM_CAPACITY);
    }
}

static void DebugAction_Fill_PocketTMHM(u8 taskId)
{
    u16 itemId;

    for (itemId = ITEM_TM01; itemId <= ITEM_HM08; itemId++)
    {
        if (CheckBagHasSpace(itemId, 1) && ItemIdToBattleMoveId(itemId) != MOVE_NONE)
            AddBagItem(itemId, 1);
    }
}

static void DebugAction_Fill_PocketBerries(u8 taskId)
{
    u16 itemId;

    for (itemId = FIRST_BERRY_INDEX; itemId <= LAST_BERRY_INDEX; itemId++)
    {
        if (CheckBagHasSpace(itemId, MAX_BERRY_CAPACITY))
            AddBagItem(itemId, MAX_BERRY_CAPACITY);
    }
}

static void DebugAction_Fill_PocketKeyItems(u8 taskId)
{
    u16 itemId;

    for (itemId = 1; itemId < ITEMS_COUNT; itemId++)
    {
        if (ItemId_GetPocket(itemId) == POCKET_KEY_ITEMS && CheckBagHasSpace(itemId, 1))
            AddBagItem(itemId, 1);
    }
}

// *******************************
// Actions Sound
static const u8 *const sBGMNames[];
static const u8 *const sSENames[];

#define tCurrentSong  data[5]
#define tMapSong      data[6]

// Browsing or cancelling a preview should leave the field as it was.
// Keep the existing option to leave a deliberately selected BGM running.
static void Debug_BeginPreview(u8 taskId)
{
    gTasks[taskId].tMapSong = GetCurrentMapMusic();
    gTasks[taskId].tCurrentSong = 0;
    StopMapMusic();
}

static void Debug_StopPreview(u8 taskId)
{
    if (gTasks[taskId].tCurrentSong)
        m4aSongNumStop(gTasks[taskId].tCurrentSong);
    gTasks[taskId].tCurrentSong = 0;
}

static void Debug_ClosePreview(u8 taskId)
{
    if (!gTasks[taskId].tCurrentSong && gTasks[taskId].tMapSong)
        PlayNewMapMusic(gTasks[taskId].tMapSong);
    Debug_ClosePicker(taskId);
}

static void DebugAction_Sound_SE(u8 taskId)
{
    u8 windowId;

    windowId = Debug_OpenPicker(taskId, &sDebugMenuWindowTemplateSound);
    if (windowId == WINDOW_NONE)
        return;

    CopyWindowToVram(windowId, COPYWIN_FULL);

    // Display initial sound effect
    StringCopy(gStringVar2, gText_DigitIndicator[0]);
    ConvertIntToDecimalStringN(gStringVar3, 1, STR_CONV_MODE_LEADING_ZEROS, DEBUG_NUMBER_DIGITS_ITEMS);
    StringCopyPadded(gStringVar1, sSENames[0], CHAR_SPACE, 35);
    StringExpandPlaceholders(gStringVar4, sDebugText_Sound_SFX_ID);
    AddTextPrinterParameterized(windowId, DEBUG_MENU_FONT, gStringVar4, 1, 1, 0, NULL);

    Debug_BeginPreview(taskId);

    gTasks[taskId].func = DebugAction_Sound_SE_SelectId;
    Debug_ResetPicker(&gTasks[taskId], 1);
}

static void DebugAction_Sound_SE_SelectId(u8 taskId)
{
    if (Debug_AdjustPicker(&gTasks[taskId], 1, END_SE))
    {
        StringCopy(gStringVar2, gText_DigitIndicator[gTasks[taskId].tDigit]);
        StringCopyPadded(gStringVar1, sSENames[gTasks[taskId].tInput-1], CHAR_SPACE, 35);
        ConvertIntToDecimalStringN(gStringVar3, gTasks[taskId].tInput, STR_CONV_MODE_LEADING_ZEROS, DEBUG_NUMBER_DIGITS_ITEMS);
        StringExpandPlaceholders(gStringVar4, sDebugText_Sound_SFX_ID);
        AddTextPrinterParameterized(gTasks[taskId].tSubWindowId, DEBUG_MENU_FONT, gStringVar4, 1, 1, 0, NULL);
    }

    if (JOY_NEW(A_BUTTON))
    {
        u16 id = gTasks[taskId].tInput;
        if (id == 261 || id == 262) // Unused slot in the audio table.
            return;
        Debug_StopPreview(taskId);
        gTasks[taskId].tCurrentSong = gTasks[taskId].tInput;
        m4aSongNumStart(gTasks[taskId].tInput);
    }
    else if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        Debug_StopPreview(taskId);
        Debug_ClosePreview(taskId);
    }
    else if (JOY_NEW(START_BUTTON))
    {
        Debug_StopPreview(taskId);
    }
}

static void DebugAction_Sound_MUS(u8 taskId)
{
    u8 windowId;

    windowId = Debug_OpenPicker(taskId, &sDebugMenuWindowTemplateSound);
    if (windowId == WINDOW_NONE)
        return;

    CopyWindowToVram(windowId, COPYWIN_FULL);

    // Display initial song
    StringCopy(gStringVar2, gText_DigitIndicator[0]);
    ConvertIntToDecimalStringN(gStringVar3, START_MUS, STR_CONV_MODE_LEADING_ZEROS, DEBUG_NUMBER_DIGITS_ITEMS);
    StringCopyPadded(gStringVar1, sBGMNames[0], CHAR_SPACE, 35);
    StringExpandPlaceholders(gStringVar4, sDebugText_Sound_Music_ID);
    AddTextPrinterParameterized(windowId, DEBUG_MENU_FONT, gStringVar4, 1, 1, 0, NULL);

    Debug_BeginPreview(taskId);

    gTasks[taskId].func = DebugAction_Sound_MUS_SelectId;
    Debug_ResetPicker(&gTasks[taskId], START_MUS);
}

static void DebugAction_Sound_MUS_SelectId(u8 taskId)
{
    if (Debug_AdjustPicker(&gTasks[taskId], START_MUS, END_MUS))
    {
        StringCopy(gStringVar2, gText_DigitIndicator[gTasks[taskId].tDigit]);
        StringCopyPadded(gStringVar1, sBGMNames[gTasks[taskId].tInput-START_MUS], CHAR_SPACE, 35);
        ConvertIntToDecimalStringN(gStringVar3, gTasks[taskId].tInput, STR_CONV_MODE_LEADING_ZEROS, DEBUG_NUMBER_DIGITS_ITEMS);
        StringExpandPlaceholders(gStringVar4, sDebugText_Sound_Music_ID);
        AddTextPrinterParameterized(gTasks[taskId].tSubWindowId, DEBUG_MENU_FONT, gStringVar4, 1, 1, 0, NULL);
    }

    if (JOY_NEW(A_BUTTON))
    {
        u16 id = gTasks[taskId].tInput;
        if (id == 538) // Unused slot in the audio table.
            return;
        Debug_StopPreview(taskId);
        gTasks[taskId].tCurrentSong = gTasks[taskId].tInput;
        m4aSongNumStart(gTasks[taskId].tInput);
    }
    else if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        Debug_ClosePreview(taskId);
    }
    else if (JOY_NEW(START_BUTTON))
    {
        Debug_StopPreview(taskId);
    }
}

#undef tCurrentSong
#undef tMapSong

#undef tMenuTaskId
#undef tWindowId
#undef tSubWindowId
#undef tInput
#undef tDigit

#define SOUND_LIST_BGM \
    X(MUS_LITTLEROOT_TEST) \
    X(MUS_GSC_ROUTE38) \
    X(MUS_CAUGHT) \
    X(MUS_VICTORY_WILD) \
    X(MUS_VICTORY_GYM_LEADER) \
    X(MUS_VICTORY_LEAGUE) \
    X(MUS_C_COMM_CENTER) \
    X(MUS_GSC_PEWTER) \
    X(MUS_C_VS_LEGEND_BEAST) \
    X(MUS_ROUTE101) \
    X(MUS_ROUTE110) \
    X(MUS_ROUTE120) \
    X(MUS_PETALBURG) \
    X(MUS_OLDALE) \
    X(MUS_GYM) \
    X(MUS_SURF) \
    X(MUS_PETALBURG_WOODS) \
    X(MUS_LEVEL_UP) \
    X(MUS_HEAL) \
    X(MUS_OBTAIN_BADGE) \
    X(MUS_OBTAIN_ITEM) \
    X(MUS_EVOLVED) \
    X(MUS_OBTAIN_TMHM) \
    X(MUS_LILYCOVE_MUSEUM) \
    X(MUS_ROUTE122) \
    X(MUS_OCEANIC_MUSEUM) \
    X(MUS_EVOLUTION_INTRO) \
    X(MUS_EVOLUTION) \
    X(MUS_MOVE_DELETED) \
    X(MUS_ENCOUNTER_GIRL) \
    X(MUS_ENCOUNTER_MALE) \
    X(MUS_ABANDONED_SHIP) \
    X(MUS_FORTREE) \
    X(MUS_BIRCH_LAB) \
    X(MUS_B_TOWER_RS) \
    X(MUS_ENCOUNTER_SWIMMER) \
    X(MUS_CAVE_OF_ORIGIN) \
    X(MUS_OBTAIN_BERRY) \
    X(MUS_AWAKEN_LEGEND) \
    X(MUS_SLOTS_JACKPOT) \
    X(MUS_SLOTS_WIN) \
    X(MUS_TOO_BAD) \
    X(MUS_ROULETTE) \
    X(MUS_LINK_CONTEST_P1) \
    X(MUS_LINK_CONTEST_P2) \
    X(MUS_LINK_CONTEST_P3) \
    X(MUS_LINK_CONTEST_P4) \
    X(MUS_ENCOUNTER_RICH) \
    X(MUS_VERDANTURF) \
    X(MUS_RUSTBORO) \
    X(MUS_POKE_CENTER) \
    X(MUS_ROUTE104) \
    X(MUS_ROUTE119) \
    X(MUS_CYCLING) \
    X(MUS_POKE_MART) \
    X(MUS_LITTLEROOT) \
    X(MUS_MT_CHIMNEY) \
    X(MUS_ENCOUNTER_FEMALE) \
    X(MUS_LILYCOVE) \
    X(MUS_ROUTE111) \
    X(MUS_HELP) \
    X(MUS_UNDERWATER) \
    X(MUS_VICTORY_TRAINER) \
    X(MUS_TITLE) \
    X(MUS_INTRO) \
    X(MUS_ENCOUNTER_MAY) \
    X(MUS_ENCOUNTER_INTENSE) \
    X(MUS_ENCOUNTER_COOL) \
    X(MUS_ROUTE113) \
    X(MUS_ENCOUNTER_AQUA) \
    X(MUS_FOLLOW_ME) \
    X(MUS_ENCOUNTER_BRENDAN) \
    X(MUS_EVER_GRANDE) \
    X(MUS_ENCOUNTER_SUSPICIOUS) \
    X(MUS_VICTORY_AQUA_MAGMA) \
    X(MUS_CABLE_CAR) \
    X(MUS_GAME_CORNER) \
    X(MUS_DEWFORD) \
    X(MUS_SAFARI_ZONE) \
    X(MUS_VICTORY_ROAD) \
    X(MUS_AQUA_MAGMA_HIDEOUT) \
    X(MUS_SAILING) \
    X(MUS_MT_PYRE) \
    X(MUS_SLATEPORT) \
    X(MUS_MT_PYRE_EXTERIOR) \
    X(MUS_SCHOOL) \
    X(MUS_HALL_OF_FAME) \
    X(MUS_FALLARBOR) \
    X(MUS_SEALED_CHAMBER) \
    X(MUS_CONTEST_WINNER) \
    X(MUS_CONTEST) \
    X(MUS_ENCOUNTER_MAGMA) \
    X(MUS_INTRO_BATTLE) \
    X(MUS_ABNORMAL_WEATHER) \
    X(MUS_WEATHER_GROUDON) \
    X(MUS_SOOTOPOLIS) \
    X(MUS_CONTEST_RESULTS) \
    X(MUS_HALL_OF_FAME_ROOM) \
    X(MUS_TRICK_HOUSE) \
    X(MUS_ENCOUNTER_TWINS) \
    X(MUS_ENCOUNTER_ELITE_FOUR) \
    X(MUS_ENCOUNTER_HIKER) \
    X(MUS_CONTEST_LOBBY) \
    X(MUS_ENCOUNTER_INTERVIEWER) \
    X(MUS_ENCOUNTER_CHAMPION) \
    X(MUS_CREDITS) \
    X(MUS_END) \
    X(MUS_B_FRONTIER) \
    X(MUS_B_ARENA) \
    X(MUS_OBTAIN_B_POINTS) \
    X(MUS_REGISTER_MATCH_CALL) \
    X(MUS_B_PYRAMID) \
    X(MUS_B_PYRAMID_TOP) \
    X(MUS_B_PALACE) \
    X(MUS_RAYQUAZA_APPEARS) \
    X(MUS_B_TOWER) \
    X(MUS_OBTAIN_SYMBOL) \
    X(MUS_B_DOME) \
    X(MUS_B_PIKE) \
    X(MUS_B_FACTORY) \
    X(MUS_VS_RAYQUAZA) \
    X(MUS_VS_FRONTIER_BRAIN) \
    X(MUS_VS_MEW) \
    X(MUS_B_DOME_LOBBY) \
    X(MUS_VS_WILD) \
    X(MUS_VS_AQUA_MAGMA) \
    X(MUS_VS_TRAINER) \
    X(MUS_VS_GYM_LEADER) \
    X(MUS_VS_CHAMPION) \
    X(MUS_VS_REGI) \
    X(MUS_VS_KYOGRE_GROUDON) \
    X(MUS_VS_RIVAL) \
    X(MUS_VS_ELITE_FOUR) \
    X(MUS_VS_AQUA_MAGMA_LEADER) \
    X(MUS_RG_FOLLOW_ME) \
    X(MUS_RG_GAME_CORNER) \
    X(MUS_RG_ROCKET_HIDEOUT) \
    X(MUS_RG_GYM) \
    X(MUS_RG_JIGGLYPUFF) \
    X(MUS_RG_INTRO_FIGHT) \
    X(MUS_RG_TITLE) \
    X(MUS_RG_CINNABAR) \
    X(MUS_RG_LAVENDER) \
    X(MUS_RG_HEAL) \
    X(MUS_RG_CYCLING) \
    X(MUS_RG_ENCOUNTER_ROCKET) \
    X(MUS_RG_ENCOUNTER_GIRL) \
    X(MUS_RG_ENCOUNTER_BOY) \
    X(MUS_RG_HALL_OF_FAME) \
    X(MUS_RG_VIRIDIAN_FOREST) \
    X(MUS_RG_MT_MOON) \
    X(MUS_RG_POKE_MANSION) \
    X(MUS_RG_CREDITS) \
    X(MUS_RG_ROUTE1) \
    X(MUS_RG_ROUTE24) \
    X(MUS_RG_ROUTE3) \
    X(MUS_RG_ROUTE11) \
    X(MUS_RG_VICTORY_ROAD) \
    X(MUS_RG_VS_GYM_LEADER) \
    X(MUS_RG_VS_TRAINER) \
    X(MUS_RG_VS_WILD) \
    X(MUS_RG_VS_CHAMPION) \
    X(MUS_RG_PALLET) \
    X(MUS_RG_OAK_LAB) \
    X(MUS_RG_OAK) \
    X(MUS_RG_POKE_CENTER) \
    X(MUS_RG_SS_ANNE) \
    X(MUS_RG_SURF) \
    X(MUS_RG_POKE_TOWER) \
    X(MUS_RG_SILPH) \
    X(MUS_RG_FUCHSIA) \
    X(MUS_RG_CELADON) \
    X(MUS_RG_VICTORY_TRAINER) \
    X(MUS_RG_VICTORY_WILD) \
    X(MUS_RG_VICTORY_GYM_LEADER) \
    X(MUS_RG_VERMILLION) \
    X(MUS_RG_PEWTER) \
    X(MUS_RG_ENCOUNTER_RIVAL) \
    X(MUS_RG_RIVAL_EXIT) \
    X(MUS_RG_DEX_RATING) \
    X(MUS_RG_OBTAIN_KEY_ITEM) \
    X(MUS_RG_CAUGHT_INTRO) \
    X(MUS_RG_PHOTO) \
    X(MUS_RG_GAME_FREAK) \
    X(MUS_RG_CAUGHT) \
    X(MUS_RG_NEW_GAME_INSTRUCT) \
    X(MUS_RG_NEW_GAME_INTRO) \
    X(MUS_RG_NEW_GAME_EXIT) \
    X(MUS_UNUSED_538) \
    X(MUS_RG_UNION_ROOM) \
    X(MUS_RG_NET_CENTER) \
    X(MUS_RG_MYSTERY_GIFT) \
    X(MUS_RG_BERRY_PICK) \
    X(MUS_RG_SEVII_CAVE) \
    X(MUS_RG_TEACHY_TV_SHOW) \
    X(MUS_RG_SEVII_ROUTE) \
    X(MUS_RG_SEVII_DUNGEON) \
    X(MUS_RG_SEVII_123) \
    X(MUS_RG_SEVII_45) \
    X(MUS_RG_SEVII_67) \
    X(MUS_RG_POKE_FLUTE) \
    X(MUS_RG_VS_DEOXYS) \
    X(MUS_RG_VS_MEWTWO) \
    X(MUS_RG_VS_LEGEND) \
    X(MUS_RG_ENCOUNTER_GYM_LEADER) \
    X(MUS_RG_ENCOUNTER_DEOXYS) \
    X(MUS_RG_TRAINER_TOWER) \
    X(MUS_RG_SLOW_PALLET) \
    X(MUS_RG_TEACHY_TV_MENU) \
    X(PH_TRAP_BLEND) \
    X(PH_TRAP_HELD) \
    X(PH_TRAP_SOLO) \
    X(PH_FACE_BLEND) \
    X(PH_FACE_HELD) \
    X(PH_FACE_SOLO) \
    X(PH_CLOTH_BLEND) \
    X(PH_CLOTH_HELD) \
    X(PH_CLOTH_SOLO) \
    X(PH_DRESS_BLEND) \
    X(PH_DRESS_HELD) \
    X(PH_DRESS_SOLO) \
    X(PH_FLEECE_BLEND) \
    X(PH_FLEECE_HELD) \
    X(PH_FLEECE_SOLO) \
    X(PH_KIT_BLEND) \
    X(PH_KIT_HELD) \
    X(PH_KIT_SOLO) \
    X(PH_PRICE_BLEND) \
    X(PH_PRICE_HELD) \
    X(PH_PRICE_SOLO) \
    X(PH_LOT_BLEND) \
    X(PH_LOT_HELD) \
    X(PH_LOT_SOLO) \
    X(PH_GOAT_BLEND) \
    X(PH_GOAT_HELD) \
    X(PH_GOAT_SOLO) \
    X(PH_THOUGHT_BLEND) \
    X(PH_THOUGHT_HELD) \
    X(PH_THOUGHT_SOLO) \
    X(PH_CHOICE_BLEND) \
    X(PH_CHOICE_HELD) \
    X(PH_CHOICE_SOLO) \
    X(PH_MOUTH_BLEND) \
    X(PH_MOUTH_HELD) \
    X(PH_MOUTH_SOLO) \
    X(PH_FOOT_BLEND) \
    X(PH_FOOT_HELD) \
    X(PH_FOOT_SOLO) \
    X(PH_GOOSE_BLEND) \
    X(PH_GOOSE_HELD) \
    X(PH_GOOSE_SOLO) \
    X(PH_STRUT_BLEND) \
    X(PH_STRUT_HELD) \
    X(PH_STRUT_SOLO) \
    X(PH_CURE_BLEND) \
    X(PH_CURE_HELD) \
    X(PH_CURE_SOLO) \
    X(PH_NURSE_BLEND) \
    X(PH_NURSE_HELD) \
    X(PH_NURSE_SOLO) \
    X(MUS_HG_VS_WILD) \
    X(MUS_HG_VS_TRAINER) \
    X(MUS_HG_VS_TRAINER_KANTO) \
    X(MUS_HG_VS_GYM_LEADER) \
    X(MUS_HG_VS_GYM_LEADER_KANTO) \
    X(MUS_HG_VS_CHAMPION) \
    X(MUS_HG_VS_FRONTIER_BRAIN) \
    X(MUS_HG_VICTORY_FRONTIER_BRAIN) \
    X(MUS_HG_VICTORY_TRAINER) \
    X(MUS_HG_VICTORY_GYM_LEADER) \
    X(MUS_HG_VS_RIVAL) \
    X(MUS_HG_VS_ROCKET) \
    X(MUS_HG_VS_SUICUNE) \
    X(MUS_HG_VS_ENTEI) \
    X(MUS_HG_VS_RAIKOU) \
    X(MUS_HG_VS_HO_OH) \
    X(MUS_HG_VS_LUGIA) \
    X(MUS_HG_ROUTE29) \
    X(MUS_HG_ROUTE30) \
    X(MUS_HG_ROUTE34) \
    X(MUS_HG_ROUTE38) \
    X(MUS_HG_ROUTE42) \
    X(MUS_HG_ROUTE47) \
    X(MUS_HG_ICE_PATH) \
    X(MUS_HG_ENCOUNTER_RIVAL) \
    X(MUS_HG_ENCOUNTER_GIRL_1) \
    X(MUS_HG_ENCOUNTER_BOY_1) \
    X(MUS_HG_ENCOUNTER_SUSPICIOUS_1) \
    X(MUS_HG_ENCOUNTER_SAGE) \
    X(MUS_HG_ENCOUNTER_KIMONO_GIRL) \
    X(MUS_HG_ENCOUNTER_ROCKET) \
    X(MUS_HG_ENCOUNTER_GIRL_2) \
    X(MUS_HG_ENCOUNTER_BOY_2) \
    X(MUS_HG_ENCOUNTER_SUSPICIOUS_2) \
    X(MUS_HG_TITLE) \
    X(MUS_HG_CREDITS) \
    X(MUS_HG_END) \
    X(MUS_HG_NEW_BARK) \
    X(MUS_HG_NATIONAL_PARK) \
    X(MUS_HG_DANCE_THEATER) \
    X(MUS_HG_GAME_CORNER) \
    X(MUS_HG_GAME_CORNER_WIN) \
    X(MUS_HG_TEAM_ROCKET_HQ) \
    X(MUS_HG_BUG_CONTEST_PREP) \
    X(MUS_HG_BUG_CATCHING_CONTEST) \
    X(MUS_HG_BUG_CONTEST_1ST_PLACE) \
    X(MUS_HG_BUG_CONTEST_2ND_PLACE) \
    X(MUS_HG_BUG_CONTEST_3RD_PLACE) \
    X(MUS_HG_ROCKET_TAKEOVER) \
    X(MUS_HG_ELM_LAB) \
    X(MUS_HG_KIMONO_GIRL) \
    X(MUS_HG_CARD_FLIP) \
    X(MUS_HG_CARD_FLIP_GAME_OVER) \
    X(MUS_HG_B_ARCADE) \
    X(MUS_HG_B_CASTLE) \
    X(MUS_HG_B_FACTORY) \
    X(MUS_HG_B_HALL) \
    X(MUS_HG_B_TOWER) \
    X(MUS_HG_B_TOWER_RECEPTION) \
    X(MUS_HG_EVOLUTION) \
    X(MUS_HG_EVOLVED) \
    X(MUS_HG_GYM) \
    X(MUS_HG_LEVEL_UP) \
    X(MUS_HG_MAGNET_TRAIN) \
    X(MUS_HG_SINJOU_RUINS) \
    X(MUS_HG_VICTORY_WILD) \
    X(MUS_DP_ROUTE201_DAY) \
    X(MUS_DP_ROUTE203_DAY) \
    X(MUS_DP_ROUTE205_DAY) \
    X(MUS_DP_ROUTE206_DAY) \
    X(MUS_DP_ROUTE209_DAY) \
    X(MUS_DP_ROUTE210_DAY) \
    X(MUS_DP_ROUTE216_DAY) \
    X(MUS_DP_ROUTE228_DAY) \
    X(MUS_DP_ETERNA_FOREST) \
    X(MUS_DP_MT_CORONET) \
    X(MUS_DP_SPEAR_PILLAR) \
    X(MUS_DP_LAKE_CAVERNS) \
    X(MUS_DP_TITLE) \
    X(MUS_DP_VS_WILD) \
    X(MUS_DP_VS_GYM_LEADER) \
    X(MUS_DP_VS_UXIE_MESPRIT_AZELF) \
    X(MUS_DP_VS_TRAINER) \
    X(MUS_DP_VS_GALACTIC_BOSS) \
    X(MUS_DP_VS_DIALGA_PALKIA) \
    X(MUS_DP_VS_CHAMPION) \
    X(MUS_DP_VS_GALACTIC) \
    X(MUS_DP_VS_RIVAL) \
    X(MUS_DP_VS_ARCEUS) \
    X(MUS_DP_VS_LEGEND) \
    X(MUS_DP_VS_GALACTIC_COMMANDER) \
    X(MUS_DP_VS_ELITE_FOUR) \
    X(MUS_DP_ENCOUNTER_BOY) \
    X(MUS_DP_ENCOUNTER_TWINS) \
    X(MUS_DP_ENCOUNTER_INTENSE) \
    X(MUS_DP_ENCOUNTER_GALACTIC) \
    X(MUS_DP_ENCOUNTER_LADY) \
    X(MUS_DP_ENCOUNTER_HIKER) \
    X(MUS_DP_ENCOUNTER_RICH) \
    X(MUS_DP_ENCOUNTER_SAILOR) \
    X(MUS_DP_ENCOUNTER_SUSPICIOUS) \
    X(MUS_DP_ENCOUNTER_ACE_TRAINER) \
    X(MUS_DP_ENCOUNTER_GIRL) \
    X(MUS_DP_ENCOUNTER_CYCLIST) \
    X(MUS_DP_ENCOUNTER_ARTIST) \
    X(MUS_DP_ENCOUNTER_ELITE_FOUR) \
    X(MUS_DP_ENCOUNTER_CHAMPION) \
    X(MUS_DP_VICTORY_WILD) \
    X(MUS_DP_VICTORY_TRAINER) \
    X(MUS_DP_VICTORY_GYM_LEADER) \
    X(MUS_DP_VICTORY_CHAMPION) \
    X(MUS_DP_VICTORY_GALACTIC) \
    X(MUS_DP_VICTORY_ELITE_FOUR) \
    X(MUS_DP_HALL_OF_ORIGIN) \
    X(MUS_DP_FLOAROMA_DAY) \
    X(MUS_DP_HALL_OF_FAME) \
    X(MUS_DP_HEAL) \
    X(MUS_DP_FIGHT_AREA_DAY) \
    X(MUS_DP_INSIDE_POKEMON_LEAGUE) \
    X(MUS_DP_SANDGEM_DAY) \
    X(MUS_DP_SNOWPOINT_DAY) \
    X(MUS_DP_SOLACEON_DAY) \
    X(MUS_DP_UNDERGROUND) \
    X(MUS_DP_GYM) \
    X(MUS_DP_EVOLUTION) \
    X(MUS_DP_EVOLVED) \
    X(MUS_DP_GTS) \
    X(MUS_DP_LAKE) \
    X(MUS_DP_LEVEL_UP) \
    X(MUS_DP_LEGEND_APPEARS) \
    X(MUS_DP_GALACTIC_ETERNA_BUILDING) \
    X(MUS_DP_GALACTIC_HQ) \
    X(MUS_DP_GALACTIC_HQ_BASEMENT) \
    X(MUS_DP_AMITY_SQUARE) \
    X(MUS_DP_OLD_CHATEAU) \
    X(MUS_DP_ROWAN) \
    X(MUS_DP_OREBURGH_MINE) \
    X(MUS_PL_MYSTERY_GIFT) \
    X(MUS_PL_VS_GIRATINA) \
    X(MUS_PL_DISTORTION_WORLD) \
    X(MUS_PL_LOOKER) \
    X(MUS_PL_VS_REGI) \
    X(MUS_MOVE_DELETED_SLOW) \
    X(MUS_DEBUG_TEST) \

#define SOUND_LIST_SE \
    X(SE_USE_ITEM) \
    X(SE_PC_LOGIN) \
    X(SE_PC_OFF) \
    X(SE_PC_ON) \
    X(SE_SELECT) \
    X(SE_WIN_OPEN) \
    X(SE_WALL_HIT) \
    X(SE_DOOR) \
    X(SE_EXIT) \
    X(SE_LEDGE) \
    X(SE_BIKE_BELL) \
    X(SE_NOT_EFFECTIVE) \
    X(SE_EFFECTIVE) \
    X(SE_SUPER_EFFECTIVE) \
    X(SE_BALL_OPEN) \
    X(SE_FAINT) \
    X(SE_FLEE) \
    X(SE_SLIDING_DOOR) \
    X(SE_SHIP) \
    X(SE_BANG) \
    X(SE_PIN) \
    X(SE_BOO) \
    X(SE_BALL) \
    X(SE_CONTEST_PLACE) \
    X(SE_A) \
    X(SE_I) \
    X(SE_U) \
    X(SE_E) \
    X(SE_O) \
    X(SE_N) \
    X(SE_SUCCESS) \
    X(SE_FAILURE) \
    X(SE_EXP) \
    X(SE_BIKE_HOP) \
    X(SE_SWITCH) \
    X(SE_CLICK) \
    X(SE_FU_ZAKU) \
    X(SE_CONTEST_CONDITION_LOSE) \
    X(SE_LAVARIDGE_FALL_WARP) \
    X(SE_ICE_STAIRS) \
    X(SE_ICE_BREAK) \
    X(SE_ICE_CRACK) \
    X(SE_FALL) \
    X(SE_UNLOCK) \
    X(SE_WARP_IN) \
    X(SE_WARP_OUT) \
    X(SE_REPEL) \
    X(SE_ROTATING_GATE) \
    X(SE_TRUCK_MOVE) \
    X(SE_TRUCK_STOP) \
    X(SE_TRUCK_UNLOAD) \
    X(SE_TRUCK_DOOR) \
    X(SE_BERRY_BLENDER) \
    X(SE_CARD) \
    X(SE_SAVE) \
    X(SE_BALL_BOUNCE_1) \
    X(SE_BALL_BOUNCE_2) \
    X(SE_BALL_BOUNCE_3) \
    X(SE_BALL_BOUNCE_4) \
    X(SE_BALL_TRADE) \
    X(SE_BALL_THROW) \
    X(SE_NOTE_C) \
    X(SE_NOTE_D) \
    X(SE_NOTE_E) \
    X(SE_NOTE_F) \
    X(SE_NOTE_G) \
    X(SE_NOTE_A) \
    X(SE_NOTE_B) \
    X(SE_NOTE_C_HIGH) \
    X(SE_PUDDLE) \
    X(SE_BRIDGE_WALK) \
    X(SE_ITEMFINDER) \
    X(SE_DING_DONG) \
    X(SE_BALLOON_RED) \
    X(SE_BALLOON_BLUE) \
    X(SE_BALLOON_YELLOW) \
    X(SE_BREAKABLE_DOOR) \
    X(SE_MUD_BALL) \
    X(SE_FIELD_POISON) \
    X(SE_ESCALATOR) \
    X(SE_THUNDERSTORM) \
    X(SE_THUNDERSTORM_STOP) \
    X(SE_DOWNPOUR) \
    X(SE_DOWNPOUR_STOP) \
    X(SE_RAIN) \
    X(SE_RAIN_STOP) \
    X(SE_THUNDER) \
    X(SE_THUNDER2) \
    X(SE_ELEVATOR) \
    X(SE_LOW_HEALTH) \
    X(SE_EXP_MAX) \
    X(SE_ROULETTE_BALL) \
    X(SE_ROULETTE_BALL2) \
    X(SE_TAILLOW_WING_FLAP) \
    X(SE_SHOP) \
    X(SE_CONTEST_HEART) \
    X(SE_CONTEST_CURTAIN_RISE) \
    X(SE_CONTEST_CURTAIN_FALL) \
    X(SE_CONTEST_ICON_CHANGE) \
    X(SE_CONTEST_ICON_CLEAR) \
    X(SE_CONTEST_MONS_TURN) \
    X(SE_SHINY) \
    X(SE_INTRO_BLAST) \
    X(SE_MUGSHOT) \
    X(SE_APPLAUSE) \
    X(SE_VEND) \
    X(SE_ORB) \
    X(SE_DEX_SCROLL) \
    X(SE_DEX_PAGE) \
    X(SE_POKENAV_ON) \
    X(SE_POKENAV_OFF) \
    X(SE_DEX_SEARCH) \
    X(SE_EGG_HATCH) \
    X(SE_BALL_TRAY_ENTER) \
    X(SE_BALL_TRAY_BALL) \
    X(SE_BALL_TRAY_EXIT) \
    X(SE_GLASS_FLUTE) \
    X(SE_M_THUNDERBOLT) \
    X(SE_M_THUNDERBOLT2) \
    X(SE_M_HARDEN) \
    X(SE_M_NIGHTMARE) \
    X(SE_M_VITAL_THROW) \
    X(SE_M_VITAL_THROW2) \
    X(SE_M_BUBBLE) \
    X(SE_M_BUBBLE2) \
    X(SE_M_BUBBLE3) \
    X(SE_M_RAIN_DANCE) \
    X(SE_M_CUT) \
    X(SE_M_STRING_SHOT) \
    X(SE_M_STRING_SHOT2) \
    X(SE_M_ROCK_THROW) \
    X(SE_M_GUST) \
    X(SE_M_GUST2) \
    X(SE_M_DOUBLE_SLAP) \
    X(SE_M_DOUBLE_TEAM) \
    X(SE_M_RAZOR_WIND) \
    X(SE_M_ICY_WIND) \
    X(SE_M_THUNDER_WAVE) \
    X(SE_M_COMET_PUNCH) \
    X(SE_M_MEGA_KICK) \
    X(SE_M_MEGA_KICK2) \
    X(SE_M_CRABHAMMER) \
    X(SE_M_JUMP_KICK) \
    X(SE_M_FLAME_WHEEL) \
    X(SE_M_FLAME_WHEEL2) \
    X(SE_M_FLAMETHROWER) \
    X(SE_M_FIRE_PUNCH) \
    X(SE_M_TOXIC) \
    X(SE_M_SACRED_FIRE) \
    X(SE_M_SACRED_FIRE2) \
    X(SE_M_EMBER) \
    X(SE_M_TAKE_DOWN) \
    X(SE_M_BLIZZARD) \
    X(SE_M_BLIZZARD2) \
    X(SE_M_SCRATCH) \
    X(SE_M_VICEGRIP) \
    X(SE_M_WING_ATTACK) \
    X(SE_M_FLY) \
    X(SE_M_SAND_ATTACK) \
    X(SE_M_RAZOR_WIND2) \
    X(SE_M_BITE) \
    X(SE_M_HEADBUTT) \
    X(SE_M_SURF) \
    X(SE_M_HYDRO_PUMP) \
    X(SE_M_WHIRLPOOL) \
    X(SE_M_HORN_ATTACK) \
    X(SE_M_TAIL_WHIP) \
    X(SE_M_MIST) \
    X(SE_M_POISON_POWDER) \
    X(SE_M_BIND) \
    X(SE_M_DRAGON_RAGE) \
    X(SE_M_SING) \
    X(SE_M_PERISH_SONG) \
    X(SE_M_PAY_DAY) \
    X(SE_M_DIG) \
    X(SE_M_DIZZY_PUNCH) \
    X(SE_M_SELF_DESTRUCT) \
    X(SE_M_EXPLOSION) \
    X(SE_M_ABSORB_2) \
    X(SE_M_ABSORB) \
    X(SE_M_SCREECH) \
    X(SE_M_BUBBLE_BEAM) \
    X(SE_M_BUBBLE_BEAM2) \
    X(SE_M_SUPERSONIC) \
    X(SE_M_BELLY_DRUM) \
    X(SE_M_METRONOME) \
    X(SE_M_BONEMERANG) \
    X(SE_M_LICK) \
    X(SE_M_PSYBEAM) \
    X(SE_M_FAINT_ATTACK) \
    X(SE_M_SWORDS_DANCE) \
    X(SE_M_LEER) \
    X(SE_M_SWAGGER) \
    X(SE_M_SWAGGER2) \
    X(SE_M_HEAL_BELL) \
    X(SE_M_CONFUSE_RAY) \
    X(SE_M_SNORE) \
    X(SE_M_BRICK_BREAK) \
    X(SE_M_GIGA_DRAIN) \
    X(SE_M_PSYBEAM2) \
    X(SE_M_SOLAR_BEAM) \
    X(SE_M_PETAL_DANCE) \
    X(SE_M_TELEPORT) \
    X(SE_M_MINIMIZE) \
    X(SE_M_SKETCH) \
    X(SE_M_SWIFT) \
    X(SE_M_REFLECT) \
    X(SE_M_BARRIER) \
    X(SE_M_DETECT) \
    X(SE_M_LOCK_ON) \
    X(SE_M_MOONLIGHT) \
    X(SE_M_CHARM) \
    X(SE_M_CHARGE) \
    X(SE_M_STRENGTH) \
    X(SE_M_HYPER_BEAM) \
    X(SE_M_WATERFALL) \
    X(SE_M_REVERSAL) \
    X(SE_M_ACID_ARMOR) \
    X(SE_M_SANDSTORM) \
    X(SE_M_TRI_ATTACK) \
    X(SE_M_TRI_ATTACK2) \
    X(SE_M_ENCORE) \
    X(SE_M_ENCORE2) \
    X(SE_M_BATON_PASS) \
    X(SE_M_MILK_DRINK) \
    X(SE_M_ATTRACT) \
    X(SE_M_ATTRACT2) \
    X(SE_M_MORNING_SUN) \
    X(SE_M_FLATTER) \
    X(SE_M_SAND_TOMB) \
    X(SE_M_GRASSWHISTLE) \
    X(SE_M_SPIT_UP) \
    X(SE_M_DIVE) \
    X(SE_M_EARTHQUAKE) \
    X(SE_M_TWISTER) \
    X(SE_M_SWEET_SCENT) \
    X(SE_M_YAWN) \
    X(SE_M_SKY_UPPERCUT) \
    X(SE_M_STAT_INCREASE) \
    X(SE_M_HEAT_WAVE) \
    X(SE_M_UPROAR) \
    X(SE_M_HAIL) \
    X(SE_M_COSMIC_POWER) \
    X(SE_M_TEETER_DANCE) \
    X(SE_M_STAT_DECREASE) \
    X(SE_M_HAZE) \
    X(SE_M_HYPER_BEAM2) \
    X(SE_RG_DOOR) \
    X(SE_RG_CARD_FLIP) \
    X(SE_RG_CARD_FLIPPING) \
    X(SE_RG_CARD_OPEN) \
    X(SE_RG_BAG_CURSOR) \
    X(SE_RG_BAG_POCKET) \
    X(SE_RG_BALL_CLICK) \
    X(SE_RG_SHOP) \
    X(SE_RG_SS_ANNE_HORN) \
    X(SE_RG_HELP_OPEN) \
    X(SE_RG_HELP_CLOSE) \
    X(SE_RG_HELP_ERROR) \
    X(SE_RG_DEOXYS_MOVE) \
    X(SE_UNUSED_261) \
    X(SE_UNUSED_262) \
    X(SE_POKENAV_CALL) \
    X(SE_POKENAV_HANG_UP) \
    X(SE_ARENA_TIMEUP1) \
    X(SE_ARENA_TIMEUP2) \
    X(SE_PIKE_CURTAIN_CLOSE) \
    X(SE_PIKE_CURTAIN_OPEN) \
    X(SE_SUDOWOODO_SHAKE) \
    X(SE_LOW_HEALTH_LOOPING) \

// Create BGM list
#define X(songId) static const u8 sBGMName_##songId[] = _(#songId);
SOUND_LIST_BGM
#undef X

#define X(songId) sBGMName_##songId,
static const u8 *const sBGMNames[] =
{
SOUND_LIST_BGM
};
#undef X

// Create SE list
#define X(songId) static const u8 sSEName_##songId[] = _(#songId);
SOUND_LIST_SE
#undef X

#define X(songId) sSEName_##songId,
static const u8 *const sSENames[] =
{
SOUND_LIST_SE
};
#undef X

// Keep the names indexed exactly like sound/song_table.inc, including
// the unused entries. Scrolling to the last ID used to read past both lists.
STATIC_ASSERT(ARRAY_COUNT(sSENames) == END_SE, DebugSoundEffectIds);
STATIC_ASSERT(ARRAY_COUNT(sBGMNames) == END_MUS - START_MUS + 1, DebugMusicIds);

// *******************************
// Actions Party/Boxes

static void DebugAction_PartyBoxes_AccessPC(u8 taskId)
{
    Debug_DestroyMenu_Full_Script(taskId, EventScript_PC);
}

static void DebugAction_PartyBoxes_HatchAnEgg(u8 taskId)
{
    Debug_DestroyMenu_Full_Script(taskId, Debug_HatchAnEgg);
}

static void DebugAction_PartyBoxes_HealParty(u8 taskId)
{
    PlaySE(SE_USE_ITEM);
    HealPlayerParty();
    ScriptContext_Enable();
    Debug_DestroyMenu_Full(taskId);
}

static void DebugAction_PartyBoxes_PoisonMons(u8 taskId)
{
    int i;
    for (i = 0; i < PARTY_SIZE; i++)
    {
        if (GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, 0)
            && GetMonData(&gPlayerParty[i], MON_DATA_SPECIES_OR_EGG, NULL) != SPECIES_NONE  /* MON_DATA_ACCESS */
            && GetMonData(&gPlayerParty[i], MON_DATA_SPECIES_OR_EGG, NULL) != SPECIES_EGG)
        {
            u32 curStatus = STATUS1_POISON;
            SetMonData(&gPlayerParty[i], MON_DATA_STATUS, &curStatus);
        }
    }
    PlaySE(SE_FIELD_POISON);
    ScriptContext_Enable();
    Debug_DestroyMenu_Full(taskId);
}

static void DebugAction_PartyBoxes_ClearBoxes(u8 taskId)
{
    ResetPokemonStorageSystem();
    Debug_DestroyMenu_Full(taskId);
    ScriptContext_Enable();
}

#endif //DEBUG_OVERWORLD_MENU == TRUE
