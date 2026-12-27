#ifndef GUARD_PACKED_OVERWORLD_H
#define GUARD_PACKED_OVERWORLD_H

// Kleen | Only the generated overworld Pokemon frame pointers are in
// this ROM range. Keep SpriteFrameImage.size in raw bytes for OBJ allocation.
// An ordinary sprite can start with any byte, so never guess from its data.
extern const u32 gPackedOverworldMons[];
extern const u32 gPackedOverworldMonsSize;

static inline bool32 IsPackedOverworldFrame(const void *src)
{
    return (u32)src - (u32)gPackedOverworldMons < gPackedOverworldMonsSize;
}

// The first word is the distance to a bank of 16-byte blocks. Each byte
// after it selects four consecutive rows within one 4bpp tile.
static inline const u32 *OverworldFrameBank(const u32 *frame)
{
    return frame + (frame[0] >> 2);
}

// The returned span stops at the next four-row boundary.
static inline const u32 *SpriteTileRows(const u32 *frame, u32 row)
{
    if (IsPackedOverworldFrame(frame))
    {
        const u8 *indices = (const u8 *)(frame + 1);
        return OverworldFrameBank(frame) + indices[row >> 2] * 4 + (row & 3);
    }
    return frame + row;
}

#endif
