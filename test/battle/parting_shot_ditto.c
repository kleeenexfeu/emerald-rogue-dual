#include "global.h"
#include "test/battle.h"

// Kleen | Ditto only knows Transform. Select slot zero after it copies  [PARTING_SHOT_REACTIONS]
// Torracat, so the test cannot pass by giving Ditto Parting Shot directly.
// Both opponents are active. A healthy reserve on the player's side must
// never make the opposing side eligible to switch.
DOUBLE_BATTLE_TEST("Parting Shot copied by Ditto lowers both stats and continues with no reserve")  /* PARTING_SHOT_REACTIONS */
{
    u32 imposter, targetRight, fainted;
    PARAMETRIZE { imposter = TRUE;  targetRight = FALSE; fainted = FALSE; }
    PARAMETRIZE { imposter = TRUE;  targetRight = TRUE;  fainted = TRUE; }
    PARAMETRIZE { imposter = FALSE; targetRight = FALSE; fainted = TRUE; }
    PARAMETRIZE { imposter = FALSE; targetRight = TRUE;  fainted = FALSE; }
    GIVEN {
        PLAYER(SPECIES_TORRACAT) { Level(25); Ability(ABILITY_BLAZE); Moves(MOVE_PARTING_SHOT, MOVE_CELEBRATE); }
        PLAYER(SPECIES_AZUMARILL) { Level(25); Ability(ABILITY_HUGE_POWER); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_DITTO) { Level(25); Ability(imposter ? ABILITY_IMPOSTER : ABILITY_LIMBER); Moves(MOVE_TRANSFORM); }
        OPPONENT(SPECIES_OINKOLOGNE_MALE) { Level(25); }
        if (fainted) OPPONENT(SPECIES_WYNAUT) { HP(0); }
    } WHEN {
        if (!imposter) TURN { MOVE(opponentLeft, MOVE_TRANSFORM, target: playerLeft); }
        TURN { MOVE(opponentLeft, moveSlot: 0, target: targetRight ? playerRight : playerLeft); }
        TURN { MOVE(opponentLeft, moveSlot: 0, target: targetRight ? playerLeft : playerRight); }
    } SCENE {
        if (imposter) {
            ABILITY_POPUP(opponentLeft, ABILITY_IMPOSTER);
        } else {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_TRANSFORM, opponentLeft);
        }
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PARTING_SHOT, opponentLeft);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PARTING_SHOT, opponentLeft);
    } THEN {
        EXPECT(opponentLeft->status2 & STATUS2_TRANSFORMED);
        EXPECT_EQ(opponentLeft->species, SPECIES_TORRACAT);
        EXPECT_EQ(opponentRight->species, SPECIES_OINKOLOGNE_MALE);
        EXPECT_EQ(playerLeft->species, SPECIES_TORRACAT);
        EXPECT_EQ(playerRight->species, SPECIES_AZUMARILL);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(playerRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 1);
    }
}

// The reported text belongs to the player's normal recall. Check that the
// recall actually completes and Ditto acts again, including a variant with
// the other opponent underground during the switch.
DOUBLE_BATTLE_TEST("Parting Shot copied by Ditto allows Azumarill to switch on the next turn")  /* PARTING_SHOT_REACTIONS */
{
    u32 dig;
    PARAMETRIZE { dig = FALSE; }
    PARAMETRIZE { dig = TRUE; }
    GIVEN {
        PLAYER(SPECIES_TORRACAT) { Level(25); Ability(ABILITY_BLAZE); Moves(MOVE_PARTING_SHOT, MOVE_CELEBRATE); }
        PLAYER(SPECIES_AZUMARILL) { Level(25); Ability(ABILITY_HUGE_POWER); }
        PLAYER(SPECIES_SNORLAX) { Level(25); Ability(ABILITY_THICK_FAT); }
        OPPONENT(SPECIES_DITTO) { Level(25); Ability(ABILITY_IMPOSTER); Moves(MOVE_TRANSFORM); }
        OPPONENT(SPECIES_OINKOLOGNE_MALE) { Level(25); }
    } WHEN {
        TURN {
            MOVE(opponentLeft, moveSlot: 0, target: playerRight);
            if (dig) MOVE(opponentRight, MOVE_DIG, target: playerRight);
        }
        TURN {
            SWITCH(playerRight, 2);
            MOVE(opponentLeft, moveSlot: 0, target: playerLeft);
            if (dig) SKIP_TURN(opponentRight);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PARTING_SHOT, opponentLeft);
        MESSAGE("Azumarill, that's enough! Come back!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PARTING_SHOT, opponentLeft);
    } THEN {
        EXPECT_EQ(playerRight->species, SPECIES_SNORLAX);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 1);
        EXPECT(opponentLeft->status2 & STATUS2_TRANSFORMED);
    }
}

DOUBLE_BATTLE_TEST("Parting Shot copied by Ditto still switches to a healthy reserve")  /* PARTING_SHOT_REACTIONS */
{
    GIVEN {
        PLAYER(SPECIES_TORRACAT) { Ability(ABILITY_BLAZE); Moves(MOVE_PARTING_SHOT, MOVE_CELEBRATE); }
        PLAYER(SPECIES_AZUMARILL) { Ability(ABILITY_HUGE_POWER); }
        OPPONENT(SPECIES_DITTO) { Ability(ABILITY_IMPOSTER); Moves(MOVE_TRANSFORM); }
        OPPONENT(SPECIES_OINKOLOGNE_MALE);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(opponentLeft, moveSlot: 0, target: playerRight); SEND_OUT(opponentLeft, 2); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PARTING_SHOT, opponentLeft);
    } THEN {
        EXPECT_EQ(opponentLeft->species, SPECIES_WYNAUT);
        EXPECT(!(opponentLeft->status2 & STATUS2_TRANSFORMED));
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(playerRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 1);
    }
}
