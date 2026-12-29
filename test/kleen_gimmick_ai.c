#include "global.h"
#include "test/battle.h"
#include "battle_ai_main.h"
#include "battle_ai_util.h"
#include "battle_controllers.h"
#include "constants/battle_ai.h"
#include "constants/battle_move_effects.h"

// Kleen | Scripted battles bypass the trainer's automatic choice. Exercise
// the same slot planner used by the regular trainer generator.
extern void TestChooseGimmickPair(u8 count, bool32 bestSlot, u8 *dynamax, u8 *tera);

TEST("Kleen all gimmicks AI separates the best pair from the last eligible pair")
{
    u8 dynamax, tera;
    gEnemyParty[0] = (struct Pokemon){.box.species = SPECIES_CHARIZARD};
    gEnemyParty[1] = (struct Pokemon){.box.species = SPECIES_OGERPON};
    gEnemyParty[2] = (struct Pokemon){.box.species = SPECIES_CATERPIE};
    gEnemyParty[3] = (struct Pokemon){.box.species = SPECIES_GENGAR, .box.heldItem = ITEM_GENGARITE};
    TestChooseGimmickPair(4, TRUE, &dynamax, &tera);
    EXPECT_EQ(dynamax, 0);
    EXPECT_EQ(tera, 1);
    TestChooseGimmickPair(4, FALSE, &dynamax, &tera);
    EXPECT_EQ(dynamax, 2);
    EXPECT_EQ(tera, 1);
}

TEST("Kleen all gimmicks AI skips Mega, Burst, Z and empty slots across trainer halves")
{
    u8 dynamax, tera;
    gEnemyParty[0] = (struct Pokemon){.box.species = SPECIES_ZACIAN};
    gEnemyParty[1] = (struct Pokemon){.box.species = SPECIES_RAYQUAZA, .box.move1 = MOVE_DRAGON_ASCENT};
    gEnemyParty[2] = (struct Pokemon){0};
    gEnemyParty[3] = (struct Pokemon){.box.species = SPECIES_ABRA};
    gEnemyParty[4] = (struct Pokemon){.box.species = SPECIES_NECROZMA_DUSK_MANE, .box.heldItem = ITEM_ULTRANECROZIUM_Z};
    gEnemyParty[5] = (struct Pokemon){.box.species = SPECIES_SQUIRTLE, .box.heldItem = ITEM_WATERIUM_Z};
    for (u32 best = 0; best <= 1; ++best)
    {
        TestChooseGimmickPair(PARTY_SIZE, best, &dynamax, &tera);
        EXPECT_EQ(dynamax, 3);
        EXPECT_EQ(tera, 0);
    }
}

TEST("Kleen all gimmicks AI leaves missing transformations unassigned")
{
    u8 dynamax, tera;
    gEnemyParty[0] = (struct Pokemon){.box.species = SPECIES_MAREEP, .box.move1 = MOVE_HURRICANE};
    gEnemyParty[1] = (struct Pokemon){.box.species = SPECIES_CHARIZARD, .box.heldItem = ITEM_CHARIZARDITE_X};
    TestChooseGimmickPair(2, TRUE, &dynamax, &tera);
    EXPECT_EQ(dynamax, PARTY_SIZE);
    EXPECT_EQ(tera, PARTY_SIZE);
    gEnemyParty[1] = (struct Pokemon){.box.species = SPECIES_ETERNATUS};
    TestChooseGimmickPair(2, TRUE, &dynamax, &tera);
    EXPECT_EQ(dynamax, PARTY_SIZE);
    EXPECT_EQ(tera, 1);
    gEnemyParty[1] = (struct Pokemon){.box.species = SPECIES_CHARIZARD};
    TestChooseGimmickPair(2, TRUE, &dynamax, &tera);
    EXPECT_EQ(dynamax, 1);
    EXPECT_EQ(tera, PARTY_SIZE);
}

// Kleen | Score the same slots at full HP, so Protect's normal -1 applies
// without a random survival bonus. A first-turn boost normally gets +2.
SINGLE_BATTLE_TEST("Kleen Max Guard AI scores setup and sleep as protection from the first Max turn")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Moves(MOVE_SPLASH, MOVE_TACKLE); }
        OPPONENT(SPECIES_PINSIR) { Moves(MOVE_SWORDS_DANCE, MOVE_HYPNOSIS, MOVE_WIDE_GUARD, MOVE_TACKLE); }
    } WHEN {
        TURN { MOVE(player, MOVE_SPLASH); MOVE(opponent, MOVE_SWORDS_DANCE); }
    } THEN {
        s32 *scores = gBattleStruct->aiFinalScore[1][0];
        u8 pp = opponent->pp[0];
        gBattleResults.battleTurnCounter = 0;
        AI_DATA->moveLimitations[1] = 0;
        AI_DATA->simulatedDmg[1][0][3] = 30;
        AI_DATA->effectiveness[1][0][3] = AI_EFFECTIVENESS_x1;
        AI_THINKING_STRUCT->aiFlags = AI_FLAG_SETUP_FIRST_TURN;
        ComputeBattleAiScores(1);
        EXPECT_EQ(scores[0], AI_SCORE_DEFAULT + 2);

        AI_THINKING_STRUCT->aiFlags |= AI_FLAG_CHECK_BAD_MOVE | AI_FLAG_CHECK_VIABILITY;
        for (u32 phase = 0; phase < 3; phase++)
        {
            AI_DATA->shouldDynamax[1] = phase == 0;
            gBattleStruct->dynamax.toDynamax = phase == 1 ? gBitTable[1] : 0;
            gBattleStruct->dynamax.dynamaxed[1] = phase == 2;
            gDisableStructs[1].protectUses = 0;
            u32 choice = ComputeBattleAiScores(1);
            for (u32 i = 0; i < 3; i++)
                EXPECT_EQ(scores[i], AI_SCORE_DEFAULT - 1);
            EXPECT_EQ(choice, 3);
            EXPECT(!HasMoveEffect(1, EFFECT_SLEEP));
            EXPECT(!HasMoveEffect(1, EFFECT_ATTACK_UP_2));
            EXPECT_EQ(opponent->moves[0], MOVE_SWORDS_DANCE);
            EXPECT_EQ(opponent->pp[0], pp);
            EXPECT_EQ(opponent->moves[1], MOVE_HYPNOSIS);

            // Wide Guard normally bypasses repeat penalties. Its Max
            // conversion shares the same penalty as every other slot.
            gDisableStructs[1].protectUses = 2;
            ComputeBattleAiScores(1);
            for (u32 i = 0; i < 3; i++)
                EXPECT_EQ(scores[i], AI_SCORE_DEFAULT - 12);
        }
        // Guard is still a valid choice against an incoming attack.
        gDisableStructs[1].protectUses = 0;
        opponent->hp--;
        AI_DATA->predictedMoves[0] = MOVE_TACKLE;
        EXPECT(ComputeBattleAiScores(1) < 3);
        for (u32 i = 0; i < 3; i++)
            EXPECT_EQ(scores[i], AI_SCORE_DEFAULT + 2);

        gBattleStruct->dynamax.dynamaxed[1] = FALSE;
        EXPECT(HasMoveEffect(1, EFFECT_SLEEP));
        EXPECT(HasMoveEffect(1, EFFECT_ATTACK_UP_2));
        AI_THINKING_STRUCT->aiFlags = AI_FLAG_SETUP_FIRST_TURN;
        ComputeBattleAiScores(1);
        EXPECT_EQ(scores[0], AI_SCORE_DEFAULT + 2);
    }
}

DOUBLE_BATTLE_TEST("Kleen Max Guard AI sees its partner protecting, including from a support slot")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_PINSIR) { Moves(MOVE_TACKLE, MOVE_HELPING_HAND, MOVE_RECOVER, MOVE_HYPNOSIS); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_RECOVER); }
    } THEN {
        AI_THINKING_STRUCT->aiFlags = AI_FLAG_CHECK_BAD_MOVE | AI_FLAG_CHECK_VIABILITY | AI_FLAG_DOUBLE_BATTLE;
        AI_DATA->shouldDynamax[1] = TRUE;
        AI_DATA->moveLimitations[1] = 0;
        for (u32 foe = 0; foe <= 2; foe += 2)
        {
            AI_DATA->simulatedDmg[1][foe][0] = 30;
            AI_DATA->effectiveness[1][foe][0] = AI_EFFECTIVENESS_x1;
        }
        EXPECT(HasMoveEffect(1, EFFECT_PROTECT));
        EXPECT_EQ(ComputeBattleAiScores(1), 0);
        for (u32 slot = 1; slot < MAX_MON_MOVES; slot++)
        {
            EXPECT_EQ(gBattleStruct->aiFinalScore[1][0][slot], AI_SCORE_DEFAULT - 1);
            EXPECT_EQ(gBattleStruct->aiFinalScore[1][2][slot], AI_SCORE_DEFAULT - 1);
            EXPECT_EQ(gBattleStruct->aiFinalScore[1][3][slot], 0);
        }

        gBattleStruct->chosenMovePositions[1] = 0;
        gBattleStruct->aiMoveOrAction[1] = 1;
        EXPECT_EQ(GetAllyChosenMove(3), MOVE_MAX_GUARD);
        EXPECT_EQ(AI_ChooseMoveTarget(1, 3, MOVE_HELPING_HAND, RET_DYNAMAX), 1);
        AI_DATA->shouldDynamax[1] = FALSE;
        gBattleStruct->dynamax.dynamaxed[1] = TRUE;
        gBattleStruct->aiMoveOrAction[1] = 3;
        EXPECT_EQ(GetAllyChosenMove(3), MOVE_MAX_GUARD);
        EXPECT_EQ(AI_ChooseMoveTarget(1, 2, MOVE_HYPNOSIS, 0), 1);

        // A switch isn't a move slot, and a missing ally cannot protect.
        gBattleStruct->aiMoveOrAction[1] = AI_CHOICE_SWITCH;
        EXPECT_EQ(GetAllyChosenMove(3), MOVE_NONE);
        gBattleStruct->aiMoveOrAction[1] = 2;
        gAbsentBattlerFlags |= gBitTable[1];
        EXPECT_EQ(GetAllyChosenMove(3), MOVE_NONE);
    }
}
