#include "global.h"
#include "test/battle.h"

// Kleen | The upper byte of the real animation command carries the
// recipients. Stage assertions alone cannot detect sequential overlays.
#define BOTH_FOES ((1u << B_POSITION_OPPONENT_LEFT) | (1u << B_POSITION_OPPONENT_RIGHT))
#define BOTH_PLAYERS ((1u << B_POSITION_PLAYER_LEFT) | (1u << B_POSITION_PLAYER_RIGHT))

DOUBLE_BATTLE_TEST("Kleen spread Intimidate lowers both foes before either reacts")
{
    bool32 innate;
    PARAMETRIZE { innate = FALSE; }
    PARAMETRIZE { innate = TRUE; }

    GIVEN {
        PLAYER(SPECIES_MANKEY) { Ability(ABILITY_DEFIANT); Innate(ABILITY_COMPETITIVE); }
        PLAYER(SPECIES_WYNAUT) { Innate(ABILITY_DEFIANT); Item(ITEM_ADRENALINE_ORB); }
        OPPONENT(SPECIES_ARBOK) {
            if (innate) { Ability(ABILITY_SHED_SKIN); Innate(ABILITY_INTIMIDATE); }
            else Ability(ABILITY_INTIMIDATE);
        }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {}
    } SCENE {
        ABILITY_POPUP(opponentLeft, ABILITY_INTIMIDATE);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, playerLeft);
        MESSAGE("Intimidate cut Mankey and Wynaut's Attack!");
        ABILITY_POPUP(playerLeft, ABILITY_DEFIANT);
        ABILITY_POPUP(playerLeft, ABILITY_COMPETITIVE);
        ABILITY_POPUP(playerRight, ABILITY_DEFIANT);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, playerRight);
    } THEN {
        EXPECT_EQ(gBattleTestRunnerState->data.firstStatMask, BOTH_PLAYERS);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerRight->item, ITEM_NONE);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Intimidate on switch skips Clear Amulet and triggers Rattled once")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        PLAYER(SPECIES_GYARADOS) { Ability(ABILITY_INTIMIDATE); }
        OPPONENT(SPECIES_SUDOWOODO) { Ability(ABILITY_RATTLED); }
        OPPONENT(SPECIES_MANKEY) { Ability(ABILITY_DEFIANT); Item(ITEM_CLEAR_AMULET); }
    } WHEN {
        TURN { SWITCH(playerRight, 2); }
    } SCENE {
        ABILITY_POPUP(playerRight, ABILITY_INTIMIDATE);
        MESSAGE("Gyarados's Intimidate cuts Foe Sudowoodo's attack!");
        ABILITY_POPUP(opponentLeft, ABILITY_RATTLED);
        NOT ABILITY_POPUP(opponentRight, ABILITY_DEFIANT);
    } THEN {
        EXPECT_EQ(gBattleTestRunnerState->data.firstStatMask, 1u << B_POSITION_OPPONENT_LEFT);
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread damaging and status moves share a single drop animation and message")
{
    u32 move, stat, stages;
    PARAMETRIZE { move = MOVE_SNARL; stat = STAT_SPATK; stages = 1; }
    PARAMETRIZE { move = MOVE_BREAKING_SWIPE; stat = STAT_ATK; stages = 1; }
    PARAMETRIZE { move = MOVE_ICY_WIND; stat = STAT_SPEED; stages = 1; }
    PARAMETRIZE { move = MOVE_STRUGGLE_BUG; stat = STAT_SPATK; stages = 1; }
    PARAMETRIZE { move = MOVE_GROWL; stat = STAT_ATK; stages = 1; }
    PARAMETRIZE { move = MOVE_LEER; stat = STAT_DEF; stages = 1; }
    PARAMETRIZE { move = MOVE_STRING_SHOT; stat = STAT_SPEED; stages = 2; }

    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerRight, move); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, playerRight);
        if (gBattleMoves[move].power)
        {
            HP_BAR(opponentLeft);
            HP_BAR(opponentRight);
        }
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, opponentLeft);
        if (stat == STAT_ATK)
            MESSAGE("Wynaut and Wobbuffet's Attack fell!");
        else if (stat == STAT_DEF)
            MESSAGE("Wynaut and Wobbuffet's Defense fell!");
        else if (stat == STAT_SPATK)
            MESSAGE("Wynaut and Wobbuffet's Sp. Atk fell!");
        else if (stages == 2)
            MESSAGE("Wynaut and Wobbuffet's Speed harshly fell!");
        else
            MESSAGE("Wynaut and Wobbuffet's Speed fell!");
        NOT ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, opponentRight);
    } THEN {
        EXPECT_EQ(gBattleTestRunnerState->data.firstStatMask, BOTH_FOES);
        EXPECT_EQ(opponentLeft->statStages[stat], DEFAULT_STAT_STAGE - stages);
        EXPECT_EQ(opponentRight->statStages[stat], DEFAULT_STAT_STAGE - stages);
        EXPECT_EQ(playerLeft->statStages[stat], DEFAULT_STAT_STAGE);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Bulldoze includes the partner but only opposing drops trigger Defiant")
{
    GIVEN {
        PLAYER(SPECIES_WYNAUT);
        PLAYER(SPECIES_MANKEY) { Ability(ABILITY_DEFIANT); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_PRIMEAPE) { Ability(ABILITY_DEFIANT); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_BULLDOZE); }
    } SCENE {
        MESSAGE("Wobbuffet, Mankey and Primeape's Speed fell!");
        NOT ABILITY_POPUP(playerRight, ABILITY_DEFIANT);
        ABILITY_POPUP(opponentRight, ABILITY_DEFIANT);
    } THEN {
        EXPECT_EQ(gBattleTestRunnerState->data.firstStatMask, BOTH_FOES | (1u << B_POSITION_PLAYER_RIGHT));
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread one drop keeps its normal text when another target blocks the secondary")
{
    u32 blocker;
    PARAMETRIZE { blocker = ABILITY_SHIELD_DUST; }
    PARAMETRIZE { blocker = ABILITY_CLEAR_BODY; }
    PARAMETRIZE { blocker = ABILITY_NONE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) {
            if (blocker) Innate(blocker);
            else { Item(ITEM_COVERT_CLOAK); Innate(ABILITY_MIRROR_ARMOR); }
        }
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SNARL); }
    } SCENE {
        HP_BAR(opponentLeft);
        HP_BAR(opponentRight);
        MESSAGE("Foe Wynaut's Sp. Atk fell!");
    } THEN {
        EXPECT_EQ(gBattleTestRunnerState->data.firstStatMask, 1u << B_POSITION_OPPONENT_RIGHT);
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 1);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Mirror Armor reflects Snarl and preserves the other recipient")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { Innate(ABILITY_MIRROR_ARMOR); }
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SNARL); }
    } SCENE {
        ABILITY_POPUP(opponentLeft, ABILITY_MIRROR_ARMOR);
        MESSAGE("Wobbuffet's Sp. Atk fell!");
        MESSAGE("Foe Wynaut's Sp. Atk fell!");
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 1);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Simple shares the overlay but reports each actual magnitude and stops at the cap")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { Innate(ABILITY_SIMPLE); }
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_STRING_SHOT); }
        TURN { MOVE(playerLeft, MOVE_STRING_SHOT); }
        TURN { MOVE(playerLeft, MOVE_STRING_SHOT); }
    } SCENE {
        MESSAGE("Foe Wobbuffet's Speed severely fell!");
        MESSAGE("Foe Wynaut's Speed harshly fell!");
        MESSAGE("Wobbuffet and Wynaut's Speed harshly fell!");
        MESSAGE("Foe Wynaut's Speed harshly fell!");
    } THEN {
        EXPECT_EQ(gBattleTestRunnerState->data.firstStatMask, BOTH_FOES);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPEED], MIN_STAT_STAGE);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], MIN_STAT_STAGE);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Venom Drench resolves each stat on both poisoned foes")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { Status1(STATUS1_POISON); }
        OPPONENT(SPECIES_WYNAUT) { Status1(STATUS1_POISON); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_VENOM_DRENCH); }
    } SCENE {
        MESSAGE("Wobbuffet and Wynaut's Attack fell!");
        MESSAGE("Wobbuffet and Wynaut's Sp. Atk fell!");
        MESSAGE("Wobbuffet and Wynaut's Speed fell!");
    } THEN {
        EXPECT_EQ(gBattleTestRunnerState->data.firstStatMask, BOTH_FOES);
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 1);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Max Strike secondary reaches both foes even when only one takes damage")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_TACKLE, target: opponentRight, dynamax: TRUE); }
    } SCENE {
        HP_BAR(opponentRight);
        MESSAGE("Wobbuffet and Wynaut's Speed fell!");
    } THEN {
        EXPECT_EQ(gBattleTestRunnerState->data.firstStatMask, BOTH_FOES);
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_LT(opponentRight->hp, opponentRight->maxHP);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 1);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread sound drops still share the overlay behind two Substitutes")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_SUBSTITUTE); MOVE(opponentRight, MOVE_SUBSTITUTE); }
        TURN { MOVE(playerLeft, MOVE_SNARL); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SNARL, playerLeft);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, opponentLeft);
        MESSAGE("Wobbuffet and Wynaut's Sp. Atk fell!");
    } THEN {
        EXPECT_EQ(gBattleTestRunnerState->data.firstStatMask, BOTH_FOES);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 1);
        EXPECT(opponentLeft->status2 & STATUS2_SUBSTITUTE);
        EXPECT(opponentRight->status2 & STATUS2_SUBSTITUTE);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread suppression lets a drop reach only the intended foes")
{
    bool32 suppress;
    PARAMETRIZE { suppress = FALSE; }
    PARAMETRIZE { suppress = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { if (suppress) Innate(ABILITY_MOLD_BREAKER); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { Innate(ABILITY_CLEAR_BODY); }
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_BREAKING_SWIPE); }
    } THEN {
        EXPECT_EQ(gBattleTestRunnerState->data.firstStatMask, suppress ? BOTH_FOES : (1u << B_POSITION_OPPONENT_RIGHT));
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE - suppress);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
    }
}
