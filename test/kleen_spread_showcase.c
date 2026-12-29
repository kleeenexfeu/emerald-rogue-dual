#include "global.h"
#include "test/battle.h"

// Kleen | These two scenes also supply the README captures. A real hit,
// controller update and ability/item script must back every visible change.
// Pin defenses so the HP bars have room to move even on a maximum roll.
DOUBLE_BATTLE_TEST("Kleen spread showcase Parabolic Charge mixes Big Root Liquid Ooze and Cell Battery")
{
    s16 left, ally, right, cost, heal1, heal2;
    GIVEN {
        PLAYER(SPECIES_HELIOLISK) {
            MaxHP(340); HP(126); SpAttack(160); Item(ITEM_BIG_ROOT); Ability(ABILITY_DRY_SKIN);
        }
        PLAYER(SPECIES_SWALOT) {
            MaxHP(240); HP(240); SpDefense(100); Ability(ABILITY_LIQUID_OOZE);
        }
        OPPONENT(SPECIES_BLASTOISE) {
            MaxHP(275); HP(275); SpDefense(115); Item(ITEM_CELL_BATTERY); Ability(ABILITY_TORRENT);
        }
        OPPONENT(SPECIES_LAPRAS) {
            MaxHP(300); HP(300); SpDefense(90); Innate(ABILITY_STAMINA);
        }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_PARABOLIC_CHARGE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PARABOLIC_CHARGE, playerLeft);
        HP_BAR(opponentLeft, captureDamage: &left);
        HP_BAR(playerRight, captureDamage: &ally);
        HP_BAR(opponentRight, captureDamage: &right);
        MESSAGE("Super effective on Blastoise and Lapras!");
        ABILITY_POPUP(playerRight, ABILITY_LIQUID_OOZE);
        HP_BAR(playerLeft, captureDamage: &cost);
        HP_BAR(playerLeft, captureDamage: &heal1);
        HP_BAR(playerLeft, captureDamage: &heal2);
        ABILITY_POPUP(opponentRight, ABILITY_STAMINA);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponentLeft);
        NOT HP_BAR(playerLeft);
    } THEN {
        // Big Root multiplies each rounded half separately. The ally
        // reverses its own share before either opposing share is credited.
        EXPECT_EQ(cost, ((ally + 1) / 2) * 13 / 10);
        EXPECT_EQ(-heal1, ((left + 1) / 2) * 13 / 10);
        EXPECT_EQ(-heal2, ((right + 1) / 2) * 13 / 10);
        EXPECT_EQ(playerLeft->hp, 126 - cost - heal1 - heal2);
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponentLeft->item, ITEM_NONE);
        EXPECT_EQ(opponentRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread showcase Matcha Gotcha drains burns and pays Life Orb once")
{
    s16 left, right, heal1, heal2;
    GIVEN {
        PLAYER(SPECIES_SINISTCHA) {
            MaxHP(320); HP(70); SpAttack(110); Item(ITEM_LIFE_ORB); Ability(ABILITY_HEATPROOF);
        }
        PLAYER(SPECIES_NINETALES_ALOLAN) { Ability(ABILITY_SNOW_CLOAK); }
        OPPONENT(SPECIES_MILOTIC) {
            MaxHP(320); HP(320); SpDefense(130); Ability(ABILITY_MARVEL_SCALE); Item(ITEM_RAWST_BERRY);
        }
        OPPONENT(SPECIES_FERALIGATR) {
            MaxHP(320); HP(320); SpDefense(110); Ability(ABILITY_TORRENT); Innate(ABILITY_BERSERK);
        }
    } WHEN {
        // Force both independent rolls to succeed for this one recorded
        // demonstration. Accuracy and burn chance are unchanged in the ROM.
        TURN { MOVE(playerLeft, MOVE_MATCHA_GOTCHA, secondaryEffect: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_MATCHA_GOTCHA, playerLeft);
        HP_BAR(opponentLeft, captureDamage: &left);
        HP_BAR(opponentRight, captureDamage: &right);
        MESSAGE("Super effective on Milotic and Feraligatr!");
        HP_BAR(playerLeft, captureDamage: &heal1);
        STATUS_ICON(opponentLeft, burn: TRUE);
        HP_BAR(playerLeft, captureDamage: &heal2);
        STATUS_ICON(opponentRight, burn: TRUE);
        HP_BAR(playerLeft, damage: 32);
        NOT HP_BAR(playerLeft);
    } THEN {
        EXPECT_EQ(-heal1, (left + 1) / 2);
        EXPECT_EQ(-heal2, (right + 1) / 2);
        EXPECT_EQ(playerLeft->hp, 70 - heal1 - heal2 - 32);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
        EXPECT_EQ(opponentLeft->item, ITEM_NONE);
        EXPECT_EQ(opponentLeft->status1, STATUS1_NONE);
        EXPECT_EQ(opponentLeft->hp, 320 - left);
        EXPECT_EQ(opponentRight->status1, STATUS1_BURN);
        EXPECT_EQ(opponentRight->hp, 320 - right - 20);
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + (right >= 160));
    }
}
