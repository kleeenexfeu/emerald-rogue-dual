#include "global.h"
#include "test/test.h"
#include "config/za_megas.h"

extern const struct RoguePokemonCompetitiveSet *TestSelectSchoolPreset(struct Pokemon *mon,
        const struct RoguePokemonProfile *profile, bool32 mega, bool32 zMoves);

// Kleen | Test the same scoring pass as the school NPC using small,
// deterministic lists. A blocked first entry must not win on a tie.
TEST("Kleen school recommendations check the proposed stone, orb and crystal")
{
    static const struct {
        u16 species, item, move;
        bool8 mega, zMoves, valid;
    } cases[] = {
        {SPECIES_CHARIZARD, ITEM_CHARIZARDITE_X, MOVE_FLARE_BLITZ, FALSE, TRUE, FALSE},
        {SPECIES_CHARIZARD, ITEM_CHARIZARDITE_X, MOVE_FLARE_BLITZ, TRUE, FALSE, TRUE},
        {SPECIES_CHARIZARD, ITEM_VENUSAURITE, MOVE_FLARE_BLITZ, TRUE, FALSE, FALSE},
        {SPECIES_GROUDON, ITEM_RED_ORB, MOVE_EARTHQUAKE, FALSE, TRUE, FALSE},
        {SPECIES_KYOGRE, ITEM_BLUE_ORB, MOVE_SURF, TRUE, FALSE, TRUE},
        {SPECIES_MAGEARNA, ITEM_MAGEARNITE, MOVE_FLASH_CANNON, TRUE, TRUE, KLEEN_PREVIEW_MEGAS},
        {SPECIES_STARMIE, ITEM_WATERIUM_Z, MOVE_SURF, TRUE, FALSE, FALSE},
        {SPECIES_STARMIE, ITEM_WATERIUM_Z, MOVE_PSYCHIC, FALSE, TRUE, FALSE},
        {SPECIES_STARMIE, ITEM_WATERIUM_Z, MOVE_SURF, FALSE, TRUE, TRUE},
        {SPECIES_EEVEE, ITEM_ASSAULT_VEST, MOVE_PROTECT, FALSE, FALSE, FALSE},
        {SPECIES_EEVEE, ITEM_ASSAULT_VEST, MOVE_ME_FIRST, FALSE, FALSE, FALSE},
        {SPECIES_EEVEE, ITEM_ASSAULT_VEST, MOVE_TACKLE, FALSE, FALSE, TRUE},
        {SPECIES_EEVEE, ITEM_CHOICE_BAND, MOVE_SHADOW_BALL, FALSE, FALSE, FALSE},
        {SPECIES_EEVEE, ITEM_CHOICE_SPECS, MOVE_TACKLE, FALSE, FALSE, FALSE},
        {SPECIES_ROTOM, ITEM_CHOICE_BAND, MOVE_TRICK, FALSE, FALSE, TRUE},
    };
    struct RoguePokemonCompetitiveSet set = {0};
    const struct RoguePokemonProfile profile = { .competitiveSets = &set, .competitiveSetCount = 1 };
    struct Pokemon *mon = &gPlayerParty[0];
    for (u32 i = 0; i < ARRAY_COUNT(cases); ++i)
    {
        CreateMon(mon, cases[i].species, 50, 31, TRUE, 0, OT_ID_PLAYER_ID, 0);
        set.heldItem = cases[i].item;
        set.moves[0] = cases[i].move;
        EXPECT_EQ(TestSelectSchoolPreset(mon, &profile, cases[i].mega, cases[i].zMoves) != NULL, cases[i].valid);
    }
}

TEST("Kleen school recommendations count familiar moves even while holding a disabled stone")
{
    struct Pokemon *mon = &gPlayerParty[0];
    static const struct RoguePokemonCompetitiveSet sets[] = {
        { .heldItem = ITEM_CHARIZARDITE_X, .moves = {MOVE_FLARE_BLITZ, MOVE_DRAGON_DANCE} },
        { .heldItem = ITEM_LEFTOVERS, .moves = {MOVE_SURF} },
        { .heldItem = ITEM_LEFTOVERS, .moves = {MOVE_FLARE_BLITZ} },
    };
    const struct RoguePokemonProfile profile = { .competitiveSets = sets, .competitiveSetCount = ARRAY_COUNT(sets) };
    CreateMon(mon, SPECIES_CHARIZARD, 50, 31, TRUE, 0, OT_ID_PLAYER_ID, 0);
    SetMonMoveSlot(mon, MOVE_FLARE_BLITZ, 0);
    SetMonMoveSlot(mon, MOVE_DRAGON_DANCE, 1);
    SetMonData(mon, MON_DATA_HELD_ITEM, &sets[0].heldItem);
    EXPECT(TestSelectSchoolPreset(mon, &profile, FALSE, FALSE) == &sets[2]);
    EXPECT(TestSelectSchoolPreset(mon, &profile, TRUE, FALSE) == &sets[0]);
    EXPECT_EQ(GetMonData(mon, MON_DATA_HELD_ITEM, NULL), ITEM_CHARIZARDITE_X);
}
