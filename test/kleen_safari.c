#include "global.h"
#include "test/test.h"
#include "battle.h"
#include "battle_interface.h"
#include "event_data.h"
#include "decompress.h"
#include "graphics.h"
#include "item.h"
#include "malloc.h"
#include "rogue_save.h"
#include "rogue_safari.h"
#include "text.h"
#include "util.h"
#include "window.h"

TEST("Kleen Safari swapping to Cherish Ball and throwing one matches a fresh one-ball display")  /* SAFARI_SELECTION */
{
    const struct WindowTemplate windows[] = { DUMMY_WIN_TEMPLATE };
    const struct CompressedSpriteSheet sheet = { gHealthboxSafariGfx, 0x1000, TAG_HEALTHBOX_SAFARI_TILE };
    u8 trainer, box;
    u8 *gfx;
    u8 *snapshot = Alloc(sheet.size);
    SaveBlockRogue_ClearData();
    UpdateBagItemsPointers();
    FlagSet(FLAG_ROGUE_WILD_SAFARI);
    gBattleTypeFlags = BATTLE_TYPE_SAFARI;
    gBattlerPositions[0] = B_POSITION_PLAYER_LEFT;
    ResetSpriteData();
    FreeAllSpritePalettes();
    InitWindows(windows);
    SetDefaultFontsPointer();
    EXPECT(AddBagItem(ITEM_POKE_BALL, 6));
    EXPECT(AddBagItem(ITEM_CHERISH_BALL, 2));
    LoadCompressedSpriteSheet(&sheet);
    // On return from the bag the trainer already occupies sprite zero.
    trainer = CreateInvisibleSpriteWithCallback(SpriteCallbackDummy);
    box = CreateSafariPlayerHealthboxSprites();
    EXPECT_NE(trainer, box);
    gfx = (u8 *)OBJ_VRAM0 + gSprites[box].oam.tileNum * TILE_SIZE_4BPP;
    RogueSafari_SetActivePokeballType(ITEM_POKE_BALL);
    UpdateHealthboxAttribute(box, gPlayerParty, HEALTHBOX_SAFARI_ALL_TEXT);
    CpuCopy32(gfx, snapshot, sheet.size);
    RogueSafari_SetActivePokeballType(ITEM_CHERISH_BALL);
    UpdateHealthboxAttribute(box, gPlayerParty, HEALTHBOX_SAFARI_ALL_TEXT);
    EXPECT_NE(memcmp(gfx, snapshot, 0x200), 0);
    CpuCopy32(gfx, snapshot, sheet.size);
    // Reproduce the reported remnant of the previous count in the lower
    // left border, outside the tiles a count-only refresh normally touches.
    CpuCopy32(snapshot + 0xB00, gfx + 0x400, 4 * TILE_SIZE_4BPP);
    EXPECT_NE(memcmp(gfx, snapshot, sheet.size), 0);
    EXPECT(RemoveBagItem(ITEM_CHERISH_BALL, 1));
    UpdateHealthboxAttribute(box, gPlayerParty, HEALTHBOX_SAFARI_BALLS_TEXT);
    EXPECT_EQ(GetItemCountInBag(ITEM_CHERISH_BALL), 1);
    EXPECT_NE(memcmp(gfx + 0xA00, snapshot + 0xA00, 0x180), 0);
    CpuCopy32(gfx, snapshot, sheet.size);
    LZDecompressVram(sheet.data, gfx);
    UpdateHealthboxAttribute(box, gPlayerParty, HEALTHBOX_SAFARI_ALL_TEXT);
    EXPECT_EQ(memcmp(gfx, snapshot, sheet.size), 0);
    SetHealthboxSpriteVisible(box);
    EXPECT(gSprites[trainer].invisible);
    Free(snapshot);
    FreeAllWindowBuffers();
    ResetSpriteData();
    FlagClear(FLAG_ROGUE_WILD_SAFARI);
    gBattleTypeFlags = 0;
}
