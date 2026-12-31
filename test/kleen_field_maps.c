#include "global.h"
#include "test/test.h"
#include "event_data.h"
#include "event_object_movement.h"
#include "fieldmap.h"
#include "overworld.h"
#include "rogue_adventurepaths.h"
#include "rogue_save.h"
#include "constants/event_object_movement.h"
#include "constants/event_objects.h"
#include "constants/flags.h"
#include "constants/maps.h"
#include "constants/layouts.h"

extern void TestInitMapLayoutData(struct MapHeader *header);

// Kleen | Poison the previous view, check each cell of both borders and
// interior, then repeat with the opposite row alignment and a small map.
static void CheckLayout(u32 w, u32 h)
{
    static const u16 tiles[113 * 66] = {
        [0] = 0x3001, [1] = 0x3002, [48] = 0x3003, [113] = 0x3004,
        [113 * 66 - 1] = 0x3005,
    };
    const struct MapLayout layout = { .width = w, .height = h, .map = tiles };
    struct MapHeader header = { .mapLayout = &layout };
    struct Benchmark load = {0};
    u32 x, y;

    CpuFastFill16(0x5AAA, sBackupMapData, sizeof(sBackupMapData));
    BENCHMARK(&load)
    {
        TestInitMapLayoutData(&header);
    }
    MgbaPrintf_("Map %dx%d load %d ticks", w, h, load.ticks);
    EXPECT_EQ(gBackupMapLayout.width, w + MAP_OFFSET_W);
    EXPECT_EQ(gBackupMapLayout.height, h + MAP_OFFSET_H);
    for (y = 0; y < h + MAP_OFFSET_H; ++y)
    {
        for (x = 0; x < w + MAP_OFFSET_W; ++x)
        {
            u16 expected = MAPGRID_UNDEFINED;
            if (x - MAP_OFFSET < w && y - MAP_OFFSET < h)
                expected = tiles[(y - MAP_OFFSET) * w + x - MAP_OFFSET];
            EXPECT_EQ(sBackupMapData[y * (w + MAP_OFFSET_W) + x], expected);
        }
    }
}

TEST("Kleen field map loads preserve the padded border for a full buffer, odd pitch and small layouts")
{
    CheckLayout(113, 66);
    CheckLayout(112, 65);
    CheckLayout(49, 2);
    CheckLayout(48, 3);
    CheckLayout(1, 1);
}

TEST("Kleen field map loads place adjacent route cells only on the connected edge")
{
    static const struct MapConnection west = {
        .direction = CONNECTION_WEST, .offset = 0,
        .mapGroup = MAP_GROUP(ROGUE_ROUTE_URBAN0), .mapNum = MAP_NUM(ROGUE_ROUTE_URBAN0),
    };
    static const struct MapConnections links = { .count = 1, .connections = &west };
    const struct MapLayout *neighbour = GetMapHeaderFromConnection(&west)->mapLayout;
    struct MapHeader header = { .mapLayout = GetMapLayout(LAYOUT_ROGUE_ROUTE_SINNOH_212),
                                .mapLayoutId = LAYOUT_ROGUE_ROUTE_SINNOH_212, .connections = &links };
    u32 y, x;
    TestInitMapLayoutData(&header);
    for (y = 0; y < 7; ++y)
    {
        u32 row = (y + MAP_OFFSET) * gBackupMapLayout.width;
        for (x = 0; x < MAP_OFFSET; ++x)
            EXPECT_EQ(sBackupMapData[row + x], neighbour->map[(y + 1) * neighbour->width - MAP_OFFSET + x]);
        EXPECT_EQ(sBackupMapData[row + MAP_OFFSET], header.mapLayout->map[y * header.mapLayout->width]);
        EXPECT_EQ(sBackupMapData[row + MAP_OFFSET + header.mapLayout->width], MAPGRID_UNDEFINED);
    }
    header.connections = NULL;
    TestInitMapLayoutData(&header);
    EXPECT_EQ(sBackupMapData[MAP_OFFSET * gBackupMapLayout.width], MAPGRID_UNDEFINED);
}

static void SetupTemplateView(bool32 overview)
{
    static const struct MapEvents events = {0};
    u32 i;
    ResetSpriteData();
    FreeAllSpritePalettes();
    SaveBlockRogue_ClearData();
    memset(gObjectEvents, 0, sizeof(gObjectEvents));
    gRogueAdvPath.isOverviewActive = overview;
    gMapHeader = (struct MapHeader){ .events = &events };
    gSaveBlockWorldPtr->location.mapNum = gSaveBlockWorldPtr->location.mapGroup = 0;
    gSaveBlockWorldPtr->pos.x = 78;
    gSaveBlockWorldPtr->pos.y = 5;
    gSaveBlockWorldPtr->objectEventTemplatesCount = OBJECT_EVENT_TEMPLATES_COUNT;
    for (i = 0; i < OBJECT_EVENT_TEMPLATES_COUNT; ++i)
    {
        gSaveBlockWorldPtr->objectEventTemplates[i] = (struct ObjectEventTemplate){
            .localId = i + 1, .graphicsId = OBJ_EVENT_GFX_BOY_1,
            .movementType = MOVEMENT_TYPE_LOOK_AROUND, .x = 107, .y = 6, .elevation = 3,
        };
    }
}

TEST("Kleen field map adventure objects prefer the left edge, break ties in order and retry full slots")
{
    struct Benchmark draw = {0};
    struct ObjectEventTemplate *entries;
    u32 i;
    SetupTemplateView(TRUE);
    entries = gSaveBlockWorldPtr->objectEventTemplates;
    for (i = 0; i < OBJECT_EVENTS_COUNT; ++i)
        entries[i].x = 80;
    entries[OBJECT_EVENT_TEMPLATES_COUNT - 1].x = 69;
    entries[OBJECT_EVENT_TEMPLATES_COUNT - 2].x = 69;
    TrySpawnObjectEvents(0, 0);
    EXPECT_EQ(gObjectEvents[0].localId, OBJECT_EVENT_TEMPLATES_COUNT - 1);
    EXPECT_EQ(gObjectEvents[1].localId, OBJECT_EVENT_TEMPLATES_COUNT);
    for (i = 2; i < OBJECT_EVENTS_COUNT; ++i)
        EXPECT_EQ(gObjectEvents[i].localId, i - 1);
    BENCHMARK(&draw)
    {
        TrySpawnObjectEvents(0, 0);
    }
    MgbaPrintf_("Adventure path, 64 templates, occupied view %d ticks", draw.ticks);
    RemoveObjectEvent(&gObjectEvents[3]);
    entries[1].flagId = FLAG_TEMP_1;
    FlagSet(FLAG_TEMP_1);
    TrySpawnObjectEvents(0, 0);
    EXPECT_EQ(gObjectEvents[3].localId, OBJECT_EVENTS_COUNT - 1);
    FlagClear(FLAG_TEMP_1);
    gRogueAdvPath.isOverviewActive = FALSE;
}

TEST("Kleen field map route templates preserve order, distinguish maps and recheck flags on the same tile")
{
    struct ObjectEventTemplate *entries;
    SetupTemplateView(FALSE);
    entries = gSaveBlockWorldPtr->objectEventTemplates;
    entries[0].x = 88;
    entries[1].x = 69;
    entries[1].flagId = FLAG_TEMP_1;
    entries[2].x = 73;
    entries[3].x = 68;
    entries[4].x = 89;
    FlagSet(FLAG_TEMP_1);
    TrySpawnObjectEvents(0, 0);
    EXPECT_EQ(gObjectEvents[0].localId, 1);
    EXPECT_EQ(gObjectEvents[1].localId, 3);
    EXPECT(!gObjectEvents[2].active);
    FlagClear(FLAG_TEMP_1);
    gObjectEvents[0].mapNum = 1;
    TrySpawnObjectEvents(0, 0);
    EXPECT_EQ(gObjectEvents[2].localId, 1);
    EXPECT_EQ(gObjectEvents[3].localId, 2);
    EXPECT(!gObjectEvents[4].active);
}
