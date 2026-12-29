#include "global.h"
#include "test/battle.h"

// Kleen | Brutal Swing triggers all seven traits on this fixture. Every
// ordered pair shares a Red Card. Its partner can compete for the switch,
// retaliate, or stack a Weakness Policy with its own two ability boosts.
static const u16 sCardTraits[] =
{
    ABILITY_ROUGH_SKIN, ABILITY_IRON_BARBS, ABILITY_JUSTIFIED,
    ABILITY_RATTLED, ABILITY_STAMINA, ABILITY_WEAK_ARMOR, ABILITY_BERSERK,
};

static const u16 sPartnerItems[] =
{
    ITEM_RED_CARD, ITEM_ROCKY_HELMET, ITEM_JABOCA_BERRY, ITEM_WEAKNESS_POLICY,
};

static bool32 DealsContactDamage(u32 trait)
{
    return trait == ABILITY_ROUGH_SKIN || trait == ABILITY_IRON_BARBS;
}

DOUBLE_BATTLE_TEST("Kleen spread Red Card resolves after both traits and the other holder's reactions")
{
    u32 a, b, j, slot;
    u32 traits[2] = {0};
    u32 item = ITEM_NONE;

    for (a = 0; a < ARRAY_COUNT(sCardTraits); ++a)
        for (b = 0; b < ARRAY_COUNT(sCardTraits); ++b)
            if (a != b)
                for (j = 0; j < ARRAY_COUNT(sPartnerItems); ++j)
                    PARAMETRIZE {
                        traits[0] = sCardTraits[a];
                        traits[1] = sCardTraits[b];
                        item = sPartnerItems[j];
                    }

    bool32 armor = traits[0] == ABILITY_WEAK_ARMOR || traits[1] == ABILITY_WEAK_ARMOR;
    bool32 rattled = traits[0] == ABILITY_RATTLED || traits[1] == ABILITY_RATTLED;
    bool32 stamina = traits[0] == ABILITY_STAMINA || traits[1] == ABILITY_STAMINA;
    bool32 berserk = traits[0] == ABILITY_BERSERK || traits[1] == ABILITY_BERSERK;
    bool32 justified = traits[0] == ABILITY_JUSTIFIED || traits[1] == ABILITY_JUSTIFIED;
    // At 40 Speed even one stage wins against the 50 Speed holder.
    bool32 rightCard = item == ITEM_RED_CARD && !armor && !rattled;

    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            Speed(40); Defense(200); MaxHP(240); HP(121);
            Item(ITEM_RED_CARD); Ability(traits[0]); Innate(traits[1]);
        }
        PLAYER(SPECIES_WYNAUT) {
            Speed(50); Defense(200); Item(item);
            Ability(ABILITY_STAMINA); Innate(ABILITY_JUSTIFIED);
        }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(200); MaxHP(240); HP(240); Attack(40); }
        OPPONENT(SPECIES_WYNAUT) { Speed(30); Defense(200); }
        OPPONENT(SPECIES_ABRA) { Speed(20); Item(ITEM_LIFE_ORB); }
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_BRUTAL_SWING); }
    } SCENE {
        HP_BAR(playerLeft);
        HP_BAR(playerRight);
        HP_BAR(opponentRight);
        for (slot = 0; slot < 2; ++slot) {
            if (DealsContactDamage(traits[slot])) {
                ABILITY_POPUP(playerLeft, traits[slot]);
                HP_BAR(opponentLeft, damage: 30);
            }
        }
        if (item == ITEM_ROCKY_HELMET)
            HP_BAR(opponentLeft, damage: 40);
        for (slot = 0; slot < 2; ++slot) {
            if (!DealsContactDamage(traits[slot]))
                ABILITY_POPUP(playerLeft, traits[slot]);
        }
        ABILITY_POPUP(playerRight, ABILITY_STAMINA);
        ABILITY_POPUP(playerRight, ABILITY_JUSTIFIED);
        if (item == ITEM_JABOCA_BERRY)
            HP_BAR(opponentLeft, damage: 30);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, rightCard ? playerRight : playerLeft);
        if (rightCard)
            MESSAGE("Wynaut held up its Red Card against Foe Wobbuffet!");
        else
            MESSAGE("Wobbuffet held up its Red Card against Foe Wobbuffet!");
        MESSAGE("Foe Abra was dragged out!");
        NOT HP_BAR(opponentLeft);
    } THEN {
        u32 loss = 30 * (DealsContactDamage(traits[0]) + DealsContactDamage(traits[1]));
        u32 mask = gBitTable[B_POSITION_PLAYER_LEFT] | gBitTable[B_POSITION_PLAYER_RIGHT] | gBitTable[B_POSITION_OPPONENT_RIGHT];
        if (item == ITEM_ROCKY_HELMET)
            loss += 40;
        if (item == ITEM_JABOCA_BERRY)
            loss += 30;
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[B_POSITION_PLAYER_LEFT], mask);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[B_POSITION_PLAYER_RIGHT], mask);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[B_POSITION_OPPONENT_RIGHT], mask);
        EXPECT_LT(playerLeft->hp, 121);
        EXPECT_LT(playerRight->hp, playerRight->maxHP);
        EXPECT_LT(opponentRight->hp, opponentRight->maxHP);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + justified);
        EXPECT_EQ(playerLeft->statStages[STAT_DEF], DEFAULT_STAT_STAGE + stamina - armor);
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + berserk);
        EXPECT_EQ(playerLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + rattled + 2 * armor);
        EXPECT_EQ(playerRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1 + 2 * (item == ITEM_WEAKNESS_POLICY));
        EXPECT_EQ(playerRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 2 * (item == ITEM_WEAKNESS_POLICY));
        EXPECT_EQ(playerLeft->item, rightCard ? ITEM_RED_CARD : ITEM_NONE);
        EXPECT_EQ(playerRight->item, item == ITEM_ROCKY_HELMET || (item == ITEM_RED_CARD && !rightCard) ? item : ITEM_NONE);
        EXPECT_EQ(GetMonData(&gEnemyParty[0], MON_DATA_HP, NULL), 240 - loss);
        EXPECT_EQ(opponentLeft->species, SPECIES_ABRA);
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_EQ(opponentLeft->item, ITEM_LIFE_ORB);
    }
}
