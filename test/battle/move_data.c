#include "global.h"
#include "test/battle.h"

TEST("Move data keeps Kleen overrides and corrects inherited PP, critical hit and charge flags")  /* BATTLE_TEST_COVERAGE */
{
    EXPECT_EQ(gBattleMoves[MOVE_DARK_VOID].accuracy, 80);
    EXPECT_EQ(gBattleMoves[MOVE_ROAR_OF_TIME].target, MOVE_TARGET_BOTH);  /* ROAR_OF_TIME_ATTACK */
    EXPECT_EQ(gBattleMoves[MOVE_ROAR_OF_TIME].power, 130);  /* ROAR_OF_TIME_ATTACK */
    EXPECT_EQ(gBattleMoves[MOVE_ELECTRO_BALL].power, 80);
    EXPECT_EQ(gBattleMoves[MOVE_MAT_BLOCK].pp, 10);
    EXPECT_EQ(gBattleMoves[MOVE_PSYCHIC_FANGS].pp, 10);
    EXPECT_EQ(gBattleMoves[MOVE_MOUNTAIN_GALE].pp, 10);
    EXPECT_EQ(gBattleMoves[MOVE_VICTORY_DANCE].pp, 10);
    EXPECT_EQ(gBattleMoves[MOVE_BITTER_MALICE].pp, 10);
    EXPECT_EQ(gBattleMoves[MOVE_LUNAR_BLESSING].pp, 5);
    EXPECT_EQ(gBattleMoves[MOVE_TAKE_HEART].pp, 15);
    EXPECT(gBattleMoves[MOVE_SKY_ATTACK].highCritRatio);
    EXPECT(gBattleMoves[MOVE_ELECTRO_SHOT].twoTurnMove);
}

DOUBLE_BATTLE_TEST("Springtide Storm damages both foes and spares the ally")
{
    GIVEN {
        PLAYER(SPECIES_ENAMORUS) { Ability(ABILITY_NO_GUARD); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SPRINGTIDE_STORM); }
    } THEN {
        EXPECT(opponentLeft->hp < opponentLeft->maxHP);
        EXPECT(opponentRight->hp < opponentRight->maxHP);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Avalanche only hits the chosen foe")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_AVALANCHE, target: opponentRight); }
    } THEN {
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT(opponentRight->hp < opponentRight->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Doodle copies the selected primary once per eligible recipient")
{
    u32 user = ABILITY_UNBURDEN, ally = ABILITY_SHADOW_TAG, source = ABILITY_BLAZE;
    u32 shield = 0, missing = 0;
    PARAMETRIZE { }
    PARAMETRIZE { user = ABILITY_BLAZE; }
    PARAMETRIZE { ally = ABILITY_BLAZE; }
    PARAMETRIZE { user = ally = ABILITY_BLAZE; }
    PARAMETRIZE { user = ABILITY_PROTOSYNTHESIS; }
    PARAMETRIZE { ally = ABILITY_GULP_MISSILE; }
    PARAMETRIZE { source = ABILITY_QUARK_DRIVE; }
    PARAMETRIZE { shield = 1; }
    PARAMETRIZE { shield = 2; }
    PARAMETRIZE { shield = 3; }
    PARAMETRIZE { missing = 1; }
    PARAMETRIZE { missing = 2; }
    PARAMETRIZE { user = ABILITY_MOLD_BREAKER; source = ABILITY_INTIMIDATE; }

    // Kleen | A copied entry effect uses the same script scratch space
    // as Doodle. Check the original user's move record and both drops.
    bool32 blocked = source == ABILITY_QUARK_DRIVE;
    bool32 changeUser = !blocked && !(shield & 1) && user != source && user != ABILITY_PROTOSYNTHESIS;
    bool32 changeAlly = !blocked && !(shield & 2) && ally != source && ally != ABILITY_GULP_MISSILE && missing != 1;
    GIVEN {
        PLAYER(SPECIES_GRAFAIAI) { Ability(user); Innate(ABILITY_LEVITATE); if (shield & 1) Item(ITEM_ABILITY_SHIELD); }
        PLAYER(SPECIES_WOBBUFFET) {
            Ability(ally);
            if (shield & 2) Item(ITEM_ABILITY_SHIELD);
            if (missing == 2) Innate(ABILITY_INTIMIDATE);
            HP(1);
        }
        OPPONENT(SPECIES_SQUIRTLE) { Ability(ABILITY_TORRENT); HP(1); }
        OPPONENT(SPECIES_CHARMANDER) { Ability(source); Innate(ABILITY_WATER_ABSORB); }
    } WHEN {
        if (missing == 1)
            TURN { MOVE(opponentLeft, MOVE_AERIAL_ACE, target: playerRight); }
        if (missing == 2)
            TURN { MOVE(playerRight, MOVE_AERIAL_ACE, target: opponentLeft); }
        TURN { MOVE(playerLeft, MOVE_DOODLE, target: opponentRight); }
    } SCENE {
        if (changeUser || changeAlly) {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_DOODLE, playerLeft);
            NOT MESSAGE("But it failed!");
        } else {
            NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_DOODLE, playerLeft);
            MESSAGE("But it failed!");
        }
    } THEN {
        EXPECT_EQ(playerLeft->ability, changeUser ? source : user);
        EXPECT_EQ(playerLeft->innate, ABILITY_LEVITATE);
        EXPECT_EQ(gLastMoves[B_POSITION_PLAYER_LEFT], MOVE_DOODLE);
        if (missing == 1)
            EXPECT(playerRight->ability != source);
        else
            EXPECT_EQ(playerRight->ability, changeAlly ? source : ally);
        if (missing == 2) // The existing innate already triggered on entry.
            EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
        if (source == ABILITY_INTIMIDATE) {
            EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 2);
            EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 2);
        }
    }
}

DOUBLE_BATTLE_TEST("Mighty Cleave bypasses Protect without lifting it for the next attacker")  /* MOVE_TABLE_FIXES */
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(120); }
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(80); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(60); }
    } WHEN {
        TURN {
            MOVE(opponentLeft, MOVE_PROTECT);
            MOVE(playerLeft, MOVE_MIGHTY_CLEAVE, target: opponentLeft);
            MOVE(playerRight, MOVE_TACKLE, target: opponentLeft);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_MIGHTY_CLEAVE, playerLeft);
        HP_BAR(opponentLeft);
        NOT HP_BAR(opponentLeft);
    }
}
