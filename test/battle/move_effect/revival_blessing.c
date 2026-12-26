#include "global.h"
#include "test/battle.h"
#include "battle_script_commands.h"

// Note: Since these tests are recorded battle, they don't test the right battle controller
// behaviors. These have been tested in-game, in double, in multi, and in link battles. AI will always
// revive their first fainted party member in order.

#if B_EXPANDED_MOVE_NAMES
#define REVIVAL_BLESSING "Revival Blessing"
#else
#define REVIVAL_BLESSING "RevivlBlesng"
#endif

ASSUMPTIONS
{
    ASSUME(gBattleMoves[MOVE_REVIVAL_BLESSING].effect == EFFECT_REVIVAL_BLESSING);
}

SINGLE_BATTLE_TEST("Revival Blessing revives a chosen fainted party member for the player")  /* BATTLE_TEST_COVERAGE */
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET) { HP(0); }
        PLAYER(SPECIES_WYNAUT) { HP(0); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_REVIVAL_BLESSING); SEND_OUT(player, 2); }
    } SCENE {
        MESSAGE("Wobbuffet used " REVIVAL_BLESSING "!");
        MESSAGE("Wynaut was revived and is ready to fight again!");
    }
}

SINGLE_BATTLE_TEST("Revival Blessing revives a fainted party member for an opponent")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_RAICHU);
        OPPONENT(SPECIES_PICHU) { HP(0); }
        OPPONENT(SPECIES_PIKACHU) { HP(0); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_REVIVAL_BLESSING); SEND_OUT(opponent, 1); }
    } SCENE {
        MESSAGE("Foe Raichu used " REVIVAL_BLESSING "!");
        MESSAGE("Pichu was revived and is ready to fight again!");
    }
}

SINGLE_BATTLE_TEST("Revival Blessing fails if no party members are fainted")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_REVIVAL_BLESSING); }
    } SCENE {
        MESSAGE("Wobbuffet used " REVIVAL_BLESSING "!");
        MESSAGE("But it failed!");
    }
}

DOUBLE_BATTLE_TEST("Revival Blessing restricts each trainer to their own three party slots")  /* EVEN_DOUBLE_TEAMS */
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WYNAUT) { HP(0); }
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN {}
    } THEN {
        // Recorded battles use a shared controller. Test the actual target
        // selector with the split-party flag the two-trainer controller sets.
        gBattleTypeFlags |= BATTLE_TYPE_TWO_OPPONENTS;
        EXPECT_EQ(GetFirstFaintedPartyIndex(B_POSITION_OPPONENT_LEFT), PARTY_SIZE);
        EXPECT_EQ(GetFirstFaintedPartyIndex(B_POSITION_OPPONENT_RIGHT), 4);
    }
}

DOUBLE_BATTLE_TEST("A revived partner loses its pending action that turn")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        PLAYER(SPECIES_WYNAUT) { Speed(90); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(80); }
        OPPONENT(SPECIES_WYNAUT) { Speed(10); HP(1); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_TACKLE, target: opponentRight);
            MOVE(opponentLeft, MOVE_REVIVAL_BLESSING);
            SEND_OUT(opponentLeft, 1);
            MOVE(opponentRight, MOVE_SPLASH);
        }
    } SCENE {
        MESSAGE("Foe Wynaut fainted!");
        MESSAGE("Wynaut was revived and is ready to fight again!");
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_SPLASH, opponentRight);
    }
}
