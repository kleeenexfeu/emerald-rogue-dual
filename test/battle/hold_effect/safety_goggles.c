#include "global.h"
#include "test/battle.h"

ASSUMPTIONS
{
    ASSUME(gItems[ITEM_SAFETY_GOGGLES].holdEffect == HOLD_EFFECT_SAFETY_GOGGLES);
};

SINGLE_BATTLE_TEST("Safety Goggles block powder and spore moves")
{
    GIVEN {
        ASSUME(gBattleMoves[MOVE_STUN_SPORE].powderMove);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_ABRA) { Item(ITEM_SAFETY_GOGGLES); }
    } WHEN {
        TURN { MOVE(player, MOVE_STUN_SPORE); }
    } SCENE {
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_STUN_SPORE, player);
        MESSAGE("Foe Abra is not affected thanks to its SafetyGoggles!");
    }
}

SINGLE_BATTLE_TEST("Safety Goggles blocks damage from Hail")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_SAFETY_GOGGLES); };
    } WHEN {
        TURN { MOVE(player, MOVE_HAIL); }
    } SCENE {
        NOT MESSAGE("Foe Wobbuffet is pelted by HAIL!");
    }
}

SINGLE_BATTLE_TEST("Safety Goggles blocks damage from Sandstorm")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_SAFETY_GOGGLES); };
    } WHEN {
        TURN { MOVE(player, MOVE_SANDSTORM); }
    } SCENE {
        NOT MESSAGE("Foe Wobbuffet is buffeted by the sandstorm!");
    }
}

SINGLE_BATTLE_TEST("Safety Goggles blocks Effect Spore on contact")  /* BATTLE_TEST_COVERAGE */
{
    bool32 guarded;
    PARAMETRIZE { guarded = FALSE; }
    PARAMETRIZE { guarded = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { if (guarded) Item(ITEM_SAFETY_GOGGLES); }
        OPPONENT(SPECIES_PARAS) { Ability(ABILITY_EFFECT_SPORE); }
    } WHEN {
        // Select the poison branch. The unprotected control proves it fired.
        TURN { MOVE(player, MOVE_TACKLE, WITH_RNG(RNG_EFFECT_SPORE, 0)); }
    } THEN {
        EXPECT_EQ(player->status1, guarded ? STATUS1_NONE : STATUS1_POISON);
    }
}
