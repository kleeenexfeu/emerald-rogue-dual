#include "global.h"
#include "test/test.h"
#include "party_menu.h"
#include "item_icon.h"
#include "decompress.h"
#include "constants/party_menu.h"

extern void TestInitPartyItemPreview(u8 *markers);
extern u8 TestUpdatePartyItemPreview(void);
extern void TestClosePartyItemPreview(void);

static u8 CheckIcon(u16 item)
{
    u32 pixels[0x120 / 4];
    u32 row;
    u8 id = TestUpdatePartyItemPreview();
    EXPECT(id < MAX_SPRITES);
    EXPECT(gSprites[id].inUse && !gSprites[id].invisible);
    LZDecompressWram(GetItemIconPicOrPalette(item, 0), pixels);
    for (row = 0; row < 3; row++)
        EXPECT_EQ(memcmp((u8 *)OBJ_VRAM0 + gSprites[id].oam.tileNum * 32 + row * 128,
                         pixels + row * 24, 96), 0);
    return id;
}

TEST("Kleen party cursor draws the actual item, restores badges and releases graphics")
{
    u8 markers[PARTY_SIZE];
    u8 id;
    u16 tag;
    u16 items[] = { ITEM_FLAME_ORB, ITEM_AIR_BALLOON, ITEM_NONE };
    u32 i;

    ResetSpriteData();
    FreeAllSpritePalettes();
    ZeroPlayerPartyMons();
    for (i = 0; i < ARRAY_COUNT(items); i++)
    {
        gPlayerParty[i].box.species = SPECIES_GENGAR;
        SetMonData(&gPlayerParty[i], MON_DATA_HELD_ITEM, &items[i]);
    }
    TestInitPartyItemPreview(markers);
    EXPECT_EQ(gPlayerPartyCount, ARRAY_COUNT(items));
    id = CheckIcon(ITEM_FLAME_ORB);
    tag = GetSpriteTileTagByTileStart(gSprites[id].oam.tileNum);
    EXPECT_NE(tag, TAG_NONE);
    EXPECT_EQ(TestUpdatePartyItemPreview(), id);
    EXPECT(gSprites[markers[0]].invisible && !gSprites[markers[1]].invisible);

    gPartyMenu.slotId = 1;
    CheckIcon(ITEM_AIR_BALLOON);
    EXPECT(!gSprites[markers[0]].invisible && gSprites[markers[1]].invisible);
    gPartyMenu.slotId = 2;
    EXPECT_EQ(TestUpdatePartyItemPreview(), SPRITE_NONE);
    EXPECT(!gSprites[markers[1]].invisible && gSprites[markers[2]].invisible);
    gPartyMenu.action = PARTY_ACTION_SWITCH;
    gPartyMenu.slotId2 = 0;
    CheckIcon(ITEM_FLAME_ORB);
    SetMonData(&gPlayerParty[0], MON_DATA_HELD_ITEM, &items[2]);
    EXPECT_EQ(TestUpdatePartyItemPreview(), SPRITE_NONE);
    EXPECT(gSprites[markers[0]].invisible);
    gPartyMenu.slotId2 = PARTY_SIZE + 1;
    EXPECT_EQ(TestUpdatePartyItemPreview(), SPRITE_NONE);
    gPartyMenu.slotId2 = 1;
    CheckIcon(ITEM_AIR_BALLOON);
    TestClosePartyItemPreview();
    EXPECT_EQ(GetSpriteTileStartByTag(tag), TAG_NONE);
    EXPECT_EQ(IndexOfSpritePaletteTag(tag), 0xFF);
}
