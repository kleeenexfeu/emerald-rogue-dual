#include "global.h"
#include "test/battle.h"
#include "kleen_spread.h"

// Kleen | Both moves are naturally foe-only. The runner also exercises a
// hypothetical all-adjacent version so the partner can be the sole hit.
// Only Make It Rain pays out, once per actual hit even with one coin text.
#define LEFT_FOE gBitTable[B_POSITION_OPPONENT_LEFT]
#define RIGHT_FOE gBitTable[B_POSITION_OPPONENT_RIGHT]
#define PARTNER gBitTable[B_POSITION_PLAYER_RIGHT]

static void CheckSelfImpact(u32 move, u32 mask)
{
    u32 i, hits = 0;
    for (i = 1; i < MAX_BATTLERS_COUNT; i++)
    {
        bool32 hit = (mask & gBitTable[i]) != 0;
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[i], hit ? mask : 0);
        hits += hit;
    }
    EXPECT_EQ(gPaydayMoney, move == MOVE_MAKE_IT_RAIN ? hits * 5 * gBattleMons[B_POSITION_PLAYER_LEFT].level : 0);
}

static void CheckSelfStages(u32 move, s32 change)
{
    struct BattlePokemon *user = &gBattleMons[B_POSITION_PLAYER_LEFT];
    EXPECT_EQ(user->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + (move == MOVE_MAKE_IT_RAIN ? change : 0));
    EXPECT_EQ(user->statStages[STAT_DEF], DEFAULT_STAT_STAGE + (move == MOVE_CLANGING_SCALES ? change : 0));
    EXPECT_EQ(user->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
    EXPECT_EQ(user->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE);
    EXPECT_EQ(user->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
}

// 16 cases. Compare all four Protect patterns. A blocked last target must
// not cancel a successful earlier hit. Two guards stop the cost completely
// unless the ally took damage. Own drops cannot trigger either retaliation.
DOUBLE_BATTLE_TEST("Kleen spread variety self Protect changes the payees but the user drops once per successful move")
{
    u32 a, b, c, move = MOVE_NONE, guards = 0;
    bool32 ally = FALSE;
    for (a = 0; a < 2; a++)
        for (b = 0; b < 2; b++)
            for (c = 0; c < 4; c++)
                PARAMETRIZE { move = a ? MOVE_MAKE_IT_RAIN : MOVE_CLANGING_SCALES; ally = b; guards = c; }
    u32 mask = ((guards & 1) ? 0 : LEFT_FOE) | ((guards & 2) ? 0 : RIGHT_FOE) | (ally ? PARTNER : 0);
    GIVEN {
        gTestSpreadMove = move;
        gTestSpreadFoesOnly = !ally;
        PLAYER(SPECIES_WOBBUFFET) {
            SpAttack(50); MaxHP(320); HP(320); Item(ITEM_LIFE_ORB);
            Ability(ABILITY_DEFIANT); Innate(ABILITY_COMPETITIVE);
        }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_ABRA);
        OPPONENT(SPECIES_KADABRA);
    } WHEN {
        TURN {
            if (guards & 1) MOVE(opponentLeft, MOVE_PROTECT);
            if (guards & 2) MOVE(opponentRight, MOVE_PROTECT);
            MOVE(playerLeft, move);
        }
    } SCENE {
        if (mask & LEFT_FOE) HP_BAR(opponentLeft);
        if (mask & PARTNER) HP_BAR(playerRight);
        if (mask & RIGHT_FOE) HP_BAR(opponentRight);
        if (mask && move == MOVE_MAKE_IT_RAIN)
            MESSAGE("Coins scattered everywhere!");
        if (mask) NOT MESSAGE("Coins scattered everywhere!");
        if (mask) {
            HP_BAR(playerLeft, damage: 32);
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, playerLeft);
            if (move == MOVE_MAKE_IT_RAIN)
                MESSAGE("Wobbuffet's Sp. Atk fell!");
            else
                MESSAGE("Wobbuffet's Defense fell!");
        }
        NONE_OF {
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, playerLeft);
            ABILITY_POPUP(playerLeft, ABILITY_DEFIANT);
            ABILITY_POPUP(playerLeft, ABILITY_COMPETITIVE);
            MESSAGE("Coins scattered everywhere!");
        }
    } THEN {
        CheckSelfImpact(move, mask);
        CheckSelfStages(move, mask ? -1 : 0);
        EXPECT_EQ(gBattleTestRunnerState->data.firstStatMask, mask ? gBitTable[B_POSITION_PLAYER_LEFT] : 0);
        EXPECT_EQ(playerLeft->hp, mask ? 288 : 320);
        EXPECT_EQ(playerLeft->item, ITEM_LIFE_ORB);
        EXPECT_EQ(opponentLeft->hp == opponentLeft->maxHP, !!(guards & 1));
        EXPECT_EQ(opponentRight->hp == opponentRight->maxHP, !!(guards & 2));
        EXPECT_EQ(playerRight->hp < playerRight->maxHP, ally);
    }
}

// 24 cases. Knock out just the first, just the last or both opponents.
// Simple and Contrary are independent. Compare the actual stage count even
// after replacements, especially when both targets have already fainted.
// Shell Bell credits only lost HP, including 7 and 9 HP overkills.
DOUBLE_BATTLE_TEST("Kleen spread variety self Simple and Contrary apply exactly once after one or two knockouts")
{
    u32 a, b, c, move = MOVE_NONE, kos = 0, traits = 0;
    s16 left, right;
    for (a = 0; a < 2; a++)
        for (b = 1; b <= 3; b++)
            for (c = 0; c < 4; c++)
                PARAMETRIZE { move = a ? MOVE_MAKE_IT_RAIN : MOVE_CLANGING_SCALES; kos = b; traits = c; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            MaxHP(320); HP(100); SpAttack(100); Item(ITEM_SHELL_BELL);
            if (traits & 1) Ability(ABILITY_SIMPLE);
            if (traits & 2) Innate(ABILITY_CONTRARY);
        }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_ABRA) { MaxHP(360); HP(kos & 1 ? 7 : 360); SpDefense(100); }
        OPPONENT(SPECIES_KADABRA) { MaxHP(360); HP(kos & 2 ? 9 : 360); SpDefense(100); }
        OPPONENT(SPECIES_GRUMPIG);
        OPPONENT(SPECIES_SLOWPOKE);
    } WHEN {
        TURN {
            MOVE(playerLeft, move);
            if (kos & 1) SEND_OUT(opponentLeft, 2);
            if (kos & 2) SEND_OUT(opponentRight, 3);
        }
    } SCENE {
        HP_BAR(opponentLeft, captureDamage: &left);
        HP_BAR(opponentRight, captureDamage: &right);
        if (move == MOVE_MAKE_IT_RAIN)
            MESSAGE("Coins scattered everywhere!");
        NOT MESSAGE("Coins scattered everywhere!");
        if (kos == 3)
            MESSAGE("Abra and Kadabra fainted!");
        HP_BAR(playerLeft);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, playerLeft);
        NOT ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, playerLeft);
    } THEN {
        CheckSelfImpact(move, LEFT_FOE | RIGHT_FOE);
        CheckSelfStages(move, (traits & 1 ? 2 : 1) * (traits & 2 ? 1 : -1));
        EXPECT_EQ(playerLeft->hp, 100 + (left + right) / 8);
        EXPECT_EQ(playerLeft->item, ITEM_SHELL_BELL);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
        if (kos & 1) {
            EXPECT_EQ(left, 7);
            EXPECT_EQ(opponentLeft->species, SPECIES_GRUMPIG);
        } else {
            EXPECT_EQ(opponentLeft->hp, 360 - left);
        }
        if (kos & 2) {
            EXPECT_EQ(right, 9);
            EXPECT_EQ(opponentRight->species, SPECIES_SLOWPOKE);
        } else {
            EXPECT_EQ(opponentRight->hp, 360 - right);
        }
    }
}

// 20 cases. Allocate a different berry and a different second trait to
// each recipient. The user can lose HP to Rowap and recover a stat with
// White Herb. Magic Guard prevents Rowap without suppressing the stat cost.
// With Contrary the cost becomes a boost, so the Herb must stay in place.
DOUBLE_BATTLE_TEST("Kleen spread variety self Ripen Rowap Maranga and ally Sitrus do not duplicate White Herb")
{
    enum { NORMAL, SIMPLE, CONTRARY, BOTH, MAGIC_GUARD };
    u32 a, b, c, move = MOVE_NONE, mode = 0;
    bool32 ally = FALSE;
    s16 left, right, partner;
    for (a = 0; a < 2; a++)
        for (b = 0; b < 2; b++)
            for (c = NORMAL; c <= MAGIC_GUARD; c++)
                PARAMETRIZE { move = a ? MOVE_MAKE_IT_RAIN : MOVE_CLANGING_SCALES; ally = b; mode = c; }
    bool32 reversed = mode == CONTRARY || mode == BOTH;
    GIVEN {
        gTestSpreadMove = move;
        gTestSpreadFoesOnly = !ally;
        PLAYER(SPECIES_WOBBUFFET) {
            MaxHP(320); HP(320); SpAttack(70); Item(ITEM_WHITE_HERB);
            if (mode == SIMPLE || mode == BOTH) Innate(ABILITY_SIMPLE);
            if (reversed) Ability(ABILITY_CONTRARY);
            if (mode == MAGIC_GUARD) Innate(ABILITY_MAGIC_GUARD);
        }
        PLAYER(SPECIES_WYNAUT) {
            MaxHP(320); HP(161); SpDefense(100); Item(ITEM_SITRUS_BERRY);
            Ability(ABILITY_STAMINA); Innate(ABILITY_BERSERK);
        }
        OPPONENT(SPECIES_ABRA) {
            MaxHP(320); HP(320); SpDefense(100); Item(ITEM_ROWAP_BERRY);
            Ability(ABILITY_RIPEN); Innate(ABILITY_STAMINA);
        }
        OPPONENT(SPECIES_KADABRA) {
            MaxHP(320); HP(320); SpDefense(100); Item(ITEM_MARANGA_BERRY);
            Ability(ABILITY_STAMINA); Innate(ABILITY_RIPEN);
        }
    } WHEN {
        TURN { MOVE(playerLeft, move); }
    } SCENE {
        HP_BAR(opponentLeft, captureDamage: &left);
        if (ally) HP_BAR(playerRight, captureDamage: &partner);
        HP_BAR(opponentRight, captureDamage: &right);
        if (move == MOVE_MAKE_IT_RAIN)
            MESSAGE("Coins scattered everywhere!");
        NOT MESSAGE("Coins scattered everywhere!");
        if (mode != MAGIC_GUARD)
            HP_BAR(playerLeft, damage: 80);
        if (!reversed)
            MESSAGE("Wobbuffet's White Herb restored its status!");
        NOT MESSAGE("Wobbuffet's White Herb restored its status!");
    } THEN {
        CheckSelfImpact(move, LEFT_FOE | RIGHT_FOE | (ally ? PARTNER : 0));
        CheckSelfStages(move, reversed ? (mode == BOTH ? 2 : 1) : 0);
        EXPECT_EQ(playerLeft->item, reversed ? ITEM_WHITE_HERB : ITEM_NONE);
        EXPECT_EQ(playerLeft->hp, mode == MAGIC_GUARD ? 320 : 240);
        EXPECT_EQ(playerRight->hp, ally ? 161 - partner + 80 : 161);
        EXPECT_EQ(playerRight->item, ally ? ITEM_NONE : ITEM_SITRUS_BERRY);
        EXPECT_EQ(playerRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + ally);
        EXPECT_EQ(playerRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + ally);
        EXPECT_EQ(opponentLeft->hp, 320 - left);
        EXPECT_EQ(opponentLeft->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponentLeft->item, mode == MAGIC_GUARD ? ITEM_ROWAP_BERRY : ITEM_NONE);
        EXPECT_EQ(opponentRight->hp, 320 - right);
        EXPECT_EQ(opponentRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponentRight->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponentRight->item, ITEM_NONE);
    }
}
