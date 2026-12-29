#include "global.h"
#include "test/battle.h"

SINGLE_BATTLE_TEST("Seed Sower sets up Grassy Terrain when hit by an attack")
{
    GIVEN {
        PLAYER(SPECIES_ARBOLIVA) { Ability(ABILITY_SEED_SOWER); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        MESSAGE("Foe Wobbuffet used Tackle!");
        HP_BAR(player);
        ABILITY_POPUP(player);
        MESSAGE("Grass grew to cover the battlefield!");
    }
}

#define ABILITY_PARAM(n)(abilities[n] = (k == n) ? ABILITY_SEED_SOWER : ABILITY_HARVEST)

DOUBLE_BATTLE_TEST("Multi-target moves hit correct battlers after Seed Sower is triggered") // #2796
{
    u32 j, k, l;
    u16 usedMove = MOVE_NONE;
    static const u16 moves[] = {MOVE_HYPER_VOICE, MOVE_SURF};
    u16 abilities[MAX_BATTLERS_COUNT] = {0};
    u8 attacker = 0;

    for (j = 0; j < ARRAY_COUNT(moves); j++)
    {
        for (k = 0; k < MAX_BATTLERS_COUNT; k++)
        {
            for (l = 0; l < MAX_BATTLERS_COUNT; l++)
            {
                if (k == l)
                    continue; // No tests needed when attacker has Seed Sower
                if ((k & BIT_SIDE) == (l & BIT_SIDE) && moves[j] == MOVE_HYPER_VOICE)
                    continue; // No tests needed when partners has Seed Sower and Hyper Voice is used.
                PARAMETRIZE { attacker = l; usedMove = moves[j]; ABILITY_PARAM(0); ABILITY_PARAM(1); ABILITY_PARAM(2); ABILITY_PARAM(3); }
            }
        }
    }

    GIVEN {
        ASSUME(gBattleMoves[MOVE_HYPER_VOICE].target == MOVE_TARGET_BOTH);
        ASSUME(gBattleMoves[MOVE_SURF].target == MOVE_TARGET_FOES_AND_ALLY);
        PLAYER(SPECIES_ARBOLIVA) { Ability(abilities[B_POSITION_PLAYER_LEFT]); }
        PLAYER(SPECIES_ARBOLIVA) { Ability(abilities[B_POSITION_PLAYER_RIGHT]); }
        OPPONENT(SPECIES_ARBOLIVA) { Ability(abilities[B_POSITION_OPPONENT_LEFT]); }
        OPPONENT(SPECIES_ARBOLIVA) { Ability(abilities[B_POSITION_OPPONENT_RIGHT]); }
    } WHEN {
        TURN {
            MOVE(opponentLeft, (attacker == B_POSITION_OPPONENT_LEFT) ? usedMove : MOVE_CELEBRATE);
            MOVE(opponentRight, (attacker == B_POSITION_OPPONENT_RIGHT) ? usedMove : MOVE_CELEBRATE);
            MOVE(playerLeft, (attacker == B_POSITION_PLAYER_LEFT) ? usedMove : MOVE_CELEBRATE);
            MOVE(playerRight, (attacker == B_POSITION_PLAYER_RIGHT) ? usedMove : MOVE_CELEBRATE);
        }
    } SCENE {
        // Kleen | Controllers start in slot order for both move shapes. Seed
        // Sower runs only after every recipient has taken its direct hit.
        ANIMATION(ANIM_TYPE_MOVE, usedMove, &gBattleMons[attacker]);
        for (j = 0; j < MAX_BATTLERS_COUNT; j++)
            if (j != attacker && (usedMove == MOVE_SURF || (j & BIT_SIDE) != (attacker & BIT_SIDE)))
                HP_BAR(&gBattleMons[j]);
        for (j = 0; j < MAX_BATTLERS_COUNT; j++)
            if (abilities[j] == ABILITY_SEED_SOWER)
                ABILITY_POPUP(&gBattleMons[j], ABILITY_SEED_SOWER);
        MESSAGE("Grass grew to cover the battlefield!");
    } THEN {
        for (j = 0; j < MAX_BATTLERS_COUNT; j++)
            if (j == attacker || (usedMove == MOVE_HYPER_VOICE && (j & BIT_SIDE) == (attacker & BIT_SIDE)))
                EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[j], 0);
    }
}

#undef ABILITY_PARAM
