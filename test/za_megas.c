#include "global.h"
#include "battle.h"
#include "test/test.h"
#include "pokemon_icon.h"
#include "rogue_baked.h"
#include "battle_util.h"
#include "constants/abilities.h"
#include "constants/form_change_types.h"
#include "constants/moves.h"
#include "pokedex.h"
#include "pokemon_summary_screen.h"

TEST("ZA Mega Dragonize and Fire Mane apply their own power and type changes")  /* DRAGONIZE_CONVERSION FIRE_MANE_BOOST MEGA_ROSTER */
{
    struct Pokemon mon = {0};
    mon.box.species = SPECIES_FERALIGATR_MEGA;
    EXPECT_EQ(GetMonMoveType(&mon, MOVE_TACKLE), TYPE_DRAGON);
    EXPECT_EQ(GetMonMovePower(&mon, MOVE_TACKLE, 40), 48);
    EXPECT_EQ(GetMonMovePower(&mon, MOVE_DRAGON_CLAW, 80), 80);
    mon.box.species = SPECIES_PYROAR_MEGA;
    EXPECT_EQ(GetMonMovePower(&mon, MOVE_EMBER, 40), 60);
    EXPECT_EQ(GetMonMovePower(&mon, MOVE_TACKLE, 40), 40);
}

TEST("ZA Mega Floettite can change Red Flower into Eternal Flower and back outside battle")  /* FLOETTE_SWITCH MEGA_ROSTER */
{
    struct Pokemon mon = {0};
    mon.box.species = SPECIES_FLOETTE_RED_FLOWER;
    EXPECT_EQ(GetFormChangeTargetSpecies(&mon, FORM_CHANGE_ITEM_USE, ITEM_FLOETTITE), SPECIES_FLOETTE_ETERNAL_FLOWER);
    mon.box.species = SPECIES_FLOETTE_ETERNAL_FLOWER;
    EXPECT_EQ(GetFormChangeTargetSpecies(&mon, FORM_CHANGE_ITEM_USE, ITEM_FLOETTITE), SPECIES_FLOETTE_RED_FLOWER);
}

TEST("ZA Mega dex flags cross the original two planes without overwriting existing Pokemon or daycare")  /* DAYCARE_EXCHANGE MEGA_ROSTER */
{
    u32 i;
    u8 *daycare = (u8 *)&gSaveBlockWorldPtr->daycare;  /* DAYCARE_EXCHANGE FOUR_SAVE_BLOCKS */
    daycare[0] = 0xA5;
    GetSetPokedexSpeciesFlag(SPECIES_KYUREM_COMPLETE, FLAG_SET_SEEN);  /* COMPLETE_KYUREM */
    for (i = SPECIES_CLEFABLE_MEGA; i < NUM_SPECIES; ++i) {
        EXPECT(!GetSetPokedexSpeciesFlag(i, FLAG_GET_SEEN));
        GetSetPokedexSpeciesFlag(i, FLAG_SET_CAUGHT_SHINY);
    }
    for (i = SPECIES_CLEFABLE_MEGA; i < NUM_SPECIES; ++i)
        EXPECT(GetSetPokedexSpeciesFlag(i, FLAG_GET_CAUGHT_SHINY));
    EXPECT(GetSetPokedexSpeciesFlag(SPECIES_KYUREM_COMPLETE, FLAG_GET_SEEN));  /* COMPLETE_KYUREM */
    EXPECT(!GetSetPokedexSpeciesFlag(SPECIES_KYUREM_COMPLETE, FLAG_GET_CAUGHT));  /* COMPLETE_KYUREM */
    EXPECT(!GetSetPokedexSpeciesFlag(NUM_SPECIES, FLAG_GET_SEEN));
    EXPECT_EQ(gSaveBlockWorldPtr->pokedexBitFlags2[0], 0);
    EXPECT_EQ(daycare[0], 0xA5);
}

TEST("ZA Mega graphics include all 35 shiny form icons and 45 separate stone graphics")  /* MEGA_ROSTER */
{
    u32 count = 0;
    for (u32 species = SPECIES_CLEFABLE_MEGA; species <= SPECIES_GLIMMORA_MEGA; ++species) {
        const u8 *normal = GetMonIconWithShiny(species, 0, MON_MALE, FALSE);
        const u8 *shiny = GetMonIconWithShiny(species, 0, MON_MALE, TRUE);
        EXPECT_EQ(normal, gSpeciesInfo[species].iconSprite);
        EXPECT(shiny != NULL);
        EXPECT(gSpeciesInfo[species].iconPalIndex < 6);
        if (normal != shiny)
            ++count;
    }
    EXPECT_EQ(count, 35);
    for (u32 item = ITEM_CLEFABLITE; item <= ITEM_GLIMMORANITE; ++item) {
        const u8 *pic = Rogue_GetItemIconPicOrPalette(item, 0);
        const u8 *pal = Rogue_GetItemIconPicOrPalette(item, 1);
        EXPECT(pic != NULL && pal != NULL);
        EXPECT_EQ(pic[0], 0x10);
        EXPECT_EQ(pic[1] + (pic[2] << 8), 24 * 24 / 2);
        EXPECT_EQ(pal[0], 0x10);
        EXPECT_EQ(pal[1] + (pal[2] << 8), 32);
        EXPECT(pic != Rogue_GetItemIconPicOrPalette(ITEM_MEGA_RING, 0));
    }
}

TEST("ZA Mega Swirling Blade follows the revised level and tutor lists and works with Sharpness")  /* MEGA_ROSTER SWIRLING_BLADE_MOVE */
{
    static const u16 tutors[] = {
        SPECIES_COBALION, SPECIES_DOUBLADE, SPECIES_FARFETCHD, SPECIES_FARFETCHD_GALARIAN,
        SPECIES_KELDEO, SPECIES_SAMUROTT, SPECIES_SAMUROTT_HISUIAN, SPECIES_SIRFETCHD,
        SPECIES_TERRAKION, SPECIES_VIRIZION, SPECIES_ZACIAN,
    };
    static const u16 byLevel[][2] = {
        {SPECIES_HONEDGE, 26}, {SPECIES_DOUBLADE, 26}, {SPECIES_DOUBLADE, 38}, {SPECIES_AEGISLASH, 1},
    };
    struct Pokemon mon = {0};
    mon.box.species = SPECIES_ABSOL_MEGA_Z;
    EXPECT_EQ(GetSpeciesInnate(SPECIES_ABSOL_MEGA_Z), ABILITY_SUPER_LUCK);  /* INNATE_ASSIGNMENTS DUAL_ABILITY_LOGIC */
    EXPECT_EQ(gBattleMoves[MOVE_SWIRLING_BLADE].type, TYPE_STEEL);  /* SWIRLING_BLADE_MOVE */
    EXPECT_EQ(gBattleMoves[MOVE_SWIRLING_BLADE].power, 70);  /* SWIRLING_BLADE_MOVE */
    EXPECT_EQ(gBattleMoves[MOVE_SWIRLING_BLADE].pp, 15);  /* SWIRLING_BLADE_MOVE */
    EXPECT(gBattleMoves[MOVE_SWIRLING_BLADE].highCritRatio);  /* SWIRLING_BLADE_MOVE */
    EXPECT(gBattleMoves[MOVE_SWIRLING_BLADE].makesContact);  /* SWIRLING_BLADE_MOVE */
    EXPECT_EQ(GetMonMovePower(&mon, MOVE_SWIRLING_BLADE, 70), 105);  /* SWIRLING_BLADE_MOVE */
    for (u32 i = 0; i < ARRAY_COUNT(tutors); ++i) {
        const u16 *move = gRoguePokemonProfiles[tutors[i]].tutorMoves;
        while (*move != MOVE_NONE && *move != MOVE_SWIRLING_BLADE)  /* SWIRLING_BLADE_MOVE */
            ++move;
        EXPECT_EQ(*move, MOVE_SWIRLING_BLADE);  /* SWIRLING_BLADE_MOVE */
    }
    for (u32 i = 0; i < ARRAY_COUNT(byLevel); ++i) {
        const struct LevelUpMove *entry = gRoguePokemonProfiles[byLevel[i][0]].levelUpMoves;
        while (entry->move != MOVE_NONE && (entry->move != MOVE_SWIRLING_BLADE || entry->level != byLevel[i][1]))  /* SWIRLING_BLADE_MOVE */
            ++entry;
        EXPECT_EQ(entry->move, MOVE_SWIRLING_BLADE);  /* SWIRLING_BLADE_MOVE */
    }
}
