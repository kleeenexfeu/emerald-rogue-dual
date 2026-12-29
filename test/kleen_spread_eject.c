#include "global.h"
#include "test/battle.h"

// Kleen | Brutal Swing is physical, Dark, makes contact, and hits both
// opponents and the user's ally. All eight reactions below are guaranteed.
// Pair every two in opposite slots across the two foes. One side leaves,
// so check its popups before the switch and the other's actual stages after.
static const u16 sEjectTraits[] =
{
    ABILITY_ROUGH_SKIN, ABILITY_IRON_BARBS,
    ABILITY_GOOEY, ABILITY_TANGLING_HAIR,
    ABILITY_STAMINA, ABILITY_WEAK_ARMOR, ABILITY_JUSTIFIED, ABILITY_RATTLED,
};

static const u16 sCompetingItems[] =
{
    ITEM_EJECT_BUTTON, ITEM_ROCKY_HELMET, ITEM_WEAKNESS_POLICY,
};

static bool32 EjectRetaliates(u32 trait)
{
    return trait == ABILITY_ROUGH_SKIN || trait == ABILITY_IRON_BARBS;
}

static bool32 EjectSlows(u32 trait)
{
    return trait == ABILITY_GOOEY || trait == ABILITY_TANGLING_HAIR;
}

DOUBLE_BATTLE_TEST("Kleen spread Eject Button resolves paired reactions before the fastest holder leaves")
{
    u32 a, b, j;
    u32 first = 0, second = 0, item = 0;
    const u32 targets = (1u << B_POSITION_OPPONENT_LEFT)
                      | (1u << B_POSITION_PLAYER_RIGHT)
                      | (1u << B_POSITION_OPPONENT_RIGHT);

    // 28 distinct pairs x 3 competing items. The partner always has a
    // reserve available, so its Button could otherwise also be activated.
    for (a = 0; a < ARRAY_COUNT(sEjectTraits); ++a)
        for (b = a + 1; b < ARRAY_COUNT(sEjectTraits); ++b)
            for (j = 0; j < ARRAY_COUNT(sCompetingItems); ++j)
                PARAMETRIZE {
                    first = sEjectTraits[a];
                    second = sEjectTraits[b];
                    item = sCompetingItems[j];
                }

    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Attack(50); MaxHP(240); HP(240); Speed(400); }
        PLAYER(SPECIES_WYNAUT) { Item(ITEM_EJECT_BUTTON); Speed(20); }
        PLAYER(SPECIES_PIKACHU) { Speed(5); }
        OPPONENT(SPECIES_WOBBUFFET) {
            Ability(first); Innate(second); Item(ITEM_EJECT_BUTTON); Speed(100);
        }
        OPPONENT(SPECIES_WOBBUFFET) {
            Ability(second); Innate(first); Item(item); Speed(10);
        }
        OPPONENT(SPECIES_ABRA) { Speed(1); }
        OPPONENT(SPECIES_KADABRA) { Speed(2); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_BRUTAL_SWING); SEND_OUT(opponentLeft, 2); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BRUTAL_SWING, playerLeft);
        HP_BAR(opponentLeft);
        HP_BAR(playerRight);
        HP_BAR(opponentRight);

        // Both targets' contact damage comes before Helmet, including
        // damage from the slot that will leave. Other traits follow it.
        if (EjectRetaliates(first)) {
            ABILITY_POPUP(opponentLeft, first);
            HP_BAR(playerLeft, damage: 30);
        }
        if (EjectRetaliates(second)) {
            ABILITY_POPUP(opponentLeft, second);
            HP_BAR(playerLeft, damage: 30);
            ABILITY_POPUP(opponentRight, second);
            HP_BAR(playerLeft, damage: 30);
        }
        if (EjectRetaliates(first)) {
            ABILITY_POPUP(opponentRight, first);
            HP_BAR(playerLeft, damage: 30);
        }
        if (item == ITEM_ROCKY_HELMET) {
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponentRight);
            HP_BAR(playerLeft, damage: 40);
        }
        if (!EjectRetaliates(first))
            ABILITY_POPUP(opponentLeft, first);
        if (!EjectRetaliates(second)) {
            ABILITY_POPUP(opponentLeft, second);
            ABILITY_POPUP(opponentRight, second);
        }
        if (!EjectRetaliates(first))
            ABILITY_POPUP(opponentRight, first);
        if (item == ITEM_WEAKNESS_POLICY)
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponentRight);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponentLeft);
        MESSAGE("Foe Wobbuffet is switched out with the Eject Button!");
        NONE_OF {
            HP_BAR(playerLeft);
            HP_BAR(opponentLeft);
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, playerRight);
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponentRight);
        }
    } THEN {
        u32 policy = item == ITEM_WEAKNESS_POLICY ? 2 : 0;
        u32 armor = first == ABILITY_WEAK_ARMOR || second == ABILITY_WEAK_ARMOR;
        u32 stamina = first == ABILITY_STAMINA || second == ABILITY_STAMINA;
        u32 justified = first == ABILITY_JUSTIFIED || second == ABILITY_JUSTIFIED;
        u32 rattled = first == ABILITY_RATTLED || second == ABILITY_RATTLED;
        u32 contact = EjectRetaliates(first) + EjectRetaliates(second);
        u32 drops = EjectSlows(first) + EjectSlows(second);

        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[B_POSITION_PLAYER_RIGHT], targets);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[B_POSITION_OPPONENT_LEFT], targets);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[B_POSITION_OPPONENT_RIGHT], targets);
        EXPECT_EQ(playerLeft->hp, 240 - 60 * contact - (item == ITEM_ROCKY_HELMET ? 40 : 0));
        EXPECT_EQ(playerLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 2 * drops);
        EXPECT_EQ(playerRight->species, SPECIES_WYNAUT);
        EXPECT_EQ(playerRight->item, ITEM_EJECT_BUTTON);
        EXPECT_LT(playerRight->hp, playerRight->maxHP);
        EXPECT_EQ(opponentRight->species, SPECIES_WOBBUFFET);
        EXPECT_EQ(opponentRight->item, policy ? ITEM_NONE : item);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + justified + policy);
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + policy);
        EXPECT_EQ(opponentRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + stamina - armor);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + rattled + 2 * armor);

        // Same defensive stats and power on both sides. A switch must not
        // undo the exiting holder's damage or pass any of it to the reserve.
        EXPECT_EQ(GetMonData(&gEnemyParty[0], MON_DATA_HELD_ITEM, NULL), ITEM_NONE);
        EXPECT_EQ(gEnemyParty[0].hp, opponentRight->hp);
        EXPECT_EQ(opponentLeft->species, SPECIES_ABRA);
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        for (a = STAT_ATK; a <= STAT_SPDEF; ++a)
            EXPECT_EQ(opponentLeft->statStages[a], DEFAULT_STAT_STAGE);
    }
}

// Kleen | The original speed order is insufficient. A +2 from Weak Armor
// takes the right holder from 60 to 120, past the 100 Speed left holder.
DOUBLE_BATTLE_TEST("Kleen spread Eject Button sees the Speed boost from the same hit")
{
    bool32 boosted;
    PARAMETRIZE { boosted = FALSE; }
    PARAMETRIZE { boosted = TRUE; }

    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Attack(50); MaxHP(240); HP(240); Speed(300); }
        PLAYER(SPECIES_WYNAUT) { Speed(5); }
        OPPONENT(SPECIES_WOBBUFFET) {
            Speed(100); Ability(ABILITY_STAMINA); Innate(ABILITY_JUSTIFIED); Item(ITEM_EJECT_BUTTON);
        }
        OPPONENT(SPECIES_WYNAUT) {
            Speed(60); Ability(ABILITY_ROUGH_SKIN);
            Innate(boosted ? ABILITY_WEAK_ARMOR : ABILITY_STAMINA); Item(ITEM_EJECT_BUTTON);
        }
        OPPONENT(SPECIES_ABRA) { Speed(1); }
        OPPONENT(SPECIES_KADABRA) { Speed(2); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_BRUTAL_SWING);
            if (boosted) SEND_OUT(opponentRight, 2);
            else SEND_OUT(opponentLeft, 2);
        }
    } SCENE {
        HP_BAR(opponentLeft);
        HP_BAR(playerRight);
        HP_BAR(opponentRight);
        ABILITY_POPUP(opponentRight, ABILITY_ROUGH_SKIN);
        HP_BAR(playerLeft, damage: 30);
        ABILITY_POPUP(opponentLeft, ABILITY_STAMINA);
        ABILITY_POPUP(opponentLeft, ABILITY_JUSTIFIED);
        ABILITY_POPUP(opponentRight, boosted ? ABILITY_WEAK_ARMOR : ABILITY_STAMINA);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, boosted ? opponentRight : opponentLeft);
        NOT ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, boosted ? opponentLeft : opponentRight);
    } THEN {
        const struct BattlePokemon *remaining = boosted ? opponentLeft : opponentRight;
        const struct BattlePokemon *incoming = boosted ? opponentRight : opponentLeft;
        EXPECT_EQ(remaining->item, ITEM_EJECT_BUTTON);
        EXPECT_EQ(GetMonData(&gEnemyParty[boosted], MON_DATA_HELD_ITEM, NULL), ITEM_NONE);
        EXPECT_EQ(remaining->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(remaining->statStages[STAT_ATK], DEFAULT_STAT_STAGE + boosted);
        EXPECT_EQ(incoming->species, SPECIES_ABRA);
        EXPECT_EQ(incoming->hp, incoming->maxHP);
        EXPECT_EQ(incoming->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerLeft->hp, 210);
    }
}
