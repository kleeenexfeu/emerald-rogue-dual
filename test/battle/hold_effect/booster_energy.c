#include "global.h"
#include "test/battle.h"
#include "battle_util.h"
#include "battle_main.h"

#define LEFT B_POSITION_PLAYER_LEFT  /* BOOSTER_HANDOFF */

SINGLE_BATTLE_TEST("Booster Energy activates once before turn one and changes move order")  /* BOOSTER_HANDOFF */
{
    u32 ability;
    PARAMETRIZE { ability = ABILITY_PROTOSYNTHESIS; }
    PARAMETRIZE { ability = ABILITY_QUARK_DRIVE; }
    GIVEN {
        PLAYER(SPECIES_ABRA) { Ability(ability); Speed(400); Item(ITEM_BOOSTER_ENERGY); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(500); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); MOVE(opponent, MOVE_TACKLE); }
        TURN { MOVE(opponent, ability == ABILITY_PROTOSYNTHESIS ? MOVE_SUNNY_DAY : MOVE_ELECTRIC_TERRAIN); }
    } SCENE {
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, player);
        ABILITY_POPUP(player, ability);
        MESSAGE("Abra's Speed was heightened!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
        NONE_OF { ABILITY_POPUP(player, ability); }
    } THEN {
        EXPECT_EQ(player->item, ITEM_NONE);
        EXPECT_EQ(GetBattlerTotalSpeedStat(LEFT), 600);
    }
}

SINGLE_BATTLE_TEST("Booster Energy waits for slower field setters and stays held")  /* BOOSTER_HANDOFF */
{
    u32 ability, setter;
    PARAMETRIZE { ability = ABILITY_PROTOSYNTHESIS; setter = ABILITY_DROUGHT; }
    PARAMETRIZE { ability = ABILITY_QUARK_DRIVE; setter = ABILITY_ELECTRIC_SURGE; }
    GIVEN {
        PLAYER(SPECIES_PIDGEY) { Speed(400); Ability(ability); Item(ITEM_BOOSTER_ENERGY); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(10); Ability(setter); }
    } WHEN {
        TURN {}
    } SCENE {
        ABILITY_POPUP(opponent, setter);
        ABILITY_POPUP(player, ability);
        NONE_OF { ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, player); }
    } THEN {
        EXPECT_EQ(player->item, ITEM_BOOSTER_ENERGY);
        EXPECT_EQ(GetBattlerTotalSpeedStat(LEFT), 600);
    }
}

SINGLE_BATTLE_TEST("Booster Energy takes over when a field expires or is replaced")  /* BOOSTER_HANDOFF */
{
    u32 ability, setter, move, turns;
    PARAMETRIZE { ability = ABILITY_PROTOSYNTHESIS; setter = ABILITY_DROUGHT; move = MOVE_RAIN_DANCE; }
    PARAMETRIZE { ability = ABILITY_QUARK_DRIVE; setter = ABILITY_ELECTRIC_SURGE; move = MOVE_GRASSY_TERRAIN; }
    PARAMETRIZE { ability = ABILITY_PROTOSYNTHESIS; setter = ABILITY_DROUGHT; move = MOVE_NONE; }
    PARAMETRIZE { ability = ABILITY_QUARK_DRIVE; setter = ABILITY_ELECTRIC_SURGE; move = MOVE_NONE; }
    GIVEN {
        PLAYER(SPECIES_ABRA) { Ability(ability); Item(ITEM_BOOSTER_ENERGY); Attack(300); SpAttack(400); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(setter); }
    } WHEN {
        TURN { MOVE(player, MOVE_SWORDS_DANCE); }
        if (move != MOVE_NONE)
            TURN { MOVE(opponent, move); }
        else
            for (turns = 0; turns < 4; turns++)
                TURN {}
    } SCENE {
        MESSAGE("Abra's Sp. Atk was heightened!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SWORDS_DANCE, player);
        if (move != MOVE_NONE)
            ANIMATION(ANIM_TYPE_MOVE, move, opponent);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, player);
        ABILITY_POPUP(player, ability);
        MESSAGE("Abra's Attack was heightened!");
    } THEN {
        EXPECT_EQ(player->item, ITEM_NONE);
        EXPECT_EQ(GetParadoxStat(LEFT, ability), STAT_ATK);
    }
}

SINGLE_BATTLE_TEST("Booster Energy does not transfer its boost to the next occupant or survive switching")  /* BOOSTER_HANDOFF */
{
    GIVEN {
        PLAYER(SPECIES_IRON_BUNDLE) { Speed(400); Ability(ABILITY_QUARK_DRIVE); Item(ITEM_BOOSTER_ENERGY); }
        PLAYER(SPECIES_IRON_HANDS) { Speed(350); Ability(ABILITY_QUARK_DRIVE); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(50); }
    } WHEN {
        TURN { SWITCH(player, 1); }
        TURN { SWITCH(player, 0); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_QUARK_DRIVE);
        NONE_OF { ABILITY_POPUP(player, ABILITY_QUARK_DRIVE); }
    } THEN {
        EXPECT_EQ(player->item, ITEM_NONE);
        EXPECT_EQ(GetBattlerTotalSpeedStat(LEFT), 400);
    }
}

SINGLE_BATTLE_TEST("Booster Energy is inert without an eligible ability or while Klutz blocks it")  /* BOOSTER_HANDOFF */
{
    u32 innate;  /* DUAL_ABILITY_LOGIC */
    PARAMETRIZE { innate = ABILITY_NONE; }
    PARAMETRIZE { innate = ABILITY_PROTOSYNTHESIS; }
    GIVEN {
        PLAYER(SPECIES_ABRA) {
            Ability(innate ? ABILITY_KLUTZ : ABILITY_SYNCHRONIZE);
            if (innate) Innate(innate);
            Item(ITEM_BOOSTER_ENERGY);
        }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {}
    } THEN {
        EXPECT_EQ(player->item, ITEM_BOOSTER_ENERGY);
        EXPECT_EQ(GetParadoxStat(LEFT, ABILITY_PROTOSYNTHESIS), 0);
    }
}

SINGLE_BATTLE_TEST("Booster Energy respects Magic Room on switch-in and triggers when it ends")  /* BOOSTER_HANDOFF */
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_GREAT_TUSK) { Ability(ABILITY_PROTOSYNTHESIS); Item(ITEM_BOOSTER_ENERGY); }
        OPPONENT(SPECIES_ABRA);
    } WHEN {
        TURN { MOVE(opponent, MOVE_MAGIC_ROOM); }
        TURN { SWITCH(player, 1); }
        TURN { MOVE(opponent, MOVE_MAGIC_ROOM); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_MAGIC_ROOM, opponent);
        NONE_OF { ABILITY_POPUP(player, ABILITY_PROTOSYNTHESIS); }
        ANIMATION(ANIM_TYPE_MOVE, MOVE_MAGIC_ROOM, opponent);
        ABILITY_POPUP(player, ABILITY_PROTOSYNTHESIS);
    } THEN {
        EXPECT_EQ(player->item, ITEM_NONE);
    }
}

SINGLE_BATTLE_TEST("Booster Energy snapshots staged stats once and gives ties to Sp. Atk before Speed")  /* BOOSTER_HANDOFF */
{
    u32 ability, move;
    PARAMETRIZE { ability = ABILITY_PROTOSYNTHESIS; move = MOVE_SUNNY_DAY; }
    PARAMETRIZE { ability = ABILITY_QUARK_DRIVE; move = MOVE_ELECTRIC_TERRAIN; }
    GIVEN {
        PLAYER(SPECIES_ABRA) { Ability(ability); Attack(350); SpAttack(200); Speed(400); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(50); }
    } WHEN {
        TURN { MOVE(player, MOVE_NASTY_PLOT); MOVE(opponent, move); }
        TURN { MOVE(player, MOVE_SWORDS_DANCE); }
    } SCENE {
        MESSAGE("Abra's Sp. Atk was heightened!");
    } THEN {
        EXPECT_EQ(GetParadoxStat(LEFT, ability), STAT_SPATK);
        EXPECT_EQ(GetBattlerTotalSpeedStat(LEFT), 400);
    }
}

SINGLE_BATTLE_TEST("Booster Energy field activation ignores Umbrella but respects Cloud Nine")  /* BOOSTER_HANDOFF */
{
    u32 ability;
    PARAMETRIZE { ability = ABILITY_CLOUD_NINE; }
    PARAMETRIZE { ability = ABILITY_AIR_LOCK; }
    GIVEN {
        PLAYER(SPECIES_ABRA) { Ability(ABILITY_PROTOSYNTHESIS); Item(ITEM_UTILITY_UMBRELLA); Speed(400); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(50); }
        OPPONENT(SPECIES_PSYDUCK) { Ability(ability); Speed(60); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SUNNY_DAY); }
        TURN { SWITCH(opponent, 1); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_PROTOSYNTHESIS);
        MESSAGE("Abra's Speed was heightened!");
        ABILITY_POPUP(opponent, ability);
    } THEN {
        EXPECT_EQ(GetBattlerTotalSpeedStat(LEFT), 400);
    }
}

DOUBLE_BATTLE_TEST("Booster Energy serializes both partners and reports the correct innate")  /* BOOSTER_HANDOFF DUAL_ABILITY_LOGIC */
{
    GIVEN {
        PLAYER(SPECIES_ABRA) { Speed(400); Innate(ABILITY_QUARK_DRIVE); Item(ITEM_BOOSTER_ENERGY); }
        PLAYER(SPECIES_GREAT_TUSK) { Speed(300); Ability(ABILITY_PROTOSYNTHESIS); Item(ITEM_BOOSTER_ENERGY); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(20); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(10); }
    } WHEN {
        TURN {}
    } SCENE {
        ABILITY_POPUP(playerLeft, ABILITY_QUARK_DRIVE);
        MESSAGE("Booster Energy activated Abra's Quark Drive!");
        ABILITY_POPUP(playerRight, ABILITY_PROTOSYNTHESIS);
        MESSAGE("Booster Energy activated Great Tusk's Protosynthesis!");
    } THEN {
        EXPECT_EQ(playerLeft->item, ITEM_NONE);
        EXPECT_EQ(playerRight->item, ITEM_NONE);
    }
}

SINGLE_BATTLE_TEST("Booster Energy does not activate a copied ability after Transform")  /* BOOSTER_HANDOFF */
{
    GIVEN {
        PLAYER(SPECIES_DITTO) { Ability(ABILITY_LIMBER); Item(ITEM_BOOSTER_ENERGY); }
        OPPONENT(SPECIES_IRON_HANDS) { Ability(ABILITY_QUARK_DRIVE); }
    } WHEN {
        TURN { MOVE(player, MOVE_TRANSFORM); }
        TURN { MOVE(opponent, MOVE_ELECTRIC_TERRAIN); }
    } SCENE {
        ABILITY_POPUP(opponent, ABILITY_QUARK_DRIVE);
        NONE_OF { ABILITY_POPUP(player, ABILITY_QUARK_DRIVE); }
    } THEN {
        EXPECT_EQ(player->item, ITEM_BOOSTER_ENERGY);
        EXPECT_EQ(GetParadoxStat(LEFT, ABILITY_QUARK_DRIVE), 0);
    }
}

SINGLE_BATTLE_TEST("Booster Energy activates when Defog, Ice Spinner or Steel Roller removes Electric Terrain against a flying target")  /* BOOSTER_HANDOFF TERRAIN_REMOVAL */
{
    u32 move;
    PARAMETRIZE { move = MOVE_DEFOG; }
    PARAMETRIZE { move = MOVE_STEEL_ROLLER; }
    PARAMETRIZE { move = MOVE_ICE_SPINNER; }
    GIVEN {
        PLAYER(SPECIES_PIDGEOT) { Ability(ABILITY_QUARK_DRIVE); Speed(400); Item(ITEM_BOOSTER_ENERGY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_ELECTRIC_SURGE); Speed(50); }
    } WHEN {
        TURN { MOVE(opponent, move); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_QUARK_DRIVE);
        ANIMATION(ANIM_TYPE_MOVE, move, opponent);
        MESSAGE("The electricity disappeared from the battlefield.");
        MESSAGE("Booster Energy activated Pidgeot's Quark Drive!");
    } THEN {
        EXPECT_EQ(player->item, ITEM_NONE);
        EXPECT_EQ(GetBattlerTotalSpeedStat(LEFT), 600);
        EXPECT_EQ(gFieldStatuses & STATUS_FIELD_TERRAIN_ANY, 0);
    }
}

SINGLE_BATTLE_TEST("Booster Energy terrain checks reset Mimicry on replacement and removal")  /* BOOSTER_HANDOFF TERRAIN_REMOVAL */
{
    u32 move;
    PARAMETRIZE { move = MOVE_CELEBRATE; }
    PARAMETRIZE { move = MOVE_DEFOG; }
    GIVEN {
        PLAYER(SPECIES_STUNFISK_GALARIAN) { Ability(ABILITY_MIMICRY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_ELECTRIC_SURGE); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_PSYCHIC_TERRAIN); }
        TURN { MOVE(opponent, move); }
    } THEN {
        if (move == MOVE_DEFOG) {
            EXPECT_EQ(player->type1, TYPE_GROUND);
            EXPECT_EQ(player->type2, TYPE_STEEL);
        } else {
            EXPECT_EQ(player->type1, TYPE_PSYCHIC);
        }
    }
}

SINGLE_BATTLE_TEST("Booster Energy waits for Defog animation even when Substitute blocks the stat drop")  /* BOOSTER_HANDOFF TERRAIN_REMOVAL */
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); Ability(ABILITY_QUARK_DRIVE); Item(ITEM_BOOSTER_ENERGY); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(50); Ability(ABILITY_ELECTRIC_SURGE); }
    } WHEN {
        TURN { MOVE(player, MOVE_SUBSTITUTE); MOVE(opponent, MOVE_DEFOG); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SUBSTITUTE, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_DEFOG, opponent);
        MESSAGE("The electricity disappeared from the battlefield.");
        MESSAGE("Booster Energy activated Wobbuffet's Quark Drive!");
    } THEN {
        EXPECT_EQ(player->statStages[STAT_EVASION], DEFAULT_STAT_STAGE);
        EXPECT_EQ(player->item, ITEM_NONE);
    }
}
