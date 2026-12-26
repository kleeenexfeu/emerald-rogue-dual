#include "global.h"
#include "data.h"
#include "pokemon_icon.h"
#include "decoration.h"
#include "battle_main.h"
#include "item.h"
#include "pokeball.h"
#include "rogue.h"

// The purpose of this struct is for outside applications to be
// able to access parts of the ROM or its save file, like a public API.
// In vanilla, it was used by Colosseum and XD to access pokemon graphics.
//
// If this struct is rearranged in any way, it defeats the purpose of
// having it at all. Applications like PKHex or streaming HUDs may find
// these values useful, so there's some potential benefit to keeping it.
// If there's a compilation problem below, just comment out the assignment
// instead of changing this struct.
struct GFRomHeader
{
    u32 version;
    u32 language;
    u8 gameName[32];
    const struct CompressedSpriteSheet * monFrontPics;
    const struct CompressedSpriteSheet * monBackPics;
    const struct CompressedSpritePalette * monNormalPalettes;
    const struct CompressedSpritePalette * monShinyPalettes;
    const u8 *const * monIcons;
    const u8 *monIconPaletteIds;
    const struct SpritePalette * monIconPalettes;
    const u8 (* monSpeciesNames)[];
    const u8 (* moveNames)[];
    const struct Decoration * decorations;
    u32 flagsOffset;
    u32 varsOffset;
    u32 pokedexOffset;
    u32 seen1Offset;
    u32 seen2Offset;
    u32 pokedexVar;
    u32 pokedexFlag;
    u32 mysteryEventFlag;
    u32 pokedexCount;
    u8 playerNameLength;
    u8 trainerNameLength;
    u8 pokemonNameLength1;
    u8 pokemonNameLength2;
#if 1
    u32 rogueAssistantHandshake1;
    const struct RogueAssistantHeader * rogueAssistantHeader;
    u32 rogueAssistantHandshake2;
#else
    // Chuck these out!
    u8 unk5;
    u8 unk6;
    u8 unk7;
    u8 unk8;

    u8 unk9;
    u8 unk10;
    u8 unk11;
    u8 unk12;

    u8 unk13;
    u8 unk14;
    u8 unk15;
    u8 unk16;
#endif
    u8 unk17;
    u32 saveBlockPlayerSize;  /* FOUR_SAVE_BLOCKS */
    u32 saveBlockWorldSize;
    u32 partyCountOffset;
    u32 partyOffset;
    u32 warpFlagsOffset;
    u32 trainerIdOffset;
    u32 playerNameOffset;
    u32 playerGenderOffset;
    u32 frontierStatusOffset;
    u32 frontierStatusOffset2;
    u32 externalEventFlagsOffset;
    u32 externalEventDataOffset;
    u32 unk18;
    const struct SpeciesInfo * speciesInfo;
    const u8 (* abilityNames)[];
    const u8 *const * abilityDescriptions;
    const struct Item * items;
    const struct BattleMove * moves;
    const struct CompressedSpriteSheet * ballGfx;
    const struct CompressedSpritePalette * ballPalettes;
    u32 gcnLinkFlagsOffset;
    u32 gameClearFlag;
    u32 ribbonFlag;
    u8 bagCountItems;
    u8 bagCountKeyItems;
    u8 bagCountPokeballs;
    u8 bagCountTMHMs;
    u8 bagCountBerries;
    u8 pcItemsCount;
    u32 pcItemsOffset;
    u32 giftRibbonsOffset;
    u32 enigmaBerryOffset;
    u32 enigmaBerrySize;
    const u8 *moveDescriptions;
    u32 unk20;
};

// This seems to need to be in the text section for some reason.
// To avoid a changed section attributes warning it's put in a special .text.consts section.
__attribute__((section(".text.consts")))
static const struct GFRomHeader sGFRomHeader = {
    .version = GAME_VERSION,
    .language = GAME_LANGUAGE,
    .gameName = "pokemon emerald rogue version",
    //.monFrontPics = gMonFrontPicTable, // Handled in gSpeciesInfo
    //.monBackPics = gMonBackPicTable, // Handled in gSpeciesInfo
    //.monNormalPalettes = gMonPaletteTable, // Handled in gSpeciesInfo
    //.monShinyPalettes = gMonShinyPaletteTable, // Handled in gSpeciesInfo
    //.monIcons = gMonIconTable,
    //.monIconPaletteIds = gMonIconPaletteIndices,
    .monIconPalettes = gMonIconPaletteTable,
    //.monSpeciesNames = gSpeciesNames, // Handled in gSpeciesInfo
    .moveNames = gMoveNames,
    .decorations = NULL,
    .flagsOffset = offsetof(struct SaveBlockWorld, flags),  /* FOUR_SAVE_BLOCKS */
    .varsOffset = offsetof(struct SaveBlockWorld, vars),
    .pokedexOffset = offsetof(struct SaveBlockPlayer, pokedex),
    .seen1Offset = offsetof(struct SaveBlockWorld, pokedexBitFlags1),
    .seen2Offset = offsetof(struct SaveBlockWorld, pokedexBitFlags2),
    .pokedexVar = VAR_NATIONAL_DEX - VARS_START,
    .pokedexFlag = FLAG_RECEIVED_POKEDEX_FROM_BIRCH,
    .mysteryEventFlag = FLAG_SYS_MYSTERY_EVENT_ENABLE,
    .pokedexCount = NATIONAL_DEX_COUNT,
    .playerNameLength = PLAYER_NAME_LENGTH,
    .trainerNameLength = TRAINER_NAME_LENGTH,
    .pokemonNameLength1 = POKEMON_NAME_LENGTH,
    .pokemonNameLength2 = POKEMON_NAME_LENGTH,
#if 1
    .rogueAssistantHandshake1 = 20012,
    .rogueAssistantHeader = &gRogueAssistantHeader,
    .rogueAssistantHandshake2 = 30035,
#else
    // Two of the below 12s are likely move/ability name length, given their presence in this header
    .unk5 = 12,
    .unk6 = 12,
    .unk7 = 6,
    .unk8 = 12,
    .unk9 = 6,
    .unk10 = 16,
    .unk11 = 18,
    .unk12 = 12,
    .unk13 = 15,
    .unk14 = 11,
    .unk15 = 1,
    .unk16 = 8,
#endif
    .unk17 = 12,
    .saveBlockPlayerSize = sizeof(struct SaveBlockPlayer),  /* FOUR_SAVE_BLOCKS */
    .saveBlockWorldSize = sizeof(struct SaveBlockWorld),
    .partyCountOffset = offsetof(struct SaveBlockWorld, playerPartyCount),
    .partyOffset = offsetof(struct SaveBlockWorld, playerParty),
    .warpFlagsOffset = offsetof(struct SaveBlockPlayer, specialSaveWarpFlags),
    .trainerIdOffset = offsetof(struct SaveBlockPlayer, playerTrainerId),
    .playerNameOffset = offsetof(struct SaveBlockPlayer, playerName),
    .playerGenderOffset = offsetof(struct SaveBlockPlayer, playerGender),
    .frontierStatusOffset = offsetof(struct SaveBlockPlayer, frontier.challengeStatus),
    .frontierStatusOffset2 = offsetof(struct SaveBlockPlayer, frontier.challengeStatus),
    .externalEventFlagsOffset = 0,
    .externalEventDataOffset = 0,
    .unk18 = 0x00000000,
    .speciesInfo = gSpeciesInfo,
    .abilityNames = gAbilityNames,
    .abilityDescriptions = gAbilityDescriptionPointers,
    .items = gItems,
    .moves = gBattleMoves,
    .ballGfx = gBallSpriteSheets,
    .ballPalettes = gBallSpritePalettes,
    .gcnLinkFlagsOffset = 0, //offsetof(struct SaveBlockPlayer, gcnLinkFlags),
    .gameClearFlag = FLAG_SYS_GAME_CLEAR,
    .ribbonFlag = FLAG_SYS_RIBBON_GET,
    .bagCountItems = 0,//BAG_ITEMS_COUNT,
    .bagCountKeyItems = 0,//BAG_KEYITEMS_COUNT,
    .bagCountPokeballs = 0,//BAG_POKEBALLS_COUNT,
    .bagCountTMHMs = 0,//BAG_TMHM_COUNT,
    .bagCountBerries = 0,//BAG_BERRIES_COUNT,
    .pcItemsCount = PC_ITEMS_COUNT,
    .pcItemsOffset = offsetof(struct SaveBlockWorld, pcItems),  /* FOUR_SAVE_BLOCKS */
    .giftRibbonsOffset = offsetof(struct SaveBlockWorld, giftRibbons),
    .enigmaBerryOffset = 0,  /* BAG_POKEBLOCKS */
    .enigmaBerrySize = 0,
    .moveDescriptions = NULL,
    .unk20 = 0x00000000, // 0xFFFFFFFF in FRLG
};
