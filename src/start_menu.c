#include "global.h"
#include "characters.h"
#include "development.h"
#include "battle_pike.h"
#include "battle_pyramid.h"
#include "battle_pyramid_bag.h"
#include "bg.h"
#include "debug.h"
#include "event_data.h"
#include "event_object_movement.h"
#include "event_object_lock.h"
#include "event_scripts.h"
#include "fieldmap.h"
#include "field_effect.h"
#include "field_player_avatar.h"
#include "field_specials.h"
#include "field_weather.h"
#include "field_screen_effect.h"
#include "frontier_pass.h"
#include "frontier_util.h"
#include "gpu_regs.h"
#include "international_string_util.h"
#include "item_menu.h"
#include "link.h"
#include "load_save.h"
#include "main.h"
#include "menu.h"
#include "new_game.h"
#include "option_menu.h"
#include "overworld.h"
#include "palette.h"
#include "party_menu.h"
#include "quick_heal.h"
#include "pokedex.h"
#include "pokenav.h"
#include "safari_zone.h"
#include "save.h"
#include "scanline_effect.h"
#include "script.h"
#include "sound.h"
#include "start_menu.h"
#include "strings.h"
#include "string_util.h"
#include "task.h"
#include "text.h"
#include "text_window.h"
#include "trainer_card.h"
#include "window.h"
#include "union_room.h"
#include "constants/battle_frontier.h"
#include "constants/rgb.h"
#include "constants/songs.h"

#include "constants/rogue.h"
#include "rogue.h"
#include "rogue_controller.h"
#include "rogue_charms.h"
#include "rogue_hub.h"
#include "rogue_gifts.h"
#include "rogue_multiplayer.h"
#include "rogue_player_customisation.h"
#include "rogue_pokedex.h"
#include "rogue_questmenu.h"
#include "rogue_settings.h"

// Menu actions
enum
{
    MENU_ACTION_POKEDEX,
    MENU_ACTION_POKEMON,
    MENU_ACTION_BAG,
    MENU_ACTION_POKENAV,
    MENU_ACTION_PLAYER,
    MENU_ACTION_SAVE,
    MENU_ACTION_OPTION,
    MENU_ACTION_EXIT,
    MENU_ACTION_RETIRE_SAFARI,
    MENU_ACTION_RETIRE_ADVENTURE,
    MENU_ACTION_PLAYER_LINK,
    MENU_ACTION_REST_FRONTIER,
    MENU_ACTION_RETIRE_FRONTIER,
    MENU_ACTION_PYRAMID_BAG,
    MENU_ACTION_QUICK_SAVE,
    MENU_ACTION_QUESTS,
    MENU_ACTION_DECORATE,
    MENU_ACTION_DEBUG,
    MENU_ACTION_UNIQUE_PC,
    MENU_ACTION_QUICK_HEAL,
};

// Save status
enum
{
    SAVE_IN_PROGRESS,
    SAVE_SUCCESS,
    SAVE_CANCELED,
    SAVE_ERROR
};

// IWRAM common
bool8 (*gMenuCallback)(void);

// EWRAM
EWRAM_DATA static u8 sRogueRunWindowId = WINDOW_NONE;
EWRAM_DATA static u8 sStartMenuCursorPos = 0;
EWRAM_DATA static u8 sNumStartMenuActions = 0;
EWRAM_DATA static u8 sCurrentStartMenuActions[12] = {0};  /* START_MENU_ICONS */
EWRAM_DATA static s8 sInitStartMenuData[2] = {0};

EWRAM_DATA static u8 (*sSaveDialogCallback)(void) = NULL;
EWRAM_DATA static u8 sSaveDialogTimer = 0;
EWRAM_DATA static bool8 sSavingComplete = FALSE;
EWRAM_DATA static u8 sSaveInfoWindowId = 0;
EWRAM_DATA static bool8 sBufferedAButton = FALSE;

// Menu action callbacks
static bool8 StartMenuPokedexCallback(void);
static bool8 StartMenuPokemonCallback(void);
static bool8 StartMenuQuestsCallback(void);
static bool8 StartMenuDecorateCallback(void);
static bool8 StartMenuUniquePCCallback(void);  /* UNIQUE_PC_MENU */
static bool8 StartMenuBagCallback(void);
static bool8 StartMenuPokeNavCallback(void);
static bool8 StartMenuPlayerNameCallback(void);
static bool8 StartMenuSaveCallback(void);
static bool8 StartMenuOptionCallback(void);
static bool8 StartMenuExitCallback(void);
static bool8 StartMenuSafariZoneRetireCallback(void);
static bool8 StartMenuLinkModePlayerNameCallback(void);
static bool8 StartMenuBattlePyramidRetireCallback(void);
static bool8 StartMenuBattlePyramidBagCallback(void);
static bool8 StartMenuDebugCallback(void);
static bool8 StartMenuQuickSaveCallback(void);

// Menu callbacks
static bool8 SaveStartCallback(void);
static bool8 SaveCallback(void);
static bool8 BattlePyramidRetireStartCallback(void);
static bool8 BattlePyramidRetireReturnCallback(void);
static bool8 BattlePyramidRetireCallback(void);
static bool8 HandleStartMenuInput(void);

// Save dialog callbacks
static u8 SaveConfirmSaveCallback(void);
static u8 SaveForceSaveCallback(void);
static u8 SaveYesNoCallback(void);
static u8 SaveConfirmInputCallback(void);
static u8 SaveFileExistsCallback(void);
static u8 SaveConfirmOverwriteDefaultNoCallback(void);
static u8 SaveConfirmOverwriteCallback(void);
static u8 SaveOverwriteInputCallback(void);
static u8 SaveSavingMessageCallback(void);
static u8 SaveDoSaveCallback(void);
static u8 SaveSuccessCallback(void);
static u8 SaveReturnSuccessCallback(void);
static u8 SaveErrorCallback(void);
static u8 SaveReturnErrorCallback(void);
static u8 BattlePyramidConfirmRetireCallback(void);
static u8 BattlePyramidRetireYesNoCallback(void);
static u8 BattlePyramidRetireInputCallback(void);

// Task callbacks
static void StartMenuTask(u8 taskId);
static void SaveGameTask(u8 taskId);
static void Task_SaveAfterLinkBattle(u8 taskId);
static void Task_WaitForBattleTowerLinkSave(u8 taskId);
static bool8 FieldCB_ReturnToFieldStartMenu(void);

static const u8 *const sPyramidFloorNames[FRONTIER_STAGES_PER_CHALLENGE + 1] =
{
    gText_Floor1,
    gText_Floor2,
    gText_Floor3,
    gText_Floor4,
    gText_Floor5,
    gText_Floor6,
    gText_Floor7,
    gText_Peak
};

static const u8 sText_MenuUniquePC[] = _("Unique PC");  /* UNIQUE_PC_MENU */
static const u8 sText_MenuQuickHeal[] = _("Quick Heal");
static const u8 sText_MenuDebug[] = _("Debug");

static const struct MenuAction sStartMenuItems[] =
{
    [MENU_ACTION_POKEDEX]         = {gText_MenuPokedex,     {.u8_void = StartMenuPokedexCallback}},
    [MENU_ACTION_POKEMON]         = {gText_MenuPokemon,     {.u8_void = StartMenuPokemonCallback}},
    [MENU_ACTION_BAG]             = {gText_MenuBag,         {.u8_void = StartMenuBagCallback}},
    [MENU_ACTION_QUICK_HEAL]      = {sText_MenuQuickHeal,   {.u8_void = StartMenuPokemonCallback}},
    [MENU_ACTION_POKENAV]         = {gText_MenuPokenav,     {.u8_void = StartMenuPokeNavCallback}},
    [MENU_ACTION_PLAYER]          = {gText_MenuPlayer,      {.u8_void = StartMenuPlayerNameCallback}},
    [MENU_ACTION_SAVE]            = {gText_MenuSave,        {.u8_void = StartMenuSaveCallback}},
    [MENU_ACTION_OPTION]          = {gText_MenuOption,      {.u8_void = StartMenuOptionCallback}},
    [MENU_ACTION_EXIT]            = {gText_MenuExit,        {.u8_void = StartMenuExitCallback}},
    [MENU_ACTION_RETIRE_SAFARI]   = {gText_MenuRetire,      {.u8_void = StartMenuSafariZoneRetireCallback}},
    [MENU_ACTION_RETIRE_ADVENTURE]= {gText_MenuRetireRun,   {.u8_void = StartMenuSafariZoneRetireCallback}},
    [MENU_ACTION_PLAYER_LINK]     = {gText_MenuPlayer,      {.u8_void = StartMenuLinkModePlayerNameCallback}},
    [MENU_ACTION_REST_FRONTIER]   = {gText_MenuRest,        {.u8_void = StartMenuSaveCallback}},
    [MENU_ACTION_RETIRE_FRONTIER] = {gText_MenuRetire,      {.u8_void = StartMenuBattlePyramidRetireCallback}},
    [MENU_ACTION_PYRAMID_BAG]     = {gText_MenuBag,     {.u8_void = StartMenuBattlePyramidBagCallback}},
    [MENU_ACTION_DEBUG]           = {sText_MenuDebug,       {.u8_void = StartMenuDebugCallback}},
    [MENU_ACTION_QUICK_SAVE]      = {gText_MenuQuickSave,   {.u8_void = StartMenuQuickSaveCallback}},
    [MENU_ACTION_UNIQUE_PC]       = {sText_MenuUniquePC,    {.u8_void = StartMenuUniquePCCallback}},  /* UNIQUE_PC_MENU */
    [MENU_ACTION_QUESTS]          = {gText_MenuQuests,      {.u8_void = StartMenuQuestsCallback}},
    [MENU_ACTION_DECORATE]        = {gText_MenuDecorate,    {.u8_void = StartMenuDecorateCallback}},
};

static const struct BgTemplate sBgTemplates_LinkBattleSave[] =
{
    {
        .bg = 0,
        .charBaseIndex = 2,
        .mapBaseIndex = 31,
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 0,
        .baseTile = 0
    }
};

static const struct WindowTemplate sWindowTemplates_LinkBattleSave[] =
{
    {
        .bg = 0,
        .tilemapLeft = 2,
        .tilemapTop = 15,
        .width = 26,
        .height = 4,
        .paletteNum = 15,
        .baseBlock = 0x194
    },
    DUMMY_WIN_TEMPLATE
};

static const struct WindowTemplate sSaveInfoWindowTemplate = {
    .bg = 0,
    .tilemapLeft = 1,
    .tilemapTop = 1,
    .width = 14,
    .height = 10,
    .paletteNum = 15,
    .baseBlock = 8
};

// Local functions
static void BuildStartMenuActions(void);
static void AddStartMenuAction(u8 action);
static void BuildNormalStartMenu(void);
static void BuildDebugStartMenu(void);
static void BuildRogueRunStartMenu(void);
static void BuildSafariZoneStartMenu(void);
static void BuildLinkModeStartMenu(void);
static void BuildUnionRoomStartMenu(void);
static void BuildBattlePikeStartMenu(void);
static void BuildBattlePyramidStartMenu(void);
static void BuildMultiPartnerRoomStartMenu(void);
static void ShowExtraStartMenuWindows(void);
static void RemoveExtraStartMenuWindows(void);
static bool32 PrintStartMenuActions(s8 *pIndex, u32 count);
static bool32 InitStartMenuStep(void);
static void InitStartMenu(void);
static void CreateStartMenuTask(TaskFunc followupFunc);
static void InitSave(void);
static u8 RunSaveCallback(void);
static void ShowSaveMessage(const u8 *message, u8 (*saveCallback)(void));
static void HideSaveMessageWindow(void);
static void HideSaveInfoWindow(void);
static void SaveStartTimer(void);
static bool8 SaveSuccesTimer(void);
static bool8 SaveErrorTimer(void);
static void InitBattlePyramidRetire(void);
static void VBlankCB_LinkBattleSave(void);
static bool32 InitSaveWindowAfterLinkBattle(u8 *par1);
static void CB2_SaveAfterLinkBattle(void);
static void ShowSaveInfoWindow(void);
static void RemoveSaveInfoWindow(void);
static void HideStartMenuWindow(void);
static void HideStartMenuDebug(void);

void SetDexPokemonPokenavFlags(void) // unused
{
    FlagSet(FLAG_SYS_POKEDEX_GET);
    FlagSet(FLAG_SYS_POKEMON_GET);
    //FlagSet(FLAG_SYS_QUEST_LOG_GET);
}

static void BuildStartMenuActions(void)
{
    sNumStartMenuActions = 0;

    if (IsOverworldLinkActive() == TRUE)
    {
        BuildLinkModeStartMenu();
    }
    else if (InUnionRoom() == TRUE)
    {
        BuildUnionRoomStartMenu();
    }
    else if (GetSafariZoneFlag() == TRUE)
    {
        BuildSafariZoneStartMenu();
    }
    else if (InBattlePike())
    {
        BuildBattlePikeStartMenu();
    }
    else if (InBattlePyramid())
    {
        BuildBattlePyramidStartMenu();
    }
    else if (InMultiPartnerRoom())
    {
        BuildMultiPartnerRoomStartMenu();
    }
    else if(Rogue_IsRunActive())
    {
        BuildRogueRunStartMenu();
    }
    else
    {
        if (DEBUG_OVERWORLD_MENU == TRUE && DEBUG_OVERWORLD_IN_MENU == TRUE && DebugMenuEnabled())  /* DEBUG_MENU_ACCESS */
            BuildDebugStartMenu();
        else
            BuildNormalStartMenu();
    }
}

static void AddStartMenuAction(u8 action)
{
    AppendToList(sCurrentStartMenuActions, &sNumStartMenuActions, action);
}

// Kleen | Offer this only on field menus with access to both the party
// and the Bag. Link rooms and special facilities build their own lists.
static void AddFieldBagActions(void)
{
    AddStartMenuAction(MENU_ACTION_BAG);
    if (FlagGet(FLAG_SYS_POKEMON_GET)
        && GetMonData(&gPlayerParty[0], MON_DATA_SPECIES, NULL) != SPECIES_NONE)
        AddStartMenuAction(MENU_ACTION_QUICK_HEAL);
}

static void BuildNormalStartMenu(void)
{
    bool8 inCatchingContest = Rogue_IsCatchingContestActive();

    if (!inCatchingContest && FlagGet(FLAG_SYS_POKEDEX_GET) == TRUE)
    {
        AddStartMenuAction(MENU_ACTION_POKEDEX);
    }
    if (FlagGet(FLAG_SYS_POKEMON_GET) == TRUE)
    {
        AddStartMenuAction(MENU_ACTION_POKEMON);
    }

    if(!inCatchingContest)
    {
        AddFieldBagActions();
    }

    if (FlagGet(FLAG_SYS_QUEST_LOG_GET) == TRUE)
    {
        AddStartMenuAction(MENU_ACTION_QUESTS);
    }

    if (RogueGift_CanConsultUniquePC())  /* UNIQUE_PC_MENU */
        AddStartMenuAction(MENU_ACTION_UNIQUE_PC);

    if (RogueHub_IsPlayerBaseLayout(gMapHeader.mapLayoutId) && !RogueMP_IsClient())
    {
        AddStartMenuAction(MENU_ACTION_DECORATE);
    }


    AddStartMenuAction(MENU_ACTION_PLAYER);

    if (!inCatchingContest)
    {
        AddStartMenuAction(MENU_ACTION_SAVE);
    }

    AddStartMenuAction(MENU_ACTION_OPTION);
#if DEBUG_OVERWORLD_MENU  /* DEBUG_MENU_ACCESS */
    if (DebugMenuEnabled())
        AddStartMenuAction(MENU_ACTION_DEBUG);
#endif
    //AddStartMenuAction(MENU_ACTION_EXIT);
}

static void BuildRogueRunStartMenu(void)
{
    bool8 inCatchingContest = Rogue_IsCatchingContestActive();

    if (!inCatchingContest && FlagGet(FLAG_SYS_POKEDEX_GET) == TRUE)
    {
        AddStartMenuAction(MENU_ACTION_POKEDEX);
    }
    if (FlagGet(FLAG_SYS_POKEMON_GET) == TRUE)
    {
        AddStartMenuAction(MENU_ACTION_POKEMON);
    }

    if(!inCatchingContest)
    {
        AddFieldBagActions();
    }

    if (FlagGet(FLAG_SYS_QUEST_LOG_GET) == TRUE)
    {
        AddStartMenuAction(MENU_ACTION_QUESTS);
    }

    if (RogueGift_CanConsultUniquePC())  /* UNIQUE_PC_MENU */
        AddStartMenuAction(MENU_ACTION_UNIQUE_PC);

    if (RogueHub_IsPlayerBaseLayout(gMapHeader.mapLayoutId) && !RogueMP_IsClient())
    {
        AddStartMenuAction(MENU_ACTION_DECORATE);
    }


    AddStartMenuAction(MENU_ACTION_PLAYER);

    if (!inCatchingContest && FlagGet(FLAG_SYS_SAVE_DISABLED) == FALSE)
    {
        if(IsCharmActive(EFFECT_ALLOW_SAVE_SCUM))
        {
            AddStartMenuAction(MENU_ACTION_SAVE);
        }
        else
        {
            AddStartMenuAction(MENU_ACTION_QUICK_SAVE);
        }
    }

    AddStartMenuAction(MENU_ACTION_OPTION);
#if DEBUG_OVERWORLD_MENU  /* DEBUG_MENU_ACCESS */
    if (DebugMenuEnabled())
        AddStartMenuAction(MENU_ACTION_DEBUG);
#endif
    AddStartMenuAction(MENU_ACTION_RETIRE_ADVENTURE);
    //AddStartMenuAction(MENU_ACTION_EXIT);
}

static void BuildDebugStartMenu(void)
{
    AddStartMenuAction(MENU_ACTION_DEBUG);
    if (FlagGet(FLAG_SYS_POKEDEX_GET) == TRUE)
        AddStartMenuAction(MENU_ACTION_POKEDEX);
    if (FlagGet(FLAG_SYS_POKEMON_GET) == TRUE)
        AddStartMenuAction(MENU_ACTION_POKEMON);
    if (!Rogue_IsCatchingContestActive())
        AddFieldBagActions();
    //if (FlagGet(FLAG_SYS_POKENAV_GET) == TRUE)
    //    AddStartMenuAction(MENU_ACTION_POKENAV);
    if (RogueGift_CanConsultUniquePC())  /* UNIQUE_PC_MENU */
        AddStartMenuAction(MENU_ACTION_UNIQUE_PC);
    AddStartMenuAction(MENU_ACTION_PLAYER);
    AddStartMenuAction(MENU_ACTION_SAVE);
    AddStartMenuAction(MENU_ACTION_OPTION);
}

static void BuildSafariZoneStartMenu(void)
{
    AddStartMenuAction(MENU_ACTION_RETIRE_SAFARI);
    AddStartMenuAction(MENU_ACTION_POKEDEX);
    AddStartMenuAction(MENU_ACTION_POKEMON);
    AddStartMenuAction(MENU_ACTION_BAG);
    AddStartMenuAction(MENU_ACTION_PLAYER);
    AddStartMenuAction(MENU_ACTION_OPTION);
    AddStartMenuAction(MENU_ACTION_EXIT);
}

static void BuildLinkModeStartMenu(void)
{
    AddStartMenuAction(MENU_ACTION_POKEMON);
    AddStartMenuAction(MENU_ACTION_BAG);

    //if (FlagGet(FLAG_SYS_POKENAV_GET) == TRUE)
    //{
    //    AddStartMenuAction(MENU_ACTION_POKENAV);
    //}

    AddStartMenuAction(MENU_ACTION_PLAYER_LINK);
    AddStartMenuAction(MENU_ACTION_OPTION);
    AddStartMenuAction(MENU_ACTION_EXIT);
}

static void BuildUnionRoomStartMenu(void)
{
    AddStartMenuAction(MENU_ACTION_POKEMON);
    AddStartMenuAction(MENU_ACTION_BAG);

    //if (FlagGet(FLAG_SYS_POKENAV_GET) == TRUE)
    //{
    //    AddStartMenuAction(MENU_ACTION_POKENAV);
    //}

    AddStartMenuAction(MENU_ACTION_PLAYER);
    AddStartMenuAction(MENU_ACTION_OPTION);
    AddStartMenuAction(MENU_ACTION_EXIT);
}

static void BuildBattlePikeStartMenu(void)
{
    AddStartMenuAction(MENU_ACTION_POKEDEX);
    AddStartMenuAction(MENU_ACTION_POKEMON);
    AddStartMenuAction(MENU_ACTION_PLAYER);
    AddStartMenuAction(MENU_ACTION_OPTION);
    AddStartMenuAction(MENU_ACTION_EXIT);
}

static void BuildBattlePyramidStartMenu(void)
{
    AddStartMenuAction(MENU_ACTION_POKEMON);
    AddStartMenuAction(MENU_ACTION_PYRAMID_BAG);
    AddStartMenuAction(MENU_ACTION_PLAYER);
    AddStartMenuAction(MENU_ACTION_REST_FRONTIER);
    AddStartMenuAction(MENU_ACTION_RETIRE_FRONTIER);
    AddStartMenuAction(MENU_ACTION_OPTION);
    AddStartMenuAction(MENU_ACTION_EXIT);
}

static void BuildMultiPartnerRoomStartMenu(void)
{
    AddStartMenuAction(MENU_ACTION_POKEMON);
    AddStartMenuAction(MENU_ACTION_PLAYER);
    AddStartMenuAction(MENU_ACTION_OPTION);
    AddStartMenuAction(MENU_ACTION_EXIT);
}

// Kleen | Both panels live on BG0. Index zero cuts out the corners, while
// hardware alpha lets the real field show through the charcoal and silver.
#include "data/kleen_start_art.h"
static const u16 sStartPalette[] = {
    RGB(0,0,0),    RGB(1,2,4),    RGB(4,5,7),    RGB(6,7,9),
    RGB(9,11,14),  RGB(14,17,20), RGB(22,25,28), RGB(31,31,31),
    RGB(2,8,10),   RGB(3,14,16),  RGB(9,29,25),  RGB(22,31,29),
    RGB(21,5,7),   RGB(31,12,11), RGB(27,15,4),  RGB(31,28,12),
};
static const u8 sStartInfoColors[] = {TEXT_COLOR_TRANSPARENT, 7, 1};
static const u8 sText_StartOptions[] = _("Options");
static const u8 sText_StartQuests[] = _("Quests");
EWRAM_DATA static u16 sFieldBlend = 0;
EWRAM_DATA static u16 sFieldWinIn = 0;
EWRAM_DATA static u16 sFieldAlpha = 0;
EWRAM_DATA static bool8 sStartGlass = FALSE;

#define START_WINDOWS (WININ_WIN0_CLR | WININ_WIN1_CLR)
#define START_BLEND (BLDCNT_TGT1_BG0 | BLDCNT_TGT2_ALL | BLDCNT_EFFECT_BLEND)
// Kleen Studio edits these values in place. The number of choices can
// change between maps, so the layout still caps the requested spacing.
#define START_ROW_HEIGHT 18
#define START_CORNER 5
#define START_RIM 5
#define START_INLAY 1
#define START_DIVIDERS 1
#define START_SHADOW 1
#define START_ALPHA BLDALPHA_BLEND(15, 3)

static void StartMenuGlassOn(void)
{
    sFieldWinIn = GetGpuReg(REG_OFFSET_WININ);
    sFieldBlend = GetGpuReg(REG_OFFSET_BLDCNT);
    sFieldAlpha = GetGpuReg(REG_OFFSET_BLDALPHA);
    sStartGlass = FALSE;
    LoadPalette(sStartPalette, BG_PLTT_ID(14), sizeof(sStartPalette));
    // Lightning and cinematic fades own the blend unit while they run.
    if (!(sFieldBlend & BLDCNT_EFFECT_LIGHTEN))
    {
        sStartGlass = TRUE;
        // The field masks out blending in both hardware windows. Leave
        // their layer masks and the darkness outside the flash radius alone.
        SetGpuReg(REG_OFFSET_WININ, sFieldWinIn | START_WINDOWS);
        SetGpuReg(REG_OFFSET_BLDCNT, START_BLEND);
        SetGpuReg(REG_OFFSET_BLDALPHA, START_ALPHA);
    }
}

// Kleen | Returning from a full-screen menu fades the field in *after*
// drawing Start. The weather code restores its own alpha at that point.
// Save the new field value for close, then reapply the panel blend once.
static void StartMenuResumeGlass(void)
{
    if (sStartGlass && GetGpuReg(REG_OFFSET_BLDCNT) == START_BLEND
        && GetGpuReg(REG_OFFSET_BLDALPHA) != START_ALPHA)
    {
        sFieldAlpha = GetGpuReg(REG_OFFSET_BLDALPHA);
        SetGpuReg(REG_OFFSET_BLDALPHA, START_ALPHA);
    }
}

static void StartMenuGlassOff(bool32 stayOnField)
{
    if (!sStartGlass)
        return;
    sStartGlass = FALSE;
    if (GetGpuReg(REG_OFFSET_WININ) == (sFieldWinIn | START_WINDOWS))
        SetGpuReg(REG_OFFSET_WININ, sFieldWinIn);
    if (GetGpuReg(REG_OFFSET_BLDCNT) == START_BLEND)
        SetGpuReg(REG_OFFSET_BLDCNT, sFieldBlend);
    if (GetGpuReg(REG_OFFSET_BLDALPHA) == START_ALPHA)
        SetGpuReg(REG_OFFSET_BLDALPHA, sFieldAlpha);
    // A screen change has already faded to black. Reloading a live
    // palette here flashes the old tilemap for one frame before teardown.
    if (stayOnField && !gPaletteFade.active)
        LoadUserWindowBorderGfx(0, 0x214, BG_PLTT_ID(14));
}

// 12 tiles wide. Address one nibble in the window buffer, never live VRAM.
static inline void StartDot(u8 *data, u32 x, u32 y, u32 color)
{
    u8 *p = data + (y >> 3) * 384 + (x >> 3) * 32 + (y & 7) * 4 + ((x & 7) >> 1);
    if (x & 1)
        *p = (*p & 15) | (color << 4);
    else
        *p = (*p & 240) | color;
}

// BG0 uses eight 4-bit pixels in each word. Write whole words across
// the panel and mask only the first and last tiles of each span.
static void StartFill(u8 id, u32 color, u32 x, u32 y, u32 width, u32 height)
{
    u32 ink = 0x11111111 * color;
    u32 stop = x + width - 1;
    u32 first = ~0u << (4 * (x & 7));
    u32 last = ~0u >> (4 * (7 - (stop & 7)));
    u32 *base = (u32 *)gWindows[id].tileData + (x & ~7u);
    u32 steps = (stop & ~7u) - (x & ~7u);
    u32 limit = y + height;

    if (!steps)
        first &= last;
    for (; y < limit; ++y)
    {
        u32 *tile = base + (y >> 3) * 96 + (y & 7);
        u32 i;
        *tile = (*tile & ~first) | (ink & first);
        if (!steps)
            continue;
        for (i = 8; i < steps; i += 8)
            tile[i] = ink;
        tile[steps] = (tile[steps] & ~last) | (ink & last);
    }
}

// A five-pixel corner staircase. Draw flat spans in complete tile runs.
static void StartBox(u8 id, u8 x, u8 y, u8 w, u8 h, u8 bevel, u8 color)
{
    static const u8 cuts[] = { 5, 3, 2, 1, 1 };
    u32 i;
    bevel = min(bevel, START_CORNER);
    for (i = 0; i < bevel; ++i)
    {
        u32 cut = cuts[5 - bevel + i];
        StartFill(id, color, x + cut, y + i, w - 2 * cut, 1);
        StartFill(id, color, x + cut, y + h - i - 1, w - 2 * cut, 1);
    }
    StartFill(id, color, x, y + bevel, w, h - 2 * bevel);
}

static u8 StartMenuSpacing(void)
{
    return min(START_ROW_HEIGHT, 152 / sNumStartMenuActions);
}

static u8 StartMenuTop(void)
{
    return (160 - sNumStartMenuActions * StartMenuSpacing()) / 2;
}

static void StartFrame(u8 id, u32 x, u32 y, u32 h)
{
    // Dark outside keyline, cool metal rim and a recessed inner keyline.
    StartBox(id, x, y, 92, h, 5, 1);
    StartBox(id, x + 1, y + 1, 90, h - 2, 4, START_RIM);
    StartBox(id, x + 2, y + 2, 88, h - 4, 3, 1);
    StartBox(id, x + 3, y + 3, 86, h - 6, 2, 2);
    StartFill(id, 6, x + 5, y + 1, 82, 1);
    StartFill(id, 4, x + 5, y + h - 2, 82, 1);
    StartFill(id, 3, x + 5, y + 3, 82, 1);
    // Short enamel inlay centered on the upper edge.
    if (!START_INLAY)
        return;
    StartFill(id, 9, x + 37, y + 1, 18, 1);
    StartFill(id, 10, x + 39, y + 1, 14, 1);
    StartFill(id, 11, x + 44, y + 1, 4, 1);
}

static void StartMenuDrawPanel(u8 id)
{
    u32 margin = StartMenuTop() - 4;
    memset(gWindows[id].tileData, 0, 384 * gWindows[id].window.height);
    StartFrame(id, 0, margin, 160 - 2 * margin);
}

static const u8 *StartLetter(u8 ch)
{
    if (ch >= CHAR_A && ch <= CHAR_z)
        return sStartLetters[ch - CHAR_A];
    if (ch == CHAR_e_ACUTE)
        return sStartLetters[52];
    if (ch == CHAR_QUESTION_MARK)
        return sStartLetters[53];
    return NULL;
}

static void StartLabel(u8 id, const u8 *text, u32 top, u32 spacing)
{
    u32 x = 25, i, j;
    u8 *data = gWindows[id].tileData;
    // Keep every character of a player name, including non-Latin glyphs.
    for (i = 0; text[i] != EOS; ++i)
    {
        const u8 *glyph = StartLetter(text[i]);
        if (glyph != NULL)
            x += glyph[0] + 1;
        else if (text[i] == CHAR_SPACE)
            x += 3;
        else
            x = 84;
        if (x > 82)
        {
            AddTextPrinterParameterized3(id, FONT_SHORT, 24, top + (spacing - 12) / 2 - 1,
                                         sStartInfoColors, TEXT_SKIP_DRAW, text);
            return;
        }
    }

    x = 25;
    top += (spacing - 12) / 2;
    for (; *text != EOS; ++text)
    {
        const u8 *glyph = StartLetter(*text);
        if (!glyph)
        {
            x += 3;
            continue;
        }
        for (i = 0; i < 12; ++i)
        {
            u32 mask = glyph[1 + i];
            for (j = glyph[0]; mask != 0; mask >>= 1)
            {
                --j;
                if (mask & 1)
                {
                    if (START_SHADOW && i < 11)
                        StartDot(data, x + j, top + i + 1, 1);
                    StartDot(data, x + j, top + i, 7);
                }
            }
        }
        x += glyph[0] + 1;
    }
}

static void StartMenuDrawRow(u8 row)
{
    u8 id = GetStartMenuWindowId();
    u8 action = sCurrentStartMenuActions[row];
    u8 art = action;
    u32 i, j, h = StartMenuSpacing(), y = StartMenuTop() + row * h;
    u8 *data = gWindows[id].tileData;

    StartFill(id, 2, 4, y, 84, h);
    if (sStartMenuCursorPos == row)
    {
        // A mint double edge and an inset jewel mark the active row even
        // on a monochrome screen. The icon and label never move on selection.
        StartBox(id, 4, y, 84, h, 3, 10);
        StartBox(id, 5, y + 1, 82, h - 2, 2, 8);
        StartFill(id, 9, 7, y + 1, 78, 1);
        StartFill(id, 11, 8, y, 24, 1);
        for (i = 0; i < 5; ++i)
        {
            u32 half = i <= 2 ? i : 4 - i;
            StartFill(id, 11, 83 - half, y + h / 2 + i - 2, half + 1, 1);
        }
    }
    else
    {
        StartFill(id, 3, 5, y, 16, h);
        if (START_DIVIDERS && row)
            StartFill(id, 3, 25, y, 58, 1);
    }

    if (action == MENU_ACTION_PLAYER_LINK)
        art = MENU_ACTION_PLAYER;
    else if (action == MENU_ACTION_PYRAMID_BAG)
        art = MENU_ACTION_BAG;
    else if (action == MENU_ACTION_RETIRE_SAFARI || action == MENU_ACTION_RETIRE_FRONTIER)
        art = MENU_ACTION_RETIRE_ADVENTURE;
    else if (action == MENU_ACTION_REST_FRONTIER)
        art = MENU_ACTION_SAVE;
    for (i = 0; i < 12; ++i)
    {
        for (j = 0; j < 12; ++j)
        {
            u8 pair = sMenuIcons[art][i][j / 2];
            u8 pixel = (j & 1) ? pair & 15 : pair >> 4;
            if (pixel)
                StartDot(data, 7 + j, y + (h - 12) / 2 + i, pixel);
        }
    }
    if (action == MENU_ACTION_QUESTS)
        StringCopy(gStringVar4, sText_StartQuests);
    else if (action == MENU_ACTION_OPTION)
        StringCopy(gStringVar4, sText_StartOptions);
    else
        StringExpandPlaceholders(gStringVar4, sStartMenuItems[action].text);
    StartLabel(id, gStringVar4, y, h);
}

static u8 StartMenuNextPosition(s32 pos, s32 delta)
{
    s32 next = pos + delta;
    if (next < 0)
        return delta == -1 ? sNumStartMenuActions - 1 : 0;
    if (next >= sNumStartMenuActions)
        return delta == 1 ? 0 : sNumStartMenuActions - 1;
    return next;
}

static void StartMenuMove(s32 delta)
{
    u32 i, old = sStartMenuCursorPos;
    sStartMenuCursorPos = StartMenuNextPosition(old, delta);
    if (old == sStartMenuCursorPos)
        return;
    // The full panel is uploaded once when opening. Only the two changed
    // horizontal strips need fresh tile graphics for a cursor move.
    for (i = 0; i < 2; ++i)
    {
        u32 row = i == 0 ? old : sStartMenuCursorPos;
        u32 h = StartMenuSpacing(), y = StartMenuTop() + row * h;
        StartMenuDrawRow(row);
        CopyWindowRectToVram(GetStartMenuWindowId(), COPYWIN_GFX, 0, y / 8, 12,
                             (y + h + 7) / 8 - y / 8);
    }
}

// The left status card occupies tiles 0x240..0x2cf, past map-name borders.
// Both panels leave the dialog, Yes/No, and pickup notification tiles free.
static u8 StartInfoCard(u8 lines, const u8 *text)
{
    u8 id = AddWindowParameterized(0, 0, 0, 12, lines + 2, 14, 0x240);
    if (id == WINDOW_NONE)
        return WINDOW_NONE;
    memset(gWindows[id].tileData, 0, 384 * gWindows[id].window.height);
    StartFrame(id, 4, 4, 8 * lines + 8);
    // The usual first line is ·Season·HH:MM. Separate the clock from
    // the season. Preserve the remaining run stats and custom debug text.
    if (text[0] == CHAR_BULLET && StringLength(text) >= 13
        && text[7] == CHAR_BULLET && text[10] == CHAR_COLON)
    {
        static const u8 accent[] = { TEXT_COLOR_TRANSPARENT, 11, 1 };
        u8 season[7], clock[6];
        StringCopyN(season, text + 1, 6);
        season[6] = EOS;
        StringCopyN(clock, text + 8, 5);
        clock[5] = EOS;
        AddTextPrinterParameterized3(id, FONT_NORMAL, 11, 8, accent, TEXT_SKIP_DRAW, season);
        StartFill(id, 4, 53, 11, 1, 10);
        AddTextPrinterParameterized3(id, FONT_NORMAL, 59, 8, sStartInfoColors, TEXT_SKIP_DRAW, clock);
        if (lines > 2 && text[13] == CHAR_NEWLINE)
        {
            StartFill(id, 3, 11, 23, 78, 1);
            AddTextPrinterParameterized3(id, FONT_NORMAL, 11, 24, sStartInfoColors, TEXT_SKIP_DRAW, text + 14);
        }
    }
    else
        AddTextPrinterParameterized3(id, FONT_NORMAL, 10, 8, sStartInfoColors, TEXT_SKIP_DRAW, text);
    PutWindowTilemap(id);
    CopyWindowToVram(id, COPYWIN_GFX);
    return id;
}

static void ShowExtraStartMenuWindows(void)
{
    u16 height;
    if (InBattlePyramid())
    {
        StringCopy(gStringVar1, sPyramidFloorNames[gSaveBlockPlayerPtr->frontier.curChallengeBattleNum]);
        StringExpandPlaceholders(gStringVar4, gText_BattlePyramidFloor);
        sRogueRunWindowId = StartInfoCard(4, gStringVar4);
    }
    else if (GetSafariZoneFlag())
    {
        ConvertIntToDecimalStringN(gStringVar1, gNumSafariBalls, STR_CONV_MODE_RIGHT_ALIGN, 2);
        StringExpandPlaceholders(gStringVar4, gText_SafariBallStock);
        sRogueRunWindowId = StartInfoCard(4, gStringVar4);
    }
    else if (Rogue_ShouldShowMiniMenu())
    {
        height = Rogue_MiniMenuHeight();
        sRogueRunWindowId = StartInfoCard(min(10, height), Rogue_GetMiniMenuContent());
    }
    else
        sRogueRunWindowId = WINDOW_NONE;
    if (sRogueRunWindowId != WINDOW_NONE && !InBattlePyramid())
        Rogue_CreateMiniMenuExtraGFX();
}

static void RemoveExtraStartMenuWindows(void)
{
    if (sRogueRunWindowId != WINDOW_NONE)
    {
        Rogue_RemoveMiniMenuExtraGFX();
        ClearWindowTilemap(sRogueRunWindowId);
        RemoveWindow(sRogueRunWindowId);
        sRogueRunWindowId = WINDOW_NONE;
    }
}

// The arrow needs at most six 4bpp tiles. The strip after the main
// panel ends at 0x106, before the map name. It costs no OBJ slots,
// so riders, weather and the mini-map can keep their field sprites.
EWRAM_DATA static u8 sHealWindow = WINDOW_NONE;
EWRAM_DATA static u8 sHealChoice = 0;
EWRAM_DATA static u8 sHealPhase = 0;

static const u8 *const sHealChoices[] =
{
    COMPOUND_STRING("Team + PP"),
    COMPOUND_STRING("Team, no PP"),
    COMPOUND_STRING("Team PP only"),
    COMPOUND_STRING("One mon's PP"),
};
STATIC_ASSERT(ARRAY_COUNT(sHealChoices) == QUICK_HEAL_MON_PP - QUICK_HEAL_TEAM_ALL + 1, HealOptionCount);

static void RemoveHealWindow(void)
{
    if (sHealWindow != WINDOW_NONE)
    {
        ClearWindowTilemap(sHealWindow);
        RemoveWindow(sHealWindow);
        sHealWindow = WINDOW_NONE;
        CopyWindowToVram(GetStartMenuWindowId(), COPYWIN_MAP);
    }
}

static u32 HealRowCenter(void)
{
    return StartMenuTop() + sStartMenuCursorPos * StartMenuSpacing() + StartMenuSpacing() / 2;
}

static void AnimateHealArrow(void)
{
    static const u8 offsets[] = {0, 1, 2, 3, 4, 4, 3, 2, 1, 0};
    u32 center = HealRowCenter(), y = (center & 7) + 8;
    u8 frame = (gMain.vblankCounter1 / 4) % ARRAY_COUNT(offsets);
    u32 x = 6 - offsets[frame];
    if (sHealWindow == WINDOW_NONE)
    {
        sHealWindow = AddWindowParameterized(0, 16, center / 8 - 1, 2, 3, 14, 0xF8);
        if (sHealWindow == WINDOW_NONE)
            return;
        PutWindowTilemap(sHealWindow);
        sHealPhase = 0xFF;
    }
    else if (sHealPhase == offsets[frame])
        return;
    // Keep an ink outline on pale sand and a bright mint edge on dark
    // routes. Refresh the tiny arrow alone when it moves one pixel.
    FillWindowPixelBuffer(sHealWindow, PIXEL_FILL(0));
    for (u32 i = 0; i < 11; ++i)
    {
        u32 dx = i < 5 ? 5 - i : i - 5;
        FillWindowPixelRect(sHealWindow, PIXEL_FILL(1), x + dx, y + i - 5, 5, 1);
        if (i && i < 10)
            FillWindowPixelRect(sHealWindow, PIXEL_FILL(11), x + dx + 1, y + i - 5, 3, 1);
    }
    CopyWindowToVram(sHealWindow, sHealPhase == 0xFF ? COPYWIN_FULL : COPYWIN_GFX);
    sHealPhase = offsets[frame];
}

static void DrawHealChoices(void)
{
    // Match the Start panel's palette and user-configured corner style.
    // The mini card is hidden while we borrow its BG tiles. The game
    // keeps the original row selected behind this narrower panel.
    u8 id = sHealWindow;
    memset(gWindows[id].tileData, 0, 384 * 10);
    StartFrame(id, 2, 0, 80);
    for (u32 i = 0; i < ARRAY_COUNT(sHealChoices); ++i)
    {
        u32 y = 6 + 17 * i;
        bool32 active = sHealChoice == i + QUICK_HEAL_TEAM_ALL;
        if (active)
        {
            StartBox(id, 6, y, 84, 17, 3, 10);
            StartBox(id, 7, y + 1, 82, 15, 2, 8);
            for (u32 j = 0; j < 5; ++j)
                StartFill(id, 11, 10, y + 6 + j, 1 + min(j, 4 - j), 1);
        }
        AddTextPrinterParameterized3(id, FONT_SHORT, 16, y + 1, sStartInfoColors,
                                     TEXT_SKIP_DRAW, sHealChoices[i]);
    }
    PutWindowTilemap(id);
    CopyWindowToVram(id, COPYWIN_FULL);
}

static u8 NextHealChoice(u8 mode, bool32 down)
{
    if (down)
        return mode == QUICK_HEAL_MON_PP ? QUICK_HEAL_TEAM_ALL : mode + 1;
    return mode == QUICK_HEAL_TEAM_ALL ? QUICK_HEAL_MON_PP : mode - 1;
}

#if TESTING
bool32 QuickHealTestMenu(void)
{
    for (u8 i = 0; i < ARRAY_COUNT(sHealChoices); ++i)
        if (GetStringWidth(FONT_SHORT, sHealChoices[i], 0) > 72)
            return FALSE;
    return NextHealChoice(QUICK_HEAL_TEAM_ALL, FALSE) == QUICK_HEAL_MON_PP
        && NextHealChoice(QUICK_HEAL_MON_PP, TRUE) == QUICK_HEAL_TEAM_ALL
        && NextHealChoice(QUICK_HEAL_TEAM_HP, TRUE) == QUICK_HEAL_TEAM_PP
        && NextHealChoice(QUICK_HEAL_TEAM_HP, FALSE) == QUICK_HEAL_TEAM_ALL;
}
#endif

// Return TRUE only when the submenu consumed the key. A must travel
// through the usual fanfare wait and party fade exactly once. Right or
// B dismisses only this panel and restores the run information card.
static bool32 HandleHealChoices(void)
{
    if (sBufferedAButton)
        return FALSE;
    if (sHealChoice)
    {
        if (JOY_NEW(B_BUTTON | DPAD_RIGHT | START_BUTTON))
        {
            PlaySE(SE_SELECT);
            RemoveHealWindow();
            sHealChoice = 0;
            ShowExtraStartMenuWindows();
            CopyWindowToVram(GetStartMenuWindowId(), COPYWIN_MAP);
        }
        // Kleen: with L=A a shoulder press also generates A. Do not
        // dispatch that to the parent menu and jump four rows behind
        // the panel. Keep the same choice until an actual confirmation.
        else if (JOY_NEW(A_BUTTON))
            return JOY_NEW(L_BUTTON | R_BUTTON) != 0;
        else if (JOY_REPEAT(DPAD_UP | DPAD_DOWN))
        {
            PlaySE(SE_SELECT);
            sHealChoice = NextHealChoice(sHealChoice, JOY_REPEAT(DPAD_DOWN));
            DrawHealChoices();
        }
        return TRUE;
    }
    if (sCurrentStartMenuActions[sStartMenuCursorPos] != MENU_ACTION_QUICK_HEAL)
        return FALSE;
    if (JOY_NEW(DPAD_LEFT) && !JOY_NEW(A_BUTTON | B_BUTTON | START_BUTTON))
    {
        u32 top = min(10, (HealRowCenter() - 8) / 8);
        RemoveHealWindow();
        RemoveExtraStartMenuWindows();
        sHealWindow = AddWindowParameterized(0, 6, top, 12, 10, 14, 0x240);
        if (sHealWindow == WINDOW_NONE)
        {
            // An exhausted window pool must never disable normal healing.
            ShowExtraStartMenuWindows();
            CopyWindowToVram(GetStartMenuWindowId(), COPYWIN_MAP);
            PlaySE(SE_FAILURE);
            return TRUE;
        }
        sHealChoice = QUICK_HEAL_TEAM_ALL;
        PlaySE(SE_SELECT);
        DrawHealChoices();
        return TRUE;
    }
    if (JOY_NEW(DPAD_UP | DPAD_DOWN | L_BUTTON | R_BUTTON | A_BUTTON | B_BUTTON | START_BUTTON))
        RemoveHealWindow();
    else
        AnimateHealArrow();
    return FALSE;
}

static void CB2_OpenSelectedHeal(void)
{
    // Read the selection once before a new party screen takes ownership.
    // Reopening Start never repeats the previous whole-team action.
    u8 mode = sHealChoice;
    sHealChoice = 0;
    OpenQuickHealParty(mode);
}

static void CloseStartPanel(bool8 copy)
{
    u8 id = GetStartMenuWindowId();
    if (id == WINDOW_NONE)
        return;
    RemoveHealWindow();
    RemoveExtraStartMenuWindows();
    StartMenuGlassOff(TRUE);
    ClearWindowTilemap(id);
    if (copy)
        CopyWindowToVram(id, COPYWIN_MAP);
    RemoveStartMenuWindow();
}

static bool32 PrintStartMenuActions(s8 *pIndex, u32 count)
{
    while (count-- && *pIndex < sNumStartMenuActions)
    {
        StartMenuDrawRow(*pIndex);
        ++*pIndex;
    }
    return *pIndex == sNumStartMenuActions;
}

static bool32 InitStartMenuStep(void)
{
    s8 state = sInitStartMenuData[0];

    switch (state)
    {
    case 0:
        sInitStartMenuData[0]++;
        break;
    case 1:
        BuildStartMenuActions();
        sInitStartMenuData[0]++;
        break;
    case 2:
        LoadMessageBoxAndBorderGfx();
        // The large panel gets first claim on the heap. No write can use
        // WINDOW_NONE, even when a scripted field effect occupies the last slot.
        sRogueRunWindowId = WINDOW_NONE;
        sHealWindow = WINDOW_NONE;
        sHealChoice = 0;
        if (AddStartMenuWindow(sNumStartMenuActions) == WINDOW_NONE)
            return TRUE;
        sStartMenuCursorPos = min(sStartMenuCursorPos, sNumStartMenuActions - 1);
        StartMenuDrawPanel(GetStartMenuWindowId());
        sInitStartMenuData[1] = 0;
        sInitStartMenuData[0]++;
        break;
    case 3:
        ShowExtraStartMenuWindows();
        sInitStartMenuData[0]++;
        break;
    case 4:
        if (PrintStartMenuActions(&sInitStartMenuData[1], 2))
            sInitStartMenuData[0]++;
        break;
    case 5:
        StartMenuGlassOn();
        PutWindowTilemap(GetStartMenuWindowId());
        CopyWindowToVram(GetStartMenuWindowId(), COPYWIN_FULL);
        return TRUE;
    }

    return FALSE;
}

static void InitStartMenu(void)
{
    sInitStartMenuData[0] = 0;
    sInitStartMenuData[1] = 0;
    while (!InitStartMenuStep())
        ;
}

static void StartMenuTask(u8 taskId)
{
    if (InitStartMenuStep() == TRUE)
        SwitchTaskToFollowupFunc(taskId);
}

static void CreateStartMenuTask(TaskFunc followupFunc)
{
    u8 taskId;

    sInitStartMenuData[0] = 0;
    sInitStartMenuData[1] = 0;
    taskId = CreateTask(StartMenuTask, 0x50);
    SetTaskFuncWithFollowupFunc(taskId, StartMenuTask, followupFunc);
}

static bool8 FieldCB_ReturnToFieldStartMenu(void)
{
#if DEBUG_OVERWORLD_MENU  /* DEBUG_MENU_ACCESS */
    // A full-screen tool also reloads the field. Rebuild the grid directly
    // before allocating any Start windows, so no old menu flashes through.
    if (Debug_TryResumeGrid())
        return TRUE;
#endif
    if (InitStartMenuStep() == FALSE)
    {
        return FALSE;
    }

    ReturnToFieldOpenStartMenu();
    StartMenuResumeGlass();
    return TRUE;
}

void ShowReturnToFieldStartMenu(void)
{
    sInitStartMenuData[0] = 0;
    sInitStartMenuData[1] = 0;
    gFieldCallback2 = FieldCB_ReturnToFieldStartMenu;
}

void Task_ShowStartMenu(u8 taskId)
{
    struct Task *task = &gTasks[taskId];

    switch(task->data[0])
    {
    case 0:
        StartMenuResumeGlass();
        if (InUnionRoom() == TRUE)
            SetUsingUnionRoomStartMenu();

        gMenuCallback = HandleStartMenuInput;
        task->data[0]++;
        break;
    case 1:
        if (gMenuCallback() == TRUE)
            DestroyTask(taskId);
        break;
    }
}

void ShowStartMenu(void)
{
    if (!IsOverworldLinkActive())
    {
        FreezeObjectEvents();
        PlayerFreeze();
        StopPlayerAvatar();
    }
    CreateStartMenuTask(Task_ShowStartMenu);
    LockPlayerFieldControls();
}

static bool8 HandleStartMenuInput(void)
{
    if (GetStartMenuWindowId() == WINDOW_NONE)
    {
        sBufferedAButton = FALSE;
        ScriptUnfreezeObjectEvents();
        UnlockPlayerFieldControls();
        return TRUE;
    }
    if (HandleHealChoices())
        return FALSE;

    if (JOY_NEW(DPAD_UP) && !sBufferedAButton)
    {
        PlaySE(SE_SELECT);
        StartMenuMove(-1);
    }

    if (JOY_NEW(DPAD_DOWN) && !sBufferedAButton)
    {
        PlaySE(SE_SELECT);
        StartMenuMove(1);
    }

    if (JOY_NEW(L_BUTTON) && !sBufferedAButton)
    {
        PlaySE(SE_SELECT);
        StartMenuMove(-4);
    }

    if (JOY_NEW(R_BUTTON) && !sBufferedAButton)
    {
        PlaySE(SE_SELECT);
        StartMenuMove(4);
    }

    // When L means A, a four-row shortcut also generates a synthetic A.
    // Leave the cursor on the new row rather than opening it immediately.
    if ((JOY_NEW(A_BUTTON) && !JOY_NEW(L_BUTTON | R_BUTTON)) || sBufferedAButton)
    {
        // RogueNote: Audio music bug, wait for fanfare music to stop
        // If we don't do this music can cutout and cause soft-locks on warps
        if(!WaitFanfare(FALSE))
        {
            sBufferedAButton = TRUE;
            return FALSE;
        }

        sBufferedAButton = FALSE;

        if (sStartMenuItems[sCurrentStartMenuActions[sStartMenuCursorPos]].func.u8_void == StartMenuPokemonCallback
            && GetMonData(&gPlayerParty[0], MON_DATA_SPECIES, NULL) == SPECIES_NONE)  /* MON_DATA_ACCESS START_MENU_ICONS */
        {
            PlaySE(SE_FAILURE);
        }
        else
        {
            PlaySE(SE_SELECT);

            gMenuCallback = sStartMenuItems[sCurrentStartMenuActions[sStartMenuCursorPos]].func.u8_void;

            if (gMenuCallback != StartMenuSaveCallback
                && gMenuCallback != StartMenuExitCallback
                && gMenuCallback != StartMenuDebugCallback
                && gMenuCallback != StartMenuUniquePCCallback  /* UNIQUE_PC_MENU */
                && gMenuCallback != StartMenuSafariZoneRetireCallback
                && gMenuCallback != StartMenuBattlePyramidRetireCallback
                && gMenuCallback != StartMenuQuickSaveCallback)
            {
            FadeScreen(FADE_TO_BLACK, 0);
            }
        }

        return FALSE;
    }

#ifdef ROGUE_DEBUG
    if (JOY_NEW(L_BUTTON) || JOY_NEW(R_BUTTON))
    {
        PlaySE(SE_SELECT);
        RemoveExtraStartMenuWindows();
        ShowExtraStartMenuWindows();
        CopyWindowToVram(GetStartMenuWindowId(), COPYWIN_MAP);
    }
#endif

    if (JOY_NEW(START_BUTTON | B_BUTTON))
    {
        sBufferedAButton = FALSE;

        RemoveExtraStartMenuWindows();
        HideStartMenu();
        return TRUE;
    }

    return FALSE;
}

static bool8 StartMenuPokedexCallback(void)
{
    if (!gPaletteFade.active)
    {
        IncrementGameStat(GAME_STAT_CHECKED_POKEDEX);
        PlayRainStoppingSoundEffect();
        RemoveExtraStartMenuWindows();
        StartMenuGlassOff(FALSE);
        CleanupOverworldWindowsAndTilemaps();

        Rogue_ShowPokedexFromMenu();
        //SetMainCallback2(CB2_OpenPokedex);

        return TRUE;
    }

    return FALSE;
}

static bool8 StartMenuPokemonCallback(void)
{
    if (!gPaletteFade.active)
    {
        if(GetMonData(&gPlayerParty[0], MON_DATA_SPECIES, NULL) == SPECIES_NONE)  /* MON_DATA_ACCESS */
        {
            PlaySE(SE_FAILURE);
            return FALSE;
        }
        else
        {
            PlayRainStoppingSoundEffect();
            RemoveExtraStartMenuWindows();
            StartMenuGlassOff(FALSE);
            CleanupOverworldWindowsAndTilemaps();
            // The field windows have already been released by Cleanup.
            sHealWindow = WINDOW_NONE;
            // Both paths share the fade and return to the same Start row.
            SetMainCallback2(sCurrentStartMenuActions[sStartMenuCursorPos] == MENU_ACTION_QUICK_HEAL
                ? (sHealChoice ? CB2_OpenSelectedHeal : CB2_OpenQuickHealPartyMenu) : CB2_PartyMenuFromStartMenu);
            return TRUE;
        }
    }

    return FALSE;
}

static bool8 StartMenuQuestsCallback(void)
{
    if (!gPaletteFade.active)
    {
        PlayRainStoppingSoundEffect();
        RemoveExtraStartMenuWindows();
        StartMenuGlassOff(FALSE);
        CleanupOverworldWindowsAndTilemaps();
        //SetMainCallback2(CB2_PartyMenuFromStartMenu); // Display party menu

        Rogue_OpenQuestMenu(CB2_ReturnToFieldWithOpenMenu, TRUE);
        return TRUE;
    }

    return FALSE;
}

extern const u8 Rogue_Interior_BillsLab_ConsultFromMenu[];  /* UNIQUE_PC_MENU */

static bool8 StartMenuUniquePCCallback(void)  /* UNIQUE_PC_MENU */
{
    // This is a field script. Close both Start windows before the tracker
    // reuses their tiles, and keep the field visible throughout.
    RemoveExtraStartMenuWindows();
    HideStartMenu();
    ScriptContext_SetupScript(Rogue_Interior_BillsLab_ConsultFromMenu);
    return TRUE;
}

extern const u8 Rogue_Area_Home_DecorateFromMenu[];

static bool8 StartMenuDecorateCallback(void)
{
    RemoveExtraStartMenuWindows();
    HideStartMenu();

    ScriptContext_SetupScript(Rogue_Area_Home_DecorateFromMenu);

    return TRUE;
}

static bool8 StartMenuBagCallback(void)
{
    if (!gPaletteFade.active)
    {
        PlayRainStoppingSoundEffect();
        RemoveExtraStartMenuWindows();
        StartMenuGlassOff(FALSE);
        CleanupOverworldWindowsAndTilemaps();
        SetMainCallback2(CB2_BagMenuFromStartMenu); // Display bag menu

        return TRUE;
    }

    return FALSE;
}

static bool8 StartMenuPokeNavCallback(void)
{
    if (!gPaletteFade.active)
    {
        PlayRainStoppingSoundEffect();
        RemoveExtraStartMenuWindows();
        StartMenuGlassOff(FALSE);
        CleanupOverworldWindowsAndTilemaps();
        SetMainCallback2(CB2_InitPokeNav);  // Display PokeNav

        return TRUE;
    }

    return FALSE;
}

static bool8 StartMenuPlayerNameCallback(void)
{
    if (!gPaletteFade.active)
    {
        PlayRainStoppingSoundEffect();
        RemoveExtraStartMenuWindows();
        StartMenuGlassOff(FALSE);
        CleanupOverworldWindowsAndTilemaps();

        if (IsOverworldLinkActive() || InUnionRoom())
            ShowPlayerTrainerCard(CB2_ReturnToFieldWithOpenMenu); // Display trainer card
        else if (FlagGet(FLAG_SYS_FRONTIER_PASS))
            ShowFrontierPass(CB2_ReturnToFieldWithOpenMenu); // Display frontier pass
        else
            ShowPlayerTrainerCard(CB2_ReturnToFieldWithOpenMenu); // Display trainer card

        return TRUE;
    }

    return FALSE;
}

static bool8 StartMenuSaveCallback(void)
{
    if (InBattlePyramid())
        RemoveExtraStartMenuWindows();

    gMenuCallback = SaveStartCallback; // Display save menu

    return FALSE;
}


static bool8 StartMenuOptionCallback(void)
{
    if (!gPaletteFade.active)
    {
        PlayRainStoppingSoundEffect();
        RemoveExtraStartMenuWindows();
        StartMenuGlassOff(FALSE);
        CleanupOverworldWindowsAndTilemaps();
        SetMainCallback2(CB2_InitOptionMenu); // Display option menu
        gMain.savedCallback = CB2_ReturnToFieldWithOpenMenu;

        return TRUE;
    }

    return FALSE;
}

static bool8 StartMenuExitCallback(void)
{
    RemoveExtraStartMenuWindows();
    HideStartMenu(); // Hide start menu

    return TRUE;
}

extern const u8 Rogue_RetireFromRun[];
extern const u8 Rogue_QuickSaveRun[];

static bool8 StartMenuSafariZoneRetireCallback(void)
{
    RemoveExtraStartMenuWindows();
    HideStartMenu();

    if(Rogue_IsRunActive())
    {
        ScriptContext_SetupScript(Rogue_RetireFromRun);
    }
    else
    {
        SafariZoneRetirePrompt();
    }

    return TRUE;
}

static bool8 StartMenuQuickSaveCallback(void)
{
    RemoveExtraStartMenuWindows();
    HideStartMenu();

    gRogueRun.isQuickSaveValid = TRUE;
    ScriptContext_SetupScript(Rogue_QuickSaveRun);

    return TRUE;
}


static bool8 StartMenuDebugCallback(void)
{
    RemoveExtraStartMenuWindows();
    HideStartMenuDebug(); // Hide start menu without enabling movement

#if DEBUG_OVERWORLD_MENU == TRUE
    FreezeObjectEvents();
    Debug_ShowFromStart();  /* DEBUG_MENU_ACCESS */
#endif

return TRUE;
}

static void HideStartMenuDebug(void)
{
    PlaySE(SE_SELECT);
    CloseStartPanel(TRUE);
}

static bool8 StartMenuLinkModePlayerNameCallback(void)
{
    if (!gPaletteFade.active)
    {
        PlayRainStoppingSoundEffect();
        StartMenuGlassOff(FALSE);
        CleanupOverworldWindowsAndTilemaps();
        ShowTrainerCardInLink(gLocalLinkPlayerId, CB2_ReturnToFieldWithOpenMenu);

        return TRUE;
    }

    return FALSE;
}

static bool8 StartMenuBattlePyramidRetireCallback(void)
{
    gMenuCallback = BattlePyramidRetireStartCallback; // Confirm retire

    return FALSE;
}

// Functionally unused
void ShowBattlePyramidStartMenu(void)
{
    ClearDialogWindowAndFrameToTransparent(0, FALSE);
    ScriptUnfreezeObjectEvents();
    CreateStartMenuTask(Task_ShowStartMenu);
    LockPlayerFieldControls();
}

static bool8 StartMenuBattlePyramidBagCallback(void)
{
    if (!gPaletteFade.active)
    {
        PlayRainStoppingSoundEffect();
        RemoveExtraStartMenuWindows();
        StartMenuGlassOff(FALSE);
        CleanupOverworldWindowsAndTilemaps();
        SetMainCallback2(CB2_PyramidBagMenuFromStartMenu);

        return TRUE;
    }

    return FALSE;
}

static bool8 SaveStartCallback(void)
{
    InitSave();
    gMenuCallback = SaveCallback;

    return FALSE;
}

static bool8 SaveCallback(void)
{
    switch (RunSaveCallback())
    {
    case SAVE_IN_PROGRESS:
        return FALSE;
    case SAVE_CANCELED: // Back to start menu
        ClearDialogWindowAndFrameToTransparent(0, FALSE);
        InitStartMenu();
        gMenuCallback = HandleStartMenuInput;
        return FALSE;
    case SAVE_SUCCESS:
    case SAVE_ERROR:    // Close start menu
        ClearDialogWindowAndFrameToTransparent(0, TRUE);
        ScriptUnfreezeObjectEvents();
        UnlockPlayerFieldControls();
        SoftResetInBattlePyramid();
        return TRUE;
    }

    return FALSE;
}

static bool8 BattlePyramidRetireStartCallback(void)
{
    InitBattlePyramidRetire();
    gMenuCallback = BattlePyramidRetireCallback;

    return FALSE;
}

static bool8 BattlePyramidRetireReturnCallback(void)
{
    InitStartMenu();
    gMenuCallback = HandleStartMenuInput;

    return FALSE;
}

static bool8 BattlePyramidRetireCallback(void)
{
    switch (RunSaveCallback())
    {
    case SAVE_SUCCESS: // No (Stay in battle pyramid)
        RemoveExtraStartMenuWindows();
        gMenuCallback = BattlePyramidRetireReturnCallback;
        return FALSE;
    case SAVE_IN_PROGRESS:
        return FALSE;
    case SAVE_CANCELED: // Yes (Retire from battle pyramid)
        ClearDialogWindowAndFrameToTransparent(0, TRUE);
        ScriptUnfreezeObjectEvents();
        UnlockPlayerFieldControls();
        return TRUE;
    }

    return FALSE;
}

static void InitSave(void)
{
    SaveMapView();
    sSaveDialogCallback = SaveConfirmSaveCallback;
    sSavingComplete = FALSE;
}

static void InitForceSave(void)
{
    SaveMapView();
    sSaveDialogCallback = SaveForceSaveCallback;
    sSavingComplete = FALSE;
}

static u8 RunSaveCallback(void)
{
    // True if text is still printing
    if (RunTextPrintersAndIsPrinter0Active() == TRUE)
    {
        return SAVE_IN_PROGRESS;
    }

    sSavingComplete = FALSE;
    return sSaveDialogCallback();
}

void SaveGame(void)
{
    InitSave();
    CreateTask(SaveGameTask, 0x50);
}

void ForceSaveGame(void)
{
    InitForceSave();
    CreateTask(SaveGameTask, 0x50);
}

static void ShowSaveMessage(const u8 *message, u8 (*saveCallback)(void))
{
    StringExpandPlaceholders(gStringVar4, message);
    LoadMessageBoxAndFrameGfx(0, TRUE);
    AddTextPrinterForMessage_2(TRUE);
    sSavingComplete = TRUE;
    sSaveDialogCallback = saveCallback;
}

static void SaveGameTask(u8 taskId)
{
    u8 status = RunSaveCallback();

    switch (status)
    {
    case SAVE_CANCELED:
    case SAVE_ERROR:
        gSpecialVar_Result = 0;
        break;
    case SAVE_SUCCESS:
        gSpecialVar_Result = status;
        break;
    case SAVE_IN_PROGRESS:
        return;
    }

    DestroyTask(taskId);
    ScriptContext_Enable();
}

static void HideSaveMessageWindow(void)
{
    ClearDialogWindowAndFrame(0, TRUE);
}

static void HideSaveInfoWindow(void)
{
    RemoveSaveInfoWindow();
}

static void SaveStartTimer(void)
{
    sSaveDialogTimer = 60;
}

static bool8 SaveSuccesTimer(void)
{
    sSaveDialogTimer--;

    if (JOY_HELD(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        return TRUE;
    }
    if (sSaveDialogTimer == 0)
    {
        return TRUE;
    }

    return FALSE;
}

static bool8 SaveErrorTimer(void)
{
    if (sSaveDialogTimer != 0)
    {
        sSaveDialogTimer--;
    }
    else if (JOY_HELD(A_BUTTON))
    {
        return TRUE;
    }

    return FALSE;
}

static u8 SaveConfirmSaveCallback(void)
{
    CloseStartPanel(FALSE);
    ShowSaveInfoWindow();

    if (InBattlePyramid())
    {
        ShowSaveMessage(gText_BattlePyramidConfirmRest, SaveYesNoCallback);
    }
    else
    {
        ShowSaveMessage(gText_ConfirmSave, SaveYesNoCallback);
    }

    return SAVE_IN_PROGRESS;
}

static u8 SaveForceSaveCallback(void)
{
    CloseStartPanel(FALSE);
    ShowSaveInfoWindow();
    sSaveDialogCallback = SaveSavingMessageCallback;
    return SAVE_IN_PROGRESS;
}

static u8 SaveYesNoCallback(void)
{
    DisplayYesNoMenuDefaultYes(); // Show Yes/No menu
    sSaveDialogCallback = SaveConfirmInputCallback;
    return SAVE_IN_PROGRESS;
}

static u8 SaveConfirmInputCallback(void)
{
    switch (Menu_ProcessInputNoWrapClearOnChoose())
    {
    case 0: // Yes
        switch (gSaveFileStatus)
        {
        case SAVE_STATUS_EMPTY:
        case SAVE_STATUS_CORRUPT:
            if (gDifferentSaveFile == FALSE)
            {
                sSaveDialogCallback = SaveFileExistsCallback;
                return SAVE_IN_PROGRESS;
            }

            sSaveDialogCallback = SaveSavingMessageCallback;
            return SAVE_IN_PROGRESS;
        default:
            sSaveDialogCallback = SaveFileExistsCallback;
            return SAVE_IN_PROGRESS;
        }
    case MENU_B_PRESSED:
    case 1: // No
        HideSaveInfoWindow();
        HideSaveMessageWindow();
        return SAVE_CANCELED;
    }

    return SAVE_IN_PROGRESS;
}

// A different save file exists
static u8 SaveFileExistsCallback(void)
{
    if (gDifferentSaveFile == TRUE)
    {
        ShowSaveMessage(gText_DifferentSaveFile, SaveConfirmOverwriteDefaultNoCallback);
    }
    else
    {
        ShowSaveMessage(gText_AlreadySavedFile, SaveConfirmOverwriteCallback);
    }

    return SAVE_IN_PROGRESS;
}

static u8 SaveConfirmOverwriteDefaultNoCallback(void)
{
    DisplayYesNoMenuWithDefault(1); // Show Yes/No menu (No selected as default)
    sSaveDialogCallback = SaveOverwriteInputCallback;
    return SAVE_IN_PROGRESS;
}

static u8 SaveConfirmOverwriteCallback(void)
{
    DisplayYesNoMenuDefaultYes(); // Show Yes/No menu
    sSaveDialogCallback = SaveOverwriteInputCallback;
    return SAVE_IN_PROGRESS;
}

static u8 SaveOverwriteInputCallback(void)
{
    switch (Menu_ProcessInputNoWrapClearOnChoose())
    {
    case 0: // Yes
        sSaveDialogCallback = SaveSavingMessageCallback;
        return SAVE_IN_PROGRESS;
    case MENU_B_PRESSED:
    case 1: // No
        HideSaveInfoWindow();
        HideSaveMessageWindow();
        return SAVE_CANCELED;
    }

    return SAVE_IN_PROGRESS;
}

static u8 SaveSavingMessageCallback(void)
{
    ShowSaveMessage(gText_SavingDontTurnOff, SaveDoSaveCallback);
    return SAVE_IN_PROGRESS;
}

static u8 SaveDoSaveCallback(void)
{
    u8 saveStatus;

    IncrementGameStat(GAME_STAT_SAVED_GAME);
    PausePyramidChallenge();

    if (gDifferentSaveFile == TRUE)
    {
        saveStatus = TrySavingData(SAVE_OVERWRITE_DIFFERENT_FILE);
        gDifferentSaveFile = FALSE;
    }
    else
    {
        saveStatus = TrySavingData(SAVE_NORMAL);
    }

    if (saveStatus == SAVE_STATUS_OK)
        ShowSaveMessage(gText_PlayerSavedGame, SaveSuccessCallback);
    else
        ShowSaveMessage(gText_SaveError, SaveErrorCallback);

    SaveStartTimer();
    return SAVE_IN_PROGRESS;
}

static u8 SaveSuccessCallback(void)
{
    if (!IsTextPrinterActive(0))
    {
        PlaySE(SE_SAVE);
        sSaveDialogCallback = SaveReturnSuccessCallback;
    }

    return SAVE_IN_PROGRESS;
}

static u8 SaveReturnSuccessCallback(void)
{
    if (!IsSEPlaying() && SaveSuccesTimer())
    {
        HideSaveInfoWindow();
        return SAVE_SUCCESS;
    }
    else
    {
        return SAVE_IN_PROGRESS;
    }
}

static u8 SaveErrorCallback(void)
{
    if (!IsTextPrinterActive(0))
    {
        PlaySE(SE_BOO);
        sSaveDialogCallback = SaveReturnErrorCallback;
    }

    return SAVE_IN_PROGRESS;
}

static u8 SaveReturnErrorCallback(void)
{
    if (!SaveErrorTimer())
    {
        return SAVE_IN_PROGRESS;
    }
    else
    {
        HideSaveInfoWindow();
        return SAVE_ERROR;
    }
}

static void InitBattlePyramidRetire(void)
{
    sSaveDialogCallback = BattlePyramidConfirmRetireCallback;
    sSavingComplete = FALSE;
}

static u8 BattlePyramidConfirmRetireCallback(void)
{
    CloseStartPanel(FALSE);
    ShowSaveMessage(gText_BattlePyramidConfirmRetire, BattlePyramidRetireYesNoCallback);

    return SAVE_IN_PROGRESS;
}

static u8 BattlePyramidRetireYesNoCallback(void)
{
    DisplayYesNoMenuWithDefault(1); // Show Yes/No menu (No selected as default)
    sSaveDialogCallback = BattlePyramidRetireInputCallback;

    return SAVE_IN_PROGRESS;
}

static u8 BattlePyramidRetireInputCallback(void)
{
    switch (Menu_ProcessInputNoWrapClearOnChoose())
    {
    case 0: // Yes
        return SAVE_CANCELED;
    case MENU_B_PRESSED:
    case 1: // No
        HideSaveMessageWindow();
        return SAVE_SUCCESS;
    }

    return SAVE_IN_PROGRESS;
}

static void VBlankCB_LinkBattleSave(void)
{
    TransferPlttBuffer();
}

static bool32 InitSaveWindowAfterLinkBattle(u8 *state)
{
    switch (*state)
    {
    case 0:
        SetGpuReg(REG_OFFSET_DISPCNT, DISPCNT_MODE_0);
        SetVBlankCallback(NULL);
        ScanlineEffect_Stop();
        DmaClear16(3, PLTT, PLTT_SIZE);
        DmaFillLarge16(3, 0, (void *)VRAM, VRAM_SIZE, 0x1000);
        break;
    case 1:
        ResetSpriteData();
        ResetTasks();
        ResetPaletteFade();
        ScanlineEffect_Clear();
        break;
    case 2:
        ResetBgsAndClearDma3BusyFlags(0);
        InitBgsFromTemplates(0, sBgTemplates_LinkBattleSave, ARRAY_COUNT(sBgTemplates_LinkBattleSave));
        InitWindows(sWindowTemplates_LinkBattleSave);
        LoadUserWindowBorderGfx_(0, 8, BG_PLTT_ID(14));
        Menu_LoadStdPalAt(BG_PLTT_ID(15));
        break;
    case 3:
        ShowBg(0);
        BlendPalettes(PALETTES_ALL, 16, RGB_BLACK);
        SetVBlankCallback(VBlankCB_LinkBattleSave);
        EnableInterrupts(1);
        break;
    case 4:
        return TRUE;
    }

    (*state)++;
    return FALSE;
}

void CB2_SetUpSaveAfterLinkBattle(void)
{
    if (InitSaveWindowAfterLinkBattle(&gMain.state))
    {
        CreateTask(Task_SaveAfterLinkBattle, 0x50);
        SetMainCallback2(CB2_SaveAfterLinkBattle);
    }
}

static void CB2_SaveAfterLinkBattle(void)
{
    RunTasks();
    UpdatePaletteFade();
}

static void Task_SaveAfterLinkBattle(u8 taskId)
{
    s16 *state = gTasks[taskId].data;

    if (!gPaletteFade.active)
    {
        switch (*state)
        {
        case 0:
            FillWindowPixelBuffer(0, PIXEL_FILL(1));
            AddTextPrinterParameterized2(0,
                                        FONT_NORMAL,
                                        gText_SavingDontTurnOffPower,
                                        TEXT_SKIP_DRAW,
                                        NULL,
                                        TEXT_COLOR_DARK_GRAY,
                                        TEXT_COLOR_WHITE,
                                        TEXT_COLOR_LIGHT_GRAY);
            DrawTextBorderOuter(0, 8, 14);
            PutWindowTilemap(0);
            CopyWindowToVram(0, COPYWIN_FULL);
            BeginNormalPaletteFade(PALETTES_ALL, 0, 16, 0, RGB_BLACK);

            if (gWirelessCommType != 0 && InUnionRoom())
            {
                if (Link_AnyPartnersPlayingFRLG_JP())
                {
                    *state = 1;
                }
                else
                {
                    *state = 5;
                }
            }
            else
            {
                gSoftResetDisabled = TRUE;
                *state = 1;
            }
            break;
        case 1:
            SetContinueGameWarpStatusToDynamicWarp();
            BeginIncrementalSave();  /* FLASH_RECOVERY */
            *state = 2;
            break;
        case 2:
            if (ContinueIncrementalSave())
            {
                ClearContinueGameWarpStatus2();
                *state = 3;
                gSoftResetDisabled = FALSE;
            }
            break;
        case 3:
            BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
            *state = 4;
            break;
        case 4:
            FreeAllWindowBuffers();
            SetMainCallback2(gMain.savedCallback);
            DestroyTask(taskId);
            break;
        case 5:
            CreateTask(Task_LinkFullSave, 5);
            *state = 6;
            break;
        case 6:
            if (!FuncIsActiveTask(Task_LinkFullSave))
            {
                *state = 3;
            }
            break;
        }
    }
}

static void ShowSaveInfoWindow(void)
{
    struct WindowTemplate saveInfoWindow = sSaveInfoWindowTemplate;
    u8 color = 0;
    u32 xOffset;
    u32 yOffset;

    if (!FlagGet(FLAG_SYS_POKEDEX_GET))
    {
        saveInfoWindow.height -= 2;
    }

    sSaveInfoWindowId = AddWindow(&saveInfoWindow);
    DrawStdWindowFrame(sSaveInfoWindowId, FALSE);

    // Unique text colour for player?
    switch (RoguePlayer_GetTextVariantId() % 3)
    {
    case 0:
        color = TEXT_COLOR_RED;
        break;

    case 1:
        color = TEXT_COLOR_GREEN;
        break;

    case 2:
        color = TEXT_COLOR_BLUE;
        break;
    }

    // Print region name
    yOffset = 1;
    BufferSaveMenuText(SAVE_MENU_LOCATION, gStringVar4, TEXT_COLOR_BLUE);
    AddTextPrinterParameterized(sSaveInfoWindowId, FONT_NORMAL, gStringVar4, 0, yOffset, TEXT_SKIP_DRAW, NULL);

    // Print player name
    yOffset += 16;
    AddTextPrinterParameterized(sSaveInfoWindowId, FONT_NORMAL, gText_SavingPlayer, 0, yOffset, TEXT_SKIP_DRAW, NULL);
    BufferSaveMenuText(SAVE_MENU_NAME, gStringVar4, color);
    xOffset = GetStringRightAlignXOffset(FONT_NORMAL, gStringVar4, 0x70);
    PrintPlayerNameOnWindow(sSaveInfoWindowId, gStringVar4, xOffset, yOffset);

    // When in run print badge count, when in hub print pokedex
    //
    if(Rogue_IsRunActive())
    {
        // Print badge count
        yOffset += 16;
        AddTextPrinterParameterized(sSaveInfoWindowId, FONT_NORMAL, gText_SavingBadges, 0, yOffset, TEXT_SKIP_DRAW, NULL);
        BufferSaveMenuText(SAVE_MENU_BADGES, gStringVar4, color);
        xOffset = GetStringRightAlignXOffset(FONT_NORMAL, gStringVar4, 0x70);
        AddTextPrinterParameterized(sSaveInfoWindowId, FONT_NORMAL, gStringVar4, xOffset, yOffset, TEXT_SKIP_DRAW, NULL);
    }
    else
    {
        if (FlagGet(FLAG_SYS_POKEDEX_GET) == TRUE)
        {
            // Print pokedex count
            yOffset += 16;
            AddTextPrinterParameterized(sSaveInfoWindowId, FONT_NORMAL, gText_SavingPokedex, 0, yOffset, TEXT_SKIP_DRAW, NULL);
            BufferSaveMenuText(SAVE_MENU_CAUGHT, gStringVar4, color);
            xOffset = GetStringRightAlignXOffset(FONT_NORMAL, gStringVar4, 0x70);
            AddTextPrinterParameterized(sSaveInfoWindowId, FONT_NORMAL, gStringVar4, xOffset, yOffset, TEXT_SKIP_DRAW, NULL);
        }
    }
    
    // Print quest percentage
    yOffset += 16;
    AddTextPrinterParameterized(sSaveInfoWindowId, FONT_NORMAL, gText_SavingQuests, 0, yOffset, TEXT_SKIP_DRAW, NULL);
    BufferSaveMenuText(SAVE_MENU_QUESTS, gStringVar4, color);
    xOffset = GetStringRightAlignXOffset(FONT_NORMAL, gStringVar4, 0x70);
    AddTextPrinterParameterized(sSaveInfoWindowId, FONT_NORMAL, gStringVar4, xOffset, yOffset, TEXT_SKIP_DRAW, NULL);

    // Print play time
    yOffset += 16;
    AddTextPrinterParameterized(sSaveInfoWindowId, FONT_NORMAL, gText_SavingTime, 0, yOffset, TEXT_SKIP_DRAW, NULL);
    BufferSaveMenuText(SAVE_MENU_PLAY_TIME, gStringVar4, color);
    xOffset = GetStringRightAlignXOffset(FONT_NORMAL, gStringVar4, 0x70);
    AddTextPrinterParameterized(sSaveInfoWindowId, FONT_NORMAL, gStringVar4, xOffset, yOffset, TEXT_SKIP_DRAW, NULL);

    CopyWindowToVram(sSaveInfoWindowId, COPYWIN_GFX);
}

static void RemoveSaveInfoWindow(void)
{
    ClearStdWindowAndFrame(sSaveInfoWindowId, FALSE);
    RemoveWindow(sSaveInfoWindowId);
}

static void Task_WaitForBattleTowerLinkSave(u8 taskId)
{
    if (!FuncIsActiveTask(Task_LinkFullSave))
    {
        DestroyTask(taskId);
        ScriptContext_Enable();
    }
}

#define tInBattleTower data[2]

void SaveForBattleTowerLink(void)
{
    u8 taskId = CreateTask(Task_LinkFullSave, 5);
    gTasks[taskId].tInBattleTower = TRUE;
    gTasks[CreateTask(Task_WaitForBattleTowerLinkSave, 6)].data[1] = taskId;
}

#undef tInBattleTower

static void HideStartMenuWindow(void)
{
    CloseStartPanel(TRUE);
    ScriptUnfreezeObjectEvents();
    UnlockPlayerFieldControls();
}

void HideStartMenu(void)
{
    PlaySE(SE_SELECT);
    HideStartMenuWindow();
}

void AppendToList(u8 *list, u8 *pos, u8 newEntry)
{
    list[*pos] = newEntry;
    (*pos)++;
}
