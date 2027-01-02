#include "global.h"
#include "test/test.h"
#include "battle.h"
#include "battle_interface.h"
#include "event_data.h"
#include "decompress.h"
#include "graphics.h"
#include "item.h"
#include "item_menu.h"
#include "malloc.h"
#include "option_menu.h"
#include "rogue_save.h"
#include "rogue_gifts.h"
#include "rogue_safari.h"
#include "text.h"
#include "util.h"
#include "window.h"

extern void Rogue_AnyLegendsInSafari(void);
extern void Rogue_CheckSafariMonLikesPokeblock(void);
extern void Rogue_EnqueueSafariBattle(void);

static void InitSafariOffering(void)
{
    SaveBlockRogue_ClearData();
    UpdateBagItemsPointers();
    ClearBag();
    gSaveBlockPlayerPtr->developmentTools = 0;
    RogueSafari_EnqueueBattleMonByIndex(ROGUE_SAFARI_TOTAL_MONS);
    gSpecialVar_0x8008 = ROGUE_SAFARI_LEGENDS_START_INDEX;
    gSpecialVar_ItemId = ITEM_NONE;
}

TEST("Kleen Safari statue rejects cancellation, wrong type and insufficient stock and charges once")
{
    const u16 cost = ROGUE_SAFARI_LEGENDS_POKEBLOCK_COST;
    InitSafariOffering();
    Rogue_AnyLegendsInSafari();
    EXPECT(!gSpecialVar_Result);
    EXPECT_EQ(gSpecialVar_0x8009, cost);
    gRogueProgressPtr->safariMons[ROGUE_SAFARI_LEGENDS_START_INDEX].species = SPECIES_ARTICUNO;
    Rogue_AnyLegendsInSafari();
    EXPECT(gSpecialVar_Result);
    Rogue_EnqueueSafariBattle(); // cancelled Bag
    EXPECT_EQ(gSpecialVar_Result, SPECIES_NONE);
    EXPECT(AddBagItem(ITEM_POKEBLOCK_FIRE, cost));
    gSpecialVar_ItemId = ITEM_POKEBLOCK_FIRE;
    Rogue_EnqueueSafariBattle();
    EXPECT_EQ(GetItemCountInBag(ITEM_POKEBLOCK_FIRE), cost);
    EXPECT_EQ(gSpecialVar_Result, SPECIES_NONE);
    gSpecialVar_ItemId = ITEM_POKEBLOCK_ICE;
    Rogue_CheckSafariMonLikesPokeblock();
    EXPECT(gSpecialVar_Result);
    EXPECT(AddBagItem(ITEM_POKEBLOCK_ICE, cost - 1));
    Rogue_EnqueueSafariBattle();
    EXPECT_EQ(GetItemCountInBag(ITEM_POKEBLOCK_ICE), cost - 1);
    EXPECT_EQ(gSpecialVar_Result, SPECIES_NONE);
    EXPECT(!RogueSafari_GetPendingBattleMon());

    // Either type works. Merely checking a match or backing out of
    // confirmation must not spend any blocks. A repeated callback
    // after a successful reservation must not take another stack.
    EXPECT(AddBagItem(ITEM_POKEBLOCK_FLYING, cost * 2));
    gSpecialVar_ItemId = ITEM_POKEBLOCK_FLYING;
    Rogue_CheckSafariMonLikesPokeblock();
    EXPECT(gSpecialVar_Result);
    EXPECT_EQ(GetItemCountInBag(ITEM_POKEBLOCK_FLYING), cost * 2);
    Rogue_EnqueueSafariBattle();
    EXPECT_EQ(gSpecialVar_Result, SPECIES_ARTICUNO);
    EXPECT_EQ(RogueSafari_GetPendingBattleMonIdx(), ROGUE_SAFARI_LEGENDS_START_INDEX);
    Rogue_EnqueueSafariBattle();
    EXPECT_EQ(gSpecialVar_Result, SPECIES_NONE);
    EXPECT_EQ(GetItemCountInBag(ITEM_POKEBLOCK_FLYING), cost);
}

TEST("Kleen Safari statue matches the actual type of an Exotic legendary")
{
    InitSafariOffering();
    struct RogueSafariMon *entry = &gRogueProgressPtr->safariMons[ROGUE_SAFARI_LEGENDS_START_INDEX];
    entry->species = SPECIES_LUGIA;
    entry->customMonId = CUSTOM_MON_EXOTIC_LUGIA;
    gSpecialVar_ItemId = ITEM_POKEBLOCK_DARK;
    Rogue_CheckSafariMonLikesPokeblock();
    EXPECT(gSpecialVar_Result);
    gSpecialVar_ItemId = ITEM_POKEBLOCK_PSYCHIC;
    Rogue_CheckSafariMonLikesPokeblock();
    EXPECT(!gSpecialVar_Result);
    entry->customMonId = 0;
    Rogue_CheckSafariMonLikesPokeblock();
    EXPECT(gSpecialVar_Result);
}

TEST("Kleen Safari statue waiver is Debug only and regular encounters stay free")
{
    InitSafariOffering();
    gSaveBlockPlayerPtr->developmentTools = 0x80000007u;
    EXPECT(!FreeSafariLegendsEnabled());
    gSaveBlockPlayerPtr->developmentTools |= FREE_SAFARI_LEGENDS_BIT;
    Rogue_EnqueueSafariBattle(); // an empty legendary slot is never valid
    EXPECT(!RogueSafari_GetPendingBattleMon());
    gRogueProgressPtr->safariMons[ROGUE_SAFARI_LEGENDS_START_INDEX].species = SPECIES_ARTICUNO;
    Rogue_AnyLegendsInSafari();
    EXPECT_EQ(gSpecialVar_0x8009, CHEATS_AVAILABLE ? 0 : ROGUE_SAFARI_LEGENDS_POKEBLOCK_COST);
    Rogue_EnqueueSafariBattle();
    EXPECT_EQ(gSpecialVar_Result, CHEATS_AVAILABLE ? SPECIES_ARTICUNO : SPECIES_NONE);
    EXPECT_EQ(gSaveBlockPlayerPtr->developmentTools, 0x80000007u | FREE_SAFARI_LEGENDS_BIT);
    gSaveBlockPlayerPtr->developmentTools = 0;
    gSpecialVar_0x8008 = 0;
    gRogueProgressPtr->safariMons[0].species = SPECIES_EEVEE;
    Rogue_EnqueueSafariBattle();
    EXPECT_EQ(gSpecialVar_Result, SPECIES_EEVEE);
    EXPECT_EQ(RogueSafari_GetPendingBattleMonIdx(), 0);
}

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
