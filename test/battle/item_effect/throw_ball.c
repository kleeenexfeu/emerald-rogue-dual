#include "global.h"
#include "test/battle.h"
#include "item_use.h"
#include "event_data.h"

DOUBLE_BATTLE_TEST("Two wild opponents prevent throwing a ball until one faints")  /* GUARANTEED_CATCH */
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN {}
    } THEN {
        gBattleTypeFlags &= ~BATTLE_TYPE_TRAINER;
        EXPECT_EQ(GetBallThrowableState(0), BALL_THROW_UNABLE_TWO_MONS);
        opponentRight->hp = 0;
        EXPECT(CanThrowBall());
    }
}

SINGLE_BATTLE_TEST("A full party can still catch into the last free PC slot")  /* PC_BOX_EXPANSION RUN_CATCH_FLOW CATCH_COMPARISON GUARANTEED_CATCH */
{
    u32 box, slot;
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN {}
    } THEN {
        gBattleTypeFlags &= ~BATTLE_TYPE_TRAINER;
        for (box = 0; box < TOTAL_BOXES_COUNT; box++)
            for (slot = 0; slot < IN_BOX_COUNT; slot++)
                gSaveBlockPcPtr->boxes[box][slot].species = SPECIES_WYNAUT;
        EXPECT_EQ(GetBallThrowableState(0), BALL_THROW_UNABLE_NO_ROOM);
        gSaveBlockPcPtr->boxes[TOTAL_BOXES_COUNT - 1][IN_BOX_COUNT - 1].species = SPECIES_NONE;
        EXPECT(CanThrowBall());
        memset(gSaveBlockPcPtr->boxes, 0, sizeof(gSaveBlockPcPtr->boxes));
    }
}

SINGLE_BATTLE_TEST("Balls cannot target a wild Pokemon during Fly, Dig or Dive")  /* GUARANTEED_CATCH */
{
    u32 move;
    PARAMETRIZE { move = MOVE_FLY; }
    PARAMETRIZE { move = MOVE_DIG; }
    PARAMETRIZE { move = MOVE_DIVE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(opponent, move); }
    } THEN {
        gBattleTypeFlags &= ~BATTLE_TYPE_TRAINER;
        EXPECT_EQ(GetBallThrowableState(0), BALL_THROW_UNABLE_SEMI_INVULNERABLE);
    }
}

SINGLE_BATTLE_TEST("The optional no-catching flag blocks balls only while set")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN {}
    } THEN {
        gBattleTypeFlags &= ~BATTLE_TYPE_TRAINER;
        // Rogue leaves B_FLAG_NO_CATCHING at zero. Exercise both configurations.  [GUARANTEED_CATCH]
        FlagSet(FLAG_TEMP_1F);
        EXPECT_EQ(GetBallThrowableState(FLAG_TEMP_1F), BALL_THROW_UNABLE_DISABLED_FLAG);
        EXPECT_EQ(GetBallThrowableState(0), BALL_THROW_ABLE);
        FlagClear(FLAG_TEMP_1F);
        EXPECT_EQ(GetBallThrowableState(FLAG_TEMP_1F), BALL_THROW_ABLE);
    }
}
