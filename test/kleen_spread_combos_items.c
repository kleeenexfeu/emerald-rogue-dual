#include "global.h"
#include "test/battle.h"
#include "kleen_spread.h"

// Kleen | Incinerate and Absolute Zero naturally hit both foes. The test
// override lets the same scripts visit the partner too. Knock Off is a
// single-target move in the game and only becomes a spread move here.
#define FOES (gBitTable[B_POSITION_OPPONENT_LEFT] | gBitTable[B_POSITION_OPPONENT_RIGHT])
#define PARTNER gBitTable[B_POSITION_PLAYER_RIGHT]

static void CheckItemHitMask(u32 mask)
{
    for (u32 b = 1; b < MAX_BATTLERS_COUNT; ++b)
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[b], (mask & gBitTable[b]) ? mask : 0);
}

// A Sitrus or Oran holder crosses half HP on impact. The berry must be
// destroyed before it can heal. A gem on another recipient is independent,
// while the surviving Grass type still uses its Weakness Policy.
DOUBLE_BATTLE_TEST("Kleen spread variety items Incinerate destroys each eligible item and preserves a protected berry")
{
    static const u16 items[] = {
        ITEM_SITRUS_BERRY, ITEM_ORAN_BERRY, ITEM_LUM_BERRY,
        ITEM_FIRE_GEM, ITEM_ROCKY_HELMET, ITEM_SITRUS_BERRY,
    };
    u32 a, b, slot = 0;
    bool32 ally = FALSE;
    s16 left, right, partner;
    for (a = 0; a < ARRAY_COUNT(items); ++a)
        for (b = 0; b < 2; ++b)
            PARAMETRIZE { slot = a; ally = b; }
    u32 item = items[slot];
    bool32 protect = slot == ARRAY_COUNT(items) - 1;
    bool32 lost = !protect && item != ITEM_ROCKY_HELMET;

    GIVEN {
        if (ally) gTestSpreadMove = MOVE_INCINERATE;
        PLAYER(SPECIES_MAGMAR) { SpAttack(60); }
        PLAYER(SPECIES_WYNAUT) {
            Item(ITEM_WATER_GEM); Ability(ABILITY_UNBURDEN); Innate(ABILITY_STAMINA);
        }
        OPPONENT(SPECIES_ABRA) {
            MaxHP(320); HP(161); SpDefense(160); Item(item);
            Ability(ABILITY_STAMINA); Innate(ABILITY_UNBURDEN);
        }
        OPPONENT(SPECIES_BAYLEEF) {
            MaxHP(320); HP(320); SpDefense(160); Item(ITEM_WEAKNESS_POLICY);
            Ability(ABILITY_THERMAL_EXCHANGE); Innate(ABILITY_STAMINA);
        }
    } WHEN {
        TURN {
            if (protect) MOVE(opponentLeft, MOVE_PROTECT);
            MOVE(playerLeft, MOVE_INCINERATE);
        }
    } SCENE {
        if (!protect) HP_BAR(opponentLeft, captureDamage: &left);
        if (ally) HP_BAR(playerRight, captureDamage: &partner);
        HP_BAR(opponentRight, captureDamage: &right);
        if (slot == 0) MESSAGE("Foe Abra's Sitrus Berry was burnt up!");
        if (slot == 1) MESSAGE("Foe Abra's Oran Berry was burnt up!");
        if (slot == 2) MESSAGE("Foe Abra's Lum Berry was burnt up!");
        if (slot == 3) MESSAGE("Foe Abra's Fire Gem was burnt up!");
        if (ally) MESSAGE("Wynaut's Water Gem was burnt up!");
        ABILITY_POPUP(opponentRight, ABILITY_THERMAL_EXCHANGE);
        ABILITY_POPUP(opponentRight, ABILITY_STAMINA);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponentRight);
    } THEN {
        CheckItemHitMask((protect ? gBitTable[B_POSITION_OPPONENT_RIGHT] : FOES) | (ally ? PARTNER : 0));
        EXPECT_EQ(playerLeft->hp, playerLeft->maxHP);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP - (ally ? partner : 0));
        EXPECT_EQ(opponentLeft->hp, 161 - (protect ? 0 : left));
        EXPECT_EQ(opponentRight->hp, 320 - right);
        EXPECT_EQ(playerRight->item, ally ? ITEM_NONE : ITEM_WATER_GEM);
        EXPECT_EQ(opponentLeft->item, lost ? ITEM_NONE : item);
        EXPECT_EQ(GetMonData(&gEnemyParty[0], MON_DATA_HELD_ITEM, NULL), lost ? ITEM_NONE : item);
        EXPECT_EQ(opponentRight->item, ITEM_NONE);
        EXPECT_EQ(!!(gBattleResources->flags->flags[B_POSITION_PLAYER_RIGHT] & RESOURCE_FLAG_UNBURDEN), ally);
        EXPECT_EQ(!!(gBattleResources->flags->flags[B_POSITION_OPPONENT_LEFT] & RESOURCE_FLAG_UNBURDEN), lost);
        EXPECT_EQ(playerRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + ally);
        EXPECT_EQ(opponentLeft->statStages[STAT_DEF], DEFAULT_STAT_STAGE + !protect);
        EXPECT_EQ(opponentRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 2);
    }
}

// Knock Off resolves after Helmet and Policy but before Red Card. The
// opposing slots and the partner use separate party-index removal masks.
// Sticky Hold, contact avoidance and indirect damage immunity are different
// mechanics. None should stop an unrelated holder's item from activating.
DOUBLE_BATTLE_TEST("Kleen spread variety items Knock Off distinguishes Sticky Hold, Rocky Helmet, Red Card and Policy")
{
    enum { NORMAL, STICKY, INNATE_STICKY, PADS, LONG_REACH, MAGIC_GUARD };
    u32 a, b, mode = 0;
    bool32 ally = FALSE;
    for (a = NORMAL; a <= MAGIC_GUARD; ++a)
        for (b = 0; b < 2; ++b)
            PARAMETRIZE { mode = a; ally = b; }
    bool32 sticky = mode == STICKY || mode == INNATE_STICKY;
    bool32 hurt = mode != PADS && mode != LONG_REACH && mode != MAGIC_GUARD;

    GIVEN {
        gTestSpreadMove = MOVE_KNOCK_OFF;
        gTestSpreadFoesOnly = !ally;
        PLAYER(SPECIES_PANGORO) {
            Attack(40); MaxHP(240); HP(240);
            if (mode == PADS) Item(ITEM_PROTECTIVE_PADS);
            if (mode == LONG_REACH) Ability(ABILITY_LONG_REACH);
            if (mode == MAGIC_GUARD) Innate(ABILITY_MAGIC_GUARD);
        }
        PLAYER(SPECIES_WYNAUT) {
            Defense(200); Item(ITEM_RED_CARD); Ability(ABILITY_UNBURDEN); Innate(ABILITY_STAMINA);
        }
        PLAYER(SPECIES_FLYGON);
        OPPONENT(SPECIES_GRUMPIG) {
            Defense(200); Item(ITEM_ROCKY_HELMET);
            Ability(mode == STICKY ? ABILITY_STICKY_HOLD : ABILITY_ROUGH_SKIN);
            Innate(mode == STICKY ? ABILITY_ROUGH_SKIN : sticky ? ABILITY_STICKY_HOLD : ABILITY_UNBURDEN);
        }
        OPPONENT(SPECIES_ABRA) {
            Defense(200); Item(ITEM_WEAKNESS_POLICY);
            Ability(ABILITY_JUSTIFIED); Innate(ABILITY_STAMINA);
        }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_KNOCK_OFF, target: opponentLeft); }
    } SCENE {
        HP_BAR(opponentLeft);
        if (ally) HP_BAR(playerRight);
        HP_BAR(opponentRight);
        if (hurt) {
            ABILITY_POPUP(opponentLeft, ABILITY_ROUGH_SKIN);
            HP_BAR(playerLeft, damage: 30);
            HP_BAR(playerLeft, damage: 40);
        }
        ABILITY_POPUP(opponentRight, ABILITY_JUSTIFIED);
        if (sticky) ABILITY_POPUP(opponentLeft, ABILITY_STICKY_HOLD);
        else MESSAGE("Pangoro knocked off Foe Grumpig's Rocky Helmet!");
        if (ally) MESSAGE("Pangoro knocked off Wynaut's Red Card!");
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponentRight);
        NOT ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_ITEM_KNOCKOFF);
    } THEN {
        CheckItemHitMask(FOES | (ally ? PARTNER : 0));
        EXPECT_EQ(playerLeft->species, SPECIES_PANGORO);
        EXPECT_EQ(playerLeft->hp, hurt ? 170 : 240);
        EXPECT_EQ(playerRight->item, ally ? ITEM_NONE : ITEM_RED_CARD);
        EXPECT_EQ(playerRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + ally);
        EXPECT_EQ(opponentLeft->item, sticky ? ITEM_ROCKY_HELMET : ITEM_NONE);
        EXPECT_EQ(opponentRight->item, ITEM_NONE);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponentRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(gWishFutureKnock.knockedOffMons[B_SIDE_PLAYER], ally ? 2 : 0);
        EXPECT_EQ(gWishFutureKnock.knockedOffMons[B_SIDE_OPPONENT], sticky ? 0 : 1);
        EXPECT_EQ(!!(gBattleResources->flags->flags[B_POSITION_PLAYER_RIGHT] & RESOURCE_FLAG_UNBURDEN), ally);
        EXPECT_EQ(!!(gBattleResources->flags->flags[B_POSITION_OPPONENT_LEFT] & RESOURCE_FLAG_UNBURDEN), !sticky);
    }
}

// Both sides set the same screen. Breaking one foe's Protect must remove
// their shared screen only once, then still break the other foe's shield.
// Kee and Maranga distinguish the selected damage category on both targets.
DOUBLE_BATTLE_TEST("Kleen spread variety items Absolute Zero breaks two guards and only the screens on targeted sides")
{
    static const u16 screens[] = { MOVE_REFLECT, MOVE_LIGHT_SCREEN, MOVE_AURORA_VEIL };
    u32 a, b, c, screen = 0;
    bool32 physical = FALSE, ally = FALSE;
    for (a = 0; a < ARRAY_COUNT(screens); ++a)
        for (b = 0; b < 2; ++b)
            for (c = 0; c < 2; ++c)
                PARAMETRIZE { screen = screens[a]; physical = b; ally = c; }

    GIVEN {
        if (ally) gTestSpreadMove = MOVE_ABSOLUTE_ZERO;
        PLAYER(SPECIES_KYUREM) { Attack(physical ? 70 : 40); SpAttack(physical ? 40 : 70); }
        PLAYER(SPECIES_WYNAUT) { Item(ITEM_LIGHT_CLAY); Defense(180); SpDefense(180); }
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_KEE_BERRY); Defense(180); SpDefense(180); }
        OPPONENT(SPECIES_GRUMPIG) { Item(ITEM_MARANGA_BERRY); Defense(180); SpDefense(180); }
    } WHEN {
        if (screen == MOVE_AURORA_VEIL) {
            TURN { MOVE(playerLeft, MOVE_SNOWSCAPE); }
        }
        TURN { MOVE(playerRight, screen); MOVE(opponentLeft, screen); }
        TURN {
            MOVE(opponentLeft, MOVE_PROTECT);
            MOVE(opponentRight, MOVE_SPIKY_SHIELD);
            MOVE(playerLeft, MOVE_ABSOLUTE_ZERO);
        }
    } SCENE {
        MESSAGE("The wall shattered!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ABSOLUTE_ZERO, playerLeft);
        if (ally) MESSAGE("The wall shattered!");
        NOT MESSAGE("The wall shattered!");
        HP_BAR(opponentLeft);
        if (ally) HP_BAR(playerRight);
        HP_BAR(opponentRight);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, physical ? opponentLeft : opponentRight);
    } THEN {
        CheckItemHitMask(FOES | (ally ? PARTNER : 0));
        EXPECT_EQ(playerLeft->hp, playerLeft->maxHP);
        EXPECT_EQ(playerRight->hp < playerRight->maxHP, ally);
        EXPECT_EQ(gSideStatuses[B_SIDE_OPPONENT] & SIDE_STATUS_SCREEN_ANY, 0);
        EXPECT_EQ(gSideTimers[B_SIDE_OPPONENT].reflectTimer, 0);
        EXPECT_EQ(gSideTimers[B_SIDE_OPPONENT].lightscreenTimer, 0);
        EXPECT_EQ(gSideTimers[B_SIDE_OPPONENT].auroraVeilTimer, 0);
        EXPECT_EQ(!!(gSideStatuses[B_SIDE_PLAYER] & SIDE_STATUS_SCREEN_ANY), !ally);
        EXPECT_EQ(playerRight->item, ITEM_LIGHT_CLAY);
        EXPECT_EQ(opponentLeft->item, physical ? ITEM_NONE : ITEM_KEE_BERRY);
        EXPECT_EQ(opponentRight->item, physical ? ITEM_MARANGA_BERRY : ITEM_NONE);
        EXPECT_EQ(opponentLeft->statStages[STAT_DEF], DEFAULT_STAT_STAGE + physical);
        EXPECT_EQ(opponentRight->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE + !physical);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE);
    }
}

// A later holder must get its own Knock Off check before any global berry
// scan. A protected item can then be eaten, which gives the same empty
// slot as a successful removal but a different HP total and removal mask.
DOUBLE_BATTLE_TEST("Kleen spread variety items a later Sitrus holder eats only if Sticky Hold prevents removal")
{
    bool32 ally, sticky;
    s16 loss;
    PARAMETRIZE { ally = FALSE; sticky = FALSE; }
    PARAMETRIZE { ally = TRUE;  sticky = FALSE; }
    PARAMETRIZE { ally = FALSE; sticky = TRUE;  }
    PARAMETRIZE { ally = TRUE;  sticky = TRUE;  }
    GIVEN {
        gTestSpreadMove = MOVE_KNOCK_OFF;
        gTestSpreadFoesOnly = !ally;
        PLAYER(SPECIES_PANGORO) { Attack(40); }
        PLAYER(SPECIES_WYNAUT) { Defense(200); }
        OPPONENT(SPECIES_GRUMPIG) { Defense(200); }
        OPPONENT(SPECIES_ABRA) {
            MaxHP(320); HP(161); Defense(200); Item(ITEM_SITRUS_BERRY);
            Ability(ABILITY_STAMINA);
            if (sticky) Innate(ABILITY_STICKY_HOLD);
        }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_KNOCK_OFF, target: opponentLeft); }
    } SCENE {
        HP_BAR(opponentRight, captureDamage: &loss);
        ABILITY_POPUP(opponentRight, ABILITY_STAMINA);
        if (sticky) {
            ABILITY_POPUP(opponentRight, ABILITY_STICKY_HOLD);
            HP_BAR(opponentRight, damage: -80);
        } else {
            MESSAGE("Pangoro knocked off Foe Abra's Sitrus Berry!");
        }
        NOT HP_BAR(opponentRight);
    } THEN {
        CheckItemHitMask(FOES | (ally ? PARTNER : 0));
        EXPECT_GT(loss, 1);
        EXPECT_EQ(opponentRight->hp, 161 - loss + (sticky ? 80 : 0));
        EXPECT_EQ(opponentRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponentRight->item, ITEM_NONE);
        EXPECT_EQ(gWishFutureKnock.knockedOffMons[B_SIDE_OPPONENT], sticky ? 0 : 2);
    }
}
