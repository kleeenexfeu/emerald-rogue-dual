#include "global.h"
#include "test/battle.h"
#include "kleen_spread.h"

// Kleen | These five moves naturally hit both foes. Use two different damage
// categories, sound and contact, and three distinct stats. None of the
// species in these fixtures is immune to a listed move.
static const struct
{
    u16 move;
    u8 stat;
} sDropMoves[] =
{
    { MOVE_SNARL,          STAT_SPATK },
    { MOVE_BREAKING_SWIPE, STAT_ATK   },
    { MOVE_ICY_WIND,       STAT_SPEED },
    { MOVE_ELECTROWEB,     STAT_SPEED },
    { MOVE_STRUGGLE_BUG,   STAT_SPATK },
};

#define FOES (gBitTable[B_POSITION_OPPONENT_LEFT] | gBitTable[B_POSITION_OPPONENT_RIGHT])
#define ALLY gBitTable[B_POSITION_PLAYER_RIGHT]

// A final stat value cannot prove that the recipients animated together.
// Check the pending HP commands and the tagged stat animation independently.
// A shield may stop just the stat change while both HP bars still move.
static void CheckDropControllers(u32 bars, u32 stats)
{
    u32 battler;
    EXPECT_EQ(gBattleTestRunnerState->data.firstStatMask, stats);
    for (battler = 0; battler < MAX_BATTLERS_COUNT; battler++)
    {
        if (bars & gBitTable[battler])
        {
            EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[battler], bars);
            EXPECT_LT(gBattleMons[battler].hp, gBattleMons[battler].maxHP);
            EXPECT_GT(gBattleMons[battler].hp, 0);
        }
        else
        {
            EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[battler], 0);
            EXPECT_EQ(gBattleMons[battler].hp, gBattleMons[battler].maxHP);
        }
    }
}

static void CheckDropStages(struct BattlePokemon *mon, s32 attack, s32 special, s32 speed)
{
    EXPECT_EQ(mon->statStages[STAT_ATK], DEFAULT_STAT_STAGE + attack);
    EXPECT_EQ(mon->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + special);
    EXPECT_EQ(mon->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + speed);
    EXPECT_EQ(mon->statStages[STAT_DEF], DEFAULT_STAT_STAGE);
    EXPECT_EQ(mon->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE);
}

// 20 cases. Simple doubles both the initiating drop and the response. A
// holder that already climbed above neutral must keep its White Herb. The
// other holder may still need one, even though its own ability also fired.
DOUBLE_BATTLE_TEST("Kleen spread variety stats Simple doubles the drop and response before each White Herb check")
{
    u32 a, b, move = MOVE_NONE, stat = 0, herbs = 0;
    for (a = 0; a < ARRAY_COUNT(sDropMoves); a++)
        for (b = 0; b < 4; b++)
            PARAMETRIZE { move = sDropMoves[a].move; stat = sDropMoves[a].stat; herbs = b; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Attack(50); SpAttack(50); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) {
            Ability(ABILITY_DEFIANT); Innate(ABILITY_SIMPLE);
            if (herbs & 1) Item(ITEM_WHITE_HERB);
        }
        OPPONENT(SPECIES_WYNAUT) {
            Ability(ABILITY_SIMPLE); Innate(ABILITY_COMPETITIVE);
            if (herbs & 2) Item(ITEM_WHITE_HERB);
        }
    } WHEN {
        TURN { MOVE(playerLeft, move); }
    } SCENE {
        HP_BAR(opponentLeft);
        HP_BAR(opponentRight);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, opponentLeft);
        if (stat == STAT_ATK)
            MESSAGE("Wobbuffet and Wynaut's Attack harshly fell!");
        else if (stat == STAT_SPATK)
            MESSAGE("Wobbuffet and Wynaut's Sp. Atk harshly fell!");
        else
            MESSAGE("Wobbuffet and Wynaut's Speed harshly fell!");
        ABILITY_POPUP(opponentLeft, ABILITY_DEFIANT);
        ABILITY_POPUP(opponentRight, ABILITY_COMPETITIVE);
        if ((herbs & 1) && stat != STAT_ATK)
            MESSAGE("Foe Wobbuffet's White Herb restored its status!");
        if ((herbs & 2) && stat != STAT_SPATK)
            MESSAGE("Foe Wynaut's White Herb restored its status!");
    } THEN {
        CheckDropControllers(FOES, FOES);
        CheckDropStages(opponentLeft, stat == STAT_ATK ? 2 : 4,
            stat == STAT_SPATK && !(herbs & 1) ? -2 : 0,
            stat == STAT_SPEED && !(herbs & 1) ? -2 : 0);
        CheckDropStages(opponentRight, stat == STAT_ATK && !(herbs & 2) ? -2 : 0,
            stat == STAT_SPATK ? 2 : 4, stat == STAT_SPEED && !(herbs & 2) ? -2 : 0);
        EXPECT_EQ(opponentLeft->item, (herbs & 1) && stat == STAT_ATK ? ITEM_WHITE_HERB : ITEM_NONE);
        EXPECT_EQ(opponentRight->item, (herbs & 2) && stat == STAT_SPATK ? ITEM_WHITE_HERB : ITEM_NONE);
        CheckDropStages(playerLeft, 0, 0, 0);
        CheckDropStages(playerRight, 0, 0, 0);
    }
}

// 30 cases. Protect excludes the entire hit. Clear Body, Shield Dust and
// the two held protections allow damage but stop the drop. Contrary creates
// a positive animation before the other target's negative one. None should
// trigger Defiant on the left. The right still receives both reactions, plus
// Weakness Policy on the two super-effective attacks against Psychic.
DOUBLE_BATTLE_TEST("Kleen spread variety stats independent protection and Contrary leave both reactions and Policy intact")
{
    enum { PROTECT, BODY, DUST, AMULET, CLOAK, REVERSE };
    u32 a, b, move = MOVE_NONE, stat = 0, guard = 0;
    for (a = 0; a < ARRAY_COUNT(sDropMoves); a++)
        for (b = PROTECT; b <= REVERSE; b++)
            PARAMETRIZE { move = sDropMoves[a].move; stat = sDropMoves[a].stat; guard = b; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT) { Attack(50); SpAttack(50); }
        OPPONENT(SPECIES_WOBBUFFET) {
            Ability(ABILITY_DEFIANT);
            if (guard == BODY) Innate(ABILITY_CLEAR_BODY);
            if (guard == DUST) Innate(ABILITY_SHIELD_DUST);
            if (guard == REVERSE) Innate(ABILITY_CONTRARY);
            if (guard == AMULET) Item(ITEM_CLEAR_AMULET);
            else if (guard == CLOAK) Item(ITEM_COVERT_CLOAK);
            else Item(ITEM_WHITE_HERB);
        }
        OPPONENT(SPECIES_WYNAUT) {
            Ability(ABILITY_COMPETITIVE); Innate(ABILITY_DEFIANT); Item(ITEM_WEAKNESS_POLICY);
        }
    } WHEN {
        TURN {
            if (guard == PROTECT) MOVE(opponentLeft, MOVE_PROTECT);
            MOVE(playerRight, move);
        }
    } SCENE {
        if (guard != PROTECT) HP_BAR(opponentLeft);
        HP_BAR(opponentRight);
        NOT ABILITY_POPUP(opponentLeft, ABILITY_DEFIANT);
        ABILITY_POPUP(opponentRight, ABILITY_DEFIANT);
        ABILITY_POPUP(opponentRight, ABILITY_COMPETITIVE);
        if (move == MOVE_SNARL || move == MOVE_STRUGGLE_BUG)
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponentRight);
    } THEN {
        s32 policy = move == MOVE_SNARL || move == MOVE_STRUGGLE_BUG ? 2 : 0;
        CheckDropControllers(guard == PROTECT ? gBitTable[B_POSITION_OPPONENT_RIGHT] : FOES,
            gBitTable[guard == REVERSE ? B_POSITION_OPPONENT_LEFT : B_POSITION_OPPONENT_RIGHT]);
        CheckDropStages(opponentLeft, guard == REVERSE && stat == STAT_ATK,
            guard == REVERSE && stat == STAT_SPATK, guard == REVERSE && stat == STAT_SPEED);
        CheckDropStages(opponentRight, 2 + policy - (stat == STAT_ATK),
            2 + policy - (stat == STAT_SPATK), stat == STAT_SPEED ? -1 : 0);
        EXPECT_EQ(opponentLeft->item, guard == AMULET ? ITEM_CLEAR_AMULET
            : guard == CLOAK ? ITEM_COVERT_CLOAK : ITEM_WHITE_HERB);
        EXPECT_EQ(opponentRight->item, policy ? ITEM_NONE : ITEM_WEAKNESS_POLICY);
        CheckDropStages(playerLeft, 0, 0, 0);
        CheckDropStages(playerRight, 0, 0, 0);
    }
}

// 12 cases. Bulldoze is naturally spread. The test runner alone gives Rock
// Tomb the same targeting. The partner may share a drop with the foes but
// never reacts with Defiant or Competitive against its own teammate.
DOUBLE_BATTLE_TEST("Kleen spread variety stats ally eligibility changes independently of both Speed drop reactions")
{
    enum { ORDINARY, HERB, CLOAK, BLOCKED, SIMPLE, PROTECT };
    u32 a, b, move = MOVE_NONE, mode = 0;
    for (a = 0; a < 2; a++)
        for (b = ORDINARY; b <= PROTECT; b++)
            PARAMETRIZE { move = a ? MOVE_ROCK_TOMB : MOVE_BULLDOZE; mode = b; }
    GIVEN {
        if (move == MOVE_ROCK_TOMB) gTestSpreadMove = move;
        PLAYER(SPECIES_WOBBUFFET) { Attack(50); }
        PLAYER(SPECIES_WYNAUT) {
            Ability(ABILITY_DEFIANT);
            if (mode == SIMPLE) Innate(ABILITY_SIMPLE);
            else if (mode == BLOCKED) Innate(ABILITY_CLEAR_BODY);
            else Innate(ABILITY_COMPETITIVE);
            if (mode == HERB) Item(ITEM_WHITE_HERB);
            if (mode == CLOAK) Item(ITEM_COVERT_CLOAK);
        }
        OPPONENT(SPECIES_WOBBUFFET) {
            Ability(ABILITY_COMPETITIVE); Innate(ABILITY_DEFIANT); Item(ITEM_WHITE_HERB);
        }
        OPPONENT(SPECIES_MANKEY) { Ability(ABILITY_DEFIANT); Innate(ABILITY_STAMINA); }
    } WHEN {
        TURN {
            if (mode == PROTECT) MOVE(playerRight, MOVE_PROTECT);
            if (move == MOVE_ROCK_TOMB) MOVE(playerLeft, move, target: opponentLeft);
            else MOVE(playerLeft, move);
        }
    } SCENE {
        HP_BAR(opponentLeft);
        if (mode != PROTECT) HP_BAR(playerRight);
        HP_BAR(opponentRight);
        if (mode == ORDINARY || mode == HERB)
            MESSAGE("Wobbuffet, Wynaut and Mankey's Speed fell!");
        else
            MESSAGE("Wobbuffet and Mankey's Speed fell!");
        ABILITY_POPUP(opponentLeft, ABILITY_DEFIANT);
        ABILITY_POPUP(opponentLeft, ABILITY_COMPETITIVE);
        ABILITY_POPUP(opponentRight, ABILITY_DEFIANT);
        ABILITY_POPUP(opponentRight, ABILITY_STAMINA);
        MESSAGE("Foe Wobbuffet's White Herb restored its status!");
    } THEN {
        bool32 losesSpeed = mode == ORDINARY || mode == HERB || mode == SIMPLE;
        CheckDropControllers(FOES | (mode == PROTECT ? 0 : ALLY), FOES | (losesSpeed ? ALLY : 0));
        CheckDropStages(playerLeft, 0, 0, 0);
        CheckDropStages(playerRight, 0, 0, mode == SIMPLE ? -2 : mode == ORDINARY ? -1 : 0);
        EXPECT_EQ(playerRight->item, mode == CLOAK ? ITEM_COVERT_CLOAK : ITEM_NONE);
        CheckDropStages(opponentLeft, 2, 2, 0);
        EXPECT_EQ(opponentLeft->item, ITEM_NONE);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponentRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 1);
    }
}

// 10 cases. Two Pack holders, two reserves and one shared drop. The faster
// holder alone may leave, after both abilities resolve. The new Arbok then
// starts an independent pair of drops. Its Intimidate should still find
// both players even if the previous move's last target left the field.
DOUBLE_BATTLE_TEST("Kleen spread variety stats only the fastest Eject Pack leaves before the next Intimidate")
{
    u32 a, b, move = MOVE_NONE, stat = 0;
    bool32 right = FALSE;
    s16 leftLoss, rightLoss;
    for (a = 0; a < ARRAY_COUNT(sDropMoves); a++)
        for (b = 0; b < 2; b++)
            PARAMETRIZE { move = sDropMoves[a].move; stat = sDropMoves[a].stat; right = b; }
    GIVEN {
        PLAYER(SPECIES_MANKEY) {
            Speed(20); Attack(50); SpAttack(50);
            Ability(ABILITY_DEFIANT); Innate(ABILITY_COMPETITIVE);
        }
        PLAYER(SPECIES_WYNAUT) {
            Speed(80); Ability(ABILITY_RATTLED); Item(ITEM_ADRENALINE_ORB);
        }
        OPPONENT(SPECIES_WOBBUFFET) {
            Speed(right ? 100 : 200); Ability(ABILITY_DEFIANT); Item(ITEM_EJECT_PACK);
        }
        OPPONENT(SPECIES_WYNAUT) {
            Speed(right ? 200 : 100); Innate(ABILITY_COMPETITIVE); Item(ITEM_EJECT_PACK);
        }
        OPPONENT(SPECIES_ARBOK) {
            Speed(15);
            if (right) { Ability(ABILITY_SHED_SKIN); Innate(ABILITY_INTIMIDATE); }
            else Ability(ABILITY_INTIMIDATE);
        }
        OPPONENT(SPECIES_ABRA) { Speed(5); }
    } WHEN {
        TURN {
            MOVE(playerLeft, move);
            if (right) SEND_OUT(opponentRight, 2);
            else SEND_OUT(opponentLeft, 2);
        }
    } SCENE {
        HP_BAR(opponentLeft, captureDamage: &leftLoss);
        HP_BAR(opponentRight, captureDamage: &rightLoss);
        ABILITY_POPUP(opponentLeft, ABILITY_DEFIANT);
        ABILITY_POPUP(opponentRight, ABILITY_COMPETITIVE);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, right ? opponentRight : opponentLeft);
        ABILITY_POPUP(right ? opponentRight : opponentLeft, ABILITY_INTIMIDATE);
        MESSAGE("Intimidate cut Mankey and Wynaut's Attack!");
        ABILITY_POPUP(playerLeft, ABILITY_DEFIANT);
        ABILITY_POPUP(playerLeft, ABILITY_COMPETITIVE);
        ABILITY_POPUP(playerRight, ABILITY_RATTLED);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, playerRight);
    } THEN {
        struct BattlePokemon *incoming = right ? opponentRight : opponentLeft;
        struct BattlePokemon *remaining = right ? opponentLeft : opponentRight;
        EXPECT_EQ(gBattleTestRunnerState->data.firstStatMask, FOES);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[B_POSITION_OPPONENT_LEFT], FOES);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[B_POSITION_OPPONENT_RIGHT], FOES);
        EXPECT_EQ(GetMonData(&gEnemyParty[0], MON_DATA_HP, NULL),
            GetMonData(&gEnemyParty[0], MON_DATA_MAX_HP, NULL) - leftLoss);
        EXPECT_EQ(GetMonData(&gEnemyParty[1], MON_DATA_HP, NULL),
            GetMonData(&gEnemyParty[1], MON_DATA_MAX_HP, NULL) - rightLoss);
        EXPECT_EQ(GetMonData(&gEnemyParty[right], MON_DATA_HELD_ITEM, NULL), ITEM_NONE);
        EXPECT_EQ(incoming->species, SPECIES_ARBOK);
        EXPECT_EQ(incoming->hp, incoming->maxHP);
        CheckDropStages(incoming, 0, 0, 0);
        EXPECT_EQ(remaining->item, ITEM_EJECT_PACK);
        CheckDropStages(remaining, (right ? 2 : 0) - (stat == STAT_ATK),
            (right ? 0 : 2) - (stat == STAT_SPATK), stat == STAT_SPEED ? -1 : 0);
        CheckDropStages(playerLeft, 1, 2, 0);
        CheckDropStages(playerRight, -1, 0, 2);
        EXPECT_EQ(playerRight->item, ITEM_NONE);
    }
}
