#include "global.h"
#include "constants/rgb.h"
#include "test/test.h"
#include "rogue_player_customisation.h"

TEST("Outfit RGB555 colours preserve all channels and the adjacent title setting")  /* OUTFIT_COLORS */
{
    static const u16 colours[] = { RGB(31, 19, 13), RGB(2, 9, 31), RGB(4, 31, 6) };
    struct SaveBlockPlayer original = *gSaveBlockPlayerPtr;
    u32 i;
    gSaveBlockPlayerPtr->titleScreenVariant = 3;
    for (i = 0; i < PLAYER_OUTFIT_STYLE_COUNT; i++)
        RoguePlayer_SetOutfitStyle(i, colours[i]);
    EXPECT_EQ(gSaveBlockPlayerPtr->titleScreenVariant, 3);
    for (i = 0; i < PLAYER_OUTFIT_STYLE_COUNT; i++)
        EXPECT_EQ(RoguePlayer_GetOutfitStyle(i), colours[i]);
    *gSaveBlockPlayerPtr = original;
}

TEST("Randomise Colours varies each layer without changing the outfit or title")  /* OUTFIT_COLORS */
{
    struct SaveBlockPlayer original = *gSaveBlockPlayerPtr;
    u16 first[PLAYER_OUTFIT_STYLE_COUNT];
    u32 i, j, changed = 0;
    gSaveBlockPlayerPtr->titleScreenVariant = 2;
    RoguePlayer_SetOutfitId(1);
    for (i = 0; i < 64; i++)
    {
        RoguePlayer_RandomiseOutfit(FALSE);
        EXPECT_EQ(gSaveBlockPlayerPtr->titleScreenVariant, 2);
        EXPECT_EQ(RoguePlayer_GetOutfitId(), 1);
        for (j = 0; j < PLAYER_OUTFIT_STYLE_COUNT; j++)
        {
            u16 colour = RoguePlayer_GetOutfitStyle(j);
            if (!i)
                first[j] = colour;
            else if (colour != first[j])
                changed |= 1u << j;
        }
    }
    EXPECT_EQ(changed, (1u << PLAYER_OUTFIT_STYLE_COUNT) - 1);
    *gSaveBlockPlayerPtr = original;
}
