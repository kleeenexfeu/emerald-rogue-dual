#include "global.h"
#include "test/battle.h"

// Kleen | Both contact KOs can hit back. The damage to Absol is 96 from
// Innards Out, 96 from Aftermath, then 64 from each Rocky Helmet. Starting
// one HP above or at that total changes who may receive the KO boosts.
static void SetPolicyMetagross(void)
{
    MaxHP(240);
    HP(240);
    Defense(240);
    Ability(ABILITY_STAMINA);
    Innate(ABILITY_JUSTIFIED);
    Item(ITEM_WEAKNESS_POLICY);
}

static void SetAftermathDrifblim(void)
{
    MaxHP(132);
    HP(132);
    Defense(100);
    Ability(ABILITY_AFTERMATH);
    Item(ITEM_ROCKY_HELMET);
}

DOUBLE_BATTLE_TEST("Kleen spread extreme Brutal Swing combines Beast Boost, double KO and Weakness Policy")
{
    static const u16 startingHP[] = {384, 321, 320};
    u32 a, b, c, d;
    u32 hp = 0, second = 0;
    bool32 swap = FALSE, allyKO = FALSE;
    s16 policyDamage;

    for (a = 0; a < 2; ++a)
        for (b = 0; b < 2; ++b)
            for (c = 0; c < 2; ++c)
                for (d = 0; d < ARRAY_COUNT(startingHP); ++d)
                    PARAMETRIZE {
                        allyKO = a;
                        swap = b;
                        second = c ? ABILITY_MOXIE : ABILITY_GRIM_NEIGH;
                        hp = startingHP[d];
                    }

    struct BattlePokemon *holder = allyKO ? opponentRight : playerRight;
    struct BattlePokemon *balloon = allyKO ? playerRight : opponentRight;
    bool32 survives = hp > 320;

    GIVEN {
        PLAYER(SPECIES_ABSOL) {
            MaxHP(384); HP(hp); Attack(320);
            Ability(swap ? second : ABILITY_BEAST_BOOST);
            Innate(swap ? ABILITY_BEAST_BOOST : second);
        }
        if (allyKO) {
            PLAYER(SPECIES_DRIFBLIM) { SetAftermathDrifblim(); }
        } else {
            PLAYER(SPECIES_METAGROSS) { SetPolicyMetagross(); }
        }
        PLAYER(SPECIES_FLYGON);
        PLAYER(SPECIES_LUCARIO) { Ability(ABILITY_INNER_FOCUS); }

        OPPONENT(SPECIES_ALAKAZAM) {
            MaxHP(96); HP(96); Defense(100);
            Ability(ABILITY_INNER_FOCUS); Innate(ABILITY_INNARDS_OUT);
            Item(ITEM_ROCKY_HELMET);
        }
        if (allyKO) {
            OPPONENT(SPECIES_METAGROSS) { SetPolicyMetagross(); }
        } else {
            OPPONENT(SPECIES_DRIFBLIM) { SetAftermathDrifblim(); }
        }
        OPPONENT(SPECIES_SCEPTILE);
        OPPONENT(SPECIES_BLAZIKEN) { Ability(ABILITY_BLAZE); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_BRUTAL_SWING);
            if (!survives) SEND_OUT(playerLeft, 2);
            SEND_OUT(opponentLeft, 2);
            if (allyKO) SEND_OUT(playerRight, 3);
            else SEND_OUT(opponentRight, 3);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BRUTAL_SWING, playerLeft);
        HP_BAR(opponentLeft, damage: 96);
        if (allyKO) {
            HP_BAR(playerRight, damage: 132);
            HP_BAR(opponentRight, captureDamage: &policyDamage);
            MESSAGE("Super effective on Alakazam, Drifblim and Metagross!");
            ABILITY_POPUP(balloon, ABILITY_AFTERMATH);
            HP_BAR(playerLeft, damage: 96);
            ABILITY_POPUP(opponentLeft, ABILITY_INNARDS_OUT);
            HP_BAR(playerLeft, damage: 96);
        } else {
            HP_BAR(playerRight, captureDamage: &policyDamage);
            HP_BAR(opponentRight, damage: 132);
            MESSAGE("Super effective on Alakazam, Metagross and Drifblim!");
            ABILITY_POPUP(opponentLeft, ABILITY_INNARDS_OUT);
            HP_BAR(playerLeft, damage: 96);
            ABILITY_POPUP(balloon, ABILITY_AFTERMATH);
            HP_BAR(playerLeft, damage: 96);
        }
        HP_BAR(playerLeft, damage: 64);
        HP_BAR(playerLeft, damage: 64);
        if (!survives) MESSAGE("Absol fainted!");
        ABILITY_POPUP(holder, ABILITY_STAMINA);
        ABILITY_POPUP(holder, ABILITY_JUSTIFIED);
        MESSAGE("Alakazam and Drifblim fainted!");
        if (survives) {
            if (second == ABILITY_MOXIE) ABILITY_POPUP(playerLeft, ABILITY_MOXIE);
            ABILITY_POPUP(playerLeft, ABILITY_BEAST_BOOST);
            if (second == ABILITY_GRIM_NEIGH) ABILITY_POPUP(playerLeft, ABILITY_GRIM_NEIGH);
        }
        NONE_OF {
            ABILITY_POPUP(playerLeft, ABILITY_BEAST_BOOST);
            ABILITY_POPUP(playerLeft, second);
        }
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, holder);
        NOT ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, holder);
    } THEN {
        u32 battler;
        for (battler = 1; battler < MAX_BATTLERS_COUNT; battler++)
            EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[battler], 0xE);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HP, NULL), hp - 320);
        EXPECT_EQ(GetMonData(&gEnemyParty[0], MON_DATA_HP, NULL), 0);
        EXPECT_EQ(GetMonData(allyKO ? &gPlayerParty[1] : &gEnemyParty[1], MON_DATA_HP, NULL), 0);
        EXPECT_EQ(holder->species, SPECIES_METAGROSS);
        EXPECT_GT(policyDamage, 0);
        EXPECT_EQ(holder->hp, 240 - policyDamage);
        EXPECT_GT(holder->hp, 0);
        EXPECT_EQ(holder->item, ITEM_NONE);
        EXPECT_EQ(holder->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(holder->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(holder->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 2);

        EXPECT_EQ(opponentLeft->species, SPECIES_SCEPTILE);
        EXPECT_EQ(balloon->species, allyKO ? SPECIES_LUCARIO : SPECIES_BLAZIKEN);
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_EQ(balloon->hp, balloon->maxHP);
        if (survives) {
            EXPECT_EQ(playerLeft->species, SPECIES_ABSOL);
            EXPECT_EQ(playerLeft->hp, hp - 320);
            EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + (second == ABILITY_MOXIE ? 4 : 2));
            EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + (second == ABILITY_GRIM_NEIGH ? 2 : 0));
        } else {
            EXPECT_EQ(playerLeft->species, SPECIES_FLYGON);
            EXPECT_EQ(playerLeft->hp, playerLeft->maxHP);
            EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
            EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
        }
    }
}
