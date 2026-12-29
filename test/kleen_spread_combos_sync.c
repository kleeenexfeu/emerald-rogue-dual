#include "global.h"
#include "test/battle.h"

// Kleen | Water Veil stops the fire secondary on the left. Toxic Chain
// can then poison that slot while the other one is already burned. This
// distinguishes the two Synchronize payloads even when both were pending
// inside the same move. The first successful reflection wins.
DOUBLE_BATTLE_TEST("Kleen spread variety chain Synchronize remembers which recipient burned and which was poisoned")
{
    u32 a, b, mode = 0;
    bool32 innate = FALSE;
    for (a = 0; a < 4; ++a)
        for (b = 0; b < 2; ++b)
            PARAMETRIZE { mode = a; innate = b; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            MaxHP(320); HP(320); SpAttack(45);
            if (innate) Innate(ABILITY_TOXIC_CHAIN);
            else Ability(ABILITY_TOXIC_CHAIN);
        }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_MILOTIC) {
            MaxHP(320); HP(320); SpDefense(160); Ability(ABILITY_WATER_VEIL);
            if (mode & 1) Innate(ABILITY_SYNCHRONIZE);
        }
        OPPONENT(SPECIES_VAPOREON) {
            MaxHP(320); HP(320); SpDefense(160);
            if (mode & 2) Ability(ABILITY_SYNCHRONIZE);
        }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_HEAT_WAVE, secondaryEffect: TRUE, WITH_RNG(RNG_TOXIC_CHAIN, TRUE)); }
    } SCENE {
        HP_BAR(opponentLeft);
        HP_BAR(opponentRight);
        STATUS_ICON(opponentRight, burn: TRUE);
        ABILITY_POPUP(playerLeft, ABILITY_TOXIC_CHAIN);
        STATUS_ICON(opponentLeft, badPoison: TRUE);
        if (mode & 1) {
            ABILITY_POPUP(opponentLeft, ABILITY_SYNCHRONIZE);
            STATUS_ICON(playerLeft, badPoison: TRUE);
        } else if (mode & 2) {
            ABILITY_POPUP(opponentRight, ABILITY_SYNCHRONIZE);
            STATUS_ICON(playerLeft, burn: TRUE);
        }
        NOT ABILITY_POPUP(playerLeft, ABILITY_TOXIC_CHAIN);
    } THEN {
        const u32 poisoned = STATUS1_TOXIC_POISON | STATUS1_TOXIC_TURN(1);
        EXPECT_EQ(playerLeft->status1, (mode & 1) ? poisoned : (mode & 2) ? STATUS1_BURN : STATUS1_NONE);
        EXPECT_EQ(playerLeft->hp, mode ? 300 : 320);
        EXPECT_EQ(playerRight->status1, STATUS1_NONE);
        EXPECT_EQ(opponentLeft->status1, poisoned);
        EXPECT_EQ(opponentRight->status1, STATUS1_BURN);
    }
}
