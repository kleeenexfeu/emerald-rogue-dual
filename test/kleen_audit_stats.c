#include "global.h"
#include "test/battle.h"

// Kleen | A team boost starts from the same signed change for both allies.
// A reversal on the user must not reverse the partner's boost as well.
DOUBLE_BATTLE_TEST("Kleen spread audit Max Knuckle resolves Contrary independently for both allies")
{
    bool32 reversePartner;
    PARAMETRIZE { reversePartner = FALSE; }
    PARAMETRIZE { reversePartner = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Innate(ABILITY_CONTRARY); }
        PLAYER(SPECIES_WYNAUT) { if (reversePartner) Ability(ABILITY_CONTRARY); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_BRICK_BREAK, target: opponentLeft, dynamax: TRUE); }
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + (reversePartner ? -1 : 1));
    }
}

// Intimidate can trigger both traits on one recipient. An Orb is a third,
// independent effect, and a second recipient still needs its own reactions.
DOUBLE_BATTLE_TEST("Kleen spread audit Intimidate triggers Rattled alongside Defiant and Competitive")
{
    bool32 swap;
    PARAMETRIZE { swap = FALSE; }
    PARAMETRIZE { swap = TRUE; }
    GIVEN {
        PLAYER(SPECIES_MANKEY) {
            Ability(swap ? ABILITY_RATTLED : ABILITY_DEFIANT);
            Innate(swap ? ABILITY_DEFIANT : ABILITY_RATTLED);
            Item(ITEM_ADRENALINE_ORB);
        }
        PLAYER(SPECIES_WYNAUT) {
            Ability(swap ? ABILITY_COMPETITIVE : ABILITY_RATTLED);
            Innate(swap ? ABILITY_RATTLED : ABILITY_COMPETITIVE);
        }
        OPPONENT(SPECIES_ARBOK) { Ability(ABILITY_INTIMIDATE); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {}
    } SCENE {
        ABILITY_POPUP(playerLeft, ABILITY_DEFIANT);
        ABILITY_POPUP(playerLeft, ABILITY_RATTLED);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, playerLeft);
        ABILITY_POPUP(playerRight, ABILITY_COMPETITIVE);
        ABILITY_POPUP(playerRight, ABILITY_RATTLED);
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerLeft->item, ITEM_NONE);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(playerRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
    }
}

SINGLE_BATTLE_TEST("Kleen spread audit single Intimidate also resolves both drop reactions")
{
    GIVEN {
        PLAYER(SPECIES_MANKEY) { Ability(ABILITY_RATTLED); Innate(ABILITY_DEFIANT); }
        OPPONENT(SPECIES_ARBOK) { Ability(ABILITY_INTIMIDATE); }
    } WHEN {
        TURN {}
    } SCENE {
        ABILITY_POPUP(player, ABILITY_DEFIANT);
        ABILITY_POPUP(player, ABILITY_RATTLED);
    } THEN {
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread audit Supersweet Syrup preserves both Adrenaline Orbs")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Item(ITEM_ADRENALINE_ORB); Innate(ABILITY_DEFIANT); }
        PLAYER(SPECIES_WYNAUT) { Item(ITEM_ADRENALINE_ORB); Innate(ABILITY_CONTRARY); }
        OPPONENT(SPECIES_DIPPLIN) { Ability(ABILITY_SUPERSWEET_SYRUP); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {}
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_EVASION], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->statStages[STAT_EVASION], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerLeft->item, ITEM_ADRENALINE_ORB);
        EXPECT_EQ(playerRight->item, ITEM_ADRENALINE_ORB);
        EXPECT_EQ(playerLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
    }
}

// Stat loss reactions must follow the actual direction, including when
// the move prints from the usual stat-down message table after Contrary.
DOUBLE_BATTLE_TEST("Kleen spread audit a Contrary gain cannot trigger Defiant or Competitive")
{
    bool32 maxMove;
    PARAMETRIZE { maxMove = FALSE; }
    PARAMETRIZE { maxMove = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_MANKEY) { Ability(ABILITY_DEFIANT); Innate(ABILITY_CONTRARY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_CONTRARY); Innate(ABILITY_COMPETITIVE); }
    } WHEN {
        TURN {
            if (maxMove) MOVE(playerLeft, MOVE_TACKLE, target: opponentLeft, dynamax: TRUE);
            else MOVE(playerLeft, MOVE_GROWL);
        }
    } THEN {
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + !maxMove);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + !maxMove);
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + maxMove);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + maxMove);
    }
}

// The relevant cap for a copied boost is the one the holder moves towards.
// Check both the initial queue and the recheck after Opportunist resolves.
DOUBLE_BATTLE_TEST("Kleen spread audit Contrary checks the lower cap for Opportunist and Mirror Herb")
{
    s32 start;
    PARAMETRIZE { start = 6; }
    PARAMETRIZE { start = -5; }
    PARAMETRIZE { start = -6; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            Ability(ABILITY_OPPORTUNIST); Innate(ABILITY_CONTRARY); Item(ITEM_MIRROR_HERB);
        }
        PLAYER(SPECIES_WYNAUT) { Ability(ABILITY_CONTRARY); Item(ITEM_MIRROR_HERB); }
        OPPONENT(SPECIES_MANKEY);
        OPPONENT(SPECIES_WOBBUFFET);
        gBattleTestRunnerState->data.startingStages[B_POSITION_PLAYER_LEFT][STAT_ATK] = start;
        gBattleTestRunnerState->data.startingStages[B_POSITION_PLAYER_RIGHT][STAT_ATK] = start;
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_SWORDS_DANCE); }
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], start == 6 ? DEFAULT_STAT_STAGE + 2 : MIN_STAT_STAGE);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], start == 6 ? DEFAULT_STAT_STAGE + 4 : MIN_STAT_STAGE);
        EXPECT_EQ(playerLeft->item, start == 6 ? ITEM_NONE : ITEM_MIRROR_HERB);
        EXPECT_EQ(playerRight->item, start == -6 ? ITEM_MIRROR_HERB : ITEM_NONE);
    }
}

// A reflection is a drop inflicted by the Mirror Armor holder. Give the
// original user its reactions, then restore the other target's normal hit.
DOUBLE_BATTLE_TEST("Kleen spread audit Mirror Armor attributes the reflection to the opponent")
{
    bool32 right;
    PARAMETRIZE { right = FALSE; }
    PARAMETRIZE { right = TRUE; }
    GIVEN {
        PLAYER(SPECIES_MANKEY) { Ability(ABILITY_DEFIANT); Innate(ABILITY_COMPETITIVE); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { if (!right) Innate(ABILITY_MIRROR_ARMOR); }
        OPPONENT(SPECIES_WYNAUT) { if (right) Ability(ABILITY_MIRROR_ARMOR); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SNARL); }
    } SCENE {
        ABILITY_POPUP(right ? opponentRight : opponentLeft, ABILITY_MIRROR_ARMOR);
        ABILITY_POPUP(playerLeft, ABILITY_DEFIANT);
        ABILITY_POPUP(playerLeft, ABILITY_COMPETITIVE);
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - right);
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - !right);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread audit Mirror Armor has no drop to reflect at its lower cap")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { Innate(ABILITY_MIRROR_ARMOR); }
        OPPONENT(SPECIES_WYNAUT);
        gBattleTestRunnerState->data.startingStages[B_POSITION_OPPONENT_LEFT][STAT_SPATK] = -6;
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SNARL); }
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPATK], MIN_STAT_STAGE);
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 1);
    }
}

// Kleen | A damage secondary bypasses the statbuffchange command. In
// singles it still needs a fresh drop direction after a positive change.
SINGLE_BATTLE_TEST("Kleen spread audit a single damaging drop after a rise still triggers both traits")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT) { Ability(ABILITY_DEFIANT); Innate(ABILITY_COMPETITIVE); }
    } WHEN {
        TURN { MOVE(player, MOVE_SWORDS_DANCE); }
        TURN { MOVE(player, MOVE_STRUGGLE_BUG); }
    } SCENE {
        MESSAGE("Foe Wynaut's Sp. Atk fell!");
        ABILITY_POPUP(opponent, ABILITY_DEFIANT);
        ABILITY_POPUP(opponent, ABILITY_COMPETITIVE);
    } THEN {
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponent->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 1);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread audit Mirror Armor on an ally cannot trigger Defiant")
{
    GIVEN {
        PLAYER(SPECIES_MANKEY) { Ability(ABILITY_DEFIANT); }
        PLAYER(SPECIES_WYNAUT) { Innate(ABILITY_MIRROR_ARMOR); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_BULLDOZE); }
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 1);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread audit Mirror Armor reflects Sticky Web to its setter before Defiant")
{
    GIVEN {
        PLAYER(SPECIES_MANKEY) { Ability(ABILITY_DEFIANT); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
        OPPONENT(SPECIES_SHINX) { Ability(ABILITY_RIVALRY); Innate(ABILITY_MIRROR_ARMOR); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_STICKY_WEB); }
        TURN { SWITCH(opponentRight, 2); }
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(opponentRight->species, SPECIES_SHINX);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
    }
}

// A switch-in can lower both opponents' evasion outside any move. Waiting
// until move-end would leave both affected for the first attack.
DOUBLE_BATTLE_TEST("Kleen spread audit Supersweet Syrup resolves existing White Herbs before the next move")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Item(ITEM_WHITE_HERB); Speed(200); }
        PLAYER(SPECIES_WYNAUT) { Item(ITEM_WHITE_HERB); Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(50); }
        OPPONENT(SPECIES_WYNAUT) { Speed(40); }
        OPPONENT(SPECIES_DIPPLIN) { Speed(30); Ability(ABILITY_SUPERSWEET_SYRUP); }
    } WHEN {
        TURN { SWITCH(opponentRight, 2); MOVE(playerLeft, MOVE_TACKLE, target: opponentLeft); }
    } SCENE {
        ABILITY_POPUP(opponentRight, ABILITY_SUPERSWEET_SYRUP);
        MESSAGE("Wobbuffet's White Herb restored its status!");
        MESSAGE("Wynaut's White Herb restored its status!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, playerLeft);
    } THEN {
        EXPECT_EQ(playerLeft->item, ITEM_NONE);
        EXPECT_EQ(playerRight->item, ITEM_NONE);
        EXPECT_EQ(playerLeft->statStages[STAT_EVASION], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerRight->statStages[STAT_EVASION], DEFAULT_STAT_STAGE);
    }
}
