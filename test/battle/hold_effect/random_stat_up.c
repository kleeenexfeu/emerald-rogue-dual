#include "global.h"
#include "test/battle.h"

ASSUMPTIONS
{
    ASSUME(gItems[ITEM_STARF_BERRY].holdEffect == HOLD_EFFECT_RANDOM_STAT_UP);
}

SINGLE_BATTLE_TEST("Starf Berry boosts exactly one combat stat at the Gluttony or regular threshold")  /* BATTLE_TEST_COVERAGE */
{
    u32 ability, hp, stages;
    PARAMETRIZE { ability = ABILITY_NONE; hp = 51; stages = 0; }
    PARAMETRIZE { ability = ABILITY_NONE; hp = 50; stages = 2; }
    PARAMETRIZE { ability = ABILITY_GLUTTONY; hp = 101; stages = 0; }
    PARAMETRIZE { ability = ABILITY_GLUTTONY; hp = 100; stages = 2; }
    PARAMETRIZE { ability = ABILITY_RIPEN; hp = 50; stages = 4; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ability); MaxHP(200); HP(hp); Item(ITEM_STARF_BERRY); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { ; }
    } THEN {
        u32 changed = 0;
        for (u32 stat = STAT_ATK; stat <= STAT_SPDEF; stat++)
        {
            if (player->statStages[stat] != DEFAULT_STAT_STAGE)
            {
                EXPECT_EQ(player->statStages[stat], DEFAULT_STAT_STAGE + stages);
                changed++;
            }
        }
        EXPECT_EQ(changed, stages ? 1 : 0);
        EXPECT_EQ(player->item, stages ? ITEM_NONE : ITEM_STARF_BERRY);
        EXPECT_EQ(player->statStages[STAT_ACC], DEFAULT_STAT_STAGE);
        EXPECT_EQ(player->statStages[STAT_EVASION], DEFAULT_STAT_STAGE);
    }
}
