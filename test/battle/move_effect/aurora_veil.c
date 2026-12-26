#include "global.h"
#include "test/battle.h"

ASSUMPTIONS  /* SCREEN_REDUCTION */
{
    ASSUME(gBattleMoves[MOVE_AURORA_VEIL].effect == EFFECT_AURORA_VEIL);
}

SINGLE_BATTLE_TEST("Aurora Veil can only be used in Hail and Snow")  /* BATTLE_TEST_COVERAGE */
{
    u32 move;
    PARAMETRIZE { move = MOVE_CELEBRATE; }
    PARAMETRIZE { move = MOVE_HAIL; }
    PARAMETRIZE { move = MOVE_SNOWSCAPE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, move); MOVE(player, MOVE_AURORA_VEIL); }
    } SCENE {
        if (move == MOVE_CELEBRATE)
            MESSAGE("But it failed!");
        else
            NOT MESSAGE("But it failed!");
    }
}

SINGLE_BATTLE_TEST("Aurora Veil halves physical and special damage without stacking with other screens", s16 damage)  /* SCREEN_REDUCTION */
{
    u32 veil, screen, move;
    PARAMETRIZE { veil = MOVE_CELEBRATE; screen = MOVE_CELEBRATE; move = MOVE_STRENGTH; }
    PARAMETRIZE { veil = MOVE_AURORA_VEIL; screen = MOVE_CELEBRATE; move = MOVE_STRENGTH; }
    PARAMETRIZE { veil = MOVE_AURORA_VEIL; screen = MOVE_REFLECT; move = MOVE_STRENGTH; }
    PARAMETRIZE { veil = MOVE_CELEBRATE; screen = MOVE_CELEBRATE; move = MOVE_SURF; }
    PARAMETRIZE { veil = MOVE_AURORA_VEIL; screen = MOVE_CELEBRATE; move = MOVE_SURF; }
    PARAMETRIZE { veil = MOVE_AURORA_VEIL; screen = MOVE_LIGHT_SCREEN; move = MOVE_SURF; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_SNOWSCAPE); }
        TURN { MOVE(player, veil); }
        TURN { MOVE(player, screen); MOVE(opponent, move); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, veil, player);
        ANIMATION(ANIM_TYPE_MOVE, screen, player);
        HP_BAR(player, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(0.5), results[1].damage);
        EXPECT_EQ(results[1].damage, results[2].damage);
        EXPECT_MUL_EQ(results[3].damage, Q_4_12(0.5), results[4].damage);
        EXPECT_EQ(results[4].damage, results[5].damage);
    }
}

DOUBLE_BATTLE_TEST("Aurora Veil protects a partner for one third of the damage", s16 damage)  /* SCREEN_REDUCTION */
{
    u32 move;
    PARAMETRIZE { move = MOVE_CELEBRATE; }
    PARAMETRIZE { move = MOVE_AURORA_VEIL; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_TAUROS);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SNOWSCAPE); }
        TURN { MOVE(playerLeft, move); MOVE(opponentLeft, MOVE_STRENGTH, target: playerRight); }
    } SCENE {
        HP_BAR(playerRight, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(0.667), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Critical hits, fixed damage and confusion bypass Aurora Veil", s16 damage)  /* SCREEN_REDUCTION */
{
    u32 veil, attack;
    PARAMETRIZE { veil = MOVE_CELEBRATE; attack = MOVE_TACKLE; }
    PARAMETRIZE { veil = MOVE_AURORA_VEIL; attack = MOVE_TACKLE; }
    PARAMETRIZE { veil = MOVE_CELEBRATE; attack = MOVE_SEISMIC_TOSS; }
    PARAMETRIZE { veil = MOVE_AURORA_VEIL; attack = MOVE_SEISMIC_TOSS; }
    PARAMETRIZE { veil = MOVE_CELEBRATE; attack = MOVE_CONFUSE_RAY; }
    PARAMETRIZE { veil = MOVE_AURORA_VEIL; attack = MOVE_CONFUSE_RAY; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_SNOWSCAPE); }
        TURN { MOVE(player, veil); }
        TURN {
            if (attack == MOVE_CONFUSE_RAY) {
                MOVE(opponent, MOVE_CONFUSE_RAY);
                MOVE(player, MOVE_TACKLE, WITH_RNG(RNG_CONFUSION, TRUE));
            } else {
                MOVE(opponent, attack, criticalHit: attack == MOVE_TACKLE);
            }
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, veil, player);
        HP_BAR(player, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_EQ(results[0].damage, results[1].damage);
        EXPECT_EQ(results[2].damage, results[3].damage);
        EXPECT_EQ(results[4].damage, results[5].damage);
    }
}
