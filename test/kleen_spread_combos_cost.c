#include "global.h"
#include "test/battle.h"
#include "kleen_spread.h"

// Kleen | Add *one* new cost to each move. Keep its original type,
// contact, secondary, blockers and damage formula. Crossing the same
// attack with both target rules catches an ally silently joining (or
// leaving) an HP update, a drop, an ailment or the recoil calculation.
static const struct
{
    u16 move;
    u8 stat, stages;
    u32 status;
    bool8 contact, drain;
} sCostMoves[] =
{
    { MOVE_BRUTAL_SWING,   0,          0, 0,                 TRUE,  FALSE },
    { MOVE_BREAKING_SWIPE, STAT_ATK,   1, 0,                 TRUE,  FALSE },
    { MOVE_BULLDOZE,       STAT_SPEED, 1, 0,                 FALSE, FALSE },
    { MOVE_ACID_SPRAY,     STAT_SPDEF, 2, 0,                 FALSE, FALSE },
    { MOVE_SNARL,          STAT_SPATK, 1, 0,                 FALSE, FALSE },
    { MOVE_GIGA_DRAIN,     0,          0, 0,                 FALSE, TRUE  },
    { MOVE_DRAIN_PUNCH,    0,          0, 0,                 TRUE,  TRUE  },
    { MOVE_NUZZLE,         0,          0, STATUS1_PARALYSIS, TRUE,  FALSE },
    { MOVE_SCALD,          0,          0, STATUS1_BURN,      FALSE, FALSE },
    { MOVE_POISON_JAB,     0,          0, STATUS1_POISON,    TRUE,  FALSE },
};

DOUBLE_BATTLE_TEST("Kleen spread variety cost crosses two targeting rules with independent recoil and move families")
{
    enum { HALF, ORB, ROCK, MAGIC, LONG, PADS };
    static const u8 divisors[] = {2, 3, 4, 2, 3, 4};
    u32 a, b, c, mode = 0, index = 0;
    bool32 foes = FALSE;
    s16 left, right, partner, paid;
    for (a = 0; a < ARRAY_COUNT(sCostMoves); ++a)
        for (b = HALF; b <= PADS; ++b)
            for (c = 0; c <= 1; ++c)
                PARAMETRIZE { index = a; mode = b; foes = c; }

    u32 move = sCostMoves[index].move;
    u32 stat = sCostMoves[index].stat;
    u32 status = sCostMoves[index].status;
    u32 stages = sCostMoves[index].stages;
    bool32 touches = sCostMoves[index].contact && mode != LONG && mode != PADS;
    bool32 recoil = mode != MAGIC && mode != ROCK;
    u32 mask = foes ? 10 : 14;
    GIVEN {
        gTestSpreadMove = move;
        gTestSpreadFoesOnly = foes;
        gTestSpreadRecoilDivisor = divisors[mode];
        // The narrow damage range avoids the HP ceiling on drain, the
        // minimum recoil floor and any knockouts that would mask a cost.
        PLAYER(SPECIES_WOBBUFFET) {
            Speed(180); MaxHP(600); HP(350); Attack(80); SpAttack(80);
            if (mode == ORB || mode == MAGIC) Item(ITEM_LIFE_ORB);
            if (mode == MAGIC) Innate(ABILITY_MAGIC_GUARD);
            if (mode == ROCK) Ability(ABILITY_ROCK_HEAD);
            if (mode == LONG) { Innate(ABILITY_LONG_REACH); Item(ITEM_SHELL_BELL); }
            if (mode == PADS) Item(ITEM_PROTECTIVE_PADS);
        }
        PLAYER(SPECIES_TAUROS) {
            Speed(40); MaxHP(400); HP(400); Defense(160); SpDefense(160);
            Ability(ABILITY_INNER_FOCUS);
        }
        OPPONENT(SPECIES_SNORLAX) {
            Speed(80); MaxHP(400); HP(400); Defense(160); SpDefense(160);
            Ability(ABILITY_ROUGH_SKIN); Item(ITEM_ROCKY_HELMET);
        }
        OPPONENT(SPECIES_MILTANK) {
            Speed(60); MaxHP(400); HP(400); Defense(160); SpDefense(160);
            Ability(ABILITY_STAMINA); Item(ITEM_COVERT_CLOAK);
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
        if (!foes) HP_BAR(playerRight, captureDamage: &partner);
        HP_BAR(opponentRight, captureDamage: &right);
        if (sCostMoves[index].drain) {
            if (!foes) HP_BAR(playerLeft);
            HP_BAR(playerLeft);
            HP_BAR(playerLeft);
        }
        if (touches && mode != MAGIC) {
            HP_BAR(playerLeft, damage: 75);
            HP_BAR(playerLeft, damage: 100);
        }
        if (recoil) {
            HP_BAR(playerLeft, captureDamage: &paid);
            MESSAGE("Wobbuffet is hit with recoil!");
        }
        NOT MESSAGE("Wobbuffet is hit with recoil!");
    } THEN {
        s32 ally = foes ? 0 : partner;
        s32 total = left + ally + right;
        s32 hp = 350;
        if (sCostMoves[index].drain)
            hp += (left + 1) / 2 + (ally + 1) / 2 + (right + 1) / 2;
        if (touches && mode != MAGIC) hp -= 175;
        if (recoil) {
            EXPECT_EQ(paid, total / divisors[mode]);
            hp -= paid;
        }
        if (mode == ORB) hp -= 60;
        if (mode == LONG) hp += max(1, total / 8);
        EXPECT_EQ(playerLeft->hp, hp);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[1], mask);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[2], foes ? 0 : mask);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[3], mask);
        EXPECT_EQ(opponentLeft->status1, status);
        EXPECT_EQ(playerRight->status1, foes ? STATUS1_NONE : status);
        EXPECT_EQ(opponentRight->status1, STATUS1_NONE);
        EXPECT_EQ(opponentRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        // Only direct HP loss feeds recoil. End-turn damage stays on
        // the intended recipients, including the ally only when selected.
        u32 residual = status == STATUS1_BURN ? 25 : status == STATUS1_POISON ? 50 : 0;
        EXPECT_EQ(opponentLeft->hp, 400 - left - residual);
        EXPECT_EQ(playerRight->hp, 400 - ally - (foes ? 0 : residual));
        EXPECT_EQ(opponentRight->hp, 400 - right);
        if (stat) {
            EXPECT_EQ(opponentLeft->statStages[stat], DEFAULT_STAT_STAGE - stages);
            EXPECT_EQ(playerRight->statStages[stat], DEFAULT_STAT_STAGE - (foes ? 0 : stages));
            EXPECT_EQ(opponentRight->statStages[stat], DEFAULT_STAT_STAGE);
            EXPECT_EQ(gBattleTestRunnerState->data.firstStatMask, mask & ~8);
        }
    }
}
