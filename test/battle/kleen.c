#include "global.h"
#include "test/battle.h"
#include "battle_ai_main.h"
#include "battle_ai_util.h"
#include "battle_main.h"
#include "battle_tweaks.h"
#include "battle_util.h"
#include "constants/hold_effects.h"

#define KLEEN_AI_FLAGS (AI_FLAG_CHECK_BAD_MOVE | AI_FLAG_CHECK_VIABILITY | AI_FLAG_TRY_TO_FAINT)  /* AI_TRAIT_CHECKS */

AI_SINGLE_BATTLE_TEST("Kleen AI avoids a second-slot immunity unless its own innate bypasses it")  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
{
    u32 immunity, attack, breaker;
    PARAMETRIZE { immunity = ABILITY_WATER_ABSORB; attack = MOVE_SURF; breaker = ABILITY_NONE; }
    PARAMETRIZE { immunity = ABILITY_WATER_ABSORB; attack = MOVE_SURF; breaker = ABILITY_MOLD_BREAKER; }
    PARAMETRIZE { immunity = ABILITY_LEVITATE; attack = MOVE_EARTHQUAKE; breaker = ABILITY_NONE; }
    PARAMETRIZE { immunity = ABILITY_LEVITATE; attack = MOVE_EARTHQUAKE; breaker = ABILITY_TERAVOLT; }

    GIVEN {
        AI_FLAGS(KLEEN_AI_FLAGS);
        PLAYER(SPECIES_WOBBUFFET) { Innate(immunity); }
        OPPONENT(SPECIES_WOBBUFFET) {
            Moves(attack, MOVE_TACKLE);
            if (breaker) Innate(breaker);
        }
    } WHEN {
        // Kleen | There is no public clue to the second slot on entry.
        // The first hit must actually reveal the immunity before the
        // trainer can switch to Tackle on the following turn.
        TURN { EXPECT_MOVE(opponent, attack); }
        if (!breaker)
            TURN { EXPECT_MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, breaker ? attack : MOVE_TACKLE, opponent);
        HP_BAR(player);
    } THEN {
        EXPECT_EQ(player->innate, immunity);
        EXPECT_EQ(AI_PARTY->mons[B_SIDE_PLAYER][0].innate, breaker ? ABILITY_NONE : immunity);
        if (breaker)
        {
            // A bypassed ability didn't activate. Even if it was previously
            // revealed, the attack should still work through that immunity.
            RecordAbilityBattle(0, immunity);
            SetAiLogicDataForTurn(AI_DATA);
            EXPECT_EQ(ComputeBattleAiScores(1), 0);
        }
    }
}

AI_SINGLE_BATTLE_TEST("Kleen AI avoids priority into an innate Armor Tail or Dazzling")  /* AI_TRAIT_CHECKS ALLY_PRIORITY_GUARD DUAL_ABILITY_LOGIC */
{
    u32 ability;
    PARAMETRIZE { ability = ABILITY_ARMOR_TAIL; }
    PARAMETRIZE { ability = ABILITY_DAZZLING; }
    GIVEN {
        AI_FLAGS(KLEEN_AI_FLAGS);
        PLAYER(SPECIES_WOBBUFFET) { Innate(ability); }
        OPPONENT(SPECIES_WOBBUFFET) { Moves(MOVE_EXTREME_SPEED, MOVE_TACKLE); }
    } WHEN {
        TURN { EXPECT_MOVE(opponent, MOVE_EXTREME_SPEED); }
        TURN { EXPECT_MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        ABILITY_POPUP(player, ability);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
        HP_BAR(player);
    } THEN {
        EXPECT_EQ(AI_PARTY->mons[B_SIDE_PLAYER][0].innate, ability);
    }
}

AI_SINGLE_BATTLE_TEST("Kleen AI can choose Roar of Time against a Fairy")  /* AI_TRAIT_CHECKS ROAR_OF_TIME_ATTACK */
{
    GIVEN {
        AI_FLAGS(KLEEN_AI_FLAGS);
        PLAYER(SPECIES_CLEFABLE);
        OPPONENT(SPECIES_WOBBUFFET) { Moves(MOVE_ROAR_OF_TIME, MOVE_DRAGON_PULSE); }  /* ROAR_OF_TIME_ATTACK */
    } WHEN {
        TURN { EXPECT_MOVE(opponent, MOVE_ROAR_OF_TIME); }  /* ROAR_OF_TIME_ATTACK */
        TURN { EXPECT_MOVE(opponent, MOVE_ROAR_OF_TIME); }  /* ROAR_OF_TIME_ATTACK */
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ROAR_OF_TIME, opponent);  /* ROAR_OF_TIME_ATTACK */
        HP_BAR(player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ROAR_OF_TIME, opponent);  /* ROAR_OF_TIME_ATTACK */
        HP_BAR(player);
    }
}

SINGLE_BATTLE_TEST("Kleen signature attacks use their own speed bonus for turn order")
{
    u32 move, speed;
    PARAMETRIZE { move = MOVE_ABSOLUTE_ZERO; speed = 119; }  /* ABSOLUTE_ZERO_ATTACK */
    PARAMETRIZE { move = MOVE_ABSOLUTE_ZERO; speed = 121; }  /* ABSOLUTE_ZERO_ATTACK */
    PARAMETRIZE { move = MOVE_ROAR_OF_TIME; speed = 149; }  /* ROAR_OF_TIME_ATTACK */
    PARAMETRIZE { move = MOVE_ROAR_OF_TIME; speed = 151; }  /* ROAR_OF_TIME_ATTACK */
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(speed); }
    } WHEN {
        TURN { MOVE(player, move); MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        if (speed == 119 || speed == 149) {
            ANIMATION(ANIM_TYPE_MOVE, move, player);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
        } else {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
            ANIMATION(ANIM_TYPE_MOVE, move, player);
        }
    }
}

DOUBLE_BATTLE_TEST("Kleen Absolute Zero hits both opponents through Protect without hitting its ally")  /* ABSOLUTE_ZERO_ATTACK */
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_PROTECT); MOVE(playerLeft, MOVE_ABSOLUTE_ZERO); }  /* ABSOLUTE_ZERO_ATTACK */
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PROTECT, opponentLeft);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ABSOLUTE_ZERO, playerLeft);  /* ABSOLUTE_ZERO_ATTACK */
        HP_BAR(opponentLeft);
        HP_BAR(opponentRight);
    } THEN {
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
    }
}

SINGLE_BATTLE_TEST("Kleen personal field switches preserve ability bypass and real field effects")
{
    u32 species, trait;
    PARAMETRIZE { species = SPECIES_RESHIRAM; trait = ABILITY_TURBOBLAZE; }
    PARAMETRIZE { species = SPECIES_ZEKROM; trait = ABILITY_TERAVOLT; }
    PARAMETRIZE { species = SPECIES_WOBBUFFET; trait = ABILITY_TURBOBLAZE; }
    PARAMETRIZE { species = SPECIES_WOBBUFFET; trait = ABILITY_TERAVOLT; }
    bool32 sun = trait == ABILITY_TURBOBLAZE;
    u32 toggle = sun ? TWEAK_TURBOBLAZE_SUN : TWEAK_TERAVOLT_TERRAIN;
    u32 effect = gBattleMoves[sun ? MOVE_ICE_BURN : MOVE_FREEZE_SHOCK].effect;
    GIVEN {
        // Kleen | Give the attacker just one source of ability bypass.
        // Turning off its field bonus must still let it hit Levitate.
        SetBattleTweak(toggle, FALSE);
        PLAYER(species) {
            if (species == SPECIES_WOBBUFFET) Innate(trait);
            else Ability(trait);
        }
        OPPONENT(SPECIES_WOBBUFFET) { Innate(ABILITY_LEVITATE); }
    } WHEN {
        TURN { MOVE(player, MOVE_EARTHQUAKE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_EARTHQUAKE, player);
        HP_BAR(opponent);
    } THEN {
        // AI charge prediction must distinguish the personal shortcut
        // from real sun or terrain and must never create a global field.
        AI_DATA->abilities[0] = player->ability;
        AI_DATA->weatherHasEffect = TRUE;
        AI_DATA->holdEffects[0] = HOLD_EFFECT_NONE;
        EXPECT(IsChargingMove(0, effect));
        SetBattleTweak(toggle, TRUE);
        EXPECT(!IsChargingMove(0, effect));
        EXPECT_EQ(gBattleWeather, B_WEATHER_NONE);
        EXPECT_EQ(gFieldStatuses & STATUS_FIELD_TERRAIN_ANY, 0);
        SetBattleTweak(toggle, FALSE);
        if (sun)
            gBattleWeather = B_WEATHER_SUN_TEMPORARY;
        else
            gFieldStatuses |= STATUS_FIELD_ELECTRIC_TERRAIN;
        EXPECT(!IsChargingMove(0, effect));
        SetBattleTweak(toggle, TRUE);
    }
}

SINGLE_BATTLE_TEST("Kleen Kyurem field shortcuts charge and hit once without consuming Power Herb")  /* ICE_CHARGE_MOVES */
{
    u32 move, ability;
    PARAMETRIZE { move = MOVE_ICE_BURN; ability = ABILITY_TURBOBLAZE; }
    PARAMETRIZE { move = MOVE_FREEZE_SHOCK; ability = ABILITY_TERAVOLT; }
    PARAMETRIZE { move = MOVE_ICE_BURN; ability = ABILITY_TRINITY_CORE; }  /* PERSONAL_TERRAIN COMPLETE_KYUREM PERSONAL_SUN */
    PARAMETRIZE { move = MOVE_FREEZE_SHOCK; ability = ABILITY_TRINITY_CORE; }  /* PERSONAL_TERRAIN COMPLETE_KYUREM PERSONAL_SUN */
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Item(ITEM_POWER_HERB); Innate(ability); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, move, secondaryEffect: FALSE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, player);
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        HP_BAR(opponent);
        NOT HP_BAR(opponent);
    } THEN {
        EXPECT_EQ(player->item, ITEM_POWER_HERB);
        EXPECT_EQ(player->statStages[move == MOVE_FREEZE_SHOCK ? STAT_ATK : STAT_SPATK], DEFAULT_STAT_STAGE + 1);
    }
}

// Kleen | The faster opponent's Splash separates the two actual turns.
// In classic mode neither the field nor a personal ability skips charging.
SINGLE_BATTLE_TEST("Kleen ice charge toggles both stat boosts and field shortcuts")
{
    u32 move, enabled;
    PARAMETRIZE { move = MOVE_ICE_BURN; enabled = TRUE; }
    PARAMETRIZE { move = MOVE_ICE_BURN; enabled = FALSE; }
    PARAMETRIZE { move = MOVE_FREEZE_SHOCK; enabled = TRUE; }
    PARAMETRIZE { move = MOVE_FREEZE_SHOCK; enabled = FALSE; }
    u32 field = move == MOVE_ICE_BURN ? MOVE_SUNNY_DAY : MOVE_ELECTRIC_TERRAIN;
    GIVEN {
        SetBattleTweak(TWEAK_ICE_CHARGE, enabled);
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); Moves(move); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(200); }
    } WHEN {
        TURN { MOVE(opponent, field); MOVE(player, move); }
        if (!enabled)
            TURN { MOVE(opponent, MOVE_SPLASH); SKIP_TURN(player); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, field, opponent);
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        if (enabled)
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, player);
        else
        {
            NOT HP_BAR(opponent);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SPLASH, opponent);
        }
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        HP_BAR(opponent);
    } THEN {
        EXPECT_EQ(player->statStages[move == MOVE_ICE_BURN ? STAT_SPATK : STAT_ATK], DEFAULT_STAT_STAGE + enabled);
        EXPECT_EQ(player->pp[0], gBattleMoves[move].pp - 1);
        AI_DATA->abilities[0] = ABILITY_SHADOW_TAG;
        AI_DATA->holdEffects[0] = HOLD_EFFECT_NONE;
        AI_DATA->weatherHasEffect = TRUE;
        EXPECT_EQ(IsChargingMove(0, gBattleMoves[move].effect), !enabled);
        SetBattleTweak(TWEAK_ICE_CHARGE, TRUE);
    }
}

SINGLE_BATTLE_TEST("Kleen ice charge off consumes the opponent's Power Herb and keeps the secondary effect")
{
    u32 move;
    PARAMETRIZE { move = MOVE_ICE_BURN; }
    PARAMETRIZE { move = MOVE_FREEZE_SHOCK; }
    GIVEN {
        SetBattleTweak(TWEAK_ICE_CHARGE, FALSE);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Innate(ABILITY_TRINITY_CORE); Item(ITEM_POWER_HERB); }
    } WHEN {
        TURN { MOVE(opponent, move, secondaryEffect: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, opponent);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponent);
        ANIMATION(ANIM_TYPE_MOVE, move, opponent);
        HP_BAR(player);
    } THEN {
        EXPECT_EQ(opponent->item, ITEM_NONE);
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponent->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
        EXPECT(player->status1 & (move == MOVE_ICE_BURN ? STATUS1_BURN : STATUS1_PARALYSIS));
        AI_DATA->holdEffects[1] = HOLD_EFFECT_POWER_HERB;
        EXPECT(!IsChargingMove(1, gBattleMoves[move].effect));
        AI_DATA->holdEffects[1] = HOLD_EFFECT_NONE;
        EXPECT(IsChargingMove(1, gBattleMoves[move].effect));
        SetBattleTweak(TWEAK_ICE_CHARGE, TRUE);
        EXPECT(!IsChargingMove(1, gBattleMoves[move].effect));
    }
}

// Kleen | Compare each prediction to the damage at its actual release
// stage. Evaluating a candidate must never give the user a real stat change.
SINGLE_BATTLE_TEST("Kleen ice charge AI projects the boost once and skips it for Max Moves")
{
    u32 move;
    PARAMETRIZE { move = MOVE_ICE_BURN; }
    PARAMETRIZE { move = MOVE_FREEZE_SHOCK; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Moves(move, MOVE_SPLASH); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SPLASH); }
    } THEN {
        static const struct { u16 ability, innate; s8 before, after; } cases[] = {
            {ABILITY_SHADOW_TAG, ABILITY_NONE, 6, 7},
            {ABILITY_SIMPLE, ABILITY_NONE, 6, 8},
            {ABILITY_SHADOW_TAG, ABILITY_CONTRARY, 6, 5},
            {ABILITY_CONTRARY, ABILITY_SIMPLE, 6, 4},
            {ABILITY_SHADOW_TAG, ABILITY_SIMPLE, 11, 12},
            {ABILITY_CONTRARY, ABILITY_SIMPLE, 1, 0},
            {ABILITY_SHEER_FORCE, ABILITY_NONE, 6, 6},
        };
        u8 effectiveness;
        u32 stat = move == MOVE_ICE_BURN ? STAT_SPATK : STAT_ATK;
        u32 effect = gBattleMoves[move].effect;
        AI_DATA->abilities[0] = player->ability;
        AI_DATA->abilities[1] = ABILITY_SHADOW_TAG;
        EXPECT_EQ(ShouldSetSun(1, ABILITY_SHADOW_TAG, HOLD_EFFECT_NONE), move == MOVE_ICE_BURN);
        opponent->innate = ABILITY_TRINITY_CORE;
        EXPECT(!ShouldSetSun(1, ABILITY_SHADOW_TAG, HOLD_EFFECT_NONE));
        EXPECT(!IsChargingMove(1, effect));

        for (u32 i = 0; i < ARRAY_COUNT(cases); ++i)
        {
            AI_DATA->abilities[1] = opponent->ability = cases[i].ability;
            opponent->innate = cases[i].innate;
            opponent->statStages[stat] = cases[i].before;
            s32 predicted = AI_CalcDamageSaveBattlers(move, 1, 0, &effectiveness, FALSE);
            EXPECT_EQ(opponent->statStages[stat], cases[i].before);
            opponent->statStages[stat] = cases[i].after;
            opponent->status2 |= STATUS2_MULTIPLETURNS;
            EXPECT(!IsChargingMove(1, effect));
            EXPECT_EQ(predicted, AI_CalcDamageSaveBattlers(move, 1, 0, &effectiveness, FALSE));
            opponent->status2 &= ~STATUS2_MULTIPLETURNS;
            SetBattleTweak(TWEAK_ICE_CHARGE, FALSE);
            EXPECT_EQ(predicted, AI_CalcDamageSaveBattlers(move, 1, 0, &effectiveness, FALSE));
            SetBattleTweak(TWEAK_ICE_CHARGE, TRUE);
        }

        AI_DATA->abilities[1] = opponent->ability = ABILITY_SHADOW_TAG;
        AI_DATA->shouldDynamax[1] = TRUE;
        EXPECT(!IsChargingMove(1, effect));
        s32 maxDamage = AI_CalcDamageSaveBattlers(move, 1, 0, &effectiveness, FALSE);
        SetBattleTweak(TWEAK_ICE_CHARGE, FALSE);
        EXPECT(!ShouldSetSun(1, ABILITY_SHADOW_TAG, HOLD_EFFECT_NONE));
        EXPECT_EQ(maxDamage, AI_CalcDamageSaveBattlers(move, 1, 0, &effectiveness, FALSE));
        AI_DATA->shouldDynamax[1] = FALSE;
        gBattleStruct->dynamax.dynamaxed[1] = TRUE;
        EXPECT(!IsChargingMove(1, effect));
        gBattleStruct->dynamax.dynamaxed[1] = FALSE;
        EXPECT(IsChargingMove(1, effect));
        SetBattleTweak(TWEAK_ICE_CHARGE, TRUE);
    }
}

// Kleen | Loading a different party slot must apply the same mask as the
// opening turn. Both saved unlocks have to work again on the next load.
SINGLE_BATTLE_TEST("Kleen no innates masks a switch-in and the opponent without erasing either unlock")
{
    GIVEN {
        SetBattleTweak(TWEAK_NO_INNATES, TRUE);
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET) { Innate(ABILITY_WATER_ABSORB); }
        OPPONENT(SPECIES_WOBBUFFET) { Innate(ABILITY_VOLT_ABSORB); }
    } WHEN {
        TURN { SWITCH(player, 1); MOVE(opponent, MOVE_WATER_GUN); }
        TURN { MOVE(player, MOVE_THUNDER_SHOCK); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_WATER_GUN, opponent);
        HP_BAR(player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_THUNDER_SHOCK, player);
        HP_BAR(opponent);
    } THEN {
        EXPECT_EQ(player->innate, ABILITY_NONE);
        EXPECT_EQ(opponent->innate, ABILITY_NONE);
        EXPECT_EQ(GetMonData(&gPlayerParty[1], MON_DATA_INNATE_ACTIVE, NULL), TRUE);
        EXPECT_EQ(GetMonData(&gEnemyParty[0], MON_DATA_INNATE_ACTIVE, NULL), TRUE);
        SetBattleTweak(TWEAK_NO_INNATES, FALSE);
        EXPECT_EQ(GetMonData(&gPlayerParty[1], MON_DATA_ABILITY_2, NULL), ABILITY_WATER_ABSORB);
        EXPECT_EQ(GetMonData(&gEnemyParty[0], MON_DATA_ABILITY_2, NULL), ABILITY_VOLT_ABSORB);
    }
}

DOUBLE_BATTLE_TEST("Kleen no innates suppresses both teams' secondary abilities and keeps primary abilities")
{
    GIVEN {
        SetBattleTweak(TWEAK_NO_INNATES, TRUE);
        PLAYER(SPECIES_WOBBUFFET) { Innate(ABILITY_MOLD_BREAKER); }
        PLAYER(SPECIES_WOBBUFFET) { Innate(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WOBBUFFET) { Innate(ABILITY_WATER_ABSORB); }
        OPPONENT(SPECIES_VAPOREON) { MaxHP(320); HP(100); Ability(ABILITY_WATER_ABSORB); Innate(ABILITY_STORM_DRAIN); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SURF); }
    } SCENE {
        ABILITY_POPUP(opponentRight, ABILITY_WATER_ABSORB);
        HP_BAR(opponentRight, damage: -80);
    } THEN {
        EXPECT_EQ(opponentRight->hp, 180);
        EXPECT_LT(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_LT(playerRight->hp, playerRight->maxHP);
        EXPECT_EQ(opponentRight->ability, ABILITY_WATER_ABSORB);
        EXPECT_EQ(opponentRight->innate, ABILITY_NONE);
        SetBattleTweak(TWEAK_NO_INNATES, FALSE);
    }
}
