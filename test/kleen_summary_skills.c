#include "global.h"
#include "battle.h"
#include "test/test.h"
#include "rogue_gifts.h"

extern bool32 TestSummaryUniqueBadge(struct Pokemon *mon, u8 cell, u8 tab);

static void MakeSkillsUnique(struct Pokemon *mon, u16 species, u8 stats)
{
    struct UniqueTraits traits = { .rarity = UNIQUE_RARITY_EPIC, .stats = stats };
    u32 id = OTID_FLAG_CUSTOM_MON | OTID_FLAG_DYNAMIC_CUSTOM_MON
        | MOVE_HYPER_VOICE | (MOVE_ENERGY_BALL << 10) | (MOVE_FOCUS_BLAST << 20);
    RogueGift_CreateWithTraits(id, traits, mon, species, 50, 31);
}

TEST("Kleen summary Skills marks the six Unique boosts in screen order and hides them on IVs and EVs")
{
    static const u8 cells[] = { STAT_HP, STAT_ATK, STAT_DEF, STAT_SPATK, STAT_SPDEF, STAT_SPEED };
    struct Pokemon *mon = &gEnemyParty[0];
    u32 stat, cell;

    // Check every row individually. After a boxed Pokémon is expanded,
    // a second visit to the base tab must not depend on the previous tab.
    for (stat = 0; stat < NUM_STATS; ++stat)
    {
        MakeSkillsUnique(mon, SPECIES_GARDEVOIR, 1u << stat);
        BoxMonToMon(&mon->box, &gEnemyParty[1]);
        for (cell = 0; cell < NUM_STATS; ++cell)
        {
            EXPECT_EQ(TestSummaryUniqueBadge(mon, cell, 0), cells[cell] == stat);
            EXPECT(!TestSummaryUniqueBadge(mon, cell, 1));
            EXPECT(!TestSummaryUniqueBadge(mon, cell, 2));
            EXPECT_EQ(TestSummaryUniqueBadge(&gEnemyParty[1], cell, 0), cells[cell] == stat);
        }
    }
}

TEST("Kleen summary Skills distinguishes a real Unique bonus from nature, manual edits and fixed HP")
{
    struct Pokemon *mon = &gEnemyParty[0];
    u8 value = 0;

    // The marker needs both the roll and the actual boost. A changed
    // nature must never paint a gold marker on the stat it benefits.
    MakeSkillsUnique(mon, SPECIES_GARDEVOIR, (1 << STAT_HP) | (1 << STAT_SPATK));
    EXPECT(TestSummaryUniqueBadge(mon, 0, 0));
    EXPECT(TestSummaryUniqueBadge(mon, 3, 0));
    SetMonData(mon, MON_DATA_CUSTOM_SPATK, &value);
    EXPECT(!TestSummaryUniqueBadge(mon, 3, 0));
    value = 3;
    SetMonData(mon, MON_DATA_CUSTOM_DEF, &value);
    EXPECT(!TestSummaryUniqueBadge(mon, 2, 0));
    value = NATURE_TIMID;
    SetMonData(mon, MON_DATA_NATURE, &value);
    EXPECT(!TestSummaryUniqueBadge(mon, 5, 0));

    // Shedinja's permanent 1 HP overrides the base HP stat calculation.
    MakeSkillsUnique(mon, SPECIES_SHEDINJA, (1 << STAT_HP) | (1 << STAT_SPEED));
    EXPECT(!TestSummaryUniqueBadge(mon, 0, 0));
    EXPECT(TestSummaryUniqueBadge(mon, 5, 0));
}
