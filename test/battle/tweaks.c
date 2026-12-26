#include "global.h"
#include "test/battle.h"
#include "battle_util.h"
#include "battle_tweaks.h"

// Use identical battlers and disable critical hits and random rolls. This calls
// the real damage calculation and leaves its final base power in gBattleMovePower.
static s32 ElectricDamage(u32 move)
{
    return CalculateMoveDamage(move, B_POSITION_PLAYER_LEFT, B_POSITION_OPPONENT_LEFT,
                               TYPE_ELECTRIC, 0, FALSE, FALSE, FALSE);
}

SINGLE_BATTLE_TEST("Tweaks: classic Electro Ball changes power at each whole Speed ratio")  /* ELECTRO_BALL_TWEAK */
{
    u32 speed, power;
    PARAMETRIZE { speed =  99; power =  40; }
    PARAMETRIZE { speed = 100; power =  60; }
    PARAMETRIZE { speed = 199; power =  60; }
    PARAMETRIZE { speed = 200; power =  80; }
    PARAMETRIZE { speed = 299; power =  80; }
    PARAMETRIZE { speed = 300; power = 120; }
    PARAMETRIZE { speed = 399; power = 120; }
    PARAMETRIZE { speed = 400; power = 150; }
    PARAMETRIZE { speed = 600; power = 150; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(speed); SpAttack(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100); }
    } WHEN {
        TURN {}
    } THEN {
        SetBattleTweak(TWEAK_SPEED_BALL, FALSE);
        s32 damage = ElectricDamage(MOVE_ELECTRO_BALL);
        EXPECT_EQ(gBattleMovePower, power);
        player->statStages[STAT_SPATK] += 2;
        EXPECT(ElectricDamage(MOVE_ELECTRO_BALL) > damage);
        EXPECT_EQ(gBattleMovePower, power);
        SetBattleTweak(TWEAK_SPEED_BALL, TRUE);
    }
}

SINGLE_BATTLE_TEST("Tweaks: Electro Ball uses Speed stages as attack or to choose classic power")  /* ELECTRO_BALL_TWEAK */
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); SpAttack(50); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100); }
    } WHEN {
        TURN {}
    } THEN {
        SetBattleTweak(TWEAK_SPEED_BALL, TRUE);
        s32 damage = ElectricDamage(MOVE_ELECTRO_BALL);
        EXPECT_EQ(gBattleMovePower, 80);
        player->statStages[STAT_SPATK] += 2;
        opponent->statStages[STAT_SPEED] += 2;
        EXPECT_EQ(ElectricDamage(MOVE_ELECTRO_BALL), damage);
        player->statStages[STAT_SPEED] += 2;
        EXPECT(ElectricDamage(MOVE_ELECTRO_BALL) > damage);
        EXPECT_EQ(gBattleMovePower, 80);

        // Both effective Speeds are now 200. Only the classic mode cares
        // about the target's Speed, including a change on the next turn.
        SetBattleTweak(TWEAK_SPEED_BALL, FALSE);
        ElectricDamage(MOVE_ELECTRO_BALL);
        EXPECT_EQ(gBattleMovePower, 60);
        opponent->statStages[STAT_SPEED] = DEFAULT_STAT_STAGE;
        ElectricDamage(MOVE_ELECTRO_BALL);
        EXPECT_EQ(gBattleMovePower, 80);
        SetBattleTweak(TWEAK_SPEED_BALL, TRUE);
    }
}

SINGLE_BATTLE_TEST("Tweaks: disabling the Illusion bonus leaves the disguise intact")  /* DISGUISE_DEFENDER ILLUSION_POWER */
{
    GIVEN {
        PLAYER(SPECIES_ZOROARK) { Ability(ABILITY_ILLUSION); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {}
    } THEN {
        SetBattleTweak(TWEAK_ILLUSION_BOOST, FALSE);
        // The recorded-battle test runner skips the normal party-count setup.
        gPlayerPartyCount = 2;
        ClearIllusionMon(B_POSITION_PLAYER_LEFT);
        EXPECT_EQ(GetIllusionMonSpecies(B_POSITION_PLAYER_LEFT), SPECIES_WYNAUT);
        s32 damage = ElectricDamage(MOVE_THUNDERBOLT);
        EXPECT_EQ(gBattleMovePower, 90);
        SetBattleTweak(TWEAK_ILLUSION_BOOST, TRUE);
        EXPECT(ElectricDamage(MOVE_THUNDERBOLT) > damage);
        EXPECT_EQ(gBattleMovePower, 117);
        gBattleStruct->illusion[B_POSITION_PLAYER_LEFT].broken = TRUE;
        EXPECT_EQ(ElectricDamage(MOVE_THUNDERBOLT), damage);
        gBattleStruct->illusion[B_POSITION_PLAYER_LEFT].on = FALSE;
        gBattleStruct->illusion[B_POSITION_PLAYER_LEFT].broken = FALSE;
        EXPECT_EQ(ElectricDamage(MOVE_THUNDERBOLT), damage);
    }
}
