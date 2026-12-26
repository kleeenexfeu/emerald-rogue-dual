#include "global.h"
#include "test/battle.h"

SINGLE_BATTLE_TEST("Overcoat blocks powder and spore moves")
{
    GIVEN {
        ASSUME(gBattleMoves[MOVE_STUN_SPORE].powderMove);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_PINECO) { Ability(ABILITY_OVERCOAT); }
    } WHEN {
        TURN { MOVE(player, MOVE_STUN_SPORE); }
    } SCENE {
        ABILITY_POPUP(opponent, ABILITY_OVERCOAT);
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_STUN_SPORE, player);
        MESSAGE("It doesn't affect Foe Pineco…");
    }
}

SINGLE_BATTLE_TEST("Overcoat prevents hail and sandstorm damage")  /* BATTLE_TEST_COVERAGE */
{
    u32 move;
    PARAMETRIZE { move = MOVE_HAIL; }
    PARAMETRIZE { move = MOVE_SANDSTORM; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_OVERCOAT); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, move); }
    } THEN {
        EXPECT_EQ(player->hp, player->maxHP);
        EXPECT_LT(opponent->hp, opponent->maxHP);
    }
}

SINGLE_BATTLE_TEST("Overcoat blocks Effect Spore on contact")
{
    bool32 guarded;
    PARAMETRIZE { guarded = FALSE; }
    PARAMETRIZE { guarded = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { if (guarded) Ability(ABILITY_OVERCOAT); }
        OPPONENT(SPECIES_PARAS) { Ability(ABILITY_EFFECT_SPORE); }
    } WHEN {
        // Select the poison branch. The unprotected control proves it fired.
        TURN { MOVE(player, MOVE_TACKLE, WITH_RNG(RNG_EFFECT_SPORE, 0)); }
    } THEN {
        EXPECT_EQ(player->status1, guarded ? STATUS1_NONE : STATUS1_POISON);
    }
}
