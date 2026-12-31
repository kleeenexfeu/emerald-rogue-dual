#include "global.h"
#include "test/battle.h"
#include "battle_ai_main.h"
#include "battle_ai_util.h"
#include "battle_controllers.h"
#include "battle_tweaks.h"
#include "event_data.h"
#include "rogue_controller.h"
#include "constants/battle_ai.h"
#include "constants/battle_move_effects.h"

// Kleen | Scripted battles bypass the trainer's automatic choice. Exercise
// the same slot planner used by the regular trainer generator.
extern void TestChooseGimmickPair(u8 count, bool32 bestSlot, u8 *dynamax, u8 *tera);
extern void TestAssignTrainerZCrystal(bool32 keyTrainer, struct Pokemon *party, u8 count, bool32 bestSlot);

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

static void SetTrainerGimmickFlags(bool32 enabled)
{
    SetBattleTweak(TWEAK_ALL_GIMMICKS, enabled);
    if (enabled)
    {
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        FlagSet(FLAG_ROGUE_DYNAMAX_BATTLE);
        FlagSet(FLAG_ROGUE_TERASTALLIZE_BATTLE);
    }
    else
    {
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        FlagClear(FLAG_ROGUE_DYNAMAX_BATTLE);
        FlagClear(FLAG_ROGUE_TERASTALLIZE_BATTLE);
    }
}

TEST("Kleen all gimmicks AI repairs a mismatched crystal on the final moveset")
{
    u8 dynamax, tera;
    SetTrainerGimmickFlags(TRUE);
    // Kleen | This Gyarados preset has Flyinium Z but no Flying move.
    gEnemyParty[0] = (struct Pokemon){.level = 60, .box.species = SPECIES_GYARADOS, .box.heldItem = ITEM_FLYINIUM_Z,
        .box.move1 = MOVE_WATERFALL, .box.move2 = MOVE_DRAGON_DANCE, .box.move3 = MOVE_EARTHQUAKE,
        .box.move4 = MOVE_TAUNT, .box.ppmove1 = 10, .box.ppmove2 = 10, .box.ppmove3 = 10, .box.ppmove4 = 10};
    gEnemyParty[1] = (struct Pokemon){.box.species = SPECIES_CHARIZARD};
    gEnemyParty[2] = (struct Pokemon){.box.species = SPECIES_OGERPON};
    TestAssignTrainerZCrystal(TRUE, gEnemyParty, 3, TRUE);
    TestChooseGimmickPair(3, TRUE, &dynamax, &tera);
    EXPECT_EQ(dynamax, 1);
    EXPECT_EQ(tera, 2);
    EXPECT_EQ((u32)gEnemyParty[0].box.heldItem, ITEM_FLYINIUM_Z);
    EXPECT_EQ((u32)gEnemyParty[0].box.move1, MOVE_WATERFALL);
    EXPECT_EQ((u32)gEnemyParty[0].box.move2, MOVE_DRAGON_DANCE);
    EXPECT_EQ((u32)gEnemyParty[0].box.move3, MOVE_EARTHQUAKE);
    EXPECT_EQ((u32)gEnemyParty[0].box.move4, MOVE_BOUNCE);
    EXPECT_EQ(gEnemyParty[0].box.ppmove4, gBattleMoves[MOVE_BOUNCE].pp);
    SetTrainerGimmickFlags(FALSE);
}

TEST("Kleen all gimmicks AI keeps signature requirements and trainer level limits in normal mode")
{
    const struct RoguePokemonCompetitiveSet set = {.heldItem = ITEM_MIMIKIUM_Z, .moves = {MOVE_PLAY_ROUGH}};
    SetTrainerGimmickFlags(FALSE);
    gEnemyParty[0] = (struct Pokemon){.level = 53, .box.species = SPECIES_MIMIKYU_DISGUISED,
        .box.heldItem = ITEM_MIMIKIUM_Z, .box.move1 = MOVE_SHADOW_CLAW, .box.ppmove1 = 10};
    EXPECT(!Rogue_CanUseTrainerZSet(&gEnemyParty[0], &set));
    TestAssignTrainerZCrystal(FALSE, gEnemyParty, 1, FALSE);
    EXPECT_EQ((u32)gEnemyParty[0].box.move2, MOVE_NONE);
    gEnemyParty[0].level = 54;
    EXPECT(Rogue_CanUseTrainerZSet(&gEnemyParty[0], &set));
    TestAssignTrainerZCrystal(FALSE, gEnemyParty, 1, FALSE);
    EXPECT_EQ((u32)gEnemyParty[0].box.move2, MOVE_PLAY_ROUGH);
    EXPECT_EQ(gEnemyParty[0].box.ppmove2, gBattleMoves[MOVE_PLAY_ROUGH].pp);
    EXPECT_EQ((u32)gEnemyParty[0].box.heldItem, ITEM_MIMIKIUM_Z);
    gEnemyParty[0] = (struct Pokemon){.level = 80, .box.species = SPECIES_NECROZMA_DUSK_MANE,
        .box.heldItem = ITEM_ULTRANECROZIUM_Z, .box.move1 = MOVE_SUNSTEEL_STRIKE, .box.ppmove1 = 5};
    TestAssignTrainerZCrystal(FALSE, gEnemyParty, 1, FALSE);
    EXPECT_EQ((u32)gEnemyParty[0].box.move2, MOVE_PHOTON_GEYSER);
    EXPECT_EQ((u32)gEnemyParty[0].box.heldItem, ITEM_ULTRANECROZIUM_Z);
}

TEST("Kleen all gimmicks AI rejects impossible Z sets and can use a legal status bonus")
{
    const struct RoguePokemonCompetitiveSet grass = {.heldItem = ITEM_WATERIUM_Z,
        .moves = {MOVE_LEAF_STORM, MOVE_PROTECT, MOVE_DRAGON_PULSE, MOVE_HIDDEN_POWER}};
    const struct RoguePokemonCompetitiveSet electric = {.heldItem = ITEM_PSYCHIUM_Z,
        .moves = {MOVE_THUNDERBOLT, MOVE_ENERGY_BALL, MOVE_HIDDEN_POWER, MOVE_TAIL_GLOW}};
    gEnemyParty[0] = (struct Pokemon){.level = 100, .box.species = SPECIES_SERPERIOR};
    EXPECT(!Rogue_CanUseTrainerZSet(&gEnemyParty[0], &grass));
    gEnemyParty[0] = (struct Pokemon){.level = 100, .box.species = SPECIES_XURKITREE,
        .box.heldItem = ITEM_PSYCHIUM_Z, .box.move1 = MOVE_THUNDERBOLT, .box.ppmove1 = 10};
    EXPECT(Rogue_CanUseTrainerZSet(&gEnemyParty[0], &electric));
    TestAssignTrainerZCrystal(FALSE, gEnemyParty, 1, FALSE);
    EXPECT_EQ((u32)gEnemyParty[0].box.move2, MOVE_HYPNOSIS);
    EXPECT_EQ((u32)gEnemyParty[0].box.heldItem, ITEM_PSYCHIUM_Z);
}

TEST("Kleen all gimmicks AI keeps normal runs, reserved slots and existing Z sets intact")
{
    u8 dynamax, tera;
    gEnemyParty[0] = (struct Pokemon){.box.species = SPECIES_GRENINJA, .box.heldItem = ITEM_LIFE_ORB,
        .box.move1 = MOVE_HYDRO_PUMP, .box.ppmove1 = 5};
    gEnemyParty[1] = (struct Pokemon){.box.species = SPECIES_PIKACHU, .box.heldItem = ITEM_LIGHT_BALL,
        .box.move1 = MOVE_VOLT_TACKLE, .box.ppmove1 = 10};
    gEnemyParty[2] = (struct Pokemon){.box.species = SPECIES_ABRA, .box.heldItem = ITEM_LEFTOVERS,
        .box.move1 = MOVE_TRICK, .box.move2 = MOVE_PSYCHIC, .box.ppmove1 = 10, .box.ppmove2 = 10};
    gEnemyParty[3] = (struct Pokemon){.box.species = SPECIES_CHARIZARD, .box.heldItem = ITEM_LEFTOVERS,
        .box.move1 = MOVE_BLAST_BURN, .box.ppmove1 = 5};
    gEnemyParty[4] = (struct Pokemon){.box.species = SPECIES_BLASTOISE, .box.heldItem = ITEM_SHELL_BELL,
        .box.move1 = MOVE_HYDRO_CANNON, .box.ppmove1 = 5};
    SetTrainerGimmickFlags(TRUE);
    TestAssignTrainerZCrystal(FALSE, gEnemyParty, 5, FALSE);
    EXPECT_EQ((u32)gEnemyParty[0].box.heldItem, ITEM_LIFE_ORB);
    SetBattleTweak(TWEAK_ALL_GIMMICKS, FALSE);
    TestAssignTrainerZCrystal(TRUE, gEnemyParty, 5, FALSE);
    EXPECT_EQ((u32)gEnemyParty[0].box.heldItem, ITEM_LIFE_ORB);
    SetBattleTweak(TWEAK_ALL_GIMMICKS, TRUE);
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    TestAssignTrainerZCrystal(TRUE, gEnemyParty, 5, FALSE);
    EXPECT_EQ((u32)gEnemyParty[0].box.heldItem, ITEM_LIFE_ORB);
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    gEnemyParty[5] = (struct Pokemon){.box.species = SPECIES_EEVEE, .box.heldItem = ITEM_EEVIUM_Z,
        .box.move1 = MOVE_LAST_RESORT, .box.ppmove1 = 5};
    TestAssignTrainerZCrystal(TRUE, gEnemyParty, 6, FALSE);
    EXPECT_EQ((u32)gEnemyParty[5].box.heldItem, ITEM_EEVIUM_Z);
    EXPECT_EQ((u32)gEnemyParty[0].box.heldItem, ITEM_LIFE_ORB);
    gEnemyParty[5].box.heldItem = ITEM_NORMALIUM_Z;
    gEnemyParty[5].box.move1 = MOVE_CELEBRATE;
    TestAssignTrainerZCrystal(TRUE, gEnemyParty, 6, FALSE);
    EXPECT_EQ((u32)gEnemyParty[5].box.heldItem, ITEM_NORMALIUM_Z);
    EXPECT_EQ((u32)gEnemyParty[0].box.heldItem, ITEM_LIFE_ORB);
    TestAssignTrainerZCrystal(TRUE, gEnemyParty, 5, FALSE);
    TestChooseGimmickPair(5, FALSE, &dynamax, &tera);
    EXPECT_EQ(dynamax, 4);
    EXPECT_EQ(tera, 3);
    EXPECT_EQ((u32)gEnemyParty[0].box.heldItem, ITEM_WATERIUM_Z);
    EXPECT_EQ((u32)gEnemyParty[1].box.heldItem, ITEM_LIGHT_BALL);
    EXPECT_EQ((u32)gEnemyParty[2].box.heldItem, ITEM_LEFTOVERS);
    EXPECT_EQ((u32)gEnemyParty[3].box.heldItem, ITEM_LEFTOVERS);
    EXPECT_EQ((u32)gEnemyParty[4].box.heldItem, ITEM_SHELL_BELL);
    SetTrainerGimmickFlags(FALSE);
}

// Kleen | Run the opponent controller with the planned party. EXPECT_MOVE
// checks its base slot. The animation shows whether the AI powered it up.
AI_SINGLE_BATTLE_TEST("Kleen all gimmicks AI automatically spends a generated Z crystal once")
{
    GIVEN {
        SetTrainerGimmickFlags(TRUE);
        AI_FLAGS(AI_FLAG_CHECK_BAD_MOVE | AI_FLAG_CHECK_VIABILITY | AI_FLAG_TRY_TO_FAINT);
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(999); HP(999); Defense(400); }
        OPPONENT(SPECIES_CINDERACE) { Item(ITEM_LIFE_ORB); Moves(MOVE_PYRO_BALL); }
        OPPONENT(SPECIES_CHARIZARD);
        OPPONENT(SPECIES_OGERPON);
        OPPONENT(SPECIES_GENGAR) { Item(ITEM_GENGARITE); }
        TestAssignTrainerZCrystal(TRUE, OPPONENT_PARTY, 4, FALSE);
    } WHEN {
        TURN { EXPECT_MOVE(opponent, MOVE_PYRO_BALL); }
        TURN { EXPECT_MOVE(opponent, MOVE_PYRO_BALL); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_INFERNO_OVERDRIVE, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PYRO_BALL, opponent);
    } THEN {
        EXPECT_EQ((u32)gEnemyParty[3].box.heldItem, ITEM_GENGARITE);
        EXPECT_EQ(opponent->item, ITEM_FIRIUM_Z);
        EXPECT(gBattleStruct->zmove.used[1]);
        EXPECT(!gBattleStruct->zmove.used[0]);
        EXPECT_EQ(opponent->pp[0], gBattleMoves[MOVE_PYRO_BALL].pp - 2);
        SetTrainerGimmickFlags(FALSE);
    }
}

AI_DOUBLE_BATTLE_TEST("Kleen all gimmicks AI uses a generated Z crystal alongside a partner Mega")
{
    GIVEN {
        SetTrainerGimmickFlags(TRUE);
        SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, TRUE);
        AI_FLAGS(AI_FLAG_CHECK_BAD_MOVE | AI_FLAG_CHECK_VIABILITY | AI_FLAG_TRY_TO_FAINT);
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(999); HP(999); }
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(999); HP(999); }
        OPPONENT(SPECIES_GENGAR) { Item(ITEM_GENGARITE); Moves(MOVE_TACKLE); }
        OPPONENT(SPECIES_EXPLOUD) { Item(ITEM_LEFTOVERS); Moves(MOVE_HYPER_VOICE); }
        OPPONENT(SPECIES_CHARIZARD);
        OPPONENT(SPECIES_OGERPON);
        TestAssignTrainerZCrystal(TRUE, OPPONENT_PARTY, 4, FALSE);
    } WHEN {
        TURN { EXPECT_MOVE(opponentRight, MOVE_HYPER_VOICE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_MEGA_EVOLUTION, opponentLeft);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BREAKNECK_BLITZ, opponentRight);
    } THEN {
        EXPECT_EQ(opponentRight->item, ITEM_NORMALIUM_Z);
        EXPECT(gBattleStruct->zmove.used[1] && gBattleStruct->zmove.used[3]);
        EXPECT(!gBattleStruct->zmove.used[0] && !gBattleStruct->zmove.used[2]);
        SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, FALSE);
        SetTrainerGimmickFlags(FALSE);
    }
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
