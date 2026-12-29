#include "global.h"
#include "test/battle.h"
#include "kleen_spread.h"

// Kleen | These seven attacks keep their normal effects, categories and
// contact rules. Only the test runner makes them hit all adjacent battlers.
// Draining Kiss tests special contact. Oblivion Wing has the same recovery
// rate without contact, and Bouncy Bubble recovers the full loss.
static const struct
{
    u16 move;
    u8 rate;
    bool8 contact;
} sDrainMoves[] =
{
    { MOVE_DRAIN_PUNCH,   50, TRUE  },
    { MOVE_HORN_LEECH,    50, TRUE  },
    { MOVE_LEECH_LIFE,    50, TRUE  },
    { MOVE_BITTER_BLADE,  50, TRUE  },
    { MOVE_DRAINING_KISS, 75, TRUE  },
    { MOVE_OBLIVION_WING, 75, FALSE },
    { MOVE_BOUNCY_BUBBLE,100, FALSE },
};

static const struct
{
    u16 ability, innate, item;
} sDrainUsers[] =
{
    { ABILITY_BEAST_BOOST, ABILITY_GRIM_NEIGH,  ITEM_BIG_ROOT        },
    { ABILITY_MOXIE,       ABILITY_BEAST_BOOST, ITEM_LIFE_ORB        },
    { ABILITY_BEAST_BOOST, ABILITY_MOXIE,       ITEM_SHELL_BELL      },
    { ABILITY_GRIM_NEIGH,  ABILITY_BEAST_BOOST, ITEM_PROTECTIVE_PADS },
    { ABILITY_BEAST_BOOST, ABILITY_GRIM_NEIGH,  ITEM_PUNCHING_GLOVE  },
    { ABILITY_LONG_REACH,  ABILITY_GRIM_NEIGH,  ITEM_BIG_ROOT        },
    { ABILITY_MOXIE,       ABILITY_LONG_REACH,  ITEM_LIFE_ORB        },
    { ABILITY_MAGIC_GUARD, ABILITY_BEAST_BOOST, ITEM_LIFE_ORB        },
    { ABILITY_BEAST_BOOST, ABILITY_MAGIC_GUARD, ITEM_BIG_ROOT        },
};

// Odd HP on each target distinguishes rounding per hit from rounding once.
// Half drains round up, explicit percentages truncate, then Big Root scales
// that individual share even when Liquid Ooze reverses it.
static s32 DrainShare(u32 hp, u32 rate, u32 item)
{
    u32 amount = rate == 50 ? (hp + 1) / 2 : hp * rate / 100;
    return item == ITEM_BIG_ROOT ? amount * 13 / 10 : amount;
}

DOUBLE_BATTLE_TEST("Kleen spread variety drain combines three KOs, Liquid Ooze, contact, held items and two trait slots")
{
    u32 a, b, attack = 0, build = 0;
    for (a = 0; a < ARRAY_COUNT(sDrainMoves); ++a)
        for (b = 0; b < ARRAY_COUNT(sDrainUsers); ++b)
            PARAMETRIZE { attack = a; build = b; }

    u32 move = sDrainMoves[attack].move;
    u32 rate = sDrainMoves[attack].rate;
    u32 ability = sDrainUsers[build].ability;
    u32 innate = sDrainUsers[build].innate;
    u32 item = sDrainUsers[build].item;
    bool32 guard = ability == ABILITY_MAGIC_GUARD || innate == ABILITY_MAGIC_GUARD;
    bool32 contact = sDrainMoves[attack].contact && item != ITEM_PROTECTIVE_PADS
        && ability != ABILITY_LONG_REACH && innate != ABILITY_LONG_REACH
        && !(move == MOVE_DRAIN_PUNCH && item == ITEM_PUNCHING_GLOVE);
    bool32 moxie = ability == ABILITY_MOXIE || innate == ABILITY_MOXIE;
    bool32 beast = ability == ABILITY_BEAST_BOOST || innate == ABILITY_BEAST_BOOST;
    bool32 grim = ability == ABILITY_GRIM_NEIGH || innate == ABILITY_GRIM_NEIGH;
    s32 partner = DrainShare(21, rate, item);
    s32 ooze = guard ? 0 : DrainShare(39, rate, item);
    s32 right = DrainShare(27, rate, item);

    GIVEN {
        gTestSpreadMove = move;
        PLAYER(SPECIES_HERACROSS) {
            MaxHP(480); HP(408); Attack(600); SpAttack(500);
            Ability(ability); Innate(innate); Item(item);
        }
        PLAYER(SPECIES_TAUROS) {
            HP(21); Defense(80); SpDefense(80);
            Ability(ABILITY_INNER_FOCUS); Innate(ABILITY_IRON_BARBS);
        }
        PLAYER(SPECIES_FLYGON);
        OPPONENT(SPECIES_SNORLAX) {
            HP(39); Defense(80); SpDefense(80);
            Ability(ABILITY_ROUGH_SKIN); Innate(ABILITY_LIQUID_OOZE);
            Item(ITEM_ROCKY_HELMET);
        }
        OPPONENT(SPECIES_KANGASKHAN) {
            HP(27); Defense(80); SpDefense(80);
            Ability(ABILITY_AFTERMATH); Innate(ABILITY_INNARDS_OUT);
        }
        OPPONENT(SPECIES_SCEPTILE);
        OPPONENT(SPECIES_BLAZIKEN) { Ability(ABILITY_BLAZE); }
    } WHEN {
        TURN {
            MOVE(playerLeft, move, target: opponentLeft);
            SEND_OUT(playerRight, 2);
            SEND_OUT(opponentLeft, 2);
            SEND_OUT(opponentRight, 3);
        }
    } SCENE {
        // The three controllers start together in battler ID order.
        // Recovery follows the partner, left foe, right foe order.
        HP_BAR(opponentLeft, damage: 39);
        HP_BAR(playerRight, damage: 21);
        HP_BAR(opponentRight, damage: 27);
        HP_BAR(playerLeft, damage: -partner);
        ABILITY_POPUP(opponentLeft, ABILITY_LIQUID_OOZE);
        if (!guard) HP_BAR(playerLeft, damage: ooze);
        HP_BAR(playerLeft, damage: -right);

        // Pads and Long Reach suppress contact. Magic Guard allows the
        // contact abilities to trigger but prevents their indirect damage.
        // Innards Out still triggers on ranged moves and uses only 27 HP.
        if (contact) {
            ABILITY_POPUP(playerRight, ABILITY_IRON_BARBS);
            if (!guard) HP_BAR(playerLeft, damage: 60);
            ABILITY_POPUP(opponentLeft, ABILITY_ROUGH_SKIN);
            if (!guard) HP_BAR(playerLeft, damage: 60);
            ABILITY_POPUP(opponentRight, ABILITY_AFTERMATH);
            if (!guard) HP_BAR(playerLeft, damage: 120);
        }
        ABILITY_POPUP(opponentRight, ABILITY_INNARDS_OUT);
        if (!guard) HP_BAR(playerLeft, damage: 27);
        if (contact && !guard) HP_BAR(playerLeft, damage: 80);
        MESSAGE("Snorlax, Tauros and Kangaskhan fainted!");
        if (moxie) ABILITY_POPUP(playerLeft, ABILITY_MOXIE);
        if (beast) ABILITY_POPUP(playerLeft, ABILITY_BEAST_BOOST);
        if (grim) ABILITY_POPUP(playerLeft, ABILITY_GRIM_NEIGH);
        if (item == ITEM_LIFE_ORB && !guard) HP_BAR(playerLeft, damage: 48);
        if (item == ITEM_SHELL_BELL) HP_BAR(playerLeft, damage: -10);
        NOT HP_BAR(playerLeft);
    } THEN {
        // Overkill, reflected damage and healing must never contribute to
        // Shell Bell. The three targets together only had 87 HP to lose.
        s32 hp = 408 + partner - ooze + right;
        if (!guard) hp -= 27 + (contact ? 60 + 60 + 120 + 80 : 0);
        if (!guard && item == ITEM_LIFE_ORB) hp -= 48;
        if (item == ITEM_SHELL_BELL) hp += (21 + 39 + 27) / 8;
        EXPECT_EQ(playerLeft->hp, hp);
        EXPECT_EQ(playerLeft->item, item);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 3 * (moxie + beast));
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 3 * grim);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[B_POSITION_PLAYER_LEFT], 1);
        for (u32 battler = 1; battler < MAX_BATTLERS_COUNT; battler++)
            EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[battler], 0xE);
        EXPECT_EQ(GetMonData(&gPlayerParty[1], MON_DATA_HP, NULL), 0);
        EXPECT_EQ(GetMonData(&gEnemyParty[0], MON_DATA_HP, NULL), 0);
        EXPECT_EQ(GetMonData(&gEnemyParty[1], MON_DATA_HP, NULL), 0);
        EXPECT_EQ(GetMonData(&gEnemyParty[0], MON_DATA_HELD_ITEM, NULL), ITEM_ROCKY_HELMET);
        EXPECT_EQ(playerRight->species, SPECIES_FLYGON);
        EXPECT_EQ(opponentLeft->species, SPECIES_SCEPTILE);
        EXPECT_EQ(opponentRight->species, SPECIES_BLAZIKEN);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_EQ(opponentRight->hp, opponentRight->maxHP);
    }
}
