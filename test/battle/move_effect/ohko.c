#include "global.h"
#include "test/battle.h"

ASSUMPTIONS
{
    ASSUME(gBattleMoves[MOVE_SHEER_COLD].effect == EFFECT_OHKO);
}

SINGLE_BATTLE_TEST("Sheer Cold doesn't affect Ice-type Pokémon")  /* BATTLE_TEST_COVERAGE */
{
    GIVEN {
        ASSUME(B_SHEER_COLD_IMMUNITY >= GEN_7);
        ASSUME(gSpeciesInfo[SPECIES_GLALIE].types[0] == TYPE_ICE);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_GLALIE);
    } WHEN {
        TURN { MOVE(player, MOVE_SHEER_COLD); }
    } SCENE {
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_SHEER_COLD, player);
        MESSAGE("It doesn't affect Foe Glalie…");
    }
}

SINGLE_BATTLE_TEST("Fissure ignores Defense but cannot KO a higher-level target")  /* OHKO_ACCURACY_RULES */
{
    u32 level;
    PARAMETRIZE { level = 50; }
    PARAMETRIZE { level = 51; }
    GIVEN {
        PLAYER(SPECIES_WYNAUT) { Level(50); Ability(ABILITY_NO_GUARD); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(level); MaxHP(900); HP(900); }
    } WHEN {
        TURN { MOVE(player, MOVE_FISSURE); }
    } THEN {
        EXPECT_EQ(opponent->hp, level == 50 ? 0 : 900);
    }
}

SINGLE_BATTLE_TEST("Fissure adds a point per level and ignores Gravity, Wide Lens and Compound Eyes")  /* OHKO_ACCURACY_RULES */
{
    u32 level, ability, item, setup;
    PARAMETRIZE { level = 50; ability = ABILITY_NONE; item = ITEM_NONE; setup = MOVE_SPLASH; }
    PARAMETRIZE { level = 57; ability = ABILITY_NONE; item = ITEM_NONE; setup = MOVE_SPLASH; }
    PARAMETRIZE { level = 57; ability = ABILITY_COMPOUND_EYES; item = ITEM_WIDE_LENS; setup = MOVE_GRAVITY; }
    PASSES_RANDOMLY(30 + level - 50, 100, RNG_ACCURACY);
    GIVEN {
        PLAYER(SPECIES_WYNAUT) { Level(level); Ability(ability); Item(item); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(50); }
    } WHEN {
        TURN { MOVE(player, setup); }
        TURN { MOVE(player, MOVE_FISSURE); }
    } SCENE {
        HP_BAR(opponent, hp: 0);
    }
}
