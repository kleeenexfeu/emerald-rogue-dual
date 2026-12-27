#include "global.h"
#include "battle.h"
#include "battle_main.h"
#include "main.h"
#include "battle_anim.h"
#include "battle_controllers.h"
#include "malloc.h"
#include "battle_gfx_sfx_util.h"
#include "decompress.h"
#include "dma3.h"
#include "mon_idle.h"
#include "palette.h"
#include "test/test.h"

extern void TestLoadBattlerIdle(u32 position, u32 species, u8 gender);

static void LoadBack(u32 pos, u32 species, u8 gender)
{
    const struct SpeciesInfo *info = &gSpeciesInfo[species];
    const u32 *pic = gender == MON_FEMALE && info->backPicFemale ? info->backPicFemale : info->backPic;
    LZ77UnCompWram(pic, gMonSpritesGfxPtr->sprites.byte[pos]);
    TestLoadBattlerIdle(pos, species, gender);
}

static void BeginBackPlacement(void)
{
    u32 pos;
    gMain.inBattle = TRUE;
    gBattleTypeFlags = 0;
    gPlayerPartyCount = 2;
    gBattlersCount = MAX_BATTLERS_COUNT;
    for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
    {
        gBattlerPositions[pos] = pos;
        gBattlerSpriteIds[pos] = MAX_SPRITES;
    }
    AllocateMonSpritesGfx();
}

TEST("Kleen back placement - singles, both doubles slots and replacement art")
{
    BeginBackPlacement();
    // Kleen | Venonat ends at row 54 in all poses. A centre of 89
    // puts that row on screen row 111, just above the command border.
    LoadBack(0, SPECIES_VENONAT, MON_MALE);
    EXPECT_EQ(GetBattlerSpriteFinal_Y(0, SPECIES_VENONAT, FALSE), 89);
    EXPECT_EQ(GetBattlerSpriteFinal_Y(0, SPECIES_CHARIZARD, FALSE), 81);
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    LoadBack(2, SPECIES_VENONAT, MON_MALE);
    EXPECT_EQ(GetBattlerSpriteFinal_Y(0, SPECIES_VENONAT, FALSE), 89);
    EXPECT_EQ(GetBattlerSpriteFinal_Y(2, SPECIES_VENONAT, FALSE), 89);
    LoadBack(0, SPECIES_BUTTERFREE, MON_MALE);
    EXPECT_EQ(GetBattlerSpriteFinal_Y(0, SPECIES_BUTTERFREE, FALSE), 95);
    LoadBack(0, SPECIES_BUTTERFREE, MON_FEMALE);
    EXPECT_EQ(GetBattlerSpriteFinal_Y(0, SPECIES_BUTTERFREE, FALSE), 93);
    LoadBack(0, SPECIES_MUNKIDORI, MON_MALE);
    EXPECT_EQ(GetBattlerSpriteFinal_Y(0, SPECIES_MUNKIDORI, FALSE), 82);
    EXPECT_EQ(GetBattlerSpriteFinal_Y(2, SPECIES_VENONAT, FALSE), 89);
    LoadBack(2, SPECIES_CHARIZARD, MON_MALE);
    EXPECT_EQ(GetBattlerSpriteFinal_Y(2, SPECIES_CHARIZARD, FALSE), 89);
    FreeMonSpritesGfx();
}

TEST("Kleen back placement - hover apex touches the window before and after a pause")
{
    u32 tick, pos;
    BeginBackPlacement();
    ResetSpriteData();
    ClearDma3Requests();
    AllocateBattleSpritesData();
    gBattleResources = AllocZeroed(sizeof(*gBattleResources));
    gBattleOutcome = gAbsentBattlerFlags = gBattleControllerExecFlags = 0;
    gAnimScriptActive = gPaletteFade.active = FALSE;
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    for (pos = 0; pos <= 2; pos += 2)
    {
        LoadBack(pos, SPECIES_COMBEE, MON_MALE);
        gBattlerSpriteIds[pos] = pos;
        gBattleMons[pos].hp = 100;
        gSprites[pos] = (struct Sprite){
            .inUse = TRUE, .animEnded = TRUE, .callback = SpriteCallbackDummy,
            .images = gMonSpritesGfxPtr->frameImages[pos],
            .x = GetBattlerSpriteCoord(pos, BATTLER_COORD_X),
            .y = GetBattlerSpriteFinal_Y(pos, SPECIES_COMBEE, FALSE),
            .centerToCornerVecY = -32,
        };
    }
    EXPECT_EQ(gSprites[0].y, 96);
    EXPECT_EQ(gSprites[2].y, 99);
    for (tick = 0; tick < 193; ++tick)
    {
        gAnimScriptActive = tick == 96;
        BuildBattlerOamBuffer();
        for (pos = 0; pos <= 2; pos += 2)
        {
            // Kleen | All four poses end at row 47. The left slot
            // starts on a high tip and the right starts at the trough.
            u32 bottom = gSprites[pos].oam.y + 47;
            EXPECT(bottom >= 111);
            if (tick % 97 == 0 || tick == 96)
                EXPECT_EQ(bottom, pos == 2 ? 114 : 111);
            if (tick % 97 == 24)
                EXPECT_EQ(bottom, pos == 2 ? 111 : 114);
            EXPECT_EQ(gSprites[pos].y2, 0);
        }
    }
    gPlayerPartyCount = 1;
    EXPECT_EQ(GetBattlerSpriteFinal_Y(0, SPECIES_COMBEE, FALSE), 99);
    ResetSpriteData();
    FREE_AND_SET_NULL(gBattleResources);
    FreeBattleSpritesData();
    FreeMonSpritesGfx();
}

TEST("Kleen back placement - Venomoth keeps its cropped wings behind the command window")
{
    u32 slot, tick;
    BeginBackPlacement();
    ResetSpriteData();
    ClearDma3Requests();
    AllocateBattleSpritesData();
    gBattleResources = AllocZeroed(sizeof(*gBattleResources));
    gBattleOutcome = gAbsentBattlerFlags = gBattleControllerExecFlags = 0;
    gAnimScriptActive = gPaletteFade.active = FALSE;

    for (slot = 0; slot < 3; ++slot)
    {
        u32 pos = slot == 2 ? B_POSITION_PLAYER_RIGHT : B_POSITION_PLAYER_LEFT;
        struct Sprite *sprite = &gSprites[pos];
        struct Sprite *bounce;
        u32 poses = 0, highest = DISPLAY_HEIGHT;
        gBattleTypeFlags = slot == 0 ? 0 : BATTLE_TYPE_DOUBLE;
        LoadBack(pos, SPECIES_VENOMOTH, MON_MALE);
        gBattlerSpriteIds[pos] = pos;
        gBattleMons[pos].hp = 100;
        *sprite = (struct Sprite){
            .inUse = TRUE, .animEnded = TRUE, .callback = SpriteCallbackDummy,
            .images = gMonSpritesGfxPtr->frameImages[pos],
            .x = GetBattlerSpriteCoord(pos, BATTLER_COORD_X),
            .y = GetBattlerSpriteFinal_Y(pos, SPECIES_VENOMOTH, FALSE),
            .centerToCornerVecY = -32,
        };
        sprite->oam.tileNum = (OBJ_VRAM1 - OBJ_VRAM0 + pos * MON_PIC_SIZE) / TILE_SIZE_4BPP;
        EXPECT_EQ(sprite->y, slot == 2 ? 92 : 87);
        DoBounceEffect(pos, BOUNCE_MON, 7, 1);
        bounce = &gSprites[gBattleSpritesDataPtr->healthBoxesData[pos].battlerBounceSpriteId];
        // Kleen | Trace one figure eight at rest and another during selection.
        // Row 59 is the cut edge and row 112 is the first hidden screen row.
        for (tick = 0; tick < 192; ++tick)
        {
            u32 edge;
            if (tick >= 96)
                bounce->callback(bounce);
            UpdateBattlerIdles();
            BuildBattlerOamBuffer();
            ProcessSpriteCopyRequests();
            poses |= 1u << gMonSpritesGfxPtr->idle[pos].frame;
            edge = sprite->oam.y + 59;
            EXPECT(edge >= 112);
            if (edge < highest)
                highest = edge;
        }
        EXPECT_EQ(poses, 15);
        EXPECT_EQ(highest, slot == 2 ? 117 : 112);
        EndBounceEffect(pos, BOUNCE_MON);
        sprite->inUse = FALSE;
        gBattlerSpriteIds[pos] = MAX_SPRITES;
    }
    ResetSpriteData();
    FREE_AND_SET_NULL(gBattleResources);
    FreeBattleSpritesData();
    FreeMonSpritesGfx();
}
