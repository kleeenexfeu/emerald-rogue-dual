#include "global.h"
#include "test/battle.h"

SINGLE_BATTLE_TEST("Population Bomb can hit ten times")
{
    GIVEN {
        ASSUME(gBattleMoves[MOVE_POPULATION_BOMB].strikeCount == 10);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_POPULATION_BOMB); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_POPULATION_BOMB, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_POPULATION_BOMB, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_POPULATION_BOMB, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_POPULATION_BOMB, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_POPULATION_BOMB, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_POPULATION_BOMB, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_POPULATION_BOMB, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_POPULATION_BOMB, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_POPULATION_BOMB, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_POPULATION_BOMB, player);
        MESSAGE("Hit 10 time(s)!");
    }
}

SINGLE_BATTLE_TEST("Population Bomb checks each hit unless Skill Link or Loaded Dice bypasses later rolls")  /* BATTLE_TEST_COVERAGE */
{
    u32 item, ability;
    PARAMETRIZE { ability = ABILITY_NONE; item = ITEM_NONE; }
    PARAMETRIZE { ability = ABILITY_SKILL_LINK; item = ITEM_NONE; }
    PARAMETRIZE { ability = ABILITY_NONE; item = ITEM_LOADED_DICE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ability); Item(item); }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(1000); HP(1000); }
    } WHEN {
        // Only a second accuracy check can miss. The runner picks the
        // upper end of a hit-count roll unless a test specifies otherwise.
        TURN { MOVE(player, MOVE_POPULATION_BOMB, missAfterFirst: TRUE); }
    } SCENE {
        HP_BAR(opponent);
        if (item == ITEM_NONE && ability == ABILITY_NONE)
            NOT HP_BAR(opponent);
        else
            MESSAGE("Hit 10 time(s)!");
    }
}
