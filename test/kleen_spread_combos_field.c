#include "global.h"
#include "test/battle.h"
#include "battle_util.h"
#include "kleen_spread.h"

// Kleen | Wyrmfire uses Dragon matchups on the direct hit. Its field
// damage checks each occupant, even one protected or immune to that hit.
// The Fire type alone does not prevent the residual damage.
DOUBLE_BATTLE_TEST("Kleen spread variety field Wyrmfire only needs one successful hit to scorch the opposing side")
{
    enum { FIRE, DRAGON, FAIRY, PRIMARY_GUARD, INNATE_GUARD, FLASH_FIRE,
           LEFT_PROTECT, RIGHT_PROTECT, BOTH_PROTECT, BOTH_FAIRY };
    u32 a, mode = 0;
    s16 left, right;
    for (a = FIRE; a <= BOTH_FAIRY; ++a)
        PARAMETRIZE { mode = a; }
    GIVEN {
        PLAYER(SPECIES_CHARIZARD) { Speed(200); SpAttack(40); }
        PLAYER(SPECIES_WYNAUT) { Speed(5); }
        OPPONENT(mode == DRAGON ? SPECIES_DRATINI :
                 mode == FAIRY || mode == BOTH_FAIRY ? SPECIES_CLEFAIRY : SPECIES_CHARMANDER) {
            Speed(100); MaxHP(301); HP(301); SpDefense(100);
            if (mode == PRIMARY_GUARD) Ability(ABILITY_MAGIC_GUARD);
            else if (mode == FLASH_FIRE) Ability(ABILITY_FLASH_FIRE);
            else Ability(ABILITY_STAMINA);
            if (mode == INNATE_GUARD) Innate(ABILITY_MAGIC_GUARD);
        }
        OPPONENT(mode == BOTH_FAIRY ? SPECIES_CLEFAIRY : SPECIES_WOBBUFFET) {
            Speed(50); MaxHP(323); HP(323); SpDefense(100); Ability(ABILITY_STAMINA);
        }
    } WHEN {
        TURN {
            if (mode == LEFT_PROTECT || mode == BOTH_PROTECT) MOVE(opponentLeft, MOVE_PROTECT);
            if (mode == RIGHT_PROTECT || mode == BOTH_PROTECT) MOVE(opponentRight, MOVE_PROTECT);
            MOVE(playerLeft, MOVE_WYRMFIRE);
        }
    } SCENE {
        if (mode != BOTH_PROTECT && mode != BOTH_FAIRY) {
            if (mode != FAIRY && mode != LEFT_PROTECT && mode != FLASH_FIRE)
                HP_BAR(opponentLeft, captureDamage: &left);
            if (mode == RIGHT_PROTECT) {
                // Protect moved first, so that slot receives its tick first.
                ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_WYRMFIRE, opponentRight);
                HP_BAR(opponentRight, damage: 53);
            } else {
                HP_BAR(opponentRight, captureDamage: &right);
            }
            if (mode != DRAGON && mode != PRIMARY_GUARD && mode != INNATE_GUARD) {
                ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_WYRMFIRE, opponentLeft);
                HP_BAR(opponentLeft, damage: 50);
            }
            if (mode != RIGHT_PROTECT) {
                ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_WYRMFIRE, opponentRight);
                HP_BAR(opponentRight, damage: 53);
            }
        }
        NONE_OF { HP_BAR(opponentLeft); HP_BAR(opponentRight); }
    } THEN {
        const bool32 started = mode != BOTH_PROTECT && mode != BOTH_FAIRY;
        const bool32 tick = started && mode != DRAGON && mode != PRIMARY_GUARD && mode != INNATE_GUARD;
        const bool32 hitLeft = started && mode != FAIRY && mode != LEFT_PROTECT && mode != FLASH_FIRE;
        const bool32 hitRight = started && mode != RIGHT_PROTECT;
        EXPECT_EQ((u32)gSideTimers[B_SIDE_OPPONENT].wyrmfireTimer, started ? 3 : 0);
        EXPECT_EQ((u32)gSideTimers[B_SIDE_PLAYER].wyrmfireTimer, 0);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
        EXPECT_EQ(opponentLeft->hp, 301 - (hitLeft ? left : 0) - (tick ? 50 : 0));
        EXPECT_EQ(opponentRight->hp, 323 - (hitRight ? right : 0) - (started ? 53 : 0));
        EXPECT_EQ(opponentLeft->statStages[STAT_DEF], DEFAULT_STAT_STAGE + (hitLeft && mode != PRIMARY_GUARD));
        EXPECT_EQ(opponentRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + hitRight);
        if (hitLeft && hitRight) {
            EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[1], 10);
            EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[3], 10);
        }
    }
}

// Hit again with one tick left. Only a fresh hit on turn five can restart
// the clock. A replacement gets the remaining ticks, never its own timer.
DOUBLE_BATTLE_TEST("Kleen spread variety field Wyrmfire never extends and checks replacement traits every turn")
{
    enum { EXPIRE, RESTART, SWITCH_IN, DRAGON_IN, GUARD_IN };
    u32 a, mode = 0;
    s16 first, fourth, fifth, replacement;
    for (a = EXPIRE; a <= GUARD_IN; ++a)
        PARAMETRIZE { mode = a; }
    GIVEN {
        PLAYER(SPECIES_CHARIZARD) { Speed(100); SpAttack(20); }
        PLAYER(SPECIES_WYNAUT) { Speed(5); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(60); MaxHP(360); HP(360); SpDefense(150); }
        OPPONENT(SPECIES_CLEFAIRY) { Speed(30); MaxHP(301); HP(301); Ability(ABILITY_CUTE_CHARM); }
        OPPONENT(mode == DRAGON_IN ? SPECIES_DRATINI : SPECIES_WYNAUT) {
            Speed(20); MaxHP(240); HP(240); SpDefense(150);
            if (mode == GUARD_IN) Innate(ABILITY_MAGIC_GUARD);
        }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_WYRMFIRE); }
        TURN { if (mode >= SWITCH_IN) SWITCH(opponentRight, 2); }
        TURN {}
        TURN { MOVE(playerLeft, MOVE_WYRMFIRE); }
        TURN { if (mode == RESTART) MOVE(playerLeft, MOVE_WYRMFIRE); }
    } SCENE {
        HP_BAR(opponentLeft, captureDamage: &first);
        HP_BAR(opponentLeft, damage: 60);
        HP_BAR(opponentRight, damage: 50);
        HP_BAR(opponentLeft, damage: 60);
        if (mode < SWITCH_IN) HP_BAR(opponentRight, damage: 50);
        if (mode == SWITCH_IN) HP_BAR(opponentRight, damage: 40);
        HP_BAR(opponentLeft, damage: 60);
        if (mode < SWITCH_IN) HP_BAR(opponentRight, damage: 50);
        if (mode == SWITCH_IN) HP_BAR(opponentRight, damage: 40);
        HP_BAR(opponentLeft, captureDamage: &fourth);
        if (mode >= SWITCH_IN) HP_BAR(opponentRight, captureDamage: &replacement);
        HP_BAR(opponentLeft, damage: 60);
        if (mode < SWITCH_IN) HP_BAR(opponentRight, damage: 50);
        if (mode == SWITCH_IN) HP_BAR(opponentRight, damage: 40);
        if (mode == RESTART) {
            HP_BAR(opponentLeft, captureDamage: &fifth);
            HP_BAR(opponentLeft, damage: 60);
            HP_BAR(opponentRight, damage: 50);
        }
        NONE_OF { HP_BAR(opponentLeft); HP_BAR(opponentRight); }
    } THEN {
        EXPECT_EQ((u32)gSideTimers[B_SIDE_OPPONENT].wyrmfireTimer, mode == RESTART ? 3 : 0);
        EXPECT_EQ(opponentLeft->hp, 360 - first - fourth - 240 - (mode == RESTART ? fifth + 60 : 0));
        if (mode >= SWITCH_IN) {
            EXPECT_EQ(gEnemyParty[1].hp, 251);
            EXPECT_EQ(opponentRight->hp, 240 - replacement - (mode == SWITCH_IN ? 120 : 0));
        } else {
            EXPECT_EQ(opponentRight->hp, 301 - (mode == RESTART ? 250 : 200));
        }
    }
}

// In Kleen Gastro Acid suppresses the primary slot. The innate survives.
// Thousand Waves exposes any leak between the two recipients immediately.
DOUBLE_BATTLE_TEST("Kleen spread variety field Core Enforcer removes primary Levitate only for foes that acted before Thousand Waves")
{
    u32 a, b, order = 0;
    bool32 swap = FALSE;
    s16 left, right;
    for (a = 0; a < 4; ++a)
        for (b = 0; b < 2; ++b)
            PARAMETRIZE { order = a; swap = b; }
    GIVEN {
        PLAYER(SPECIES_ZYGARDE) { Speed(100); SpAttack(40); }
        PLAYER(SPECIES_WYNAUT) { Speed(5); Attack(60); }
        OPPONENT(SPECIES_WOBBUFFET) {
            Speed((order & 1) ? 160 : 60);
            Ability(swap ? ABILITY_STAMINA : ABILITY_LEVITATE);
            Innate(swap ? ABILITY_LEVITATE : ABILITY_STAMINA);
        }
        OPPONENT(SPECIES_WYNAUT) {
            Speed((order & 2) ? 130 : 30);
            Ability(swap ? ABILITY_LEVITATE : ABILITY_STAMINA);
            Innate(swap ? ABILITY_STAMINA : ABILITY_LEVITATE);
        }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_CORE_ENFORCER);
            MOVE(playerRight, MOVE_THOUSAND_WAVES);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_CORE_ENFORCER, playerLeft);
        HP_BAR(opponentLeft, captureDamage: &left);
        HP_BAR(opponentRight, captureDamage: &right);
        if ((order & 1) && !swap) HP_BAR(opponentLeft);
        if ((order & 2) && swap) HP_BAR(opponentRight);
        NONE_OF { HP_BAR(opponentLeft); HP_BAR(opponentRight); }
    } THEN {
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[1], 10);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[3], 10);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
        for (a = 0; a < 2; ++a) {
            u32 id = a ? B_POSITION_OPPONENT_RIGHT : B_POSITION_OPPONENT_LEFT;
            bool32 moved = (order & (1u << a)) != 0;
            bool32 primaryLevitate = swap == a;
            bool32 trapped = primaryLevitate && moved;
            EXPECT_EQ(GetBattlerAbility(id), moved ? ABILITY_NONE :
                      primaryLevitate ? ABILITY_LEVITATE : ABILITY_STAMINA);
            EXPECT_EQ(GetBattlerInnate(id), primaryLevitate ? ABILITY_STAMINA : ABILITY_LEVITATE);
            EXPECT_EQ(IsBattlerGrounded(id), trapped);
            EXPECT_EQ((gBattleMons[id].status2 & STATUS2_ESCAPE_PREVENTION) != 0, trapped);
            if (trapped) {
                EXPECT_EQ(gDisableStructs[id].battlerPreventingEscape, B_POSITION_PLAYER_RIGHT);
                EXPECT_LT(gBattleMons[id].hp, gBattleMons[id].maxHP - (a ? right : left));
            } else {
                EXPECT_EQ(gBattleMons[id].hp, gBattleMons[id].maxHP - (a ? right : left));
            }
        }
    }
}

// These two moves use the same trapping script but trapping is secondary.
// Verify the real single target before widening the move in the test only.
// On the two-foe turn a Ghost can still switch and the doll stays intact.
DOUBLE_BATTLE_TEST("Kleen spread variety field Anchor Shot and Spirit Shackle respect Ghost, Substitute, immunity and secondary protection")
{
    enum { SINGLE, FOES_ONLY, ALL_ADJACENT };
    u32 a, b, mode = 0, move = MOVE_NONE;
    for (a = SINGLE; a <= ALL_ADJACENT; ++a)
        for (b = 0; b < 2; ++b)
            PARAMETRIZE { mode = a; move = b ? MOVE_SPIRIT_SHACKLE : MOVE_ANCHOR_SHOT; }
    GIVEN {
        if (mode != SINGLE) {
            gTestSpreadMove = move;
            gTestSpreadFoesOnly = mode == FOES_ONLY;
        }
        PLAYER(SPECIES_WOBBUFFET) { Attack(35); MaxHP(240); HP(240); Ability(ABILITY_BATTLE_ARMOR); }
        PLAYER(SPECIES_WYNAUT) {
            Ability(ABILITY_STAMINA);
            if (move == MOVE_ANCHOR_SHOT) Innate(ABILITY_SHIELD_DUST);
            else Item(ITEM_COVERT_CLOAK);
        }
        OPPONENT(mode == FOES_ONLY ? SPECIES_DUSCLOPS : SPECIES_SNORLAX) { Ability(ABILITY_STAMINA); }
        OPPONENT(SPECIES_WOBBUFFET) {
            MaxHP(400); HP(400); Defense(150); Ability(ABILITY_STAMINA); Item(ITEM_ROCKY_HELMET);
        }
        OPPONENT(SPECIES_MARILL);
    } WHEN {
        if (mode == FOES_ONLY) TURN { MOVE(opponentRight, MOVE_SUBSTITUTE); }
        TURN { MOVE(playerLeft, move, target: opponentRight); }
        if (mode == FOES_ONLY) TURN { SWITCH(opponentLeft, 2); }
    } SCENE {
        if (mode == FOES_ONLY) HP_BAR(opponentRight, damage: 100);
        ANIMATION(ANIM_TYPE_MOVE, move, playerLeft);
        if (mode == FOES_ONLY) {
            HP_BAR(opponentLeft);
            NOT HP_BAR(opponentRight);
        } else {
            HP_BAR(opponentRight);
        }
    } THEN {
        EXPECT_EQ(playerLeft->hp, move == MOVE_ANCHOR_SHOT && mode != FOES_ONLY ? 200 : 240);
        EXPECT(CanBattlerEscape(B_POSITION_PLAYER_RIGHT));
        EXPECT_EQ(playerRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + (mode == ALL_ADJACENT));
        EXPECT_EQ(playerRight->hp < playerRight->maxHP, mode == ALL_ADJACENT);
        if (mode == FOES_ONLY) {
            EXPECT_LT(gEnemyParty[0].hp, gEnemyParty[0].maxHP);
            EXPECT_EQ(opponentLeft->species, SPECIES_MARILL);
            EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
            EXPECT_EQ(opponentRight->hp, 300);
            EXPECT_GT(gDisableStructs[B_POSITION_OPPONENT_RIGHT].substituteHP, 0);
            EXPECT_LT(gDisableStructs[B_POSITION_OPPONENT_RIGHT].substituteHP, 100);
            EXPECT(CanBattlerEscape(B_POSITION_OPPONENT_RIGHT));
        } else {
            const bool32 hitLeft = mode == ALL_ADJACENT && move == MOVE_ANCHOR_SHOT;
            const u32 mask = mode == SINGLE ? 8 : hitLeft ? 14 : 12;
            EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[3], mask);
            EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[2], mode == SINGLE ? 0 : mask);
            EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[1], hitLeft ? mask : 0);
            EXPECT_EQ(opponentLeft->hp < opponentLeft->maxHP, hitLeft);
            EXPECT_EQ(CanBattlerEscape(B_POSITION_OPPONENT_LEFT), !hitLeft);
            EXPECT(!CanBattlerEscape(B_POSITION_OPPONENT_RIGHT));
            EXPECT_EQ(gDisableStructs[B_POSITION_OPPONENT_RIGHT].battlerPreventingEscape, B_POSITION_PLAYER_LEFT);
        }
    }
}
