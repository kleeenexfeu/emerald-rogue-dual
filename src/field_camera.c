#include "global.h"
#include "berry.h"
#include "bike.h"
#include "field_camera.h"
#include "field_player_avatar.h"
#include "fieldmap.h"
#include "event_object_movement.h"
#include "gpu_regs.h"
#include "menu.h"
#include "metatile_behavior.h"
#include "overworld.h"
#include "rotating_gate.h"
#include "sprite.h"
#include "text.h"

#include "rogue_controller.h"
#include "constants/metatile_labels.h"

extern const struct Tileset gTileset_General;
extern const struct Tileset gTileset_GeneralHub;

EWRAM_DATA bool8 gUnusedBikeCameraAheadPanback = FALSE;

struct FieldCameraOffset
{
    u8 xPixelOffset;
    u8 yPixelOffset;
    u8 xTileOffset;
    u8 yTileOffset;
    bool8 copyBGToVRAM;
};

static void RedrawMapSliceEast(struct FieldCameraOffset *, const struct MapLayout *);
static void RedrawMapSliceWest(struct FieldCameraOffset *, const struct MapLayout *);
static s32 MapPosToBgTilemapOffset(struct FieldCameraOffset *, s32, s32);
static void DrawWholeMapViewInternal(int, int, const struct MapLayout *);
static void DrawMetatileAt(const struct MapLayout *, u16, int, int);
static void DrawMetatile(s32, const u16 *, u16);
static void SetReflectionSurface(u32 offset, bool32 reflective, u32 layer);
static void CameraPanningCB_PanAhead(void);

// Kleen | Follow the same 16x16 ring of metatiles as the camera. A
// priority-3 reflection is naturally hidden by BG2 on normal ground.
// On covered or split ground, BG3 can show through gaps in the trim.
static EWRAM_DATA u16 sReflectiveRows[16] = {0};
static EWRAM_DATA u16 sExposedGroundRows[16] = {0};

static struct FieldCameraOffset sFieldCameraOffset;
static s16 sHorizontalCameraPan;
static s16 sVerticalCameraPan;
static bool8 sBikeCameraPanFlag;
static void (*sFieldCameraPanningCallback)(void);

struct CameraObject gFieldCamera;
u16 gTotalCameraPixelOffsetY;
u16 gTotalCameraPixelOffsetX;

static void ResetCameraOffset(struct FieldCameraOffset *cameraOffset)
{
    cameraOffset->xTileOffset = 0;
    cameraOffset->yTileOffset = 0;
    cameraOffset->xPixelOffset = 0;
    cameraOffset->yPixelOffset = 0;
    cameraOffset->copyBGToVRAM = TRUE;
}

static void AddCameraTileOffset(struct FieldCameraOffset *cameraOffset, u32 xOffset, u32 yOffset)
{
    cameraOffset->xTileOffset += xOffset;
    cameraOffset->xTileOffset %= 32;
    cameraOffset->yTileOffset += yOffset;
    cameraOffset->yTileOffset %= 32;
}

static void AddCameraPixelOffset(struct FieldCameraOffset *cameraOffset, u32 xOffset, u32 yOffset)
{
    cameraOffset->xPixelOffset += xOffset;
    cameraOffset->yPixelOffset += yOffset;
}

void ResetFieldCamera(void)
{
    ResetCameraOffset(&sFieldCameraOffset);
    memset(sReflectiveRows, 0, sizeof(sReflectiveRows));
    memset(sExposedGroundRows, 0, sizeof(sExposedGroundRows));
}

void FieldUpdateBgTilemapScroll(void)
{
    u32 r4, r5;
    r5 = sFieldCameraOffset.xPixelOffset + sHorizontalCameraPan;
    r4 = sVerticalCameraPan + sFieldCameraOffset.yPixelOffset + 8;

    SetGpuReg(REG_OFFSET_BG1HOFS, r5);
    SetGpuReg(REG_OFFSET_BG1VOFS, r4);
    SetGpuReg(REG_OFFSET_BG2HOFS, r5);
    SetGpuReg(REG_OFFSET_BG2VOFS, r4);
    SetGpuReg(REG_OFFSET_BG3HOFS, r5);
    SetGpuReg(REG_OFFSET_BG3VOFS, r4);
}

void GetCameraOffsetWithPan(s16 *x, s16 *y)
{
    *x = sFieldCameraOffset.xPixelOffset + sHorizontalCameraPan;
    *y = sFieldCameraOffset.yPixelOffset + sVerticalCameraPan + 8;
}

// Kleen | A whole view, a column, or an individual edit (including
// doors) can affect rows outside a pending horizontal strip.
static void ScheduleMapCopy(struct FieldCameraOffset *cameraOffset)
{
    ScheduleBgCopyTilemapToVram(1);
    ScheduleBgCopyTilemapToVram(2);
    ScheduleBgCopyTilemapToVram(3);
    cameraOffset->copyBGToVRAM = TRUE;
}

void DrawWholeMapView(void)
{
    DrawWholeMapViewInternal(gSaveBlockWorldPtr->pos.x, gSaveBlockWorldPtr->pos.y, gMapHeader.mapLayout);  /* FOUR_SAVE_BLOCKS */
    ScheduleMapCopy(&sFieldCameraOffset);
}

static void DrawWholeMapViewInternal(int x, int y, const struct MapLayout *mapLayout)
{
    u8 i;
    u8 j;
    u32 r6;
    u8 temp;

    for (i = 0; i < 32; i += 2)
    {
        temp = sFieldCameraOffset.yTileOffset + i;
        if (temp >= 32)
            temp -= 32;
        r6 = temp * 32;
        for (j = 0; j < 32; j += 2)
        {
            temp = sFieldCameraOffset.xTileOffset + j;
            if (temp >= 32)
                temp -= 32;
            DrawMetatileAt(mapLayout, r6 + temp, x + j / 2, y + i / 2);
        }
    }
}

static void RedrawMapSlicesForCameraUpdate(struct FieldCameraOffset *cameraOffset, int x, int y)
{
    const struct MapLayout *mapLayout = gMapHeader.mapLayout;

    if (x > 0)
        RedrawMapSliceWest(cameraOffset, mapLayout);
    if (x < 0)
        RedrawMapSliceEast(cameraOffset, mapLayout);
    if (y != 0)
    {
        // Kleen | One metatile row always occupies two contiguous tile
        // rows in the ring, even when it wraps from row 30 back to 0.
        u32 dy = y > 0 ? 14 : 0;
        u32 row = (cameraOffset->yTileOffset + 2 * dy) & 31;
        u32 i;
        for (i = 0; i < 16; ++i)
        {
            u32 col = (cameraOffset->xTileOffset + 2 * i) & 31;
            DrawMetatileAt(mapLayout, row * 32 + col, gSaveBlockWorldPtr->pos.x + i, gSaveBlockWorldPtr->pos.y + dy);
        }
        if (x == 0)
        {
            for (i = 1; i <= 3; ++i)
                ScheduleBgTilemapRowPairToVram(i, row);
            cameraOffset->copyBGToVRAM = TRUE;
            return;
        }
    }
    ScheduleMapCopy(cameraOffset);
}

static void RedrawMapSliceEast(struct FieldCameraOffset *cameraOffset, const struct MapLayout *mapLayout)
{
    u8 i;
    u8 temp;
    u32 r6 = cameraOffset->xTileOffset;

    for (i = 0; i < 32; i += 2)
    {
        temp = cameraOffset->yTileOffset + i;
        if (temp >= 32)
            temp -= 32;
        DrawMetatileAt(mapLayout, temp * 32 + r6, gSaveBlockWorldPtr->pos.x, gSaveBlockWorldPtr->pos.y + i / 2);  /* FOUR_SAVE_BLOCKS */
    }
}

static void RedrawMapSliceWest(struct FieldCameraOffset *cameraOffset, const struct MapLayout *mapLayout)
{
    u8 i;
    u8 temp;
    u8 r5 = cameraOffset->xTileOffset + 28;

    if (r5 >= 32)
        r5 -= 32;
    for (i = 0; i < 32; i += 2)
    {
        temp = cameraOffset->yTileOffset + i;
        if (temp >= 32)
            temp -= 32;
        DrawMetatileAt(mapLayout, temp * 32 + r5, gSaveBlockWorldPtr->pos.x + 14, gSaveBlockWorldPtr->pos.y + i / 2);
    }
}

void CurrentMapDrawMetatileAt(int x, int y)
{
    int offset = MapPosToBgTilemapOffset(&sFieldCameraOffset, x, y);

    if (offset >= 0)
    {
        DrawMetatileAt(gMapHeader.mapLayout, offset, x, y);
        ScheduleMapCopy(&sFieldCameraOffset);
    }
}

void DrawDoorMetatileAt(int x, int y, u16 *tiles)
{
    int offset = MapPosToBgTilemapOffset(&sFieldCameraOffset, x, y);

    if (offset >= 0)
    {
        SetReflectionSurface(offset, FALSE, METATILE_LAYER_TYPE_COVERED);
        DrawMetatile(METATILE_LAYER_TYPE_COVERED, tiles, offset);
        ScheduleMapCopy(&sFieldCameraOffset);
    }
}

static void SetReflectionSurface(u32 offset, bool32 reflective, u32 layer)
{
    u32 row = offset >> 6;
    u16 bit = 1 << ((offset & 31) >> 1);
    sReflectiveRows[row] &= ~bit;
    sExposedGroundRows[row] &= ~bit;
    if (reflective)
        sReflectiveRows[row] |= bit;
    else if (layer != METATILE_LAYER_TYPE_NORMAL)
        sExposedGroundRows[row] |= bit;
}

static void DrawMetatileAt(const struct MapLayout *mapLayout, u16 offset, int x, int y)
{
    u16 metatileId = MapGridGetMetatileIdAt(x, y);
    // Kleen | A scrolling strip draws 16 metatiles on the step that can
    // also spawn a wild mon. Read each cell and its attributes just once.
    u16 attributes = GetMetatileDrawAttributesById(metatileId);
    u8 behavior = attributes & METATILE_ATTR_BEHAVIOR_MASK;
    const u16 *metatiles;

    if (metatileId > NUM_METATILES_TOTAL)
        metatileId = 0;
    if (metatileId < NUM_METATILES_IN_PRIMARY)
        metatiles = mapLayout->primaryTileset->metatiles;
    else
    {
        metatiles = Rogue_ModifyOverworldTileset(mapLayout->secondaryTileset)->metatiles;
        metatileId -= NUM_METATILES_IN_PRIMARY;
    }
    // Kleen | The grass tiles use transparent gaps on BG2. A priority-3
    // actor can show through them before BG3 supplies the ground. Keep
    // the original BG1 tree caps on mixed grass and tree metatiles.
    if (MetatileBehavior_IsPokeGrass(behavior)
     && (mapLayout->primaryTileset == &gTileset_General || mapLayout->primaryTileset == &gTileset_GeneralHub))
    {
        const u16 *ground = mapLayout->primaryTileset->metatiles + METATILE_General_Grass * NUM_TILES_PER_METATILE;
        bool32 behind = MetatileBehavior_IsLongGrass(behavior)
                     && MapGridGetMetatileIdAt(x, y - 1) == METATILE_General_LongGrass;
        const u16 *tiles = metatiles + metatileId * NUM_TILES_PER_METATILE;
        // Mark exposed ground so shoreline reflections cannot leak through.
        SetReflectionSurface(offset, FALSE, METATILE_LAYER_TYPE_COVERED);
        DrawMetatile(METATILE_LAYER_TYPE_NORMAL, tiles, offset);
        // Inside a field, stagger the previous row's lower leaves behind
        // the tips. Their clear pixels must not line up with the foreground.
        gOverworldTilemapBuffer_Bg3[offset] = behind ? tiles[2] ^ 0x400 : ground[0];
        gOverworldTilemapBuffer_Bg3[offset + 1] = behind ? tiles[3] : ground[1];
        gOverworldTilemapBuffer_Bg3[offset + 32] = ground[2];
        gOverworldTilemapBuffer_Bg3[offset + 33] = ground[3];
        return;
    }
    u32 layer = (attributes & METATILE_ATTR_LAYER_MASK) >> METATILE_ATTR_LAYER_SHIFT;
    // Kleen | A hopping wild mon lifts its priority-3 feet one pixel
    // above the blades. Put the opaque grass floor there on BG3 so it
    // cannot cut a line across the sprite. Do this once per map tile
    // instead of copying a frame for every mon along a straight edge.
    if (metatileId == METATILE_General_Grass
        && (mapLayout->primaryTileset == &gTileset_General || mapLayout->primaryTileset == &gTileset_GeneralHub)
        && metatiles == mapLayout->primaryTileset->metatiles
        && MapGridGetMetatileIdAt(x, y + 1) == METATILE_General_LongGrass)
        layer = METATILE_LAYER_TYPE_SPLIT;

    SetReflectionSurface(offset, MetatileBehavior_IsReflective(behavior), layer);
    DrawMetatile(layer, metatiles + metatileId * NUM_TILES_PER_METATILE, offset);
}

static void DrawMetatile(s32 metatileLayerType, const u16 *tiles, u16 offset)
{
    u16 *lower, *upper, *empty;
    u16 fill = 0;

    // Kleen | Select the three destinations once per cell. The two
    // art layers always have the same 2x2 layout, including door tiles.
    switch (metatileLayerType)
    {
    case METATILE_LAYER_TYPE_SPLIT:
        lower = gOverworldTilemapBuffer_Bg3 + offset;
        upper = gOverworldTilemapBuffer_Bg1 + offset;
        empty = gOverworldTilemapBuffer_Bg2 + offset;
        break;
    case METATILE_LAYER_TYPE_COVERED:
        lower = gOverworldTilemapBuffer_Bg3 + offset;
        upper = gOverworldTilemapBuffer_Bg2 + offset;
        empty = gOverworldTilemapBuffer_Bg1 + offset;
        break;
    case METATILE_LAYER_TYPE_NORMAL:
        lower = gOverworldTilemapBuffer_Bg2 + offset;
        upper = gOverworldTilemapBuffer_Bg1 + offset;
        empty = gOverworldTilemapBuffer_Bg3 + offset;
        fill = 0x3014;
        break;
    default:
        return;
    }

    lower[0] = tiles[0];
    lower[1] = tiles[1];
    lower[32] = tiles[2];
    lower[33] = tiles[3];
    upper[0] = tiles[4];
    upper[1] = tiles[5];
    upper[32] = tiles[6];
    upper[33] = tiles[7];
    empty[0] = empty[1] = empty[32] = empty[33] = fill;
}

static s32 MapPosToBgTilemapOffset(struct FieldCameraOffset *cameraOffset, s32 x, s32 y)
{
    x -= gSaveBlockWorldPtr->pos.x;  /* FOUR_SAVE_BLOCKS */
    x *= 2;
    if (x >= 32 || x < 0)
        return -1;
    x = x + cameraOffset->xTileOffset;
    if (x >= 32)
        x -= 32;

    y = (y - gSaveBlockWorldPtr->pos.y) * 2;
    if (y >= 32 || y < 0)
        return -1;
    y = y + cameraOffset->yTileOffset;
    if (y >= 32)
        y -= 32;

    return y * 32 + x;
}

static void CameraUpdateCallback(struct CameraObject *fieldCamera)
{
    if (fieldCamera->spriteId != 0)
    {
        fieldCamera->movementSpeedX = gSprites[fieldCamera->spriteId].data[2];
        fieldCamera->movementSpeedY = gSprites[fieldCamera->spriteId].data[3];
    }
}

void ResetCameraUpdateInfo(void)
{
    gFieldCamera.movementSpeedX = 0;
    gFieldCamera.movementSpeedY = 0;
    gFieldCamera.x = 0;
    gFieldCamera.y = 0;
    gFieldCamera.spriteId = 0;
    gFieldCamera.callback = NULL;
}

u32 InitCameraUpdateCallback(u8 trackedSpriteId)
{
    if (gFieldCamera.spriteId != 0)
        DestroySprite(&gSprites[gFieldCamera.spriteId]);
    gFieldCamera.spriteId = AddCameraObject(trackedSpriteId);
    gFieldCamera.callback = CameraUpdateCallback;
    return 0;
}

void CameraUpdate(void)
{
    int deltaX;
    int deltaY;
    int curMovementOffsetY;
    int curMovementOffsetX;
    int movementSpeedX;
    int movementSpeedY;

    if (gFieldCamera.callback != NULL)
        gFieldCamera.callback(&gFieldCamera);
    movementSpeedX = gFieldCamera.movementSpeedX;
    movementSpeedY = gFieldCamera.movementSpeedY;
    deltaX = 0;
    deltaY = 0;
    curMovementOffsetX = gFieldCamera.x;
    curMovementOffsetY = gFieldCamera.y;


    if (curMovementOffsetX == 0 && movementSpeedX != 0)
    {
        if (movementSpeedX > 0)
            deltaX = 1;
        else
            deltaX = -1;
    }
    if (curMovementOffsetY == 0 && movementSpeedY != 0)
    {
        if (movementSpeedY > 0)
            deltaY = 1;
        else
            deltaY = -1;
    }
    if (curMovementOffsetX != 0 && curMovementOffsetX == -movementSpeedX)
    {
        if (movementSpeedX > 0)
            deltaX = 1;
        else
            deltaX = -1;
    }
    if (curMovementOffsetY != 0 && curMovementOffsetY == -movementSpeedY)
    {
        if (movementSpeedY > 0)
            deltaX = 1;
        else
            deltaX = -1;
    }

    gFieldCamera.x += movementSpeedX;
    gFieldCamera.x %= 16;
    gFieldCamera.y += movementSpeedY;
    gFieldCamera.y %= 16;

    if (deltaX != 0 || deltaY != 0)
    {
        CameraMove(deltaX, deltaY);
        UpdateObjectEventsForCameraUpdate(deltaX, deltaY);
        RotatingGatePuzzleCameraUpdate(deltaX, deltaY);
        SetBerryTreesSeen();
        AddCameraTileOffset(&sFieldCameraOffset, deltaX * 2, deltaY * 2);
        RedrawMapSlicesForCameraUpdate(&sFieldCameraOffset, deltaX * 2, deltaY * 2);
    }

    AddCameraPixelOffset(&sFieldCameraOffset, movementSpeedX, movementSpeedY);
    gTotalCameraPixelOffsetX -= movementSpeedX;
    gTotalCameraPixelOffsetY -= movementSpeedY;
}

void MoveCameraAndRedrawMap(int deltaX, int deltaY) //unused
{
    CameraMove(deltaX, deltaY);
    UpdateObjectEventsForCameraUpdate(deltaX, deltaY);
    DrawWholeMapView();
    gTotalCameraPixelOffsetX -= deltaX * 16;
    gTotalCameraPixelOffsetY -= deltaY * 16;
}

void SetCameraPanningCallback(void (*callback)(void))
{
    sFieldCameraPanningCallback = callback;
}

void SetCameraPanning(s16 horizontal, s16 vertical)
{
    sHorizontalCameraPan = horizontal;
    sVerticalCameraPan = vertical + 32;
}

void InstallCameraPanAheadCallback(void)
{
    sFieldCameraPanningCallback = CameraPanningCB_PanAhead;
    sBikeCameraPanFlag = FALSE;
    sHorizontalCameraPan = 0;
    sVerticalCameraPan = 32;
}

void UpdateCameraPanning(void)
{
    if (sFieldCameraPanningCallback != NULL)
        sFieldCameraPanningCallback();
    //Update sprite offset of overworld objects
    gSpriteCoordOffsetX = gTotalCameraPixelOffsetX - sHorizontalCameraPan;
    gSpriteCoordOffsetY = gTotalCameraPixelOffsetY - sVerticalCameraPan - 8;
}

static void CameraPanningCB_PanAhead(void)
{
    u8 var;

    if (gUnusedBikeCameraAheadPanback == FALSE)
    {
        InstallCameraPanAheadCallback();
    }
    else
    {
        // this code is never reached
        if (gPlayerAvatar.tileTransitionState == T_TILE_TRANSITION)
        {
            sBikeCameraPanFlag ^= 1;
            if (sBikeCameraPanFlag == FALSE)
                return;
        }
        else
        {
            sBikeCameraPanFlag = FALSE;
        }

        var = GetPlayerMovementDirection();
        if (var == 2)
        {
            if (sVerticalCameraPan > -8)
                sVerticalCameraPan -= 2;
        }
        else if (var == 1)
        {
            if (sVerticalCameraPan < 72)
                sVerticalCameraPan += 2;
        }
        else if (sVerticalCameraPan < 32)
        {
            sVerticalCameraPan += 2;
        }
        else if (sVerticalCameraPan > 32)
        {
            sVerticalCameraPan -= 2;
        }
    }
}

// Kleen | Convert a screen interval to the source texels sampled by the
// reflection. The water ripple scales X around the centre and flips Y.
// Include both ends even if two neighbouring pixels sample the same texel.
static void ReflectionSpan(s32 *lo, s32 *hi, s32 size, s32 scale)
{
    s32 a = size / 2 + (((*lo - size / 2) * scale) >> 8);
    s32 b = size / 2 + (((*hi - 1 - size / 2) * scale) >> 8);
    *lo = max(0, min(a, b));
    *hi = min(size, max(a, b) + 1);
}

// A 4bpp tile row occupies exactly one word. Clear only the nibbles
// behind dry ground, keeping the rest of the same tile visible in water.
static void ClearReflectionRect(u32 *tiles, s32 width, s32 x0, s32 y0, s32 x1, s32 y1)
{
    s32 x, y;
    if (x0 >= x1 || y0 >= y1)
        return;
    for (x = x0 & ~7; x < x1; x += 8)
    {
        u32 mask = (0xFFFFFFFFu << (max(0, x0 - x) * 4))
                 & (0xFFFFFFFFu >> (max(0, x + 8 - x1) * 4));
        // Kleen | Whole rows can be cleared without reading OBJ VRAM.
        // Partial columns still share a word with the visible ripple.
        y = y0;
        while (y < y1)
        {
            u32 *line = tiles + (y >> 3) * width + x + (y & 7);
            s32 count = min(8 - (y & 7), y1 - y);
            y += count;
            if (mask == 0xFFFFFFFFu)
            {
                if (count == 8)
                {
                    line[0] = line[1] = line[2] = line[3] = 0;
                    line[4] = line[5] = line[6] = line[7] = 0;
                }
                else
                    while (count--)
                        *line++ = 0;
            }
            else
            {
                // A vertical edge usually spans one or two entire tiles.
                while (count >= 4)
                {
                    line[0] &= ~mask;
                    line[1] &= ~mask;
                    line[2] &= ~mask;
                    line[3] &= ~mask;
                    line += 4;
                    count -= 4;
                }
                while (count--)
                    *line++ &= ~mask;
            }
        }
    }
}

void ClipFieldReflection(struct Sprite *sprite, s32 dx, s32 dy)
{
    s32 width = -2 * sprite->centerToCornerVecX;
    s32 height = -2 * sprite->centerToCornerVecY;
    s32 left = sprite->x + sprite->x2 + dx - width / 2;
    s32 top = sprite->y + sprite->y2 + dy - height / 2;
    s32 right = left + width, bottom = top + height;
    s32 x, y, tile;
    u16 columns = 0, water = 0;
    u32 surface = 0;
    const struct OamMatrix *matrix = sprite->oam.affineMode == ST_OAM_AFFINE_NORMAL
        ? &gOamMatrices[sprite->oam.matrixNum] : NULL;

    for (x = left >> 4; x <= (right - 1) >> 4; ++x)
        columns |= 1 << (x & 15);
    for (y = top >> 4; y <= (bottom - 1) >> 4; ++y)
    {
        u32 row = sExposedGroundRows[y & 15] & columns;
        water |= sReflectiveRows[y & 15];
        // Kleen | A 64px image covers at most five columns by five
        // rows. Pack the exact dry cells relative to the sprite, including
        // column 15 wrapping to 0. No map identity or timer is needed.
        surface = (surface << 5) | (((row | (row << 16)) >> ((left >> 4) & 15)) & 31);
    }

    // Most of the time the original shared frame is already correct.
    if (!surface)
        return;
    if (!(columns & water) || width <= 0 || height <= 0 || width > 64 || height > 64
        || sprite->oam.bpp != ST_OAM_4BPP)
    {
        sprite->invisible = TRUE;
        return;
    }
    if (matrix && matrix->d == -256 && sprite->images && !(width & 7)
     && abs(abs(matrix->a) - 256) <= 7)
    {
        // Kleen | A texel is at most 32px from centre. A deviation of
        // 1..7 from unity displaces it by less than one pixel, so all
        // scales on the same side of unity have identical integer spans.
        // Store direction, scale class, tile width and within-cell X/Y
        // in 16 bits. The tile count determines height. Render with the
        // original matrix and take the uncached path for other transforms.
        s32 delta = abs(matrix->a) - 256;
        u32 scaleClass = delta < 0 ? 1 : delta > 0 ? 2 : 0;
        u16 transform = ((matrix->a < 0) << 15) | (scaleClass << 12)
                      | ((width / 8) << 8) | ((top & 15) << 4) | (left & 15);
        bool32 reused;
        tile = CopyReflectionTilesForFrame(sprite->oam.tileNum, width * height / 64, surface, transform, &reused);
        if (reused)
        {
            sprite->oam.tileNum = tile;
            return;
        }
    }
    else
        tile = CopySpriteTilesForFrame(sprite->oam.tileNum, width * height / 64);
    if (tile < 0)
    {
        // Under tile pressure drop just this reflection, never a real actor.
        sprite->invisible = TRUE;
        return;
    }

    sprite->oam.tileNum = tile;
    for (y = top >> 4; y <= (bottom - 1) >> 4; ++y)
    {
        u16 dry = sExposedGroundRows[y & 15] & columns;
        s32 y0, y1;
        if (!dry)
            continue;
        y0 = max(0, y * 16 - top);
        y1 = min(height, (y + 1) * 16 - top);
        if (matrix)
        {
            // The inverted affine sample at screen row 0 is outside
            // the source. Keep that one-row offset at every dry edge.
            if (matrix->d == -256)
            {
                s32 oldY = y0;
                y0 = height - y1 + 1;
                y1 = min(height, height - oldY + 1);
            }
            else
                ReflectionSpan(&y0, &y1, height, matrix->d);
        }
        else if (sprite->oam.matrixNum & ST_OAM_VFLIP)
        {
            s32 oldY = y0;
            y0 = height - y1;
            y1 = height - oldY;
        }
        for (x = left >> 4; x <= (right - 1) >> 4; ++x)
        {
            s32 x0, x1;
            if (!(dry & (1 << (x & 15))))
                continue;
            x0 = max(0, x * 16 - left);
            // Kleen | Clip each continuous run of exposed ground once.
            // Test adjacency in screen space, including across ring column
            // 15. The same transform then handles either ripple direction.
            while (x < (right - 1) >> 4 && (dry & (1 << ((x + 1) & 15))))
                ++x;
            x1 = min(width, (x + 1) * 16 - left);
            if (matrix)
                ReflectionSpan(&x0, &x1, width, matrix->a);
            else if (sprite->oam.matrixNum & ST_OAM_HFLIP)
            {
                s32 oldX = x0;
                x0 = width - x1;
                x1 = width - oldX;
            }
            ClearReflectionRect((u32 *)OBJ_VRAM0 + tile * 8, width, x0, y0, x1, y1);
        }
    }
}
