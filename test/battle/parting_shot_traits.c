#include "global.h"
#include "test/battle.h"

// Parting Shot makes two independent drops. Each can trigger both reactions.  [DROP_REACTIONS PARTING_SHOT_REACTIONS]
// The first shot therefore gives +4 - 1 = +3 in each attacking stat. Copying
// positive changes with Opportunist gives +4, whereas Costar copies the net +3.  [OPPORTUNIST_COPY PARTING_SHOT_REACTIONS]
SINGLE_BATTLE_TEST("Parting Shot triggers both traits on each drop even without a switch")  /* DROP_REACTIONS PARTING_SHOT_REACTIONS */
{
    u32 primary, innate;  /* DUAL_ABILITY_LOGIC */
    PARAMETRIZE { primary = ABILITY_DEFIANT; innate = ABILITY_COMPETITIVE; }
    PARAMETRIZE { primary = ABILITY_COMPETITIVE; innate = ABILITY_DEFIANT; }
    GIVEN {
        PLAYER(SPECIES_MANKEY) { Ability(primary); Innate(innate); }
        OPPONENT(SPECIES_SMEARGLE) { Ability(ABILITY_OWN_TEMPO); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_PARTING_SHOT); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PARTING_SHOT, opponent);
        ABILITY_POPUP(player, ABILITY_DEFIANT);
        ABILITY_POPUP(player, ABILITY_COMPETITIVE);
        ABILITY_POPUP(player, ABILITY_DEFIANT);
        ABILITY_POPUP(player, ABILITY_COMPETITIVE);
    } THEN {
        EXPECT_EQ(player->ability, primary);
        EXPECT_EQ(player->innate, innate);
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(player->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponent->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Parting Shot repeats without reserves and restores only the stat below the cap")  /* DROP_REACTIONS PARTING_SHOT_REACTIONS */
{
    u32 primary, innate;  /* DUAL_ABILITY_LOGIC */
    PARAMETRIZE { primary = ABILITY_DEFIANT; innate = ABILITY_COMPETITIVE; }
    PARAMETRIZE { primary = ABILITY_COMPETITIVE; innate = ABILITY_DEFIANT; }
    GIVEN {
        PLAYER(SPECIES_MANKEY) { Ability(primary); Innate(innate); }
        OPPONENT(SPECIES_SMEARGLE) { Ability(ABILITY_OWN_TEMPO); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_PARTING_SHOT); }
        TURN { MOVE(opponent, MOVE_PARTING_SHOT); }
        TURN { MOVE(opponent, MOVE_PARTING_SHOT); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PARTING_SHOT, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PARTING_SHOT, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PARTING_SHOT, opponent);
        // Both are at +6 before shot three. Each drop opens only its own slot.
        ABILITY_POPUP(player, ABILITY_DEFIANT);
        ABILITY_POPUP(player, ABILITY_COMPETITIVE);
        NONE_OF {
            ABILITY_POPUP(player, ABILITY_DEFIANT);
            ABILITY_POPUP(player, ABILITY_COMPETITIVE);
        }
    } THEN {
        EXPECT_EQ(player->statStages[STAT_ATK], MAX_STAT_STAGE);
        EXPECT_EQ(player->statStages[STAT_SPATK], MAX_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Parting Shot lets the same foe pivot twice without resetting the defender")  /* DROP_REACTIONS PARTING_SHOT_REACTIONS */
{
    u32 primary, innate;  /* DUAL_ABILITY_LOGIC */
    PARAMETRIZE { primary = ABILITY_DEFIANT; innate = ABILITY_COMPETITIVE; }
    PARAMETRIZE { primary = ABILITY_COMPETITIVE; innate = ABILITY_DEFIANT; }
    GIVEN {
        PLAYER(SPECIES_MANKEY) { Ability(primary); Innate(innate); }
        OPPONENT(SPECIES_SMEARGLE) { Ability(ABILITY_OWN_TEMPO); }
        OPPONENT(SPECIES_MAGIKARP);
    } WHEN {
        TURN { MOVE(opponent, MOVE_PARTING_SHOT); SEND_OUT(opponent, 1); }
        TURN { SWITCH(opponent, 0); }
        TURN { MOVE(opponent, MOVE_PARTING_SHOT); SEND_OUT(opponent, 1); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PARTING_SHOT, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PARTING_SHOT, opponent);
    } THEN {
        EXPECT_EQ(opponent->species, SPECIES_MAGIKARP);
        EXPECT_EQ(player->statStages[STAT_ATK], MAX_STAT_STAGE);
        EXPECT_EQ(player->statStages[STAT_SPATK], MAX_STAT_STAGE);
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponent->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
    }
}

DOUBLE_BATTLE_TEST("Parting Shot gives Opportunist the boosts and a late Costar the net stages")  /* DROP_REACTIONS OPPORTUNIST_COPY PARTING_SHOT_REACTIONS */
{
    u32 primary, innate, late;  /* DUAL_ABILITY_LOGIC */
    PARAMETRIZE { primary = ABILITY_DEFIANT; innate = ABILITY_COMPETITIVE; late = TRUE; }
    PARAMETRIZE { primary = ABILITY_COMPETITIVE; innate = ABILITY_DEFIANT; late = TRUE; }
    PARAMETRIZE { primary = ABILITY_DEFIANT; innate = ABILITY_COMPETITIVE; late = FALSE; }
    PARAMETRIZE { primary = ABILITY_COMPETITIVE; innate = ABILITY_DEFIANT; late = FALSE; }
    GIVEN {
        PLAYER(SPECIES_MANKEY) { Ability(primary); Innate(innate); }
        PLAYER(SPECIES_FLAMIGO) { Ability(late ? ABILITY_SCRAPPY : ABILITY_COSTAR); }
        PLAYER(SPECIES_FLAMIGO) { Ability(ABILITY_COSTAR); }
        OPPONENT(SPECIES_SMEARGLE) { Ability(ABILITY_OWN_TEMPO); }
        OPPONENT(SPECIES_ESPATHRA) { Ability(ABILITY_OPPORTUNIST); }
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_PARTING_SHOT, target: playerLeft); }
        if (late) TURN { SWITCH(playerRight, 2); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PARTING_SHOT, opponentLeft);
        ABILITY_POPUP(opponentRight, ABILITY_OPPORTUNIST);
        if (late) {
            ABILITY_POPUP(playerRight, ABILITY_COSTAR);
        } else {
            NOT ABILITY_POPUP(playerRight, ABILITY_COSTAR);
        }
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + (late ? 3 : 0));
        EXPECT_EQ(playerRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + (late ? 3 : 0));
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 4);
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 4);
    }
}

// Both sides have a bench. The switch is mandatory even if the passive
// reactions filled the stat stages. A Costar that stays in must not recopy.  [PARTING_SHOT_REACTIONS]
DOUBLE_BATTLE_TEST("Parting Shot pivots twice while Costar and Opportunist keep separate boosts")  /* DROP_REACTIONS OPPORTUNIST_COPY PARTING_SHOT_REACTIONS */
{
    u32 primary, innate;  /* DUAL_ABILITY_LOGIC */
    PARAMETRIZE { primary = ABILITY_DEFIANT; innate = ABILITY_COMPETITIVE; }
    PARAMETRIZE { primary = ABILITY_COMPETITIVE; innate = ABILITY_DEFIANT; }
    GIVEN {
        PLAYER(SPECIES_MANKEY) { Ability(primary); Innate(innate); }
        PLAYER(SPECIES_MAGIKARP);
        PLAYER(SPECIES_FLAMIGO) { Ability(ABILITY_SCRAPPY); Innate(ABILITY_COSTAR); }
        OPPONENT(SPECIES_SMEARGLE) { Ability(ABILITY_OWN_TEMPO); }
        OPPONENT(SPECIES_ESPATHRA) { Ability(ABILITY_FRISK); Innate(ABILITY_OPPORTUNIST); }
        OPPONENT(SPECIES_FEEBAS);
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_PARTING_SHOT, target: playerLeft); SEND_OUT(opponentLeft, 2); }
        TURN { SWITCH(playerRight, 2); SWITCH(opponentLeft, 0); }
        TURN { MOVE(opponentLeft, MOVE_PARTING_SHOT, target: playerLeft); SEND_OUT(opponentLeft, 2); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PARTING_SHOT, opponentLeft);
        ABILITY_POPUP(opponentRight, ABILITY_OPPORTUNIST);
        ABILITY_POPUP(playerRight, ABILITY_COSTAR);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PARTING_SHOT, opponentLeft);
        ABILITY_POPUP(opponentRight, ABILITY_OPPORTUNIST);
        NOT ABILITY_POPUP(playerRight, ABILITY_COSTAR);
    } THEN {
        EXPECT_EQ(opponentLeft->species, SPECIES_FEEBAS);
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], MAX_STAT_STAGE);
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], MAX_STAT_STAGE);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(playerRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], MAX_STAT_STAGE);
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], MAX_STAT_STAGE);
    }
}
