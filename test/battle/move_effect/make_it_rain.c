#include "global.h"
#include "battle_scripts.h"
#include "test/battle.h"
#include "battle_ai_util.h"

ASSUMPTIONS  /* BATTLE_TEST_COVERAGE */
{
    ASSUME(gBattleMoves[MOVE_MAKE_IT_RAIN].effect == EFFECT_PAY_DAY);
    ASSUME(gBattleMoves[MOVE_MAKE_IT_RAIN].argument2 == BattleScript_EffectMakeItRain);
    ASSUME(gBattleMoves[MOVE_MAKE_IT_RAIN].spreadMoveAndEffect);
}

// Kleen | Reproduce the reported lockup from the enemy side. Charm
// triggers Good as Gold before each attack. Both script chains must
// return, and an enemy's coins must never increase the player's payout.
SINGLE_BATTLE_TEST("Kleen Make It Rain resolves twice after Good as Gold stops Charm")
{
    GIVEN {
        PLAYER(SPECIES_UMBREON) { Speed(100); MaxHP(300); HP(300); SpDefense(200); }
        OPPONENT(SPECIES_GHOLDENGO) { Speed(50); SpAttack(80); Ability(ABILITY_GOOD_AS_GOLD); }
    } WHEN {
        TURN { MOVE(player, MOVE_CHARM); MOVE(opponent, MOVE_MAKE_IT_RAIN); }
        TURN { MOVE(player, MOVE_CHARM); MOVE(opponent, MOVE_MAKE_IT_RAIN); }
    } SCENE {
        ABILITY_POPUP(opponent, ABILITY_GOOD_AS_GOLD);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_MAKE_IT_RAIN, opponent);
        HP_BAR(player);
        ABILITY_POPUP(opponent, ABILITY_GOOD_AS_GOLD);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_MAKE_IT_RAIN, opponent);
        HP_BAR(player);
    } THEN {
        EXPECT_EQ(gPaydayMoney, 0);
        EXPECT_EQ(opponent->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 2);
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE);

        // Same number of hits to KO. Only Make It Rain has a self-drop.
        // A capped drop, Contrary or a Max replacement removes this cost.
        EXPECT_EQ(AI_WhichMoveBetter(MOVE_MAKE_IT_RAIN, MOVE_PAY_DAY, 1, 0, 2), 1);
        AI_DATA->shouldDynamax[1] = TRUE;
        EXPECT_EQ(AI_WhichMoveBetter(MOVE_MAKE_IT_RAIN, MOVE_PAY_DAY, 1, 0, 2), 2);
        AI_DATA->shouldDynamax[1] = FALSE;
        AI_DATA->abilities[1] = ABILITY_CONTRARY;
        EXPECT_EQ(AI_WhichMoveBetter(MOVE_MAKE_IT_RAIN, MOVE_PAY_DAY, 1, 0, 2), 2);
        AI_DATA->abilities[1] = ABILITY_GOOD_AS_GOLD;
        opponent->statStages[STAT_SPATK] = MIN_STAT_STAGE;
        EXPECT_EQ(AI_WhichMoveBetter(MOVE_MAKE_IT_RAIN, MOVE_PAY_DAY, 1, 0, 2), 2);
    }
}

SINGLE_BATTLE_TEST("Make It Rain lowers special attack by one stage")
{
    s16 damage[2];

    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_MAKE_IT_RAIN); }
        TURN { MOVE(player, MOVE_MAKE_IT_RAIN); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_MAKE_IT_RAIN, player);
        HP_BAR(opponent, captureDamage: &damage[0]);
        MESSAGE("Coins scattered everywhere!");
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, player);
        MESSAGE("Wobbuffet's Sp. Atk fell!");

        ANIMATION(ANIM_TYPE_MOVE, MOVE_MAKE_IT_RAIN, player);
        HP_BAR(opponent, captureDamage: &damage[1]);
        MESSAGE("Coins scattered everywhere!");
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, player);
        MESSAGE("Wobbuffet's Sp. Atk fell!");
    } THEN {
        EXPECT_MUL_EQ(damage[0], Q_4_12(0.66), damage[1]);
    }
}

DOUBLE_BATTLE_TEST("Make It Rain lowers special attack by one stage if it hits both targets")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_MAKE_IT_RAIN); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_MAKE_IT_RAIN, playerLeft);
        HP_BAR(opponentLeft);
        HP_BAR(opponentRight);
        // Kleen | Pay per hit and announce it just once, like the self-drop.
        MESSAGE("Coins scattered everywhere!");
        NOT MESSAGE("Coins scattered everywhere!");
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, playerLeft);
        MESSAGE("Wobbuffet's Sp. Atk fell!");
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 1);
    }
}

// Kleen | A blocked first recipient must not end the spread sequence
// or leave the announcement and self-drop latched on the following turn.
DOUBLE_BATTLE_TEST("Kleen Make It Rain counts three hits but only two drops across Protect")
{
    GIVEN {
        PLAYER(SPECIES_GHOLDENGO) { SpAttack(40); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_PROTECT); MOVE(playerLeft, MOVE_MAKE_IT_RAIN); }
        TURN { MOVE(playerLeft, MOVE_MAKE_IT_RAIN); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_MAKE_IT_RAIN, playerLeft);
        NOT HP_BAR(opponentLeft);
        HP_BAR(opponentRight);
        MESSAGE("Coins scattered everywhere!");
        NOT MESSAGE("Coins scattered everywhere!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_MAKE_IT_RAIN, playerLeft);
        HP_BAR(opponentLeft);
        HP_BAR(opponentRight);
        MESSAGE("Coins scattered everywhere!");
        NOT MESSAGE("Coins scattered everywhere!");
    } THEN {
        EXPECT_EQ(gPaydayMoney, 3 * 5 * playerLeft->level);
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 2);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
    }
}
