#include "global.h"
#include "test/battle.h"
#include "battle_util.h"

SINGLE_BATTLE_TEST("Thousand Arrows hits and grounds Flying Tera Chansey")  /* THOUSAND_ARROWS_TERA */
{
    GIVEN {
        PLAYER(SPECIES_ZYGARDE) { Level(1); Attack(10); }
        OPPONENT(SPECIES_CHANSEY) { Level(1); TeraType(TYPE_FLYING); Defense(10); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SPLASH, tera: TRUE); }
        TURN { MOVE(player, MOVE_THOUSAND_ARROWS); }
    } SCENE {
        HP_BAR(opponent);
    } THEN {
        EXPECT(gStatuses3[B_POSITION_OPPONENT_LEFT] & STATUS3_SMACKED_DOWN);
    }
}

SINGLE_BATTLE_TEST("Flying Tera shows neutral Thousand Arrows but immunity to ordinary Ground moves")  /* THOUSAND_ARROWS_TERA */
{
    GIVEN {
        PLAYER(SPECIES_ZYGARDE);
        OPPONENT(SPECIES_CHANSEY) { TeraType(TYPE_FLYING); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SPLASH, tera: TRUE); }
    } THEN {
        u32 atk = B_POSITION_PLAYER_LEFT, def = B_POSITION_OPPONENT_LEFT;
        EXPECT(!IsBattlerGrounded(def));
        EXPECT_EQ(CalcTypeEffectivenessMultiplierForUI(MOVE_THOUSAND_ARROWS, TYPE_GROUND, atk, def, opponent->ability, FALSE), UQ_4_12(1.0));
        EXPECT_EQ(CalcTypeEffectivenessMultiplierForUI(MOVE_EARTHQUAKE, TYPE_GROUND, atk, def, opponent->ability, FALSE), UQ_4_12(0.0));
    }
}
