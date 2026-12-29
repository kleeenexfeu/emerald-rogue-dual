#include "global.h"
#include "test/battle.h"

// Kleen | Drain is rounded on each recipient. Shell Bell uses the sum of
// HP actually lost, while Life Orb charges just once, after all drains.
static const u16 sDrainItems[] =
{
    ITEM_NONE, ITEM_BIG_ROOT, ITEM_SHELL_BELL, ITEM_LIFE_ORB,
};

static s32 DrainFromHit(s32 lost, u32 item)
{
    s32 drain = (lost + 1) / 2;
    return item == ITEM_BIG_ROOT ? drain * 13 / 10 : drain;
}

static s32 DrainItemDelta(s32 total, u32 item)
{
    if (item == ITEM_SHELL_BELL)
        return max(1, total / 8);
    if (item == ITEM_LIFE_ORB)
        return -32; // 320 maximum HP in every fixture.
    return 0;
}

static void CheckDrainBars(u32 mask)
{
    u32 battler;
    for (battler = 1; battler < MAX_BATTLERS_COUNT; battler++)
        if (mask & gBitTable[battler])
            EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[battler], mask);
}

DOUBLE_BATTLE_TEST("Kleen spread Parabolic Charge drains actual losses from both foes and its ally on overkill")
{
    u32 idx, item = 0;
    for (idx = 0; idx < ARRAY_COUNT(sDrainItems); idx++)
        PARAMETRIZE { item = sDrainItems[idx]; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(320); HP(100); SpAttack(500); Item(item); }
        PLAYER(SPECIES_WYNAUT) { HP(1); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_ABRA) { HP(9); }
        OPPONENT(SPECIES_KADABRA) { HP(15); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_PARABOLIC_CHARGE);
            SEND_OUT(playerRight, 2);
            SEND_OUT(opponentLeft, 2);
            SEND_OUT(opponentRight, 3);
        }
    } SCENE {
        HP_BAR(opponentLeft, damage: 9);
        HP_BAR(playerRight, damage: 1);
        HP_BAR(opponentRight, damage: 15);
        HP_BAR(playerLeft, damage: -1);
        HP_BAR(playerLeft, damage: item == ITEM_BIG_ROOT ? -6 : -5);
        HP_BAR(playerLeft, damage: item == ITEM_BIG_ROOT ? -10 : -8);
        MESSAGE("Abra, Wynaut and Kadabra fainted!");
        if (item == ITEM_LIFE_ORB)
            HP_BAR(playerLeft, damage: 32);
        if (item == ITEM_SHELL_BELL)
            HP_BAR(playerLeft, damage: -3);
        NOT HP_BAR(playerLeft);
    } THEN {
        CheckDrainBars(0xE);
        EXPECT_EQ(playerLeft->hp, 100 + (item == ITEM_BIG_ROOT ? 17 : 14) + DrainItemDelta(25, item));
        EXPECT_EQ(playerLeft->item, item);
        EXPECT_EQ(GetMonData(&gPlayerParty[1], MON_DATA_HP, NULL), 0);
        EXPECT_EQ(GetMonData(&gEnemyParty[0], MON_DATA_HP, NULL), 0);
        EXPECT_EQ(GetMonData(&gEnemyParty[1], MON_DATA_HP, NULL), 0);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Parabolic Charge reverses only the Liquid Ooze share in each position")
{
    u32 idx, pos, item = 0, ooze = 0;
    s16 left, ally, right, first, second, third;
    for (idx = 0; idx < ARRAY_COUNT(sDrainItems); idx++)
        for (pos = 1; pos < MAX_BATTLERS_COUNT; pos++)
            PARAMETRIZE { item = sDrainItems[idx]; ooze = pos; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(320); HP(150); SpAttack(70); Item(item); }
        PLAYER(SPECIES_WYNAUT) {
            MaxHP(320); HP(320); SpDefense(100);
            if (ooze == B_POSITION_PLAYER_RIGHT) Innate(ABILITY_LIQUID_OOZE);
        }
        OPPONENT(SPECIES_ABRA) {
            MaxHP(320); HP(320); SpDefense(75);
            if (ooze == B_POSITION_OPPONENT_LEFT) Ability(ABILITY_LIQUID_OOZE);
        }
        OPPONENT(SPECIES_KADABRA) {
            MaxHP(320); HP(320); SpDefense(150);
            if (ooze == B_POSITION_OPPONENT_RIGHT) Innate(ABILITY_LIQUID_OOZE);
        }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_PARABOLIC_CHARGE); }
    } SCENE {
        HP_BAR(opponentLeft, captureDamage: &left);
        HP_BAR(playerRight, captureDamage: &ally);
        HP_BAR(opponentRight, captureDamage: &right);
        if (ooze == B_POSITION_PLAYER_RIGHT)
            ABILITY_POPUP(playerRight, ABILITY_LIQUID_OOZE);
        HP_BAR(playerLeft, captureDamage: &first);
        if (ooze == B_POSITION_OPPONENT_LEFT)
            ABILITY_POPUP(opponentLeft, ABILITY_LIQUID_OOZE);
        HP_BAR(playerLeft, captureDamage: &second);
        if (ooze == B_POSITION_OPPONENT_RIGHT)
            ABILITY_POPUP(opponentRight, ABILITY_LIQUID_OOZE);
        HP_BAR(playerLeft, captureDamage: &third);
        if (item == ITEM_LIFE_ORB)
            HP_BAR(playerLeft, damage: 32);
        if (item == ITEM_SHELL_BELL)
            HP_BAR(playerLeft);
        NOT HP_BAR(playerLeft);
    } THEN {
        CheckDrainBars(0xE);
        EXPECT_EQ(opponentLeft->hp, 320 - left);
        EXPECT_EQ(playerRight->hp, 320 - ally);
        EXPECT_EQ(opponentRight->hp, 320 - right);
        EXPECT_EQ(first, DrainFromHit(ally, item) * (ooze == B_POSITION_PLAYER_RIGHT ? 1 : -1));
        EXPECT_EQ(second, DrainFromHit(left, item) * (ooze == B_POSITION_OPPONENT_LEFT ? 1 : -1));
        EXPECT_EQ(third, DrainFromHit(right, item) * (ooze == B_POSITION_OPPONENT_RIGHT ? 1 : -1));
        EXPECT_EQ(playerLeft->hp, 150 - first - second - third + DrainItemDelta(left + ally + right, item));
        EXPECT_EQ(playerLeft->item, item);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Parabolic Charge skips immunity and absorption without gaining a minimum drain")
{
    u32 idx, kind, item = 0, immunity = 0;
    s16 left, right;
    enum { GROUND, MOTOR_DRIVE, VOLT_ABSORB, PROTECTED };
    for (idx = 0; idx < ARRAY_COUNT(sDrainItems); idx++)
        for (kind = GROUND; kind <= PROTECTED; kind++)
            PARAMETRIZE { item = sDrainItems[idx]; immunity = kind; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(320); HP(100); SpAttack(70); Item(item); }
        PLAYER(immunity == GROUND ? SPECIES_DIGLETT : SPECIES_WYNAUT) {
            MaxHP(320); HP(100);
            if (immunity == MOTOR_DRIVE) Innate(ABILITY_MOTOR_DRIVE);
            if (immunity == VOLT_ABSORB) Ability(ABILITY_VOLT_ABSORB);
        }
        OPPONENT(SPECIES_ABRA) { MaxHP(320); HP(320); SpDefense(75); }
        OPPONENT(SPECIES_KADABRA) { MaxHP(320); HP(320); SpDefense(150); }
    } WHEN {
        TURN {
            if (immunity == PROTECTED) MOVE(playerRight, MOVE_PROTECT);
            MOVE(playerLeft, MOVE_PARABOLIC_CHARGE);
        }
    } SCENE {
        if (immunity == MOTOR_DRIVE)
            ABILITY_POPUP(playerRight, ABILITY_MOTOR_DRIVE);
        if (immunity == VOLT_ABSORB) {
            ABILITY_POPUP(playerRight, ABILITY_VOLT_ABSORB);
            HP_BAR(playerRight, damage: -80);
        }
        HP_BAR(opponentLeft, captureDamage: &left);
        HP_BAR(opponentRight, captureDamage: &right);
        NOT HP_BAR(playerRight);
    } THEN {
        CheckDrainBars(0xA);
        EXPECT_EQ(playerRight->hp, immunity == VOLT_ABSORB ? 180 : 100);
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + (immunity == MOTOR_DRIVE));
        EXPECT_EQ(playerLeft->hp, 100 + DrainFromHit(left, item) + DrainFromHit(right, item)
                                     + DrainItemDelta(left + right, item));
        EXPECT_EQ(playerLeft->item, item);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Matcha Gotcha drains each foe before checking its burn and excludes residual damage")
{
    u32 idx, kind, item = 0, mode = 0;
    s16 left, right, healLeft, healRight;
    enum { BOTH_BURN, HEATPROOF, MAGIC_GUARD, RAWST, VEIL, DUST, CLOAK, FIRE_TYPE, NO_PROC };
    for (idx = 0; idx < ARRAY_COUNT(sDrainItems); idx++)
        for (kind = BOTH_BURN; kind <= NO_PROC; kind++)
            PARAMETRIZE { item = sDrainItems[idx]; mode = kind; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(320); HP(100); SpAttack(70); Item(item); }
        PLAYER(SPECIES_WYNAUT) { Innate(ABILITY_LIQUID_OOZE); }
        OPPONENT(mode == FIRE_TYPE ? SPECIES_CHARMANDER : SPECIES_WOBBUFFET) {
            MaxHP(320); HP(320); SpDefense(75);
            if (mode == HEATPROOF) Innate(ABILITY_HEATPROOF);
            if (mode == MAGIC_GUARD) Ability(ABILITY_MAGIC_GUARD);
            if (mode == RAWST) Item(ITEM_RAWST_BERRY);
            if (mode == VEIL) Innate(ABILITY_WATER_VEIL);
            if (mode == DUST) Ability(ABILITY_SHIELD_DUST);
            if (mode == CLOAK) Item(ITEM_COVERT_CLOAK);
        }
        OPPONENT(SPECIES_WYNAUT) { MaxHP(320); HP(320); SpDefense(150); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_MATCHA_GOTCHA, secondaryEffect: mode != NO_PROC); }
    } SCENE {
        HP_BAR(opponentLeft, captureDamage: &left);
        HP_BAR(opponentRight, captureDamage: &right);
        HP_BAR(playerLeft, captureDamage: &healLeft);
        if (mode <= RAWST)
            STATUS_ICON(opponentLeft, burn: TRUE);
        HP_BAR(playerLeft, captureDamage: &healRight);
        if (mode != NO_PROC)
            STATUS_ICON(opponentRight, burn: TRUE);
        if (item == ITEM_LIFE_ORB)
            HP_BAR(playerLeft, damage: 32);
        if (item == ITEM_SHELL_BELL)
            HP_BAR(playerLeft);
        NOT HP_BAR(playerLeft);
    } THEN {
        CheckDrainBars(0xA);
        EXPECT_EQ(healLeft, -DrainFromHit(left, item));
        EXPECT_EQ(healRight, -DrainFromHit(right, item));
        EXPECT_EQ(playerLeft->hp, 100 - healLeft - healRight + DrainItemDelta(left + right, item));
        EXPECT_EQ(playerLeft->item, item);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
        EXPECT_EQ(playerRight->status1, STATUS1_NONE);
        EXPECT_EQ(opponentLeft->status1, mode <= MAGIC_GUARD ? STATUS1_BURN : STATUS1_NONE);
        EXPECT_EQ(opponentRight->status1, mode != NO_PROC ? STATUS1_BURN : STATUS1_NONE);
        EXPECT_EQ(opponentLeft->item, mode == CLOAK ? ITEM_COVERT_CLOAK : ITEM_NONE);
        EXPECT_EQ(opponentLeft->hp, 320 - left - (mode == BOTH_BURN ? 20 : mode == HEATPROOF ? 10 : 0));
        EXPECT_EQ(opponentRight->hp, 320 - right - (mode == NO_PROC ? 0 : 20));
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Matcha Gotcha drains remaining Substitute HP without burning its owner")
{
    u32 idx, kind, item = 0, breaks = 0;
    s16 right, subDrain, realDrain;
    for (idx = 0; idx < ARRAY_COUNT(sDrainItems); idx++)
        for (kind = 0; kind < 2; kind++)
            PARAMETRIZE { item = sDrainItems[idx]; breaks = kind; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(320); HP(100); SpAttack(70); Item(item); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) {
            MaxHP(breaks ? 36 : 400); HP(breaks ? 36 : 400); SpDefense(100);
        }
        OPPONENT(SPECIES_WYNAUT) { MaxHP(320); HP(320); SpDefense(150); }
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_SUBSTITUTE); }
        TURN { MOVE(playerLeft, MOVE_MATCHA_GOTCHA); }
    } SCENE {
        HP_BAR(opponentLeft, damage: breaks ? 9 : 100);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_MATCHA_GOTCHA, playerLeft);
        HP_BAR(opponentRight, captureDamage: &right);
        HP_BAR(playerLeft, captureDamage: &subDrain);
        HP_BAR(playerLeft, captureDamage: &realDrain);
        STATUS_ICON(opponentRight, burn: TRUE);
        NOT STATUS_ICON(opponentLeft, burn: TRUE);
    } THEN {
        u32 remaining = gDisableStructs[B_POSITION_OPPONENT_LEFT].substituteHP;
        s32 lost = (breaks ? 9 : 100) - remaining;
        CheckDrainBars(0x8);
        EXPECT_EQ(remaining == 0, breaks);
        EXPECT_GT(lost, 0);
        EXPECT_EQ(opponentLeft->hp, breaks ? 27 : 300);
        EXPECT_EQ(opponentLeft->status1, STATUS1_NONE);
        EXPECT_EQ(opponentRight->status1, STATUS1_BURN);
        EXPECT_EQ(opponentRight->hp, 320 - right - 20);
        EXPECT_EQ(subDrain, -DrainFromHit(lost, item));
        EXPECT_EQ(realDrain, -DrainFromHit(right, item));
        EXPECT_EQ(playerLeft->hp, 100 - subDrain - realDrain + DrainItemDelta(lost + right, item));
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Disguise costs the target HP but contributes zero drain or Shell Bell recovery")
{
    u32 idx, kind, item = 0, move = 0;
    s16 loss, disguise;
    for (idx = 0; idx < ARRAY_COUNT(sDrainItems); idx++)
        for (kind = 0; kind < 2; kind++)
            PARAMETRIZE { item = sDrainItems[idx]; move = kind ? MOVE_MATCHA_GOTCHA : MOVE_PARABOLIC_CHARGE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(320); HP(100); SpAttack(70); Item(item); }
        PLAYER(SPECIES_DIGLETT);
        OPPONENT(SPECIES_MIMIKYU_DISGUISED) { Ability(ABILITY_DISGUISE); }
        OPPONENT(SPECIES_WYNAUT) { MaxHP(320); HP(320); SpDefense(100); }
    } WHEN {
        TURN { MOVE(playerLeft, move, secondaryEffect: FALSE); }
    } SCENE {
        HP_BAR(opponentRight, captureDamage: &loss);
        ABILITY_POPUP(opponentLeft, ABILITY_DISGUISE);
        HP_BAR(opponentLeft, captureDamage: &disguise);
    } THEN {
        CheckDrainBars(0x8);
        EXPECT_EQ(opponentLeft->species, SPECIES_MIMIKYU_BUSTED);
        EXPECT_EQ(disguise, opponentLeft->maxHP / 8);
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP - disguise);
        EXPECT_EQ(opponentRight->hp, 320 - loss);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
        EXPECT_EQ(playerLeft->hp, 100 + DrainFromHit(loss, item) + DrainItemDelta(loss, item));
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Matcha Gotcha at full HP still burns and Liquid Ooze still hurts")
{
    u32 idx, kind, item = 0, ooze = 0;
    s16 left, right;
    for (idx = 0; idx < ARRAY_COUNT(sDrainItems); idx++)
        for (kind = 0; kind < 2; kind++)
            PARAMETRIZE { item = sDrainItems[idx]; ooze = kind; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(320); HP(320); SpAttack(70); Item(item); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(320); HP(320); SpDefense(150); }
        OPPONENT(SPECIES_WYNAUT) {
            MaxHP(320); HP(320); SpDefense(75);
            if (ooze) Innate(ABILITY_LIQUID_OOZE);
        }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_MATCHA_GOTCHA); }
    } SCENE {
        HP_BAR(opponentLeft, captureDamage: &left);
        HP_BAR(opponentRight, captureDamage: &right);
        NOT HP_BAR(playerLeft);
        STATUS_ICON(opponentLeft, burn: TRUE);
        if (ooze) {
            ABILITY_POPUP(opponentRight, ABILITY_LIQUID_OOZE);
            HP_BAR(playerLeft);
        } else {
            NOT HP_BAR(playerLeft);
        }
        STATUS_ICON(opponentRight, burn: TRUE);
        if (item == ITEM_LIFE_ORB)
            HP_BAR(playerLeft, damage: 32);
        if (ooze && item == ITEM_SHELL_BELL)
            HP_BAR(playerLeft);
        NOT HP_BAR(playerLeft);
    } THEN {
        CheckDrainBars(0xA);
        EXPECT_EQ(opponentLeft->hp, 320 - left - 20);
        EXPECT_EQ(opponentRight->hp, 320 - right - 20);
        EXPECT_EQ(opponentLeft->status1, STATUS1_BURN);
        EXPECT_EQ(opponentRight->status1, STATUS1_BURN);
        EXPECT_EQ(playerLeft->hp, 320 - (ooze ? DrainFromHit(right, item) : 0)
                                      + (ooze || item != ITEM_SHELL_BELL ? DrainItemDelta(left + right, item) : 0));
        EXPECT_EQ(playerLeft->item, item);
    }
}

// Kleen | A reflected burn must charge one end-of-turn tick to the user.
// Force the reflecting trait into either slot and vary the affected foe.
DOUBLE_BATTLE_TEST("Kleen spread Matcha Gotcha Synchronize burn is separate from both drains and Life Orb")
{
    u32 idx, kind, item = 0, innate = 0;
    s16 left, right;
    for (idx = 0; idx < ARRAY_COUNT(sDrainItems); idx++)
        for (kind = 0; kind < 2; kind++)
            PARAMETRIZE { item = sDrainItems[idx]; innate = kind; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(320); HP(100); SpAttack(70); Item(item); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) {
            MaxHP(320); HP(320); SpDefense(75);
            if (!innate) Ability(ABILITY_SYNCHRONIZE);
        }
        OPPONENT(SPECIES_WYNAUT) {
            MaxHP(320); HP(320); SpDefense(150);
            if (innate) Innate(ABILITY_SYNCHRONIZE);
        }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_MATCHA_GOTCHA); }
    } SCENE {
        HP_BAR(opponentLeft, captureDamage: &left);
        HP_BAR(opponentRight, captureDamage: &right);
        STATUS_ICON(opponentLeft, burn: TRUE);
        STATUS_ICON(opponentRight, burn: TRUE);
        ABILITY_POPUP(innate ? opponentRight : opponentLeft, ABILITY_SYNCHRONIZE);
        STATUS_ICON(playerLeft, burn: TRUE);
        if (item == ITEM_LIFE_ORB)
            HP_BAR(playerLeft, damage: 32);
        HP_BAR(playerLeft, damage: 20);
        NOT HP_BAR(playerLeft);
    } THEN {
        CheckDrainBars(0xA);
        EXPECT_EQ(playerLeft->status1, STATUS1_BURN);
        EXPECT_EQ(playerLeft->hp, 100 + DrainFromHit(left, item) + DrainFromHit(right, item)
                                     + DrainItemDelta(left + right, item) - 20);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
        EXPECT_EQ(playerRight->status1, STATUS1_NONE);
        EXPECT_EQ(opponentLeft->hp, 320 - left - 20);
        EXPECT_EQ(opponentRight->hp, 320 - right - 20);
    }
}
