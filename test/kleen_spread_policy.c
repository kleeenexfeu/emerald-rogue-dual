#include "global.h"
#include "test/battle.h"

// Kleen | Brutal Swing is physical, Dark, makes contact and hits the partner.
// Each trait below must actually trigger on the same hit as Weakness Policy.
static const u16 sPolicyTraits[] =
{
    ABILITY_JUSTIFIED, ABILITY_RATTLED, ABILITY_STAMINA, ABILITY_WEAK_ARMOR,
    ABILITY_BERSERK, ABILITY_ROUGH_SKIN, ABILITY_IRON_BARBS, ABILITY_COLOR_CHANGE,
};

static bool32 PolicyRetaliates(u32 trait)
{
    return trait == ABILITY_ROUGH_SKIN || trait == ABILITY_IRON_BARBS;
}

static void CheckPolicyHolder(struct BattlePokemon *mon, u32 primary, u32 innate, u32 item)
{
    u32 boost = item == ITEM_WEAKNESS_POLICY ? 2 : 0;
    bool32 justified = primary == ABILITY_JUSTIFIED || innate == ABILITY_JUSTIFIED;
    bool32 berserk = primary == ABILITY_BERSERK || innate == ABILITY_BERSERK;
    bool32 stamina = primary == ABILITY_STAMINA || innate == ABILITY_STAMINA;
    bool32 armor = primary == ABILITY_WEAK_ARMOR || innate == ABILITY_WEAK_ARMOR;
    bool32 rattled = primary == ABILITY_RATTLED || innate == ABILITY_RATTLED;
    bool32 changed = primary == ABILITY_COLOR_CHANGE || innate == ABILITY_COLOR_CHANGE;

    EXPECT_LT(0, mon->hp);
    EXPECT_LT(mon->hp, 200);
    EXPECT_EQ(mon->ability, primary);
    EXPECT_EQ(mon->innate, innate);
    EXPECT_EQ(mon->item, boost ? ITEM_NONE : item);
    EXPECT_EQ(mon->statStages[STAT_ATK], DEFAULT_STAT_STAGE + boost + justified);
    EXPECT_EQ(mon->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + boost + berserk);
    EXPECT_EQ(mon->statStages[STAT_DEF], DEFAULT_STAT_STAGE + stamina - armor);
    EXPECT_EQ(mon->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + rattled + 2 * armor);
    EXPECT_EQ(mon->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE);
    EXPECT_EQ(mon->type1, changed ? TYPE_DARK : TYPE_PSYCHIC);
}

DOUBLE_BATTLE_TEST("Kleen spread Weakness Policy stacks with both traits on multiple holders and competing Helmet")
{
    u32 a, b, variant;
    u32 primary = 0, innate = 0, partnerItem = 0;

    // 8 primaries x 7 different innates x 2 partner items = 112 cases.
    for (a = 0; a < ARRAY_COUNT(sPolicyTraits); a++)
    {
        for (b = 0; b < ARRAY_COUNT(sPolicyTraits); b++)
        {
            if (a == b)
                continue;
            for (variant = 0; variant < 2; variant++)
            {
                PARAMETRIZE {
                    primary = sPolicyTraits[a];
                    innate = sPolicyTraits[b];
                    partnerItem = variant ? ITEM_ROCKY_HELMET : ITEM_WEAKNESS_POLICY;
                }
            }
        }
    }

    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(480); HP(480); Attack(40); }
        PLAYER(SPECIES_WYNAUT) {
            MaxHP(400); HP(201); Defense(100);
            Ability(ABILITY_STAMINA); Innate(ABILITY_WEAK_ARMOR); Item(partnerItem);
        }
        OPPONENT(SPECIES_ABRA) {
            MaxHP(400); HP(201); Defense(100);
            Ability(primary); Innate(innate); Item(ITEM_WEAKNESS_POLICY);
        }
        OPPONENT(SPECIES_KADABRA) {
            MaxHP(400); HP(201); Defense(100);
            Ability(ABILITY_JUSTIFIED); Innate(ABILITY_RATTLED); Item(ITEM_WEAKNESS_POLICY);
        }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_BRUTAL_SWING); }
    } SCENE {
        HP_BAR(opponentLeft);
        HP_BAR(playerRight);
        HP_BAR(opponentRight);
        MESSAGE("Super effective on Abra, Wynaut and Kadabra!");
        if (PolicyRetaliates(primary)) {
            ABILITY_POPUP(opponentLeft, primary);
            HP_BAR(playerLeft, damage: 60);
        }
        if (PolicyRetaliates(innate)) {
            ABILITY_POPUP(opponentLeft, innate);
            HP_BAR(playerLeft, damage: 60);
        }
        if (partnerItem == ITEM_ROCKY_HELMET) {
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, playerRight);
            HP_BAR(playerLeft, damage: 80);
        }
        ABILITY_POPUP(playerRight, ABILITY_STAMINA);
        ABILITY_POPUP(playerRight, ABILITY_WEAK_ARMOR);
        if (!PolicyRetaliates(primary))
            ABILITY_POPUP(opponentLeft, primary);
        if (!PolicyRetaliates(innate))
            ABILITY_POPUP(opponentLeft, innate);
        ABILITY_POPUP(opponentRight, ABILITY_JUSTIFIED);
        ABILITY_POPUP(opponentRight, ABILITY_RATTLED);

        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponentLeft);
        MESSAGE("Using WeaknssPolicy, the Attack of Foe Abra sharply rose!");
        MESSAGE("Using WeaknssPolicy, the Sp. Atk of Foe Abra sharply rose!");
        if (partnerItem == ITEM_WEAKNESS_POLICY)
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, playerRight);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponentRight);
        NOT ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT);
    } THEN {
        u32 battler;
        u32 mask = gBitTable[B_POSITION_OPPONENT_LEFT] | gBitTable[B_POSITION_PLAYER_RIGHT] | gBitTable[B_POSITION_OPPONENT_RIGHT];
        for (battler = 1; battler < MAX_BATTLERS_COUNT; battler++)
            EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[battler], mask);

        EXPECT_EQ(playerLeft->hp, 480 - 60 * (PolicyRetaliates(primary) + PolicyRetaliates(innate))
                                     - 80 * (partnerItem == ITEM_ROCKY_HELMET));
        CheckPolicyHolder(opponentLeft, primary, innate, ITEM_WEAKNESS_POLICY);
        CheckPolicyHolder(playerRight, ABILITY_STAMINA, ABILITY_WEAK_ARMOR, partnerItem);
        CheckPolicyHolder(opponentRight, ABILITY_JUSTIFIED, ABILITY_RATTLED, ITEM_WEAKNESS_POLICY);
    }
}
