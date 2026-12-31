#include "global.h"
#include "test/test.h"
#include "fieldmap.h"
#include "metatile_behavior.h"
#include "overworld.h"
#include "constants/flags.h"
#include "constants/maps.h"
#include "constants/metatile_behaviors.h"
#include "constants/rogue.h"

// Kleen | Inspect the packed ROM data, including each room's actual tileset.
// A stale map or metatile dependency must not leave the puzzle unplayable.
static u32 RoomBlock(const struct MapLayout *layout, s32 x, s32 y)
{
    EXPECT((u32)x < (u32)layout->width && (u32)y < (u32)layout->height);
    return layout->map[y * layout->width + x];
}

static u32 RoomBehavior(const struct MapLayout *layout, u32 block)
{
    u32 id = block & MAPGRID_METATILE_ID_MASK;
    if (id < NUM_METATILES_IN_PRIMARY)
        return layout->primaryTileset->metatileAttributes[id] & METATILE_ATTR_BEHAVIOR_MASK;
    return layout->secondaryTileset->metatileAttributes[id - NUM_METATILES_IN_PRIMARY] & METATILE_ATTR_BEHAVIOR_MASK;
}

static void CheckSpinner(const struct MapLayout *layout, s32 x, s32 y)
{
    s32 dx = 0, dy = 0;
    u32 steps = layout->width * layout->height;
    while (steps--)
    {
        u32 block = RoomBlock(layout, x, y);
        if (block & MAPGRID_COLLISION_MASK)
            return;
        switch (RoomBehavior(layout, block))
        {
        case MB_SPIN_RIGHT: dx = 1; dy = 0; break;
        case MB_SPIN_LEFT: dx = -1; dy = 0; break;
        case MB_SPIN_UP: dx = 0; dy = -1; break;
        case MB_SPIN_DOWN: dx = 0; dy = 1; break;
        case MB_NORMAL: break;
        default: return; // A brake or warp ends forced movement.
        }
        x += dx;
        y += dy;
        if ((u32)x >= (u32)layout->width || (u32)y >= (u32)layout->height)
            return;
    }
    EXPECT(FALSE); // Spin loop without a wall, brake or warp.
}

static void CheckRoom(u32 id, u32 trainers, u32 arrows)
{
    const struct MapHeader *header = Overworld_GetMapHeaderByGroupAndId(id >> 8, id & 0xFF);
    const struct MapLayout *layout = header->mapLayout;
    const struct MapEvents *events = header->events;
    u32 i, flags = 0, exits = 0, count = 0;

    EXPECT_GE(events->warpCount, 2);
    for (i = 0; i < events->warpCount; i++)
    {
        const struct WarpEvent *warp = &events->warps[i];
        u32 block = RoomBlock(layout, warp->x, warp->y);
        u32 behavior = RoomBehavior(layout, block);
        EXPECT_EQ(block & MAPGRID_COLLISION_MASK, 0);
        EXPECT_EQ(warp->mapGroup << 8 | warp->mapNum, id);
        EXPECT_LT(warp->warpId, events->warpCount);
        if (i == 0)
            EXPECT_EQ(warp->warpId, 0);
        else if (warp->warpId == 0)
        {
            EXPECT_EQ(behavior, MB_NON_ANIMATED_DOOR);
            exits++;
        }
        else
        {
            EXPECT(warp->warpId != i);
            EXPECT_EQ(events->warps[warp->warpId].warpId, i);
            EXPECT(behavior == MB_AQUA_HIDEOUT_WARP || behavior == MB_NON_ANIMATED_DOOR || behavior == MB_LADDER);
        }
    }
    EXPECT_EQ(exits, 1);

    for (i = 0; i < events->objectEventCount; i++)
    {
        const struct ObjectEventTemplate *obj = &events->objectEvents[i];
        u32 block = RoomBlock(layout, obj->x, obj->y);
        u32 elevation = block >> MAPGRID_ELEVATION_SHIFT;
        EXPECT_EQ(block & MAPGRID_COLLISION_MASK, 0);
        EXPECT(!elevation || !obj->elevation || elevation == obj->elevation);
        if (obj->flagId >= FLAG_ROGUE_TRAINER_START && obj->flagId <= FLAG_ROGUE_TRAINER_END)
        {
            u32 bit = 1u << (obj->flagId - FLAG_ROGUE_TRAINER_START);
            EXPECT_EQ(flags & bit, 0);
            flags |= bit;
        }
    }
    EXPECT_EQ(flags, (1u << trainers) - 1);

    if (id == MAP_ROGUE_ENCOUNTER_DRAGON_SPIRAL_TOWER)
    {
        // This is the only ledge that reaches the exit from the second room.
        EXPECT_EQ(RoomBehavior(layout, RoomBlock(layout, 48, 11)), MB_JUMP_SOUTH);
        EXPECT_EQ(RoomBlock(layout, 48, 12) & MAPGRID_COLLISION_MASK, 0);
    }
    for (i = 0; i < layout->width * layout->height; i++)
    {
        u32 behavior = RoomBehavior(layout, layout->map[i]);
        if (behavior >= MB_SPIN_RIGHT && behavior <= MB_SPIN_DOWN)
        {
            EXPECT(MetatileBehavior_IsForcedMovementTile(behavior));
            EXPECT_EQ(layout->map[i] & MAPGRID_COLLISION_MASK, 0);
            CheckSpinner(layout, i % layout->width, i / layout->width);
            count++;
        }
    }
    EXPECT_EQ(count, arrows);
}

TEST("Kleen encounters have valid warps, accessible objects and terminating spinner paths")
{
    CheckRoom(MAP_ROGUE_ENCOUNTER_BATTLE_TOWER, 6, 0);
    CheckRoom(MAP_ROGUE_ENCOUNTER_CHARGE_STONE_CAVE, ROGUE_MAX_ACTIVE_TRAINER_COUNT, 0);
    CheckRoom(MAP_ROGUE_ENCOUNTER_DRAGON_SPIRAL_TOWER, ROGUE_MAX_ACTIVE_TRAINER_COUNT, 0);
    CheckRoom(MAP_ROGUE_ENCOUNTER_POKE_BALL_FACTORY, ROGUE_MAX_ACTIVE_TRAINER_COUNT, 55);
    CheckRoom(MAP_ROGUE_ENCOUNTER_LYSANDRE_LABS, ROGUE_MAX_ACTIVE_TRAINER_COUNT, 34);
}
