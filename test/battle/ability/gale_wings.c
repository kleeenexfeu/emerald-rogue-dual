#include "global.h"
#include "test/battle.h"
#include "battle_main.h"

SINGLE_BATTLE_TEST("Gale Wings only grants priority at full HP")  /* BATTLE_TEST_COVERAGE */
{
    u16 hp;
    PARAMETRIZE { hp = 100; }
    PARAMETRIZE { hp = 99; }
    GIVEN {
        ASSUME(B_GALE_WINGS >= GEN_7);
        ASSUME(gBattleMoves[MOVE_AERIAL_ACE].type == TYPE_FLYING);
        PLAYER(SPECIES_TALONFLAME) { Ability(ABILITY_GALE_WINGS); HP(hp); MaxHP(100); Speed(1);}
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100);};
    } WHEN {
        TURN { MOVE(player, MOVE_AERIAL_ACE); }
    } SCENE {
        if (hp == 100) {
            MESSAGE("Talonflame used Aerial Ace!");
            MESSAGE("Foe Wobbuffet used Celebrate!");
        }
        else {
            MESSAGE("Foe Wobbuffet used Celebrate!");
            MESSAGE("Talonflame used Aerial Ace!");
        }
    }
}

SINGLE_BATTLE_TEST("Gale Wings only grants priority to Flying-type moves")
{
    u32 move;
    PARAMETRIZE { move = MOVE_AERIAL_ACE; }
    PARAMETRIZE { move = MOVE_FLARE_BLITZ; }
    GIVEN {
        ASSUME(B_GALE_WINGS >= GEN_7);
        ASSUME(gBattleMoves[MOVE_AERIAL_ACE].type == TYPE_FLYING);
        ASSUME(gBattleMoves[MOVE_FLARE_BLITZ].type == TYPE_FIRE);
        PLAYER(SPECIES_TALONFLAME) { Ability(ABILITY_GALE_WINGS); HP(100); MaxHP(100); Speed(1);}
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100);};
    } WHEN {
        TURN { MOVE(player, move); }
    } SCENE {
        if (move == MOVE_AERIAL_ACE) {
            MESSAGE("Talonflame used Aerial Ace!");
            MESSAGE("Foe Wobbuffet used Celebrate!");
        }
        else {
            MESSAGE("Foe Wobbuffet used Celebrate!");
            MESSAGE("Talonflame used Flare Blitz!");
        }
    }
}

SINGLE_BATTLE_TEST("Gale Wings uses the original type before dynamic Flying conversion")
{
    GIVEN {
        PLAYER(SPECIES_TALONFLAME) { Ability(ABILITY_GALE_WINGS); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {}
    } THEN {
        gBattleStruct->dynamicMoveType = TYPE_FLYING | F_DYNAMIC_TYPE_SET;
        EXPECT_EQ(GetMovePriority(B_POSITION_PLAYER_LEFT, MOVE_AERIAL_ACE), 1);
        EXPECT_EQ(GetMovePriority(B_POSITION_PLAYER_LEFT, MOVE_HIDDEN_POWER), 0);
        EXPECT_EQ(GetMovePriority(B_POSITION_PLAYER_LEFT, MOVE_NATURAL_GIFT), 0);
        EXPECT_EQ(GetMovePriority(B_POSITION_PLAYER_LEFT, MOVE_JUDGMENT), 0);
        EXPECT_EQ(GetMovePriority(B_POSITION_PLAYER_LEFT, MOVE_TERA_BLAST), 0);
    }
}
