#include "global.h"
#include "battle_tweaks.h"
#include "innate_options.h"
#include "main.h"
#include "battle_main.h"
#include "battle_z_move.h"
#include "config/za_megas.h"
#include "constants/abilities.h"
#include "constants/form_change_types.h"
#include "battle.h"
#include "mon_idle.h"
#include "data.h"
#include "event_data.h"
#include "field_effect.h"
#include "field_specials.h"
#include "item.h"
#include "list_menu.h"
#include "malloc.h"
#include "menu.h"
#include "menu_helpers.h"
#include "palette.h"
#include "party_menu.h"
#include "pokemon_summary_screen.h"
#include "script.h"
#include "script_menu.h"
#include "sound.h"
#include "string_util.h"
#include "strings.h"
#include "task.h"
#include "text.h"
#include "text_window.h"
#include "constants/field_specials.h"
#include "constants/items.h"
#include "constants/rgb.h"
#include "constants/script_menu.h"
#include "constants/songs.h"

#include "rogue_controller.h"
#include "rogue_gifts.h"
#include "rogue_hub.h"
#include "rogue_pokedex.h"

#include "data/script_menu.h"

static EWRAM_DATA u8 sProcessInputDelay = 0;  /* UNIQUE_PC_MENU */

static u8 sLilycoveSSTidalSelections[SSTIDAL_SELECTION_COUNT];

static void Task_HandleMultichoiceInput(u8 taskId);
static void Task_HandleYesNoInput(u8 taskId);
static void Task_HandleMultichoiceGridInput(u8 taskId);
static void DrawMultichoiceMenu(u8 left, u8 top, u8 multichoiceId, bool8 ignoreBPress, u8 cursorPos);
static void InitMultichoiceCheckWrap(bool8 ignoreBPress, u8 count, u8 windowId, u8 multichoiceId);
static void DrawLinkServicesMultichoiceMenu(u8 multichoiceId);
static void CreatePCMultichoice(void);
static void CreateLilycoveSSTidalMultichoice(void);
static bool8 IsPicboxClosed(void);
static void CreateStartMenuForPokenavTutorial(void);
static void InitMultichoiceNoWrap(bool8 ignoreBPress, u8 unusedCount, u8 windowId, u8 multichoiceId);

bool8 ScriptMenu_Multichoice(u8 left, u8 top, u8 multichoiceId, bool8 ignoreBPress)
{
    if (FuncIsActiveTask(Task_HandleMultichoiceInput) == TRUE)
    {
        return FALSE;
    }
    else
    {
        gSpecialVar_Result = 0xFF;
        DrawMultichoiceMenu(left, top, multichoiceId, ignoreBPress, 0);
        return TRUE;
    }
}

static void MultichoiceLists_GetList(u8 list, struct MenuAction* dest, u8* outCount)
{
    if(list >= MULTI_DYNAMIC_CALLBACK_START)
    {
        sMultichoiceCallback[list](dest, outCount, MULTICHOICE_LIST_CAPACITY);
    }
    else
    {
        u8 count;
        count = sMultichoiceLists[list].count;
        memcpy(dest, sMultichoiceLists[list].list, sizeof(struct MenuAction) * count);

        *outCount = count;
    }
}

u8 ScriptMenu_MultichoiceLength(u8 multichoiceId)
{
    u8 count;
    struct MenuAction actions[MULTICHOICE_LIST_CAPACITY];
    MultichoiceLists_GetList(multichoiceId, &actions[0], &count);
    return count;
}

bool8 ScriptMenu_MultichoiceWithDefault(u8 left, u8 top, u8 multichoiceId, bool8 ignoreBPress, u8 defaultChoice)
{
    if (FuncIsActiveTask(Task_HandleMultichoiceInput) == TRUE)
    {
        return FALSE;
    }
    else
    {
        gSpecialVar_Result = 0xFF;
        DrawMultichoiceMenu(left, top, multichoiceId, ignoreBPress, defaultChoice);
        return TRUE;
    }
}

static u16 UNUSED GetLengthWithExpandedPlayerName(const u8 *str)
{
    u16 length = 0;

    while (*str != EOS)
    {
        if (*str == PLACEHOLDER_BEGIN)
        {
            str++;
            if (*str == PLACEHOLDER_ID_PLAYER)
            {
                length += StringLength(gSaveBlockPlayerPtr->playerName);  /* FOUR_SAVE_BLOCKS */
                str++;
            }
        }
        else
        {
            str++;
            length++;
        }
    }

    return length;
}

static void DrawMultichoiceMenu(u8 left, u8 top, u8 multichoiceId, bool8 ignoreBPress, u8 cursorPos)
{
    int i;
    u8 windowId;
    u8 count;
    struct MenuAction actions[MULTICHOICE_LIST_CAPACITY];
    int width = 0;
    u8 newWidth;

    MultichoiceLists_GetList(multichoiceId, &actions[0], &count);

    for (i = 0; i < count; i++)
    {
        StringExpandPlaceholders(gStringVar4, actions[i].text);
        width = DisplayTextAndGetWidth(gStringVar4, width);
    }

    newWidth = ConvertPixelWidthToTileWidth(width);
    left = ScriptMenu_AdjustLeftCoordFromWidth(left, newWidth);
    windowId = CreateWindowFromRect(left, top, newWidth, count * 2);
    SetStandardWindowBorderStyle(windowId, FALSE);
    PrintMenuTable(windowId, count, &actions[0]);
    InitMenuInUpperLeftCornerNormal(windowId, count, cursorPos);
    ScheduleBgCopyTilemapToVram(0);
    InitMultichoiceCheckWrap(ignoreBPress, count, windowId, multichoiceId);
}

#define tLeft           data[0]
#define tTop            data[1]
#define tRight          data[2]
#define tBottom         data[3]
#define tIgnoreBPress   data[4]
#define tDoWrap         data[5]
#define tWindowId       data[6]
#define tMultichoiceId  data[7]

static void InitMultichoiceCheckWrap(bool8 ignoreBPress, u8 count, u8 windowId, u8 multichoiceId)
{
    u8 i;
    u8 taskId;
    sProcessInputDelay = 2;

    for (i = 0; i < ARRAY_COUNT(sLinkServicesMultichoiceIds); i++)
    {
        if (sLinkServicesMultichoiceIds[i] == multichoiceId)
        {
            sProcessInputDelay = 12;
        }
    }

    taskId = CreateTask(Task_HandleMultichoiceInput, 80);

    gTasks[taskId].tIgnoreBPress = ignoreBPress;

    if (count > 3)
        gTasks[taskId].tDoWrap = TRUE;
    else
        gTasks[taskId].tDoWrap = FALSE;

    gTasks[taskId].tWindowId = windowId;
    gTasks[taskId].tMultichoiceId = multichoiceId;

    DrawLinkServicesMultichoiceMenu(multichoiceId);
}

static void Task_HandleMultichoiceInput(u8 taskId)
{
    s8 selection;
    s16 *data = gTasks[taskId].data;

    if (!gPaletteFade.active)
    {
        if (sProcessInputDelay)
        {
            sProcessInputDelay--;
        }
        else
        {
            if (!tDoWrap)
                selection = Menu_ProcessInputNoWrap();
            else
                selection = Menu_ProcessInput();

            if (JOY_NEW(DPAD_UP | DPAD_DOWN))
            {
                DrawLinkServicesMultichoiceMenu(tMultichoiceId);
            }

            if (selection != MENU_NOTHING_CHOSEN)
            {
                if (selection == MENU_B_PRESSED)
                {
                    if (tIgnoreBPress)
                        return;
                    PlaySE(SE_SELECT);
                    gSpecialVar_Result = MULTI_B_PRESSED;
                }
                else
                {
                    gSpecialVar_Result = selection;
                }
                ClearToTransparentAndRemoveWindow(tWindowId);
                DestroyTask(taskId);
                ScriptContext_Enable();
            }
        }
    }
}

bool8 ScriptMenu_YesNo(u8 left, u8 top)
{
    if (FuncIsActiveTask(Task_HandleYesNoInput) == TRUE)
    {
        return FALSE;
    }
    else
    {
        gSpecialVar_Result = 0xFF;
        DisplayYesNoMenuDefaultYes();
        CreateTask(Task_HandleYesNoInput, 0x50);
        return TRUE;
    }
}

// Unused
bool8 IsScriptActive(void)
{
    if (gSpecialVar_Result == 0xFF)
        return FALSE;
    else
        return TRUE;
}

static void Task_HandleYesNoInput(u8 taskId)
{
    if (gTasks[taskId].tRight < 5)
    {
        gTasks[taskId].tRight++;
        return;
    }

    switch (Menu_ProcessInputNoWrapClearOnChoose())
    {
    case MENU_NOTHING_CHOSEN:
        return;
    case MENU_B_PRESSED:
    case 1:
        PlaySE(SE_SELECT);
        gSpecialVar_Result = 0;
        break;
    case 0:
        gSpecialVar_Result = 1;
        break;
    }

    DestroyTask(taskId);
    ScriptContext_Enable();
}

bool8 ScriptMenu_MultichoiceGrid(u8 left, u8 top, u8 multichoiceId, bool8 ignoreBPress, u8 columnCount)
{
    if (FuncIsActiveTask(Task_HandleMultichoiceGridInput) == TRUE)
    {
        return FALSE;
    }
    else
    {
        u8 taskId;
        u8 rowCount, newWidth;
        int i, width;
        u8 listCount;
        struct MenuAction actions[MULTICHOICE_LIST_CAPACITY];

        gSpecialVar_Result = 0xFF;
        width = 0;
        
        MultichoiceLists_GetList(multichoiceId, &actions[0], &listCount);

        for (i = 0; i < listCount; i++)
        {
            StringExpandPlaceholders(gStringVar4, actions[i].text);
            width = DisplayTextAndGetWidth(gStringVar4, width);
        }

        newWidth = ConvertPixelWidthToTileWidth(width);

        left = ScriptMenu_AdjustLeftCoordFromWidth(left, columnCount * newWidth);
        rowCount = listCount / columnCount;

        taskId = CreateTask(Task_HandleMultichoiceGridInput, 80);

        gTasks[taskId].tIgnoreBPress = ignoreBPress;
        gTasks[taskId].tWindowId = CreateWindowFromRect(left, top, columnCount * newWidth, rowCount * 2);
        SetStandardWindowBorderStyle(gTasks[taskId].tWindowId, FALSE);
        PrintMenuGridTable(gTasks[taskId].tWindowId, newWidth * 8, columnCount, rowCount, &actions[0]);
        InitMenuActionGrid(gTasks[taskId].tWindowId, newWidth * 8, columnCount, rowCount, 0);
        CopyWindowToVram(gTasks[taskId].tWindowId, COPYWIN_FULL);
        return TRUE;
    }
}

static void Task_HandleMultichoiceGridInput(u8 taskId)
{
    s16 *data = gTasks[taskId].data;
    s8 selection = Menu_ProcessGridInput();

    switch (selection)
    {
    case MENU_NOTHING_CHOSEN:
        return;
    case MENU_B_PRESSED:
        if (tIgnoreBPress)
            return;
        PlaySE(SE_SELECT);
        gSpecialVar_Result = MULTI_B_PRESSED;
        break;
    default:
        gSpecialVar_Result = selection;
        break;
    }

    ClearToTransparentAndRemoveWindow(tWindowId);
    DestroyTask(taskId);
    ScriptContext_Enable();
}

#undef tWindowId

bool16 ScriptMenu_CreatePCMultichoice(void)
{
    if (FuncIsActiveTask(Task_HandleMultichoiceInput) == TRUE)
    {
        return FALSE;
    }
    else
    {
        gSpecialVar_Result = 0xFF;
        CreatePCMultichoice();
        return TRUE;
    }
}

static void CreatePCMultichoice(void)
{
    u8 x = 8;
    u32 pixelWidth = 0;
    u8 width;
    u8 numChoices;
    u8 windowId;
    int i;

    for (i = 0; i < ARRAY_COUNT(sPCNameStrings); i++)
    {
        pixelWidth = DisplayTextAndGetWidth(sPCNameStrings[i], pixelWidth);
    }

    if (FlagGet(FLAG_SYS_GAME_CLEAR))
    {
        pixelWidth = DisplayTextAndGetWidth(gText_HallOfFame, pixelWidth);
    }

    width = ConvertPixelWidthToTileWidth(pixelWidth);

    // Include Hall of Fame option if player is champion
    if (FlagGet(FLAG_SYS_GAME_CLEAR))
    {
        numChoices = 4;
        windowId = CreateWindowFromRect(0, 0, width, 8);
        SetStandardWindowBorderStyle(windowId, FALSE);
        AddTextPrinterParameterized(windowId, FONT_NORMAL, gText_HallOfFame, x, 33, TEXT_SKIP_DRAW, NULL);
        AddTextPrinterParameterized(windowId, FONT_NORMAL, gText_LogOff, x, 49, TEXT_SKIP_DRAW, NULL);
    }
    else
    {
        numChoices = 3;
        windowId = CreateWindowFromRect(0, 0, width, 6);
        SetStandardWindowBorderStyle(windowId, FALSE);
        AddTextPrinterParameterized(windowId, FONT_NORMAL, gText_LogOff, x, 33, TEXT_SKIP_DRAW, NULL);
    }

    // Change PC name if player has met Lanette
    //if (FlagGet(FLAG_SYS_PC_LANETTE))
    //    AddTextPrinterParameterized(windowId, FONT_NORMAL, gText_LanettesPC, x, 1, TEXT_SKIP_DRAW, NULL);
    //else
        AddTextPrinterParameterized(windowId, FONT_NORMAL, gText_SomeonesPC, x, 1, TEXT_SKIP_DRAW, NULL);

    StringExpandPlaceholders(gStringVar4, gText_PlayersPC);
    PrintPlayerNameOnWindow(windowId, gStringVar4, x, 17);
    InitMenuInUpperLeftCornerNormal(windowId, numChoices, 0);
    CopyWindowToVram(windowId, COPYWIN_FULL);
    InitMultichoiceCheckWrap(FALSE, numChoices, windowId, MULTI_PC);
}

void ScriptMenu_DisplayPCStartupPrompt(void)
{
    LoadMessageBoxAndFrameGfx(0, TRUE);
    AddTextPrinterParameterized2(0, FONT_NORMAL, gText_WhichPCShouldBeAccessed, 0, NULL, TEXT_COLOR_DARK_GRAY, TEXT_COLOR_WHITE, TEXT_COLOR_LIGHT_GRAY);
}

bool8 ScriptMenu_CreateLilycoveSSTidalMultichoice(void)
{
    if (FuncIsActiveTask(Task_HandleMultichoiceInput) == TRUE)
    {
        return FALSE;
    }
    else
    {
        gSpecialVar_Result = 0xFF;
        CreateLilycoveSSTidalMultichoice();
        return TRUE;
    }
}

// gSpecialVar_0x8004 is 1 if the Sailor was shown multiple event tickets at the same time
// otherwise gSpecialVar_0x8004 is 0
static void CreateLilycoveSSTidalMultichoice(void)
{
    u8 selectionCount = 0;
    u8 count;
    u32 pixelWidth;
    u8 width;
    u8 windowId;
    u8 i;
    u32 j;

    for (i = 0; i < SSTIDAL_SELECTION_COUNT; i++)
    {
        sLilycoveSSTidalSelections[i] = 0xFF;
    }

    GetFontAttribute(FONT_NORMAL, FONTATTR_MAX_LETTER_WIDTH);

    if (gSpecialVar_0x8004 == 0)
    {
        sLilycoveSSTidalSelections[selectionCount] = SSTIDAL_SELECTION_SLATEPORT;
        selectionCount++;

        if (FlagGet(FLAG_MET_SCOTT_ON_SS_TIDAL) == TRUE)
        {
            sLilycoveSSTidalSelections[selectionCount] = SSTIDAL_SELECTION_BATTLE_FRONTIER;
            selectionCount++;
        }
    }

    if (CheckBagHasItem(ITEM_EON_TICKET, 1) == TRUE && FlagGet(FLAG_ENABLE_SHIP_SOUTHERN_ISLAND) == TRUE)
    {
        if (gSpecialVar_0x8004 == 0)
        {
            sLilycoveSSTidalSelections[selectionCount] = SSTIDAL_SELECTION_SOUTHERN_ISLAND;
            selectionCount++;
        }

        if (gSpecialVar_0x8004 == 1 && FlagGet(FLAG_SHOWN_EON_TICKET) == FALSE)
        {
            sLilycoveSSTidalSelections[selectionCount] = SSTIDAL_SELECTION_SOUTHERN_ISLAND;
            selectionCount++;
            FlagSet(FLAG_SHOWN_EON_TICKET);
        }
    }

    if (CheckBagHasItem(ITEM_MYSTIC_TICKET, 1) == TRUE && FlagGet(FLAG_ENABLE_SHIP_NAVEL_ROCK) == TRUE)
    {
        if (gSpecialVar_0x8004 == 0)
        {
            sLilycoveSSTidalSelections[selectionCount] = SSTIDAL_SELECTION_NAVEL_ROCK;
            selectionCount++;
        }

        if (gSpecialVar_0x8004 == 1 && FlagGet(FLAG_SHOWN_MYSTIC_TICKET) == FALSE)
        {
            sLilycoveSSTidalSelections[selectionCount] = SSTIDAL_SELECTION_NAVEL_ROCK;
            selectionCount++;
            FlagSet(FLAG_SHOWN_MYSTIC_TICKET);
        }
    }

    if (CheckBagHasItem(ITEM_AURORA_TICKET, 1) == TRUE && FlagGet(FLAG_ENABLE_SHIP_BIRTH_ISLAND) == TRUE)
    {
        if (gSpecialVar_0x8004 == 0)
        {
            sLilycoveSSTidalSelections[selectionCount] = SSTIDAL_SELECTION_BIRTH_ISLAND;
            selectionCount++;
        }

        if (gSpecialVar_0x8004 == 1 && FlagGet(FLAG_SHOWN_AURORA_TICKET) == FALSE)
        {
            sLilycoveSSTidalSelections[selectionCount] = SSTIDAL_SELECTION_BIRTH_ISLAND;
            selectionCount++;
            FlagSet(FLAG_SHOWN_AURORA_TICKET);
        }
    }

    if (CheckBagHasItem(ITEM_OLD_SEA_MAP, 1) == TRUE && FlagGet(FLAG_ENABLE_SHIP_FARAWAY_ISLAND) == TRUE)
    {
        if (gSpecialVar_0x8004 == 0)
        {
            sLilycoveSSTidalSelections[selectionCount] = SSTIDAL_SELECTION_FARAWAY_ISLAND;
            selectionCount++;
        }

        if (gSpecialVar_0x8004 == 1 && FlagGet(FLAG_SHOWN_OLD_SEA_MAP) == FALSE)
        {
            sLilycoveSSTidalSelections[selectionCount] = SSTIDAL_SELECTION_FARAWAY_ISLAND;
            selectionCount++;
            FlagSet(FLAG_SHOWN_OLD_SEA_MAP);
        }
    }

    sLilycoveSSTidalSelections[selectionCount] = SSTIDAL_SELECTION_EXIT;
    selectionCount++;

    if (gSpecialVar_0x8004 == 0 && FlagGet(FLAG_MET_SCOTT_ON_SS_TIDAL) == TRUE)
    {
        count = selectionCount;
    }

    count = selectionCount;
    if (count == SSTIDAL_SELECTION_COUNT)
    {
        gSpecialVar_0x8004 = SCROLL_MULTI_SS_TIDAL_DESTINATION;
        ShowScrollableMultichoice();
    }
    else
    {
        pixelWidth = 0;

        for (j = 0; j < SSTIDAL_SELECTION_COUNT; j++)
        {
            u8 selection = sLilycoveSSTidalSelections[j];
            if (selection != 0xFF)
            {
                pixelWidth = DisplayTextAndGetWidth(sLilycoveSSTidalDestinations[selection], pixelWidth);
            }
        }

        width = ConvertPixelWidthToTileWidth(pixelWidth);
        windowId = CreateWindowFromRect(MAX_MULTICHOICE_WIDTH - width, (6 - count) * 2, width, count * 2);
        SetStandardWindowBorderStyle(windowId, FALSE);

        for (selectionCount = 0, i = 0; i < SSTIDAL_SELECTION_COUNT; i++)
        {
            if (sLilycoveSSTidalSelections[i] != 0xFF)
            {
                AddTextPrinterParameterized(windowId, FONT_NORMAL, sLilycoveSSTidalDestinations[sLilycoveSSTidalSelections[i]], 8, selectionCount * 16 + 1, TEXT_SKIP_DRAW, NULL);
                selectionCount++;
            }
        }

        InitMenuInUpperLeftCornerNormal(windowId, count, count - 1);
        CopyWindowToVram(windowId, COPYWIN_FULL);
        InitMultichoiceCheckWrap(FALSE, count, windowId, MULTI_SSTIDAL_LILYCOVE);
    }
}

void GetLilycoveSSTidalSelection(void)
{
    if (gSpecialVar_Result != MULTI_B_PRESSED)
    {
        gSpecialVar_Result = sLilycoveSSTidalSelections[gSpecialVar_Result];
    }
}

#define tState       data[0]
#define tMonSpecies  data[1]
#define tMonSpriteId data[2]
#define tWindowX     data[3]
#define tWindowY     data[4]
#define tWindowId    data[5]

static void Task_PokemonPicWindow(u8 taskId)
{
    struct Task *task = &gTasks[taskId];

    switch (task->tState)
    {
    case 0:
        task->tState++;
        break;
    case 1:
        // CreateTask zeroes unused data. Only Unique portraits opt in.  [UNIQUE_PC_MENU]
        if (task->data[6])
        {
            struct BattlerIdle idle;  /* IDLE_PLAYBACK UNIQUE_PC_MENU */
            memcpy(&idle, &task->data[6], sizeof(idle));
            UpdateMenuMonIdle(&idle, &gSprites[task->tMonSpriteId], TRUE, FALSE);
            memcpy(&task->data[6], &idle, sizeof(idle));
        }
        break;
    case 2:
        FreeResourcesAndDestroySprite(&gSprites[task->tMonSpriteId], task->tMonSpriteId);
        task->tState++;
        break;
    case 3:
        ClearToTransparentAndRemoveWindow(task->tWindowId);
        DestroyTask(taskId);
        break;
    }
}

// Bill's Lab has a taller portrait with a row of type icons. Keep the  [UNIQUE_PC_MENU]
// standard 8x8 picture and its cleanup task for every other script.
#define UNIQUE_PIC_WIDTH 9
#define UNIQUE_PIC_HEIGHT 12
#define UNIQUE_INFO_WIDTH 15
#define UNIQUE_INFO_HEIGHT 12
#define UNIQUE_ROWS 6

static void DrawUniqueTypes(u8 windowId, const struct UniqueMon *entry)  /* UNIQUE_PC_MENU */
{
    u8 types[2];
    for (u8 i = 0; i < 2; ++i)
    {
        // Fixed Exotics have no random type flags. Match the gift even
        // before it is caught, while leaving its saved tracker entry alone.
        u8 type = RogueGift_FixedType(entry->customMonId, i);
        if (type == TYPE_NONE && (entry->traits.types & (1 << i)))
            type = RogueGift_MoveType(entry->customMonId, i);  /* UNIQUE_IDENTITY */
        if (type == TYPE_NONE)
            type = gSpeciesInfo[entry->species].types[i];
        types[i] = type < NUMBER_OF_MON_TYPES ? type : TYPE_MYSTERY;
    }

    // Only BG palette 13 is free here. Keep the map, frames and OBJ
    // palettes (including the tinted portrait) untouched.
    SetWindowAttribute(windowId, WINDOW_PALETTE_NUM, 13);
    PutWindowTilemap(windowId);
    // Keep 15 white for the type lettering. Two badges use at most
    // eight additional colours, leaving 14 free for the portrait mat.
    FillWindowPixelBuffer(windowId, PIXEL_FILL(14));
    DrawSummaryTypeIconsInWindow(windowId, types[0], types[1], 77);
    LoadPalette(&gKleenWindowPalette[1], BG_PLTT_ID(13) + 14, PLTT_SIZEOF(1));
}

// Keep the details usable on crowded maps. The picture needs one sprite,
// one private palette and 64 consecutive tiles, regardless of pose count.
static bool32 CanShowUniquePortrait(u16 species)  /* UNIQUE_PC_MENU */
{
    u32 i, consecutive = 0;
    const struct MemBlock *block = HeapHead();
    if (GetTaskCount() + 2 > NUM_TASKS || IndexOfSpritePaletteTag(TAG_NONE) == 0xFF
     || IndexOfSpritePaletteTag(species) != 0xFF)
        return FALSE;
    for (i = 0; i < MAX_SPRITES; ++i)
        if (!gSprites[i].inUse)
            break;
    if (i == MAX_SPRITES)
        return FALSE;
    for (i = gReservedSpriteTileCount; i < TOTAL_OBJ_TILE_COUNT; ++i)
    {
        consecutive = SpriteTileAllocBitmapOp(i, 2) ? 0 : consecutive + 1;
        if (consecutive == MON_PIC_SIZE / TILE_SIZE_4BPP)
            break;
    }
    if (i == TOTAL_OBJ_TILE_COUNT)
        return FALSE;

    // Reserve room for the existing picture allocation, both window buffers,
    // descriptors and allocator headers before creating the optional portrait.
    do
    {
        if (!block->allocated && block->size >= MON_PIC_SIZE * BATTLER_PIC_FRAMES
          + (UNIQUE_PIC_WIDTH * UNIQUE_PIC_HEIGHT + UNIQUE_INFO_WIDTH * UNIQUE_INFO_HEIGHT)  /* UNIQUE_PC_MENU */
          * TILE_SIZE_4BPP + 256)
            return TRUE;
        block = block->next;
    } while (block != HeapHead());
    return FALSE;
}

static bool8 ShowPokemonPic(u16 species, u8 x, u8 y, bool8 isObscured, const struct UniqueMon *unique)  /* UNIQUE_PC_MENU */
{
    u8 width = unique ? UNIQUE_PIC_WIDTH : 8;
    u8 height = unique ? UNIQUE_PIC_HEIGHT : 8;
    u8 windowId, taskId, spriteId;

    if (FindTaskIdByFunc(Task_PokemonPicWindow) != TASK_NONE)
        return FALSE;

    if (unique && !CanShowUniquePortrait(species))
        return FALSE;

    spriteId = CreateMonSprite_PicBox(species, (x + 1) * 8 + width * 4, y * 8 + (unique ? 44 : 40), 0);
    if (spriteId >= MAX_SPRITES)
        return FALSE;
    taskId = CreateTask(Task_PokemonPicWindow, 0x50);
    windowId = CreateWindowFromRect(x, y, width, height);
    gTasks[taskId].tWindowId = windowId;
    gTasks[taskId].tState = 0;
    gTasks[taskId].tMonSpecies = species;
    gTasks[taskId].tMonSpriteId = spriteId;
    gSprites[spriteId].callback = SpriteCallbackDummy;
    gSprites[spriteId].oam.priority = 0;

    if (isObscured)
    {
        TintPalette_StompColour(&gPlttBufferUnfaded[OBJ_PLTT_ID(gSprites[spriteId].oam.paletteNum)], 16, RGB(1, 1, 1));
        TintPalette_StompColour(&gPlttBufferFaded[OBJ_PLTT_ID(gSprites[spriteId].oam.paletteNum)], 16, RGB(1, 1, 1));
    }

    SetStandardWindowBorderStyle(windowId, FALSE);
    if (unique)
    {
        u16 pal[16];
        u16 offset = OBJ_PLTT_ID(gSprites[spriteId].oam.paletteNum);
        memcpy(pal, &gPlttBufferUnfaded[offset], sizeof(pal));
        if (RogueGift_TintPalette(unique->customMonId, unique->traits.types, FALSE, pal))  /* UNIQUE_COLORS UNIQUE_IDENTITY */
            LoadPalette(pal, offset, sizeof(pal));
        DrawUniqueTypes(windowId, unique);  /* UNIQUE_PC_MENU */

        // CreatePicSprite uses max(mon, trainer) for the frame count and size.
        // Leave the picture static if its backing store ever gets smaller.
        if (MAX_TRAINER_PIC_FRAMES >= BATTLER_PIC_FRAMES && TRAINER_PIC_SIZE == MON_PIC_SIZE)
        {
            struct BattlerIdle idle;  /* IDLE_PLAYBACK UNIQUE_PC_MENU */
            InitMonIdle(&idle, (u32 *)gSprites[spriteId].images[0].data,
                        species, GetGenderForSpecies(species, 0), TRUE, 0x8000);
            memcpy(&gTasks[taskId].data[6], &idle, sizeof(idle));
        }
    }
    CopyWindowToVram(windowId, COPYWIN_FULL);
    ScheduleBgCopyTilemapToVram(0);
    return TRUE;
}

bool8 ScriptMenu_ShowPokemonPic(u16 species, u8 x, u8 y, bool8 isObscured)
{
    return ShowPokemonPic(species, x, y, isObscured, NULL);
}

bool8 (*ScriptMenu_HidePokemonPic(void))(void)
{
    u8 taskId = FindTaskIdByFunc(Task_PokemonPicWindow);

    if (taskId == TASK_NONE)
        return NULL;
    gTasks[taskId].tState++;
    return IsPicboxClosed;
}

static bool8 IsPicboxClosed(void)
{
    if (FindTaskIdByFunc(Task_PokemonPicWindow) == TASK_NONE)
        return TRUE;
    else
        return FALSE;
}

#undef tState
#undef tMonSpecies
#undef tMonSpriteId
#undef tWindowX
#undef tWindowY
#undef tWindowId

u8 CreateWindowFromRect(u8 x, u8 y, u8 width, u8 height)
{
    struct WindowTemplate template = CreateWindowTemplate(0, x + 1, y + 1, width, height, 15, 100);
    u8 windowId = AddWindow(&template);
    PutWindowTilemap(windowId);
    return windowId;
}

void ClearToTransparentAndRemoveWindow(u8 windowId)
{
    ClearStdWindowAndFrameToTransparent(windowId, TRUE);
    RemoveWindow(windowId);
}

static void DrawLinkServicesMultichoiceMenu(u8 multichoiceId)
{
    switch (multichoiceId)
    {
    case MULTI_WIRELESS_NO_BERRY:
        FillWindowPixelBuffer(0, PIXEL_FILL(1));
        AddTextPrinterParameterized2(0, FONT_NORMAL, sWirelessOptionsNoBerryCrush[Menu_GetCursorPos()], 0, NULL, TEXT_COLOR_DARK_GRAY, TEXT_COLOR_WHITE, TEXT_COLOR_LIGHT_GRAY);
        break;
    case MULTI_CABLE_CLUB_WITH_RECORD_MIX:
        FillWindowPixelBuffer(0, PIXEL_FILL(1));
        AddTextPrinterParameterized2(0, FONT_NORMAL, sCableClubOptions_WithRecordMix[Menu_GetCursorPos()], 0, NULL, TEXT_COLOR_DARK_GRAY, TEXT_COLOR_WHITE, TEXT_COLOR_LIGHT_GRAY);
        break;
    case MULTI_WIRELESS_NO_RECORD:
        FillWindowPixelBuffer(0, PIXEL_FILL(1));
        AddTextPrinterParameterized2(0, FONT_NORMAL, sWirelessOptions_NoRecordMix[Menu_GetCursorPos()], 0, NULL, TEXT_COLOR_DARK_GRAY, TEXT_COLOR_WHITE, TEXT_COLOR_LIGHT_GRAY);
        break;
    case MULTI_WIRELESS_ALL_SERVICES:
        FillWindowPixelBuffer(0, PIXEL_FILL(1));
        AddTextPrinterParameterized2(0, FONT_NORMAL, sWirelessOptions_AllServices[Menu_GetCursorPos()], 0, NULL, TEXT_COLOR_DARK_GRAY, TEXT_COLOR_WHITE, TEXT_COLOR_LIGHT_GRAY);
        break;
    case MULTI_WIRELESS_NO_RECORD_BERRY:
        FillWindowPixelBuffer(0, PIXEL_FILL(1));
        AddTextPrinterParameterized2(0, FONT_NORMAL, sWirelessOptions_NoRecordMixBerryCrush[Menu_GetCursorPos()], 0, NULL, TEXT_COLOR_DARK_GRAY, TEXT_COLOR_WHITE, TEXT_COLOR_LIGHT_GRAY);
        break;
    case MULTI_CABLE_CLUB_NO_RECORD_MIX:
        FillWindowPixelBuffer(0, PIXEL_FILL(1));
        AddTextPrinterParameterized2(0, FONT_NORMAL, sCableClubOptions_NoRecordMix[Menu_GetCursorPos()], 0, NULL, TEXT_COLOR_DARK_GRAY, TEXT_COLOR_WHITE, TEXT_COLOR_LIGHT_GRAY);
        break;
    }
}

bool16 ScriptMenu_CreateStartMenuForPokenavTutorial(void)
{
    if (FuncIsActiveTask(Task_HandleMultichoiceInput) == TRUE)
    {
        return FALSE;
    }
    else
    {
        gSpecialVar_Result = 0xFF;
        CreateStartMenuForPokenavTutorial();
        return TRUE;
    }
}

static void CreateStartMenuForPokenavTutorial(void)
{
    u8 windowId = CreateWindowFromRect(21, 0, 7, 18);
    SetStandardWindowBorderStyle(windowId, FALSE);
    AddTextPrinterParameterized(windowId, FONT_NORMAL, gText_MenuOptionPokedex, 8, 9, TEXT_SKIP_DRAW, NULL);
    AddTextPrinterParameterized(windowId, FONT_NORMAL, gText_MenuOptionPokemon, 8, 25, TEXT_SKIP_DRAW, NULL);
    AddTextPrinterParameterized(windowId, FONT_NORMAL, gText_MenuOptionBag, 8, 41, TEXT_SKIP_DRAW, NULL);
    AddTextPrinterParameterized(windowId, FONT_NORMAL, gText_MenuOptionPokenav, 8, 57, TEXT_SKIP_DRAW, NULL);
    AddTextPrinterParameterized(windowId, FONT_NORMAL, gSaveBlockPlayerPtr->playerName, 8, 73, TEXT_SKIP_DRAW, NULL);  /* FOUR_SAVE_BLOCKS */
    AddTextPrinterParameterized(windowId, FONT_NORMAL, gText_MenuOptionSave, 8, 89, TEXT_SKIP_DRAW, NULL);
    AddTextPrinterParameterized(windowId, FONT_NORMAL, gText_MenuOptionOption, 8, 105, TEXT_SKIP_DRAW, NULL);
    AddTextPrinterParameterized(windowId, FONT_NORMAL, gText_MenuOptionExit, 8, 121, TEXT_SKIP_DRAW, NULL);
    InitMenuNormal(windowId, FONT_NORMAL, 0, 9, 16, ARRAY_COUNT(MultichoiceList_ForcedStartMenu), 0);
    InitMultichoiceNoWrap(FALSE, ARRAY_COUNT(MultichoiceList_ForcedStartMenu), windowId, MULTI_FORCED_START_MENU);
    CopyWindowToVram(windowId, COPYWIN_FULL);
}

#define tWindowId       data[6]

static void InitMultichoiceNoWrap(bool8 ignoreBPress, u8 unusedCount, u8 windowId, u8 multichoiceId)
{
    u8 taskId;
    sProcessInputDelay = 2;
    taskId = CreateTask(Task_HandleMultichoiceInput, 80);
    gTasks[taskId].tIgnoreBPress = ignoreBPress;
    gTasks[taskId].tDoWrap = 0;
    gTasks[taskId].tWindowId = windowId;
    gTasks[taskId].tMultichoiceId = multichoiceId;
}

#undef tLeft
#undef tTop
#undef tRight
#undef tBottom
#undef tIgnoreBPress
#undef tDoWrap
#undef tWindowId
#undef tMultichoiceId

static int DisplayTextAndGetWidthInternal(const u8 *str)
{
    u8 temp[64];
    StringExpandPlaceholders(temp, str);
    return GetStringWidth(FONT_NORMAL, temp, 0);
}

int DisplayTextAndGetWidth(const u8 *str, int prevWidth)
{
    int width = DisplayTextAndGetWidthInternal(str);
    if (width < prevWidth)
    {
        width = prevWidth;
    }
    return width;
}

int ConvertPixelWidthToTileWidth(int width)
{
    return (((width + 9) / 8) + 1) > MAX_MULTICHOICE_WIDTH ? MAX_MULTICHOICE_WIDTH : (((width + 9) / 8) + 1);
}

int ScriptMenu_AdjustLeftCoordFromWidth(int left, int width)
{
    int adjustedLeft = left;

    if (left + width > MAX_MULTICHOICE_WIDTH)
    {
        if (MAX_MULTICHOICE_WIDTH - width < 0)
        {
            adjustedLeft = 0;
        }
        else
        {
            adjustedLeft = MAX_MULTICHOICE_WIDTH - width;
        }
    }

    return adjustedLeft;
}

// Multichoice lists
//
static void Task_ScrollingMultichoiceInput(u8 taskId);

static const struct ListMenuTemplate sMultichoiceListTemplate =
{
    .header_X = 0,
    .item_X = 8,
    .cursor_X = 0,
    .upText_Y = 1,
    .cursorPal = 2,
    .fillValue = 1,
    .cursorShadowPal = 3,
    .lettersSpacing = 1,
    .itemVerticalPadding = 0,
    .scrollMultiple = LIST_MULTIPLE_SCROLL_L_R,
    .fontId = 1,
    .cursorKind = 0
};

static EWRAM_DATA struct ListMenuItem* sDynamicScrollingMultichoiceList = NULL;
static EWRAM_DATA u16 sDynamicScrollingMultichoiceCount = 0;
#ifdef ROGUE_DEBUG
static EWRAM_DATA u16 sDynamicScrollingMultichoiceCapacity = 0;
#endif

// 0x8004 = set id
// 0x8005 = window X
// 0x8006 = window y
// 0x8007 = showed at once
// 0x8008 = Allow B press
static void ScriptMenu_ScrollingMultichoiceInternal(const struct ListMenuItem *list, u16 listCount, bool8 hasSetSize)
{
    int i, windowId, taskId, width = 0;
    int left = gSpecialVar_0x8005;
    int top = gSpecialVar_0x8006;
    int maxShowed = gSpecialVar_0x8007;

    if(!hasSetSize)
    {
        maxShowed = min(maxShowed, listCount);
    }

    for (i = 0; i < listCount; i++)
        width = DisplayTextAndGetWidth(list[i].name, width);

    width = ConvertPixelWidthToTileWidth(width);
    left = ScriptMenu_AdjustLeftCoordFromWidth(left, width);
    windowId = CreateWindowFromRect(left, top, width, maxShowed * 2);
    SetStandardWindowBorderStyle(windowId, 0);
    CopyWindowToVram(windowId, 3);

    gMultiuseListMenuTemplate = sMultichoiceListTemplate;
    gMultiuseListMenuTemplate.windowId = windowId;
    gMultiuseListMenuTemplate.items = list;
    gMultiuseListMenuTemplate.totalItems = listCount;
    gMultiuseListMenuTemplate.maxShowed = maxShowed;

    taskId = CreateTask(Task_ScrollingMultichoiceInput, 0);
    gTasks[taskId].data[0] = ListMenuInit(&gMultiuseListMenuTemplate, 0, 0);
    gTasks[taskId].data[1] = gSpecialVar_0x8008;
    gTasks[taskId].data[2] = windowId;
}

void ScriptMenu_ScrollingMultichoice(void)
{
    int setId = gSpecialVar_0x8004;
    ScriptMenu_ScrollingMultichoiceInternal(sScrollingMultichoiceLists[setId].list, sScrollingMultichoiceLists[setId].count, TRUE);
}

void ScriptMenu_ScrollingMultichoiceDynamicBegin(u16 capacity)
{
    AGB_ASSERT(sDynamicScrollingMultichoiceList == NULL);
    sDynamicScrollingMultichoiceList = Alloc(sizeof(struct ListMenuItem) * capacity);
    sDynamicScrollingMultichoiceCount = 0;
#ifdef ROGUE_DEBUG
    sDynamicScrollingMultichoiceCapacity = capacity;
#endif
}

void ScriptMenu_ScrollingMultichoiceDynamicAppendOption(u8 const* str, u16 value)
{
    AGB_ASSERT(sDynamicScrollingMultichoiceList != NULL);
#ifdef ROGUE_DEBUG
    AGB_ASSERT(sDynamicScrollingMultichoiceCount < sDynamicScrollingMultichoiceCapacity);
#endif

    sDynamicScrollingMultichoiceList[sDynamicScrollingMultichoiceCount].name = str;
    sDynamicScrollingMultichoiceList[sDynamicScrollingMultichoiceCount].id = value;
    sDynamicScrollingMultichoiceCount++;
}

void ScriptMenu_ScrollingMultichoiceDynamicEnd(void)
{
    AGB_ASSERT(sDynamicScrollingMultichoiceList != NULL);
    ScriptMenu_ScrollingMultichoiceInternal(sDynamicScrollingMultichoiceList, sDynamicScrollingMultichoiceCount, FALSE);
}

static void Task_ScrollingMultichoiceInput(u8 taskId)
{
    bool32 done = FALSE;
    s32 input = ListMenu_ProcessInput(gTasks[taskId].data[0]);

    switch (input)
    {
    case LIST_HEADER:
    case LIST_NOTHING_CHOSEN:
        break;
    case LIST_CANCEL:
        if (gTasks[taskId].data[1])
        {
            gSpecialVar_Result = 0x7F;
            done = TRUE;
        }
        break;
    default:
        gSpecialVar_Result = input;
        done = TRUE;
        break;
    }

    if (done)
    {
        DestroyListMenuTask(gTasks[taskId].data[0], NULL, NULL);
        ClearStdWindowAndFrame(gTasks[taskId].data[2], TRUE);
        RemoveWindow(gTasks[taskId].data[2]);
        ScriptContext_Enable();
        DestroyTask(taskId);

        if(sDynamicScrollingMultichoiceList != NULL)
        {
            Free(sDynamicScrollingMultichoiceList);
            sDynamicScrollingMultichoiceList = NULL;
        }
    }
}

static u8 CreateWindowFromRectWithBaseBlockOffset(u8 x, u8 y, u8 width, u8 height, u16 baseBlockOffset)
{
    struct WindowTemplate template = CreateWindowTemplate(0, x + 1, y + 1, width, height, 15, 100 + baseBlockOffset);
    u8 windowId = AddWindow(&template);
    PutWindowTilemap(windowId);
    return windowId;
}

static void Task_DisplayTextInWindowInput(u8 taskId)
{
    if(JOY_NEW(A_BUTTON) || JOY_NEW(B_BUTTON))
    {
        u8 windowId = gTasks[taskId].data[0];

        ClearStdWindowAndFrame(windowId, TRUE);
        RemoveWindow(windowId);

        ScriptContext_Enable();
        DestroyTask(taskId);
    }
}

void ScriptMenu_DisplayTextInWindow(const u8* str, u8 x, u8 y, u8 width, u8 height)
{
    u8 taskId;
    u8 windowId = CreateWindowFromRectWithBaseBlockOffset(x, y, width, height, 8 * 8);
    SetStandardWindowBorderStyle(windowId, 0);
    AddTextPrinterParameterized(windowId, FONT_NORMAL, str, 2, 0, TEXT_SKIP_DRAW, NULL);
    CopyWindowToVram(windowId, COPYWIN_FULL);

    taskId = CreateTask(Task_DisplayTextInWindowInput, 0);
    gTasks[taskId].data[0] = windowId;
}

static u8 const sText_UniqueMonTitle[] = _("{STR_VAR_1} {FONT_SMALL_NARROW}{COLOR BLUE}({STR_VAR_2})");
static u8 const sText_UniqueMonTitleRare[] = _("{STR_VAR_1} {FONT_SMALL_NARROW}{COLOR RED}({STR_VAR_2})");
static u8 const sText_UniqueMonAbility[] = _("Ability  {COLOR GREEN}{STR_VAR_1}");  /* UNIQUE_PC_MENU */
static u8 const sText_UniqueMonInnate[] = _("Innate  {COLOR DYNAMIC_COLOR6}{STR_VAR_1}");  /* DUAL_ABILITY_LOGIC UNIQUE_PC_MENU */
static u8 const sText_UniqueMonInnateGlobal[] = _("Innate  {COLOR GREEN}{STR_VAR_1}");
static u8 const sText_UniqueMonMove[] = _(" - {STR_VAR_1}");

static const u8 sUniquePage[] = _("{STR_VAR_1}/{STR_VAR_2}");
static const u8 sUniqueSpace[] = _(" ");
static const u8 sUniqueBoost[] = _("+30");
static const u8 sUniqueHP[] = _("HP");
static const u8 sUniqueAtk[] = _("Atk");
static const u8 sUniqueDef[] = _("Def");
static const u8 sUniqueSpe[] = _("Spe");
static const u8 sUniqueSpA[] = _("SpA");
static const u8 sUniqueSpD[] = _("SpD");
static const u8 *const sUniqueStats[] = {sUniqueHP, sUniqueAtk, sUniqueDef, sUniqueSpe, sUniqueSpA, sUniqueSpD};

static void PrintUniqueRow(u8 windowId, u8 y)
{
    u8 font = GetStringWidth(FONT_SMALL, gStringVar4, 0) <= UNIQUE_INFO_WIDTH * 8 - 6 ? FONT_SMALL : FONT_SMALL_NARROW;  /* UNIQUE_PC_MENU */
    AddTextPrinterParameterized(windowId, font, gStringVar4, 3, y, TEXT_SKIP_DRAW, NULL);
}

static u8 PrintUniqueMonInfoToWindow(u8 windowId, u8 page)  /* UNIQUE_PC_MENU */
{
    struct UniqueMon *entry = RogueGift_GetDynamicUniqueMon(gSpecialVar_0x8004);  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY UNIQUE_PC_MENU */
    u32 id = entry->customMonId;  /* UNIQUE_IDENTITY */
    struct UniqueTraits traits = entry->traits;  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
    bool8 dynamic = (id & OTID_FLAG_DYNAMIC_CUSTOM_MON) != 0;  /* DYNAMIC_MON_POOLS */
    u8 rarity = dynamic ? traits.rarity : RogueGift_GetCustomMonRarity(id);  /* UNIQUE_RARITY_ROLLS */
    u8 moveCount = RogueGift_GetCustomMonMoveCount(id);
    u8 i, row = 0;
    u8 rows, stride, y, pages, titleFont;

    if (!dynamic && RogueGift_GetCustomMonAbilityCount(id))
        traits.ability = RogueGift_GetCustomMonAbility(id, 0);

    // Keep traits visible when paging through long Exotic move lists.
    // Kleen | Only hide the preview row. Keep the Unique roll intact.
    bool8 showInnate = InnatesEnabled() && traits.customInnate && traits.innate;
    u8 traitsCount = !!traits.ability + showInnate + !!traits.stats;
    u8 capacity = UNIQUE_ROWS - traitsCount;
    pages = max(1, (moveCount + capacity - 1) / capacity);
    u8 first = page * capacity;
    u8 end = min(first + capacity, moveCount);
    rows = traitsCount + end - first;
    stride = rows == 6 ? 13 : 16;
    y = rows == 6 ? 17 : 19;

    SetStandardWindowBorderStyle(windowId, FALSE);
    StringCopy(gStringVar1, RoguePokedex_GetSpeciesName(entry->species));
    StringCopy(gStringVar2, RogueGift_GetRarityName(rarity));
    StringExpandPlaceholders(gStringVar4, rarity >= UNIQUE_RARITY_EPIC ? sText_UniqueMonTitleRare : sText_UniqueMonTitle);
    titleFont = GetStringWidth(FONT_NORMAL, gStringVar4, 0) <= (pages > 1 ? 93 : 114) ? FONT_NORMAL : FONT_SMALL;
    AddTextPrinterParameterized(windowId, titleFont, gStringVar4, 3, 0, TEXT_SKIP_DRAW, NULL);
    if (pages > 1)
    {
        ConvertIntToDecimalStringN(gStringVar1, page + 1, STR_CONV_MODE_LEFT_ALIGN, 1);
        ConvertIntToDecimalStringN(gStringVar2, pages, STR_CONV_MODE_LEFT_ALIGN, 1);
        StringExpandPlaceholders(gStringVar4, sUniquePage);
        AddTextPrinterParameterized(windowId, FONT_SMALL, gStringVar4, 100, 1, TEXT_SKIP_DRAW, NULL);
    }
    if (traits.ability)
    {
        StringCopy(gStringVar1, gAbilityNames[traits.ability]);
        StringExpandPlaceholders(gStringVar4, sText_UniqueMonAbility);
        PrintUniqueRow(windowId, y + stride * row++);
    }
    if (showInnate)
    {
        StringCopy(gStringVar1, gAbilityNames[traits.innate]);
        StringExpandPlaceholders(gStringVar4, AllInnatesEnabled() ? sText_UniqueMonInnateGlobal : sText_UniqueMonInnate);  /* GLOBAL_INNATES DUAL_ABILITY_LOGIC UNIQUE_PC_MENU */
        PrintUniqueRow(windowId, y + stride * row++);
    }
    if (traits.stats)
    {
        u8 *str = StringCopy(gStringVar4, sUniqueBoost);
        for (i = 0; i < ARRAY_COUNT(sUniqueStats); i++)
        {
            if (!(traits.stats & (1 << i))) continue;
            str = StringCopy(str, sUniqueSpace);
            str = StringCopy(str, sUniqueStats[i]);
        }
        PrintUniqueRow(windowId, y + stride * row++);
    }
    for (i = first; i < end; i++)
    {
        StringCopy(gStringVar1, gMoveNames[RogueGift_GetCustomMonMove(id, i)]);  /* DYNAMIC_MON_POOLS */
        StringExpandPlaceholders(gStringVar4, sText_UniqueMonMove);
        PrintUniqueRow(windowId, y + stride * row++);
    }
    CopyWindowToVram(windowId, COPYWIN_FULL);
    return pages;
}

static void Task_UniqueMonInfoInput(u8 taskId)  /* UNIQUE_PC_MENU */
{
    s16 *data = gTasks[taskId].data;
    if (JOY_NEW(DPAD_LEFT) && data[1] > 0)
        PrintUniqueMonInfoToWindow(data[0], --data[1]);
    else if (JOY_NEW(A_BUTTON | DPAD_RIGHT) && data[1] + 1 < data[2])
        PrintUniqueMonInfoToWindow(data[0], ++data[1]);
    else
        Task_DisplayTextInWindowInput(taskId);
}

void ScriptMenu_DisplayUniqueMonInfo(void)  /* UNIQUE_PC_MENU */
{
    struct UniqueMon *entry = RogueGift_GetDynamicUniqueMon(gSpecialVar_0x8004);  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY UNIQUE_PC_MENU */
    u8 windowId, taskId;

    // Portrait tiles 100-207, details 208-387, dialogue starts at 404.
    // The two frames occupy columns 1-11 and 12-28 above the message box.
    struct UniqueMon preview = *entry;
    if (GetTaskCount() == NUM_TASKS)
    {
        ScriptContext_Enable();
        return;
    }
    preview.traits.types = RogueGift_ResolveTypeFlags(preview.species, preview.customMonId, preview.traits.types);  /* UNIQUE_IDENTITY UNIQUE_TYPES_AND_STATS */
    ShowPokemonPic(preview.species, 1, 0, FALSE, &preview);
    windowId = CreateWindowFromRectWithBaseBlockOffset(12, 0, UNIQUE_INFO_WIDTH, UNIQUE_INFO_HEIGHT,  /* UNIQUE_PC_MENU */
                                                       UNIQUE_PIC_WIDTH * UNIQUE_PIC_HEIGHT);
    taskId = CreateTask(Task_UniqueMonInfoInput, 0);
    gTasks[taskId].data[0] = windowId;
    gTasks[taskId].data[1] = 0;
    gTasks[taskId].data[2] = PrintUniqueMonInfoToWindow(windowId, 0);
}

static u8 const sText_PresetMonAbility_Has[] = _("Ability/ {COLOR GREEN}{STR_VAR_1}");
static u8 const sText_PresetMonAbility_Missing[] = _("Ability/ {COLOR RED}{STR_VAR_1}");
static u8 const sText_PresetMonItem_Has[] = _("Item/ {COLOR GREEN}{STR_VAR_1}");
static u8 const sText_PresetMonItem_Missing[] = _("Item/ {COLOR RED}{STR_VAR_1}");
static u8 const sText_PresetMonNature_Has[] = _("Nature/ {COLOR GREEN}{STR_VAR_1}");
static u8 const sText_PresetMonNature_Missing[] = _("Nature/ {COLOR RED}{STR_VAR_1}");
static u8 const sText_PresetMonMove_Has[] = _(" -{COLOR GREEN}{STR_VAR_1}");
static u8 const sText_PresetMonMove_Missing[] = _(" -{COLOR RED}{STR_VAR_1}");
static u8 const sText_PresetMonNoData[] = _("No suitable set for\nthis Pokémon yet.");

// Kleen | A revealed, active innate can already supply a recommended
// ability. Keep the score and the green highlight in agreement.
static bool32 SchoolHasAbility(struct Pokemon *mon, u16 ability)
{
    return ability != ABILITY_NONE
        && (GetMonAbility(mon) == ability || GetMonData(mon, MON_DATA_ABILITY_2, NULL) == ability);
}

static void PrintRecommendedMonSetToWindow(u8 windowId, struct Pokemon* mon, struct RoguePokemonCompetitiveSet const* preset)
{
    u8 i, line;
    gSpecialVar_Result = GetMonData(mon, MON_DATA_SPECIES, NULL);

    FillWindowPixelBuffer(windowId, PIXEL_FILL(1));
    SetStandardWindowBorderStyle(windowId, 0);

    line = 0;

    if(preset != NULL)
    {
        // A maximum-length name still needs its EOS byte. Fixed-size
        // copies used to leave the tail of the previous field on screen.
        StringCopy(gStringVar1, preset->ability == ABILITY_NONE ? gText_None : gAbilityNames[preset->ability]);
        StringExpandPlaceholders(gStringVar4, preset->ability == ABILITY_NONE || SchoolHasAbility(mon, preset->ability)
            ? sText_PresetMonAbility_Has : sText_PresetMonAbility_Missing);
        AddTextPrinterParameterized(windowId, FONT_SMALL_NARROW, gStringVar4, 2, 12 * (line++), TEXT_SKIP_DRAW, NULL);

        StringCopy(gStringVar1, preset->heldItem == ITEM_NONE ? gText_None : ItemId_GetName(preset->heldItem));
        StringExpandPlaceholders(gStringVar4, GetMonData(mon, MON_DATA_HELD_ITEM, NULL) == preset->heldItem
            ? sText_PresetMonItem_Has : sText_PresetMonItem_Missing);
        AddTextPrinterParameterized(windowId, FONT_SMALL_NARROW, gStringVar4, 2, 12 * (line++), TEXT_SKIP_DRAW, NULL);

        // Nature
        StringCopy(gStringVar1, gNatureNamePointers[preset->nature]);
        StringExpandPlaceholders(gStringVar4, GetNature(mon) == preset->nature ? sText_PresetMonNature_Has : sText_PresetMonNature_Missing);
        AddTextPrinterParameterized(windowId, FONT_SMALL_NARROW, gStringVar4, 2, 12 * (line++), TEXT_SKIP_DRAW, NULL);

        // Moves
        for(i = 0; i < MAX_MON_MOVES; ++i)
        {
            u16 moveId = preset->moves[i];

            if(moveId != MOVE_NONE)
            {
                StringCopy(gStringVar1, gMoveNames[moveId]);
                StringExpandPlaceholders(gStringVar4, MonKnowsMove(mon, moveId) ? sText_PresetMonMove_Has : sText_PresetMonMove_Missing);
                AddTextPrinterParameterized(windowId, FONT_SMALL_NARROW, gStringVar4, 2, 12 * (line++), TEXT_SKIP_DRAW, NULL);
            }
        }
    }
    else
    {
        AddTextPrinterParameterized(windowId, FONT_SMALL, sText_PresetMonNoData, 2, 12 * (line++), TEXT_SKIP_DRAW, NULL);
    }

    CopyWindowToVram(windowId, COPYWIN_FULL);
}

static void Task_DisplayRecommendedMonSetInput(u8 taskId)
{
    u8 windowId = gTasks[taskId].data[0];

    if(JOY_NEW(A_BUTTON) || JOY_NEW(B_BUTTON))
    {
        gSpecialVar_0x8004 = PARTY_SIZE;

        ClearStdWindowAndFrame(windowId, TRUE);
        RemoveWindow(windowId);

        ScriptContext_Enable();
        DestroyTask(taskId);
    }
    else if(JOY_NEW(DPAD_LEFT))
    {
        if(gSpecialVar_0x8004 == 0)
            gSpecialVar_0x8004 = gPlayerPartyCount - 1;
        else
            --gSpecialVar_0x8004; 

        ClearStdWindowAndFrame(windowId, TRUE);
        RemoveWindow(windowId);

        ScriptContext_Enable();
        DestroyTask(taskId);
    }
    else if(JOY_NEW(DPAD_RIGHT))
    {
        gSpecialVar_0x8004 = (gSpecialVar_0x8004 + 1 ) % gPlayerPartyCount;

        ClearStdWindowAndFrame(windowId, TRUE);
        RemoveWindow(windowId);

        ScriptContext_Enable();
        DestroyTask(taskId);
    }
}

// Kleen | Evaluate the proposed loadout, independent of the item currently
// held. A legal stone still needs to match this particular form (for
// example ordinary Raichu versus Alolan Raichu). A held orb uses the same
// Mega Ring permission. Never change the actual Pokémon to preview a set.
static bool32 SchoolCanUseFormItem(u16 species, u16 item)
{
    const struct FormChange *change = GetSpeciesFormChanges(species);
    if (IsDeferredMegaStone(item) || !change)
        return FALSE;
    for (; change->method != FORM_CHANGE_TERMINATOR; ++change)
        if ((change->method == FORM_CHANGE_BATTLE_MEGA_EVOLUTION_ITEM
          || change->method == FORM_CHANGE_BATTLE_PRIMAL_REVERSION) && change->param1 == item)
            return TRUE;
    return FALSE;
}

// Unlike an opponent generator, the school prints exactly the four
// proposed moves. A fifth learnable move cannot justify a crystal here.
static bool32 SchoolMatchesCrystal(u16 species, u16 item, u16 move)
{
    if (item <= ITEM_FAIRIUM_Z)
        return gBattleMoves[move].type == gItems[item].secondaryId;
    if (item == ITEM_ULTRANECROZIUM_Z && (species == SPECIES_NECROZMA_DUSK_MANE || species == SPECIES_NECROZMA_DAWN_WINGS))
        species = SPECIES_NECROZMA_ULTRA;
    return GetSignatureZMove(move, species, item) != MOVE_NONE;
}

// Score zero means unusable. Starting every legal set at one lets the
// caller skip invalid entries even when the first or only set is blocked.
static u32 CalculatePresetDisplayScore(struct Pokemon *mon, const struct RoguePokemonCompetitiveSet *preset,
                                       u16 species, bool32 mega, bool32 zMoves)
{
    u32 score = 1;
    u16 item = preset->heldItem;
    bool32 crystal = item >= ITEM_NORMALIUM_Z && item <= ITEM_ULTRANECROZIUM_Z;
    bool32 matchesCrystal = FALSE, canTrade = FALSE, physical = FALSE, special = FALSE, hasMove = FALSE;

    if (item >= ITEMS_COUNT || IS_RETIRED_ITEM(item) || preset->ability >= ABILITIES_COUNT || preset->nature >= NUM_NATURES)
        return 0;
    if ((IS_MEGA_STONE(item) || item == ITEM_RED_ORB || item == ITEM_BLUE_ORB)
        && (!mega || !SchoolCanUseFormItem(species, item)))
        return 0;
    if (crystal && !zMoves)
        return 0;

    for (u32 i = 0; i < MAX_MON_MOVES; ++i)
    {
        u16 move = preset->moves[i];
        if (move == MOVE_NONE)
            continue;
        if (move >= MOVES_COUNT)
            return 0;
        hasMove = TRUE;
        // Kleen | Recommend four attacks with Assault Vest, even for
        // unusual status moves that can be selected in battle.
        if (item == ITEM_ASSAULT_VEST && IS_MOVE_STATUS(move))
            return 0;
        if (crystal && SchoolMatchesCrystal(species, item, move))
            matchesCrystal = TRUE;
        // Body Press and Foul Play do not use the holder's Attack.
        if (gBattleMoves[move].split == SPLIT_PHYSICAL && move != MOVE_BODY_PRESS && move != MOVE_FOUL_PLAY)
            physical = TRUE;
        if (gBattleMoves[move].split == SPLIT_SPECIAL)
            special = TRUE;
        if (move == MOVE_TRICK || move == MOVE_SWITCHEROO)
            canTrade = TRUE;
        if (MonKnowsMove(mon, move))
            score += 2;
    }

    // Choice items can also be deliberate gifts to disable a wall.
    if (!hasMove || (crystal && !matchesCrystal)
     || (!canTrade && ((item == ITEM_CHOICE_BAND && !physical) || (item == ITEM_CHOICE_SPECS && !special))))
        return 0;

    if (GetNature(mon) == preset->nature)
        score += 3;
    if (SchoolHasAbility(mon, preset->ability))
        score += 3;
    if (GetMonData(mon, MON_DATA_HELD_ITEM, NULL) == item)
        ++score;
    return score;
}

static const struct RoguePokemonCompetitiveSet *SelectSchoolPreset(struct Pokemon *mon,
        const struct RoguePokemonProfile *profile, bool32 mega, bool32 zMoves)
{
    const struct RoguePokemonCompetitiveSet *best = NULL;
    u16 species = GetMonData(mon, MON_DATA_SPECIES, NULL);
    u32 bestScore = 0;
    for (u32 i = 0; i < profile->competitiveSetCount; ++i)
    {
        const struct RoguePokemonCompetitiveSet *set = &profile->competitiveSets[i];
        u32 score = CalculatePresetDisplayScore(mon, set, species, mega, zMoves);
        if (score > bestScore)
        {
            best = set;
            bestScore = score;
        }
    }
    return best;
}

#if TESTING
// The automated battle harness always enables Mega and Z. Pass explicit
// permissions to exercise the real school selector before either ring.
const struct RoguePokemonCompetitiveSet *TestSelectSchoolPreset(struct Pokemon *mon,
        const struct RoguePokemonProfile *profile, bool32 mega, bool32 zMoves)
{
    return SelectSchoolPreset(mon, profile, mega, zMoves);
}
#endif

void ScriptMenu_DisplayRecommendedMonSet()
{
    u8 taskId;
    struct Pokemon* mon = &gPlayerParty[gSpecialVar_0x8004];
    u16 species = GetMonData(mon, MON_DATA_SPECIES, NULL);
    const struct RoguePokemonCompetitiveSet *preset = NULL;
    if (species != SPECIES_NONE && species < NUM_SPECIES && !GetMonData(mon, MON_DATA_IS_EGG, NULL))
        preset = SelectSchoolPreset(mon, &gRoguePokemonProfiles[species], IsMegaEvolutionEnabled(), IsZMovesEnabled());
    u8 windowId = CreateWindowFromRectWithBaseBlockOffset(12, 1, 14, 11, 8 * 8);

    PrintRecommendedMonSetToWindow(windowId, mon, preset);

    taskId = CreateTask(Task_DisplayRecommendedMonSetInput, 0);
    gTasks[taskId].data[0] = windowId;
}

static void Task_ShowItemDescriptionInput(u8 taskId)
{
}

static u8 const sText_ItemName[] = _("{COLOR BLUE}{STR_VAR_1}");

// Kleen | The field script uses 8004 for the recipe, 8005 for quantity,
// 8006 for the window and 8007 for the available Oran Berries.
static u16 PotionBerryCost(u16 item)
{
    switch (item)
    {
    case ITEM_POTION:       return 2;
    case ITEM_SUPER_POTION: return 5;
    case ITEM_HYPER_POTION: return 20;
    case ITEM_MAX_POTION:   return 40;
    default:                return 0;
    }
}

void ScriptMenu_PreparePotionBatch(void)
{
    u16 cost = PotionBerryCost(gSpecialVar_0x8004);

    gSpecialVar_0x8005 = 0;
    gSpecialVar_0x8006 = WINDOW_NONE;
    gSpecialVar_0x8007 = CountTotalItemQuantityInBag(ITEM_ORAN_BERRY);
    gSpecialVar_Result = cost != 0 && gSpecialVar_0x8007 >= cost;
    if (cost != 0)
    {
        CopyItemName(gSpecialVar_0x8004, gStringVar1);
        ConvertIntToDecimalStringN(gStringVar2, cost, STR_CONV_MODE_LEFT_ALIGN, 2);
    }
}

static void PrintPotionLine(u8 window, u8 y, const u8 *label, const u8 *value)
{
    int x = 142 - GetStringWidth(FONT_NORMAL, value, 0);
    AddTextPrinterParameterized(window, FONT_NORMAL, label, 2, y, TEXT_SKIP_DRAW, NULL);
    AddTextPrinterParameterized(window, FONT_NORMAL, value, x, y, TEXT_SKIP_DRAW, NULL);
}

static void DrawPotionBatch(u16 limit, bool32 first)
{
    u8 window = gSpecialVar_0x8006;
    u16 cost = PotionBerryCost(gSpecialVar_0x8004) * gSpecialVar_0x8005;
    u8 text[24];
    u8 *end;

    FillWindowPixelBuffer(window, PIXEL_FILL(1));
    end = StringCopy(text, COMPOUND_STRING("{COLOR BLUE}{SHADOW LIGHT_BLUE}×"));
    end = ConvertIntToDecimalStringN(end, gSpecialVar_0x8005, STR_CONV_MODE_LEFT_ALIGN, 3);
    end = StringCopy(end, COMPOUND_STRING(" / "));
    ConvertIntToDecimalStringN(end, limit, STR_CONV_MODE_LEFT_ALIGN, 3);
    PrintPotionLine(window, 0, ItemId_GetName(gSpecialVar_0x8004), text);
    ConvertIntToDecimalStringN(text, gSpecialVar_0x8007, STR_CONV_MODE_LEFT_ALIGN, 5);
    PrintPotionLine(window, 16, COMPOUND_STRING("Oran Berries"), text);
    ConvertIntToDecimalStringN(text, cost, STR_CONV_MODE_LEFT_ALIGN, 5);
    PrintPotionLine(window, 32, COMPOUND_STRING("Batch cost"), text);
    ConvertIntToDecimalStringN(text, gSpecialVar_0x8007 - cost, STR_CONV_MODE_LEFT_ALIGN, 5);
    PrintPotionLine(window, 48, COMPOUND_STRING("Left over"), text);
    CopyWindowToVram(window, first ? COPYWIN_FULL : COPYWIN_GFX);
}

// Kleen | gotonative polls once per frame. Use the shop's controls and
// allow a whole stack per brew, even when the shop's 99-item cap is lower.
bool8 ScriptMenu_ChoosePotionBatch(void)
{
    u16 price = PotionBerryCost(gSpecialVar_0x8004);
    s16 quantity = gSpecialVar_0x8005;
    u8 window = gSpecialVar_0x8006;
    u16 limit = price ? min(MAX_BAG_ITEM_CAPACITY, gSpecialVar_0x8007 / price) : 0;

    gSpecialVar_Result = FALSE;
    if (window == WINDOW_NONE)
    {
        struct WindowTemplate template = CreateWindowTemplate(0, 11, 2, 18, 8, 15, 100);
        if (!limit)
            return TRUE;
        window = AddWindow(&template);
        if (window == WINDOW_NONE)
            return TRUE;
        PutWindowTilemap(window);
        SetStandardWindowBorderStyle(window, FALSE);
        gSpecialVar_0x8006 = window;
        gSpecialVar_0x8005 = 1;
        DrawPotionBatch(limit, TRUE);
        return FALSE;
    }

    if (AdjustQuantityAccordingToDPadInput(&quantity, limit))
    {
        gSpecialVar_0x8005 = quantity;
        DrawPotionBatch(limit, FALSE);
        return FALSE;
    }
    if (!JOY_NEW(A_BUTTON | B_BUTTON))
        return FALSE;

    PlaySE(SE_SELECT);
    ClearStdWindowAndFrameToTransparent(window, FALSE);
    CopyWindowToVram(window, COPYWIN_MAP);
    RemoveWindow(window);
    gSpecialVar_0x8006 = WINDOW_NONE;
    if (JOY_NEW(B_BUTTON))
    {
        gSpecialVar_0x8005 = 0;
        return TRUE;
    }

    CopyItemName(gSpecialVar_0x8004, gStringVar1);
    ConvertIntToDecimalStringN(gStringVar2, quantity, STR_CONV_MODE_LEFT_ALIGN, 3);
    ConvertIntToDecimalStringN(gStringVar3, quantity * price, STR_CONV_MODE_LEFT_ALIGN, 5);
    gSpecialVar_Result = TRUE;
    return TRUE;
}

// Kleen | When no new slot can be opened, AddBagItem only accepts a
// quantity that fits in one stack. Use all partial stacks in that case.
static bool32 AddBrewedPotions(u16 item, u16 quantity)
{
    struct BagPocket *pocket = &gBagPockets[ItemId_GetPocket(item) - 1];
    u32 i;

    if (GetBagUnreservedFreeSlots() && pocket->capacity < 255)
        return AddBagItem(item, quantity);

    for (i = 0; i < pocket->capacity && quantity; ++i)
    {
        struct ItemSlot *slot = &pocket->itemSlots[i];
        if (slot->itemId == item)
        {
            u16 count = GetBagItemQuantity(&slot->quantity);
            if (count < MAX_BAG_ITEM_CAPACITY)
            {
                u16 add = min(quantity, MAX_BAG_ITEM_CAPACITY - count);
                SetBagItemQuantity(&slot->quantity, count + add);
                quantity -= add;
            }
        }
    }
    return quantity == 0;
}

void ScriptMenu_BrewPotionBatch(void)
{
    u16 item = gSpecialVar_0x8004;
    u16 quantity = gSpecialVar_0x8005;
    u16 cost = PotionBerryCost(item);
    struct ItemSlot *backup;
    const u32 size = sizeof(gSaveBlockWorldPtr->bagPockets);

    gSpecialVar_Result = FALSE;
    gSpecialVar_0x8005 = 0;
    if (!cost || !quantity || quantity > MAX_BAG_ITEM_CAPACITY
        || !CheckBagHasItem(ITEM_ORAN_BERRY, cost * quantity))
        return;

    // Kleen | Removing the last berries may free the only slot. Restore
    // the original stacks and their order if the entire batch won't fit.
    backup = Alloc(size);
    if (backup == NULL)
        return;
    memcpy(backup, gSaveBlockWorldPtr->bagPockets, size);
    if (RemoveBagItem(ITEM_ORAN_BERRY, cost * quantity) && AddBrewedPotions(item, quantity))
    {
        gSpecialVar_Result = TRUE;
    }
    else
    {
        memcpy(gSaveBlockWorldPtr->bagPockets, backup, size);
        UpdateBagItemsPointers();
    }
    Free(backup);
}

static void PrintItemDescriptionToWindow(u8 windowId, u16 itemId)
{
    FillWindowPixelBuffer(windowId, PIXEL_FILL(1));
    SetStandardWindowBorderStyle(windowId, 0);

    StringCopy(gStringVar1, ItemId_GetName(itemId));
    StringExpandPlaceholders(gStringVar4, sText_ItemName);

    gTextFlags.replaceScrollWithNewLine = TRUE;
    AddTextPrinterParameterized(windowId, FONT_NORMAL, gStringVar4, 0, 0, TEXT_SKIP_DRAW, NULL);
    AddTextPrinterParameterized(windowId, FONT_NORMAL, ItemId_GetDescription(itemId), 0, 14, TEXT_SKIP_DRAW, NULL);
    gTextFlags.replaceScrollWithNewLine = FALSE;

    CopyWindowToVram(windowId, COPYWIN_FULL);
}

void ScriptMenu_ShowItemDescription()
{
    u8 taskId;
    u8 windowId = CreateWindowFromRect(1, 4, 13, 8);

    PrintItemDescriptionToWindow(windowId, gSpecialVar_0x8004);

    taskId = CreateTask(Task_ShowItemDescriptionInput, 0);
    gTasks[taskId].data[0] = windowId;
}

void ScriptMenu_HideItemDescription()
{
    u8 taskId = FindTaskIdByFunc(Task_ShowItemDescriptionInput);

    if (taskId == TASK_NONE)
        return;

    ClearStdWindowAndFrame(gTasks[taskId].data[0], TRUE);
    RemoveWindow(gTasks[taskId].data[0]);
    DestroyTask(taskId);
}

static u8 const sText_RogueAssistant[] = _("{COLOR BLUE}Rogue Assistant");
static u8 const sText_RogueAssistantInfo[] = _("Download from:\n{COLOR BLUE}https://rogue.assist.pokabbie.com\n\n{COLOR RED}Never download from other links!");

static void PrintRogueAssistantNoticToWindow(u8 windowId)
{
    FillWindowPixelBuffer(windowId, PIXEL_FILL(1));
    SetStandardWindowBorderStyle(windowId, 0);

    AddTextPrinterParameterized(windowId, FONT_NORMAL, sText_RogueAssistant, 0, 0, TEXT_SKIP_DRAW, NULL);
    AddTextPrinterParameterized(windowId, FONT_NARROW, sText_RogueAssistantInfo, 0, 14, TEXT_SKIP_DRAW, NULL);

    CopyWindowToVram(windowId, COPYWIN_FULL);
}

static void Task_ShowRogueAssistantNoticeInput(u8 taskId)
{
}

void ScriptMenu_ShowRogueAssistantNotice()
{
    u8 taskId;
    u8 windowId = CreateWindowFromRect(4, 1, 20, 10);

    PrintRogueAssistantNoticToWindow(windowId);

    taskId = CreateTask(Task_ShowRogueAssistantNoticeInput, 0);
    gTasks[taskId].data[0] = windowId;
}

void ScriptMenu_HideRogueAssistantNotice()
{
    u8 taskId = FindTaskIdByFunc(Task_ShowRogueAssistantNoticeInput);

    if (taskId == TASK_NONE)
        return;

    ClearStdWindowAndFrame(gTasks[taskId].data[0], TRUE);
    RemoveWindow(gTasks[taskId].data[0]);
    DestroyTask(taskId);
}
