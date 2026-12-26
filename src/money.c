#include "global.h"
#include "money.h"
#include "graphics.h"
#include "event_data.h"
#include "string_util.h"
#include "text.h"
#include "menu.h"
#include "window.h"
#include "sprite.h"
#include "strings.h"
#include "decompress.h"

#include "rogue.h"
#include "rogue_quest.h"

EWRAM_DATA static u8 sMoneyBoxWindowId = WINDOW_NONE;  /* VENDING_BALANCE */
EWRAM_DATA static u8 sMoneyLabelSpriteId = SPRITE_NONE;

#define MONEY_LABEL_TAG 0x2722

static const struct OamData sOamData_MoneyLabel =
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
    .priority = 0,
    .paletteNum = 0,
    .affineParam = 0,
};

static const union AnimCmd sSpriteAnim_MoneyLabel[] =
{
    ANIMCMD_FRAME(0, 0),
    ANIMCMD_END
};

static const union AnimCmd *const sSpriteAnimTable_MoneyLabel[] =
{
    sSpriteAnim_MoneyLabel,
};

static const struct SpriteTemplate sSpriteTemplate_MoneyLabel =
{
    .tileTag = MONEY_LABEL_TAG,
    .paletteTag = MONEY_LABEL_TAG,
    .oam = &sOamData_MoneyLabel,
    .anims = sSpriteAnimTable_MoneyLabel,
    .images = NULL,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCallbackDummy
};

static const struct CompressedSpriteSheet sSpriteSheet_MoneyLabel =
{
    .data = gShopMenuMoney_Gfx,
    .size = 256,
    .tag = MONEY_LABEL_TAG,
};

static const struct CompressedSpritePalette sSpritePalette_MoneyLabel =
{
    .data = gShopMenu_Pal,
    .tag = MONEY_LABEL_TAG
};

u32 GetMoney(u32 *moneyPtr)
{
    return *moneyPtr ^ gSaveBlockPlayerPtr->encryptionKey;  /* FOUR_SAVE_BLOCKS */
}

void SetMoney(u32 *moneyPtr, u32 newValue)  /* FOUR_SAVE_BLOCKS */
{
    *moneyPtr = gSaveBlockPlayerPtr->encryptionKey ^ newValue;
}

bool8 IsEnoughMoney(u32 *moneyPtr, u32 cost)
{
    if (GetMoney(moneyPtr) >= cost)
        return TRUE;
    else
        return FALSE;
}

void AddMoney(u32 *moneyPtr, u32 toAdd)
{
    u32 toSet = GetMoney(moneyPtr);

    // can't have more money than MAX
    if (toSet + toAdd > MAX_MONEY)
    {
        toSet = MAX_MONEY;
    }
    else
    {
        toSet += toAdd;
        // check overflow, can't have less money after you receive more
        if (toSet < GetMoney(moneyPtr))
            toSet = MAX_MONEY;
    }

    SetMoney(moneyPtr, toSet);
}

void RemoveMoney(u32 *moneyPtr, u32 toSub)
{
    u32 toSet = GetMoney(moneyPtr);

    // can't subtract more than you already have
    if (toSet < toSub)
        toSet = 0;
    else
        toSet -= toSub;

    SetMoney(moneyPtr, toSet);
}

bool8 IsEnoughForCostInVar0x8005(void)
{
    return IsEnoughMoney(&gSaveBlockWorldPtr->money, gSpecialVar_0x8005);  /* FOUR_SAVE_BLOCKS */
}

void SubtractMoneyFromVar0x8005(void)
{
    RemoveMoney(&gSaveBlockWorldPtr->money, gSpecialVar_0x8005);
}

void PrintMoneyAmountInMoneyBox(u8 windowId, int amount, u8 speed)
{
    PrintMoneyAmount(windowId, 38, 1, amount, speed);
}

void PrintMoneyAmountInMoneyBoxCustom(u8 windowId, int amount, u8 speed, const u8* expandStr)
{
    // TODO - Should be smarter with x offset
    PrintMoneyAmountCustom(windowId, 33, 1, amount, speed, expandStr);
}

void PrintMoneyAmount(u8 windowId, u8 x, u8 y, int amount, u8 speed)
{
    PrintMoneyAmountCustom(windowId, x, y, amount, speed, gText_PokedollarVar1);
}

void PrintMoneyAmountCustom(u8 windowId, u8 x, u8 y, int amount, u8 speed, const u8* expandStr)
{
    u8 *txtPtr;
    s32 strLength;

    ConvertIntToDecimalStringN(gStringVar1, amount, STR_CONV_MODE_LEFT_ALIGN, 6);

    strLength = 6 - StringLength(gStringVar1);
    txtPtr = gStringVar4;

    while (strLength-- > 0)
        *(txtPtr++) = CHAR_SPACER;

    StringExpandPlaceholders(txtPtr, expandStr);
    AddTextPrinterParameterized(windowId, FONT_NORMAL, gStringVar4, x, y, speed, NULL);
}

void PrintMoneyAmountInMoneyBoxWithBorder(u8 windowId, u16 tileStart, u8 pallete, int amount)
{
    DrawStdFrameWithCustomTileAndPalette(windowId, FALSE, tileStart, pallete);
    PrintMoneyAmountInMoneyBox(windowId, amount, 0);
}

void PrintMoneyAmountInMoneyBoxWithBorderCustom(u8 windowId, u16 tileStart, u8 pallete, int amount, const u8* expandStr)
{
    DrawStdFrameWithCustomTileAndPalette(windowId, FALSE, tileStart, pallete);
    PrintMoneyAmountInMoneyBoxCustom(windowId, amount, 0, expandStr);
}

// Kleen: the vending script closes before giveitem, then reaches a  [VENDING_BALANCE]
// common hide after the reward. A closed box must never touch a reused ID.
static bool32 MoneyBoxIsOpen(void)  /* VENDING_BALANCE */
{
    if (sMoneyBoxWindowId < WINDOWS_MAX)
    {
        const struct Window *win = &gWindows[sMoneyBoxWindowId];
        return win->tileData && win->window.bg == 0
            && win->window.width == 10 && win->window.height == 2;
    }
    return FALSE;
}

void ChangeAmountInMoneyBox(int amount)
{
    if (!MoneyBoxIsOpen())  /* VENDING_BALANCE */
        return;
    FillWindowPixelBuffer(sMoneyBoxWindowId, PIXEL_FILL(1));
    PrintMoneyAmountInMoneyBox(sMoneyBoxWindowId, amount, 0);
}

void DrawMoneyBox(int amount, u8 x, u8 y)
{
    struct WindowTemplate template;

    if (MoneyBoxIsOpen())  /* VENDING_BALANCE */
        HideMoneyBox();
    SetWindowTemplateFields(&template, 0, x + 1, y + 1, 10, 2, 15, 8);
    sMoneyBoxWindowId = AddWindow(&template);
    if (sMoneyBoxWindowId == WINDOW_NONE)
        return;

    // Kleen: finish both the frame and the amount before publishing BG0.
    PrintMoneyAmountInMoneyBoxWithBorder(sMoneyBoxWindowId, 0x214, 14, amount);
    CopyWindowToVram(sMoneyBoxWindowId, COPYWIN_MAP);
    AddMoneyLabelObject((8 * x) + 19, (8 * y) + 11);
}

void HideMoneyBox(void)
{
    if (!MoneyBoxIsOpen())  /* VENDING_BALANCE */
        return;
    RemoveMoneyLabelObject();
    ClearStdWindowAndFrameToTransparent(sMoneyBoxWindowId, FALSE);
    // Kleen: remove tile references, border included. A GFX upload here
    // would read freed pixels on the next VBlank and leave the old map up.
    CopyWindowToVram(sMoneyBoxWindowId, COPYWIN_MAP);
    RemoveWindow(sMoneyBoxWindowId);
    sMoneyBoxWindowId = WINDOW_NONE;
}

void AddMoneyLabelObject(u16 x, u16 y)
{
    // Kleen: a crowded route can run out of object tiles, palettes or
    // sprites independently. Keep the amount usable without the label.
    sMoneyLabelSpriteId = SPRITE_NONE;
    LoadCompressedSpriteSheet(&sSpriteSheet_MoneyLabel);
    if (GetSpriteTileStartByTag(MONEY_LABEL_TAG) == TAG_NONE)
        return;
    LoadCompressedSpritePalette(&sSpritePalette_MoneyLabel);
    if (IndexOfSpritePaletteTag(MONEY_LABEL_TAG) != 0xFF)  /* VENDING_BALANCE */
        sMoneyLabelSpriteId = CreateSprite(&sSpriteTemplate_MoneyLabel, x, y, 0);
    if (sMoneyLabelSpriteId >= MAX_SPRITES)
    {
        FreeSpriteTilesByTag(MONEY_LABEL_TAG);
        FreeSpritePaletteByTag(MONEY_LABEL_TAG);
        sMoneyLabelSpriteId = SPRITE_NONE;
    }
}

void RemoveMoneyLabelObject(void)
{
    if (sMoneyLabelSpriteId < MAX_SPRITES && gSprites[sMoneyLabelSpriteId].inUse  /* VENDING_BALANCE */
     && gSprites[sMoneyLabelSpriteId].template == &sSpriteTemplate_MoneyLabel)
        DestroySpriteAndFreeResources(&gSprites[sMoneyLabelSpriteId]);
    sMoneyLabelSpriteId = SPRITE_NONE;
}
