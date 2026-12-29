#include "global.h"
#include "test/battle.h"

// Kleen | A Red Card must never move a self-KO onto the incoming reserve.
// Mind Blown still allows the switch when its user survives the HP cost.
DOUBLE_BATTLE_TEST("Kleen spread Red Card cannot pass Explosion or lethal Mind Blown to a replacement")
{
    u32 move, hp;
    bool32 guard;
    PARAMETRIZE { move = MOVE_EXPLOSION; hp = 240; guard = FALSE; }
    PARAMETRIZE { move = MOVE_EXPLOSION; hp = 240; guard = TRUE; }
    PARAMETRIZE { move = MOVE_MIND_BLOWN; hp = 120; guard = FALSE; }
    PARAMETRIZE { move = MOVE_MIND_BLOWN; hp = 121; guard = FALSE; }
    PARAMETRIZE { move = MOVE_MIND_BLOWN; hp = 1; guard = TRUE; }
    bool32 sacrifice = move == MOVE_EXPLOSION || (!guard && hp <= 120);

    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            Speed(40); MaxHP(240); HP(hp); Attack(20); SpAttack(20);
            if (guard) Innate(ABILITY_MAGIC_GUARD);
        }
        PLAYER(SPECIES_WYNAUT) { Speed(30); Defense(300); SpDefense(300); }
        PLAYER(SPECIES_ABRA) { Speed(20); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(10); Defense(300); SpDefense(300); Item(ITEM_RED_CARD); }
        OPPONENT(SPECIES_WYNAUT) { Speed(5); Defense(300); SpDefense(300); }
    } WHEN {
        TURN {
            MOVE(playerLeft, move);
            if (sacrifice) SEND_OUT(playerLeft, 2);
        }
    } SCENE {
        if (sacrifice)
            HP_BAR(playerLeft, hp: 0);
        else if (!guard)
            HP_BAR(playerLeft, damage: 120);
        else
            NOT HP_BAR(playerLeft);
        ANIMATION(ANIM_TYPE_MOVE, move, playerLeft);
        HP_BAR(opponentLeft);
        HP_BAR(playerRight);
        HP_BAR(opponentRight);
        if (sacrifice) {
            NOT ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponentLeft);
            MESSAGE("Wobbuffet fainted!");
        } else {
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponentLeft);
            MESSAGE("Abra was dragged out!");
        }
        NONE_OF {
            MESSAGE("Abra fainted!");
            HP_BAR(playerLeft);
        }
    } THEN {
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HP, NULL), sacrifice ? 0 : 1);
        EXPECT_EQ(opponentLeft->item, sacrifice ? ITEM_RED_CARD : ITEM_NONE);
        EXPECT_EQ(playerLeft->species, SPECIES_ABRA);
        EXPECT_EQ(playerLeft->hp, playerLeft->maxHP);
        EXPECT_LT(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_LT(playerRight->hp, playerRight->maxHP);
        EXPECT_LT(opponentRight->hp, opponentRight->maxHP);
    }
}
