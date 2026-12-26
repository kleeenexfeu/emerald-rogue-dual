#include "global.h"
#include "test/test.h"
#include "field_weather.h"
#include "follow_me.h"
#include "item.h"
#include "item_use.h"
#include "bike.h"
#include "item_menu.h"
#include "task.h"
#include "constants/weather.h"
#include "constants/game_stat.h"
#include "rogue_player_customisation.h"
#include "event_data.h"
#include "event_object_movement.h"
#include "field_effect_helpers.h"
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
    u8 id = TrySpawnObjectEventTemplate(&template, 0, 0, 0, 0);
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

TEST("Kleen overworld Zorua growing never releases the next object's tiles")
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

TEST("Kleen overworld clearing Zorua's transformation releases all 64 tiles on every cycle")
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

TEST("Kleen overworld large Pokemon cover only their feet in long grass at both elevations")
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

TEST("Kleen overworld a mount reflection follows the rider and ends on dismount")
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

TEST("Kleen overworld split water reflects a large follower only within its actual width")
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
    RemoveObjectEvent(mon);
    Free(gOverworldTilemapBuffer_Bg1);
    Free(gOverworldTilemapBuffer_Bg2);
    Free(gOverworldTilemapBuffer_Bg3);
    gOverworldTilemapBuffer_Bg1 = gOverworldTilemapBuffer_Bg2 = gOverworldTilemapBuffer_Bg3 = NULL;
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen overworld crowded grass keeps the entire large sprite and the next object")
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

TEST("Kleen overworld failed large mount allocation retries once tiles become available")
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

TEST("Kleen overworld a remote large mount keeps its own graphics and palette slot")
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

static u32 CountReflections(struct ObjectEvent *player, bool32 mount)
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

TEST("Kleen overworld Reshiram appears beside the rider in existing water reflections")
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

TEST("Kleen overworld Reshiram flight clears shadow and hidden reflections before a warp")
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    u32 i;
    MountReshiram();
    FlagSet(FLAG_SYS_RIDING_FLY);
    FlagSet(FLAG_SYS_RIDING_FLY_INFINITE_CHARGES);
    MovePlayerOnRideMon(DIR_NONE, R_BUTTON, R_BUTTON);
    for (i = 0; i < 12; i++)
        MovePlayerOnRideMon(DIR_NONE, 0, 0);
    EXPECT(Rogue_IsRideMonFlying());
    EXPECT(player->hideReflection && player->hasShadow);
    Rogue_OnRideMonWarp();
    EXPECT(!Rogue_IsRideMonFlying());
    EXPECT(!player->hideReflection);
    EXPECT(!player->hasShadow);
    EXPECT_EQ(Rogue_GetRideMonSpeciesGfx(0), SPECIES_RESHIRAM);
}

TEST("Kleen overworld a single registered Gold Whistle calls Reshiram with Charizard leading")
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

TEST("Kleen overworld rain with only three free sprite slots preserves Reshiram and finishes")
{
    u16 blocks[20 * 20] = {0};
    struct ObjectEvent *player = AtShore(blocks);
    u32 i, id, first;
    MountReshiram();
    id = Rogue_GetRideMonSprite(player);
    EXPECT(id < MAX_SPRITES);
    first = gSprites[id].oam.tileNum;
    // Leave exactly three slots after allocating both reflections.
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

TEST("Kleen overworld all-skill Reshiram jumps into and out of water in rain")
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

TEST("Kleen overworld rain, thunderstorm and downpour share one sheet beside Reshiram")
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

static struct ObjectEvent *SpawnReshiramPartner(void)
{
    u32 id;
    ZeroPlayerPartyMons();
    CreateMon(&gPlayerParty[0], SPECIES_RESHIRAM, 50, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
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
    EXPECT_EQ(gSprites[gObjectEvents[id].spriteId].images[0].size, 2048);
    return &gObjectEvents[id];
}

TEST("Kleen overworld Reshiram steps out from the player after spawning on the same tile")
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

TEST("Kleen overworld failed Reshiram respawn leaves player transition flags intact")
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

TEST("Kleen ledge reverse jumps check the second tile in all four directions before counting a jump")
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

TEST("Kleen ledge a wall, elevation mismatch, occupied square or waterfall blocks a climb")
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

TEST("Kleen ledge riding into a blocked climb stays in place and an open pond allows a full jump")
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

TEST("Kleen ledge a climb-only mount cannot land in water or outside the map")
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
