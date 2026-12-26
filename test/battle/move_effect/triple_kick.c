#include "global.h"
#include "test/battle.h"

ASSUMPTIONS
{
    ASSUME(gBattleMoves[MOVE_TRIPLE_KICK].effect == EFFECT_TRIPLE_KICK);
}

SINGLE_BATTLE_TEST("Triple Kick damage is increased by its base damage for each hit")
{
    s16 firstHit;
    s16 secondHit;
    s16 thirdHit;

    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TRIPLE_KICK); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TRIPLE_KICK, player);
        HP_BAR(opponent, captureDamage: &firstHit);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TRIPLE_KICK, player);
        HP_BAR(opponent, captureDamage: &secondHit);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TRIPLE_KICK, player);
        HP_BAR(opponent, captureDamage: &thirdHit);
    } THEN {
        EXPECT_MUL_EQ(firstHit, Q_4_12(2.0), secondHit);
        EXPECT_MUL_EQ(firstHit, Q_4_12(3.0), thirdHit);
    }
}

SINGLE_BATTLE_TEST("Triple Kick checks each hit unless Skill Link or Loaded Dice bypasses later rolls")  /* BATTLE_TEST_COVERAGE */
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
        TURN { MOVE(player, MOVE_TRIPLE_KICK, missAfterFirst: TRUE); }
    } SCENE {
        HP_BAR(opponent);
        if (item == ITEM_NONE && ability == ABILITY_NONE)
            NOT HP_BAR(opponent);
        else
            MESSAGE("Hit 3 time(s)!");
    }
}
