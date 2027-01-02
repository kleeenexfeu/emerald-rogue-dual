#include "global.h"
#include "test/battle.h"
#include "battle_ai_main.h"
#include "item.h"
#include "battle_ai_util.h"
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

SINGLE_BATTLE_TEST("Kleen AI learns announced moves without exposing a Z or Max base")
{
    u32 move = MOVE_TACKLE, known = MOVE_NONE;
    bool32 z = FALSE, maxMove = FALSE, blocked = FALSE;
    PARAMETRIZE { known = MOVE_TACKLE; }
    PARAMETRIZE { blocked = TRUE; }
    PARAMETRIZE { maxMove = TRUE; }
    PARAMETRIZE { z = TRUE; }
    PARAMETRIZE { z = TRUE; move = known = MOVE_SPLASH; }
    PARAMETRIZE { z = TRUE; move = known = MOVE_METRONOME; }
    GIVEN {
        UpdateBagItemsPointers();
        if (z && !CheckBagHasItem(ITEM_Z_POWER_RING, 1))
            EXPECT(AddBagItem(ITEM_Z_POWER_RING, 1));
        PLAYER(SPECIES_WOBBUFFET) {
            Moves(move);
            if (z) Item(ITEM_NORMALIUM_Z);
            if (blocked) Status1(STATUS1_PARALYSIS);
        }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        if (blocked)
            TURN { MOVE(player, move, WITH_RNG(RNG_PARALYSIS, FALSE)); }
        else if (move == MOVE_METRONOME)
            TURN { MOVE(player, move, zMove: TRUE, WITH_RNG(RNG_METRONOME, MOVE_FLAMETHROWER)); }
        else
            TURN { MOVE(player, move, zMove: z, dynamax: maxMove); }
    } THEN {
        u32 last = gLastMoves[0];
        EXPECT_EQ(BATTLE_HISTORY->usedMoves[0][0], known);
        EXPECT_EQ(AI_PARTY->mons[B_SIDE_PLAYER][0].moves[0], known);
        EXPECT_EQ(BATTLE_HISTORY->usedMoves[0][1], MOVE_NONE);
        SetAiLogicDataForTurn(AI_DATA);
        EXPECT_EQ(gLastMoves[0], last);
        if (!known)
            EXPECT_EQ(AI_DATA->predictedMoves[0], MOVE_NONE);
        else if (move != MOVE_METRONOME)
            EXPECT_EQ(AI_DATA->predictedMoves[0], known);
    }
}

SINGLE_BATTLE_TEST("Kleen AI avoids blocked Taunt, futile burns and unwanted Fire boosts")  /* AI_TRAIT_CHECKS */
{
    u32 trait, move;
    PARAMETRIZE { trait = ABILITY_OBLIVIOUS; move = MOVE_TAUNT; }
    PARAMETRIZE { trait = ABILITY_THERMAL_EXCHANGE; move = MOVE_WILL_O_WISP; }
    PARAMETRIZE { trait = ABILITY_THERMAL_EXCHANGE; move = MOVE_EMBER; }
    PARAMETRIZE { trait = ABILITY_WELL_BAKED_BODY; move = MOVE_EMBER; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Innate(trait); Moves(MOVE_SPLASH); }
        OPPONENT(SPECIES_WOBBUFFET) { Moves(move, MOVE_TACKLE); }
    } WHEN {
        TURN { MOVE(player, MOVE_SPLASH); MOVE(opponent, MOVE_TACKLE); }
    } THEN {
        // The player has not revealed the custom slot through Tackle.
        // Record its public activation, then run the ordinary AI pipeline.
        AI_THINKING_STRUCT->aiFlags = AI_FLAG_CHECK_BAD_MOVE;
        EXPECT_EQ(AI_PARTY->mons[B_SIDE_PLAYER][0].innate, ABILITY_NONE);
        RecordAbilityBattle(0, trait);
        SetAiLogicDataForTurn(AI_DATA);
        EXPECT_EQ(ComputeBattleAiScores(1), 1);
        EXPECT_EQ(player->innate, trait);
    }
}

SINGLE_BATTLE_TEST("Kleen AI respects a legal Illusion until the disguise is exposed")  /* AI_TRAIT_CHECKS */
{
    GIVEN {
        PLAYER(SPECIES_ZOROARK) { Ability(ABILITY_ILLUSION); }
        PLAYER(SPECIES_GASTLY);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {}
    } THEN {
        u8 effectiveness;
        struct BattlePokemon original = *player;
        gPlayerPartyCount = 2;
        ClearIllusionMon(0);
        EXPECT_EQ(GetIllusionMonSpecies(0), SPECIES_GASTLY);
        AI_THINKING_STRUCT->aiFlags &= ~AI_FLAG_OMNISCIENT;
        ClearBattlerMoveHistory(0);
        ClearBattlerAbilityHistory(0);
        AI_PARTY->mons[B_SIDE_PLAYER][0].ability = ABILITY_NONE;

        // Thunderbolt is in Gastly's tutor list only. Predicting a hit must
        // neither expose Zoroark nor leave a Ghost type in the live battle.
        RecordKnownMove(0, MOVE_THUNDERBOLT);
        AI_DATA->abilities[0] = AI_DecideKnownAbilityForTurn(0);
        EXPECT_EQ(AI_DATA->abilities[0], ABILITY_LEVITATE);
        EXPECT_EQ(AI_CalcDamageSaveBattlers(MOVE_TACKLE, 1, 0, &effectiveness, FALSE), 0);
        EXPECT_EQ(memcmp(&original, player, sizeof(original)), 0);

        // Custom Water/Poison takes an Electric weakness. A public type
        // change to Ground must still take precedence over the disguise.
        gPlayerParty[1].box.customType1 = F_DYNAMIC_TYPE_SET | TYPE_WATER;
        EXPECT_EQ(AI_GetTypeEffectiveness(MOVE_THUNDERBOLT, 1, 0), UQ_4_12(2.0));
        player->type1 = player->type2 = TYPE_GROUND;
        EXPECT_EQ(AI_GetTypeEffectiveness(MOVE_THUNDERBOLT, 1, 0), 0);
        *player = original;
        // Even a trainer with extra information sees the disguise until
        // the battler reveals an impossible move or actually loses the mask.
        AI_THINKING_STRUCT->aiFlags |= AI_FLAG_OMNISCIENT;
        EXPECT_EQ(AI_DecideKnownAbilityForTurn(0), ABILITY_LEVITATE);
        RecordKnownMove(0, MOVE_SPACIAL_REND);
        EXPECT_EQ(AI_DecideKnownAbilityForTurn(0), ABILITY_ILLUSION);
        EXPECT_EQ(AI_GetTypeEffectiveness(MOVE_THUNDERBOLT, 1, 0), UQ_4_12(1.0));
        EXPECT_EQ(memcmp(&original, player, sizeof(original)), 0);
    }
}
