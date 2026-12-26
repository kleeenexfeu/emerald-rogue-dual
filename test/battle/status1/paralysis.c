#include "global.h"
#include "random.h"
#include "test/battle.h"

SINGLE_BATTLE_TEST("Paralysis reduces Speed by 50%")  /* BATTLE_TEST_COVERAGE */
{
    u16 playerSpeed;
    bool32 playerFirst;
    PARAMETRIZE { playerSpeed = 98; playerFirst = FALSE; }
    PARAMETRIZE { playerSpeed = 102; playerFirst = TRUE; }
    GIVEN {
        ASSUME(B_PARALYSIS_SPEED >= GEN_7);
        PLAYER(SPECIES_WOBBUFFET) { Status1(STATUS1_PARALYSIS); Speed(playerSpeed); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(50); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); MOVE(opponent, MOVE_CELEBRATE); }
    } SCENE {
        if (playerFirst) {
            ONE_OF {
                MESSAGE("Wobbuffet used Celebrate!");
                MESSAGE("Wobbuffet is paralyzed! It can't move!");
            }
            MESSAGE("Foe Wobbuffet used Celebrate!");
        } else {
            MESSAGE("Foe Wobbuffet used Celebrate!");
            ONE_OF {
                MESSAGE("Wobbuffet used Celebrate!");
                MESSAGE("Wobbuffet is paralyzed! It can't move!");
            }
        }
    }
}

SINGLE_BATTLE_TEST("Paralysis has a 25% chance of skipping the turn")
{
    PASSES_RANDOMLY(25, 100, RNG_PARALYSIS);
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Status1(STATUS1_PARALYSIS); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); }
    } SCENE {
        MESSAGE("Wobbuffet is paralyzed! It can't move!");
    }
}

// PASSES_RANDOMLY checks the weights supplied by the actual battle code.
// Check the opposing side too, with both ability slots active.
SINGLE_BATTLE_TEST("Paralysis stops an opponent with an active innate 25% of the time")  /* DUAL_ABILITY_LOGIC */
{
    PASSES_RANDOMLY(25, 100, RNG_PARALYSIS);
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Innate(ABILITY_TECHNICIAN); Status1(STATUS1_PARALYSIS); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        MESSAGE("Foe Wobbuffet is paralyzed! It can't move!");
        NOT HP_BAR(player);
    }
}

DOUBLE_BATTLE_TEST("Paralysis rolls once for a spread attack and stops either both targets or neither")
{
    bool32 canAct;
    PARAMETRIZE { canAct = FALSE; }
    PARAMETRIZE { canAct = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Innate(ABILITY_PUNK_ROCK); Status1(STATUS1_PARALYSIS); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_HYPER_VOICE, WITH_RNG(RNG_PARALYSIS, canAct)); }
    } THEN {
        EXPECT_EQ(gBattleTestRunnerState->data.paralysisRolls[B_POSITION_PLAYER_LEFT], 1);
        EXPECT_EQ(opponentLeft->hp < opponentLeft->maxHP, canAct);
        EXPECT_EQ(opponentRight->hp < opponentRight->maxHP, canAct);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
    }
}

SINGLE_BATTLE_TEST("Paralysis rolls once per action for both multi-hit moves and called moves")
{
    bool32 multiHit;
    PARAMETRIZE { multiHit = TRUE; }
    PARAMETRIZE { multiHit = FALSE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Status1(STATUS1_PARALYSIS); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        if (multiHit) {
            TURN { MOVE(player, MOVE_DOUBLE_KICK, WITH_RNG(RNG_PARALYSIS, TRUE)); }
        } else {
            TURN { MOVE(player, MOVE_METRONOME, WITH_RNG(RNG_METRONOME, MOVE_TACKLE)); }
        }
    } SCENE {
        if (multiHit) {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_DOUBLE_KICK, player);
            HP_BAR(opponent);
            HP_BAR(opponent);
        } else {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
            HP_BAR(opponent);
        }
    } THEN {
        EXPECT_EQ(gBattleTestRunnerState->data.paralysisRolls[B_POSITION_PLAYER_LEFT], 1);
        EXPECT_EQ(gBattleTestRunnerState->data.paralysisRolls[B_POSITION_OPPONENT_LEFT], 0);
    }
}

SINGLE_BATTLE_TEST("Paralysis rolls afresh after two blocked turns without spending PP on either")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Status1(STATUS1_PARALYSIS); Moves(MOVE_TACKLE); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE, WITH_RNG(RNG_PARALYSIS, FALSE)); }
        TURN { MOVE(player, MOVE_TACKLE, WITH_RNG(RNG_PARALYSIS, FALSE)); }
        TURN { MOVE(player, MOVE_TACKLE, WITH_RNG(RNG_PARALYSIS, TRUE)); }
    } SCENE {
        MESSAGE("Wobbuffet is paralyzed! It can't move!");
        MESSAGE("Wobbuffet is paralyzed! It can't move!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        HP_BAR(opponent);
    } THEN {
        EXPECT_EQ(gBattleTestRunnerState->data.paralysisRolls[B_POSITION_PLAYER_LEFT], 3);
        EXPECT_EQ(player->pp[0], gBattleMoves[MOVE_TACKLE].pp - 1);
    }
}

// PASSES_RANDOMLY checks the declared probability, but replaces the random
// draw. Also test the release sampler with the real weights from this turn.
// This exhaustive sweep is specific to the default 16-bit generator.
#ifndef ROGUE_FEATURE_HQ_RANDOM
SINGLE_BATTLE_TEST("Paralysis blocks exactly 16384 of 65536 possible rolls in the release sampler")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Status1(STATUS1_PARALYSIS); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); }
    } THEN {
        const u8 *weights = gBattleTestRunnerState->data.paralysisWeights;
        u32 savedRng = gRngValue;
        u32 blocked = 0;

        EXPECT_EQ(gBattleTestRunnerState->data.paralysisRolls[B_POSITION_PLAYER_LEFT], 1);
        // Random() returns the high half after an odd multiply and an add.
        // Sweeping the high half of the input visits each output exactly once.
        for (u32 i = 0; i < 65536; i++)
        {
            gRngValue = i << 16;
            if (!RandomWeightedArrayDefault(RNG_PARALYSIS, 100, 2, weights))
                blocked++;
        }
        gRngValue = savedRng;
        EXPECT_EQ(blocked, 16384);
    }
}
#endif
