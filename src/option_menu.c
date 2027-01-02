#include "global.h"
#include "battle_tweaks.h"
#include "innate_options.h"
#include "option_menu.h"
#include "rogue_controller.h"
#include "rogue_quest.h"
#include "overworld.h"
#include "constants/songs.h"
#include "main.h"
#include "menu.h"
#include "m4a.h"
#include "scanline_effect.h"
#include "palette.h"
#include "sprite.h"
#include "task.h"
#include "bg.h"
#include "gpu_regs.h"
#include "window.h"
#include "text.h"
#include "text_window.h"
#include "international_string_util.h"
#include "sound.h"
#include "strings.h"
#include "string_util.h"
#include "gba/m4a_internal.h"
#include "constants/rgb.h"

#define QUICK_JUMP_AMOUNT 4

// Task data
enum
{
    TD_MENUSELECTION,
    TD_SUBMENU,
    TD_PREVIOUS_MENUSELECTION,
    TD_CURSOR_X,
    TD_REPAIR_CONFIRM,
};

// Menu items
enum
{
    MENUITEM_MENU_GAME,
    MENUITEM_MENU_GRAPHICS,
    MENUITEM_MENU_UI,
    MENUITEM_MENU_AUDIO,
    MENUITEM_TEXTSPEED,
    MENUITEM_BATTLESCENE_WILD_BATTLES,
    MENUITEM_BATTLESCENE_TRAINER_BATTLES,
    MENUITEM_BATTLESCENE_KEY_BATTLES,
    MENUITEM_AUTORUN_TOGGLE,
    MENUITEM_NICKNAME_MODE,
    MENUITEM_TIME_OF_DAY,
    MENUITEM_SEASON,
    MENUITEM_WEATHER,
    MENUITEM_SOUND,
    MENUITEM_POPUP_SOUND,
    MENUITEM_SOUND_CHANNEL_BGM,
    MENUITEM_SOUND_CHANNEL_SE,
    MENUITEM_SOUND_CHANNEL_BATTLE_SE,
    MENUITEM_SOUND_LOW_HEALTH,
    MENUITEM_BUTTONMODE,
    MENUITEM_FRAMETYPE,
    MENUITEM_ALL_INNATES,  /* GLOBAL_INNATES DUAL_ABILITY_LOGIC */
    MENUITEM_ALWAYS_CATCH,  /* GUARANTEED_CATCH */
    MENUITEM_KEEP_FAINTED,  /* KEEP_FAINTED_RULES */
    MENUITEM_MENU_CHEATS,
    MENUITEM_MENU_GAMEPLAY,
    MENUITEM_ILLUSION_BOOST,
    MENUITEM_SPEED_BALL,
    MENUITEM_CANCEL,
    MENUITEM_ALL_GIMMICKS,
    MENUITEM_GIMMICK_SCOPE,
    MENUITEM_UNLIMITED_TERA_ORB,
    MENUITEM_FLEXIBLE_Z_CRYSTALS,
    MENUITEM_PLAY_WITH_INNATE,
    MENUITEM_ICE_CHARGE,
    MENUITEM_TURBOBLAZE_SUN,
    MENUITEM_TERAVOLT_TERRAIN,
    MENUITEM_RESTORE_UNLOCKS,
    MENUITEM_FREE_SAFARI_LEGENDS,
};

enum
{
    SUBMENUITEM_NONE,
    SUBMENUITEM_GAME,
    SUBMENUITEM_GRAPHICS,
    SUBMENUITEM_UI,
    SUBMENUITEM_AUDIO,
    SUBMENUITEM_CHEATS,
    SUBMENUITEM_GAMEPLAY,
    SUBMENUITEM_MINOR_TWEAKS,
    SUBMENUITEM_COUNT,
};

// Window Ids
enum
{
    WIN_TEXT_OPTION,
    WIN_OPTIONS
};

#define MAX_MENUITEM_COUNT 7
#define YPOS_SPACING      16
#define OPTION_LABEL_X    8
#define TWEAK_ROW_SPACING 12
#define MINOR_TWEAKS_X   104

extern const u8 gText_16Spaces[];
extern const u8 gText_32Spaces[];

// this file's functions
static void Task_OptionMenuFadeIn(u8 taskId);
static void Task_OptionMenuProcessInput(u8 taskId);
static void Task_OptionMenuSave(u8 taskId);
static void Task_OptionMenuFadeOut(u8 taskId);
static void DrawOptionSelection(u8 submenu, u8 selection, u8 cursorX);
static void DrawSubmenuTitle(u8 submenu);
static void DrawOptionMenuTexts(u8 submenu, u8 selection, u8 cursorX);
static void DrawBgWindowFrames(void);
static u8 GetMenuItemValue(u8 menuItem);
static bool8 SetMenuItemValue(u8 menuItem, u8 value);

static u8 TextSpeed_ProcessInput(u8 menuOffset, u8 selection);
static void TextSpeed_DrawChoices(u8 menuOffset, u8 selection);
static u8 BattleScene_ProcessInput(u8 menuOffset, u8 selection);
static void BattleScene_DrawChoices(u8 menuOffset, u8 selection);
static u8 InvertedToggle_ProcessInput(u8 menuOffset, u8 selection);
static void InvertedToggle_DrawChoices(u8 menuOffset, u8 selection);
static u8 AutoRun_ProcessInput(u8 menuOffset, u8 selection);
static void AutoRun_DrawChoices(u8 menuOffset, u8 selection);
static u8 NicknameMode_ProcessInput(u8 menuOffset, u8 selection);
static void NicknameMode_DrawChoices(u8 menuOffset, u8 selection);
static u8 Toggle_ProcessInput(u8 menuOffset, u8 selection);
static u8 GimmickScope_ProcessInput(u8 menuOffset, u8 selection);
static void GimmickScope_DrawChoices(u8 menuOffset, u8 selection);
static void TimeOfDaySeason_DrawChoices(u8 menuOffset, u8 selection);
static void OnOff_DrawChoices(u8 menuOffset, u8 selection);
static u8 Sound_ProcessInput(u8 menuOffset, u8 selection);
static void Sound_DrawChoices(u8 menuOffset, u8 selection);
static u8 SoundChannelBGM_ProcessInput(u8 menuOffset, u8 selection);
static void SoundChannelBGM_DrawChoices(u8 menuOffset, u8 selection);
static u8 SoundChannelSE_ProcessInput(u8 menuOffset, u8 selection);
static void SoundChannelSE_DrawChoices(u8 menuOffset, u8 selection);
static u8 SoundLowHealth_ProcessInput(u8 menuOffset, u8 selection);
static void SoundLowHealth_DrawChoices(u8 menuOffset, u8 selection);
static u8 ButtonMode_ProcessInput(u8 menuOffset, u8 selection);
static void ButtonMode_DrawChoices(u8 menuOffset, u8 selection);
static u8 FrameType_ProcessInput(u8 menuOffset, u8 selection);
static void FrameType_DrawChoices(u8 menuOffset, u8 selection);
static u8 Empty_ProcessInput(u8 menuOffset, u8 selection);
static void Empty_DrawChoices(u8 menuOffset, u8 selection);

EWRAM_DATA static bool8 sArrowPressed = FALSE;
EWRAM_DATA static u8 sRowSpacing = 0;

// note: this is only used in the Japanese release
static const u8 sEqualSignGfx[] = INCBIN_U8("graphics/interface/option_menu_equals_sign.4bpp");

static const u8 sText_HighlightOn[] = _("{COLOR LIGHT_BLUE}{SHADOW BLUE}");
static const u8 sText_HighlightOff[] = _("{COLOR LIGHT_RED}{SHADOW LIGHT_GREEN}");
static const u8 sText_HighlightMid[] = _("{SHADOW LIGHT_GREEN}");

static const u8 sText_BattleScene_1x[] = _("{COLOR LIGHT_BLUE}{SHADOW BLUE}1x Speed");
static const u8 sText_BattleScene_2x[] = _("{SHADOW LIGHT_GREEN}2x Speed");
static const u8 sText_BattleScene_3x[] = _("{COLOR LIGHT_RED}{SHADOW LIGHT_GREEN}3x Speed");
static const u8 sText_BattleScene_4x[] = _("{COLOR LIGHT_RED}{SHADOW LIGHT_GREEN}4x Speed");
static const u8 sText_BattleScene_Disabled[] = _("{COLOR LIGHT_RED}{SHADOW LIGHT_GREEN}Disabled");

typedef u8 (*MenuItemInputCallback)(u8, u8);
typedef void (*MenuItemDrawCallback)(u8, u8);

struct MenuEntry
{
    const u8 * itemName;
    MenuItemInputCallback processInput;
    MenuItemDrawCallback drawChoices;
};

struct MenuEntries
{
    const u8 * titleName;
    const u8 menuOptions[MAX_MENUITEM_COUNT];
};

static const u8 sText_Gameplay[] = _("Gameplay");
static const u8 sText_GameplayLocked[] = _("Gameplay (locked during runs)");
static const u8 sText_MinorTweaks[] = _("Minor Tweaks");
static const u8 sText_MinorTweaksLocked[] = _("Minor Tweaks (locked during runs)");
static const u8 sText_PlayWithInnate[] = _("Play with innate");
static const u8 sText_PlayWithInnateHelp[] = _("Use unlocked innates on both sides.\nTurning this off keeps your unlocks.");
static const u8 sText_TurboblazeSun[] = _("Turboblaze sun");
static const u8 sText_TeravoltTerrain[] = _("Teravolt terrain");
static const u8 sText_TurboblazeSunHelp[] = _("Use sunlight for the user's moves.\nAbility bypass stays on either way.");
static const u8 sText_TeravoltTerrainHelp[] = _("Use Electric Terrain for its moves.\nAbility bypass stays on either way.");
static const u8 sText_IceCharge[] = _("Ice Burn/Freeze Shock");
static const u8 sText_IceChargeHelp[] = _("Boost Sp. Atk or Attack. Hit at once\nin sun or on Electric Terrain.");
static const u8 sText_RestoreUnlocks[] = _("Restore quest unlocks");
static const u8 sText_RestoreUnlocksHelp[] = _("A: Repair missing unlocks.\nNo extra items, money or Pokémon.");
static const u8 sText_RestoreHubOnly[] = _("Open Options in your own hub\nwhile playing solo.");
static const u8 sText_ConfirmRepair[] = _("Restore earned quest unlocks?\nA: Restore    B: Cancel");
static const u8 sText_RepairCount[] = _("Unlocks restored: {STR_VAR_1}\nSave the game to keep changes.");
static const u8 sText_RepairClean[] = _("All earned unlocks are in place.");
static const u8 sText_OptionCancelHelp[] = _("Return to the Options menu.");
static const u8 sText_IllusionBoostHelp[] = _("Deal 30% more damage while\nIllusion hides your Pokémon.");
static const u8 sText_SpeedBallHelp[] = _("Electro Ball has 80 power and uses\nSpeed instead of Sp. Atk.");
static const u8 sText_IllusionBoost[] = _("Illusion +30%");  /* ILLUSION_POWER */
static const u8 sText_SpeedBall[] = _("Speed Electro Ball");  /* ELECTRO_BALL_TWEAK */
static const u8 sText_AllGimmicks[] = _("All Gimmicks");
static const u8 sText_AllGimmicksHelp[] = _("Use each gimmick once per battle.\n{START_BUTTON} opens icons. {A_BUTTON} toggles.");
static const u8 sText_GimmickScope[] = _("Gimmick Battles");
static const u8 sText_GimmickNormal[] = _("{SHADOW LIGHT_GREEN}Normal");
static const u8 sText_GimmickKey[] = _("{SHADOW LIGHT_GREEN}Key Trainers");
static const u8 sText_GimmickTrainers[] = _("{SHADOW LIGHT_GREEN}Trainers");
static const u8 sText_GimmickAll[] = _("{SHADOW LIGHT_GREEN}All");
static const u8 sText_GimmickNormalHelp[] = _("Each gimmick keeps its usual\nbattle restrictions.");
static const u8 sText_GimmickKeyHelp[] = _("Only against key Trainers,\nsuch as Gym Leaders.");
static const u8 sText_GimmickTrainersHelp[] = _("Against any Trainer, including\nTrainers on routes.");
static const u8 sText_GimmickAllHelp[] = _("Trainer and wild battles.\nYou still need the right items.");
static const u8 sText_UnlimitedTeraOrb[] = _("Unlimited Tera Orb");
static const u8 sText_UnlimitedTeraOrbHelp[] = _("Use the Orb without recharging.\nStill once per battle.");
static const u8 sText_FlexibleZCrystals[] = _("Flexible Gimmick Items");
static const u8 sText_FlexibleZCrystalsHelp[] = _("Mega Stone and Z-Crystal holders\ncan choose other gimmicks.");
#if CHEATS_AVAILABLE
static const u8 sText_AllInnatesHelp[] = _("Activate every Pokémon's innate\non both sides without unlocking it.");
static const u8 sText_AllInnatesPaused[] = _("Turn on Play with innate\nin Gameplay to use this cheat.");
static const u8 sText_AlwaysCatchHelp[] = _("Any Ball catches a wild Pokémon\nif you can throw it.");
static const u8 sText_KeepFaintedHelp[] = _("Fainted Pokémon stay on the team\nand revive when the team heals.");
static const u8 sText_FreeSafariLegends[] = _("Free Safari Legends");
static const u8 sText_FreeSafariLegendsHelp[] = _("Summon a legendary at the Safari\nstatue without an offering.");
static const u8 sText_Cheats[] = _("Cheats");
static const u8 sText_KeepFainted[] = _("Keep Fainted");  /* KEEP_FAINTED_RULES */
static const u8 sText_AlwaysCatch[] = _("100% Catch");  /* GUARANTEED_CATCH */
static const u8 sText_AllInnates[] = _("All Innates");  /* GLOBAL_INNATES */
#endif

static const struct MenuEntry sOptionMenuItems[] =
{
    [MENUITEM_MENU_GAME] = 
    {
        .itemName = gText_OptionGame,
        .processInput = Empty_ProcessInput,
        .drawChoices = Empty_DrawChoices
    },
    [MENUITEM_MENU_GRAPHICS] = 
    {
        .itemName = gText_OptionGraphics,
        .processInput = Empty_ProcessInput,
        .drawChoices = Empty_DrawChoices
    },
    [MENUITEM_MENU_UI] = 
    {
        .itemName = gText_OptionUI,
        .processInput = Empty_ProcessInput,
        .drawChoices = Empty_DrawChoices
    },
    [MENUITEM_MENU_AUDIO] = 
    {
        .itemName = gText_OptionAudio,
        .processInput = Empty_ProcessInput,
        .drawChoices = Empty_DrawChoices
    },
    [MENUITEM_TEXTSPEED] = 
    {
        .itemName = gText_TextSpeed,
        .processInput = TextSpeed_ProcessInput,
        .drawChoices = TextSpeed_DrawChoices
    },
    [MENUITEM_BATTLESCENE_WILD_BATTLES] = 
    {
        .itemName = gText_BattleSceneWild,
        .processInput = BattleScene_ProcessInput,
        .drawChoices = BattleScene_DrawChoices
    },
    [MENUITEM_BATTLESCENE_TRAINER_BATTLES] = 
    {
        .itemName = gText_BattleSceneTrainer,
        .processInput = BattleScene_ProcessInput,
        .drawChoices = BattleScene_DrawChoices
    },
    [MENUITEM_BATTLESCENE_KEY_BATTLES] = 
    {
        .itemName = gText_BattleSceneKey,
        .processInput = BattleScene_ProcessInput,
        .drawChoices = BattleScene_DrawChoices
    },
    [MENUITEM_AUTORUN_TOGGLE] = 
    {
        .itemName = gText_AutoRun,
        .processInput = AutoRun_ProcessInput,
        .drawChoices = AutoRun_DrawChoices
    },
    [MENUITEM_NICKNAME_MODE] = 
    {
        .itemName = gText_NicknameMode,
        .processInput = NicknameMode_ProcessInput,
        .drawChoices = NicknameMode_DrawChoices
    },
    [MENUITEM_MENU_GAMEPLAY] =
    {
        .itemName = sText_Gameplay,
        .processInput = Empty_ProcessInput,
        .drawChoices = Empty_DrawChoices
    },
    [MENUITEM_RESTORE_UNLOCKS] =
    {
        .itemName = sText_RestoreUnlocks,
        .processInput = Empty_ProcessInput,
        .drawChoices = Empty_DrawChoices
    },
    [MENUITEM_PLAY_WITH_INNATE] =
    {
        .itemName = sText_PlayWithInnate,
        .processInput = Toggle_ProcessInput,
        .drawChoices = OnOff_DrawChoices
    },
    [MENUITEM_TURBOBLAZE_SUN] =
    {
        .itemName = sText_TurboblazeSun,
        .processInput = Toggle_ProcessInput,
        .drawChoices = OnOff_DrawChoices
    },
    [MENUITEM_TERAVOLT_TERRAIN] =
    {
        .itemName = sText_TeravoltTerrain,
        .processInput = Toggle_ProcessInput,
        .drawChoices = OnOff_DrawChoices
    },
    [MENUITEM_ICE_CHARGE] =
    {
        .itemName = sText_IceCharge,
        .processInput = Toggle_ProcessInput,
        .drawChoices = OnOff_DrawChoices
    },
    [MENUITEM_ILLUSION_BOOST] =
    {
        .itemName = sText_IllusionBoost,
        .processInput = Toggle_ProcessInput,
        .drawChoices = OnOff_DrawChoices
    },
    [MENUITEM_SPEED_BALL] =
    {
        .itemName = sText_SpeedBall,
        .processInput = Toggle_ProcessInput,
        .drawChoices = OnOff_DrawChoices
    },
    [MENUITEM_ALL_GIMMICKS] =
    {
        .itemName = sText_AllGimmicks,
        .processInput = Toggle_ProcessInput,
        .drawChoices = OnOff_DrawChoices
    },
    [MENUITEM_GIMMICK_SCOPE] =
    {
        .itemName = sText_GimmickScope,
        .processInput = GimmickScope_ProcessInput,
        .drawChoices = GimmickScope_DrawChoices
    },
    [MENUITEM_UNLIMITED_TERA_ORB] =
    {
        .itemName = sText_UnlimitedTeraOrb,
        .processInput = Toggle_ProcessInput,
        .drawChoices = OnOff_DrawChoices
    },
    [MENUITEM_FLEXIBLE_Z_CRYSTALS] =
    {
        .itemName = sText_FlexibleZCrystals,
        .processInput = Toggle_ProcessInput,
        .drawChoices = OnOff_DrawChoices
    },
#if CHEATS_AVAILABLE
    [MENUITEM_MENU_CHEATS] =
    {
        .itemName = sText_Cheats,
        .processInput = Empty_ProcessInput,
        .drawChoices = Empty_DrawChoices
    },
    [MENUITEM_KEEP_FAINTED] =  /* KEEP_FAINTED_RULES */
    {
        .itemName = sText_KeepFainted,
        .processInput = Toggle_ProcessInput,
        .drawChoices = OnOff_DrawChoices
    },
    [MENUITEM_FREE_SAFARI_LEGENDS] =
    {
        .itemName = sText_FreeSafariLegends,
        .processInput = Toggle_ProcessInput,
        .drawChoices = OnOff_DrawChoices
    },
    [MENUITEM_ALWAYS_CATCH] =  /* GUARANTEED_CATCH */
    {
        .itemName = sText_AlwaysCatch,
        .processInput = Toggle_ProcessInput,
        .drawChoices = OnOff_DrawChoices
    },
    [MENUITEM_ALL_INNATES] =  /* GLOBAL_INNATES DUAL_ABILITY_LOGIC */
    {
        .itemName = sText_AllInnates,
        .processInput = Toggle_ProcessInput,
        .drawChoices = OnOff_DrawChoices
    },
#endif
    [MENUITEM_TIME_OF_DAY] = 
    {
        .itemName = gText_TimeOfDay,
        .processInput = Toggle_ProcessInput,
        .drawChoices = TimeOfDaySeason_DrawChoices
    },
    [MENUITEM_SEASON] = 
    {
        .itemName = gText_Seasons,
        .processInput = Toggle_ProcessInput,
        .drawChoices = TimeOfDaySeason_DrawChoices
    },
    [MENUITEM_WEATHER] = 
    {
        .itemName = gText_Weather,
        .processInput = Toggle_ProcessInput,
        .drawChoices = TimeOfDaySeason_DrawChoices
    },
    [MENUITEM_SOUND] = 
    {
        .itemName = gText_Sound,
        .processInput = Sound_ProcessInput,
        .drawChoices = Sound_DrawChoices
    },
    [MENUITEM_POPUP_SOUND] = 
    {
        .itemName = gText_PopupSound,
        .processInput = InvertedToggle_ProcessInput,
        .drawChoices = InvertedToggle_DrawChoices
    },
    [MENUITEM_SOUND_CHANNEL_BGM] = 
    {
        .itemName = gText_SoundChannelBGM,
        .processInput = SoundChannelBGM_ProcessInput,
        .drawChoices = SoundChannelBGM_DrawChoices
    },
    [MENUITEM_SOUND_CHANNEL_SE] = 
    {
        .itemName = gText_SoundChannelSE,
        .processInput = SoundChannelSE_ProcessInput,
        .drawChoices = SoundChannelSE_DrawChoices
    },
    [MENUITEM_SOUND_CHANNEL_BATTLE_SE] = 
    {
        .itemName = gText_SoundChannelBattleSE,
        .processInput = SoundChannelSE_ProcessInput,
        .drawChoices = SoundChannelSE_DrawChoices
    },
    [MENUITEM_SOUND_LOW_HEALTH] = 
    {
        .itemName = gText_SoundLowHealth,
        .processInput = SoundLowHealth_ProcessInput,
        .drawChoices = SoundLowHealth_DrawChoices
    },
    [MENUITEM_BUTTONMODE] = 
    {
        .itemName = gText_ButtonMode,
        .processInput = ButtonMode_ProcessInput,
        .drawChoices = ButtonMode_DrawChoices
    },
    [MENUITEM_FRAMETYPE] = 
    {
        .itemName = gText_Frame,
        .processInput = FrameType_ProcessInput,
        .drawChoices = FrameType_DrawChoices
    },
    [MENUITEM_CANCEL] = 
    {
        .itemName = gText_OptionMenuCancel,
        .processInput = Empty_ProcessInput,
        .drawChoices = Empty_DrawChoices
    },
};

static const struct MenuEntries sOptionMenuEntries[SUBMENUITEM_COUNT] =
{
    [SUBMENUITEM_NONE] = 
    {
        .titleName = gText_Option,
        .menuOptions = 
        {
            MENUITEM_MENU_GAME,
            MENUITEM_MENU_GRAPHICS,
            MENUITEM_MENU_UI,
            MENUITEM_MENU_AUDIO,
            MENUITEM_MENU_GAMEPLAY,
#if CHEATS_AVAILABLE
            MENUITEM_MENU_CHEATS,
#endif
            MENUITEM_CANCEL
        }
    },
    [SUBMENUITEM_GAME] = 
    {
        .titleName = gText_OptionGame,
        .menuOptions = 
        {
            MENUITEM_NICKNAME_MODE,
            MENUITEM_AUTORUN_TOGGLE,
            MENUITEM_BUTTONMODE,
            MENUITEM_CANCEL
        }
    },
    [SUBMENUITEM_GAMEPLAY] =
    {
        .titleName = sText_Gameplay,
        .menuOptions =
        {
            MENUITEM_PLAY_WITH_INNATE,
            MENUITEM_ALL_GIMMICKS,
            MENUITEM_GIMMICK_SCOPE,
            MENUITEM_UNLIMITED_TERA_ORB,
            MENUITEM_FLEXIBLE_Z_CRYSTALS,
            MENUITEM_RESTORE_UNLOCKS,
            MENUITEM_CANCEL
        }
    },
    [SUBMENUITEM_MINOR_TWEAKS] =
    {
        .titleName = sText_MinorTweaks,
        .menuOptions =
        {
            MENUITEM_ILLUSION_BOOST,
            MENUITEM_SPEED_BALL,
            MENUITEM_ICE_CHARGE,
            MENUITEM_TURBOBLAZE_SUN,
            MENUITEM_TERAVOLT_TERRAIN,
            MENUITEM_CANCEL
        }
    },
#if CHEATS_AVAILABLE
    [SUBMENUITEM_CHEATS] =
    {
        .titleName = sText_Cheats,
        .menuOptions =
        {
            MENUITEM_ALL_INNATES,  /* GLOBAL_INNATES DUAL_ABILITY_LOGIC */
            MENUITEM_ALWAYS_CATCH,  /* GUARANTEED_CATCH */
            MENUITEM_KEEP_FAINTED,  /* KEEP_FAINTED_RULES */
            MENUITEM_FREE_SAFARI_LEGENDS,
            MENUITEM_CANCEL
        }
    },
#endif
    [SUBMENUITEM_GRAPHICS] = 
    {
        .titleName = gText_OptionGraphics,
        .menuOptions = 
        {
            MENUITEM_TIME_OF_DAY,
            MENUITEM_SEASON,
            MENUITEM_WEATHER,
            MENUITEM_BATTLESCENE_WILD_BATTLES,
            MENUITEM_BATTLESCENE_TRAINER_BATTLES,
            MENUITEM_BATTLESCENE_KEY_BATTLES,
            MENUITEM_CANCEL
        }
    },
    [SUBMENUITEM_UI] = 
    {
        .titleName = gText_OptionUI,
        .menuOptions = 
        {
            MENUITEM_TEXTSPEED,
            MENUITEM_FRAMETYPE,
            MENUITEM_CANCEL
        }
    },
    [SUBMENUITEM_AUDIO] = 
    {
        .titleName = gText_OptionAudio,
        .menuOptions = 
        {
            MENUITEM_SOUND,
            MENUITEM_POPUP_SOUND,
            MENUITEM_SOUND_LOW_HEALTH,
            MENUITEM_SOUND_CHANNEL_BGM,
            MENUITEM_SOUND_CHANNEL_SE,
            MENUITEM_SOUND_CHANNEL_BATTLE_SE,
            MENUITEM_CANCEL
        }
    }
};

static const struct WindowTemplate sOptionMenuWinTemplates[] =
{
    {
        .bg = 1,
        .tilemapLeft = 2,
        .tilemapTop = 1,
        .width = 26,
        .height = 2,
        .paletteNum = 1,
        .baseBlock = 2
    },
    {
        .bg = 0,
        .tilemapLeft = 2,
        .tilemapTop = 5,
        .width = 26,
        .height = 14,
        .paletteNum = 1,
        .baseBlock = 0x36
    },
    DUMMY_WIN_TEMPLATE
};

static const struct BgTemplate sOptionMenuBgTemplates[] =
{
   {
       .bg = 1,
       .charBaseIndex = 1,
       .mapBaseIndex = 30,
       .screenSize = 0,
       .paletteMode = 0,
       .priority = 0,
       .baseTile = 0
   },
   {
       .bg = 0,
       .charBaseIndex = 1,
       .mapBaseIndex = 31,
       .screenSize = 0,
       .paletteMode = 0,
       .priority = 1,
       .baseTile = 0
   }
};

static const u16 sOptionMenuBg_Pal[] = {RGB(2, 3, 5)};

// code
static void MainCB2(void)
{
    RunTasks();
    AnimateSprites();
    BuildOamBuffer();
    UpdatePaletteFade();
}

static void VBlankCB(void)
{
    LoadOam();
    ProcessSpriteCopyRequests();
    TransferPlttBuffer();
}

void CB2_InitOptionMenu(void)
{
    switch (gMain.state)
    {
    default:
    case 0:
        SetVBlankCallback(NULL);
        gMain.state++;
        break;
    case 1:
        DmaClearLarge16(3, (void*)(VRAM), VRAM_SIZE, 0x1000);
        DmaClear32(3, OAM, OAM_SIZE);
        DmaClear16(3, PLTT, PLTT_SIZE);
        SetGpuReg(REG_OFFSET_DISPCNT, 0);
        ResetBgsAndClearDma3BusyFlags(0);
        InitBgsFromTemplates(0, sOptionMenuBgTemplates, ARRAY_COUNT(sOptionMenuBgTemplates));
        ChangeBgX(0, 0, BG_COORD_SET);
        ChangeBgY(0, 0, BG_COORD_SET);
        ChangeBgX(1, 0, BG_COORD_SET);
        ChangeBgY(1, 0, BG_COORD_SET);
        ChangeBgX(2, 0, BG_COORD_SET);
        ChangeBgY(2, 0, BG_COORD_SET);
        ChangeBgX(3, 0, BG_COORD_SET);
        ChangeBgY(3, 0, BG_COORD_SET);
        InitWindows(sOptionMenuWinTemplates);
        DeactivateAllTextPrinters();
        // Kleen | The cursor is part of the text layer. Keep the whole
        // window white, including the help below the selectable rows.
        SetGpuReg(REG_OFFSET_BLDCNT, 0);
        SetGpuReg(REG_OFFSET_BLDALPHA, 0);
        SetGpuReg(REG_OFFSET_BLDY, 0);
        SetGpuReg(REG_OFFSET_DISPCNT, DISPCNT_OBJ_ON | DISPCNT_OBJ_1D_MAP);
        ShowBg(0);
        ShowBg(1);
        gMain.state++;
        break;
    case 2:
        ResetPaletteFade();
        ScanlineEffect_Stop();
        ResetTasks();
        ResetSpriteData();
        gMain.state++;
        break;
    case 3:
        LoadKleenWindowFrame(1, gSaveBlockPlayerPtr->optionsWindowFrameType, 0x1A2, 0x70);  /* FOUR_SAVE_BLOCKS */
        gMain.state++;
        break;
    case 4:
        LoadPalette(sOptionMenuBg_Pal, 0, sizeof(sOptionMenuBg_Pal));
        gMain.state++;
        break;
    case 5:
    {
        // Help text uses green for ordinary text. The On/Off labels
        // print with the light colour as foreground, unlike field text.
        u16 colors[16];
        memcpy(colors, gKleenWindowPalette, sizeof(colors));
        colors[TEXT_COLOR_LIGHT_RED] = gKleenWindowPalette[TEXT_COLOR_RED];
        colors[TEXT_COLOR_GREEN] = gKleenWindowPalette[TEXT_COLOR_DARK_GRAY];
        colors[TEXT_COLOR_LIGHT_GREEN] = gKleenWindowPalette[TEXT_COLOR_LIGHT_GRAY];
        colors[TEXT_COLOR_BLUE] = gKleenWindowPalette[TEXT_COLOR_LIGHT_GREEN];
        colors[TEXT_COLOR_LIGHT_BLUE] = gKleenWindowPalette[TEXT_COLOR_GREEN];
        LoadPalette(colors, BG_PLTT_ID(1), sizeof(colors));
        gMain.state++;
        break;
    }
    case 6:
        PutWindowTilemap(0);
        //DrawSubmenuTitle();
        gMain.state++;
        break;
    case 7:
        gMain.state++;
        break;
    case 8:
        PutWindowTilemap(1);
        //DrawOptionMenuTexts();
        gMain.state++;
    case 9:
        DrawBgWindowFrames();
        gMain.state++;
        break;
    case 10:
    {
        u8 taskId = CreateTask(Task_OptionMenuFadeIn, 0);

        gTasks[taskId].data[TD_MENUSELECTION] = 0;
        gTasks[taskId].data[TD_SUBMENU] = 0;

        gTasks[taskId].data[TD_CURSOR_X] = 0;
        DrawOptionMenuTexts(SUBMENUITEM_NONE, 0, 0);
        DrawSubmenuTitle(SUBMENUITEM_NONE);
        gMain.state++;
        break;
    }
    case 11:
        BeginNormalPaletteFade(PALETTES_ALL, 0, 0x10, 0, RGB_BLACK);
        SetVBlankCallback(VBlankCB);
        SetMainCallback2(MainCB2);
        return;
    }
}

static void Task_OptionMenuFadeIn(u8 taskId)
{
    if (!gPaletteFade.active)
        gTasks[taskId].func = Task_OptionMenuProcessInput;
}

// Kleen | Keep the values and descriptions readable during a run.
// Both pages share the same lock in release builds.
static bool32 TweaksLocked(void)
{
    return !ROGUE_DEBUG_ACTIVE && Rogue_IsRunActive();
}

static bool32 IsGameplayPage(u8 submenu)
{
    return submenu == SUBMENUITEM_GAMEPLAY || submenu == SUBMENUITEM_MINOR_TWEAKS;
}

static bool32 HasOptionHelp(u8 submenu)
{
    return IsGameplayPage(submenu) || (CHEATS_AVAILABLE && submenu == SUBMENUITEM_CHEATS);
}

// The two lines below the rows belong to the highlighted item. Clear
// both on every change, including the first row and the return option.
static void DrawHelpText(const u8 *help)
{
    FillWindowPixelRect(WIN_OPTIONS, PIXEL_FILL(1), 0, 88, 208, 24);
    if (help != NULL)
        AddTextPrinterParameterized(WIN_OPTIONS, FONT_SMALL, help, 8, 88, TEXT_SKIP_DRAW, NULL);
}

// Kleen | The title screen has its own Options entry, before a saved
// world is ready. Test the origin before reading any quest or map data.
static bool8 CanRestoreUnlocks(void)
{
    return gMain.savedCallback == CB2_ReturnToFieldWithOpenMenu && RogueQuest_CanManage();
}

// Kleen | Repair is the last action before Cancel. In a Release run,
// move Cancel into that row so drawing, help, wrapping, shoulder jumps
// and A all agree on where Gameplay ends. Debug retains the hub-only
// explanation. Neither build can bypass the separate permission check.
static u8 VisibleOptionItem(u8 submenu, u8 row)
{
    u8 item = sOptionMenuEntries[submenu].menuOptions[row];
    if (item == MENUITEM_RESTORE_UNLOCKS && TweaksLocked())
        return MENUITEM_CANCEL;
    return item;
}

static void DrawOptionHelp(u8 menuItem)
{
    static const u8 *const scopeHelp[GIMMICK_SCOPE_COUNT] =
    {
        [GIMMICK_SCOPE_NORMAL] = sText_GimmickNormalHelp,
        [GIMMICK_SCOPE_KEY] = sText_GimmickKeyHelp,
        [GIMMICK_SCOPE_TRAINERS] = sText_GimmickTrainersHelp,
        [GIMMICK_SCOPE_ALL] = sText_GimmickAllHelp,
    };
    const u8 *help;
    switch (menuItem)
    {
    case MENUITEM_RESTORE_UNLOCKS:    help = CanRestoreUnlocks() ? sText_RestoreUnlocksHelp : sText_RestoreHubOnly; break;
    case MENUITEM_PLAY_WITH_INNATE:   help = sText_PlayWithInnateHelp; break;
    case MENUITEM_TURBOBLAZE_SUN:     help = sText_TurboblazeSunHelp; break;
    case MENUITEM_TERAVOLT_TERRAIN:   help = sText_TeravoltTerrainHelp; break;
    case MENUITEM_ICE_CHARGE:         help = sText_IceChargeHelp; break;
    case MENUITEM_ILLUSION_BOOST:      help = sText_IllusionBoostHelp; break;
    case MENUITEM_SPEED_BALL:          help = sText_SpeedBallHelp; break;
    case MENUITEM_ALL_GIMMICKS:        help = sText_AllGimmicksHelp; break;
    case MENUITEM_GIMMICK_SCOPE:       help = scopeHelp[GetGimmickScope()]; break;
    case MENUITEM_UNLIMITED_TERA_ORB:  help = sText_UnlimitedTeraOrbHelp; break;
    case MENUITEM_FLEXIBLE_Z_CRYSTALS: help = sText_FlexibleZCrystalsHelp; break;
#if CHEATS_AVAILABLE
    case MENUITEM_ALL_INNATES:         help = InnatesEnabled() ? sText_AllInnatesHelp : sText_AllInnatesPaused; break;
    case MENUITEM_ALWAYS_CATCH:        help = sText_AlwaysCatchHelp; break;
    case MENUITEM_KEEP_FAINTED:        help = sText_KeepFaintedHelp; break;
    case MENUITEM_FREE_SAFARI_LEGENDS: help = sText_FreeSafariLegendsHelp; break;
#endif
    case MENUITEM_CANCEL:              help = sText_OptionCancelHelp; break;
    default:                           help = NULL; break;
    }

    DrawHelpText(help);
}

// A one-shot action needs no new save bit. A second, separate press
// confirms. B dismisses just this prompt and keeps the selected row.
static void ProcessRestoreUnlocks(u8 taskId)
{
    s16 *confirm = &gTasks[taskId].data[TD_REPAIR_CONFIRM];
    if (!JOY_NEW(A_BUTTON | B_BUTTON))
        return;
    if (JOY_NEW(B_BUTTON) || !CanRestoreUnlocks())
    {
        *confirm = FALSE;
        DrawOptionHelp(MENUITEM_RESTORE_UNLOCKS);
    }
    else if (!*confirm)
    {
        *confirm = TRUE;
        DrawHelpText(sText_ConfirmRepair);
    }
    else
    {
        u16 count = RogueQuest_RestoreUnlocks();
        *confirm = FALSE;
        if (count)
        {
            ConvertIntToDecimalStringN(gStringVar1, count, STR_CONV_MODE_LEFT_ALIGN, 4);
            StringExpandPlaceholders(gStringVar4, sText_RepairCount);
            DrawHelpText(gStringVar4);
        }
        else
            DrawHelpText(sText_RepairClean);
    }
    CopyWindowToVram(WIN_OPTIONS, COPYWIN_GFX);
}

static void Task_OptionMenuProcessInput(u8 taskId)
{
    bool8 submenuChanged = FALSE;
    u8 menuSelection = gTasks[taskId].data[TD_MENUSELECTION];
    u8 cursorX = gTasks[taskId].data[TD_CURSOR_X];
    u8 submenuSelection = gTasks[taskId].data[TD_SUBMENU];
    u8 menuItem = VisibleOptionItem(submenuSelection, menuSelection);

    // Discard a pending confirmation if its context changed. Consume
    // this input so the same A press cannot activate the replacement row.
    if (gTasks[taskId].data[TD_REPAIR_CONFIRM]
        && (menuItem != MENUITEM_RESTORE_UNLOCKS || !CanRestoreUnlocks()))
    {
        gTasks[taskId].data[TD_REPAIR_CONFIRM] = FALSE;
        DrawOptionMenuTexts(submenuSelection, menuSelection, cursorX);
        DrawSubmenuTitle(submenuSelection);
        return;
    }

    if (menuItem == MENUITEM_RESTORE_UNLOCKS
        && (gTasks[taskId].data[TD_REPAIR_CONFIRM] || JOY_NEW(A_BUTTON)))
    {
        ProcessRestoreUnlocks(taskId);
        return;
    }
    if (JOY_NEW(B_BUTTON) || (JOY_NEW(A_BUTTON) && menuItem == MENUITEM_CANCEL))
    {
        if(submenuSelection != SUBMENUITEM_NONE)
        {
            submenuSelection = SUBMENUITEM_NONE;
            submenuChanged = TRUE;
        }
        else
            gTasks[taskId].func = Task_OptionMenuSave;
    }
    else if(JOY_NEW(A_BUTTON) && submenuSelection == SUBMENUITEM_NONE)
    {
        switch (menuItem)
        {
        case MENUITEM_MENU_GAME:
            submenuSelection = SUBMENUITEM_GAME;
            submenuChanged = TRUE;
            break;

        case MENUITEM_MENU_GRAPHICS:
            submenuSelection = SUBMENUITEM_GRAPHICS;
            submenuChanged = TRUE;
            break;

        case MENUITEM_MENU_UI:
            submenuSelection = SUBMENUITEM_UI;
            submenuChanged = TRUE;
            break;

        case MENUITEM_MENU_GAMEPLAY:
            submenuSelection = cursorX == MINOR_TWEAKS_X ? SUBMENUITEM_MINOR_TWEAKS : SUBMENUITEM_GAMEPLAY;
            submenuChanged = TRUE;
            break;

#if CHEATS_AVAILABLE
        case MENUITEM_MENU_CHEATS:
            submenuSelection = SUBMENUITEM_CHEATS;
            submenuChanged = TRUE;
            break;

#endif
        case MENUITEM_MENU_AUDIO:
            submenuSelection = SUBMENUITEM_AUDIO;
            submenuChanged = TRUE;
            break;
        }
    }
    else if (JOY_NEW(DPAD_UP | DPAD_DOWN | L_BUTTON | R_BUTTON)
             || (menuItem == MENUITEM_MENU_GAMEPLAY && JOY_NEW(DPAD_LEFT | DPAD_RIGHT)))
    {
        u8 last = 0;
        u8 nextX = 0;
        // Cancel is the last selectable row. Its index differs by submenu
        // and by build because Cheats is exclusive to debug builds.
        while (last + 1 < MAX_MENUITEM_COUNT && VisibleOptionItem(submenuSelection, last) != MENUITEM_CANCEL)
            last++;

        // Wrap single D-pad steps. Shoulder jumps still stop at the ends.
        if (JOY_NEW(DPAD_UP))
            menuSelection = menuSelection == 0 ? last : menuSelection - 1;
        else if (JOY_NEW(DPAD_DOWN))
            menuSelection = menuSelection == last ? 0 : menuSelection + 1;
        else if (JOY_NEW(L_BUTTON))
            menuSelection = menuSelection > QUICK_JUMP_AMOUNT ? menuSelection - QUICK_JUMP_AMOUNT : 0;
        else if (JOY_NEW(R_BUTTON))
            menuSelection = min(menuSelection + QUICK_JUMP_AMOUNT, last);
        else if (JOY_NEW(DPAD_RIGHT))
            nextX = MINOR_TWEAKS_X;

        // Kleen | Gameplay and Minor Tweaks share one row. Horizontal
        // input moves the arrow, vertical input returns to the left column.
        FillWindowPixelRect(WIN_OPTIONS, PIXEL_FILL(1), cursorX,
                            gTasks[taskId].data[TD_MENUSELECTION] * sRowSpacing,
                            OPTION_LABEL_X, sRowSpacing);
        gTasks[taskId].data[TD_CURSOR_X] = nextX;
        DrawOptionSelection(submenuSelection, menuSelection, nextX);
        CopyWindowToVram(WIN_OPTIONS, COPYWIN_GFX);
        gTasks[taskId].data[TD_MENUSELECTION] = menuSelection;
    }
    else if(menuItem != MENUITEM_CANCEL)
    {
        u8 currOption;
        u8 prevOption;

        prevOption = GetMenuItemValue(menuItem);

        currOption = sOptionMenuItems[menuItem].processInput(menuSelection, prevOption);

        if (prevOption != currOption)
        {
            // Kleen | Never draw a rejected change, even for one frame.
            if (!SetMenuItemValue(menuItem, currOption))
            {
                sArrowPressed = FALSE;
                PlaySE(SE_FAILURE);
                return;
            }
            sOptionMenuItems[menuItem].drawChoices(menuSelection, currOption);
            if (menuItem == MENUITEM_GIMMICK_SCOPE)
                DrawOptionHelp(menuItem);
        }

        if (sArrowPressed)
        {
            sArrowPressed = FALSE;
            CopyWindowToVram(WIN_OPTIONS, COPYWIN_GFX);
        }
    }

    if(submenuChanged)
    {
        if(submenuSelection == SUBMENUITEM_NONE)
        {
            menuSelection = gTasks[taskId].data[TD_PREVIOUS_MENUSELECTION];
            cursorX = gTasks[taskId].data[TD_SUBMENU] == SUBMENUITEM_MINOR_TWEAKS ? MINOR_TWEAKS_X : 0;
        }
        else
        {
            gTasks[taskId].data[TD_PREVIOUS_MENUSELECTION] = menuSelection;
            menuSelection = 0;
            cursorX = 0;
        }

        gTasks[taskId].data[TD_MENUSELECTION] = menuSelection;
        gTasks[taskId].data[TD_SUBMENU] = submenuSelection;
        gTasks[taskId].data[TD_CURSOR_X] = cursorX;

        DrawOptionMenuTexts(submenuSelection, menuSelection, cursorX);
        DrawSubmenuTitle(submenuSelection);
    }
}

static void Task_OptionMenuSave(u8 taskId)
{
    BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 0x10, RGB_BLACK);
    gTasks[taskId].func = Task_OptionMenuFadeOut;
}

static void Task_OptionMenuFadeOut(u8 taskId)
{
    if (!gPaletteFade.active)
    {
        DestroyTask(taskId);
        FreeAllWindowBuffers();
        SetMainCallback2(gMain.savedCallback);
    }
}

// Kleen | Draw the Start menu arrow on the same baseline as each label,
// including the compact Tweaks rows above the two-line help area.
static void DrawOptionRowText(const u8 *text, u8 x, u8 y)
{
    bool32 compact = sRowSpacing == TWEAK_ROW_SPACING;
    AddTextPrinterParameterized(WIN_OPTIONS, compact ? FONT_SMALL : FONT_NORMAL, text, x, compact ? y : y + 1, TEXT_SKIP_DRAW, NULL);
}

static void DrawOptionSelection(u8 submenu, u8 selection, u8 cursorX)
{
    DrawOptionRowText(gText_SelectorArrow3, cursorX, selection * sRowSpacing);
    if (HasOptionHelp(submenu))
        DrawOptionHelp(VisibleOptionItem(submenu, selection));
}

static void DrawOptionMenuChoice(const u8 *text, u8 x, u8 y, u8 style)
{
    u8 dst[32];
    u16 i;

    for (i = 0; *text != EOS && i <= (ARRAY_COUNT(dst) - 2); i++)
        dst[i] = *(text++);

    if (style != 0)
    {
        dst[2] = 4;
        dst[5] = 5;
    }

    dst[i] = EOS;
    DrawOptionRowText(dst, x, y);
}

static u8 TextSpeed_ProcessInput(u8 menuOffset, u8 selection)
{
    if (JOY_NEW(DPAD_RIGHT))
    {
        if (selection <= 1)
            selection++;
        else
            selection = 0;

        sArrowPressed = TRUE;
    }
    if (JOY_NEW(DPAD_LEFT))
    {
        if (selection != 0)
            selection--;
        else
            selection = 2;

        sArrowPressed = TRUE;
    }
    return selection;
}

// Kleen | Leave a full tile after the longest Graphics label.
#define VALUE_X_OFFSET 132

static void DrawChoiceSelection(u8 menuOffset, u8 selection, u8 const** strings, u8 stringCount)
{
    const u8* text = NULL;
    u8 style = 0;

    // Hack to wipe tiles????
    DrawOptionMenuChoice(gText_32Spaces, VALUE_X_OFFSET, menuOffset * sRowSpacing, 0);

    AGB_ASSERT(selection < stringCount);
    text = strings[min(selection, stringCount - 1)];

    DrawOptionMenuChoice(text, VALUE_X_OFFSET, menuOffset * sRowSpacing, style);
}

static void TextSpeed_DrawChoices(u8 menuOffset, u8 selection)
{
    u8 const* options[] = 
    {
        gText_TextSpeedSlow,
        gText_TextSpeedMid,
        gText_TextSpeedFast,
    };
    DrawChoiceSelection(menuOffset, selection, options, ARRAY_COUNT(options));
}

static u8 BattleScene_ProcessInput(u8 menuOffset, u8 selection)
{
    if (JOY_NEW(DPAD_RIGHT))
    {
        if (selection < OPTIONS_BATTLE_SCENE_COUNT - 1)
            selection++;
        else
            selection = 0;

        sArrowPressed = TRUE;
    }
    if (JOY_NEW(DPAD_LEFT))
    {
        if (selection != 0)
            selection--;
        else
            selection = OPTIONS_BATTLE_SCENE_COUNT - 1;

        sArrowPressed = TRUE;
    }
    return selection;
}

static void BattleScene_DrawChoices(u8 menuOffset, u8 selection)
{
    u8 const* options[OPTIONS_BATTLE_SCENE_COUNT] = 
    {
        [OPTIONS_BATTLE_SCENE_1X] = sText_BattleScene_1x,
        [OPTIONS_BATTLE_SCENE_2X] = sText_BattleScene_2x,
        [OPTIONS_BATTLE_SCENE_3X] = sText_BattleScene_3x,
        [OPTIONS_BATTLE_SCENE_4X] = sText_BattleScene_4x,
        [OPTIONS_BATTLE_SCENE_DISABLED] = sText_BattleScene_Disabled,
    };
    DrawChoiceSelection(menuOffset, selection, options, ARRAY_COUNT(options));
}

static u8 InvertedToggle_ProcessInput(u8 menuOffset, u8 selection)
{
    if (JOY_NEW(DPAD_LEFT | DPAD_RIGHT))
    {
        selection ^= 1;
        sArrowPressed = TRUE;
    }

    return selection;
}

static void InvertedToggle_DrawChoices(u8 menuOffset, u8 selection)
{
    u8 const* options[] = 
    {
        gText_BattleSceneOn,
        gText_BattleSceneOff,
    };
    DrawChoiceSelection(menuOffset, selection, options, ARRAY_COUNT(options));
}

static u8 AutoRun_ProcessInput(u8 menuOffset, u8 selection)
{
    if (JOY_NEW(DPAD_LEFT | DPAD_RIGHT))
    {
        selection ^= 1;
        sArrowPressed = TRUE;
    }

    return selection;
}

static void AutoRun_DrawChoices(u8 menuOffset, u8 selection)
{
    u8 const* options[] = 
    {
        gText_AutoRunHold,
        gText_AutoRunToggle,
    };
    DrawChoiceSelection(menuOffset, selection, options, ARRAY_COUNT(options));
}

static u8 NicknameMode_ProcessInput(u8 menuOffset, u8 selection)
{
    if (JOY_NEW(DPAD_RIGHT))
    {
        if (selection < OPTIONS_NICKNAME_COUNT - 1)
            selection++;
        else
            selection = 0;

        sArrowPressed = TRUE;
    }
    if (JOY_NEW(DPAD_LEFT))
    {
        if (selection != 0)
            selection--;
        else
            selection = OPTIONS_NICKNAME_COUNT - 1;

        sArrowPressed = TRUE;
    }
    return selection;
}

static void NicknameMode_DrawChoices(u8 menuOffset, u8 selection)
{
    u8 const* options[] = 
    {
        gText_TextNicknameAsk,
        gText_TextNicknameAlways,
        gText_TextNicknameNever,
        gText_TextNicknameRandom,
    };
    DrawChoiceSelection(menuOffset, selection, options, ARRAY_COUNT(options));
}

static u8 Toggle_ProcessInput(u8 menuOffset, u8 selection)
{
    if (JOY_NEW(DPAD_LEFT | DPAD_RIGHT))
    {
        selection ^= 1;
        sArrowPressed = TRUE;
    }

    return selection;
}

static void OnOff_DrawChoices(u8 menuOffset, u8 selection)
{
    const u8 *options[] = {gText_BattleSceneOff, gText_BattleSceneOn};
    DrawChoiceSelection(menuOffset, selection, options, ARRAY_COUNT(options));
}

static u8 GimmickScope_ProcessInput(u8 menuOffset, u8 selection)
{
    if (JOY_NEW(DPAD_RIGHT))
        selection = selection + 1 == GIMMICK_SCOPE_COUNT ? 0 : selection + 1;
    else if (JOY_NEW(DPAD_LEFT))
        selection = selection == 0 ? GIMMICK_SCOPE_COUNT - 1 : selection - 1;
    else
        return selection;

    sArrowPressed = TRUE;
    return selection;
}

static void GimmickScope_DrawChoices(u8 menuOffset, u8 selection)
{
    const u8 *options[GIMMICK_SCOPE_COUNT] =
    {
        [GIMMICK_SCOPE_NORMAL] = sText_GimmickNormal,
        [GIMMICK_SCOPE_KEY] = sText_GimmickKey,
        [GIMMICK_SCOPE_TRAINERS] = sText_GimmickTrainers,
        [GIMMICK_SCOPE_ALL] = sText_GimmickAll,
    };
    DrawChoiceSelection(menuOffset, selection, options, ARRAY_COUNT(options));
}

static void TimeOfDaySeason_DrawChoices(u8 menuOffset, u8 selection)
{
    u8 const* options[] = 
    {
        gText_TimeOfDayHidden,
        gText_TimeOfDayVisible,
    };
    DrawChoiceSelection(menuOffset, selection, options, ARRAY_COUNT(options));
}

static u8 Sound_ProcessInput(u8 menuOffset, u8 selection)
{
    if (JOY_NEW(DPAD_LEFT | DPAD_RIGHT))
    {
        selection ^= 1;
        SetPokemonCryStereo(selection);
        sArrowPressed = TRUE;
    }

    return selection;
}

static void Sound_DrawChoices(u8 menuOffset, u8 selection)
{
    u8 const* options[] = 
    {
        gText_SoundMono,
        gText_SoundStereo,
    };
    DrawChoiceSelection(menuOffset, selection, options, ARRAY_COUNT(options));
}

static u8 SoundChannelBGM_ProcessInput(u8 menuOffset, u8 selection)
{
    if (JOY_REPEAT(DPAD_RIGHT))
    {
        if (selection < 10)
            selection++;

        sArrowPressed = TRUE;
    }
    if (JOY_REPEAT(DPAD_LEFT))
    {
        if (selection != 0)
            selection--;

        sArrowPressed = TRUE;
    }
    return selection;
}

static void SoundChannelBGM_DrawChoices(u8 menuOffset, u8 selection)
{
    u8 text[16];
    u8* textPtr;

    if (selection == 0)
        textPtr = StringCopy(text, sText_HighlightOff);
    else if (selection == 10)
        textPtr = StringCopy(text, sText_HighlightOn);
    else
        textPtr = StringCopy(text, sText_HighlightMid);

    textPtr = ConvertUIntToDecimalStringN(textPtr, selection * 10, STR_CONV_MODE_LEFT_ALIGN, 3);

    textPtr[0] = 0x5B; // %
    textPtr[1] = 0; // ' '
    textPtr[2] = 0; // ' '
    textPtr[3] = EOS;

    DrawOptionMenuChoice(text, VALUE_X_OFFSET, menuOffset * YPOS_SPACING, 0);
}

static u8 SoundChannelSE_ProcessInput(u8 menuOffset, u8 selection)
{
    if (JOY_REPEAT(DPAD_RIGHT))
    {
        if (selection < 10)
            selection++;

        sArrowPressed = TRUE;
    }
    if (JOY_REPEAT(DPAD_LEFT))
    {
        if (selection != 0)
            selection--;

        sArrowPressed = TRUE;
    }
    return selection;
}

static void SoundChannelSE_DrawChoices(u8 menuOffset, u8 selection)
{
    u8 text[16];
    u8* textPtr;

    if (selection == 0)
        textPtr = StringCopy(text, sText_HighlightOff);
    else if (selection == 10)
        textPtr = StringCopy(text, sText_HighlightOn);
    else
        textPtr = StringCopy(text, sText_HighlightMid);

    textPtr = ConvertUIntToDecimalStringN(textPtr, selection * 10, STR_CONV_MODE_LEFT_ALIGN, 3);

    textPtr[0] = 0x5B; // %
    textPtr[1] = 0; // ' '
    textPtr[2] = 0; // ' '
    textPtr[3] = EOS;

    DrawOptionMenuChoice(text, VALUE_X_OFFSET, menuOffset * YPOS_SPACING, 0);
}

static u8 SoundLowHealth_ProcessInput(u8 menuOffset, u8 selection)
{
    if (JOY_NEW(DPAD_RIGHT))
    {
        if (selection < OPTIONS_HEALTH_BEEP_COUNT - 1)
            selection++;
        else
            selection = 0;

        sArrowPressed = TRUE;
    }
    if (JOY_NEW(DPAD_LEFT))
    {
        if (selection != 0)
            selection--;
        else
            selection = OPTIONS_HEALTH_BEEP_COUNT - 1;

        sArrowPressed = TRUE;
    }
    return selection;
}

static void SoundLowHealth_DrawChoices(u8 menuOffset, u8 selection)
{
    u8 const* options[] = 
    {
        [OPTIONS_HEALTH_BEEP_OFF] = gText_TextLowHealthOff,
        [OPTIONS_HEALTH_BEEP_3_BEEPS] = gText_TextLowHealth3Beeps,
        [OPTIONS_HEALTH_BEEP_LOOPING] = gText_TextLowHealthLooping,
    };
    DrawChoiceSelection(menuOffset, selection, options, ARRAY_COUNT(options));
}

static u8 FrameType_ProcessInput(u8 menuOffset, u8 selection)
{
    if (JOY_NEW(DPAD_RIGHT))
    {
        if (selection < WINDOW_FRAMES_COUNT - 1)
            selection++;
        else
            selection = 0;

        LoadKleenWindowFrame(1, selection, 0x1A2, 0x70);
        sArrowPressed = TRUE;
    }
    if (JOY_NEW(DPAD_LEFT))
    {
        if (selection != 0)
            selection--;
        else
            selection = WINDOW_FRAMES_COUNT - 1;

        LoadKleenWindowFrame(1, selection, 0x1A2, 0x70);
        sArrowPressed = TRUE;
    }
    return selection;
}

static void FrameType_DrawChoices(u8 menuOffset, u8 selection)
{
    u8 text[16];
    u8 n = selection + 1;
    u16 i;

    for (i = 0; gText_FrameTypeNumber[i] != EOS && i <= 5; i++)
        text[i] = gText_FrameTypeNumber[i];

    // Convert a number to decimal string
    if (n / 10 != 0)
    {
        text[i] = n / 10 + CHAR_0;
        i++;
        text[i] = n % 10 + CHAR_0;
        i++;
    }
    else
    {
        text[i] = n % 10 + CHAR_0;
        i++;
        text[i] = 0x77;
        i++;
    }

    text[i] = EOS;

    DrawOptionMenuChoice(gText_FrameType, VALUE_X_OFFSET, menuOffset* YPOS_SPACING, 0);
    DrawOptionMenuChoice(text, VALUE_X_OFFSET + 24, menuOffset* YPOS_SPACING, 0);
}

static u8 ButtonMode_ProcessInput(u8 menuOffset, u8 selection)
{
    if (JOY_NEW(DPAD_RIGHT))
    {
        if (selection <= 1)
            selection++;
        else
            selection = 0;

        sArrowPressed = TRUE;
    }
    if (JOY_NEW(DPAD_LEFT))
    {
        if (selection != 0)
            selection--;
        else
            selection = 2;

        sArrowPressed = TRUE;
    }
    return selection;
}

static void ButtonMode_DrawChoices(u8 menuOffset, u8 selection)
{
    u8 const* options[] = 
    {
        gText_ButtonTypeNormal,
        gText_ButtonTypeLR,
        gText_ButtonTypeLEqualsA,
    };
    DrawChoiceSelection(menuOffset, selection, options, ARRAY_COUNT(options));
}

static u8 Empty_ProcessInput(u8 menuOffset, u8 selection)
{
    return 0;
}

static void Empty_DrawChoices(u8 menuOffset, u8 selection)
{

}

static void DrawSubmenuTitle(u8 submenu)
{
    const u8 *title = sOptionMenuEntries[submenu].titleName;
    if (IsGameplayPage(submenu) && TweaksLocked())
        title = submenu == SUBMENUITEM_GAMEPLAY ? sText_GameplayLocked : sText_MinorTweaksLocked;
    FillWindowPixelBuffer(WIN_TEXT_OPTION, PIXEL_FILL(1));
    AddTextPrinterParameterized(WIN_TEXT_OPTION, FONT_NORMAL, title, 8, 1, TEXT_SKIP_DRAW, NULL);
    CopyWindowToVram(WIN_TEXT_OPTION, COPYWIN_FULL);
}

static void DrawOptionMenuTexts(u8 submenu, u8 selection, u8 cursorX)
{
    u8 i;
    sRowSpacing = IsGameplayPage(submenu) ? TWEAK_ROW_SPACING : YPOS_SPACING;
    FillWindowPixelBuffer(WIN_OPTIONS, PIXEL_FILL(1));

    for (i = 0; i < MAX_MENUITEM_COUNT; i++)
    {
        u8 menuItem = VisibleOptionItem(submenu, i);

        DrawOptionRowText(sOptionMenuItems[menuItem].itemName, OPTION_LABEL_X, i * sRowSpacing);
        if (menuItem == MENUITEM_MENU_GAMEPLAY)
            DrawOptionRowText(sText_MinorTweaks, MINOR_TWEAKS_X + OPTION_LABEL_X, i * sRowSpacing);
        if (menuItem == MENUITEM_CANCEL)
            break;

        sOptionMenuItems[menuItem].drawChoices(i, GetMenuItemValue(menuItem));
    }

    DrawOptionSelection(submenu, selection, cursorX);
    CopyWindowToVram(WIN_OPTIONS, COPYWIN_FULL);
}

static u8 GetMenuItemValue(u8 menuItem)
{
    switch (menuItem)
    {
    case MENUITEM_TEXTSPEED:
        return gSaveBlockPlayerPtr->optionsTextSpeed;  /* FOUR_SAVE_BLOCKS */
        
    case MENUITEM_BATTLESCENE_WILD_BATTLES:
        return gSaveBlockPlayerPtr->optionsWildBattleScene;
        
    case MENUITEM_BATTLESCENE_TRAINER_BATTLES:
        return gSaveBlockPlayerPtr->optionsTrainerBattleScene;

    case MENUITEM_BATTLESCENE_KEY_BATTLES:
        return gSaveBlockPlayerPtr->optionsBossBattleScene;
        
    case MENUITEM_AUTORUN_TOGGLE:
        return gSaveBlockPlayerPtr->optionsAutoRunToggle;
        
    case MENUITEM_NICKNAME_MODE:
        return gSaveBlockPlayerPtr->optionsNicknameMode;

    case MENUITEM_ALL_INNATES:  /* GLOBAL_INNATES DUAL_ABILITY_LOGIC */
        return AllInnatesEnabled();  /* GLOBAL_INNATES DUAL_ABILITY_LOGIC */
    case MENUITEM_PLAY_WITH_INNATE:
        return InnatesEnabled();
    case MENUITEM_TURBOBLAZE_SUN:
        return BattleTweakEnabled(TWEAK_TURBOBLAZE_SUN);
    case MENUITEM_TERAVOLT_TERRAIN:
        return BattleTweakEnabled(TWEAK_TERAVOLT_TERRAIN);
    case MENUITEM_ICE_CHARGE:
        return BattleTweakEnabled(TWEAK_ICE_CHARGE);
    case MENUITEM_ILLUSION_BOOST:
        return BattleTweakEnabled(TWEAK_ILLUSION_BOOST);  /* ILLUSION_POWER */
    case MENUITEM_SPEED_BALL:
        return BattleTweakEnabled(TWEAK_SPEED_BALL);  /* ELECTRO_BALL_TWEAK */
    case MENUITEM_ALL_GIMMICKS:
        return AllowAllGimmicks();
    case MENUITEM_GIMMICK_SCOPE:
        return GetGimmickScope();
    case MENUITEM_UNLIMITED_TERA_ORB:
        return UnlimitedTeraOrb();
    case MENUITEM_FLEXIBLE_Z_CRYSTALS:
        return FlexibleGimmickItems();
    case MENUITEM_KEEP_FAINTED:  /* KEEP_FAINTED_RULES */
        return KeepFaintedEnabled();  /* KEEP_FAINTED_RULES FOUR_SAVE_BLOCKS */
    case MENUITEM_ALWAYS_CATCH:  /* GUARANTEED_CATCH */
        return AlwaysCatchEnabled();
    case MENUITEM_FREE_SAFARI_LEGENDS:
        return FreeSafariLegendsEnabled();

    case MENUITEM_TIME_OF_DAY:
        return gSaveBlockPlayerPtr->timeOfDayVisuals;

    case MENUITEM_SEASON:
        return gSaveBlockPlayerPtr->seasonVisuals;

    case MENUITEM_WEATHER:
        return gSaveBlockPlayerPtr->weatherVisuals;

    case MENUITEM_SOUND:
        return gSaveBlockPlayerPtr->optionsSound;

    case MENUITEM_POPUP_SOUND:
        return gSaveBlockPlayerPtr->optionsPopupSoundOff;

    case MENUITEM_SOUND_CHANNEL_BGM:
        return gSaveBlockPlayerPtr->optionsSoundChannelBGM;

    case MENUITEM_SOUND_CHANNEL_SE:
        return gSaveBlockPlayerPtr->optionsSoundChannelSE;  /* FOUR_SAVE_BLOCKS */

    case MENUITEM_SOUND_CHANNEL_BATTLE_SE:
        return gSaveBlockPlayerPtr->optionsSoundChannelBattleSE;

    case MENUITEM_SOUND_LOW_HEALTH:
        return gSaveBlockPlayerPtr->optionsLowHealthBeep;
        
    case MENUITEM_BUTTONMODE:
        return gSaveBlockPlayerPtr->optionsButtonMode;
        
    case MENUITEM_FRAMETYPE:
        return gSaveBlockPlayerPtr->optionsWindowFrameType;
    }

    return 0;
}

static bool8 SetMenuItemValue(u8 menuItem, u8 value)
{
    // Kleen | New rows on either page inherit the release run lock.
    if (TweaksLocked())
    {
        for (u32 page = 0; page < SUBMENUITEM_COUNT; ++page)
        {
            const u8 *rows = sOptionMenuEntries[page].menuOptions;
            if (!IsGameplayPage(page))
                continue;
            for (u32 i = 0; i < MAX_MENUITEM_COUNT && rows[i] != MENUITEM_CANCEL; ++i)
                if (menuItem == rows[i])
                    return FALSE;
        }
    }
    switch (menuItem)
    {
    case MENUITEM_TEXTSPEED:
        gSaveBlockPlayerPtr->optionsTextSpeed = value;  /* FOUR_SAVE_BLOCKS */
        break;

    case MENUITEM_BATTLESCENE_WILD_BATTLES:
        gSaveBlockPlayerPtr->optionsWildBattleScene = value;
        break;

    case MENUITEM_BATTLESCENE_TRAINER_BATTLES:
        gSaveBlockPlayerPtr->optionsTrainerBattleScene = value;
        break;

    case MENUITEM_BATTLESCENE_KEY_BATTLES:
        gSaveBlockPlayerPtr->optionsBossBattleScene = value;
        break;

    case MENUITEM_AUTORUN_TOGGLE:
        gSaveBlockPlayerPtr->optionsAutoRunToggle = value;
        break;

    case MENUITEM_NICKNAME_MODE:
        gSaveBlockPlayerPtr->optionsNicknameMode = value;
        break;

#if CHEATS_AVAILABLE
    case MENUITEM_ALL_INNATES:  /* GLOBAL_INNATES DUAL_ABILITY_LOGIC */
        SetAllInnatesEnabled(value);
        break;
    case MENUITEM_KEEP_FAINTED:  /* KEEP_FAINTED_RULES */
        gSaveBlockPlayerPtr->optionsKeepFainted = !!value;  /* KEEP_FAINTED_RULES FOUR_SAVE_BLOCKS */
        break;
    case MENUITEM_ALWAYS_CATCH:  /* GUARANTEED_CATCH */
        gSaveBlockPlayerPtr->optionsAlwaysCatch = !!value;
        break;
    case MENUITEM_FREE_SAFARI_LEGENDS:
        SetFreeSafariLegends(value);
        break;
#endif
    // Profile preferences stay outside the run preset and reward calculation.
    case MENUITEM_PLAY_WITH_INNATE:
        // Kleen | Bit 7 still means disabled, so existing saves keep their choice.
        SetBattleTweak(TWEAK_NO_INNATES, !value);
        break;
    case MENUITEM_TURBOBLAZE_SUN:
        SetBattleTweak(TWEAK_TURBOBLAZE_SUN, value);
        break;
    case MENUITEM_TERAVOLT_TERRAIN:
        SetBattleTweak(TWEAK_TERAVOLT_TERRAIN, value);
        break;
    case MENUITEM_ICE_CHARGE:
        SetBattleTweak(TWEAK_ICE_CHARGE, value);
        break;
    case MENUITEM_ILLUSION_BOOST:
        SetBattleTweak(TWEAK_ILLUSION_BOOST, value);  /* ILLUSION_POWER */
        break;
    case MENUITEM_SPEED_BALL:
        SetBattleTweak(TWEAK_SPEED_BALL, value);  /* ELECTRO_BALL_TWEAK */
        break;
    case MENUITEM_ALL_GIMMICKS:
        SetBattleTweak(TWEAK_ALL_GIMMICKS, value);
        break;
    case MENUITEM_GIMMICK_SCOPE:
        SetGimmickScope(value);
        break;
    case MENUITEM_UNLIMITED_TERA_ORB:
        SetBattleTweak(TWEAK_UNLIMITED_TERA_ORB, value);
        break;
    case MENUITEM_FLEXIBLE_Z_CRYSTALS:
        SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, value);
        break;
    case MENUITEM_TIME_OF_DAY:
        gSaveBlockPlayerPtr->timeOfDayVisuals = value;
        break;

    case MENUITEM_SEASON:
        gSaveBlockPlayerPtr->seasonVisuals = value;
        break;

    case MENUITEM_WEATHER:
        gSaveBlockPlayerPtr->weatherVisuals = value;
        break;
        
    case MENUITEM_SOUND:
        gSaveBlockPlayerPtr->optionsSound = value;
        break;

    case MENUITEM_POPUP_SOUND:
        gSaveBlockPlayerPtr->optionsPopupSoundOff = value;  /* FOUR_SAVE_BLOCKS */
        break;
        
    case MENUITEM_SOUND_CHANNEL_BGM:
        {
            bool8 refreshMus = gSaveBlockPlayerPtr->optionsSoundChannelBGM == 0 || value == 0;

            gSaveBlockPlayerPtr->optionsSoundChannelBGM = value;

            if(refreshMus)
                FadeOutAndPlayNewMapMusic(GetCurrentMapMusic(), 1);
            else
                m4aMPlayVolumeControl(&gMPlayInfo_BGM, TRACKS_ALL, 256);
        }
        break;
        
    case MENUITEM_SOUND_CHANNEL_SE:
        gSaveBlockPlayerPtr->optionsSoundChannelSE = value;
        m4aMPlayVolumeControl(&gMPlayInfo_SE1, TRACKS_ALL, 256);
        m4aMPlayVolumeControl(&gMPlayInfo_SE2, TRACKS_ALL, 256);
        m4aMPlayVolumeControl(&gMPlayInfo_SE3, TRACKS_ALL, 256);
        break;

    case MENUITEM_SOUND_CHANNEL_BATTLE_SE:
        gSaveBlockPlayerPtr->optionsSoundChannelBattleSE = value;  /* FOUR_SAVE_BLOCKS */
        m4aMPlayVolumeControl(&gMPlayInfo_SE1, TRACKS_ALL, 256);
        m4aMPlayVolumeControl(&gMPlayInfo_SE2, TRACKS_ALL, 256);
        m4aMPlayVolumeControl(&gMPlayInfo_SE3, TRACKS_ALL, 256);
        break;

    case MENUITEM_SOUND_LOW_HEALTH:
        gSaveBlockPlayerPtr->optionsLowHealthBeep = value;
        break;
        
    case MENUITEM_BUTTONMODE:
        gSaveBlockPlayerPtr->optionsButtonMode = value;
        break;
        
    case MENUITEM_FRAMETYPE:
        gSaveBlockPlayerPtr->optionsWindowFrameType = value;
        break;
    default:
        return FALSE;
    }
    return TRUE;
}

#define TILE_TOP_CORNER_L 0x1A2
#define TILE_TOP_EDGE     0x1A3
#define TILE_TOP_CORNER_R 0x1A4
#define TILE_LEFT_EDGE    0x1A5
#define TILE_RIGHT_EDGE   0x1A7
#define TILE_BOT_CORNER_L 0x1A8
#define TILE_BOT_EDGE     0x1A9
#define TILE_BOT_CORNER_R 0x1AA

static void DrawBgWindowFrames(void)
{
    //                     bg, tile,              x, y, width, height, palNum
    // Draw title window frame
    FillBgTilemapBufferRect(1, TILE_TOP_CORNER_L,  1,  0,  1,  1,  7);
    FillBgTilemapBufferRect(1, TILE_TOP_EDGE,      2,  0, 26,  1,  7);
    FillBgTilemapBufferRect(1, TILE_TOP_CORNER_R, 28,  0,  1,  1,  7);
    FillBgTilemapBufferRect(1, TILE_LEFT_EDGE,     1,  1,  1,  2,  7);
    FillBgTilemapBufferRect(1, TILE_RIGHT_EDGE,   28,  1,  1,  2,  7);
    FillBgTilemapBufferRect(1, TILE_BOT_CORNER_L,  1,  3,  1,  1,  7);
    FillBgTilemapBufferRect(1, TILE_BOT_EDGE,      2,  3, 26,  1,  7);
    FillBgTilemapBufferRect(1, TILE_BOT_CORNER_R, 28,  3,  1,  1,  7);

    // Draw options list window frame
    FillBgTilemapBufferRect(1, TILE_TOP_CORNER_L,  1,  4,  1,  1,  7);
    FillBgTilemapBufferRect(1, TILE_TOP_EDGE,      2,  4, 26,  1,  7);
    FillBgTilemapBufferRect(1, TILE_TOP_CORNER_R, 28,  4,  1,  1,  7);
    FillBgTilemapBufferRect(1, TILE_LEFT_EDGE,     1,  5,  1, 14,  7);
    FillBgTilemapBufferRect(1, TILE_RIGHT_EDGE,   28,  5,  1, 14,  7);
    FillBgTilemapBufferRect(1, TILE_BOT_CORNER_L,  1, 19,  1,  1,  7);
    FillBgTilemapBufferRect(1, TILE_BOT_EDGE,      2, 19, 26,  1,  7);
    FillBgTilemapBufferRect(1, TILE_BOT_CORNER_R, 28, 19,  1,  1,  7);

    CopyBgTilemapBufferToVram(1);
}
