//Credits: Gamer2020, AsparagusEduardo, TheXaman, ShinyDragonHunter  [SPRITE_VIEWER_CONTROLS]
#include "global.h"
#include "battle.h"
#include "mon_idle.h"
#include "battle_anim.h"
#include "battle_gfx_sfx_util.h"
#include "bg.h"
#include "constants/rgb.h"
#include "constants/songs.h"
#include "data.h"
#include "decompress.h"
#include "event_object_movement.h"
#include "field_weather.h"
#include "gpu_regs.h"
#include "graphics.h"
#include "item.h"
#include "item_icon.h"
#include "list_menu.h"
#include "m4a.h"
#include "main.h"
#include "malloc.h"
#include "menu.h"
#include "overworld.h"
#include "palette.h"
#include "palette_util.h"
#include "pokedex.h"
#include "pokemon.h"
#include "pokemon_animation.h"
#include "pokemon_debug.h"
#include "pokemon_icon.h"
#include "reset_rtc_screen.h"
#include "scanline_effect.h"
#include "script.h"
#include "script_pokemon_util.h"
#include "sound.h"
#include "string_util.h"
#include "strings.h"
#include "task.h"
#include "text_window.h"
#include "trainer_pokemon_sprites.h"

#include "constants/items.h"
#include "constants/event_objects.h"

#include "rogue_followmon.h"
#include "rogue_timeofday.h"

#if DEBUG_POKEMON_MENU == TRUE
extern const struct BattleBackground sBattleTerrainTable[];
extern const struct CompressedSpriteSheet gSpriteSheet_EnemyShadow;
extern const struct SpriteTemplate gSpriteTemplate_EnemyShadow;
extern const struct SpritePalette sSpritePalettes_HealthBoxHealthBar[2];
extern const struct UCoords8 sBattlerCoords[][MAX_BATTLERS_COUNT] ;
static const u16 sBgColor[] = {RGB_WHITE};

static struct PokemonDebugMenu *GetStructPtr(u8 taskId)
{
    u8 *taskDataPtr = (u8 *)(&gTasks[taskId].data[0]);

    return (struct PokemonDebugMenu*)(T1_READ_PTR(taskDataPtr));
}

//BgTemplates
static const struct BgTemplate sBgTemplates[] =
{
    {
        .bg = 0,
        .charBaseIndex = 0,
        .mapBaseIndex = 24,
        .screenSize = 2,
        .paletteMode = 0,
        .priority = 0,
        .baseTile = 0
    },
    {
        .bg = 1,
        .charBaseIndex = 1,
        .mapBaseIndex = 28,
        .screenSize = 2,
        .paletteMode = 0,
        .priority = 0,
        .baseTile = 0
    },
    {
        .bg = 2,
        .charBaseIndex = 1,
        .mapBaseIndex = 30,
        .screenSize = 1,
        .paletteMode = 0,
        .priority = 1,
        .baseTile = 0
    },
   {
        .bg = 3,
        .charBaseIndex = 2,
        .mapBaseIndex = 26,
        .screenSize = 1,
        .paletteMode = 0,
        .priority = 3,
        .baseTile = 0
    },
};

// Use non-overlapping windows and non-overlapping tile ranges. The follower
// extends three tile rows above the readout, away from the back battler.
// Tile zero stays transparent for the battlefield between the panels.
static const struct WindowTemplate sPokemonDebugWindowTemplate[] =
{
    [WIN_NAME_NUMBERS] = {
        .bg = 0, .tilemapLeft = 0, .tilemapTop = 4,
        .width = 17, .height = 3, .paletteNum = 15, .baseBlock = 1,
    },
    [WIN_INSTRUCTIONS] = {
        .bg = 0, .tilemapLeft = 0, .tilemapTop = 0,
        .width = 17, .height = 4, .paletteNum = 15, .baseBlock = 1 + 17 * 3,
    },
    [WIN_READOUT] = {
        .bg = 0, .tilemapLeft = 0, .tilemapTop = 14,
        .width = 21, .height = 6, .paletteNum = 15, .baseBlock = 1 + 17 * 7,
    },
    [WIN_FOLLOWER] = {
        .bg = 0, .tilemapLeft = 21, .tilemapTop = 11,
        .width = 9, .height = 9, .paletteNum = 15, .baseBlock = 1 + 17 * 7 + 21 * 6,
    },
    DUMMY_WIN_TEMPLATE,
};

// Use the battle textbox greys on a private BG palette. A full outer  [FIELD_PALETTE_LIMITS SPRITE_VIEWER_CONTROLS]
// tile border would run offscreen at the top and left edges of BG0.
static const u16 sPreviewFrameColors[] = {
    RGB(4, 4, 4), RGB(14, 15, 17), RGB(26, 25, 26)
};

static void DrawPreviewWindow(u8 id)
{
    u32 w = sPokemonDebugWindowTemplate[id].width;
    u32 h = sPokemonDebugWindowTemplate[id].height;
    u32 *tiles = (u32 *)gWindows[id].tileData;
    u32 x, y;

    // Clear the interior by DMA. Repainting nested rectangles pixel by
    // pixel dropped D-pad presses while paging through the species list.
    // Each 4bpp tile has eight words, one per scanline, low nibble first.
    // C/D/E are outline, slate and highlight. Use the same opaque white
    // as the other panels. Keep every follower pixel at its original scale.
    FillWindowPixelBuffer(id, PIXEL_FILL(1));
    for (x = 0; x < w; x++)
    {
        u32 *top = tiles + 8 * x;
        u32 *bottom = top + 8 * w * (h - 1);
        top[0] = bottom[7] = 0xCCCCCCCC;
        top[1] = top[2] = bottom[6] = bottom[5] = 0xDDDDDDDD;
        top[3] = bottom[4] = 0xEEEEEEEE;
    }

    // Miter the corners by keeping the outermost horizontal edge intact.
    for (y = 1; y < 8 * h - 1; y++)
    {
        u32 *left = tiles + (y / 8) * w * 8 + (y % 8);
        u32 *right = left + (w - 1) * 8;
        if (y < 4 || y >= 8 * h - 4)
        {
            *left = (*left & 0xFFFFFFF0) | 0xC;
            *right = (*right & 0x0FFFFFFF) | 0xC0000000;
        }
        else
        {
            *left = (*left & 0xFFFF0000) | 0xEDDC;
            *right = (*right & 0x0000FFFF) | 0xCDDE0000;
        }
    }
}

//Lookup tables
const u8 gBackAnimNames[][23 + 1] =
{
    [BACK_ANIM_NONE]                    = _("NONE"),
    [BACK_ANIM_H_VIBRATE]               = _("H VIBRATE"),
    [BACK_ANIM_H_SLIDE]                 = _("H SLIDE"),
    [BACK_ANIM_H_SPRING]                = _("H SPRING"),
    [BACK_ANIM_H_SPRING_REPEATED]       = _("H SPRING REPEATED"),
    [BACK_ANIM_SHRINK_GROW]             = _("SHRINK GROW"),
    [BACK_ANIM_GROW]                    = _("GROW"),
    [BACK_ANIM_CIRCLE_COUNTERCLOCKWISE] = _("CIRCLE COUNTERCLOCKWISE"),
    [BACK_ANIM_H_SHAKE]                 = _("H SHAKE"),
    [BACK_ANIM_V_SHAKE]                 = _("V SHAKE"),
    [BACK_ANIM_V_SHAKE_H_SLIDE]         = _("V SHAKE H SLIDE"),
    [BACK_ANIM_V_STRETCH]               = _("V STRETCH"),
    [BACK_ANIM_H_STRETCH]               = _("H STRETCH"),
    [BACK_ANIM_GROW_STUTTER]            = _("GROW STUTTER"),
    [BACK_ANIM_V_SHAKE_LOW]             = _("V SHAKE LOW"),
    [BACK_ANIM_TRIANGLE_DOWN]           = _("TRIANGLE DOWN"),
    [BACK_ANIM_CONCAVE_ARC_LARGE]       = _("CONCAVE ARC LARGE"),
    [BACK_ANIM_CONVEX_DOUBLE_ARC]       = _("CONVEX DOUBLE ARC"),
    [BACK_ANIM_CONCAVE_ARC_SMALL]       = _("CONCAVE ARC SMALL"),
    [BACK_ANIM_DIP_RIGHT_SIDE]          = _("DIP RIGHT SIDE"),
    [BACK_ANIM_SHRINK_GROW_VIBRATE]     = _("SHRINK GROW VIBRATE"),
    [BACK_ANIM_JOLT_RIGHT]              = _("JOLT RIGHT"),
    [BACK_ANIM_SHAKE_FLASH_YELLOW]      = _("SHAKE FLASH YELLOW"),
    [BACK_ANIM_SHAKE_GLOW_RED]          = _("SHAKE GLOW RED"),
    [BACK_ANIM_SHAKE_GLOW_GREEN]        = _("SHAKE GLOW GREEN"),
    [BACK_ANIM_SHAKE_GLOW_BLUE]         = _("SHAKE GLOW BLUE"),
};
const u8 gFrontAnimNames[][34] =
{
    [ANIM_V_SQUISH_AND_BOUNCE]               = _("V SQUISH AND BOUNCE"),
    [ANIM_CIRCULAR_STRETCH_TWICE]            = _("CIRCULAR STRETCH TWICE"),
    [ANIM_H_VIBRATE]                         = _("H VIBRATE"),
    [ANIM_H_SLIDE]                           = _("H SLIDE"),
    [ANIM_V_SLIDE]                           = _("V SLIDE"),
    [ANIM_BOUNCE_ROTATE_TO_SIDES]            = _("BOUNCE ROTATE TO SIDES"),
    [ANIM_V_JUMPS_H_JUMPS]                   = _("V JUMPS H JUMPS"),
    [ANIM_ROTATE_TO_SIDES]                   = _("ROTATE TO SIDES"),
    [ANIM_ROTATE_TO_SIDES_TWICE]             = _("ROTATE TO SIDES TWICE"),
    [ANIM_GROW_VIBRATE]                      = _("GROW VIBRATE"),
    [ANIM_ZIGZAG_FAST]                       = _("ZIGZAG FAST"),
    [ANIM_SWING_CONCAVE]                     = _("SWING CONCAVE"),
    [ANIM_SWING_CONCAVE_FAST]                = _("SWING CONCAVE FAST"),
    [ANIM_SWING_CONVEX]                      = _("SWING CONVEX"),
    [ANIM_SWING_CONVEX_FAST]                 = _("SWING CONVEX FAST"),
    [ANIM_H_SHAKE]                           = _("H SHAKE"),
    [ANIM_V_SHAKE]                           = _("V SHAKE"),
    [ANIM_CIRCULAR_VIBRATE]                  = _("CIRCULAR VIBRATE"),
    [ANIM_TWIST]                             = _("TWIST"),
    [ANIM_SHRINK_GROW]                       = _("SHRINK GROW"),
    [ANIM_CIRCLE_C_CLOCKWISE]                = _("CIRCLE C CLOCKWISE"),
    [ANIM_GLOW_BLACK]                        = _("GLOW BLACK"),
    [ANIM_H_STRETCH]                         = _("H STRETCH"),
    [ANIM_V_STRETCH]                         = _("V STRETCH"),
    [ANIM_RISING_WOBBLE]                     = _("RISING WOBBLE"),
    [ANIM_V_SHAKE_TWICE]                     = _("V SHAKE TWICE"),
    [ANIM_TIP_MOVE_FORWARD]                  = _("TIP MOVE FORWARD"),
    [ANIM_H_PIVOT]                           = _("H PIVOT"),
    [ANIM_V_SLIDE_WOBBLE]                    = _("V SLIDE WOBBLE"),
    [ANIM_H_SLIDE_WOBBLE]                    = _("H SLIDE WOBBLE"),
    [ANIM_V_JUMPS_BIG]                       = _("V JUMPS BIG"),
    [ANIM_SPIN_LONG]                         = _("SPIN LONG"),
    [ANIM_GLOW_ORANGE]                       = _("GLOW ORANGE"),
    [ANIM_GLOW_RED]                          = _("GLOW RED"),
    [ANIM_GLOW_BLUE]                         = _("GLOW BLUE"),
    [ANIM_GLOW_YELLOW]                       = _("GLOW YELLOW"),
    [ANIM_GLOW_PURPLE]                       = _("GLOW PURPLE"),
    [ANIM_BACK_AND_LUNGE]                    = _("BACK AND LUNGE"),
    [ANIM_BACK_FLIP]                         = _("BACK FLIP"),
    [ANIM_FLICKER]                           = _("FLICKER"),
    [ANIM_BACK_FLIP_BIG]                     = _("BACK FLIP BIG"),
    [ANIM_FRONT_FLIP]                        = _("FRONT FLIP"),
    [ANIM_TUMBLING_FRONT_FLIP]               = _("TUMBLING FRONT FLIP"),
    [ANIM_FIGURE_8]                          = _("FIGURE 8"),
    [ANIM_FLASH_YELLOW]                      = _("FLASH YELLOW"),
    [ANIM_SWING_CONCAVE_FAST_SHORT]          = _("SWING CONCAVE FAST SHORT"),
    [ANIM_SWING_CONVEX_FAST_SHORT]           = _("SWING CONVEX FAST SHORT"),
    [ANIM_ROTATE_UP_SLAM_DOWN]               = _("ROTATE UP SLAM DOWN"),
    [ANIM_DEEP_V_SQUISH_AND_BOUNCE]          = _("DEEP V SQUISH AND BOUNCE"),
    [ANIM_H_JUMPS]                           = _("H JUMPS"),
    [ANIM_H_JUMPS_V_STRETCH]                 = _("H JUMPS V STRETCH"),
    [ANIM_ROTATE_TO_SIDES_FAST]              = _("ROTATE TO SIDES FAST"),
    [ANIM_ROTATE_UP_TO_SIDES]                = _("ROTATE UP TO SIDES"),
    [ANIM_FLICKER_INCREASING]                = _("FLICKER INCREASING"),
    [ANIM_TIP_HOP_FORWARD]                   = _("TIP HOP FORWARD"),
    [ANIM_PIVOT_SHAKE]                       = _("PIVOT SHAKE"),
    [ANIM_TIP_AND_SHAKE]                     = _("TIP AND SHAKE"),
    [ANIM_VIBRATE_TO_CORNERS]                = _("VIBRATE TO CORNERS"),
    [ANIM_GROW_IN_STAGES]                    = _("GROW IN STAGES"),
    [ANIM_V_SPRING]                          = _("V SPRING"),
    [ANIM_V_REPEATED_SPRING]                 = _("V REPEATED SPRING"),
    [ANIM_SPRING_RISING]                     = _("SPRING RISING"),
    [ANIM_H_SPRING]                          = _("H SPRING"),
    [ANIM_H_REPEATED_SPRING_SLOW]            = _("H REPEATED SPRING SLOW"),
    [ANIM_H_SLIDE_SHRINK]                    = _("H SLIDE SHRINK"),
    [ANIM_LUNGE_GROW]                        = _("LUNGE GROW"),
    [ANIM_CIRCLE_INTO_BG]                    = _("CIRCLE INTO BG"),
    [ANIM_RAPID_H_HOPS]                      = _("RAPID H HOPS"),
    [ANIM_FOUR_PETAL]                        = _("FOUR PETAL"),
    [ANIM_V_SQUISH_AND_BOUNCE_SLOW]          = _("V SQUISH AND BOUNCE SLOW"),
    [ANIM_H_SLIDE_SLOW]                      = _("H SLIDE SLOW"),
    [ANIM_V_SLIDE_SLOW]                      = _("V SLIDE SLOW"),
    // Keep long descriptions within 118 px beside the animation number.  [SPRITE_VIEWER_CONTROLS]
    // Only the display labels change. The animation IDs still index the same scripts.
    [ANIM_BOUNCE_ROTATE_TO_SIDES_SMALL]      = _("SIDE BOUNCE SMALL"),
    [ANIM_BOUNCE_ROTATE_TO_SIDES_SLOW]       = _("SIDE BOUNCE SLOW"),
    [ANIM_BOUNCE_ROTATE_TO_SIDES_SMALL_SLOW] = _("SIDE BOUNCE SMALL SLOW"),
    [ANIM_ZIGZAG_SLOW]                       = _("ZIGZAG SLOW"),
    [ANIM_H_SHAKE_SLOW]                      = _("H SHAKE SLOW"),
    [ANIM_V_SHAKE_SLOW]                      = _("V SHAKE SLOW"),
    [ANIM_TWIST_TWICE]                       = _("TWIST TWICE"),
    [ANIM_CIRCLE_C_CLOCKWISE_SLOW]           = _("CIRCLE C CLOCKWISE SLOW"),
    [ANIM_V_SHAKE_TWICE_SLOW]                = _("V SHAKE TWICE SLOW"),
    [ANIM_V_SLIDE_WOBBLE_SMALL]              = _("V SLIDE WOBBLE SMALL"),
    [ANIM_V_JUMPS_SMALL]                     = _("V JUMPS SMALL"),
    [ANIM_SPIN]                              = _("SPIN"),
    [ANIM_TUMBLING_FRONT_FLIP_TWICE]         = _("TUMBLING FRONT FLIP TWICE"),
    [ANIM_DEEP_V_SQUISH_AND_BOUNCE_TWICE]    = _("DEEP V SQUISH BOUNCE x2"),
    [ANIM_H_JUMPS_V_STRETCH_TWICE]           = _("H JUMPS V STRETCH TWICE"),
    [ANIM_V_SHAKE_BACK]                      = _("V SHAKE BACK"),
    [ANIM_V_SHAKE_BACK_SLOW]                 = _("V SHAKE BACK SLOW"),
    [ANIM_V_SHAKE_H_SLIDE_SLOW]              = _("V SHAKE H SLIDE SLOW"),
    [ANIM_V_STRETCH_BOTH_ENDS_SLOW]          = _("V STRETCH BOTH ENDS SLOW"),
    [ANIM_H_STRETCH_FAR_SLOW]                = _("H STRETCH FAR SLOW"),
    [ANIM_V_SHAKE_LOW_TWICE]                 = _("V SHAKE LOW TWICE"),
    [ANIM_H_SHAKE_FAST]                      = _("H SHAKE FAST"),
    [ANIM_H_SLIDE_FAST]                      = _("H SLIDE FAST"),
    [ANIM_H_VIBRATE_FAST]                    = _("H VIBRATE FAST"),
    [ANIM_H_VIBRATE_FASTEST]                 = _("H VIBRATE FASTEST"),
    [ANIM_V_SHAKE_BACK_FAST]                 = _("V SHAKE BACK FAST"),
    [ANIM_V_SHAKE_LOW_TWICE_SLOW]            = _("V SHAKE LOW TWICE SLOW"),
    [ANIM_V_SHAKE_LOW_TWICE_FAST]            = _("V SHAKE LOW TWICE FAST"),
    [ANIM_CIRCLE_C_CLOCKWISE_LONG]           = _("CIRCLE C CLOCKWISE LONG"),
    [ANIM_GROW_STUTTER_SLOW]                 = _("GROW STUTTER SLOW"),
    [ANIM_V_SHAKE_H_SLIDE]                   = _("V SHAKE H SLIDE"),
    [ANIM_V_SHAKE_H_SLIDE_FAST]              = _("V SHAKE H SLIDE FAST"),
    [ANIM_TRIANGLE_DOWN_SLOW]                = _("TRIANGLE DOWN SLOW"),
    [ANIM_TRIANGLE_DOWN]                     = _("TRIANGLE DOWN"),
    [ANIM_TRIANGLE_DOWN_TWICE]               = _("TRIANGLE DOWN TWICE"),
    [ANIM_GROW]                              = _("GROW"),
    [ANIM_GROW_TWICE]                        = _("GROW TWICE"),
    [ANIM_H_SPRING_FAST]                     = _("H SPRING FAST"),
    [ANIM_H_SPRING_SLOW]                     = _("H SPRING SLOW"),
    [ANIM_H_REPEATED_SPRING_FAST]            = _("H REPEATED SPRING FAST"),
    [ANIM_H_REPEATED_SPRING]                 = _("H REPEATED SPRING"),
    [ANIM_SHRINK_GROW_FAST]                  = _("SHRINK GROW FAST"),
    [ANIM_SHRINK_GROW_SLOW]                  = _("SHRINK GROW SLOW"),
    [ANIM_V_STRETCH_BOTH_ENDS]               = _("V STRETCH BOTH ENDS"),
    [ANIM_V_STRETCH_BOTH_ENDS_TWICE]         = _("V STRETCH BOTH ENDS TWICE"),
    [ANIM_H_STRETCH_FAR_TWICE]               = _("H STRETCH FAR TWICE"),
    [ANIM_H_STRETCH_FAR]                     = _("H STRETCH FAR"),
    [ANIM_GROW_STUTTER_TWICE]                = _("GROW STUTTER TWICE"),
    [ANIM_GROW_STUTTER]                      = _("GROW STUTTER"),
    [ANIM_CONCAVE_ARC_LARGE_SLOW]            = _("CONCAVE ARC LARGE SLOW"),
    [ANIM_CONCAVE_ARC_LARGE]                 = _("CONCAVE ARC LARGE"),
    [ANIM_CONCAVE_ARC_LARGE_TWICE]           = _("CONCAVE ARC LARGE TWICE"),
    [ANIM_CONVEX_DOUBLE_ARC_SLOW]            = _("CONVEX DOUBLE ARC SLOW"),
    [ANIM_CONVEX_DOUBLE_ARC]                 = _("CONVEX DOUBLE ARC"),
    [ANIM_CONVEX_DOUBLE_ARC_TWICE]           = _("CONVEX DOUBLE ARC TWICE"),
    [ANIM_CONCAVE_ARC_SMALL_SLOW]            = _("CONCAVE ARC SMALL SLOW"),
    [ANIM_CONCAVE_ARC_SMALL]                 = _("CONCAVE ARC SMALL"),
    [ANIM_CONCAVE_ARC_SMALL_TWICE]           = _("CONCAVE ARC SMALL TWICE"),
    [ANIM_H_DIP]                             = _("H DIP"),
    [ANIM_H_DIP_FAST]                        = _("H DIP FAST"),
    [ANIM_H_DIP_TWICE]                       = _("H DIP TWICE"),
    [ANIM_SHRINK_GROW_VIBRATE_FAST]          = _("SHRINK GROW VIBRATE FAST"),
    [ANIM_SHRINK_GROW_VIBRATE]               = _("SHRINK GROW VIBRATE"),
    [ANIM_SHRINK_GROW_VIBRATE_SLOW]          = _("SHRINK GROW VIBRATE SLOW"),
    [ANIM_JOLT_RIGHT_FAST]                   = _("JOLT RIGHT FAST"),
    [ANIM_JOLT_RIGHT]                        = _("JOLT RIGHT"),
    [ANIM_JOLT_RIGHT_SLOW]                   = _("JOLT RIGHT SLOW"),
    [ANIM_SHAKE_FLASH_YELLOW_FAST]           = _("SHAKE FLASH YELLOW FAST"),
    [ANIM_SHAKE_FLASH_YELLOW]                = _("SHAKE FLASH YELLOW"),
    [ANIM_SHAKE_FLASH_YELLOW_SLOW]           = _("SHAKE FLASH YELLOW SLOW"),
    [ANIM_SHAKE_GLOW_RED_FAST]               = _("SHAKE GLOW RED FAST"),
    [ANIM_SHAKE_GLOW_RED]                    = _("SHAKE GLOW RED"),
    [ANIM_SHAKE_GLOW_RED_SLOW]               = _("SHAKE GLOW RED SLOW"),
    [ANIM_SHAKE_GLOW_GREEN_FAST]             = _("SHAKE GLOW GREEN FAST"),
    [ANIM_SHAKE_GLOW_GREEN]                  = _("SHAKE GLOW GREEN"),
    [ANIM_SHAKE_GLOW_GREEN_SLOW]             = _("SHAKE GLOW GREEN SLOW"),
    [ANIM_SHAKE_GLOW_BLUE_FAST]              = _("SHAKE GLOW BLUE FAST"),
    [ANIM_SHAKE_GLOW_BLUE]                   = _("SHAKE GLOW BLUE"),
    [ANIM_SHAKE_GLOW_BLUE_SLOW]              = _("SHAKE GLOW BLUE SLOW"),
    [ANIM_SHAKE_GLOW_BLACK_SLOW]             = _("SHAKE GLOW BLACK SLOW"),
    [ANIM_SHAKE_GLOW_WHITE_SLOW]             = _("SHAKE GLOW WHITE SLOW"),
    [ANIM_SHAKE_GLOW_PURPLE_SLOW]            = _("SHAKE GLOW PURPLE SLOW"),
};
const u8 gBattleBackgroundNames[][30] =
{
    [MAP_BATTLE_SCENE_NORMAL]   = _("NORMAL                  "),
    [MAP_BATTLE_SCENE_GYM]      = _("GYM                     "),
    [MAP_BATTLE_SCENE_MAGMA]    = _("MAGMA                   "),
    [MAP_BATTLE_SCENE_AQUA]     = _("AQUA                    "),
    [MAP_BATTLE_SCENE_SIDNEY]   = _("SIDNEY                  "),
    [MAP_BATTLE_SCENE_PHOEBE]   = _("PHOEBE                  "),
    [MAP_BATTLE_SCENE_GLACIA]   = _("GLACIA                  "),
    [MAP_BATTLE_SCENE_DRAKE]    = _("DRAKE                   "),
    [MAP_BATTLE_SCENE_FRONTIER] = _("FRONTIER                "),
    [MAP_BATTLE_SCENE_LEADER]   = _("LEADER                  "),
    [MAP_BATTLE_SCENE_WALLACE]  = _("WALLACE                 "),
    [MAP_BATTLE_SCENE_GROUDON]  = _("GROUDON                 "),
    [MAP_BATTLE_SCENE_KYOGRE]   = _("KYOGRE                  "),
    [MAP_BATTLE_SCENE_RAYQUAZA] = _("RAYQUAZA                "),
};
const u8 gBattleBackgroundTerrainNames[][26] =
{
    [BATTLE_TERRAIN_GRASS]      = _("NORMAL - GRASS           "),
    [BATTLE_TERRAIN_LONG_GRASS] = _("NORMAL - LONG GRASS      "),
    [BATTLE_TERRAIN_SAND]       = _("NORMAL - SAND            "),
    [BATTLE_TERRAIN_UNDERWATER] = _("NORMAL - UNDERWATER      "),
    [BATTLE_TERRAIN_WATER]      = _("NORMAL - WATER           "),
    [BATTLE_TERRAIN_POND]       = _("NORMAL - POND            "),
    [BATTLE_TERRAIN_MOUNTAIN]   = _("NORMAL - MOUNTAIN        "),
    [BATTLE_TERRAIN_CAVE]       = _("NORMAL - CAVE            "),
    [BATTLE_TERRAIN_BUILDING]   = _("NORMAL - BUILDING        "),
    [BATTLE_TERRAIN_PLAIN]      = _("NORMAL - PLAIN           "),
};
//Function declarations
static void PrintDigitChars(struct PokemonDebugMenu *data);
static void SetUpModifyArrows(struct PokemonDebugMenu *data);
static void UpdateBattlerValue(struct PokemonDebugMenu *data);
static void ValueToCharDigits(u8 *charDigits, u32 newValue, u8 maxDigits);
static bool32 TryMoveDigit(struct PokemonDebugModifyArrows *modArrows, bool32 moveUp);
static void CB2_Debug_Runner(void);
static void ResetBGs_Debug_Menu(u16);
static void Handle_Input_Debug_Pokemon(u8);
static void Task_AnimateAfterDelay(u8 taskId);
static void ReloadPokemonSprites(struct PokemonDebugMenu *data);
static void Exit_Debug_Pokemon(u8);

// Text is printed into RAM first. Upload each finished panel once so
// intermediate clears and partially printed rows never reach the display.
static void PreviewText(u8 window, u8 font, const u8 *text, u8 x, u8 y)
{
    // Transparent glyph padding preserves the previous row and the frame.
    static const u8 colors[] = { TEXT_COLOR_TRANSPARENT, TEXT_COLOR_DARK_GRAY, TEXT_COLOR_LIGHT_GRAY };
    AddTextPrinterParameterized3(window, font, x, y, colors, TEXT_SKIP_DRAW, text);
}

static void PrintInstructionsOnWindow(struct PokemonDebugMenu *data)
{
    u8 fontId = FONT_SMALL;  /* SPRITE_VIEWER_CONTROLS */
    u8 x = 6;
    // Short key hints leave room for the icon even with the gender shortcut.
    u8 textInstructions[] = _("{START_BUTTON} Shiny\n{B_BUTTON} Exit  {A_BUTTON} Anims$");
    u8 textInstructionsGender[] = _("{START_BUTTON} Shiny {SELECT_BUTTON} M/F\n{B_BUTTON} Exit  {A_BUTTON} Anims$");
    u8 textInstructionsSubmenuOne[] = _("{START_BUTTON} Shiny\n{B_BUTTON} Back  {A_BUTTON} Position$");
    u8 textInstructionsSubmenuOneGender[] = _("{START_BUTTON} Shiny {SELECT_BUTTON} M/F\n{B_BUTTON} Back  {A_BUTTON} Position$");
    u8 textInstructionsSubmenuTwo[] = _("{START_BUTTON} Shiny\n{B_BUTTON} Back$");
    u8 textInstructionsSubmenuTwoGender[] = _("{START_BUTTON} Shiny {SELECT_BUTTON} M/F\n{B_BUTTON} Back$");


    u16 species = data->modifyArrows.currValue;

    //Instruction window
    DrawPreviewWindow(WIN_INSTRUCTIONS);
    if (data->currentSubmenu == 0)
    {
        if (SpeciesHasGenderDifferences(species))
            PreviewText(WIN_INSTRUCTIONS, fontId, textInstructionsGender, x, 2);
        else
            PreviewText(WIN_INSTRUCTIONS, fontId, textInstructions, x, 2);
    }
    else if (data->currentSubmenu == 1)
    {
        if (SpeciesHasGenderDifferences(species))
            PreviewText(WIN_INSTRUCTIONS, fontId, textInstructionsSubmenuOneGender, x, 2);
        else
            PreviewText(WIN_INSTRUCTIONS, fontId, textInstructionsSubmenuOne, x, 2);
    }
    else if (data->currentSubmenu == 2)
    {
        if (SpeciesHasGenderDifferences(species))
            PreviewText(WIN_INSTRUCTIONS, fontId, textInstructionsSubmenuTwoGender, x, 2);
        else
            PreviewText(WIN_INSTRUCTIONS, fontId, textInstructionsSubmenuTwo, x, 2);
    }
    CopyWindowToVram(WIN_INSTRUCTIONS, COPYWIN_GFX);
}

static void VBlankCB(void)
{
    LoadOam();
    ProcessSpriteCopyRequests();
    TransferPlttBuffer();
}

static void SetStructPtr(u8 taskId, void *ptr)
{
    u32 structPtr = (u32)(ptr);
    u8 *taskDataPtr = (u8 *)(&gTasks[taskId].data[0]);

    taskDataPtr[0] = structPtr >> 0;
    taskDataPtr[1] = structPtr >> 8;
    taskDataPtr[2] = structPtr >> 16;
    taskDataPtr[3] = structPtr >> 24;
}

//Digit and arrow functions
#define VAL_U16     0
static void PrintDigitChars(struct PokemonDebugMenu *data)
{
    s32 i;
    u16 species = data->modifyArrows.currValue;
    u8 text[MODIFY_DIGITS_MAX + POKEMON_NAME_LENGTH + 8];

    for (i = 0; i < data->modifyArrows.maxDigits; i++)
        text[i] = data->modifyArrows.charDigits[i];

    text[i++] = CHAR_SPACE;
    text[i++] = CHAR_HYPHEN;

    if (SpeciesHasGenderDifferences(species))
    {
        if (data->isFemale)
            text[i++] = CHAR_FEMALE;
        else
            text[i++] = CHAR_MALE;
        text[i++] = CHAR_HYPHEN;
    }

    text[i++] = CHAR_SPACE;
    StringCopy(&text[i], GetSpeciesName(species));

    DrawPreviewWindow(WIN_NAME_NUMBERS);  /* SPRITE_VIEWER_CONTROLS */
    // Keep four fixed-width digits under the cursor. The footprint starts
    // at x=115, so long names use the small font without moving the index.
    if (GetStringWidth(FONT_NORMAL, text, 0) > 105)
    {
        text[MODIFY_DIGITS_MAX] = EOS;
        PreviewText(WIN_NAME_NUMBERS, FONT_NORMAL, text, 8, 4);
        PreviewText(WIN_NAME_NUMBERS, FONT_SMALL, &text[MODIFY_DIGITS_MAX + 1], 33, 5);
    }
    else
        PreviewText(WIN_NAME_NUMBERS, FONT_NORMAL, text, 8, 4);
}

static u32 CharDigitsToValue(u8 *charDigits, u8 maxDigits)
{
    s32 i;
    u8 id = 0;
    u32 newValue = 0;
    u8 valueDigits[MODIFY_DIGITS_MAX];

    for (i = 0; i < MODIFY_DIGITS_MAX; i++)
        valueDigits[i] = charDigits[i] - CHAR_0;

    if (maxDigits >= MODIFY_DIGITS_MAX)
        newValue += valueDigits[id++] * 1000;
    if (maxDigits >= MODIFY_DIGITS_MAX - 1)
        newValue += valueDigits[id++] * 100;
    if (maxDigits >= MODIFY_DIGITS_MAX - 2)
        newValue += valueDigits[id++] * 10;
    if (maxDigits >= MODIFY_DIGITS_MAX - 3)
        newValue += valueDigits[id++];

    return newValue;
}

static void ValueToCharDigits(u8 *charDigits, u32 newValue, u8 maxDigits)
{
    s32 i;
    u8 valueDigits[MODIFY_DIGITS_MAX];
    u8 id = 0;

    if (maxDigits >= MODIFY_DIGITS_MAX)
        valueDigits[id++] = newValue / 1000;
    if (maxDigits >= MODIFY_DIGITS_MAX - 1)
        valueDigits[id++] = (newValue % 1000) / 100;
    if (maxDigits >= MODIFY_DIGITS_MAX - 2)
        valueDigits[id++] = (newValue % 100) / 10;
    if (maxDigits >= MODIFY_DIGITS_MAX - 3)
        valueDigits[id++] = newValue % 10;

    for (i = 0; i < MODIFY_DIGITS_MAX; i++)
        charDigits[i] = valueDigits[i] + CHAR_0;
}

static void SetArrowInvisibility(struct PokemonDebugMenu *data)
{
    switch (data->currentSubmenu)
    {
    case 0:
        gSprites[data->modifyArrows.arrowSpriteId[0]].invisible = FALSE;
        gSprites[data->modifyArrows.arrowSpriteId[1]].invisible = FALSE;
        gSprites[data->optionArrows.arrowSpriteId[0]].invisible = TRUE;
        gSprites[data->yPosModifyArrows.arrowSpriteId[0]].invisible = TRUE;
        break;
    case 1:
        gSprites[data->modifyArrows.arrowSpriteId[0]].invisible = TRUE;
        gSprites[data->modifyArrows.arrowSpriteId[1]].invisible = TRUE;
        gSprites[data->optionArrows.arrowSpriteId[0]].invisible = FALSE;
        gSprites[data->yPosModifyArrows.arrowSpriteId[0]].invisible = TRUE;
        break;
    case 2:
        gSprites[data->modifyArrows.arrowSpriteId[0]].invisible = TRUE;
        gSprites[data->modifyArrows.arrowSpriteId[1]].invisible = TRUE;
        gSprites[data->optionArrows.arrowSpriteId[0]].invisible = TRUE;
        gSprites[data->yPosModifyArrows.arrowSpriteId[0]].invisible = FALSE;
        break;
    }
}

static void SetUpModifyArrows(struct PokemonDebugMenu *data)
{
    data->modifyArrows.minValue = 1;
    data->modifyArrows.maxValue = NUM_SPECIES - 1;
    data->modifyArrows.maxDigits = 4;
    data->modifyArrows.modifiedValPtr = &data->currentmonId;
    data->modifyArrows.typeOfVal = VAL_U16;
    data->modifyArrows.currValue = data->currentmonId;

    data->modifyArrows.currentDigit = 0;
    ValueToCharDigits(data->modifyArrows.charDigits, data->modifyArrows.currValue, data->modifyArrows.maxDigits);
}

static bool32 TryMoveDigit(struct PokemonDebugModifyArrows *modArrows, bool32 moveUp)
{
    s32 i;
    u8 charDigits[MODIFY_DIGITS_MAX];
    u32 newValue;

    for (i = 0; i < MODIFY_DIGITS_MAX; i++)
        charDigits[i] = modArrows->charDigits[i];

    if (moveUp)
    {
        if (charDigits[modArrows->currentDigit] == CHAR_9)
        {
            charDigits[modArrows->currentDigit] = CHAR_0;
            for (i = modArrows->currentDigit - 1; i >= 0; i--)
            {
                if (charDigits[i] == CHAR_9)
                    charDigits[i] = CHAR_0;
                else
                {
                    charDigits[i]++;
                    break;
                }
            }
        }
        else
            charDigits[modArrows->currentDigit]++;
    }
    else
    {
        if (charDigits[modArrows->currentDigit] == CHAR_0)
        {
            charDigits[modArrows->currentDigit] = CHAR_9;

            for (i = modArrows->currentDigit - 1; i >= 0; i--)
            {
                if (charDigits[i] == CHAR_0)
                    charDigits[i] = CHAR_9;
                else
                {
                    charDigits[i]--;
                    break;
                }
            }
        }

        else
            charDigits[modArrows->currentDigit]--;
    }

    newValue = CharDigitsToValue(charDigits, modArrows->maxDigits);
    // There are gaps between species IDs. A disabled entry has no usable  [SPRITE_VIEWER_CONTROLS]
    // animation or sprite data, so keep stepping in the chosen direction.
    while (newValue >= modArrows->minValue && newValue <= modArrows->maxValue
        && !IsSpeciesEnabled(newValue))
        newValue = moveUp ? newValue + 1 : newValue - 1;
    if (newValue > modArrows->maxValue || newValue < modArrows->minValue)
    {
        return FALSE;
    }
    else
    {
        modArrows->currValue = newValue;
        // A skipped ID can carry into a different digit. Rebuild all four.
        ValueToCharDigits(modArrows->charDigits, newValue, modArrows->maxDigits);
        return TRUE;
    }
}

static void UpdateBattlerValue(struct PokemonDebugMenu *data)
{
    switch (data->modifyArrows.typeOfVal)
    {
    case VAL_U16:
        *(u16*)(data->modifyArrows.modifiedValPtr) = data->modifyArrows.currValue;
        break;
    }
}

//Sprite functions
static const u32 *GetMonSpritePalStructCustom(u16 species, bool8 isFemale, bool8 isShiny)
{
    if (isShiny)
    {
        if (gSpeciesInfo[species].shinyPaletteFemale != NULL && isFemale)
            return gSpeciesInfo[species].shinyPaletteFemale;
        else if (gSpeciesInfo[species].shinyPalette != NULL)
            return gSpeciesInfo[species].shinyPalette;
        else
            return gSpeciesInfo[SPECIES_NONE].shinyPalette;
    }
    else
    {
        if (gSpeciesInfo[species].paletteFemale != NULL && isFemale)
            return gSpeciesInfo[species].paletteFemale;
        else if (gSpeciesInfo[species].palette != NULL)
            return gSpeciesInfo[species].palette;
        else
            return gSpeciesInfo[SPECIES_NONE].palette;
    }
}

static void BattleLoadOpponentMonSpriteGfxCustom(u16 species, bool8 isFemale, bool8 isShiny, u8 battlerId)
{
    const void *lzPaletteData;
    u16 paletteOffset = 0x100 + battlerId * 16;;

    if (isShiny)
    {
        if (gSpeciesInfo[species].shinyPaletteFemale != NULL && isFemale)
            lzPaletteData = gSpeciesInfo[species].shinyPaletteFemale;
        else if (gSpeciesInfo[species].shinyPalette != NULL)
            lzPaletteData = gSpeciesInfo[species].shinyPalette;
        else
            lzPaletteData = gSpeciesInfo[SPECIES_NONE].shinyPalette;
    }
    else
    {
        if (gSpeciesInfo[species].paletteFemale != NULL && isFemale)
            lzPaletteData = gSpeciesInfo[species].paletteFemale;
        else if (gSpeciesInfo[species].palette != NULL)
            lzPaletteData = gSpeciesInfo[species].palette;
        else
            lzPaletteData = gSpeciesInfo[SPECIES_NONE].palette;
    }

    LZDecompressWram(lzPaletteData, gDecompressionBuffer);
    LoadPalette(gDecompressionBuffer, paletteOffset, 0x20);
    LoadPalette(gDecompressionBuffer, 0x80 + battlerId * 16, 0x20);
}

static void SetConstSpriteValues(struct PokemonDebugMenu *data)
{
    u16 species = data->currentmonId;
    data->constSpriteValues.frontPicCoords = gSpeciesInfo[species].frontPicYOffset;
    data->constSpriteValues.frontElevation = gSpeciesInfo[species].enemyMonElevation;
    data->constSpriteValues.backPicCoords = gSpeciesInfo[species].backPicYOffset;
}

static void ResetOffsetSpriteValues(struct PokemonDebugMenu *data)
{
    data->offsetsSpriteValues.offset_back_picCoords = 0;
    data->offsetsSpriteValues.offset_front_picCoords = 0;
    data->offsetsSpriteValues.offset_front_elevation = 0;
}

static u8 GetBattlerSpriteFinal_YCustom(u16 species, s8 offset_picCoords, s8 offset_elevation)
{
    // An upward edit can take the coordinate below zero. Keep it signed  [SPRITE_VIEWER_CONTROLS]
    // until the screen bounds have been applied to avoid wrapping to the bottom.
    s16 offset;
    s16 y;
    species = SanitizeSpeciesId(species);

    //FrontPicCoords
    offset = gSpeciesInfo[species].frontPicYOffset + offset_picCoords;

    //Elevation
    offset -= gSpeciesInfo[species].enemyMonElevation + offset_elevation;

    //Main position
    y = offset + sBattlerCoords[0][1].y + GetHoverGroundOffset(FALSE, species);

    if (y < 0)
        y = 0;
    if (y > DISPLAY_HEIGHT - MON_PIC_HEIGHT + 8)
        y = DISPLAY_HEIGHT - MON_PIC_HEIGHT + 8;

    return y;
}

static void UpdateShadowSpriteInvisible(struct PokemonDebugMenu *data)
{
    // Kleen | Shiny and gender changes rebuild the sprite on any page.
    // The Position page's cached defaults can still describe a previous
    // species. Use the same live elevation as the front sprite itself.
    gSprites[data->frontShadowSpriteId].invisible =
        gSpeciesInfo[data->currentmonId].enemyMonElevation + data->offsetsSpriteValues.offset_front_elevation == 0;
}

static void SpriteCB_EnemyShadowCustom(struct Sprite *shadowSprite)
{
    u8 frontSpriteId = shadowSprite->data[0];
    struct Sprite *battlerSprite = &gSprites[frontSpriteId];

    shadowSprite->x = battlerSprite->x;
    shadowSprite->x2 = battlerSprite->x2;
}

static void LoadAndCreateEnemyShadowSpriteCustom(struct PokemonDebugMenu *data, u16 species)
{
    u8 x, y;
    species = SanitizeSpeciesId(species);
    LoadCompressedSpriteSheet(&gSpriteSheet_EnemyShadow);
    LoadSpritePalette(&sSpritePalettes_HealthBoxHealthBar[0]);
    x = sBattlerCoords[0][1].x;
    y = sBattlerCoords[0][1].y + GetHoverGroundOffset(FALSE, species);

    data->frontShadowSpriteId = CreateSprite(&gSpriteTemplate_EnemyShadow, x, y + 29 + GetHoverShadowDrop(species), 0xC8);
    gSprites[data->frontShadowSpriteId].data[0] = data->frontspriteId;

    gSprites[data->frontShadowSpriteId].callback = SpriteCB_EnemyShadowCustom;
}

//Tile functions (footprints)
static void DrawFootprintCustom(u8 windowId, u16 species)
{
    // A 16x16 footprint expands to four 4bpp tiles, 32 bytes each.
    u8 footprint[32 * 4];
    const u8 *footprintGfx = gSpeciesInfo[species].footprint;
    u32 i, j, tileIdx = 0;

    // Palette index zero is transparent. Paint the paper even when a
    // species has no footprint, or the battle layer will show through.
    memset(footprint, PIXEL_FILL(1), sizeof(footprint));
    if (footprintGfx != NULL)
    {
        for (i = 0; i < 32; i++)
        {
            u8 tile = footprintGfx[i];
            for (j = 0; j < 4; j++)
            {
                // Each byte draws two pixels. Supply opaque paper in both nibbles
                // when the corresponding source bit is clear.
                u8 value = ((tile >> (2 * j)) & 1 ? 2 : 1);
                if (tile & (2 << (2 * j)))
                    value |= 0x20;
                else
                    value |= 0x10;
                footprint[tileIdx] = value;
                tileIdx++;
            }
        }
    }
    // Blit into the index window without replacing any frame or glyph tiles.
    BlitBitmapToWindow(windowId, footprint, 115, 4, 16, 16);
}

//Battle background functions
static void LoadBattleBg(u8 battleBgType, u8 battleTerrain)
{
    switch (battleBgType)
    {
    default:
    case MAP_BATTLE_SCENE_NORMAL:
        LZDecompressVram(sBattleTerrainTable[battleTerrain].tileset, (void*)(BG_CHAR_ADDR(2)));
        LZDecompressVram(sBattleTerrainTable[battleTerrain].tilemap, (void*)(BG_SCREEN_ADDR(26)));
        LoadCompressedPalette(sBattleTerrainTable[battleTerrain].palette, 0x20, 0x60);
        break;
    case MAP_BATTLE_SCENE_GYM:
        LZDecompressVram(gBattleTerrainTiles_Building, (void*)(BG_CHAR_ADDR(2)));
        LZDecompressVram(gBattleTerrainTilemap_Building, (void*)(BG_SCREEN_ADDR(26)));
        LoadCompressedPalette(gBattleTerrainPalette_BuildingGym, 0x20, 0x60);
        break;
    case MAP_BATTLE_SCENE_MAGMA:
        LZDecompressVram(gBattleTerrainTiles_Stadium, (void*)(BG_CHAR_ADDR(2)));
        LZDecompressVram(gBattleTerrainTilemap_Stadium, (void*)(BG_SCREEN_ADDR(26)));
        LoadCompressedPalette(gBattleTerrainPalette_StadiumMagma, 0x20, 0x60);
        break;
    case MAP_BATTLE_SCENE_AQUA:
        LZDecompressVram(gBattleTerrainTiles_Stadium, (void*)(BG_CHAR_ADDR(2)));
        LZDecompressVram(gBattleTerrainTilemap_Stadium, (void*)(BG_SCREEN_ADDR(26)));
        LoadCompressedPalette(gBattleTerrainPalette_StadiumAqua, 0x20, 0x60);
        break;
    case MAP_BATTLE_SCENE_SIDNEY:
        LZDecompressVram(gBattleTerrainTiles_Stadium, (void*)(BG_CHAR_ADDR(2)));
        LZDecompressVram(gBattleTerrainTilemap_Stadium, (void*)(BG_SCREEN_ADDR(26)));
        LoadCompressedPalette(gBattleTerrainPalette_StadiumSidney, 0x20, 0x60);
        break;
    case MAP_BATTLE_SCENE_PHOEBE:
        LZDecompressVram(gBattleTerrainTiles_Stadium, (void*)(BG_CHAR_ADDR(2)));
        LZDecompressVram(gBattleTerrainTilemap_Stadium, (void*)(BG_SCREEN_ADDR(26)));
        LoadCompressedPalette(gBattleTerrainPalette_StadiumPhoebe, 0x20, 0x60);
        break;
    case MAP_BATTLE_SCENE_GLACIA:
        LZDecompressVram(gBattleTerrainTiles_Stadium, (void*)(BG_CHAR_ADDR(2)));
        LZDecompressVram(gBattleTerrainTilemap_Stadium, (void*)(BG_SCREEN_ADDR(26)));
        LoadCompressedPalette(gBattleTerrainPalette_StadiumGlacia, 0x20, 0x60);
        break;
    case MAP_BATTLE_SCENE_DRAKE:
        LZDecompressVram(gBattleTerrainTiles_Stadium, (void*)(BG_CHAR_ADDR(2)));
        LZDecompressVram(gBattleTerrainTilemap_Stadium, (void*)(BG_SCREEN_ADDR(26)));
        LoadCompressedPalette(gBattleTerrainPalette_StadiumDrake, 0x20, 0x60);
        break;
    case MAP_BATTLE_SCENE_FRONTIER:
        LZDecompressVram(gBattleTerrainTiles_Building, (void*)(BG_CHAR_ADDR(2)));
        LZDecompressVram(gBattleTerrainTilemap_Building, (void*)(BG_SCREEN_ADDR(26)));
        LoadCompressedPalette(gBattleTerrainPalette_Frontier, 0x20, 0x60);
        break;
    case MAP_BATTLE_SCENE_LEADER:
        LZDecompressVram(gBattleTerrainTiles_Building, (void*)(BG_CHAR_ADDR(2)));
        LZDecompressVram(gBattleTerrainTilemap_Building, (void*)(BG_SCREEN_ADDR(26)));
        LoadCompressedPalette(gBattleTerrainPalette_BuildingLeader, 0x20, 0x60);
        break;
    case MAP_BATTLE_SCENE_WALLACE:
        LZDecompressVram(gBattleTerrainTiles_Stadium, (void*)(BG_CHAR_ADDR(2)));
        LZDecompressVram(gBattleTerrainTilemap_Stadium, (void*)(BG_SCREEN_ADDR(26)));
        LoadCompressedPalette(gBattleTerrainPalette_StadiumWallace, 0x20, 0x60);
        break;
    case MAP_BATTLE_SCENE_GROUDON:
        LZDecompressVram(gBattleTerrainTiles_Cave, (void*)(BG_CHAR_ADDR(2)));
        LZDecompressVram(gBattleTerrainTilemap_Cave, (void*)(BG_SCREEN_ADDR(26)));
        LoadCompressedPalette(gBattleTerrainPalette_Groudon, 0x20, 0x60);
        break;
    case MAP_BATTLE_SCENE_KYOGRE:
        LZDecompressVram(gBattleTerrainTiles_Water, (void*)(BG_CHAR_ADDR(2)));
        LZDecompressVram(gBattleTerrainTilemap_Water, (void*)(BG_SCREEN_ADDR(26)));
        LoadCompressedPalette(gBattleTerrainPalette_Kyogre, 0x20, 0x60);
        break;
    case MAP_BATTLE_SCENE_RAYQUAZA:
        LZDecompressVram(gBattleTerrainTiles_Building, (void*)(BG_CHAR_ADDR(2)));
        LZDecompressVram(gBattleTerrainTilemap_Building, (void*)(BG_SCREEN_ADDR(26)));
        LoadCompressedPalette(gBattleTerrainPalette_Frontier, 0x20, 0x60);
        break;
    }
}
static void UpdateMonAnimNames(u8 taskId);

static void UpdateBattleBg(u8 taskId, bool8 increment)
{
    struct PokemonDebugMenu *data = GetStructPtr(taskId);

    if (data->battleBgType == MAP_BATTLE_SCENE_NORMAL)
    {
        if (increment)
        {
            if (data->battleTerrain == BATTLE_TERRAIN_PLAIN)
                data->battleBgType += 1;
            else
                data->battleTerrain += 1;
        }
        else
        {
            if (data->battleTerrain == BATTLE_TERRAIN_GRASS)
                data->battleBgType = MAP_BATTLE_SCENE_RAYQUAZA;
            else
                data->battleTerrain -= 1;
        }
    }
    else if (data->battleBgType == MAP_BATTLE_SCENE_GYM)
    {
        if (increment)
            data->battleBgType += 1;
        else
        {
            data->battleBgType = MAP_BATTLE_SCENE_NORMAL;
            data->battleTerrain = BATTLE_TERRAIN_PLAIN;
        }
    }
    else if (data->battleBgType == MAP_BATTLE_SCENE_RAYQUAZA)
    {
        if (increment)
        {
            data->battleBgType = MAP_BATTLE_SCENE_NORMAL;
            data->battleTerrain = BATTLE_TERRAIN_GRASS;
        }
        else
            data->battleBgType -= 1;
    }
    else
    {
        if (increment)
            data->battleBgType += 1;
        else
            data->battleBgType -= 1;
    }

    // Repaint the full row when switching to a shorter terrain name.
    UpdateMonAnimNames(taskId);

    LoadBattleBg(data->battleBgType, data->battleTerrain);
}

// *******************************
// Main functions
static void ReadoutText(u8 row, u8 x, const u8 *text)  /* SPRITE_VIEWER_CONTROLS */
{
    // Match the cursor spacing on the four-row form page. The small
    // font has two transparent rows above the visible glyphs.
    PreviewText(WIN_READOUT, FONT_SMALL, text, x, 2 + row * DEBUG_ROW_HEIGHT);
}

static void PrintAnimationRow(u8 row, const u8 *button, u8 id, const u8 *name)
{
    u8 number[4];
    ConvertIntToDecimalStringN(number, id, STR_CONV_MODE_LEADING_ZEROS, 3);
    ReadoutText(row, 13, button);
    ReadoutText(row, 31, number);
    // The longest front animation name takes 113px in FONT_SMALL.
    ReadoutText(row, 49, name);
}

static void UpdateMonAnimNames(u8 taskId)
{
    struct PokemonDebugMenu *data = GetStructPtr(taskId);
    u16 species = data->currentmonId;

    DrawPreviewWindow(WIN_READOUT);  /* SPRITE_VIEWER_CONTROLS */
    PrintAnimationRow(0, COMPOUND_STRING("{L_BUTTON}"), data->animIdBack, gBackAnimNames[data->animIdBack]);
    PrintAnimationRow(1, COMPOUND_STRING("{R_BUTTON}"), data->animIdFront, gFrontAnimNames[data->animIdFront]);
    ReadoutText(2, 13, COMPOUND_STRING("BG"));
    ReadoutText(2, 49, data->battleBgType == 0 ? gBattleBackgroundTerrainNames[data->battleTerrain] : gBattleBackgroundNames[data->battleBgType]);
    if (GetSpeciesFormTable(species) != NULL)
    {
        u8 number[4];
        ConvertIntToDecimalStringN(number, GetFormIdFromFormSpeciesId(species) + 1, STR_CONV_MODE_LEFT_ALIGN, 3);
        ReadoutText(3, 13, COMPOUND_STRING("Form"));
        ReadoutText(3, 49, number);
    }
    CopyWindowToVram(WIN_READOUT, COPYWIN_GFX);
}

static void PrintPositionRow(u8 row, const u8 *label, u8 original, s8 offset)  /* SPRITE_VIEWER_CONTROLS */
{
    u8 number[6];
    ReadoutText(row, 13, label);
    ConvertIntToDecimalStringN(number, original, STR_CONV_MODE_LEFT_ALIGN, 3);
    ReadoutText(row, 85, number);
    // The offset controls stop at -original, so the displayed sum may reach zero.
    ConvertIntToDecimalStringN(number, (s32)original + offset, STR_CONV_MODE_LEFT_ALIGN, 3);
    ReadoutText(row, 131, number);
}

static void UpdateYPosOffsetText(struct PokemonDebugMenu *data)
{
    DrawPreviewWindow(WIN_READOUT);  /* SPRITE_VIEWER_CONTROLS */
    PrintPositionRow(0, COMPOUND_STRING("Back Y"), data->constSpriteValues.backPicCoords, data->offsetsSpriteValues.offset_back_picCoords);
    PrintPositionRow(1, COMPOUND_STRING("Front Y"), data->constSpriteValues.frontPicCoords, data->offsetsSpriteValues.offset_front_picCoords);
    PrintPositionRow(2, COMPOUND_STRING("Elevation"), data->constSpriteValues.frontElevation, data->offsetsSpriteValues.offset_front_elevation);
    ReadoutText(3, 76, COMPOUND_STRING("Default"));
    ReadoutText(3, 129, COMPOUND_STRING("New"));
    CopyWindowToVram(WIN_READOUT, COPYWIN_GFX);
}

static void ResetPokemonDebugWindows(void)
{
    u8 i;

    FreeAllWindowBuffers();
    InitWindows(sPokemonDebugWindowTemplate);

    // WIN_END counts real windows. The following entry is a terminator.
    for (i = 0; i < WIN_END; i++)
    {
        DrawPreviewWindow(i);
        PutWindowTilemap(i);
        CopyWindowToVram(i, COPYWIN_FULL);
    }
}

#define MALE_PERSONALITY 0xFE
#define FEMALE_PERSONALITY 0X0

void CB2_Debug_Pokemon(void)
{
    u8 taskId;
    struct PokemonDebugMenu *data;

    switch (gMain.state)
    {
        case 0:
        default:
            SetVBlankCallback(NULL);
            // A callback from the previous screen can still write scanline
            // registers while the viewer is resetting its display state.
            SetHBlankCallback(NULL);
            FreeMonSpritesGfx();
            ResetBGs_Debug_Menu(0);
            DmaFillLarge16(3, 0, (u8 *)VRAM, VRAM_SIZE, 0x1000)
            DmaClear32(3, OAM, OAM_SIZE);
            DmaClear16(3, PLTT, PLTT_SIZE);
            gMain.state = 1;
            RogueToD_SetTempDisableTimeVisuals(TRUE);
            break;
        case 1:
            ScanlineEffect_Stop();
            ResetTasks();
            ResetSpriteData();
            ResetPaletteFade();
            FreeAllSpritePalettes();
            gReservedSpritePaletteCount = 8;
            ResetAllPicSprites();
            BlendPalettes(PALETTES_ALL, 16, RGB_BLACK);
            // The border uses only the three colors in BG bank 15.  [SPRITE_VIEWER_CONTROLS]
            // Stop before OBJ bank 0 or the battler palette will change.
            LoadPalette(GetTextWindowPalette(0), BG_PLTT_ID(15), PLTT_SIZE_4BPP);
            LoadPalette(sPreviewFrameColors, BG_PLTT_ID(15) + 12, sizeof(sPreviewFrameColors));

            ResetBgsAndClearDma3BusyFlags(0);
            InitBgsFromTemplates(0, sBgTemplates, ARRAY_COUNT(sBgTemplates));
            LoadBattleBg(0, BATTLE_TERRAIN_GRASS);

            gMain.state++;
            break;
        case 2:
            ResetPokemonDebugWindows();
            gMain.state++;
            break;
        case 3:
            LoadPalette(sBgColor, 0, 2);

            SetGpuReg(REG_OFFSET_DISPCNT, DISPCNT_OBJ_ON | DISPCNT_OBJ_1D_MAP);
            ShowBg(0);
            // Only the text and terrain layers have tilemaps in this viewer.
            ShowBg(3);

            //input task handler
            taskId = CreateTask(Handle_Input_Debug_Pokemon, 0);

            data = AllocZeroed(sizeof(struct PokemonDebugMenu));
            SetStructPtr(taskId, data);

            data->currentmonId = SPECIES_BULBASAUR;
            // The very first preview and subsequent changes use the same
            // palette slots, tile layout and sprite priorities.
            SetUpModifyArrows(data);
            ReloadPokemonSprites(data);
            data->animIdBack = GetSpeciesBackAnimSet(data->currentmonId) + 1;
            data->animIdFront = gSpeciesInfo[data->currentmonId].frontAnimId;
            UpdateMonAnimNames(taskId);

            gMain.state++;
            break;
        case 4:
            EnableInterrupts(1);
            SetVBlankCallback(VBlankCB);
            SetMainCallback2(CB2_Debug_Runner);
            m4aMPlayVolumeControl(&gMPlayInfo_BGM, 0xFFFF, 0x80);
            break;
    }
}

static void CB2_Debug_Runner(void)
{
    u8 taskId;
    RunTasks();
    AnimateSprites();
    // Kleen | Reacquire the preview after input, which can reload both  [SPRITE_VIEWER_CONTROLS]
    // sprites or leave the viewer. Let L/R and delayed intros take priority.
    taskId = FindTaskIdByFunc(Handle_Input_Debug_Pokemon);
    if (taskId != TASK_NONE && gMonSpritesGfxPtr && !JOY_NEW(L_BUTTON | R_BUTTON)
     && !FuncIsActiveTask(Task_AnimateAfterDelay))
    {
        struct PokemonDebugMenu *data = GetStructPtr(taskId);
        struct Sprite *front = &gSprites[data->frontspriteId];
        struct Sprite *back = &gSprites[data->backspriteId];
        if (front->callback == SpriteCallbackDummy && back->callback == SpriteCallbackDummy
         && front->animEnded && back->animEnded)
        {
            // Kleen | Match the battle shadow for the duration of this OAM build.
            s16 offset = GetIdleShadowOffset(&gMonSpritesGfxPtr->motion[1]);  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
            struct Sprite *shadow = data->frontShadowSpriteId < MAX_SPRITES
                                  ? &gSprites[data->frontShadowSpriteId] : NULL;
            if (shadow && !front->invisible && !front->animPaused && !front->animBeginning && !gPaletteFade.active)
                shadow->x2 += offset;
            else
                shadow = NULL;
            BuildMenuMonOamBuffer(&gMonSpritesGfxPtr->motion[1], front,
                                  &gMonSpritesGfxPtr->motion[2], back);
            if (shadow)
                shadow->x2 -= offset;
        }
        else
            BuildOamBuffer();
    }
    else
        BuildOamBuffer();
    UpdatePaletteFade();
}

static void ResetBGs_Debug_Menu(u16 a)
{
    if (!(a & DISPCNT_BG0_ON))
    {
        ClearGpuRegBits(0, DISPCNT_BG0_ON);
        SetGpuReg(REG_OFFSET_BG0CNT, 0);
        SetGpuReg(REG_OFFSET_BG0HOFS, 0);
        SetGpuReg(REG_OFFSET_BG0VOFS, 0);
    }
    if (!(a & DISPCNT_BG1_ON))
    {
        ClearGpuRegBits(0, DISPCNT_BG1_ON);
        SetGpuReg(REG_OFFSET_BG1CNT, 0);
        SetGpuReg(REG_OFFSET_BG1HOFS, 0);
        SetGpuReg(REG_OFFSET_BG1VOFS, 0);
    }
    if (!(a & DISPCNT_BG2_ON))
    {
        ClearGpuRegBits(0, DISPCNT_BG2_ON);
        SetGpuReg(REG_OFFSET_BG2CNT, 0);
        SetGpuReg(REG_OFFSET_BG2HOFS, 0);
        SetGpuReg(REG_OFFSET_BG2VOFS, 0);
    }
    if (!(a & DISPCNT_BG3_ON))
    {
        ClearGpuRegBits(0, DISPCNT_BG3_ON);
        SetGpuReg(REG_OFFSET_BG3CNT, 0);
        SetGpuReg(REG_OFFSET_BG3HOFS, 0);
        SetGpuReg(REG_OFFSET_BG3VOFS, 0);
    }
    if (!(a & DISPCNT_OBJ_ON))
    {
        ClearGpuRegBits(0, DISPCNT_OBJ_ON);
        ResetSpriteData();
        FreeAllSpritePalettes();
        gReservedSpritePaletteCount = 8;
    }
}

static void ApplyOffsetSpriteValues(struct PokemonDebugMenu *data)
{
    u16 species = data->currentmonId;
    //Back
    gSprites[data->backspriteId].y = DEBUG_MON_BACK_Y + gSpeciesInfo[species].backPicYOffset + data->offsetsSpriteValues.offset_back_picCoords;
    //Front
    gSprites[data->frontspriteId].y = GetBattlerSpriteFinal_YCustom(species, data->offsetsSpriteValues.offset_front_picCoords, data->offsetsSpriteValues.offset_front_elevation);

    UpdateShadowSpriteInvisible(data);
}

static void UpdateSubmenuOneOptionValue(u8 taskId, bool8 increment)
{
    struct PokemonDebugMenu *data = GetStructPtr(taskId);
    u8 option = data->submenuYpos[1];

    switch (option)
    {
    case 0:
        if (increment)
        {
            if (data->animIdBack >= BACK_ANIM_SHAKE_GLOW_BLUE)
                data->animIdBack = 1;
            else
                data->animIdBack += 1;
        }
        else
        {
            if (data->animIdBack <= 1)
                data->animIdBack = BACK_ANIM_SHAKE_GLOW_BLUE;
            else
                data->animIdBack -= 1;
        }
        UpdateMonAnimNames(taskId);
        break;
    case 1:
        if (increment)
        {
            if (data->animIdFront >= ANIM_SHAKE_GLOW_PURPLE_SLOW)
                data->animIdFront = 0;
            else
                data->animIdFront += 1;
            }
        else
        {
            if (data->animIdFront <= 0)
                data->animIdFront = ANIM_SHAKE_GLOW_PURPLE_SLOW;
            else
                data->animIdFront -= 1;
        }
        UpdateMonAnimNames(taskId);
        break;
    case 2:
        UpdateBattleBg(taskId, increment);
        break;
    case 3:
        if (GetSpeciesFormTable(data->currentmonId) != NULL)
        {
            struct PokemonDebugModifyArrows *modArrows = &data->modifyArrows;
            u8 formId = GetFormIdFromFormSpeciesId(data->currentmonId);
            const u16 *formTable = GetSpeciesFormTable(data->currentmonId);
            if (increment)
            {
                if (formTable[formId + 1] != FORM_SPECIES_END)
                    modArrows->currValue = GetFormSpeciesId(data->currentmonId, formId + 1);
                else
                    modArrows->currValue = formTable[0];
            }
            else
            {
                if (formTable[formId] == formTable[0])
                {
                    u8 lastForm;
                    for (lastForm = 0; formTable[lastForm] != FORM_SPECIES_END; lastForm++)
                    {
                        if (formTable[lastForm + 1] == FORM_SPECIES_END)
                            break;
                    }
                    modArrows->currValue = formTable[lastForm];
                }
                else
                    modArrows->currValue = GetFormSpeciesId(data->currentmonId, formId - 1);
            }
            if (!SpeciesHasGenderDifferences(modArrows->currValue))
                data->isFemale = FALSE;
            data->animIdBack = GetSpeciesBackAnimSet(modArrows->currValue) + 1;
            data->animIdFront = gSpeciesInfo[modArrows->currValue].frontAnimId;
            ResetOffsetSpriteValues(data);

            UpdateBattlerValue(data);
            ReloadPokemonSprites(data);
            UpdateMonAnimNames(taskId);
            VBlankIntrWait();
            PlaySE(SE_DEX_SCROLL);
        }
        break;
    default:
        break;
    }
}

static void UpdateSubmenuTwoOptionValue(u8 taskId, bool8 increment)
{
    struct PokemonDebugMenu *data = GetStructPtr(taskId);
    u16 species = data->currentmonId;
    u8 option = data->submenuYpos[2];
    s8 offset;
    u8 y;

    switch (option)
    {
    case 0: //Back picCoords
        offset = data->offsetsSpriteValues.offset_back_picCoords;
        if (increment)
        {
            if (offset == MAX_Y_OFFSET)
                offset = -data->constSpriteValues.backPicCoords;
            else
                offset += 1;
        }
        else
        {
            if (offset == -data->constSpriteValues.backPicCoords)
                offset = MAX_Y_OFFSET;
            else
                offset -= 1;
        }
        data->offsetsSpriteValues.offset_back_picCoords = offset;
        gSprites[data->backspriteId].y = DEBUG_MON_BACK_Y + gSpeciesInfo[species].backPicYOffset + offset;
        break;
    case 1: //Front picCoords
        offset = data->offsetsSpriteValues.offset_front_picCoords;
        if (increment)
        {
            if (offset == MAX_Y_OFFSET)
                offset = -data->constSpriteValues.frontPicCoords;
            else
                offset += 1;
        }
        else
        {
            if (offset == -data->constSpriteValues.frontPicCoords)
                offset = MAX_Y_OFFSET;
            else
                offset -= 1;
        }
        data->offsetsSpriteValues.offset_front_picCoords = offset;
        y = GetBattlerSpriteFinal_YCustom(species, offset, data->offsetsSpriteValues.offset_front_elevation);
        gSprites[data->frontspriteId].y = y;
        break;
    case 2: //Front elevation
        offset = data->offsetsSpriteValues.offset_front_elevation;
        if (increment)
        {
            if (offset == MAX_Y_OFFSET)
                offset = -data->constSpriteValues.frontElevation;
            else
                offset += 1;
        }
        else
        {
            if (offset == -data->constSpriteValues.frontElevation)
                offset = MAX_Y_OFFSET;
            else
                offset -= 1;
        }
        data->offsetsSpriteValues.offset_front_elevation = offset;
        y = GetBattlerSpriteFinal_YCustom(species, data->offsetsSpriteValues.offset_front_picCoords, offset);
        gSprites[data->frontspriteId].y = y;
        UpdateShadowSpriteInvisible(data);
        break;
    }

    UpdateYPosOffsetText(data);
}

#define READ_PTR_FROM_TASK(taskId, dataId)                      \
    (void *)(                                                   \
    ((u16)(gTasks[taskId].data[dataId]) |                       \
    ((u16)(gTasks[taskId].data[dataId + 1]) << 16)))

#define STORE_PTR_IN_TASK(ptr, taskId, dataId)                 \
{                                                              \
    gTasks[taskId].data[dataId] = (u32)(ptr);                  \
    gTasks[taskId].data[dataId + 1] = (u32)(ptr) >> 16;        \
}

#define sAnimId    data[2]
#define sAnimDelay data[3]

static void Task_AnimateAfterDelay(u8 taskId)
{
    if (--gTasks[taskId].sAnimDelay == 0)
    {
        LaunchAnimationTaskForFrontSprite(READ_PTR_FROM_TASK(taskId, 0), gTasks[taskId].sAnimId);
        DestroyTask(taskId);
    }
}

// Delayed intros hold raw sprite pointers too. Cancel them before a species,  [SPRITE_VIEWER_CONTROLS]
// form, gender or palette change and before handing control back to the field.
static void StopSpritePreviews(struct PokemonDebugMenu *data)
{
    u8 delay = FindTaskIdByFunc(Task_AnimateAfterDelay);
    if (delay != TASK_NONE)
        DestroyTask(delay);
    CancelDebugMonAnimation(&gSprites[data->frontspriteId]);
    CancelDebugMonAnimation(&gSprites[data->backspriteId]);
}

static bool32 PreviewPagePressed(u16 keys)
{
    // Kleen | With L=A, ReadKeys adds A to the same L press. L has a
    // dedicated action here, including when a preview is already playing.
    return (keys & (A_BUTTON | L_BUTTON)) == A_BUTTON;
}

static void StartBackPreview(struct Sprite *back, u8 animId)
{
    // Kleen | WaitAnimEnd sets the dummy callback one frame before the
    // animation task restores data[0]. A second L on that frame would
    // treat a slide duration (e.g. 40) as an index into the battler array.
    // Reestablish the viewer's original slot before the nature lookup.
    back->data[0] = 0;
    if (gBattlerPartyIndexes[0] < PARTY_SIZE)
        LaunchAnimationTaskForBackSprite(back, animId - 1);
}

#if TESTING
bool32 Debug_TestSpriteViewer(void)
{
    struct PokemonDebugMenu data = {.currentmonId = SPECIES_BULBASAUR};
    struct Sprite back = {0};
    u16 oldSlot = gBattlerPartyIndexes[0];
    s16 oldY = gSprites[0].y;
    bool32 hidden = gSprites[0].invisible;
    u8 before = GetTaskCount();
    bool32 ok;

    // Keep the viewer on the index page and deliberately leave the old
    // species' elevation cached while changing the effective height.
    data.constSpriteValues.frontElevation = 4;
    ApplyOffsetSpriteValues(&data);
    ok = gSprites[0].invisible;
    data.offsetsSpriteValues.offset_front_elevation = 1;
    ApplyOffsetSpriteValues(&data);
    ok &= !gSprites[0].invisible;
    gSprites[0].y = oldY;
    gSprites[0].invisible = hidden;

    gBattlerPartyIndexes[0] = 0;
    back.data[0] = 40;
    StartBackPreview(&back, BACK_ANIM_H_SLIDE);
    ok &= GetTaskCount() == before + 1;
    CancelDebugMonAnimation(&back);
    gBattlerPartyIndexes[0] = oldSlot;
    return ok && !back.data[0] && PreviewPagePressed(A_BUTTON) && !PreviewPagePressed(L_BUTTON | A_BUTTON);
}
#endif

static void Handle_Input_Debug_Pokemon(u8 taskId)
{
    struct PokemonDebugMenu *data = GetStructPtr(taskId);
    struct Sprite *Frontsprite = &gSprites[data->frontspriteId];
    struct Sprite *Backsprite = &gSprites[data->backspriteId];

    // Restore the resting poses before L/R starts the preview. Neither  [SPRITE_VIEWER_CONTROLS]
    // side should idle while an intro or its delay task owns the display.
    bool32 paused = JOY_NEW(L_BUTTON | R_BUTTON) || FuncIsActiveTask(Task_AnimateAfterDelay)
        || Frontsprite->callback != SpriteCallbackDummy || Backsprite->callback != SpriteCallbackDummy
        || !Frontsprite->animEnded || !Backsprite->animEnded;
    UpdateMenuMonIdle(&gMonSpritesGfxPtr->idle[1], Frontsprite, TRUE, paused);  /* IDLE_PLAYBACK */
    UpdateMenuMonIdle(&gMonSpritesGfxPtr->idle[2], Backsprite, FALSE, paused);

    if (JOY_NEW(L_BUTTON)  && (Backsprite->callback == SpriteCallbackDummy))
    {
        PlayCryInternal(data->currentmonId, 0, 120, 10, 0);
        StartBackPreview(Backsprite, data->animIdBack);
    }
    // During a delayed intro the sprite callback is still idle. Check
    // the timer too, or pressing R twice queues a second intro.
    if (JOY_NEW(R_BUTTON) && Frontsprite->callback == SpriteCallbackDummy && !FuncIsActiveTask(Task_AnimateAfterDelay))
    {
        PlayCryInternal(data->currentmonId, 0, 120, 10, 0);
        if (HasTwoFramesAnimation(data->currentmonId))
            StartSpriteAnim(Frontsprite, 1);

        if (gSpeciesInfo[data->currentmonId].frontAnimDelay != 0)
        {
            // Animation has delay, start delay task
            u8 taskId = CreateTask(Task_AnimateAfterDelay, 0);
            STORE_PTR_IN_TASK(Frontsprite, taskId, 0);
            gTasks[taskId].sAnimId = data->animIdFront;
            gTasks[taskId].sAnimDelay = gSpeciesInfo[data->currentmonId].frontAnimDelay;
        }
        else
        {
            // No delay, start animation
            LaunchAnimationTaskForFrontSprite(Frontsprite, data->animIdFront);
        }
    }

    if (JOY_NEW(START_BUTTON))
    {
        data->isShiny = !data->isShiny;

        if(data->isShiny)
            PlaySE(SE_SHINY);

        ReloadPokemonSprites(data);
    }
    if (JOY_NEW(SELECT_BUTTON) && SpeciesHasGenderDifferences(data->currentmonId))
    {
        data->isFemale = !data->isFemale;
        UpdateBattlerValue(data);
        ReloadPokemonSprites(data);
        VBlankIntrWait();
        PlaySE(SE_DEX_SCROLL);
    }

    // Dispatch the key to one page only. Independent checks would send
    // the same A press to the submenu that was just opened.
    if (data->currentSubmenu == 0)
    {
        if (PreviewPagePressed(gMain.newKeys))
        {
            data->currentSubmenu = 1;
            SetArrowInvisibility(data);
            PrintInstructionsOnWindow(data);
        }
        else if (JOY_NEW(B_BUTTON))
        {
            BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 0x10, RGB_BLACK);
            gTasks[taskId].func = Exit_Debug_Pokemon;
            PlaySE(SE_PC_OFF);
        }
        else if (JOY_NEW(DPAD_DOWN))
        {
            if (TryMoveDigit(&data->modifyArrows, FALSE))
            {
                data->isFemale = FALSE;
                UpdateBattlerValue(data);
                // Position edits belong to the old species. Clear them before
                // drawing the new one so even the first frame uses its own offsets.
                ResetOffsetSpriteValues(data);
                ReloadPokemonSprites(data);
                data->animIdBack = GetSpeciesBackAnimSet(data->currentmonId) + 1;
                data->animIdFront = gSpeciesInfo[data->currentmonId].frontAnimId;
                UpdateMonAnimNames(taskId);
            }
            PlaySE(SE_DEX_SCROLL);
            VBlankIntrWait();
        }
        else if (JOY_NEW(DPAD_UP))
        {
            if (TryMoveDigit(&data->modifyArrows, TRUE))
            {
                data->isFemale = FALSE;
                UpdateBattlerValue(data);
                ResetOffsetSpriteValues(data);
                ReloadPokemonSprites(data);
                data->animIdBack = GetSpeciesBackAnimSet(data->currentmonId) + 1;
                data->animIdFront = gSpeciesInfo[data->currentmonId].frontAnimId;
                UpdateMonAnimNames(taskId);
            }

            PlaySE(SE_DEX_SCROLL);
        }
        else if (JOY_NEW(DPAD_LEFT))
        {
            if (data->modifyArrows.currentDigit != 0)
            {
                data->modifyArrows.currentDigit--;
                gSprites[data->modifyArrows.arrowSpriteId[0]].x2 -= 6;
                gSprites[data->modifyArrows.arrowSpriteId[1]].x2 -= 6;
            }
        }
        else if (JOY_NEW(DPAD_RIGHT))
        {
            if (data->modifyArrows.currentDigit != (data->modifyArrows.maxDigits - 1))
            {
                data->modifyArrows.currentDigit++;
                gSprites[data->modifyArrows.arrowSpriteId[0]].x2 += 6;
                gSprites[data->modifyArrows.arrowSpriteId[1]].x2 += 6;
            }
        }

    }
    else if (data->currentSubmenu == 1) //Animations
    {
        if (PreviewPagePressed(gMain.newKeys))
        {
            data->currentSubmenu = 2;
            PrintInstructionsOnWindow(data);
            SetArrowInvisibility(data);
            SetConstSpriteValues(data);
            UpdateYPosOffsetText(data);
        }
        else if (JOY_NEW(B_BUTTON))
        {
            data->currentSubmenu = 0;
            if (data->submenuYpos[1] == 3)
            {
                data->submenuYpos[1] = 2;
                data->optionArrows.currentDigit = data->submenuYpos[1];
                gSprites[data->optionArrows.arrowSpriteId[0]].y = OPTIONS_ARROW_Y + data->optionArrows.currentDigit * DEBUG_ROW_HEIGHT;
            }
            SetArrowInvisibility(data);
            PrintInstructionsOnWindow(data);
        }
        else if (JOY_NEW(DPAD_DOWN))
        {
            data->submenuYpos[1] += 1;
            if (data->submenuYpos[1] >= 3)
            {
                if ((GetSpeciesFormTable(data->currentmonId) == NULL) || (data->submenuYpos[1] >= 4))
                    data->submenuYpos[1] = 0;
            }
            data->optionArrows.currentDigit = data->submenuYpos[1];
            gSprites[data->optionArrows.arrowSpriteId[0]].y = OPTIONS_ARROW_Y + data->optionArrows.currentDigit * DEBUG_ROW_HEIGHT;
        }
        else if (JOY_NEW(DPAD_UP))
        {
            if (data->submenuYpos[1] == 0)
            {
                if (GetSpeciesFormTable(data->currentmonId) != NULL)
                    data->submenuYpos[1] = 3;
                else
                    data->submenuYpos[1] = 2;
            }
            else
                data->submenuYpos[1] -= 1;

            data->optionArrows.currentDigit = data->submenuYpos[1];
            gSprites[data->optionArrows.arrowSpriteId[0]].y = OPTIONS_ARROW_Y + data->optionArrows.currentDigit * DEBUG_ROW_HEIGHT;
        }
        else if (JOY_NEW(DPAD_LEFT))
        {
            UpdateSubmenuOneOptionValue(taskId, FALSE);
        }
        else if (JOY_NEW(DPAD_RIGHT))
        {
            UpdateSubmenuOneOptionValue(taskId, TRUE);
        }
    }
    else if (data->currentSubmenu == 2) //Position
    {
        if (JOY_NEW(B_BUTTON))
        {
            data->currentSubmenu = 1;

            SetArrowInvisibility(data);
            PrintInstructionsOnWindow(data);
            UpdateMonAnimNames(taskId);
        }
        else if (JOY_NEW(DPAD_DOWN))
        {
            data->submenuYpos[2] += 1;
            if (data->submenuYpos[2] >= 3)
                data->submenuYpos[2] = 0;

            data->yPosModifyArrows.currentDigit = data->submenuYpos[2];
            gSprites[data->yPosModifyArrows.arrowSpriteId[0]].y = OPTIONS_ARROW_Y + data->yPosModifyArrows.currentDigit * DEBUG_ROW_HEIGHT;
        }
        else if (JOY_NEW(DPAD_UP))
        {
            if (data->submenuYpos[2] == 0)
                    data->submenuYpos[2] = 2;
            else
                data->submenuYpos[2] -= 1;

            data->yPosModifyArrows.currentDigit = data->submenuYpos[2];
            gSprites[data->yPosModifyArrows.arrowSpriteId[0]].y = OPTIONS_ARROW_Y + data->yPosModifyArrows.currentDigit * DEBUG_ROW_HEIGHT;
        }
        else if (JOY_NEW(DPAD_LEFT))
        {
            UpdateSubmenuTwoOptionValue(taskId, FALSE);
        }
        else if (JOY_NEW(DPAD_RIGHT))
        {
            UpdateSubmenuTwoOptionValue(taskId, TRUE);
        }
    }
}
#undef sDelay
#undef sAnimId

static void CreateFollowerPreview(struct PokemonDebugMenu *data)  /* SPRITE_VIEWER_CONTROLS */
{
    // FollowMon_SetGraphics borrows a persistent map variable. Only template
    // creation and palette lookup require it, so restore it immediately even
    // if this form has no overworld art. The field may have a wild spawn here.
    u16 previous = FollowMon_GetGraphics(0);
    FollowMon_SetGraphics(0, data->currentmonId, data->isShiny);
    data->overworldSpriteId = MAX_SPRITES;
    // Slot zero is the partner. The first map follower uses palette slot one.
    if (FollowMon_GetGraphicsForPalSlot(1) != NULL)
        data->overworldSpriteId = CreateObjectGraphicsSprite(OBJ_EVENT_GFX_FOLLOW_MON_0,
            SpriteCallbackDummy, DEBUG_OVERWORLD_X, DEBUG_OVERWORLD_Y, 0);
    FollowMon_SetGraphicsRaw(0, previous);

    DrawPreviewWindow(WIN_FOLLOWER);
    if (data->overworldSpriteId != MAX_SPRITES)
    {
        struct Sprite *sprite = &gSprites[data->overworldSpriteId];
        // Draw the complete frame at 1:1, including 64x64 Reshiram and
        // Kyurem. Affine shrinking skipped entire rows and columns. The
        // field-only layering pieces are unnecessary over a single panel.
        sprite->subspriteMode = SUBSPRITES_OFF;
        sprite->oam.priority = 0;
    }
    else
        PreviewText(WIN_FOLLOWER, FONT_SMALL, COMPOUND_STRING("No sprite"), 15, 29);
    CopyWindowToVram(WIN_FOLLOWER, COPYWIN_GFX);
}

static void ReloadPokemonSprites(struct PokemonDebugMenu *data)
{
    const u32 *palette;
    u16 species = data->currentmonId;
    s16 offset_y;
    u32 personality = (species == SPECIES_UNOWN || data->isFemale) ? FEMALE_PERSONALITY : MALE_PERSONALITY;
    u8 front_x = sBattlerCoords[0][1].x;
    u8 front_y;

    if (gMonSpritesGfxPtr != NULL)
        StopSpritePreviews(data);
    FreeMonSpritesGfx();
    ResetSpriteData();
    ResetPaletteFade();
    FreeAllSpritePalettes();
    // FreeAllSpritePalettes resets this count. Reserve the battler slots on
    // every refresh so icons, arrows and shadows cannot claim them.
    gReservedSpritePaletteCount = 8;
    ResetAllPicSprites();
    FreeMonIconPalettes();

    AllocateMonSpritesGfx();
    LoadMonIconPaletteGender(species, (data->isFemale ? MON_FEMALE : MON_MALE));

    // Form cycling can change the species number without a digit key.
    ValueToCharDigits(data->modifyArrows.charDigits, species, data->modifyArrows.maxDigits);
    PrintDigitChars(data);
    PrintInstructionsOnWindow(data);

    //Palettes
    palette = GetMonSpritePalStructCustom(species, data->isFemale, data->isShiny);
    LoadCompressedSpritePaletteWithTag(palette, species);
    //Front
    HandleLoadSpecialPokePic(TRUE, gMonSpritesGfxPtr->sprites.ptr[1], species, personality, (data->isFemale ? MON_FEMALE : MON_MALE));  /* SPRITE_VIEWER_CONTROLS */
    InitMonIdle(&gMonSpritesGfxPtr->idle[1], gMonSpritesGfxPtr->sprites.ptr[1], species,  /* IDLE_PLAYBACK */
                data->isFemale ? MON_FEMALE : MON_MALE, TRUE, personality);
    if (gMonSpritesGfxPtr->idle[1].enabled)
        InitIdleMotion(&gMonSpritesGfxPtr->motion[1], species, TRUE, data->isFemale ? MON_FEMALE : MON_MALE);  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
    BattleLoadOpponentMonSpriteGfxCustom(species, data->isFemale, data->isShiny, 1);
    SetMultiuseSpriteTemplateToPokemon(species, 1);
    gMultiuseSpriteTemplate.paletteTag = species;
    front_y = GetBattlerSpriteFinal_YCustom(species, 0, 0);
    data->frontspriteId = CreateSprite(&gMultiuseSpriteTemplate, front_x, front_y, 0);
    gSprites[data->frontspriteId].oam.paletteNum = 1;
    gSprites[data->frontspriteId].callback = SpriteCallbackDummy;
    //Front Shadow
    LoadAndCreateEnemyShadowSpriteCustom(data, species);

    //Back
    HandleLoadSpecialPokePic(FALSE, gMonSpritesGfxPtr->sprites.ptr[2], species, personality, (data->isFemale ? MON_FEMALE : MON_MALE));  /* SPRITE_VIEWER_CONTROLS */
    InitMonIdle(&gMonSpritesGfxPtr->idle[2], gMonSpritesGfxPtr->sprites.ptr[2], species,  /* IDLE_PLAYBACK */
                data->isFemale ? MON_FEMALE : MON_MALE, FALSE, personality);
    if (gMonSpritesGfxPtr->idle[2].enabled)
        InitIdleMotion(&gMonSpritesGfxPtr->motion[2], species, FALSE, data->isFemale ? MON_FEMALE : MON_MALE);  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
    BattleLoadOpponentMonSpriteGfxCustom(species, data->isFemale, data->isShiny, 5);
    SetMultiuseSpriteTemplateToPokemon(species, 2);
    offset_y = gSpeciesInfo[species].backPicYOffset;
    data->backspriteId = CreateSprite(&gMultiuseSpriteTemplate, DEBUG_MON_BACK_X, DEBUG_MON_BACK_Y + offset_y, 0);
    gSprites[data->backspriteId].oam.paletteNum = 5;
    gSprites[data->backspriteId].callback = SpriteCallbackDummy;
    // Put both battlers behind the opaque UI but in front of the terrain.  [SPRITE_VIEWER_CONTROLS]
    gSprites[data->backspriteId].oam.priority = 1;
    gSprites[data->frontspriteId].oam.priority = 1;
    gSprites[data->frontShadowSpriteId].oam.priority = 1;
    ApplyOffsetSpriteValues(data);

    //Icon Sprite
    // The icon needs the same gender and shiny choice as the battlers.
    data->iconspriteId = CreateMonIconWithShiny(species, SpriteCB_MonIcon, DEBUG_ICON_X, DEBUG_ICON_Y, 4, personality, (data->isFemale ? MON_FEMALE : MON_MALE), data->isShiny);
    gSprites[data->iconspriteId].oam.priority = 0;

    CreateFollowerPreview(data);

    //Modify Arrows
    LoadSpritePalette(&gSpritePalette_Arrow);
    data->modifyArrows.arrowSpriteId[0] = CreateSprite(&gSpriteTemplate_Arrow, MODIFY_DIGITS_ARROW_X + (data->modifyArrows.currentDigit * 6), MODIFY_DIGITS_ARROW1_Y, 0);
    data->modifyArrows.arrowSpriteId[1] = CreateSprite(&gSpriteTemplate_Arrow, MODIFY_DIGITS_ARROW_X + (data->modifyArrows.currentDigit * 6), MODIFY_DIGITS_ARROW2_Y, 0);
    gSprites[data->modifyArrows.arrowSpriteId[1]].animNum = 1;

    //Option Arrow
    LoadSpritePalette(&gSpritePalette_Arrow);
    data->optionArrows.arrowSpriteId[0] = CreateSprite(&gSpriteTemplate_Arrow, OPTIONS_ARROW_1_X, OPTIONS_ARROW_Y + data->optionArrows.currentDigit * DEBUG_ROW_HEIGHT, 0);
    gSprites[data->optionArrows.arrowSpriteId[0]].animNum = 2;

    //Y Pos Modify Arrow
    LoadSpritePalette(&gSpritePalette_Arrow);
    data->yPosModifyArrows.arrowSpriteId[0] = CreateSprite(&gSpriteTemplate_Arrow, OPTIONS_ARROW_1_X, OPTIONS_ARROW_Y + data->yPosModifyArrows.currentDigit * DEBUG_ROW_HEIGHT, 0);
    gSprites[data->yPosModifyArrows.arrowSpriteId[0]].animNum = 2;

    //Arrow invisibility
    SetArrowInvisibility(data);

    //Footprint
    DrawFootprintCustom(WIN_NAME_NUMBERS, species);
    CopyWindowToVram(WIN_NAME_NUMBERS, COPYWIN_GFX);
}

static void Exit_Debug_Pokemon(u8 taskId)
{
    if (!gPaletteFade.active)
    {
        struct PokemonDebugMenu *data = GetStructPtr(taskId);
        // The sprite viewer can also be opened directly from the field.  [SPRITE_VIEWER_CONTROLS]
        // Stop display callbacks before releasing the graphics they use.
        SetVBlankCallback(NULL);
        SetHBlankCallback(NULL);
        StopSpritePreviews(data);
        DestroyTask(taskId);
        ResetSpriteData();
        FreeAllWindowBuffers();
        FreeMonSpritesGfx();
        Free(data);
        SetMainCallback2(CB2_ReturnToFieldWithOpenMenu);
        RogueToD_SetTempDisableTimeVisuals(FALSE);
        m4aMPlayVolumeControl(&gMPlayInfo_BGM, TRACKS_ALL, 0x100);
    }
}

#endif
