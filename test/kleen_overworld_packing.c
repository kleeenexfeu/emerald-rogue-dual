#include "global.h"
#include "test/test.h"
#include "event_object_movement.h"
#include "packed_overworld.h"
#include "rogue.h"
#include "sprite.h"
#include "constants/species.h"

extern const struct RogueFollowMonGraphicsInfo gFollowMonGraphicsInfo[NUM_SPECIES];

// Kleen | A masked sprite needs the newest queued pose before VBlank.
// Test the actual ROM tables, with a second species and raw data sharing
// the queue. No duplicate images or fixed pixel values in the test ROM.
TEST("Kleen overworld packed sprites keep independent frames through masks and VBlank")
{
    static const u16 species[] = { SPECIES_ZORUA_HISUIAN, SPECIES_RAYQUAZA };
    static const u8 poses[] = { 0, 1, 2, 4, 6, 8 };
    u32 *tiles = (u32 *)OBJ_VRAM0;
    u32 i, j, row, tile;
    s16 mask;

    ResetSpriteData();
    ClearSpriteCopyRequests();
    tile = 128;
    for (i = 0; i < ARRAY_COUNT(species); ++i)
    {
        const struct ObjectEventGraphicsInfo *gfx = gFollowMonGraphicsInfo[species[i]].objectEventGfxInfo;
        EXPECT_EQ(gfx->size, i ? 2048 : 512);
        for (j = 0; j < ARRAY_COUNT(poses); ++j)
        {
            const struct SpriteFrameImage *img = &gfx->images[poses[j]];
            EXPECT_EQ(img->size, gfx->size);
            EXPECT(IsPackedOverworldFrame(img->data));
            RequestSpriteCopy(img->data, (u8 *)&tiles[tile * 8], img->size);
            tile += img->size / TILE_SIZE_4BPP;
        }
    }

    // Replace the last large pose, then ask for private tiles immediately.
    {
        const struct SpriteFrameImage *img = gFollowMonGraphicsInfo[SPECIES_KYUREM].objectEventGfxInfo->images;
        RequestSpriteCopy(img[0].data, (u8 *)&tiles[(tile - 64) * 8], 2048);
        mask = CopySpriteTilesForFrame(tile - 64, 64);
        EXPECT(mask >= 0 && mask < 64);
        for (row = 0; row < 512; ++row)
            EXPECT_EQ(tiles[mask * 8 + row], *SpriteTileRows(img[0].data, row));
    }
    RequestSpriteCopy((const u8 *)species, (u8 *)&tiles[tile * 8], sizeof(species));
    BuildOamBuffer();
    ProcessSpriteCopyRequests();
    EXPECT_EQ(memcmp(&tiles[tile * 8], species, sizeof(species)), 0);
    EXPECT_EQ(memcmp(&tiles[(tile - 64) * 8], &tiles[mask * 8], 2048), 0);
    tile = 128;
    for (i = 0; i < ARRAY_COUNT(species); ++i)
    {
        const struct ObjectEventGraphicsInfo *gfx = gFollowMonGraphicsInfo[species[i]].objectEventGfxInfo;
        for (j = 0; j < ARRAY_COUNT(poses) - i; ++j)
        {
            const struct SpriteFrameImage *img = &gfx->images[poses[j]];
            for (row = 0; row < img->size / sizeof(u32); ++row)
                EXPECT_EQ(tiles[tile * 8 + row], *SpriteTileRows(img->data, row));
            tile += img->size / TILE_SIZE_4BPP;
        }
    }
    ResetSpriteData();
}
