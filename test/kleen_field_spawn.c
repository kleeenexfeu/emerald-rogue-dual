#include "global.h"
#include "test/test.h"
#include "sprite.h"
#include "constants/event_objects.h"
#include "constants/event_object_movement.h"
#include "constants/metatile_labels.h"
#include "event_data.h"
#include "event_object_movement.h"
#include "field_effect.h"
#include "field_player_avatar.h"
#include "fieldmap.h"
#include "overworld.h"
#include "random.h"
#include "rogue_adventurepaths.h"
#include "rogue_followmon.h"
#include "rogue_player_customisation.h"
#include "rogue_ridemon.h"
#include "rogue_save.h"
#include "rogue_settings.h"

extern const struct Tileset gTileset_General;

TEST("Kleen field spawn preserves retries, reserved slots and the object cap after replacement")
{
    static const struct MapLayout layout = { .width = 20, .height = 20, .primaryTileset = &gTileset_General };
    u16 blocks[20 * 20];
    u32 i;
    u8 id;
    const u8 localId = OBJ_EVENT_ID_FOLLOW_MON_FIRST + 2;
    struct ObjectEventTemplate *template = &gSaveBlockWorldPtr->objectEventTemplates[0];
    struct ObjectEventTemplate original = *template;
    u8 oldCount = gSaveBlockWorldPtr->objectEventTemplatesCount;

    SaveBlockRogue_ClearData();
    memset(&gSaveBlockPlayerPtr->follower, 0, sizeof(gSaveBlockPlayerPtr->follower));
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    memset(&gRogueAdvPath, 0, sizeof(gRogueAdvPath));
    memset(gObjectEvents, 0, sizeof(gObjectEvents));
    memset(&gPlayerAvatar, 0, sizeof(gPlayerAvatar));
    ResetSpriteData();
    FreeAllSpritePalettes();
    Rogue_RideMonInit();
    FollowMon_OnWarp();
    UpdateWildEncounterChain(SPECIES_NONE);
    FieldEffectActiveListClear();
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    FlagClear(FLAG_SYS_SAFARI_MODE);
    FlagClear(FLAG_ROGUE_WILD_SAFARI);
    FlagClear(FLAG_TEMP_1);
    Rogue_SetConfigToggle(CONFIG_TOGGLE_OVERWORLD_MONS, TRUE);
    gRogueAdvPath.currentRoomType = ADVPATH_ROOM_HONEY_TREE;
    gRogueRun.wildEncounters.species[0] = SPECIES_PIDGEY;
    for (i = 0; i < ARRAY_COUNT(blocks); ++i)
        blocks[i] = 0x3000 | METATILE_General_TallGrass;
    gBackupMapLayout = (struct BackupMapLayout){20, 20, blocks};
    gMapHeader.mapLayout = &layout;
    RoguePlayer_SetNewGameOutfit();
    InitPlayerAvatar(10, 10, DIR_SOUTH, 0);

    // The Honey Tree reserves slot zero. A static sprite uses graphics slot
    // one and blocks the second roll. Slot two's local ID has different art.
    FollowMon_SetGraphics(1, SPECIES_EEVEE, FALSE);
    EXPECT(SpawnSpecialObjectEventParameterized(OBJ_EVENT_GFX_FOLLOW_MON_1, MOVEMENT_TYPE_FACE_DOWN,
        10, 12, 6, 3) < OBJECT_EVENTS_COUNT);
    *template = (struct ObjectEventTemplate){.localId = localId, .flagId = FLAG_TEMP_1};
    gSaveBlockWorldPtr->objectEventTemplatesCount = 1;
    EXPECT(SpawnSpecialObjectEventParameterized(OBJ_EVENT_GFX_MANIAC, MOVEMENT_TYPE_FACE_DOWN,
        localId, 8, 8, 3) < OBJECT_EVENTS_COUNT);
    for (i = 3; i < FOLLOWMON_IDEAL_OBJECT_EVENT_COUNT; ++i)
        EXPECT(SpawnSpecialObjectEventParameterized(OBJ_EVENT_GFX_MANIAC, MOVEMENT_TYPE_FACE_DOWN,
            10 + i, 4 + i, 5, 3) < OBJECT_EVENTS_COUNT);

    // Original 16-bit rolls give (+1,+1) too close, (+2,-4) occupied,
    // then (0,+4) shifted right because the player faces south.
    SeedRng(301);
    FollowMon_OverworldCB();
    EXPECT(FlagGet(FLAG_TEMP_1));
    id = GetObjectEventIdByLocalIdAndMap(localId, gSaveBlockWorldPtr->location.mapNum, gSaveBlockWorldPtr->location.mapGroup);
    EXPECT(id < OBJECT_EVENTS_COUNT);
    EXPECT_EQ((u32)gObjectEvents[id].graphicsId, OBJ_EVENT_GFX_FOLLOW_MON_2);
    EXPECT_EQ(gObjectEvents[id].currentCoords.x, 11);
    EXPECT_EQ(gObjectEvents[id].currentCoords.y, 14);
    EXPECT_EQ(FollowMon_GetGraphics(2), SPECIES_PIDGEY);
    EXPECT_EQ(Random(), 52308);

    *template = original;
    gSaveBlockWorldPtr->objectEventTemplatesCount = oldCount;
    FlagClear(FLAG_TEMP_1);
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    FieldEffectActiveListClear();
    FollowMon_OnWarp();
    ResetSpriteData();
    memset(gObjectEvents, 0, sizeof(gObjectEvents));
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    memset(&gRogueAdvPath, 0, sizeof(gRogueAdvPath));
    gMapHeader.mapLayout = NULL;
    gBackupMapLayout = (struct BackupMapLayout){0};
    SaveBlockRogue_ClearData();
}
