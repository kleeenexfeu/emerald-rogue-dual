#include "global.h"
#include "test/battle.h"
#include "kleen_spread.h"

// Kleen | These moves are single-target in the live game. Only this test
// runner changes their target selection. Keep the actual damage formula,
// secondary chance, script and controller commands from the original move.
DOUBLE_BATTLE_TEST("Kleen spread recoil uses one payment for real losses including overkill and a blocked last target")
{
    static const u16 moves[] = { MOVE_WILD_CHARGE, MOVE_DOUBLE_EDGE, MOVE_HEAD_SMASH, MOVE_FLARE_BLITZ, MOVE_VOLT_TACKLE };
    static const u8 divisors[] = { 4, 3, 2, 3, 3 };
    u32 a, b, j, move = MOVE_NONE, divisor = 1, guard = 0;
    bool32 protect = FALSE;
    for (a = 0; a < ARRAY_COUNT(moves); a++)
        for (b = 0; b < 2; b++)
            for (j = 0; j < 3; j++)
                PARAMETRIZE { move = moves[a]; divisor = divisors[a]; protect = b; guard = j; }
    GIVEN {
        gTestSpreadMove = move;
        PLAYER(SPECIES_WOBBUFFET) {
            MaxHP(300); HP(300); Attack(500);
            if (guard == 1) Ability(ABILITY_ROCK_HEAD);
            if (guard == 2) Innate(ABILITY_MAGIC_GUARD);
        }
        PLAYER(SPECIES_WYNAUT) { HP(9); }
        OPPONENT(SPECIES_WOBBUFFET) { HP(8); }
        OPPONENT(SPECIES_WYNAUT) { HP(10); }
        OPPONENT(SPECIES_ABRA);
        OPPONENT(SPECIES_KADABRA);
    } WHEN {
        TURN {
            if (protect) MOVE(opponentRight, MOVE_PROTECT);
            MOVE(playerLeft, move, target: opponentLeft);
            SEND_OUT(opponentLeft, 2);
            if (!protect) SEND_OUT(opponentRight, 3);
        }
    } SCENE {
        HP_BAR(opponentLeft, damage: 8);
        HP_BAR(playerRight, damage: 9);
        if (!protect) HP_BAR(opponentRight, damage: 10);
        if (!guard) {
            HP_BAR(playerLeft, damage: (protect ? 17 : 27) / divisor);
            MESSAGE("Wobbuffet is hit with recoil!");
        }
        NOT MESSAGE("Wobbuffet is hit with recoil!");
    } THEN {
        EXPECT_EQ(playerLeft->hp, 300 - (guard ? 0 : (protect ? 17 : 27) / divisor));
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[1], protect ? 6 : 14);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[2], protect ? 6 : 14);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[3], protect ? 0 : 14);
        if (protect) EXPECT_EQ(opponentRight->hp, 10);
    }
}

// Burn and paralysis use each recipient's own eligibility. Blocking recoil
// must not block their status rolls. Conversely, Sheer Force removes the
// secondary and Life Orb payment, but it does not prevent move recoil.
DOUBLE_BATTLE_TEST("Kleen spread recoil with burn or paralysis checks traits on each slot before one recoil and one Life Orb")
{
    u32 a, b, c, mode = 0, move = MOVE_NONE;
    bool32 status = FALSE;
    s16 left, ally, right, recoil;
    enum { UNGUARDED, ROCK_HEAD, MAGIC_GUARD, SHEER_FORCE, PADS };
    for (a = 0; a < 2; a++)
        for (b = 0; b <= PADS; b++)
            for (c = 0; c < 2; c++)
                PARAMETRIZE { move = a ? MOVE_FLARE_BLITZ : MOVE_VOLT_TACKLE; mode = b; status = c; }

    GIVEN {
        gTestSpreadMove = move;
        PLAYER(SPECIES_WOBBUFFET) {
            MaxHP(360); HP(360); Attack(60);
            Item(mode == PADS ? ITEM_PROTECTIVE_PADS : ITEM_LIFE_ORB);
            if (mode == ROCK_HEAD) Innate(ABILITY_ROCK_HEAD);
            if (mode == MAGIC_GUARD) Ability(ABILITY_MAGIC_GUARD);
            if (mode == SHEER_FORCE) Innate(ABILITY_SHEER_FORCE);
        }
        PLAYER(SPECIES_WYNAUT) { Ability(ABILITY_SHIELD_DUST); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_ROUGH_SKIN); Item(ITEM_ROCKY_HELMET); }
        OPPONENT(SPECIES_GRUMPIG) { Ability(ABILITY_THICK_FAT); Item(ITEM_COVERT_CLOAK); }
    } WHEN {
        TURN { MOVE(playerLeft, move, target: opponentLeft, secondaryEffect: status); }
    } SCENE {
        HP_BAR(opponentLeft, captureDamage: &left);
        HP_BAR(playerRight, captureDamage: &ally);
        HP_BAR(opponentRight, captureDamage: &right);
        if (mode != MAGIC_GUARD && mode != PADS) {
            HP_BAR(playerLeft, damage: 45);
            HP_BAR(playerLeft, damage: 60);
        }
        if (mode != MAGIC_GUARD && mode != ROCK_HEAD)
            HP_BAR(playerLeft, captureDamage: &recoil);
        if (mode == UNGUARDED || mode == ROCK_HEAD)
            HP_BAR(playerLeft, damage: 36);
        NOT HP_BAR(playerLeft);
    } THEN {
        u32 loss = (mode == MAGIC_GUARD || mode == PADS) ? 0 : 105;
        if (mode == UNGUARDED || mode == ROCK_HEAD) loss += 36;
        if (mode == MAGIC_GUARD || mode == ROCK_HEAD) recoil = 0;
        else EXPECT_EQ(recoil, (left + right + ally) / 3);
        EXPECT_EQ(playerLeft->hp, 360 - loss - recoil);
        EXPECT_EQ(opponentLeft->status1, status && mode != SHEER_FORCE
            ? (move == MOVE_FLARE_BLITZ ? STATUS1_BURN : STATUS1_PARALYSIS) : STATUS1_NONE);
        EXPECT_EQ(opponentRight->status1, STATUS1_NONE);
        EXPECT_EQ(playerRight->status1, STATUS1_NONE);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread recoil Mind Blown charges once behind Substitute even into Protect")
{
    u32 slot;
    PARAMETRIZE { slot = 0; }
    PARAMETRIZE { slot = 1; }
    PARAMETRIZE { slot = 2; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            MaxHP(401); HP(401);
            if (slot == 1) Ability(ABILITY_ROCK_HEAD);
            if (slot == 2) Innate(ABILITY_MAGIC_GUARD);
        }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_GRUMPIG);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SUBSTITUTE); }
        TURN { MOVE(opponentLeft, MOVE_PROTECT); MOVE(playerLeft, MOVE_MIND_BLOWN); }
    } SCENE {
        HP_BAR(playerLeft, damage: 100);
        if (slot != 2) HP_BAR(playerLeft, damage: 201);
        HP_BAR(playerRight);
        HP_BAR(opponentRight);
        NOT HP_BAR(playerLeft);
    } THEN {
        EXPECT_EQ(playerLeft->hp, slot == 2 ? 301 : 100);
        EXPECT_EQ(gDisableStructs[B_POSITION_PLAYER_LEFT].substituteHP, 100);
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[2], 12);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[3], 12);
    }
}
