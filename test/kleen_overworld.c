#include "global.h"
#include "test/test.h"
#include "field_weather.h"
#include "follow_me.h"
#include "item.h"
#include "item_use.h"
#include "script.h"
#include "constants/maps.h"
#include "bike.h"
#include "item_menu.h"
#include "task.h"
#include "constants/weather.h"
#include "constants/game_stat.h"
#include "rogue_player_customisation.h"
#include "event_data.h"
#include "event_object_movement.h"
#include "field_effect_helpers.h"
#include "field_effect.h"
#include "constants/field_effects.h"
#include "field_camera.h"
#include "fieldmap.h"
#include "main.h"
#include "overworld.h"
#include "malloc.h"
#include "field_player_avatar.h"
#include "rogue_followmon.h"
#include "rogue_ridemon.h"
#include "rogue_save.h"
#include "constants/event_objects.h"
#include "constants/event_object_movement.h"
#include "constants/metatile_behaviors.h"
#include "constants/layouts.h"
#include "constants/metatile_labels.h"
#include "constants/rogue.h"

extern const struct RogueFollowMonGraphicsInfo gFollowMonGraphicsInfo[NUM_SPECIES];
extern void TestSetAllRideSkills(u16 species);
extern void TestApplyOverworldLayers(struct ObjectEvent *, struct Sprite *);

static void InitField(void)
{
    TestSetAllRideSkills(SPECIES_NONE);
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
    SaveBlockRogue_ClearData();
    memset(&gSaveBlockPlayerPtr->follower, 0, sizeof(gSaveBlockPlayerPtr->follower));
    ResetSpriteData();
    FreeAllSpritePalettes();
    memset(gObjectEvents, 0, sizeof(gObjectEvents));
    memset(&gPlayerAvatar, 0, sizeof(gPlayerAvatar));
    Rogue_RideMonInit();
    FollowMon_ClearCachedPartnerSpecies();
}

static struct ObjectEvent *SpawnMon(u16 gfx, u8 localId)
{
    struct ObjectEventTemplate template = {
        .localId = localId, .graphicsId = gfx, .movementType = MOVEMENT_TYPE_LOOK_AROUND,
        .x = 26, .y = 16, .elevation = 3,
    };
    u8 id = TrySpawnObjectEventTemplate(&template, 0, 0, 0, 0);  /* FIELD_SPAWN_LIMITS */
    EXPECT(id < OBJECT_EVENTS_COUNT);
    EXPECT(gObjectEvents[id].spriteId < MAX_SPRITES);
    return &gObjectEvents[id];
}

static void CheckTiles(u32 start, u32 count, bool32 allocated)
{
    u32 i;
    for (i = 0; i < count; i++)
        EXPECT_EQ(!!SpriteTileAllocBitmapOp(start + i, 2), allocated);
}

TEST("Kleen overworld Zorua growing never releases the next object's tiles")  /* LARGE_FOLLOWERS */
{
    struct ObjectEvent *zorua, *neighbor;
    u32 old, occupied, large;
    InitField();
    VarSet(VAR_FOLLOW_MON_1, SPECIES_ZORUA_HISUIAN);
    VarSet(VAR_FOLLOW_MON_2, SPECIES_MR_MIME);
    zorua = SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_1, 20);
    neighbor = SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_2, 21);
    old = gSprites[zorua->spriteId].oam.tileNum;
    occupied = gSprites[neighbor->spriteId].oam.tileNum;
    EXPECT_EQ(occupied, old + 16);
    CheckTiles(occupied, 16, TRUE);

    // Reproduce a late despawn, after a script has changed the species.
    VarSet(VAR_FOLLOW_MON_1, SPECIES_KYUREM + FOLLOWMON_SHINY_OFFSET);
    RemoveObjectEvent(zorua);
    CheckTiles(old, 16, FALSE);
    CheckTiles(occupied, 16, TRUE);
    zorua = SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_1, 20);
    large = gSprites[zorua->spriteId].oam.tileNum;
    EXPECT(large >= occupied + 16 || large + 64 <= occupied);
    CheckTiles(large, 64, TRUE);
    RemoveObjectEvent(zorua);
    RemoveObjectEvent(neighbor);
}

TEST("Kleen overworld clearing Zorua's transformation releases all 64 tiles on every cycle")  /* LARGE_FOLLOWERS */
{
    u32 i;
    InitField();
    for (i = 0; i < 32; i++)
    {
        struct ObjectEvent *mon;
        u32 start;
        VarSet(VAR_FOLLOW_MON_1, i % 2 ? SPECIES_WAILORD : SPECIES_GROUDON);
        mon = SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_1, 20);
        start = gSprites[mon->spriteId].oam.tileNum;
        CheckTiles(start, 64, TRUE);
        VarSet(VAR_FOLLOW_MON_1, SPECIES_ZORUA_HISUIAN);
        RemoveObjectEvent(mon);
        CheckTiles(start, 64, FALSE);
        mon = SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_1, 20);
        EXPECT_EQ((u32)gSprites[mon->spriteId].oam.tileNum, start);
        RemoveObjectEvent(mon);
    }
}

static void CheckLayers(struct ObjectEvent *mon, u8 elevation, bool32 flip)
{
    struct Sprite *sprite = &gSprites[mon->spriteId];
    struct OamData pieces[12];
    u8 count = 0;
    u32 i, row, col;
    u8 bodyPriority = elevation == 4 ? 1 : 2;
    sprite->oam.x = 24;
    sprite->oam.y = 40;
    sprite->oam.matrixNum = flip ? ST_OAM_HFLIP : 0;
    mon->previousElevation = elevation;
    mon->previousMetatileBehavior = MB_LONG_GRASS;
    mon->currentMetatileBehavior = MB_LONG_GRASS;
    TestApplyOverworldLayers(mon, sprite);
    EXPECT(!AddSubspritesToOamBuffer(sprite, pieces, &count));
    EXPECT_EQ(count, 9);
    EXPECT_EQ((u32)pieces[0].shape, SPRITE_SHAPE(64x32));
    EXPECT_EQ((u32)pieces[0].size, SPRITE_SIZE(64x32));
    EXPECT_EQ((u32)pieces[0].priority, bodyPriority);
    EXPECT_EQ((u32)pieces[0].tileNum, sprite->oam.tileNum);
    EXPECT_EQ((u32)pieces[0].x, 24);
    EXPECT_EQ((u32)pieces[0].y, 40);
    for (i = 1; i < count; i++)
    {
        row = (i - 1) / 2;
        col = (i - 1) % 2;
        EXPECT_EQ((u32)pieces[i].tileNum, sprite->oam.tileNum + 32 + row * 8 + col * 4);
        EXPECT_EQ((u32)pieces[i].shape, SPRITE_SHAPE(32x8));
        EXPECT_EQ((u32)pieces[i].size, SPRITE_SIZE(32x8));
        EXPECT_EQ((u32)pieces[i].x, 24 + 32 * (col ^ flip));
        EXPECT_EQ((u32)pieces[i].y, 72 + 8 * row);
        EXPECT_EQ((u32)pieces[i].priority, row >= 2 ? 3 : bodyPriority);
    }
    mon->currentMetatileBehavior = MB_NORMAL;
    TestApplyOverworldLayers(mon, sprite);
    count = 0;
    EXPECT(!AddSubspritesToOamBuffer(sprite, pieces, &count));
    EXPECT_EQ(count, 1);
    EXPECT_EQ((u32)pieces[0].priority, bodyPriority);
    EXPECT_EQ((u32)pieces[0].size, SPRITE_SIZE(64x64));
}

TEST("Kleen overworld large Pokemon cover only their feet in long grass at both elevations")  /* LARGE_FOLLOWERS */
{
    u32 species, checked = 0;
    InitField();
    for (species = 1; species < NUM_SPECIES; species++)
    {
        const struct ObjectEventGraphicsInfo *info = gFollowMonGraphicsInfo[species].objectEventGfxInfo;
        struct ObjectEvent *mon;
        if (!info || info->height != 64 || info->width != 64)
            continue;
        EXPECT_EQ(info->size, 2048);
        EXPECT_EQ(info->images[0].size, info->size);
        VarSet(VAR_FOLLOW_MON_1, species);
        mon = SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_1, 20);
        CheckLayers(mon, 3, FALSE);
        CheckLayers(mon, 4, TRUE);
        RemoveObjectEvent(mon);
        checked++;
    }
    EXPECT(checked >= 41);
}

static struct ObjectEvent *CreateRider(void)
{
    struct ObjectEvent *rider;
    VarSet(VAR_FOLLOW_MON_1, SPECIES_ZORUA_HISUIAN);
    SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_1, 20);
    rider = SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_1, OBJ_EVENT_ID_PLAYER);
    gPlayerAvatar.objectEventId = rider - gObjectEvents;
    gPlayerAvatar.spriteId = rider->spriteId;
    gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_RIDING;
    Rogue_SetupRideObject(0, gPlayerAvatar.objectEventId, SPECIES_RAYQUAZA, FALSE);
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    return rider;
}

TEST("Kleen overworld mounting uses the partner slot without writing before the follower variables")
{
    struct ObjectEvent *rider;
    u8 id;
    InitField();
    VarSet(VAR_OLDALE_RIVAL_STATE, 37);
    rider = CreateRider();
    id = Rogue_GetRideMonSprite(rider);
    EXPECT(id < MAX_SPRITES);
    EXPECT_EQ(gSprites[id].images[0].size, 2048);
    EXPECT_EQ(VarGet(VAR_OLDALE_RIVAL_STATE), 37);
    EXPECT_EQ(VarGet(VAR_FOLLOW_MON_1), SPECIES_ZORUA_HISUIAN);
}

TEST("Kleen overworld a mount reflection follows the rider and ends on dismount")  /* RIDER_OCCLUSION MOUNT_REFLECTIONS */
{
    struct ObjectEvent *rider;
    struct Sprite *mount, *reflection;
    InitField();
    rider = CreateRider();
    EXPECT_NE(gPlayerAvatar.objectEventId, 0);
    rider->hasReflection = TRUE;
    mount = &gSprites[Rogue_GetRideMonSprite(rider)];
    SetUpReflection(rider, &gSprites[rider->spriteId], TRUE);
    reflection = &gSprites[MAX_SPRITES - 2];
    EXPECT(reflection->inUse);
    reflection->callback(reflection);
    EXPECT(reflection->inUse);
    EXPECT_EQ((u32)reflection->oam.tileNum, (u32)mount->oam.tileNum);
    EXPECT_EQ((u32)reflection->oam.size, SPRITE_SIZE(64x64));
    gPlayerAvatar.flags = 0;
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    reflection->callback(reflection);
    EXPECT(!reflection->inUse);
}

extern const struct Tileset gTileset_General;
extern bool32 TestHasNearbyReflection(struct ObjectEvent *objEvent);

TEST("Kleen overworld split water reflects a large follower only within its actual width")  /* LARGE_FOLLOWERS */
{
    struct MapLayout layout = { .primaryTileset = &gTileset_General };
    u16 blocks[12 * 12] = {0};
    struct ObjectEvent *mon;
    struct Sprite *sprite;
    u32 i;
    const u16 pond = 45;
    const u16 *tiles = gTileset_General.metatiles + pond * 8;
    const u16 offsets[] = {0, 1, 32, 33};

    InitField();
    ZeroPlayerPartyMons();
    CreateMon(&gPlayerParty[0], SPECIES_KYUREM, 50, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    CalculatePlayerPartyCount();
    FollowMon_ClearCachedPartnerSpecies();
    mon = SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_PARTNER, 22);
    sprite = &gSprites[mon->spriteId];
    EXPECT_EQ(sprite->images[0].size, 2048);
    mon->currentCoords.x = 5;
    mon->currentCoords.y = 5;
    mon->previousCoords = mon->currentCoords;
    gBackupMapLayout = (struct BackupMapLayout){12, 12, blocks};
    gMapHeader.mapLayout = &layout;
    gSaveBlockWorldPtr->pos.x = 7;
    gSaveBlockWorldPtr->pos.y = 6;
    ResetFieldCamera();
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg2 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg3 = AllocZeroed(0x800);
    // Reuse the same screen location for normal, covered and split tiles.
    blocks[6 * 12 + 7] = 21;
    CurrentMapDrawMetatileAt(7, 6);
    EXPECT_EQ(MapGridGetMetatileLayerTypeAt(7, 6), METATILE_LAYER_TYPE_NORMAL);
    EXPECT_EQ(gOverworldTilemapBuffer_Bg2[0], gTileset_General.metatiles[21 * 8]);
    blocks[6 * 12 + 7] = 44;
    CurrentMapDrawMetatileAt(7, 6);
    EXPECT_EQ(MapGridGetMetatileLayerTypeAt(7, 6), METATILE_LAYER_TYPE_COVERED);
    EXPECT_EQ(gOverworldTilemapBuffer_Bg1[0], 0);
    blocks[6 * 12 + 7] = pond;
    CurrentMapDrawMetatileAt(7, 6);
    EXPECT_EQ(MapGridGetMetatileLayerTypeAt(7, 6), METATILE_LAYER_TYPE_SPLIT);
    for (i = 0; i < 4; i++)
    {
        EXPECT_EQ(gOverworldTilemapBuffer_Bg1[offsets[i]], tiles[i + 4]);
        EXPECT_EQ(gOverworldTilemapBuffer_Bg2[offsets[i]], 0);
        EXPECT_EQ(gOverworldTilemapBuffer_Bg3[offsets[i]], tiles[i]);
    }
    EXPECT(TestHasNearbyReflection(mon));
    blocks[6 * 12 + 7] = 0;
    blocks[6 * 12 + 8] = pond;
    EXPECT(!TestHasNearbyReflection(mon));
    mon->previousCoords.x++;
    EXPECT(TestHasNearbyReflection(mon));
    // Kleen | A one-step scan includes the union of both footprints,
    // even when moving away from the only reflective column or row.
    blocks[6 * 12 + 8] = 0;
    for (i = 0; i < 4; ++i)
    {
        s32 dx = i == 0 ? 1 : i == 1 ? -1 : 0;
        s32 dy = i == 2 ? 1 : i == 3 ? -1 : 0;
        mon->previousCoords.x = 5 + dx;
        mon->previousCoords.y = 5 + dy;
        for (s32 row = 5; row <= 10; ++row)
        {
            for (s32 col = 2; col <= 8; ++col)
            {
                bool32 now = col >= 3 && col <= 7 && row >= 6 && row <= 9;
                bool32 was = col - dx >= 3 && col - dx <= 7 && row - dy >= 6 && row - dy <= 9;
                blocks[row * 12 + col] = pond;
                EXPECT_EQ(TestHasNearbyReflection(mon), now || was);
                blocks[row * 12 + col] = 0;
            }
        }
    }
    RemoveObjectEvent(mon);
    Free(gOverworldTilemapBuffer_Bg1);
    Free(gOverworldTilemapBuffer_Bg2);
    Free(gOverworldTilemapBuffer_Bg3);
    gOverworldTilemapBuffer_Bg1 = gOverworldTilemapBuffer_Bg2 = gOverworldTilemapBuffer_Bg3 = NULL;
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen overworld crowded grass keeps the entire large sprite and the next object")  /* LARGE_FOLLOWERS */
{
    struct ObjectEvent *mon, *other;
    struct Sprite *large, *small;
    InitField();
    VarSet(VAR_FOLLOW_MON_1, SPECIES_KYUREM);
    VarSet(VAR_FOLLOW_MON_2, SPECIES_MR_MIME);
    mon = SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_1, 20);
    other = SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_2, 21);
    large = &gSprites[mon->spriteId];
    small = &gSprites[other->spriteId];
    large->invisible = small->invisible = FALSE;
    large->subpriority = 1;
    small->subpriority = 2;
    mon->previousMetatileBehavior = mon->currentMetatileBehavior = MB_LONG_GRASS;
    TestApplyOverworldLayers(mon, large);
    TestApplyOverworldLayers(other, small);
    gOamLimit = 9;
    BuildOamBuffer();
    EXPECT_EQ((u32)gMain.oamBuffer[0].shape, SPRITE_SHAPE(64x64));
    EXPECT_EQ((u32)gMain.oamBuffer[0].size, SPRITE_SIZE(64x64));
    EXPECT_EQ((u32)gMain.oamBuffer[1].tileNum, small->oam.tileNum);
    gOamLimit = 64;
    BuildOamBuffer();
    EXPECT_EQ((u32)gMain.oamBuffer[0].shape, SPRITE_SHAPE(64x32));
    EXPECT_EQ((u32)gMain.oamBuffer[9].tileNum, small->oam.tileNum);
}

TEST("Kleen overworld failed large mount allocation retries once tiles become available")  /* LARGE_FOLLOWERS */
{
    struct ObjectEvent *rider;
    u32 i;
    InitField();
    for (i = 32; i < 1024; i++)
        SpriteTileAllocBitmapOp(i, 1);
    rider = CreateRider();
    EXPECT_EQ(Rogue_GetRideMonSprite(rider), SPRITE_NONE);
    for (i = 32; i < 96; i++)
        SpriteTileAllocBitmapOp(i, 0);
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    EXPECT(Rogue_GetRideMonSprite(rider) < MAX_SPRITES);
    CheckTiles(32, 64, TRUE);
    ResetSpriteData();
}

TEST("Kleen overworld a remote large mount keeps its own graphics and palette slot")  /* LARGE_FOLLOWERS */
{
    struct ObjectEvent *rider, *remote;
    u8 id;
    u32 i;
    InitField();
    rider = CreateRider();
    id = Rogue_GetRideMonSprite(rider);
    EXPECT(id < MAX_SPRITES);
    remote = SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_1, 23);
    Rogue_SetupRideObject(1, remote - gObjectEvents, SPECIES_KYUREM + FOLLOWMON_SHINY_OFFSET, FALSE);
    Rogue_HandleRideMonMovementIfNeeded(remote - gObjectEvents);
    EXPECT_EQ(VarGet(VAR_FOLLOW_MON_3), SPECIES_KYUREM + FOLLOWMON_SHINY_OFFSET);
    EXPECT_EQ(VarGet(VAR_FOLLOW_MON_1), SPECIES_ZORUA_HISUIAN);
    EXPECT_EQ(FollowMon_GetPartnerFollowSpecies(TRUE), SPECIES_RAYQUAZA);
    EXPECT(gSprites[id].images == gFollowMonGraphicsInfo[SPECIES_RAYQUAZA].objectEventGfxInfo->images);
    for (i = 0; i < MAX_SPRITES; i++)
        if (gSprites[i].inUse && gSprites[i].images == gFollowMonGraphicsInfo[SPECIES_KYUREM].objectEventGfxInfo->images)
            break;
    EXPECT(i < MAX_SPRITES);
    EXPECT_NE((u32)gSprites[i].oam.paletteNum, gSprites[id].oam.paletteNum);
    Rogue_ClearRideObject(1);
    Rogue_UpdateRideMons();
    EXPECT(!gSprites[i].inUse);
    EXPECT(gSprites[id].inUse);
}

// Use a separate backing map so that ground effects run against real water
// and elevation attributes while the player is still at the water's edge.
static const struct MapLayout sShore = { .width = 5, .height = 6, .primaryTileset = &gTileset_General };

static struct ObjectEvent *AtShore(u16 *blocks)
{
    struct ObjectEvent *player;
    InitField();
    gBackupMapLayout = (struct BackupMapLayout){20, 20, blocks};
    gMapHeader.mapLayout = &sShore;
    gMapHeader.allowCycling = TRUE;
    blocks[8 * 20 + 8] = 0x3001; // Walkable grass, as on the park shore.
    blocks[9 * 20 + 8] = 0x1000 | 45;
    RoguePlayer_SetNewGameOutfit();
    InitPlayerAvatar(8, 8, DIR_SOUTH, 0);
    player = &gObjectEvents[gPlayerAvatar.objectEventId];
    EXPECT(player->active);
    EXPECT_EQ(player->currentCoords.x, 8);
    EXPECT_EQ(player->currentCoords.y, 8);
    gSprites[player->spriteId].invisible = FALSE;
    return player;
}

static void MountReshiram(void)
{
    gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_RIDING;
    Rogue_SetupRideObject(0, gPlayerAvatar.objectEventId, SPECIES_RESHIRAM, FALSE);
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
}

static u32 CountReflections(struct ObjectEvent *player, bool32 mount)  /* MOUNT_REFLECTIONS */
{
    u32 count = 0, i;
    for (i = 0; i < MAX_SPRITES; ++i)
    {
        struct Sprite *copy = &gSprites[i];
        if (!copy->inUse || copy->oam.priority != 3 || !copy->usingSheet
            || copy->data[0] != player - gObjectEvents || copy->data[1] != player->localId
            || copy->data[3] != mount)
            continue;
        copy->callback(copy);
        if (copy->inUse && !copy->invisible)
        {
            if (mount)
            {
                EXPECT_EQ((u32)copy->oam.size, SPRITE_SIZE(64x64));
                EXPECT_EQ((u32)copy->oam.tileNum, (u32)gSprites[Rogue_GetRideMonSprite(player)].oam.tileNum);
            }
            count++;
        }
    }
    return count;
}

TEST("Kleen hub reflection - Ride Training rock covers the reflection while the pond stays open")  /* MOUNT_REFLECTIONS */
{
    static const u16 ids[] = {0x268, 0x269, 0x270, 0x271};
    static const u16 corners[] = {0, 1, 32, 33};
    const struct MapLayout *island = GetMapLayout(LAYOUT_ROGUE_AREA_RIDE_TRAINING);
    u16 blocks[20 * 20] = {0};
    u16 oldId = gMapHeader.mapLayoutId;
    struct ObjectEvent *player = AtShore(blocks);
    u32 x, y, i, j;

    // Kleen | Reproduce the north-facing rider at (7,27) on the real island.
    // Copy the surrounding tiles into the fixture with the player at (8,8).
    gMapHeader.mapLayoutId = LAYOUT_ROGUE_AREA_RIDE_TRAINING;
    gMapHeader.mapLayout = island;
    for (y = 5; y <= 13; ++y)
        for (x = 4; x <= 12; ++x)
            blocks[y * 20 + x] = island->map[(y + 19) * island->width + x - 1];
    ObjectEventSetGraphicsId(player, OBJ_EVENT_GFX_PLAYER_RIDING);
    ObjectEventTurn(player, DIR_NORTH);
    // The last uphill step still checks the slope one tile south. The
    // two outside corners of its search reach pond water at (5,31) and (9,31).
    player->previousCoords.x = 8;
    player->previousCoords.y = 9;
    player->previousElevation = player->currentElevation = 4;
    gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_RIDING;
    Rogue_SetupRideObject(0, gPlayerAvatar.objectEventId, SPECIES_ARCEUS, FALSE);
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    EXPECT(Rogue_GetRideMonSprite(player) < MAX_SPRITES);
    EXPECT(TestHasNearbyReflection(player));
    EXPECT_EQ(CountReflections(player, TRUE), 1);

    // Check the emitted background entries. The old BG2 had transparent
    // holes around the step trim and the solid rock was behind the copy.
    ResetFieldCamera();
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg2 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg3 = AllocZeroed(0x800);
    gSaveBlockWorldPtr->pos.x = 6;
    gSaveBlockWorldPtr->pos.y = 8;
    for (i = 0; i < ARRAY_COUNT(ids); ++i)
    {
        const u16 *tiles = island->secondaryTileset->metatiles + (ids[i] - NUM_METATILES_IN_PRIMARY) * NUM_TILES_PER_METATILE;
        u32 offset;
        x = i & 1 ? 9 : 7;
        y = 9 + i / 2;
        offset = 2 * (x - 6) + 64 * (y - 8);
        EXPECT_EQ(MapGridGetMetatileIdAt(x, y), ids[i]);
        EXPECT_EQ(MapGridGetMetatileBehaviorAt(x, y), MB_NORMAL);
        CurrentMapDrawMetatileAt(x, y);
        for (j = 0; j < ARRAY_COUNT(corners); ++j)
        {
            EXPECT_EQ(gOverworldTilemapBuffer_Bg2[offset + corners[j]], tiles[j]);
            EXPECT_EQ(gOverworldTilemapBuffer_Bg1[offset + corners[j]], tiles[4 + j]);
        }
    }
    EXPECT_EQ(MapGridGetMetatileBehaviorAt(8, 9), MB_MUDDY_SLOPE);
    EXPECT_EQ(MapGridGetElevationAt(8, 9), 4);
    EXPECT_EQ(MapGridGetMetatileBehaviorAt(6, 12), MB_POND_WATER);
    EXPECT_EQ(MapGridGetMetatileLayerTypeAt(6, 12), METATILE_LAYER_TYPE_COVERED);
    // The same Mauville tiles are also used in a dry mountain route.
    gMapHeader.mapLayoutId = LAYOUT_ROGUE_ROUTE_MOUNTAIN0;
    gMapHeader.mapLayout = GetMapLayout(LAYOUT_ROGUE_ROUTE_MOUNTAIN0);
    EXPECT_EQ(MapGridGetMetatileLayerTypeAt(7, 9), METATILE_LAYER_TYPE_COVERED);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg2);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg3);
    gMapHeader.mapLayoutId = oldId;
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen overworld Reshiram appears beside the rider in existing water reflections")  /* RIDER_OCCLUSION MOUNT_REFLECTIONS */
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    u32 i;
    player->hasReflection = TRUE;
    SetUpReflection(player, &gSprites[player->spriteId], FALSE);
    for (i = 0; i < 8; ++i)
    {
        MountReshiram();
        EXPECT_EQ(CountReflections(player, TRUE), 1);
        EXPECT_EQ(CountReflections(player, FALSE), 1);
        gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_ON_FOOT;
        Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
        EXPECT_EQ(CountReflections(player, TRUE), 0);
        EXPECT_EQ(CountReflections(player, FALSE), 1);
    }
}

TEST("Kleen overworld Reshiram wings reach water two tiles to the side when mounted")
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    blocks[9 * 20 + 8] = 0;
    blocks[9 * 20 + 10] = 0x1000 | 45;
    EXPECT(!TestHasNearbyReflection(player));
    MountReshiram();
    EXPECT(TestHasNearbyReflection(player));
    EXPECT_EQ(CountReflections(player, TRUE), 1);
    gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_ON_FOOT;
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    EXPECT(!TestHasNearbyReflection(player));
    EXPECT_EQ(CountReflections(player, TRUE), 0);
}

TEST("Kleen overworld Reshiram flight clears shadow and hidden reflections before a warp")  /* MOUNT_REFLECTIONS */
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    u32 i;
    MountReshiram();
    FlagSet(FLAG_SYS_RIDING_FLY);
    FlagSet(FLAG_SYS_RIDING_FLY_INFINITE_CHARGES);
    // Kleen: a previous test can leave run mode active. Infinite charges
    // prevent spending a charge but takeoff still checks the current count.
    VarSet(VAR_ROGUE_REMAINING_FLIGHT_CHARGES, Rogue_GetMaxFlightCharges());
    EXPECT(Rogue_GetRemainingFlightCharges() != 0);
    MovePlayerOnRideMon(DIR_NONE, R_BUTTON, R_BUTTON);
    for (i = 0; i < 12; i++)
        MovePlayerOnRideMon(DIR_NONE, 0, 0);
    EXPECT(Rogue_IsRideMonFlying());
    EXPECT(player->hideReflection && player->hasShadow);
    Rogue_OnRideMonWarp();  /* RIDE_WARP */
    EXPECT(!Rogue_IsRideMonFlying());
    EXPECT(!player->hideReflection);
    EXPECT(!player->hasShadow);
    EXPECT_EQ(Rogue_GetRideMonSpeciesGfx(0), SPECIES_RESHIRAM);
}

TEST("Kleen overworld a single registered Gold Whistle calls Reshiram with Charizard leading")  /* REGISTERED_WHISTLE */
{
    u16 blocks[20 * 20] = {0};
    u32 i;
    AtShore(blocks);
    ResetTasks();
    ZeroPlayerPartyMons();
    CreateMon(&gPlayerParty[0], SPECIES_CHARIZARD, 50, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    CalculatePlayerPartyCount();
    VarSet(VAR_ROGUE_REGISTERED_RIDE_MON, SPECIES_RESHIRAM);
    memset(gSaveBlockWorldPtr->registeredItems, 0, sizeof(gSaveBlockWorldPtr->registeredItems));
    gSaveBlockWorldPtr->registeredItems[0] = ITEM_GOLD_RIDING_WHISTLE;
    gSpecialVar_ItemId = ITEM_BASIC_RIDING_WHISTLE;
    EXPECT_EQ(VarGet(VAR_ROGUE_REGISTERED_RIDE_MON), SPECIES_RESHIRAM);
    EXPECT(Rogue_IsValidRideSpecies(SPECIES_RESHIRAM));
    EXPECT(Overworld_IsBikingAllowed());
    EXPECT(!IsBikingDisallowedByPlayer());
    EXPECT(UseRegisteredKeyItemOnField());
    EXPECT(FuncIsActiveTask(ItemUseOutOfBattle_RideMon));
    EXPECT_EQ(gSpecialVar_ItemId, ITEM_GOLD_RIDING_WHISTLE);
    for (i = 0; i < 10; ++i)
        RunTasks();
    EXPECT_EQ((u32)Rogue_GetPlayerRideMonStatePtr()->whistleType, RIDE_WHISTLE_GOLD);
    EXPECT_EQ(Rogue_GetPlayerRideMonStatePtr()->desiredRideSpecies, SPECIES_RESHIRAM);
    EXPECT(Rogue_IsRideActive());
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    EXPECT_EQ(Rogue_GetRideMonSpeciesGfx(0), SPECIES_RESHIRAM);
}

TEST("Kleen overworld rain with only three free sprite slots preserves Reshiram and finishes")  /* RAIN_SPRITE_LIMITS */
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    u32 i, id, first;
    MountReshiram();
    id = Rogue_GetRideMonSprite(player);
    EXPECT(id < MAX_SPRITES);
    first = gSprites[id].oam.tileNum;
    // Leave exactly three slots after allocating both reflections.  [MOUNT_REFLECTIONS]
    for (i = 0; i < MAX_SPRITES; i++)
        if (!gSprites[i].inUse && i != 20 && i != 21 && i != 22)
            gSprites[i].inUse = TRUE;
    memset(&gWeather, 0, sizeof(gWeather));
    Rain_InitVars();
    for (i = 0; i < 180 && !gWeather.weatherGfxLoaded; ++i)
        Rain_Main();
    EXPECT(gWeather.weatherGfxLoaded);
    EXPECT_EQ(gWeather.curRainSpriteIndex, 3);
    for (i = 0; i < 3; i++)
        EXPECT(gWeather.sprites.s1.rainSprites[i] != NULL);
    gWeather.nextWeather = WEATHER_NONE;
    for (i = 0; i < 180 && Rain_Finish(); i++);
    EXPECT_EQ(gWeather.rainSpriteCount, 0);
    EXPECT(gSprites[id].inUse);
    CheckTiles(first, 64, TRUE);
}

TEST("Kleen overworld all-skill Reshiram jumps into and out of water in rain")  /* RAIN_SPRITE_LIMITS */
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    struct Sprite *sprite = &gSprites[player->spriteId];
    u32 pass, frame, id, first;
    FlagSet(FLAG_SYS_RIDING_SURF);
    FlagSet(FLAG_SYS_RIDING_LEDGE_JUMP);
    FlagSet(FLAG_SYS_RIDING_FLY);
    TestSetAllRideSkills(SPECIES_RESHIRAM);
    MountReshiram();
    id = Rogue_GetRideMonSprite(player);
    EXPECT(id < MAX_SPRITES);
    first = gSprites[id].oam.tileNum;
    EXPECT_EQ(gSprites[id].images[0].size, 2048);
    EXPECT(Rogue_CanRideMonSwim() && Rogue_CanRideMonInvJumpLedge() && Rogue_CanRideMonFly());
    sprite->callback(sprite); // Process spawn and read the map elevation before moving.
    EXPECT_EQ((u32)player->currentElevation, 3);
    blocks[7 * 20 + 8] = 0x487; // South ledge approached from below.
    EXPECT_EQ(GetLedgeJumpDirection(8, 7, DIR_NORTH), DIR_NORTH);
    memset(&gWeather, 0, sizeof(gWeather));
    Rain_InitAll();
    EXPECT_EQ(gWeather.curRainSpriteIndex, 10);
    for (pass = 0; pass < 8; ++pass)
    {
        u8 dir = (pass & 1) ? DIR_NORTH : DIR_SOUTH;
        ObjectEventTurn(player, dir);
        MovePlayerOnRideMon(dir, 0, 0);
        EXPECT_EQ(player->movementActionId, GetJumpMovementAction(dir));
        for (frame = 0; frame < 48 && !player->heldMovementFinished; ++frame)
        {
            sprite->callback(sprite);
            EXPECT_EQ(Rogue_GetRideMonSprite(player), id);
            EXPECT_EQ(gSprites[id].x, sprite->x);
            EXPECT_EQ(gSprites[id].y, sprite->y);
        }
        EXPECT(player->heldMovementFinished);
        ObjectEventClearHeldMovement(player);
        EXPECT_EQ(player->currentCoords.y, (pass & 1) ? 8 : 9);
        EXPECT_EQ(Rogue_IsRideMonSwimming(), !(pass & 1));
        EXPECT_EQ(CountReflections(player, TRUE), 1);
        CheckTiles(first, 64, TRUE);
    }
    TestSetAllRideSkills(SPECIES_NONE);
    EXPECT(!Rogue_CanRideMonSwim() && !Rogue_CanRideMonInvJumpLedge());
    EXPECT(Rogue_CanRideMonFly());
    gWeather.nextWeather = WEATHER_NONE;
    for (frame = 0; frame < 180 && Rain_Finish(); frame++);
    EXPECT_EQ(gWeather.rainSpriteCount, 0);
}

static u32 CountUsedTiles(void)
{
    u32 count = 0, i;
    for (i = 0; i < 1024; ++i)
        count += !!SpriteTileAllocBitmapOp(i, 2);
    return count;
}

TEST("Kleen overworld rain, thunderstorm and downpour share one sheet beside Reshiram")  /* RAIN_SPRITE_LIMITS */
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    u32 i, initial, rainy, tile;
    MountReshiram();
    memset(&gWeather, 0, sizeof(gWeather));
    initial = CountUsedTiles();
    Rain_InitAll();
    rainy = CountUsedTiles();
    tile = GetSpriteTileStartByTag(GFXTAG_RAIN);
    EXPECT_NE(tile, TAG_NONE);
    EXPECT(rainy > initial);
    for (i = 0; i < 4; ++i)
    {
        gWeather.finishStep = 0;
        gWeather.nextWeather = WEATHER_DOWNPOUR;
        EXPECT(!Rain_Finish());
        Downpour_InitAll();
        EXPECT_EQ(gWeather.curRainSpriteIndex, 24);
        EXPECT_EQ(CountUsedTiles(), rainy);
        Thunderstorm_InitAll();
        EXPECT_EQ(gWeather.curRainSpriteIndex, 16);
        EXPECT_EQ(CountUsedTiles(), rainy);
        Rain_InitAll();
        EXPECT_EQ(gWeather.curRainSpriteIndex, 10);
        EXPECT_EQ(CountUsedTiles(), rainy);
        EXPECT_EQ(GetSpriteTileStartByTag(GFXTAG_RAIN), tile);
        EXPECT_EQ(CountReflections(player, TRUE), 1);
    }
    gWeather.finishStep = 0;
    gWeather.nextWeather = WEATHER_NONE;
    for (i = 0; i < 180 && Rain_Finish(); i++);
    EXPECT_EQ(GetSpriteTileStartByTag(GFXTAG_RAIN), TAG_NONE);
    EXPECT_EQ(CountUsedTiles(), initial);
}

TEST("Kleen overworld exhausted tile memory never creates rain from invalid graphics")
{
    u32 i;
    InitField();
    memset(&gWeather, 0, sizeof(gWeather));
    for (i = 0; i < 1024; ++i)
        SpriteTileAllocBitmapOp(i, 1);
    Rain_InitAll();
    EXPECT_EQ(GetSpriteTileStartByTag(GFXTAG_RAIN), TAG_NONE);
    EXPECT_EQ(gWeather.rainSpriteCount, 0);
    EXPECT_EQ(gWeather.curRainSpriteIndex, 0);
    EXPECT(gWeather.weatherGfxLoaded);
    ResetSpriteData();
}

static struct ObjectEvent *SpawnWalkingPartner(u16 species)
{
    u32 id;
    ZeroPlayerPartyMons();
    CreateMon(&gPlayerParty[0], species, 50, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    CalculatePlayerPartyCount();
    FollowMon_ClearCachedPartnerSpecies();
    FlagSet(FLAG_SYS_SHOW_POKE_FOLLOWER);
    FlagClear(FLAG_SCRIPT_HIDE_FOLLOWER);
    gSaveBlockWorldPtr->pos.x = 1;
    gSaveBlockWorldPtr->pos.y = 1;
    gSaveBlockWorldPtr->objectEventTemplatesCount = 0;
    SetupFollowParterMonObjectEvent();
    id = GetFollowerObjectId();
    EXPECT(id < OBJECT_EVENTS_COUNT);
    return &gObjectEvents[id];
}

static struct ObjectEvent *SpawnReshiramPartner(void)
{
    struct ObjectEvent *partner = SpawnWalkingPartner(SPECIES_RESHIRAM);
    EXPECT_EQ(gSprites[partner->spriteId].images[0].size, 2048);
    return partner;
}

TEST("Kleen overworld Reshiram steps out from the player after spawning on the same tile")  /* RIDER_OCCLUSION FIELD_SPAWN_LIMITS */
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    struct ObjectEvent *partner = SpawnReshiramPartner();
    EXPECT_EQ(partner->currentCoords.x, player->currentCoords.x);
    EXPECT_EQ(partner->currentCoords.y, player->currentCoords.y);
    EXPECT(partner->invisible);
    EXPECT_EQ(gSaveBlockPlayerPtr->follower.flag, 0);
    FollowMe(player, MOVEMENT_ACTION_FACE_UP, TRUE);
    EXPECT(partner->invisible);
    FollowMe(player, MOVEMENT_ACTION_WALK_NORMAL_UP, TRUE);
    EXPECT(!partner->invisible);
    SetFollowerSprite(FOLLOWER_SPRITE_INDEX_SURF);
    EXPECT_EQ(GetFollowerLocalId(), OBJ_EVENT_ID_FOLLOWER);
    EXPECT_EQ(gSprites[partner->spriteId].images[0].size, 2048);
    RemoveObjectEvent(partner);
    CreateFollowerAvatar();
    EXPECT(GetFollowerObjectId() < OBJECT_EVENTS_COUNT);
    partner = &gObjectEvents[GetFollowerObjectId()];
    EXPECT_EQ(partner->localId, OBJ_EVENT_ID_FOLLOWER);
    EXPECT_EQ(partner->graphicsId, OBJ_EVENT_GFX_FOLLOW_MON_PARTNER);
    EXPECT(partner->invisible);
    DestroyFollower();
}

TEST("Kleen overworld failed Reshiram respawn leaves player transition flags intact")  /* RIDER_OCCLUSION FIELD_SPAWN_LIMITS */
{
    u16 blocks[20 * 20] = {0};
    u32 i;
    u8 flags;
    AtShore(blocks);
    RemoveObjectEvent(SpawnReshiramPartner());
    for (i = 0; i < 1024; ++i)
        SpriteTileAllocBitmapOp(i, 1);
    flags = gPlayerAvatar.transitionFlags;
    CreateFollowerAvatar();
    EXPECT(!PlayerHasFollower());
    EXPECT_EQ(gPlayerAvatar.transitionFlags, flags);
    ResetSpriteData();
}

// A small map with a full two-tile approach from every direction.
static const u16 sLedgeAttributes[] = {
    MB_NORMAL, MB_JUMP_NORTH, MB_JUMP_SOUTH, MB_JUMP_EAST, MB_JUMP_WEST,
    MB_POND_WATER, MB_WATERFALL, MB_IMPASSABLE_SOUTH,
};
static const struct Tileset sLedgeTiles = { .metatileAttributes = sLedgeAttributes };
static const struct MapLayout sLedgeMap = { .width = 5, .height = 6, .primaryTileset = &sLedgeTiles };

static struct ObjectEvent *AtLedge(u16 *blocks)
{
    struct ObjectEvent *player;
    InitField();
    gBackupMapLayout = (struct BackupMapLayout){20, 20, blocks};
    gMapHeader.mapLayout = &sLedgeMap;
    gMapHeader.allowCycling = TRUE;
    gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->pos.y = 2;
    blocks[9 * 20 + 9] = 0x3000;
    RoguePlayer_SetNewGameOutfit();
    InitPlayerAvatar(9, 9, DIR_NORTH, 0);
    player = &gObjectEvents[gPlayerAvatar.objectEventId];
    FlagSet(FLAG_SYS_RIDING_LEDGE_JUMP);
    FlagSet(FLAG_SYS_RIDING_SURF);
    TestSetAllRideSkills(SPECIES_RESHIRAM);
    MountReshiram();
    gSprites[player->spriteId].callback(&gSprites[player->spriteId]);
    EXPECT_EQ((u32)player->currentElevation, 3);
    return player;
}

TEST("Kleen ledge reverse jumps check the second tile in all four directions before counting a jump")  /* REVERSE_LEDGES */
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtLedge(blocks);
    u32 dir;
    for (dir = DIR_SOUTH; dir <= DIR_EAST; ++dir)
    {
        s16 x = 9, y = 9, tx, ty;
        u32 count = GetGameStat(GAME_STAT_JUMPED_DOWN_LEDGES);
        MoveCoords(dir, &x, &y);
        tx = x;
        ty = y;
        MoveCoords(dir, &tx, &ty);
        blocks[y * 20 + x] = 0x400 | dir;
        blocks[ty * 20 + tx] = 0x3400;
        EXPECT_EQ(CheckForObjectEventCollision(player, x, y, dir, sLedgeAttributes[dir]), COLLISION_IMPASSABLE);
        EXPECT_EQ(GetGameStat(GAME_STAT_JUMPED_DOWN_LEDGES), count);
        blocks[ty * 20 + tx] = 0x3000;
        EXPECT_EQ(CheckForObjectEventCollision(player, x, y, dir, sLedgeAttributes[dir]), COLLISION_LEDGE_JUMP);
        EXPECT_EQ(GetGameStat(GAME_STAT_JUMPED_DOWN_LEDGES), count + 1);
    }
    TestSetAllRideSkills(SPECIES_NONE);
}

TEST("Kleen ledge a wall, elevation mismatch, occupied square or waterfall blocks a climb")  /* REVERSE_LEDGES */
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtLedge(blocks);
    struct ObjectEvent *npc = &gObjectEvents[(gPlayerAvatar.objectEventId + 1) % OBJECT_EVENTS_COUNT];
    const u16 invalid[] = {0x3400, 0x5000, 0x1006, 0x1405, 0x3007};
    u32 i;
    blocks[8 * 20 + 9] = 0x402;
    for (i = 0; i < ARRAY_COUNT(invalid); ++i)
    {
        blocks[7 * 20 + 9] = invalid[i];
        EXPECT_EQ(CheckForObjectEventCollision(player, 9, 8, DIR_NORTH, MB_JUMP_SOUTH), COLLISION_IMPASSABLE);
    }
    blocks[7 * 20 + 9] = 0x3000;
    npc->active = TRUE;
    npc->currentElevation = 3;
    npc->currentCoords.x = 9;
    npc->currentCoords.y = 7;
    EXPECT_EQ(CheckForObjectEventCollision(player, 9, 8, DIR_NORTH, MB_JUMP_SOUTH), COLLISION_IMPASSABLE);
    npc->previousCoords = npc->currentCoords;
    npc->currentCoords.x = 10;
    npc->currentElevation = 1;
    blocks[7 * 20 + 9] = 0x1005;
    EXPECT_EQ(CheckForObjectEventCollision(player, 9, 8, DIR_NORTH, MB_JUMP_SOUTH), COLLISION_IMPASSABLE);
    npc->active = FALSE;
    FlagClear(FLAG_SYS_RIDING_SURF);
    EXPECT_EQ(CheckForObjectEventCollision(player, 9, 8, DIR_NORTH, MB_JUMP_SOUTH), COLLISION_IMPASSABLE);
    FlagSet(FLAG_SYS_RIDING_SURF);
    EXPECT_EQ(CheckForObjectEventCollision(player, 9, 8, DIR_NORTH, MB_JUMP_SOUTH), COLLISION_LEDGE_JUMP);
    TestSetAllRideSkills(SPECIES_NONE);
}

TEST("Kleen ledge riding into a blocked climb stays in place and an open pond allows a full jump")  /* REVERSE_LEDGES */
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtLedge(blocks);
    struct Sprite *sprite = &gSprites[player->spriteId];
    u32 frame;
    blocks[8 * 20 + 9] = 0x402;
    blocks[7 * 20 + 9] = 0x3400;
    MovePlayerOnRideMon(DIR_NORTH, 0, 0);
    for (frame = 0; frame < 64 && !player->heldMovementFinished; ++frame)
        sprite->callback(sprite);
    EXPECT_EQ(player->currentCoords.y, 9);
    ObjectEventClearHeldMovement(player);
    blocks[7 * 20 + 9] = 0x1005;
    MovePlayerOnRideMon(DIR_NORTH, 0, 0);
    EXPECT_EQ(player->movementActionId, GetJump2MovementAction(DIR_NORTH));
    for (frame = 0; frame < 64 && !player->heldMovementFinished; ++frame)
        sprite->callback(sprite);
    EXPECT(player->heldMovementFinished);
    EXPECT_EQ(player->currentCoords.y, 7);
    EXPECT(Rogue_IsRideMonSwimming());
    TestSetAllRideSkills(SPECIES_NONE);
}

TEST("Kleen ledge a climb-only mount cannot land in water or outside the map")  /* REVERSE_LEDGES */
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtLedge(blocks);
    TestSetAllRideSkills(SPECIES_NONE);
    Rogue_ClearRideObject(0);
    Rogue_SetupRideObject(0, gPlayerAvatar.objectEventId, SPECIES_VENUSAUR, FALSE);
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    EXPECT(Rogue_CanRideMonInvJumpLedge());
    EXPECT(!Rogue_CanRideMonSwim());
    blocks[8 * 20 + 9] = 0x402;
    blocks[7 * 20 + 9] = 0x1005;
    EXPECT_EQ(CheckForObjectEventCollision(player, 9, 8, DIR_NORTH, MB_JUMP_SOUTH), COLLISION_IMPASSABLE);
    blocks[7 * 20 + 9] = 0x3000;
    EXPECT_EQ(CheckForObjectEventCollision(player, 9, 8, DIR_NORTH, MB_JUMP_SOUTH), COLLISION_LEDGE_JUMP);
    player->currentCoords.y = 8;
    blocks[7 * 20 + 9] = 0x402;
    blocks[6 * 20 + 9] = 0x3000; // Unconnected map border, even though its collision bits are clear.
    EXPECT_EQ(CheckForObjectEventCollision(player, 9, 7, DIR_NORTH, MB_JUMP_SOUTH), COLLISION_IMPASSABLE);
    FlagClear(FLAG_SYS_RIDING_LEDGE_JUMP);
    blocks[9 * 20 + 9] = 0x402;
    blocks[10 * 20 + 9] = 0x3000;
    EXPECT_EQ(CheckForObjectEventCollision(player, 9, 9, DIR_SOUTH, MB_JUMP_SOUTH), COLLISION_LEDGE_JUMP);
}

extern void TestBuildOverworldOamBuffer(void);

// Resolve the emitted strip by tile offset, including horizontally flipped
// half-rows. The same picture can use one, two, three or nine OAM entries.
// Kleen: on a shared strip the left and right sides may use different
// priorities. Negative X retains the old whole-row checks.
static u32 FieldPriorityAtXY(struct Sprite *sprite, s32 x, s32 y)
{
    u32 i, width = -2 * sprite->centerToCornerVecX;
    u32 h = -2 * sprite->centerToCornerVecY;
    u32 line = (y - sprite->oam.y) & 255;
    EXPECT(line < h);
    for (i = 0; i < gOamLimit; i++)
    {
        const struct OamData *o = &gMain.oamBuffer[i];
        u32 offset = o->tileNum - sprite->oam.tileNum;
        u32 height, w;
        if (offset >= width * h / 64 || o->affineMode != ST_OAM_AFFINE_OFF)
            continue;
        w = o->shape == ST_OAM_H_RECTANGLE ? (16 << (o->size == 3 ? 2 : !!o->size))
            : o->shape == ST_OAM_V_RECTANGLE ? 16 : 8 << o->size;
        height = o->shape == ST_OAM_H_RECTANGLE ? (o->size == 3 ? 32 : o->size == 2 ? 16 : 8)
            : o->shape == ST_OAM_V_RECTANGLE ? 32 : w;
        if ((x >= 0 && ((x - o->x) & 511) >= w) || ((y - o->y) & 255) >= height)
            continue;
        EXPECT_EQ((u32)o->y, (sprite->oam.y + (offset / (width / 8)) * 8) & 255);
        EXPECT_EQ((u32)o->x, (sprite->oam.x + ((sprite->oam.matrixNum & ST_OAM_HFLIP)
                       ? width - w - (offset * 8 % width) : offset * 8 % width)) & 511);
        return o->priority;
    }
    EXPECT(FALSE);
    return 0;
}

static u32 FieldPriorityAt(struct Sprite *sprite, s32 y)
{
    return FieldPriorityAtXY(sprite, -1, y);
}

static void CheckQuestBoardDepth(u16 species)
{
    u16 blocks[20 * 20] = {0};
    u32 i;
    AtShore(blocks);
    struct ObjectEvent *partner = SpawnWalkingPartner(species);
    struct ObjectEvent *board = SpawnMon(OBJ_EVENT_GFX_QUEST_BOARD, 4);
    struct Sprite *s = &gSprites[partner->spriteId], *sign = &gSprites[board->spriteId];

    gMapHeader.mapLayout = GetMapLayout(LAYOUT_ROGUE_AREA_ADVENTURE_ENTRANCE);
    gMapHeader.mapLayoutId = LAYOUT_ROGUE_AREA_ADVENTURE_ENTRANCE;
    blocks[9 * 20 + 8] = 0x3001;
    board->currentCoords.x = board->previousCoords.x = 8;
    board->currentCoords.y = board->previousCoords.y = 9;
    partner->previousElevation = board->previousElevation = 3;
    TestApplyOverworldLayers(partner, s);
    TestApplyOverworldLayers(board, sign);
    for (i = 0; i < MAX_SPRITES; ++i)
        gSprites[i].invisible = i != partner->spriteId && i != board->spriteId;
    ResetFieldCamera();
    SetCameraPanning(0, -40);
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);

    // The top of a 32px partner brushes the last canopy pixel at Y=63
    // on the lifted idle frame. Its feet still extend over the sign at 80.
    gOverworldTilemapBuffer_Bg1[7 * 32 + 15] = 0x2201;
    s->x = sign->x = 120;
    s->y = 96 + s->centerToCornerVecY;
    s->y2 = -1;
    sign->y = 112 + sign->centerToCornerVecY;
    sign->y2 = 0;
    SetObjectSubpriorityByElevation(3, s, 1);
    SetObjectSubpriorityByElevation(3, sign, 1);
    TestBuildOverworldOamBuffer();
    EXPECT_EQ(FieldPriorityAt(s, 64), 1);
    EXPECT_EQ(FieldPriorityAt(s, 81), 2);
    EXPECT_EQ(FieldPriorityAt(sign, 81), 2);
    EXPECT_EQ((u32)gMain.oamBuffer[0].tileNum, (u32)sign->oam.tileNum);
    EXPECT_EQ((u32)s->oam.priority, 2);
    EXPECT_EQ((u32)s->subspriteTableNum, 1);

    // Side and front passes must keep the original canopy priority.
    sign->x = 185;
    TestBuildOverworldOamBuffer();
    EXPECT_EQ(FieldPriorityAt(s, 81), 1);
    sign->x = 120;
    sign->y = 80 + sign->centerToCornerVecY;
    SetObjectSubpriorityByElevation(3, sign, 1);
    TestBuildOverworldOamBuffer();
    EXPECT_EQ(FieldPriorityAt(s, 70), 1);
    EXPECT_EQ((u32)gMain.oamBuffer[0].tileNum, (u32)s->oam.tileNum);
    DestroyFollower();
    Free(gOverworldTilemapBuffer_Bg1);
    gOverworldTilemapBuffer_Bg1 = NULL;
    gMapHeader.mapLayoutId = 0;
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
    SetCameraPanning(0, 0);
}

TEST("Kleen Quest Board covers a bobbing partner behind it but leaves the front and sides unobstructed")
{
    CheckQuestBoardDepth(SPECIES_ESPEON);
    CheckQuestBoardDepth(SPECIES_RESHIRAM);
}

static void CheckCanopyPriority(struct Sprite *rider, struct Sprite *mount, u32 priority)
{
    TestBuildOverworldOamBuffer();
    EXPECT_EQ(FieldPriorityAt(rider, 61 + gSpriteCoordOffsetY), priority);
    EXPECT_EQ(FieldPriorityAt(mount, 61 + gSpriteCoordOffsetY), priority);
    EXPECT_EQ((u32)rider->oam.priority, 2);
    EXPECT_EQ((u32)mount->oam.priority, 2);
    EXPECT(!mount->subspriteTables);
    EXPECT_EQ((u32)rider->subspriteTableNum, 1);
}

static void CheckMountedArceus(u8 facing)
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    struct Sprite *rider = &gSprites[player->spriteId];
    struct Sprite *mount;
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_MOUNTAIN3);
    s32 mapX = facing == DIR_NORTH ? 29 : 75;
    s32 mapY = facing == DIR_NORTH ? 5 : 3;
    s32 x, y, i;
    blocks[9 * 20 + 8] = 0x3001;
    ObjectEventSetGraphicsId(player, OBJ_EVENT_GFX_PLAYER_RIDING);
    ObjectEventTurn(player, facing);
    player->previousElevation = player->currentElevation = 3;
    TestApplyOverworldLayers(player, rider);
    rider->x = 120;
    rider->y = 80;
    rider->subpriority = 100;
    gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_RIDING;
    Rogue_SetupRideObject(0, gPlayerAvatar.objectEventId, SPECIES_ARCEUS, FALSE);
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    EXPECT(Rogue_GetRideMonSprite(player) < MAX_SPRITES);
    mount = &gSprites[Rogue_GetRideMonSprite(player)];
    for (i = 0; i < MAX_SPRITES; ++i)
        if (&gSprites[i] != rider && &gSprites[i] != mount)
            gSprites[i].invisible = TRUE;
    ResetFieldCamera();
    SetCameraPanning(0, -40);
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    CheckCanopyPriority(rider, mount, 2);
    // Draw the two real Fallarbor tree clusters from Mountain3. The
    // player's tile is at (7,5) in the camera, with screen origin (0,0).
    gMapHeader.mapLayout = route;
    gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->pos.y = 0;
    gOverworldTilemapBuffer_Bg2 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg3 = AllocZeroed(0x800);
    for (y = -3; y <= 1; ++y)
        for (x = -2; x <= 2; ++x)
        {
            blocks[(5 + y) * 20 + 7 + x] = route->map[(mapY + y) * route->width + mapX + x];
            CurrentMapDrawMetatileAt(7 + x, 5 + y);
        }
    EXPECT_EQ(MapGridGetElevationAt(7, 5), 3);
    CheckCanopyPriority(rider, mount, 1);
    if (facing == DIR_EAST)
    {
        // A second tree is IN FRONT at the same time. Its leaves must
        // still mask the hind leg even though the hat is now visible.  [RIDER_OCCLUSION]
        EXPECT_EQ(FieldPriorityAt(mount, 88), 2);
        EXPECT_EQ(FieldPriorityAt(mount, 81), 2);
        gOamLimit = 2;
        TestBuildOverworldOamBuffer();
        EXPECT_EQ(FieldPriorityAt(mount, 88), 2);
        EXPECT_EQ((u32)gMain.oamBuffer[1].size, SPRITE_SIZE(64x64));
        gOamLimit = 64;
    }
    // Camera motion shifts the screen origin and sprites in opposite directions.
    SetCameraPanning(9, -35);
    gSpriteCoordOffsetX = -9;
    gSpriteCoordOffsetY = -5;
    CheckCanopyPriority(rider, mount, 1);
    player->previousElevation = 1;
    CheckCanopyPriority(rider, mount, 2);
    player->previousElevation = 3;
    player->fixedPriority = TRUE;
    CheckCanopyPriority(rider, mount, 2);
    player->fixedPriority = FALSE;
    gOverworldTilemapBuffer_Bg1[9 * 32 + 15] = 0x2201; // unrelated foreground
    CheckCanopyPriority(rider, mount, 1);
    EXPECT_EQ(FieldPriorityAt(mount, 75 + gSpriteCoordOffsetY), 2);
    gOverworldTilemapBuffer_Bg1[9 * 32 + 15] = 0;
    CheckCanopyPriority(rider, mount, 1);
    // A standard grass tree should work as well. Its foreground uses  [RIDER_OCCLUSION]
    // different tile indices from the ash trees.
    memset(gOverworldTilemapBuffer_Bg1, 0, 0x800);
    gMapHeader.mapLayout = &sShore;
    blocks[4 * 20 + 7] = METATILE_General_Grass_TreeUp;
    CurrentMapDrawMetatileAt(7, 4);
    CheckCanopyPriority(rider, mount, 2);
    blocks[4 * 20 + 7] = 1;
    blocks[3 * 20 + 7] = METATILE_General_Grass_TreeUp;
    CurrentMapDrawMetatileAt(7, 4);
    CurrentMapDrawMetatileAt(7, 3);
    CheckCanopyPriority(rider, mount, 1);
    rider->x2 = rider->y2 = 0;
    gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_ON_FOOT;
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    TestBuildOverworldOamBuffer();
    EXPECT_EQ((u32)gMain.oamBuffer[0].priority, 2);
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    SetCameraPanning(0, 0);
    Free(gOverworldTilemapBuffer_Bg2);
    Free(gOverworldTilemapBuffer_Bg3);
    gOverworldTilemapBuffer_Bg2 = gOverworldTilemapBuffer_Bg3 = NULL;
    Free(gOverworldTilemapBuffer_Bg1);
    gOverworldTilemapBuffer_Bg1 = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
    gMapHeader.mapLayout = NULL;
}

TEST("Kleen overworld mounted Arceus facing north keeps the rider visible under a tree cap")  /* RIDER_OCCLUSION */
{
    CheckMountedArceus(DIR_NORTH);
}

TEST("Kleen overworld mounted Arceus facing east clears the hat but hides the hind leg")  /* RIDER_OCCLUSION */
{
    CheckMountedArceus(DIR_EAST);
}

TEST("Kleen overworld the same tree hides a distant Pokemon and sits behind a nearer one")
{
    struct ObjectEvent *a, *b;
    struct Sprite *far, *near;
    u32 i;
    InitField();
    VarSet(VAR_FOLLOW_MON_1, SPECIES_KYUREM);
    VarSet(VAR_FOLLOW_MON_2, SPECIES_RAYQUAZA);
    a = SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_1, 20);
    b = SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_2, 21);
    far = &gSprites[a->spriteId];
    near = &gSprites[b->spriteId];
    far->invisible = near->invisible = FALSE;
    far->x = 106;
    near->x = 132;
    far->y = 48;
    near->y = 80;
    a->previousElevation = b->previousElevation = 3;
    TestApplyOverworldLayers(a, far);
    TestApplyOverworldLayers(b, near);
    gMapHeader.mapLayout = &sShore;
    ResetFieldCamera();
    SetCameraPanning(0, -40);
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg1[8 * 32 + 14] = 0x2006;
    TestBuildOverworldOamBuffer();
    EXPECT_EQ(FieldPriorityAt(far, 68), 2);
    EXPECT_EQ(FieldPriorityAt(near, 68), 1);
    // A second obstacle at the near Pokemon's feet. Sweep over a step
    // and check the same two world coordinates with the image flipped.
    gOverworldTilemapBuffer_Bg1[12 * 32 + 14] = 0x2201;
    for (i = 0; i <= 7; ++i)
    {
        near->y = 80 + i;
        near->oam.matrixNum = i & 1 ? ST_OAM_HFLIP : 0;
        TestBuildOverworldOamBuffer();
        EXPECT_EQ(FieldPriorityAt(near, 68), 1);
        EXPECT_EQ(FieldPriorityAt(near, 99), 2);
        EXPECT_EQ(FieldPriorityAt(far, 68), 2);
    }
    near->y = 80;
    b->previousMetatileBehavior = b->currentMetatileBehavior = MB_LONG_GRASS;
    TestApplyOverworldLayers(b, near);
    TestBuildOverworldOamBuffer();
    EXPECT_EQ(FieldPriorityAt(near, 68), 1);
    EXPECT_EQ(FieldPriorityAt(near, 99), 3);
    EXPECT_EQ((u32)near->subspriteTableNum, 4);
    SetCameraPanning(0, 0);
    Free(gOverworldTilemapBuffer_Bg1);
    gOverworldTilemapBuffer_Bg1 = NULL;
    gMapHeader.mapLayout = NULL;
}

TEST("Kleen overworld continuous high foreground stays in front until the actor passes its base")  /* RIDER_OCCLUSION */
{
    struct ObjectEvent *mon;
    struct Sprite *sprite;
    u32 i;
    InitField();
    VarSet(VAR_FOLLOW_MON_1, SPECIES_KYUREM);
    mon = SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_1, 21);
    sprite = &gSprites[mon->spriteId];
    sprite->invisible = FALSE;
    sprite->x = 120;
    sprite->y = 80;
    mon->previousElevation = 3;
    TestApplyOverworldLayers(mon, sprite);
    gMapHeader.mapLayout = &sShore;
    ResetFieldCamera();
    SetCameraPanning(0, -40);
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    for (i = 8; i <= 11; ++i)
        gOverworldTilemapBuffer_Bg1[i * 32 + 15] = 0x2201;
    TestBuildOverworldOamBuffer();
    EXPECT_EQ(FieldPriorityAt(sprite, 70), 2);
    EXPECT_EQ(FieldPriorityAt(sprite, 88), 2);
    sprite->y += 16;
    TestBuildOverworldOamBuffer();
    EXPECT_EQ(FieldPriorityAt(sprite, 70), 1);
    EXPECT_EQ(FieldPriorityAt(sprite, 88), 1);
    mon->currentMetatileBehavior = MB_BRIDGE_OVER_POND_LOW;
    TestBuildOverworldOamBuffer();
    EXPECT_EQ(FieldPriorityAt(sprite, 70), 2);
    Free(gOverworldTilemapBuffer_Bg1);
    gOverworldTilemapBuffer_Bg1 = NULL;
    gMapHeader.mapLayout = NULL;
    SetCameraPanning(0, 0);
}

// A wide mount can reach a roof or canopy outside the rider's bounding box.
// Include the clear spot on the same cliff as a control, then other tilesets.
TEST("Kleen overworld riding on routes keeps the cap and rider in front of Arceus")  /* RIDER_OCCLUSION */
{
    static const struct { u16 layout; u8 x, y; } positions[] = {
        {LAYOUT_ROGUE_ROUTE_MOUNTAIN3, 30, 5},
        {LAYOUT_ROGUE_ROUTE_MOUNTAIN1, 34, 8},
        {LAYOUT_ROGUE_ROUTE_MOUNTAIN1, 37, 21},
        {LAYOUT_ROGUE_ROUTE_MOUNTAIN1, 37, 19},
        {LAYOUT_ROGUE_ROUTE_MOUNTAIN1, 37, 17},
        {LAYOUT_ROGUE_ROUTE_FOREST0, 32, 4},
        {LAYOUT_ROGUE_ROUTE_URBAN0, 23, 5},
        {LAYOUT_ROGUE_ROUTE_WATER_FRONT0, 29, 20},
        {LAYOUT_ROGUE_ROUTE_KANTO_FOREST0, 28, 4},
        {LAYOUT_ROGUE_ROUTE_JOHTO_MOUNTAIN0, 20, 11},
        {LAYOUT_ROGUE_ROUTE_SINNOH_ETERNA_FOREST, 75, 5},
        {LAYOUT_ROGUE_ROUTE_SINNOH_MT_CORONET, 13, 33},
        {LAYOUT_ROGUE_AREA_SAFARI_ZONE, 16, 19},
    };
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    struct Sprite *rider = &gSprites[player->spriteId], *mount;
    const struct MapLayout *route;
    s32 i, x, y, bob, pos, step;
    blocks[9 * 20 + 8] = 0x3001;
    ObjectEventSetGraphicsId(player, OBJ_EVENT_GFX_PLAYER_RIDING);
    ObjectEventTurn(player, DIR_NORTH);
    player->previousElevation = player->currentElevation = 3;
    TestApplyOverworldLayers(player, rider);
    rider->x = 120;
    rider->y = 80;
    rider->subpriority = 100;
    gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_RIDING;
    Rogue_SetupRideObject(0, gPlayerAvatar.objectEventId, SPECIES_ARCEUS, FALSE);
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    EXPECT(Rogue_GetRideMonSprite(player) < MAX_SPRITES);
    mount = &gSprites[Rogue_GetRideMonSprite(player)];
    for (i = 0; i < MAX_SPRITES; ++i)
        if (&gSprites[i] != rider && &gSprites[i] != mount)
            gSprites[i].invisible = TRUE;
    gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->pos.y = 0;
    ResetFieldCamera();
    SetCameraPanning(0, -40);
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg2 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg3 = AllocZeroed(0x800);
    for (pos = 0; pos < ARRAY_COUNT(positions); pos++)
    {
        gMapHeader.mapLayout = route = GetMapLayout(positions[pos].layout);
        for (y = -4; y <= 2; ++y)
            for (x = -3; x <= 3; ++x)
            {
                blocks[(5 + y) * 20 + 7 + x] = route->map[(positions[pos].y + y) * route->width + positions[pos].x + x];
                CurrentMapDrawMetatileAt(7 + x, 5 + y);
            }
        // Kleen: one tile east of the original Mountain3 check, the
        // house at (32,2) meets only Arceus's right-hand padding. Follow
        // the tip of the head and the cap over a step in both directions.
        if (positions[pos].layout == LAYOUT_ROGUE_ROUTE_MOUNTAIN3)
        {
            s32 flip;
            for (flip = 0; flip < 2; ++flip)
            {
                mount->oam.matrixNum = flip ? ST_OAM_HFLIP : 0;
                for (step = -8; step <= 8; ++step)
                {
                    rider->x = mount->x = 120 + step;
                    for (bob = -1; bob <= 0; ++bob)
                    {
                        rider->y2 = -15 + bob;
                        mount->y2 = -16 + bob;
                        TestBuildOverworldOamBuffer();
                        EXPECT_EQ(FieldPriorityAt(mount, 55 + bob), 1);
                        EXPECT_EQ(FieldPriorityAt(mount, 60 + bob), 1);
                        EXPECT_EQ(FieldPriorityAt(rider, 61 + bob), 1);
                    }
                }
            }
            rider->x = mount->x = 120;
            mount->oam.matrixNum = 0;
            // Shift the actual roof over the head. This time its front
            // edge must win, even with trees immediately behind the pair.
            for (y = 2; y <= 4; ++y)
            {
                blocks[y * 20 + 7] = route->map[y * route->width + 32];
                CurrentMapDrawMetatileAt(7, y);
            }
            TestBuildOverworldOamBuffer();
            EXPECT_EQ(FieldPriorityAt(mount, 60), 2);
            for (y = 2; y <= 4; ++y)
            {
                blocks[y * 20 + 7] = route->map[y * route->width + 30];
                CurrentMapDrawMetatileAt(7, y);
            }
        }
        for (step = -8; step <= 8; ++step)
        {
            rider->y = mount->y = 80 + step;
            for (bob = -1; bob <= 0; ++bob)
            {
                rider->y2 = -15 + bob;
                mount->y2 = -16 + bob;
                TestBuildOverworldOamBuffer();
                EXPECT_EQ((u32)gMain.oamBuffer[0].tileNum, (u32)rider->oam.tileNum);
                for (y = 49 + step + bob; y < 81 + step + bob; ++y)
                    EXPECT(FieldPriorityAt(rider, y) <= FieldPriorityAt(mount, y));
                EXPECT(!mount->subspriteTables);
                EXPECT_EQ((u32)rider->subspriteTableNum, 1);
            }
        }
    }
    Free(gOverworldTilemapBuffer_Bg1);
    Free(gOverworldTilemapBuffer_Bg2);
    Free(gOverworldTilemapBuffer_Bg3);
    gOverworldTilemapBuffer_Bg1 = gOverworldTilemapBuffer_Bg2 = gOverworldTilemapBuffer_Bg3 = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
    gMapHeader.mapLayout = NULL;
    SetCameraPanning(0, 0);
}

// Exercise both approach histories, both deck levels and both land and
// water below the span. Coordinates are relative to the source layouts.
TEST("Kleen overworld wooden bridges distinguish banks from the lower path")
{
    static const struct { u16 layout; u8 x, y, elevation, priority; } positions[] = {
        {LAYOUT_ROGUE_ROUTE_JOHTO_MOUNTAIN0, 6, 16, 3, 1},
        {LAYOUT_ROGUE_ROUTE_JOHTO_MOUNTAIN0, 6, 16, 4, 1},
        {LAYOUT_ROGUE_ROUTE_JOHTO_MOUNTAIN0, 6, 15, 3, 1},
        {LAYOUT_ROGUE_ROUTE_JOHTO_MOUNTAIN0, 6, 14, 3, 1},
        {LAYOUT_ROGUE_ROUTE_JOHTO_MOUNTAIN0, 6, 14, 4, 1},
        {LAYOUT_ROGUE_ROUTE_JOHTO_MOUNTAIN0, 13, 16, 3, 1},
        {LAYOUT_ROGUE_ROUTE_JOHTO_MOUNTAIN0, 13, 9, 3, 1},
        {LAYOUT_ROGUE_ROUTE_JOHTO_MOUNTAIN0, 7, 16, 4, 1},
        {LAYOUT_ROGUE_ROUTE_JOHTO_MOUNTAIN0, 9, 15, 4, 1},
        {LAYOUT_ROGUE_ROUTE_JOHTO_MOUNTAIN0, 9, 15, 1, 2},
        {LAYOUT_ROGUE_ROUTE_JOHTO_MOUNTAIN0, 10, 16, 1, 2},
        {LAYOUT_ROGUE_ROUTE_SINNOH_210, 17, 16, 3, 1},
        {LAYOUT_ROGUE_ROUTE_SINNOH_210, 20, 15, 3, 2},
        {LAYOUT_ROGUE_ROUTE_SINNOH_210, 20, 16, 3, 2},
        {LAYOUT_ROGUE_ROUTE_SINNOH_210, 20, 16, 4, 1},
        {LAYOUT_ROGUE_ROUTE_CAVE0, 30, 18, 3, 2},
        {LAYOUT_ROGUE_ROUTE_CAVE0, 30, 18, 4, 1},
        {LAYOUT_ROGUE_ROUTE_SINNOH_MT_CORONET, 9, 38, 3, 2},
        {LAYOUT_ROGUE_ROUTE_WATER_FRONT0, 17, 34, 1, 2},
        {LAYOUT_ROGUE_ROUTE_WATER_FRONT1, 11, 16, 1, 2},
    };
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    struct Sprite *rider = &gSprites[player->spriteId], *mount;
    const struct MapLayout *route;
    s32 i, x, y, pos, step, facing;
    blocks[9 * 20 + 8] = 0x3001;
    ObjectEventSetGraphicsId(player, OBJ_EVENT_GFX_PLAYER_RIDING);
    ObjectEventTurn(player, DIR_EAST);
    player->previousElevation = player->currentElevation = 3;
    TestApplyOverworldLayers(player, rider);
    rider->x = 120;
    rider->y = 80;
    rider->subpriority = 100;
    gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_RIDING;
    Rogue_SetupRideObject(0, gPlayerAvatar.objectEventId, SPECIES_ARCEUS, FALSE);
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    EXPECT(Rogue_GetRideMonSprite(player) < MAX_SPRITES);
    mount = &gSprites[Rogue_GetRideMonSprite(player)];
    for (i = 0; i < MAX_SPRITES; ++i)
        if (&gSprites[i] != rider && &gSprites[i] != mount)
            gSprites[i].invisible = TRUE;
    gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->pos.y = 0;
    ResetFieldCamera();
    SetCameraPanning(0, -40);
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg2 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg3 = AllocZeroed(0x800);
    for (pos = 0; pos < ARRAY_COUNT(positions); pos++)
    {
        gMapHeader.mapLayout = route = GetMapLayout(positions[pos].layout);
        for (y = -4; y <= 2; ++y)
            for (x = -3; x <= 3; ++x)
            {
                blocks[(5 + y) * 20 + 7 + x] = route->map[(positions[pos].y + y) * route->width + positions[pos].x + x];
                CurrentMapDrawMetatileAt(7 + x, 5 + y);
            }
        for (facing = DIR_SOUTH; facing <= DIR_EAST; facing++)
        {
            ObjectEventTurn(player, facing);
            player->previousElevation = positions[pos].elevation;
            player->currentElevation = MapGridGetElevationAt(7, 5);
            player->currentMetatileBehavior = MapGridGetMetatileBehaviorAt(7, 5);
            TestApplyOverworldLayers(player, rider);
            rider->x2 = rider->y2 = 0;
            Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
            for (step = -7; step <= 7; step++)
            {
                s32 py = 81 + (step & 1);
                rider->x = mount->x = 120 + step;
                TestBuildOverworldOamBuffer();
                EXPECT_EQ(FieldPriorityAt(mount, py), positions[pos].priority);
                EXPECT_EQ(FieldPriorityAt(mount, 68), positions[pos].priority);
                EXPECT_EQ((u32)mount->oam.priority, (u32)rider->oam.priority);
            }
        }
    }

    // A ground path passes north to south beneath Route 210's deck.
    // Walk the mounted pair through both edges, including camera panning.
    gMapHeader.mapLayout = route = GetMapLayout(LAYOUT_ROGUE_ROUTE_SINNOH_210);
    for (y = -4; y <= 4; ++y)
        for (x = -3; x <= 3; ++x)
        {
            blocks[(5 + y) * 20 + 7 + x] = route->map[(16 + y) * route->width + 20 + x];
            CurrentMapDrawMetatileAt(7 + x, 5 + y);
        }
    EXPECT_EQ(MapGridGetElevationAt(7, 5), 15);
    for (facing = DIR_SOUTH; facing <= DIR_NORTH; facing++)
    {
        ObjectEventTurn(player, facing);
        player->previousElevation = player->currentElevation = 3;
        player->previousMetatileBehavior = player->currentMetatileBehavior = MB_NORMAL;
        TestApplyOverworldLayers(player, rider);
        rider->x = 120;
        rider->x2 = rider->y2 = 0;
        Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
        for (step = -31; step <= 44; ++step)
        {
            s32 pan = step & 7;
            SetCameraPanning(0, -40 + pan);
            gSpriteCoordOffsetY = -pan;
            rider->y = mount->y = 80 + step;
            TestBuildOverworldOamBuffer();
            for (y = 64; y < 96; y++)
                if (((y - pan - mount->oam.y) & 255) < 64)
                    EXPECT_EQ(FieldPriorityAt(mount, y - pan), 2);
        }
    }
    gSpriteCoordOffsetY = 0;
    Free(gOverworldTilemapBuffer_Bg1);
    Free(gOverworldTilemapBuffer_Bg2);
    Free(gOverworldTilemapBuffer_Bg3);
    gOverworldTilemapBuffer_Bg1 = gOverworldTilemapBuffer_Bg2 = gOverworldTilemapBuffer_Bg3 = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
    gMapHeader.mapLayout = NULL;
    SetCameraPanning(0, 0);
}

// Kleen: the two reported Mountain1 positions, with the original trees,  [RIDER_OCCLUSION]
// shoreline and wooden crossing. Cover both mount bob phases.
static void CheckShoreDepth(bool32 water)
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    struct Sprite *rider = &gSprites[player->spriteId];
    struct Sprite *mount;
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_MOUNTAIN1);
    u8 facing = water ? DIR_NORTH : DIR_EAST;
    s32 mapX = water ? 20 : 33;
    s32 mapY = water ? 21 : 19;
    s32 x, y, i;
    blocks[9 * 20 + 8] = 0x3001;
    ObjectEventSetGraphicsId(player, OBJ_EVENT_GFX_PLAYER_RIDING);
    ObjectEventTurn(player, facing);
    player->previousElevation = player->currentElevation = 3;
    TestApplyOverworldLayers(player, rider);
    rider->x = 120;
    rider->y = 80;
    rider->subpriority = 100;
    gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_RIDING;
    Rogue_SetupRideObject(0, gPlayerAvatar.objectEventId, SPECIES_ARCEUS, FALSE);
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    EXPECT(Rogue_GetRideMonSprite(player) < MAX_SPRITES);
    mount = &gSprites[Rogue_GetRideMonSprite(player)];
    for (i = 0; i < MAX_SPRITES; ++i)
        if (&gSprites[i] != rider && &gSprites[i] != mount)
            gSprites[i].invisible = TRUE;
    ResetFieldCamera();
    SetCameraPanning(0, -40);
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);

    // The local player tile is (7,5).
    gMapHeader.mapLayout = route;
    gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->pos.y = 0;
    gOverworldTilemapBuffer_Bg2 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg3 = AllocZeroed(0x800);
    for (y = -3; y <= 1; ++y)
        for (x = -2; x <= 2; ++x)
        {
            blocks[(5 + y) * 20 + 7 + x] = route->map[(mapY + y) * route->width + mapX + x];
            CurrentMapDrawMetatileAt(7 + x, 5 + y);
        }

    player->previousElevation = player->currentElevation = MapGridGetElevationAt(7, 5);
    player->previousMetatileBehavior = player->currentMetatileBehavior = MapGridGetMetatileBehaviorAt(7, 5);
    EXPECT_EQ((u32)player->previousElevation, water ? 1 : 3);
    TestApplyOverworldLayers(player, rider);
    rider->x2 = rider->y2 = 0;
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    mount->oam.matrixNum = water ? 0 : ST_OAM_HFLIP;
    for (i = 0; i < 2; ++i)
    {
        rider->y2 = (water ? -15 : -14) - i;
        mount->y2 = (water ? -16 : -15) - i;
        TestBuildOverworldOamBuffer();
        EXPECT_EQ(FieldPriorityAt(mount, 61), 1);
        EXPECT_EQ(FieldPriorityAt(rider, 61), 1);
        EXPECT_EQ(FieldPriorityAtXY(mount, 128, 74), 1);
        if (!water)
        {
            // The western half of this strip must remain behind the
            // foreground tree. The eastern half contains the jaw.  [RIDER_OCCLUSION]
            EXPECT_EQ(FieldPriorityAtXY(mount, 110, 80), 2);
            EXPECT_EQ(FieldPriorityAtXY(mount, 110, 87), 2);
            EXPECT_EQ(FieldPriorityAtXY(mount, 129, 79), 1);
            EXPECT(!mount->subspriteTables);
            // The camera scrolls relative to the same map-space boundary.
            SetCameraPanning(5, -37);
            gSpriteCoordOffsetX = -5;
            gSpriteCoordOffsetY = -3;
            TestBuildOverworldOamBuffer();
            EXPECT_EQ(FieldPriorityAtXY(mount, 124, 76), 1);
            EXPECT_EQ(FieldPriorityAtXY(mount, 105, 77), 2);
            SetCameraPanning(0, -40);
            gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
            mount->oam.matrixNum = 0;
            TestBuildOverworldOamBuffer();
            EXPECT_EQ(FieldPriorityAtXY(mount, 129, 79), 1);
            EXPECT_EQ(FieldPriorityAtXY(mount, 110, 80), 2);
            mount->oam.matrixNum = ST_OAM_HFLIP;
        }
        else
        {
            for (x = -7; x <= 7; ++x)
            {
                rider->x = mount->x = 120 + x;
                TestBuildOverworldOamBuffer();
                EXPECT_EQ(FieldPriorityAtXY(mount, 120 + x, 55), 1);
                EXPECT_EQ(FieldPriorityAtXY(rider, 120 + x, 63), 1);
            }
            rider->x = mount->x = 120;
            // A raised plank intruding from the side of another bank
            // still hides a swimmer whose feet are outside its column.
            gOverworldTilemapBuffer_Bg1[9 * 32 + 16] = 0x313D;
            TestBuildOverworldOamBuffer();
            EXPECT_EQ(FieldPriorityAtXY(mount, 129, 74), 2);
            CurrentMapDrawMetatileAt(8, 4);
            // Invalid or dry elevation-1 tiles cannot promote the mount.
            player->currentMetatileBehavior = MB_INVALID;
            CheckCanopyPriority(rider, mount, 2);
            player->currentMetatileBehavior = MB_NORMAL;
            CheckCanopyPriority(rider, mount, 2);
            // Preserve bridge priority on entry and exit.
            player->currentMetatileBehavior = MB_BRIDGE_OVER_POND_LOW;
            CheckCanopyPriority(rider, mount, 2);
            player->currentMetatileBehavior = MB_OCEAN_WATER;
            player->previousMetatileBehavior = MB_BRIDGE_OVER_POND_LOW;
            CheckCanopyPriority(rider, mount, 2);
            player->previousMetatileBehavior = MB_OCEAN_WATER;
        }
    }
    Free(gOverworldTilemapBuffer_Bg1);
    Free(gOverworldTilemapBuffer_Bg2);
    Free(gOverworldTilemapBuffer_Bg3);
    gOverworldTilemapBuffer_Bg1 = gOverworldTilemapBuffer_Bg2 = gOverworldTilemapBuffer_Bg3 = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
    gMapHeader.mapLayout = NULL;
    SetCameraPanning(0, 0);
}

TEST("Kleen Mountain1 surf at the north bank keeps Arceus and cap in front")  /* RIDER_OCCLUSION */
{
    CheckShoreDepth(TRUE);
}

TEST("Kleen Mountain1 east neck clears rear tree while tail stays behind near tree")  /* RIDER_OCCLUSION */
{
    CheckShoreDepth(FALSE);
}

// Kleen | Use the actual metal bridge. A block marked 15 shares the
// physical tile between different levels, so test both approach histories.
TEST("Kleen Urban 0 deck edges block drops to water and land but keep both ramps open")  /* BRIDGE_LAYERS */
{
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_URBAN0);
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtLedge(blocks);
    u32 i, dir, water = 0, road = 0, ramps = 0;
    gMapHeader.mapLayout = route;
    gMapHeader.mapLayoutId = LAYOUT_ROGUE_ROUTE_URBAN0;
    player->previousElevation = player->currentElevation = 4;
    EXPECT(Rogue_CanRideMonSwim() && Rogue_CanRideMonInvJumpLedge());
    for (i = 0; i < route->width * route->height; ++i)
    {
        u32 src = route->map[i], level = src >> MAPGRID_ELEVATION_SHIFT;
        if ((level != 15 && level != 4) || (src & MAPGRID_COLLISION_MASK))
            continue;
        blocks[9 * 20 + 9] = src;
        EXPECT(!Rogue_IsRideMonSwimming());
        for (dir = DIR_SOUTH; dir <= DIR_EAST; ++dir)
        {
            s16 x = 9, y = 9;
            u32 dst, collision;
            MoveCoords(dir, &x, &y);
            dst = route->map[i + (y - 9) * route->width + (x - 9)];
            if (dst & MAPGRID_COLLISION_MASK)
                continue;
            level = dst >> MAPGRID_ELEVATION_SHIFT;
            if (level == 4 || level == 15)
                continue;
            blocks[y * 20 + x] = dst;
            collision = CheckForObjectEventCollision(player, x, y, dir, MapGridGetMetatileBehaviorAt(x, y));
            if (level == 0)
            {
                EXPECT_EQ(collision, COLLISION_NONE);
                ++ramps;
            }
            else
            {
                EXPECT_EQ(collision, COLLISION_IMPASSABLE);
                if (level == 1)
                    ++water;
                if (level == 3)
                    ++road;
            }
        }
    }
    EXPECT(road && water);
    EXPECT_EQ(ramps, 4); // Two columns at each end.
    // The span at (31,78) can be crossed by land or by water.
    blocks[9 * 20 + 9] = route->map[78 * route->width + 31];
    blocks[10 * 20 + 9] = route->map[79 * route->width + 31];
    EXPECT_EQ(MapGridGetElevationAt(9, 9), 15);
    player->previousElevation = player->currentElevation = 1;
    EXPECT(Rogue_IsRideMonSwimming());
    EXPECT_EQ(CheckForObjectEventCollision(player, 9, 10, DIR_SOUTH, MapGridGetMetatileBehaviorAt(9, 10)), COLLISION_NONE);
    Rogue_GetOnOffRideMon(0, FALSE);
    EXPECT(Rogue_IsRideActive());
    blocks[9 * 20 + 9] = route->map[40 * route->width + 18];
    blocks[9 * 20 + 8] = route->map[40 * route->width + 17];
    player->previousElevation = player->currentElevation = 3;
    EXPECT(!Rogue_IsRideMonSwimming());
    EXPECT_EQ(CheckForObjectEventCollision(player, 8, 9, DIR_WEST, MapGridGetMetatileBehaviorAt(8, 9)), COLLISION_NONE);
    player->previousElevation = player->currentElevation = 4;
    EXPECT(!IsBikingDisallowedByPlayer());
    ZeroPlayerPartyMons();
    CreateMon(&gPlayerParty[0], SPECIES_CHARIZARD, 50, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    CalculatePlayerPartyCount();
    FlagSet(FLAG_SYS_SHOW_POKE_FOLLOWER);
    FlagClear(FLAG_SCRIPT_HIDE_FOLLOWER);
    Rogue_GetOnOffRideMon(0, FALSE);
    EXPECT(!Rogue_IsRideActive());
    EXPECT(TestPlayerAvatarFlags(PLAYER_AVATAR_FLAG_ON_FOOT));
    EXPECT(GetFollowerObjectId() < OBJECT_EVENTS_COUNT);
    struct ObjectEvent *partner = &gObjectEvents[GetFollowerObjectId()];
    ObjectEventUpdateElevation(partner);
    EXPECT_EQ((u32)partner->currentElevation, 4);
    EXPECT_EQ((u32)partner->previousElevation, 4);
    DestroyFollower();
    TestSetAllRideSkills(SPECIES_NONE);
    gMapHeader.mapLayoutId = 0;
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

// A walking partner occupies a separate tile. Check actual hardware
// ordering for 32px and 64px partners, including the return downhill.
static void CheckUrbanRampOrder(u16 species)  /* BRIDGE_LAYERS */
{
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_URBAN0);
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    struct ObjectEvent *partner = SpawnWalkingPartner(species);
    u32 end, direction, i;
    s32 step;
    gMapHeader.mapLayout = route;
    gMapHeader.mapLayoutId = LAYOUT_ROGUE_ROUTE_URBAN0;
    for (i = 0; i < MAX_SPRITES; ++i)
        gSprites[i].invisible = i != player->spriteId && i != partner->spriteId;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    for (end = 0; end < 2; ++end)
    {
        u32 foot = (end ? 91 : 13) * route->width + (end ? 35 : 28);
        for (direction = 0; direction < 2; ++direction)
        {
            struct ObjectEvent *near = direction ? player : partner;
            struct ObjectEvent *far = direction ? partner : player;
            struct Sprite *front = &gSprites[near->spriteId], *back = &gSprites[far->spriteId];
            blocks[8 * 20 + 8] = route->map[foot + (direction ? 0 : -route->width)];
            blocks[9 * 20 + 8] = route->map[foot + (direction ? route->width : 0)];
            near->currentCoords.y = 9;
            far->currentCoords.y = 8;
            near->previousElevation = 3;
            far->previousElevation = 4;
            near->currentMetatileBehavior = MapGridGetMetatileBehaviorAt(8, 9);
            far->currentMetatileBehavior = MapGridGetMetatileBehaviorAt(8, 8);
            TestApplyOverworldLayers(near, front);
            TestApplyOverworldLayers(far, back);
            front->x = back->x = 120;
            for (step = -7; step <= 7; ++step)
            {
                front->y = 96 + step + front->centerToCornerVecY;
                back->y = 80 + step + back->centerToCornerVecY;
                SetObjectSubpriorityByElevation(3, front, 1);
                SetObjectSubpriorityByElevation(4, back, 1);
                u8 sub = front->subpriority;
                TestBuildOverworldOamBuffer();
                EXPECT_EQ((u32)gMain.oamBuffer[0].tileNum, (u32)front->oam.tileNum);
                EXPECT_EQ((u32)gMain.oamBuffer[0].priority, 1);
                EXPECT_EQ((u32)gMain.oamBuffer[1].tileNum, (u32)back->oam.tileNum);
                EXPECT_EQ((u32)front->oam.priority, 2);
                EXPECT_EQ(front->subpriority, sub);
            }
        }
    }
    DestroyFollower();
    Free(gOverworldTilemapBuffer_Bg1);
    gOverworldTilemapBuffer_Bg1 = NULL;
    gMapHeader.mapLayoutId = 0;
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen Urban 0 Charizard and large walking followers are in front on the lower ramp tile")  /* BRIDGE_LAYERS LARGE_FOLLOWERS */
{
    CheckUrbanRampOrder(SPECIES_CHARIZARD);
    CheckUrbanRampOrder(SPECIES_RESHIRAM);
}

TEST("Kleen Urban 0 swimming pair clears the metal side and passes under the deck together")  /* BRIDGE_LAYERS */
{
    static const struct {u8 x, y, priority;} samples[] = {
        {31, 82, 1}, {31, 80, 1}, {31, 79, 1}, // Water and front fascia.
        {31, 78, 2}, {31, 77, 2},               // Under the horizontal deck.
        {33, 82, 1}, {34, 82, 2}, {37, 82, 1}, // Either side of the vertical span.
        {26, 33, 1}, {26, 31, 2},               // The northern crossing.
    };
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_URBAN0);
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    struct Sprite *rider = &gSprites[player->spriteId], *mount;
    s32 i, x, y, facing;
    blocks[9 * 20 + 8] = 0x3001;
    ObjectEventSetGraphicsId(player, OBJ_EVENT_GFX_PLAYER_RIDING);
    player->previousElevation = player->currentElevation = 1;
    TestApplyOverworldLayers(player, rider);
    rider->x = 120;
    rider->y = 80;
    rider->subpriority = 100;
    MountReshiram();
    EXPECT(Rogue_GetRideMonSprite(player) < MAX_SPRITES);
    mount = &gSprites[Rogue_GetRideMonSprite(player)];
    for (i = 0; i < MAX_SPRITES; ++i)
        if (&gSprites[i] != rider && &gSprites[i] != mount)
            gSprites[i].invisible = TRUE;
    gMapHeader.mapLayout = route;
    gMapHeader.mapLayoutId = LAYOUT_ROGUE_ROUTE_URBAN0;
    ResetFieldCamera();
    SetCameraPanning(0, -40);
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    gTotalCameraPixelOffsetX = gTotalCameraPixelOffsetY = 0;
    gSaveBlockWorldPtr->pos.x = 1;
    gSaveBlockWorldPtr->pos.y = 3;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg2 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg3 = AllocZeroed(0x800);
    for (i = 0; i < ARRAY_COUNT(samples); ++i)
    {
        for (y = -4; y <= 2; ++y)
            for (x = -3; x <= 3; ++x)
            {
                blocks[(8 + y) * 20 + 8 + x] = route->map[(samples[i].y + y) * route->width + samples[i].x + x];
                CurrentMapDrawMetatileAt(8 + x, 8 + y);
            }
        player->previousMetatileBehavior = player->currentMetatileBehavior;
        player->currentMetatileBehavior = MapGridGetMetatileBehaviorAt(8, 8);
        for (facing = DIR_SOUTH; facing <= DIR_EAST; ++facing)
        {
            ObjectEventTurn(player, facing);
            rider->x2 = rider->y2 = 0;
            Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
            CheckCanopyPriority(rider, mount, samples[i].priority);
        }
    }
    // A one-tile northward step through the edge. Object coordinates
    // change at movement start, the foot crosses eight pixels later.
    player->previousCoords.y = 9;
    for (i = 0; i <= 16; ++i)
    {
        s32 pan = i & 7;
        SetCameraPanning(0, -40 + pan);
        gSpriteCoordOffsetY = -pan;
        rider->y = mount->y = 96 - i;
        TestBuildOverworldOamBuffer();
        EXPECT_EQ(FieldPriorityAt(rider, rider->y - 10 - pan), i <= 8 ? 1 : 2);
        EXPECT_EQ(FieldPriorityAt(mount, rider->y - 10 - pan), i <= 8 ? 1 : 2);
    }
    Free(gOverworldTilemapBuffer_Bg1);
    Free(gOverworldTilemapBuffer_Bg2);
    Free(gOverworldTilemapBuffer_Bg3);
    gOverworldTilemapBuffer_Bg1 = gOverworldTilemapBuffer_Bg2 = gOverworldTilemapBuffer_Bg3 = NULL;
    gMapHeader.mapLayoutId = 0;
    gBackupMapLayout = (struct BackupMapLayout){0};
    gMapHeader.mapLayout = NULL;
    gSpriteCoordOffsetY = 0;
    SetCameraPanning(0, 0);
}

// Kleen | Exercise Select and the Gold Whistle item tasks, including  [REGISTERED_WHISTLE]
// the bicycle checks that run before Rogue_GetOnOffRideMon.
static void UseUrbanGoldWhistle(void)  /* REGISTERED_WHISTLE */
{
    u32 tick;
    EXPECT(UseRegisteredKeyItemOnField());
    EXPECT_EQ(gSpecialVar_ItemId, ITEM_GOLD_RIDING_WHISTLE);
    EXPECT(FuncIsActiveTask(ItemUseOutOfBattle_RideMon));
    for (tick = 0; tick < 10; ++tick)
        RunTasks();
    EXPECT(!ArePlayerFieldControlsLocked());
}

static void CheckUrbanGoldWhistle(u32 x, u32 y, bool32 cyclingRoad)  /* REGISTERED_WHISTLE */
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    struct MapHeader previous = gMapHeader;
    ResetTasks();
    FlagClear(FLAG_SYS_CYCLING_ROAD);
    FlagClear(FLAG_SYS_SHOW_POKE_FOLLOWER);
    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(ROGUE_ROUTE_URBAN0), MAP_NUM(ROGUE_ROUTE_URBAN0));
    EXPECT_EQ(gMapHeader.mapLayoutId, LAYOUT_ROGUE_ROUTE_URBAN0);
    const struct MapLayout *route = gMapHeader.mapLayout;
    blocks[8 * 20 + 8] = route->map[y * route->width + x];
    // Walk up to the ramp from level 3. Shared spans retain level 4.
    player->previousElevation = player->currentElevation = MapGridGetElevationAt(8, 8) == 0 ? 3 : 4;
    ObjectEventUpdateElevation(player);
    player->previousMetatileBehavior = player->currentMetatileBehavior = MapGridGetMetatileBehaviorAt(8, 8);
    VarSet(VAR_ROGUE_REGISTERED_RIDE_MON, SPECIES_RESHIRAM);
    memset(gSaveBlockWorldPtr->registeredItems, 0, sizeof(gSaveBlockWorldPtr->registeredItems));
    gSaveBlockWorldPtr->registeredItems[0] = ITEM_GOLD_RIDING_WHISTLE;
    UseUrbanGoldWhistle();
    EXPECT(Rogue_IsRideActive());
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    EXPECT_EQ(Rogue_GetRideMonSpeciesGfx(0), SPECIES_RESHIRAM);
    if (MapGridGetElevationAt(8, 8) == 15)
    {
        // The same square can also be occupied by a swimmer below.
        player->previousElevation = player->currentElevation = 1;
        UseUrbanGoldWhistle();
        EXPECT(Rogue_IsRideActive());
        player->previousElevation = player->currentElevation = 4;
    }
    if (cyclingRoad)
        FlagSet(FLAG_SYS_CYCLING_ROAD);
    UseUrbanGoldWhistle();
    EXPECT(!Rogue_IsRideActive());
    EXPECT(TestPlayerAvatarFlags(PLAYER_AVATAR_FLAG_ON_FOOT));
    EXPECT_EQ(FlagGet(FLAG_SYS_CYCLING_ROAD), cyclingRoad);
    FlagClear(FLAG_SYS_CYCLING_ROAD);
    gMapHeader = previous;
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen Gold Whistle dismounts on Urban 0 deck but stays mounted in water below")  /* BRIDGE_LAYERS REGISTERED_WHISTLE */
{
    CheckUrbanGoldWhistle(31, 78, FALSE);
}

TEST("Kleen Gold Whistle dismounts on Urban 0 solid bridge with Cycling Road set")  /* BRIDGE_LAYERS REGISTERED_WHISTLE */
{
    CheckUrbanGoldWhistle(35, 86, TRUE);
}

TEST("Kleen Gold Whistle dismounts on Urban 0 shared span with Cycling Road set")  /* BRIDGE_LAYERS REGISTERED_WHISTLE */
{
    CheckUrbanGoldWhistle(31, 78, TRUE);
}

TEST("Kleen Gold Whistle dismounts at the lower end of the Urban 0 ramp with Cycling Road set")  /* BRIDGE_LAYERS REGISTERED_WHISTLE */
{
    CheckUrbanGoldWhistle(35, 91, TRUE);
}

TEST("Kleen Gold Whistle dismounts over the Urban 0 barrier with Cycling Road set")  /* BRIDGE_LAYERS REGISTERED_WHISTLE */
{
    CheckUrbanGoldWhistle(19, 38, TRUE);
}

// Kleen | Check individual 4bpp pixels across a shoreline. Use grass under
// a cliff corner and the rock trim from the two reported locations, but
// no map ID. A solid test frame makes even a one-pixel leak visible.
TEST("Kleen overworld reflections clip to water across dry corners, flips and camera wrap")
{
    static const u16 dry[] = {0x68, 0x69, 0x6A, 0x70, 0x72, 0xE1};
    u16 blocks[20 * 20] = {0};
    struct Sprite copy = {0};
    u32 i, x, y, tile = 0;
    u32 *source = (u32 *)OBJ_VRAM0;
    u32 queued[128];

    InitField();
    ResetFieldCamera();
    gBackupMapLayout = (struct BackupMapLayout){20, 20, blocks};
    gMapHeader.mapLayout = &sShore;
    gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->pos.y = 0;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg2 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg3 = AllocZeroed(0x800);
    gReservedSpriteTileCount = 16;
    CpuFastFill(0x11111111, source, sizeof(queued));
    CpuFastFill(0x77777777, queued, sizeof(queued));
    copy.centerToCornerVecX = copy.centerToCornerVecY = -16;
    copy.x = copy.y = 16;
    for (i = 0; i < 36; ++i)
    {
        const u32 *masked;
        s32 pan = (i % 5) - 2;
        bool32 flip = i & 1;
        u32 value = i == 0 ? 7 : 1;
        blocks[0] = blocks[21] = dry[i % ARRAY_COUNT(dry)];
        blocks[1] = blocks[20] = 0xA1;
        CurrentMapDrawMetatileAt(0, 0);
        CurrentMapDrawMetatileAt(0, 1);
        CurrentMapDrawMetatileAt(1, 0);
        CurrentMapDrawMetatileAt(1, 1);
        copy.oam.matrixNum = ST_OAM_VFLIP | (flip ? ST_OAM_HFLIP : 0);
        copy.oam.tileNum = 0;
        if (i == 0)
            RequestSpriteCopy((u8 *)queued, (u8 *)source, sizeof(queued));
        ClipFieldReflection(&copy, 256 + pan, 0);
        EXPECT(!copy.invisible);
        EXPECT_NE((u32)copy.oam.tileNum, tile);
        tile = copy.oam.tileNum;
        masked = source + tile * 8;
        for (y = 0; y < 32; ++y)
        {
            for (x = 0; x < 32; ++x)
            {
                s32 sx = (flip ? 31 - x : x) + pan;
                bool32 onDry = sx >= 0 && sx < 32 && ((sx < 16) == (y >= 16));
                u32 word = masked[32 * (y / 8) + (x & ~7) + y % 8];
                EXPECT_EQ((word >> (4 * (x % 8))) & 15, onDry ? 0 : value);
            }
        }
        EXPECT_EQ(source[0], 0x11111111);
        ClearSpriteCopyRequests();
        BuildOamBuffer();
    }
    BuildOamBuffer();
    CheckTiles(16, 32, FALSE);
    // Repainting the metatile must invalidate the old mask.
    blocks[0] = blocks[21] = 0xA1;
    CurrentMapDrawMetatileAt(0, 0);
    CurrentMapDrawMetatileAt(1, 1);
    copy.oam.tileNum = 0;
    ClipFieldReflection(&copy, 0, 0);
    EXPECT_EQ((u32)copy.oam.tileNum, 0);
    EXPECT(!copy.invisible);
    // No spare OBJ tiles. Only the copy can be dropped.
    blocks[0] = 0x68;
    CurrentMapDrawMetatileAt(0, 0);
    gReservedSpriteTileCount = 1023;
    ClipFieldReflection(&copy, 0, 0);
    EXPECT(copy.invisible);
    EXPECT_EQ(source[0], 0x11111111);
    ResetSpriteData();
    ResetFieldCamera();
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg2);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg3);
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

// Kleen | Reproduce the seated rider, then the open level transition at
// (24,49) on Water Front. Check the actual hardware order, not just flags.
TEST("Kleen overworld mounted rider stays seated in long grass and ahead of the uphill NPC")
{
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_WATER_FRONT0);
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    struct ObjectEvent *npc = SpawnMon(OBJ_EVENT_GFX_AQUA_MEMBER_F, 18);
    struct Sprite *rider = &gSprites[player->spriteId];
    struct Sprite *rear = &gSprites[npc->spriteId];
    struct Sprite *mount;
    u32 i, facing, elevation;

    ObjectEventSetGraphicsId(player, OBJ_EVENT_GFX_PLAYER_RIDING);
    gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_RIDING;
    Rogue_SetupRideObject(0, gPlayerAvatar.objectEventId, SPECIES_ARCEUS, FALSE);
    ResetFieldCamera();
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    for (i = 0; i < MAX_SPRITES; ++i)
        gSprites[i].invisible = i != player->spriteId;
    rider->x = 120;
    rider->y = 80;
    player->previousMetatileBehavior = player->currentMetatileBehavior = MB_LONG_GRASS;
    for (elevation = 3; elevation <= 4; ++elevation)
    {
        player->previousElevation = player->currentElevation = elevation;
        for (facing = DIR_SOUTH; facing <= DIR_EAST; ++facing)
        {
            ObjectEventTurn(player, facing);
            TestApplyOverworldLayers(player, rider);
            SetObjectSubpriorityByElevation(elevation, rider, 1);
            rider->x2 = rider->y2 = 0;
            Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
            EXPECT(Rogue_GetRideMonSprite(player) < MAX_SPRITES);
            mount = &gSprites[Rogue_GetRideMonSprite(player)];
            mount->invisible = FALSE;
            TestBuildOverworldOamBuffer();
            EXPECT_EQ((u32)gMain.oamBuffer[0].tileNum, facing == DIR_SOUTH ? mount->oam.tileNum : rider->oam.tileNum);
            // Kleen | Preserve the original Arceus saddle behind its
            // neck. A terrain correction must not lift or move the rider.
            if (facing == DIR_SOUTH)
            {
                EXPECT_EQ(mount->y2 - rider->y2, -5);
                EXPECT(rider->y2 == -12 || rider->y2 == -13);
            }
            EXPECT_EQ(FieldPriorityAt(rider, rider->y + rider->y2 + 5), elevation == 3 ? 2 : 1);
            EXPECT_EQ((u32)rider->subspriteTableNum, elevation + 1);
        }
    }

    gMapHeader.mapLayout = route;
    for (i = 0; i < 3; ++i)
        blocks[(7 + i) * 20 + 8] = route->map[(48 + i) * route->width + 24];
    EXPECT_EQ(MapGridGetElevationAt(8, 8), 0);
    npc->currentCoords.x = 8;
    npc->currentCoords.y = 7;
    npc->previousElevation = npc->currentElevation = 4;
    player->previousElevation = 3;
    player->currentElevation = 0;
    player->previousMetatileBehavior = player->currentMetatileBehavior = MB_MOUNTAIN_TOP;
    rear->x = 120;
    rear->y = 64;
    rear->invisible = FALSE;
    TestApplyOverworldLayers(npc, rear);
    TestApplyOverworldLayers(player, rider);
    SetObjectSubpriorityByElevation(4, rear, 1);
    SetObjectSubpriorityByElevation(3, rider, 1);
    ObjectEventTurn(player, DIR_NORTH);
    rider->x2 = rider->y2 = 0;
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    mount = &gSprites[Rogue_GetRideMonSprite(player)];
    TestBuildOverworldOamBuffer();
    EXPECT_EQ((u32)gMain.oamBuffer[0].tileNum, rider->oam.tileNum);
    EXPECT_EQ((u32)gMain.oamBuffer[1].tileNum, mount->oam.tileNum);
    EXPECT_EQ((u32)gMain.oamBuffer[2].tileNum, rear->oam.tileNum);
    // The old sort order passed while the NPC still drew at priority 1.
    EXPECT_EQ((u32)gMain.oamBuffer[2].priority, 2);
    EXPECT_EQ((u32)rear->oam.priority, 1);
    // A real cliff keeps its own elevation ordering.
    blocks[8 * 20 + 8] |= MAPGRID_COLLISION_MASK;
    TestBuildOverworldOamBuffer();
    EXPECT_EQ((u32)gMain.oamBuffer[0].tileNum, rear->oam.tileNum);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

// Kleen | The trainer at (24,48) must stay behind Arceus at both
// (23,49) and (24,49), including the frame when the destination changes.
// On the return trip the player inherits level 4 from the east.
TEST("Kleen overworld Water Front trainer stays behind the rider and the side of the mount")
{
    static const struct { u8 col, level, facing, x; } steps[] = {
        {7, 3, DIR_EAST, 104}, {8, 3, DIR_EAST, 108}, {8, 3, DIR_EAST, 120},
        {8, 3, DIR_NORTH, 120}, {8, 3, DIR_SOUTH, 120}, {8, 3, DIR_WEST, 120},
        {9, 4, DIR_WEST, 136}, {8, 4, DIR_WEST, 120}, {7, 3, DIR_WEST, 116},
    };
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_WATER_FRONT0);
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    struct ObjectEvent *npc = SpawnMon(OBJ_EVENT_GFX_MANIAC, 18);
    struct Sprite *rider = &gSprites[player->spriteId];
    struct Sprite *rear = &gSprites[npc->spriteId];
    u32 i, x, y, sub;

    ObjectEventSetGraphicsId(player, OBJ_EVENT_GFX_PLAYER_RIDING);
    gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_RIDING;
    Rogue_SetupRideObject(0, gPlayerAvatar.objectEventId, SPECIES_ARCEUS, FALSE);
    ResetFieldCamera();
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    for (i = 0; i < MAX_SPRITES; ++i)
        gSprites[i].invisible = i != player->spriteId && i != npc->spriteId;
    gMapHeader.mapLayout = route;
    for (y = 7; y <= 8; ++y)
        for (x = 7; x <= 9; ++x)
            blocks[y * 20 + x] = route->map[(y + 41) * route->width + x + 16];
    EXPECT(MapGridIsImpassableAt(7, 7));
    EXPECT_EQ(MapGridGetElevationAt(8, 8), 0);
    npc->currentCoords.x = 8;
    npc->currentCoords.y = 7;
    npc->previousElevation = npc->currentElevation = 4;
    rear->x = 120;
    rear->y = 64;
    TestApplyOverworldLayers(npc, rear);
    SetObjectSubpriorityByElevation(4, rear, 1);
    sub = rear->subpriority;
    player->previousMetatileBehavior = player->currentMetatileBehavior = MB_MOUNTAIN_TOP;
    rider->y = 80;
    for (i = 0; i < ARRAY_COUNT(steps); ++i)
    {
        struct Sprite *mount;
        u32 first = steps[i].facing == DIR_SOUTH;
        player->currentCoords.x = steps[i].col;
        player->previousElevation = steps[i].level;
        player->currentElevation = MapGridGetElevationAt(steps[i].col, 8);
        rider->x = steps[i].x;
        rider->x2 = rider->y2 = 0;
        ObjectEventTurn(player, steps[i].facing);
        TestApplyOverworldLayers(player, rider);
        SetObjectSubpriorityByElevation(steps[i].level, rider, 1);
        Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
        EXPECT(Rogue_GetRideMonSprite(player) < MAX_SPRITES);
        mount = &gSprites[Rogue_GetRideMonSprite(player)];
        mount->invisible = FALSE;
        TestBuildOverworldOamBuffer();
        EXPECT_EQ((u32)gMain.oamBuffer[first].tileNum, rider->oam.tileNum);
        EXPECT_EQ((u32)gMain.oamBuffer[first ^ 1].tileNum, mount->oam.tileNum);
        EXPECT_EQ((u32)gMain.oamBuffer[2].tileNum, rear->oam.tileNum);
        EXPECT_EQ((u32)gMain.oamBuffer[2].priority, steps[i].level == 3 ? 2 : 1);
        EXPECT_EQ((u32)rear->oam.priority, 1);
        EXPECT_EQ((u32)rear->subspriteMode, SUBSPRITES_ON);
        EXPECT_EQ(rear->subpriority, sub);
        EXPECT_EQ((u32)player->previousElevation, steps[i].level);
    }
    // A wall replacing the connecting tile blocks the diagonal correction.
    blocks[8 * 20 + 8] |= MAPGRID_COLLISION_MASK;
    TestBuildOverworldOamBuffer();
    EXPECT_EQ((u32)gMain.oamBuffer[0].tileNum, rear->oam.tileNum);
    EXPECT_EQ((u32)gMain.oamBuffer[0].priority, 1);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen overworld long grass still conceals small wild Pokemon at both elevations")
{
    struct ObjectEvent *mon;
    struct Sprite *s;
    u32 elevation;
    InitField();
    VarSet(VAR_FOLLOW_MON_1, SPECIES_PETILIL);
    mon = SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_1, 20);
    s = &gSprites[mon->spriteId];
    s->x = 120;
    s->y = 80;
    s->invisible = FALSE;
    gMapHeader.mapLayout = &sShore;
    ResetFieldCamera();
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    for (elevation = 3; elevation <= 4; ++elevation)
    {
        u32 priority = elevation == 3 ? 2 : 1;
        s->oam.matrixNum = elevation == 4 ? ST_OAM_HFLIP : 0;
        mon->previousElevation = elevation;
        mon->previousMetatileBehavior = mon->currentMetatileBehavior = MB_LONG_GRASS;
        TestApplyOverworldLayers(mon, s);
        TestBuildOverworldOamBuffer();
        // Kleen | Ordinary grass on the bank must never hide wild
        // Pokemon, but long grass deliberately hides the lower 16px.
        EXPECT_EQ(FieldPriorityAt(s, 79), priority);
        EXPECT_EQ(FieldPriorityAt(s, 80), 3);
        EXPECT_EQ(FieldPriorityAt(s, 95), 3);
        EXPECT_EQ((u32)s->subspriteTableNum, elevation + 1);
        mon->currentMetatileBehavior = MB_NORMAL;
        TestApplyOverworldLayers(mon, s);
        TestBuildOverworldOamBuffer();
        EXPECT_EQ(FieldPriorityAt(s, 88), priority);
    }
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
    gMapHeader.mapLayout = NULL;
}

// Kleen | The bank behind two wild Pokemon and the next step behind the
// rider use the same grass tile. All four quadrants must be behind OBJ.
TEST("Kleen overworld Water Front bank and corners leave actors visible")
{
    static const struct { u8 x, y; u16 id; } samples[] = {
        {14,44,0x26C}, {15,44,0x26C}, {19,45,0x26C}, {20,45,0x174},
        {23,47,0x26D}, {24,47,0x191},
    };
    static const u8 offsets[] = {0, 1, 32, 33};
    u16 blocks[20 * 20] = {0};
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_WATER_FRONT0);
    u16 saved = gMapHeader.mapLayoutId;
    u32 i, j;
    InitField();
    gBackupMapLayout = (struct BackupMapLayout){20, 20, blocks};
    gMapHeader.mapLayout = route;
    gMapHeader.mapLayoutId = LAYOUT_ROGUE_ROUTE_WATER_FRONT0;
    ResetFieldCamera();
    gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->pos.y = 0;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg2 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg3 = AllocZeroed(0x800);
    for (i = 0; i < ARRAY_COUNT(samples); ++i)
    {
        u32 id = samples[i].id;
        const u16 *tiles = id < NUM_METATILES_IN_PRIMARY
            ? route->primaryTileset->metatiles + id * NUM_TILES_PER_METATILE
            : route->secondaryTileset->metatiles + (id - NUM_METATILES_IN_PRIMARY) * NUM_TILES_PER_METATILE;
        u16 block = route->map[samples[i].y * route->width + samples[i].x];
        blocks[0] = METATILE_General_Grass_TreeUp;
        CurrentMapDrawMetatileAt(0, 0);
        EXPECT_NE(gOverworldTilemapBuffer_Bg1[0], 0);
        blocks[0] = block;
        EXPECT_EQ(MapGridGetMetatileIdAt(0, 0), id);
        CurrentMapDrawMetatileAt(0, 0);
        EXPECT_EQ(blocks[0], block);
        for (j = 0; j < ARRAY_COUNT(offsets); ++j)
        {
            EXPECT_EQ(gOverworldTilemapBuffer_Bg1[offsets[j]], 0);
            EXPECT_EQ(gOverworldTilemapBuffer_Bg2[offsets[j]], tiles[j + 4]);
            EXPECT_EQ(gOverworldTilemapBuffer_Bg3[offsets[j]], tiles[j]);
        }
    }
    blocks[0] = 0x426C;
    EXPECT_EQ(MapGridGetElevationAt(0, 0), 4);
    EXPECT_EQ(MapGridGetMetatileBehaviorAt(0, 0), MB_NORMAL);
    gMapHeader.mapLayoutId = LAYOUT_ROGUE_ROUTE_WATER_FRONT1;
    gMapHeader.mapLayout = GetMapLayout(gMapHeader.mapLayoutId);
    EXPECT_EQ(MapGridGetMetatileLayerTypeAt(0, 0), METATILE_LAYER_TYPE_NORMAL);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg2);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg3);
    gMapHeader.mapLayoutId = saved;
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
    ResetFieldCamera();
}

TEST("Kleen hub fast travel restores player layers after the arrival spin")  /* RIDER_OCCLUSION */
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    struct Sprite *sprite = &gSprites[player->spriteId];
    u32 tick;

    ResetTasks();
    EXPECT(AddCameraObject(player->spriteId) < MAX_SPRITES);
    EXPECT_EQ((u32)sprite->subspriteMode, SUBSPRITES_ON);
    SetSpinStartFacingDir(DIR_SOUTH);
    DoPlayerSpinEntrance();
    RunTasks();
    EXPECT(player->fixedPriority);
    EXPECT_EQ((u32)sprite->subspriteMode, SUBSPRITES_OFF);
    for (tick = 0; tick < 120 && IsPlayerSpinEntranceActive(); ++tick)
    {
        AnimateSprites();
        RunTasks();
    }
    EXPECT(!IsPlayerSpinEntranceActive());
    EXPECT(!player->fixedPriority);
    // The whistle changes the graphics in place. A disabled rider also
    // prevents the field renderer from sorting its mount against trees.
    ObjectEventSetGraphicsId(player, OBJ_EVENT_GFX_PLAYER_RIDING);
    EXPECT_EQ((u32)sprite->subspriteMode, SUBSPRITES_ON);
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen overworld Water Front tree edge keeps the ring in front at the trunk row")
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    struct Sprite *rider = &gSprites[player->spriteId], *mount;
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_WATER_FRONT0);
    s32 x, y, i;
    ObjectEventSetGraphicsId(player, OBJ_EVENT_GFX_PLAYER_RIDING);
    ObjectEventTurn(player, DIR_NORTH);
    gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_RIDING;
    player->previousElevation = player->currentElevation = 3;
    TestApplyOverworldLayers(player, rider);
    rider->x = 120;
    rider->y = 80;
    rider->subpriority = 100;
    Rogue_SetupRideObject(0, gPlayerAvatar.objectEventId, SPECIES_ARCEUS, FALSE);
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    EXPECT(Rogue_GetRideMonSprite(player) < MAX_SPRITES);
    mount = &gSprites[Rogue_GetRideMonSprite(player)];
    gMapHeader.mapLayout = route;
    ResetFieldCamera();
    SetCameraPanning(0, -40);
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->pos.y = 0;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg2 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg3 = AllocZeroed(0x800);
    // The pair is on (26,23), just west of the path above the stairs.
    for (y = 1; y <= 6; ++y)
        for (x = 5; x <= 9; ++x)
        {
            blocks[y * 20 + x] = route->map[(18 + y) * route->width + 19 + x];
            CurrentMapDrawMetatileAt(x, y);
        }
    for (i = -1; i <= 0; ++i)
    {
        rider->y2 = -15 + i;
        mount->y2 = -16 + i;
        TestBuildOverworldOamBuffer();
        EXPECT_EQ(FieldPriorityAtXY(mount, 110, 72 + i), 1);
        EXPECT_EQ(FieldPriorityAtXY(mount, 110, 81 + i), 1);
        EXPECT_EQ(FieldPriorityAt(rider, 61 + i), 1);
    }
    // Move the trunk one row south. The leaves now belong in front.
    blocks[6 * 20 + 6] = blocks[5 * 20 + 6];
    blocks[5 * 20 + 6] = blocks[4 * 20 + 6];
    CurrentMapDrawMetatileAt(6, 5);
    CurrentMapDrawMetatileAt(6, 6);
    TestBuildOverworldOamBuffer();
    EXPECT_EQ(FieldPriorityAtXY(mount, 110, 72), 2);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg2);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg3);
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
    SetCameraPanning(0, 0);
}

// Kleen | A first-fit run can start and end inside different bitmap
// bytes. Retiring the private frame must leave both neighbours intact.
TEST("Kleen overworld private tiles skip short gaps and keep the latest queued pose")
{
    u16 pose[17] ALIGNED(4);
    u16 *vram = (u16 *)OBJ_VRAM0;
    s16 start;
    u32 i;
    InitField();
    gReservedSpriteTileCount = 5;
    SpriteTileAllocBitmapOp(9, 1);
    SpriteTileAllocBitmapOp(26, 1);
    for (i = 0; i < ARRAY_COUNT(pose); ++i)
        pose[i] = 0x2100 + i;
    RequestSpriteCopy((u8 *)pose, (u8 *)vram, TILE_SIZE_4BPP);
    RequestSpriteCopy((u8 *)(pose + 1), (u8 *)vram, TILE_SIZE_4BPP);
    start = CopySpriteTilesForFrame(0, 1);
    EXPECT_EQ(start, 5);
    for (i = 0; i < 16; ++i)
        EXPECT_EQ(vram[start * 16 + i], pose[i + 1]);
    ClearSpriteCopyRequests();
    EXPECT_EQ(CopySpriteTilesForFrame(64, 16), 10);
    CheckTiles(6, 3, FALSE);
    CheckTiles(9, 18, TRUE);
    BuildOamBuffer();
    CheckTiles(10, 16, TRUE);
    BuildOamBuffer();
    CheckTiles(5, 4, FALSE);
    CheckTiles(9, 1, TRUE);
    CheckTiles(10, 16, FALSE);
    CheckTiles(26, 1, TRUE);
    ResetSpriteData();
}

static struct Sprite *SetupGrassMount(u16 *blocks)
{
    struct ObjectEvent *player = AtShore(blocks);
    struct Sprite *rider = &gSprites[player->spriteId], *mount;
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_WATER_FRONT0);
    u32 i;
    gMapHeader.mapLayout = route;
    LZ77UnCompVram(route->primaryTileset->tiles, (void *)BG_CHAR_ADDR(0));
    blocks[8 * 20 + 8] = 0x3000 | METATILE_General_LongGrass;
    ObjectEventSetGraphicsId(player, OBJ_EVENT_GFX_PLAYER_RIDING);
    ObjectEventTurn(player, DIR_WEST);
    gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_RIDING;
    player->previousElevation = player->currentElevation = 3;
    player->previousMetatileBehavior = player->currentMetatileBehavior = MB_LONG_GRASS;
    TestApplyOverworldLayers(player, rider);
    rider->x = 136;
    rider->y = 128;
    rider->subpriority = 100;
    Rogue_SetupRideObject(0, gPlayerAvatar.objectEventId, SPECIES_ARCEUS, FALSE);
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    EXPECT(Rogue_GetRideMonSprite(player) < MAX_SPRITES);
    mount = &gSprites[Rogue_GetRideMonSprite(player)];
    for (i = 0; i < MAX_SPRITES; ++i)
        gSprites[i].invisible = &gSprites[i] != rider && &gSprites[i] != mount;
    ResetFieldCamera();
    gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->pos.y = 0;
    gTotalCameraPixelOffsetX = gTotalCameraPixelOffsetY = 0;
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    ClearSpriteCopyRequests();
    mount->x2 = 0;
    mount->y2 = -16;
    return mount;
}

static void FinishGrassMount(u16 oldX, u16 oldY)
{
    gTotalCameraPixelOffsetX = oldX;
    gTotalCameraPixelOffsetY = oldY;
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

// Kleen | Sinnoh 209 (57, 13). Shinx raises its north-facing frame by
// one pixel. Art row 16 is above the grass, row 17 is between the blades.
TEST("Kleen overworld Shinx keeps its whole head at the upper edge of long grass")
{
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_SINNOH_209);
    u16 blocks[20 * 20] = {0};
    u16 oldX = gTotalCameraPixelOffsetX, oldY = gTotalCameraPixelOffsetY;
    u16 oldReserve = gReservedSpriteTileCount;
    struct ObjectEvent *mon;
    struct Sprite *s;
    u32 original, i, x, y;
    const u32 *tiles = (const u32 *)OBJ_VRAM0;
    const u32 *bg = (const u32 *)BG_CHAR_ADDR(0);
    const u16 *leaves = route->primaryTileset->metatiles + METATILE_General_LongGrass * NUM_TILES_PER_METATILE;
    InitField();
    FollowMon_SetGraphics(1, SPECIES_SHINX, FALSE);
    mon = SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_1, OBJ_EVENT_ID_FOLLOW_MON_FIRST + 1);
    s = &gSprites[mon->spriteId];
    gMapHeader.mapLayout = route;
    gBackupMapLayout = (struct BackupMapLayout){20, 20, blocks};
    for (y = 7; y <= 9; ++y)
        for (x = 6; x <= 10; ++x)
            blocks[y * 20 + x] = route->map[(y + 5) * route->width + x + 49];
    EXPECT_EQ(MapGridGetMetatileIdAt(8, 7), METATILE_General_Grass);
    EXPECT_EQ(MapGridGetMetatileIdAt(8, 8), METATILE_General_LongGrass);
    ResetFieldCamera();
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg2 = Alloc(0x800);
    // Exercise the sprite fallback for mixed terrain, then a straight
    // grass edge with no opaque BG2 pixels on the row above the tips.
    CpuFastFill(0x20022002, gOverworldTilemapBuffer_Bg2, 0x800);
    gTotalCameraPixelOffsetX = gTotalCameraPixelOffsetY = 0;
    gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->pos.y = 0;
    LZ77UnCompVram(route->primaryTileset->tiles, (void *)BG_CHAR_ADDR(0));
    mon->currentCoords.x = mon->previousCoords.x = 8;
    mon->currentCoords.y = mon->previousCoords.y = 8;
    mon->previousMetatileBehavior = mon->currentMetatileBehavior = MB_LONG_GRASS;
    s->x = 136;
    s->y = 128;
    s->invisible = FALSE;
    original = s->oam.tileNum;
    ClearSpriteCopyRequests();
    RequestSpriteCopy(s->images[1].data, (u8 *)OBJ_VRAM0 + original * 32, 512);
    for (i = 0; i < 80; ++i)
    {
        u32 copy, visible = 0;
        bool32 flip = i & 1;
        // CameraMove advances the map by a whole cell at the start of
        // a step. Only the pixel offsets count down during the scroll.
        s32 step = i & 15;
        s32 dx = i / 16 == 1 ? step : i / 16 == 2 ? -step : 0;
        s32 dy = i / 16 == 3 ? step : i / 16 == 4 ? -step : 0;
        gFieldCamera.x = dx;
        gFieldCamera.y = dy;
        gSaveBlockWorldPtr->pos.x = (dx > 0) - (dx < 0);
        gSaveBlockWorldPtr->pos.y = (dy > 0) - (dy < 0);
        gTotalCameraPixelOffsetX = gSpriteCoordOffsetX = -dx;
        gTotalCameraPixelOffsetY = gSpriteCoordOffsetY = -dy;
        s->oam.matrixNum = flip ? ST_OAM_HFLIP : 0;
        s->x2 = i && i < 16 ? step - 8 : 0;
        s->y2 = -1;
        mon->previousElevation = (i & 2) ? 4 : 3;
        TestApplyOverworldLayers(mon, s);
        TestBuildOverworldOamBuffer();
        copy = gMain.oamBuffer[0].tileNum;
        EXPECT_NE(copy, original);
        EXPECT_EQ((u32)gMain.oamBuffer[0].y, 111 + gSpriteCoordOffsetY);
        EXPECT_EQ((u32)gMain.oamBuffer[0].priority, (i & 2) ? 1 : 2);
        EXPECT_EQ((u32)s->oam.tileNum, original);
        EXPECT_EQ((u32)s->subspriteTableNum, mon->previousElevation + 1);
        EXPECT_EQ(s->y2, -1);
        ProcessSpriteCopyRequests();
        for (y = 16; y < 32; ++y)
        {
            for (x = 0; x < 32; ++x)
            {
                u32 sx = flip ? 31 - x : x;
                u32 offset = (y >> 3) * 32 + (sx & ~7) + (y & 7);
                u32 shift = (sx & 7) * 4;
                u32 pixel = (tiles[original * 8 + offset] >> shift) & 15;
                if (y == 16)
                    visible += pixel != 0;
                else
                {
                    u32 gx = (s->x + s->x2 - 16 + x) & 15, gy = y - 17;
                    u16 entry = leaves[(gy / 8) * 2 + gx / 8];
                    if ((bg[(entry & 1023) * 8 + (gy & 7)] >> (4 * (gx & 7))) & 15)
                        pixel = 0;
                }
                EXPECT_EQ((tiles[copy * 8 + offset] >> shift) & 15, pixel);
            }
        }
        EXPECT_EQ(visible, 15);
    }
    // A neutral pose and the interior keep the hardware grass split.
    gFieldCamera.x = gFieldCamera.y = 0;
    gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->pos.y = 0;
    gTotalCameraPixelOffsetX = gTotalCameraPixelOffsetY = 0;
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    s->x2 = s->y2 = 0;
    TestBuildOverworldOamBuffer();
    EXPECT_EQ(FieldPriorityAt(s, 128), 3);
    s->y2 = -1;
    blocks[7 * 20 + 8] = blocks[8 * 20 + 8];
    TestBuildOverworldOamBuffer();
    EXPECT_EQ(FieldPriorityAt(s, 127), 3);
    // Without temporary tile space, keep a continuous, grounded sprite.
    blocks[7 * 20 + 8] = METATILE_General_Grass;
    gReservedSpriteTileCount = 1024;
    TestBuildOverworldOamBuffer();
    EXPECT_EQ((u32)gMain.oamBuffer[0].y, 112);
    EXPECT_EQ((u32)gMain.oamBuffer[0].tileNum, original);
    EXPECT_EQ(s->y2, -1);
    CpuFastFill(0, gOverworldTilemapBuffer_Bg2, 0x800);
    TestBuildOverworldOamBuffer();
    EXPECT_EQ((u32)gMain.oamBuffer[0].y, 111);
    EXPECT_EQ((u32)gMain.oamBuffer[0].tileNum, original);
    EXPECT_EQ(FieldPriorityAt(s, 127), 3);
    gReservedSpriteTileCount = oldReserve;
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg2);
    FinishGrassMount(oldX, oldY);
}

// Kleen | Check the actual masked pose against individual field pixels.
// A one-pixel step can make a blade straddle two OBJ tiles or either edge.
TEST("Kleen overworld dense grass stays within half a frame and matches each step in both directions")
{
    u16 blocks[20 * 20] = {0};
    u16 oldX = gTotalCameraPixelOffsetX, oldY = gTotalCameraPixelOffsetY;
    struct Sprite *mount = SetupGrassMount(blocks);
    const u16 *leaves = gMapHeader.mapLayout->primaryTileset->metatiles
                      + METATILE_General_LongGrass * NUM_TILES_PER_METATILE;
    const u32 *bg = (const u32 *)BG_CHAR_ADDR(0);
    u32 *tiles = (u32 *)OBJ_VRAM0;
    u32 original = mount->oam.tileNum;
    u32 i, x, y;
    s32 slowest = 0;

    for (i = 5; i <= 11; ++i)
        blocks[8 * 20 + i] = 0x3000 | METATILE_General_LongGrass;
    CpuFastFill(0x11111111, tiles + original * 8, 2048);
    for (i = 0; i < 32; ++i)
    {
        struct Benchmark draw;
        const u32 *copy;
        bool32 flip = i >= 16;
        mount->oam.matrixNum = flip ? ST_OAM_HFLIP : 0;
        mount->x2 = (s32)(i & 15) - 8;
        mount->y2 = -16 + (s32)(i & 7);
        BENCHMARK(&draw)
        {
            TestBuildOverworldOamBuffer();
        }
        slowest = max(slowest, draw.ticks);
        EXPECT_NE((u32)gMain.oamBuffer[1].tileNum, original);
        EXPECT_EQ((u32)mount->oam.tileNum, original);
        copy = tiles + gMain.oamBuffer[1].tileNum * 8;
        for (y = 0; y < 16; ++y)
        {
            u32 sy = 48 + y - (i & 7);
            for (x = 0; x < 64; ++x)
            {
                u32 gx = (mount->x + mount->x2 - 32 + x) & 15;
                u16 entry = leaves[(y / 8) * 2 + gx / 8];
                u32 tx = (entry & 0x400) ? 7 - (gx & 7) : gx & 7;
                u32 ty = (entry & 0x800) ? 7 - (y & 7) : y & 7;
                u32 blade = (bg[(entry & 0x3FF) * 8 + ty] >> (4 * tx)) & 15;
                u32 sx = flip ? 63 - x : x;
                u32 word = copy[(sy / 8) * 64 + (sx & ~7) + (sy & 7)];
                EXPECT_EQ((word >> (4 * (sx & 7))) & 15, !blade);
            }
        }
    }
    // Timer 3 counts one tick per 64 CPU cycles. Leave half the display
    // frame for movement, scripts and sound in this two-actor scene.
    MgbaPrintf_("Dense grass, slowest draw %d ticks", slowest);
    EXPECT_GT(slowest, 0);
    EXPECT_LT(slowest, 280896 / 64 / 2);
    FinishGrassMount(oldX, oldY);
}

TEST("Kleen overworld mounted grass covers only feet over blades and releases temporary tiles")
{
    u16 blocks[20 * 20] = {0};
    u16 oldX = gTotalCameraPixelOffsetX, oldY = gTotalCameraPixelOffsetY;
    struct Sprite *mount = SetupGrassMount(blocks);
    struct ObjectEvent *player = &gObjectEvents[gPlayerAvatar.objectEventId];
    struct Sprite *rider = &gSprites[player->spriteId];
    const struct MapLayout *route = gMapHeader.mapLayout;
    u32 i, flip, original, copies[2], x;
    u32 *tiles = (u32 *)OBJ_VRAM0;
    u16 oldReserve = gReservedSpriteTileCount;

    original = mount->oam.tileNum;
    CpuFastFill(0x11111111, tiles + original * 8, 2048);
    for (flip = 0; flip < 2; ++flip)
    {
        const u32 *copy;
        mount->oam.matrixNum = flip ? ST_OAM_HFLIP : 0;
        TestBuildOverworldOamBuffer();
        copies[flip] = gMain.oamBuffer[1].tileNum;
        EXPECT_NE(copies[flip], original);
        EXPECT_EQ((u32)mount->oam.tileNum, original);
        copy = tiles + copies[flip] * 8;
        for (x = 0; x < 64; ++x)
        {
            u32 sx = flip ? 63 - x : x;
            u32 pixel = (copy[7 * 64 + (sx & ~7) + 7] >> (4 * (sx & 7))) & 15;
            EXPECT_EQ(pixel, x < 24 || x >= 40);
            // The very top row has a gap at x=0 followed by two blades.
            if (x == 24 || x == 25)
                EXPECT_EQ((copy[6 * 64 + (sx & ~7)] >> (4 * (sx & 7))) & 15, x == 24);
            EXPECT_EQ(copy[5 * 64 + (sx & ~7) + 7], 0x11111111);
        }
        EXPECT_EQ(tiles[original * 8 + 7 * 64 + 31], 0x11111111);
    }
    EXPECT_NE(copies[0], copies[1]);
    // Repeat the same turn after entering from the long and short sides.
    // Upper grass covers the body, normal grass only the lowest few pixels.
    for (i = 0; i < 4; ++i)
    {
        const u32 *copy;
        bool32 tall = i >= 2;
        blocks[8 * 20 + 8] = route->map[tall ? 74 * route->width + 11 : 58 * route->width + 16];
        player->previousMetatileBehavior = i & 1 ? MB_TALL_GRASS : MB_LONG_GRASS;
        player->currentMetatileBehavior = MapGridGetMetatileBehaviorAt(8, 8);
        mount->oam.matrixNum = 0;
        TestBuildOverworldOamBuffer();
        copy = tiles + gMain.oamBuffer[1].tileNum * 8;
        EXPECT_EQ(copy[6 * 64 + 24 + 3], tall ? 0 : 0x11111111);
        // One gap at the left of the ninth row leaves its pixel intact.
        EXPECT_EQ(copy[7 * 64 + 24 + 1], tall ? 1 : 0x11111111);
        EXPECT_NE(copy[7 * 64 + 24 + 4], 0x11111111);
        EXPECT_EQ(copy[7 * 64 + 16 + 4], 0x11111111);
    }
    // One step south is the decorative fringe. Keep both actors whole,
    // including the hoof extending over the short grass to the left.
    blocks[8 * 20 + 8] = route->map[75 * route->width + 11];
    blocks[8 * 20 + 7] = route->map[75 * route->width + 10];
    player->currentMetatileBehavior = MB_LONG_GRASS_SOUTH_EDGE;
    player->previousMetatileBehavior = MB_LONG_GRASS;
    TestBuildOverworldOamBuffer();
    EXPECT_EQ((u32)gMain.oamBuffer[1].tileNum, original);
    EXPECT_EQ((u32)gMain.oamBuffer[0].tileNum, (u32)rider->oam.tileNum);
    blocks[8 * 20 + 7] = 0x3001;
    blocks[8 * 20 + 8] = 0x3000 | METATILE_General_LongGrass;
    player->currentMetatileBehavior = MB_LONG_GRASS;
    gReservedSpriteTileCount = 1023;
    TestBuildOverworldOamBuffer();
    EXPECT_EQ((u32)gMain.oamBuffer[1].tileNum, original);
    gReservedSpriteTileCount = oldReserve;
    blocks[8 * 20 + 8] = 0x3001;
    TestBuildOverworldOamBuffer();
    EXPECT_EQ((u32)gMain.oamBuffer[1].tileNum, original);
    CheckTiles(copies[0], 64, FALSE);
    CheckTiles(copies[1], 64, FALSE);
    FinishGrassMount(oldX, oldY);
}

// Kleen | Use real Water Front tiles, including the bases beside the pond.
// Exercise the same Select tasks used in the field for both whistles.
static void CheckGrassWhistle(u16 item)
{
    static const struct { u8 x, y, behavior; } cells[] = {
        {11, 74, MB_LONG_GRASS}, {11, 75, MB_LONG_GRASS_SOUTH_EDGE}, {16, 58, MB_TALL_GRASS}
    };
    u16 blocks[20 * 20] = {0};
    struct MapHeader old = gMapHeader;
    struct ObjectEvent *player = AtShore(blocks);
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_WATER_FRONT0);
    u32 i, tick, toggle;
    gMapHeader.mapLayout = route;
    ResetTasks();
    FlagClear(FLAG_SYS_CYCLING_ROAD);
    FlagClear(FLAG_SYS_SHOW_POKE_FOLLOWER);
    ZeroPlayerPartyMons();
    CreateMon(&gPlayerParty[0], SPECIES_ARCEUS, 50, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    CalculatePlayerPartyCount();
    VarSet(VAR_ROGUE_REGISTERED_RIDE_MON, SPECIES_RESHIRAM);
    memset(gSaveBlockWorldPtr->registeredItems, 0, sizeof(gSaveBlockWorldPtr->registeredItems));
    gSaveBlockWorldPtr->registeredItems[0] = item;
    for (i = 0; i < ARRAY_COUNT(cells); ++i)
    {
        blocks[8 * 20 + 8] = route->map[cells[i].y * route->width + cells[i].x];
        player->previousMetatileBehavior = player->currentMetatileBehavior = MapGridGetMetatileBehaviorAt(8, 8);
        EXPECT_EQ((u32)player->currentMetatileBehavior, cells[i].behavior);
        if (cells[i].behavior == MB_LONG_GRASS)
            EXPECT(IsBikingDisallowedByPlayer());
        for (toggle = 0; toggle < 2; ++toggle)
        {
            EXPECT(UseRegisteredKeyItemOnField());
            EXPECT_EQ(gSpecialVar_ItemId, item);
            EXPECT(FuncIsActiveTask(ItemUseOutOfBattle_RideMon));
            for (tick = 0; tick < 10; ++tick)
                RunTasks();
            EXPECT(!ArePlayerFieldControlsLocked());
            EXPECT_EQ(!!Rogue_IsRideActive(), toggle == 0);
            if (toggle == 0)
                EXPECT_EQ(Rogue_GetPlayerRideMonStatePtr()->desiredRideSpecies,
                          item == ITEM_GOLD_RIDING_WHISTLE ? SPECIES_RESHIRAM : SPECIES_ARCEUS);
            EXPECT_EQ(player->currentCoords.x, 8);
            EXPECT_EQ(player->currentCoords.y, 8);
        }
    }
    gMapHeader = old;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen overworld Basic Whistle mounts and dismounts in grass and on the fringe")
{
    CheckGrassWhistle(ITEM_BASIC_RIDING_WHISTLE);
}

TEST("Kleen overworld Gold Whistle mounts and dismounts in grass and on the fringe")
{
    CheckGrassWhistle(ITEM_GOLD_RIDING_WHISTLE);
}

TEST("Kleen overworld grass gaps expose an actor or a second row of leaves")
{
    u16 blocks[20 * 20] = {0};
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_WATER_FRONT0);
    u32 i, j;
    InitField();
    gMapHeader.mapLayout = route;
    gBackupMapLayout = (struct BackupMapLayout){20, 20, blocks};
    ResetFieldCamera();
    gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->pos.y = 0;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg2 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg3 = AllocZeroed(0x800);
    // Use actual ROM data. The camera, NPC feet and mount mask see the
    // same transparent colour index on both halves of a 16px grass tile.
    LZ77UnCompVram(route->primaryTileset->tiles, (void *)BG_CHAR_ADDR(0));
    blocks[0] = route->map[73 * route->width + 11];
    blocks[20] = route->map[74 * route->width + 11];
    CurrentMapDrawMetatileAt(0, 1);
    EXPECT_EQ(gOverworldTilemapBuffer_Bg1[64], 0);
    EXPECT_EQ(gOverworldTilemapBuffer_Bg2[64], 0x2012);
    EXPECT_EQ(gOverworldTilemapBuffer_Bg3[64], 0x2422);
    EXPECT_EQ(gOverworldTilemapBuffer_Bg3[65], 0x2023);
    for (i = 0; i < 16; ++i)
    {
        u16 front = gOverworldTilemapBuffer_Bg2[64 + i / 8];
        u16 back = gOverworldTilemapBuffer_Bg3[64 + i / 8];
        u32 a = ((u32 *)BG_CHAR_ADDR(0))[(front & 1023) * 8 + (i & 7)];
        u32 b = ((u32 *)BG_CHAR_ADDR(0))[(back & 1023) * 8 + (i & 7)];
        for (j = 0; j < 8; ++j)
            if (!((a >> (j * 4)) & 15))
                EXPECT((b >> ((back & 0x400) ? 28 - j * 4 : j * 4)) & 15);
    }
    EXPECT_EQ(((u32 *)BG_CHAR_ADDR(0))[0x12 * 8] & 15, 0);
    EXPECT_EQ((((u32 *)BG_CHAR_ADDR(0))[0x12 * 8] >> 4) & 15, 3);
    blocks[0] = METATILE_General_Grass;
    CurrentMapDrawMetatileAt(0, 1);
    EXPECT_EQ(gOverworldTilemapBuffer_Bg3[64], 0x2002);
    // Kleen | The bare floor above the tips must not cover an OBJ
    // on priority 3. Repainting it away from a patch restores BG2.
    CurrentMapDrawMetatileAt(0, 0);
    EXPECT_EQ(gOverworldTilemapBuffer_Bg2[32], 0);
    EXPECT_EQ(gOverworldTilemapBuffer_Bg2[33], 0);
    EXPECT_EQ(gOverworldTilemapBuffer_Bg3[32], 0x2003);
    EXPECT_EQ(gOverworldTilemapBuffer_Bg3[33], 0x2002);
    blocks[20] = METATILE_General_Grass;
    CurrentMapDrawMetatileAt(0, 0);
    EXPECT_EQ(gOverworldTilemapBuffer_Bg2[32], 0x2003);
    EXPECT_EQ(gOverworldTilemapBuffer_Bg2[33], 0x2002);
    blocks[20] = route->map[75 * route->width + 11];
    CurrentMapDrawMetatileAt(0, 1);
    EXPECT_EQ(gOverworldTilemapBuffer_Bg2[64], 0x230A);
    EXPECT_EQ(gOverworldTilemapBuffer_Bg1[64], 0);
    blocks[20] = METATILE_General_TallGrass_TreeUp;
    CurrentMapDrawMetatileAt(0, 1);
    EXPECT_EQ(gOverworldTilemapBuffer_Bg1[64], 0x2006);
    EXPECT_EQ(gOverworldTilemapBuffer_Bg2[64], 0x2010);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg2);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg3);
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

// Kleen | Inspect the emitted parts, including the rider's grass subsprites.
// A priority change to the parent alone can still leave the cap behind BG1.
TEST("Kleen flight keeps Arceus and rider above trees, trainers and Urban 0 crossings")
{
    static const struct {u16 layout; u8 x, y, elevation;} samples[] = {
        {LAYOUT_ROGUE_ROUTE_WATER_FRONT1, 24, 2, 3}, // Tree line above the path.
        {LAYOUT_ROGUE_ROUTE_WATER_FRONT1, 9, 30, 3}, // Between the two pools.
        {LAYOUT_ROGUE_ROUTE_JOHTO_MOUNTAIN0, 9, 15, 1},
        {LAYOUT_ROGUE_ROUTE_SINNOH_210, 20, 16, 3},
        {LAYOUT_ROGUE_ROUTE_MOUNTAIN3, 29, 5, 3},
        {LAYOUT_ROGUE_ROUTE_MOUNTAIN3, 75, 3, 3},
        {LAYOUT_ROGUE_ROUTE_MOUNTAIN1, 20, 21, 1},
        {LAYOUT_ROGUE_ROUTE_MOUNTAIN1, 33, 19, 3},
        {LAYOUT_ROGUE_ROUTE_WATER_FRONT0, 12, 46, 3},
        {LAYOUT_ROGUE_ROUTE_WATER_FRONT0, 24, 49, 3},
        {LAYOUT_ROGUE_ROUTE_URBAN0, 31, 79, 1},
        {LAYOUT_ROGUE_ROUTE_URBAN0, 31, 78, 1},
        {LAYOUT_ROGUE_ROUTE_URBAN0, 31, 78, 4},
        {LAYOUT_ROGUE_ROUTE_URBAN0, 18, 40, 3},
        {LAYOUT_ROGUE_ROUTE_URBAN0, 26, 31, 1},
    };
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    struct ObjectEvent *npc = SpawnMon(OBJ_EVENT_GFX_MANIAC, 18);
    struct Sprite *rider = &gSprites[player->spriteId], *rear = &gSprites[npc->spriteId];
    struct RogueRideMonState *ride = Rogue_GetPlayerRideMonStatePtr();
    s32 i, x, y, step, facing;
    ObjectEventSetGraphicsId(player, OBJ_EVENT_GFX_PLAYER_RIDING);
    gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_RIDING;
    Rogue_SetupRideObject(0, gPlayerAvatar.objectEventId, SPECIES_ARCEUS, TRUE);
    ResetFieldCamera();
    SetCameraPanning(0, -40);
    gTotalCameraPixelOffsetX = gTotalCameraPixelOffsetY = 0;
    gSaveBlockWorldPtr->pos.x = 1;
    gSaveBlockWorldPtr->pos.y = 3;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg2 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg3 = AllocZeroed(0x800);
    rear->x = 120;
    rear->y = 64;
    npc->previousElevation = npc->currentElevation = 4;
    TestApplyOverworldLayers(npc, rear);
    SetObjectSubpriorityByElevation(4, rear, 1);
    for (i = 0; i < ARRAY_COUNT(samples); ++i)
    {
        const struct MapLayout *route = GetMapLayout(samples[i].layout);
        gMapHeader.mapLayoutId = samples[i].layout;
        gMapHeader.mapLayout = route;
        for (y = max(-3, -(s32)samples[i].y); y <= 2; ++y)
            for (x = -3; x <= 3; ++x)
            {
                blocks[(8 + y) * 20 + 8 + x] = route->map[(samples[i].y + y) * route->width + samples[i].x + x];
                CurrentMapDrawMetatileAt(8 + x, 8 + y);
            }
        player->previousMetatileBehavior = player->currentMetatileBehavior = MapGridGetMetatileBehaviorAt(8, 8);
        player->previousElevation = player->currentElevation = samples[i].elevation;
        TestApplyOverworldLayers(player, rider);
        for (facing = DIR_SOUTH; facing <= DIR_EAST; ++facing)
        {
            ObjectEventTurn(player, facing);
            for (step = 0; step <= 16; ++step)
            {
                struct Sprite *mount;
                u32 sub, table = rider->subspriteTableNum, mode = rider->subspriteMode;
                u32 priority = rider->oam.priority;
                ride->flyingState = step != 16;
                ride->flyingHeight = step == 0 ? 0 : step == 16 ? 1 : 12;
                rider->x = 120;
                rider->y = 96 - step;
                rider->x2 = rider->y2 = 0;
                SetObjectSubpriorityByElevation(player->previousElevation, rider, 1);
                sub = rider->subpriority;
                Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
                EXPECT(Rogue_GetRideMonSprite(player) < MAX_SPRITES);
                mount = &gSprites[Rogue_GetRideMonSprite(player)];
                rider->invisible = mount->invisible = rear->invisible = FALSE;
                gOamLimit = step == 8 ? 2 : 64;
                TestBuildOverworldOamBuffer();
                EXPECT_EQ((u32)gMain.oamBuffer[0].tileNum, facing == DIR_SOUTH ? mount->oam.tileNum : rider->oam.tileNum);
                EXPECT_EQ((u32)gMain.oamBuffer[1].tileNum, facing == DIR_SOUTH ? rider->oam.tileNum : mount->oam.tileNum);
                EXPECT_EQ(FieldPriorityAt(rider, rider->oam.y), 1);
                EXPECT_EQ(FieldPriorityAt(rider, rider->oam.y - 2 * rider->centerToCornerVecY - 1), 1);
                EXPECT_EQ(FieldPriorityAt(mount, mount->oam.y), 1);
                EXPECT_EQ(FieldPriorityAt(mount, mount->oam.y - 2 * mount->centerToCornerVecY - 1), 1);
                EXPECT_EQ((u32)rider->oam.priority, priority);
                EXPECT_EQ((u32)mount->oam.priority, priority);
                EXPECT_EQ(rider->subpriority, sub);
                EXPECT_EQ((u32)rider->subspriteTableNum, table);
                EXPECT_EQ((u32)rider->subspriteMode, mode);
            }
        }
    }
    // Same tile, but after touchdown we must swim beneath the northern span.
    ride->flyingHeight = 0;
    rider->x2 = rider->y2 = 0;
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    CheckCanopyPriority(rider, &gSprites[Rogue_GetRideMonSprite(player)], 2);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg2);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg3);
    SetCameraPanning(0, 0);
    gMapHeader.mapLayoutId = 0;
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

static struct ObjectEvent *SetupFlightWater(u16 *blocks, u16 tile)
{
    struct ObjectEvent *player = AtShore(blocks);
    struct Sprite *rider = &gSprites[player->spriteId];
    ResetFieldCamera();
    gTotalCameraPixelOffsetX = gTotalCameraPixelOffsetY = 0;
    gSaveBlockWorldPtr->pos.x = 1;
    gSaveBlockWorldPtr->pos.y = 3;
    blocks[8 * 20 + 8] = blocks[8 * 20 + 9] = tile;
    blocks[8 * 20 + 10] = blocks[9 * 20 + 8] = 0x3001;
    FieldEffectActiveListClear();
    ObjectEventSetGraphicsId(player, OBJ_EVENT_GFX_PLAYER_RIDING);
    FlagSet(FLAG_SYS_RIDING_FLY);
    FlagSet(FLAG_SYS_RIDING_FLY_INFINITE_CHARGES);
    VarSet(VAR_ROGUE_REMAINING_FLIGHT_CHARGES, Rogue_GetMaxFlightCharges());
    MountReshiram();
    rider->callback(rider);
    return player;
}

static void FastStep(struct ObjectEvent *actor, u8 direction)
{
    u32 frame;
    EXPECT(!ObjectEventSetHeldMovement(actor, GetWalkFasterMovementAction(direction)));
    for (frame = 0; frame < 8 && !actor->heldMovementFinished; ++frame)
        AnimateSprites();
    EXPECT(actor->heldMovementFinished);
    ObjectEventClearHeldMovement(actor);
}

TEST("Kleen flight suppresses puddle splashes, ripples and moving water up to touchdown")
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = SetupFlightWater(blocks, 0x313B);
    struct Sprite *rider = &gSprites[player->spriteId];
    u32 i;
    EXPECT(player->inShallowFlowingWater);
    EXPECT(FieldEffectActiveListContains(FLDEFF_FEET_IN_FLOWING_WATER));
    MovePlayerOnRideMon(DIR_NONE, R_BUTTON, R_BUTTON);
    AnimateSprites();
    EXPECT(!player->inShallowFlowingWater);
    EXPECT(!FieldEffectActiveListContains(FLDEFF_FEET_IN_FLOWING_WATER));
    for (i = 0; i < 12; ++i)
        MovePlayerOnRideMon(DIR_NONE, 0, 0);
    EXPECT(player->hasShadow && player->hideReflection);
    // The Fortree pool immediately north of the reported shadow.
    gMapHeader.mapLayoutId = LAYOUT_ROGUE_ROUTE_WATER_FRONT1;
    gMapHeader.mapLayout = GetMapLayout(gMapHeader.mapLayoutId);
    blocks[8 * 20 + 8] = gMapHeader.mapLayout->map[29 * gMapHeader.mapLayout->width + 9];
    blocks[8 * 20 + 9] = gMapHeader.mapLayout->map[29 * gMapHeader.mapLayout->width + 10];
    FastStep(player, DIR_EAST);
    EXPECT_EQ(player->currentMetatileBehavior, MB_PUDDLE);
    EXPECT(!FieldEffectActiveListContains(FLDEFF_SPLASH));
    EXPECT(!FieldEffectActiveListContains(FLDEFF_RIPPLE));
    MovePlayerOnRideMon(DIR_NONE, R_BUTTON, R_BUTTON);
    for (i = 0; i < 11; ++i)
        MovePlayerOnRideMon(DIR_NONE, 0, 0);
    EXPECT(Rogue_IsRideMonFlying());
    player->triggerGroundEffectsOnStop = TRUE;
    rider->callback(rider);
    EXPECT(!FieldEffectActiveListContains(FLDEFF_SPLASH));
    EXPECT(!FieldEffectActiveListContains(FLDEFF_RIPPLE));
    blocks[8 * 20 + 9] = 0x313B;
    MovePlayerOnRideMon(DIR_NONE, 0, 0);
    rider->callback(rider);
    EXPECT(!Rogue_IsRideMonFlying());
    EXPECT(!player->hasShadow && !player->hideReflection);
    EXPECT(player->inShallowFlowingWater);
    EXPECT(FieldEffectActiveListContains(FLDEFF_FEET_IN_FLOWING_WATER));
    gMapHeader.mapLayoutId = 0;
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen flight fast grounded mount leaves both splashes on their own puddle tiles")
{
    u16 blocks[20 * 20] = {0};
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_WATER_FRONT1);
    struct ObjectEvent *player = SetupFlightWater(blocks, 0x3001);
    u32 i, mask = 0, frame;
    gMapHeader.mapLayoutId = LAYOUT_ROGUE_ROUTE_WATER_FRONT1;
    gMapHeader.mapLayout = route;
    for (i = 0; i < 3; ++i)
        blocks[8 * 20 + 8 + i] = route->map[29 * route->width + 9 + i];
    FastStep(player, DIR_EAST);
    EXPECT(FieldEffectActiveListContains(FLDEFF_SPLASH));
    FastStep(player, DIR_EAST);
    EXPECT_EQ(player->currentMetatileBehavior, MB_PUDDLE);
    EXPECT_EQ(MapGridGetMetatileLayerTypeAt(10, 8), METATILE_LAYER_TYPE_NORMAL);
    gSpriteCoordOffsetX = -11;
    gSpriteCoordOffsetY = 3;
    BuildOamBuffer();
    for (i = 0; i < MAX_SPRITES; ++i)
    {
        struct Sprite *s = &gSprites[i];
        if (!s->inUse || s->callback != UpdateSplashFieldEffect)
            continue;
        EXPECT(s->coordOffsetEnabled);
        EXPECT_EQ((u32)s->oam.x, s->x + s->centerToCornerVecX - 11);
        EXPECT_EQ((u32)s->oam.y, s->y + s->centerToCornerVecY + 3);
        EXPECT_EQ(s->y + s->y2, 92);
        EXPECT(s->x == 120 || s->x == 136);
        mask |= s->x == 120 ? 1 : 2;
    }
    EXPECT_EQ(mask, 3);
    for (frame = 0; frame < 16; ++frame)
        AnimateSprites();
    EXPECT(!FieldEffectActiveListContains(FLDEFF_SPLASH));
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    gMapHeader.mapLayoutId = 0;
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen flight Water Front 1 grass path stays dry and the adjacent puddle still splashes")
{
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_WATER_FRONT1);
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = SetupFlightWater(blocks, 0x3001);
    struct Sprite *rider = &gSprites[player->spriteId];
    u32 i, splashes = 0;
    gMapHeader.mapLayoutId = LAYOUT_ROGUE_ROUTE_WATER_FRONT1;
    gMapHeader.mapLayout = route;
    // The screen shows (9,30) between (9,29) and (9,31). All three
    // report MB_PUDDLE. Only the two blue pools should react to feet.
    for (i = 0; i < 3; ++i)
        blocks[(8 + i) * 20 + 8] = route->map[(29 + i) * route->width + 9];
    FastStep(player, DIR_SOUTH);
    EXPECT_EQ(player->currentMetatileBehavior, MB_PUDDLE);
    EXPECT(!FieldEffectActiveListContains(FLDEFF_SPLASH));
    EXPECT(!FieldEffectActiveListContains(FLDEFF_RIPPLE));
    player->landingJump = player->triggerGroundEffectsOnStop = TRUE;
    rider->callback(rider);
    EXPECT(!FieldEffectActiveListContains(FLDEFF_JUMP_SMALL_SPLASH));
    FastStep(player, DIR_SOUTH);
    EXPECT(FieldEffectActiveListContains(FLDEFF_RIPPLE));
    for (i = 0; i < MAX_SPRITES; ++i)
        if (gSprites[i].inUse && gSprites[i].callback == UpdateSplashFieldEffect)
        {
            EXPECT_EQ(gSprites[i].x, 120);
            EXPECT_EQ(gSprites[i].y, 124);
            ++splashes;
        }
    EXPECT_EQ(splashes, 1);
    gMapHeader.mapLayoutId = 0;
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen flight shadow stays down and another walker can splash while the rider hovers")
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = SetupFlightWater(blocks, 0x30C8);
    struct ObjectEvent *npc = SpawnMon(OBJ_EVENT_GFX_MANIAC, 18);
    struct Sprite *rider = &gSprites[player->spriteId], *shadow = NULL;
    u32 i;
    npc->currentCoords.x = npc->currentCoords.y = 8;
    npc->previousCoords = npc->currentCoords;
    npc->currentCoords.y = npc->previousCoords.y = 9;
    blocks[9 * 20 + 8] = 0x30D8;
    blocks[9 * 20 + 9] = 0x30DA;
    ObjectEventSetGraphicsId(npc, OBJ_EVENT_GFX_MANIAC);
    ResetFieldCamera();
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    MovePlayerOnRideMon(DIR_NONE, R_BUTTON, R_BUTTON);
    for (i = 0; i < 12; ++i)
    {
        MovePlayerOnRideMon(DIR_NONE, 0, 0);
        AnimateSprites();
    }
    EXPECT(Rogue_IsRideMonFlying());
    EXPECT(!FieldEffectActiveListContains(FLDEFF_SPLASH));
    for (i = 0; i < MAX_SPRITES; ++i)
        if (gSprites[i].inUse && gSprites[i].callback == UpdateShadowFieldEffect)
            shadow = &gSprites[i];
    EXPECT(shadow != NULL);
    EXPECT(!shadow->invisible && shadow->y > rider->y + rider->y2);
    TestBuildOverworldOamBuffer();
    EXPECT_EQ(FieldPriorityAt(rider, rider->oam.y), 1);
    EXPECT_EQ(FieldPriorityAt(shadow, shadow->oam.y), 2);
    FastStep(npc, DIR_EAST);
    EXPECT(FieldEffectActiveListContains(FLDEFF_SPLASH));
    EXPECT(FieldEffectActiveListContains(FLDEFF_RIPPLE));
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

// Kleen | Rebuild the actual puddles around (33, 7) on Sinnoh 212.
// A mount and two smaller sprites sample different shores. Time only
// clipping and temporary tile allocation, not the rest of the game loop.
TEST("Kleen puddles on Sinnoh 212 keep rippling reflections over water and off grass")
{
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_SINNOH_212);
    u16 blocks[20 * 20] = {0};
    struct Sprite actors[3] = {0};
    u32 *tiles = (u32 *)OBJ_VRAM0;
    u32 i, j, x, y, clipped = 0, water = 0, grass = 0;
    s32 total = 0, worst = 0;

    InitField();
    ResetFieldCamera();
    for (y = 0; y < 16; ++y)
        for (x = 0; x < 16; ++x)
            blocks[y * 20 + x] = route->map[(3 + y) * route->width + 26 + x];
    gBackupMapLayout = (struct BackupMapLayout){20, 20, blocks};
    gMapHeader.mapLayout = route;
    gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->pos.y = 0;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg2 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg3 = AllocZeroed(0x800);
    for (y = 0; y < 14; ++y)
        for (x = 0; x < 14; ++x)
            CurrentMapDrawMetatileAt(x, y);
    gReservedSpriteTileCount = 128;
    CpuFastFill(0x77777777, tiles, 4096);
    for (i = 0; i < 32; ++i)
    {
        struct Benchmark draw = {0};
        s32 scale = (i & 1) ? -253 : 259;
        gOamMatrices[0].a = scale;
        gOamMatrices[0].d = -256;
        for (j = 0; j < ARRAY_COUNT(actors); ++j)
        {
            struct Sprite *s = &actors[j];
            s->centerToCornerVecX = s->centerToCornerVecY = j ? -16 : -32;
            s->oam.affineMode = ST_OAM_AFFINE_NORMAL;
            s->oam.tileNum = j ? 48 + j * 16 : 0;
            s->invisible = FALSE;
            s->x = (j == 1 ? 152 : 120) + (s32)(i & 15) - 8;
            s->y = (j == 1 ? 68 : j == 2 ? 111 : 104) + (s32)(i >> 1) - 8;
        }
        BENCHMARK(&draw)
        {
            for (j = 0; j < ARRAY_COUNT(actors); ++j)
                ClipFieldReflection(&actors[j], 256, 0);
        }
        total += draw.ticks;
        worst = max(worst, draw.ticks);
        for (j = 0; j < ARRAY_COUNT(actors); ++j)
        {
            const struct Sprite *s = &actors[j];
            const u32 *image = tiles + s->oam.tileNum * 8;
            s32 half = -s->centerToCornerVecX;
            if (s->invisible)
                continue;
            clipped += s->oam.tileNum >= 128;
            // Sample the rippled image in screen space, on both sides
            // of tile boundaries. Transparent pixels cannot leak onto grass.
            for (y = 1; y < half * 2; y += 5)
            {
                for (x = 0; x < half * 2; x += 3)
                {
                    s32 u = half + ((((s32)x - half) * scale) >> 8);
                    u32 v = 2 * half - y;
                    u32 cell = blocks[((s->y + y - half) >> 4) * 20 + ((s->x + x - half) >> 4)] & 1023;
                    u32 word, pixel;
                    if (u < 0 || u >= 2 * half)
                        continue;
                    word = image[(v / 8) * (2 * half) + (u & ~7) + (v & 7)];
                    pixel = (word >> (4 * (u & 7))) & 15;
                    if (cell == METATILE_General_TallGrass)
                    {
                        EXPECT_EQ(pixel, 0);
                        ++grass;
                    }
                    else if ((cell >= 0xC8 && cell <= 0xCA) || (cell >= 0xD8 && cell <= 0xDA))
                    {
                        // Adjacent screen pixels may sample one source
                        // texel. At such boundaries the dry edge wins.
                        if (((s->x + x - half) & 15) > 0 && ((s->x + x - half) & 15) < 15)
                        {
                            EXPECT_EQ(pixel, 7);
                            ++water;
                        }
                    }
                }
            }
        }
        EXPECT_EQ(tiles[0], 0x77777777);
        BuildOamBuffer();
    }
    MgbaPrintf_("Sinnoh 212 clipping, total %d ticks, worst %d ticks", total, worst);
    EXPECT_GT(water, 0);
    EXPECT_GT(grass, 0);
    EXPECT_GT(clipped, 0);
    EXPECT_GT(worst, 0);
    EXPECT_LT(worst, 280896 / 64 / 2);
    BuildOamBuffer();
    CheckTiles(128, 128, FALSE);
    ResetSpriteData();
    ResetFieldCamera();
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg2);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg3);
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

// Use the engine's actual left/right distortion programs. They include
// both changing scale and held frames, even while the camera scrolls.
static void StartPuddleDistortion(void)
{
    u32 i;
    for (i = 0; i < 2; ++i)
    {
        u8 id = CreateSpriteAtEnd(gFieldEffectObjectTemplatePointers[FLDEFFOBJ_REFLECTION_DISTORTION], 0, 0, 31);
        struct Sprite *s;
        EXPECT_LT(id, MAX_SPRITES);
        s = &gSprites[id];
        s->oam.affineMode = ST_OAM_AFFINE_NORMAL;
        InitSpriteAffineAnim(s);
        EXPECT_EQ((u32)s->oam.matrixNum, i);
        StartSpriteAffineAnim(s, i);
        s->invisible = TRUE;
    }
}

// Kleen | A winding wet edge forces the moving reflections to cross
// between grass and water. The course exists only inside this test.
// Time animation, field OAM preparation and the queued image transfers.
static void PuddleCourse(bool32 mounted)
{
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_SINNOH_212);
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = mounted ? SetupFlightWater(blocks, 0x3001) : AtShore(blocks);
    struct ObjectEvent *walker;
    u32 step, frame, i, x, y, frames = 0, peak = 0, waves = 0, copies = 0;
    s32 total = 0, worst = 0;
    ResetFieldCamera();
    ResetCameraUpdateInfo();
    FieldEffectActiveListClear();
    memset(&gWeather, 0, sizeof(gWeather));
    gWeather.palProcessingState = WEATHER_PAL_STATE_IDLE;
    StartPuddleDistortion();
    gTotalCameraPixelOffsetX = gTotalCameraPixelOffsetY = 0;
    SetCameraPanning(0, -40);
    gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->pos.y = 0;
    gMapHeader.mapLayout = route;
    gMapHeader.mapLayoutId = LAYOUT_ROGUE_ROUTE_SINNOH_212;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg2 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg3 = AllocZeroed(0x800);
    for (y = 0; y < 16; ++y)
        for (x = 0; x < 16; ++x)
        {
            bool32 wet = (y == 5 || y == 6 || (x % 3 && (y == 7 || y == 8)));
            blocks[y * 20 + x] = wet ? route->map[(7 + (y & 1)) * route->width + 33] : 0x300D;
            CurrentMapDrawMetatileAt(x, y);
        }
    EXPECT_EQ(MapGridGetMetatileBehaviorAt(6, 5), MB_PUDDLE);
    walker = SpawnMon(OBJ_EVENT_GFX_MANIAC, 18);
    MoveObjectEventToMapCoords(player, 4, 5);
    MoveObjectEventToMapCoords(walker, 3, 6);
    AnimateSprites();
    TestBuildOverworldOamBuffer();
    ProcessSpriteCopyRequests();
    for (step = 0; step < 16; ++step)
    {
        u32 dir = step < 8 ? DIR_EAST : DIR_WEST;
        u8 action = mounted ? GetWalkFasterMovementAction(dir) : GetPlayerRunMovementAction(dir);
        EXPECT(!ObjectEventSetHeldMovement(player, action));
        EXPECT(!ObjectEventSetHeldMovement(walker, action));
        for (frame = 0; frame < 16 && !player->heldMovementFinished; ++frame)
        {
            struct Benchmark draw = {0};
            u32 splashes = 0, ripples = 0, reflections = 0;
            BENCHMARK(&draw)
            {
                AnimateSprites();
                TestBuildOverworldOamBuffer();
                ProcessSpriteCopyRequests();
            }
            total += draw.ticks;
            worst = max(worst, draw.ticks);
            ++frames;
            for (i = 0; i < MAX_SPRITES; ++i)
            {
                const struct Sprite *s = &gSprites[i];
                if (!s->inUse || s->invisible)
                    continue;
                splashes += s->callback == UpdateSplashFieldEffect;
                ripples += s->callback == WaitFieldEffectSpriteAnim && s->data[0] == FLDEFF_RIPPLE;
                reflections += IsFieldReflection(s);
            }
            peak = max(peak, splashes);
            waves = max(waves, ripples);
            copies = max(copies, reflections);
        }
        EXPECT(player->heldMovementFinished && walker->heldMovementFinished);
        ObjectEventClearHeldMovement(player);
        ObjectEventClearHeldMovement(walker);
    }
    MgbaPrintf_("Course mounted %d: %d frames, %d ticks, worst %d, peaks %d %d %d", mounted, frames, total, worst, peak, waves, copies);
    EXPECT_EQ(frames, mounted ? 64 : 128);
    EXPECT_EQ(peak, mounted ? 10 : 6);
    EXPECT_EQ(waves, mounted ? 32 : 20);
    EXPECT_GE(copies, mounted ? 3 : 2);
    EXPECT_LT(worst, 280896 / 64 * 2 / 3);
    for (i = 0; i < 84; ++i)
    {
        AnimateSprites();
        TestBuildOverworldOamBuffer();
        ProcessSpriteCopyRequests();
    }
    EXPECT(!FieldEffectActiveListContains(FLDEFF_SPLASH));
    EXPECT(!FieldEffectActiveListContains(FLDEFF_RIPPLE));
    ResetSpriteData();
    ResetFieldCamera();
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg2);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg3);
    gMapHeader.mapLayoutId = 0;
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen puddles running on a crowded stretch of wet tiles")
{
    PuddleCourse(FALSE);
}

TEST("Kleen puddles fast riding on a crowded stretch of wet tiles")
{
    PuddleCourse(TRUE);
}

// Kleen | Recreate Sinnoh 212 at (87,23), with a dry control and an
// empty control. Run the same camera scroll and Arceus steps each time.
static void CheckSinnohCrossing(bool32 wet, u32 count, bool32 rain)
{
    static const struct {u16 species; u8 x, y;} mons[] = {
        {SPECIES_SQUIRTLE, 81, 22}, {SPECIES_GRIMER, 81, 23},
        {SPECIES_WOOPER, 84, 23}, {SPECIES_MAGIKARP, 92, 19}, {SPECIES_GLIGAR, 82, 27},
    };
    const struct MapLayout *route = GetMapLayout(LAYOUT_ROGUE_ROUTE_SINNOH_212);
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    u32 step, i, x, y, frames = 0, reflections = 0;
    s32 total = 0, worst = 0;
    ResetFieldCamera();
    ResetCameraUpdateInfo();
    FieldEffectActiveListClear();
    memset(&gWeather, 0, sizeof(gWeather));
    gWeather.palProcessingState = WEATHER_PAL_STATE_IDLE;
    StartPuddleDistortion();
    gTotalCameraPixelOffsetX = gTotalCameraPixelOffsetY = 0;
    gSaveBlockWorldPtr->pos.x = 1;
    gSaveBlockWorldPtr->pos.y = 3;
    gSaveBlockWorldPtr->objectEventTemplatesCount = 0;
    gMapHeader.mapLayout = route;
    gMapHeader.mapLayoutId = LAYOUT_ROGUE_ROUTE_SINNOH_212;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg2 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg3 = AllocZeroed(0x800);
    for (y = 0; y < 20; ++y)
        for (x = 0; x < 20; ++x)
        {
            u16 tile = route->map[(15 + y) * route->width + 79 + x];
            blocks[y * 20 + x] = !wet && tile >= 0x30C8 && tile <= 0x30DA ? 0x3001 : tile;
        }
    for (y = 3; y < 19; ++y)
        for (x = 1; x < 17; ++x)
            CurrentMapDrawMetatileAt(x, y);
    EXPECT_EQ(MapGridGetMetatileBehaviorAt(8, 8), wet ? MB_PUDDLE : MB_NORMAL);
    SetCameraPanningCallback(NULL);
    SetCameraPanning(0, -8);
    UpdateCameraPanning();
    ObjectEventSetGraphicsId(player, OBJ_EVENT_GFX_PLAYER_RIDING);
    MoveObjectEventToMapCoords(player, 8, 8);
    gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_RIDING;
    Rogue_SetupRideObject(0, gPlayerAvatar.objectEventId, SPECIES_ARCEUS, FALSE);
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    for (i = 0; i < count; ++i)
    {
        struct ObjectEvent *mon;
        VarSet(VAR_FOLLOW_MON_0 + i, mons[i].species);
        mon = SpawnMon(OBJ_EVENT_GFX_FOLLOW_MON_0 + i, OBJ_EVENT_ID_FOLLOW_MON_FIRST + i);
        MoveObjectEventToMapCoords(mon, mons[i].x - 79, mons[i].y - 15);
    }
    if (rain)
    {
        Rain_InitAll();
        EXPECT_EQ(gWeather.curRainSpriteIndex, 10);
    }
    AnimateSprites();
    TestBuildOverworldOamBuffer();
    ProcessSpriteCopyRequests();
    for (step = 0; step < 12; ++step)
    {
        u32 dir = step % 6 < 3 ? DIR_EAST : DIR_WEST;
        u32 frame;
        EXPECT(!ObjectEventSetHeldMovement(player, GetWalkFasterMovementAction(dir)));
        for (frame = 0; frame < 8 && !player->heldMovementFinished; ++frame)
        {
            struct Benchmark draw = {0};
            u32 visible = 0;
            s16 before = gSprites[player->spriteId].x;
            BENCHMARK(&draw)
            {
                AnimateSprites();
                gFieldCamera.movementSpeedX = gSprites[player->spriteId].x - before;
                CameraUpdate();
                UpdateCameraPanning();
                TestBuildOverworldOamBuffer();
                ProcessSpriteCopyRequests();
            }
            total += draw.ticks;
            worst = max(worst, draw.ticks);
            ++frames;
            for (i = 0; i < MAX_SPRITES; ++i)
                if (gSprites[i].inUse && !gSprites[i].invisible && IsFieldReflection(&gSprites[i]))
                    ++visible;
            reflections = max(reflections, visible);
        }
        EXPECT(player->heldMovementFinished);
        ObjectEventClearHeldMovement(player);
    }
    MgbaPrintf_("Sinnoh 87,23 wet %d mons %d rain %d: %d frames, %d ticks, worst %d, reflections %d", wet, count, rain, frames, total, worst, reflections);
    EXPECT_EQ(frames, 48);
    EXPECT_EQ(gSaveBlockWorldPtr->pos.x, 1);
    EXPECT_EQ(gOamMatrices[0].d, -256);
    EXPECT_EQ(FieldEffectActiveListContains(FLDEFF_RIPPLE), wet);
    EXPECT_EQ(reflections, wet ? count + 2 : 0);
    // A GBA frame is 280896 cycles and Timer 3 counts in 64-cycle
    // ticks. Leave half the average frame and a third of the slowest
    // frame for tasks outside the sprite, scroll and transfer paths.
    EXPECT_LT(total, (s32)frames * (280896 / 64 / 2));
    EXPECT_LT(worst, 280896 / 64 * 2 / 3);
    if (rain)
    {
        gWeather.nextWeather = WEATHER_NONE;
        for (i = 0; i < 180 && Rain_Finish(); ++i);
        EXPECT_EQ(gWeather.rainSpriteCount, 0);
    }
    FieldEffectActiveListClear();
    ResetSpriteData();
    ResetCameraUpdateInfo();
    ResetFieldCamera();
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg2);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg3);
    gMapHeader.mapLayoutId = 0;
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen puddles on Sinnoh 212 scroll past five wild Pokemon on dry ground")
{
    CheckSinnohCrossing(FALSE, 5, FALSE);
}

TEST("Kleen puddles on Sinnoh 212 scroll without nearby Pokemon")
{
    CheckSinnohCrossing(TRUE, 0, FALSE);
}

TEST("Kleen puddles on Sinnoh 212 scroll past five wild Pokemon in water")
{
    CheckSinnohCrossing(TRUE, 5, FALSE);
}

TEST("Kleen puddles on Sinnoh 212 scroll past five wild Pokemon in rain")
{
    CheckSinnohCrossing(TRUE, 5, TRUE);
}

// Kleen | Inspect the emitted OBJ order, not a particular numeric priority.
// A partner can be one square behind the player and still cover the splash.
TEST("Kleen puddles stay behind a follower and an NPC through shallow landings")
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    struct ObjectEvent *partner = SpawnReshiramPartner();
    struct ObjectEvent *npc = SpawnMon(OBJ_EVENT_GFX_MANIAC, 18);
    u32 jump, i, who, frame;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    gTotalCameraPixelOffsetX = gTotalCameraPixelOffsetY = 0;
    ResetCameraUpdateInfo();
    FieldEffectActiveListClear();
    gSprites[player->spriteId].oam.priority = 2;
    for (jump = 0; jump <= 1; ++jump)
    {
        u32 effect = jump ? FLDEFF_JUMP_SMALL_SPLASH : FLDEFF_SPLASH;
        struct Sprite *splash = NULL;
        gFieldEffectArguments[0] = jump ? 8 : player->localId;
        gFieldEffectArguments[1] = jump ? 8 : player->mapNum;
        gFieldEffectArguments[2] = jump ? 3 : player->mapGroup;
        gFieldEffectArguments[3] = 2;
        FieldEffectStart(effect);
        for (i = 0; i < MAX_SPRITES; ++i)
            if (gSprites[i].inUse && (jump ? gSprites[i].template == gFieldEffectObjectTemplatePointers[FLDEFFOBJ_JUMP_SMALL_SPLASH]
                                          : gSprites[i].callback == UpdateSplashFieldEffect))
                splash = &gSprites[i];
        EXPECT(splash != NULL);
        EXPECT_EQ((u32)splash->oam.priority, 2);
        for (frame = 0; frame < 16 && splash->inUse; ++frame)
        {
            splash->callback(splash);
            if (!splash->inUse)
                break;
            AnimateSprite(splash);
            for (who = 0; who < 2; ++who)
            {
                struct Sprite *actor = &gSprites[who ? npc->spriteId : partner->spriteId];
                for (i = 0; i < MAX_SPRITES; ++i)
                    gSprites[i].invisible = &gSprites[i] != actor && &gSprites[i] != splash;
                actor->oam.priority = 2;
                actor->x = splash->x;
                actor->y = splash->y + 4 + actor->centerToCornerVecY + frame;
                actor->x2 = actor->y2 = 0;
                SetObjectSubpriorityByElevation(3, actor, 1);
                TestBuildOverworldOamBuffer();
                EXPECT_NE((u32)actor->oam.tileNum, (u32)splash->oam.tileNum);
                EXPECT_EQ((u32)gMain.oamBuffer[0].tileNum, (u32)actor->oam.tileNum);
                EXPECT_EQ((u32)gMain.oamBuffer[1].tileNum, (u32)splash->oam.tileNum);
            }
        }
        EXPECT(!FieldEffectActiveListContains(effect));
        EXPECT_GE(frame, jump ? 12 : 8);
    }
    DestroyFollower();
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

// Kleen | Compare every visible pose against the original per-frame
// image. Saturating the ordinary effect list must leave all rings tracked.
TEST("Kleen puddles share all 79 ripple frames and release the final sheet")
{
    static const u8 order[] = {0, 1, 2, 3, 0, 1, 2, 4};
    static const u8 end[] = {12, 21, 30, 39, 48, 57, 68, 79};
    const struct SpriteFrameImage *poses = gFieldEffectObjectTemplatePointers[FLDEFFOBJ_RIPPLE]->images;
    struct Sprite *first = &gSprites[MAX_SPRITES - 1];
    u32 i, frame, pose = 0, tag;
    InitField();
    FieldEffectActiveListClear();
    gFieldEffectArguments[0] = gFieldEffectArguments[1] = 80;
    gFieldEffectArguments[2] = 151;
    gFieldEffectArguments[3] = 3;
    for (i = 0; i < 40; ++i)
    {
        FieldEffectStart(FLDEFF_RIPPLE);
        EXPECT(gSprites[MAX_SPRITES - 1 - i].usingSheet);
        EXPECT_EQ(gSprites[MAX_SPRITES - 1 - i].sheetTileStart, first->sheetTileStart);
    }
    FieldEffectActiveListAdd(FLDEFF_TALL_GRASS);
    EXPECT(FieldEffectActiveListContains(FLDEFF_TALL_GRASS));
    FieldEffectActiveListRemove(FLDEFF_TALL_GRASS);
    tag = first->template->tileTag;
    for (i = 1; i < 40; ++i)
        FieldEffectStop(&gSprites[MAX_SPRITES - 1 - i], FLDEFF_RIPPLE);
    EXPECT(FieldEffectActiveListContains(FLDEFF_RIPPLE));
    CheckTiles(first->sheetTileStart, 20, TRUE);
    for (frame = 0; frame < 79; ++frame)
    {
        if (frame == end[pose])
            ++pose;
        AnimateSprites();
        EXPECT(first->inUse);
        EXPECT_EQ(memcmp((const u8 *)OBJ_VRAM0 + first->oam.tileNum * 32, poses[order[pose]].data, 128), 0);
    }
    AnimateSprites();
    AnimateSprites();
    EXPECT(!first->inUse);
    EXPECT(!FieldEffectActiveListContains(FLDEFF_RIPPLE));
    EXPECT_EQ(GetSpriteTileStartByTag(tag), TAG_NONE);
    EXPECT_EQ(IndexOfSpritePaletteTag(FLDEFF_PAL_TAG_GENERAL_1), 0xFF);

    // Enough space for one image, then none. A failed second allocation
    // cannot remove the first ring's palette or leak its own active ID.
    gReservedSpriteTileCount = TOTAL_OBJ_TILE_COUNT - 4;
    FieldEffectStart(FLDEFF_RIPPLE);
    EXPECT(first->inUse && !first->usingSheet);
    FieldEffectStart(FLDEFF_RIPPLE);
    EXPECT(!gSprites[MAX_SPRITES - 2].inUse);
    EXPECT(FieldEffectActiveListContains(FLDEFF_RIPPLE));
    FieldEffectStop(first, FLDEFF_RIPPLE);
    EXPECT(!FieldEffectActiveListContains(FLDEFF_RIPPLE));
    CheckTiles(TOTAL_OBJ_TILE_COUNT - 4, 4, FALSE);
    gReservedSpritePaletteCount = 16;
    FieldEffectStart(FLDEFF_RIPPLE);
    EXPECT(!first->inUse);
    EXPECT(!FieldEffectActiveListContains(FLDEFF_RIPPLE));
    FreeAllSpritePalettes();
    ResetSpriteData();
}

// Kleen | Reuse only an exact shoreline mask. A fresh copy of the
// same source is the pixel oracle, including during camera wrap.
TEST("Kleen puddles invalidate cached reflections on a pose or shoreline change")
{
    u16 blocks[20 * 20] = {0};
    struct Sprite model = {0};
    u32 *tiles = (u32 *)OBJ_VRAM0;
    u32 frame, previous = TAG_NONE;
    static const s16 scales[] = {253, 252, 252, 252, 252, 252, 259, 260, -253, -253, -253};
    InitField();
    ResetFieldCamera();
    gMapHeader.mapLayout = GetMapLayout(LAYOUT_ROGUE_ROUTE_SINNOH_212);
    gBackupMapLayout = (struct BackupMapLayout){20, 20, blocks};
    gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->pos.y = 0;
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg2 = AllocZeroed(0x800);
    gOverworldTilemapBuffer_Bg3 = AllocZeroed(0x800);
    blocks[7 * 20] = blocks[8 * 20] = 0x30D1;
    blocks[7 * 20 + 15] = blocks[8 * 20 + 15] = 0x300D;
    CurrentMapDrawMetatileAt(0, 7);
    CurrentMapDrawMetatileAt(0, 8);
    CurrentMapDrawMetatileAt(15, 7);
    CurrentMapDrawMetatileAt(15, 8);
    gReservedSpriteTileCount = 64;
    CpuFastFill(0x77777777, tiles, 512);
    CpuFastFill(0x33333333, tiles + 128, 512);
    model.images = gFieldEffectObjectTemplatePointers[FLDEFFOBJ_RIPPLE]->images;
    model.oam.affineMode = ST_OAM_AFFINE_NORMAL;
    model.centerToCornerVecX = model.centerToCornerVecY = -16;
    model.y = 128;
    gOamMatrices[0].d = -256;
    for (frame = 0; frame < ARRAY_COUNT(scales); ++frame)
    {
        struct Sprite cached = model, fresh = model;
        fresh.images = NULL;
        gOamMatrices[0].a = scales[frame];
        if (frame == 2)
            RequestSpriteCopy((u8 *)(tiles + 128), (u8 *)tiles, 512);
        if (frame == 4)
        {
            blocks[7 * 20 + 15] = 0x30D1;
            CurrentMapDrawMetatileAt(15, 7);
        }
        if (frame == 9)
        {
            tiles[128] = 0x11111111;
            RequestSpriteCopy((u8 *)(tiles + 128), (u8 *)tiles + 64, 4);
        }
        ClipFieldReflection(&cached, frame == 1 ? 256 : 0, 0);
        ClipFieldReflection(&fresh, 0, 0);
        EXPECT(!cached.invisible && !fresh.invisible);
        EXPECT_GE((u32)cached.oam.tileNum, 64);
        EXPECT_NE((u32)fresh.oam.tileNum, (u32)cached.oam.tileNum);
        EXPECT_EQ(memcmp(tiles + cached.oam.tileNum * 8, tiles + fresh.oam.tileNum * 8, 512), 0);
        if (frame == 1 || frame == 5 || frame == 7)
            EXPECT_EQ((u32)cached.oam.tileNum, previous);
        if (frame == 2 || frame == 4 || frame == 6 || frame == 8 || frame == 10)
            EXPECT_NE((u32)cached.oam.tileNum, previous);
        previous = cached.oam.tileNum;
        BuildOamBuffer();
        ProcessSpriteCopyRequests();
    }
    BuildOamBuffer();
    CheckTiles(64, 64, FALSE);
    ResetSpriteData();
    ResetFieldCamera();
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg2);
    FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg3);
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}
