#include "global.h"
#include "test/battle.h"
#include "battle_util.h"

DOUBLE_BATTLE_TEST("Core Enforcer hits both foes but only suppresses the ability of a foe that already acted")  /* TRAIT_SUPPRESSION CORE_ENFORCER_SPREAD */
{
    GIVEN {
        PLAYER(SPECIES_ZYGARDE) { Speed(100); }
        PLAYER(SPECIES_WOBBUFFET) { Speed(80); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(110); Ability(ABILITY_SHADOW_TAG); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(90); Ability(ABILITY_SHADOW_TAG); }
    } WHEN {
        TURN {
            MOVE(opponentLeft, MOVE_SPLASH);
            MOVE(playerLeft, MOVE_CORE_ENFORCER);
            MOVE(opponentRight, MOVE_SPLASH);
        }
    } THEN {
        EXPECT(opponentLeft->hp < opponentLeft->maxHP);
        EXPECT(opponentRight->hp < opponentRight->maxHP);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
        EXPECT_EQ(GetBattlerAbility(B_POSITION_OPPONENT_LEFT), ABILITY_NONE);
        EXPECT_EQ(GetBattlerAbility(B_POSITION_OPPONENT_RIGHT), ABILITY_SHADOW_TAG);
    }
}
