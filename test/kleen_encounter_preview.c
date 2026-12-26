#include "global.h"
#include "test/test.h"
#include "event_data.h"
#include "event_object_movement.h"
#include "field_weather.h"
#include "constants/field_effects.h"
#include "field_effect.h"
#include "field_player_avatar.h"
#include "malloc.h"
#include "palette.h"
#include "pokemon_icon.h"
#include "rogue_adventurepaths.h"
#include "rogue_controller.h"
#include "rogue_save.h"
#include "rogue_settings.h"
#include "rogue_trainers.h"
#include "constants/rogue.h"
#include "constants/rgb.h"

// Kleen | Most tests reserve 15 slots to make the last allocation  [START_MENU_ICONS]
// deterministic. Occupying slot 15 forces the failure path, leaving it
// free allows exactly one shared preview palette. The forest test below
// uses the real overworld reservation instead of this artificial limit.
static void InitRoutePreview(void)
{
    FieldEffectActiveListClear();
    memset(gFieldEffectArguments, 0, sizeof(gFieldEffectArguments));
    ResetSpriteData();
    FreeAllSpritePalettes();
    SaveBlockRogue_ClearData();
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    memset(&gPlayerAvatar, 0, sizeof(gPlayerAvatar));
#ifdef ROGUE_DEBUG
    RogueDebug_SetConfigToggle(DEBUG_TOGGLE_INFO_PANEL, FALSE);
#endif
    // Kleen | Recreate the affected three-badge route. The packed gray
    // color 0x2D6B has equal red, green and blue components (11 each).
    // Written over these adjacent bytes on the little-endian GBA, it
    // gave route index 0x6B and level offset 0x2D (45). Check the fields
    // by name so a later link layout cannot invalidate the expectations.
    gRogueRun = (struct RogueRunData){
        .wildEncounters.species = { SPECIES_WHIRLIPEDE, SPECIES_SHELMET, SPECIES_JOLTIK },
        .currentDifficulty = 3, .shrineSpawnDifficulty = 12, .adventureRoomId = 4,
        .currentRouteIndex = 15, .currentLevelOffset = 2, .partySnapshotCount = 4,
        .rareShopEnabled = TRUE, .hasPendingRivalBattle = TRUE,
    };
    gRogueAdvPath = (struct RogueAdvPath){
        .currentRoomType = ADVPATH_ROOM_ROUTE,
        .currentRoomParams = { .roomIdx = 15, .perType.route.difficulty = ADVPATH_SUBROOM_ROUTE_AVERAGE },
    };
    gReservedSpritePaletteCount = 15;
}

static void CheckRoutePreview(void)
{
    EXPECT_EQ(gRogueRun.currentDifficulty, 3);
    EXPECT_EQ(gRogueRun.shrineSpawnDifficulty, 12);
    EXPECT_EQ(gRogueRun.adventureRoomId, 4);
    EXPECT_EQ(gRogueRun.currentRouteIndex, 15);
    EXPECT_EQ(gRogueRun.currentLevelOffset, 2);
    // Kleen | Verify the value used by both wild levels and EXP. With
    // three badges, the original 0x2D6B overwrite made this 45 - 45.
    EXPECT_EQ(Rogue_CalculatePlayerMonLvl(), 43);
    EXPECT_EQ(gRogueRun.partySnapshotCount, 4);
    EXPECT(gRogueRun.rareShopEnabled && gRogueRun.hasPendingRivalBattle);
    EXPECT_EQ(gRogueAdvPath.currentRoomParams.roomIdx, 15);
    EXPECT_EQ(gRogueAdvPath.currentRoomParams.perType.route.difficulty, ADVPATH_SUBROOM_ROUTE_AVERAGE);
}

static void EndRoutePreview(void)
{
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    FieldEffectActiveListClear();
    memset(gFieldEffectArguments, 0, sizeof(gFieldEffectArguments));
    ResetSpriteData();
    FreeAllSpritePalettes();
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    memset(&gRogueAdvPath, 0, sizeof(gRogueAdvPath));
}

TEST("Kleen Start menu preserves route and level data with no free sprite palettes")  /* START_MENU_ICONS */
{
    u32 i;
    InitRoutePreview();
    EXPECT_EQ(LoadSpritePalette(&gMonIconPaletteTable[1]), 15);
    for (i = 0; i < 3; ++i)
    {
        Rogue_CreateMiniMenuExtraGFX();
        CheckRoutePreview();
        EXPECT(!gSprites[0].inUse);
        Rogue_RemoveMiniMenuExtraGFX();
        EXPECT_EQ(IndexOfSpritePaletteTag(gMonIconPaletteTable[1].tag), 15);
    }
    EndRoutePreview();
}

TEST("Kleen Start menu shares one grayscale palette and frees it once on close")  /* START_MENU_ICONS */
{
    u32 i, j;
    InitRoutePreview();
    for (i = 0; i < 3; ++i)
    {
        Rogue_CreateMiniMenuExtraGFX();
        Rogue_CreateMiniMenuExtraGFX();
        CheckRoutePreview();
        for (j = 0; j < 3; ++j)
        {
            EXPECT(gSprites[j].inUse);
            EXPECT_EQ((u32)gSprites[j].oam.paletteNum, 15);
            // Kleen | The original lookup read a temporary template after
            // the stack had been reused. Check the tag after all creations.
            EXPECT_EQ(gSprites[j].template->paletteTag, GetSpritePaletteTagByPaletteNum(15));
            EXPECT_EQ(gSprites[j].images->size, 32 * 32 / 2);
        }
        EXPECT(!gSprites[3].inUse);
        for (j = 0; j < 16; ++j)
        {
            u16 color = gPlttBufferUnfaded[OBJ_PLTT_ID(15) + j];
            EXPECT_EQ(GET_R(color), GET_G(color));
            EXPECT_EQ(GET_R(color), GET_B(color));
        }
        Rogue_RemoveMiniMenuExtraGFX();
        Rogue_RemoveMiniMenuExtraGFX();
        EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), 15);
        for (j = 0; j < 3; ++j)
            EXPECT(!gSprites[j].inUse);
        ClearSpriteCopyRequests();
    }
    EndRoutePreview();
}

TEST("Kleen Start menu handles partial and failed icon tile allocations")  /* START_MENU_ICONS */
{
    u32 i;
    InitRoutePreview();
    for (i = 16; i < TOTAL_OBJ_TILE_COUNT; ++i)
        SpriteTileAllocBitmapOp(i, 1);
    Rogue_CreateMiniMenuExtraGFX();
    EXPECT(gSprites[0].inUse && !gSprites[1].inUse);
    Rogue_RemoveMiniMenuExtraGFX();
    EXPECT(!gSprites[0].inUse);
    EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), 15);
    for (i = 0; i < 16; ++i)
    {
        EXPECT(!SpriteTileAllocBitmapOp(i, 2));
        SpriteTileAllocBitmapOp(i, 1);
    }
    Rogue_CreateMiniMenuExtraGFX();
    EXPECT(!gSprites[0].inUse);
    EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), 15);
    Rogue_RemoveMiniMenuExtraGFX();
    CheckRoutePreview();
    EndRoutePreview();
}

TEST("Kleen Start menu leaves existing sprites and normal icon colors alone")  /* START_MENU_ICONS */
{
    u32 i;
    InitRoutePreview();
    gReservedSpritePaletteCount = 14;
    EXPECT_EQ(LoadSpritePalette(&gMonIconPaletteTable[0]), 14);
    Rogue_CreateMiniMenuExtraGFX();
    EXPECT(gSprites[0].inUse);
    EXPECT_EQ((u32)gSprites[0].oam.paletteNum, 15);
    Rogue_RemoveMiniMenuExtraGFX();
    ClearSpriteCopyRequests();
    EXPECT_EQ(IndexOfSpritePaletteTag(gMonIconPaletteTable[0].tag), 14);
    EXPECT_EQ(memcmp(&gPlttBufferUnfaded[OBJ_PLTT_ID(14)], gMonIconPaletteTable[0].data, PLTT_SIZE_4BPP), 0);

    for (i = 0; i < MAX_SPRITES; ++i)
        EXPECT_EQ(CreateSprite(&gDummySpriteTemplate, 0, 0, 0), i);
    Rogue_CreateMiniMenuExtraGFX();
    Rogue_RemoveMiniMenuExtraGFX();
    EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), 15);
    for (i = 0; i < MAX_SPRITES; ++i)
        EXPECT(gSprites[i].inUse && gSprites[i].template == &gDummySpriteTemplate);
    CheckRoutePreview();
    EndRoutePreview();
}

TEST("Kleen field effects skip an unavailable palette and advance the script")  /* START_MENU_ICONS */
{
    const struct SpritePalette *palette = &gMonIconPaletteTable[0];
    u8 *script = (u8 *)&palette;
    InitRoutePreview();
    gReservedSpritePaletteCount = 16;
    FieldEffectScript_LoadFadedPalette(&script);
    EXPECT(script == (u8 *)&palette + sizeof(palette));
    MultiplyInvertedPaletteRGBComponents(OBJ_PLTT_ID(0xFF) + 2, 16, 16, 16);
    CheckRoutePreview();
    EndRoutePreview();
}

// Kleen | Run the actual field scripts. The first effect comes from the
// end of the sprite array and the menu icons come from the beginning.
static void StartSpawnVisual(u8 visual)
{
    memset(gFieldEffectArguments, 0, sizeof(gFieldEffectArguments));
    gFieldEffectArguments[3] = visual;
    FieldEffectStart(FLDEFF_BUBBLES);
}

static void FinishSpawnVisual(struct Sprite *sprite)
{
    // Kleen | Exercise the template's actual end callback, including
    // the effect ID it removes and any palette shared with a sibling.
    EXPECT(sprite->inUse);
    sprite->animEnded = TRUE;
    sprite->callback(sprite);
    EXPECT(!sprite->inUse);
    ClearSpriteCopyRequests();
}

// Kleen | Exercise the exact capacity boundary with the real allocator.
// Eleven reserved slots plus two weather tags, walking grass and a splash
// leave one slot for the entire grid. The order here makes the slot numbers
// predictable. In play the tags can arrive in a different order. Reopening
// Start must repeatedly return just its slot, preserving both active IDs.
TEST("Kleen forest keeps both live effects and weather through 40 Start cycles")  /* FIELD_EFFECT_LIFETIME START_MENU_ICONS */
{
    struct Sprite *grass = &gSprites[MAX_SPRITES - 1];
    struct Sprite *splash = &gSprites[MAX_SPRITES - 2];
    u32 i;
    InitRoutePreview();
    FreeAndReserveObjectSpritePalettes();
    EXPECT_EQ(gReservedSpritePaletteCount, 11);
    EXPECT_EQ(AllocSpritePalette(PALTAG_WEATHER), 11);
    EXPECT_EQ(AllocSpritePalette(PALTAG_WEATHER_2), 12);
    FieldEffectStart(FLDEFF_TALL_GRASS);
    StartSpawnVisual(SPAWN_VISUAL_WATER);
    EXPECT(grass->inUse && splash->inUse);
    EXPECT_EQ((u32)grass->oam.paletteNum, 13);
    EXPECT_EQ((u32)splash->oam.paletteNum, 14);

    for (i = 0; i < 40; ++i)
    {
        Rogue_CreateMiniMenuExtraGFX();
        EXPECT(gSprites[0].inUse && gSprites[2].inUse);
        EXPECT_EQ((u32)gSprites[0].oam.paletteNum, 15);
        EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), 0xFF);
        CheckRoutePreview();
        Rogue_RemoveMiniMenuExtraGFX();
        ClearSpriteCopyRequests();
        EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), 15);
        EXPECT_EQ(IndexOfSpritePaletteTag(PALTAG_WEATHER), 11);
        EXPECT_EQ(IndexOfSpritePaletteTag(PALTAG_WEATHER_2), 12);
        EXPECT_EQ(IndexOfSpritePaletteTag(FLDEFF_PAL_TAG_GENERAL_1), 13);
        EXPECT_EQ(IndexOfSpritePaletteTag(FLDEFF_PAL_TAG_GENERAL_0), 14);
        EXPECT(grass->inUse && splash->inUse);
        EXPECT(FieldEffectActiveListContains(FLDEFF_TALL_GRASS));
        EXPECT(FieldEffectActiveListContains(FLDEFF_BUBBLES));
    }
    FinishSpawnVisual(splash);
    EXPECT(!FieldEffectActiveListContains(FLDEFF_BUBBLES));
    EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), 14);
    FieldEffectStop(grass, FLDEFF_TALL_GRASS);
    EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), 13);
    CheckRoutePreview();
    EndRoutePreview();
}

TEST("Kleen wild spawns release their own effect ID without clearing a trainer alert")  /* FIELD_EFFECT_LIFETIME START_MENU_ICONS */
{
    static const u8 visuals[] = {
        FLDEFFOBJ_JUMP_TALL_GRASS, FLDEFFOBJ_JUMP_BIG_SPLASH,
        FLDEFFOBJ_GROUND_IMPACT_DUST, FLDEFFOBJ_BUBBLES,
    };
    struct Sprite *sprite = &gSprites[MAX_SPRITES - 1];
    u32 i;
    InitRoutePreview();
    FieldEffectActiveListAdd(FLDEFF_EXCLAMATION_MARK_ICON);
    for (i = 0; i < 48; ++i)
    {
        u8 visual = i % ARRAY_COUNT(visuals);
        StartSpawnVisual(visual);
        EXPECT(FieldEffectActiveListContains(FLDEFF_BUBBLES));
        EXPECT(sprite->inUse);
        EXPECT(sprite->template == gFieldEffectObjectTemplatePointers[visuals[visual]]);
        if (visual == SPAWN_VISUAL_GRASS)
        {
            EXPECT_EQ((u32)sprite->oam.paletteNum, PALSLOT_NPC_3);
            EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), 15);
        }
        else
        {
            EXPECT_EQ((u32)sprite->oam.paletteNum, 15);
            EXPECT_EQ(IndexOfSpritePaletteTag(FLDEFF_PAL_TAG_GENERAL_0), 15);
        }
        FinishSpawnVisual(sprite);
        EXPECT(!FieldEffectActiveListContains(FLDEFF_BUBBLES));
        EXPECT(FieldEffectActiveListContains(FLDEFF_EXCLAMATION_MARK_ICON));
        EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), 15);
    }
    CheckRoutePreview();
    EndRoutePreview();
}

// The two sprites share a color tag but have separate active-list
// entries. The first callback removes one entry and keeps the colors.
// The second callback must release the last entry and the palette.
TEST("Kleen concurrent water and dust share their palette until both finish")  /* FIELD_EFFECT_LIFETIME START_MENU_ICONS */
{
    InitRoutePreview();
    StartSpawnVisual(SPAWN_VISUAL_WATER);
    StartSpawnVisual(SPAWN_VISUAL_CAVE);
    FinishSpawnVisual(&gSprites[MAX_SPRITES - 1]);
    EXPECT_EQ(IndexOfSpritePaletteTag(FLDEFF_PAL_TAG_GENERAL_0), 15);
    EXPECT(FieldEffectActiveListContains(FLDEFF_BUBBLES));
    FinishSpawnVisual(&gSprites[MAX_SPRITES - 2]);
    EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), 15);
    EXPECT(!FieldEffectActiveListContains(FLDEFF_BUBBLES));
    EndRoutePreview();
}

TEST("Kleen full palettes allow grass jumps and skip unavailable spawn colors safely")  /* FIELD_PALETTE_LIMITS START_MENU_ICONS */
{
    struct Sprite *sprite = &gSprites[MAX_SPRITES - 1];
    u32 i;
    InitRoutePreview();
    EXPECT_EQ(LoadSpritePalette(&gMonIconPaletteTable[1]), 15);
    FieldEffectStart(FLDEFF_JUMP_TALL_GRASS);
    EXPECT(sprite->inUse);
    EXPECT_EQ((u32)sprite->oam.paletteNum, PALSLOT_NPC_3);
    FinishSpawnVisual(sprite);
    EXPECT(!FieldEffectActiveListContains(FLDEFF_JUMP_TALL_GRASS));
    StartSpawnVisual(SPAWN_VISUAL_GRASS);
    FinishSpawnVisual(sprite);
    for (i = SPAWN_VISUAL_WATER; i <= SPAWN_VISUAL_BUBBLES; ++i)
    {
        StartSpawnVisual(i);
        EXPECT(!sprite->inUse);
        EXPECT(!FieldEffectActiveListContains(FLDEFF_BUBBLES));
    }
    FieldEffectStart(FLDEFF_TALL_GRASS);
    EXPECT(!sprite->inUse);
    EXPECT(!FieldEffectActiveListContains(FLDEFF_TALL_GRASS));
    UpdateSpritePaletteWithWeather(0xFF);
    EXPECT_EQ(IndexOfSpritePaletteTag(gMonIconPaletteTable[1].tag), 15);
    EXPECT_EQ(memcmp(&gPlttBufferUnfaded[OBJ_PLTT_ID(15)], gMonIconPaletteTable[1].data, PLTT_SIZE_4BPP), 0);
    CheckRoutePreview();
    EndRoutePreview();
}

TEST("Kleen full sprite pool returns field palettes and cancels pending effects")  /* START_MENU_ICONS */
{
    u32 i;
    InitRoutePreview();
    for (i = 0; i < MAX_SPRITES; ++i)
        EXPECT_EQ(CreateSprite(&gDummySpriteTemplate, 0, 0, 0), i);
    StartSpawnVisual(SPAWN_VISUAL_WATER);
    EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), 15);
    StartSpawnVisual(SPAWN_VISUAL_GRASS);
    FieldEffectStart(FLDEFF_JUMP_TALL_GRASS);
    FieldEffectStart(FLDEFF_TALL_GRASS);
    EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), 15);
    EXPECT(!FieldEffectActiveListContains(FLDEFF_BUBBLES));
    EXPECT(!FieldEffectActiveListContains(FLDEFF_JUMP_TALL_GRASS));
    EXPECT(!FieldEffectActiveListContains(FLDEFF_TALL_GRASS));
    for (i = 0; i < MAX_SPRITES; ++i)
        EXPECT(gSprites[i].inUse && gSprites[i].template == &gDummySpriteTemplate);
    CheckRoutePreview();
    EndRoutePreview();
}

TEST("Kleen ordinary icons keep their own template when Start borrows the last palette")  /* START_MENU_ICONS */
{
    u32 i;
    InitRoutePreview();
    gReservedSpritePaletteCount = 9;
    for (i = 0; i < 6; ++i)
    {
        EXPECT_EQ(LoadSpritePalette(&gMonIconPaletteTable[i]), 9 + i);
        EXPECT_EQ(CreateMissingMonIcon(SpriteCallbackDummy, 8, 8, 0, i), i);
    }
    Rogue_CreateMiniMenuExtraGFX();
    EXPECT(gSprites[6].inUse);
    Rogue_RemoveMiniMenuExtraGFX();
    ClearSpriteCopyRequests();
    for (i = 0; i < 6; ++i)
    {
        // Kleen | A shared temporary template would now point to the
        // last icon's tag or to whatever next reused its stack space.
        EXPECT_EQ(gSprites[i].template->paletteTag, gMonIconPaletteTable[i].tag);
        EXPECT_EQ(gSprites[i].template->images->size, 32 * 32 / 2);
        EXPECT_EQ((u32)gSprites[i].oam.paletteNum, 9 + i);
        FreeAndDestroyMonIconSprite(&gSprites[i]);
    }
    EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), 15);
    for (i = 0; i < TOTAL_OBJ_TILE_COUNT; ++i)
        EXPECT(!SpriteTileAllocBitmapOp(i, 2));
    CheckRoutePreview();
    EndRoutePreview();
}

// Kleen | These tests cover two different kinds of corruption. An invalid
// offset passed to LoadPalette is caught at the write in src/palette.c.
// A valid slot belonging to somebody else is still inside the buffer.
// Distinct colors in both buffers expose that second mistake, even if a
// later frame would normally hide it. Keep the snapshots off the ARM stack.
struct PreviewPaletteSnapshot
{
    u16 unfaded[PLTT_BUFFER_SIZE];
    u16 faded[PLTT_BUFFER_SIZE];
    struct RogueRunData run;
    struct RogueAdvPath path;
};

static struct PreviewPaletteSnapshot *SavePreviewState(void)
{
    struct PreviewPaletteSnapshot *saved = Alloc(sizeof(*saved));
    u32 i;

    EXPECT(saved != NULL);
    memcpy(saved->unfaded, gPlttBufferUnfaded, sizeof(saved->unfaded));
    memcpy(saved->faded, gPlttBufferFaded, sizeof(saved->faded));
    memcpy(&saved->run, &gRogueRun, sizeof(saved->run));
    memcpy(&saved->path, &gRogueAdvPath, sizeof(saved->path));
    for (i = 0; i < PLTT_BUFFER_SIZE; ++i)
    {
        gPlttBufferUnfaded[i] = 0x1000 + i;
        gPlttBufferFaded[i] = 0x5000 + i;
    }
    return saved;
}

static void RestorePreviewColors(struct PreviewPaletteSnapshot *saved)
{
    memcpy(gPlttBufferUnfaded, saved->unfaded, sizeof(saved->unfaded));
    memcpy(gPlttBufferFaded, saved->faded, sizeof(saved->faded));
    Free(saved);
}

static void CheckPreviewWrites(const struct PreviewPaletteSnapshot *saved, u8 slot)
{
    u32 i;

    // Compare the entire run and map, including fields outside the old
    // overwrite. The level check also exercises the actual calculation.
    EXPECT_EQ(memcmp(&gRogueRun, &saved->run, sizeof(saved->run)), 0);
    EXPECT_EQ(memcmp(&gRogueAdvPath, &saved->path, sizeof(saved->path)), 0);
    CheckRoutePreview();
    for (i = 0; i < PLTT_BUFFER_SIZE; ++i)
    {
        // 0xFF means that the preview owns no slot. Never convert that
        // sentinel into an array index, even in a regression test.
        if (slot < 16 && i >= OBJ_PLTT_ID(slot) && i < OBJ_PLTT_ID(slot) + 16)
        {
            u16 color = gPlttBufferUnfaded[i];
            EXPECT_EQ(gPlttBufferFaded[i], color);
            EXPECT_EQ(GET_R(color), GET_G(color));
            EXPECT_EQ(GET_R(color), GET_B(color));
        }
        else
        {
            EXPECT_EQ(gPlttBufferUnfaded[i], 0x1000 + i);
            EXPECT_EQ(gPlttBufferFaded[i], 0x5000 + i);
        }
    }
}

// Reserve all five dynamic slots with independent owners. We use the
// existing icon tags so a preview that accidentally freed a normal icon
// would be visible to the tag checks even if its colors stayed unchanged.
static void FillForestPalettes(void)  /* START_MENU_ICONS */
{
    u32 i;
    FreeAndReserveObjectSpritePalettes();
    EXPECT_EQ(gReservedSpritePaletteCount, 11);
    for (i = OBJ_PALSLOT_COUNT; i < 16; ++i)
        EXPECT_EQ(AllocSpritePalette(gMonIconPaletteTable[i - OBJ_PALSLOT_COUNT].tag), i);
    EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), 0xFF);
}

static void CheckForestOwners(u8 freeSlot)
{
    u32 i;
    EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), freeSlot);
    for (i = OBJ_PALSLOT_COUNT; i < 16; ++i)
    {
        u16 tag = gMonIconPaletteTable[i - OBJ_PALSLOT_COUNT].tag;  /* FIELD_PALETTE_LIMITS */
        EXPECT_EQ(IndexOfSpritePaletteTag(tag), i == freeSlot ? 0xFF : i);
    }
}

TEST("Kleen palette corruption - full forest leaves every color and the entire run intact")  /* FIELD_PALETTE_LIMITS START_MENU_ICONS */
{
    struct PreviewPaletteSnapshot *saved;
    u32 i;

    InitRoutePreview();
    FillForestPalettes();
    saved = SavePreviewState();

    // Exercise repeated failures, including the 23rd opening. Check while
    // the menu is open as well as after cleanup so neither can hide a write.
    for (i = 0; i < 24; ++i)
    {
        Rogue_CreateMiniMenuExtraGFX();
        EXPECT(!gSprites[0].inUse);
        CheckPreviewWrites(saved, 0xFF);
        Rogue_RemoveMiniMenuExtraGFX();
        CheckPreviewWrites(saved, 0xFF);
        CheckForestOwners(0xFF);
    }
    RestorePreviewColors(saved);
    EndRoutePreview();
}

TEST("Kleen palette corruption - Start writes only its one free slot in every forest position")  /* FIELD_PALETTE_LIMITS START_MENU_ICONS */
{
    u32 slot, i;

    // Open a hole in a different position each time. This catches a
    // hard-coded slot 15, a one-color overrun, or a release of a peer's
    // palette. Slot 15 also checks the exact end of the software buffers.
    for (slot = OBJ_PALSLOT_COUNT; slot < 16; ++slot)
    {
        struct PreviewPaletteSnapshot *saved;
        InitRoutePreview();
        FillForestPalettes();
        FreeSpritePaletteByTag(gMonIconPaletteTable[slot - OBJ_PALSLOT_COUNT].tag);
        EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), slot);
        saved = SavePreviewState();

        Rogue_CreateMiniMenuExtraGFX();
        for (i = 0; i < 3; ++i)
        {
            EXPECT(gSprites[i].inUse);
            EXPECT_EQ((u32)gSprites[i].oam.paletteNum, slot);
        }
        EXPECT_EQ(IndexOfSpritePaletteTag(TAG_NONE), 0xFF);
        CheckPreviewWrites(saved, slot);
        Rogue_RemoveMiniMenuExtraGFX();
        ClearSpriteCopyRequests();
        // Releasing a tag returns its slot without restoring old pixels.
        // The next owner loads its own colors when it acquires that slot.
        CheckPreviewWrites(saved, slot);
        CheckForestOwners(slot);
        RestorePreviewColors(saved);
        EndRoutePreview();
    }
}
