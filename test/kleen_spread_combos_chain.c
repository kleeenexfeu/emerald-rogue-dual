#include "global.h"
#include "test/battle.h"

// Kleen | All moves here keep their actual scripts and targeting. Only
// Toxic Chain's roll is forced in the doubles tests. The single battle
// exercises both outcomes using the weights supplied by the battle engine.
#define CHAIN_FOES (gBitTable[B_POSITION_OPPONENT_LEFT] | gBitTable[B_POSITION_OPPONENT_RIGHT])
#define CHAIN_ALL (CHAIN_FOES | gBitTable[B_POSITION_PLAYER_RIGHT])
#define FIRST_POISON_TICK (STATUS1_TOXIC_POISON | STATUS1_TOXIC_TURN(1))

static void CheckChainBars(u32 mask)
{
    for (u32 b = 1; b < MAX_BATTLERS_COUNT; ++b)
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[b], (mask & gBitTable[b]) ? mask : 0);
}

SINGLE_BATTLE_TEST("Kleen spread variety chain Toxic Chain badly poisons on 30 percent of eligible hits")
{
    PASSES_RANDOMLY(3, 10, RNG_TOXIC_CHAIN);
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TOXIC_CHAIN); }
        OPPONENT(SPECIES_WYNAUT) { MaxHP(320); HP(320); }
    } WHEN {
        TURN { MOVE(player, MOVE_WATER_GUN); }
    } SCENE {
        HP_BAR(opponent);
        ABILITY_POPUP(player, ABILITY_TOXIC_CHAIN);
        STATUS_ICON(opponent, badPoison: TRUE);
        HP_BAR(opponent, damage: 20);
    }
}

// 401 HP costs 201. Test both sides of that exact boundary and distinguish
// Magic Guard from Rock Head. A paid self-KO must finish all three rolls
// before the reserve takes over. The two cures and the uncured last slot
// distinguish three procs from a single status being applied repeatedly.
DOUBLE_BATTLE_TEST("Kleen spread variety chain Mind Blown pays once, then checks each survivor and its berry")
{
    enum { NORMAL, ROCK_HEAD, LIFE_ORB, ONE_HP, SELF_KO, GUARD, UNNERVE, PROTECT, FLASH_FIRE, DAMP, NO_PROC };
    u32 a, b, mode = 0;
    bool32 innate = FALSE;
    s16 left, partner, right;
    for (a = NORMAL; a <= NO_PROC; ++a)
        for (b = 0; b < 2; ++b)
            PARAMETRIZE { mode = a; innate = b; }
    u32 other = mode == GUARD ? ABILITY_MAGIC_GUARD : mode == ROCK_HEAD ? ABILITY_ROCK_HEAD
              : mode == UNNERVE ? ABILITY_UNNERVE : ABILITY_STAMINA;
    u32 hp = mode == GUARD ? 1 : mode == ONE_HP ? 202 : mode == SELF_KO ? 201 : 401;
    bool32 active = mode != DAMP;
    bool32 hitLeft = active && mode != PROTECT && mode != FLASH_FIRE;
    bool32 proc = active && mode != NO_PROC;
    bool32 leftCured = hitLeft && proc && mode != UNNERVE;

    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            Speed(5); SpAttack(45); MaxHP(401); HP(hp);
            Ability(innate ? other : ABILITY_TOXIC_CHAIN);
            Innate(innate ? ABILITY_TOXIC_CHAIN : other);
            if (mode == LIFE_ORB || mode == GUARD) Item(ITEM_LIFE_ORB);
        }
        PLAYER(SPECIES_WYNAUT) {
            Speed(30); MaxHP(320); HP(320); SpDefense(200);
            Ability(ABILITY_UNBURDEN); Item(ITEM_PECHA_BERRY);
        }
        PLAYER(SPECIES_FLYGON) { Speed(40); }
        OPPONENT(SPECIES_GRUMPIG) {
            Speed(10); MaxHP(320); HP(320); SpDefense(200); Item(ITEM_LUM_BERRY);
            Ability(ABILITY_STAMINA);
            if (mode == FLASH_FIRE) Innate(ABILITY_FLASH_FIRE);
        }
        OPPONENT(SPECIES_ABRA) {
            Speed(20); MaxHP(320); HP(320); SpDefense(200);
            Ability(ABILITY_STAMINA);
            if (mode == DAMP) Innate(ABILITY_DAMP);
        }
    } WHEN {
        TURN {
            if (mode == PROTECT) MOVE(opponentLeft, MOVE_PROTECT);
            MOVE(playerLeft, MOVE_MIND_BLOWN, WITH_RNG(RNG_TOXIC_CHAIN, mode != NO_PROC));
            if (mode == SELF_KO) SEND_OUT(playerLeft, 2);
        }
    } SCENE {
        if (!active) {
            ABILITY_POPUP(opponentRight, ABILITY_DAMP);
        } else {
            if (mode == GUARD) NOT HP_BAR(playerLeft);
            else HP_BAR(playerLeft, damage: 201);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_MIND_BLOWN, playerLeft);
            if (hitLeft) HP_BAR(opponentLeft, captureDamage: &left);
            HP_BAR(playerRight, captureDamage: &partner);
            HP_BAR(opponentRight, captureDamage: &right);
            if (proc) {
                if (hitLeft) {
                    ABILITY_POPUP(playerLeft, ABILITY_TOXIC_CHAIN);
                    STATUS_ICON(opponentLeft, badPoison: TRUE);
                }
                ABILITY_POPUP(playerLeft, ABILITY_TOXIC_CHAIN);
                STATUS_ICON(playerRight, badPoison: TRUE);
                ABILITY_POPUP(playerLeft, ABILITY_TOXIC_CHAIN);
                STATUS_ICON(opponentRight, badPoison: TRUE);
            }
            if (mode == LIFE_ORB) HP_BAR(playerLeft, damage: 40);
            if (mode == SELF_KO) MESSAGE("Wobbuffet fainted!");
        }
        NONE_OF {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_MIND_BLOWN, playerLeft);
            ABILITY_POPUP(playerLeft, ABILITY_TOXIC_CHAIN);
            HP_BAR(playerLeft);
        }
    } THEN {
        CheckChainBars(!active ? 0 : hitLeft ? CHAIN_ALL : CHAIN_ALL & ~gBitTable[B_POSITION_OPPONENT_LEFT]);
        u32 cost = !active || mode == GUARD ? 0 : 201 + (mode == LIFE_ORB ? 40 : 0);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HP, NULL), hp - cost);
        EXPECT_EQ(playerLeft->species, mode == SELF_KO ? SPECIES_FLYGON : SPECIES_WOBBUFFET);
        EXPECT_EQ(playerLeft->hp, mode == SELF_KO ? playerLeft->maxHP : hp - cost);
        EXPECT_EQ(playerLeft->status1, STATUS1_NONE);
        EXPECT_EQ(opponentLeft->hp, 320 - (hitLeft ? left : 0) - (mode == UNNERVE ? 20 : 0));
        EXPECT_EQ(opponentLeft->statStages[STAT_DEF], DEFAULT_STAT_STAGE + hitLeft);
        EXPECT_EQ(opponentLeft->item, leftCured ? ITEM_NONE : ITEM_LUM_BERRY);
        EXPECT_EQ(opponentLeft->status1, mode == UNNERVE ? FIRST_POISON_TICK : STATUS1_NONE);
        EXPECT_EQ(playerRight->hp, 320 - (active ? partner : 0));
        EXPECT_EQ(playerRight->item, proc ? ITEM_NONE : ITEM_PECHA_BERRY);
        EXPECT_EQ(playerRight->status1, STATUS1_NONE);
        EXPECT_EQ(!!(gBattleResources->flags->flags[B_POSITION_PLAYER_RIGHT] & RESOURCE_FLAG_UNBURDEN), proc);
        EXPECT_EQ(opponentRight->hp, 320 - (active ? right : 0) - (proc ? 20 : 0));
        EXPECT_EQ(opponentRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + active);
        EXPECT_EQ(opponentRight->status1, proc ? FIRST_POISON_TICK : STATUS1_NONE);
    }
}

// Four real targeting/contact combinations. Protective Pads and Long Reach
// suppress contact only. Magic Guard on the last holder suppresses poison
// damage, while Poison Heal on a hit partner turns it into recovery.
DOUBLE_BATTLE_TEST("Kleen spread variety chain checks contact, secondary blockers and residuals separately")
{
    static const u16 moves[] = { MOVE_BRUTAL_SWING, MOVE_BREAKING_SWIPE, MOVE_SURF, MOVE_HYPER_VOICE };
    enum { NORMAL, PADS, LONG_REACH, GUARD, BLOCKERS, NO_PROC };
    u32 a, b, mode = 0, move = MOVE_NONE;
    s16 left, partner, right;
    for (a = 0; a < ARRAY_COUNT(moves); ++a)
        for (b = NORMAL; b <= NO_PROC; ++b)
            PARAMETRIZE { move = moves[a]; mode = b; }
    bool32 ally = move == MOVE_BRUTAL_SWING || move == MOVE_SURF;
    bool32 hurt = (move == MOVE_BRUTAL_SWING || move == MOVE_BREAKING_SWIPE)
               && mode != PADS && mode != LONG_REACH && mode != GUARD;
    bool32 proc = mode != NO_PROC && mode != BLOCKERS;
    bool32 lower = move == MOVE_BREAKING_SWIPE && mode != BLOCKERS;

    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            Attack(45); SpAttack(45); MaxHP(240); HP(240);
            Innate(ABILITY_TOXIC_CHAIN);
            if (mode == LONG_REACH) Ability(ABILITY_LONG_REACH);
            if (mode == GUARD) Ability(ABILITY_MAGIC_GUARD);
            if (mode == PADS) Item(ITEM_PROTECTIVE_PADS);
        }
        PLAYER(SPECIES_WYNAUT) {
            MaxHP(320); HP(200); Ability(ABILITY_POISON_HEAL);
            Innate(mode == BLOCKERS ? ABILITY_IMMUNITY : ABILITY_STAMINA);
        }
        OPPONENT(SPECIES_GRUMPIG) {
            MaxHP(320); HP(320); Ability(ABILITY_ROUGH_SKIN); Item(ITEM_ROCKY_HELMET);
            if (mode == BLOCKERS) Innate(ABILITY_SHIELD_DUST);
        }
        OPPONENT(SPECIES_ABRA) {
            MaxHP(320); HP(320); Defense(150); Ability(ABILITY_STAMINA); Innate(ABILITY_MAGIC_GUARD);
            if (mode == BLOCKERS) Item(ITEM_COVERT_CLOAK);
        }
    } WHEN {
        TURN { MOVE(playerLeft, move, WITH_RNG(RNG_TOXIC_CHAIN, mode != NO_PROC)); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, playerLeft);
        HP_BAR(opponentLeft, captureDamage: &left);
        if (ally) HP_BAR(playerRight, captureDamage: &partner);
        HP_BAR(opponentRight, captureDamage: &right);
        if (hurt) {
            ABILITY_POPUP(opponentLeft, ABILITY_ROUGH_SKIN);
            HP_BAR(playerLeft, damage: 30);
            HP_BAR(playerLeft, damage: 40);
        }
        if (proc) {
            ABILITY_POPUP(playerLeft, ABILITY_TOXIC_CHAIN);
            STATUS_ICON(opponentLeft, badPoison: TRUE);
            if (ally) {
                ABILITY_POPUP(playerLeft, ABILITY_TOXIC_CHAIN);
                STATUS_ICON(playerRight, badPoison: TRUE);
            }
            ABILITY_POPUP(playerLeft, ABILITY_TOXIC_CHAIN);
            STATUS_ICON(opponentRight, badPoison: TRUE);
        }
        NOT ABILITY_POPUP(playerLeft, ABILITY_TOXIC_CHAIN);
    } THEN {
        CheckChainBars(ally ? CHAIN_ALL : CHAIN_FOES);
        EXPECT_EQ(playerLeft->hp, hurt ? 170 : 240);
        EXPECT_EQ(playerLeft->status1, STATUS1_NONE);
        EXPECT_EQ(opponentLeft->hp, 320 - left - (proc ? 20 : 0));
        EXPECT_EQ(opponentLeft->status1, proc ? FIRST_POISON_TICK : STATUS1_NONE);
        EXPECT_EQ(opponentLeft->item, ITEM_ROCKY_HELMET);
        EXPECT_EQ(playerRight->hp, 200 - (ally ? partner : 0) + (ally && proc ? 40 : 0));
        EXPECT_EQ(playerRight->status1, ally && proc ? STATUS1_TOXIC_POISON : STATUS1_NONE);
        EXPECT_EQ(opponentRight->hp, 320 - right);
        EXPECT_EQ(opponentRight->status1, proc ? STATUS1_TOXIC_POISON : STATUS1_NONE);
        EXPECT_EQ(opponentRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE - lower);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE - lower);
    }
}

// A sound move bypasses a Substitute. A conventional spread hit instead
// damages the doll and must not poison its owner. Corrosion bypasses the
// two type immunities, while the other blockers stay target- or side-local.
DOUBLE_BATTLE_TEST("Kleen spread variety chain respects dolls, KO, prior status, type and side protection")
{
    enum { TYPES, CORROSION, IMMUNITIES, VEIL, SAFEGUARD, PREVIOUS, DOLL, KO };
    u32 a, b, mode = 0, move = MOVE_NONE;
    s16 left, right;
    for (a = TYPES; a <= KO; ++a)
        for (b = 0; b < 2; ++b)
            PARAMETRIZE { mode = a; move = b ? MOVE_HYPER_VOICE : MOVE_DAZZLING_GLEAM; }
    bool32 types = mode == TYPES || mode == CORROSION;
    bool32 doll = mode == DOLL && move != MOVE_HYPER_VOICE;
    bool32 procLeft = mode == CORROSION || (mode == DOLL && !doll);
    bool32 procRight = mode >= PREVIOUS || mode == CORROSION;

    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            SpAttack(45); Ability(ABILITY_TOXIC_CHAIN);
            if (mode == CORROSION) Innate(ABILITY_CORROSION);
        }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(types ? SPECIES_GRIMER : SPECIES_GRUMPIG) {
            MaxHP(320); HP(mode == KO ? 1 : 320); SpDefense(180);
            Ability(ABILITY_MAGIC_GUARD);
            if (mode == IMMUNITIES) Innate(ABILITY_IMMUNITY);
            if (mode == VEIL) Innate(ABILITY_PASTEL_VEIL);
            if (mode == PREVIOUS) Status1(STATUS1_BURN);
        }
        OPPONENT(types ? SPECIES_STEELIX : SPECIES_WOBBUFFET) {
            MaxHP(320); HP(320); SpDefense(180);
            Ability(ABILITY_STAMINA);
            if (mode == IMMUNITIES) Innate(ABILITY_PURIFYING_SALT);
        }
        OPPONENT(SPECIES_FLYGON);
    } WHEN {
        if (mode == DOLL) TURN { MOVE(opponentLeft, MOVE_SUBSTITUTE); }
        if (mode == SAFEGUARD) TURN { MOVE(opponentRight, MOVE_SAFEGUARD); }
        TURN {
            MOVE(playerLeft, move, WITH_RNG(RNG_TOXIC_CHAIN, TRUE));
            if (mode == KO) SEND_OUT(opponentLeft, 2);
        }
    } SCENE {
        if (mode == DOLL) HP_BAR(opponentLeft, damage: 80);
        ANIMATION(ANIM_TYPE_MOVE, move, playerLeft);
        if (!doll) HP_BAR(opponentLeft, captureDamage: &left);
        HP_BAR(opponentRight, captureDamage: &right);
        if (procLeft) {
            ABILITY_POPUP(playerLeft, ABILITY_TOXIC_CHAIN);
            STATUS_ICON(opponentLeft, badPoison: TRUE);
        }
        if (procRight) {
            ABILITY_POPUP(playerLeft, ABILITY_TOXIC_CHAIN);
            STATUS_ICON(opponentRight, badPoison: TRUE);
        }
        NOT ABILITY_POPUP(playerLeft, ABILITY_TOXIC_CHAIN);
    } THEN {
        if (mode == DOLL) {
            EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[B_POSITION_OPPONENT_RIGHT],
                      doll ? gBitTable[B_POSITION_OPPONENT_RIGHT] : CHAIN_FOES);
            if (doll) EXPECT_LT(gDisableStructs[B_POSITION_OPPONENT_LEFT].substituteHP, 80);
            else EXPECT_EQ(gDisableStructs[B_POSITION_OPPONENT_LEFT].substituteHP, 80);
        } else {
            CheckChainBars(CHAIN_FOES);
        }
        if (mode == KO) {
            EXPECT_EQ(GetMonData(&gEnemyParty[0], MON_DATA_HP, NULL), 0);
            EXPECT_EQ(GetMonData(&gEnemyParty[0], MON_DATA_STATUS, NULL), STATUS1_NONE);
            EXPECT_EQ(opponentLeft->species, SPECIES_FLYGON);
            EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        } else {
            EXPECT_EQ(opponentLeft->hp, (mode == DOLL ? 240 : 320) - (doll ? 0 : left));
        }
        EXPECT_EQ(opponentLeft->status1, mode == PREVIOUS ? STATUS1_BURN : procLeft ? STATUS1_TOXIC_POISON : STATUS1_NONE);
        EXPECT_EQ(opponentRight->hp, 320 - right - (procRight ? 20 : 0));
        EXPECT_EQ(opponentRight->status1, procRight ? FIRST_POISON_TICK : STATUS1_NONE);
        EXPECT_EQ(opponentRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
        EXPECT_EQ(playerRight->status1, STATUS1_NONE);
    }
}

// Sheer Force removes the move's own forced secondary and Life Orb payment.
// The other ability slot still rolls Toxic Chain once per eligible target.
DOUBLE_BATTLE_TEST("Kleen spread variety chain Sheer Force removes burn or stat loss without erasing Toxic Chain")
{
    u32 a, b, move = MOVE_NONE;
    bool32 innate = FALSE;
    for (a = 0; a < 2; ++a)
        for (b = 0; b < 2; ++b)
            PARAMETRIZE { move = a ? MOVE_LAVA_PLUME : MOVE_BREAKING_SWIPE; innate = b; }
    bool32 ally = move == MOVE_LAVA_PLUME;
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            Attack(45); SpAttack(45); Item(ITEM_LIFE_ORB);
            Ability(innate ? ABILITY_SHEER_FORCE : ABILITY_TOXIC_CHAIN);
            Innate(innate ? ABILITY_TOXIC_CHAIN : ABILITY_SHEER_FORCE);
        }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_GRUMPIG);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, move, secondaryEffect: TRUE, WITH_RNG(RNG_TOXIC_CHAIN, TRUE)); }
    } SCENE {
        HP_BAR(opponentLeft);
        if (ally) HP_BAR(playerRight);
        HP_BAR(opponentRight);
        ABILITY_POPUP(playerLeft, ABILITY_TOXIC_CHAIN);
        STATUS_ICON(opponentLeft, badPoison: TRUE);
        if (ally) {
            ABILITY_POPUP(playerLeft, ABILITY_TOXIC_CHAIN);
            STATUS_ICON(playerRight, badPoison: TRUE);
        }
        ABILITY_POPUP(playerLeft, ABILITY_TOXIC_CHAIN);
        STATUS_ICON(opponentRight, badPoison: TRUE);
        NOT HP_BAR(playerLeft);
    } THEN {
        CheckChainBars(ally ? CHAIN_ALL : CHAIN_FOES);
        EXPECT_EQ(playerLeft->hp, playerLeft->maxHP);
        EXPECT_EQ(playerLeft->item, ITEM_LIFE_ORB);
        EXPECT_EQ(opponentLeft->status1, FIRST_POISON_TICK);
        EXPECT_EQ(playerRight->status1, ally ? FIRST_POISON_TICK : STATUS1_NONE);
        EXPECT_EQ(opponentRight->status1, FIRST_POISON_TICK);
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
    }
}
