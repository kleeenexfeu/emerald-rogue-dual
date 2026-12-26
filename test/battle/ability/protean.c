#include "global.h"
#include "test/battle.h"

SINGLE_BATTLE_TEST("Kleen Protean and Libero can change type repeatedly and after switching")  /* BATTLE_TEST_COVERAGE */
{
    u32 ability;
    PARAMETRIZE { ability = ABILITY_PROTEAN; }
    PARAMETRIZE { ability = ABILITY_LIBERO; }

    GIVEN {
        PLAYER(SPECIES_REGIROCK);
        OPPONENT(SPECIES_KECLEON) {
            if (ability == ABILITY_PROTEAN) Ability(ability);
            else { Ability(ABILITY_COLOR_CHANGE); Innate(ability); }
        }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_WATER_GUN); }
        TURN { MOVE(opponent, MOVE_TACKLE); }
        TURN { SWITCH(opponent, 1); }
        TURN { SWITCH(opponent, 0); }
        TURN { MOVE(opponent, MOVE_WATER_GUN); }
    } SCENE {
        ABILITY_POPUP(opponent, ability);
        MESSAGE("Foe Kecleon transformed into the Water type!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_WATER_GUN, opponent);
        ABILITY_POPUP(opponent, ability);
        MESSAGE("Foe Kecleon transformed into the Normal type!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
        ABILITY_POPUP(opponent, ability);
        MESSAGE("Foe Kecleon transformed into the Water type!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_WATER_GUN, opponent);
    }
}
