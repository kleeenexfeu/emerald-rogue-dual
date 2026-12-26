#include "global.h"
#include "test/battle.h"

ASSUMPTIONS
{
    ASSUME(gBattleMoves[MOVE_LEECH_SEED].effect == EFFECT_LEECH_SEED);
}

SINGLE_BATTLE_TEST("Leech Seed doesn't affect Grass-type Pokémon")
{
    PASSES_RANDOMLY(90, 100, RNG_ACCURACY);
    GIVEN {
        ASSUME(gSpeciesInfo[SPECIES_ODDISH].types[0] == TYPE_GRASS);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_ODDISH);
    } WHEN {
        TURN { MOVE(player, MOVE_LEECH_SEED); }
    } SCENE {
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_LEECH_SEED, player);
        MESSAGE("It doesn't affect Foe Oddish…");
    }
}

SINGLE_BATTLE_TEST("Leech Seed drains one eighth every turn and cannot be applied twice")  /* BATTLE_TEST_COVERAGE */
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(160); HP(80); }
        OPPONENT(SPECIES_WYNAUT) { MaxHP(160); HP(160); }
    } WHEN {
        TURN { MOVE(player, MOVE_LEECH_SEED); }
        TURN { MOVE(player, MOVE_LEECH_SEED); }
    } SCENE {
        HP_BAR(opponent, damage: 20);
        HP_BAR(player, damage: -20);
        MESSAGE("Foe Wynaut evaded the attack!");
        HP_BAR(opponent, damage: 20);
        HP_BAR(player, damage: -20);
    } THEN {
        EXPECT_EQ(player->hp, 120);
        EXPECT_EQ(opponent->hp, 120);
    }
}

DOUBLE_BATTLE_TEST("Leech Seed pauses while its user's slot is empty and blocks reseeding")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { HP(1); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(160); HP(160); }
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_LEECH_SEED, target: opponentLeft);
            MOVE(opponentRight, MOVE_TACKLE, target: playerLeft);
        }
        TURN { MOVE(playerRight, MOVE_LEECH_SEED, target: opponentLeft); }
    } SCENE {
        MESSAGE("Wobbuffet fainted!");
        NOT HP_BAR(opponentLeft);
        MESSAGE("Foe Wobbuffet evaded the attack!");
        NOT HP_BAR(opponentLeft);
    } THEN {
        EXPECT(gStatuses3[B_POSITION_OPPONENT_LEFT] & STATUS3_LEECHSEED);
        EXPECT_EQ(opponentLeft->hp, 160);
    }
}

DOUBLE_BATTLE_TEST("Leech Seed follows its original position when a replacement enters")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { HP(1); }
        PLAYER(SPECIES_WYNAUT);
        PLAYER(SPECIES_PIKACHU) { MaxHP(160); HP(80); }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(160); HP(160); }
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_LEECH_SEED, target: opponentLeft);
            MOVE(opponentRight, MOVE_TACKLE, target: playerLeft);
            SEND_OUT(playerLeft, 2);
        }
        TURN {}
    } SCENE {
        MESSAGE("Wobbuffet fainted!");
        NOT HP_BAR(opponentLeft);
        MESSAGE("Go! Pikachu!");
        HP_BAR(opponentLeft, damage: 20);
        HP_BAR(playerLeft, damage: -20);
    }
}
