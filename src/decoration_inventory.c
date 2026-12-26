#include "global.h"
#include "constants/decorations.h"
#include "decoration.h"
#include "decoration_inventory.h"

EWRAM_DATA struct DecorationInventory gDecorationInventories[DECORCAT_COUNT] = {};

#define SET_DECOR_INV(i, ptr) {\
    gDecorationInventories[i].items = ptr;\
    gDecorationInventories[i].size = ARRAY_COUNT(ptr);\
}

void SetDecorationInventoriesPointers(void)
{
    //SET_DECOR_INV(DECORCAT_DESK, gSaveBlockWorldPtr->decorationDesks);  [FOUR_SAVE_BLOCKS]
    //SET_DECOR_INV(DECORCAT_CHAIR, gSaveBlockWorldPtr->decorationChairs);
    //SET_DECOR_INV(DECORCAT_PLANT, gSaveBlockWorldPtr->decorationPlants);
    //SET_DECOR_INV(DECORCAT_ORNAMENT, gSaveBlockWorldPtr->decorationOrnaments);
    //SET_DECOR_INV(DECORCAT_MAT, gSaveBlockWorldPtr->decorationMats);
    //SET_DECOR_INV(DECORCAT_POSTER, gSaveBlockWorldPtr->decorationPosters);
    //SET_DECOR_INV(DECORCAT_DOLL, gSaveBlockWorldPtr->decorationDolls);
    //SET_DECOR_INV(DECORCAT_CUSHION, gSaveBlockWorldPtr->decorationCushions);
    InitDecorationContextItems();
}

static void ClearDecorationInventory(u8 category)
{
    u8 i;
    for (i = 0; i < gDecorationInventories[category].size; i ++)
        gDecorationInventories[category].items[i] = DECOR_NONE;
}

void ClearDecorationInventories(void)
{
    u8 category;
    for (category = 0; category < DECORCAT_COUNT; category++)
        ClearDecorationInventory(category);
}

s8 GetFirstEmptyDecorSlot(u8 category)
{
    s8 i;
    for (i = 0; i < (s8)gDecorationInventories[category].size; i++)
    {
        if (gDecorationInventories[category].items[i] == DECOR_NONE)
            return i;
    }

    return -1;
}

bool8 CheckHasDecoration(u8 decor)
{
    return FALSE;
}

bool8 DecorationAdd(u8 decor)
{
    return FALSE;
}

bool8 DecorationCheckSpace(u8 decor)
{
    return FALSE;
}

s8 DecorationRemove(u8 decor)
{
    return 0;
}

void CondenseDecorationsInCategory(u8 category)
{
    u8 i;
    u8 j;
    u8 tmp;

    for (i = 0; i < gDecorationInventories[category].size; i ++)
    {
        for (j = i + 1; j < gDecorationInventories[category].size; j ++)
        {
            if (gDecorationInventories[category].items[j] != DECOR_NONE && (gDecorationInventories[category].items[i] == DECOR_NONE || gDecorationInventories[category].items[i] > gDecorationInventories[category].items[j]))
            {
                tmp = gDecorationInventories[category].items[i];
                gDecorationInventories[category].items[i] = gDecorationInventories[category].items[j];
                gDecorationInventories[category].items[j] = tmp;
            }
        }
    }
}

u8 GetNumOwnedDecorationsInCategory(u8 category)
{
    u8 i;
    u8 ct;

    ct = 0;
    for (i = 0; i < gDecorationInventories[category].size; i++)
    {
        if (gDecorationInventories[category].items[i] != DECOR_NONE)
            ct++;
    }

    return ct;
}

u8 GetNumOwnedDecorations(void)
{
    u8 category;
    u8 count;

    count = 0;
    for (category = 0; category < DECORCAT_COUNT; category++)
        count += GetNumOwnedDecorationsInCategory(category);

    return count;
}
