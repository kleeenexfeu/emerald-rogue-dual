#include "global.h"
#include "test/test.h"
#include "bg.h"
#include "dma3.h"
#include "menu.h"
#include "sprite.h"
#include "window.h"
#include "constants/event_objects.h"
#include "constants/event_object_movement.h"
#include "event_data.h"
#include "event_object_movement.h"
#include "field_camera.h"
#include "field_effect.h"
#include "field_player_avatar.h"
#include "fieldmap.h"
#include "overworld.h"
#include "rogue_player_customisation.h"
#include "rogue_ridemon.h"
#include "rogue_save.h"
#include "script.h"
#include "task.h"

extern const struct Tileset gTileset_General;
extern const u8 EventScript_CutTreeDown[];
extern const u8 EventScript_SmashRock[];

// Kleen | Walk onto each cleared tile immediately and reuse the object slot
// while the original sprite is still playing its removal animation.
TEST("Kleen obstacle Cut and Rock Smash allow immediate steps and independent blinking")
{
    static const struct MapLayout layout = { .width = 6, .height = 6, .primaryTileset = &gTileset_General };
    const struct BgTemplate bg = { .bg = 0, .mapBaseIndex = 31 };
    u16 blocks[20 * 20];
    struct ObjectEventTemplate *templates = gSaveBlockWorldPtr->objectEventTemplates;
    struct ObjectEventTemplate saved[2];
    struct ObjectEvent *player;
    struct Sprite *debris[2];
    u8 reused[2], ticks[2] = {0};
    u16 tile[2];
    u32 i, frame, j;
    u8 oldCount = gSaveBlockWorldPtr->objectEventTemplatesCount;
    struct WarpData location = gSaveBlockWorldPtr->location;

    SaveBlockRogue_ClearData();
    ResetTasks();
    ResetSpriteData();
    FreeAllSpritePalettes();
    ClearDma3Requests();
    ResetBgsAndClearDma3BusyFlags(0);
    InitBgsFromTemplates(0, &bg, 1);
    InitStandardTextBoxWindows();
    ScriptContext_Init();
    FieldEffectActiveListClear();
    Rogue_RideMonInit();
    memset(gObjectEvents, 0, sizeof(gObjectEvents));
    memset(&gPlayerAvatar, 0, sizeof(gPlayerAvatar));
    memset(&gSaveBlockPlayerPtr->follower, 0, sizeof(gSaveBlockPlayerPtr->follower));
    memcpy(saved, templates, sizeof(saved));
    gSaveBlockWorldPtr->objectEventTemplatesCount = 2;
    gSaveBlockWorldPtr->location.mapGroup = MAP_GROUP(ROGUE_AREA_LABS);
    gSaveBlockWorldPtr->location.mapNum = MAP_NUM(ROGUE_AREA_LABS);
    gSaveBlockWorldPtr->pos.x = 1;
    gSaveBlockWorldPtr->pos.y = 3;
    ResetCameraUpdateInfo();
    gSpriteCoordOffsetX = gSpriteCoordOffsetY = 0;
    gTotalCameraPixelOffsetX = gTotalCameraPixelOffsetY = 0;
    for (i = 0; i < ARRAY_COUNT(blocks); ++i)
        blocks[i] = 0x3001;
    gBackupMapLayout = (struct BackupMapLayout){20, 20, blocks};
    gMapHeader.mapLayout = &layout;
    RoguePlayer_SetNewGameOutfit();
    InitPlayerAvatar(8, 8, DIR_EAST, 0);
    player = &gObjectEvents[gPlayerAvatar.objectEventId];

    for (i = 0; i < 2; ++i)
    {
        u8 id;
        s16 x = 9 + i;
        templates[i] = (struct ObjectEventTemplate){
            .localId = 10 + i, .graphicsId = i ? OBJ_EVENT_GFX_BREAKABLE_ROCK : OBJ_EVENT_GFX_CUTTABLE_TREE,
            .x = x - MAP_OFFSET, .y = 8 - MAP_OFFSET, .elevation = 3, .flagId = FLAG_TEMP_1 + i,
        };
        FlagClear(templates[i].flagId);
        id = TrySpawnObjectEventTemplate(&templates[i], gSaveBlockWorldPtr->location.mapNum,
                                         gSaveBlockWorldPtr->location.mapGroup, 0, 0);
        EXPECT(id < OBJECT_EVENTS_COUNT);
        debris[i] = &gSprites[gObjectEvents[id].spriteId];
        tile[i] = debris[i]->oam.tileNum;
        EXPECT_EQ(GetCollisionAtCoords(player, x, 8, DIR_EAST), COLLISION_OBJECT_EVENT);
        gSelectedObjectEvent = id;
        gSpecialVar_LastTalked = templates[i].localId;
        FreezeObjectEvents();
        ScriptContext_SetupScript(i ? EventScript_SmashRock : EventScript_CutTreeDown);
        EXPECT(ArePlayerFieldControlsLocked());
        EXPECT(!ScriptContext_RunScript());
        EXPECT(!ArePlayerFieldControlsLocked());
        EXPECT(FlagGet(templates[i].flagId));
        EXPECT(!gObjectEvents[id].active);
        EXPECT_EQ(GetCollisionAtCoords(player, x, 8, DIR_EAST), COLLISION_NONE);
        EXPECT(debris[i]->inUse && debris[i]->coordOffsetEnabled);
        EXPECT_EQ(debris[i]->animNum, ANIM_REMOVE_OBSTACLE);
        EXPECT_EQ(debris[i]->subpriority, 151);
        reused[i] = SpawnSpecialObjectEventParameterized(OBJ_EVENT_GFX_MANIAC, MOVEMENT_TYPE_FACE_DOWN,
                                                        20 + i, 8 + i, 11, 3);
        EXPECT_EQ(reused[i], id);
        EXPECT(!ObjectEventSetHeldMovement(player, GetWalkFasterMovementAction(DIR_EAST)));
        for (frame = 0; frame < 8 && !player->heldMovementFinished; ++frame)
            AnimateSprites();
        EXPECT(player->heldMovementFinished);
        ObjectEventClearHeldMovement(player);
        EXPECT_EQ(player->currentCoords.x, x);
        EXPECT_EQ(gSprites[player->spriteId].x, debris[i]->x);
        EXPECT(gSprites[player->spriteId].subpriority < debris[i]->subpriority);
        EXPECT(debris[0]->inUse && !debris[0]->animEnded);
    }

    for (frame = 0; frame < 80 && (debris[0]->inUse || debris[1]->inUse); ++frame)
    {
        for (i = 0; i < 2; ++i)
            if (debris[i]->inUse && debris[i]->animEnded)
                ++ticks[i];
        AnimateSprites();
        for (i = 0; i < 2; ++i)
        {
            EXPECT_EQ((u32)debris[i]->inUse, ticks[i] <= 32);
            if (ticks[i] <= 32)
                EXPECT_EQ((u32)debris[i]->invisible, ticks[i] & 1);
        }
    }
    for (i = 0; i < 2; ++i)
    {
        EXPECT_EQ(ticks[i], 33);
        for (j = 0; j < 4; ++j)
            EXPECT(!SpriteTileAllocBitmapOp(tile[i] + j, 2));
        EXPECT(gObjectEvents[reused[i]].active);
        EXPECT_EQ(gObjectEvents[reused[i]].localId, 20 + i);
        EXPECT(gSprites[gObjectEvents[reused[i]].spriteId].inUse);
        FlagClear(templates[i].flagId);
    }
    memcpy(templates, saved, sizeof(saved));
    gSaveBlockWorldPtr->objectEventTemplatesCount = oldCount;
    gSaveBlockWorldPtr->location = location;
    ClearDma3Requests();
    ClearScheduledBgCopiesToVram();
    FreeAllWindowBuffers();
    ResetSpriteData();
    memset(gObjectEvents, 0, sizeof(gObjectEvents));
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
}
