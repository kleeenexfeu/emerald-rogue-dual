#include "global.h"
#include "config/summary_layout.h"
#include "development.h"
#include "battle_tweaks.h"
#include "characters.h"
#include "fonts.h"
#include "constants/abilities.h"
#include "main.h"
#include "battle.h"
#include "mon_idle.h"
#include "battle_util.h"
#include "battle_anim.h"
#include "frontier_util.h"
#include "battle_message.h"
#include "battle_tent.h"
#include "battle_factory.h"
#include "bg.h"
#include "contest.h"
#include "contest_effect.h"
#include "data.h"
#include "daycare.h"
#include "decompress.h"
#include "dynamic_placeholder_text_util.h"
#include "event_data.h"
#include "gpu_regs.h"
#include "graphics.h"
#include "international_string_util.h"
#include "item.h"
#include "link.h"
#include "m4a.h"
#include "malloc.h"
#include "menu.h"
#include "menu_helpers.h"
#include "mon_markings.h"
#include "party_menu.h"
#include "palette.h"
#include "pokeball.h"
#include "pokemon.h"
#include "pokemon_debug.h"
#include "pokemon_storage_system.h"
#include "pokemon_summary_screen.h"
#include "move_description_scroll.h"
#include "region_map.h"
#include "scanline_effect.h"
#include "sound.h"
#include "sprite.h"
#include "string_util.h"
#include "strings.h"
#include "task.h"
#include "text.h"
#include "util.h"
#include "window.h"
#include "constants/battle_move_effects.h"
#include "constants/hold_effects.h"
#include "constants/items.h"
#include "constants/moves.h"
#include "constants/party_menu.h"
#include "constants/region_map_sections.h"
#include "constants/rgb.h"
#include "constants/songs.h"

#include "rogue_baked.h"
#include "rogue_controller.h"
#include "rogue_safari.h"
#include "rogue_gifts.h"
#include "rogue_quest.h"

enum {
    PSS_PAGE_INFO,
    PSS_PAGE_SKILLS,
    PSS_PAGE_BATTLE_MOVES,
    PSS_PAGE_CONTEST_MOVES,
    PSS_PAGE_COUNT,
};

// Screen titles (upper left)
#define PSS_LABEL_WINDOW_POKEMON_INFO_TITLE 0
#define PSS_LABEL_WINDOW_POKEMON_SKILLS_TITLE 1
#define PSS_LABEL_WINDOW_BATTLE_MOVES_TITLE 2
#define PSS_LABEL_WINDOW_CONTEST_MOVES_TITLE 3

// Button control text (upper right)
#define PSS_LABEL_WINDOW_PROMPT_CANCEL 4
#define PSS_LABEL_WINDOW_PROMPT_INFO 5
#define PSS_LABEL_WINDOW_PROMPT_SWITCH 6
#define PSS_LABEL_WINDOW_UNUSED1 7

// Info screen
#define PSS_LABEL_WINDOW_POKEMON_INFO_RENTAL 8
#define PSS_LABEL_WINDOW_POKEMON_INFO_TYPE 9

// Skills screen
#define PSS_LABEL_WINDOW_POKEMON_SKILLS_STATS_LEFT 10 // HP, Attack, Defense
#define PSS_LABEL_WINDOW_POKEMON_SKILLS_STATS_RIGHT 11 // Sp. Attack, Sp. Defense, Speed
#define PSS_LABEL_WINDOW_POKEMON_SKILLS_EXP 12 // EXP, Next Level
#define PSS_LABEL_WINDOW_POKEMON_SKILLS_STATUS 13

// Moves screen
#define PSS_LABEL_WINDOW_MOVES_POWER_ACC 14 // Also contains the power and accuracy values
#define PSS_LABEL_WINDOW_MOVES_APPEAL_JAM 15
#define PSS_LABEL_WINDOW_UNUSED2 16

// Above/below the pokemon's portrait (left)
#define PSS_LABEL_WINDOW_PORTRAIT_DEX_NUMBER 17
#define PSS_LABEL_WINDOW_PORTRAIT_NICKNAME 18 // The upper name
#define PSS_LABEL_WINDOW_PORTRAIT_SPECIES 19 // The lower name
#define PSS_LABEL_WINDOW_END 20

// Dynamic fields for the Pokemon Info page
#define PSS_DATA_WINDOW_INFO_ORIGINAL_TRAINER 0
#define PSS_DATA_WINDOW_INFO_ID 1
#define PSS_DATA_WINDOW_INFO_ABILITY 2
#define PSS_DATA_WINDOW_INFO_MEMO 3

// Dynamic fields for the Pokemon Skills page
#define PSS_DATA_WINDOW_SKILLS_HELD_ITEM 0
#define PSS_DATA_WINDOW_SKILLS_RIBBON_COUNT 1
#define PSS_DATA_WINDOW_SKILLS_STATS_LEFT 2 // HP, Attack, Defense
#define PSS_DATA_WINDOW_SKILLS_STATS_RIGHT 3 // Sp. Attack, Sp. Defense, Speed
#define PSS_DATA_WINDOW_EXP 4 // Exp, next level

// Dynamic fields for the Battle Moves and Contest Moves pages.
#define PSS_DATA_WINDOW_MOVE_NAMES 0
#define PSS_DATA_WINDOW_MOVE_PP 1
#define PSS_DATA_WINDOW_MOVE_DESCRIPTION 2

#define MOVE_SELECTOR_SPRITES_COUNT 10
#define TYPE_ICON_SPRITE_COUNT (MAX_MON_MOVES + 1)
// for the spriteIds field in PokemonSummaryScreenData
enum
{
    SPRITE_ARR_ID_MON,
    SPRITE_ARR_ID_BALL,
    SPRITE_ARR_ID_STATUS,
    SPRITE_ARR_ID_TYPE, // 2 for mon types, 5 for move types(4 moves and 1 to learn), used interchangeably, because mon types and move types aren't shown on the same screen
    SPRITE_ARR_ID_MOVE_SELECTOR1 = SPRITE_ARR_ID_TYPE + TYPE_ICON_SPRITE_COUNT, // 10 sprites that make up the selector
    SPRITE_ARR_ID_MOVE_SELECTOR2 = SPRITE_ARR_ID_MOVE_SELECTOR1 + MOVE_SELECTOR_SPRITES_COUNT,
    SPRITE_ARR_ID_COUNT = SPRITE_ARR_ID_MOVE_SELECTOR2 + MOVE_SELECTOR_SPRITES_COUNT
};

#define TILE_EMPTY_APPEAL_HEART  0x1039
#define TILE_FILLED_APPEAL_HEART 0x103A
#define TILE_FILLED_JAM_HEART    0x103C
#define TILE_EMPTY_JAM_HEART     0x103D

struct SummaryScroll  /* SUMMARY_SCROLLING */
{
    const u8 *start;
    const u8 *next;
    u16 wait;
    u8 step;
    u8 color;
};

static EWRAM_DATA struct PokemonSummaryScreenData
{
    /*0x00*/ union {
        struct Pokemon *mons;
        struct BoxPokemon *boxMons;
    } monList;
    /*0x04*/ MainCallback callback;
    /*0x08*/ struct Sprite *markingsSprite;
    /*0x0C*/ struct Pokemon currentMon;
    /*0x54*/ struct PokeSummary
    {
        u16 species; // 0x0
        u16 species2; // 0x2
        u8 isEgg : 1; // 0x4
        u8 isShiny : 1; // 0x4
        u8 genderFlag : 1;
        u8 level; // 0x5
        u8 ribbonCount; // 0x6
        u8 ailment; // 0x7
        u8 abilityNum; // 0x8
        u8 metLocation; // 0x9
        u8 metLevel; // 0xA
        u8 metGame; // 0xB
        u32 pid; // 0xC
        u32 exp; // 0x10
        u16 moves[MAX_MON_MOVES]; // 0x14
        u8 pp[MAX_MON_MOVES]; // 0x1C
        u16 currentHP; // 0x20
        u16 maxHP; // 0x22
        u16 atk; // 0x24
        u16 def; // 0x26
        u16 spatk; // 0x28
        u16 spdef; // 0x2A
        u16 speed; // 0x2C
        u16 HPIV; // ??
        u16 atkIV; // ??
        u16 defIV; // ??
        u16 spatkIV; // ??
        u16 spdefIV; // ??
        u16 speedIV; // ??
        u16 HPEV; // ??
        u16 atkEV; // ??
        u16 defEV; // ??
        u16 spatkEV; // ??
        u16 spdefEV; // ??
        u16 speedEV; // ??
        u16 item; // 0x2E
        u16 friendship : 8; // 0x30
        u16 affection : 8; // 0x30
        u8 OTGender; // 0x32
        u8 nature; // 0x33
        u8 ppBonuses; // 0x34
        u8 sanity; // 0x35
        u8 OTName[17]; // 0x36
        u32 OTID; // 0x48
        u8 teraType;
        u8 gigatamaxFactor;
    } summary;
    u16 bgTilemapBuffers[PSS_PAGE_COUNT][2][0x400];
    u8 mode;
    bool8 isBoxMon;
    u8 curMonIndex;
    u8 maxMonIndex;
    u8 currPageIndex;
    u8 minPageIndex;
    u8 maxPageIndex;
    u8 currTabIndex;
    u8 minTabIndex;
    u8 maxTabIndex;
    bool8 lockMonFlag; // This is used to prevent the player from changing pokemon in the move deleter select, etc, but it is not needed because the input is handled differently there
    u16 newMove;
    u8 firstMoveIndex;
    u8 secondMoveIndex;
    bool8 lockMovesFlag; // This is used to prevent the player from changing position of moves in a battle or when trading.
    u8 bgDisplayOrder; // Determines the order page backgrounds are loaded while scrolling between them
    bool8 pageScrolling;
    u8 windowIds[8];
    u8 spriteIds[SPRITE_ARR_ID_COUNT];
    bool8 handleDeoxys;
    s16 switchCounter; // Used for various switch statement cases that decompress/load graphics or pokemon data
    // Zero disables comparison. Keep curMonIndex on the last real party slot.
    u8 caughtSlotPlusOne;
    bool8 viewingCatch;
    bool8 isSafari; // curMonIndex is a physical Safari slot, never a party offset.  [SAFARI_RETENTION SAFARI_SELECTION]
    u8 unk_filler4[3];
    u8 splitIconSpriteId;
    struct SummaryScroll abilities[2];  /* SUMMARY_SCROLLING */
    struct MoveDescriptionScroll moveScroll;
    struct BattlerIdle idle;  /* IDLE_PLAYBACK */
    struct IdleMotion motion;  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
    // Keep the existing summary and scroll fields at identical offsets.
#if SUMMARY_PAINTED_PAGES
    u8 paintPagePlusOne;
#endif
} *sMonSummaryScreen = NULL;

EWRAM_DATA u8 gLastViewedMonIndex = 0;
static EWRAM_DATA u8 sMoveSlotToReplace = 0;
ALIGNED(4) static EWRAM_DATA u8 sAnimDelayTaskId = 0;

// forward declarations
static bool8 LoadGraphics(void);
static void CB2_InitSummaryScreen(void);
static void StopDescriptionScrolling(void);  /* SUMMARY_SCROLLING */
static void UpdateDescriptionScrolling(void);  /* SUMMARY_SCROLLING */
static void InitBGs(void);
static bool8 DecompressGraphics(void);
static void CopyMonToSummaryStruct(struct Pokemon *);
static bool8 ExtractMonDataToSummaryStruct(struct Pokemon *);
static void SetDefaultTilemaps(void);
static void CloseSummaryScreen(u8);
static void Task_HandleInput(u8);
static void ChangeSummaryPokemon(u8, s8);
static void Task_ChangeSummaryMon(u8);
static s8 AdvanceMonIndex(s8);
static s8 AdvanceMultiBattleMonIndex(s8);
static bool8 IsValidToViewInMulti(struct Pokemon *);
static void ChangePage(u8, s8);
static void ChangeTab(u8, s8);
static void PssScrollRight(u8);
static void PssScrollRightEnd(u8);
static void PssScrollLeft(u8);
static void PssScrollLeftEnd(u8);
static void TryDrawExperienceProgressBar(void);
static void SwitchToMoveSelection(u8);
static void Task_HandleInput_MoveSelect(u8);
static bool8 HasMoreThanOneMove(void);
static void ChangeSelectedMove(s16 *, s8, u8 *);
static void CloseMoveSelectMode(u8);
static void SwitchToMovePositionSwitchMode(u8);
static void Task_HandleInput_MovePositionSwitch(u8);
static void ExitMovePositionSwitchMode(u8, bool8);
static void SwapMonMoves(struct Pokemon *, u8, u8);
static void SwapBoxMonMoves(struct BoxPokemon *, u8, u8);
static void Task_SetHandleReplaceMoveInput(u8);
static void Task_HandleReplaceMoveInput(u8);
static bool8 CanReplaceMove(void);
static void ShowCantForgetHMsWindow(u8);
static void Task_HandleInputCantForgetHMsMoves(u8);
static void DrawPagination(void);
static void HandleAppealJamTilemap(u16, s16, u16);
static void Task_ShowAppealJamWindow(u8);
static void HandleStatusTilemap(u16, s16);
static void Task_ShowStatusWindow(u8);
static void TilemapFiveMovesDisplay(u16 *, u16, bool8);
static void DrawPokerusCuredSymbol(struct Pokemon *);
static void DrawExperienceProgressBar(struct Pokemon *);
static void DrawContestMoveHearts(u16);
static void LimitEggSummaryPageDisplay(void);
static void ResetWindows(void);
static void PrintMonInfo(void);
static void PrintNotEggInfo(void);
static void PrintEggInfo(void);
static void PrintGenderSymbol(struct Pokemon *, u16);
static void PrintPageNamesAndStats(void);
static void PutPageWindowTilemaps(u8);
static void ClearPageWindowTilemaps(u8);
static void RemoveWindowByIndex(u8);
static void PrintPageSpecificText(u8);
static void CreateTextPrinterTask(u8);
static void PrintInfoPageText(void);
static void Task_PrintInfoPage(u8);
static void PrintMonOTName(void);
static void PrintMonOTID(void);
static void PrintMonAbilityName(void);
static void PrintMonAbilityDescription(void);
static void BufferMonTrainerMemo(void);
static void PrintMonTrainerMemo(void);
static void BufferNatureString(void);
static void GetMetLevelString(u8 *);
static bool8 DoesMonOTMatchOwner(void);
static bool8 DidMonComeFromGBAGames(void);
static bool8 IsInGamePartnerMon(void);
static void PrintEggOTName(void);
static void PrintEggOTID(void);
static void PrintEggState(void);
static void PrintEggMemo(void);
static void Task_PrintSkillsPage(u8);
static void PrintHeldItemName(void);
static void PrintSkillsPageText(void);
static void PrintFriendship(void);
static void PrintExpPointsNextLevel(void);
static void PrintBattleMoves(void);
static void Task_PrintBattleMoves(u8);
static void PrintMoveNameAndPP(u8);
static void PrintContestMoves(void);
static void Task_PrintContestMoves(u8);
static void PrintContestMoveDescription(u8);
static void PrintMoveDetails(u16);
static void PrintNewMoveDetailsOrCancelText(void);
static void AddAndFillMoveNamesWindow(void);
static void SwapMovesNamesPP(u8, u8);
static void PrintHMMovesCantBeForgotten(void);
static void ResetSpriteIds(void);
static void SetSpriteInvisibility(u8, bool8);
static void HidePageSpecificSprites(void);
static void SetTypeIcons(void);
static void CreateMoveTypeIcons(void);
static void SetMonTypeIcons(void);
static void SetMoveTypeIcons(void);
static void SetContestMoveTypeIcons(void);
static void SetNewMoveTypeIcon(void);
static void SwapMovesTypeSprites(u8, u8);
static u8 LoadMonGfxAndSprite(struct Pokemon *, s16 *);
static u8 CreateMonSprite(struct Pokemon *);
static void SpriteCB_Pokemon(struct Sprite *);
static void StopPokemonAnimations(void);
static void CreateMonMarkingsSprite(struct Pokemon *);
static void RemoveAndCreateMonMarkingsSprite(struct Pokemon *);
static void CreateCaughtBallSprite(struct Pokemon *);
static void CreateSetStatusSprite(void);
static void CreateMoveSelectorSprites(u8);
static void SpriteCB_MoveSelector(struct Sprite *);
static void DestroyMoveSelectorSprites(u8);
static void SetMainMoveSelectorColor(u8);
static void KeepMoveSelectorVisible(u8);
static void SummaryScreen_DestroyAnimDelayTask(void);

// const rom data
#include "data/text/move_descriptions.h"
#include "data/text/max_move_descriptions.h"
#include "data/text/summary_descriptions.h"
#include "data/text/nature_names.h"

static const struct BgTemplate sBgTemplates[] =
{
#if SUMMARY_PAINTED_PAGES
    // BG0 windows and text, BG2 paint, BG1 page panels, BG3 portrait.
    // The paint map is static, so neither the cursor nor a panel update
    // can accidentally upload a different tilemap to its screen block.
    { .bg = 0, .charBaseIndex = 2, .mapBaseIndex = 31, .screenSize = 0, .priority = 0 },
    { .bg = 1, .charBaseIndex = 0, .mapBaseIndex = 14, .screenSize = 0, .priority = 2 },
    { .bg = 2, .charBaseIndex = 0, .mapBaseIndex = 15, .screenSize = 0, .priority = 1 },
    { .bg = 3, .charBaseIndex = 0, .mapBaseIndex = 29, .screenSize = 1, .priority = 3 },
#else
    {
        .bg = 0,
        .charBaseIndex = 0,
        .mapBaseIndex = 31,
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 0,
        .baseTile = 0,
    },
    {
        .bg = 1,
        .charBaseIndex = 2,
        .mapBaseIndex = 27,
        .screenSize = 1,
        .paletteMode = 0,
        .priority = 1,
        .baseTile = 0,
    },
    {
        .bg = 2,
        .charBaseIndex = 2,
        .mapBaseIndex = 25,
        .screenSize = 1,
        .paletteMode = 0,
        .priority = 2,
        .baseTile = 0,
    },
    {
        .bg = 3,
        .charBaseIndex = 2,
        .mapBaseIndex = 29,
        .screenSize = 1,
        .paletteMode = 0,
        .priority = 3,
        .baseTile = 0,
    },
#endif
};

struct TilemapCtrl
{
    const u16 *gfx;
    u16 field_4;
    u8 field_6;
    u8 field_7;
    u8 field_8;
    u8 field_9;
};

static const u16 sStatusTilemap[] = INCBIN_U16("graphics/summary_screen/status_tilemap.bin");
// Kleen | Pokabbie's original Info page has separate trainer, ability and memo headings.
static const u32 sSingleAbilityInfoTilemap[] = INCBIN_U32("graphics/summary_screen/page_info_single.bin.lz");
static const struct TilemapCtrl sStatusTilemapCtrl1 =
{
    sStatusTilemap, 1, 10, 2, 0, 18
};
static const struct TilemapCtrl sStatusTilemapCtrl2 =
{
    sStatusTilemap, 1, 10, 2, 0, 50
};
// Kleen | BG0 owns the whole description while selecting a battle move.
// These colors mirror the original ivory value cells, lavender rim and blue
// headings. A dedicated palette keeps the PP and nature colors independent.
#define MOVE_PANEL_PALETTE 10
static const u16 sMovePanelPalette[] =
{
    RGB(0, 0, 0), RGB(0, 0, 0), RGB(26, 26, 25), RGB(31, 31, 31),
    RGB(12, 12, 12), RGB(19, 19, 28), RGB(12, 19, 27), RGB(30, 31, 31),
    RGB(8, 13, 21), RGB(18, 22, 30), RGB(9, 15, 23),
    // The frame editor exposes the whole 4bpp palette. Explicitly load
    // its last five entries so a custom accent never depends on the PC,
    // battle or other screen that the player used to open this Summary.
    RGB(4, 10, 16), RGB(1, 17, 23), RGB(8, 25, 31), RGB(28, 1, 1), RGB(31, 27, 6)
};
static const u8 sMovePanelText[] = {0, 1, 2};
static const u8 sMoveHeaderText[] = {0, 3, 8};
static const struct TilemapCtrl sContestMoveTilemapCtrl =
{
    gSummaryScreen_MoveEffect_Contest_Tilemap, 0, 10, 7, 0, 45
};
static const s8 sMultiBattleOrder[] = {0, 2, 3, 1, 4, 5};
static const struct WindowTemplate sSummaryTemplate[] =
{
    [PSS_LABEL_WINDOW_POKEMON_INFO_TITLE] = {
        .bg = 0,
        .tilemapLeft = 0,
        .tilemapTop = 0,
        .width = 11,
        .height = 2,
        .paletteNum = 6,
        .baseBlock = 1,
    },
    [PSS_LABEL_WINDOW_POKEMON_SKILLS_TITLE] = {
        .bg = 0,
        .tilemapLeft = 0,
        .tilemapTop = 0,
        .width = 11,
        .height = 2,
        .paletteNum = 6,
        .baseBlock = 23,
    },
    [PSS_LABEL_WINDOW_BATTLE_MOVES_TITLE] = {
        .bg = 0,
        .tilemapLeft = 0,
        .tilemapTop = 0,
        .width = 11,
        .height = 2,
        .paletteNum = 6,
        .baseBlock = 45,
    },
    [PSS_LABEL_WINDOW_CONTEST_MOVES_TITLE] = {
        .bg = 0,
        .tilemapLeft = 0,
        .tilemapTop = 0,
        .width = 11,
        .height = 2,
        .paletteNum = 6,
        .baseBlock = 67,
    },
    [PSS_LABEL_WINDOW_PROMPT_CANCEL] = {
        .bg = 0,
        .tilemapLeft = 22,
        .tilemapTop = 0,
        .width = 8,
        .height = 2,
        .paletteNum = 7,
        .baseBlock = 89,
    },
    [PSS_LABEL_WINDOW_PROMPT_INFO] = {
        .bg = 0,
        .tilemapLeft = 22,
        .tilemapTop = 0,
        .width = 8,
        .height = 2,
        .paletteNum = 7,
        .baseBlock = 105,
    },
    [PSS_LABEL_WINDOW_PROMPT_SWITCH] = {
        .bg = 0,
        .tilemapLeft = 22,
        .tilemapTop = 0,
        .width = 8,
        .height = 2,
        .paletteNum = 7,
        .baseBlock = 121,
    },
    [PSS_LABEL_WINDOW_UNUSED1] = {
        .bg = 0,
        .tilemapLeft = 11,
        .tilemapTop = 4,
        .width = 0,
        .height = 2,
        .paletteNum = 6,
        .baseBlock = 137,
    },
    [PSS_LABEL_WINDOW_POKEMON_INFO_RENTAL] = {
        .bg = 0,
        .tilemapLeft = 11,
        .tilemapTop = 4,
        .width = 18,
        .height = 2,
        .paletteNum = 6,
        .baseBlock = 137,
    },
    [PSS_LABEL_WINDOW_POKEMON_INFO_TYPE] = {
        .bg = 0,
        .tilemapLeft = 11,
        .tilemapTop = 4,
        .width = 18,
        .height = 2,
        .paletteNum = 6,
        .baseBlock = 173,
    },
    [PSS_LABEL_WINDOW_POKEMON_SKILLS_STATS_LEFT] = {
        .bg = 0,
        .tilemapLeft = 10,
        .tilemapTop = 7,
        .width = 5,
        .height = 6,
        .paletteNum = 9,
        .baseBlock = 209,
    },
    [PSS_LABEL_WINDOW_POKEMON_SKILLS_STATS_RIGHT] = {
        .bg = 0,
        .tilemapLeft = 10 + SUMMARY_SKILLS_LEFT_TILES,
        .tilemapTop = 7,
        .width = 5,
        .height = 6,
        .paletteNum = 9,
        .baseBlock = 245,
    },
    [PSS_LABEL_WINDOW_POKEMON_SKILLS_EXP] = {
        .bg = 0,
        .tilemapLeft = 10,
        .tilemapTop = 14,
        .width = 11,
        .height = 4,
        .paletteNum = 6,
        .baseBlock = 275,
    },
    [PSS_LABEL_WINDOW_POKEMON_SKILLS_STATUS] = {
        .bg = 0,
        .tilemapLeft = 0,
        .tilemapTop = 18,
        .width = 6,
        .height = 2,
        .paletteNum = 6,
        .baseBlock = 319,
    },
    // Tile range 781..820 follows the largest description (601..780).
    // Only four more allocated tiles than the old two-row sidebar.
    [PSS_LABEL_WINDOW_MOVES_POWER_ACC] = {
        .bg = 0,
        .tilemapLeft = 10,
        .tilemapTop = 2,
        .width = 20,
        .height = 2,
        .paletteNum = MOVE_PANEL_PALETTE,
        .baseBlock = 781,
    },
    [PSS_LABEL_WINDOW_MOVES_APPEAL_JAM] = {
        .bg = 0,
        .tilemapLeft = 1,
        .tilemapTop = 15,
        .width = 5,
        .height = 4,
        .paletteNum = 6,
        .baseBlock = 367,
    },
    [PSS_LABEL_WINDOW_UNUSED2] = {
        .bg = 0,
        .tilemapLeft = 22,
        .tilemapTop = 4,
        .width = 0,
        .height = 2,
        .paletteNum = 6,
        .baseBlock = 387,
    },
    [PSS_LABEL_WINDOW_PORTRAIT_DEX_NUMBER] = {
        .bg = 0,
        .tilemapLeft = 1,
        .tilemapTop = 2,
        .width = 5,
        .height = 2,
        .paletteNum = 7,
        .baseBlock = 387,
    },
    [PSS_LABEL_WINDOW_PORTRAIT_NICKNAME] = {
        .bg = 0,
        .tilemapLeft = 1,
        .tilemapTop = 12,
        .width = 9,
        .height = 2,
        .paletteNum = 6,
        .baseBlock = 397,
    },
    [PSS_LABEL_WINDOW_PORTRAIT_SPECIES] = {
        .bg = 0,
        .tilemapLeft = 1,
        .tilemapTop = 14,
        .width = 9,
        .height = 4,
        .paletteNum = 6,
        .baseBlock = 415,
    },
    [PSS_LABEL_WINDOW_END] = DUMMY_WIN_TEMPLATE
};
static const struct WindowTemplate sPageInfoTemplate[] =
{
    [PSS_DATA_WINDOW_INFO_ORIGINAL_TRAINER] = {
        .bg = 0,
        .tilemapLeft = 11,
        .tilemapTop = 2,
        .width = 11,
        .height = 2,
        .paletteNum = 6,
        .baseBlock = 451,
    },
    [PSS_DATA_WINDOW_INFO_ID] = {
        .bg = 0,
        .tilemapLeft = 22,
        .tilemapTop = 2,
        .width = 7,
        .height = 2,
        .paletteNum = 6,
        .baseBlock = 473,
    },
    [PSS_DATA_WINDOW_INFO_ABILITY] = {
        .bg = 0,
        .tilemapLeft = 11,
        .tilemapTop = 6,
        .width = 18,
        .height = 8,
        .paletteNum = 6,
        .baseBlock = 487,
    },
    [PSS_DATA_WINDOW_INFO_MEMO] = {
        .bg = 0,
        .tilemapLeft = 11,
        .tilemapTop = 14,
        .width = 18,
        .height = 6,
        .paletteNum = 6,
        .baseBlock = 631,
    },
};
// Kleen | Match the original Info tilemap, including the shorter ability
// window. The memo can start immediately after its four rows in tile memory.
static const struct WindowTemplate sSingleAbilityInfoTemplate[] =
{
    [PSS_DATA_WINDOW_INFO_ORIGINAL_TRAINER] = {0, 11,  4, 11, 2, 6, 451},
    [PSS_DATA_WINDOW_INFO_ID]               = {0, 22,  4,  7, 2, 6, 473},
    [PSS_DATA_WINDOW_INFO_ABILITY]          = {0, 11,  9, 18, 4, 6, 487},
    [PSS_DATA_WINDOW_INFO_MEMO]             = {0, 11, 14, 18, 6, 6, 559},
};

// Kleen | The egg background always uses the original Profile and State rows.
static bool32 UseDualInfoLayout(void)
{
    return !sMonSummaryScreen->summary.isEgg && InnatesEnabled();
}

static u8 InfoTypeRow(void)
{
    return UseDualInfoLayout() ? 4 : 6;
}

static const struct WindowTemplate sPageSkillsTemplate[] =
{
    [PSS_DATA_WINDOW_SKILLS_HELD_ITEM] = {
        .bg = 0,
        .tilemapLeft = 10,
        .tilemapTop = 4,
        .width = SUMMARY_SKILLS_ITEM_TILES,
        .height = 2,
        .paletteNum = 6,
        .baseBlock = 451,
    },
    [PSS_DATA_WINDOW_SKILLS_RIBBON_COUNT] = {
        .bg = 0,
        .tilemapLeft = 10 + SUMMARY_SKILLS_ITEM_TILES,
        .tilemapTop = 4,
        .width = 20 - SUMMARY_SKILLS_ITEM_TILES,
        .height = 2,
        .paletteNum = 6,
        .baseBlock = 451 + 2 * SUMMARY_SKILLS_ITEM_TILES,
    },
    [PSS_DATA_WINDOW_SKILLS_STATS_LEFT] = {
        .bg = 0,
        .tilemapLeft = 15,
        .tilemapTop = 7,
        .width = SUMMARY_SKILLS_LEFT_TILES - 5,
        .height = 6,
        .paletteNum = 6,
        .baseBlock = 491,
    },
    [PSS_DATA_WINDOW_SKILLS_STATS_RIGHT] = {
        .bg = 0,
        .tilemapLeft = 15 + SUMMARY_SKILLS_LEFT_TILES,
        .tilemapTop = 7,
        .width = 15 - SUMMARY_SKILLS_LEFT_TILES,
        .height = 6,
        .paletteNum = 6,
        .baseBlock = 491 + 6 * (SUMMARY_SKILLS_LEFT_TILES - 5),
    },
    [PSS_DATA_WINDOW_EXP] = {
        .bg = 0,
        .tilemapLeft = 24,
        .tilemapTop = 14,
        .width = 6,
        .height = 4,
        .paletteNum = 6,
        .baseBlock = 551,
    },
};
static const struct WindowTemplate sPageMovesTemplate[] = // This is used for both battle and contest moves
{
    [PSS_DATA_WINDOW_MOVE_NAMES] = {
        .bg = 0,
        .tilemapLeft = 15,
        .tilemapTop = 4,
        .width = 9,
        .height = 10,
        .paletteNum = 6,
        .baseBlock = 451,
    },
    [PSS_DATA_WINDOW_MOVE_PP] = {
        .bg = 0,
        .tilemapLeft = 24,
        .tilemapTop = 4,
        .width = 6,
        .height = 10,
        .paletteNum = 8,
        .baseBlock = 541,
    },
    [PSS_DATA_WINDOW_MOVE_DESCRIPTION] = {
        .bg = 0,
        .tilemapLeft = 10,
        .tilemapTop = 15,
        .width = 20,
        .height = 4,
        .paletteNum = 6,
        .baseBlock = 601,
    },
};

// Only the third dynamic slot changes. Contest descriptions and tutor
// windows keep their original, independent dimensions.
static const struct WindowTemplate sWideMoveTemplate[] =
{
    [PSS_DATA_WINDOW_MOVE_DESCRIPTION] = {
        .bg = 0, .tilemapLeft = 0, .tilemapTop = 14, .width = 30, .height = 6,
        .paletteNum = MOVE_PANEL_PALETTE, .baseBlock = 601,
    },
};

#define SUMMARY_TEXT_COLOR_RED 2
#define SUMMARY_TEXT_COLOR_BLUE 3

static const u8 sTextColors[][3] =
{
    {0, 1, 2},
    {0, 3, 4},
    {0, 6, 5},
    {0, 7, 8},
    {0, 9, 10},
    {0, 11, 12},
    {0, 13, 14},
    {0, 7, 8},
    {13, 15, 14},
    {0, 1, 2},
    {0, 3, 4},
    {0, 5, 6},
    {0, 7, 8},
    {0, 2, 4} // locked innate, light gray with dark gray shadow  [DUAL_ABILITY_LOGIC]
};

static const u8 sButtons_Gfx[][4 * TILE_SIZE_4BPP] = {
    INCBIN_U8("graphics/summary_screen/a_button.4bpp"),
    INCBIN_U8("graphics/summary_screen/b_button.4bpp"),
};

static void (*const sTextPrinterFunctions[])(void) =
{
    [PSS_PAGE_INFO] = PrintInfoPageText,
    [PSS_PAGE_SKILLS] = PrintSkillsPageText,
    [PSS_PAGE_BATTLE_MOVES] = PrintBattleMoves,
    [PSS_PAGE_CONTEST_MOVES] = PrintContestMoves
};

static void (*const sTextPrinterTasks[])(u8 taskId) =
{
    [PSS_PAGE_INFO] = Task_PrintInfoPage,
    [PSS_PAGE_SKILLS] = Task_PrintSkillsPage,
    [PSS_PAGE_BATTLE_MOVES] = Task_PrintBattleMoves,
    [PSS_PAGE_CONTEST_MOVES] = Task_PrintContestMoves
};

static const u8 sMemoNatureTextColor[] = _("{COLOR LIGHT_RED}{SHADOW GREEN}");
static const u8 sMemoMiscTextColor[] = _("{COLOR WHITE}{SHADOW DARK_GRAY}"); // This is also affected by palettes, apparently


static const u8 sMovesPPLayout[] = _("{PP}{DYNAMIC 0}/{DYNAMIC 1}");

#define TAG_MOVE_SELECTOR 30000
#define TAG_MON_STATUS 30001
#define TAG_MOVE_TYPES 30002
#define TAG_MON_MARKINGS 30003
#define TAG_SPLIT_ICONS 30004

static const u16 sSplitIcons_Pal[] = INCBIN_U16("graphics/interface/split_icons.gbapal");
static const u32 sSplitIcons_Gfx[] = INCBIN_U32("graphics/interface/split_icons.4bpp.lz");

static const struct OamData sOamData_SplitIcons =
{
    .size = SPRITE_SIZE(16x16),
    .shape = SPRITE_SHAPE(16x16),
    .priority = 0,
};

static const struct CompressedSpriteSheet sSpriteSheet_SplitIcons =
{
    .data = sSplitIcons_Gfx,
    .size = 16*16*3/2,
    .tag = TAG_SPLIT_ICONS,
};

static const struct SpritePalette sSpritePal_SplitIcons =
{
    .data = sSplitIcons_Pal,
    .tag = TAG_SPLIT_ICONS
};

static const union AnimCmd sSpriteAnim_SplitIcon0[] =
{
    ANIMCMD_FRAME(0, 0),
    ANIMCMD_END
};

static const union AnimCmd sSpriteAnim_SplitIcon1[] =
{
    ANIMCMD_FRAME(4, 0),
    ANIMCMD_END
};

static const union AnimCmd sSpriteAnim_SplitIcon2[] =
{
    ANIMCMD_FRAME(8, 0),
    ANIMCMD_END
};

static const union AnimCmd *const sSpriteAnimTable_SplitIcons[] =
{
    sSpriteAnim_SplitIcon0,
    sSpriteAnim_SplitIcon1,
    sSpriteAnim_SplitIcon2,
};

static const struct SpriteTemplate sSpriteTemplate_SplitIcons =
{
    .tileTag = TAG_SPLIT_ICONS,
    .paletteTag = TAG_SPLIT_ICONS,
    .oam = &sOamData_SplitIcons,
    .anims = sSpriteAnimTable_SplitIcons,
    .images = NULL,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCallbackDummy
};

static const struct OamData sOamData_MoveTypes =
{
    .y = 0,
    .affineMode = ST_OAM_AFFINE_OFF,
    .objMode = ST_OAM_OBJ_NORMAL,
    .mosaic = FALSE,
    .bpp = ST_OAM_4BPP,
    .shape = SPRITE_SHAPE(32x16),
    .x = 0,
    .matrixNum = 0,
    .size = SPRITE_SIZE(32x16),
    .tileNum = 0,
    .priority = 1,
    .paletteNum = 0,
    .affineParam = 0,
};

#define TERA_TYPE_OFFSET (NUMBER_OF_MON_TYPES + CONTEST_CATEGORY_TOUGH + 1)

static const union AnimCmd sSpriteAnim_TypeNormal[] = {
    ANIMCMD_FRAME(TYPE_NORMAL * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypeFighting[] = {
    ANIMCMD_FRAME(TYPE_FIGHTING * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypeFlying[] = {
    ANIMCMD_FRAME(TYPE_FLYING * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypePoison[] = {
    ANIMCMD_FRAME(TYPE_POISON * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypeGround[] = {
    ANIMCMD_FRAME(TYPE_GROUND * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypeRock[] = {
    ANIMCMD_FRAME(TYPE_ROCK * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypeBug[] = {
    ANIMCMD_FRAME(TYPE_BUG * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypeGhost[] = {
    ANIMCMD_FRAME(TYPE_GHOST * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypeSteel[] = {
    ANIMCMD_FRAME(TYPE_STEEL * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypeMystery[] = {
    ANIMCMD_FRAME(TYPE_MYSTERY * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypeFire[] = {
    ANIMCMD_FRAME(TYPE_FIRE * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypeWater[] = {
    ANIMCMD_FRAME(TYPE_WATER * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypeGrass[] = {
    ANIMCMD_FRAME(TYPE_GRASS * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypeElectric[] = {
    ANIMCMD_FRAME(TYPE_ELECTRIC * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypePsychic[] = {
    ANIMCMD_FRAME(TYPE_PSYCHIC * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypeIce[] = {
    ANIMCMD_FRAME(TYPE_ICE * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypeDragon[] = {
    ANIMCMD_FRAME(TYPE_DRAGON * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypeDark[] = {
    ANIMCMD_FRAME(TYPE_DARK * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypeFairy[] = {
    ANIMCMD_FRAME(TYPE_FAIRY * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TypeStellar[] = {
    ANIMCMD_FRAME(TYPE_STELLAR * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_CategoryCool[] = {
    ANIMCMD_FRAME((CONTEST_CATEGORY_COOL + NUMBER_OF_MON_TYPES) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_CategoryBeauty[] = {
    ANIMCMD_FRAME((CONTEST_CATEGORY_BEAUTY + NUMBER_OF_MON_TYPES) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_CategoryCute[] = {
    ANIMCMD_FRAME((CONTEST_CATEGORY_CUTE + NUMBER_OF_MON_TYPES) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_CategorySmart[] = {
    ANIMCMD_FRAME((CONTEST_CATEGORY_SMART + NUMBER_OF_MON_TYPES) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_CategoryTough[] = {
    ANIMCMD_FRAME((CONTEST_CATEGORY_TOUGH + NUMBER_OF_MON_TYPES) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};

static const union AnimCmd sSpriteAnim_TeraTypeNormal[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_NORMAL) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypeFighting[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_FIGHTING) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypeFlying[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_FLYING) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypePoison[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_POISON) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypeGround[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_GROUND) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypeRock[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_ROCK) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypeBug[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_BUG) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypeGhost[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_GHOST) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypeSteel[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_STEEL) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypeMystery[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_MYSTERY) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypeFire[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_FIRE) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypeWater[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_WATER) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypeGrass[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_GRASS) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypeElectric[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_ELECTRIC) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypePsychic[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_PSYCHIC) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypeIce[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_ICE) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypeDragon[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_DRAGON) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypeDark[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_DARK) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypeFairy[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_FAIRY) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_TeraTypeStellar[] = {
    ANIMCMD_FRAME((TERA_TYPE_OFFSET + TYPE_STELLAR) * 8, 0, FALSE, FALSE),
    ANIMCMD_END
};


static const union AnimCmd *const sSpriteAnimTable_MoveTypes[NUMBER_OF_MON_TYPES + CONTEST_CATEGORIES_COUNT + NUMBER_OF_MON_TYPES] = {
    sSpriteAnim_TypeNormal,
    sSpriteAnim_TypeFighting,
    sSpriteAnim_TypeFlying,
    sSpriteAnim_TypePoison,
    sSpriteAnim_TypeGround,
    sSpriteAnim_TypeRock,
    sSpriteAnim_TypeBug,
    sSpriteAnim_TypeGhost,
    sSpriteAnim_TypeSteel,
    sSpriteAnim_TypeMystery,
    sSpriteAnim_TypeFire,
    sSpriteAnim_TypeWater,
    sSpriteAnim_TypeGrass,
    sSpriteAnim_TypeElectric,
    sSpriteAnim_TypePsychic,
    sSpriteAnim_TypeIce,
    sSpriteAnim_TypeDragon,
    sSpriteAnim_TypeDark,
    sSpriteAnim_TypeFairy,
    sSpriteAnim_TypeStellar,
    sSpriteAnim_CategoryCool,
    sSpriteAnim_CategoryBeauty,
    sSpriteAnim_CategoryCute,
    sSpriteAnim_CategorySmart,
    sSpriteAnim_CategoryTough,
    sSpriteAnim_TeraTypeNormal,
    sSpriteAnim_TeraTypeFighting,
    sSpriteAnim_TeraTypeFlying,
    sSpriteAnim_TeraTypePoison,
    sSpriteAnim_TeraTypeGround,
    sSpriteAnim_TeraTypeRock,
    sSpriteAnim_TeraTypeBug,
    sSpriteAnim_TeraTypeGhost,
    sSpriteAnim_TeraTypeSteel,
    sSpriteAnim_TeraTypeMystery,
    sSpriteAnim_TeraTypeFire,
    sSpriteAnim_TeraTypeWater,
    sSpriteAnim_TeraTypeGrass,
    sSpriteAnim_TeraTypeElectric,
    sSpriteAnim_TeraTypePsychic,
    sSpriteAnim_TeraTypeIce,
    sSpriteAnim_TeraTypeDragon,
    sSpriteAnim_TeraTypeDark,
    sSpriteAnim_TeraTypeFairy,
    sSpriteAnim_TeraTypeStellar,
};

const struct CompressedSpriteSheet gSpriteSheet_MoveTypes =
{
    .data = gMoveTypes_Gfx,
    .size = (NUMBER_OF_MON_TYPES + CONTEST_CATEGORIES_COUNT + NUMBER_OF_MON_TYPES) * 0x100,
    .tag = TAG_MOVE_TYPES
};
const struct SpriteTemplate gSpriteTemplate_MoveTypes =
{
    .tileTag = TAG_MOVE_TYPES,
    .paletteTag = TAG_MOVE_TYPES,
    .oam = &sOamData_MoveTypes,
    .anims = sSpriteAnimTable_MoveTypes,
    .images = NULL,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCallbackDummy
};

static const u8 sMoveTypeToOamPaletteNum[NUMBER_OF_MON_TYPES + CONTEST_CATEGORIES_COUNT + NUMBER_OF_MON_TYPES] =
{
    [TYPE_NORMAL] = 13,
    [TYPE_FIGHTING] = 13,
    [TYPE_FLYING] = 14,
    [TYPE_POISON] = 14,
    [TYPE_GROUND] = 13,
    [TYPE_ROCK] = 13,
    [TYPE_BUG] = 15,
    [TYPE_GHOST] = 14,
    [TYPE_STEEL] = 13,
    [TYPE_MYSTERY] = 15,
    [TYPE_FIRE] = 13,
    [TYPE_WATER] = 14,
    [TYPE_GRASS] = 15,
    [TYPE_ELECTRIC] = 13,
    [TYPE_PSYCHIC] = 14,
    [TYPE_ICE] = 14,
    [TYPE_DRAGON] = 15,
    [TYPE_DARK] = 13,
    [TYPE_FAIRY] = 14,
    [TYPE_STELLAR] = 15,
    [NUMBER_OF_MON_TYPES + CONTEST_CATEGORY_COOL] = 13,
    [NUMBER_OF_MON_TYPES + CONTEST_CATEGORY_BEAUTY] = 14,
    [NUMBER_OF_MON_TYPES + CONTEST_CATEGORY_CUTE] = 14,
    [NUMBER_OF_MON_TYPES + CONTEST_CATEGORY_SMART] = 15,
    [NUMBER_OF_MON_TYPES + CONTEST_CATEGORY_TOUGH] = 13,
    [TERA_TYPE_OFFSET + TYPE_NORMAL] = 13,
    [TERA_TYPE_OFFSET + TYPE_FIGHTING] = 13,
    [TERA_TYPE_OFFSET + TYPE_FLYING] = 14,
    [TERA_TYPE_OFFSET + TYPE_POISON] = 14,
    [TERA_TYPE_OFFSET + TYPE_GROUND] = 13,
    [TERA_TYPE_OFFSET + TYPE_ROCK] = 13,
    [TERA_TYPE_OFFSET + TYPE_BUG] = 15,
    [TERA_TYPE_OFFSET + TYPE_GHOST] = 14,
    [TERA_TYPE_OFFSET + TYPE_STEEL] = 13,
    [TERA_TYPE_OFFSET + TYPE_MYSTERY] = 15,
    [TERA_TYPE_OFFSET + TYPE_FIRE] = 13,
    [TERA_TYPE_OFFSET + TYPE_WATER] = 14,
    [TERA_TYPE_OFFSET + TYPE_GRASS] = 15,
    [TERA_TYPE_OFFSET + TYPE_ELECTRIC] = 13,
    [TERA_TYPE_OFFSET + TYPE_PSYCHIC] = 14,
    [TERA_TYPE_OFFSET + TYPE_ICE] = 14,
    [TERA_TYPE_OFFSET + TYPE_DRAGON] = 15,
    [TERA_TYPE_OFFSET + TYPE_DARK] = 13,
    [TERA_TYPE_OFFSET + TYPE_FAIRY] = 14,
    [TERA_TYPE_OFFSET + TYPE_STELLAR] = 15,
};
static const struct OamData sOamData_MoveSelector =
{
    .y = 0,
    .affineMode = ST_OAM_AFFINE_OFF,
    .objMode = ST_OAM_OBJ_NORMAL,
    .mosaic = FALSE,
    .bpp = ST_OAM_4BPP,
    .shape = SPRITE_SHAPE(16x16),
    .x = 0,
    .matrixNum = 0,
    .size = SPRITE_SIZE(16x16),
    .tileNum = 0,
    .priority = 1,
    .paletteNum = 0,
    .affineParam = 0,
};
static const union AnimCmd sSpriteAnim_MoveSelector0[] = {
    ANIMCMD_FRAME(0, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_MoveSelector1[] = {
    ANIMCMD_FRAME(4, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_MoveSelector2[] = {
    ANIMCMD_FRAME(8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_MoveSelector3[] = {
    ANIMCMD_FRAME(12, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_MoveSelectorLeft[] = {
    ANIMCMD_FRAME(16, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_MoveSelectorRight[] = {
    ANIMCMD_FRAME(16, 0, TRUE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_MoveSelectorMiddle[] = {
    ANIMCMD_FRAME(20, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_MoveSelector7[] = {
    ANIMCMD_FRAME(24, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_MoveSelector8[] = {
    ANIMCMD_FRAME(24, 0, TRUE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_MoveSelector9[] = {
    ANIMCMD_FRAME(28, 0, FALSE, FALSE),
    ANIMCMD_END
};
// All except left, middle and right are unused
static const union AnimCmd *const sSpriteAnimTable_MoveSelector[] = {
    sSpriteAnim_MoveSelector0,
    sSpriteAnim_MoveSelector1,
    sSpriteAnim_MoveSelector2,
    sSpriteAnim_MoveSelector3,
    sSpriteAnim_MoveSelectorLeft,
    sSpriteAnim_MoveSelectorRight,
    sSpriteAnim_MoveSelectorMiddle,
    sSpriteAnim_MoveSelector7,
    sSpriteAnim_MoveSelector8,
    sSpriteAnim_MoveSelector9,
};
static const struct CompressedSpriteSheet sMoveSelectorSpriteSheet =
{
    .data = gSummaryMoveSelect_Gfx,
    .size = 0x400,
    .tag = TAG_MOVE_SELECTOR
};
static const struct CompressedSpritePalette sMoveSelectorSpritePal =
{
    .data = gSummaryMoveSelect_Pal,
    .tag = TAG_MOVE_SELECTOR
};
static const struct SpriteTemplate sMoveSelectorSpriteTemplate =
{
    .tileTag = TAG_MOVE_SELECTOR,
    .paletteTag = TAG_MOVE_SELECTOR,
    .oam = &sOamData_MoveSelector,
    .anims = sSpriteAnimTable_MoveSelector,
    .images = NULL,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCallbackDummy
};
static const struct OamData sOamData_StatusCondition =
{
    .y = 0,
    .affineMode = ST_OAM_AFFINE_OFF,
    .objMode = ST_OAM_OBJ_NORMAL,
    .mosaic = FALSE,
    .bpp = ST_OAM_4BPP,
    .shape = SPRITE_SHAPE(32x8),
    .x = 0,
    .matrixNum = 0,
    .size = SPRITE_SIZE(32x8),
    .tileNum = 0,
    .priority = SUMMARY_PAINTED_PAGES ? 1 : 3,
    .paletteNum = 0,
    .affineParam = 0,
};
static const union AnimCmd sSpriteAnim_StatusPoison[] = {
    ANIMCMD_FRAME(0, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_StatusParalyzed[] = {
    ANIMCMD_FRAME(4, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_StatusSleep[] = {
    ANIMCMD_FRAME(8, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_StatusFrozen[] = {
    ANIMCMD_FRAME(12, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_StatusBurn[] = {
    ANIMCMD_FRAME(16, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_StatusPokerus[] = {
    ANIMCMD_FRAME(20, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_StatusFaint[] = {
    ANIMCMD_FRAME(24, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd sSpriteAnim_StatusFrostbite[] = {
    ANIMCMD_FRAME(28, 0, FALSE, FALSE),
    ANIMCMD_END
};
static const union AnimCmd *const sSpriteAnimTable_StatusCondition[] = {
    sSpriteAnim_StatusPoison,
    sSpriteAnim_StatusParalyzed,
    sSpriteAnim_StatusSleep,
    sSpriteAnim_StatusFrozen,
    sSpriteAnim_StatusBurn,
    sSpriteAnim_StatusPokerus,
    sSpriteAnim_StatusFaint,
    sSpriteAnim_StatusFrostbite,
};
static const struct CompressedSpriteSheet sStatusIconsSpriteSheet =
{
    .data = gStatusGfx_Icons,
    .size = 0x400,
    .tag = TAG_MON_STATUS
};
static const struct CompressedSpritePalette sStatusIconsSpritePalette =
{
    .data = gStatusPal_Icons,
    .tag = TAG_MON_STATUS
};
static const struct SpriteTemplate sSpriteTemplate_StatusCondition =
{
    .tileTag = TAG_MON_STATUS,
    .paletteTag = TAG_MON_STATUS,
    .oam = &sOamData_StatusCondition,
    .anims = sSpriteAnimTable_StatusCondition,
    .images = NULL,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCallbackDummy
};
static const u16 sMarkings_Pal[] = INCBIN_U16("graphics/summary_screen/markings.gbapal");

// code
// Callbacks for rogue_pokedex

void LoadMoveSplitSpritesheetAndPalette()
{
    LoadCompressedSpriteSheet(&sSpriteSheet_SplitIcons);
    LoadSpritePalette(&sSpritePal_SplitIcons);
}

u8 CreateMoveSplitIcon(u32 split, u8 x, u8 y)
{
    u8 spriteId = CreateSprite(&sSpriteTemplate_SplitIcons, x + 8, y + 8, 0);
    if(spriteId != SPRITE_NONE)
    {
        StartSpriteAnim(&gSprites[spriteId], split);
    }

    return spriteId;
}

void DestroyMoveSplitIcon(u8 spriteId)
{
    DestroySprite(&gSprites[spriteId]);
}

static u8 ShowSplitIcon(u32 split)
{
    if (sMonSummaryScreen->splitIconSpriteId >= MAX_SPRITES)
        sMonSummaryScreen->splitIconSpriteId = CreateSprite(&sSpriteTemplate_SplitIcons, SUMMARY_MOVES_ICON_RIGHT ? 228 : 92, 24, 0);

    if (sMonSummaryScreen->splitIconSpriteId >= MAX_SPRITES)
        return SPRITE_NONE;
    gSprites[sMonSummaryScreen->splitIconSpriteId].invisible = sMonSummaryScreen->pageScrolling;
    StartSpriteAnim(&gSprites[sMonSummaryScreen->splitIconSpriteId], split);
    return sMonSummaryScreen->splitIconSpriteId;
}

static void DestroySplitIcon(void)
{
    if (sMonSummaryScreen->splitIconSpriteId < MAX_SPRITES)
        DestroySprite(&gSprites[sMonSummaryScreen->splitIconSpriteId]);
    sMonSummaryScreen->splitIconSpriteId = 0xFF;
}

void ShowPokemonSummaryScreen(u8 mode, void *mons, u8 monIndex, u8 maxMonIndex, void (*callback)(void))
{
    sMonSummaryScreen = AllocZeroed(sizeof(*sMonSummaryScreen));
    // Kleen | A battle lends its existing portrait buffers. Outside battle
    // the chooser also needs its own buffers before it can take control.
    if (sMonSummaryScreen == NULL
        || (gMonSpritesGfxPtr == NULL && CreateMonSpritesGfxManager(MON_SPR_GFX_MANAGER_A, MON_SPR_GFX_MODE_NORMAL) == NULL))
    {
        TRY_FREE_AND_SET_NULL(sMonSummaryScreen);
        // Kleen | A failed chooser must never reuse the previous move slot.
        if (mode == SUMMARY_MODE_SELECT_MOVE)
            sMoveSlotToReplace = gSpecialVar_0x8005 = MAX_MON_MOVES;
        gLastViewedMonIndex = monIndex;
        SetMainCallback2(callback);
        return;
    }
    sMonSummaryScreen->moveScroll.lineWindow = WINDOW_NONE;
    sMonSummaryScreen->mode = mode;
    sMonSummaryScreen->monList.mons = mons;
    sMonSummaryScreen->curMonIndex = monIndex;
    sMonSummaryScreen->maxMonIndex = maxMonIndex;
    sMonSummaryScreen->callback = callback;

    if (mode == SUMMARY_MODE_BOX)
        sMonSummaryScreen->isBoxMon = TRUE;
    else
        sMonSummaryScreen->isBoxMon = FALSE;

    sMonSummaryScreen->currPageIndex  = PSS_PAGE_COUNT;

    switch (mode)
    {
    case SUMMARY_MODE_NORMAL:
    case SUMMARY_MODE_BOX:
        sMonSummaryScreen->minPageIndex = 0;
        sMonSummaryScreen->maxPageIndex = PSS_PAGE_BATTLE_MOVES;//PSS_PAGE_COUNT - 1;
        break;
    case SUMMARY_MODE_LOCK_MOVES:
        sMonSummaryScreen->minPageIndex = 0;
        sMonSummaryScreen->maxPageIndex = PSS_PAGE_BATTLE_MOVES;//PSS_PAGE_COUNT - 1;
        sMonSummaryScreen->lockMovesFlag = TRUE;
        break;
    case SUMMARY_MODE_SELECT_MOVE:
        sMonSummaryScreen->minPageIndex = 0;
        sMonSummaryScreen->maxPageIndex = PSS_PAGE_BATTLE_MOVES;//PSS_PAGE_COUNT - 1;
        sMonSummaryScreen->currPageIndex = PSS_PAGE_BATTLE_MOVES;
        sMonSummaryScreen->lockMonFlag = TRUE;
        break;
    }

    sMonSummaryScreen->minTabIndex = 0;
    sMonSummaryScreen->maxTabIndex = 2;

    if(sMonSummaryScreen->currPageIndex == PSS_PAGE_COUNT)
        sMonSummaryScreen->currPageIndex = sMonSummaryScreen->minPageIndex;
    sMonSummaryScreen->splitIconSpriteId = 0xFF;
    sMonSummaryScreen->currTabIndex = sMonSummaryScreen->minTabIndex;

    SummaryScreen_SetAnimDelayTaskId(TASK_NONE);

    SetMainCallback2(CB2_InitSummaryScreen);
}

// Keep only one read-only preview. The normal summary change task rebuilds
// it when the player presses Up or Down, without allocating an entire party.
void ShowSafariSummary(u8 index, MainCallback callback)  /* SAFARI_SELECTION */
{
    // Pass the real slot through even on allocation failure, so B or a
    // failed open always brings the player back to the same entry.
    ShowPokemonSummaryScreen(SUMMARY_MODE_LOCK_MOVES, NULL, index, 0, callback);
    if (sMonSummaryScreen != NULL)
    {
        sMonSummaryScreen->isSafari = TRUE;
        sMonSummaryScreen->handleDeoxys = TRUE;
    }
}

// Kleen | Add one to the enemy party index because zero means comparison is off. This makes
// the first enemy slot a valid catch too.
void ShowCatchComparison(u8 partyIndex, u8 caughtIndex, bool8 startOnCatch, MainCallback callback)  /* CATCH_COMPARISON */
{
    ShowPokemonSummaryScreen(SUMMARY_MODE_LOCK_MOVES, gPlayerParty, partyIndex, gPlayerPartyCount - 1, callback);
    if (sMonSummaryScreen != NULL)
    {
        sMonSummaryScreen->caughtSlotPlusOne = caughtIndex + 1;
        sMonSummaryScreen->viewingCatch = startOnCatch;
    }
}

void ShowSelectMovePokemonSummaryScreen(struct Pokemon *mons, u8 monIndex, u8 maxMonIndex, void (*callback)(void), u16 newMove)
{
    ShowPokemonSummaryScreen(SUMMARY_MODE_SELECT_MOVE, mons, monIndex, maxMonIndex, callback);
    if (sMonSummaryScreen != NULL)
        sMonSummaryScreen->newMove = newMove;
}

void ShowPokemonSummaryScreenHandleDeoxys(u8 mode, struct BoxPokemon *mons, u8 monIndex, u8 maxMonIndex, void (*callback)(void))
{
    ShowPokemonSummaryScreen(mode, mons, monIndex, maxMonIndex, callback);
    if (sMonSummaryScreen != NULL)  /* MON_DATA_ACCESS */
        sMonSummaryScreen->handleDeoxys = TRUE;
}

// Kleen | A dot belongs to its exact screen coordinate, even when the
// underlying frame repeats or flips one tile dozens of times. The editor
// stores six independent 30x20 sheets. Zero reveals the original, live
// background, so a partially painted page still follows layout settings.
#if SUMMARY_PAINTED_PAGES
enum { PAINT_INFO, PAINT_SINGLE, PAINT_EGG, PAINT_SKILLS, PAINT_MOVES, PAINT_DETAILS, PAINT_COUNT };
#define CHECK_CANVAS(array) STATIC_ASSERT(sizeof(array) == DISPLAY_WIDTH * DISPLAY_HEIGHT / 2, array##WrongSize)
#if SUMMARY_PAINTED_PAGES & 1
static const u32 sInfoPaint[] = INCBIN_U32("graphics/summary_screen/info_screen.4bpp");
CHECK_CANVAS(sInfoPaint);
#endif
#if SUMMARY_PAINTED_PAGES & 2
static const u32 sSinglePaint[] = INCBIN_U32("graphics/summary_screen/single_screen.4bpp");
CHECK_CANVAS(sSinglePaint);
#endif
#if SUMMARY_PAINTED_PAGES & 4
static const u32 sEggPaint[] = INCBIN_U32("graphics/summary_screen/egg_screen.4bpp");
CHECK_CANVAS(sEggPaint);
#endif
#if SUMMARY_PAINTED_PAGES & 8
static const u32 sSkillsPaint[] = INCBIN_U32("graphics/summary_screen/skills_screen.4bpp");
CHECK_CANVAS(sSkillsPaint);
#endif
#if SUMMARY_PAINTED_PAGES & 16
static const u32 sMovesPaint[] = INCBIN_U32("graphics/summary_screen/moves_screen.4bpp");
CHECK_CANVAS(sMovesPaint);
#endif
#if SUMMARY_PAINTED_PAGES & 32
static const u32 sDetailsPaint[] = INCBIN_U32("graphics/summary_screen/details_screen.4bpp");
CHECK_CANVAS(sDetailsPaint);
#endif
#undef CHECK_CANVAS

static const u32 *const sSummaryPaint[PAINT_COUNT] =
{
#if SUMMARY_PAINTED_PAGES & 1
    [PAINT_INFO] = sInfoPaint,
#endif
#if SUMMARY_PAINTED_PAGES & 2
    [PAINT_SINGLE] = sSinglePaint,
#endif
#if SUMMARY_PAINTED_PAGES & 4
    [PAINT_EGG] = sEggPaint,
#endif
#if SUMMARY_PAINTED_PAGES & 8
    [PAINT_SKILLS] = sSkillsPaint,
#endif
#if SUMMARY_PAINTED_PAGES & 16
    [PAINT_MOVES] = sMovesPaint,
#endif
#if SUMMARY_PAINTED_PAGES & 32
    [PAINT_DETAILS] = sDetailsPaint,
#endif
};

// BG VRAM in 2 KiB screen blocks. 0..13 hold the original 240 tiles
// followed by the 600 independent painted tiles. 14..15 are the page
// and paint maps. 16..28 fit all 821 window tiles. 29..31 still hold
// the two portrait maps and BG0. No extra palette or frame buffer.
#define PAINT_CELL(n) ((MOVE_PANEL_PALETTE << 12) | (240 + (n)))
#define PAINT_FIVE(n) PAINT_CELL(n), PAINT_CELL((n)+1), PAINT_CELL((n)+2), PAINT_CELL((n)+3), PAINT_CELL((n)+4)
#define PAINT_ROW(y) [(y)*32] = PAINT_FIVE((y)*30), PAINT_FIVE((y)*30+5), PAINT_FIVE((y)*30+10), \
                                PAINT_FIVE((y)*30+15), PAINT_FIVE((y)*30+20), PAINT_FIVE((y)*30+25)
static const u16 sPaintMap[32 * 32] =
{
    PAINT_ROW(0),  PAINT_ROW(1),  PAINT_ROW(2),  PAINT_ROW(3),  PAINT_ROW(4),
    PAINT_ROW(5),  PAINT_ROW(6),  PAINT_ROW(7),  PAINT_ROW(8),  PAINT_ROW(9),
    PAINT_ROW(10), PAINT_ROW(11), PAINT_ROW(12), PAINT_ROW(13), PAINT_ROW(14),
    PAINT_ROW(15), PAINT_ROW(16), PAINT_ROW(17), PAINT_ROW(18), PAINT_ROW(19),
};
#undef PAINT_ROW
#undef PAINT_FIVE
#undef PAINT_CELL

// Kleen | The original slide needs both page backgrounds. When one
// is reserved for artwork, switch the other directly to the new panel.
// This keeps the portrait paint visible until the new page is ready.
static void SetPaintedPageMap(void)
{
    u32 page = sMonSummaryScreen->currPageIndex;
    u16 *map = page == PSS_PAGE_INFO
             ? sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_SKILLS][0]  // transparent half
             : sMonSummaryScreen->bgTilemapBuffers[page][1];
    SetBgTilemapBuffer(1, map);
    ScheduleBgCopyTilemapToVram(1);
}

static void UpdateSummaryPaint(void)
{
    u32 page;
    const u32 *pixels;
    if (!sMonSummaryScreen || sMonSummaryScreen->pageScrolling)
        return;

    switch (sMonSummaryScreen->currPageIndex)
    {
    case PSS_PAGE_INFO:
        page = sMonSummaryScreen->summary.isEgg ? PAINT_EGG : UseDualInfoLayout() ? PAINT_INFO : PAINT_SINGLE;
        break;
    case PSS_PAGE_SKILLS:
        page = PAINT_SKILLS;
        break;
    case PSS_PAGE_BATTLE_MOVES:
        page = sMonSummaryScreen->windowIds[PSS_DATA_WINDOW_MOVE_DESCRIPTION] < WINDOWS_MAX
             ? PAINT_DETAILS : PAINT_MOVES;
        break;
    default:
        return;
    }
    if (sMonSummaryScreen->paintPagePlusOne == page + 1)
        return;
    sMonSummaryScreen->paintPagePlusOne = page + 1;
    pixels = sSummaryPaint[page];
    if (pixels)
    {
        // Queue one upload on view changes. Idle frames, scrolling text,
        // stat tabs and selecting another attack reuse the resident sheet.
        LoadBgTiles(2, pixels, DISPLAY_WIDTH * DISPLAY_HEIGHT / 2, 240);
        ShowBg(2);
    }
    else
    {
        HideBg(2);
    }
}
#endif

#if SUMMARY_PAINTED_PAGES & 32
// The two opaque detail windows are on the text layer. Merge the matching
// crop before printing live glyphs so their frames really are paintable at
// every coordinate. Source and destination each use eight nibbles per row.
static void PaintMoveWindow(u8 window, u32 x, u32 y, u32 width, u32 height)
{
    u32 i, row;
    u32 *out = (u32 *)gWindows[window].tileData;
    for (row = 0; row < height; row++)
    {
        const u32 *in = &sDetailsPaint[((y + row) * 30 + x) * 8];
        for (i = 0; i < width * 8; i++, out++)
        {
            u32 value = in[i];
            if (value)
            {
                u32 mask = value | (value >> 1);
                mask = ((mask | (mask >> 2)) & 0x11111111) * 15;
                *out = (*out & ~mask) | value;
            }
        }
    }
}
#endif

static void MainCB2(void)
{
    struct Sprite *portrait = NULL;
    UpdateDescriptionScrolling();  /* SUMMARY_SCROLLING */
    RunTasks();
    AnimateSprites();
    // Closing on this tick can already have released the summary and sprites.
    if (sMonSummaryScreen && sMonSummaryScreen->idle.enabled && sAnimDelayTaskId == TASK_NONE)
    {
        u8 id = sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_MON];
        if (id < MAX_SPRITES)
        {
            portrait = &gSprites[id];
            UpdateMenuMonIdle(&sMonSummaryScreen->idle, portrait, TRUE, FALSE);  /* IDLE_PLAYBACK */
        }
    }
    // Kleen | The summary has its own phase even when it borrows battle tiles.
    if (portrait)
        BuildMenuMonOamBuffer(&sMonSummaryScreen->motion, portrait, NULL, NULL);
    else
        BuildOamBuffer();
#if SUMMARY_PAINTED_PAGES
    UpdateSummaryPaint();
#endif
    DoScheduledBgTilemapCopiesToVram();
    UpdatePaletteFade();
}

static void VBlank(void)
{
    LoadOam();
    ProcessSpriteCopyRequests();
    TransferPlttBuffer();
}

static void CB2_InitSummaryScreen(void)
{
    while (MenuHelpers_ShouldWaitForLinkRecv() != TRUE && LoadGraphics() != TRUE && MenuHelpers_IsLinkActive() != TRUE);
}

static bool8 LoadGraphics(void)
{
    switch (gMain.state)
    {
    case 0:
        SetVBlankHBlankCallbacksToNull();
        ResetVramOamAndBgCntRegs();
        ClearScheduledBgCopiesToVram();
        gMain.state++;
        break;
    case 1:
        ScanlineEffect_Stop();
        gMain.state++;
        break;
    case 2:
        ResetPaletteFade();
        gPaletteFade.bufferTransferDisabled = 1;
        gMain.state++;
        break;
    case 3:
        ResetSpriteData();
        gMain.state++;
        break;
    case 4:
        FreeAllSpritePalettes();
        gMain.state++;
        break;
    case 5:
        InitBGs();
        sMonSummaryScreen->switchCounter = 0;
        gMain.state++;
        break;
    case 6:
        if (DecompressGraphics() != FALSE)
            gMain.state++;
        break;
    case 7:
        ResetWindows();
        gMain.state++;
        break;
    case 8:
        DrawPagination();
        gMain.state++;
        break;
    case 9:
        CopyMonToSummaryStruct(&sMonSummaryScreen->currentMon);
        sMonSummaryScreen->switchCounter = 0;
        gMain.state++;
        break;
    case 10:
        if (ExtractMonDataToSummaryStruct(&sMonSummaryScreen->currentMon) != 0)
            gMain.state++;
        break;
    case 11:
        PrintMonInfo();
        gMain.state++;
        break;
    case 12:
        PrintPageNamesAndStats();
        gMain.state++;
        break;
    case 13:
        PrintPageSpecificText(sMonSummaryScreen->currPageIndex);
        gMain.state++;
        break;
    case 14:
        SetDefaultTilemaps();
        gMain.state++;
        break;
    case 15:
        PutPageWindowTilemaps(sMonSummaryScreen->currPageIndex);
        gMain.state++;
        break;
    case 16:
        ResetSpriteIds();
        CreateMoveTypeIcons();
        sMonSummaryScreen->switchCounter = 0;
        gMain.state++;
        break;
    case 17:
        sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_MON] = LoadMonGfxAndSprite(&sMonSummaryScreen->currentMon, &sMonSummaryScreen->switchCounter);
        if (sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_MON] != SPRITE_NONE)
        {
            sMonSummaryScreen->switchCounter = 0;
            gMain.state++;
        }
        break;
    case 18:
        CreateMonMarkingsSprite(&sMonSummaryScreen->currentMon);
        gMain.state++;
        break;
    case 19:
        CreateCaughtBallSprite(&sMonSummaryScreen->currentMon);
        gMain.state++;
        break;
    case 20:
        CreateSetStatusSprite();
        gMain.state++;
        break;
    case 21:
        SetTypeIcons();
        gMain.state++;
        break;
    case 22:
        if (sMonSummaryScreen->mode != SUMMARY_MODE_SELECT_MOVE)
            CreateTask(Task_HandleInput, 0);
        else
            CreateTask(Task_SetHandleReplaceMoveInput, 0);
        gMain.state++;
        break;
    case 23:
#if SUMMARY_PAINTED_PAGES
        UpdateSummaryPaint();
#endif
        BlendPalettes(PALETTES_ALL, 16, 0);
        gMain.state++;
        break;
    case 24:
        BeginNormalPaletteFade(PALETTES_ALL, 0, 16, 0, RGB_BLACK);
        gPaletteFade.bufferTransferDisabled = 0;
        gMain.state++;
        break;
    default:
        SetVBlankCallback(VBlank);
        SetMainCallback2(MainCB2);
        return TRUE;
    }
    return FALSE;
}

static void InitBGs(void)
{
    ResetBgsAndClearDma3BusyFlags(0);
    InitBgsFromTemplates(0, sBgTemplates, ARRAY_COUNT(sBgTemplates));
#if SUMMARY_PAINTED_PAGES
    // Scheduled map copies are for RAM buffers. This read-only layout is
    // sent from ROM once, and stays resident for the whole Summary visit.
    LoadBgTilemap(2, sPaintMap, sizeof(sPaintMap), 0);
    SetPaintedPageMap();
#else
    SetBgTilemapBuffer(1, sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_BATTLE_MOVES][0]);
    SetBgTilemapBuffer(2, sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_SKILLS][0]);
#endif
    SetBgTilemapBuffer(3, sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_INFO][0]);
    ResetAllBgsCoordinates();
    ScheduleBgCopyTilemapToVram(1);
    ScheduleBgCopyTilemapToVram(2);
    ScheduleBgCopyTilemapToVram(3);
    SetGpuReg(REG_OFFSET_DISPCNT, DISPCNT_OBJ_ON | DISPCNT_OBJ_1D_MAP);
    SetGpuReg(REG_OFFSET_BLDCNT, 0);
    ShowBg(0);
    ShowBg(1);
    ShowBg(2);
    ShowBg(3);
}

// Kleen | Move the panel seams together with the text. The existing
// Skills map supplies all shading, borders and title tiles. Work only on
// its decoded copy so the animated page on the opposite BG is untouched.
static void LayoutSkillsTilemap(u16 *tiles)
{
    u32 row;
    for (row = 7; row <= 12; ++row)
    {
        u16 *line = tiles + row * 32;
        line[15] = line[16];
        line[16] = line[17];
        if (SUMMARY_SKILLS_LEFT_TILES == 11)
        {
            line[21] = line[22];
            line[26] = line[27];
        }
    }

    if (SUMMARY_SKILLS_ITEM_TILES > 10)
    {
        u16 *title = tiles + 3 * 32;
        u32 split = 10 + SUMMARY_SKILLS_ITEM_TILES;
        // Move the entire FRIEND. caption together. In the 8-tile box,
        // shorten its leading gradient instead of clipping the period.
        for (row = 28; row > 19; --row)
            title[row] = title[row - 1];
        title[19] = title[17];
        if (split == 22)
        {
            title[22] = title[21];
            title[21] = title[20];
            title[20] = title[18];
            title[18] = title[17];
        }

        for (row = 4; row <= 5; ++row)
        {
            u16 *line = tiles + row * 32;
            line[split] = line[20];
            line[split - 1] = line[19];
            line[19] = line[18];
            if (split == 22)
                line[20] = line[18];
        }
    }
}

static void LoadSkillsPalette(void)
{
    static const u16 badgeColors[] = { RGB(11, 6, 9), RGB(30, 16, 2), RGB(31, 27, 6) };
    // A private background palette retains the normal nature colors.
    // Preserve bank 6 for the portrait, ability and move windows.
    LoadPalette(&gPlttBufferUnfaded[BG_PLTT_ID(6)], BG_PLTT_ID(9), PLTT_SIZE_4BPP);
    LoadPalette(badgeColors, BG_PLTT_ID(9) + 13, sizeof(badgeColors));
}

static bool8 DecompressGraphics(void)
{
    switch (sMonSummaryScreen->switchCounter)
    {
    case 0:
        ResetTempTileDataBuffers();
        DecompressAndCopyTileDataToVram(1, &gSummaryScreen_Gfx, 0, 0, 0);
        sMonSummaryScreen->switchCounter++;
        break;
    case 1:
        if (FreeTempTileDataBuffersIfPossible() != 1)
        {
            LZDecompressWram(InnatesEnabled() ? gSummaryPage_Info_Tilemap : sSingleAbilityInfoTilemap,
                             sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_INFO][0]);
            sMonSummaryScreen->switchCounter++;
        }
        break;
    case 2:
        LZDecompressWram(gSummaryPage_InfoEgg_Tilemap, sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_INFO][1]);
        sMonSummaryScreen->switchCounter++;
        break;
    case 3:
        LZDecompressWram(gSummaryPage_Skills_Tilemap, sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_SKILLS][1]);
        LayoutSkillsTilemap(sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_SKILLS][1]);
        sMonSummaryScreen->switchCounter++;
        break;
    case 4:
    {
        u16 *page = sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_BATTLE_MOVES][1];
        u32 row;
        LZDecompressWram(gSummaryPage_BattleMoves_Tilemap, page);
        // The portrait stays on BG3. The old sliding EFFECT panel must not
        // peek out on a fast Cancel or a page switch during move learning.
        for (row = 13; row < 20; row++)
        {
            CpuFill16(0, &page[row * 32], 10 * sizeof(u16));
            if (row >= 14)
                CpuCopy16(&page[12 * 32 + 10], &page[row * 32 + 10], 20 * sizeof(u16));
        }
    }
        sMonSummaryScreen->switchCounter++;
        break;
    case 5:
        LZDecompressWram(gSummaryPage_ContestMoves_Tilemap, sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_CONTEST_MOVES][1]);
        sMonSummaryScreen->switchCounter++;
        break;
    case 6:
        LoadCompressedPalette(gSummaryScreen_Pal, BG_PLTT_ID(0), 8 * PLTT_SIZE_4BPP);
        LoadSkillsPalette();
        LoadPalette(sMovePanelPalette, BG_PLTT_ID(MOVE_PANEL_PALETTE), sizeof(sMovePanelPalette));
        LoadPalette(&gPPTextPalette, BG_PLTT_ID(8) + 1, PLTT_SIZEOF(16 - 1));
        sMonSummaryScreen->switchCounter++;
        break;
    case 7:
        LoadCompressedSpriteSheet(&gSpriteSheet_MoveTypes);
        sMonSummaryScreen->switchCounter++;
        break;
    case 8:
        LoadCompressedSpriteSheet(&sMoveSelectorSpriteSheet);
        sMonSummaryScreen->switchCounter++;
        break;
    case 9:
        LoadCompressedSpriteSheet(&sStatusIconsSpriteSheet);
        sMonSummaryScreen->switchCounter++;
        break;
    case 10:
        LoadCompressedSpritePalette(&sStatusIconsSpritePalette);
        sMonSummaryScreen->switchCounter++;
        break;
    case 11:
        LoadCompressedSpritePalette(&sMoveSelectorSpritePal);
        sMonSummaryScreen->switchCounter++;
        break;
    case 12:
        LoadCompressedPalette(gMoveTypes_Pal, OBJ_PLTT_ID(13), 3 * PLTT_SIZE_4BPP);
        LoadCompressedSpriteSheet(&sSpriteSheet_SplitIcons);
        LoadSpritePalette(&sSpritePal_SplitIcons);
        sMonSummaryScreen->switchCounter = 0;
        return TRUE;
    }
    return FALSE;
}

// Kleen | Only show live moves for the in-battle party menu. Catch comparison
// and Safari previews also lock moves, but should display the stored moves.
static bool32 IsBattlePartySummary(void)
{
    return sMonSummaryScreen != NULL && gMain.inBattle && gBattleStruct != NULL
        && sMonSummaryScreen->mode == SUMMARY_MODE_LOCK_MOVES
        && !sMonSummaryScreen->isBoxMon && !sMonSummaryScreen->isSafari
        && !sMonSummaryScreen->caughtSlotPlusOne
        && sMonSummaryScreen->monList.mons == gPlayerParty
        && sMonSummaryScreen->curMonIndex < PARTY_SIZE;
}

static u32 GetSummaryMaxBattler(void)
{
    u32 battler;

    if (!IsBattlePartySummary())
        return MAX_BATTLERS_COUNT;

    // Match the slot, not the species. Transform, duplicates and the second
    // active battler in doubles all need the same mapping after a switch.
    for (battler = 0; battler < gBattlersCount; battler++)
    {
        if (IsBattlerAlive(battler) && GetBattlerSide(battler) == B_SIDE_PLAYER
            && IsDynamaxed(battler) && gBattlerPartyIndexes[battler] < PARTY_SIZE
            && GetPartyIdFromBattlePartyId(gBattlerPartyIndexes[battler]) == sMonSummaryScreen->curMonIndex)
            return battler;
    }
    return MAX_BATTLERS_COUNT;
}

// Kleen | Copy the selected record into the same display buffer whether it came from the
// party or the catch. This lets the usual sprite, move and stat drawing code serve both
// views.
static void CopyMonToSummaryStruct(struct Pokemon *mon)
{
    if (sMonSummaryScreen->isSafari)
    {
        // Never index monList here. Safari records are smaller than a Pokemon
        // and are expanded into the summary's own buffer only when needed.
        RogueSafari_CreatePreview(mon, sMonSummaryScreen->curMonIndex);  /* SAFARI_SELECTION */
        Rogue_CorrectMonDetails(mon, 1);
    }
    else if (sMonSummaryScreen->caughtSlotPlusOne || IsBattlePartySummary())
    {
        // Correct only the display copy when inspecting either party in battle.
        if (sMonSummaryScreen->caughtSlotPlusOne && sMonSummaryScreen->viewingCatch)  /* CATCH_COMPARISON */
            *mon = gEnemyParty[sMonSummaryScreen->caughtSlotPlusOne - 1];
        else
            *mon = gPlayerParty[sMonSummaryScreen->curMonIndex];
        Rogue_CorrectMonDetails(mon, 1);
    }
    else if (!sMonSummaryScreen->isBoxMon)
    {
        struct Pokemon *partyMon = sMonSummaryScreen->monList.mons;
        Rogue_CorrectMonDetails(&partyMon[sMonSummaryScreen->curMonIndex], 1);
        *mon = partyMon[sMonSummaryScreen->curMonIndex];
    }
    else
    {
        struct BoxPokemon *boxMon = sMonSummaryScreen->monList.boxMons;
        Rogue_CorrectBoxMonDetails(&boxMon[sMonSummaryScreen->curMonIndex]);
        BoxMonToMon(&boxMon[sMonSummaryScreen->curMonIndex], mon);
    }
}

static bool8 ExtractMonDataToSummaryStruct(struct Pokemon *mon)
{
    u32 i;
    struct PokeSummary *sum = &sMonSummaryScreen->summary;

    // Spread the data extraction over multiple frames.
    switch (sMonSummaryScreen->switchCounter)
    {
    case 0:
        sum->species = GetMonData(mon, MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS */
        sum->species2 = GetMonData(mon, MON_DATA_SPECIES_OR_EGG, NULL);
        sum->isShiny = GetMonData(mon, MON_DATA_IS_SHINY, NULL);
        sum->genderFlag = GetMonData(mon, MON_DATA_GENDER_FLAG, NULL);
        sum->exp = GetMonData(mon, MON_DATA_EXP, NULL);
        sum->level = GetMonData(mon, MON_DATA_LEVEL, NULL);
        sum->abilityNum = GetMonData(mon, MON_DATA_ABILITY_NUM, NULL);
        sum->item = GetMonData(mon, MON_DATA_HELD_ITEM, NULL);
        sum->pid = GetMonData(mon, MON_DATA_PERSONALITY, NULL);
        sum->isEgg = GetMonData(mon, MON_DATA_IS_EGG, NULL);
        break;
    case 1:
    {
        // Kleen | Keep base IDs for PP and contest data. Use the live slots so
        // copied moves and their remaining PP agree with the Fight menu.
        u32 battler = GetSummaryMaxBattler();
        const struct BattlePokemon *active = battler < MAX_BATTLERS_COUNT ? &gBattleMons[battler] : NULL;
        for (i = 0; i < MAX_MON_MOVES; i++)
        {
            sum->moves[i] = active ? active->moves[i] : GetMonData(mon, MON_DATA_MOVE1+i, NULL);
            if (sum->moves[i] >= MOVES_COUNT)
                sum->moves[i] = MOVE_NONE;
            sum->pp[i] = active ? active->pp[i] : GetMonData(mon, MON_DATA_PP1+i, NULL);
        }
        sum->ppBonuses = active ? active->ppBonuses : GetMonData(mon, MON_DATA_PP_BONUSES, NULL);
        break;
    }
    case 2:
        if (sMonSummaryScreen->monList.mons == gPlayerParty || sMonSummaryScreen->mode == SUMMARY_MODE_BOX || sMonSummaryScreen->handleDeoxys == TRUE)
        {
            sum->nature = GetNature(mon);
            sum->currentHP = GetMonData(mon, MON_DATA_HP, NULL);  /* MON_DATA_ACCESS */
            sum->maxHP = GetMonData(mon, MON_DATA_MAX_HP, NULL);
            sum->atk = GetMonData(mon, MON_DATA_ATK, NULL);
            sum->def = GetMonData(mon, MON_DATA_DEF, NULL);
            sum->spatk = GetMonData(mon, MON_DATA_SPATK, NULL);
            sum->spdef = GetMonData(mon, MON_DATA_SPDEF, NULL);
            sum->speed = GetMonData(mon, MON_DATA_SPEED, NULL);
        }
        else
        {
            sum->nature = GetNature(mon);
            sum->currentHP = GetMonData(mon, MON_DATA_HP, NULL);
            sum->maxHP = GetMonData(mon, MON_DATA_MAX_HP, NULL);
            sum->atk = GetMonData(mon, MON_DATA_ATK2, NULL);
            sum->def = GetMonData(mon, MON_DATA_DEF2, NULL);
            sum->spatk = GetMonData(mon, MON_DATA_SPATK2, NULL);
            sum->spdef = GetMonData(mon, MON_DATA_SPDEF2, NULL);
            sum->speed = GetMonData(mon, MON_DATA_SPEED2, NULL);
        }

        sum->HPIV = GetMonData(mon, MON_DATA_HP_IV, NULL);
        sum->atkIV = GetMonData(mon, MON_DATA_ATK_IV, NULL);
        sum->defIV = GetMonData(mon, MON_DATA_DEF_IV, NULL);  /* MON_DATA_ACCESS */
        sum->spatkIV = GetMonData(mon, MON_DATA_SPATK_IV, NULL);
        sum->spdefIV = GetMonData(mon, MON_DATA_SPDEF_IV, NULL);
        sum->speedIV = GetMonData(mon, MON_DATA_SPEED_IV, NULL);

        sum->HPEV = GetMonData(mon, MON_DATA_HP_EV, NULL);
        sum->atkEV = GetMonData(mon, MON_DATA_ATK_EV, NULL);
        sum->defEV = GetMonData(mon, MON_DATA_DEF_EV, NULL);
        sum->spatkEV = GetMonData(mon, MON_DATA_SPATK_EV, NULL);
        sum->spdefEV = GetMonData(mon, MON_DATA_SPDEF_EV, NULL);
        sum->speedEV = GetMonData(mon, MON_DATA_SPEED_EV, NULL);
        break;
    case 3:
        GetMonData(mon, MON_DATA_OT_NAME, sum->OTName);  /* TRAINER_NAME_STORAGE */
        ConvertInternationalString(sum->OTName, GetMonData(mon, MON_DATA_LANGUAGE, NULL));  /* MON_DATA_ACCESS TRAINER_NAME_STORAGE */
        sum->ailment = GetMonAilment(mon);
        sum->OTGender = GetMonData(mon, MON_DATA_OT_GENDER, NULL);
        sum->OTID = GetMonData(mon, MON_DATA_OT_ID, NULL);
        sum->metLocation = GetMonData(mon, MON_DATA_MET_LOCATION, NULL);
        sum->metLevel = GetMonData(mon, MON_DATA_MET_LEVEL, NULL);
        sum->metGame = GetMonData(mon, MON_DATA_MET_GAME, NULL);
        sum->friendship = GetMonData(mon, MON_DATA_FRIENDSHIP, NULL);
        sum->affection = GetMonAffectionHearts(mon);
        break;
    default:
        sum->ribbonCount = GetMonData(mon, MON_DATA_RIBBON_COUNT, NULL);
        sum->teraType = GetMonData(mon, MON_DATA_TERA_TYPE, NULL);
        sum->gigatamaxFactor = GetMonData(mon, MON_DATA_GIGANTAMAX_FACTOR, NULL);
        return TRUE;
    }
    sMonSummaryScreen->switchCounter++;
    return FALSE;
}

static void SetDefaultTilemaps(void)
{
    if (sMonSummaryScreen->currPageIndex != PSS_PAGE_BATTLE_MOVES && sMonSummaryScreen->currPageIndex != PSS_PAGE_CONTEST_MOVES)
    {
        HandleAppealJamTilemap(0, 0xFF, 0);
    }
    else
    {
        DrawContestMoveHearts(sMonSummaryScreen->summary.moves[sMonSummaryScreen->firstMoveIndex]);
        TilemapFiveMovesDisplay(sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_BATTLE_MOVES][0], 0, FALSE);
#if !SUMMARY_PAINTED_PAGES
        // Kleen | Relearn starts two pages in. Match the layers and scroll
        // offsets of a normal visit to Moves. Putting Info in the Skills
        // buffer on the first slide left covers the ball and status on BG3.
        SetBgTilemapBuffer(1, sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_SKILLS][0]);
        SetBgTilemapBuffer(2, sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_BATTLE_MOVES][0]);
        ChangeBgX(1, 0x10000, BG_COORD_SET);
        ChangeBgX(2, 0x10000, BG_COORD_SET);
        SetBgAttribute(1, BG_ATTR_PRIORITY, 2);
        SetBgAttribute(2, BG_ATTR_PRIORITY, 1);
        ShowBg(1);
        ShowBg(2);
#endif
        ClearWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_SPECIES);
        ClearWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATUS);
    }

    if (sMonSummaryScreen->summary.ailment == AILMENT_NONE)
        HandleStatusTilemap(0, 0xFF);
    else if (sMonSummaryScreen->currPageIndex != PSS_PAGE_BATTLE_MOVES && sMonSummaryScreen->currPageIndex != PSS_PAGE_CONTEST_MOVES)
        PutWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATUS);

    LimitEggSummaryPageDisplay();
    DrawPokerusCuredSymbol(&sMonSummaryScreen->currentMon);
}

static void FreeSummaryScreen(void)
{
    FreeAllWindowBuffers();
    FREE_AND_SET_NULL(sMonSummaryScreen);
}

static void BeginCloseSummaryScreen(u8 taskId)
{
    BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
    gTasks[taskId].func = CloseSummaryScreen;
}

static void CloseSummaryScreen(u8 taskId)
{
    if (MenuHelpers_ShouldWaitForLinkRecv() != TRUE && !gPaletteFade.active)
    {
        SetMainCallback2(sMonSummaryScreen->callback);
        gLastViewedMonIndex = sMonSummaryScreen->curMonIndex;
        SummaryScreen_DestroyAnimDelayTask();
        ResetSpriteData();
        FreeAllSpritePalettes();
        StopCryAndClearCrySongs();
        m4aMPlayVolumeControl(&gMPlayInfo_BGM, TRACKS_ALL, 0x100);
        if (gMonSpritesGfxPtr == NULL)
            DestroyMonSpritesGfxManager(MON_SPR_GFX_MANAGER_A);
        FreeSummaryScreen();
        DestroyTask(taskId);
    }
}

static void Task_HandleInput(u8 taskId)
{
    if (MenuHelpers_ShouldWaitForLinkRecv() != TRUE && !gPaletteFade.active)
    {
        if (sMonSummaryScreen->caughtSlotPlusOne && JOY_NEW(SELECT_BUTTON))
        {
            ChangeSummaryPokemon(taskId, 0);
        }
        else if (JOY_NEW(DPAD_UP))
        {
            ChangeSummaryPokemon(taskId, -1);
        }
        else if (JOY_NEW(DPAD_DOWN))
        {
            ChangeSummaryPokemon(taskId, 1);
        }
        else if (JOY_NEW(DPAD_LEFT))
        {
            ChangePage(taskId, -1);
        }
        else if (JOY_NEW(DPAD_RIGHT))
        {
            ChangePage(taskId, 1);
        }
        else if(GetLRKeysPressed() == MENU_L_PRESSED)
        {
            if(sMonSummaryScreen->currPageIndex == PSS_PAGE_SKILLS)
            {
                ChangeTab(taskId, -1);
            }
        }
        else if(GetLRKeysPressed() == MENU_R_PRESSED)
        {
            if(sMonSummaryScreen->currPageIndex == PSS_PAGE_SKILLS)
            {
                ChangeTab(taskId, 1);
            }
        }
        else if (JOY_NEW(A_BUTTON))
        {
            if(sMonSummaryScreen->currPageIndex == PSS_PAGE_SKILLS)
            {
                ChangeTab(taskId, 1);
            }
            else //if(sMonSummaryScreen->currPageIndex != PSS_PAGE_SKILLS)
            {
                if (sMonSummaryScreen->currPageIndex == PSS_PAGE_INFO)
                {
                    StopPokemonAnimations();
                    PlaySE(SE_SELECT);
                    BeginCloseSummaryScreen(taskId);
                }
                else // Contest or Battle Moves
                {
                    PlaySE(SE_SELECT);
                    SwitchToMoveSelection(taskId);
                }
            }
        }
        else if (JOY_NEW(B_BUTTON))
        {
            StopPokemonAnimations();
            PlaySE(SE_SELECT);
            BeginCloseSummaryScreen(taskId);
        }
    #if DEBUG_POKEMON_MENU == TRUE
        else if (JOY_NEW(SELECT_BUTTON) && !gMain.inBattle && DebugMenuEnabled())  /* DEBUG_MENU_ACCESS */
        {
            sMonSummaryScreen->callback = CB2_Debug_Pokemon;
            StopPokemonAnimations();
            PlaySE(SE_SELECT);
            CloseSummaryScreen(taskId);
        }
    #endif
    }
}

// Up/down cycle through the party and the catch. Select toggles directly  [CATCH_COMPARISON]
// between the catch and the last real slot without closing this screen.
// Kleen | Treat the catch as one extra page beyond either end of the party. A zero step
// toggles back and forth without losing the highlighted slot. Eggs can only appear on the
// info page.
static s8 AdvanceCatchComparison(s8 delta)  /* CATCH_COMPARISON */
{
    s8 index = sMonSummaryScreen->curMonIndex;
    s8 count = sMonSummaryScreen->maxMonIndex + 1;
    bool8 onCatch = sMonSummaryScreen->viewingCatch;

    if (delta == 0 && !onCatch)
    {
        sMonSummaryScreen->viewingCatch = TRUE;
        return index;
    }

    if (onCatch && delta != 0)
        index = delta > 0 ? -1 : count;
    for (;;)
    {
        index += delta;
        if (index < 0 || index >= count)
        {
            if (onCatch)
                return -1;
            sMonSummaryScreen->viewingCatch = TRUE;  /* CATCH_COMPARISON */
            return sMonSummaryScreen->curMonIndex;
        }
        if (GetMonData(&gPlayerParty[index], MON_DATA_SPECIES, NULL) != SPECIES_NONE  /* MON_DATA_ACCESS */
         && (sMonSummaryScreen->currPageIndex == PSS_PAGE_INFO || !GetMonData(&gPlayerParty[index], MON_DATA_IS_EGG, NULL)))
        {
            sMonSummaryScreen->viewingCatch = FALSE;
            return index;
        }
        if (delta == 0)
            return -1;
    }
}

// Kleen | Changing Pokemon takes several frames. Pick a valid destination before starting
// to replace the current picture and text.
static void ChangeSummaryPokemon(u8 taskId, s8 delta)
{
    s16 monId;

    if (!sMonSummaryScreen->lockMonFlag)
    {
        if (sMonSummaryScreen->isSafari)
        {
            monId = RogueSafari_NextOccupiedSlot(sMonSummaryScreen->curMonIndex, delta);  /* SAFARI_SELECTION */
        }
        else if (sMonSummaryScreen->caughtSlotPlusOne)
        {
            monId = AdvanceCatchComparison(delta);  /* CATCH_COMPARISON */
        }
        else if (sMonSummaryScreen->isBoxMon == TRUE)
        {
            if (sMonSummaryScreen->currPageIndex != PSS_PAGE_INFO)
            {
                if (delta == 1)
                    delta = 0;
                else
                    delta = 2;
            }
            else
            {
                if (delta == 1)
                    delta = 1;
                else
                    delta = 3;
            }
            monId = AdvanceStorageMonIndex(sMonSummaryScreen->monList.boxMons, sMonSummaryScreen->curMonIndex, sMonSummaryScreen->maxMonIndex, delta);
        }
        else if (IsMultiBattle() == TRUE)
        {
            monId = AdvanceMultiBattleMonIndex(delta);
        }
        else
        {
            monId = AdvanceMonIndex(delta);
        }

        if (monId != -1)
        {
            StopDescriptionScrolling();  /* SUMMARY_SCROLLING */
            PlaySE(SE_SELECT);
            if (sMonSummaryScreen->summary.ailment != AILMENT_NONE)
            {
                SetSpriteInvisibility(SPRITE_ARR_ID_STATUS, TRUE);
                ClearWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATUS);
                ScheduleBgCopyTilemapToVram(0);
                HandleStatusTilemap(0, 2);
            }
            sMonSummaryScreen->curMonIndex = monId;
            gTasks[taskId].data[0] = 0;
            gTasks[taskId].func = Task_ChangeSummaryMon;
        }
    }
}

static void Task_ChangeSummaryMon(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    switch (data[0])
    {
    case 0:
        StopCryAndClearCrySongs();
        break;
    case 1:
        sMonSummaryScreen->idle.enabled = FALSE;
        SummaryScreen_DestroyAnimDelayTask();
        DestroySpriteAndFreeResources(&gSprites[sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_MON]]);
        break;
    case 2:
        DestroySpriteAndFreeResources(&gSprites[sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_BALL]]);
        break;
    case 3:
        CopyMonToSummaryStruct(&sMonSummaryScreen->currentMon);
        sMonSummaryScreen->switchCounter = 0;
        break;
    case 4:
        if (ExtractMonDataToSummaryStruct(&sMonSummaryScreen->currentMon) == FALSE)
            return;
        break;
    case 5:
        RemoveAndCreateMonMarkingsSprite(&sMonSummaryScreen->currentMon);
        break;
    case 6:
        CreateCaughtBallSprite(&sMonSummaryScreen->currentMon);
        break;
    case 7:
        if (sMonSummaryScreen->summary.ailment != AILMENT_NONE)
            HandleStatusTilemap(10, -2);
        DrawPokerusCuredSymbol(&sMonSummaryScreen->currentMon);
        data[1] = 0;
        break;
    case 8:
        sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_MON] = LoadMonGfxAndSprite(&sMonSummaryScreen->currentMon, &data[1]);
        if (sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_MON] == SPRITE_NONE)
            return;
        gSprites[sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_MON]].data[2] = 1;
        TryDrawExperienceProgressBar();
        data[1] = 0;
        break;
    case 9:
        SetTypeIcons();
        break;
    case 10:
        PrintMonInfo();
        break;
    case 11:
        PrintPageNamesAndStats();
        PrintPageSpecificText(sMonSummaryScreen->currPageIndex);
        LimitEggSummaryPageDisplay();
        break;
    case 12:
        gSprites[sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_MON]].data[2] = 0;
        break;
    default:
        if (!MenuHelpers_ShouldWaitForLinkRecv() && !FuncIsActiveTask(Task_ShowStatusWindow))
        {
            data[0] = 0;
            gTasks[taskId].func = Task_HandleInput;
        }
        return;
    }
    data[0]++;
}

static s8 AdvanceMonIndex(s8 delta)
{
    struct Pokemon *mon = sMonSummaryScreen->monList.mons;

    if (sMonSummaryScreen->currPageIndex == PSS_PAGE_INFO)
    {
        if (delta == -1 && sMonSummaryScreen->curMonIndex == 0)
            return -1;
        else if (delta == 1 && sMonSummaryScreen->curMonIndex >= sMonSummaryScreen->maxMonIndex)
            return -1;
        else
            return sMonSummaryScreen->curMonIndex + delta;
    }
    else
    {
        s8 index = sMonSummaryScreen->curMonIndex;

        do
        {
            index += delta;
            if (index < 0 || index > sMonSummaryScreen->maxMonIndex)
                return -1;
        } while (GetMonData(&mon[index], MON_DATA_IS_EGG, NULL));  /* MON_DATA_ACCESS */
        return index;
    }
}

static s8 AdvanceMultiBattleMonIndex(s8 delta)
{
    struct Pokemon *mons = sMonSummaryScreen->monList.mons;
    s8 index, arrId = 0;
    u8 i;

    for (i = 0; i < PARTY_SIZE; i++)
    {
        if (sMultiBattleOrder[i] == sMonSummaryScreen->curMonIndex)
        {
            arrId = i;
            break;
        }
    }

    while (TRUE)
    {
        const s8 *order = sMultiBattleOrder;

        arrId += delta;
        if (arrId < 0 || arrId >= PARTY_SIZE)
            return -1;
        index = order[arrId];
        if (IsValidToViewInMulti(&mons[index]) == TRUE)
            return index;
    }
}

static bool8 IsValidToViewInMulti(struct Pokemon *mon)
{
    if (GetMonData(mon, MON_DATA_SPECIES, NULL) == SPECIES_NONE)  /* MON_DATA_ACCESS */
        return FALSE;
    // Kleen | Multi battles change the party order. Eggs still have only
    // an Info page, regardless of which slot the player started from.
    return sMonSummaryScreen->currPageIndex == PSS_PAGE_INFO || !GetMonData(mon, MON_DATA_IS_EGG, NULL);
}

#if SUMMARY_PAINTED_PAGES
static void FinishPaintedPage(u8 taskId)
{
    // Kleen | Page windows reuse the same VRAM tiles. Let the original
    // printer fill them off-screen over several ticks, after the outgoing
    // text map is cleared. A synchronous redraw can cross VBlank with new
    // glyphs in the old windows. Reveal panel, text and artwork together.
    u8 page = sMonSummaryScreen->currPageIndex;
    if (FuncIsActiveTask(sTextPrinterTasks[page]))
        return;
    SetPaintedPageMap();
    DrawPagination();
    PutPageWindowTilemaps(page);
    SetTypeIcons();
    TryDrawExperienceProgressBar();
    SwitchTaskToFollowupFunc(taskId);
}
#endif

static void ChangePage(u8 taskId, s8 delta)
{
    struct PokeSummary *summary = &sMonSummaryScreen->summary;
    s16 *data = gTasks[taskId].data;

    if (summary->isEgg)
        return;
    else if (delta == -1 && sMonSummaryScreen->currPageIndex == sMonSummaryScreen->minPageIndex)
        return;
    else if (delta == 1 && sMonSummaryScreen->currPageIndex == sMonSummaryScreen->maxPageIndex)
        return;

    PlaySE(SE_SELECT);
    ClearPageWindowTilemaps(sMonSummaryScreen->currPageIndex);
    sMonSummaryScreen->pageScrolling = TRUE;
    sMonSummaryScreen->currPageIndex += delta;
    // Kleen | The move details occupy the lower half of the portrait.
    // The Move Deleter's Cancel row leaves that area open.
    if (sMonSummaryScreen->mode == SUMMARY_MODE_SELECT_MOVE
        && sMonSummaryScreen->currPageIndex == PSS_PAGE_BATTLE_MOVES
        && (sMonSummaryScreen->newMove != MOVE_NONE || sMonSummaryScreen->firstMoveIndex != MAX_MON_MOVES))
    {
        ClearWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_SPECIES);
        ClearWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATUS);
    }
    sMonSummaryScreen->currTabIndex = 0;
    data[0] = 0;
    TaskFunc transition = delta == 1 ? PssScrollRight : PssScrollLeft;
#if SUMMARY_PAINTED_PAGES
    transition = FinishPaintedPage;
#endif
    SetTaskFuncWithFollowupFunc(taskId, transition, gTasks[taskId].func);
    CreateTextPrinterTask(sMonSummaryScreen->currPageIndex);
    HidePageSpecificSprites();
}

static void ChangeTab(u8 taskId, s8 delta)
{
    struct PokeSummary *summary = &sMonSummaryScreen->summary;

    if (summary->isEgg)
        return;
    else if (delta == -1 && sMonSummaryScreen->currTabIndex == sMonSummaryScreen->minTabIndex)
        return;
    else if (delta == 1 && sMonSummaryScreen->currTabIndex == sMonSummaryScreen->maxTabIndex)
        sMonSummaryScreen->currTabIndex = sMonSummaryScreen->minTabIndex;
    else
        sMonSummaryScreen->currTabIndex += delta;

    PlaySE(SE_SELECT);
    PrintPageNamesAndStats();
    PrintPageSpecificText(sMonSummaryScreen->currPageIndex);
    LimitEggSummaryPageDisplay();
}

static void PssScrollRight(u8 taskId) // Scroll right
{
    s16 *data = gTasks[taskId].data;
    if (data[0] == 0)
    {
        if (sMonSummaryScreen->bgDisplayOrder == 0)
        {
            data[1] = 1;
            SetBgAttribute(1, BG_ATTR_PRIORITY, 1);
            SetBgAttribute(2, BG_ATTR_PRIORITY, 2);
            ScheduleBgCopyTilemapToVram(1);
        }
        else
        {
            data[1] = 2;
            SetBgAttribute(2, BG_ATTR_PRIORITY, 1);
            SetBgAttribute(1, BG_ATTR_PRIORITY, 2);
            ScheduleBgCopyTilemapToVram(2);
        }
        ChangeBgX(data[1], 0, BG_COORD_SET);
        SetBgTilemapBuffer(data[1], sMonSummaryScreen->bgTilemapBuffers[sMonSummaryScreen->currPageIndex][0]);
        ShowBg(1);
        ShowBg(2);
    }
    ChangeBgX(data[1], 0x2000, BG_COORD_ADD);
    data[0] += 32;
    if (data[0] > 0xFF)
        gTasks[taskId].func = PssScrollRightEnd;
}

static void PssScrollRightEnd(u8 taskId) // display right
{
    s16 *data = gTasks[taskId].data;
    sMonSummaryScreen->bgDisplayOrder ^= 1;
    data[1] = 0;
    data[0] = 0;
    DrawPagination();
    PutPageWindowTilemaps(sMonSummaryScreen->currPageIndex);
    SetTypeIcons();
    TryDrawExperienceProgressBar();
    SwitchTaskToFollowupFunc(taskId);
}

static void PssScrollLeft(u8 taskId) // Scroll left
{
    s16 *data = gTasks[taskId].data;
    if (data[0] == 0)
    {
        if (sMonSummaryScreen->bgDisplayOrder == 0)
            data[1] = 2;
        else
            data[1] = 1;
        ChangeBgX(data[1], 0x10000, BG_COORD_SET);
    }
    ChangeBgX(data[1], 0x2000, BG_COORD_SUB);
    data[0] += 32;
    if (data[0] > 0xFF)
        gTasks[taskId].func = PssScrollLeftEnd;
}

static void PssScrollLeftEnd(u8 taskId) // display left
{
    s16 *data = gTasks[taskId].data;
    if (sMonSummaryScreen->bgDisplayOrder == 0)
    {
        SetBgAttribute(1, BG_ATTR_PRIORITY, 1);
        SetBgAttribute(2, BG_ATTR_PRIORITY, 2);
        ScheduleBgCopyTilemapToVram(2);
    }
    else
    {
        SetBgAttribute(2, BG_ATTR_PRIORITY, 1);
        SetBgAttribute(1, BG_ATTR_PRIORITY, 2);
        ScheduleBgCopyTilemapToVram(1);
    }
    if (sMonSummaryScreen->currPageIndex > 1)
    {
        SetBgTilemapBuffer(data[1], sMonSummaryScreen->bgTilemapBuffers[sMonSummaryScreen->currPageIndex - 1][0]);
        ChangeBgX(data[1], 0x10000, BG_COORD_SET);
    }
    ShowBg(1);
    ShowBg(2);
    sMonSummaryScreen->bgDisplayOrder ^= 1;
    data[1] = 0;
    data[0] = 0;
    DrawPagination();
    PutPageWindowTilemaps(sMonSummaryScreen->currPageIndex);
    SetTypeIcons();
    TryDrawExperienceProgressBar();
    SwitchTaskToFollowupFunc(taskId);
}

static void TryDrawExperienceProgressBar(void)
{
    if (sMonSummaryScreen->currPageIndex == PSS_PAGE_SKILLS)
        DrawExperienceProgressBar(&sMonSummaryScreen->currentMon);
}

static void SwitchToMoveSelection(u8 taskId)
{
    u16 move;

    sMonSummaryScreen->firstMoveIndex = 0;
    move = sMonSummaryScreen->summary.moves[sMonSummaryScreen->firstMoveIndex];
    ClearWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_SPECIES);
    if (!gSprites[sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_STATUS]].invisible)
        ClearWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATUS);
    HandleAppealJamTilemap(9, -3, move);
    if (!sMonSummaryScreen->lockMovesFlag)
    {
        ClearWindowTilemap(PSS_LABEL_WINDOW_PROMPT_INFO);
        PutWindowTilemap(PSS_LABEL_WINDOW_PROMPT_SWITCH);
    }
    TilemapFiveMovesDisplay(sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_BATTLE_MOVES][0], 0, FALSE);
    TilemapFiveMovesDisplay(sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_CONTEST_MOVES][0], 1, FALSE);
    PrintMoveDetails(move);
    PrintNewMoveDetailsOrCancelText();
    SetNewMoveTypeIcon();
    ScheduleBgCopyTilemapToVram(0);
    ScheduleBgCopyTilemapToVram(1);
    ScheduleBgCopyTilemapToVram(2);
    CreateMoveSelectorSprites(SPRITE_ARR_ID_MOVE_SELECTOR1);
    gTasks[taskId].func = Task_HandleInput_MoveSelect;
}

static void Task_HandleInput_MoveSelect(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    if (MenuHelpers_ShouldWaitForLinkRecv() != TRUE)
    {
        if (JOY_NEW(DPAD_UP))
        {
            data[0] = 4;
            ChangeSelectedMove(data, -1, &sMonSummaryScreen->firstMoveIndex);
        }
        else if (JOY_NEW(DPAD_DOWN))
        {
            data[0] = 4;
            ChangeSelectedMove(data, 1, &sMonSummaryScreen->firstMoveIndex);
        }
        else if (JOY_NEW(A_BUTTON))
        {
            if (sMonSummaryScreen->lockMovesFlag == TRUE
             || (sMonSummaryScreen->newMove == MOVE_NONE && sMonSummaryScreen->firstMoveIndex == MAX_MON_MOVES))
            {
                PlaySE(SE_SELECT);
                CloseMoveSelectMode(taskId);
            }
            else if (HasMoreThanOneMove() == TRUE)
            {
                PlaySE(SE_SELECT);
                SwitchToMovePositionSwitchMode(taskId);
            }
            else
            {
                PlaySE(SE_FAILURE);
            }
        }
        else if (JOY_NEW(B_BUTTON))
        {
            PlaySE(SE_SELECT);
            CloseMoveSelectMode(taskId);
        }
    }
}

static bool8 HasMoreThanOneMove(void)
{
    u8 i;
    for (i = 1; i < MAX_MON_MOVES; i++)
    {
        if (sMonSummaryScreen->summary.moves[i] != 0)
            return TRUE;
    }
    return FALSE;
}

static void ChangeSelectedMove(s16 *taskData, s8 direction, u8 *moveIndexPtr)
{
    s8 i, newMoveIndex;
    u16 move;

    PlaySE(SE_SELECT);
    newMoveIndex = *moveIndexPtr;
    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        newMoveIndex += direction;
        if (newMoveIndex > taskData[0])
            newMoveIndex = 0;
        else if (newMoveIndex < 0)
            newMoveIndex = taskData[0];

        if (newMoveIndex == MAX_MON_MOVES)
        {
            move = sMonSummaryScreen->newMove;
            break;
        }
        move = sMonSummaryScreen->summary.moves[newMoveIndex];
        if (move != 0)
            break;
    }
    DrawContestMoveHearts(move);
    ScheduleBgCopyTilemapToVram(1);
    ScheduleBgCopyTilemapToVram(2);
    if ((*moveIndexPtr == MAX_MON_MOVES && sMonSummaryScreen->newMove == MOVE_NONE)
        || taskData[1] == 1)
    {
        ClearWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_SPECIES);
        if (!gSprites[sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_STATUS]].invisible)
            ClearWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATUS);
        ScheduleBgCopyTilemapToVram(0);
        HandleAppealJamTilemap(9, -3, move);
    }
    if (*moveIndexPtr != MAX_MON_MOVES
        && newMoveIndex == MAX_MON_MOVES
        && sMonSummaryScreen->newMove == MOVE_NONE)
    {
        if (sMonSummaryScreen->currPageIndex == PSS_PAGE_CONTEST_MOVES)
        {
            ClearWindowTilemap(PSS_LABEL_WINDOW_MOVES_APPEAL_JAM);
            HandleAppealJamTilemap(0, 3, 0);
        }
    }

    // The full-width panel shares tiles with the portrait footer. Map it
    // last so returning from Cancel cannot punch a hole through its text.
    PrintMoveDetails(move);
    *moveIndexPtr = newMoveIndex;
    // Get rid of the 'flicker' effect(while idle) when scrolling.
    if (moveIndexPtr == &sMonSummaryScreen->firstMoveIndex)
        KeepMoveSelectorVisible(SPRITE_ARR_ID_MOVE_SELECTOR1);
    else
        KeepMoveSelectorVisible(SPRITE_ARR_ID_MOVE_SELECTOR2);
}

static void CloseMoveSelectMode(u8 taskId)
{
    DestroyMoveSelectorSprites(SPRITE_ARR_ID_MOVE_SELECTOR1);
    ClearWindowTilemap(PSS_LABEL_WINDOW_PROMPT_SWITCH);
    PutWindowTilemap(PSS_LABEL_WINDOW_PROMPT_INFO);
    PrintMoveDetails(0);
    TilemapFiveMovesDisplay(sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_BATTLE_MOVES][0], 0, TRUE);
    TilemapFiveMovesDisplay(sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_CONTEST_MOVES][0], 1, TRUE);
    AddAndFillMoveNamesWindow();
    if (sMonSummaryScreen->currPageIndex == PSS_PAGE_CONTEST_MOVES && sMonSummaryScreen->firstMoveIndex != MAX_MON_MOVES)
    {
        ClearWindowTilemap(PSS_LABEL_WINDOW_MOVES_APPEAL_JAM);
        HandleAppealJamTilemap(0, 3, 0);
    }
    ScheduleBgCopyTilemapToVram(0);
    ScheduleBgCopyTilemapToVram(1);
    ScheduleBgCopyTilemapToVram(2);
    gTasks[taskId].func = Task_HandleInput;
}

static void SwitchToMovePositionSwitchMode(u8 taskId)
{
    sMonSummaryScreen->secondMoveIndex = sMonSummaryScreen->firstMoveIndex;
    SetMainMoveSelectorColor(1);
    CreateMoveSelectorSprites(SPRITE_ARR_ID_MOVE_SELECTOR2);
    gTasks[taskId].func = Task_HandleInput_MovePositionSwitch;
}

static void Task_HandleInput_MovePositionSwitch(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    if (MenuHelpers_ShouldWaitForLinkRecv() != TRUE)
    {
        if (JOY_NEW(DPAD_UP))
        {
            data[0] = 3;
            ChangeSelectedMove(&data[0], -1, &sMonSummaryScreen->secondMoveIndex);
        }
        else if (JOY_NEW(DPAD_DOWN))
        {
            data[0] = 3;
            ChangeSelectedMove(&data[0], 1, &sMonSummaryScreen->secondMoveIndex);
        }
        else if (JOY_NEW(A_BUTTON))
        {
            if (sMonSummaryScreen->firstMoveIndex == sMonSummaryScreen->secondMoveIndex)
                ExitMovePositionSwitchMode(taskId, FALSE);
            else
                ExitMovePositionSwitchMode(taskId, TRUE);
        }
        else if (JOY_NEW(B_BUTTON))
        {
            ExitMovePositionSwitchMode(taskId, FALSE);
        }
    }
}

static void ExitMovePositionSwitchMode(u8 taskId, bool8 swapMoves)
{
    u16 move;

    PlaySE(SE_SELECT);
    SetMainMoveSelectorColor(0);
    DestroyMoveSelectorSprites(SPRITE_ARR_ID_MOVE_SELECTOR2);

    if (swapMoves == TRUE)
    {
        if (!sMonSummaryScreen->isBoxMon)
        {
            struct Pokemon *mon = sMonSummaryScreen->monList.mons;
            SwapMonMoves(&mon[sMonSummaryScreen->curMonIndex], sMonSummaryScreen->firstMoveIndex, sMonSummaryScreen->secondMoveIndex);
        }
        else
        {
            struct BoxPokemon *boxMon = sMonSummaryScreen->monList.boxMons;
            SwapBoxMonMoves(&boxMon[sMonSummaryScreen->curMonIndex], sMonSummaryScreen->firstMoveIndex, sMonSummaryScreen->secondMoveIndex);
        }
        CopyMonToSummaryStruct(&sMonSummaryScreen->currentMon);
        SwapMovesNamesPP(sMonSummaryScreen->firstMoveIndex, sMonSummaryScreen->secondMoveIndex);
        SwapMovesTypeSprites(sMonSummaryScreen->firstMoveIndex, sMonSummaryScreen->secondMoveIndex);
        sMonSummaryScreen->firstMoveIndex = sMonSummaryScreen->secondMoveIndex;
    }

    move = sMonSummaryScreen->summary.moves[sMonSummaryScreen->firstMoveIndex];
    PrintMoveDetails(move);
    DrawContestMoveHearts(move);
    ScheduleBgCopyTilemapToVram(1);
    ScheduleBgCopyTilemapToVram(2);
    gTasks[taskId].func = Task_HandleInput_MoveSelect;
}

static void SwapMonMoves(struct Pokemon *mon, u8 moveIndex1, u8 moveIndex2)
{
    struct PokeSummary* summary = &sMonSummaryScreen->summary;

    u16 move1 = summary->moves[moveIndex1];
    u16 move2 = summary->moves[moveIndex2];
    u8 move1pp = summary->pp[moveIndex1];
    u8 move2pp = summary->pp[moveIndex2];
    u8 ppBonuses = summary->ppBonuses;

    // Calculate PP bonuses
    u8 ppUpMask1 = gPPUpGetMask[moveIndex1];
    u8 ppBonusMove1 = (ppBonuses & ppUpMask1) >> (moveIndex1 * 2);
    u8 ppUpMask2 = gPPUpGetMask[moveIndex2];
    u8 ppBonusMove2 = (ppBonuses & ppUpMask2) >> (moveIndex2 * 2);
    ppBonuses &= ~ppUpMask1;
    ppBonuses &= ~ppUpMask2;
    ppBonuses |= (ppBonusMove1 << (moveIndex2 * 2)) + (ppBonusMove2 << (moveIndex1 * 2));

    // Swap the moves
    SetMonData(mon, MON_DATA_MOVE1 + moveIndex1, &move2);
    SetMonData(mon, MON_DATA_MOVE1 + moveIndex2, &move1);
    SetMonData(mon, MON_DATA_PP1 + moveIndex1, &move2pp);
    SetMonData(mon, MON_DATA_PP1 + moveIndex2, &move1pp);
    SetMonData(mon, MON_DATA_PP_BONUSES, &ppBonuses);

    summary->moves[moveIndex1] = move2;
    summary->moves[moveIndex2] = move1;

    summary->pp[moveIndex1] = move2pp;
    summary->pp[moveIndex2] = move1pp;

    summary->ppBonuses = ppBonuses;
}

static void SwapBoxMonMoves(struct BoxPokemon *mon, u8 moveIndex1, u8 moveIndex2)
{
    struct PokeSummary* summary = &sMonSummaryScreen->summary;

    u16 move1 = summary->moves[moveIndex1];
    u16 move2 = summary->moves[moveIndex2];
    u8 move1pp = summary->pp[moveIndex1];
    u8 move2pp = summary->pp[moveIndex2];
    u8 ppBonuses = summary->ppBonuses;

    // Calculate PP bonuses
    u8 ppUpMask1 = gPPUpGetMask[moveIndex1];
    u8 ppBonusMove1 = (ppBonuses & ppUpMask1) >> (moveIndex1 * 2);
    u8 ppUpMask2 = gPPUpGetMask[moveIndex2];
    u8 ppBonusMove2 = (ppBonuses & ppUpMask2) >> (moveIndex2 * 2);
    ppBonuses &= ~ppUpMask1;
    ppBonuses &= ~ppUpMask2;
    ppBonuses |= (ppBonusMove1 << (moveIndex2 * 2)) + (ppBonusMove2 << (moveIndex1 * 2));

    // Swap the moves
    SetBoxMonData(mon, MON_DATA_MOVE1 + moveIndex1, &move2);
    SetBoxMonData(mon, MON_DATA_MOVE1 + moveIndex2, &move1);
    SetBoxMonData(mon, MON_DATA_PP1 + moveIndex1, &move2pp);
    SetBoxMonData(mon, MON_DATA_PP1 + moveIndex2, &move1pp);
    SetBoxMonData(mon, MON_DATA_PP_BONUSES, &ppBonuses);

    summary->moves[moveIndex1] = move2;
    summary->moves[moveIndex2] = move1;

    summary->pp[moveIndex1] = move2pp;
    summary->pp[moveIndex2] = move1pp;

    summary->ppBonuses = ppBonuses;
}

static void Task_SetHandleReplaceMoveInput(u8 taskId)
{
    SetNewMoveTypeIcon();
    CreateMoveSelectorSprites(SPRITE_ARR_ID_MOVE_SELECTOR1);
    gTasks[taskId].func = Task_HandleReplaceMoveInput;
}

static void Task_HandleReplaceMoveInput(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    if (MenuHelpers_ShouldWaitForLinkRecv() != TRUE)
    {
        if (gPaletteFade.active != TRUE)
        {
            bool8 onMovesPage = (sMonSummaryScreen->currPageIndex == PSS_PAGE_BATTLE_MOVES);

            if (onMovesPage && JOY_NEW(DPAD_UP))
            {
                data[0] = 4;
                ChangeSelectedMove(data, -1, &sMonSummaryScreen->firstMoveIndex);
            }
            else if (onMovesPage && JOY_NEW(DPAD_DOWN))
            {
                data[0] = 4;
                ChangeSelectedMove(data, 1, &sMonSummaryScreen->firstMoveIndex);
            }
            else if (JOY_NEW(DPAD_LEFT) || GetLRKeysPressed() == MENU_L_PRESSED)
            {
                ChangePage(taskId, -1);
            }
            else if (JOY_NEW(DPAD_RIGHT) || GetLRKeysPressed() == MENU_R_PRESSED)
            {
                ChangePage(taskId, 1);
            }
            else if (JOY_NEW(A_BUTTON))
            {
                if(onMovesPage)
                {
                    if (CanReplaceMove() == TRUE)
                    {
                        StopPokemonAnimations();
                        PlaySE(SE_SELECT);
                        sMoveSlotToReplace = sMonSummaryScreen->firstMoveIndex;
                        gSpecialVar_0x8005 = sMoveSlotToReplace;
                        BeginCloseSummaryScreen(taskId);
                    }
                    else
                    {
                        PlaySE(SE_FAILURE);
                        ShowCantForgetHMsWindow(taskId);
                    }
                }
                else if(sMonSummaryScreen->currPageIndex == PSS_PAGE_SKILLS)
                {
                    ChangeTab(taskId, 1);
                }
            }
            else if (JOY_NEW(B_BUTTON))
            {
                StopPokemonAnimations();
                PlaySE(SE_SELECT);
                sMoveSlotToReplace = MAX_MON_MOVES;
                gSpecialVar_0x8005 = MAX_MON_MOVES;
                BeginCloseSummaryScreen(taskId);
            }
        }
    }
}

static bool8 CanReplaceMove(void)
{
    if (sMonSummaryScreen->firstMoveIndex == MAX_MON_MOVES
        || sMonSummaryScreen->newMove == MOVE_NONE
        || IsMoveHM(sMonSummaryScreen->summary.moves[sMonSummaryScreen->firstMoveIndex]) != TRUE)
        return TRUE;
    else
        return FALSE;
}

static void ShowCantForgetHMsWindow(u8 taskId)
{
    ClearWindowTilemap(PSS_LABEL_WINDOW_MOVES_POWER_ACC);
    ClearWindowTilemap(PSS_LABEL_WINDOW_MOVES_APPEAL_JAM);
    if (sMonSummaryScreen->splitIconSpriteId < MAX_SPRITES)
        gSprites[sMonSummaryScreen->splitIconSpriteId].invisible = TRUE;
    ScheduleBgCopyTilemapToVram(0);
    HandleAppealJamTilemap(0, 3, 0);
    PrintHMMovesCantBeForgotten();
    gTasks[taskId].func = Task_HandleInputCantForgetHMsMoves;
}

// This redraws the power/accuracy window when the player scrolls out of the "HM Moves can't be forgotten" message
static void Task_HandleInputCantForgetHMsMoves(u8 taskId)
{
    s16 *data = gTasks[taskId].data;
    u16 move;
    if (!FuncIsActiveTask(Task_ShowAppealJamWindow))
    {
        if (JOY_NEW(DPAD_UP))
        {
            data[1] = 1;
            data[0] = 4;
            ChangeSelectedMove(&data[0], -1, &sMonSummaryScreen->firstMoveIndex);
            data[1] = 0;
            gTasks[taskId].func = Task_HandleReplaceMoveInput;
        }
        else if (JOY_NEW(DPAD_DOWN))
        {
            data[1] = 1;
            data[0] = 4;
            ChangeSelectedMove(&data[0], 1, &sMonSummaryScreen->firstMoveIndex);
            data[1] = 0;
            gTasks[taskId].func = Task_HandleReplaceMoveInput;
        }
        else if (JOY_NEW(DPAD_LEFT) || GetLRKeysPressed() == MENU_L_PRESSED)
        {
            if (sMonSummaryScreen->currPageIndex > sMonSummaryScreen->minPageIndex)
            {
                ClearWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_SPECIES);
                if (!gSprites[sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_STATUS]].invisible)
                    ClearWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATUS);
                move = sMonSummaryScreen->summary.moves[sMonSummaryScreen->firstMoveIndex];
                gTasks[taskId].func = Task_HandleReplaceMoveInput;
                ChangePage(taskId, -1);
                HandleAppealJamTilemap(9, -2, move);
            }
        }
        else if (JOY_NEW(DPAD_RIGHT) || GetLRKeysPressed() == MENU_R_PRESSED)
        {
            if (sMonSummaryScreen->currPageIndex < sMonSummaryScreen->maxPageIndex)
            {
                ClearWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_SPECIES);
                if (!gSprites[sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_STATUS]].invisible)
                    ClearWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATUS);
                move = sMonSummaryScreen->summary.moves[sMonSummaryScreen->firstMoveIndex];
                gTasks[taskId].func = Task_HandleReplaceMoveInput;
                ChangePage(taskId, 1);
                HandleAppealJamTilemap(9, -2, move);
            }
        }
        else if (JOY_NEW(A_BUTTON | B_BUTTON))
        {
            ClearWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_SPECIES);
            if (!gSprites[sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_STATUS]].invisible)
                ClearWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATUS);
            move = sMonSummaryScreen->summary.moves[sMonSummaryScreen->firstMoveIndex];
            PrintMoveDetails(move);
            ScheduleBgCopyTilemapToVram(0);
            HandleAppealJamTilemap(9, -3, move);
            gTasks[taskId].func = Task_HandleReplaceMoveInput;
        }
    }
}

u8 GetMoveSlotToReplace(void)
{
    return sMoveSlotToReplace;
}

static void DrawPagination(void) // Updates the pagination dots at the top of the summary screen
{
    u16 *tilemap = Alloc(8 * PSS_PAGE_COUNT);
    u8 i;

    for (i = 0; i < PSS_PAGE_COUNT; i++)
    {
        u8 j = i * 2;

        if (i < sMonSummaryScreen->minPageIndex)
        {
            tilemap[j + 0] = 0x40;
            tilemap[j + 1] = 0x40;
            tilemap[j + 2 * PSS_PAGE_COUNT] = 0x50;
            tilemap[j + 2 * PSS_PAGE_COUNT + 1] = 0x50;
        }
        else if (i > sMonSummaryScreen->maxPageIndex)
        {
            tilemap[j + 0] = 0x4A;
            tilemap[j + 1] = 0x4A;
            tilemap[j + 2 * PSS_PAGE_COUNT] = 0x5A;
            tilemap[j + 2 * PSS_PAGE_COUNT + 1] = 0x5A;
        }
        else if (i < sMonSummaryScreen->currPageIndex)
        {
            tilemap[j + 0] = 0x46;
            tilemap[j + 1] = 0x47;
            tilemap[j + 2 * PSS_PAGE_COUNT] = 0x56;
            tilemap[j + 2 * PSS_PAGE_COUNT + 1] = 0x57;
        }
        else if (i == sMonSummaryScreen->currPageIndex)
        {
            if (i != sMonSummaryScreen->maxPageIndex)
            {
                tilemap[j + 0] = 0x41;
                tilemap[j + 1] = 0x42;
                tilemap[j + 2 * PSS_PAGE_COUNT] = 0x51;
                tilemap[j + 2 * PSS_PAGE_COUNT + 1] = 0x52;
            }
            else
            {
                tilemap[j + 0] = 0x4B;
                tilemap[j + 1] = 0x4C;
                tilemap[j + 2 * PSS_PAGE_COUNT] = 0x5B;
                tilemap[j + 2 * PSS_PAGE_COUNT + 1] = 0x5C;
            }
        }
        else if (i != sMonSummaryScreen->maxPageIndex)
        {
            tilemap[j + 0] = 0x43;
            tilemap[j + 1] = 0x44;
            tilemap[j + 2 * PSS_PAGE_COUNT] = 0x53;
            tilemap[j + 2 * PSS_PAGE_COUNT + 1] = 0x54;
        }
        else
        {
            tilemap[j + 0] = 0x48;
            tilemap[j + 1] = 0x49;
            tilemap[j + 2 * PSS_PAGE_COUNT] = 0x58;
            tilemap[j + 2 * PSS_PAGE_COUNT + 1] = 0x59;
        }
    }
    CopyToBgTilemapBufferRect_ChangePalette(3, tilemap, 11, 0, PSS_PAGE_COUNT * 2, 2, 16);
    ScheduleBgCopyTilemapToVram(3);
    Free(tilemap);
}

static void ChangeTilemap(const struct TilemapCtrl *unkStruct, u16 *dest, u8 c, bool8 d)
{
    u16 i;
    u16 *alloced = Alloc(unkStruct->field_6 * 2 * unkStruct->field_7);
    CpuFill16(unkStruct->field_4, alloced, unkStruct->field_6 * 2 * unkStruct->field_7);
    if (unkStruct->field_6 != c)
    {
        if (!d)
        {
            for (i = 0; i < unkStruct->field_7; i++)
                CpuCopy16(&unkStruct->gfx[c + unkStruct->field_6 * i], &alloced[unkStruct->field_6 * i], (unkStruct->field_6 - c) * 2);
        }
        else
        {
            for (i = 0; i < unkStruct->field_7; i++)
                CpuCopy16(&unkStruct->gfx[unkStruct->field_6 * i], &alloced[c + unkStruct->field_6 * i], (unkStruct->field_6 - c) * 2);
        }
    }

    for (i = 0; i < unkStruct->field_7; i++)
        CpuCopy16(&alloced[unkStruct->field_6 * i], &dest[(unkStruct->field_9 + i) * 32 + unkStruct->field_8], unkStruct->field_6 * 2);

    Free(alloced);
}

static void HandleAppealJamTilemap(u16 a, s16 b, u16 move)
{
    // Kleen | A hidden Contest task otherwise re-maps the species
    // window three frames after moving the cursor onto Cancel.
    if (sMonSummaryScreen->currPageIndex != PSS_PAGE_CONTEST_MOVES)
        return;

    if (b > sContestMoveTilemapCtrl.field_6)
        b = sContestMoveTilemapCtrl.field_6;

    if (b == 0 || b == sContestMoveTilemapCtrl.field_6)
    {
        ChangeTilemap(&sContestMoveTilemapCtrl, sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_CONTEST_MOVES][0], b, TRUE);
    }
    else
    {
        u8 taskId = FindTaskIdByFunc(Task_ShowAppealJamWindow);
        if (taskId == TASK_NONE)
            taskId = CreateTask(Task_ShowAppealJamWindow, 8);
        gTasks[taskId].data[0] = b;
        gTasks[taskId].data[1] = a;
        gTasks[taskId].data[2] = move;
    }
}

static void Task_ShowAppealJamWindow(u8 taskId)
{
    s16 *data = gTasks[taskId].data;
    data[1] += data[0];
    if (data[1] < 0)
    {
        data[1] = 0;
    }
    else if (data[1] > sContestMoveTilemapCtrl.field_6)
    {
        data[1] = sContestMoveTilemapCtrl.field_6;
    }
    ChangeTilemap(&sContestMoveTilemapCtrl, sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_CONTEST_MOVES][0], data[1], TRUE);
    if (data[1] <= 0 || data[1] >= sContestMoveTilemapCtrl.field_6)
    {
        if (data[0] < 0)
        {
            if (sMonSummaryScreen->currPageIndex == PSS_PAGE_CONTEST_MOVES && FuncIsActiveTask(PssScrollRight) == 0)
                PutWindowTilemap(PSS_LABEL_WINDOW_MOVES_APPEAL_JAM);
            DrawContestMoveHearts(data[2]);
        }
        else
        {
            if (!gSprites[sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_STATUS]].invisible)
            {
                PutWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATUS);
            }
            PutWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_SPECIES);
        }
        ScheduleBgCopyTilemapToVram(0);
        DestroyTask(taskId);
    }
    ScheduleBgCopyTilemapToVram(1);
    ScheduleBgCopyTilemapToVram(2);
}

static void HandleStatusTilemap(u16 a, s16 b)
{
    if (b > sStatusTilemapCtrl1.field_6)
        b = sStatusTilemapCtrl1.field_6;
    if (b == 0 || b == sStatusTilemapCtrl1.field_6)
    {
        ChangeTilemap(&sStatusTilemapCtrl1, sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_INFO][0], b, FALSE);
        ChangeTilemap(&sStatusTilemapCtrl2, sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_INFO][0], b, FALSE);
    }
    else
    {
        u8 taskId = CreateTask(Task_ShowStatusWindow, 8);
        gTasks[taskId].data[0] = b;
        gTasks[taskId].data[1] = a;
    }
}

static void Task_ShowStatusWindow(u8 taskId)
{
    s16 *data = gTasks[taskId].data;
    data[1] += data[0];
    if (data[1] < 0)
        data[1] = 0;
    else if (data[1] > sStatusTilemapCtrl1.field_6)
        data[1] = sStatusTilemapCtrl1.field_6;
    ChangeTilemap(&sStatusTilemapCtrl1, sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_INFO][0], data[1], FALSE);
    ChangeTilemap(&sStatusTilemapCtrl2, sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_INFO][0], data[1], FALSE);
    ScheduleBgCopyTilemapToVram(3);
    if (data[1] <= 0 || data[1] >= sStatusTilemapCtrl1.field_6)
    {
        if (data[0] < 0)
        {
            CreateSetStatusSprite();
            PutWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATUS);
            ScheduleBgCopyTilemapToVram(0);
        }
        DestroyTask(taskId);
    }
}

// Toggles the "Cancel" window that appears when selecting a move
static void TilemapFiveMovesDisplay(u16 *dst, u16 palette, bool8 remove)
{
    u16 i, id;

    // Rows 11..13 hold the bottom of the list. The description begins
    // on row 14. Restore both empty rows on B, including after a swap.
    palette *= 0x1000;
    id = 0x56A;
    for (i = 0; i < 20; i++)
    {
        const u16 *row = &gSummaryScreen_MoveEffect_Cancel_Tilemap[i];
        dst[id + i] = row[remove ? 20 : 0] + palette;
        dst[id + i + 0x20] = row[remove ? 40 : 0] + palette;
        dst[id + i + 0x40] = row[remove ? 40 : 20] + palette;
    }
}

static void DrawPokerusCuredSymbol(struct Pokemon *mon) // This checks if the mon has been cured of pokerus
{
    // removed the part linked to pokerus
    sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_INFO][0][0x223] = 0x81A;
    sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_INFO][1][0x223] = 0x81A;
    ScheduleBgCopyTilemapToVram(3);
}

static void SetMonPicBackgroundPalette(bool8 isMonShiny)
{
    if (!isMonShiny)
        SetBgTilemapPalette(3, 1, 4, 8, 8, 0);
    else
        SetBgTilemapPalette(3, 1, 4, 8, 8, 5);
    ScheduleBgCopyTilemapToVram(3);
}

static void DrawExperienceProgressBar(struct Pokemon *unused)
{
    s64 numExpProgressBarTicks;
    struct PokeSummary *summary = &sMonSummaryScreen->summary;
    u16 *dst;
    u8 i;

    if (summary->level < MAX_LEVEL)
    {
        u32 expBetweenLevels = Rogue_ModifyExperienceTables(gSpeciesInfo[summary->species].growthRate, summary->level + 1) - Rogue_ModifyExperienceTables(gSpeciesInfo[summary->species].growthRate, summary->level);
        u32 expSinceLastLevel = summary->exp - Rogue_ModifyExperienceTables(gSpeciesInfo[summary->species].growthRate, summary->level);

        // Calculate the number of 1-pixel "ticks" to illuminate in the experience progress bar.
        // There are 8 tiles that make up the bar, and each tile has 8 "ticks". Hence, the numerator
        // is multiplied by 64.
        numExpProgressBarTicks = expSinceLastLevel * 64 / expBetweenLevels;
        if (numExpProgressBarTicks == 0 && expSinceLastLevel != 0)
            numExpProgressBarTicks = 1;
    }
    else
    {
        numExpProgressBarTicks = 0;
    }

    dst = &sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_SKILLS][1][0x255];
    for (i = 0; i < 8; i++)
    {
        if (numExpProgressBarTicks > 7)
            dst[i] = 0x206A;
        else
            dst[i] = 0x2062 + (numExpProgressBarTicks % 8);
        numExpProgressBarTicks -= 8;
        if (numExpProgressBarTicks < 0)
            numExpProgressBarTicks = 0;
    }

    if (SUMMARY_PAINTED_PAGES || GetBgTilemapBuffer(1) == sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_SKILLS][0])
        ScheduleBgCopyTilemapToVram(1);
    else
        ScheduleBgCopyTilemapToVram(2);
}

static void DrawContestMoveHearts(u16 move)
{
    u16 *tilemap = sMonSummaryScreen->bgTilemapBuffers[PSS_PAGE_CONTEST_MOVES][1];
    u8 i;

    if (move != MOVE_NONE)
    {
        // Draw appeal hearts
        u8 effectValue = gContestEffects[gContestMoves[move].effect].appeal;
        if (effectValue != 0xFF)
            effectValue /= 10;

        for (i = 0; i < MAX_CONTEST_MOVE_HEARTS; i++)
        {
            if (effectValue != 0xFF && i < effectValue)
                tilemap[(i / 4 * 32) + (i & 3) + 0x1E6] = TILE_FILLED_APPEAL_HEART;
            else
                tilemap[(i / 4 * 32) + (i & 3) + 0x1E6] = TILE_EMPTY_APPEAL_HEART;
        }

        // Draw jam hearts
        effectValue = gContestEffects[gContestMoves[move].effect].jam;
        if (effectValue != 0xFF)
            effectValue /= 10;

        for (i = 0; i < MAX_CONTEST_MOVE_HEARTS; i++)
        {
            if (effectValue != 0xFF && i < effectValue)
                tilemap[(i / 4 * 32) + (i & 3) + 0x226] = TILE_FILLED_JAM_HEART;
            else
                tilemap[(i / 4 * 32) + (i & 3) + 0x226] = TILE_EMPTY_JAM_HEART;
        }
    }
}

static void LimitEggSummaryPageDisplay(void) // If the pokemon is an egg, limit the number of pages displayed to 1
{
    if (sMonSummaryScreen->summary.isEgg)
        ChangeBgX(3, 0x10000, BG_COORD_SET);
    else
        ChangeBgX(3, 0, BG_COORD_SET);
}

static void ResetWindows(void)
{
    u8 i;

    InitWindows(sSummaryTemplate);
    SetWindowAttribute(PSS_LABEL_WINDOW_POKEMON_INFO_TYPE, WINDOW_TILEMAP_TOP, InfoTypeRow());
    DeactivateAllTextPrinters();
    for (i = 0; i < PSS_LABEL_WINDOW_END; i++)
        FillWindowPixelBuffer(i, PIXEL_FILL(0));
    for (i = 0; i < ARRAY_COUNT(sMonSummaryScreen->windowIds); i++)
        sMonSummaryScreen->windowIds[i] = WINDOW_NONE;
}

static void PrintTextOnWindow(u8 windowId, const u8 *string, u8 x, u8 y, u8 lineSpacing, u8 colorId)
{
    AddTextPrinterParameterized4(windowId, FONT_NORMAL, x, y, 0, lineSpacing, sTextColors[colorId], 0, string);
}

static void PrintMonInfo(void)
{
    FillWindowPixelBuffer(PSS_LABEL_WINDOW_PORTRAIT_DEX_NUMBER, PIXEL_FILL(0));
    FillWindowPixelBuffer(PSS_LABEL_WINDOW_PORTRAIT_NICKNAME, PIXEL_FILL(0));
    FillWindowPixelBuffer(PSS_LABEL_WINDOW_PORTRAIT_SPECIES, PIXEL_FILL(0));
    if (!sMonSummaryScreen->summary.isEgg)
        PrintNotEggInfo();
    else
        PrintEggInfo();
    ScheduleBgCopyTilemapToVram(0);
}

static void PrintNotEggInfo(void)
{
    u8 strArray[16];
    struct Pokemon *mon = &sMonSummaryScreen->currentMon;
    struct PokeSummary *summary = &sMonSummaryScreen->summary;
    u16 dexNum = SpeciesToPokedexNum(summary->species);

    if (sMonSummaryScreen->viewingCatch)  /* CATCH_COMPARISON */
    {
        static const u8 sText_Caught[] = _("Caught");
        PrintTextOnWindow(PSS_LABEL_WINDOW_PORTRAIT_DEX_NUMBER, sText_Caught, 0, 1, 0, IsMonShiny(mon) ? 7 : 1);
        SetMonPicBackgroundPalette(IsMonShiny(mon));
        PutWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_DEX_NUMBER);
    }
    else if (dexNum != 0xFFFF)
    {
        u8 digitCount = (NATIONAL_DEX_COUNT > 999 && IsNationalPokedexEnabled()) ? 4 : 3; 
        StringCopy(gStringVar1, &gText_NumberClear01[0]);
        ConvertIntToDecimalStringN(gStringVar2, dexNum, STR_CONV_MODE_LEADING_ZEROS, digitCount);
        StringAppend(gStringVar1, gStringVar2);
        if (!IsMonShiny(mon))
        {
            PrintTextOnWindow(PSS_LABEL_WINDOW_PORTRAIT_DEX_NUMBER, gStringVar1, 0, 1, 0, 1);
            SetMonPicBackgroundPalette(FALSE);
        }
        else
        {
            PrintTextOnWindow(PSS_LABEL_WINDOW_PORTRAIT_DEX_NUMBER, gStringVar1, 0, 1, 0, 7);
            SetMonPicBackgroundPalette(TRUE);
        }
        PutWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_DEX_NUMBER);
    }
    else
    {
        ClearWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_DEX_NUMBER);
        if (!IsMonShiny(mon))
            SetMonPicBackgroundPalette(FALSE);
        else
            SetMonPicBackgroundPalette(TRUE);
    }
    StringCopy(gStringVar1, gText_LevelSymbol);
    ConvertIntToDecimalStringN(gStringVar2, summary->level, STR_CONV_MODE_LEFT_ALIGN, 3);
    StringAppend(gStringVar1, gStringVar2);
    PrintTextOnWindow(PSS_LABEL_WINDOW_PORTRAIT_SPECIES, gStringVar1, 24, 17, 0, 1);
    GetMonNickname(mon, gStringVar1);
    PrintTextOnWindow(PSS_LABEL_WINDOW_PORTRAIT_NICKNAME, gStringVar1, 0, 1, 0, 1);
    strArray[0] = CHAR_SLASH;
    StringCopy(&strArray[1], &GetSpeciesName(summary->species2)[0]);
    PrintTextOnWindow(PSS_LABEL_WINDOW_PORTRAIT_SPECIES, strArray, 0, 1, 0, 1);
    PrintGenderSymbol(mon, summary->species2);
    PutWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_NICKNAME);
    PutWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_SPECIES);
}

static void PrintEggInfo(void)
{
    GetMonNickname(&sMonSummaryScreen->currentMon, gStringVar1);
    PrintTextOnWindow(PSS_LABEL_WINDOW_PORTRAIT_NICKNAME, gStringVar1, 0, 1, 0, 1);
    PutWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_NICKNAME);
    ClearWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_DEX_NUMBER);
    ClearWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_SPECIES);
}

static void PrintGenderSymbol(struct Pokemon *mon, u16 species)
{
    if (species != SPECIES_NIDORAN_M && species != SPECIES_NIDORAN_F)
    {
        switch (GetMonGender(mon))
        {
        case MON_MALE:
            PrintTextOnWindow(PSS_LABEL_WINDOW_PORTRAIT_SPECIES, gText_MaleSymbol, 57, 17, 0, 3);
            break;
        case MON_FEMALE:
            PrintTextOnWindow(PSS_LABEL_WINDOW_PORTRAIT_SPECIES, gText_FemaleSymbol, 57, 17, 0, 4);
            break;
        }
    }
}

static void PrintAOrBButtonIcon(u8 windowId, bool8 bButton, u32 x)
{
    const u8 *button;
    if (!bButton)
        button = sButtons_Gfx[0];
    else
        button = sButtons_Gfx[1];

    BlitBitmapToWindow(windowId, button, x, 0, 16, 16);
}

static u8 SelectStatColor(u16 statType)
{
    u8 result = ModifyStatByNature(sMonSummaryScreen->summary.nature, 100, statType);
    return result > 100 ? SUMMARY_TEXT_COLOR_RED : (result < 100 ? SUMMARY_TEXT_COLOR_BLUE : 1);
}

static void PrintPageNamesAndStats(void)
{
    int stringXPos;
    int iconXPos;

    PrintTextOnWindow(PSS_LABEL_WINDOW_POKEMON_INFO_TITLE, gText_PkmnInfo, 2, 1, 0, 1);
    PrintTextOnWindow(PSS_LABEL_WINDOW_POKEMON_SKILLS_TITLE, gText_PkmnSkills, 2, 1, 0, 1);
    PrintTextOnWindow(PSS_LABEL_WINDOW_BATTLE_MOVES_TITLE, gText_BattleMoves, 2, 1, 0, 1);
    PrintTextOnWindow(PSS_LABEL_WINDOW_CONTEST_MOVES_TITLE, gText_ContestMoves, 2, 1, 0, 1);

    stringXPos = GetStringRightAlignXOffset(FONT_NORMAL, gText_Cancel2, 62);
    iconXPos = stringXPos - 16;
    if (iconXPos < 0)
        iconXPos = 0;
    PrintAOrBButtonIcon(PSS_LABEL_WINDOW_PROMPT_CANCEL, FALSE, iconXPos);
    PrintTextOnWindow(PSS_LABEL_WINDOW_PROMPT_CANCEL, gText_Cancel2, stringXPos, 1, 0, 0);

    stringXPos = GetStringRightAlignXOffset(FONT_NORMAL, gText_Info, 62);
    iconXPos = stringXPos - 16;
    if (iconXPos < 0)
        iconXPos = 0;
    PrintAOrBButtonIcon(PSS_LABEL_WINDOW_PROMPT_INFO, FALSE, iconXPos);
    PrintTextOnWindow(PSS_LABEL_WINDOW_PROMPT_INFO, gText_Info, stringXPos, 1, 0, 0);

    stringXPos = GetStringRightAlignXOffset(FONT_NORMAL, gText_Switch, 62);
    iconXPos = stringXPos - 16;
    if (iconXPos < 0)
        iconXPos = 0;
    PrintAOrBButtonIcon(PSS_LABEL_WINDOW_PROMPT_SWITCH, FALSE, iconXPos);
    PrintTextOnWindow(PSS_LABEL_WINDOW_PROMPT_SWITCH, gText_Switch, stringXPos, 1, 0, 0);

    PrintTextOnWindow(PSS_LABEL_WINDOW_POKEMON_INFO_RENTAL, gText_RentalPkmn, 0, 1, 0, 1);
    PrintTextOnWindow(PSS_LABEL_WINDOW_POKEMON_INFO_TYPE, gText_TypeSlash, 0, 1, 0, 0);
    PrintTextOnWindow(PSS_LABEL_WINDOW_POKEMON_SKILLS_EXP, gText_ExpPoints, 6, 1, 0, 1);
    PrintTextOnWindow(PSS_LABEL_WINDOW_POKEMON_SKILLS_EXP, gText_NextLv, 6, 17, 0, 1);
    PrintTextOnWindow(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATUS, gText_Status, 2, 1, 0, 1);
    PrintTextOnWindow(PSS_LABEL_WINDOW_MOVES_APPEAL_JAM, gText_Appeal, 0, 1, 0, 1);
    PrintTextOnWindow(PSS_LABEL_WINDOW_MOVES_APPEAL_JAM, gText_Jam, 0, 17, 0, 1);
}

static void PutPageWindowTilemaps(u8 page)
{
    u8 i;

    sMonSummaryScreen->pageScrolling = FALSE;
    if (sMonSummaryScreen->mode == SUMMARY_MODE_SELECT_MOVE && page < PSS_PAGE_BATTLE_MOVES)
    {
        PutWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_SPECIES);
        if (sMonSummaryScreen->summary.ailment != AILMENT_NONE)
            PutWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATUS);
    }

    ClearWindowTilemap(PSS_LABEL_WINDOW_POKEMON_INFO_TITLE);
    ClearWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_TITLE);
    ClearWindowTilemap(PSS_LABEL_WINDOW_BATTLE_MOVES_TITLE);
    ClearWindowTilemap(PSS_LABEL_WINDOW_CONTEST_MOVES_TITLE);

    switch (page)
    {
    case PSS_PAGE_INFO:
        PutWindowTilemap(PSS_LABEL_WINDOW_POKEMON_INFO_TITLE);
        if (sMonSummaryScreen->mode != SUMMARY_MODE_SELECT_MOVE)
        {
            PutWindowTilemap(PSS_LABEL_WINDOW_PROMPT_CANCEL);
        }
        if (InBattleFactory() == TRUE || InSlateportBattleTent() == TRUE)
            PutWindowTilemap(PSS_LABEL_WINDOW_POKEMON_INFO_RENTAL);
        PutWindowTilemap(PSS_LABEL_WINDOW_POKEMON_INFO_TYPE);
        break;
    case PSS_PAGE_SKILLS:
        PutWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_TITLE);
        PutWindowTilemap(PSS_LABEL_WINDOW_PROMPT_INFO);
        PutWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATS_LEFT);
        PutWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATS_RIGHT);
        PutWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_EXP);
        break;
    case PSS_PAGE_BATTLE_MOVES:
        PutWindowTilemap(PSS_LABEL_WINDOW_BATTLE_MOVES_TITLE);
        if (sMonSummaryScreen->mode == SUMMARY_MODE_SELECT_MOVE)
        {
            if (sMonSummaryScreen->windowIds[PSS_DATA_WINDOW_MOVE_DESCRIPTION] < WINDOWS_MAX
                && (sMonSummaryScreen->newMove != MOVE_NONE || sMonSummaryScreen->firstMoveIndex != MAX_MON_MOVES))
            {
                PutWindowTilemap(PSS_LABEL_WINDOW_MOVES_POWER_ACC);
                if (sMonSummaryScreen->splitIconSpriteId < MAX_SPRITES)
                    gSprites[sMonSummaryScreen->splitIconSpriteId].invisible = FALSE;
            }
        }
        else
        {
            PutWindowTilemap(PSS_LABEL_WINDOW_PROMPT_INFO);
        }
        break;
    case PSS_PAGE_CONTEST_MOVES:
        PutWindowTilemap(PSS_LABEL_WINDOW_CONTEST_MOVES_TITLE);
        if (sMonSummaryScreen->mode == SUMMARY_MODE_SELECT_MOVE)
        {
            if (sMonSummaryScreen->newMove != MOVE_NONE || sMonSummaryScreen->firstMoveIndex != MAX_MON_MOVES)
                PutWindowTilemap(PSS_LABEL_WINDOW_MOVES_APPEAL_JAM);
        }
        else
        {
            PutWindowTilemap(PSS_LABEL_WINDOW_PROMPT_INFO);
        }
        break;
    }

    // Kleen | Each page uses only some of these slots. Passing WINDOW_NONE
    // to PutWindowTilemap treats unrelated memory as a window and can
    // overwrite the text layer when returning from Info to Skills.
    for (i = 0; i < ARRAY_COUNT(sMonSummaryScreen->windowIds); i++)
    {
        u8 windowId = sMonSummaryScreen->windowIds[i];
        if (windowId < WINDOWS_MAX)
            PutWindowTilemap(windowId);
    }

    ScheduleBgCopyTilemapToVram(0);
}

static void ClearPageWindowTilemaps(u8 page)
{
    u8 i;
    StopDescriptionScrolling();  /* SUMMARY_SCROLLING */

    switch (page)
    {
    case PSS_PAGE_INFO:
        if (sMonSummaryScreen->mode != SUMMARY_MODE_SELECT_MOVE)
        {
            ClearWindowTilemap(PSS_LABEL_WINDOW_PROMPT_CANCEL);
        }
        if (InBattleFactory() == TRUE || InSlateportBattleTent() == TRUE)
            ClearWindowTilemap(PSS_LABEL_WINDOW_POKEMON_INFO_RENTAL);
        ClearWindowTilemap(PSS_LABEL_WINDOW_POKEMON_INFO_TYPE);
        break;
    case PSS_PAGE_SKILLS:
        ClearWindowTilemap(PSS_LABEL_WINDOW_PROMPT_INFO);
        ClearWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATS_LEFT);
        ClearWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATS_RIGHT);
        ClearWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_EXP);
        break;
    case PSS_PAGE_BATTLE_MOVES:
        if (sMonSummaryScreen->mode == SUMMARY_MODE_SELECT_MOVE)
        {
            if (sMonSummaryScreen->newMove != MOVE_NONE || sMonSummaryScreen->firstMoveIndex != MAX_MON_MOVES)
            {
                ClearWindowTilemap(PSS_LABEL_WINDOW_MOVES_POWER_ACC);
                if (sMonSummaryScreen->splitIconSpriteId < MAX_SPRITES)
                    gSprites[sMonSummaryScreen->splitIconSpriteId].invisible = TRUE;
            }
        }
        else
        {
            ClearWindowTilemap(PSS_LABEL_WINDOW_PROMPT_INFO);
        }
        break;
    case PSS_PAGE_CONTEST_MOVES:
        if (sMonSummaryScreen->mode == SUMMARY_MODE_SELECT_MOVE)
        {
            if (sMonSummaryScreen->newMove != MOVE_NONE || sMonSummaryScreen->firstMoveIndex != MAX_MON_MOVES)
                ClearWindowTilemap(PSS_LABEL_WINDOW_MOVES_APPEAL_JAM);
        }
        else
        {
            ClearWindowTilemap(PSS_LABEL_WINDOW_PROMPT_INFO);
        }
        break;
    }

    for (i = 0; i < ARRAY_COUNT(sMonSummaryScreen->windowIds); i++)
        RemoveWindowByIndex(i);

    ScheduleBgCopyTilemapToVram(0);
}

static u8 AddWindowFromTemplateList(const struct WindowTemplate *template, u8 templateId)
{
    u8 *windowIdPtr = &sMonSummaryScreen->windowIds[templateId];
    if (*windowIdPtr == WINDOW_NONE)
    {
        *windowIdPtr = AddWindow(&template[templateId]);
        if (*windowIdPtr < WINDOWS_MAX)
            FillWindowPixelBuffer(*windowIdPtr, PIXEL_FILL(0));
    }
    return *windowIdPtr;
}

static u8 AddInfoWindow(u8 templateId)
{
    return AddWindowFromTemplateList(UseDualInfoLayout() ? sPageInfoTemplate : sSingleAbilityInfoTemplate, templateId);
}

static void RemoveWindowByIndex(u8 windowIndex)
{
    u8 *windowIdPtr = &sMonSummaryScreen->windowIds[windowIndex];
    if (*windowIdPtr != WINDOW_NONE)
    {
        ClearWindowTilemap(*windowIdPtr);
        RemoveWindow(*windowIdPtr);
        *windowIdPtr = WINDOW_NONE;
    }
}

static void PrintPageSpecificText(u8 pageIndex)
{
    u16 i;
    StopDescriptionScrolling();  /* SUMMARY_SCROLLING */
    for (i = 0; i < ARRAY_COUNT(sMonSummaryScreen->windowIds); i++)
    {
        if (sMonSummaryScreen->windowIds[i] != WINDOW_NONE)
            FillWindowPixelBuffer(sMonSummaryScreen->windowIds[i], PIXEL_FILL(0));
    }
    sTextPrinterFunctions[pageIndex]();
}

static void CreateTextPrinterTask(u8 pageIndex)
{
    CreateTask(sTextPrinterTasks[pageIndex], 16);
}

static void PrintInfoPageText(void)
{
    // Kleen | Browsing the party normally reuses the windows. Switching
    // between an egg and a dual-ability mon changes their size and position.
    u8 row = InfoTypeRow();
    bool32 rebuild = sMonSummaryScreen->windowIds[PSS_DATA_WINDOW_INFO_ABILITY] != WINDOW_NONE
        && gWindows[PSS_LABEL_WINDOW_POKEMON_INFO_TYPE].window.tilemapTop != row;
    if (rebuild)
        ClearPageWindowTilemaps(PSS_PAGE_INFO);
    SetWindowAttribute(PSS_LABEL_WINDOW_POKEMON_INFO_TYPE, WINDOW_TILEMAP_TOP, row);
    if (sMonSummaryScreen->summary.isEgg)
    {
        PrintEggOTName();
        PrintEggOTID();
        PrintEggState();
        PrintEggMemo();
    }
    else
    {
        PrintMonOTName();
        PrintMonOTID();
        PrintMonAbilityName();
        PrintMonAbilityDescription();
        BufferMonTrainerMemo();
        PrintMonTrainerMemo();
    }
    if (rebuild)
        PutPageWindowTilemaps(PSS_PAGE_INFO);
}

static void Task_PrintInfoPage(u8 taskId)
{
    s16 *data = gTasks[taskId].data;
    switch (data[0])
    {
    case 1:
        PrintMonOTName();
        break;
    case 2:
        PrintMonOTID();
        break;
    case 3:
        PrintMonAbilityName();
        break;
    case 4:
        PrintMonAbilityDescription();
        break;
    case 5:
        BufferMonTrainerMemo();
        break;
    case 6:
        PrintMonTrainerMemo();
        break;
    case 7:
        DestroyTask(taskId);
        return;
    }
    data[0]++;
}

static u8 const sText_UniqueMon[] = _("Unique {PKMN}");

static void PrintMonOTName(void)
{
    int x, windowId;
    if (InBattleFactory() != TRUE && InSlateportBattleTent() != TRUE)
    {
        u32 customMonId = RogueGift_GetCustomMonIdBySpecies(sMonSummaryScreen->summary.species, sMonSummaryScreen->summary.OTID);
        windowId = AddInfoWindow(PSS_DATA_WINDOW_INFO_ORIGINAL_TRAINER);

        if(customMonId != 0 && RogueGift_DisplayCustomMonRarity(customMonId))
        {
            // Print "Unique Pokémon"
            PrintTextOnWindow(windowId, sText_UniqueMon, 0, 1, 0, 1);
        }
        else
        {
            PrintTextOnWindow(windowId, gText_OTSlash, 0, 1, 0, 1);
            x = GetStringWidth(FONT_NORMAL, gText_OTSlash, 0);
            if (sMonSummaryScreen->summary.OTGender == 0)
                PrintTextOnWindow(windowId, sMonSummaryScreen->summary.OTName, x, 1, 0, 5);
            else
                PrintTextOnWindow(windowId, sMonSummaryScreen->summary.OTName, x, 1, 0, 6);
        }
    }
}

static void PrintMonOTID(void)
{
    int xPos;
    if (InBattleFactory() != TRUE && InSlateportBattleTent() != TRUE)
    {
        u32 customMonId = RogueGift_GetCustomMonIdBySpecies(sMonSummaryScreen->summary.species, sMonSummaryScreen->summary.OTID);

        if(customMonId != 0 && RogueGift_DisplayCustomMonRarity(customMonId))
        {
            // This row is a rarity label, independent of the player's name.
            u8 rarity = (customMonId & OTID_FLAG_DYNAMIC_CUSTOM_MON)  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY */
                ? sMonSummaryScreen->currentMon.box.traits.rarity
                : RogueGift_GetCustomMonRarity(customMonId);
            StringCopy(gStringVar1, RogueGift_GetRarityName(rarity));
            xPos = GetStringRightAlignXOffset(FONT_NORMAL, gStringVar1, 56);
            
            if (sMonSummaryScreen->summary.OTGender == 0)
                PrintTextOnWindow(AddInfoWindow(PSS_DATA_WINDOW_INFO_ID), gStringVar1, xPos, 1, 0, 5);
            else
                PrintTextOnWindow(AddInfoWindow(PSS_DATA_WINDOW_INFO_ID), gStringVar1, xPos, 1, 0, 6);
        }
        else
        {
            ConvertIntToDecimalStringN(StringCopy(gStringVar1, gText_IDNumber2), (u16)sMonSummaryScreen->summary.OTID, STR_CONV_MODE_LEADING_ZEROS, 5);
            xPos = GetStringRightAlignXOffset(FONT_NORMAL, gStringVar1, 56);
            PrintTextOnWindow(AddInfoWindow(PSS_DATA_WINDOW_INFO_ID), gStringVar1, xPos, 1, 0, 1);
        }
    }
}

static u8 const sText_GmaxFactor[] = _("GMAX");
static u8 const sText_InnateLocked[] = _("Locked");
static u8 const sText_InnateGlobal[] = _("Global");

static void PrintMonAbilityName(void)
{
    struct Pokemon *mon = &sMonSummaryScreen->currentMon;
    u16 ability = GetMonData(mon, MON_DATA_ABILITY, NULL);
    bool32 dual = InnatesEnabled();
    u16 ability2 = dual ? GetMonData(mon, MON_DATA_INNATE_ID, NULL) : ABILITY_NONE;
    u8 window = AddInfoWindow(PSS_DATA_WINDOW_INFO_ABILITY);
    PrintTextOnWindow(window, gAbilityNames[ability], 0, 1, 0, dual ? SUMMARY_TEXT_COLOR_RED : 1);
    if (ability2 != ABILITY_NONE)
    {
        bool32 unlocked = GetMonData(mon, MON_DATA_INNATE_ACTIVE, NULL);  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
        bool32 active = GetMonData(mon, MON_DATA_ABILITY_2, NULL) != ABILITY_NONE;
        PrintTextOnWindow(window, gAbilityNames[ability2], 0, 32, 0, active ? 2 : 13);
        if (!unlocked)
            PrintTextOnWindow(window, active ? sText_InnateGlobal : sText_InnateLocked, 104, 32, 0, active ? SUMMARY_TEXT_COLOR_BLUE : 13);
    }
    // Kleen | A mastered pre-evolution can carry an unlock for later.
    enum RogueGmaxStatus gmax = Rogue_GetGmaxStatus(sMonSummaryScreen->summary.species, sMonSummaryScreen->summary.gigatamaxFactor);
    if (gmax == ROGUE_GMAX_FACTOR || gmax == ROGUE_GMAX_MASTERY)
    {
        PrintTextOnWindow(window, sText_GmaxFactor, 118, 1, 0, SUMMARY_TEXT_COLOR_RED);
    }
}

// Keep the compact move text and power consistent across the Summary,
// Move Relearner and TM screens. The battle move table itself stays constant.
static const u8 sSpeedBallDescription[] = _("Uses the user's Speed\ninstead of Sp. Atk.");
static const u8 sStandardIceBurn[] = _("Hits on the next turn.\nMay burn the target.");
static const u8 sStandardFreezeShock[] = _("Hits on the next turn.\nMay paralyze the target.");
static const u8 sIllusionBoostDescription[] = _("Appears as a partner. Deals 30% more damage while disguised.");  /* DISGUISE_DEFENDER ILLUSION_POWER */

u32 GetDisplayedMovePower(u16 move)  /* MOVE_POWER_PREVIEW */
{
    if (move >= MOVES_COUNT_ALL)
        return 0;
    if (move == MOVE_ELECTRO_BALL && !BattleTweakEnabled(TWEAK_SPEED_BALL))  /* ELECTRO_BALL_TWEAK */
        return 1; // Variable power is shown as dashes.
    return gBattleMoves[move].power;
}

static const u8 *GetMoveDescriptionForDisplay(u16 move, bool32 summary)
{
    // Kleen | Both regular description tables end before the Max Move IDs.
    if (IsMaxMove(move))
        return sMaxMoveDescriptions[move - FIRST_MAX_MOVE];
    if (move == MOVE_NONE || move >= MOVES_COUNT)
        return gNotDoneYetDescription;
    if (move == MOVE_ELECTRO_BALL && BattleTweakEnabled(TWEAK_SPEED_BALL))
        return sSpeedBallDescription;
    // Kleen | Both the shop and the longer Summary text must follow the
    // charge rule. The normal versions have no stat gain or field shortcut.
    if ((move == MOVE_ICE_BURN || move == MOVE_FREEZE_SHOCK) && !BattleTweakEnabled(TWEAK_ICE_CHARGE))
        return move == MOVE_ICE_BURN ? sStandardIceBurn : sStandardFreezeShock;
    if (summary && sSummaryMoveDescriptions[move] != NULL)
        return sSummaryMoveDescriptions[move];
    return gMoveDescriptionPointers[move - 1];
}

const u8 *GetDisplayedMoveDescription(u16 move)
{
    return GetMoveDescriptionForDisplay(move, FALSE);
}

static const u8 *GetSummaryAbilityDescription(u16 ability)
{
    if (ability == ABILITY_ILLUSION && BattleTweakEnabled(TWEAK_ILLUSION_BOOST))  /* ILLUSION_POWER */
        return sIllusionBoostDescription;
    // Kleen | Describe the effect that remains when the personal field
    // is off. Keep the real name and the saved ability in either slot.
    if ((ability == ABILITY_TURBOBLAZE && !BattleTweakEnabled(TWEAK_TURBOBLAZE_SUN))
        || (ability == ABILITY_TERAVOLT && !BattleTweakEnabled(TWEAK_TERAVOLT_TERRAIN)))
        return sSummaryAbilityDescriptions[ABILITY_MOLD_BREAKER];
    if (sSummaryAbilityDescriptions[ability] != NULL)
        return sSummaryAbilityDescriptions[ability];
    return gAbilityDescriptionPointers[ability];
}

const u8 *GetSummaryMoveDescription(u16 move)
{
    return GetMoveDescriptionForDisplay(move, TRUE);  /* MOVE_POWER_PREVIEW */
}

// Timings in frames at normal GBA speed (about 60 fps).
#define ABILITY_HOLD_FRAMES  105
#define ABILITY_PIXEL_FRAMES   2
#define MOVE_HOLD_FRAMES     165
#define MOVE_LINE_FRAMES     110
#define MOVE_PIXEL_FRAMES      2
#define DESC_LINE_HEIGHT      16
#define ABILITY_WIDTH        144
#define MOVE_MARGIN            6
#define MOVE_LINE_WIDTH      (160 - 2 * MOVE_MARGIN)

// Kleen | Stop the old text before changing pages. Otherwise the next frame could write
// part of the old description into a newly reused window.
static void StopDescriptionScrolling(void)  /* SUMMARY_SCROLLING */
{
    sMonSummaryScreen->abilities[0].start = NULL;
    sMonSummaryScreen->abilities[1].start = NULL;
    sMonSummaryScreen->moveScroll.start = NULL;
}

static u8 AbilityChar(u8 c)
{
    return c == CHAR_NEWLINE ? CHAR_SPACE : c;
}

// Kleen | The original single description starts one pixel lower. Keep
// the same baseline on the first frame and throughout the scrolling loop.
static u8 AbilityTextTop(u8 window, u8 index)
{
    return gWindows[window].window.height == 4 ? 17 : 16 + 32 * index;
}

// Kleen | Prepare a separate scrolling position for each ability. Short text can stay still
// while a longer description beside it keeps moving.
static void StartAbilityScroll(u8 window, u8 index, const u8 *text, u8 color)  /* SUMMARY_SCROLLING DUAL_ABILITY_LOGIC */
{
    struct SummaryScroll *scroll = &sMonSummaryScreen->abilities[index];
    u8 line[ABILITY_WIDTH + 1];
    u32 width = 0, i;
    u8 y = AbilityTextTop(window, index);
    bool32 flattened = FALSE;

    // Limit even the initial draw. A long string can wrap the printer's 8-bit X.
    for (i = 0; text[i] != EOS; i++)
    {
        u8 c = AbilityChar(text[i]);
        u32 advance = gFontNormalLatinGlyphWidths[c];
        flattened |= c != text[i];
        line[i] = c;
        if (width + advance > ABILITY_WIDTH)
        {
            // The window clips the last glyph. Resume at its first unseen column.
            scroll->start = text;
            scroll->next = text + i;
            scroll->step = ABILITY_WIDTH - width;
            scroll->color = color;
            scroll->wait = ABILITY_HOLD_FRAMES;  /* SUMMARY_SCROLLING */
            line[i + (width < ABILITY_WIDTH)] = EOS;
            PrintTextOnWindow(window, line, 0, y, 0, color);
            return;
        }
        width += advance;
    }
    scroll->start = NULL;
    line[i] = EOS;
    PrintTextOnWindow(window, flattened ? line : text, 0, y, 0, color);
}

// A 4bpp tile row occupies one word. Adjacent tiles are eight words apart.
// Kleen | The GBA stores 8 by 8 tiles. Each row of eight pixels fits in one 32-bit word.
// For y = 10, skip one complete band of tiles and take row 2 inside the first tile of the
// next band.
static u32 *WindowRow(u8 window, u32 y)
{
    return (u32 *)gWindows[window].tileData + (y & ~7) * gWindows[window].window.width + (y & 7);
}

// Kleen | Each step moves the description one pixel left. Decode the next letter a column
// at a time and feed it into the right edge. The hold and pixel delays control reading time
// and motion separately.
static void UpdateAbilityScroll(u8 window, u8 index)  /* SUMMARY_SCROLLING */
{
    struct SummaryScroll *scroll = &sMonSummaryScreen->abilities[index];
    u32 rows[16], x, y;
    u8 top = AbilityTextTop(window, index);
    const u16 *glyph;
    const u8 *colors;
    u8 c;

    if (scroll->start == NULL || --scroll->wait != 0)
        return;
    if (*scroll->next == EOS)
    {
        FillWindowPixelRect(window, 0, 0, top, ABILITY_WIDTH, 15);
        StartAbilityScroll(window, index, scroll->start, scroll->color);  /* SUMMARY_SCROLLING DUAL_ABILITY_LOGIC */
        return;
    }

    // Only shift the 15 glyph rows. Both names and the status label share this window.
    c = AbilityChar(*scroll->next);
    colors = sTextColors[scroll->color];
    GenerateFontHalfRowLookupTable(colors[1], colors[0], colors[2]);
    glyph = gFontNormalLatinGlyphs + 32 * c + (scroll->step & 8);
    DecompressGlyphTile(glyph, rows);
    DecompressGlyphTile(glyph + 16, rows + 8);
    for (y = 0; y < 15; y++)
    {
        u32 *dst = WindowRow(window, top + y);
        u32 pixel = rows[y] >> (4 * (scroll->step & 7));
        for (x = 1; x < ABILITY_WIDTH / 8; x++, dst += 8)
            // Kleen | Four bits encode one palette index. Shifting by four frees one pixel
            // at the right. The same row of the next tile is eight words away, so dst[8]
            // supplies the missing pixel.
            *dst = (*dst >> 4) | (dst[8] << 28);
        *dst = (*dst >> 4) | (pixel << 28);
    }
    // Kleen | Window memory is the working copy. Upload just the two tile rows containing
    // this description to video memory so the player sees the change.
    CopyWindowRectToVram(window, COPYWIN_GFX, 0, top / 8, ABILITY_WIDTH / 8, 2);
    if (++scroll->step == gFontNormalLatinGlyphWidths[c])
    {
        scroll->next++;
        scroll->step = 0;
    }
    scroll->wait = *scroll->next == EOS ? ABILITY_HOLD_FRAMES : ABILITY_PIXEL_FRAMES;  /* SUMMARY_SCROLLING */
}

// Kleen | The tutor uses the bottom four tile rows of a larger window.
// Its stats, price and type icons must remain still while the text moves.
#define TUTOR_DESC_TOP 64
#define TUTOR_MARGIN 3
#define DESC_HEIGHT (2 * DESC_LINE_HEIGHT)
STATIC_ASSERT(TUTOR_DESC_TOP % TILE_HEIGHT == 0 && DESC_HEIGHT % TILE_HEIGHT == 0,
              tutor_description_must_cover_whole_tile_rows);

static const u8 *DrawDescriptionLine(u8 window, u8 y, const u8 *text, bool32 tutor)
{
    u8 line[MOVE_LINE_WIDTH + 1];
    const u8 *widths = tutor ? gFontNarrowLatinGlyphWidths : gFontNormalLatinGlyphWidths;
    u32 margin = tutor ? TUTOR_MARGIN : MOVE_MARGIN;
    u32 limit = gWindows[window].window.width * 8 - 2 * margin;
    u32 n = 0, width = 0, space = 0;

    // Kleen | The original line breaks fit the wider summary. Reflow them
    // as spaces in the tutor so a single word need not occupy a whole row.
    while (n < MOVE_LINE_WIDTH && text[n] != EOS && (tutor || text[n] != CHAR_NEWLINE))
    {
        u8 ch = text[n] == CHAR_NEWLINE ? CHAR_SPACE : text[n];
        if (ch == CHAR_SPACE)
            space = n;
        width += widths[ch];
        if (width > limit)
        {
            if (space != 0)
                n = space;
            break;
        }
        line[n++] = ch;
    }
    line[n] = EOS;
    if (tutor)
        AddTextPrinterParameterized(window, FONT_NARROW, line, margin, y, TEXT_SKIP_DRAW, NULL);
    else
        AddTextPrinterParameterized4(window, FONT_NORMAL, margin, y, 0, 0, sTextColors[0], TEXT_SKIP_DRAW, line);
    text += n;
    while (*text == CHAR_SPACE)
        text++;
    if (*text == CHAR_NEWLINE)
        text++;
    return text;
}

static const u8 *DrawMoveLine(u8 window, u8 y, const u8 *text)
{
    return DrawDescriptionLine(window, y, text, FALSE);
}

void StartMoveDescriptionScroll(struct MoveDescriptionScroll *scroll, u8 window, const u8 *text, bool32 tutor)
{
    u32 top = tutor ? TUTOR_DESC_TOP : 0;
    const u8 *next = DrawDescriptionLine(window, top, text, tutor);
    if (*next != EOS)
        next = DrawDescriptionLine(window, top + DESC_LINE_HEIGHT, next, tutor);
    if (!tutor)
        FillWindowPixelRect(window, 0, 0, 0, gWindows[window].window.width * 8, 1);
    CopyWindowToVram(window, COPYWIN_GFX);
    scroll->start = *next != EOS ? text : NULL;
    scroll->next = next;
    scroll->step = 0;
    scroll->wait = MOVE_HOLD_FRAMES;
}

// Kleen | Measure in pixels, never in characters. Fold the line breaks
// authored for the old 148 px column back into spaces. A very long word
// breaks at a glyph boundary and always advances the read pointer.
struct SummaryMoveLine
{
    const u8 *begin;
    u16 count;
    u16 pixels;
};

static const u8 *FitSummaryMoveLine(struct SummaryMoveLine *line, const u8 *text, u8 font, u32 limit)
{
    const u8 *widths = font == FONT_NARROW ? gFontNarrowLatinGlyphWidths : gFontNormalLatinGlyphWidths;
    u32 count = 0, pixels = 0, lastSpace = 0, atSpace = 0;

    while (*text == CHAR_SPACE || *text == CHAR_NEWLINE)
        ++text;
    line->begin = text;
    while (text[count] != EOS && count < DISPLAY_WIDTH)
    {
        u8 c = AbilityChar(text[count]);
        if (c == CHAR_SPACE)
        {
            lastSpace = count;
            atSpace = pixels;
        }
        if (pixels + widths[c] > limit)
        {
            if (lastSpace)
            {
                count = lastSpace;
                pixels = atSpace;
            }
            break;
        }
        pixels += widths[c];
        ++count;
    }
    line->count = count;
    line->pixels = pixels;
    text += count;
    while (*text == CHAR_SPACE || *text == CHAR_NEWLINE)
        ++text;
    return text;
}

#define SUMMARY_MOVE_LINES 3
#define SUMMARY_MOVE_PAGE_FRAMES 240

// Kleen | The nine 8 × 8 tiles in the PNG are arranged as they appear
// on screen. Copy the corners once, repeat each edge along its own axis,
// and repeat the center in both directions. Work directly in the existing
// window buffer, including transparent pixels, to clear the previous page
// completely before lettering. Only the finished page is sent to VRAM.
static const u32 sSummaryDescriptionFrame[] = INCBIN_U32("graphics/summary_screen/description_frame.4bpp");
STATIC_ASSERT(sizeof(sSummaryDescriptionFrame) == 9 * 32, SummaryFrameMustBe24x24);

static void DrawSummaryDescriptionFrame(u8 window)
{
    u32 *dst = (u32 *)gWindows[window].tileData;
    u32 y, x;
    for (y = 0; y < 6; ++y)
    {
        const u32 *row = &sSummaryDescriptionFrame[(y == 0 ? 0 : y == 5 ? 2 : 1) * 3 * 8];
        for (x = 0; x < DISPLAY_WIDTH / 8; ++x)
        {
            u32 column = x == 0 ? 0 : x == DISPLAY_WIDTH / 8 - 1 ? 2 : 1;
            memcpy(dst, row + column * 8, 8 * sizeof(*dst));
            dst += 8;
        }
    }
}

static void DrawSummaryMovePage(u8 window, const u8 *text)
{
    struct MoveDescriptionScroll *state = &sMonSummaryScreen->moveScroll;
    struct SummaryMoveLine lines[SUMMARY_MOVE_LINES];
    const u8 *next;
    u8 line[DISPLAY_WIDTH + 1];
    u32 i, n, rows;
    u8 font = SUMMARY_MOVES_FONT == 1 ? FONT_NARROW : FONT_NORMAL;
    u32 limit = DISPLAY_WIDTH - 2 * SUMMARY_MOVES_TEXT_PAD;

    // Prefer the original font. Measure only a single page before choosing
    // narrow text, then draw once so no intermediate layout can flash.
    for (;;)
    {
        next = text;
        for (rows = 0; rows < SUMMARY_MOVE_LINES && *next != EOS; ++rows)
            next = FitSummaryMoveLine(&lines[rows], next, font, limit);
        if (*next == EOS || font == FONT_NARROW || SUMMARY_MOVES_FONT != 0)
            break;
        font = FONT_NARROW;
    }

    DrawSummaryDescriptionFrame(window);
#if SUMMARY_PAINTED_PAGES & 32
    PaintMoveWindow(window, 0, 14, 30, 6);
#endif
    for (i = 0; i < rows; ++i)
    {
        u32 x = SUMMARY_MOVES_CENTER ? (DISPLAY_WIDTH - lines[i].pixels) / 2 : SUMMARY_MOVES_TEXT_PAD;
        u32 y = (SUMMARY_MOVE_LINES - rows) * 8 + i * DESC_LINE_HEIGHT;
        for (n = 0; n < lines[i].count; ++n)
            line[n] = AbilityChar(lines[i].begin[n]);
        line[n] = EOS;
        AddTextPrinterParameterized4(window, font, x, y, 0, 0, sMovePanelText, TEXT_SKIP_DRAW, line);
    }
    CopyWindowToVram(window, COPYWIN_GFX);

    // Custom descriptions can be arbitrarily long. Leave ordinary moves
    // completely idle and page overflow without allocating a line window or
    // moving 240 pixels every frame. Changing the selection resets the timer.
    state->next = *next == EOS ? state->start : next;
    if (*next == EOS && text == state->start)
        state->start = NULL;
    state->wait = SUMMARY_MOVE_PAGE_FRAMES;
}

static void StartMoveScroll(u8 window, const u8 *text)
{
    sMonSummaryScreen->moveScroll.start = text;
    DrawSummaryMovePage(window, text);
}

void UpdateMoveDescriptionScroll(struct MoveDescriptionScroll *scroll, u8 window, bool32 tutor)
{
    u8 scratch = scroll->lineWindow;
    u32 top = tutor ? TUTOR_DESC_TOP : 0;
    u32 bg = tutor ? 1 : 0;
    u32 width, x, y;
    u32 *bottom, *src;

    if (!scroll->start || --scroll->wait != 0)
        return;

    width = gWindows[window].window.width;
    if (scroll->step == 0)
    {
        if (*scroll->next == EOS)
        {
            if (tutor)
            {
                // Kleen | The full-width description occupies contiguous tile rows.
                // Clear both pixels in each byte together before redrawing the first
                // two lines. Leave the tutor's price, stats and icons above them intact.
                memset(WindowRow(window, top), PIXEL_FILL(bg),
                       width * (DESC_HEIGHT / TILE_HEIGHT) * TILE_SIZE_4BPP);
            }
            else
                FillWindowPixelBuffer(window, PIXEL_FILL(0));
            StartMoveDescriptionScroll(scroll, window, scroll->start, tutor);
            return;
        }

        if (scratch == WINDOW_NONE)
        {
            struct WindowTemplate t = gWindows[window].window;
            t.height = DESC_LINE_HEIGHT / 8;
            scratch = AddWindow(&t);
            if (scratch == WINDOW_NONE)
            {
                scroll->start = NULL;
                return;
            }
            scroll->lineWindow = scratch;
        }
        FillWindowPixelBuffer(scratch, PIXEL_FILL(bg));
        scroll->next = tutor ? DrawDescriptionLine(scratch, 0, scroll->next, TRUE)
                             : DrawMoveLine(scratch, 0, scroll->next);
    }

    // The summary has two border rows. The tutor has an external frame,
    // so it can use all 32 rows, including the bottom of the narrow font.
    if (tutor)
    {
        for (y = top; y < top + DESC_HEIGHT - 1; y++)
        {
            u32 *dst = WindowRow(window, y);
            src = WindowRow(window, y + 1);
            for (x = 0; x < width * 8; x += 8)
                dst[x] = src[x];
        }
        bottom = WindowRow(window, top + DESC_HEIGHT - 1);
        src = WindowRow(scratch, scroll->step);
    }
    else
    {
        u32 *first = WindowRow(window, 0);
        ScrollWindow(window, 0, 1, 0);
        for (x = 0; x < width * 8; x += 8)
            first[x] = 0;
        bottom = WindowRow(window, DESC_HEIGHT - 2);
        src = scroll->step ? WindowRow(scratch, scroll->step - 1) : NULL;
    }
    for (x = 0; x < width * 8; x += 8)
        bottom[x] = src ? src[x] : 0;

    CopyWindowRectToVram(window, COPYWIN_GFX, 0, top / 8, width, DESC_HEIGHT / 8);
    scroll->wait = MOVE_PIXEL_FRAMES;
    if (++scroll->step == DESC_LINE_HEIGHT)
    {
        scroll->step = 0;
        scroll->wait = *scroll->next == EOS ? MOVE_HOLD_FRAMES : MOVE_LINE_FRAMES;
    }
}

static void UpdateMoveScroll(u8 window)
{
    struct MoveDescriptionScroll *state = &sMonSummaryScreen->moveScroll;
    if (state->start && !sMonSummaryScreen->pageScrolling && --state->wait == 0)
        DrawSummaryMovePage(window, state->next);
}

// Kleen | This runs repeatedly while the summary is open. Only update the description
// windows belonging to the current page.
static void UpdateDescriptionScrolling(void)  /* SUMMARY_SCROLLING */
{
    u8 window;
    if (gPaletteFade.active)
        return;
    if (sMonSummaryScreen->currPageIndex == PSS_PAGE_INFO)
    {
        window = sMonSummaryScreen->windowIds[PSS_DATA_WINDOW_INFO_ABILITY];
        if (window != WINDOW_NONE)
        {
            UpdateAbilityScroll(window, 0);
            if (InnatesEnabled())
                UpdateAbilityScroll(window, 1);
        }
    }
    else if (sMonSummaryScreen->currPageIndex == PSS_PAGE_BATTLE_MOVES)
    {
        window = sMonSummaryScreen->windowIds[PSS_DATA_WINDOW_MOVE_DESCRIPTION];
        if (window != WINDOW_NONE)
            UpdateMoveScroll(window);
    }
}

static void PrintMonAbilityDescription(void)
{
    struct Pokemon *mon = &sMonSummaryScreen->currentMon;
    u16 ability = GetMonData(mon, MON_DATA_ABILITY, NULL);
    u16 ability2 = InnatesEnabled() ? GetMonData(mon, MON_DATA_INNATE_ID, NULL) : ABILITY_NONE;
    u8 window = AddInfoWindow(PSS_DATA_WINDOW_INFO_ABILITY);
    StartAbilityScroll(window, 0, GetSummaryAbilityDescription(ability), 0);  /* SUMMARY_SCROLLING DUAL_ABILITY_LOGIC */
    sMonSummaryScreen->abilities[1].start = NULL;
    if (ability2 != ABILITY_NONE)
    {
        bool32 active = GetMonData(mon, MON_DATA_ABILITY_2, NULL) != ABILITY_NONE;
        StartAbilityScroll(window, 1, GetSummaryAbilityDescription(ability2), active ? 0 : 13);
    }
}

static void BufferMonTrainerMemo(void)
{
    struct PokeSummary *sum = &sMonSummaryScreen->summary;
    const u8 *text;

    DynamicPlaceholderTextUtil_Reset();
    DynamicPlaceholderTextUtil_SetPlaceholderPtr(0, sMemoNatureTextColor);
    DynamicPlaceholderTextUtil_SetPlaceholderPtr(1, sMemoMiscTextColor);
    BufferNatureString();

    if (sMonSummaryScreen->isSafari)
    {
        static const u8 safariMemo[] = _("{DYNAMIC 0}{DYNAMIC 2}{DYNAMIC 1} nature,\nwaiting in the\nSafari Area.");
        DynamicPlaceholderTextUtil_ExpandPlaceholders(gStringVar4, safariMemo);
        return;
    }

    if (InBattleFactory() == TRUE || InSlateportBattleTent() == TRUE || IsInGamePartnerMon() == TRUE)
    {
        DynamicPlaceholderTextUtil_ExpandPlaceholders(gStringVar4, gText_XNature);
    }
    else
    {
        u8 *metLevelString = Alloc(32);
        u8 *metLocationString = Alloc(32);
        GetMetLevelString(metLevelString);

        if (sum->metLocation < MAPSEC_NONE)
        {
            GetMapNameHandleAquaHideout(metLocationString, sum->metLocation);
            DynamicPlaceholderTextUtil_SetPlaceholderPtr(4, metLocationString);
        }

        if (DoesMonOTMatchOwner() == TRUE)
        {
            if (sum->metLevel == 0)
                text = (sum->metLocation >= MAPSEC_NONE) ? gText_XNatureHatchedSomewhereAt : gText_XNatureHatchedAtYZ;
            else
                text = (sum->metLocation >= MAPSEC_NONE) ? gText_XNatureMetSomewhereAt : gText_XNatureMetAtYZ;
        }
        else if (sum->metLocation == METLOC_FATEFUL_ENCOUNTER)
        {
            text = gText_XNatureFatefulEncounter;
        }
        else if (sum->metLocation != METLOC_IN_GAME_TRADE && DidMonComeFromGBAGames())
        {
            text = (sum->metLocation >= MAPSEC_NONE) ? gText_XNatureObtainedInTrade : gText_XNatureProbablyMetAt;
        }
        else
        {
            text = gText_XNatureObtainedInTrade;
        }

        DynamicPlaceholderTextUtil_ExpandPlaceholders(gStringVar4, text);
        Free(metLevelString);
        Free(metLocationString);
    }
}

static void PrintMonTrainerMemo(void)
{
    PrintTextOnWindow(AddInfoWindow(PSS_DATA_WINDOW_INFO_MEMO), gStringVar4, 0, 1, 0, 0);
}

static void BufferNatureString(void)
{
    struct PokemonSummaryScreenData *sumStruct = sMonSummaryScreen;
    DynamicPlaceholderTextUtil_SetPlaceholderPtr(2, gNatureNamePointers[sumStruct->summary.nature]);
    DynamicPlaceholderTextUtil_SetPlaceholderPtr(5, gText_EmptyString5);
}

static void GetMetLevelString(u8 *output)
{
    u8 level = sMonSummaryScreen->summary.metLevel;
    if (level == 0)
        level = EGG_HATCH_LEVEL;
    ConvertIntToDecimalStringN(output, level, STR_CONV_MODE_LEFT_ALIGN, 3);
    DynamicPlaceholderTextUtil_SetPlaceholderPtr(3, output);
}

static bool8 DoesMonOTMatchOwner(void)
{
    u32 otId = sMonSummaryScreen->summary.OTID;

    if (sMonSummaryScreen->monList.mons == gEnemyParty)
        return otId == gLinkPlayers[GetMultiplayerId() ^ 1].trainerId;

    return !IsOtherTrainer(otId);
}

static bool8 DidMonComeFromGBAGames(void)
{
    struct PokeSummary *sum = &sMonSummaryScreen->summary;
    if (sum->metGame > 0 && sum->metGame <= VERSION_LEAF_GREEN)
        return TRUE;
    return FALSE;
}

bool8 DidMonComeFromRSE(void)
{
    struct PokeSummary *sum = &sMonSummaryScreen->summary;
    if (sum->metGame > 0 && sum->metGame <= VERSION_EMERALD)
        return TRUE;
    return FALSE;
}

static bool8 IsInGamePartnerMon(void)
{
    if ((gBattleTypeFlags & BATTLE_TYPE_INGAME_PARTNER) && gMain.inBattle)
    {
        if (sMonSummaryScreen->curMonIndex == 1 || sMonSummaryScreen->curMonIndex == 4 || sMonSummaryScreen->curMonIndex == 5)
            return TRUE;
    }
    return FALSE;
}

static void PrintEggOTName(void)
{
    u32 windowId = AddInfoWindow(PSS_DATA_WINDOW_INFO_ORIGINAL_TRAINER);
    u32 width = GetStringWidth(FONT_NORMAL, gText_OTSlash, 0);
    PrintTextOnWindow(windowId, gText_OTSlash, 0, 1, 0, 1);
    PrintTextOnWindow(windowId, gText_FiveMarks, width, 1, 0, 1);
}

static void PrintEggOTID(void)
{
    int x;
    StringCopy(gStringVar1, gText_IDNumber2);
    StringAppend(gStringVar1, gText_FiveMarks);
    x = GetStringRightAlignXOffset(FONT_NORMAL, gStringVar1, 56);
    PrintTextOnWindow(AddInfoWindow(PSS_DATA_WINDOW_INFO_ID), gStringVar1, x, 1, 0, 1);
}

static void PrintEggState(void)
{
    const u8 *text;
    struct PokeSummary *sum = &sMonSummaryScreen->summary;

    if (sMonSummaryScreen->summary.sanity == TRUE)
        text = gText_EggWillTakeALongTime;
    else if (sum->friendship <= 5)
        text = gText_EggAboutToHatch;
    else if (sum->friendship <= 10)
        text = gText_EggWillHatchSoon;
    else if (sum->friendship <= 40)
        text = gText_EggWillTakeSomeTime;
    else
        text = gText_EggWillTakeALongTime;

    PrintTextOnWindow(AddInfoWindow(PSS_DATA_WINDOW_INFO_ABILITY), text, 0, 1, 0, 0);
}

static void PrintEggMemo(void)
{
    const u8 *text;
    struct PokeSummary *sum = &sMonSummaryScreen->summary;

    if (sMonSummaryScreen->summary.sanity != 1)
    {
        if (sum->metLocation == METLOC_FATEFUL_ENCOUNTER)
            text = gText_PeculiarEggNicePlace;
        else if (DidMonComeFromGBAGames() == FALSE || DoesMonOTMatchOwner() == FALSE)
            text = gText_PeculiarEggTrade;
        else if (sum->metLocation == METLOC_SPECIAL_EGG)
            text = (DidMonComeFromRSE() == TRUE) ? gText_EggFromHotSprings : gText_EggFromTraveler;
        else
            text = gText_OddEggFoundByCouple;
    }
    else
    {
        text = gText_OddEggFoundByCouple;
    }

    PrintTextOnWindow(AddInfoWindow(PSS_DATA_WINDOW_INFO_MEMO), text, 0, 1, 0, 0);
}

// Kleen | The stat table is in display order. In the save data Speed is
// stat 3, before Sp. Atk and Sp. Def. Use the same ID for the row's label,
// nature tint, value and Unique marker even when changing tabs rapidly.
static const u8 sSkillStatIds[2][3] =
{
    { STAT_HP, STAT_ATK, STAT_DEF },
    { STAT_SPATK, STAT_SPDEF, STAT_SPEED },
};
static const u8 sSkillAttack[] = _("ATK");
static const u8 sSkillDefense[] = _("DEF");
static const u8 sSkillSpAttack[] = _("SP.ATK");
static const u8 sSkillSpDefense[] = _("SP.DEF");
static const u8 *const sSkillLabels[NUM_STATS] =
{
    [STAT_HP] = gText_HP4,
    [STAT_ATK] = sSkillAttack,
    [STAT_DEF] = sSkillDefense,
    [STAT_SPEED] = gText_Speed2,
    [STAT_SPATK] = sSkillSpAttack,
    [STAT_SPDEF] = sSkillSpDefense,
};

// Kleen | Both graphics live in their existing text windows, with no
// separate sprites or tasks to release on a page switch. The whole 8 × 16
// sparkle uses the stat label palette. The star's upper-left 11 × 11 pixels
// use palette 6; at a 12 px pitch even five stars fit the 64 px option.
static const u32 sSkillSparkle[] = INCBIN_U32("graphics/summary_screen/unique_sparkle.4bpp");
static const u32 sSkillFriendStar[] = INCBIN_U32("graphics/summary_screen/friendship_star.4bpp");
STATIC_ASSERT(sizeof(sSkillSparkle) == 2 * 32, SummarySparkleMustBe8x16);
STATIC_ASSERT(sizeof(sSkillFriendStar) == 4 * 32, SummaryFriendshipStarMustBe16x16);

static bool32 SkillHasUniqueBoost(struct Pokemon *mon, u8 stat, u8 tab)
{
    // A Unique raises the base stat, never the IV or EV. Check both the
    // rolled trait and the actual bonus so an edited base stat alone or
    // a cleared bonus cannot masquerade as an active Unique roll.
    return tab == 0
        && (mon->box.traits.stats & (1u << stat))
        && (stat != STAT_HP || mon->box.species != SPECIES_SHEDINJA)
        && GetMonData(mon, MON_DATA_CUSTOM_HP + stat, NULL) != 0;
}

static void PrintSkillsLabels(bool32 right)
{
    u32 row;
    u8 id = right ? PSS_LABEL_WINDOW_POKEMON_SKILLS_STATS_RIGHT : PSS_LABEL_WINDOW_POKEMON_SKILLS_STATS_LEFT;
    u8 font = right ? FONT_NARROW : FONT_NORMAL;

    // These label windows persist across Pokémon and pages. Erase the last
    // glint before drawing a new occupant or returning from IVs / EVs.
    FillWindowPixelBuffer(id, PIXEL_FILL(0));
    for (row = 0; row < 3; ++row)
    {
        u8 stat = sSkillStatIds[right][row];
        const u8 *label = sSkillLabels[stat];
        int x = 10 + GetStringCenterAlignXOffset(font, label, 29);
        // A custom sparkle can paint its eighth column. Reserve it on all
        // tabs, including IV/EV, so labels cannot nudge between selections.
        if (x < SUMMARY_SKILLS_BADGE_X + 8)
            x = SUMMARY_SKILLS_BADGE_X + 8;
        if (SkillHasUniqueBoost(&sMonSummaryScreen->currentMon, stat, sMonSummaryScreen->currTabIndex))
            BlitBitmapRectToWindow(id, (const u8 *)sSkillSparkle, 0, 0, 8, 16, SUMMARY_SKILLS_BADGE_X, row * 16, 8, 16);
        AddTextPrinterParameterized4(id, font, x, 1 + row * 16, 0, 0, sTextColors[SelectStatColor(stat)], TEXT_SKIP_DRAW, label);
    }
    CopyWindowToVram(id, COPYWIN_GFX);
}

static u16 SkillsValue(const struct PokeSummary *sum, u8 stat, u8 tab)
{
    switch (stat)
    {
    case STAT_HP:    return tab == 0 ? sum->currentHP : tab == 1 ? sum->HPIV : sum->HPEV;
    case STAT_ATK:   return tab == 0 ? sum->atk       : tab == 1 ? sum->atkIV : sum->atkEV;
    case STAT_DEF:   return tab == 0 ? sum->def       : tab == 1 ? sum->defIV : sum->defEV;
    case STAT_SPATK: return tab == 0 ? sum->spatk     : tab == 1 ? sum->spatkIV : sum->spatkEV;
    case STAT_SPDEF: return tab == 0 ? sum->spdef     : tab == 1 ? sum->spdefIV : sum->spdefEV;
    default:         return tab == 0 ? sum->speed     : tab == 1 ? sum->speedIV : sum->speedEV;
    }
}

static void PrintSkillsValues(bool32 right)
{
    const struct PokeSummary *sum = &sMonSummaryScreen->summary;
    u8 tab = sMonSummaryScreen->currTabIndex;
    u8 window = AddWindowFromTemplateList(sPageSkillsTemplate,
        right ? PSS_DATA_WINDOW_SKILLS_STATS_RIGHT : PSS_DATA_WINDOW_SKILLS_STATS_LEFT);
    int width = GetWindowAttribute(window, WINDOW_WIDTH) * 8;
    u32 row;

    // Build each string locally, then copy the entire column once. The old
    // allocator and placeholder strings survived across separate task ticks.
    for (row = 0; row < 3; ++row)
    {
        u8 stat = sSkillStatIds[right][row];
        u8 value[12], *next;
        int x, font;
        next = ConvertIntToDecimalStringN(value, SkillsValue(sum, stat, tab), STR_CONV_MODE_LEFT_ALIGN, 5);
        if (stat == STAT_HP)
        {
            if (tab == 0)
            {
                *next++ = CHAR_SLASH;
                ConvertIntToDecimalStringN(next, sum->maxHP, STR_CONV_MODE_LEFT_ALIGN, 5);
            }
            else
            {
                const u8 *mode = tab == 1 ? gText_PkmnIV : gText_PkmnEV;
                AddTextPrinterParameterized4(window, FONT_NORMAL, 4, 1, 0, 0, sTextColors[0], TEXT_SKIP_DRAW, mode);
            }
        }
        // Three-digit pairs fit normally. Four-digit Dynamax HP needs
        // narrow glyphs and may borrow two pixels of the right margin.
        font = GetStringWidth(FONT_NORMAL, value, 0) <= width - SUMMARY_SKILLS_VALUE_PAD - 2 ? FONT_NORMAL : FONT_NARROW;
        x = GetStringRightAlignXOffset(font, value, width - SUMMARY_SKILLS_VALUE_PAD);
        if (x < 2)
            x = 2;
        AddTextPrinterParameterized4(window, font, x, 1 + row * 16, 0, 0, sTextColors[0], TEXT_SKIP_DRAW, value);
    }
    CopyWindowToVram(window, COPYWIN_GFX);
}

static void PrintSkillsPageText(void)
{
    PrintHeldItemName();
    PrintFriendship();
    PrintSkillsLabels(FALSE);
    PrintSkillsValues(FALSE);
    PrintSkillsLabels(TRUE);
    PrintSkillsValues(TRUE);
    PrintExpPointsNextLevel();
}

static void Task_PrintSkillsPage(u8 taskId)
{
    // Keep the original eight-tick slide. Both entry paths draw from the
    // same summary snapshot and rebuild the same set of windows.
    switch (gTasks[taskId].data[0]++)
    {
    case 1: PrintHeldItemName(); break;
    case 2: PrintFriendship(); break;
    case 3: PrintSkillsLabels(FALSE); break;
    case 4: PrintSkillsValues(FALSE); break;
    case 5: PrintSkillsLabels(TRUE); break;
    case 6: PrintSkillsValues(TRUE); break;
    case 7: PrintExpPointsNextLevel(); break;
    case 8: DestroyTask(taskId); break;
    }
}

static void PrintHeldItemName(void)
{
    const u8 *text = gText_None;
    int x, font, width = SUMMARY_SKILLS_ITEM_TILES * 8;
    u8 window = AddWindowFromTemplateList(sPageSkillsTemplate, PSS_DATA_WINDOW_SKILLS_HELD_ITEM);

    if (sMonSummaryScreen->summary.item != ITEM_NONE)
    {
        CopyItemName(sMonSummaryScreen->summary.item, gStringVar1);
        text = gStringVar1;
    }
    font = GetStringWidth(FONT_NORMAL, text, 0) <= width - 6 ? FONT_NORMAL : FONT_NARROW;
    x = GetStringCenterAlignXOffset(font, text, width);
    AddTextPrinterParameterized4(window, font, x, 1, 0, 0, sTextColors[0], 0, text);
}

static void PrintFriendship(void)
{
    u8 window = AddWindowFromTemplateList(sPageSkillsTemplate, PSS_DATA_WINDOW_SKILLS_RIBBON_COUNT);
    int count = sMonSummaryScreen->summary.affection;
    int width = (20 - SUMMARY_SKILLS_ITEM_TILES) * 8;
    int x, i;

    if (count > 5)
        count = 5;
    if (!count)
    {
        PrintTextOnWindow(window, gText_Dash, GetStringCenterAlignXOffset(FONT_NORMAL, gText_Dash, width), 1, 0, 3);
        return;
    }
    x = (width - (12 * count - 1)) / 2;
    for (i = 0; i < count; ++i)
        BlitBitmapRectToWindow(window, (const u8 *)sSkillFriendStar, 0, 0, 16, 16, x + 12 * i, 3, 11, 11);
    CopyWindowToVram(window, COPYWIN_GFX);
}

#if TESTING
// Exercise the real table rather than repeating the display order in a test.
bool32 TestSummaryUniqueBadge(struct Pokemon *mon, u8 cell, u8 tab)
{
    return cell < NUM_STATS && SkillHasUniqueBoost(mon, sSkillStatIds[cell / 3][cell % 3], tab);
}
#endif

static void PrintExpPointsNextLevel(void)
{
    struct PokeSummary *sum = &sMonSummaryScreen->summary;
    u8 windowId = AddWindowFromTemplateList(sPageSkillsTemplate, PSS_DATA_WINDOW_EXP);
    int x;
    u32 expToNextLevel;

    ConvertIntToDecimalStringN(gStringVar1, sum->exp, STR_CONV_MODE_RIGHT_ALIGN, 7);
    x = GetStringRightAlignXOffset(FONT_NORMAL, gStringVar1, 48 - SUMMARY_SKILLS_VALUE_PAD);
    PrintTextOnWindow(windowId, gStringVar1, x, 1, 0, 0);

    if (sum->level < MAX_LEVEL)
        expToNextLevel = Rogue_ModifyExperienceTables(gSpeciesInfo[sum->species].growthRate, sum->level + 1) - sum->exp;
    else
        expToNextLevel = 0;

    ConvertIntToDecimalStringN(gStringVar1, expToNextLevel, STR_CONV_MODE_RIGHT_ALIGN, 6);
    x = GetStringRightAlignXOffset(FONT_NORMAL, gStringVar1, 48 - SUMMARY_SKILLS_VALUE_PAD);
    PrintTextOnWindow(windowId, gStringVar1, x, 17, 0, 0);
}

static void PrintBattleMoves(void)
{
    PrintMoveNameAndPP(0);
    PrintMoveNameAndPP(1);
    PrintMoveNameAndPP(2);
    PrintMoveNameAndPP(3);

    if (sMonSummaryScreen->mode == SUMMARY_MODE_SELECT_MOVE)
    {
        PrintNewMoveDetailsOrCancelText();
        if (sMonSummaryScreen->firstMoveIndex == MAX_MON_MOVES)
        {
            if (sMonSummaryScreen->newMove != MOVE_NONE)
                PrintMoveDetails(sMonSummaryScreen->newMove);
        }
        else
        {
            PrintMoveDetails(sMonSummaryScreen->summary.moves[sMonSummaryScreen->firstMoveIndex]);
        }
    }
}

static void Task_PrintBattleMoves(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    switch (data[0])
    {
    case 1:
        PrintMoveNameAndPP(0);
        break;
    case 2:
        PrintMoveNameAndPP(1);
        break;
    case 3:
        PrintMoveNameAndPP(2);
        break;
    case 4:
        PrintMoveNameAndPP(3);
        break;
    case 5:
        if (sMonSummaryScreen->mode == SUMMARY_MODE_SELECT_MOVE)
            PrintNewMoveDetailsOrCancelText();
        break;
    case 6:
        if (sMonSummaryScreen->mode == SUMMARY_MODE_SELECT_MOVE)
        {
            if (sMonSummaryScreen->firstMoveIndex == MAX_MON_MOVES)
                data[1] = sMonSummaryScreen->newMove;
            else
                data[1] = sMonSummaryScreen->summary.moves[sMonSummaryScreen->firstMoveIndex];
        }
        break;
    case 7:
        if (sMonSummaryScreen->mode == SUMMARY_MODE_SELECT_MOVE)
        {
            if (sMonSummaryScreen->newMove != MOVE_NONE || sMonSummaryScreen->firstMoveIndex != MAX_MON_MOVES)
                PrintMoveDetails(data[1]);
        }
        break;
    case 8:
        DestroyTask(taskId);
        return;
    }
    data[0]++;
}

// Kleen | Use the same read-only conversion as Fight, without touching the
// queued move, its category or the original move slots.
static u16 GetSummaryBattleMove(u16 baseMove)
{
    u32 battler;

    if (baseMove == MOVE_NONE || baseMove >= MOVES_COUNT)
        return MOVE_NONE;
    battler = GetSummaryMaxBattler();
    return battler == MAX_BATTLERS_COUNT ? baseMove : GetMaxMoveForSelection(battler, baseMove);
}

static void PrintMoveNameAndPP(u8 moveIndex)
{
    u8 pp;
    int ppState, x;
    const u8 *text;
    struct PokeSummary *summary = &sMonSummaryScreen->summary;
    u8 moveNameWindowId = AddWindowFromTemplateList(sPageMovesTemplate, PSS_DATA_WINDOW_MOVE_NAMES);
    u8 ppValueWindowId = AddWindowFromTemplateList(sPageMovesTemplate, PSS_DATA_WINDOW_MOVE_PP);
    u16 move = summary->moves[moveIndex];

    if (move != 0)
    {
        u16 display = sMonSummaryScreen->currPageIndex == PSS_PAGE_BATTLE_MOVES ? GetSummaryBattleMove(move) : move;
        pp = CalculatePPWithBonus(move, summary->ppBonuses, moveIndex);
        if (IsMaxMove(display))
        {
            // Use the full name when it fits, otherwise Fight's compact name.
            const u8 *name = GetMaxMoveName(display);
            if (GetStringWidth(FONT_NARROW, name, 0) > sPageMovesTemplate[PSS_DATA_WINDOW_MOVE_NAMES].width * 8)
                name = gMoveNames[display];
            AddTextPrinterParameterized4(moveNameWindowId, FONT_NARROW, 0, moveIndex * 16 + 1, 0, 0, sTextColors[1], 0, name);
        }
        else
            PrintTextOnWindow(moveNameWindowId, gMoveNames[move], 0, moveIndex * 16 + 1, 0, 1);
        ConvertIntToDecimalStringN(gStringVar1, summary->pp[moveIndex], STR_CONV_MODE_RIGHT_ALIGN, 2);
        ConvertIntToDecimalStringN(gStringVar2, pp, STR_CONV_MODE_RIGHT_ALIGN, 2);
        DynamicPlaceholderTextUtil_Reset();
        DynamicPlaceholderTextUtil_SetPlaceholderPtr(0, gStringVar1);
        DynamicPlaceholderTextUtil_SetPlaceholderPtr(1, gStringVar2);
        DynamicPlaceholderTextUtil_ExpandPlaceholders(gStringVar4, sMovesPPLayout);
        text = gStringVar4;
        ppState = GetCurrentPpToMaxPpState(summary->pp[moveIndex], pp) + 9;
        x = GetStringRightAlignXOffset(FONT_NORMAL, text, 44);
    }
    else
    {
        PrintTextOnWindow(moveNameWindowId, gText_OneDash, 0, moveIndex * 16 + 1, 0, 1);
        text = gText_TwoDashes;
        ppState = 12;
        x = GetStringCenterAlignXOffset(FONT_NORMAL, text, 44);
    }

    PrintTextOnWindow(ppValueWindowId, text, x, moveIndex * 16 + 1, 0, ppState);
}

// Kleen | A single compact header replaces the full height Power and
// Accuracy sidebar. Both values use the same positions and alignment, so
// swapping the columns in Studio also swaps their captions and backgrounds.
static void PrintMoveMetric(u32 x, const u8 *label, u32 value)
{
    u8 number[4];
    u8 font = GetStringWidth(FONT_NORMAL, label, 0) <= 42 ? FONT_NORMAL : FONT_NARROW;
    const u8 *text = gText_ThreeDashes;
    if (value)
    {
        ConvertIntToDecimalStringN(number, value, STR_CONV_MODE_RIGHT_ALIGN, 3);
        text = number;
    }
    AddTextPrinterParameterized4(PSS_LABEL_WINDOW_MOVES_POWER_ACC, font,
        x + GetStringCenterAlignXOffset(font, label, 46), 1, 0, 0, sMoveHeaderText, TEXT_SKIP_DRAW, label);
    AddTextPrinterParameterized4(PSS_LABEL_WINDOW_MOVES_POWER_ACC, FONT_NORMAL,
        x + 47, 1, 0, 0, sMovePanelText, TEXT_SKIP_DRAW, text);
}

static void PrintMovePowerAndAccuracy(u16 baseMove, u16 moveIndex)
{
    u32 power;
    u32 x = SUMMARY_MOVES_ICON_RIGHT ? 0 : 24;
    if (moveIndex == MOVE_MAX_GUARD)
        power = 0;
    else if (IsMaxMove(moveIndex))
        power = GetMaxMovePower(baseMove, moveIndex);
    else
        power = GetMonMovePower(&sMonSummaryScreen->currentMon, moveIndex, GetDisplayedMovePower(moveIndex));  /* MOVE_POWER_PREVIEW */

    FillWindowPixelBuffer(PSS_LABEL_WINDOW_MOVES_POWER_ACC, PIXEL_FILL(6));
    FillWindowPixelRect(PSS_LABEL_WINDOW_MOVES_POWER_ACC, PIXEL_FILL(9), 0, 0, 160, 1);
    FillWindowPixelRect(PSS_LABEL_WINDOW_MOVES_POWER_ACC, PIXEL_FILL(10), 0, 15, 160, 1);
    FillWindowPixelRect(PSS_LABEL_WINDOW_MOVES_POWER_ACC, PIXEL_FILL(7), x + 46, 1, 22, 14);
    FillWindowPixelRect(PSS_LABEL_WINDOW_MOVES_POWER_ACC, PIXEL_FILL(7), x + 68 + 46, 1, 22, 14);
#if SUMMARY_PAINTED_PAGES & 32
    PaintMoveWindow(PSS_LABEL_WINDOW_MOVES_POWER_ACC, 10, 2, 20, 2);
#endif
    PrintMoveMetric(x + (SUMMARY_MOVES_ACCURACY_FIRST ? 68 : 0), gText_Power, power < 2 ? 0 : power);
    PrintMoveMetric(x + (SUMMARY_MOVES_ACCURACY_FIRST ? 0 : 68), gText_Accuracy2, gBattleMoves[moveIndex].accuracy);
    CopyWindowToVram(PSS_LABEL_WINDOW_MOVES_POWER_ACC, COPYWIN_GFX);
}

static void PrintContestMoves(void)
{
    PrintMoveNameAndPP(0);
    PrintMoveNameAndPP(1);
    PrintMoveNameAndPP(2);
    PrintMoveNameAndPP(3);

    if (sMonSummaryScreen->mode == SUMMARY_MODE_SELECT_MOVE)
    {
        PrintNewMoveDetailsOrCancelText();
        PrintContestMoveDescription(sMonSummaryScreen->firstMoveIndex);
    }
}

static void Task_PrintContestMoves(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    switch (data[0])
    {
    case 1:
        PrintMoveNameAndPP(0);
        break;
    case 2:
        PrintMoveNameAndPP(1);
        break;
    case 3:
        PrintMoveNameAndPP(2);
        break;
    case 4:
        PrintMoveNameAndPP(3);
        break;
    case 5:
        if (sMonSummaryScreen->mode == SUMMARY_MODE_SELECT_MOVE)
            PrintNewMoveDetailsOrCancelText();
        break;
    case 6:
        if (sMonSummaryScreen->mode == SUMMARY_MODE_SELECT_MOVE)
        {
            if (sMonSummaryScreen->newMove != MOVE_NONE || sMonSummaryScreen->firstMoveIndex != MAX_MON_MOVES)
                PrintContestMoveDescription(sMonSummaryScreen->firstMoveIndex);
        }
        break;
    case 7:
        DestroyTask(taskId);
        return;
    }
    data[0]++;
}

static void PrintContestMoveDescription(u8 moveSlot)
{
    u16 move;

    if (moveSlot == MAX_MON_MOVES)
        move = sMonSummaryScreen->newMove;
    else
        move = sMonSummaryScreen->summary.moves[moveSlot];

    if (move != MOVE_NONE)
    {
        u8 windowId = AddWindowFromTemplateList(sPageMovesTemplate, PSS_DATA_WINDOW_MOVE_DESCRIPTION);
        PrintTextOnWindow(windowId, gContestEffectDescriptionPointers[gContestMoves[move].effect], 6, 1, 0, 0);
    }
}

static void PrintMoveDetails(u16 move)
{
    u8 windowId;
    bool32 battle = sMonSummaryScreen->currPageIndex == PSS_PAGE_BATTLE_MOVES;
    sMonSummaryScreen->moveScroll.start = NULL;
    if (move == MOVE_NONE)
    {
        // Cancel and B restore the portrait on this same frame. Keeping an
        // empty 30-tile window mapped would cover the next Pokémon’s level.
        RemoveWindowByIndex(PSS_DATA_WINDOW_MOVE_DESCRIPTION);
        ClearWindowTilemap(PSS_LABEL_WINDOW_MOVES_POWER_ACC);
        DestroySplitIcon();
        PutWindowTilemap(PSS_LABEL_WINDOW_PORTRAIT_SPECIES);
        if (sMonSummaryScreen->summary.ailment != AILMENT_NONE)
            PutWindowTilemap(PSS_LABEL_WINDOW_POKEMON_SKILLS_STATUS);
        ScheduleBgCopyTilemapToVram(0);
        return;
    }

    windowId = AddWindowFromTemplateList(battle ? sWideMoveTemplate : sPageMovesTemplate,
                                         PSS_DATA_WINDOW_MOVE_DESCRIPTION);
    if (windowId >= WINDOWS_MAX)
        return;

    if (battle)
    {
        u16 display = GetSummaryBattleMove(move);
        // Each Max Move inherits its own base category. The battle-wide
        // activeSplit can belong to a different move or battler.
        if (B_SHOW_SPLIT_ICON == TRUE)
            ShowSplitIcon(IsMaxMove(display) ? gBattleMoves[move].split : GetBattleMoveSplit(move));
        PrintMovePowerAndAccuracy(move, display);
        StartMoveScroll(windowId, gBattleMoves[display].effect == EFFECT_PLACEHOLDER
            ? gNotDoneYetDescription : GetSummaryMoveDescription(display));
    }
    else
    {
        FillWindowPixelBuffer(windowId, PIXEL_FILL(0));
        PrintTextOnWindow(windowId, gContestEffectDescriptionPointers[gContestMoves[move].effect], 6, 1, 0, 0);
    }
    // Print during a page slide, but put header and text on screen together
    // only at the destination. This also covers direct move-teaching entry.
    if (!sMonSummaryScreen->pageScrolling)
    {
        if (battle)
            PutWindowTilemap(PSS_LABEL_WINDOW_MOVES_POWER_ACC);
        PutWindowTilemap(windowId);
    }
    ScheduleBgCopyTilemapToVram(0);
}

static void PrintNewMoveDetailsOrCancelText(void)
{
    u8 windowId1 = AddWindowFromTemplateList(sPageMovesTemplate, PSS_DATA_WINDOW_MOVE_NAMES);
    u8 windowId2 = AddWindowFromTemplateList(sPageMovesTemplate, PSS_DATA_WINDOW_MOVE_PP);

    if (sMonSummaryScreen->newMove == MOVE_NONE)
    {
        PrintTextOnWindow(windowId1, gText_Cancel, 0, 65, 0, 1);
    }
    else
    {
        u16 move = sMonSummaryScreen->newMove;

        if (sMonSummaryScreen->currPageIndex == PSS_PAGE_BATTLE_MOVES)
            PrintTextOnWindow(windowId1, gMoveNames[move], 0, 65, 0, 6);
        else
            PrintTextOnWindow(windowId1, gMoveNames[move], 0, 65, 0, 5);

        ConvertIntToDecimalStringN(gStringVar1, gBattleMoves[move].pp, STR_CONV_MODE_RIGHT_ALIGN, 2);
        DynamicPlaceholderTextUtil_Reset();
        DynamicPlaceholderTextUtil_SetPlaceholderPtr(0, gStringVar1);
        DynamicPlaceholderTextUtil_SetPlaceholderPtr(1, gStringVar1);
        DynamicPlaceholderTextUtil_ExpandPlaceholders(gStringVar4, sMovesPPLayout);
        PrintTextOnWindow(windowId2, gStringVar4, GetStringRightAlignXOffset(FONT_NORMAL, gStringVar4, 44), 65, 0, 12);
    }
}

static void AddAndFillMoveNamesWindow(void)
{
    u8 windowId = AddWindowFromTemplateList(sPageMovesTemplate, PSS_DATA_WINDOW_MOVE_NAMES);
    // The fifth row begins at 64. Clearing from 66 would cross the last tile.
    FillWindowPixelRect(windowId, PIXEL_FILL(0), 0, 64, 72, 16);
    CopyWindowToVram(windowId, COPYWIN_GFX);
}

static void SwapMovesNamesPP(u8 moveIndex1, u8 moveIndex2)
{
    u8 windowId1 = AddWindowFromTemplateList(sPageMovesTemplate, PSS_DATA_WINDOW_MOVE_NAMES);
    u8 windowId2 = AddWindowFromTemplateList(sPageMovesTemplate, PSS_DATA_WINDOW_MOVE_PP);

    FillWindowPixelRect(windowId1, PIXEL_FILL(0), 0, moveIndex1 * 16, 72, 16);
    FillWindowPixelRect(windowId1, PIXEL_FILL(0), 0, moveIndex2 * 16, 72, 16);

    FillWindowPixelRect(windowId2, PIXEL_FILL(0), 0, moveIndex1 * 16, 48, 16);
    FillWindowPixelRect(windowId2, PIXEL_FILL(0), 0, moveIndex2 * 16, 48, 16);

    PrintMoveNameAndPP(moveIndex1);
    PrintMoveNameAndPP(moveIndex2);
}

static void PrintHMMovesCantBeForgotten(void)
{
    u8 windowId = AddWindowFromTemplateList(sWideMoveTemplate, PSS_DATA_WINDOW_MOVE_DESCRIPTION);
    if (windowId < WINDOWS_MAX)
    {
        StartMoveScroll(windowId, gText_HMMovesCantBeForgotten2);
        PutWindowTilemap(windowId);
        ScheduleBgCopyTilemapToVram(0);
    }
}

static void ResetSpriteIds(void)
{
    u8 i;

    for (i = 0; i < ARRAY_COUNT(sMonSummaryScreen->spriteIds); i++)
        sMonSummaryScreen->spriteIds[i] = SPRITE_NONE;
}

static void DestroySpriteInArray(u8 spriteArrayId)
{
    if (sMonSummaryScreen->spriteIds[spriteArrayId] != SPRITE_NONE)
    {
        DestroySprite(&gSprites[sMonSummaryScreen->spriteIds[spriteArrayId]]);
        sMonSummaryScreen->spriteIds[spriteArrayId] = SPRITE_NONE;
    }
}

static void SetSpriteInvisibility(u8 spriteArrayId, bool8 invisible)
{
    gSprites[sMonSummaryScreen->spriteIds[spriteArrayId]].invisible = invisible;
}

static void HidePageSpecificSprites(void)
{
    // Keeps Pok�mon, caught ball and status sprites visible.
    u8 i;

    for (i = SPRITE_ARR_ID_TYPE; i < ARRAY_COUNT(sMonSummaryScreen->spriteIds); i++)
    {
        if (sMonSummaryScreen->spriteIds[i] != SPRITE_NONE)
            SetSpriteInvisibility(i, TRUE);
    }
}

static void SetTypeIcons(void)
{
    switch (sMonSummaryScreen->currPageIndex)
    {
    case PSS_PAGE_INFO:
        SetMonTypeIcons();
        break;
    case PSS_PAGE_BATTLE_MOVES:
        SetMoveTypeIcons();
        SetNewMoveTypeIcon();
        break;
    case PSS_PAGE_CONTEST_MOVES:
        SetContestMoveTypeIcons();
        SetNewMoveTypeIcon();
        break;
    }
}

// Callbacks for rogue_pokedex

// The overworld can't reserve the three summary OBJ palettes. Pack the
// visible colors of one or two 32x16 badges into the portrait's BG palette.
// Index 0 stays transparent and 15 is the white window background.
void DrawSummaryTypeIconsInWindow(u8 windowId, u8 type1, u8 type2, u8 y)
{
    u16 ALIGNED(4) palettes[3][16];
    u16 colors[16] = { [15] = RGB_WHITE };
    u8 types[2] = { type1, type2 };
    u8 count = type1 == type2 ? 1 : 2;
    u8 next = 1;
    u8 x = (GetWindowAttribute(windowId, WINDOW_WIDTH) * 8 - (count == 1 ? 32 : 68)) / 2;

    LZDecompressWram(gMoveTypes_Pal, palettes);
    LZDecompressWram(gMoveTypes_Gfx, gDecompressionBuffer);
    for (u8 i = 0; i < count; ++i)
    {
        u8 type = types[i];
        const u16 *pal = palettes[sMoveTypeToOamPaletteNum[type] - 13];
        u8 *tiles = gDecompressionBuffer + sSpriteAnimTable_MoveTypes[type][0].frame.imageValue * TILE_SIZE_4BPP;
        u8 map[16] = { [15] = 15 };

        // Each badge uses up to four non-white colors. Only remap indices
        // actually used by this frame, since the two banks can overlap.
        for (u32 j = 0; j < 8 * TILE_SIZE_4BPP; ++j)
        {
            u8 lo = tiles[j] & 15;
            u8 hi = tiles[j] >> 4;
            if (lo && !map[lo] && next < 15)
            {
                map[lo] = next;
                colors[next++] = pal[lo];
            }
            if (hi && !map[hi] && next < 15)
            {
                map[hi] = next;
                colors[next++] = pal[hi];
            }
            tiles[j] = map[lo] | (map[hi] << 4);
        }
        BlitBitmapToWindow(windowId, tiles, x + i * 36, y, 32, 16);
    }
    LoadPalette(colors, BG_PLTT_ID(GetWindowAttribute(windowId, WINDOW_PALETTE_NUM)), sizeof(colors));
}

void LoadMoveTypesSpritesheetAndPalette()
{
    LoadCompressedPalette(gMoveTypes_Pal, 0x1D0, 0x60);
    LoadCompressedSpriteSheet(&gSpriteSheet_MoveTypes);
}

u8 CreateMonTypeIcon(u16 typeId, u8 x, u8 y)
{
    u8 spriteId = CreateSprite(&gSpriteTemplate_MoveTypes, 0, 0, 2);
    if(spriteId != SPRITE_NONE)
    {
        struct Sprite *sprite = &gSprites[spriteId];
        StartSpriteAnim(sprite, typeId);
        sprite->oam.paletteNum = sMoveTypeToOamPaletteNum[typeId];
        sprite->x = x + 16;
        sprite->y = y + 8;
    }

    return spriteId;
}

void DestroyMonTypIcon(u8 spriteId)
{
    DestroySprite(&gSprites[spriteId]);
}

static void CreateMoveTypeIcons(void)
{
    u8 i;

    for (i = SPRITE_ARR_ID_TYPE; i < SPRITE_ARR_ID_TYPE + TYPE_ICON_SPRITE_COUNT; i++)
    {
        if (sMonSummaryScreen->spriteIds[i] == SPRITE_NONE)
            sMonSummaryScreen->spriteIds[i] = CreateSprite(&gSpriteTemplate_MoveTypes, 0, 0, 2);

        SetSpriteInvisibility(i, TRUE);
    }
}

void SetTypeSpritePosAndPal(u8 typeId, u8 x, u8 y, u8 spriteArrayId)
{
    struct Sprite *sprite = &gSprites[sMonSummaryScreen->spriteIds[spriteArrayId]];
    StartSpriteAnim(sprite, typeId);
    sprite->oam.paletteNum = sMoveTypeToOamPaletteNum[typeId];
    sprite->x = x + 16;
    sprite->y = y + 8;
    SetSpriteInvisibility(spriteArrayId, FALSE);
}

static void SetMonTypeIcons(void)
{
    struct PokeSummary *summary = &sMonSummaryScreen->summary;
    struct Pokemon *mon = &sMonSummaryScreen->currentMon;
    // Kleen | Keep the type and Tera icons on the same row as the Type label.
    u8 y = InfoTypeRow() * 8;
    // The icons are reused when browsing the party. Eggs have no Tera badge.
    SetSpriteInvisibility(SPRITE_ARR_ID_TYPE + 2, TRUE);
    if (summary->isEgg)
    {
        SetTypeSpritePosAndPal(TYPE_MYSTERY, 120, y, SPRITE_ARR_ID_TYPE);
        SetSpriteInvisibility(SPRITE_ARR_ID_TYPE + 1, TRUE);
    }
    else
    {
        SetTypeSpritePosAndPal(GetMonData(mon, MON_DATA_TYPE1, NULL), 120, y, SPRITE_ARR_ID_TYPE);
        if (GetMonData(mon, MON_DATA_TYPE1, NULL) != GetMonData(mon, MON_DATA_TYPE2, NULL))
        {
            SetTypeSpritePosAndPal(GetMonData(mon, MON_DATA_TYPE2, NULL), 160, y, SPRITE_ARR_ID_TYPE + 1);
            SetSpriteInvisibility(SPRITE_ARR_ID_TYPE + 1, FALSE);
        }
        else
        {
            SetSpriteInvisibility(SPRITE_ARR_ID_TYPE + 1, TRUE);
        }
        //if (P_SHOW_TERA_TYPE >= GEN_9)
        if(IsTerastallizeEnabled()) // todo - should show this even if tera is disabled, only in hub and only after having unlocked it
        {
            SetTypeSpritePosAndPal(TERA_TYPE_OFFSET + summary->teraType, 200, y, SPRITE_ARR_ID_TYPE + 2);
        }
    }
}

static void SetMoveTypeIcons(void)
{
    u8 i;
    struct PokeSummary *summary = &sMonSummaryScreen->summary;
    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (summary->moves[i] != MOVE_NONE)
        {
            u16 display = GetSummaryBattleMove(summary->moves[i]);
            u32 type = IsMaxMove(display) ? gBattleMoves[display].type : GetMonMoveType(&sMonSummaryScreen->currentMon, summary->moves[i]);  /* MOVE_POWER_PREVIEW */
            SetTypeSpritePosAndPal(type, 85, 32 + (i * 16), i + SPRITE_ARR_ID_TYPE);
        }
        else
            SetSpriteInvisibility(i + SPRITE_ARR_ID_TYPE, TRUE);
    }
}

static void SetContestMoveTypeIcons(void)
{
    u8 i;
    struct PokeSummary *summary = &sMonSummaryScreen->summary;
    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (summary->moves[i] != MOVE_NONE)
            SetTypeSpritePosAndPal(NUMBER_OF_MON_TYPES + gContestMoves[summary->moves[i]].contestCategory, 85, 32 + (i * 16), i + SPRITE_ARR_ID_TYPE);
        else
            SetSpriteInvisibility(i + SPRITE_ARR_ID_TYPE, TRUE);
    }
}

static void SetNewMoveTypeIcon(void)
{
    if (sMonSummaryScreen->newMove == MOVE_NONE)
    {
        SetSpriteInvisibility(SPRITE_ARR_ID_TYPE + 4, TRUE);
    }
    else
    {
        if (sMonSummaryScreen->currPageIndex == PSS_PAGE_BATTLE_MOVES)
        {
            // The fifth row is a proposed move, not yet in the moveset.
            u32 type = GetMonMoveType(&sMonSummaryScreen->currentMon, sMonSummaryScreen->newMove);  /* MOVE_POWER_PREVIEW */
            SetTypeSpritePosAndPal(type, 85, 96, SPRITE_ARR_ID_TYPE + 4);
        }
        else
            SetTypeSpritePosAndPal(NUMBER_OF_MON_TYPES + gContestMoves[sMonSummaryScreen->newMove].contestCategory, 85, 96, SPRITE_ARR_ID_TYPE + 4);
    }
}

static void SwapMovesTypeSprites(u8 moveIndex1, u8 moveIndex2)
{
    struct Sprite *sprite1 = &gSprites[sMonSummaryScreen->spriteIds[moveIndex1 + SPRITE_ARR_ID_TYPE]];
    struct Sprite *sprite2 = &gSprites[sMonSummaryScreen->spriteIds[moveIndex2 + SPRITE_ARR_ID_TYPE]];

    u8 temp = sprite1->animNum;
    sprite1->animNum = sprite2->animNum;
    sprite2->animNum = temp;

    temp = sprite1->oam.paletteNum;
    sprite1->oam.paletteNum = sprite2->oam.paletteNum;
    sprite2->oam.paletteNum = temp;

    sprite1->animBeginning = TRUE;
    sprite1->animEnded = FALSE;
    sprite2->animBeginning = TRUE;
    sprite2->animEnded = FALSE;
}

static u8 LoadMonGfxAndSprite(struct Pokemon *mon, s16 *state)
{
    struct PokeSummary *summary = &sMonSummaryScreen->summary;

    switch (*state)
    {
    default:
        return CreateMonSprite(mon);
    case 0:
    {
        u8 gender = GetGenderForSpecies(summary->species2, summary->genderFlag);
        u8 *slot;
        bool32 fits = TRUE;

        sMonSummaryScreen->idle.enabled = FALSE;
        if (gMonSpritesGfxPtr != NULL)
        {
            // Battle reshow reloads the battlers. Do not advance their clocks here.
            slot = gMonSpritesGfxPtr->sprites.byte[B_POSITION_OPPONENT_LEFT];
        }
        else
        {
            // The summary owns manager A and shows one large sprite. Its normal
            // pool has four two-pose slots. Pair slots 1 and 2 only if contiguous.
            slot = MonSpritesGfxManager_GetSpritePtr(MON_SPR_GFX_MANAGER_A, B_POSITION_OPPONENT_LEFT);
            fits = MAX_MON_PIC_FRAMES * 2 >= BATTLER_PIC_FRAMES
                && slot + MAX_MON_PIC_FRAMES * MON_PIC_SIZE ==
                   MonSpritesGfxManager_GetSpritePtr(MON_SPR_GFX_MANAGER_A, B_POSITION_OPPONENT_LEFT + 1);
        }
        HandleLoadSpecialPokePic(TRUE, (u32 *)slot, summary->species2, summary->pid, gender);
        if (fits && !summary->isEgg && summary->currentHP)
        {
            InitMonIdle(&sMonSummaryScreen->idle, (u32 *)slot, summary->species2, gender, TRUE, summary->pid);  /* IDLE_PLAYBACK */
            InitIdleMotion(&sMonSummaryScreen->motion, summary->species2, TRUE, gender);  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
        }
    }
        (*state)++;
        return 0xFF;
    case 1:
        LoadCompressedSpritePaletteWithTag(GetIndividualMonPalette(&mon->box, summary->species2, GetGenderForSpecies(summary->species2, summary->genderFlag), summary->isShiny), summary->species2);  /* UNIQUE_COLORS */
        if (GetSummaryMaxBattler() < MAX_BATTLERS_COUNT)
        {
            // Kleen | Apply battle's Dynamax tint to this sprite's allocated
            // palette only. Keep the tinted copy through the screen fade-in.
            u8 palette = IndexOfSpritePaletteTag(summary->species2);
            if (palette != 0xFF)
            {
                u16 offset = OBJ_PLTT_ID(palette);
                BlendPalette(offset, 16, 4, RGB(31, 0, 12));
                CpuCopy32(gPlttBufferFaded + offset, gPlttBufferUnfaded + offset, PLTT_SIZEOF(16));
            }
        }
        SetMultiuseSpriteTemplateToPokemon(summary->species2, B_POSITION_OPPONENT_LEFT);
        (*state)++;
        return 0xFF;
    }
}

static void PlayMonCry(void)
{
    struct PokeSummary *summary = &sMonSummaryScreen->summary;
    if (!summary->isEgg)
    {
        if (ShouldPlayNormalMonCry(&sMonSummaryScreen->currentMon) == TRUE)
            PlayCry_ByMode(summary->species2, 0, CRY_MODE_NORMAL);
        else
            PlayCry_ByMode(summary->species2, 0, CRY_MODE_WEAK);
    }
}

static u8 CreateMonSprite(struct Pokemon *unused)
{
    struct PokeSummary *summary = &sMonSummaryScreen->summary;
    u8 spriteId = CreateSprite(&gMultiuseSpriteTemplate, 40, 64, 5);

    FreeSpriteOamMatrix(&gSprites[spriteId]);
    gSprites[spriteId].data[0] = summary->species2;
    gSprites[spriteId].data[2] = 0;
    gSprites[spriteId].callback = SpriteCB_Pokemon;
    gSprites[spriteId].oam.priority = 0;

    if (!IsMonSpriteNotFlipped(summary->species2))
        gSprites[spriteId].hFlip = TRUE;
    else
        gSprites[spriteId].hFlip = FALSE;

    return spriteId;
}

static void SpriteCB_Pokemon(struct Sprite *sprite)
{
    struct PokeSummary *summary = &sMonSummaryScreen->summary;

    if (!gPaletteFade.active && sprite->data[2] != 1)
    {
        sprite->data[1] = IsMonSpriteNotFlipped(sprite->data[0]);
        PlayMonCry();
        PokemonSummaryDoMonAnimation(sprite, sprite->data[0], summary->isEgg);
    }
}

// Track and then destroy Task_PokemonSummaryAnimateAfterDelay
// Normally destroys itself but it can be interrupted before the animation starts
void SummaryScreen_SetAnimDelayTaskId(u8 taskId)
{
    sAnimDelayTaskId = taskId;
}

static void SummaryScreen_DestroyAnimDelayTask(void)
{
    if (sAnimDelayTaskId != TASK_NONE)
    {
        DestroyTask(sAnimDelayTaskId);
        sAnimDelayTaskId = TASK_NONE;
    }
}

static bool32 UNUSED IsMonAnimationFinished(void)
{
    if (gSprites[sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_MON]].callback == SpriteCallbackDummy)
        return FALSE;
    else
        return TRUE;
}

static void StopPokemonAnimations(void)  // A subtle effect, this function stops pokemon animations when leaving the PSS
{
    u16 i;
    u16 paletteIndex;

    sMonSummaryScreen->idle.enabled = FALSE;
    gSprites[sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_MON]].animPaused = TRUE;
    gSprites[sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_MON]].callback = SpriteCallbackDummy;
    StopPokemonAnimationDelayTask();

    paletteIndex = OBJ_PLTT_ID(gSprites[sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_MON]].oam.paletteNum);

    for (i = 0; i < 16; i++)
    {
        u16 id = i + paletteIndex;
        gPlttBufferUnfaded[id] = gPlttBufferFaded[id];
    }
}

static void CreateMonMarkingsSprite(struct Pokemon *mon)
{
    struct Sprite *sprite = CreateMonMarkingAllCombosSprite(TAG_MON_MARKINGS, TAG_MON_MARKINGS, sMarkings_Pal);

    sMonSummaryScreen->markingsSprite = sprite;
    if (sprite != NULL)
    {
        StartSpriteAnim(sprite, GetMonData(mon, MON_DATA_MARKINGS, NULL));  /* PC_MARKING_BITS MON_DATA_ACCESS */
        sMonSummaryScreen->markingsSprite->x = 60;
        sMonSummaryScreen->markingsSprite->y = 26;
        sMonSummaryScreen->markingsSprite->oam.priority = 1;
    }
}

static void RemoveAndCreateMonMarkingsSprite(struct Pokemon *mon)
{
    DestroySprite(sMonSummaryScreen->markingsSprite);
    FreeSpriteTilesByTag(TAG_MON_MARKINGS);
    CreateMonMarkingsSprite(mon);
}

static void CreateCaughtBallSprite(struct Pokemon *mon)
{
    u8 ball = ItemIdToBallId(GetMonData(mon, MON_DATA_POKEBALL, NULL));

    LoadBallGfx(ball);
    sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_BALL] = CreateSprite(&gBallSpriteTemplates[ball], 16, 136, 0);
    gSprites[sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_BALL]].callback = SpriteCallbackDummy;
    gSprites[sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_BALL]].oam.priority = SUMMARY_PAINTED_PAGES ? 1 : 3;
}

static void CreateSetStatusSprite(void)
{
    u8 *spriteId = &sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_STATUS];
    u8 statusAnim;

    if (*spriteId == SPRITE_NONE)
        *spriteId = CreateSprite(&sSpriteTemplate_StatusCondition, 64, 152, 0);

    statusAnim = GetMonAilment(&sMonSummaryScreen->currentMon);
    if (statusAnim != 0)
    {
        StartSpriteAnim(&gSprites[*spriteId], statusAnim - 1);
        SetSpriteInvisibility(SPRITE_ARR_ID_STATUS, FALSE);
    }
    else
    {
        SetSpriteInvisibility(SPRITE_ARR_ID_STATUS, TRUE);
    }
}

static void CreateMoveSelectorSprites(u8 idArrayStart)
{
    u8 i;
    u8 *spriteIds = &sMonSummaryScreen->spriteIds[idArrayStart];

    if (sMonSummaryScreen->currPageIndex >= PSS_PAGE_BATTLE_MOVES)
    {
        u8 subpriority = 0;
        if (idArrayStart == SPRITE_ARR_ID_MOVE_SELECTOR1)
            subpriority = 1;

        for (i = 0; i < MOVE_SELECTOR_SPRITES_COUNT; i++)
        {
            spriteIds[i] = CreateSprite(&sMoveSelectorSpriteTemplate, i * 16 + 89, 40, subpriority);
            if (i == 0)
                StartSpriteAnim(&gSprites[spriteIds[i]], 4); // left
            else if (i == 9)
                StartSpriteAnim(&gSprites[spriteIds[i]], 5); // right, actually the same as left, but flipped
            else
                StartSpriteAnim(&gSprites[spriteIds[i]], 6); // middle

            gSprites[spriteIds[i]].callback = SpriteCB_MoveSelector;
            gSprites[spriteIds[i]].data[0] = idArrayStart;
            gSprites[spriteIds[i]].data[1] = 0;
        }
    }
}

static void SpriteCB_MoveSelector(struct Sprite *sprite)
{
    if (sprite->animNum > 3 && sprite->animNum < 7)
    {
        sprite->data[1] = (sprite->data[1] + 1) & 0x1F;
        if (sprite->data[1] > 24)
            sprite->invisible = TRUE;
        else
            sprite->invisible = FALSE;
    }
    else
    {
        sprite->data[1] = 0;
        sprite->invisible = FALSE;
    }
    
    if (sMonSummaryScreen->mode == SUMMARY_MODE_SELECT_MOVE
        && (sMonSummaryScreen->pageScrolling || sMonSummaryScreen->currPageIndex != PSS_PAGE_BATTLE_MOVES))
    {
        // Kleen | Restart the blink when the selectable rows actually appear.
        sprite->data[1] = 0;
        sprite->invisible = TRUE;
    }


    if (sprite->data[0] == SPRITE_ARR_ID_MOVE_SELECTOR1)
        sprite->y2 = sMonSummaryScreen->firstMoveIndex * 16;
    else
        sprite->y2 = sMonSummaryScreen->secondMoveIndex * 16;
}

static void DestroyMoveSelectorSprites(u8 firstArrayId)
{
    u8 i;
    for (i = 0; i < MOVE_SELECTOR_SPRITES_COUNT; i++)
        DestroySpriteInArray(firstArrayId + i);
}

static void SetMainMoveSelectorColor(u8 which)
{
    u8 i;
    u8 *spriteIds = &sMonSummaryScreen->spriteIds[SPRITE_ARR_ID_MOVE_SELECTOR1];

    which *= 3;
    for (i = 0; i < MOVE_SELECTOR_SPRITES_COUNT; i++)
    {
        if (i == 0)
            StartSpriteAnim(&gSprites[spriteIds[i]], which + 4);
        else if (i == 9)
            StartSpriteAnim(&gSprites[spriteIds[i]], which + 5);
        else
            StartSpriteAnim(&gSprites[spriteIds[i]], which + 6);
    }
}

static void KeepMoveSelectorVisible(u8 firstSpriteId)
{
    u8 i;
    u8 *spriteIds = &sMonSummaryScreen->spriteIds[firstSpriteId];

    for (i = 0; i < MOVE_SELECTOR_SPRITES_COUNT; i++)
    {
        gSprites[spriteIds[i]].data[1] = 0;
        gSprites[spriteIds[i]].invisible = FALSE;
    }
}
