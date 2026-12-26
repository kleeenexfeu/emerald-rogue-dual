#include "global.h"
#include "test/battle.h"
#include "battle_ai_util.h"
#include "battle_main.h"
#include "battle_util.h"

#define KLEEN_AI_FLAGS (AI_FLAG_CHECK_BAD_MOVE | AI_FLAG_CHECK_VIABILITY | AI_FLAG_TRY_TO_FAINT)  /* AI_TRAIT_CHECKS */

AI_SINGLE_BATTLE_TEST("Kleen AI avoids a second-slot immunity unless its own innate bypasses it")  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
{
    u32 immunity, attack, breaker;
    PARAMETRIZE { immunity = ABILITY_WATER_ABSORB; attack = MOVE_SURF; breaker = ABILITY_NONE; }
    PARAMETRIZE { immunity = ABILITY_WATER_ABSORB; attack = MOVE_SURF; breaker = ABILITY_MOLD_BREAKER; }
    PARAMETRIZE { immunity = ABILITY_LEVITATE; attack = MOVE_EARTHQUAKE; breaker = ABILITY_NONE; }
    PARAMETRIZE { immunity = ABILITY_LEVITATE; attack = MOVE_EARTHQUAKE; breaker = ABILITY_TERAVOLT; }

    GIVEN {
        AI_FLAGS(KLEEN_AI_FLAGS);
        PLAYER(SPECIES_WOBBUFFET) { Innate(immunity); }
        OPPONENT(SPECIES_WOBBUFFET) {
            Moves(attack, MOVE_TACKLE);
            if (breaker) Innate(breaker);
        }
    } WHEN {
        TURN { EXPECT_MOVE(opponent, breaker ? attack : MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, breaker ? attack : MOVE_TACKLE, opponent);
        HP_BAR(player);
    } THEN {
        EXPECT_EQ(player->innate, immunity);
    }
}

AI_SINGLE_BATTLE_TEST("Kleen AI avoids priority into an innate Armor Tail or Dazzling")  /* AI_TRAIT_CHECKS ALLY_PRIORITY_GUARD DUAL_ABILITY_LOGIC */
{
    u32 ability;
    PARAMETRIZE { ability = ABILITY_ARMOR_TAIL; }
    PARAMETRIZE { ability = ABILITY_DAZZLING; }
    GIVEN {
        AI_FLAGS(KLEEN_AI_FLAGS);
        PLAYER(SPECIES_WOBBUFFET) { Innate(ability); }
        OPPONENT(SPECIES_WOBBUFFET) { Moves(MOVE_EXTREME_SPEED, MOVE_TACKLE); }
    } WHEN {
        TURN { EXPECT_MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        HP_BAR(player);
    }
}

AI_SINGLE_BATTLE_TEST("Kleen AI can choose Roar of Time against a Fairy")  /* AI_TRAIT_CHECKS ROAR_OF_TIME_ATTACK */
{
    GIVEN {
        AI_FLAGS(KLEEN_AI_FLAGS);
        PLAYER(SPECIES_CLEFABLE);
        OPPONENT(SPECIES_WOBBUFFET) { Moves(MOVE_ROAR_OF_TIME, MOVE_DRAGON_PULSE); }  /* ROAR_OF_TIME_ATTACK */
    } WHEN {
        TURN { EXPECT_MOVE(opponent, MOVE_ROAR_OF_TIME); }  /* ROAR_OF_TIME_ATTACK */
        TURN { EXPECT_MOVE(opponent, MOVE_ROAR_OF_TIME); }  /* ROAR_OF_TIME_ATTACK */
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ROAR_OF_TIME, opponent);  /* ROAR_OF_TIME_ATTACK */
        HP_BAR(player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ROAR_OF_TIME, opponent);  /* ROAR_OF_TIME_ATTACK */
        HP_BAR(player);
    }
}

SINGLE_BATTLE_TEST("Kleen signature attacks use their own speed bonus for turn order")
{
    u32 move, speed;
    PARAMETRIZE { move = MOVE_ABSOLUTE_ZERO; speed = 119; }  /* ABSOLUTE_ZERO_ATTACK */
    PARAMETRIZE { move = MOVE_ABSOLUTE_ZERO; speed = 121; }  /* ABSOLUTE_ZERO_ATTACK */
    PARAMETRIZE { move = MOVE_ROAR_OF_TIME; speed = 149; }  /* ROAR_OF_TIME_ATTACK */
    PARAMETRIZE { move = MOVE_ROAR_OF_TIME; speed = 151; }  /* ROAR_OF_TIME_ATTACK */
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(speed); }
    } WHEN {
        TURN { MOVE(player, move); MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        if (speed == 119 || speed == 149) {
            ANIMATION(ANIM_TYPE_MOVE, move, player);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
        } else {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
            ANIMATION(ANIM_TYPE_MOVE, move, player);
        }
    }
}

DOUBLE_BATTLE_TEST("Kleen Absolute Zero hits both opponents through Protect without hitting its ally")  /* ABSOLUTE_ZERO_ATTACK */
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_PROTECT); MOVE(playerLeft, MOVE_ABSOLUTE_ZERO); }  /* ABSOLUTE_ZERO_ATTACK */
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PROTECT, opponentLeft);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ABSOLUTE_ZERO, playerLeft);  /* ABSOLUTE_ZERO_ATTACK */
        HP_BAR(opponentLeft);
        HP_BAR(opponentRight);
    } THEN {
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
    }
}

SINGLE_BATTLE_TEST("Kleen Kyurem field shortcuts charge and hit once without consuming Power Herb")  /* ICE_CHARGE_MOVES */
{
    u32 move, ability;
    PARAMETRIZE { move = MOVE_ICE_BURN; ability = ABILITY_TURBOBLAZE; }
    PARAMETRIZE { move = MOVE_FREEZE_SHOCK; ability = ABILITY_TERAVOLT; }
    PARAMETRIZE { move = MOVE_ICE_BURN; ability = ABILITY_TRINITY_CORE; }  /* PERSONAL_TERRAIN COMPLETE_KYUREM PERSONAL_SUN */
    PARAMETRIZE { move = MOVE_FREEZE_SHOCK; ability = ABILITY_TRINITY_CORE; }  /* PERSONAL_TERRAIN COMPLETE_KYUREM PERSONAL_SUN */
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Item(ITEM_POWER_HERB); Innate(ability); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, move, secondaryEffect: FALSE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, player);
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        HP_BAR(opponent);
        NOT HP_BAR(opponent);
    } THEN {
        EXPECT_EQ(player->item, ITEM_POWER_HERB);
        EXPECT_EQ(player->statStages[move == MOVE_FREEZE_SHOCK ? STAT_ATK : STAT_SPATK], DEFAULT_STAT_STAGE + 1);
    }
}
