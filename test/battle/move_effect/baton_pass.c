#include "global.h"
#include "test/battle.h"

ASSUMPTIONS
{
    ASSUME(gBattleMoves[MOVE_BATON_PASS].effect == EFFECT_BATON_PASS);
}

// Kleen | Both bench slots are alive, but only slot two can Baton Pass.
// The smart selector used to return any slot, including unused ones.
SINGLE_BATTLE_TEST("Kleen AI samples only eligible Baton Pass users and commits its switch once")
{
    u32 candidate, trial;
    GIVEN {
        PLAYER(SPECIES_EEVEE) { Speed(100); Moves(MOVE_SPLASH); }
        OPPONENT(SPECIES_MAGIKARP) { Speed(90); Moves(MOVE_SPLASH); }
        OPPONENT(SPECIES_FEEBAS) { Speed(70); Moves(MOVE_SPLASH); }
        OPPONENT(SPECIES_MAGIKARP) { Speed(300); HP(1); Moves(MOVE_BATON_PASS); }
    } WHEN {
        TURN { MOVE(player, MOVE_SPLASH); MOVE(opponent, MOVE_SPLASH); }
    } THEN {
        gBattleStruct->monToSwitchIntoId[1] = PARTY_SIZE;
        gBattleStruct->AI_monToSwitchIntoId[1] = PARTY_SIZE;
        for (trial = 0; trial < 8; ++trial)
        {
            AI_THINKING_STRUCT->aiFlags = trial & 1 ? AI_FLAG_SMART_MON_CHOICES : 0;
            EXPECT_EQ(GetMostSuitableMonToSwitchInto(1, TRUE), 2);
        }

        // A scoring preview must leave the request and buffer untouched.
        AI_DATA->shouldSwitchMon = gBitTable[1];
        AI_DATA->monToSwitchId[1] = 2;
        gBattleResources->bufferB[1][1] = B_ACTION_USE_MOVE;
        EXPECT(AI_PreviewSwitch(1, &candidate));
        EXPECT_EQ(candidate, 2);
        EXPECT_EQ(gBattleStruct->AI_monToSwitchIntoId[1], PARTY_SIZE);
        EXPECT_EQ(gBattleResources->bufferB[1][1], B_ACTION_USE_MOVE);
        EXPECT_EQ(AI_DATA->shouldSwitchMon, gBitTable[1]);
        gBattleTypeFlags |= BATTLE_TYPE_TRAINER;
        AI_TrySwitchOrUseItem(1);
        EXPECT_EQ(gBattleResources->bufferB[1][1], B_ACTION_SWITCH);
        EXPECT_EQ(gBattleStruct->monToSwitchIntoId[1], 2);
        EXPECT_EQ(AI_DATA->shouldSwitchMon, 0);

        // Re-evaluate the same request with lethal hazards on slot two.
        // This is a voluntary switch, so prefer the surviving reserve.
        gBattleStruct->monToSwitchIntoId[1] = PARTY_SIZE;
        gBattleStruct->AI_monToSwitchIntoId[1] = PARTY_SIZE;
        gSideStatuses[B_SIDE_OPPONENT] |= SIDE_STATUS_STEALTH_ROCK;
        AI_DATA->shouldSwitchMon = gBitTable[1];
        AI_TrySwitchOrUseItem(1);
        EXPECT_EQ(gBattleStruct->monToSwitchIntoId[1], 1);
    }
}

// This softlocked the game before.
SINGLE_BATTLE_TEST("Baton Pass used after Memento works correctly")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
        OPPONENT(SPECIES_CATERPIE);
    } WHEN {
        TURN { MOVE(player, MOVE_MEMENTO); SEND_OUT(player, 1); MOVE(opponent, MOVE_BATON_PASS); SEND_OUT(opponent, 1); }
    } SCENE {
        MESSAGE("Wobbuffet used Memento!");
        MESSAGE("Wobbuffet fainted!");
        MESSAGE("Foe Wynaut used Baton Pass!");
        MESSAGE("2 sent out Caterpie!");
        MESSAGE("Go! Wobbuffet!");
    }
}
