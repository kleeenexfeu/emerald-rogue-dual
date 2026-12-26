#include "global.h"
#include "test/battle.h"

SINGLE_BATTLE_TEST("Harvest restores a consumed berry half the time outside sun")  /* BATTLE_TEST_COVERAGE */
{
    PASSES_RANDOMLY(1, 2, RNG_HARVEST);
    GIVEN {
        PLAYER(SPECIES_EXEGGUTOR) { Ability(ABILITY_HARVEST); Item(ITEM_ORAN_BERRY); MaxHP(200); HP(100); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {}
    } SCENE {
        HP_BAR(player, damage: -10);
        ABILITY_POPUP(player, ABILITY_HARVEST);
    }
}

SINGLE_BATTLE_TEST("Sunny Harvest restores consumed, flung and Natural Gift berries")
{
    u32 move, hp;
    PARAMETRIZE { move = MOVE_CELEBRATE; hp = 100; }
    PARAMETRIZE { move = MOVE_FLING; hp = 200; }
    PARAMETRIZE { move = MOVE_NATURAL_GIFT; hp = 200; }
    GIVEN {
        PLAYER(SPECIES_EXEGGUTOR) { Ability(ABILITY_HARVEST); Item(ITEM_ORAN_BERRY); MaxHP(200); HP(hp); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_DROUGHT); }
    } WHEN {
        TURN { MOVE(player, move); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        ABILITY_POPUP(player, ABILITY_HARVEST);
    } THEN {
        EXPECT_EQ(player->item, ITEM_ORAN_BERRY);
    }
}

SINGLE_BATTLE_TEST("Harvest remembers a berry across switches in the owner's party slot")
{
    GIVEN {
        PLAYER(SPECIES_EXEGGUTOR) { Ability(ABILITY_HARVEST); Item(ITEM_ORAN_BERRY); MaxHP(200); HP(100); }
        PLAYER(SPECIES_PIKACHU);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { SWITCH(player, 1); MOVE(opponent, MOVE_SUNNY_DAY); }
        TURN { SWITCH(player, 0); }
    } SCENE {
        HP_BAR(player, damage: -10);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SUNNY_DAY, opponent);
        ABILITY_POPUP(player, ABILITY_HARVEST);
    } THEN {
        EXPECT_EQ(player->item, ITEM_ORAN_BERRY);
    }
}

SINGLE_BATTLE_TEST("An immediately eaten berry cannot loop Harvest within one turn")
{
    GIVEN {
        PLAYER(SPECIES_EXEGGUTOR) { Ability(ABILITY_HARVEST); Item(ITEM_ORAN_BERRY); MaxHP(200); HP(1); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_DROUGHT); }
    } WHEN {
        TURN {}
    } SCENE {
        HP_BAR(player, damage: -10);
        ABILITY_POPUP(player, ABILITY_HARVEST);
        HP_BAR(player, damage: -10);
        NOT ABILITY_POPUP(player, ABILITY_HARVEST);
    } THEN {
        EXPECT_EQ(player->hp, 21);
    }
}

SINGLE_BATTLE_TEST("Harvest cannot duplicate a destroyed, knocked off, eaten or transferred berry")
{
    u32 move;
    PARAMETRIZE { move = MOVE_INCINERATE; }
    PARAMETRIZE { move = MOVE_KNOCK_OFF; }
    PARAMETRIZE { move = MOVE_BUG_BITE; }
    PARAMETRIZE { move = MOVE_PLUCK; }
    PARAMETRIZE { move = MOVE_TRICK; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_HARVEST); Item(ITEM_ORAN_BERRY); }
        OPPONENT(SPECIES_WYNAUT) { Ability(ABILITY_DROUGHT); }
    } WHEN {
        TURN { MOVE(opponent, move); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, opponent);
        NOT ABILITY_POPUP(player, ABILITY_HARVEST);
    } THEN {
        EXPECT_EQ(player->item, ITEM_NONE);
        if (move == MOVE_TRICK)
            EXPECT_EQ(opponent->item, ITEM_ORAN_BERRY);
    }
}

SINGLE_BATTLE_TEST("Harvest restores the most recently consumed berry even when received via Trick")
{
    u32 item;
    PARAMETRIZE { item = ITEM_NONE; }
    PARAMETRIZE { item = ITEM_ORAN_BERRY; }
    GIVEN {
        PLAYER(SPECIES_EXEGGUTOR) { Ability(ABILITY_HARVEST); Item(item); MaxHP(200); HP(90); }
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_SITRUS_BERRY); }
    } WHEN {
        TURN { MOVE(player, MOVE_SUNNY_DAY); MOVE(opponent, MOVE_TRICK); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TRICK, opponent);
        HP_BAR(player, damage: -50);
        ABILITY_POPUP(player, ABILITY_HARVEST);
    } THEN {
        EXPECT_EQ(player->item, ITEM_SITRUS_BERRY);
    }
}

SINGLE_BATTLE_TEST("Harvest resolves in speed order")
{
    u32 speed;
    PARAMETRIZE { speed = 10; }
    PARAMETRIZE { speed = 100; }
    GIVEN {
        PLAYER(SPECIES_EXEGGUTOR) { Speed(speed); Ability(ABILITY_HARVEST); Item(ITEM_ORAN_BERRY); MaxHP(200); HP(100); }
        OPPONENT(SPECIES_EXEGGUTOR) { Speed(50); Ability(ABILITY_HARVEST); Item(ITEM_ORAN_BERRY); MaxHP(200); HP(100); }
    } WHEN {
        TURN { MOVE(player, MOVE_SUNNY_DAY); }
    } SCENE {
        if (speed == 10) {
            ABILITY_POPUP(opponent, ABILITY_HARVEST);
            ABILITY_POPUP(player, ABILITY_HARVEST);
        } else {
            ABILITY_POPUP(player, ABILITY_HARVEST);
            ABILITY_POPUP(opponent, ABILITY_HARVEST);
        }
    }
}

SINGLE_BATTLE_TEST("Pickup and Harvest cannot both reclaim the same berry")
{
    u32 speed;
    PARAMETRIZE { speed = 10; }
    PARAMETRIZE { speed = 100; }
    GIVEN {
        PLAYER(SPECIES_EXEGGUTOR) { Speed(50); Ability(ABILITY_HARVEST); Item(ITEM_ORAN_BERRY); MaxHP(200); HP(100); }
        OPPONENT(SPECIES_MEOWTH) { Speed(speed); Ability(ABILITY_PICKUP); }
    } WHEN {
        TURN { MOVE(player, MOVE_SUNNY_DAY); }
        TURN {}
    } SCENE {
        if (speed == 100) {
            ABILITY_POPUP(opponent, ABILITY_PICKUP);
            NOT ABILITY_POPUP(player, ABILITY_HARVEST);
        } else {
            ABILITY_POPUP(player, ABILITY_HARVEST);
            NOT ABILITY_POPUP(opponent, ABILITY_PICKUP);
        }
    } THEN {
        EXPECT_EQ(player->item, speed == 10 ? ITEM_ORAN_BERRY : ITEM_NONE);
        EXPECT_EQ(opponent->item, speed == 100 ? ITEM_ORAN_BERRY : ITEM_NONE);
    }
}

SINGLE_BATTLE_TEST("Pickup cannot reach a berry consumed on a previous turn")
{
    GIVEN {
        PLAYER(SPECIES_EXEGGUTOR) { Item(ITEM_ORAN_BERRY); MaxHP(200); HP(100); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_MEOWTH) { Ability(ABILITY_PICKUP); }
    } WHEN {
        TURN {}
        TURN { SWITCH(opponent, 1); }
    } SCENE {
        HP_BAR(player, damage: -10);
        NOT ABILITY_POPUP(opponent, ABILITY_PICKUP);
    } THEN {
        EXPECT_EQ(opponent->item, ITEM_NONE);
    }
}
