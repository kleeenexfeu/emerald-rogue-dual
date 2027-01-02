#include "global.h"
#include "test/test.h"
#include "rogue_baked.h"
#include "rogue_controller.h"

TEST("A PC stat cannot depend on the next slot's trainer ID")  /* MON_DATA_ACCESS */
{
    static const u8 stats[] = { MON_DATA_ATK, MON_DATA_DEF, MON_DATA_SPEED, MON_DATA_SPATK, MON_DATA_SPDEF };
    struct Pokemon party = {0};
    struct BoxPokemon boxes[2] = {0};
    u32 i;
    party.box.species = SPECIES_BULBASAUR;
    party.level = 50;
    party.box.experience = Rogue_ModifyExperienceTables(GROWTH_MEDIUM_SLOW, party.level);
    boxes[0] = party.box;

    // The party-only level would overlap the following box's OT ID.
    // Change that neighbour and verify all five computed stats both times.
    for (i = 0; i < ARRAY_COUNT(stats); i++)
    {
        u32 expected = GetMonData(&party, stats[i], NULL);
        EXPECT_GT(expected, 5);
        boxes[1].otId = 0;
        EXPECT_EQ(GetBoxMonData(&boxes[0], stats[i], NULL), expected);
        boxes[1].otId = 0xFFFFFFFF;
        EXPECT_EQ(GetBoxMonData(&boxes[0], stats[i], NULL), expected);
    }
}

TEST("The three daycare records store independent aligned Pokemon")  /* DAYCARE_EXCHANGE */
{
    u32 i;
    for (i = 0; i < DAYCARE_SLOT_COUNT; i++)
    {
        struct BoxPokemon *box = Rogue_GetDaycareBoxMon(i);
        EXPECT_EQ((uintptr_t)box % 4, 0);
        box->personality = 0x11223340 + i;
        box->nickname[POKEMON_NAME_LENGTH - 1] = 50 + i;
        gRogueProgressPtr->daycarePokemon[i].isSafariIllegal = i & 1;
    }
    for (i = 0; i < DAYCARE_SLOT_COUNT; i++)
    {
        struct BoxPokemon *box = Rogue_GetDaycareBoxMon(i);
        EXPECT_EQ(box->personality, 0x11223340 + i);
        EXPECT_EQ(box->nickname[POKEMON_NAME_LENGTH - 1], 50 + i);
        EXPECT_EQ(gRogueProgressPtr->daycarePokemon[i].isSafariIllegal, i & 1);
    }
}

extern s32 TestStorageBoxScroll(u16 keys);

TEST("PC shoulder shortcuts scroll one way only and leave other storage controls alone")
{
    EXPECT_EQ(TestStorageBoxScroll(L_BUTTON), -1);
    EXPECT_EQ(TestStorageBoxScroll(R_BUTTON), 1);
    EXPECT_EQ(TestStorageBoxScroll(0), 0);
    EXPECT_EQ(TestStorageBoxScroll(L_BUTTON | R_BUTTON), 0);
    EXPECT_EQ(TestStorageBoxScroll(L_BUTTON | A_BUTTON), 0);
    EXPECT_EQ(TestStorageBoxScroll(R_BUTTON | B_BUTTON), 0);
    EXPECT_EQ(TestStorageBoxScroll(R_BUTTON | DPAD_LEFT), 0);
    EXPECT_EQ(TestStorageBoxScroll(L_BUTTON | SELECT_BUTTON), 0);
}
