#include "global.h"
#include "test/battle.h"
#include "kleen_spread.h"

// Kleen | Pair contact and ranged moves for each ailment. Discharge and
// Lava Plume use normal targeting. The test hook only widens the other six.
static const struct
{
    u16 move, berry, immunity;
    u32 status;
} sSpreadAilments[] =
{
    { MOVE_NUZZLE,      ITEM_CHERI_BERRY,  ABILITY_LIMBER,      STATUS1_PARALYSIS },
    { MOVE_DISCHARGE,   ITEM_CHERI_BERRY,  ABILITY_LIMBER,      STATUS1_PARALYSIS },
    { MOVE_POISON_JAB,  ITEM_PECHA_BERRY,  ABILITY_IMMUNITY,    STATUS1_POISON },
    { MOVE_SLUDGE_BOMB, ITEM_PECHA_BERRY,  ABILITY_IMMUNITY,    STATUS1_POISON },
    { MOVE_FIRE_PUNCH,  ITEM_RAWST_BERRY,  ABILITY_WATER_VEIL,  STATUS1_BURN },
    { MOVE_LAVA_PLUME,  ITEM_RAWST_BERRY,  ABILITY_WATER_VEIL,  STATUS1_BURN },
    { MOVE_ICE_PUNCH,   ITEM_ASPEAR_BERRY, ABILITY_MAGMA_ARMOR, STATUS1_FREEZE },
    { MOVE_ICE_BEAM,    ITEM_ASPEAR_BERRY, ABILITY_MAGMA_ARMOR, STATUS1_FREEZE },
};

DOUBLE_BATTLE_TEST("Kleen spread variety effects check berry cures, immunities and contact per recipient")
{
    enum { IMMUNE, CLOAK, UNNERVE, SHEER_FORCE, TWO_CURES };
    u32 a, b, mode = 0, move = MOVE_NONE, berry = 0, immunity = 0, status = 0;
    s16 left, ally, right;
    for (a = 0; a < ARRAY_COUNT(sSpreadAilments); ++a)
        for (b = IMMUNE; b <= TWO_CURES; ++b)
            PARAMETRIZE {
                mode = b;
                move = sSpreadAilments[a].move;
                berry = sSpreadAilments[a].berry;
                immunity = sSpreadAilments[a].immunity;
                status = sSpreadAilments[a].status;
            }

    GIVEN {
        if (gBattleMoves[move].target == MOVE_TARGET_SELECTED)
            gTestSpreadMove = move;
        // Move last so a freshly frozen target has no thaw roll this turn.
        PLAYER(SPECIES_WOBBUFFET) {
            Speed(5); MaxHP(240); HP(240); Attack(60); SpAttack(60);
            if (mode == SHEER_FORCE) Innate(ABILITY_SHEER_FORCE);
            if (mode == UNNERVE) Ability(ABILITY_UNNERVE);
            if (mode == TWO_CURES) Item(ITEM_PROTECTIVE_PADS);
        }
        PLAYER(SPECIES_WYNAUT) {
            Speed(35); Ability(ABILITY_STAMINA);
            if (mode == IMMUNE) Innate(immunity);
            if (mode == UNNERVE) Innate(ABILITY_SHIELD_DUST);
            if (mode == CLOAK) Item(ITEM_COVERT_CLOAK);
            if (mode == TWO_CURES) Item(ITEM_LUM_BERRY);
        }
        OPPONENT(SPECIES_WOBBUFFET) {
            Speed(45); MaxHP(320); HP(320);
            Ability(ABILITY_IRON_BARBS); Innate(ABILITY_STAMINA);
            Item(mode == CLOAK ? ITEM_LUM_BERRY : berry);
        }
        OPPONENT(SPECIES_WYNAUT) {
            Speed(25); Ability(ABILITY_MAGIC_GUARD); Innate(ABILITY_ROUGH_SKIN);
            Item(ITEM_ROCKY_HELMET);
        }
    } WHEN {
        TURN {
            if (gBattleMoves[move].target == MOVE_TARGET_SELECTED)
                MOVE(playerLeft, move, target: opponentLeft, secondaryEffect: TRUE);
            else
                MOVE(playerLeft, move, secondaryEffect: TRUE);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, playerLeft);
        HP_BAR(opponentLeft, captureDamage: &left);
        HP_BAR(playerRight, captureDamage: &ally);
        HP_BAR(opponentRight, captureDamage: &right);
        if (mode != SHEER_FORCE) {
            STATUS_ICON(opponentLeft, status);
            if (mode == TWO_CURES) STATUS_ICON(playerRight, status);
            STATUS_ICON(opponentRight, status);
        }
    } THEN {
        const u32 contact = gBattleMoves[move].makesContact && mode != TWO_CURES;
        const u32 residual = mode != UNNERVE ? 0
            : status == STATUS1_POISON ? 40 : status == STATUS1_BURN ? 20 : 0;
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[1], 14);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[2], 14);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[3], 14);
        EXPECT_EQ(playerLeft->hp, 240 - contact * (30 + 30 + 40));
        EXPECT_EQ(playerLeft->status1, STATUS1_NONE);
        EXPECT_EQ(opponentLeft->hp, 320 - left - residual);
        EXPECT_EQ(opponentLeft->item, mode == SHEER_FORCE || mode == UNNERVE ? berry : ITEM_NONE);
        EXPECT_EQ(opponentLeft->status1, mode == UNNERVE ? status : STATUS1_NONE);
        EXPECT_EQ(opponentLeft->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP - ally);
        EXPECT_EQ(playerRight->item, mode == CLOAK ? ITEM_COVERT_CLOAK : ITEM_NONE);
        EXPECT_EQ(playerRight->status1, STATUS1_NONE);
        EXPECT_EQ(playerRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponentRight->hp, opponentRight->maxHP - right);
        EXPECT_EQ(opponentRight->item, ITEM_ROCKY_HELMET);
        EXPECT_EQ(opponentRight->status1, mode == SHEER_FORCE ? STATUS1_NONE : status);
    }
}

// Swords Dance leaves a visible record of who could act after the hit.
// Rock Slide retains its real foes-only pattern, even when both foes flinch.
DOUBLE_BATTLE_TEST("Kleen spread variety effects flinch checks each target's protection and turn order")
{
    static const u16 moves[] = { MOVE_ROCK_SLIDE, MOVE_HEADBUTT, MOVE_IRON_HEAD, MOVE_AIR_SLASH };
    enum { BOTH_FLINCH, INNER_FOCUS, EARLY_ACTION, SHEER_FORCE, NO_PROC };
    u32 a, b, mode = 0, move = MOVE_NONE;
    for (a = 0; a < ARRAY_COUNT(moves); ++a)
        for (b = BOTH_FLINCH; b <= NO_PROC; ++b)
            PARAMETRIZE { move = moves[a]; mode = b; }
    GIVEN {
        if (move != MOVE_ROCK_SLIDE) gTestSpreadMove = move;
        PLAYER(SPECIES_WOBBUFFET) {
            Speed(100); Attack(60); SpAttack(60); MaxHP(240); HP(240);
            if (mode == SHEER_FORCE) Ability(ABILITY_SHEER_FORCE);
        }
        PLAYER(SPECIES_WYNAUT) { Speed(45); Item(ITEM_COVERT_CLOAK); }
        OPPONENT(SPECIES_WOBBUFFET) {
            Speed(30); Ability(ABILITY_STAMINA); Item(ITEM_ROCKY_HELMET);
            if (mode == INNER_FOCUS) Innate(ABILITY_INNER_FOCUS);
        }
        OPPONENT(SPECIES_WYNAUT) {
            Speed(mode == EARLY_ACTION ? 150 : 20); Innate(ABILITY_ROUGH_SKIN);
            if (mode == INNER_FOCUS) Ability(ABILITY_SHIELD_DUST);
        }
    } WHEN {
        TURN {
            if (move == MOVE_ROCK_SLIDE)
                MOVE(playerLeft, move, secondaryEffect: mode != NO_PROC);
            else
                MOVE(playerLeft, move, target: opponentLeft, secondaryEffect: mode != NO_PROC);
            MOVE(playerRight, MOVE_SWORDS_DANCE);
            MOVE(opponentLeft, MOVE_SWORDS_DANCE);
            MOVE(opponentRight, MOVE_SWORDS_DANCE);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, playerLeft);
        HP_BAR(opponentLeft);
        if (move != MOVE_ROCK_SLIDE) HP_BAR(playerRight);
        HP_BAR(opponentRight);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SWORDS_DANCE, playerRight);
        if (mode == BOTH_FLINCH || mode == EARLY_ACTION) MESSAGE("Foe Wobbuffet flinched!");
        if (mode == BOTH_FLINCH) MESSAGE("Foe Wynaut flinched!");
    } THEN {
        const u32 mask = move == MOVE_ROCK_SLIDE ? 10 : 14;
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[1], mask);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[2], mask == 10 ? 0 : mask);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[3], mask);
        EXPECT_EQ(playerLeft->hp, gBattleMoves[move].makesContact ? 170 : 240);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->item, ITEM_COVERT_CLOAK);
        EXPECT_EQ(opponentLeft->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE
            + (mode == BOTH_FLINCH || mode == EARLY_ACTION ? 0 : 2));
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE
            + (mode == BOTH_FLINCH ? 0 : 2));
    }
}
