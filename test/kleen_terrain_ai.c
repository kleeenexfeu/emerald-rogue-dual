#include "global.h"
#include "test/battle.h"
#include "battle_ai_util.h"
#include "battle_ai_main.h"
#include "battle_controllers.h"
#include "battle_main.h"
#include "battle_util.h"
#include "constants/battle_ai.h"
#include "constants/hold_effects.h"

// Kleen | Reproduce the reported decision at the slot selector, including
// the tempting KO bonus. A Flying attacker does not bypass Psychic Terrain.
// Keep one move with normal priority available so the outcome isn't random.
DOUBLE_BATTLE_TEST("Kleen terrain AI: Dragonite chooses a hittable opponent for Extreme Speed")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_DRAGONITE) { Moves(MOVE_EXTREME_SPEED, MOVE_DRAGON_CLAW); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_DRAGON_CLAW, target: playerLeft); }
    } THEN {
        gFieldStatuses = STATUS_FIELD_PSYCHIC_TERRAIN;
        AI_DATA->moveLimitations[1] = 0;
        AI_THINKING_STRUCT->aiFlags = AI_FLAG_CHECK_BAD_MOVE | AI_FLAG_TRY_TO_FAINT | AI_FLAG_DOUBLE_BATTLE;
        for (u32 foe = 0; foe <= 2; foe += 2)
        {
            AI_DATA->simulatedDmg[1][foe][0] = 999;
            AI_DATA->simulatedDmg[1][foe][1] = 20;
            AI_DATA->effectiveness[1][foe][0] = AI_EFFECTIVENESS_x1;
            AI_DATA->effectiveness[1][foe][1] = AI_EFFECTIVENESS_x1;
        }
        EXPECT_EQ(ComputeBattleAiScores(1), 1);
        EXPECT_EQ(gBattleStruct->aiFinalScore[1][0][0], 1);
        EXPECT_EQ(gBattleStruct->aiFinalScore[1][2][0], 1);
        // Only the second target rises. Don't reject priority globally.
        gStatuses3[2] |= STATUS3_MAGNET_RISE;
        AI_DATA->moveLimitations[1] = 2;
        EXPECT_EQ(ComputeBattleAiScores(1), 0);
        EXPECT_EQ(gBattleStruct->aiChosenTarget[1], 2);
        gFieldStatuses |= STATUS_FIELD_GRAVITY;
        AI_DATA->moveLimitations[1] = 0;
        EXPECT_EQ(ComputeBattleAiScores(1), 1);
        AI_DATA->shouldDynamax[1] = TRUE;
        ComputeBattleAiScores(1);
        EXPECT_GT(gBattleStruct->aiFinalScore[1][0][0], 1);
    }
}

// Use neutral battlers to isolate grounding, targeting and resolved power.
// Exercise the same forecasting code used when switching, not just scoring.
static void SetUpField(void)
{
    gBattleTypeFlags = BATTLE_TYPE_TRAINER;
    gBattlersCount = 2;
    AllocateBattleResources();
    // Direct TEST fixtures can follow a scripted weather or hazard case
    // on the same worker. Start this forecast on a genuinely empty field.
    gBattleWeather = B_WEATHER_NONE;
    gAbsentBattlerFlags = 0;
    gFieldStatuses = 0;
    memset(&gFieldTimers, 0, sizeof(gFieldTimers));
    memset(&gWishFutureKnock, 0, sizeof(gWishFutureKnock));
    memset(gStatuses3, 0, sizeof(gStatuses3));
    memset(gSideStatuses, 0, sizeof(gSideStatuses));
    memset(gSideTimers, 0, sizeof(gSideTimers));
    for (u32 i = 0; i < 2; ++i)
    {
        gBattlerPositions[i] = i;
        gBattlerPartyIndexes[i] = 0;
        gBattleMons[i] = (struct BattlePokemon){
            .species = SPECIES_WOBBUFFET, .hp = 100, .maxHP = 160, .level = 50,
            .speed = 100, .attack = 100, .spAttack = 100, .defense = 100, .spDefense = 100,
            .moves = {MOVE_TERRAIN_PULSE, MOVE_THUNDER_WAVE}, .pp = {10, 10},
            .type1 = TYPE_NORMAL, .type2 = TYPE_NORMAL, .type3 = TYPE_MYSTERY,
        };
        memset(gBattleMons[i].statStages, DEFAULT_STAT_STAGE, sizeof(gBattleMons[i].statStages));
    }
}

static s32 Damage(u16 move)
{
    u8 effectiveness;
    return AI_CalcDamageSaveBattlers(move, 1, 0, &effectiveness, FALSE);
}

TEST("Kleen terrain AI: predictions, real terrain and personal terrain")
{
    SetUpField();
    gFieldStatuses = 0;
    s32 quake = Damage(MOVE_EARTHQUAKE);
    s32 dragon = Damage(MOVE_DRAGON_CLAW);
    s32 voltage = Damage(MOVE_RISING_VOLTAGE);
    EXPECT_EQ(Damage(MOVE_STEEL_ROLLER), 0);
    EXPECT_GT(Damage(MOVE_ICE_SPINNER), 0);
    gFieldStatuses = STATUS_FIELD_GRASSY_TERRAIN;
    EXPECT_GT(Damage(MOVE_STEEL_ROLLER), 0);
    EXPECT_LT(Damage(MOVE_EARTHQUAKE), quake);
    EXPECT_EQ(GetMovePriority(1, MOVE_GRASSY_GLIDE), 1);
    gFieldStatuses = STATUS_FIELD_MISTY_TERRAIN;
    EXPECT_LT(Damage(MOVE_DRAGON_CLAW), dragon);
    EXPECT_GT(Damage(MOVE_SCALD), 0);
    gFieldStatuses = STATUS_FIELD_ELECTRIC_TERRAIN;
    EXPECT_GT(Damage(MOVE_RISING_VOLTAGE), voltage);
    EXPECT(HasDamagingMoveOfType(1, TYPE_ELECTRIC));
    gFieldStatuses = STATUS_FIELD_PSYCHIC_TERRAIN;
    EXPECT_EQ(Damage(MOVE_EXTREME_SPEED), 0);
    EXPECT_EQ(AI_GetBattlerMoveTargetType(1, MOVE_EXPANDING_FORCE), MOVE_TARGET_BOTH);
    gStatuses3[0] |= STATUS3_TELEKINESIS;
    EXPECT_GT(Damage(MOVE_EXTREME_SPEED), 0);
    gStatuses3[1] |= STATUS3_MAGNET_RISE;
    EXPECT_EQ(AI_GetBattlerMoveTargetType(1, MOVE_EXPANDING_FORCE), MOVE_TARGET_SELECTED);
    gFieldStatuses = 0;
    AI_DATA->abilities[1] = gBattleMons[1].ability = ABILITY_TERAVOLT;
    EXPECT_EQ(Damage(MOVE_STEEL_ROLLER), 0);
    EXPECT(AI_CanSleep(0, ABILITY_NONE));
    FreeBattleResources();
}

TEST("Kleen terrain AI: grounded status, Rest, ability priority and field exceptions")
{
    SetUpField();
    AI_THINKING_STRUCT->aiFlags = 0;
    gBattleMons[1].moves[0] = MOVE_YAWN;
    gBattleMons[1].moves[1] = MOVE_REST;
    gBattleMons[1].moves[2] = MOVE_TACKLE;
    gBattleMons[1].pp[2] = 10;
    gFieldStatuses = STATUS_FIELD_ELECTRIC_TERRAIN;
    EXPECT_EQ(ComputeBattleAiScores(1), 2);
    EXPECT(!AI_CanSleep(0, ABILITY_NONE));
    gBattleMons[1].species = SPECIES_DARKRAI;
    gBattleMons[1].moves[0] = MOVE_DARK_VOID;
    gBattleMons[1].moves[1] = MOVE_ELECTRIC_TERRAIN;
    EXPECT_EQ(ComputeBattleAiScores(1), 2);
    gBattleMons[1].moves[1] = MOVE_REST;
    gBattleMons[1].moves[0] = MOVE_YAWN;
    EXPECT(AI_CanBeBurned(0, ABILITY_NONE));
    gFieldStatuses = STATUS_FIELD_MISTY_TERRAIN;
    EXPECT_EQ(ComputeBattleAiScores(1), 2);
    EXPECT(!AI_CanBeConfused(0, ABILITY_NONE));
    EXPECT(!AI_CanBeBurned(0, ABILITY_NONE));
    AI_DATA->holdEffects[0] = HOLD_EFFECT_AIR_BALLOON;
    EXPECT(AI_CanSleep(0, ABILITY_NONE));
    EXPECT(AI_CanBeConfused(0, ABILITY_NONE));
    EXPECT(AI_CanBeBurned(0, ABILITY_NONE));
    AI_DATA->holdEffects[0] = HOLD_EFFECT_NONE;
    gFieldStatuses = STATUS_FIELD_PSYCHIC_TERRAIN;
    AI_DATA->abilities[1] = gBattleMons[1].ability = ABILITY_PRANKSTER;
    gBattleMons[1].moves[1] = MOVE_PROTECT;
    gBattleMons[1].moves[2] = MOVE_SPIKES;
    ComputeBattleAiScores(1);
    EXPECT_EQ(gBattleStruct->aiFinalScore[1][0][0], 1);
    EXPECT_EQ(gBattleStruct->aiFinalScore[1][0][1], AI_SCORE_DEFAULT);
    EXPECT_EQ(gBattleStruct->aiFinalScore[1][0][2], AI_SCORE_DEFAULT);
    FreeBattleResources();
}
