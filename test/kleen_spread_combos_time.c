#include "global.h"
#include "test/battle.h"

// Kleen | Dialga has 100 Speed, but the project's Roar of Time acts
// at 150. The 140 and 120 Speed foes would then both beat its 40 Speed
// ally. Check their actual actions, not just the postponement messages.
// A Fairy remains a valid recipient even when its partner has a weakness.
DOUBLE_BATTLE_TEST("Kleen spread variety time Roar of Time delays only direct hits with pending moves")
{
    enum { BOTH, FIRST, PRIORITY, PROTECT, DOLL, KO, BUTTON, CARD, SASH, GUARD, STURDY };
    u32 a, b, mode = 0;
    bool32 innate = FALSE;
    s16 left, right;
    for (a = BOTH; a <= STURDY; ++a)
        for (b = 0; b < 2; ++b)
            PARAMETRIZE { mode = a; innate = b; }

    bool32 acted = mode == PRIORITY || mode == FIRST;
    bool32 blocked = mode == PROTECT || mode == DOLL || mode == GUARD;
    bool32 leaving = mode == KO || mode == BUTTON;
    bool32 saved = mode == SASH || mode == STURDY;
    GIVEN {
        PLAYER(SPECIES_DIALGA) {
            Speed(100); SpAttack(saved ? 600 : 100); MaxHP(480); HP(100);
            if (innate) Innate(ABILITY_FORESEEN_PATH);
            else Ability(ABILITY_FORESEEN_PATH);
            if (mode != CARD) Item(ITEM_SHELL_BELL);
        }
        PLAYER(SPECIES_METAGROSS) { Speed(40); Ability(ABILITY_CLEAR_BODY); }
        PLAYER(SPECIES_SHUCKLE) { Speed(10); }
        OPPONENT(SPECIES_CLEFABLE) {
            MaxHP(saved ? 64 : 320); HP(mode == KO ? 1 : saved ? 64 : 320);
            Speed(mode == FIRST ? 160 : 140); SpDefense(120);
            Ability(ABILITY_MAGIC_GUARD);
            if (mode == GUARD) Innate(ABILITY_WONDER_GUARD);
            if (mode == STURDY) Innate(ABILITY_STURDY);
            if (mode == SASH) Item(ITEM_FOCUS_SASH);
            if (mode == BUTTON) Item(ITEM_EJECT_BUTTON);
            if (mode == CARD) Item(ITEM_RED_CARD);
        }
        OPPONENT(SPECIES_DRAGONITE) {
            MaxHP(500); HP(500); Speed(120); SpDefense(saved ? 500 : 170);
            Ability(ABILITY_INNER_FOCUS); Item(ITEM_WEAKNESS_POLICY);
        }
        OPPONENT(SPECIES_SLOWPOKE) { Speed(15); }
    } WHEN {
        if (mode == DOLL) TURN { MOVE(opponentLeft, MOVE_SUBSTITUTE); }
        TURN {
            MOVE(playerLeft, MOVE_ROAR_OF_TIME);
            MOVE(playerRight, MOVE_SWORDS_DANCE);
            if (mode == PROTECT) MOVE(opponentLeft, MOVE_PROTECT);
            else if (mode == PRIORITY) MOVE(opponentLeft, MOVE_QUICK_ATTACK, target: playerRight);
            else MOVE(opponentLeft, MOVE_WORK_UP);
            MOVE(opponentRight, MOVE_AGILITY);
            if (leaving) SEND_OUT(opponentLeft, 2);
        }
    } SCENE {
        if (mode == FIRST) ANIMATION(ANIM_TYPE_MOVE, MOVE_WORK_UP, opponentLeft);
        if (mode == PRIORITY) ANIMATION(ANIM_TYPE_MOVE, MOVE_QUICK_ATTACK, opponentLeft);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ROAR_OF_TIME, playerLeft);
        if (!blocked) HP_BAR(opponentLeft, captureDamage: &left);
        HP_BAR(opponentRight, captureDamage: &right);
        if (acted || blocked || mode == KO)
            MESSAGE("Dragonite's move was postponed!");
        else
            MESSAGE("Clefable and Dragonite's moves were postponed!");
        // A protected doll takes the hit before its owner gets to act.
        // No real HP lost means no Quash and no delay for this foe.
        if (mode == DOLL || mode == GUARD)
            ANIMATION(ANIM_TYPE_MOVE, MOVE_WORK_UP, opponentLeft);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SWORDS_DANCE, playerRight);
        if (!leaving && !blocked && !acted)
            ANIMATION(ANIM_TYPE_MOVE, MOVE_WORK_UP, opponentLeft);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_AGILITY, opponentRight);
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_WORK_UP, opponentLeft);
    } THEN {
        if (mode == CARD) {
            EXPECT_EQ(playerLeft->species, SPECIES_SHUCKLE);
            EXPECT_EQ(playerLeft->hp, playerLeft->maxHP);
            EXPECT_EQ(opponentLeft->item, ITEM_NONE);
        } else {
            // Shell Bell includes the doll's real loss, which is not the
            // owner's HP bar. Keep its exact capped amount in its own test.
            if (mode != DOLL) EXPECT_EQ(playerLeft->hp, 100 + ((blocked ? 0 : left) + right) / 8);
        }
        if (leaving) {
            EXPECT_EQ(opponentLeft->species, SPECIES_SLOWPOKE);
            EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
            EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        } else if (saved) {
            EXPECT_EQ(opponentLeft->hp, 1);
            EXPECT_EQ(opponentLeft->item, ITEM_NONE);
        } else if (blocked) {
            EXPECT_EQ(opponentLeft->hp, mode == DOLL ? 240 : 320);
        } else {
            EXPECT_LT(opponentLeft->hp, 320);
        }
        EXPECT_EQ(opponentRight->hp, 500 - right);
        EXPECT_EQ(opponentRight->item, ITEM_NONE);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[B_POSITION_OPPONENT_RIGHT], blocked ? 8 : 10);
    }
}
