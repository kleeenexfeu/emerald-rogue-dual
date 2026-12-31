#include "global.h"
#include "test/battle.h"
#include "battle_util.h"

SINGLE_BATTLE_TEST("Kleen Ally Switch fails in singles")
{
    GIVEN {
        PLAYER(SPECIES_ABRA);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_ALLY_SWITCH); }
    } SCENE {
        MESSAGE("Abra used Ally Switch!");
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_ALLY_SWITCH, player);
        MESSAGE("But it failed!");
    }
}

DOUBLE_BATTLE_TEST("Kleen Ally Switch fails without a living partner")
{
    GIVEN {
        PLAYER(SPECIES_ABRA);
        PLAYER(SPECIES_WYNAUT) { HP(1); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_SCRATCH, target:playerRight); }
        TURN { MOVE(playerLeft, MOVE_ALLY_SWITCH); }
    } SCENE {
        MESSAGE("Wynaut fainted!");
        MESSAGE("Abra used Ally Switch!");
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_ALLY_SWITCH, playerLeft);
        MESSAGE("But it failed!");
    } THEN {
        EXPECT_EQ(playerLeft->species, SPECIES_ABRA);
    }
}

// Kleen | The original left slot takes the hit, but the partner's
// self-targeting move, innate and move history have changed slots.
DOUBLE_BATTLE_TEST("Kleen Ally Switch carries innate absorption, self moves and history")
{
    GIVEN {
        PLAYER(SPECIES_ABRA);
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(320); HP(100); Innate(ABILITY_WATER_ABSORB); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_ALLY_SWITCH);
            MOVE(playerRight, MOVE_HARDEN);
            MOVE(opponentLeft, MOVE_WATER_GUN, target:playerLeft);
        }
    } SCENE {
        MESSAGE("Abra used Ally Switch!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ALLY_SWITCH, playerLeft);
        MESSAGE("Abra and Wobbuffet switched places!");
        ABILITY_POPUP(playerLeft, ABILITY_WATER_ABSORB);
        HP_BAR(playerLeft, damage: -80);
    } THEN {
        EXPECT_EQ(playerLeft->species, SPECIES_WOBBUFFET);
        EXPECT_EQ(playerRight->species, SPECIES_ABRA);
        EXPECT_EQ(playerLeft->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE);
        EXPECT_EQ(gBattlerPartyIndexes[0], 1);
        EXPECT_EQ(gBattlerPartyIndexes[2], 0);
        EXPECT_EQ(gLastMoves[0], MOVE_HARDEN);
        EXPECT_EQ(gLastMoves[2], MOVE_ALLY_SWITCH);
    }
}

DOUBLE_BATTLE_TEST("Kleen Ally Switch keeps a move already used this turn available to Mimic")
{
    GIVEN {
        PLAYER(SPECIES_XATU);
        PLAYER(SPECIES_RIOLU);
        OPPONENT(SPECIES_FEAROW) { Moves(MOVE_MIMIC); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            MOVE(playerRight, MOVE_FAKE_OUT, target:opponentRight);
            MOVE(playerLeft, MOVE_ALLY_SWITCH);
            MOVE(opponentLeft, MOVE_MIMIC, target:playerLeft);
        }
    } THEN {
        EXPECT_EQ(opponentLeft->moves[0], MOVE_FAKE_OUT);
    }
}

DOUBLE_BATTLE_TEST("Kleen Ally Switch makes a queued Heal Pulse fail when its recipient leaves the slot")
{
    GIVEN {
        PLAYER(SPECIES_ABRA) { HP(10); }
        PLAYER(SPECIES_WYNAUT) { HP(10); }
        OPPONENT(SPECIES_WOBBUFFET) { HP(10); }
        OPPONENT(SPECIES_WOBBUFFET) { HP(10); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_ALLY_SWITCH); MOVE(playerRight, MOVE_HEAL_PULSE, target:playerLeft); }
    } SCENE {
        MESSAGE("Wynaut used Heal Pulse!");
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_HEAL_PULSE);
        MESSAGE("But it failed!");
    } THEN {
        EXPECT_EQ(playerLeft->hp, 10);
        EXPECT_EQ(playerRight->hp, 10);
        EXPECT_EQ(opponentLeft->hp, 10);
        EXPECT_EQ(opponentRight->hp, 10);
    }
}

DOUBLE_BATTLE_TEST("Kleen Ally Switch preserves the original target of moves ignoring redirection")
{
    u32 move;
    bool32 innate;
    PARAMETRIZE { move = MOVE_SNIPE_SHOT; innate = FALSE; }
    PARAMETRIZE { move = MOVE_WATER_GUN; innate = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { if (innate) Innate(ABILITY_STALWART); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(opponentRight, MOVE_ALLY_SWITCH); MOVE(playerLeft, move, target:opponentRight); }
    } THEN {
        EXPECT_EQ(opponentLeft->species, SPECIES_WYNAUT);
        EXPECT_LT(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_EQ(opponentRight->hp, opponentRight->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Kleen Ally Switch keeps Substitute with its owner on the other side")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(320); }
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_SUBSTITUTE); }
        TURN { MOVE(opponentRight, MOVE_ALLY_SWITCH); }
    } THEN {
        EXPECT_EQ(opponentRight->species, SPECIES_WOBBUFFET);
        EXPECT(opponentRight->status2 & STATUS2_SUBSTITUTE);
        EXPECT(!(opponentLeft->status2 & STATUS2_SUBSTITUTE));
        EXPECT_EQ(gDisableStructs[3].substituteHP, 80);
        EXPECT_EQ(gDisableStructs[1].substituteHP, 0);
    }
}

DOUBLE_BATTLE_TEST("Kleen Ally Switch preserves Dig's second attack and target")
{
    GIVEN {
        PLAYER(SPECIES_ABRA);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerRight, MOVE_DIG, target:opponentRight); }
        TURN { MOVE(playerLeft, MOVE_ALLY_SWITCH); SKIP_TURN(playerRight); }
    } THEN {
        EXPECT_EQ(playerLeft->species, SPECIES_WYNAUT);
        EXPECT_LT(opponentRight->hp, opponentRight->maxHP);
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT(!(gStatuses3[0] & STATUS3_UNDERGROUND));
    }
}

DOUBLE_BATTLE_TEST("Kleen Ally Switch preserves Sky Drop's links and releases the original target")
{
    GIVEN {
        PLAYER(SPECIES_FEAROW) { Speed(100); }
        PLAYER(SPECIES_XATU) { Speed(150); }
        OPPONENT(SPECIES_ARON) { Speed(25); Ability(ABILITY_STURDY); }
        OPPONENT(SPECIES_WYNAUT) { Speed(30); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SKY_DROP, target:opponentLeft); }
        TURN { MOVE(playerRight, MOVE_ALLY_SWITCH); SKIP_TURN(playerLeft); MOVE(opponentLeft, MOVE_IRON_DEFENSE); }
    } THEN {
        EXPECT_EQ(playerRight->species, SPECIES_FEAROW);
        EXPECT_LT(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_EQ(opponentLeft->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 2);
        EXPECT(!(gStatuses3[1] & STATUS3_SKY_DROPPED));
        EXPECT_EQ(gBattleStruct->skyDropTargets[0], 0xFF);
        EXPECT_EQ(gBattleStruct->skyDropTargets[1], 0xFF);
        EXPECT_EQ(gBattleStruct->skyDropTargets[2], 0xFF);
    }
}

DOUBLE_BATTLE_TEST("Kleen Ally Switch shares Protect's streak and resets it after a failure")
{
    u32 roll;
    PARAMETRIZE { roll = 1; }
    PARAMETRIZE { roll = 2; }
    GIVEN {
        PLAYER(SPECIES_ABRA);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_PROTECT); }
        TURN { MOVE(playerLeft, MOVE_ALLY_SWITCH, WITH_RNG(RNG_ALLY_SWITCH, roll)); }
    } THEN {
        EXPECT_EQ(playerRight->species, roll == 1 ? SPECIES_ABRA : SPECIES_WYNAUT);
        EXPECT_EQ(gDisableStructs[2].protectUses, roll == 1 ? 2 : 0);
        EXPECT_EQ(gDisableStructs[0].protectUses, 0);
    }
}

// Kleen | Reordering the pending actions must let each partner act once.
// Two swaps return both owners to their starting slots before the hit.
DOUBLE_BATTLE_TEST("Kleen Ally Switch resolves both partners in order when both select it")
{
    GIVEN {
        PLAYER(SPECIES_ABRA) { Speed(100); }
        PLAYER(SPECIES_WYNAUT) { Speed(50); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(40); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(30); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_ALLY_SWITCH);
            MOVE(playerRight, MOVE_ALLY_SWITCH);
            MOVE(opponentLeft, MOVE_SCRATCH, target:playerRight);
        }
    } SCENE {
        MESSAGE("Abra used Ally Switch!");
        MESSAGE("Abra and Wynaut switched places!");
        MESSAGE("Wynaut used Ally Switch!");
        MESSAGE("Wynaut and Abra switched places!");
        HP_BAR(playerRight);
    } THEN {
        EXPECT_EQ(playerLeft->species, SPECIES_ABRA);
        EXPECT_EQ(playerRight->species, SPECIES_WYNAUT);
        EXPECT_EQ(gBattlerPartyIndexes[0], 0);
        EXPECT_EQ(gBattlerPartyIndexes[2], 1);
        EXPECT_EQ(gDisableStructs[0].protectUses, 1);
        EXPECT_EQ(gDisableStructs[2].protectUses, 1);
        EXPECT_EQ(playerLeft->hp, playerLeft->maxHP);
        EXPECT_LT(playerRight->hp, playerRight->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Kleen Ally Switch leaves Wish recovery on the original slot")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(160); HP(40); }
        PLAYER(SPECIES_WYNAUT) { MaxHP(160); HP(25); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerRight, MOVE_WISH); }
        TURN { MOVE(playerLeft, MOVE_ALLY_SWITCH); }
    } THEN {
        EXPECT_EQ(playerLeft->species, SPECIES_WYNAUT);
        EXPECT_EQ(playerLeft->hp, 25);
        EXPECT_EQ(playerRight->species, SPECIES_WOBBUFFET);
        EXPECT_EQ(playerRight->hp, 120);
    }
}

DOUBLE_BATTLE_TEST("Kleen Ally Switch gives Protect the same odds in the reverse order")
{
    u32 roll;
    PARAMETRIZE { roll = 1; }
    PARAMETRIZE { roll = 2; }
    PARAMETRIZE { roll = 3; }
    GIVEN {
        // The test runner assigns move slots before either partner swaps.
        PLAYER(SPECIES_ABRA) { Moves(MOVE_ALLY_SWITCH, MOVE_PROTECT, MOVE_CELEBRATE); }
        PLAYER(SPECIES_WYNAUT) { Moves(MOVE_ALLY_SWITCH, MOVE_PROTECT, MOVE_CELEBRATE); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_ALLY_SWITCH); }
        TURN {
            MOVE(playerRight, MOVE_PROTECT, WITH_RNG(RNG_ALLY_SWITCH, roll));
            MOVE(opponentLeft, MOVE_SCRATCH, target: playerRight);
        }
    } THEN {
        EXPECT_EQ(playerRight->species, SPECIES_ABRA);
        EXPECT_EQ(gLastMoves[2], MOVE_PROTECT);
        EXPECT_EQ(gDisableStructs[2].protectUses, roll == 1 ? 2 : 0);
        EXPECT_EQ(gDisableStructs[0].protectUses, 0);
        EXPECT_EQ(playerRight->hp == playerRight->maxHP, roll == 1);
    }
}
