#include "global.h"
#include "test/battle.h"

TEST("Move data keeps Kleen overrides and corrects inherited PP, critical hit and charge flags")  /* BATTLE_TEST_COVERAGE */
{
    EXPECT_EQ(gBattleMoves[MOVE_DARK_VOID].accuracy, 80);
    EXPECT_EQ(gBattleMoves[MOVE_ROAR_OF_TIME].target, MOVE_TARGET_BOTH);  /* ROAR_OF_TIME_ATTACK */
    EXPECT_EQ(gBattleMoves[MOVE_ROAR_OF_TIME].power, 130);  /* ROAR_OF_TIME_ATTACK */
    EXPECT_EQ(gBattleMoves[MOVE_ELECTRO_BALL].power, 80);
    EXPECT_EQ(gBattleMoves[MOVE_MAT_BLOCK].pp, 10);
    EXPECT_EQ(gBattleMoves[MOVE_PSYCHIC_FANGS].pp, 10);
    EXPECT_EQ(gBattleMoves[MOVE_MOUNTAIN_GALE].pp, 10);
    EXPECT_EQ(gBattleMoves[MOVE_VICTORY_DANCE].pp, 10);
    EXPECT_EQ(gBattleMoves[MOVE_BITTER_MALICE].pp, 10);
    EXPECT_EQ(gBattleMoves[MOVE_LUNAR_BLESSING].pp, 5);
    EXPECT_EQ(gBattleMoves[MOVE_TAKE_HEART].pp, 15);
    EXPECT(gBattleMoves[MOVE_SKY_ATTACK].highCritRatio);
    EXPECT(gBattleMoves[MOVE_ELECTRO_SHOT].twoTurnMove);
}

DOUBLE_BATTLE_TEST("Springtide Storm damages both foes and spares the ally")
{
    GIVEN {
        PLAYER(SPECIES_ENAMORUS) { Ability(ABILITY_NO_GUARD); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SPRINGTIDE_STORM); }
    } THEN {
        EXPECT(opponentLeft->hp < opponentLeft->maxHP);
        EXPECT(opponentRight->hp < opponentRight->maxHP);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Avalanche only hits the chosen foe")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_AVALANCHE, target: opponentRight); }
    } THEN {
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT(opponentRight->hp < opponentRight->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Doodle copies one selected foe for both allies")
{
    GIVEN {
        PLAYER(SPECIES_GRAFAIAI) { Ability(ABILITY_UNBURDEN); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_SQUIRTLE) { Ability(ABILITY_TORRENT); }
        OPPONENT(SPECIES_CHARMANDER) { Ability(ABILITY_BLAZE); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_DOODLE, target: opponentRight); }
    } THEN {
        EXPECT_EQ(playerLeft->ability, ABILITY_BLAZE);
        EXPECT_EQ(playerRight->ability, ABILITY_BLAZE);
    }
}

DOUBLE_BATTLE_TEST("Mighty Cleave bypasses Protect without lifting it for the next attacker")  /* MOVE_TABLE_FIXES */
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(120); }
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(80); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(60); }
    } WHEN {
        TURN {
            MOVE(opponentLeft, MOVE_PROTECT);
            MOVE(playerLeft, MOVE_MIGHTY_CLEAVE, target: opponentLeft);
            MOVE(playerRight, MOVE_TACKLE, target: opponentLeft);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_MIGHTY_CLEAVE, playerLeft);
        HP_BAR(opponentLeft);
        NOT HP_BAR(opponentLeft);
    }
}
