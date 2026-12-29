#include "global.h"
#include "test/battle.h"

// Kleen | Eight different Helmet arrangements, each with a different
// combination of contact prevention, damage prevention and powder immunity.
// Keep HP just below a multiple of 24 so three retaliations, three Helmets
// and the poison tick can all resolve without ending the test early.
DOUBLE_BATTLE_TEST("Kleen spread contact combinations resolve all three dual traits and each Helmet exactly once")
{
    u32 held = 0, guard = 0, h, g;
    enum { NORMAL, PADS, LONG_REACH, MAGIC_GUARD, OVERCOAT, GOGGLES, GUARDED_COAT, GUARDED_GOGGLES };
    for (g = NORMAL; g <= GUARDED_GOGGLES; g++)
        for (h = 0; h < 8; h++)
            PARAMETRIZE { held = h; guard = g; }

    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            MaxHP(239); HP(239); Attack(30);
            if (guard == PADS) Item(ITEM_PROTECTIVE_PADS);
            if (guard == LONG_REACH) Innate(ABILITY_LONG_REACH);
            if (guard == MAGIC_GUARD || guard == GUARDED_COAT) Ability(ABILITY_MAGIC_GUARD);
            if (guard == OVERCOAT || guard == GUARDED_COAT) Innate(ABILITY_OVERCOAT);
            if (guard == GOGGLES || guard == GUARDED_GOGGLES) Item(ITEM_SAFETY_GOGGLES);
            if (guard == GUARDED_GOGGLES) Innate(ABILITY_MAGIC_GUARD);
        }
        PLAYER(SPECIES_WYNAUT) {
            Ability(ABILITY_ROUGH_SKIN); Innate(ABILITY_EFFECT_SPORE);
            if (held & 1) Item(ITEM_ROCKY_HELMET);
        }
        OPPONENT(SPECIES_WOBBUFFET) {
            Ability(ABILITY_EFFECT_SPORE); Innate(ABILITY_IRON_BARBS);
            if (held & 2) Item(ITEM_ROCKY_HELMET);
        }
        OPPONENT(SPECIES_GRUMPIG) {
            Ability(ABILITY_ROUGH_SKIN); Innate(ABILITY_EFFECT_SPORE);
            if (held & 4) Item(ITEM_ROCKY_HELMET);
        }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_BRUTAL_SWING, WITH_RNG(RNG_EFFECT_SPORE, 0)); }
    } SCENE {
        HP_BAR(opponentLeft);
        HP_BAR(playerRight);
        HP_BAR(opponentRight);
        if (guard != PADS && guard != LONG_REACH) {
            ABILITY_POPUP(playerRight, ABILITY_ROUGH_SKIN);
            ABILITY_POPUP(opponentLeft, ABILITY_IRON_BARBS);
            ABILITY_POPUP(opponentRight, ABILITY_ROUGH_SKIN);
        } else {
            NOT HP_BAR(playerLeft);
        }
    } THEN {
        const u32 helmets = !!(held & 1) + !!(held & 2) + !!(held & 4);
        const bool32 poisoned = guard == NORMAL || guard == MAGIC_GUARD;
        const bool32 hurt = guard == NORMAL || guard == OVERCOAT || guard == GOGGLES;
        const u32 cost = hurt ? 3 * (239 / 8) + helmets * (239 / 6) + poisoned * (239 / 8) : 0;
        EXPECT_EQ(playerLeft->hp, 239 - cost);
        EXPECT_EQ(playerLeft->status1, poisoned ? STATUS1_POISON : STATUS1_NONE);
        EXPECT_EQ(playerRight->item, (held & 1) ? ITEM_ROCKY_HELMET : ITEM_NONE);
        EXPECT_EQ(opponentLeft->item, (held & 2) ? ITEM_ROCKY_HELMET : ITEM_NONE);
        EXPECT_EQ(opponentRight->item, (held & 4) ? ITEM_ROCKY_HELMET : ITEM_NONE);
        for (h = 1; h < MAX_BATTLERS_COUNT; h++) {
            EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[h], 0xE);
            EXPECT_EQ(gBattleMons[h].status1, STATUS1_NONE);
            EXPECT_LT(gBattleMons[h].hp, gBattleMons[h].maxHP);
        }
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Liquid Ooze cannot revive a KOed user and respects Magic Guard in either slot")
{
    u32 guard = 0, slot = 0, a, b;
    s16 loss;
    for (a = 0; a < 3; a++)
        for (b = 0; b < 2; b++)
            PARAMETRIZE { guard = a; slot = b; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            HP(1);
            if (guard == 1) Ability(ABILITY_MAGIC_GUARD);
            if (guard == 2) Innate(ABILITY_MAGIC_GUARD);
        }
        PLAYER(SPECIES_GRUMPIG);
        PLAYER(SPECIES_ABRA);
        OPPONENT(SPECIES_WOBBUFFET) {
            if (slot) Innate(ABILITY_LIQUID_OOZE);
            else Ability(ABILITY_LIQUID_OOZE);
        }
        OPPONENT(SPECIES_WYNAUT) { Item(ITEM_ROWAP_BERRY); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_MATCHA_GOTCHA);
            if (!guard) SEND_OUT(playerLeft, 2);
        }
    } SCENE {
        HP_BAR(opponentLeft);
        HP_BAR(opponentRight, captureDamage: &loss);
        ABILITY_POPUP(opponentLeft, ABILITY_LIQUID_OOZE);
        if (!guard) {
            HP_BAR(playerLeft, hp: 0);
            NOT HP_BAR(playerLeft);
        }
    } THEN {
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[1], 0xA);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[3], 0xA);
        EXPECT_EQ(opponentRight->item, ITEM_ROWAP_BERRY);
        if (!guard) {
            EXPECT_EQ(playerLeft->species, SPECIES_ABRA);
            EXPECT_EQ(playerLeft->hp, playerLeft->maxHP);
            EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HP, NULL), 0);
        } else {
            EXPECT_EQ(playerLeft->species, SPECIES_WOBBUFFET);
            EXPECT_EQ(playerLeft->hp, 1 + (loss + 1) / 2);
        }
    }
}

// Kleen | Three different items on one impact. One holder switches by
// choice and another can still force the attacker out. The policy holder
// keeps its two boosts and responds to the new arrival's Intimidate.
DOUBLE_BATTLE_TEST("Kleen spread mixed Eject Button Red Card and Weakness Policy resolve across both switches")
{
    bool32 buttonRight = FALSE, guard = FALSE, intimidate = FALSE;
    u32 variant;
    for (variant = 0; variant < 8; variant++)
        PARAMETRIZE {
            buttonRight = (variant & 1) != 0;
            guard = (variant & 2) != 0;
            intimidate = (variant & 4) != 0;
        }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            Speed(300); MaxHP(240); HP(240); Attack(30);
            if (guard) Innate(ABILITY_GUARD_DOG);
        }
        PLAYER(SPECIES_WYNAUT) {
            Speed(100); Item(ITEM_WEAKNESS_POLICY); Ability(ABILITY_STAMINA); Innate(ABILITY_DEFIANT);
        }
        PLAYER(SPECIES_ABRA) { Speed(5); }
        OPPONENT(SPECIES_WOBBUFFET) {
            Item(buttonRight ? ITEM_RED_CARD : ITEM_EJECT_BUTTON);
            Ability(ABILITY_IRON_BARBS); Innate(ABILITY_STAMINA); Speed(90);
        }
        OPPONENT(SPECIES_GRUMPIG) {
            Item(buttonRight ? ITEM_EJECT_BUTTON : ITEM_RED_CARD);
            Ability(ABILITY_JUSTIFIED); Innate(ABILITY_ROUGH_SKIN); Speed(60);
        }
        OPPONENT(SPECIES_ARBOK) { Speed(15); Ability(intimidate ? ABILITY_INTIMIDATE : ABILITY_SHED_SKIN); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_BRUTAL_SWING);
            if (buttonRight) SEND_OUT(opponentRight, 2);
            else SEND_OUT(opponentLeft, 2);
        }
    } SCENE {
        HP_BAR(opponentLeft);
        HP_BAR(playerRight);
        HP_BAR(opponentRight);
        ABILITY_POPUP(opponentLeft, ABILITY_IRON_BARBS);
        HP_BAR(playerLeft, damage: 30);
        ABILITY_POPUP(opponentRight, ABILITY_ROUGH_SKIN);
        HP_BAR(playerLeft, damage: 30);
        ABILITY_POPUP(playerRight, ABILITY_STAMINA);
        ABILITY_POPUP(opponentLeft, ABILITY_STAMINA);
        ABILITY_POPUP(opponentRight, ABILITY_JUSTIFIED);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, playerRight);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, buttonRight ? opponentRight : opponentLeft);
        if (intimidate) {
            ABILITY_POPUP(buttonRight ? opponentRight : opponentLeft, ABILITY_INTIMIDATE);
            ABILITY_POPUP(playerRight, ABILITY_DEFIANT);
        }
        if (!guard) {
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, buttonRight ? opponentLeft : opponentRight);
            MESSAGE("Abra was dragged out!");
        }
    } THEN {
        const struct BattlePokemon *card = buttonRight ? opponentLeft : opponentRight;
        const struct BattlePokemon *incoming = buttonRight ? opponentRight : opponentLeft;
        for (variant = 1; variant < MAX_BATTLERS_COUNT; variant++)
            EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[variant], 0xE);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HP, NULL), 180);
        EXPECT_EQ(GetMonData(&gEnemyParty[buttonRight], MON_DATA_HELD_ITEM, NULL), ITEM_NONE);
        EXPECT_EQ(playerLeft->species, guard ? SPECIES_WOBBUFFET : SPECIES_ABRA);
        EXPECT_EQ(playerLeft->hp, guard ? 180 : playerLeft->maxHP);
        EXPECT_EQ(playerRight->item, ITEM_NONE);
        EXPECT_EQ(playerRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2 + intimidate);
        EXPECT_EQ(playerRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(card->item, guard ? ITEM_RED_CARD : ITEM_NONE);
        EXPECT_EQ(card->statStages[STAT_DEF], DEFAULT_STAT_STAGE + buttonRight);
        EXPECT_EQ(card->statStages[STAT_ATK], DEFAULT_STAT_STAGE + !buttonRight);
        EXPECT_EQ(incoming->species, SPECIES_ARBOK);
        EXPECT_EQ(incoming->hp, incoming->maxHP);
    }
}
